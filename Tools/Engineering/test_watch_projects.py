"""Windows temp-fixture regression; no UBT, editor, or background process."""
from argparse import Namespace
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import watch_projects as watcher


class WatchTest(unittest.TestCase):
    def test_batches(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(dry_run=True)

            def put(name, data='old'):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(data)

            for name in (watcher.DESCRIPTOR, 'Source/A.cpp', 'Source/X.Build.cs',
                         'Source/X.Target.cs', 'Plugins/P/P.uplugin'):
                put(name)
            tick = 0

            def step(seconds):
                nonlocal tick
                tick += 1
                if tick == 1:
                    with self.assertRaisesRegex(RuntimeError, 'another watcher'):
                        watcher.watch(root, args)
                    put('Source/A.cpp', 'edit')
                    for name in ('A.slnx', '.vs/cache', 'Intermediate/ProjectFiles/A.vcxproj',
                                 'Plugins/P/Binaries/X.Target.cs', 'Plugins/P/Intermediate/Source/Z.h'):
                        put(name)
                elif tick == 6:
                    (root / 'Source/A.cpp').rename(root / 'Source/B.cpp')
                elif tick == 8:
                    put('Plugins/P/Source/P.h')
                    for name in (watcher.DESCRIPTOR, 'Source/X.Build.cs', 'Source/X.Target.cs',
                                 'Plugins/P/P.uplugin'):
                        put(name, 'new')
                elif tick == 14:
                    (root / 'Plugins/P/Source/P.h').unlink()
                elif tick == 20:
                    raise KeyboardInterrupt

            output = StringIO()
            with redirect_stdout(output), patch.object(watcher.time, 'sleep', step), \
                    patch.object(watcher.time, 'monotonic', lambda: tick / 2), \
                    patch.object(watcher.subprocess, 'run') as run, self.assertRaises(KeyboardInterrupt):
                watcher.watch(root, args)
            run.assert_not_called()
            self.assertEqual(output.getvalue().splitlines()[1:], [
                'Dry run: Plugins/P/P.uplugin, Plugins/P/Source/P.h, Source/A.cpp, Source/B.cpp, '
                'Source/X.Build.cs, Source/X.Target.cs, UESpiritCodex.uproject',
                'Dry run: Plugins/P/Source/P.h'])


if __name__ == '__main__':
    unittest.main()
