"""Derive single taps from an observed 3J.2b menu path. No game input or file writes."""


def expand(menu, build):
    """Only fill repeated one-position directions with a recorded initial press.

    Tick differences validate the recorded repeat pattern. Replay still waits
    for each exact pose and input channel in OfflineRoute, with no timing script.
    """
    probe = menu['input_probe']
    rows, presses = menu['changes'], menu['steps']
    if (menu['mode'] != 1 or menu['phase'] != 4 or menu['submode'] != 1
            or menu['usable'] is not False or menu['verified'] is not True
            or menu['error'] or menu['issue'] != 'held-menu-key' or menu['sent']
            or menu['selected'] != menu['target'] or menu['live'] != menu['target']
            or probe['build'] != build or probe['max_polls'] != 1 or probe['no_polls']
            or probe['ambiguous'] or probe['both'] or probe['sources'] != [14,14]):
        raise ValueError('Expected a verified 3J.2b single-map observation with only held-menu-key')
    if (not 6 <= len(rows) <= 130 or not 5 <= len(presses) <= 128
            or any(len(r) != 10 or any(type(n) is not int for n in r) for r in rows+presses)
            or type(menu['ticks']) is not int or rows[0][:2] != [1,1]
            or rows[0][4:6] != [0,0] or rows[-1][1] != 2 or rows[-1][4:6] != [3,3]):
        raise ValueError('Incomplete menu history')
    channels = {1:3, 11:4, 2:5}
    durations = [0,0,0]
    plan = []
    used = 0
    previous = None
    repeated = False
    for i,row in enumerate(rows):
        tick,flag,*pose = row
        ch = channels.get(flag)
        nxt = rows[i+1] if i+1 < len(rows) else None
        end = nxt[0] if nxt else menu['ticks']+1
        if (not ch or end <= tick or not all(0 <= x < 20 for x in pose[:2])
                or not all(0 <= x < 4 for x in pose[4:6])
                or not 0 <= pose[6] <= 20 or pose[6] != pose[7]):
            raise ValueError('Unexpected poll, cursor or tick in menu history')
        durations[ch-3] += end-tick
        if nxt and flag != nxt[1]:
            # The input reference changes one callback after confirmation.
            if (nxt[2:] != pose or (flag,nxt[1]) not in ((1,11),(11,2)) or end-tick != 1
                    or not plan or plan[-1][-2:] != [ch,5]):
                raise ValueError('Unexpected input handoff')
            previous = None
            continue
        if not nxt:
            key = 5
        else:
            after = nxt[2:]
            diff = [j for j in range(8) if pose[j] != after[j]]
            phases = tuple(pose[2:4])
            if (ch,phases) in ((3,(0,0)),(4,(3,0))) and diff == [ch-3]:
                # Fighter cursor, including a directly witnessed wrap.
                delta = (after[ch-3]-pose[ch-3]) % 20
                key = {19:1,1:2}.get(delta)
            elif ch == 5 and phases == (3,3) and diff == [6,7]:
                delta = (after[6]-pose[6]) % 21
                key = {20:3,1:4}.get(delta)
            elif (ch,phases,tuple(after[2:4])) in (
                    (3,(0,0),(1,0)), (3,(1,0),(3,0)),
                    (4,(3,0),(3,1)), (5,(3,1),(3,3))) and diff in ([2],[3]):
                key = 5
            else:
                key = None
            if not key:
                raise ValueError(f'Unsupported menu transition at tick {tick}')
        step = pose + [ch,key]
        if used < len(presses) and presses[used] == step:
            used += 1
            repeated = False
        else:
            # Require an uninterrupted run on one cursor. Never add confirms,
            # reverse direction, bridge missing poses or cross a handoff.
            if key == 5 or previous != (ch,key) or end-tick != (6 if repeated else 35):
                raise ValueError(f'No matching tap or held direction at tick {tick}')
            repeated = True
        plan.append(step)
        previous = (ch,key)

    if (used != len(presses) or len(plan) <= used or len(plan) > 128
            or durations != probe['single_map_ticks'] or min(durations) <= 0
            or probe['taps'] != [sum(r[8]==3 for r in presses),sum(r[8]!=3 for r in presses)]):
        raise ValueError('Menu press counts or input map durations disagree')
    return plan
