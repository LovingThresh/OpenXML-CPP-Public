"""Compile unambiguous schema constraints for the event validator."""
import collections
import json
from pathlib import Path
import sys

SCALARS = {"Int32Value": "Signed", "UInt32Value": "Unsigned", "ByteValue": "Byte",
           "BooleanValue": "Boolean", "Int64Value": "Long", "UInt64Value": "ULong",
           "UInt16Value": "ShortUnsigned", "Int16Value": "ShortSigned", "DoubleValue": "Real"}


def generate(data):
    ns = {v["Prefix"]: v["Uri"] for v in json.loads((data/"namespaces.json").read_text(encoding="utf8"))}

    def expanded(qname):
        prefix, _, name = qname.partition(":")
        if not name or prefix not in ns:
            return ""
        return ns[prefix] + "\x1f" + name if prefix else name

    groups = collections.defaultdict(list)
    for path in sorted((data/"schemas").glob("*.json")):
        schema = json.loads(path.read_text(encoding="utf8"))
        types = schema.get("Types", [])
        bases = {t.get("ClassName"): t for t in types}
        enums = {e.get("Name"): [f["Value"] for f in e.get("Facets", [])] for e in schema.get("Enums", [])}
        for t in types:
            key = expanded(t["Name"].partition("/")[2])
            if not key:
                continue
            rules = set()
            parent = t
            seen = set()
            while parent and id(parent) not in seen:
                seen.add(id(parent))
                for attr in parent.get("Attributes", []):
                    name = expanded(attr["QName"])
                    if not name:
                        continue
                    validators = attr.get("Validators", [])
                    required = any(v["Name"] == "RequiredValidator" and "Version" not in v for v in validators)
                    field = attr["Type"]
                    values = enums.get(field.rstrip(">").split(".")[-1], []) if field.startswith("EnumValue<") else []
                    kind = "Enum" if values and all("|" not in v for v in values) else SCALARS.get(field, "Any")
                    facets = "|".join(values) if kind == "Enum" else ""
                    # A versioned or union arm is not a standalone constraint.
                    # List validators apply to individual tokens, not the whole value.
                    checks = [v for v in validators if v["Name"] != "RequiredValidator"]
                    if field == "StringValue" and len(checks) == 1 and checks[0]["Name"] == "StringValidator" \
                            and "Version" not in checks[0] and "UnionId" not in checks[0]:
                        for arg in checks[0].get("Arguments", []):
                            if arg.get("Name") == "Pattern" and arg.get("Value"):
                                kind, facets = "Pattern", arg["Value"]
                    if kind != "Any" or required:
                        rules.add((name, kind, required, facets, 0))
                parent = bases.get(parent.get("BaseClass"))
            particle = t.get("Particle", {})
            children = particle.get("Items", [])
            if particle.get("Kind") == "Sequence" and not particle.get("Occurs") and len(children) <= 64 and all(
                    "Name" in c and "Version" not in c for c in children):
                names = [expanded(c["Name"].partition("/")[2]) for c in children]
                if len(set(names)) == len(names) and all(names):
                    for i, (c, name) in enumerate(zip(children, names)):
                        occurs = c.get("Occurs", [{"Min": 1, "Max": 1}])[0]
                        rules.add((name, "Single" if occurs.get("Max") == 1 else "Repeated",
                                   occurs.get("Min", 0) > 0, "", i))
            groups[key].append(rules)
    # Multiple types may share a QName. Only enforce their common constraints
    # without a parent discriminator. Leave extensions and open choices opaque.
    def literal(s):
        return json.dumps(s, ensure_ascii=False).replace("\\u001f", "\\037")
    yield "// Generated from the versioned Open XML schema data."
    for element, variants in sorted(groups.items()):
        for name, kind, needed, values, pos in sorted(set.intersection(*variants)):
            yield (f'{{{literal(element)}, {literal(name)}, RuleKind::{kind}, '
                   f'{str(needed).lower()}, {literal(values)}, {pos}}},')


if __name__ == "__main__":
    target = Path(sys.argv[1])
    source = Path(__file__).resolve().parents[1]/"data"
    content = "\n".join(generate(source)) + "\n"
    if not target.exists() or target.read_text(encoding="utf8") != content:
        target.write_text(content, encoding="utf8")
