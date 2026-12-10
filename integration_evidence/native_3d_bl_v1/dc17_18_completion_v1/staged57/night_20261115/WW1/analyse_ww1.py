#!/usr/bin/env python3
"""Summarise all WW1 prototype runs into a clean comparison table."""
import hashlib
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent


def parse_run(case_dir: Path):
    res_path = case_dir / 'construction_result.json'
    if not res_path.exists():
        return None
    res = json.loads(res_path.read_text())
    mesh_path = case_dir / 'frozen_geometry_accepted.su2'
    mesh_sha = hashlib.sha256(mesh_path.read_bytes()).hexdigest()[:12] if mesh_path.exists() else 'missing'
    rdir = case_dir / 'rank_output/1'
    gb_c, comm_c, gb_q, opt_q = [], [], [], []
    bad_q = 0
    edgecut = None
    own_ratio = None
    migrate = None
    job_peak = 0
    geom_pos = 0
    geom_unit = 0
    for r in range(6):
        p = rdir / f'rank.{r}/stdout'
        if not p.exists():
            continue
        lines = p.read_text(errors='replace').splitlines()
        last_b = None
        for line in lines:
            if 'NATIVE3D_TIMER ' in line:
                m = re.search(r'boundary=(\S+)', line)
                if m:
                    last_b = m.group(1)
            if r == 0:
                m = re.search(r'NATIVE3D rank=\S+ .*?\bjob_peak_rss=(\d+)', line)
                if m:
                    job_peak = max(job_peak, int(m.group(1)))
                if 'NATIVE3D_PHASE_OWNERSHIP ' in line and 'quality=0' in line and 'evaluate=1' in line:
                    m = re.search(r'migrate=(\d+).*?owned_ratio=([0-9.]+)', line)
                    if m:
                        migrate = int(m.group(1))
                        own_ratio = float(m.group(2))
            if 'NATIVE3D_PARTITION ' in line and edgecut is None:
                m = re.search(r'edgecut=(\d+)', line)
                if m:
                    edgecut = int(m.group(1))
            if 'NATIVE3D_PARTITION ' in line:
                mp = re.search(r'geometry_positive_cells=(\d+)', line)
                mu = re.search(r'geometry_unit_cells=(\d+)', line)
                if mp and mu:
                    geom_pos += int(mp.group(1))
                    geom_unit += int(mu.group(1))
            if 'NATIVE3D_STAGE ' in line and 'stage=quality_entry' in line:
                m = re.search(r'q_bad=(\d+)', line)
                if m:
                    bad_q += int(m.group(1))
        g_c = c_c = g_q = o_q = 0.0
        if last_b:
            for line in lines:
                if 'NATIVE3D_TIMER ' in line and f'boundary={last_b} ' in line:
                    mo = re.search(r'operation=(\S+)', line)
                    mp = re.search(r'phase=(\S+)', line)
                    me = re.search(r'exclusive_seconds=([0-9.eE+-]+)', line)
                    if mo and mp and me:
                        op, ph, ex = mo.group(1), mp.group(1), float(me.group(1))
                        if ph == 'construction' and op == 'geometry_bound':
                            g_c = ex
                        elif ph == 'construction' and op == 'communication':
                            c_c = ex
                        elif ph == 'quality' and op == 'geometry_bound':
                            g_q = ex
                        elif ph == 'quality' and op == 'quality_optimization':
                            o_q = ex
        gb_c.append(g_c)
        comm_c.append(c_c)
        gb_q.append(g_q)
        opt_q.append(o_q)
    return {
        'label': case_dir.name.replace('run_', ''),
        'accepted': res.get('accepted'),
        'sec': round(res.get('seconds', 0.0), 1),
        'cells': res.get('final_cells'),
        'mesh': mesh_sha,
        'own_ratio': round(own_ratio, 2) if own_ratio is not None else None,
        'mig': migrate,
        'peak_MiB': round(job_peak / 2**20, 1) if job_peak else None,
        'edgecut': edgecut,
        'unit_pct': round(100.0 * geom_unit / geom_pos, 1) if geom_pos else None,
        'gb_max': round(max(gb_c), 1) if gb_c else None,
        'gb_mean': round(sum(gb_c) / len(gb_c), 1) if gb_c else None,
        'comm_max': round(max(comm_c), 1) if comm_c else None,
        'qual_max': round(max(a + b for a, b in zip(gb_q, opt_q)), 1) if gb_q else None,
        'bad_q': bad_q,
    }


def main():
    rows = []
    for d in sorted(HERE.glob('run_*')):
        if d.is_dir():
            r = parse_run(d)
            if r:
                rows.append(r)
    hdr = f"{'label':12s} {'acc':5s} {'sec':6s} {'cells':7s} {'mesh':12s} {'ratio':5s} {'mig':3s} {'peakMiB':8s} {'cut':6s} {'u%':5s} {'gbMax':6s} {'gbAvg':6s} {'cMax':6s} {'qMax':6s} {'badQ':5s}"
    print(hdr)
    print('-' * len(hdr))
    for r in rows:
        print(f"{r['label']:12s} {str(r['accepted']):5s} {r['sec']:6.1f} {str(r['cells']):7s} {r['mesh']:12s} "
              f"{str(r['own_ratio']):5s} {str(r['mig']):3s} {str(r['peak_MiB']):8s} {str(r['edgecut']):6s} "
              f"{str(r['unit_pct']):5s} {str(r['gb_max']):6s} {str(r['gb_mean']):6s} {str(r['comm_max']):6s} "
              f"{str(r['qual_max']):6s} {str(r['bad_q']):5s}")


if __name__ == '__main__':
    main()
