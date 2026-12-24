"""Write into the server's AI definition XML what the installer's recap_parser garbles there.

- aggroType: stray memory in some files and 0 in others. The binary holds 0 (fights) or 2 (never does: breakable
  scenery, obelisks, hazards).
- The graph of phases and conditions, and the abilities for passive, opening and death. The parser loses its place
  in a definition with more than one phase, so the Verdanth boss had no passive, no opening, no death, and never
  devoured his spawns. In all others it writes pointers for the graph's outputs.
- The conditions' property types, which it prints as a GUID that begins with the type.

Run again after the installer has rebuilt serverdata:
  python scripts/ai_definitions.py --game "<Darkspore folder>" [--package P] [--serverdata DIR]
"""
import argparse
import os
import re
import struct
import sys
from xml.sax.saxutils import escape

from phase_gambits import DEFAULT_GAME, Cursor, fnv, payloads_of

AI_DEFINITION_TYPE = 0xEEEB0E31
HEADER_SIZE = 640
NODE_SIZE = 28
AGGRO_TYPE_OFFSET = 120
# Where the header refers to an ability's name; the names follow the nodes in this order.
ABILITIES = {
    20: "deathAbility",
    36: "deathCondition",
    52: "firstAggroAbility",
    68: "firstAggroAbility2",
    84: "firstAlertAbility",
    100: "subsequentAggroAbility",
    116: "passiveAbility",
}
GRAPH = re.compile(r"<cAINode>.*?</cAINode>", re.S)
GUID_TYPE = re.compile(r"<type>([0-9a-fA-F]{8})-[0-9a-fA-F-]+</type>")


def decode(payload):
    cursor = Cursor(payload)
    cursor.reserve(1, HEADER_SIZE)
    count = struct.unpack_from("<I", payload, 4)[0]
    start = cursor.reserve(count, NODE_SIZE)
    nodes = []
    for index in range(count):
        base = start + index * NODE_SIZE
        node = {"phase": cursor.reference(base), "condition": cursor.reference(base + 4)}
        node["x"], node["y"] = struct.unpack_from("<ii", payload, base + 12)
        outputs = struct.unpack_from("<I", payload, base + 24)[0]
        node["outputs"] = struct.unpack_from(f"<{outputs}i", payload, cursor.reserve(outputs, 4))
        nodes.append(node)
    return {
        "aggroType": struct.unpack_from("<I", payload, AGGRO_TYPE_OFFSET)[0],
        "nodes": nodes,
        "abilities": {tag: cursor.reference(offset) for offset, tag in ABILITIES.items()},
    }


def graph_xml(nodes):
    lines = ["<cAINode>"]
    for node in nodes:
        lines.append("\t\t<entry>")
        for tag, name in (("mpPhaseData", node["phase"]), ("mpConditionData", node["condition"])):
            if name:
                lines.append(f"\t\t\t<{tag}>{escape(name)}</{tag}>")
        lines.append(f"\t\t\t<nodeX>{node['x']}</nodeX>")
        lines.append(f"\t\t\t<nodeY>{node['y']}</nodeY>")
        lines.append("\t\t\t<output>")
        lines += [f"\t\t\t\t<entry>{output}</entry>" for output in node["outputs"]]
        lines.append("\t\t\t</output>")
        lines.append("\t\t</entry>")
    lines.append("\t</cAINode>")
    return "\n".join(lines)


def with_field(text, tag, value):
    """The text with the field set, put after the graph if the installer left it out."""
    field = f"<{tag}>{escape(str(value))}</{tag}>"
    text, found = re.subn(rf"<{tag}>[^<]*</{tag}>|<{tag} ?/>", lambda _: field, text)
    return text if found else text.replace("</cAINode>", f"</cAINode>\n\t{field}", 1)


def mended(text, definition):
    text = GRAPH.sub(lambda _: graph_xml(definition["nodes"]), text)
    text = with_field(text, "aggroType", definition["aggroType"])
    for tag, name in definition["abilities"].items():
        if name:
            text = with_field(text, tag, name)
    return text


def rewrite(path, change):
    """Whether the change altered the file."""
    with open(path, encoding="utf-8", newline="") as handle:
        before = handle.read()
    after = change(before)
    if after != before:
        with open(path, "w", encoding="utf-8", newline="") as handle:
            handle.write(after)
    return after != before


def files_of(folder, extension):
    """(name without extension, path) of every asset of a kind."""
    for file in sorted(os.listdir(folder)):
        if file.endswith(extension):
            yield file[:-len(extension)], os.path.join(folder, file)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--package", help="default: <game>/Data/AssetData_Binary.package")
    parser.add_argument("--serverdata", help="default: <game>/DarksporeBin/Server/data/serverdata")
    arguments = parser.parse_args()
    package = arguments.package or os.path.join(arguments.game, "Data", "AssetData_Binary.package")
    folder = arguments.serverdata or os.path.join(arguments.game, "DarksporeBin", "Server", "data", "serverdata")

    payloads = payloads_of(package, AI_DEFINITION_TYPE)
    changed = missing = 0
    for name, path in files_of(os.path.join(folder, "aidefinition"), ".AIDefinition.xml"):
        payload = payloads.get(int(name, 16) if name.lower().startswith("0x") else fnv(name))
        if payload is None:
            missing += 1
            print(f"no binary AI definition for {name}", file=sys.stderr)
            continue
        definition = decode(payload)
        changed += rewrite(path, lambda text: mended(text, definition))
    conditions = sum(rewrite(path, lambda text: GUID_TYPE.sub(r"<type>0x\1</type>", text))
                     for _, path in files_of(os.path.join(folder, "condition"), ".Condition.xml"))
    print(f"{changed} AI definitions and {conditions} conditions repaired, {missing} skipped")


if __name__ == "__main__":
    main()
