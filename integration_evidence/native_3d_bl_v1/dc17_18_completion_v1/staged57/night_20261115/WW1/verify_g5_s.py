#!/usr/bin/env python3
"""Verify WW1 G5 S1, S2, and isolated event-2 restart against all standing gates and write accepted_reference.json."""
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
G5 = HERE / 'G5'
SU2 = Path('/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/build-integrated-v3-p5-20261114/SU2_CFD/src/SU2_CFD')
PAYLOADS = [
    'adapted_mesh_adap_00001.su2',
    'adapted_mesh_adap_00001.su2.native_ref',
    'restart_flow_adap_00001.dat',
    'adapted_mesh_adap_00002.su2',
    'adapted_mesh_adap_00002.su2.native_ref',
    'restart_flow_adap_00002.dat',
]
MEM_LIMIT_BYTES = 19073 * 1024 * 1024
EVENT_LIMIT_SEC = 5400.0


def sha256(p: Path) -> str:
    h = hashlib.sha256()
    with p.open('rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def check_run(tag: str):
    d = G5 / tag
    rdir = d / 'rank_output/1'
    hashes = {name: sha256(d / name) for name in PAYLOADS}
    job_peak = 0
    ev_times = {1: [], 2: []}
    min_cov = {1: 100.0, 2: 100.0}
    fixed_ok = True
    fixed_count = 0
    complete_events = {r: 0 for r in range(6)}
    own_ratios = []
    for r in range(6):
        # mpirun --timestamp-output can wrap long lines with a mid-line timestamp prefix; strip prefixes first.
        raw = (rdir / f'rank.{r}/stdout').read_text(errors='replace')
        cleaned = re.sub(r'[A-Z][a-z]{2} [A-Z][a-z]{2}\s+\d+ \d{2}:\d{2}:\d{2} \d{4}<stdout>:', '', raw)
        ev_idx = 0
        for line in cleaned.splitlines():
            if 'NATIVE3D_TIMER_SUMMARY ' in line:
                fixed_count += 1
                if 'fixedstorage=4120' not in line:
                    fixed_ok = False
                m_root = re.search(r'root=(\S+)', line)
                m_bnd = re.search(r'boundary=(\S+)', line)
                m_cov = re.search(r'coverage=([0-9.eE+-]+)', line)
                m_tot = re.search(r'root_seconds=([0-9.eE+-]+)', line)
                if m_root and m_root.group(1) == 'remesh' and m_bnd and m_bnd.group(1) == 'exit':
                    ev_idx += 1
                    if ev_idx in (1, 2):
                        if m_cov:
                            min_cov[ev_idx] = min(min_cov[ev_idx], 100.0 * float(m_cov.group(1)))
                        if m_tot:
                            ev_times[ev_idx].append(float(m_tot.group(1)))
            if 'NATIVE3D rank=' in line and 'complete=1' in line:
                m_rk = re.search(r'NATIVE3D rank=(\d+)', line)
                if m_rk:
                    complete_events[int(m_rk.group(1))] += 1
                m_pk = re.search(r'job_peak_rss=(\d+)', line)
                if m_pk:
                    job_peak = max(job_peak, int(m_pk.group(1)))
            if r == 0 and 'NATIVE3D_PHASE_OWNERSHIP ' in line and 'quality=0' in line and 'evaluate=1' in line:
                m = re.search(r'migrate=(\d+).*?owned_ratio=([0-9.]+)', line)
                if m:
                    own_ratios.append((int(m.group(1)), float(m.group(2))))
    ev_max = {k: (max(v) if v else None) for k, v in ev_times.items()}
    ok = (
        all(c >= 2 for c in complete_events.values())
        and fixed_ok and fixed_count > 0
        and job_peak > 0 and job_peak <= MEM_LIMIT_BYTES
        and all(ev_max[k] is not None and ev_max[k] <= EVENT_LIMIT_SEC for k in (1, 2))
        and all(min_cov[k] >= 95.0 for k in (1, 2))
    )
    return {
        'tag': tag, 'ok': ok, 'payload_hashes': hashes,
        'event_max_seconds': ev_max, 'min_timer_coverage': min_cov,
        'job_peak_bytes': job_peak, 'job_peak_MiB': round(job_peak / 2**20, 1),
        'fixedstorage_4120_ok': fixed_ok, 'fixedstorage_rows': fixed_count,
        'complete_events_per_rank': complete_events, 'ownership_evals': own_ratios,
    }


def check_restart():
    d = G5 / 'S1_restart'
    rst = d / 'continued508_restart.dat'
    hist = d / 'continued508_history.csv'
    ok = rst.exists() and rst.stat().st_size > 0 and hist.exists() and hist.stat().st_size > 0
    return {'ok': ok, 'restart_bytes': rst.stat().st_size if rst.exists() else 0,
            'history_lines': len(hist.read_text().splitlines()) if hist.exists() else 0}


def main():
    s1 = check_run('S1')
    s2 = check_run('S2')
    rst = check_restart()
    identical = (s1['payload_hashes'] == s2['payload_hashes'])
    all_ok = s1['ok'] and s2['ok'] and rst['ok'] and identical
    summary = {'passed': all_ok, 'identical_6_payloads': identical,
               'su2_cfd_sha256': sha256(SU2), 'S1': s1, 'S2': s2, 'S1_restart': rst}
    print(json.dumps(summary, indent=2))
    if all_ok:
        ref = {
            'item': 'WW1',
            'mode': 'S',
            'su2_cfd_sha256': summary['su2_cfd_sha256'],
            'workflows': {
                'S': {
                    'payload_hashes': s1['payload_hashes'],
                    'S1_event_max_seconds': s1['event_max_seconds'],
                    'S2_event_max_seconds': s2['event_max_seconds'],
                    'S1_job_peak_MiB': s1['job_peak_MiB'],
                    'S2_job_peak_MiB': s2['job_peak_MiB'],
                    'S1_ownership_evals': s1['ownership_evals'],
                    'S1_restart': rst,
                }
            }
        }
        (HERE / 'accepted_reference.json').write_text(json.dumps(ref, indent=2) + '\n')
        print('WROTE accepted_reference.json')
    sys.exit(0 if all_ok else 1)


if __name__ == '__main__':
    main()
