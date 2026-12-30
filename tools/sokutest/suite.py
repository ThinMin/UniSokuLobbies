"""Native regression runner. Only test fixtures and compiler outputs go in the temporary directory."""
from pathlib import Path
import hashlib
import os
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[1] / 'src' / 'SokuMod'
FIGHTERS = 'Reimu Marisa Sakuya Alice Patchouli Youmu Remilia Yuyuko Yukari Suika Reisen Aya Komachi Iku Tenshi Sanae Cirno Meiling Utsuho Suwako'.split()
REFERENCE = HERE / 'inputs-3G3.sha256'
SAMPLES = 1500


def extract_methods(src):
    menu=(src/'InLobbyMenu.cpp').read_text(encoding='utf-8')
    main=(src/'main.cpp').read_text(encoding='utf-8')
    methods=menu[menu.index('int InLobbyMenu::dispatchCpuArcade('):menu.index('void InLobbyMenu::_initCpuArcade(')]
    start=menu.index('const bool confirm = SokuLib::inputMgrs.input.a == 1;')
    actions=menu[start:menu.index('for (auto &machine : this->_machines)',start)]
    assert actions.count('->_connection->send(')==1 and 'PacketPosition' in actions
    assert not any(v in actions for v in ['PacketGameRequest','setupHost','joinHost','_startHosting','PacketArcade'])
    methods+='\nbool InLobbyMenu::confirmCabinet(Player *me) {\n'+actions+'\n}\nreturn false;\n}\n'
    hook=main[main.index('static void __fastcall KeymapManagerSetInputs('):main.index('int __stdcall Hooked_EndScene')]
    assert hook.index('s_origKeymapManager_SetInputs') < hook.index('memset(&This->input') < hook.index('applyArcadeP2')
    assert main.count('TamperNearJmpOpr(0x40A45D')==1 and 'activeMenu->cpuArcadeAway()' in main
    assert 'activeMenu->sampleArcadeP2(*mgr, currentFrame);' in main and 'activeMenu->suspendArcadeP2();' in main
    # Compile the existing callback body with the platform calling convention and
    # native game function replaced. All lobby suppression and AI ordering stay intact.
    assert 'sampleDuel(*mgr, currentFrame);' in main and 'offlineSession->scene(ret != SokuLib::SCENE_BATTLE);' in main
    assert 'GetEnvironmentVariableA("SOKU_DUEL_3J1"' in main
    title=main[main.index('int __fastcall TitleOnProcess('):main.index('void processCommon(')]
    assert title.index('route().beforeTitle(') < title.index('og_TitleOnProcess') < title.index('route().releaseTitlePulse(') < title.index('route().title(')
    assert 'setBattleMode' not in title and 'SCENE_SELECT' not in title
    methods+=main[main.index('// BEGIN offline duel dispatch'):main.index('// END offline duel dispatch')]+'\n'
    methods+=hook.replace('__fastcall ', '').replace('(This->*s_origKeymapManager_SetInputs)();','nativePoll(This);')
    return methods


def matrix(exe, allow, tmp):
    if sys.byteorder != 'little':
        raise ValueError('The 3G.3 key snapshot requires a little-endian host.')
    golden = REFERENCE.read_text(encoding='ascii').splitlines()
    tag, delivery = golden.pop(0).split()
    if tag != 'Delivery' or len(golden) != 800:
        raise ValueError('Wrong number of cases in the 3G.3 reference')
    actual = tmp / 'matrix.bin'
    with actual.open('wb') as out:
        subprocess.run([exe], cwd=tmp, stdout=out, check=True, timeout=90)
    failures, permitted = [], 0
    with actual.open('rb') as stream:
        for i, expected in enumerate(golden):
            data = stream.read(33 * SAMPLES)
            mode, p1, p2, key = expected.split()
            if (mode,p1,p2) != ('Hard' if i < 400 else 'Lunatic', FIGHTERS[i//20%20], FIGHTERS[i%20]):
                raise ValueError('Invalid matrix order in the 3G.3 reference')
            tag = f'{mode} {p1} vs {p2}'
            if len(data) != 33*SAMPLES or hashlib.sha256(data[::33]).hexdigest() != delivery:
                failures.append(tag + ' (delivery changed)')
            elif hashlib.sha256(data).hexdigest() != key:
                if mode == 'Lunatic' and p2 in allow:
                    permitted += 1
                else:
                    failures.append(tag + ' (inputs changed)')
        if stream.read(1):
            raise ValueError('Unexpected extra matrix samples')
    print(f'Matrix vs 3G.3 | 400 ordered pairs × 2 difficulties × {SAMPLES:,} samples')
    print(f'Identical cases {800-len(failures)-permitted} | allowed changes {permitted} | unexpected {len(failures)}')
    if failures:
        raise ValueError('Check the first changed cases\n' + '\n'.join(failures[:12]))


def run(args):
    if not __debug__:
        raise ValueError('Use Python without -O so fixture assertions run')
    if not (SRC/'ArcadeTrace.hpp').exists() or 'escapeCheck()' not in (SRC/'ArcadeCombat.hpp').read_text(encoding='utf-8'):
        raise ValueError('Install this test folder in the SokuLobbies checkout with the 3G.3 client.')
    start = time.monotonic()
    print('Testing the local C++ controller with synthetic state. No game process is used.', flush=True)
    try:
        body = extract_methods(SRC)
    except (AssertionError, ValueError) as e:
        raise ValueError('Cabinet methods or hook order changed. Review the menu fixture.') from e
    flags = [os.environ.get('CXX','g++'), '-std=c++17','-Wall','-Wextra','-UNDEBUG',
             '-ffp-contract=off','-I'+str(HERE/'doubles'),'-I'+str(SRC)]
    if args.sdk:
        sdk = args.sdk.expanduser().resolve()
        subprocess.run([sys.executable, HERE/'abi.py', sdk], check=True, timeout=90)
        flags += ['-DWITH_SOKULIB_INPUT','-I'+str(sdk)]
    if args.sanitize:
        flags += ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
    with tempfile.TemporaryDirectory(prefix='soku-check-') as d:
        tmp = Path(d)
        (tmp/'methods.inc').write_text(body,encoding='utf-8')
        env = dict(os.environ, TEST_OUT=str(tmp))
        for name in ('session', 'controller', 'hover', 'tempest', 'matrix'):
            extra = ['-DTEST_TEMPEST'] if name == 'tempest' else []
            src = HERE/('hover.cpp' if name == 'tempest' else name+'.cpp')
            binary = tmp/name
            if name == 'matrix' and not args.sanitize:
                extra.append('-O2')
            print(f'Checking {name}...',flush=True)
            subprocess.run([*flags, *extra, '-I'+d, src, '-o', binary], cwd=tmp, check=True, timeout=180)
            if name == 'matrix':
                matrix(binary, args.allow_lunatic, tmp)
            else:
                subprocess.run([binary], cwd=tmp, env=env, check=True, timeout=90)
        from .series_test import check_series
        check_series(tmp)
        from .duel_test import check_duel
        check_duel(tmp)
        from .capture import inspect
        for test in ('air','ground','marisa'):
            rows, review = inspect((tmp/f'synthetic-{test}.txt').read_bytes())
            if len(rows)!=1 or '===== Visit' not in review or not review.startswith('Soku | Lunatic') or rows[0]['build'] == 'legacy':
                raise ValueError(f'Invalid export for {test}')
    print(f'PASS | controller, cabinet, capture and matrix in {time.monotonic()-start:.1f} s')
