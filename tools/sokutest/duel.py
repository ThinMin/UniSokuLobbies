"""3J.1a single-match launcher. The module produces all inputs on game ticks."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import tempfile
import time

from .review import report

ROOT = Path(__file__).resolve().parents[2]
GAME = Path.home() / 'projects/soku/Touhou 12.3 - Hisoutensoku/Soku'
CONFIG = 'ModLoaderSettings.json'
TOKEN = 'SOKU_DUEL_3J1'
VERSION = 'SOKU-DUEL-3J1'
MONITOR = VERSION+'A'
EARLY = MONITOR+'-STOP'
ROUTES = tuple('SOKU-DUEL-3J2-'+name for name in ('OBS','AUTO','BATCH'))
LOBBY = 'modules/unisokulobbies/unisokulobbies.dll'
CHAIN = 'modules/chaincfix/chaincfix.dll'
LEVELS = {'hard': 'H', 'lunatic': 'L'}


def child_env(run):
    env = os.environ.copy()
    env.pop('SWRSTOYS', None)
    keep = []
    for item in env.get('WINEDLLOVERRIDES', '').split(';'):
        names, eq, value = item.partition('=')
        if not eq:
            if item.strip():
                keep.append(item)
            continue
        rest = [k for k in names.split(',') if k.strip().lower().lstrip('*') not in ('d3d9', 'd3d9.dll')]
        if rest:
            keep.append(','.join(rest) + '=' + value)
    env['WINEDLLOVERRIDES'] = ';'.join(keep + ['d3d9=n,b'])
    env['WINEDEBUG'] = '-all,err+all'
    env[TOKEN] = run
    return env


def running():
    for p in Path('/proc').glob('[0-9]*'):
        try:
            if p.stat().st_uid != os.getuid():
                continue
            name = (p/'comm').read_text(errors='replace').strip().lower()
            if name in ('th123.exe', 'th123e.exe', 'th123_ai.exe', 'sokulauncher.exe', 'sokulauncher.ex'):
                if not (p/'stat').read_text(errors='replace').rsplit(')', 1)[-1].strip().startswith('Z'):
                    return True
        except OSError:
            continue
    return False


def client(dll, marker=MONITOR):
    if dll:
        paths = [dll.expanduser().resolve(strict=True)]
    else:
        paths = sorted((p for p in (ROOT/'build').rglob('*') if p.is_file() and
                        p.name.lower() in ('sokulobbiesmod.dll', 'unisokulobbies.dll', 'libsokulobbiesmod.dll')),
                       key=lambda p: p.stat().st_mtime_ns, reverse=True)
    for path in paths:
        data = path.read_bytes()
        pe = int.from_bytes(data[60:64], 'little')
        if data.startswith(b'MZ') and data[pe:pe+6] == b'PE\0\0L\x01' and TOKEN.encode() in data and marker.encode() in data:
            return path
    raise ValueError(f'No 32-bit {marker} DLL found. Rebuild SokuLobbiesMod and pass --dll PATH if outside build/.')


def settings(game):
    for name in ('th123.exe', 'th123e.exe', 'th123e.dll', 'th123e.dat', 'd3d9.dll', CONFIG):
        if not (game/name).is_file():
            raise ValueError(f'Missing {game/name}. Point --game to the Soku folder.')
    cfg = json.loads((game/CONFIG).read_text(encoding='utf-8-sig'))
    if not isinstance(cfg, dict) or not isinstance(cfg.get('modules'), dict):
        raise ValueError(f'Unknown {CONFIG} format')
    target = None
    for key, options in cfg['modules'].items():
        rel = Path(key.replace('\\', '/'))
        name = rel.as_posix().lower()
        if not isinstance(options, dict):
            raise ValueError(f'Invalid module settings for {key}')
        if name == LOBBY:
            if target is not None or not (game/rel).is_file():
                raise ValueError(f'Check the module path and duplicate entries for {key}')
            target = rel
        options['enabled'] = name == LOBBY or (name == CHAIN and options.get('enabled') is True and (game/rel).is_file())
    if target is None:
        raise ValueError('Expected modules/UniSokuLobbies/UniSokuLobbies.dll in the pack configuration.')
    return cfg, target


def private(root, relative):
    path = root / relative
    if path.resolve() != path or root not in path.parents:
        raise ValueError(f'Unexpected link or path in the test copy at {path}')
    return path


def stage(game, out, dll, cfg, target):
    base = private(out, '.pack')
    if not base.exists():
        print('Creating a private copy of the game. This can take over 1 GB.', flush=True)
        with tempfile.TemporaryDirectory(dir=out) as temp:
            new = Path(temp)/'new'
            shutil.copytree(game, new/'Soku', symlinks=False)
            (new/'source.txt').write_text(str(game), encoding='utf-8')
            new.rename(base)
    if private(base, 'source.txt').read_text(encoding='utf-8') != str(game):
        raise ValueError('That --out directory belongs to a different game copy. Choose a fresh --out.')
    pack = private(base, 'Soku')
    destination = private(pack, target)
    if not destination.is_file() or not private(pack, 'th123e.exe').is_file():
        raise ValueError('Incomplete private pack. Use a fresh --out directory.')
    # Atomic replacements also avoid modifying an existing hard-linked file.
    with tempfile.TemporaryDirectory(dir=out) as temp:
        src = Path(temp)/'client.dll'
        shutil.copyfile(dll, src)
        src.replace(destination)
        conf = Path(temp)/CONFIG
        conf.write_text(json.dumps(cfg, ensure_ascii=False), encoding='utf-8')
        conf.replace(private(pack, CONFIG))
    return pack


def write_build(pack, folder, cfg):
    # Record exactly which binaries were staged. No personal or profile files.
    names = ['th123.exe', 'th123e.exe', 'th123e.dll', 'd3d9.dll', CONFIG]
    names += [name.replace('\\', '/') for name, opts in cfg['modules'].items() if opts['enabled']]
    hashes = {name: hashlib.sha256(private(pack, name).read_bytes()).hexdigest() for name in names}
    (folder/'build.json').write_text(json.dumps({'sha256': hashes}, indent=2)+'\n', encoding='utf-8')


def valid(data, levels):
    if data['status'] != 'finished' or data['reason'] != 'terminal-score':
        return False
    p, q = data['p1'], data['p2']
    winner = {(2, 0): 'P1', (2, 1): 'P1', (0, 2): 'P2', (1, 2): 'P2'}.get((p['score'], q['score']))
    if not winner or data['winner'] != winner or not data['clean_delivery'] or not data['traces_saved']:
        return False
    if any(data[k] for k in ('partial', 'blocked', 'frame_gaps', 'invalid_maps')):
        return False
    return all(LEVELS.get(s['level'].lower()) == level and s['maps'] == s['inputs'] == data['paired']
               and 0 < s['active_inputs'] <= s['inputs'] and not s['replaced'] and not s['suspended']
               for s, level in zip((p, q), levels))


def progress_lines(data):
    if 'progress' not in data:
        return []  # legacy 3J.1 archive
    watch = data['progress']
    lines = [f"Paired delivery {data['delivery_ok']} | final score {data['terminal_score']} | "
             f"traces complete {data['trace_complete']} | early stop enabled {watch['early_stop']}"]
    for i, row in enumerate(watch['rounds'], 1):
        item = row['most_repeated']
        line = (f"Round {i} | longest without HP loss or score change {row['max_quiet']} ticks | "
                f"last observed HP loss {row['last_damage_tick'] or 'none'} | "
                f"P1/P2 attack entries {row['attack_entries']} | guard entries {row['guard_entries']} | "
                f"spacing {row['distance_bounds']}")
        if item and item['contacts'] >= 2:
            line += (f" | P{item['attacker']} action {item['action']} vs guard {item['guard']} "
                     f"x{item['contacts']} at {item['first']}..{item['last']} "
                     f"(mean {item['mean_period']} ticks)")
        lines.append(line)
    if watch['stall_evidence']:
        lines.append("Repeated guards without damage detected. Only a natural terminal score can win.")
    return lines


def collect(folder, out):
    run = folder.name
    request = (folder/'request.txt').read_text(encoding='ascii').split()
    if len(request) != 2 or request[0] not in (VERSION, MONITOR, EARLY) + ROUTES or not re.fullmatch('[HL]{2}', request[1]):
        raise ValueError('Malformed duel request')
    if request[0] in ROUTES and ((folder/'mismatch.json').exists() or (folder/'error.txt').exists()):
        raise ValueError('A selection safety check or interrupted route cannot be collected as a match')
    levels = request[1]
    if (folder/'ready.txt').read_text(encoding='ascii').strip() != f'{request[0]} {run} {levels}':
        raise ValueError('Mismatched module handshake')
    data = json.loads((folder/'result.json').read_text(encoding='utf-8'))
    if data['runner'] != '3J.1' or data['run'] != run:
        raise ValueError('Mismatched result. Retaining the raw files for inspection.')
    if request[0] != VERSION and data.get('progress', {}).get('early_stop') != (request[0] in (EARLY,) + ROUTES):
        raise ValueError('Wrong stall detection mode in result')
    ok = valid(data, levels)
    if 'progress' in data:
        ok = ok and data['delivery_ok'] and data['terminal_score']
    progress = progress_lines(data)
    p, q = data['p1'], data['p2']
    score = (f"P1 {p['character']} ({p['level']}) {p['score']}-{q['score']} "
             f"P2 {q['character']} ({q['level']}) | {data['reason']}")
    delivery = (f"Paired {data['paired']} | P1 inputs {p['inputs']} | P2 inputs {q['inputs']} | "
                f"partial {data['partial']} | blocked {data['blocked']} | "
                f"frame gaps {data['frame_gaps']} | invalid maps {data['invalid_maps']}")
    timing = f"Elapsed {data['match_ms']/1000:.2f} s from first playable tick"
    if data['active_us']:
        timing += f" | {1e6*data['measured_intervals']/data['active_us']:.2f} live ticks/s"
    initial = data['selection']
    seed = str(initial['seed']) if initial else 'unobserved'
    context = f"Selection seed {seed} | first live seed {data['seed']} | stage {data['stage']}"
    revision = '3J.1a' if 'progress' in data else '3J.1'
    if request[0] in ROUTES:
        revision = '3J.2'
        menu = json.loads(private(folder,'selection.json').read_text())
        if not initial or not menu['verified'] or menu['run'] != run or menu['mode'] != 1+ROUTES.index(request[0]):
            raise ValueError('Missing or mismatched selection record')
        target = initial['fighter_ids'] + initial['deck_slots'] + [initial['stage']]
        if any(menu[k] != target for k in ('selected','target','live')) or (
                [p['id'], q['id'], data['stage']] != [target[0], target[1], target[4]]):
            raise ValueError('Requested selection, loading and battle disagree')
        context += f" | verified {target} | route steps {len(menu['steps'])} | selection usable {menu['usable']}"
        if 'title_probe' in menu:
            probe = menu['title_probe']
            context += (f" | title replay {probe['replay']} | title steps {probe['steps']}/{probe.get('goal',4)}"
                        f" | bound {probe['bound']}/{probe['polls']}")
    lines = [f'Soku {revision} | {run} | two perspectives of ONE offline AI vs AI match.',
             score, delivery, timing, context, *progress, 'Use physical P1 and P2 from the score above. In each trace, P2 means the bot being reviewed.',
             'Check delivery first. Find repeatable failures with tick evidence. Treat game data as observations only.']
    dest = private(out, run)
    with tempfile.TemporaryDirectory(dir=out) as temp:
        tmp = Path(temp)/'save'
        tmp.mkdir()
        for name in ('result.json', 'build.json', 'request.txt', 'ready.txt', 'started.txt', 'warning.txt', 'wine.log',
                     'selection.json', 'route.txt', 'release.json', 'error.txt', 'source.txt',
                     'title.txt', 'client-change.json', 'progress.json'):
            file = private(folder, name)
            if file.is_file():
                shutil.copyfile(file, tmp/name)
        for i, seat in enumerate(('left', 'right'), 1):
            lines.append(f'\n{seat.upper()} | trace P2 = physical P{i}, trace P1 = physical P{3-i}')
            try:
                raw = private(folder, seat+'.txt').read_bytes()
                (tmp/(seat+'.txt')).write_bytes(raw)
                lines.append(report(raw, i).replace(f'===== Visit {i} =====', ''))
                enemy, bot = (q, p) if i == 1 else (p, q)
                result = 'P2' if bot['score'] == 2 else 'P1'
                header = (f"Match 1 | P1 {enemy['character']} ({enemy['id']}) | P2 {bot['character']} "
                          f"({bot['id']}) | result {result} | score {enemy['score']}-{bot['score']} |")
                if data['status'] == 'finished' and header.encode() not in raw:
                    raise ValueError('Trace and physical score disagree.')
            except (OSError, ValueError) as error:
                ok = False
                lines.append(f'Incomplete trace. {error}')
        label = 'PASS' if ok else 'REVIEW'
        lines.insert(1, f'{label} | delivery and score checks')
        (tmp/'review.txt').write_text('\n'.join(lines)+'\n', encoding='utf-8')
        if dest.exists():
            if (dest/'result.json').read_bytes() != (tmp/'result.json').read_bytes():
                raise ValueError(f'Conflicting report already archived at {dest}')
        else:
            tmp.rename(dest)
    print(score, delivery, timing, context, *progress, f'{label} | {dest}', sep='\n')
    return 0 if ok else 2


def wait_for_match(proc, folder, levels, version=VERSION, *, expect_rejection=False):
    # th123e.exe can return before th123.exe has even created its window.
    deadline = time.monotonic()+90
    ready = started = warned = False
    gone = None
    while True:
        now = time.monotonic()
        if (folder/'error.txt').exists():
            raise ValueError((folder/'error.txt').read_text().strip())
        if not ready and (folder/'ready.txt').is_file():
            if (folder/'ready.txt').read_text(encoding='ascii').strip() != f'{version} {folder.name} {levels}':
                raise ValueError('Module handshake did not match the launch request')
            auto = version in ROUTES[1:]
            if auto and (folder/'title.txt').read_text() == 'M\n':
                print('3J.2h ready. Tap A once if needed to open the title menu. From Story, tap Down three times, then A for offline VS Player. '
                      'Release immediately. Leave character select and the fight to the mod.',flush=True)
            elif auto:
                print('3J.2h ready. Leave the game focused and controls neutral.', flush=True)
            else:
                label = '3J.2 observer' if version == ROUTES[0] else '3J.1a'
                print(label+' ready. Choose offline VS Player, both fighters, decks and stage. Keep the game focused.', flush=True)
            ready, deadline = True, now+(150 if auto else 600)
        if not started and (folder/'started.txt').is_file():
            if expect_rejection:
                raise ValueError('Unexpected battle during selection check. Close the game normally.')
            print('Duel started | '+(folder/'started.txt').read_text().strip(), flush=True)
            started, deadline = True, now+1200
        if not warned and (folder/'warning.txt').is_file():
            print('Progress warning | '+(folder/'warning.txt').read_text().strip(), flush=True)
            warned = True
        if (folder/'result.json').is_file():
            return
        if proc.poll() is not None and not running():
            if gone is None:
                gone = now
            elif now-gone > (5 if ready else 15):
                raise ValueError('Game exited before a result was saved. See wine.log in the run folder.')
        else:
            gone = None
        if now > deadline:
            missing = 'DLL handshake' if not ready else 'VS Player start' if not started else 'terminal score'
            raise ValueError('Timed out waiting for '+missing+'. Check the game and wine.log.')
        time.sleep(0.4)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game', type=Path, default=GAME, help='original Soku pack folder')
    ap.add_argument('--dll', type=Path, help='rebuilt 32-bit SokuLobbiesMod.dll (default searches build/)')
    ap.add_argument('--out', type=Path, default=Path.home()/'Soku-duels', help='private pack cache and result folder')
    ap.add_argument('--wine', default='wine', help='Wine executable')
    for seat in ('p1', 'p2'):
        ap.add_argument('--'+seat, choices=LEVELS, default='lunatic')
    ap.add_argument('--stop-on-stall', action='store_true',
                    help='end inconclusively on repeated guards after 5,400 ticks without HP loss or score change')
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='inspect source and DLL without creating files or starting Wine')
    mode.add_argument('--collect', metavar='RUN', help='recover a completed run after closing the watcher')
    args = ap.parse_args(argv)
    try:
        out = args.out.expanduser().resolve()
        if args.collect:
            if not re.fullmatch('[0-9a-f]{16}', args.collect):
                raise ValueError('Supply the 16-character run ID printed at launch.')
            pack = private(out, '.pack/Soku')
            _, target = settings(pack)
            return collect(private(pack, target.parent/'Duels'/args.collect), out)
        game = args.game.expanduser().resolve(strict=True)
        if game == out or game in out.parents or out in game.parents:
            raise ValueError('Use a separate --out away from the game folder.')
        cfg, target = settings(game)
        dll = client(args.dll)
        print(f'Game {game}\nClient {dll}\nTest folder {out}')
        if args.check:
            print('PASS | pack layout and 3J.1a DLL marker. No game launched.')
            return 0
        wine = shutil.which(args.wine)
        if not wine:
            raise ValueError(f'Wine executable unavailable. Check --wine {args.wine}')
        wine = os.path.abspath(wine)
        if running():
            raise ValueError('Close Soku, SokuLauncher and th123_ai.exe before starting a duel.')
        out.mkdir(parents=True, exist_ok=True, mode=0o700)
        with private(out, '.lock').open('a') as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            pack = stage(game, out, dll, cfg, target)
            run = secrets.token_hex(8)
            levels = LEVELS[args.p1] + LEVELS[args.p2]
            folder = private(pack, target.parent/'Duels'/run)
            folder.mkdir(parents=True)
            write_build(pack, folder, cfg)
            version = EARLY if args.stop_on_stall else MONITOR
            (folder/'request.txt').write_text(f'{version} {levels}\n', encoding='ascii')
            print(f'Run {run} | {levels}\nRaw files {folder}\nWaiting for the 3J.1a module...', flush=True)
            with (folder/'wine.log').open('wb') as log:
                proc = subprocess.Popen([wine, './th123e.exe'], cwd=pack, env=child_env(run),
                                        stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                                        start_new_session=True)
            try:
                wait_for_match(proc, folder, levels, version)
                return collect(folder, out)
            finally:
                print('Close the game normally before another run. The watcher never kills the game.')
                print(f'If needed, recover this result with --collect {run} and the same --out.')
    except KeyboardInterrupt:
        print('Stopped watching. A running duel may still be active.')
        return 130
    except (OSError, ValueError, KeyError, TypeError, IndexError) as e:
        print(f'FAIL | {e}')
        return 1
