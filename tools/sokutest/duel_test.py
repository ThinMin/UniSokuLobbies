"""Check physical scores, per-seat logs and isolated pack setup with local fixtures."""
import contextlib
import io
import json
from pathlib import Path
from . import duel


def check_duel(tmp):
    clean = tmp/'Duels/0123456789abcdef'
    interrupted = tmp/'Duels/0000000000000001'
    out = tmp/'Results'
    out.mkdir()
    with contextlib.redirect_stdout(io.StringIO()):
        if duel.collect(clean, out) != 0 or duel.collect(interrupted, out) != 2:
            raise ValueError('Duel completion checks disagreed with the fixture')
    record = out/clean.name
    data = json.loads((record/'result.json').read_text())
    assert data['selection'] == dict(stage=4, seed=97, fighter_ids=[14,1], deck_slots=[1,3])
    assert data['seed'] == 98 and data['measured_intervals'] == 78
    assert data['winner'] == 'P2' and data['paired'] == 80 and data['rounds'] == 2
    assert data['p1']['hp_lost'] == 120 and data['p2']['hp_lost'] == 80
    left = (record/'left.txt').read_text()
    right = (record/'right.txt').read_text()
    assert 'P1 Marisa (1) | P2 Tenshi (14) | result P1 | score 2-0 | stage 4 | decks 3/1' in left
    assert 'P1 Tenshi (14) | P2 Marisa (1) | result P2 | score 0-2 | stage 4 | decks 1/3' in right
    assert 'trace P2 = physical P1' in (record/'review.txt').read_text()
    assert data['terminal_score'] and data['delivery_ok'] and data['trace_complete']
    assert data['progress']['rounds'][0]['last_damage_tick'] == 23
    assert data['progress']['rounds'][1]['last_damage_tick'] == 72
    stopped = tmp/'Duels/0000000000000002'
    with contextlib.redirect_stdout(io.StringIO()):
        assert duel.collect(stopped, out) == 2
    saved = out/stopped.name
    stalled = json.loads((saved/'result.json').read_text())
    assert stalled['delivery_ok'] and not stalled['terminal_score'] and not stalled['clean_delivery']
    assert stalled['status'] == 'aborted' and stalled['winner'] == 'none'
    assert stalled['progress']['early_stop'] and stalled['progress']['stall_evidence']['attacker'] == 2
    assert 'REVIEW' in (saved/'review.txt').read_text() and (saved/'warning.txt').exists()
    assert 'P2 action 303 vs guard 155' in (saved/'review.txt').read_text()
    assert not duel.valid(stalled, 'LL')
    # The old on-disk schema had no progress or independent validity fields.
    old = {k: v for k, v in data.items() if k not in ('progress','delivery_ok','terminal_score','trace_complete')}
    legacy = tmp/'Legacy'
    legacy.mkdir()
    (clean/'result.json').write_text(json.dumps(old))
    with contextlib.redirect_stdout(io.StringIO()):
        assert duel.collect(clean, legacy) == 0
    assert json.loads((legacy/clean.name/'result.json').read_text()) == old
    data['paired'] -= 1
    assert not duel.valid(data, 'LL')
    game = tmp/'Source pack'
    target = Path('modules/UniSokuLobbies/UniSokuLobbies.dll')
    (game/target.parent).mkdir(parents=True)
    for name in ('th123.exe','th123e.exe','th123e.dll','th123e.dat','d3d9.dll',target):
        (game/name).write_bytes(b'orig')
    conf = json.dumps({'modules': {str(target): {'enabled': True}, 'other.dll': {'enabled': True}}})
    (game/duel.CONFIG).write_text(conf)
    dll = tmp/'fixture.dll'
    dll.write_bytes(b'first')
    cfg, rel = duel.settings(game)
    assert rel == target and not cfg['modules']['other.dll']['enabled']
    with contextlib.redirect_stdout(io.StringIO()):
        pack = duel.stage(game, out, dll, cfg, rel)
    duel.write_build(pack, out, cfg)
    assert str(target) in json.loads((out/'build.json').read_text())['sha256']
    assert (pack/target).read_bytes() == b'first'
    (pack/'keep.txt').write_bytes(b'profile')
    dll.write_bytes(b'next')
    duel.stage(game, out, dll, cfg, rel)
    assert (pack/target).read_bytes() == b'next' and (pack/'keep.txt').read_bytes() == b'profile'
    assert (game/target).read_bytes() == b'orig' and (game/duel.CONFIG).read_text() == conf
    print('Passed 3J.1 archive, perspective, interruption and private pack checks.')
