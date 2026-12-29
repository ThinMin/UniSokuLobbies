"""Read-only consumer of full LocalAI event exports. No input hooks or network access."""
import csv
from datetime import datetime, timezone
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
import time

from .review import EVENT, PROMPT, number, report

GAME = Path.home()/'projects/soku/Touhou 12.3 - Hisoutensoku/Soku'
LOG = 'LocalAI-events.txt'
MATCH = re.compile(r'^Match (\d+) \| P1 ([A-Za-z]+) \(\d+\) \| P2 ([A-Za-z]+) \(\d+\) '
                   r'\| result (P1|P2|incomplete) \| score (\d+)-(\d+) \| stage (\d+) '
                   r'\| decks (\d+)/(\d+) \| seed (\d+)$')


def label(s):
    if s and not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9 _.-]{0,63}', s):
        raise ValueError('Use a short label beginning with a letter or digit.')
    return s


def find_log(hint):
    path = (hint or GAME).expanduser().resolve()
    if path.is_file() or path.name == LOG:
        if not path.parent.is_dir():
            raise ValueError(f'Missing parent directory for {path}')
        return path
    if not path.is_dir():
        raise ValueError('Pass the Soku folder or full path to LocalAI-events.txt after watch.')
    if (path/LOG).exists() or (path/'UniSokuLobbies.dll').exists():
        return path/LOG
    candidates = [p.parent / LOG for p in path.rglob('*.dll')
                  if p.name.lower() == 'unisokulobbies.dll']
    if not candidates:
        candidates = list(path.rglob(LOG))
    if len(candidates) == 1:
        return candidates[0]
    raise ValueError('Pass the exact path to the active mod’s LocalAI-events.txt after watch.')


def inspect(raw):
    try:
        review = PROMPT + "\n\n" + report(raw,1)
        lines = raw.decode('utf-8-sig').splitlines()
        header = '\n'.join(lines[:4])
        trace = lines[4]
        build = re.search(r'\bbuild ([a-zA-Z0-9_.-]+)',trace)
        difficulty = re.search(r'\| (Hard|Lunatic) \|',lines[3])
        n = {key:number(header,key) for key in
             ('maps','inputs','suspended','replaced','pending','live')}
        flags = []
        if (n['maps'] != sum(n[k] for k in ('inputs','suspended','replaced','pending'))
                or n['pending']>1 or not n['inputs'] or n['replaced']):
            flags.append('delivery')
        if n['live']!=n['maps'] or n['suspended']:
            flags.append('pause-or-gap')
        if re.search(r'omitted (matches|events|loadouts) [1-9]',trace):
            flags.append('truncated')
        events = {}
        matches = {}
        counts = {}
        for line in lines[5:]:
            m = MATCH.match(line)
            if m:
                matches[m[1]] = m.groups()
            c = re.match(r'^Counts (\d+) \|',line)
            if c:
                counts[c[1]] = line
            e = EVENT.match(line)
            if e:
                events.setdefault(e[2],[]).append(line)
        if sum(map(len,events.values())) != number(trace,'events')-number(trace,'omitted events'):
            raise ValueError('Event count mismatch. Waiting for a complete file.')
        if (not matches or len(matches) != number(trace,'matches')-number(trace,'omitted matches')
                or matches.keys()!=counts.keys()):
            raise ValueError('Missing match, count or result rows.')
        rows = []
        for mid,(_,p1,p2,result,a,b,stage,d1,d2,seed) in matches.items():
            summary = counts[mid]
            log = events.get(mid, [])
            partial = 'truncated' in flags
            def count(pattern):
                return sum(bool(re.search(pattern,line)) for line in log)
            def metric(key, fallback=''):
                value = re.search(r'(?:^|\| )'+re.escape(key)+r' (\d+)\b',summary)
                return int(value[1]) if value else fallback
            def retained(pattern):
                return '' if partial else count(pattern)
            warnings = list(flags)
            if result=='incomplete':
                warnings.append('incomplete')
            if not partial and metric('move buttons') != count(r'^INPUT '):
                warnings.append('button-count')
            # Visit totals must never be assigned to an individual rematch.
            single = number(trace,'matches') == 1
            rows.append(dict(
                match=int(mid), build=build[1] if build else 'legacy',
                difficulty=difficulty[1] if difficulty else 'unknown', p1=p1, p2=p2,
                winner=result, p2_rounds=b, p1_rounds=a, stage=stage, seed=seed,
                p1_slot=d1, p2_slot=d2, p1_hp_lost=metric('P1 HP drops'),
                p2_hp_lost=number(header,'P2 HP lost') if single else '',
                hurt_starts=metric('P2 hurt'), wrong_blocks=metric('wrong blocks'),
                crushes=metric('guard crushes'), buttons=metric('move buttons'),
                timeouts=metric('timeouts',retained(r'^NO_START ')),
                anti_air=metric('anti-air buttons'),
                aa_vs_fall=retained(r'^INPUT .* anti-air/623B .* p1=78@'),
                from_302_to_6C=retained(r'^INPUT .* combo/6C .* p2=302@'),
                from_322_to_236C=retained(r'^INPUT .* combo/236C .* p2=322@'),
                dash_shots=metric('dash shots',retained(r'^ACTION .* shot/6C .* p2=418@')),
                escape_inputs=metric('escape inputs'), escape_starts=metric('escape starts'),
                visit_maps=n['maps'],visit_inputs=n['inputs'],visit_suspended=n['suspended'],
                visit_replaced=n['replaced'],visit_pending=n['pending'],
                capture_flags=' '.join(warnings) or 'ok'))
            row = rows[-1]
            notes = []
            if row['timeouts']:
                notes.append('no-start')
            if row['crushes']:
                notes.append('crush')
            if row['wrong_blocks']:
                notes.append('wrong-block')
            if row['difficulty']=='Lunatic' and p2=='Marisa':
                for metric_name in ('aa_vs_fall','from_302_to_6C','from_322_to_236C','dash_shots'):
                    if row[metric_name]:
                        notes.append(metric_name)
            row['review_flags']=' '.join(notes)
        return rows, review
    except (IndexError, KeyError, UnicodeError) as exc:
        raise ValueError('Invalid or incomplete LocalAI event report') from exc


def index(out):
    # Rebuild from completed folders so an interrupted write can be repaired.
    rows = []
    for path in sorted((out/'visits').glob('*/summary.json')):
        if not path.parent.name.startswith('.'):
            rows.extend(json.loads(path.read_text(encoding='utf-8')))
    rows.sort(key=lambda r:(r['saved_utc'], r['visit'], r['match']))
    if rows:
        with tempfile.TemporaryDirectory(dir=out) as tmp:
            table = Path(tmp)/'matches.csv'
            with table.open('w',newline='',encoding='utf-8') as fp:
                writer = csv.DictWriter(fp,fieldnames=rows[0].keys())
                writer.writeheader()
                writer.writerows(rows)
            os.replace(table,out/'matches.csv')


def save(path, out, tag):
    raw = path.read_bytes()
    rows, review = inspect(raw)
    digest = hashlib.sha256(raw).hexdigest()
    first = rows[0]
    name = f"{first['build']}-{first['p1']}-vs-{first['p2']}-{digest[:16]}"
    if (out/'matches.csv').exists() and not (out/'.capture.lock').exists():
        raise ValueError(f'Existing matches.csv in {out}. Choose a fresh --out directory.')
    visits = out/'visits'
    dest = visits/name
    visits.mkdir(parents=True,exist_ok=True)
    # Each visit is stored as a complete bundle. The original export is read only.
    with (out/'.capture.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        if dest.exists():
            if (dest/'events.txt').read_bytes()!=raw:
                raise ValueError(f'Archive conflict at {dest}')
            index(out)
            print(f'Already captured | {dest}',flush=True)
            return
        stamp = datetime.now(timezone.utc).isoformat(timespec='microseconds')
        rows = [dict(visit=name, saved_utc=stamp, label=tag, **row) for row in rows]
        with tempfile.TemporaryDirectory(dir=visits) as tmp:
            bundle=Path(tmp)/'bundle'
            bundle.mkdir()
            (bundle/'events.txt').write_bytes(raw)
            (bundle/'summary.json').write_text(json.dumps(rows,indent=2)+'\n',encoding='utf-8')
            (bundle/f'review-{name}.txt').write_text(review+'\n',encoding='utf-8')
            bundle.rename(dest)
        index(out)
    for r in rows:
        print(f"{r['p1']} vs {r['p2']} | P2 {r['p2_rounds']}-{r['p1_rounds']} | "
              f"winner {r['winner']} | timeouts {r['timeouts']} | crushes {r['crushes']} | "
              f"capture {r['capture_flags']} | review {r['review_flags'] or '-'}",flush=True)
    print(f'Saved | {dest}',flush=True)


def watch(source,out,tag,new_only):
    seen = None
    if new_only and source.exists():
        initial = source.stat()
        seen = initial.st_ino,initial.st_mtime_ns,initial.st_size
    print(f'Watching {source}\nArchive {out}\nCtrl+C stops capture.',flush=True)
    while True:
        try:
            st = source.stat()
            sig = st.st_ino,st.st_mtime_ns,st.st_size
            if sig != seen and st.st_size:
                # The mod publishes by rename. Also wait for a stable manual copy.
                time.sleep(.15)
                current = source.stat()
                if (current.st_ino,current.st_mtime_ns,current.st_size) != sig:
                    continue
                try:
                    save(source,out,tag)
                except ValueError as exc:
                    print('Skipped |',exc,flush=True)
                seen = sig
        except FileNotFoundError:
            seen = None
        time.sleep(.35)
