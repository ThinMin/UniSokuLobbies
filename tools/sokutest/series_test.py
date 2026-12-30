"""Offline protocol and interrupted queue regression tests. No Wine required."""
import contextlib
import io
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
        # A supervised pilot can replace the client alone. It must
        # complete a second, unattended start before it can seed a queue.
        assisted = tmp/'Duels'/'3200000000000054'
        learn = s.pilot(out,ids[0],learn_title=True)
        assert learn['title']=='M\n'
        (assisted/'source.txt').write_text(ids[0]+'\n')
        s.save(assisted/'build.json',dict(sha256=learn['hashes']))
        assert s.collect(assisted,out,s.AUTO,learn)=='finished'
        reject(lambda:s.source(out,assisted.name,s.AUTO))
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
        for i in range(5):
            test = tmp/'Duels'/('32000000000000c'+str(i))
            owner = 5 if i<2 else 6
            if i%2==0:
                spec = learn
            (test/'source.txt').write_text(spec['source']+'\n')
            s.save(test/'build.json',dict(sha256=spec['hashes']))
            assert s.collect(test,out,s.AUTO,spec)=='finished'
            result = s.read(out/test.name/'selection.json')
            ev = result['title_probe']
            info = ev['menu']
            assert ev['unmatched']==ev['polls']==641 and ev['source_polls']==[0]*4
            assert info['samples']==640 and len(info['events'])==4
            if i==4:
                assert not ev['steps'] and info['conflicts']==4 and not info['sdk_edges']
                reject(lambda:s.pilot(out,test.name))
                continue
            assert info['direct_refs']==(640 if owner==5 else 0)
            assert info['steps']==4 and not info['poll_edges']
            assert info['pulses']==4*(i%2) and info['sdk_edges']==4*(1-i%2)
            assert [row[5 if i%2 else 4] for row in info['events']]==[4,4,4,5]
            spec = s.pilot(out,test.name)
            assert spec['title']==f'R 1 1 1 1 {owner}\n'
            if i%2:
                assert s.source(out,test.name,s.AUTO)==spec
            else:
                reject(lambda:s.source(out,test.name,s.AUTO))
            for change in (dict(menu=None),dict(build='SOKU-3J2E-TITLE'),dict(source=11-owner)):
                assert not s.title_plan(dict(result,title_probe=dict(ev,**change)))
            for change in (dict(steps=3),dict(conflicts=1),dict(unsafe=1),dict(samples=642),
                           dict(pulses=1),dict(sdk_edges=642 if i%2 else 0),dict(events=None),
                           dict(events=info['events'][:-1]),dict(events=info['events'][::-1]),
                           dict(events=[info['events'][0][:6]+[2,1],*info['events'][1:]])):
                assert not s.title_plan(dict(result,title_probe=dict(ev,menu=dict(info,**change))))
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
            spec = s.pilot(out,test.name)
            assert spec['title']==f'W {wake} 3 {flags}\n'
            if replay:
                assert s.source(out,test.name,s.AUTO)==spec
            else:
                reject(lambda:s.source(out,test.name,s.AUTO))
                assert result['title']==[104,3,2,3]
                assert info['events']==([[47,0,0,5,5,0,0,2]]*wake+[
                    [72,0,2,4,4,0,1,2], [80,1,2,4,4,0,2,2],
                    [89,2,2,4,4,0,3,2], [104,3,2,5,5,0,3,2]])
            for change in (dict(goal=3),dict(states=[1]*(4+wake)),dict(bound=4),
                           dict(unsafe=1),dict(unfocused=1),dict(build='SOKU-3J2F-TITLE')):
                assert not s.title_plan(dict(result,title_probe=dict(ev,**change)))
            rows = info['events']
            for change in (dict(changes=1),dict(flags=8),dict(reference=4),dict(paired_samples=0),
                           dict(conflicts=1),dict(poll_edges=1),dict(events=rows[1:]),
                           dict(events=[rows[0][:-1]+[1],*rows[1:]]),
                           dict(events=[rows[0][:3]+[3]+rows[0][4:],*rows[1:]]),
                           dict(events=rows[:-1]+[[ev['polls']-1]+rows[-1][1:]])):
                assert not s.title_plan(dict(result,title_probe=dict(ev,menu=dict(info,**change))))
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
                assert '--auto ' in lines.getvalue()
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
            assert s.classify(folder,s.BATCH)['outcome'] == reason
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
    print('Passed 3J.2g staged client checks, assisted and automatic title gates, held-direction expansion, run provenance, release evidence, stalls, ten requests, resume and bounded retries.')
