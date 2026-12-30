"""Offline protocol and interrupted queue regression tests. No Wine required."""
import contextlib
import io
import shutil
from pathlib import Path
from unittest.mock import Mock, patch
from . import series as s


def reject(fn):
    try:
        fn()
    except ValueError:
        return
    raise AssertionError('Invalid request unexpectedly accepted')


def check_holds(menu):
    # Convert the fixture's first three explicit moves into one held run.
    # The derived plan must exactly match the original single-tap route.
    from copy import deepcopy
    baseline = s.recipe(menu)
    held = deepcopy(menu)
    held.update(usable=False,issue='held-menu-key')
    del held['steps'][1:3]
    held['input_probe']['taps'][0] -= 2
    changes = held['changes']
    changes[1][0],changes[2][0],changes[3][0] = 10,45,51
    assert changes[4][0] > 51
    before = deepcopy(held)
    reject(lambda:s.recipe(held))
    assert s.recipe(held,expand_holds=True)==baseline
    assert held==before
    def fail(change):
        invalid = deepcopy(held)
        change(invalid)
        reject(lambda:s.recipe(invalid,expand_holds=True))
    fail(lambda m:m.update(issue='incomplete-menu-inputs'))
    fail(lambda m:m.update(mode=2))
    fail(lambda m:m.update(verified=False))
    fail(lambda m:m['input_probe'].update(ambiguous=1))
    fail(lambda m:m['input_probe'].update(no_polls=1))
    fail(lambda m:m['changes'][2].__setitem__(0,44))
    fail(lambda m:m['changes'][2].__setitem__(2,14))
    fail(lambda m:m['changes'][2].__setitem__(1,11))
    fail(lambda m:m['steps'][0].__setitem__(9,1))
    fail(lambda m:m['steps'].pop(0))
    fail(lambda m:m['steps'].pop(-1))
    fail(lambda m:m['steps'].pop(next(i for i,r in enumerate(m['steps']) if r[-1]==5)))


def check_observation_advice(out, folder):
    # Model a single repeat while both sides reference the same map.
    # The first press is present and the next change is 35 ticks later.
    from copy import deepcopy
    path = folder/'selection.json'
    original = path.read_bytes()
    clean = s.read(path)
    expected = s.recipe(clean)
    held = deepcopy(clean)
    held.update(usable=False,issue='held-menu-key')
    assert held['steps'][13][8:]==held['steps'][14][8:]==[4,1]
    del held['steps'][14]
    held['input_probe']['taps'][1] -= 1
    rows = held['changes']
    # One extra row records the first ownership handoff.
    assert rows[15][1]==rows[16][1]==11
    rows[14][0],rows[15][0] = rows[16][0]-55,rows[16][0]-35
    assert rows[13][0] < rows[14][0]
    def advice(menu):
        s.save(path,menu)
        before = path.read_bytes()
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            s.observation_advice(out,folder,menu)
        assert path.read_bytes()==before
        return lines.getvalue()

    try:
        base = f'python3 tools/soku-3j2.py --auto {folder.name}'
        assert f'Next single replay | {base}\n' in advice(clean)
        text = advice(held)
        assert '37 recorded + 1 repeated = 38' in text
        assert f'Next single replay | {base} --expand-holds\n' in text
        assert s.pilot(out,folder.name,expand_holds=True)['route']==expected
        # A complete step counter cannot override extra navigation, outside
        # polls or an invalid capture. Only the selection can be reused.
        held['title_probe'].update(invalid=True,steps=5,goal=5,source=7,
                                   outside=61,unfocused=0,menu={'sdk_edges':11})
        text = advice(held)
        assert 'new capture required' in text and 'SDK edges 11 | outside 61 | unfocused 0' in text
        cmd = base+' --expand-holds --learn-title'
        assert f'Check recovered route | {cmd} --dry-run' in text
        assert f'Next single replay | {cmd}\n' in text
        reject(lambda:s.pilot(out,folder.name,expand_holds=True))
        assisted = s.pilot(out,folder.name,expand_holds=True,learn_title=True)
        assert assisted['title']=='M\n' and assisted['route']==expected
        # Retry a failed manual title from a held observation only if the
        # archived plan is still identical. Never infer a detour from counts.
        probe = held['title_probe']
        assert not s.title_overshoot(probe)
        probe['menu']['events'] = [[92,3,2,4,4,0,4,2],[97,4,2,3,3,0,3,2]]
        assert 'extra Down' in advice(held)
        before = path.read_bytes()
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            assert s.title_retry_advice(out,assisted,probe)
        assert f'Check title retry | {cmd} --dry-run' in lines.getvalue()
        assert f'Retry assisted title | {cmd}\n' in lines.getvalue()
        assert before == path.read_bytes()
        rows[15][0] += 1
        text = advice(held)
        assert 'automatic replay unavailable' in text and 'No matching tap' in text and '--auto' not in text
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            assert not s.title_retry_advice(out,assisted,probe)
        assert '--auto' not in lines.getvalue()
    finally:
        path.write_bytes(original)


def check_title_retry(out, folder, spec):
    # Add a fourth Down and a corrective Up to a paired manual title.
    # The last A still reaches selection. Five accepted steps are insufficient.
    path = folder/'selection.json'
    original = path.read_bytes()
    menu = s.read(path)
    probe = menu['title_probe']
    detail = probe['menu']
    down = [93,3,2,4,4,0,4,2]
    detail['events'][-1:-1] = [down,[99,4,2,3,3,0,3,2]]
    detail.update(poll_edges=7,sdk_edges=7)
    probe['invalid'] = True
    assert probe['steps']==probe['goal']==5 and s.title_plan(menu) is None
    for row in (down[:-1],None,[93,3,2,0,4,0,4,2],[93,3,2,4,4,4,4,2],[93,3,2,4,4,0,3,2]):
        assert not s.title_overshoot(dict(probe,menu=dict(detail,events=[row])))
    for change in (dict(replay=True),dict(invalid=False),dict(source=6)):
        assert not s.title_overshoot(dict(probe,**change))
    try:
        s.save(path,menu)
        before = path.read_bytes()
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            assert s.collect(folder,out,s.AUTO,spec)=='finished'
        text = lines.getvalue()
        command = f"python3 tools/soku-3j2.py --auto {spec['source']} --learn-title"
        assert 'extra Down moved past VS Player at tick 93' in text
        assert f'Retry assisted title | {command}\n' in text
        assert f'--auto {folder.name}' not in text and 'Next full pilot' not in text
        assert 'Validated automatic selection' not in text and '--expand-holds' not in text
        assert path.read_bytes()==before
        reject(lambda:s.pilot(out,folder.name))
        reject(lambda:s.source(out,folder.name,s.AUTO))
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            assert not s.title_retry_advice(out,dict(spec,levels='XX'),probe)
        assert '--auto' not in lines.getvalue()
    finally:
        path.write_bytes(original)


def check_three_starts(tmp, out, original, batch):
    """Use C++ fixture archives for all three physical seat orders."""
    from copy import deepcopy

    sources = [original,'3200000000000306','3200000000000307']
    batches = [batch,'3200000000000006','3200000000000007']
    for pilot,result in zip(sources[1:],batches[1:]):
        for run,kind in ((pilot,s.AUTO),(result,s.BATCH)):
            raw = tmp/'Duels'/run
            s.save(raw/'build.json',dict(sha256=dict(test='fixture')))
            (raw/'source.txt').write_text(pilot+'\n' if kind==s.BATCH else '0'*16+'\n')
            spec = s.source(out,pilot,s.AUTO) if kind==s.BATCH else None
            with contextlib.redirect_stdout(io.StringIO()) as lines:
                assert s.collect(raw,out,kind,spec)=='finished'
            assert ('Batch | Final score verified and archived' in lines.getvalue()) == (kind==s.BATCH)
    specs = {run:s.source(out,run,s.AUTO) for run in sources}
    opts = ['--out',str(out),'--dry-run']
    assert s.main(['--three',*sources,*opts])==0
    assert s.main(['--three',*reversed(sources),*opts])==1
    assert s.main(['--three',original,original,sources[2],*opts])==1
    assert s.main(['--three','3200000000000054',*sources[1:],*opts])==1
    entries = list(specs.values())
    for bad in (dict(entries[1],levels='LH'),dict(entries[1],target=[1,14,1,0,5]),
                dict(entries[1],target=[1,14,0,0,4])):
        reject(lambda:s.check_three([entries[0],bad,entries[2]]))

    three = s.new_queue(entries,1,0)
    for job,run in zip(three['jobs'],batches):
        job['attempts'].append(dict(run=run,state='finished'))
    parent = out/'queues'/(three['queue']+'.json')
    command = ['--test-resume',three['queue'],*opts]
    s.save(parent,three)
    before = parent.read_bytes()
    assert s.main(command)==0
    assert parent.read_bytes()==before and list(parent.parent.iterdir())==[parent]
    assert not (out/'.pack').exists()
    for state in ('running','stopped','incomplete'):
        bad = deepcopy(three)
        bad['jobs'][-1]['attempts'][0]['state'] = state
        reject(lambda:s.recovery_trial(out,bad,specs))
    bad = deepcopy(three)
    bad['retries'] = 1
    bad['jobs'][0]['attempts'].insert(0,dict(run='f'*16,state='incomplete'))
    reject(lambda:s.recovery_trial(out,bad,specs))
    path = out/batches[1]/'source.txt'
    path.write_text(original+'\n')
    assert s.main(command)==1
    path.write_text(sources[1]+'\n')
    # One clean stall is still a valid start. Two are insufficient evidence
    # of multiple natural finishes, even with three successful selections.
    for i in (1,2):
        results = out/batches[i]/'result.json'
        old = s.read(results)
        s.save(results,dict(old,reason=s.INCONCLUSIVE[0],status='aborted',winner='none',
               clean_delivery=False,terminal_score=False,p1=dict(old['p1'],score=0)))
        three['jobs'][i]['attempts'][0]['state'] = s.INCONCLUSIVE[0]
        s.save(parent,three)
        assert s.main(command)==i-1

    # Restore the two original archives before exercising recovery.
    for run in batches[1:]:
        s.save(out/run/'result.json',s.read(tmp/'Duels'/run/'result.json'))
    parent.write_bytes(before)
    trial = s.recovery_trial(out,s.read(parent),specs)
    assert [job['source'] for job in trial['jobs']]==sources*3+sources[:1]
    journal = parent.parent/(trial['queue']+'.json')
    launched, recovered = [], []
    class Archives(s.Worker):
        def run(self,run,kind,spec,recover):
            if recover:
                recovered.append(run)
                with patch.object(s.duel,'running',return_value=False):
                    return super().run(run,kind,spec,True)
            assert kind==s.BATCH and run not in launched
            launched.append(run)
            # Stand in for Wine only. Exercise actual archival and recovery.
            template = batches[sources.index(spec['source'])]
            folder = self.base/run
            folder.mkdir()
            for path in (tmp/'Duels'/template).iterdir():
                (folder/path.name).write_bytes(path.read_bytes().replace(template.encode(),run.encode()))
            return s.collect(folder,out,kind,spec)

    worker = Archives(tmp,Path('client.dll'),None,None,out)
    assert s.execute(trial,journal,specs,worker)==130
    disk = s.read(journal)
    assert s.audit(disk)['running']==1 and s.audit(disk)['pending']==5 and len(launched)==5
    assert disk['jobs'][4]['attempts']==[dict(run=launched[4],state='running')]
    assert s.main(['--resume',trial['queue'],*opts])==0 and disk==s.read(journal)
    altered = deepcopy(disk)
    altered['jobs'][6]['source'] = sources[2]
    altered['jobs'][6]['digest'] = s.signature(entries[2])
    s.save(journal,altered)
    assert s.main(['--resume',trial['queue'],*opts])==1
    s.save(journal,disk)
    assert s.execute(disk,journal,specs,worker)==0
    assert s.execute(s.read(journal),journal,specs,worker)==0
    assert len(launched)==10 and recovered==[launched[4]] and s.audit(disk)['finished']==10
    assert parent.read_bytes()==before and s.main(['--resume',trial['queue'],*opts])==0


def check_battle_stops(tmp, pilot):
    # Use the C++ hook's files for both focus paths and a native menu.
    # Replace only the pack and process, leaving the watcher and CLI intact.
    out = tmp/'Stops'
    shutil.copytree(pilot,out/pilot.name)
    pack = out/'.pack'/'Soku'
    target = Path('test.dll')
    worker = s.Worker(pack,target,{},'wine',out)
    spec = s.pilot(out,pilot.name)
    def write_build(pack,folder,cfg):
        s.save(folder/'build.json',dict(sha256=spec['hashes']))
    def launch(*args,**kwargs):
        run = kwargs['env'][s.duel.TOKEN]
        for name in ('ready.txt','started.txt','selection.json','progress.json','result.json','error.txt'):
            (worker.base/run/name).write_bytes((tmp/'Duels'/run/name).read_bytes())
        return Mock(poll=lambda:None)
    for i,reason in enumerate(('lost-battle-focus','battle-interrupted','battle-interrupted')):
        run = '320000000000040'+str(i)
        with contextlib.redirect_stdout(io.StringIO()) as lines, \
                patch.object(s.duel,'running',return_value=False), \
                patch.object(s.duel,'write_build',write_build), \
                patch.object(s.subprocess,'Popen',side_effect=launch) as process, \
                patch.object(s.duel,'settings',return_value=({},target)):
            try:
                worker.run(run,s.AUTO,spec)
            except s.SafetyStop as exc:
                assert str(exc)==reason
            else:
                raise AssertionError('Battle interruption accepted')
            assert 'Diagnostics |' in lines.getvalue() and '--collect' not in lines.getvalue()
            assert (out/'diagnostics'/run/'result.json').exists() and not (out/run).exists()
            assert s.main(['--collect',run,'--out',str(out)])==1
            assert 'FAIL | '+reason in lines.getvalue() and 'PASS |' not in lines.getvalue()
            process.assert_called_once()
        dest = out/'diagnostics'/run
        assert (dest/'error.txt').read_text().strip()==reason and not (out/run).exists()
        reject(lambda:s.duel.collect(worker.base/run,out))
        result = s.read(dest/'result.json')
        assert result['run']==run and result['status']=='aborted' and result['winner']=='none'
        assert not result['terminal_score'] and result['paired']==8 and result['blocked']==1


def check_mismatch(tmp, pilot):
    out = tmp/'Mismatch'
    shutil.copytree(pilot,out/pilot.name)
    prior = {p.name:p.read_bytes() for p in pilot.iterdir()}
    spec = s.mismatch_plan(out,pilot.name)
    run = '3200000000000403'
    fixture = tmp/'Duels'/run
    assert spec['route']==(fixture/'route.txt').read_text()
    assert spec['target']==[14,1,0,0,0] and spec['original']==[14,1,0,0,5]
    args = ['--test-mismatch',pilot.name,'--out',str(out),'--game',str(tmp/'game-probe'),'--wine','true']
    assert s.main([*args,'--dry-run'])==0 and list(out.iterdir())==[out/pilot.name]
    pack = out/'.pack'/'Soku'
    (tmp/'game-probe').mkdir()
    raw = pack/'Duels'/run
    def launch(*args,**kwargs):
        assert kwargs['env'][s.duel.TOKEN]==run
        for name in ('request.txt','route.txt','title.txt'):
            assert (raw/name).read_bytes()==(fixture/name).read_bytes()
        for name in ('ready.txt','selection.json','progress.json','error.txt'):
            shutil.copyfile(fixture/name,raw/name)
        return Mock(poll=lambda:None)
    with patch.object(s.duel,'running',return_value=False), \
            patch.object(s.duel,'settings',return_value=({},Path('test.dll'))), \
            patch.object(s.duel,'stage',return_value=pack),patch.object(s.duel,'client'), \
            patch.object(s.duel,'write_build',side_effect=lambda *a:shutil.copyfile(pilot/'build.json',raw/'build.json')), \
            patch.object(s.secrets,'token_hex',return_value=run), \
            patch.object(s.subprocess,'Popen',side_effect=launch) as process:
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            assert s.main(args)==0
        assert 'PASS | selection-mismatch before battle' in lines.getvalue()
        assert '--collect' not in lines.getvalue() and (out/'diagnostics'/run/'mismatch.json').is_file()
        assert s.main(['--collect',run,'--out',str(out)])==1
        process.assert_called_once()
    assert not (out/run).exists() and not (out/'queues').exists()
    assert prior=={p.name:p.read_bytes() for p in (out/pilot.name).iterdir()}
    menu = s.read(raw/'selection.json')
    for change in (dict(sent=0),dict(run='f'*16),dict(selected=spec['target']),dict(verified=True),
                   dict(phase=4),dict(error='lost-select-context'),dict(steps=[])):
        s.save(raw/'selection.json',dict(menu,**change))
        reject(lambda:s.verify_mismatch(raw,spec))
    s.save(raw/'selection.json',menu)
    for name in ('started.txt','result.json'):
        (raw/name).touch()
        reject(lambda:s.verify_mismatch(raw,spec))
        (raw/name).unlink()
    (raw/'error.txt').unlink()
    (raw/'started.txt').touch()
    reject(lambda:s.duel.wait_for_match(None,raw,spec['levels'],s.AUTO,expect_rejection=True))
    reject(lambda:s.collect(raw,out,s.AUTO,spec))
    assert not (out/run).exists()


def check_series(tmp):
    out = tmp/'Series'
    out.mkdir()
    with contextlib.redirect_stdout(io.StringIO()):
        ids = ['320000000000000'+str(i) for i in (1,2,3)]
        for i,kind in enumerate(s.duel.ROUTES):
            folder = tmp/'Duels'/ids[i]
            (folder/'build.json').write_text('{"sha256":{"test":"fixture"}}')
            spec = None
            if i:
                spec = s.source(out,ids[i-1],s.duel.ROUTES[i-1])
                (folder/'source.txt').write_text(ids[i-1]+'\n')
            assert s.collect(folder,out,kind,spec) == 'finished'
        check_battle_stops(tmp,out/ids[1])
        # A supervised pilot can replace the client alone. It must
        # complete a second, unattended start before it can seed a queue.
        assisted = tmp/'Duels'/'3200000000000054'
        learn = s.pilot(out,ids[0],learn_title=True)
        assert learn['title']=='M\n'
        (assisted/'source.txt').write_text(ids[0]+'\n')
        s.save(assisted/'build.json',dict(sha256=learn['hashes']))
        assert s.collect(assisted,out,s.AUTO,learn)=='finished'
        reject(lambda:s.source(out,assisted.name,s.AUTO))
        reject(lambda:s.mismatch_plan(out,assisted.name))
        reject(lambda:s.pilot(out,assisted.name,learn_title=True))
        full = s.pilot(out,assisted.name)
        assert full['title']=='R 1 1 1 1 1\n' and full['route']==learn['route']
        probe = s.read(assisted/'selection.json')
        for change in (dict(bound=0),dict(states=[1,1,1,2]),dict(steps=3),dict(invalid=True),
                       dict(source=0),dict(source=True),dict(source=4),dict(unmatched=-1),
                       dict(build='SOKU-3J2D-TITLE'),dict(source_polls=[1,2,3,4])):
            assert not s.title_plan(dict(probe,title_probe=dict(probe['title_probe'],**change)))
        # Preserve a completed selection with zero title evidence without
        # promoting the match to a full pilot or a queue source.
        empty = dict(probe['title_probe'],replay=False,source=0,states=[-1]*4,
                     steps=0,polls=520,bound=0,source_polls=[0]*4,unmatched=520)
        saved = out/assisted.name/'selection.json'
        s.save(saved,dict(probe,title_probe=empty))
        assert s.classify(saved.parent,s.AUTO)['outcome']=='finished'
        reject(lambda:s.pilot(out,assisted.name))
        reject(lambda:s.source(out,assisted.name,s.AUTO))
        s.save(saved,probe)
        for pair,owner in enumerate((2,3,4,4)):
            spec = learn
            for i in range(2):
                test = tmp/'Duels'/('320000000000009'+str(2*pair+i))
                (test/'source.txt').write_text(spec['source']+'\n')
                s.save(test/'build.json',dict(sha256=spec['hashes']))
                assert s.collect(test,out,s.AUTO,spec)=='finished'
                spec = s.pilot(out,test.name)
                assert spec['title']==f'R 1 1 1 1 {owner}\n'
                if i:
                    assert s.source(out,test.name,s.AUTO)==spec
                else:
                    reject(lambda:s.source(out,test.name,s.AUTO))
        for i in (0,2,4):
            test = tmp/'Duels'/('32000000000000c'+str(i))
            (test/'source.txt').write_text(learn['source']+'\n')
            s.save(test/'build.json',dict(sha256=learn['hashes']))
            assert s.collect(test,out,s.AUTO,learn)=='finished'
            result = s.read(out/test.name/'selection.json')
            ev = result['title_probe']
            info = ev['menu']
            assert ev['unmatched']==ev['polls']==641 and ev['source_polls']==[0]*4
            assert info['samples']==640 and len(info['events'])==4
            if i==4:
                assert not ev['steps'] and info['conflicts']==4 and not info['sdk_edges']
            else:
                assert info['direct_refs']==(640 if i==0 else 0)
                assert info['steps']==4 and not info['poll_edges'] and info['sdk_edges']==4
            reject(lambda:s.pilot(out,test.name))
        for i in range(8):
            test = tmp/'Duels'/('32000000000000e'+str(i))
            wake, replay = int(i<6), i%2
            flags = (1 << (i//2)) if wake else 0
            if not replay:
                spec = learn
            (test/'source.txt').write_text(spec['source']+'\n')
            s.save(test/'build.json',dict(sha256=spec['hashes']))
            assert s.collect(test,out,s.AUTO,spec)=='finished'
            result = s.read(out/test.name/'selection.json')
            ev = result['title_probe']
            info = ev['menu']
            assert ev['source']==7 and ev['steps']==ev['goal']==4+wake
            assert ev['states']==[0]*wake+[2]*4 and ev['bound']==ev['polls']-1
            if i==4:
                check_title_retry(out,out/test.name,spec)
            spec = s.pilot(out,test.name)
            assert spec['title']==f'P {wake} 3 {flags} 255\n'
            assert info['sdk_edges']==4+wake and info['poll_pulses']==info['pulses']==replay*(4+wake)
            if replay:
                assert all(row[3]==0 and row[4]==row[5] for row in info['events'])
                assert s.source(out,test.name,s.AUTO)==spec
            else:
                reject(lambda:s.source(out,test.name,s.AUTO))
                assert result['title']==[104,3,2,3]
                assert info['events']==([[47,0,0,5,5,0,0,2]]*wake+[
                    [72,0,2,4,4,0,1,2], [80,1,2,4,4,0,2,2],
                    [89,2,2,4,4,0,3,2], [104,3,2,5,5,0,3,2]])
            for change in (dict(goal=3),dict(states=[1]*(4+wake)),dict(bound=4),
                           dict(unsafe=1),dict(unfocused=1),dict(build='SOKU-3J2G-TITLE')):
                assert not s.title_plan(dict(result,title_probe=dict(ev,**change)))
            rows = info['events']
            for change in (dict(changes=1),dict(flags=8),dict(reference=4),dict(paired_samples=0),
                           dict(conflicts=1),dict(poll_edges=1),dict(events=rows[1:]),
                           dict(device=256),dict(device=-1),dict(poll_pulses=1),dict(sdk_edges=0),
                           dict(events=[rows[0][:4]+[0]+rows[0][5:],*rows[1:]]),
                           dict(events=[rows[0][:-1]+[1],*rows[1:]]),
                           dict(events=[rows[0][:3]+[3]+rows[0][4:],*rows[1:]]),
                           dict(events=rows[:-1]+[[ev['polls']-1]+rows[-1][1:]])):
                assert not s.title_plan(dict(result,title_probe=dict(ev,menu=dict(info,**change))))
        check_mismatch(tmp,out/'32000000000000e5')
        trial = tmp/'migration'
        trial.mkdir()
        key='modules/UniSokuLobbies/UniSokuLobbies.dll'
        old={key:'1'*64,'th123.exe':'2'*64}
        new=dict(old)
        new[key]='3'*64
        learn=dict(learn,hashes=old)
        s.save(trial/'build.json',dict(sha256=new))
        reject(lambda:s.check_build(trial,s.BATCH,learn,prepare=True))
        reject(lambda:s.check_build(trial,s.AUTO,dict(learn,title=full['title']),prepare=True))
        for changed in (dict(new,extra='4'*64),{key:new[key]},dict(new,**{'th123.exe':'5'*64})):
            s.save(trial/'build.json',dict(sha256=changed))
            reject(lambda:s.check_build(trial,s.AUTO,learn,prepare=True))
        s.save(trial/'build.json',dict(sha256=new))
        s.check_build(trial,s.AUTO,learn,prepare=True)
        s.check_build(trial,s.AUTO,learn)
        reject(lambda:s.check_build(trial,s.AUTO,dict(learn,source='9'*16)))
        s.save(trial/'build.json',dict(sha256={**new,key:'6'*64}))
        reject(lambda:s.check_build(trial,s.AUTO,learn))
        for suffix in ('30','31','32','34'):
            folder = tmp/'Duels'/('32000000000000'+suffix)
            (folder/'build.json').write_text('{"sha256":{"test":"fixture"}}')
            with contextlib.redirect_stdout(io.StringIO()) as lines:
                assert s.collect(folder,out,s.OBS) == 'finished'
            record = out/folder.name
            menu = s.read(record/'selection.json')
            probe = menu['input_probe']
            assert probe['build'] == s.INPUT_BUILD and menu['verified']
            assert (record/'review.txt').is_file() and s.read(record/'result.json')['paired'] == 80
            if suffix == '32':
                assert probe['sources'] == [1,6] and probe['taps'] == [3,1]
                assert s.source(out,folder.name,s.OBS)['route']
                # This fixture starts inside selection with no VS Player
                # transition. The launcher must not suggest an invalid pilot.
                assert menu['title'][0]==0
                assert 'Expected a verified VS Player recording' in lines.getvalue()
                assert '--auto ' not in lines.getvalue()
            else:
                assert not menu['usable'] and not menu['error']
                assert 'replay unavailable' in lines.getvalue() and '--auto ' not in lines.getvalue()
                reject(lambda:s.source(out,folder.name,s.OBS))
            if suffix == '30':
                assert probe['mapped'] == [182,0] and probe['taps'] == [8,0]
                assert [row[:4] for row in menu['changes']] == [
                    [tick,1,9+i,10] for i,tick in enumerate((1,40,58,76,94,113,131,158,177))]
            if suffix == '31':
                assert probe['ambiguous'] == 2 and probe['no_polls'] == 200
        assert s.released(out/ids[0]) and not s.released(out/ids[1])
        pending = s.read(out/ids[1]/'release.json')
        assert pending['status']=='waiting-for-rematch' and not pending['verified']
        assert s.read(out/ids[0]/'release.json')['status']=='verified'
        assert not (out/ids[2]/'release.json').exists()
        for suffix,kind in [('40',s.OBS),('41',s.AUTO)]:
            folder = tmp/'Duels'/('32000000000000'+suffix)
            (folder/'build.json').write_text('{"sha256":{"test":"fixture"}}')
            if kind == s.AUTO:
                (folder/'source.txt').write_text(spec['source'])
            assert s.collect(folder,out,kind,None if kind==s.OBS else spec)=='finished'
            new = s.read(folder/'selection.json')
            assert new['usable'] and new['verified'] and len(new['steps'])==38
            if kind == s.OBS:
                assert new['input_probe']['single_map_ticks']==[216,185,417]
                check_holds(new)
                check_observation_advice(out,out/folder.name)
                assert [r[8] for r in new['steps']]==[3]*12+[4]*9+[5]*17
                spec = s.source(out,folder.name,s.OBS)
                reject(lambda:s.recipe(dict(new,steps=new['steps'][:12]+new['steps'][21:])))
                reject(lambda:s.recipe(dict(new,steps=new['steps'][:-1])))
            else:
                assert new['sent']==38 and s.recipe(new)==spec['route']
        assert s.source(out,ids[1],s.AUTO)['target'] == [14,1,0,0,5]
        reject(lambda:s.source(out,ids[0],s.AUTO))
        reject(lambda:s.source(out,ids[1],s.OBS))
        reject(lambda:s.identifier('../broken'))
        menu = s.read(out/ids[0]/'selection.json')
        reject(lambda:s.recipe(dict(menu,steps=[[0]*10])))
        reject(lambda:s.recipe(dict(menu,usable=False)))
        reject(lambda:s.recipe(dict(menu,steps=menu['steps']*33)))
        wrong = out/ids[2]/'selection.json'
        original = s.read(wrong)
        s.save(wrong,dict(original,live=[14,1,0,0,4]))
        reject(lambda:s.classify(out/ids[2],s.BATCH))
        s.save(wrong,original)
        recipe = s.source(out,ids[1],s.AUTO)
        check_three_starts(tmp,out,ids[1],ids[2])
        # Resume preflight is read-only and needs neither a game nor Wine.
        # Reject inconsistent evidence before replacing anything in the pack.
        plan = s.new_queue([recipe],2,1)
        plan['jobs'][0]['attempts'] = [dict(run='a'*16,state='incomplete'),
                                      dict(run=ids[2],state='finished')]
        plan['jobs'][1]['attempts'] = [dict(run='b'*16,state='running')]
        path = out/'queues'/(plan['queue']+'.json')
        s.save(path,plan)
        command = ['--resume',plan['queue'],'--out',str(out),'--dry-run']
        before = path.read_bytes()
        with contextlib.redirect_stdout(io.StringIO()) as lines:
            assert s.main(command)==0
            assert 'attempts 3 | retries used 1' in lines.getvalue()
        s.save(wrong,dict(original,live=[14,1,0,0,4]))
        assert s.main(command)==1
        s.save(wrong,original)
        title = wrong.parent/'title.txt'
        old = title.read_text()
        title.write_text('R 0 0 0 0 1\n')
        assert s.main(command)==1
        title.write_text(old)
        assert s.main(command)==0 and path.read_bytes()==before and not (out/'.pack').exists()
        invalid = s.read(path)
        invalid['jobs'][0]['attempts'] = []
        reject(lambda:s.audit(invalid))
        invalid = s.read(path)
        invalid['jobs'][1]['attempts'][0]['run'] = ids[1]
        reject(lambda:s.audit(invalid))
        different = out/'3200000000000091'/'build.json'
        previous = s.read(different)
        s.save(different,dict(sha256=dict(test='other')))
        command = ['--queue',ids[1],different.parent.name,'--out',str(out),'--dry-run']
        assert s.main(command)==1
        s.save(different,previous)
        assert s.main(command)==0
        # Exercise both clean inconclusive paths and reject a fictitious win.
        folder = out/ids[2]
        result = s.read(folder/'result.json')
        (folder/'review.txt').write_text('fixture\nREVIEW | synthetic stop\n')
        for reason in s.INCONCLUSIVE:
            stopped = dict(result,reason=reason,status='aborted',winner='none',clean_delivery=False,
                           terminal_score=False,p1=dict(result['p1'],score=0))
            s.save(folder/'result.json',stopped)
            with contextlib.redirect_stdout(io.StringIO()) as lines:
                assert s.collect(folder,out,s.BATCH)==reason
            assert f'Batch | Inconclusive ({reason}). No winner recorded.' in lines.getvalue()
            assert 'Final score verified' not in lines.getvalue()
            s.save(folder/'result.json',dict(stopped,winner='P1'))
            reject(lambda:s.classify(folder,s.BATCH))

        # Simulate interruption after the fifth publication but before the
        # journal commit. Recovery must consume that same file exactly once.
        class FakeWorker:
            def __init__(self):
                self.results = {}
                self.recovered = []
            def run(self,run,kind,spec,recover):
                assert kind == s.BATCH
                if recover:
                    self.recovered.append(run)
                    return self.results.get(run,'incomplete')
                assert run not in self.results
                n = len(self.results)+1
                self.results[run] = {2:s.INCONCLUSIVE[0],8:s.INCONCLUSIVE[1]}.get(n,'finished')
                if n == 5:
                    raise KeyboardInterrupt
                return self.results[run]

        specs = {ids[1]:recipe}
        journal = out/'journal.json'
        worker = FakeWorker()
        plan = s.new_queue([recipe],10,1)
        try:
            s.execute(plan,journal,specs,worker)
        except KeyboardInterrupt:
            pass
        disk = s.read(journal)
        assert s.audit(disk)['running'] == 1 and s.audit(disk)['pending'] == 5
        assert s.execute(disk,journal,specs,worker) == 2
        assert s.execute(s.read(journal),journal,specs,worker) == 2
        assert len(worker.results) == 10 and worker.recovered == [disk['jobs'][4]['attempts'][0]['run']]
        assert s.audit(disk)['finished'] == 8 and all(s.audit(disk)[k] == 1 for k in s.INCONCLUSIVE)
        assert all(len(job['attempts']) == 1 for job in disk['jobs'])
        invalid = s.read(journal)
        invalid['jobs'][1]['attempts'] = invalid['jobs'][0]['attempts']
        reject(lambda:s.audit(invalid))
        for retries in (0,1):
            plan = s.new_queue([recipe],1,retries)
            plan['jobs'][0]['attempts'] = [dict(run='f'*16,state='running')]
            assert s.execute(plan,journal,specs,worker) == (0 if retries else 2)
            assert len(plan['jobs'][0]['attempts']) == 1+retries
            assert s.audit(plan)['failed'] == 1-retries
        class StopWorker:
            def run(self,*args):
                raise s.SafetyStop('lost focus')
        plan = s.new_queue([recipe],2,1)
        reject(lambda:s.execute(plan,journal,specs,StopWorker()))
        assert s.audit(s.read(journal))['failed'] == 1 and s.audit(s.read(journal))['pending'] == 1
        reject(lambda:s.new_queue([recipe],0,0))
        reject(lambda:s.new_queue([recipe],1,3))
    print('Passed 3J.2h staged client checks, assisted and automatic title gates, held-direction expansion, run provenance, release evidence, stalls, three ordered starts, fifth-archive recovery, ten requests and bounded retries.')
