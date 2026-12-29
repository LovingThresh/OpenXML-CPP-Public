"""Independent bounds examples plus the real Word paragraph schema."""
import json
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from codegen.models import OfficeVersion, Particle, SchemaType, TypedQName
from codegen.validation_generator import extract_cardinalities, extract_versioned_particles

NS = "urn:particle-test"


def schema(particle):
    return SchemaType(name=TypedQName.parse("t:CT_Parent/t:parent"),
                      particle=Particle.from_dict(particle))


def element(name="item", **kwargs):
    return {"Name": f"t:CT_Item/t:{name}", **kwargs}


class ParticleBoundsTest(unittest.TestCase):
    def bounds(self, particle, name="item", version=OfficeVersion.Office2007):
        rows = [r for r in extract_versioned_particles(schema(particle), NS)
                if r.child_local_name == name and r.min_version <= version]
        self.assertTrue(rows)
        row = max(rows, key=lambda r: list(OfficeVersion).index(r.min_version))
        return row.min_occurs, row.max_occurs

    def test_unbounded_group_propagates_through_finite_sequence(self):
        self.assertEqual(self.bounds({"Kind": "Group", "Occurs": [{}], "Items": [
            {"Kind": "Sequence", "Items": [element()]}]}), (0, -1))

    def test_finite_nested_repetitions_multiply(self):
        self.assertEqual(self.bounds({"Kind": "Sequence", "Occurs": [{"Min": 2, "Max": 3}],
            "Items": [element(Occurs=[{"Min": 2, "Max": 4}])]}), (4, 12))

    def test_choice_does_not_require_each_alternative(self):
        self.assertEqual(self.bounds({"Kind": "Choice", "Items": [element(), element("other")]}), (0, 1))

    def test_sequence_adds_repeated_member_bounds(self):
        self.assertEqual(self.bounds({"Kind": "Sequence", "Items": [element(), element()]}), (2, 2))

    def test_choice_uses_largest_alternative_not_sum(self):
        self.assertEqual(self.bounds({"Kind": "Choice", "Items": [
            element(), element(Occurs=[{"Min": 1, "Max": 3}])]}), (1, 3))

    def test_versioned_group_changes_descendant_bound(self):
        p = {"Kind": "Group", "Occurs": [{"Min": 1, "Max": 1},
             {"Min": 1, "Max": 3, "Version": "Office2013"}], "Items": [element()]}
        self.assertEqual(self.bounds(p), (1, 1))
        self.assertEqual(self.bounds(p, version=OfficeVersion.Office2013), (1, 3))

    def test_future_group_does_not_make_child_available_early(self):
        p = {"Kind": "Group", "InitialVersion": "Office2013", "Items": [element()]}
        rows = extract_versioned_particles(schema(p), NS)
        self.assertTrue(rows)
        self.assertTrue(all(r.min_version == OfficeVersion.Office2013 for r in rows))

    def test_explicit_empty_occurs_means_zero_to_unbounded(self):
        self.assertEqual(self.bounds(element(Occurs=[{}])), (0, -1))
        self.assertEqual(self.bounds(element()), (1, 1))

    def test_word_paragraph_has_unbounded_runs_and_optional_properties(self):
        path = ROOT / "data/schemas/schemas_openxmlformats_org_wordprocessingml_2006_main.json"
        data = json.loads(path.read_text(encoding="utf-8"))
        paragraph = SchemaType.from_dict(next(t for t in data["Types"] if t.get("ClassName") == "Paragraph"))
        for extract in (extract_cardinalities, extract_versioned_particles):
            rows = extract(paragraph, data["TargetNamespace"])
            runs = [r for r in rows if r.child_local_name == "r"]
            self.assertTrue(runs)
            self.assertTrue(all(r.max_occurs == -1 for r in runs))
            self.assertTrue(all(r.min_occurs == 0 for r in rows if r.child_local_name == "pPr"))


if __name__ == "__main__":
    unittest.main()
