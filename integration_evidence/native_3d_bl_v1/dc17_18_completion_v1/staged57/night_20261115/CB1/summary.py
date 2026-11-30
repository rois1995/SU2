"""CB1: summary of one frozen event-1 replay (core passes, quality entry debt, phase times). Read-only."""
import collections, re, sys
from pathlib import Path

STAMP = re.compile(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<stdout>:')


def rows(text, tag):
    return [dict(x.split('=', 1) for x in l.split() if '=' in x) for l in text.splitlines() if tag in l]


def main(case):
    base = Path(case) / 'rank_output/1'
    total = collections.Counter()
    for r in range(6):
        text = STAMP.sub('', (base / f'rank.{r}/stdout').read_text(errors='replace'))
        core = rows(text, 'NATIVE3D_LOCAL_CORE rank=')
        loc = [d for d in rows(text, 'NATIVE3D_QUALITY_LOCATION') if d.get('census') == '0'][:1]
        entry = [d for d in rows(text, 'stage=quality_entry') if 'q_bad' in d][:1]
        phases = collections.defaultdict(float)
        for d in rows(text, 'NATIVE3D_TIMER '):
            if d.get('root') == 'remesh' and d.get('boundary') == 'final':
                phases[d['phase']] += float(d['exclusive_seconds'])
                if d['phase'] == 'quality': phases['q/' + d['operation']] += float(d['exclusive_seconds'])
        summ = [d for d in rows(text, 'NATIVE3D_TIMER_SUMMARY') if d.get('root') == 'remesh' and d.get('boundary') == 'final']
        passes = ' '.join(f"p{d['pass']}:{d['cells_in']}->{d['cells_out']} bad={d['bad_out']} longB={d['long_left_border']} t={float(d['seconds']):.1f}" for d in core)
        e = entry[0] if entry else {}
        l = loc[0] if loc else {}
        print(f"r{r} {passes}")
        print(f"    entry cells={e.get('cells')} q_bad={e.get('q_bad')} j_bad={e.get('j_bad')} q_surf={l.get('q_surface')} q_int={l.get('q_interior')}"
              f" | prep={phases['preparation']:.1f} constr={phases['construction']:.1f} quality={phases['quality']:.1f}"
              f" (join={phases['q/join_wait']:.1f}) proof={phases['final_proof']:.1f} root={float(summ[0]['root_seconds']) if summ else 0:.1f}")
        for k in ('q_surface', 'q_interior'):
            total[k] += int(l.get(k, 0))
        total['q_bad'] += int(e.get('q_bad', 0)); total['j_bad'] += int(e.get('j_bad', 0))
    print('totals', dict(total))


if __name__ == '__main__':
    main(sys.argv[1])
