using System.Globalization;
using System.Text;
using AssetData.Parser.Model;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// Writes an asset as the server reads it. The form is that of ReCap's old parser: what is not set is left out, and
/// every item of a list is an "entry".
/// </summary>
internal static class ServerXml
{
    public static string Write(string kind, StructValue asset)
    {
        var text = new StringBuilder("<?xml version=\"1.0\"?>\n");
        // The server looks for the kind in small letters
        WriteElement(text, kind.ToLowerInvariant(), 0, () =>
        {
            WriteFields(text, asset, 1);
            if (asset.TypeName == "Phase")
            {
                // Tells the server that the gambits are here, which the old parser left out
                WriteText(text, "gambitSource", "binary", 1);
            }
        });
        return text.ToString();
    }

    private static void WriteFields(StringBuilder text, StructValue part, int depth)
    {
        foreach (var field in part.Children)
        {
            WriteInside(ServerNames.Of(part.TypeName, field.Name), depth);

            void WriteInside(string name, int level)
            {
                if (name.Split('/', 2) is [var outer, var inner])
                {
                    WriteElement(text, outer, level, () => WriteInside(inner, level + 1));
                }
                else if (field is NumberValue single && ServerNames.IsHexadecimal(part.TypeName, field.Name))
                {
                    WriteText(text, name, $"0x{(ulong)single.Value:X}", level);
                }
                else if (field is ArrayValue numbers && ServerNames.IsPlainList(part.TypeName, field.Name))
                {
                    WriteElement(text, name, level, () =>
                    {
                        foreach (var number in numbers.Items.Cast<NumberValue>())
                        {
                            WriteText(text, "entry", number.OriginalType == NumericType.UInt64 ? $"0x{(ulong)number.Value:X16}" : $"{number.Value:0}", level + 1);
                        }
                    });
                }
                else
                {
                    WriteValue(text, name, field, level);
                }
            }
        }
    }

    private static void WriteValue(StringBuilder text, string name, AssetValue value, int depth)
    {
        switch (value)
        {
            case StructValue part:
                WriteElement(text, name, depth, () => WriteFields(text, part, depth + 1));
                break;
            case ArrayValue list:
                WriteElement(text, name, depth, () =>
                {
                    foreach (var item in list.Items)
                    {
                        if (item is StructValue)
                        {
                            WriteValue(text, "entry", item, depth + 1);
                        }
                        else
                        {
                            WriteElement(text, "entry", depth + 1, () => WriteValue(text, "entry", item, depth + 2));
                        }
                    }
                });
                break;
            case VectorValue vector:
                WriteElement(text, name, depth, () =>
                {
                    WriteText(text, "x", Number(vector.X), depth + 1);
                    WriteText(text, "y", Number(vector.Y), depth + 1);
                    if (vector.ComponentCount > 2)
                    {
                        WriteText(text, "z", Number(vector.Z), depth + 1);
                    }
                    if (vector.ComponentCount > 3)
                    {
                        WriteText(text, "w", Number(vector.W), depth + 1);
                    }
                });
                break;
            case LocalizedStringValue localized:
                WriteElement(text, name, depth, () =>
                {
                    WriteText(text, "text", localized.PrimaryValue, depth + 1);
                    WriteText(text, "id", localized.SecondaryValue, depth + 1);
                });
                break;
            case StringValue words:
                WriteText(text, name, words.Value, depth);
                break;
            case NumberValue { OriginalType: NumericType.Float } number:
                WriteText(text, name, Number(number.Value), depth);
                break;
            case NumberValue number:
                WriteText(text, name, number.Value.ToString("0", CultureInfo.InvariantCulture), depth);
                break;
            case EnumValue choice:
                WriteText(text, name, choice.RawValue.ToString(CultureInfo.InvariantCulture), depth);
                break;
            case BoolValue flag:
                WriteText(text, name, flag.Value ? "true" : "false", depth);
                break;
        }
    }

    private static void WriteElement(StringBuilder text, string name, int depth, Action writeContent)
    {
        text.Append('\t', depth).Append('<').Append(name);
        var afterName = text.Length;
        text.Append(">\n");
        var empty = text.Length;
        writeContent();
        if (text.Length == empty)
        {
            text.Length = afterName;
            text.Append(" />\n");
            return;
        }
        text.Append('\t', depth).Append("</").Append(name).Append(">\n");
    }

    private static void WriteText(StringBuilder text, string name, string value, int depth)
    {
        if (value.Length > 0)
        {
            var escaped = value.Replace("&", "&amp;", StringComparison.Ordinal).Replace("<", "&lt;", StringComparison.Ordinal);
            text.Append('\t', depth).Append('<').Append(name).Append('>').Append(escaped).Append("</").Append(name).Append(">\n");
        }
    }

    private static string Number(double value) => value.ToString("F5", CultureInfo.InvariantCulture);
}
