#!/usr/bin/env python3
"""Deterministic importer tests against the real fixed source checkout."""

from __future__ import annotations

import copy
import os
from pathlib import Path
import unittest

import import_definitions as importer


class DefinitionImportTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.source = Path(os.environ.get("SPIRIT_CODEX_SOURCE", "Z:/WSW/spirit-codex"))
        if not (cls.source / ".git").exists():
            raise unittest.SkipTest("fixed source checkout is unavailable; set SPIRIT_CODEX_SOURCE")
        cls.documents, cls.metadata = importer.build_import(cls.source)

    def test_real_baseline_counts_and_digest_are_deterministic(self) -> None:
        documents_again, metadata_again = importer.build_import(self.source)
        self.assertEqual(self.metadata, metadata_again)
        self.assertEqual(
            importer.generate_cpp(self.documents, self.metadata),
            importer.generate_cpp(documents_again, metadata_again),
        )
        self.assertEqual(self.metadata["source_commit"], importer.BASELINE_COMMIT)
        self.assertEqual(
            self.metadata["counts"],
            {"curves": 8, "characters": 4, "equipment_fixtures": 11, "suits": 2, "ascension_phases": 7},
        )

    def test_checked_in_outputs_match_real_source(self) -> None:
        root = Path(__file__).resolve().parents[3]
        generated = root / "Source/UESpiritCodex/Private/Data/Definitions/SCProgressionDefinitions.generated.cpp"
        manifest = root / "Tools/Migration/Definitions/import_manifest.json"
        self.assertEqual(generated.read_text(encoding="utf-8"), importer.generate_cpp(self.documents, self.metadata))
        self.assertEqual(manifest.read_text(encoding="utf-8"), __import__("json").dumps(self.metadata, ensure_ascii=False, indent=2) + "\n")
        self.assertNotIn(str(self.source), generated.read_text(encoding="utf-8"))

    def test_duplicate_curve_is_rejected_with_source_location(self) -> None:
        changed = copy.deepcopy(self.documents)
        path = "data/data_assets/progression/exp_curves.json"
        changed[path]["curves"].append(copy.deepcopy(changed[path]["curves"][0]))
        with self.assertRaisesRegex(importer.DefinitionError, r"exp_curves\.json.*duplicate curve key"):
            importer.validate_documents(changed)

    def test_dangling_character_curve_is_rejected(self) -> None:
        changed = copy.deepcopy(self.documents)
        path = "data/data_assets/progression/character_templates.json"
        changed[path]["characters"][0]["exp_curve_key"] = "Exp.DoesNotExist"
        with self.assertRaisesRegex(importer.DefinitionError, r"CH_0003.*dangling reference"):
            importer.validate_documents(changed)

    def test_equipment_primary_sub_overlap_is_rejected(self) -> None:
        changed = copy.deepcopy(self.documents)
        path = "data/data_assets/progression/equipment_instances.json"
        item = changed[path]["equipment"][0]
        overlap = item["primary_stats"][0]
        item["sub_stats"][overlap] = item["sub_stats"].pop(next(iter(item["sub_stats"])))
        with self.assertRaisesRegex(importer.DefinitionError, r"EQ_CH1_MASS.*primary overlap"):
            importer.validate_documents(changed)

    def test_non_monotonic_cumulative_curve_is_rejected(self) -> None:
        changed = copy.deepcopy(self.documents)
        path = "data/data_assets/progression/exp_curves.json"
        curve = changed[path]["curves"][0]
        curve["curve_type"] = "Cumulative"
        curve["points"] = {"1": 10, "20": 5, "40": 8000, "60": 40000, "80": 160000, "100": 480000, "120": 1200000}
        with self.assertRaisesRegex(importer.DefinitionError, r"Exp\.Output.*not monotonic"):
            importer.validate_documents(changed)

    def test_conditional_suit_cannot_be_silently_dropped(self) -> None:
        changed = copy.deepcopy(self.documents)
        path = "data/data_assets/progression/suit_defs.json"
        changed[path]["suit_defs"][0]["effects_by_piece_count"]["2"]["growth_conditions"] = [
            {"type": "CharacterDefinitionId", "character_ids": ["CH_0001"]}
        ]
        with self.assertRaisesRegex(importer.DefinitionError, r"conditional suits require a later importer schema"):
            importer.validate_documents(changed)


if __name__ == "__main__":
    unittest.main()
