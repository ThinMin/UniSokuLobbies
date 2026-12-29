#!/usr/bin/env python3
"""Offline checks and local capture for SokuLobbies 3G.3."""
import argparse
from pathlib import Path
import subprocess
import sys

sys.dont_write_bytecode = True
from sokutest import capture, suite


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command')
    checks = commands.add_parser('check', help='compile and run the controller against the 3G.3 reference')
    checks.add_argument('--sdk', type=Path, help='also test 32-bit offsets with a local SokuLib/src')
    checks.add_argument('--sanitize', action='store_true', help='enable address and undefined behavior checks')
    checks.add_argument('--allow-lunatic', metavar='FIGHTER', action='append', choices=suite.FIGHTERS,
                        default=[], help='allow changes to this Lunatic P2 in the input snapshot only')
    watch = commands.add_parser('watch', help='archive event exports as you return to the lobby')
    watch.add_argument('path', nargs='?', type=Path,
                       help='game folder, mod folder, or event log. Defaults to the Soku pack')
    watch.add_argument('--new-only',action='store_true',help='ignore the file already present at startup')
    ingest = commands.add_parser('import', help='process existing full event logs')
    ingest.add_argument('paths', nargs='+', type=Path)
    for mode in (watch, ingest):
        mode.add_argument('--out', type=Path, default=Path.home()/'Soku-playtests',
                          help='archive directory (default ~/Soku-playtests)')
        mode.add_argument('--label', default='', help='optional playstyle or test label')
    args = parser.parse_args(sys.argv[1:] or ['check'])
    if args.command == 'check':
        suite.run(args)
        return 0
    label = capture.label(args.label)
    out = args.out.expanduser().resolve()
    if args.command == 'watch':
        capture.watch(capture.find_log(args.path), out, label, args.new_only)
        return 0
    failed = False
    for path in args.paths:
        try:
            capture.save(path.expanduser(), out, label)
        except (OSError, ValueError) as e:
            print(f'Skipped {path} | {e}',file=sys.stderr)
            failed = True
    return int(failed)


if __name__ == '__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print('\nStopped.')
    except (OSError, ValueError, subprocess.SubprocessError, AssertionError) as exc:
        print('FAIL |',exc or type(exc).__name__,file=sys.stderr)
        sys.exit(1)
