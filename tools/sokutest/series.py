"""Stage 3J.2 | Record a local matchup, replay it and resume offline queues."""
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

from . import duel, holds

OBS, AUTO, BATCH = duel.ROUTES
INPUT_BUILD = 'SOKU-3J2B-INPUTS'  # unchanged select input format
TITLE_BUILD = 'SOKU-3J2H-TITLE'
INCONCLUSIVE = ('repeated-guard-stall', 'live-tick-limit')
ERRORS = (OSError, ValueError, KeyError, TypeError, IndexError, AttributeError)


def identifier(value):
    if not re.fullmatch('[0-9a-f]{16}', value):
        raise ValueError('Expected a 16-character lowercase hexadecimal run or queue ID')
    return value


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def save(path, data):
    path.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as d:
        tmp = Path(d)/'record'
        with tmp.open('w', encoding='utf-8') as f:
            json.dump(data, f, indent=2)
            f.write('\n')
            f.flush()
            os.fsync(f.fileno())
        tmp.replace(path)
    fd = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def recipe(menu, *, expand_holds=False):
    target, steps, sub = menu['target'], menu['steps'], menu['submode']
    if expand_holds and menu['issue'] == 'held-menu-key':
        steps = holds.expand(menu,INPUT_BUILD)
    elif not menu['usable'] or not menu['verified'] or menu['issue'] or menu['error']:
        raise ValueError('Unusable selection. '+(menu['issue'] or menu['error'] or 'No menu taps recorded.'))
    if len(target) != 5 or not 1 <= len(steps) <= 128 or sub not in (0,1):
        raise ValueError('Bad route length or submode')
    rows = [target+[sub,len(steps)], *steps]
    if any(type(n) is not int or not -2**31 <= n < 2**31 for row in rows for n in row):
        raise ValueError('Invalid route value')
    if (any(n not in range(20) for n in target[:2]) or any(n not in range(4) for n in target[2:4])
            or target[4] not in (*range(6),*range(10,19),*range(30,35))):
        raise ValueError('Choose fixed roster fighters, deck slots and a normal stage')
    if any(len(row) != 10 or row[8] not in range(1,6) or row[9] not in range(1,6) for row in steps):
        raise ValueError('Bad key or input channel in selection')
    if any(row[8] > 2 for row in steps):
        probe = menu.get('input_probe',{})
        if (probe.get('build') != INPUT_BUILD or sub != 1 or steps[0][8] != 3 or steps[-1][8:] != [5,5]
                or not all(probe.get('single_map_ticks',[])) or len(probe.get('single_map_ticks',[])) != 3):
            raise ValueError('Incomplete single-map selection')
        previous = 3
        for i,row in enumerate(steps):
            left,right,channel = row[2],row[3],row[8]
            valid = {3:left in (0,1,3) and right == 0, 4:left == 3 and right in (0,1),
                     5:left == 3 and right in (1,3)}
            if not valid.get(channel) or (channel != previous and
                    (channel != previous+1 or steps[i-1][9] != 5)):
                raise ValueError('Unverified menu input handoff')
            previous = channel
    if menu['sent'] != (0 if menu['mode'] == 1 else len(steps)):
        raise ValueError('Incomplete menu input delivery')
    return ''.join(' '.join(map(str,row))+'\n' for row in rows)


def classify(folder, version, *, allow_partial_menu=False, expand_holds=False):
    """Accept a verified menu outcome independently of combat strength."""
    run = identifier(folder.name)
    if (folder/'error.txt').exists():
        raise ValueError('Module error. '+(folder/'error.txt').read_text().strip())
    kind, levels = (folder/'request.txt').read_text().split()
    if kind != version or not re.fullmatch('[HL]{2}', levels):
        raise ValueError(f'Expected a {version} run, got {kind}')
    if (folder/'ready.txt').read_text().strip() != f'{kind} {run} {levels}':
        raise ValueError('Wrong run handshake')
    menu = read(folder/'selection.json')
    data = read(folder/'result.json')
    first, p, q = data['selection'], data['p1'], data['p2']
    if (not first or menu['run'] != run or data['run'] != run or data['runner'] != '3J.1'
            or menu['mode'] != duel.ROUTES.index(kind)+1 or not menu['verified'] or menu['phase'] != 4
            or not data['progress']['early_stop'] or not data['delivery_ok'] or not data['traces_saved']):
        raise ValueError('Wrong run identity, selection or delivery')
    target = first['fighter_ids']+first['deck_slots']+[first['stage']]
    if (any(menu[k] != target for k in ('target','selected','live')) or
            [p['id'],q['id'],data['stage']] != [target[0],target[1],target[4]]):
        raise ValueError('Selection and result disagree')
    # Menu completeness governs replay eligibility only. A manual start
    # still has to pass every fighter, deck, stage and battle check.
    partial = (allow_partial_menu and kind == OBS and not menu['usable']
               and not menu['error'] and menu['sent'] == 0)
    route = None if partial else recipe(menu,expand_holds=expand_holds and kind==OBS)
    if kind != OBS and (folder/'route.txt').read_text() != route:
        raise ValueError('Requested and executed routes differ')
    if kind != OBS:
        probe = menu.get('title_probe',{})
        planned = (folder/'title.txt').read_text()
        if (probe.get('build') != TITLE_BUILD or menu['title'][1:] != [3,2,3]
                or (planned == 'M\n' and (kind != AUTO or probe['replay'] is not False))
                or (planned != 'M\n' and (probe['replay'] is not True or planned != title_plan(menu)))):
            raise ValueError('Native title evidence differs from the plan')
    passed = (folder/'review.txt').read_text().splitlines()[1].startswith('PASS |')
    if passed and duel.valid(data, levels) and data['terminal_score']:
        outcome = 'finished'
    elif (data['reason'] in INCONCLUSIVE and data['status'] == 'aborted' and data['winner'] == 'none'
          and not data['terminal_score'] and not data['clean_delivery'] and data['paired'] > 0
          and not any(data[k] for k in ('partial','blocked','frame_gaps','invalid_maps'))
          and all(duel.LEVELS.get(side['level'].lower()) == level and 0 <= side['score'] < 2
                  and side['inputs'] == side['maps'] == data['paired'] and side['active_inputs'] > 0
                  and not side['replaced'] and not side['suspended'] for side,level in zip((p,q),levels))):
        outcome = data['reason']
    else:
        raise ValueError('Inspect review.txt before continuing. No verified finish or clean inconclusive stop.')
    hashes = read(folder/'build.json')['sha256']
    if not hashes:
        raise ValueError('Missing build fingerprint')
    return dict(outcome=outcome, route=route, levels=levels, target=target, hashes=hashes)


def paired_title_plan(probe, ticks):
    """Accept only the native state-2 sequence, including any opening A."""
    info = probe.get('menu')
    n = probe['goal']
    replay = probe.get('replay')
    fields = ('samples','paired_samples','direct_refs','steps','sdk_edges','poll_edges',
              'conflicts','unsafe','pulses','reference','flags','changes','device','poll_pulses')
    if (not isinstance(info,dict) or type(replay) is not bool
            or any(type(info.get(k)) is not int or info[k]<0 for k in fields)
            or any(type(probe.get(k)) is not int or probe[k] for k in
                   ('multiple','missing','null_refs','unfocused','blocked','outside','unsafe'))
            or not ticks==probe['polls']==probe['unmatched']
            or not ticks-1==probe['bound']==info['samples']==info['direct_refs']==info['paired_samples']
            or info['reference'] not in (1,2,3) or info['flags']>7 or info['changes']
            or info['conflicts'] or info['unsafe'] or info['steps']!=n
            or info['pulses']!=(n if replay else 0)
            or info['device']>255 or info['poll_pulses']!=info['pulses']
            or info['sdk_edges']!=n or info['poll_edges']!=(0 if replay else n)):
        return None
    wake = n-4
    if probe['states'] != [0]*wake+[2]*4:
        return None
    # Compare the controller press and the matching SDK edge with the
    # immediate response. Only the final A may return SCENE_SELECT.
    events = info.get('events')
    if not isinstance(events,list) or not n<=len(events)<=16:
        return None
    expected = [(0,0,5,0)]*wake+[(i,2,4,i+1) for i in range(3)]+[(3,2,5,3)]
    step = last = 0
    for row in events:
        if not isinstance(row,list) or len(row)!=8 or any(type(v) is not int for v in row):
            return None
        tick,pos,state,poll,sdk,pulse,after,status = row
        if not last<tick<=ticks or step>=n:
            return None
        if not wake and not step and not last and row[1:]==[0,0,0,0,0,0,2]:
            last = tick
            continue
        key = pulse if replay else sdk
        if (tick-last<2 or status!=2 or (pos,state,key,after)!=expected[step]
                or (replay and (poll or sdk!=pulse)) or (not replay and (pulse or poll!=sdk))):
            return None
        step += 1
        last = tick
    if step!=n or last!=ticks:
        return None
    return f"P {wake} {info['reference']} {info['flags']} {info['device']}\n"


def title_plan(menu):
    evidence = menu.get('title_probe',{})
    if not isinstance(evidence,dict):
        return None
    source = evidence.get('source')
    states = evidence.get('states')
    counts = evidence.get('source_polls')
    title = menu.get('title')
    n = evidence.get('goal')
    if (evidence.get('build') != TITLE_BUILD or type(n) is not int or n not in (4,5)
            or type(evidence.get('steps')) is not int or evidence['steps']!=n
            or evidence.get('invalid') is not False or type(source) is not int or source not in range(1,8)
            or not isinstance(title,list) or any(type(v) is not int for v in title) or title[1:]!=[3,2,3]
            or not isinstance(states,list) or len(states)!=n or any(type(v) is not int for v in states)
            or not isinstance(counts,list) or len(counts) != 4
            or any(type(v) is not int or v<0 for v in counts)
            or any(type(evidence.get(k)) is not int for k in ('bound','polls','unmatched'))
            or not n <= evidence['bound'] <= evidence['polls'] or (source<=4 and counts[source-1] < n)
            or evidence['unmatched'] < 0 or sum(counts)+evidence['unmatched'] != evidence['polls']):
        return None
    if source==7:
        return paired_title_plan(evidence,title[0])
    if n!=4 or any(v not in (0,1) for v in states):
        return None
    # Menu-only observations have no proven controller to confirm VS Player.
    if source in (5,6):
        return None
    return 'R '+' '.join(map(str,[*states,source]))+'\n'


def source(out, run, version, *, expand_holds=False, assisted=False):
    folder = duel.private(out,identifier(run))
    item = classify(folder,version,expand_holds=expand_holds)
    menu = read(folder/'selection.json')
    item['title'] = title_plan(menu)
    if version == AUTO:
        if not item['title']:
            raise ValueError('No complete native title path. Use --learn-title on the original observation.')
        if not assisted and not menu['title_probe']['replay']:
            raise ValueError(f'First validate the native title with --auto {run}')
    if expand_holds and version == OBS and menu['issue'] == 'held-menu-key':
        count = len(menu['steps'])
        total = len(item['route'].splitlines())-1
        print(f'Menu plan | {count} recorded + {total-count} repeated = {total} state-checked taps')
    item['source'] = run
    return item


def pilot(out, run, *, expand_holds=False, learn_title=False):
    folder = duel.private(out,identifier(run))
    version = (folder/'request.txt').read_text().split()[0]
    if version not in (OBS,AUTO) or (version != OBS and (expand_holds or learn_title)):
        raise ValueError('Use an observation for --learn-title or --expand-holds, or replay a pilot ID alone')
    spec = source(out,run,version,expand_holds=expand_holds,assisted=True)
    if learn_title:
        menu = read(folder/'selection.json')
        if (menu.get('input_probe',{}).get('build') != INPUT_BUILD
                or menu['title'][1:] != [3,2,3]):
            raise ValueError('Expected a verified VS Player recording with 3J.2b selection inputs')
        spec['title'] = 'M\n'
    if not spec['title']:
        raise ValueError('No native title steps recorded. Add --learn-title for one assisted start.')
    return spec


def mismatch_plan(out, run):
    """Keep every verified tap. Change only the expected stage in a fresh request."""
    spec = source(out,run,AUTO)
    if spec['outcome'] != 'finished':
        raise ValueError('Use a finished automatic pilot for the selection check')
    header, taps = spec['route'].split('\n',1)
    fields = header.split()
    original = spec['target']
    stage = 0 if original[4] != 0 else 1
    fields[4] = str(stage)
    return dict(spec,original=original,target=original[:4]+[stage],route=' '.join(fields)+'\n'+taps)


def verify_mismatch(folder, spec):
    # The DLL can also report selection-mismatch for a missing menu tap.
    # Require the original selection and the entire planned route at loading.
    menu = read(folder/'selection.json')
    header, *steps = [list(map(int,row.split())) for row in spec['route'].splitlines()]
    if ((folder/'error.txt').read_text().strip() != 'selection-mismatch'
            or (folder/'ready.txt').read_text().strip() != f"{AUTO} {folder.name} {spec['levels']}"
            or menu['run'] != folder.name or menu['mode'] != 2 or menu['phase'] != 2
            or menu['error'] != 'selection-mismatch' or menu['verified'] is not False or menu['usable'] is not False
            or menu['target'] != spec['target'] or menu['selected'] != spec['original']
            or menu['live'] != [-1]*5 or menu['submode'] != header[5]
            or menu['sent'] != len(steps) or menu['steps'] != steps
            or menu['title_probe']['replay'] is not True or title_plan(menu) != spec['title']
            or (folder/'started.txt').exists() or (folder/'result.json').exists()):
        raise ValueError('Unexpected selection check evidence. Inspect diagnostics before continuing.')
    print(f"PASS | selection-mismatch before battle | {menu['sent']} taps | no match counted")


def check_build(folder, kind, spec, *, prepare=False):
    old, new = spec['hashes'], read(folder/'build.json')['sha256']
    record = folder/'client-change.json'
    if new == old and not record.exists():
        return
    # A single supervised OBS -> AUTO transition may replace only the
    # mod. No exemptions for the game, loader, config, other mods or queues.
    mods = [k for k in old if k.replace('\\','/').lower() == duel.LOBBY]
    if (kind != AUTO or spec.get('title') != 'M\n' or len(mods) != 1
            or old.keys() != new.keys() or old == new
            or any(old[k] != new[k] for k in old if k != mods[0])
            or not all(re.fullmatch('[0-9a-f]{64}',m[mods[0]]) for m in (old,new))):
        raise ValueError('Build mismatch. Only --learn-title can change the client alone.')
    change = dict(source=spec['source'],run=folder.name,old=old[mods[0]],new=new[mods[0]],build=TITLE_BUILD)
    if prepare:
        if record.exists():
            raise ValueError('Unexpected prior client-change record')
        save(record,change)
        print('Assisted pilot | 3J.2h client changed | other staged hashes match')
    elif read(record) != change:
        raise ValueError('Client change disagrees with the original observation')


def signature(spec):
    return hashlib.sha256(json.dumps(spec, sort_keys=True).encode()).hexdigest()


def released(folder):
    if not (folder/'release.json').exists():
        return False
    evidence = read(folder/'release.json')
    result = read(folder/'result.json')
    moves = evidence['isolated_movement']
    return (evidence.get('verified',True) is True  # legacy records were success-only
            and evidence['run'] == folder.name == result['run'] and evidence['neutral'] >= 15
            and len(moves) == 2 and min(moves) >= 3 and evidence['paired'] == result['paired']
            and result['terminal_score'] and result['clean_delivery'])


def title_overshoot(probe):
    """Explain a witnessed extra Down. Never turn a rejected capture into a plan."""
    if (probe.get('build') != TITLE_BUILD or probe.get('source') != 7
            or probe.get('replay') is not False or probe.get('invalid') is not True):
        return None
    detail = probe.get('menu')
    events = detail.get('events') if isinstance(detail,dict) else None
    if not isinstance(events,list):
        return None
    for row in events:
        # State 2, controller and SDK both report Down, no injected pulse.
        if (isinstance(row,list) and len(row)==8 and all(type(v) is int for v in row)
                and row[1:]==[3,2,4,4,0,4,2] and row[0]>0):
            return (f'Title | extra Down moved past VS Player at tick {row[0]} (3 to 4). '
                    'From Story, stop after three Down taps and confirm with A.')
    return None


def replay_command(run, expand, learn):
    command = f'python3 tools/soku-3j2.py --auto {run}'
    if expand:
        command += ' --expand-holds'
    if learn:
        command += ' --learn-title'
    return command


def title_retry_advice(out, spec, probe):
    hint = title_overshoot(probe)
    if not hint or spec is None:
        return False
    print(hint)
    # Only suggest re-learning from the verified observation. A finished
    # assisted fight with an invalid title can never be its own source.
    try:
        run = identifier(spec['source'])
        menu = read(duel.private(out,run)/'selection.json')
        expand = menu.get('issue') == 'held-menu-key'
        if pilot(out,run,expand_holds=expand,learn_title=True) != spec:
            return False
    except ERRORS:
        return False
    command = replay_command(run,expand,True)
    print(f'Check title retry | {command} --dry-run')
    print(f'Retry assisted title | {command}')
    return True


def observation_advice(out, folder, menu):
    # A valid fight, a reconstructible selection and a usable title are
    # independent. Check the same saved evidence as --auto without writing
    # a new route, launching a game or changing the observation.
    expand = menu.get('issue') == 'held-menu-key'
    try:
        learn = title_plan(menu) is None
        if learn:
            probe = menu.get('title_probe') or {}
            detail = probe.get('menu') or {}
            print(f"Title | new capture required | invalid {probe.get('invalid')} | "
                  f"SDK edges {detail.get('sdk_edges')} | outside {probe.get('outside')} | "
                  f"unfocused {probe.get('unfocused')}")
            hint = title_overshoot(probe)
            if hint:
                print(hint)
        pilot(out,folder.name,expand_holds=expand,learn_title=learn)
    except ERRORS as exc:
        print('Observation saved | automatic replay unavailable |',exc)
        print('Inspect',folder/'selection.json')
        return
    command = replay_command(folder.name,expand,learn)
    if expand:
        print(f'Check recovered route | {command} --dry-run')
    print(f'Next single replay | {command}')


def collect(folder, out, kind, spec=None):
    # An interrupted battle can publish both an error and an aborted
    # result. Keep it out of the archive even on an explicit --collect.
    check_stop(folder,out)
    duel.collect(folder, out)
    dest = duel.private(out,folder.name)
    if kind == OBS:
        if dest != folder and not released(dest) and (folder/'release.json').is_file():
            evidence = read(folder/'release.json')
            if evidence['run'] == folder.name:
                save(dest/'release.json',evidence)
        status = read(dest/'release.json').get('status') if (dest/'release.json').exists() else None
        print('Rematch | '+('both seats moved separately with AI count frozen' if released(dest)
                             else 'unverified | '+(status or 'no movement record')))
    info = classify(dest, kind, allow_partial_menu=(kind == OBS))
    if spec is not None:
        check_build(dest,kind,spec)
        if ((dest/'source.txt').read_text().strip() != spec['source']
                or (dest/'title.txt').read_text() != spec['title']
                or any(info[k] != spec[k] for k in ('levels','route','target'))):
            raise ValueError('Archive differs from requested title, route or levels')
    if kind == OBS:
        menu = read(dest/'selection.json')
        probe = menu.get('input_probe')
        if probe:
            if any(probe.get('single_map_ticks',[])):
                print(f"Menu | left/shared/right ticks {probe['single_map_ticks']} | total taps {len(menu['steps'])}")
            else:
                print(f"Menu | both maps {probe['both']}/{menu['ticks']} | P1/P2 taps {probe['taps']}")
        observation_advice(out,dest,menu)
    if kind == AUTO:
        if (dest/'title.txt').read_text() == 'M\n':
            menu = read(dest/'selection.json')
            print(f'Assisted title | verified automatic selection | {folder.name}')
            if title_plan(menu):
                print(f'Next full pilot | python3 tools/soku-3j2.py --auto {folder.name}')
            else:
                probe = menu.get('title_probe',{})
                if not title_retry_advice(out,spec,probe):
                    print('No complete title path. Share the selection record from this run |',dest/'selection.json')
                print('Title diagnostics |',probe)
        else:
            print(f'Validated automatic selection | {folder.name}')
    if kind == BATCH:
        if info['outcome'] == 'finished':
            print('Batch | Final score verified and archived. The game can close before the victory screen.', flush=True)
        else:
            print(f"Batch | Inconclusive ({info['outcome']}). No winner recorded.", flush=True)
    return info['outcome']


def wait_release(proc, folder):
    if read(folder/'result.json')['clean_delivery']:
        print('Choose Rematch. At 0-0 wait one second, walk P1 alone, release, then walk P2 alone. '
              'Close normally after both movements.', flush=True)
        until = time.monotonic()+150
        last = None
        while time.monotonic() < until:
            if (folder/'release.json').is_file():
                if released(folder):
                    print('Rematch movement verified. Close the game normally.',flush=True)
                    break
                status = read(folder/'release.json').get('status')
                if status != last:
                    print('Rematch |',status,flush=True)
                    last = status
            if proc.poll() is not None and not duel.running():
                break
            time.sleep(.25)


def wait_exit(proc):
    until = time.monotonic()+30
    while proc.poll() is None or duel.running():
        if time.monotonic() >= until:
            raise ValueError('Game still open. Close normally before resuming this queue.')
        time.sleep(.3)


def diagnostics(folder, out):
    # Keep failed attempts separate from final archives. A watcher timeout can
    # precede a valid result. Recovery always reads the original raw folder.
    if not folder.is_dir():
        return
    dest = duel.private(out,Path('diagnostics')/identifier(folder.name))
    dest.mkdir(exist_ok=True, parents=True)
    names = ('selection.json','error.txt','request.txt','ready.txt','source.txt','build.json','route.txt',
             'progress.json','title.txt','client-change.json','mismatch.json')
    if (folder/'error.txt').is_file() or (folder/'mismatch.json').is_file():
        names += ('started.txt','result.json')
    for name in names:
        path = duel.private(folder,name)
        if path.is_file() and not (dest/name).exists():
            with (dest/name).open('xb') as f:
                f.write(path.read_bytes())
    print('Diagnostics |', dest, flush=True)


class SafetyStop(ValueError):
    """Terminal attempt. Halt this invocation until explicit user resume."""


def check_stop(folder, out):
    error = folder/'error.txt'
    if error.is_file():
        diagnostics(folder,out)
        raise SafetyStop(error.read_text().strip())


class Worker:
    def __init__(self, pack, target, cfg, wine, out):
        self.pack, self.cfg, self.wine, self.out = pack, cfg, wine, out
        self.base = duel.private(pack, target.parent/'Duels')

    def run(self, run, kind, spec, recover=False):
        folder = duel.private(self.base,identifier(run))
        if duel.running():
            raise ValueError('Another Soku process is still open. Close it normally.')
        if recover:
            check_stop(folder,self.out)
            if (folder/'result.json').is_file():
                return collect(folder,self.out,kind,spec)
            if (self.out/run/'result.json').is_file():
                return collect(duel.private(self.out,run),self.out,kind,spec)
            diagnostics(folder,self.out)
            return 'incomplete'
        folder.mkdir(parents=True)
        duel.write_build(self.pack,folder,self.cfg)
        mismatch = kind == AUTO and 'original' in spec
        if kind != OBS:
            check_build(folder,kind,spec,prepare=True)
            if mismatch:
                save(folder/'mismatch.json',dict(original=spec['original'],expected=spec['target']))
            (folder/'title.txt').write_text(spec['title'],encoding='ascii')
            (folder/'route.txt').write_text(spec['route'],encoding='ascii')
            (folder/'source.txt').write_text(spec['source']+'\n',encoding='ascii')
        levels = spec['levels']
        (folder/'request.txt').write_text(f'{kind} {levels}\n',encoding='ascii')
        print(f'Run {run} | {levels} | {kind}\nRaw files {folder}',flush=True)
        if kind == OBS:
            print('Use separate short taps. After the match choose Rematch, wait one second, '
                  'walk P1 alone, release, then walk P2 alone.',flush=True)
        with (folder/'wine.log').open('wb') as log:
            proc = subprocess.Popen([self.wine,'./th123e.exe'],cwd=self.pack,env=duel.child_env(run),
                                    stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,
                                    start_new_session=True)
        try:
            duel.wait_for_match(proc,folder,levels,kind,expect_rejection=mismatch)
            if mismatch:
                raise ValueError('Unexpected result during selection check. Close the game normally.')
            if kind == OBS:
                wait_release(proc,folder)
            outcome = collect(folder,self.out,kind,None if kind==OBS else spec)
            if kind == BATCH:
                wait_exit(proc)
            return outcome
        except SafetyStop:
            raise  # check_stop already preserved the diagnostics
        except ERRORS as exc:
            diagnostics(folder,self.out)
            if (folder/'error.txt').is_file():
                if mismatch and str(exc)=='selection-mismatch':
                    verify_mismatch(folder,spec)
                    return 'selection-mismatch'
                raise SafetyStop(str(exc)) from exc
            if (kind == BATCH and not (folder/'result.json').exists() and proc.poll() is not None
                    and not duel.running() and str(exc).startswith('Game exited before a result')):
                return 'incomplete'
            raise
        finally:
            if kind != BATCH:
                if proc.poll() is None or duel.running():
                    print('Close the game normally.')
                if not mismatch and (folder/'result.json').is_file() and not (folder/'error.txt').exists():
                    print(f'Check a saved result with --collect {run}.')


def new_queue(specs, repeat, retries):
    if not specs or not 1 <= repeat <= 1000 or len(specs)*repeat > 1000 or not 0 <= retries <= 2:
        raise ValueError('Use 1–1000 total matches and 0–2 retries')
    return dict(version='3J.2', queue=secrets.token_hex(8), retries=retries,
                jobs=[dict(id=i, source=s['source'], digest=signature(s), attempts=[])
                      for i,s in enumerate(specs*repeat,1)])


def state(job, retries):
    attempts = job['attempts']
    if not attempts:
        return 'pending'
    last = attempts[-1]['state']
    if last == 'stopped':
        return 'failed'
    if last == 'incomplete':
        return 'failed' if len(attempts) > retries else 'pending'
    return last


def audit(plan):
    if (plan['version'] != '3J.2' or plan['retries'] not in (0,1,2) or
            not 1 <= len(plan['jobs']) <= 1000):
        raise ValueError('Bad queue format')
    seen = {identifier(job['source']) for job in plan['jobs']}
    waiting = False
    counts = dict.fromkeys(('finished',*INCONCLUSIVE,'failed','pending','running'),0)
    for n, job in enumerate(plan['jobs'],1):
        attempts = job['attempts']
        if waiting and attempts:
            raise ValueError('Out-of-order attempt after a pending or running request')
        if n != job['id'] or len(attempts) > 1+plan['retries']:
            raise ValueError('Duplicate or missing request, or retry budget exceeded')
        for i,entry in enumerate(attempts):
            run = identifier(entry['run'])
            if (run in seen or (i+1<len(attempts) and entry['state'] != 'incomplete')
                    or entry['state'] not in ('running','incomplete','stopped','finished',*INCONCLUSIVE)):
                raise ValueError('Invalid attempt history')
            seen.add(run)
        outcome = state(job,plan['retries'])
        if outcome in ('pending','running'):
            waiting = True
        counts[outcome] += 1
    return counts


def verify_completed(out, plan, specs):
    # A terminal journal entry needs the matching independent archive.
    for job in plan['jobs']:
        outcome = state(job,plan['retries'])
        if outcome in ('finished',*INCONCLUSIVE):
            last = job['attempts'][-1]
            dest = duel.private(out,identifier(last['run']))
            actual = classify(dest,BATCH)
            spec = specs[job['source']]
            if (actual['outcome'] != outcome or (dest/'source.txt').read_text().strip() != job['source']
                    or (dest/'title.txt').read_text() != spec['title']
                    or any(actual[k] != spec[k] for k in ('levels','route','hashes','target'))):
                raise ValueError('Journal and completed attempt disagree. Inspect '+last['run'])


def check_three(items):
    """The fixed 3J.2 validation order, independent of arbitrary user queues."""
    expected = (
        ('original', 'LH', [14,1,0,0,5]),
        ('swapped', 'HL', [1,14,0,0,5]),
        ('mirror', 'LH', [14,14,0,0,5]),
    )
    if len(items) != len(expected):
        raise ValueError('Expected the original, swapped and mirror automatic pilots in order')
    for item,(name,levels,target) in zip(items,expected):
        if item['levels'] != levels or item['target'] != target:
            raise ValueError(f"Expected {name} {levels} {target}, got {item['source']} "
                             f"{item['levels']} {item['target']}")


def recovery_trial(out, plan, specs):
    """Require three independently archived starts before scheduling ten."""
    counts = audit(plan)
    ordered = [specs[job['source']] for job in plan['jobs']]
    check_three(ordered)
    if (counts['finished'] < 2 or counts['running'] or counts['failed'] or counts['pending']
            or any(len(job['attempts']) != 1 for job in plan['jobs'])):
        raise ValueError('Need three consecutive validated starts without retries and at least two natural finishes')
    verify_completed(out,plan,specs)
    trial = new_queue(ordered*3+ordered[:1],1,1)
    trial['test_resume_from'] = plan['queue']
    return trial


def execute(plan, path, specs, worker):
    # Save intent before spawning. A previously started job must be reconciled
    # against its own raw directory before a fresh attempt can be allocated.
    audit(plan)
    for job in plan['jobs']:
        if signature(specs[job['source']]) != job['digest']:
            raise ValueError('Source run changed since the queue was created')
    for job in plan['jobs']:
        spec = specs[job['source']]
        while state(job,plan['retries']) in ('pending','running'):
            recover = state(job,plan['retries']) == 'running'
            if not recover:
                job['attempts'].append(dict(run=secrets.token_hex(8),state='running'))
                save(path,plan)
            item = job['attempts'][-1]
            print(f"Request {job['id']}/{len(plan['jobs'])} | attempt {len(job['attempts'])} | "
                  f"{item['run']} | {'recover' if recover else 'start'}",flush=True)
            try:
                result = worker.run(item['run'],BATCH,spec,recover)
            except ERRORS as exc:
                # Preserve this ID. Never retry uncertain, still active, or
                # mismatched game states behind the user's back.
                item['error'] = str(exc)
                if isinstance(exc,SafetyStop):
                    item['state'] = 'stopped'
                save(path,plan)
                raise
            if (plan.get('test_resume_from') and job['id']==5 and not recover
                    and result in ('finished',*INCONCLUSIVE)):
                # The archive and process exit are confirmed. Deliberately leave
                # the original running entry on disk to exercise reconciliation.
                print(f"Planned interruption | request 5 archived as {item['run']} | journal still running")
                print(f"Resume this queue | python3 tools/soku-3j2.py --resume {plan['queue']}")
                return 130
            item['state'] = result
            save(path,plan)
            if state(job,plan['retries']) == 'failed':
                print('No result. Retry budget exhausted for this request.')
    counts = audit(plan)
    print('Reconciled |', counts)
    return 2 if counts['failed'] or any(counts[r] for r in INCONCLUSIVE) else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--check',action='store_true',help='inspect pack and DLL only')
    mode.add_argument('--observe',action='store_true',help='record manual selection and watch control release')
    mode.add_argument('--auto',metavar='SOURCE_ID',help='one match from an observation or assisted pilot')
    parser.add_argument('--learn-title',action='store_true',
                        help='with --auto OBS_ID, choose VS Player manually before automatic selection')
    mode.add_argument('--queue',nargs='+',metavar='AUTO_ID',help='ordered list of verified automatic runs')
    mode.add_argument('--three',nargs=3,metavar=('ORIGINAL','SWAPPED','MIRROR'),
                      help='verify and run the three 3J.2 automatic pilots in order')
    mode.add_argument('--test-resume',metavar='THREE_QUEUE_ID',
                      help='schedule ten from three verified starts and interrupt after the fifth archive')
    mode.add_argument('--test-mismatch',metavar='AUTO_ID',
                      help='replay one verified selection and require rejection of a different expected stage')
    mode.add_argument('--resume',metavar='QUEUE_ID',help='recover the last attempt and continue')
    mode.add_argument('--collect',metavar='RUN_ID',help='recover a completed individual run')
    parser.add_argument('--expand-holds',action='store_true',
                        help='with --auto, expand verified single-map direction repeats into separate taps')
    parser.add_argument('--dry-run',action='store_true',help='validate a plan without launching or writing')
    parser.add_argument('--repeat',type=int,help='repeat the entire new queue in order')
    parser.add_argument('--retries',type=int,choices=(0,1,2),help='additional attempts for incomplete runs')
    for seat in ('p1','p2'):
        parser.add_argument('--'+seat,choices=duel.LEVELS,help='observer only, defaults to Lunatic vs Hard')
    parser.add_argument('--game',type=Path,default=duel.GAME)
    parser.add_argument('--out',type=Path,default=Path.home()/'Soku-duels')
    parser.add_argument('--dll',type=Path)
    parser.add_argument('--wine',default='wine')
    args = parser.parse_args(argv)
    if args.learn_title and not args.auto:
        parser.error('--learn-title is only available with a single --auto pilot')
    if args.expand_holds and not args.auto:
        parser.error('--expand-holds is only available with a single --auto pilot')
    if not args.observe and (args.p1 or args.p2):
        parser.error('Only --observe sets levels. Replays inherit the original levels.')
    if not args.queue and (args.repeat is not None or args.retries is not None):
        parser.error('--repeat and --retries apply only to new queues')
    if args.dry_run and not (args.auto or args.queue or args.three or args.test_resume or args.resume or args.test_mismatch):
        parser.error('Use --dry-run with --auto, --queue, --three, --test-resume, --test-mismatch or --resume')
    try:
        out = args.out.expanduser().resolve()
        if args.collect is not None:
            pack = duel.private(out,'.pack/Soku')
            _,target = duel.settings(pack)
            folder = duel.private(pack,target.parent/'Duels'/identifier(args.collect))
            kind = (folder/'request.txt').read_text().split()[0]
            if kind not in (OBS,AUTO):
                raise ValueError('Use --resume for queues and soku-duel.py for legacy runs')
            # Recovery launches nothing. Re-derive the plan for a strict
            # comparison with route.txt and the executed steps.
            spec = None
            if kind == AUTO:
                prior = identifier((folder/'source.txt').read_text().strip())
                origin = duel.private(out,prior)
                obs = (origin/'request.txt').read_text().split()[0] == OBS
                spec = pilot(out,prior,expand_holds=obs,learn_title=(folder/'title.txt').read_text()=='M\n')
            return 0 if collect(folder,out,kind,spec) == 'finished' else 2

        plan = None
        prior_queue = args.resume if args.resume is not None else args.test_resume
        if prior_queue is not None:
            path = duel.private(out,'queues/'+identifier(prior_queue)+'.json')
            prior_path = path
            prior_plan = plan = read(path)
            if plan['queue'] != prior_queue:
                raise ValueError('Queue identity mismatch')
            counts = audit(plan)
            attempts = sum(len(job['attempts']) for job in plan['jobs'])
            retried = sum(max(0,len(job['attempts'])-1) for job in plan['jobs'])
            print(f'Journal | attempts {attempts} | retries used {retried} | requests',counts)
            ids = [job['source'] for job in plan['jobs']]
        else:
            ids = args.queue or args.three or []
        specs = {run:source(out,run,AUTO) for run in dict.fromkeys(ids)}
        if args.three:
            check_three([specs[i] for i in ids])
        if args.queue or args.three:
            repeat = 1 if args.repeat is None else args.repeat
            plan = new_queue([specs[i] for i in ids], repeat, args.retries or 0)
            path = duel.private(out,'queues/'+plan['queue']+'.json')
        if plan:
            if any(item['hashes'] != specs[ids[0]]['hashes'] for item in specs.values()):
                raise ValueError('All queue sources must use the same build and configuration')
            for job in plan['jobs']:
                if signature(specs[job['source']]) != job['digest']:
                    raise ValueError('Source changed. Inspect the original archive.')
            if args.resume and 'test_resume_from' in plan:
                identifier(plan['test_resume_from'])
                check_three([specs[i] for i in ids[:3]])
                if ids != ids[:3]*3+ids[:1] or plan['retries'] != 1:
                    raise ValueError('Unexpected recovery test schedule')
            if args.test_resume:
                plan = recovery_trial(out,plan,specs)
                path = duel.private(out,'queues/'+plan['queue']+'.json')
                print('Recovery test | original, swapped, mirror × 3, then original | interrupt after archive 5')
            if args.resume and args.dry_run:
                verify_completed(out,plan,specs)
                print('Checked completed archives. Running attempts are reconciled only on resume.')
            print(f"Requests {len(plan['jobs'])} | retry limit per request {plan['retries']}")
            for run,spec in specs.items():
                print(run,spec['levels'],spec['target'])
        elif args.test_mismatch is not None:
            spec = mismatch_plan(out,args.test_mismatch)
            print('Selection safety check | recorded',spec['original'],'| deliberately expect',spec['target'])
            print('Keep controls neutral. Expect selection-mismatch before AI control. Close normally after the report.')
        elif args.auto is not None:
            spec = pilot(out,args.auto,expand_holds=args.expand_holds,learn_title=args.learn_title)
            print('Title | '+('choose offline VS Player manually' if args.learn_title else 'replay verified steps'))
            print(args.auto,spec['levels'],spec['target'])
        elif args.observe:
            spec = dict(levels=duel.LEVELS[args.p1 or 'lunatic']+duel.LEVELS[args.p2 or 'hard'])
        if args.dry_run:
            print('Plan validated against saved archives. Staged build checked at launch.')
            return 0

        game = args.game.expanduser().resolve(strict=True)
        if game == out or game in out.parents or out in game.parents:
            raise ValueError('Keep the private output separate from the game')
        cfg,target = duel.settings(game)
        dll = duel.client(args.dll,TITLE_BUILD)
        print(f'Game {game}\nClient {dll}\nTest folder {out}')
        if args.check:
            print('PASS | pack layout and 32-bit 3J.2h native title DLL marker')
            return 0
        wine = shutil.which(args.wine)
        if not wine:
            raise ValueError('Wine executable unavailable')
        out.mkdir(parents=True,exist_ok=True,mode=0o700)
        with duel.private(out,'.lock').open('a') as lock:
            fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            if duel.running():
                raise ValueError('Close Soku, SokuLauncher and th123_ai.exe before starting.')
            if prior_queue is not None:
                if read(prior_path) != prior_plan:
                    raise ValueError('Queue changed while waiting for the lock. Check its journal again.')
                verify_completed(out,prior_plan,specs)
            pack = duel.stage(game,out,dll,cfg,target)
            duel.client(duel.private(pack,target),TITLE_BUILD)
            worker = Worker(pack,target,cfg,os.path.abspath(wine),out)
            if not plan:
                result = worker.run(secrets.token_hex(8),OBS if args.observe else AUTO,spec)
                if args.test_mismatch is not None:
                    return 0 if result=='selection-mismatch' else 1
                return 0 if result == 'finished' else 2
            if not args.resume:
                if path.exists():
                    raise ValueError('Queue ID collision')
                save(path,plan)
            print(f"Journal {path}\nAfter closing any remaining game, resume with --resume {plan['queue']}",flush=True)
            status = execute(plan,path,specs,worker)
            if args.three:
                counts = audit(plan)
                if counts['finished'] >= 2 and not counts['failed']:
                    print(f"Check recovery plan | python3 tools/soku-3j2.py --test-resume {plan['queue']} --dry-run")
            return status
    except KeyboardInterrupt:
        print('Watcher interrupted. Let the current game finish or close it normally before resuming.')
        return 130
    except ERRORS as exc:
        print(f'FAIL | {exc}')
        return 1
