"""Generate the staged, read-only character catalog from Godot progression definitions."""
import argparse
import hashlib
import json
from pathlib import Path
from import_definitions import no_duplicate_keys, reject_constant, write_atomic

OUTPUT = Path(__file__).resolve().parents[3] / 'Content/SpiritCodex/Data/Definitions/Characters/Templates.json'


def index(rows, key):
    result = {}
    for row in rows:
        value = row[key]
        if not value or value in result:
            raise ValueError(f'duplicate or empty {key}: {value}')
        result[value] = row
    return result


def generate(source):
    hashes = {}

    def read(name):
        path = 'data/' + (name if '/' in name else 'data_assets/progression/' + name) + '.json'
        raw = (source / path).read_bytes()
        hashes[path] = hashlib.sha256(raw).hexdigest()
        return json.loads(raw, object_pairs_hook=no_duplicate_keys, parse_constant=reject_constant)

    templates = read('character_templates')
    characters = index(templates['characters'], 'character_id')
    skills = index(read('skill_defs')['skills'], 'skill_id')
    curves = index(read('exp_curves')['curves'], 'curve_key')
    trees = index(read('talent_trees')['talent_trees'], 'talent_tree_id')
    awakenings = index(read('awakening_defs')['awakenings'], 'awakening_id')
    weapons = index(read('weapon_defs')['weapons'], 'weapon_id')
    suits = index(read('suit_defs')['suit_defs'] + read('data_tables/equipment_table')['suit_defs']['examples'], 'suit_id')
    for cid, row in characters.items():
        curves[row['exp_curve_key']]
        for defs, field in [(trees, 'talent_tree_id'), (awakenings, 'awakening_id')]:
            if defs[row[field]]['character_id'] != cid:
                raise ValueError(f'{cid}: wrong {field} owner')
        for sid, ref in index(row['skills'], 'skill_id').items():
            if (skills[sid]['character_id'], skills[sid]['skill_type']) != (cid, ref['skill_type']):
                raise ValueError(f'{cid}: incompatible skill {sid}')
        build = row.get('recommended_build', {})
        for key in ('weapon', 'signature_weapon'):
            if build.get(key):
                weapons[build[key]]
        for value in build.get('suits', {}).values():
            suits[value]
    templates['characters'] = [characters[k] for k in sorted(characters)]
    templates['source_sha256'] = hashes
    return json.dumps(templates, ensure_ascii=False, indent=2, sort_keys=True) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    text = generate(args.source)
    if not OUTPUT.exists() or OUTPUT.read_bytes() != text.encode():
        if args.check:
            raise SystemExit(f'Stale: {OUTPUT}')
        write_atomic(OUTPUT, text)
    print('Verified:', OUTPUT)
