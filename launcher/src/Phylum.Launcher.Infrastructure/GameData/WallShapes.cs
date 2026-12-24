using System.Buffers.Binary;
using AssetData.Parser;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// The solid shapes of the levels, which the game keeps as cooked PhysX shapes. A group of the package is one level:
/// closed bodies, where each of them stands, and one mesh for the ground.
/// </summary>
internal sealed class WallShapes(GamePackage package)
{
    private const uint BodyType = 0x76E1259D;
    private const uint PlacementType = 0x2AE9952D;
    private const uint GroundType = 0x2699C284;
    private const int PatchSize = 16;  // Metres. The server looks at whole pieces first, so the ground comes in patches.

    private readonly ILookup<uint, DbpfEntry> _bodies = package.OfType(BodyType).ToLookup(entry => entry.Key.GroupId);
    private readonly ILookup<uint, DbpfEntry> _placements = package.OfType(PlacementType).ToLookup(entry => entry.Key.GroupId);
    private readonly ILookup<uint, DbpfEntry> _grounds = package.OfType(GroundType).ToLookup(entry => entry.Key.GroupId);

    /// <summary>
    /// The shapes of one level as the server reads them: "WALL", the number of pieces, then for each piece whether it is
    /// closed, its numbers of corners and triangles, the corners, and the triangles as corner numbers.
    /// </summary>
    public byte[] Of(uint level)
    {
        var pieces = new List<Piece>();
        if (_grounds[level].Any())
        {
            pieces.AddRange(Ground(package.Read(_grounds[level].Last())));
        }
        var bodies = _bodies[level].ToDictionary(entry => entry.Key.InstanceId, entry => Body(package.Read(entry)));
        foreach (var placement in _placements[level].Select(package.Read))
        {
            pieces.Add(Placed(bodies[BinaryPrimitives.ReadUInt32BigEndian(placement.AsSpan(4))], placement));
        }

        using var content = new MemoryStream();
        using var writer = new BinaryWriter(content);
        writer.Write("WALL"u8);
        writer.Write(pieces.Count);
        foreach (var piece in pieces)
        {
            piece.Write(writer);
        }
        return content.ToArray();
    }

    /// <summary>
    /// After "CVHL" and a version come the counts of corners and faces. The corners start 24 bytes after the counts, then
    /// there is one more number, then three one-byte corner numbers for each face.
    /// </summary>
    private static Piece Body(byte[] content)
    {
        var at = content.AsSpan().IndexOf("CVHL"u8) + 8;
        var corners = Corners(content, at + 24, BitConverter.ToInt32(content, at));
        var faces = new Triangle[BitConverter.ToInt32(content, at + 4)];
        at += 24 + 12 * corners.Length + 4;
        for (var i = 0; i < faces.Length; i++)
        {
            faces[i] = new Triangle(content[at + 3 * i], content[at + 3 * i + 1], content[at + 3 * i + 2]);
        }
        return new Piece(true, corners, faces);
    }

    /// <summary>
    /// The body where a placement puts it. The placement is big-endian: flags at +16, a scale if their lowest bit is set,
    /// then the turn and the position. The scale is in the body's corners already.
    /// </summary>
    private static Piece Placed(Piece body, byte[] placement)
    {
        var isScaled = (BinaryPrimitives.ReadUInt16BigEndian(placement.AsSpan(16)) & 1) != 0;
        var numbers = new double[12];
        for (var i = 0; i < numbers.Length; i++)
        {
            numbers[i] = BinaryPrimitives.ReadSingleBigEndian(placement.AsSpan((isScaled ? 22 : 18) + 4 * i));
        }
        var corners = body.Corners.Select(c => new Corner(Along(c, 0), Along(c, 1), Along(c, 2))).ToArray();
        return new Piece(true, corners, Outward(corners, body.Triangles));

        double Along(Corner corner, int axis) =>
            corner.X * numbers[axis] + corner.Y * numbers[3 + axis] + corner.Z * numbers[6 + axis] + numbers[9 + axis];
    }

    /// <summary>The triangles turned so that they run anticlockwise seen from outside.</summary>
    private static Triangle[] Outward(Corner[] corners, Triangle[] triangles)
    {
        var middle = new Corner(corners.Sum(c => c.X) / corners.Length, corners.Sum(c => c.Y) / corners.Length, corners.Sum(c => c.Z) / corners.Length);
        return [.. triangles.Select(triangle =>
        {
            var a = corners[triangle.A];
            var (u, v, away) = (corners[triangle.B] - a, corners[triangle.C] - a, a - middle);
            var side = (u.Y * v.Z - u.Z * v.Y) * away.X + (u.Z * v.X - u.X * v.Z) * away.Y + (u.X * v.Y - u.Y * v.X) * away.Z;
            return side >= 0 ? triangle : new Triangle(triangle.A, triangle.C, triangle.B);
        })];
    }

    /// <summary>The ground mesh, cut into patches: flags at +12, counts at +28, corners from +36, then the triangles.</summary>
    private static IEnumerable<Piece> Ground(byte[] content)
    {
        var flags = BitConverter.ToUInt32(content, 12);
        var corners = Corners(content, 36, BitConverter.ToInt32(content, 28));
        var at = 36 + 12 * corners.Length;
        Func<int, int> number = (flags & 8) != 0 ? i => content[at + i]
            : (flags & 16) != 0 ? i => BitConverter.ToUInt16(content, at + 2 * i)
            : i => BitConverter.ToInt32(content, at + 4 * i);

        return Enumerable.Range(0, BitConverter.ToInt32(content, 32))
            .Select(i => new Triangle(number(3 * i), number(3 * i + 1), number(3 * i + 2)))
            .GroupBy(t => (PatchOf(corners[t.A].X + corners[t.B].X + corners[t.C].X), PatchOf(corners[t.A].Y + corners[t.B].Y + corners[t.C].Y)))
            .Select(patch =>
            {
                int[] used = [.. patch.SelectMany(t => (int[])[t.A, t.B, t.C]).Distinct().Order()];
                var place = used.Index().ToDictionary(corner => corner.Item, corner => corner.Index);
                return new Piece(false, [.. used.Select(i => corners[i])], [.. patch.Select(t => new Triangle(place[t.A], place[t.B], place[t.C]))]);
            });

        static int PatchOf(double sumOfThree) => (int)Math.Floor(sumOfThree / 3 / PatchSize);
    }

    private static Corner[] Corners(byte[] content, int at, int count)
    {
        var corners = new Corner[count];
        for (var i = 0; i < count; i++)
        {
            corners[i] = new Corner(BitConverter.ToSingle(content, at + 12 * i), BitConverter.ToSingle(content, at + 12 * i + 4), BitConverter.ToSingle(content, at + 12 * i + 8));
        }
        return corners;
    }

    private readonly record struct Corner(double X, double Y, double Z)
    {
        public static Corner operator -(Corner a, Corner b) => new(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
    }

    private readonly record struct Triangle(int A, int B, int C);

    private sealed record Piece(bool IsClosed, Corner[] Corners, Triangle[] Triangles)
    {
        public void Write(BinaryWriter writer)
        {
            writer.Write(IsClosed ? 1 : 0);
            writer.Write(Corners.Length);
            writer.Write(Triangles.Length);
            foreach (var (x, y, z) in Corners)
            {
                writer.Write((float)x);
                writer.Write((float)y);
                writer.Write((float)z);
            }
            foreach (var (a, b, c) in Triangles)
            {
                writer.Write(checked((ushort)a));
                writer.Write(checked((ushort)b));
                writer.Write(checked((ushort)c));
            }
        }
    }
}
