"""Update the marked tables in README.md and VULKAN_BENCHMARKS.md."""

import argparse
import csv
import json
from pathlib import Path
import statistics

ROOT = Path(__file__).resolve().parent.parent
SUITES = {'main': 'Main comparison', 'controls': 'Scratch and WA controls',
          'ablation': 'Optimization ablations'}
CORE = ('auto', 'dag', 'full')
REPRESENTATIVE = ('Equal swap', 'Fibonacci swap', 'Coprime rotation', 'Random 1024',
                  'Capture-254', 'Capture-261', 'Capture-109')
PROFILE_ORDER = (*CORE, 'rotate', 'snapshot', 'reuse', 'waves', 'fixed', 'no-chain',
                 'no-block', 'no-boundary', 'wave128', 'logical-limit')


def table(headers, rows):
    lines = ['| ' + ' | '.join(headers) + ' |',
             '| ' + ' | '.join('---' for _ in headers) + ' |']
    lines.extend('| ' + ' | '.join(str(value).replace('|', r'\|') for value in row) + ' |'
                 for row in rows)
    return '\n'.join(lines)


def update(path, marker, body):
    start = f'<!-- {marker}:start -->'
    stop = f'<!-- {marker}:end -->'
    note = path.read_text()
    if note.count(start) != 1 or note.count(stop) != 1:
        raise ValueError(f'Expected one {marker} block in {path}')
    prefix, rest = note.split(start)
    _, suffix = rest.split(stop)
    path.write_text(f'{prefix}{start}\n\n{body}\n\n{stop}{suffix}')


def read_csv(path):
    with path.open(newline='') as source:
        return list(csv.DictReader(source))


def number(value, decimals=3):
    return f'{float(value):,.{decimals}f}' if value else '—'


def integer(value):
    return f'{int(value):,}'


def metric(row, name, stat='median'):
    return number(row[f'{name}_ms_{stat}'])


def extents(row, name):
    return '–'.join(metric(row, name, stat) for stat in ('min', 'max'))


def route(row):
    if row['status'] != 'ok':
        return '—'
    return row['route']


def condition(row):
    if row['profile'] == 'full':
        return f"Full / {integer(row['grant_bytes'])} B"
    return f"{row['profile']} / {integer(row['grant_bytes'])} B / {int(row['wa_milli']) / 1000:.3f}"


def compact(main, devices):
    entries = {(r['device'], r['case'], r['profile']): r for r in main}
    lines = []
    for dev in devices:
        for case in REPRESENTATIVE:
            auto, dag, full = (entries.get((dev, case, p)) for p in CORE)
            if auto is None:
                continue
            lines.append((devices[dev][0], case, route(auto),
                          *(metric(row, 'total') if row else '—' for row in (auto, dag, full)),
                          number(auto['total_wa'], 6)))
    return table(('GPU', 'Layout', 'Auto route', 'Auto (ms)', 'DAG (ms)', 'Full (ms)', 'Auto WA'), lines)


def full_timings(rows):
    return table(('Layout', 'Profile / grant / WA limit', 'Route', 'Trials', 'Plan med.',
                  'Schedule med.', 'Record med.', 'GPU first', 'GPU med.', 'GPU min–max',
                  'Total first', 'Total med.', 'Total min–max'),
                 ((r['case'], condition(r), route(r), r['warm_trials'],
                   *(metric(r, m) for m in ('plan', 'schedule', 'record')),
                   metric(r, 'gpu', 'first'), metric(r, 'gpu'), extents(r, 'gpu'),
                   metric(r, 'total', 'first'), metric(r, 'total'), extents(r, 'total'))
                  for r in rows))


def host_timings(rows):
    return table(('Layout', 'Profile / grant / WA limit',
                  'Plan first', 'Plan min–max', 'Schedule first', 'Schedule min–max',
                  'Record first', 'Record min–max'),
                 ((r['case'], condition(r), metric(r, 'plan', 'first'), extents(r, 'plan'),
                   metric(r, 'schedule', 'first'), extents(r, 'schedule'),
                   metric(r, 'record', 'first'), extents(r, 'record')) for r in rows))


def traffic(rows):
    byte_counts = ('moved_bytes', 'managed_bytes', 'scratch_writes', 'peak_scratch')
    return table(('Layout', 'Profile / grant / WA limit', 'Route', 'Reason / fallback',
                  'Moved B', 'Managed B', 'Scratch writes B', 'Peak scratch B', 'Managed WA',
                  'Total WA'), ((r['case'], condition(r), r['route'], r['reason'] or '—',
                                 *(integer(r[k]) for k in byte_counts),
                                 number(r['managed_wa'], 6), number(r['total_wa'], 6)) for r in rows))


def commands(rows):
    counts = ('logical_transfers', 'movement_commands', 'copy_commands', 'copy_regions',
              'dispatches', 'barriers', 'command_bound', 'chain_dispatches', 'waves')
    return table(('Layout', 'Profile / grant / WA limit', 'Logical transfers', 'Move cmds',
                  'Copy cmds', 'Copy regions', 'Dispatches', 'Barriers', 'Command bound',
                  'Chains', 'Waves'),
                 ((r['case'], condition(r), *(integer(r[k]) for k in counts)) for r in rows))


def schedule_counts(rows):
    counts = ('ordered_calls', 'blocked_repeats', 'dag_workers', 'metadata_bytes')
    return table(('Layout', 'Profile / grant / WA limit', 'Program calls', 'Blocked repeats',
                  'DAG workers', 'Metadata B'),
                 ((r['case'], condition(r), *(integer(r[k]) for k in counts)) for r in rows))


def details(title, contents):
    return f'<details>\n<summary>{title}</summary>\n\n{contents}\n\n</details>'


def ordered(rows):
    return sorted(rows, key=lambda r: (r['case'], PROFILE_ORDER.index(r['profile']),
                                       int(r['grant_bytes']), int(r['wa_milli'])))


def upstream(path, main, devices):
    groups = {}
    for row in map(json.loads, path.read_text().splitlines()):
        groups.setdefault((row['device'], row['case']), []).append(row)
    matching = {(r['device'], r['case']): r for r in main if r['profile'] == 'auto'}
    lines = []
    for (dev, case), trials in groups.items():
        sample = matching[dev, case]
        cold, *warm = trials
        median = lambda key: statistics.median(r[key] / 1000 for r in warm)
        counts_match = all(int(sample[a]) == r[b] for r in trials for a, b in
                           (('moved_bytes', 'payload'), ('managed_bytes', 'managed_writes'),
                            ('scratch_writes', 'scratch_writes'), ('peak_scratch', 'peak'),
                            ('dispatches', 'dispatches'), ('waves', 'waves'),
                            ('movement_commands', 'commands'), ('barriers', 'barriers'),
                            ('copy_regions', 'vk_regions')))
        lines.append((devices[dev][0], case, route(sample), cold['lowering'], number(median('gpu_us')),
                      metric(sample, 'gpu'), number(cold['total_us'] / 1000),
                      number(median('total_us')), metric(sample, 'total'),
                      number(median('record_us')), metric(sample, 'record'),
                      'Match' if counts_match else 'Differ'))
    return table(('GPU', 'Layout', 'Sample route', 'Vulformer path', 'Vulformer GPU (ms)',
                  'Sample GPU (ms)', 'Vulformer first total (ms)', 'Vulformer total (ms)',
                  'Sample total (ms)', 'Vulformer record (ms)', 'Sample record (ms)',
                  'Traffic and command counts'), lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('results', type=Path)
    parser.add_argument('--upstream', type=Path)
    args = parser.parse_args()
    env = json.loads((args.results / 'main' / 'environment.json').read_text())
    datasets = {suite: read_csv(args.results / suite / 'summary.csv') for suite in SUITES}
    names = dict(line.split('\t', 1) for line in env['devices'])
    tested = {row['device'] for rows in datasets.values() for row in rows}
    devices = {dev: ('RTX 5060 Ti' if 'RTX 5060 Ti' in names[dev] else
                     'Arc A770' if 'Arc(tm) A770' in names[dev] else names[dev], names[dev])
               for dev in sorted(tested, key=int)}

    short = compact(datasets['main'], devices)
    update(ROOT / 'README.md', 'vulkan', short)
    blocks = [short, '### Recorded toolchain',
              table(('Field', 'Value'), (('System', env['platform']), ('C++', env['compiler']),
                                          ('Shader compiler', env['shader_compiler']),
                                          ('Capture archive SHA-256',
                                           env.get('archive_sha256') or 'No capture archive')))]
    for suite, title in SUITES.items():
        blocks.append(f'### {title}')
        failures = args.results / suite / 'errors.csv'
        if failures.is_file():
            blocks.append(table(('GPU', 'Layout', 'Requested profiles', 'Status', 'Detail'),
                                ((devices[r['device']][0], r['case'], r.get('profiles', '—'), r['status'],
                                  ' '.join(r['detail'].split())) for r in read_csv(failures))))
        for dev, (short_name, _) in devices.items():
            rows = ordered([r for r in datasets[suite] if r['device'] == dev])
            success = [r for r in rows if r['status'] == 'ok']
            skipped = [r for r in rows if r['status'] != 'ok']
            blocks.extend((details(f'{short_name} timings (ms)', full_timings(success)),
                           details(f'{short_name} host timing ranges (ms)', host_timings(success)),
                           details(f'{short_name} traffic and scratch', traffic(success)),
                           details(f'{short_name} movement commands', commands(success)),
                           details(f'{short_name} schedule counters', schedule_counts(success))))
            if skipped:
                blocks.append(details(f'{short_name} unavailable profiles',
                                      table(('Layout', 'Profile / grant / WA limit', 'Status', 'Reason'),
                                            ((r['case'], condition(r), r['status'], r['reason'])
                                             for r in skipped))))
    report = ROOT / 'VULKAN_BENCHMARKS.md'
    update(report, 'measurements', '\n\n'.join(blocks))
    if args.upstream:
        update(report, 'upstream', upstream(args.upstream, datasets['main'], devices))


if __name__ == '__main__':
    main()
