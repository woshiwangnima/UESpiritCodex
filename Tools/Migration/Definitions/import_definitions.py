#!/usr/bin/env python3
"""Validate the fixed Godot JSON baseline and emit UE runtime definitions.

Development-only; Python standard library is the sole dependency. The generated C++
contains no absolute paths and the UE runtime does not parse JSON or read the source tree.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from typing import Any, Iterable, Mapping

BASELINE_COMMIT = "987c87d5a0298ba64bef40f56f95c486b1f2f1ea"
SCHEMA_VERSION = 1
BASIC_STATS = ("HP", "PATK", "MATK", "PDEF", "MDEF", "SPD")
SLOTS = ("Mass", "Time", "Space", "Qi", "Spirit", "Thought", "Action", "Momentum")
TIERS = ("Low", "Medium", "High")
SOURCE_FILES = (
    "data/data_assets/progression/exp_curves.json",
    "data/data_assets/progression/equip_curves.json",
    "data/data_assets/progression/character_templates.json",
    "data/data_assets/progression/equipment_instances.json",
    "data/data_assets/progression/suit_defs.json",
    "data/data_assets/progression/ascension_phases.json",
    "data/data_assets/progression/aptitude_roll.json",
    "data/data_assets/progression/effort_config.json",
    "data/data_assets/progression/progression_config.json",
    "data/data_tables/equipment_table.json",
    "data/data_tables/nature_table.json",
)


class DefinitionError(ValueError):
    pass


def issue(path: str, record: str, field: str, message: str) -> DefinitionError:
    return DefinitionError(f"{path} [{record}].{field}: {message}")


def require_object(value: Any, path: str, record: str, field: str) -> dict[str, Any]:
    if not isinstance(value, dict):
        raise issue(path, record, field, "expected an object")
    return value


def require_array(value: Any, path: str, record: str, field: str) -> list[Any]:
    if not isinstance(value, list):
        raise issue(path, record, field, "expected an array")
    return value


def require_string(value: Any, path: str, record: str, field: str, *, allow_empty: bool = False) -> str:
    if not isinstance(value, str) or (not allow_empty and not value.strip()):
        raise issue(path, record, field, "expected a non-empty string" if not allow_empty else "expected a string")
    return value


def require_int(value: Any, path: str, record: str, field: str, minimum: int | None = None) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise issue(path, record, field, "expected an integer")
    if minimum is not None and value < minimum:
        raise issue(path, record, field, f"must be >= {minimum}")
    return value


def require_number(value: Any, path: str, record: str, field: str, minimum: float | None = None) -> float:
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
        raise issue(path, record, field, "expected a finite number")
    result = float(value)
    if minimum is not None and result < minimum:
        raise issue(path, record, field, f"must be >= {minimum}")
    return result


def require_bool(value: Any, path: str, record: str, field: str) -> bool:
    if not isinstance(value, bool):
        raise issue(path, record, field, "expected a boolean")
    return value


def no_duplicate_keys(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise DefinitionError(f"duplicate JSON object key: {key}")
        result[key] = value
    return result


def reject_constant(value: str) -> None:
    raise DefinitionError(f"non-finite JSON number: {value}")


def source_revision(source: Path) -> str:
    try:
        completed = subprocess.run(
            ["git", "-C", str(source), "rev-parse", "HEAD"],
            check=True,
            capture_output=True,
            text=True,
            encoding="utf-8",
        )
    except (OSError, subprocess.CalledProcessError) as exc:
        raise DefinitionError(f"cannot resolve source git revision: {exc}") from exc
    return completed.stdout.strip()


def load_documents(source: Path) -> tuple[dict[str, Any], dict[str, Any]]:
    documents: dict[str, Any] = {}
    hashes: dict[str, str] = {}
    for relative in SOURCE_FILES:
        path = source / relative
        try:
            raw = path.read_bytes()
        except OSError as exc:
            raise DefinitionError(f"{relative}: cannot read source file: {exc}") from exc
        hashes[relative] = hashlib.sha256(raw).hexdigest()
        try:
            document = json.loads(
                raw.decode("utf-8-sig"),
                object_pairs_hook=no_duplicate_keys,
                parse_constant=reject_constant,
            )
        except (UnicodeError, json.JSONDecodeError, DefinitionError) as exc:
            raise DefinitionError(f"{relative}: invalid JSON: {exc}") from exc
        documents[relative] = require_object(document, relative, "document", "$")
        if "version" in documents[relative]:
            version = require_int(documents[relative]["version"], relative, "document", "version")
            if version != SCHEMA_VERSION:
                raise issue(relative, "document", "version", f"unsupported schema {version}")
        elif not relative.startswith("data/data_tables/"):
            raise issue(relative, "document", "version", "version is required for progression assets")
    return documents, hashes


def round_half_away(value: float) -> int:
    return math.floor(value + 0.5) if value >= 0 else -math.floor(-value + 0.5)


def evaluate_curve(points: Mapping[int, float], level: int) -> int:
    levels = sorted(points)
    if level <= levels[0]:
        return round_half_away(points[levels[0]])
    if level >= levels[-1]:
        return round_half_away(points[levels[-1]])
    for left, right in zip(levels, levels[1:]):
        if left <= level <= right:
            alpha = (level - left) / (right - left)
            return round_half_away(points[left] + (points[right] - points[left]) * alpha)
    raise AssertionError("unreachable curve interval")


def validate_documents(documents: Mapping[str, Any]) -> dict[str, int]:
    curves: dict[str, tuple[str, dict[str, Any]]] = {}
    for relative in SOURCE_FILES[:2]:
        entries = require_array(documents[relative].get("curves"), relative, "document", "curves")
        for index, raw in enumerate(entries):
            record = f"curves[{index}]"
            curve = require_object(raw, relative, record, "$")
            key = require_string(curve.get("curve_key"), relative, record, "curve_key").strip()
            if key in curves:
                raise issue(relative, key, "curve_key", "duplicate curve key")
            curve_type = require_string(curve.get("curve_type"), relative, key, "curve_type")
            if curve_type not in ("PerLevel", "Cumulative"):
                raise issue(relative, key, "curve_type", f"unknown type {curve_type}")
            minimum = require_int(curve.get("min_level"), relative, key, "min_level")
            maximum = require_int(curve.get("max_level"), relative, key, "max_level")
            if minimum > maximum or maximum - minimum + 1 > 100000:
                raise issue(relative, key, "min_level/max_level", "invalid or excessive level span")
            raw_points = require_object(curve.get("points"), relative, key, "points")
            if not raw_points:
                raise issue(relative, key, "points", "must not be empty")
            points: dict[int, float] = {}
            for raw_level, raw_value in raw_points.items():
                try:
                    level = int(raw_level)
                except ValueError as exc:
                    raise issue(relative, key, f"points.{raw_level}", "level key is not an integer") from exc
                if str(level) != raw_level.strip() or level in points:
                    raise issue(relative, key, f"points.{raw_level}", "non-canonical or duplicate level")
                value = require_number(raw_value, relative, key, f"points.{raw_level}")
                if curve_type == "PerLevel" and value < 0:
                    raise issue(relative, key, f"points.{raw_level}", "PerLevel value must be non-negative")
                points[level] = value
            cumulative: list[int] = []
            if curve_type == "PerLevel":
                cumulative = [0]
                for level in range(minimum, maximum):
                    value = evaluate_curve(points, level)
                    if value < 0:
                        raise issue(relative, key, "points", f"negative interpolated value at level {level}")
                    cumulative.append(cumulative[-1] + value)
            else:
                cumulative = [evaluate_curve(points, level) for level in range(minimum, maximum + 1)]
            if any(right < left for left, right in zip(cumulative, cumulative[1:])):
                raise issue(relative, key, "points", "cumulative experience is not monotonic")
            curves[key] = (relative, curve)

    template_path = "data/data_assets/progression/character_templates.json"
    templates = require_array(documents[template_path].get("characters"), template_path, "document", "characters")
    template_ids: set[str] = set()
    highest_ascension = 0
    ascension_path = "data/data_assets/progression/ascension_phases.json"
    interval = require_int(documents[ascension_path].get("interval"), ascension_path, "document", "interval", 1)
    for index, raw in enumerate(templates):
        record = f"characters[{index}]"
        template = require_object(raw, template_path, record, "$")
        character_id = require_string(template.get("character_id"), template_path, record, "character_id")
        if character_id in template_ids:
            raise issue(template_path, character_id, "character_id", "duplicate character ID")
        template_ids.add(character_id)
        curve_key = require_string(template.get("exp_curve_key"), template_path, character_id, "exp_curve_key")
        if curve_key not in curves:
            raise issue(template_path, character_id, "exp_curve_key", f"dangling reference {curve_key}")
        maximum = require_int(template.get("max_level"), template_path, character_id, "max_level", 1)
        curve = curves[curve_key][1]
        if maximum < curve["min_level"] or maximum > curve["max_level"]:
            raise issue(template_path, character_id, "max_level", "outside referenced curve")
        for field in ("base_stats", "stat_growth_per_level"):
            stats = require_object(template.get(field), template_path, character_id, field)
            for stat in BASIC_STATS:
                require_number(stats.get(stat), template_path, character_id, f"{field}.{stat}")
        require_object(template.get("advanced_stats"), template_path, character_id, "advanced_stats")
        highest_ascension = max(highest_ascension, maximum // interval)

    equipment_path = "data/data_tables/equipment_table.json"
    equipment_table = documents[equipment_path]
    quality_defs = require_object(equipment_table.get("quality_defs"), equipment_path, "document", "quality_defs")
    qualities: dict[int, dict[str, Any]] = {}
    for raw_quality, raw in quality_defs.items():
        try:
            quality = int(raw_quality)
        except ValueError as exc:
            raise issue(equipment_path, raw_quality, "quality_defs", "quality key is not an integer") from exc
        if str(quality) != raw_quality or quality in qualities:
            raise issue(equipment_path, raw_quality, "quality_defs", "non-canonical or duplicate quality")
        definition = require_object(raw, equipment_path, raw_quality, "quality_defs")
        if require_int(definition.get("star"), equipment_path, raw_quality, "star") != quality:
            raise issue(equipment_path, raw_quality, "star", "does not match quality key")
        curve_key = require_string(definition.get("curve_key"), equipment_path, raw_quality, "curve_key")
        if curve_key not in curves:
            raise issue(equipment_path, raw_quality, "curve_key", f"dangling reference {curve_key}")
        cap = require_int(definition.get("level_cap"), equipment_path, raw_quality, "level_cap", 1)
        curve = curves[curve_key][1]
        if curve["min_level"] != 1 or cap != curve["max_level"]:
            raise issue(equipment_path, raw_quality, "level_cap", "must match referenced curve")
        require_int(definition.get("min_wear_level"), equipment_path, raw_quality, "min_wear_level", 0)
        require_int(definition.get("sub_stat_count"), equipment_path, raw_quality, "sub_stat_count", 0)
        require_number(definition.get("coefficient"), equipment_path, raw_quality, "coefficient", 0.0)
        qualities[quality] = definition

    stat_max = require_object(equipment_table.get("stat_max"), equipment_path, "document", "stat_max")
    for stat, value in stat_max.items():
        require_number(value, equipment_path, stat, "stat_max", 0.0)
    sub_pool = require_array(equipment_table.get("sub_stat_pool"), equipment_path, "document", "sub_stat_pool")
    sub_pool_names = [require_string(x, equipment_path, "sub_stat_pool", "$") for x in sub_pool]
    if len(set(sub_pool_names)) != len(sub_pool_names):
        raise issue(equipment_path, "sub_stat_pool", "$", "duplicate stat")
    for stat in sub_pool_names:
        if stat not in stat_max:
            raise issue(equipment_path, stat, "sub_stat_pool", "missing stat maximum")

    slot_defs = require_object(equipment_table.get("slot_defs"), equipment_path, "document", "slot_defs")
    slots: dict[str, dict[str, Any]] = {}
    for slot in SLOTS:
        definition = require_object(slot_defs.get(slot), equipment_path, slot, "slot_defs")
        circle = require_string(definition.get("circle"), equipment_path, slot, "circle")
        if circle not in ("Inner", "Outer"):
            raise issue(equipment_path, slot, "circle", "unknown circle")
        pool = require_array(definition.get("primary_pool"), equipment_path, slot, "primary_pool")
        names = [require_string(x, equipment_path, slot, "primary_pool") for x in pool]
        if len(set(names)) != len(names):
            raise issue(equipment_path, slot, "primary_pool", "duplicate stat")
        for stat in names:
            if stat not in stat_max:
                raise issue(equipment_path, slot, "primary_pool", f"missing maximum for {stat}")
        count = require_int(definition.get("primary_count"), equipment_path, slot, "primary_count", 1)
        if count > len(names):
            raise issue(equipment_path, slot, "primary_count", "exceeds primary pool")
        slots[slot] = definition

    tier_config = require_object(equipment_table.get("sub_stat_tiers"), equipment_path, "document", "sub_stat_tiers")
    tier_percents = require_object(tier_config.get("tier_percent"), equipment_path, "sub_stat_tiers", "tier_percent")
    for tier in TIERS:
        require_number(tier_percents.get(tier), equipment_path, tier, "tier_percent", 0.0)
        for table_name in ("table_a", "table_b"):
            table = require_object(tier_config.get(table_name), equipment_path, "sub_stat_tiers", table_name)
            weights = require_object(table.get("weights"), equipment_path, table_name, "weights")
            require_number(weights.get(tier), equipment_path, table_name, f"weights.{tier}", 0.0)
            if weights[tier] <= 0:
                raise issue(equipment_path, table_name, f"weights.{tier}", "weight must be positive")
    require_number(tier_config.get("sub_to_primary_ratio"), equipment_path, "sub_stat_tiers", "sub_to_primary_ratio", 0.0)
    level_ratio = require_object(equipment_table.get("level_ratio"), equipment_path, "document", "level_ratio")
    ratio_min = require_number(level_ratio.get("min"), equipment_path, "level_ratio", "min", 0.0)
    ratio_max = require_number(level_ratio.get("max"), equipment_path, "level_ratio", "max", 0.0)
    if ratio_min > 1.0 or ratio_max != 1.0:
        raise issue(equipment_path, "level_ratio", "min/max", "expected a range ending at 1.0")
    enhance = require_object(equipment_table.get("enhance"), equipment_path, "document", "enhance")
    primes = require_array(enhance.get("prime_levels"), equipment_path, "enhance", "prime_levels")
    prime_values = [require_int(x, equipment_path, "enhance", "prime_levels", 2) for x in primes]
    if prime_values != sorted(set(prime_values)) or any(any(x % n == 0 for n in range(2, math.isqrt(x) + 1)) for x in prime_values):
        raise issue(equipment_path, "enhance", "prime_levels", "must be sorted, unique prime numbers")

    suits: dict[str, tuple[str, dict[str, Any]]] = {}
    suit_sources = (
        (equipment_path, require_object(equipment_table.get("suit_defs"), equipment_path, "document", "suit_defs").get("examples")),
        ("data/data_assets/progression/suit_defs.json", documents["data/data_assets/progression/suit_defs.json"].get("suit_defs")),
    )
    for relative, raw_suits in suit_sources:
        for index, raw in enumerate(require_array(raw_suits, relative, "document", "suit_defs")):
            suit = require_object(raw, relative, f"suit_defs[{index}]", "$")
            suit_id = require_string(suit.get("suit_id"), relative, f"suit_defs[{index}]", "suit_id")
            if suit_id in suits:
                raise issue(relative, suit_id, "suit_id", "duplicate suit ID")
            circle = require_string(suit.get("circle_kind"), relative, suit_id, "circle_kind")
            if circle not in ("Inner", "Outer"):
                raise issue(relative, suit_id, "circle_kind", "unknown circle")
            effects = require_object(suit.get("effects_by_piece_count"), relative, suit_id, "effects_by_piece_count")
            for raw_threshold, raw_effect in effects.items():
                try:
                    threshold = int(raw_threshold)
                except ValueError as exc:
                    raise issue(relative, suit_id, "effects_by_piece_count", "non-integer threshold") from exc
                maximum = 3 if circle == "Inner" else 5
                if str(threshold) != raw_threshold or not 1 <= threshold <= maximum:
                    raise issue(relative, suit_id, "effects_by_piece_count", "non-canonical or out-of-range threshold")
                effect = require_object(raw_effect, relative, suit_id, f"effects_by_piece_count.{raw_threshold}")
                attributes = require_object(effect.get("growth_attributes", {}), relative, suit_id, "growth_attributes")
                for stat, value in attributes.items():
                    require_number(value, relative, suit_id, f"growth_attributes.{stat}")
                mode = effect.get("growth_check", "All")
                if mode not in ("All", "Any"):
                    raise issue(relative, suit_id, "growth_check", "unknown condition mode")
                if effect.get("growth_conditions"):
                    raise issue(relative, suit_id, "growth_conditions", "conditional suits require a later importer schema")
            suits[suit_id] = (relative, suit)

    fixture_path = "data/data_assets/progression/equipment_instances.json"
    fixtures = require_array(documents[fixture_path].get("equipment"), fixture_path, "document", "equipment")
    fixture_ids: set[str] = set()
    for index, raw in enumerate(fixtures):
        record = f"equipment[{index}]"
        item = require_object(raw, fixture_path, record, "$")
        unique_id = require_string(item.get("unique_id"), fixture_path, record, "unique_id")
        if unique_id in fixture_ids:
            raise issue(fixture_path, unique_id, "unique_id", "duplicate equipment ID")
        fixture_ids.add(unique_id)
        quality = require_int(item.get("quality"), fixture_path, unique_id, "quality")
        slot = require_string(item.get("slot"), fixture_path, unique_id, "slot")
        if quality not in qualities or slot not in slots:
            raise issue(fixture_path, unique_id, "quality/slot", "dangling quality or slot reference")
        require_int(item.get("total_exp"), fixture_path, unique_id, "total_exp", 0)
        primary = require_array(item.get("primary_stats"), fixture_path, unique_id, "primary_stats")
        primary_names = [require_string(x, fixture_path, unique_id, "primary_stats") for x in primary]
        if len(primary_names) != slots[slot]["primary_count"] or len(set(primary_names)) != len(primary_names):
            raise issue(fixture_path, unique_id, "primary_stats", "wrong count or duplicate stat")
        if any(x not in slots[slot]["primary_pool"] for x in primary_names):
            raise issue(fixture_path, unique_id, "primary_stats", "stat outside slot pool")
        sub_stats = require_object(item.get("sub_stats"), fixture_path, unique_id, "sub_stats")
        if len(sub_stats) != qualities[quality]["sub_stat_count"]:
            raise issue(fixture_path, unique_id, "sub_stats", "wrong count for quality")
        hidden_count = 0
        for stat, raw_detail in sub_stats.items():
            if stat in primary_names or stat not in sub_pool_names or stat not in stat_max:
                raise issue(fixture_path, unique_id, f"sub_stats.{stat}", "primary overlap or unknown stat")
            detail = require_object(raw_detail, fixture_path, unique_id, f"sub_stats.{stat}")
            hidden = require_bool(detail.get("initially_hidden"), fixture_path, unique_id, f"sub_stats.{stat}.initially_hidden")
            tiers = require_array(detail.get("tiers"), fixture_path, unique_id, f"sub_stats.{stat}.tiers")
            for tier in tiers:
                if require_string(tier, fixture_path, unique_id, "tiers") not in TIERS:
                    raise issue(fixture_path, unique_id, f"sub_stats.{stat}.tiers", "unknown tier")
            hidden_count += int(hidden and not tiers)
        if hidden_count > 1:
            raise issue(fixture_path, unique_id, "sub_stats", "more than one hidden stat")
        suit_id = require_string(item.get("suit_id", ""), fixture_path, unique_id, "suit_id", allow_empty=True)
        if suit_id:
            if suit_id not in suits or suits[suit_id][1]["circle_kind"] != slots[slot]["circle"]:
                raise issue(fixture_path, unique_id, "suit_id", "dangling suit or circle mismatch")
        if require_string(item.get("enhance_table"), fixture_path, unique_id, "enhance_table") not in ("A", "B"):
            raise issue(fixture_path, unique_id, "enhance_table", "unknown table")

    nature_path = "data/data_tables/nature_table.json"
    nature = require_object(documents[nature_path].get("table"), nature_path, "document", "table")
    for up in range(7):
        for down in range(7):
            key = f"{up},{down}"
            row = require_object(nature.get(key), nature_path, key, "table")
            require_number(row.get("up_pct"), nature_path, key, "up_pct", 0.0)
            require_number(row.get("down_pct"), nature_path, key, "down_pct", 0.0)

    phases = require_array(documents[ascension_path].get("phases"), ascension_path, "document", "phases")
    phase_by_id: dict[int, Any] = {}
    for index, raw in enumerate(phases):
        phase = require_object(raw, ascension_path, f"phases[{index}]", "$")
        phase_id = require_int(phase.get("phase"), ascension_path, f"phases[{index}]", "phase", 0)
        if phase_id in phase_by_id:
            raise issue(ascension_path, str(phase_id), "phase", "duplicate phase")
        require_int(phase.get("credit_cost"), ascension_path, str(phase_id), "credit_cost", 0)
        for stat, value in require_object(phase.get("stat_bonus"), ascension_path, str(phase_id), "stat_bonus").items():
            if stat not in BASIC_STATS:
                raise issue(ascension_path, str(phase_id), "stat_bonus", f"unknown basic stat {stat}")
            require_number(value, ascension_path, str(phase_id), f"stat_bonus.{stat}")
        for material in require_array(phase.get("materials"), ascension_path, str(phase_id), "materials"):
            require_string(material.get("item_id"), ascension_path, str(phase_id), "materials.item_id")
            require_int(material.get("count"), ascension_path, str(phase_id), "materials.count", 1)
        phase_by_id[phase_id] = phase
    if sorted(phase_by_id) != list(range(highest_ascension + 1)):
        raise issue(ascension_path, "phases", "phase", "phases do not cover the highest character level")
    require_number(documents[ascension_path].get("exp_multiplier_step"), ascension_path, "document", "exp_multiplier_step", 0.0)

    aptitude_path = "data/data_assets/progression/aptitude_roll.json"
    baseline = require_number(documents[aptitude_path].get("baseline"), aptitude_path, "document", "baseline", 1.0)
    if baseline > 100.0:
        raise issue(aptitude_path, "document", "baseline", "must be <= 100")
    effort_path = "data/data_assets/progression/effort_config.json"
    effort = documents[effort_path]
    require_int(effort.get("total_cap"), effort_path, "document", "total_cap", 0)
    require_int(effort.get("stat_cap"), effort_path, "document", "stat_cap", 1)
    require_number(effort.get("bonus_pct_at_cap"), effort_path, "document", "bonus_pct_at_cap", 0.0)
    config_path = "data/data_assets/progression/progression_config.json"
    ratio = require_number(documents[config_path].get("store_ratio"), config_path, "document", "store_ratio", 0.0)
    if ratio > 1.0:
        raise issue(config_path, "document", "store_ratio", "must be <= 1")

    return {
        "curves": len(curves),
        "characters": len(template_ids),
        "equipment_fixtures": len(fixture_ids),
        "suits": len(suits),
        "ascension_phases": len(phase_by_id),
    }


def text(value: str) -> str:
    return "TEXT(" + json.dumps(value, ensure_ascii=True) + ")"


def number(value: float | int) -> str:
    if isinstance(value, int):
        return str(value)
    result = format(value, ".17g")
    return result + ".0" if "." not in result and "e" not in result else result


def emit_double_map(lines: list[str], variable: str, values: Mapping[str, Any]) -> None:
    for key in sorted(values):
        lines.append(f"\t\t{variable}.Add({text(key)}, {number(values[key])});")


def generate_cpp(documents: Mapping[str, Any], metadata: Mapping[str, Any]) -> str:
    lines = [
        "// <auto-generated>",
        "// Development-only source: Tools/Migration/Definitions/import_definitions.py.",
        "// Do not edit; update the fixed source baseline and rerun the importer.",
        "// </auto-generated>",
        '#include "Data/Definitions/SCProgressionDefinitions.h"',
        "",
        "FSCProgressionDefinitionCatalog CreateImportedProgressionDefinitions()",
        "{",
        "\tFSCProgressionDefinitionCatalog Catalog;",
        f"\tCatalog.SourceCommit = {text(metadata['source_commit'])};",
        f"\tCatalog.ContentDigest = {text(metadata['content_digest'])};",
    ]
    for relative in SOURCE_FILES[:2]:
        for raw in documents[relative]["curves"]:
            key = raw["curve_key"]
            lines += ["\t{", "\t\tFSCExperienceCurveDefinition Curve;", f"\t\tCurve.CurveKey = {text(key)};", f"\t\tCurve.CurveType = {text(raw['curve_type'])};", f"\t\tCurve.MinLevel = {raw['min_level']};", f"\t\tCurve.MaxLevel = {raw['max_level']};"]
            for level in sorted(raw["points"], key=int):
                lines.append(f"\t\tCurve.Points.Add({int(level)}, {number(raw['points'][level])});")
            lines += ["\t\tCatalog.ExperienceCurves.Add(Curve.CurveKey, MoveTemp(Curve));", "\t}"]
    lines.append("\tCatalog.Characters = GetImportedCharacterTemplates();")
    table = documents["data/data_tables/equipment_table.json"]
    for raw_quality in sorted(table["quality_defs"], key=int):
        raw = table["quality_defs"][raw_quality]
        lines += ["\t{", "\t\tFSCEquipmentQualityDefinition Quality;", f"\t\tQuality.Quality = {raw_quality};", f"\t\tQuality.MinimumWearLevel = {raw['min_wear_level']};", f"\t\tQuality.LevelCap = {raw['level_cap']};", f"\t\tQuality.SubStatCount = {raw['sub_stat_count']};", f"\t\tQuality.Coefficient = {number(raw['coefficient'])};", f"\t\tQuality.ExperienceCurveKey = {text(raw['curve_key'])};", "\t\tCatalog.EquipmentQualities.Add(Quality.Quality, MoveTemp(Quality));", "\t}"]
    for slot in SLOTS:
        raw = table["slot_defs"][slot]
        lines += ["\t{", "\t\tFSCEquipmentSlotDefinition Slot;", f"\t\tSlot.Slot = {text(slot)};", f"\t\tSlot.Circle = {text(raw['circle'])};", f"\t\tSlot.PrimaryCount = {raw['primary_count']};"]
        for stat in raw["primary_pool"]:
            lines.append(f"\t\tSlot.PrimaryPool.Add({text(stat)});")
        lines += ["\t\tCatalog.EquipmentSlots.Add(Slot.Slot, MoveTemp(Slot));", "\t}"]
    for stat in sorted(table["stat_max"]):
        lines.append(f"\tCatalog.EquipmentStatMaxima.Add({text(stat)}, {number(table['stat_max'][stat])});")
    for tier in TIERS:
        lines.append(f"\tCatalog.EquipmentTierPercents.Add({text(tier)}, {number(table['sub_stat_tiers']['tier_percent'][tier])});")
        lines.append(f"\tCatalog.EquipmentTierTableA.Add({text(tier)}, {number(table['sub_stat_tiers']['table_a']['weights'][tier])});")
        lines.append(f"\tCatalog.EquipmentTierTableB.Add({text(tier)}, {number(table['sub_stat_tiers']['table_b']['weights'][tier])});")
    lines.append(f"\tCatalog.EquipmentSubToPrimaryRatio = {number(table['sub_stat_tiers']['sub_to_primary_ratio'])};")
    lines.append(f"\tCatalog.EquipmentLevelRatioMinimum = {number(table['level_ratio']['min'])};")
    lines.append("\tCatalog.EquipmentPrimeLevels = { " + ", ".join(str(x) for x in table["enhance"]["prime_levels"]) + " };")
    lines.append("\tCatalog.EquipmentSubStatPool = { " + ", ".join(text(x) for x in table["sub_stat_pool"]) + " };")
    all_suits = list(table["suit_defs"]["examples"]) + list(documents["data/data_assets/progression/suit_defs.json"]["suit_defs"])
    for raw in sorted(all_suits, key=lambda x: x["suit_id"]):
        lines += ["\t{", "\t\tFSCSuitDefinition Suit;", f"\t\tSuit.SuitId = {text(raw['suit_id'])};", f"\t\tSuit.Circle = {text(raw['circle_kind'])};"]
        for threshold in sorted(raw["effects_by_piece_count"], key=int):
            effect = raw["effects_by_piece_count"][threshold]
            lines += ["\t\t{", "\t\t\tFSCSuitEffectDefinition Effect;", f"\t\t\tEffect.Threshold = {threshold};"]
            emit_double_map(lines, "\tEffect.GrowthAttributes", effect.get("growth_attributes", {}))
            lines += ["\t\t\tSuit.Effects.Add(MoveTemp(Effect));", "\t\t}"]
        lines += ["\t\tCatalog.Suits.Add(Suit.SuitId, MoveTemp(Suit));", "\t}"]
    for raw in documents["data/data_assets/progression/equipment_instances.json"]["equipment"]:
        lines += ["\t{", "\t\tFSCEquipmentDefinition Equipment;", f"\t\tEquipment.UniqueId = {text(raw['unique_id'])};", f"\t\tEquipment.Slot = {text(raw['slot'])};", f"\t\tEquipment.SuitId = {text(raw.get('suit_id') or '')};", f"\t\tEquipment.Quality = {raw['quality']};", f"\t\tEquipment.TotalExperience = {raw['total_exp']}LL;"]
        for stat in raw["primary_stats"]:
            lines.append(f"\t\tEquipment.PrimaryStats.Add({text(stat)});")
        for stat in sorted(raw["sub_stats"]):
            detail = raw["sub_stats"][stat]
            lines += ["\t\t{", "\t\t\tFSCSubStatDefinition SubStat;", f"\t\t\tSubStat.bInitiallyHidden = {str(detail['initially_hidden']).lower()};"]
            for tier in detail["tiers"]:
                lines.append(f"\t\t\tSubStat.Tiers.Add({text(tier)});")
            lines += [f"\t\t\tEquipment.SubStats.Add({text(stat)}, MoveTemp(SubStat));", "\t\t}"]
        lines += [f"\t\tEquipment.EnhanceTable = {text(raw['enhance_table'])};", "\t\tCatalog.EquipmentFixtures.Add(Equipment.UniqueId, MoveTemp(Equipment));", "\t}"]
    for key, raw in documents["data/data_tables/nature_table.json"]["table"].items():
        lines += ["\t{", "\t\tFSCNatureDefinition Nature;", f"\t\tNature.UpPercent = {number(raw['up_pct'])};", f"\t\tNature.DownPercent = {number(raw['down_pct'])};", f"\t\tCatalog.NatureRows.Add({text(key)}, MoveTemp(Nature));", "\t}"]
    ascension = documents["data/data_assets/progression/ascension_phases.json"]
    lines.append(f"\tCatalog.AscensionInterval = {ascension['interval']};")
    lines.append(f"\tCatalog.AscensionExperienceMultiplierStep = {number(ascension['exp_multiplier_step'])};")
    for raw in ascension["phases"]:
        lines += ["\t{", "\t\tFSCAscensionPhaseDefinition Phase;", f"\t\tPhase.Phase = {raw['phase']};", f"\t\tPhase.CreditCost = {raw['credit_cost']}LL;"]
        emit_double_map(lines, "Phase.StatBonus", raw["stat_bonus"])
        for material in raw["materials"]:
            lines.append(f"\t\tPhase.Materials.Add({text(material['item_id'])}, {material['count']});")
        lines += ["\t\tCatalog.AscensionPhases.Add(Phase.Phase, MoveTemp(Phase));", "\t}"]
    lines.append(f"\tCatalog.AptitudeBaseline = {number(documents['data/data_assets/progression/aptitude_roll.json']['baseline'])};")
    effort = documents["data/data_assets/progression/effort_config.json"]
    lines.append(f"\tCatalog.EffortTotalCap = {effort['total_cap']};")
    lines.append(f"\tCatalog.EffortStatCap = {effort['stat_cap']};")
    lines.append(f"\tCatalog.EffortBonusAtCap = {number(effort['bonus_pct_at_cap'])};")
    lines.append(f"\tCatalog.StoreRatio = {number(documents['data/data_assets/progression/progression_config.json']['store_ratio'])};")
    lines += ["\treturn Catalog;", "}", ""]
    return "\n".join(lines)


def build_import(source: Path, expected_commit: str = BASELINE_COMMIT) -> tuple[dict[str, Any], dict[str, Any]]:
    actual_commit = source_revision(source)
    if actual_commit != expected_commit:
        raise DefinitionError(f"source revision {actual_commit} does not match required baseline {expected_commit}")
    documents, hashes = load_documents(source)
    counts = validate_documents(documents)
    digest = hashlib.sha256()
    for relative in SOURCE_FILES:
        digest.update(relative.encode("utf-8"))
        digest.update(b"\0")
        digest.update(bytes.fromhex(hashes[relative]))
    metadata: dict[str, Any] = {
        "schema_version": SCHEMA_VERSION,
        "source_commit": actual_commit,
        "content_digest": digest.hexdigest(),
        "source_files": {path: {"sha256": hashes[path]} for path in SOURCE_FILES},
        "counts": counts,
    }
    return documents, metadata


def write_atomic(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary = tempfile.mkstemp(prefix=path.name + ".", dir=path.parent, text=True)
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8", newline="\n") as stream:
            stream.write(content)
        os.replace(temporary, path)
    except BaseException:
        try:
            os.unlink(temporary)
        except FileNotFoundError:
            pass
        raise


def main(argv: Iterable[str] | None = None) -> int:
    project_root = Path(__file__).resolve().parents[3]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True, help="read-only Godot source checkout")
    parser.add_argument("--expected-commit", default=BASELINE_COMMIT)
    parser.add_argument("--output", type=Path, default=project_root / "Source/UESpiritCodex/Private/Data/Definitions/SCProgressionDefinitions.generated.cpp")
    parser.add_argument("--manifest", type=Path, default=project_root / "Tools/Migration/Definitions/import_manifest.json")
    parser.add_argument("--check", action="store_true", help="fail instead of writing when outputs differ")
    args = parser.parse_args(argv)
    try:
        documents, metadata = build_import(args.source.resolve(), args.expected_commit)
        outputs = {
            args.output.resolve(): generate_cpp(documents, metadata),
            args.manifest.resolve(): json.dumps(metadata, ensure_ascii=False, indent=2) + "\n",
        }
        differences = [path for path, content in outputs.items() if not path.exists() or path.read_text(encoding="utf-8") != content]
        if args.check:
            if differences:
                for path in differences:
                    print(f"OUTDATED: {path}", file=sys.stderr)
                return 1
        else:
            for path in differences:
                write_atomic(path, outputs[path])
                print(f"WROTE: {path}")
        print(f"OK: {metadata['source_commit']} {metadata['content_digest']} {metadata['counts']}")
        return 0
    except (DefinitionError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
