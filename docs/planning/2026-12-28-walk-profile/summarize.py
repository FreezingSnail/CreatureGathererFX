#!/usr/bin/env python3
import math
import re
import sys

if len(sys.argv) != 2:
    raise SystemExit('usage: summarize.py <captured-serial-log>')

lines = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
records = {}
current = None
for line in lines:
    if line.startswith('walk_profile mode='):
        fields = dict(re.findall(r'(\w+)=([^ ]+)', line))
        current = (fields['mode'], fields['metric'])
        records[current] = {'meta': fields, 'samples': samples}
    elif line.startswith('walk_profile_samples='):
        samples = [int(x) for x in line.split('=', 1)[1].split(',')]
    elif line.startswith('walk_profile_phase_worst=') and current:
        records[current]['phase_worst'] = [int(x) for x in line.split('=', 1)[1].split(',')]
    elif line.startswith('walk_profile_share_pct=') and current:
        records[current]['share'] = line.split('=', 1)[1]

for mode in ('idle', 'horizontal-right', 'vertical-down'):
    whole = records.get((mode, 'frame'), {}).get('samples', [])
    print(mode)
    if not whole:
        print('  missing frame samples')
        continue
    for metric in ('frame', 'update', 'render_incl_blit', 'display_spi', 'audio_service'):
        rec = records.get((mode, metric))
        if not rec or not rec.get('samples'):
            print(f'  {metric}: missing')
            continue
        values = sorted(rec['samples'])
        p95 = values[math.ceil(0.95 * len(values)) - 1]
        median = (values[(len(values) - 1) // 2] + values[len(values) // 2]) // 2
        misses = sum(v > 19230 for v in values) if metric == 'frame' else '-'
        share = rec.get('share', '-') if metric != 'frame' else '100.0'
        print(f'  {metric}: n={len(values)} median={median}us p95={p95}us '
              f'worst={values[-1]}us missed={misses} share={share}%')
        if metric in ('frame', 'render_incl_blit'):
            print('    phase worst us: ' + ','.join(map(str, rec.get('phase_worst', []))))
    meta = records[(mode, 'frame')]['meta']
    print('  movement rows4/rows5={} / {}; phase bins {}; masks {}'.format(
        meta.get('rows4', '?'), meta.get('rows5', '?'),
        meta.get('phase_counts', '?'), meta.get('masks', '?')))
