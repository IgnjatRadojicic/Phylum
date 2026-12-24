using AssetData.Parser.Model;
using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Launcher.Infrastructure.Tests.GameData;

/// <summary>The server reads these files as they are, so their form matters down to the names.</summary>
public sealed class ServerXmlTests
{
    [Fact]
    public void Writes_every_sort_of_value_as_the_server_reads_it()
    {
        var levels = new ArrayValue { Name = "levels" };
        levels.Add(new NumberValue { Value = 7 });
        var part = new StructValue { Name = "part", TypeName = "Part" };
        part.Add(new VectorValue { Name = "place", X = 1, Y = -2.5f, Z = 0 });
        var parts = new ArrayValue { Name = "parts" };
        parts.Add(part);

        Assert.Equal("""
            <?xml version="1.0"?>
            <thing>
            	<name>Salt &amp; &lt;Pepper></name>
            	<weight>0.33333</weight>
            	<isBig>true</isBig>
            	<shape>3</shape>
            	<levels>
            		<entry>
            			<entry>7</entry>
            		</entry>
            	</levels>
            	<parts>
            		<entry>
            			<place>
            				<x>1.00000</x>
            				<y>-2.50000</y>
            				<z>0.00000</z>
            			</place>
            		</entry>
            	</parts>
            	<nothing />
            </thing>

            """, ServerXml.Write("Thing", Struct("Thing",
            new StringValue { Name = "name", Value = "Salt & <Pepper>" },
            new StringValue { Name = "unset" },
            new NullValue { Name = "missing" },
            new NumberValue { Name = "weight", Value = 1 / 3d, OriginalType = NumericType.Float },
            new BoolValue { Name = "isBig", Value = true },
            new EnumValue { Name = "shape", RawValue = 3, ResolvedName = "Box" },
            levels,
            parts,
            new ArrayValue { Name = "nothing" })), ignoreLineEndingDifferences: true);
    }

    [Fact]
    public void Uses_the_names_that_the_server_expects()
    {
        // On the server, specialAbility1 is the hero's basic attack
        Assert.Contains("\t<specialAbility1>Bite</specialAbility1>", Write("PlayerClass", new StringValue { Name = "basicAbility", Value = "Bite" }), StringComparison.Ordinal);
        Assert.Contains("\t<assetId>0xAAEC487F</assetId>", Write("Noun", new NumberValue { Name = "assetId", Value = 0xAAEC487F }), StringComparison.Ordinal);
        Assert.Contains("\t<gambitSource>binary</gambitSource>", Write("Phase"), StringComparison.Ordinal);

        var outputs = new ArrayValue { Name = "output" };
        outputs.Add(new NumberValue { Value = 1 });
        Assert.Contains("\t<output>\n\t\t<entry>1</entry>\n\t</output>", Write("cAINode", outputs), StringComparison.Ordinal);
        Assert.Contains("\t<conditionProps>\n\t\t<cAssetPropertyList />\n\t</conditionProps>",
            Write("Condition", new StructValue { Name = "conditionProps", TypeName = "cAssetPropertyList" }), StringComparison.Ordinal);
    }

    private static string Write(string type, params AssetValue[] fields) => ServerXml.Write(type, Struct(type, fields));

    private static StructValue Struct(string type, params AssetValue[] fields)
    {
        var asset = new StructValue { TypeName = type };
        foreach (var field in fields)
        {
            asset.Add(field);
        }
        return asset;
    }
}
