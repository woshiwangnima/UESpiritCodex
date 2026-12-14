import json
import os
from pathlib import Path
import tempfile
import unittest

import import_reserve as imp


class ReserveImportTests(unittest.TestCase):
    def setUp(self):
        root = Path(os.environ.get('SC_GODOT_SOURCE', 'Z:/WSW/spirit-codex'))
        self.chars, self.skills = [json.loads((root / p).read_bytes())[k] for p, k in zip(imp.FILES, ('characters', 'skills'))]

    def generate(self):
        return imp.generate(self.chars, self.skills, {})

    def test_missing_character(self):
        self.chars.pop()
        with self.assertRaisesRegex(ValueError, 'missing character_id'):
            self.generate()

    def test_duplicate_skill(self):
        self.skills.append(self.skills[0])
        with self.assertRaisesRegex(ValueError, 'duplicate skill_id'):
            self.generate()

    def test_duplicate_character(self):
        self.chars.append(self.chars[0])
        with self.assertRaisesRegex(ValueError, 'duplicate character_id'):
            self.generate()

    def test_missing_skill(self):
        self.skills[:] = [s for s in self.skills if s['skill_id'] != 'SK_YL_RES']
        with self.assertRaisesRegex(ValueError, 'invalid reserve reference'):
            self.generate()

    def test_wrong_owner(self):
        next(s for s in self.skills if s['skill_id'] == 'SK_YL_RES')['character_id'] = 'CH_0002'
        with self.assertRaisesRegex(ValueError, 'invalid reserve reference'):
            self.generate()

    def test_repeatable(self):
        first = self.generate()
        self.chars.reverse()
        self.skills.reverse()
        self.assertEqual(first, self.generate())
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'catalog.inl'
            self.assertEqual(imp.publish(path, first), 'updated')
            os.utime(path, (1000000000, 1000000000))
            stamp = path.stat().st_mtime_ns
            self.assertEqual(imp.publish(path, self.generate()), 'unchanged')
            self.assertEqual(stamp, path.stat().st_mtime_ns)
            self.assertEqual(path.read_bytes(), first.encode())


if __name__ == '__main__':
    unittest.main()
