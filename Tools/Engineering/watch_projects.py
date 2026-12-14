"""Foreground project-file synchronization for the audited Windows workspace."""
import argparse
import hashlib
import msvcrt
import os
from pathlib import Path
import stat
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
DESCRIPTOR = 'UESpiritCodex.uproject'
UBT = r'Z:\Epic Games\UE_5.9\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe'
SKIP = {'intermediate', 'binaries', '.vs', 'saved', 'deriveddatacache', '.git'}


def snapshot(root):
    state = {}

    def record(path, content):
        state[path.relative_to(root).as_posix()] = (
            hashlib.sha256(path.read_bytes()).digest() if content else None)

    def fail(error):
        raise error

    if (root / DESCRIPTOR).is_file():
        record(root / DESCRIPTOR, True)
    for tree in ('Source', 'Plugins'):
        base = root / tree
        if not base.is_dir():
            continue
        for folder, dirs, files in os.walk(base, onerror=fail):
            folder = Path(folder)
            source = tree == 'Source' or 'source' in [p.lower() for p in folder.relative_to(base).parts]
            dirs[:] = [d for d in dirs if d.lower() not in SKIP and
                       (source or d.lower() != 'content') and not
                       (os.lstat(folder / d).st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT)]
            for name in files:
                special = name.lower().endswith(('.build.cs', '.target.cs', '.uplugin'))
                if special or source:
                    record(folder / name, special)
    return state


def watch(root, args):
    lock = root / 'Intermediate/ProjectFiles/watch_projects.lock'
    lock.parent.mkdir(parents=True, exist_ok=True)
    with lock.open('a+b') as handle:
        handle.seek(0)
        try:
            msvcrt.locking(handle.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError as exc:
            raise RuntimeError(f'Cannot lock {lock}; another watcher may be active') from exc
        applied = previous = snapshot(root)
        if DESCRIPTOR not in applied:
            raise RuntimeError(f'Missing {DESCRIPTOR}')
        if not args.dry_run and not Path(args.ubt).is_file():
            raise RuntimeError(f'UBT not found: {args.ubt}')
        print('Watching future structural changes. Ctrl+C to stop.', flush=True)
        changed_at = time.monotonic()
        while True:
            time.sleep(0.5)
            try:
                current = snapshot(root)
            except FileNotFoundError:  # Rename during traversal: discard partial scan.
                previous = None
                continue
            if current != previous:
                previous = current
                changed_at = time.monotonic()
                continue
            if current == applied or time.monotonic() - changed_at < 1.5:
                continue
            changes = sorted(k for k in current.keys() | applied.keys()
                             if k not in current or k not in applied or current[k] != applied[k])
            print(('Dry run' if args.dry_run else 'Generating') + ': ' + ', '.join(changes), flush=True)
            if DESCRIPTOR not in current:
                raise RuntimeError(f'Missing {DESCRIPTOR}; not generating')
            if not args.dry_run:
                subprocess.run([args.ubt, '-ProjectFiles', f'-Project={root / DESCRIPTOR}',
                                '-Game', '-Engine', '-2026'], cwd=root, check=True)
                subprocess.run([sys.executable, str(Path(__file__).with_name('check_projects.py'))],
                               cwd=root, check=True)
            applied = current  # Preserve changes arriving during generation for next pass.


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ubt', default=UBT, help='matching UE 5.9 UnrealBuildTool.exe')
    parser.add_argument('--dry-run', action='store_true', help='report batches without generating or checking')
    try:
        watch(ROOT, parser.parse_args())
    except KeyboardInterrupt:
        print('Watcher stopped.')
    except (RuntimeError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(f'Project sync stopped: {error}')
