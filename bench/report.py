"""Collect and validate all trials before replacing the two Markdown reports."""
import argparse
import contextlib
import csv
import datetime
import io
import math
import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile
from direct import summary, timing_table
from synthetic_generator import generate_cases

ROOT = Path(__file__).resolve().parents[1]
SUITES = {'policies': 'Planning policies', 'comparison': 'Reference routines',
          'extended': 'Additional layouts', 'pairs': 'Exchange check'}
LABELS = {'Coprime': 'Coprime rotation', 'Equal': 'Equal swap',
          'Fibonacci': 'Fibonacci swap', 'Random': 'Random 1024'}
SWAPS = ['Coprime rotation', 'Equal swap', 'Fibonacci swap']
EXPECTED = {
    'policies': dict.fromkeys(SWAPS + ['Skew swap', 'Random 16'], ['Cycle','Snapshot','Reuse']),
    'comparison': {**dict.fromkeys(SWAPS, ['Rotate','Snapshot','Reuse','Full']),
                   'Random 1024': ['Reuse','Full']},
    'extended': dict.fromkeys(['Near-equal swap','Three blocks','Random 64','Random 256'],
                              ['Snapshot','Reuse','Full']),
    'pairs': dict.fromkeys(SWAPS[1:], ['Rotate','Snapshot','Reuse'])
}


def collect(folder):
    """Keep raw output outside the source tree for checking or reformatting."""
    cpus = sorted(os.sched_getaffinity(0))
    if len(cpus) != 1:
        raise SystemExit('Pin to one available CPU, e.g. taskset -c 2 python3 bench/report.py')
    model = next(x.split(':',1)[1].strip() for x in Path('/proc/cpuinfo').read_text().splitlines()
                 if x.startswith('model name'))
    compiler = subprocess.check_output([os.getenv('CXX','g++'),'--version'], text=True).splitlines()[0]
    info = (f'{datetime.date.today()} · {model} · logical CPU {cpus[0]} · '
            f'{platform.system()} {platform.release()} · {compiler} · '
            f'{" ".join(platform.libc_ver())} · C++17 `-O3`')
    (folder/'host.txt').write_text(info)
    def run(suite, name, options=()):
        print('Running', name, flush=True)
        with (folder/(name+'.out')).open('w') as out, (folder/(name+'.log')).open('w') as err:
            subprocess.run([sys.executable,'bench/run.py',suite,*options], cwd=ROOT,
                           stdout=out, stderr=err, check=True)
    run('audit','audit')
    run('direct','direct')
    for suite in SUITES:
        run(suite, suite)
        run(suite, suite+'-shared', ['--shared'])
    (folder/'complete').touch()


def research(path, suite):
    """Check every layout, method and round, then summarize each timing column."""
    n = 42 if suite == 'pairs' else 12
    values = {}
    for row in csv.DictReader(path.read_text().splitlines()):
        case = LABELS.get(row['case'], row['case'])
        key = (case, row['method'], int(row['trial']))
        times = tuple(float(row[x]) for x in ('plan_ms','execute_ms','combined_ms'))
        if key in values or any(not math.isfinite(t) or t < 0 for t in times) or times[-1] <= 0:
            raise ValueError(f'Bad measurement {key} in {path}')
        values[key] = times
    expected = {(c,m,i) for c,methods in EXPECTED[suite].items()
                for m in methods for i in range(1,n+1)}
    if values.keys() != expected:
        raise ValueError(f'Unexpected or missing trials in {path}')
    lines = ['| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |',
             '|---|---|---:|---:|---:|']
    for case,methods in EXPECTED[suite].items():
        for m in methods:
            columns = zip(*(values[case,m,i] for i in range(1,n+1)))
            build, execute, total = [summary(col) for col in columns]
            if m in ('Full','Rotate'):
                build = '—'
            lines.append(f'| {case} | {m} | {build} | {execute} | {total} |')
    return '\n'.join(lines)


def render(folder):
    """Reject incomplete suites and reuse exactly the same host description in both files."""
    if not (folder/'complete').is_file():
        raise ValueError('Incomplete run')
    host = (folder/'host.txt').read_text().strip()
    raw = (folder/'direct.log').read_text().splitlines()
    if {r.split()[0].replace('_',' ') for r in raw} != {c for c,_ in generate_cases()}:
        raise ValueError('Unexpected Direct inputs')
    with contextlib.redirect_stdout(io.StringIO()) as buf:
        timing_table(raw)
    sections = [host]
    for suite,title in SUITES.items():
        for suffix,build in [('', 'standard'),('-shared','shared loop')]:
            sections += [f'### {title}, {build}', research(folder/(suite+suffix+'.out'), suite)]
    return host+'\n\n'+buf.getvalue().strip(), '\n\n'.join(sections)


def replace_section(path, name, content):
    text = path.read_text()
    start, end = [f'<!-- {name}:{x} -->' for x in ('start','end')]
    if text.count(start)!=1 or text.count(end)!=1 or text.index(start)>text.index(end):
        raise ValueError(f'Check report markers in {path}')
    return text.split(start)[0]+start+'\n'+content+'\n'+end+text.split(end)[1]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--from-dir', type=Path, help='reuse completed raw logs')
    args = parser.parse_args()
    folder = args.from_dir or Path(tempfile.mkdtemp(prefix='relocation-'))
    print('Logs in', folder, flush=True)
    if not args.from_dir:
        collect(folder)
    direct, details = render(folder)
    readme, report = ROOT/'README.md', ROOT/'BENCHMARKS.md'
    first = replace_section(readme, 'direct', direct)
    second = replace_section(report, 'research', details)
    readme.write_text(first)
    report.write_text(second)
