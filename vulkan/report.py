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
PROFILE_ORDER = (*CORE, 'standard', 'rotate', 'snapshot', 'reuse', 'waves', 'fixed', 'no-chain',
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
    return row['route'] + (' + Bands' if row.get('recorder') == 'bands' else '')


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


def shared_results(folder):
    rows = read_csv(folder / 'summary.csv')
    caps = (512, 4096, 16384, 0)
    names = dict(line.split('\t', 1) for line in
                 json.loads((folder / 'environment.json').read_text())['devices'])
    groups = {}
    for row in rows:
        key = row['device'], row['case']
        profile = row['profile']
        cap = int(row['grant_bytes'])
        if row['status'] != 'ok' or row['warm_trials'] == '0':
            continue
        if profile == 'shared' and (row['scratch_writes'] != '0' or row['peak_scratch'] != '0'
                                    or row['managed_bytes'] != row['moved_bytes']):
            raise ValueError(f'Unexpected shared traffic for {key}')
        groups.setdefault(key, {})[profile, cap] = row

    blocks = []
    for device in sorted({dev for dev, name in groups}):
        summary, timings, traffic = [], [], []
        for (dev, case), trials in groups.items():
            if dev != device:
                continue
            baseline = trials.get(('dag', 4096))
            shared = [trials.get(('shared', cap)) for cap in caps]
            summary.append((case, *(metric(r, 'total') if r else '—' for r in shared),
                            metric(baseline, 'total') if baseline else '—',
                            baseline['total_wa'] if baseline else '—'))
            for row in [*shared, baseline]:
                if not row:
                    continue
                label = 'External' if row['profile'] == 'dag' else 'Shared'
                grant = row['grant_bytes']
                cap = integer(grant) if grant != '0' else 'Device'
                timings.append((case, label, cap, row['warm_trials'],
                                *(metric(row, part) for part in ('plan', 'schedule', 'record', 'gpu')),
                                extents(row, 'gpu'), metric(row, 'total', 'first'),
                                metric(row, 'total'), extents(row, 'total')))
                # The shared shader strides over paths beyond the recorder's dispatch cap.
                group_count = min(int(row['dag_workers']), 65535) if label == 'Shared' else 0
                per_group = int(row['shared_bytes_per_group'])
                traffic.append((case, label, cap, integer(per_group), integer(group_count) if group_count else '—',
                                integer(group_count * per_group), *(integer(row[field]) for field in
                                ('peak_scratch', 'managed_bytes',
                                 'scratch_writes', 'dispatches')), row['total_wa']))
        blocks.extend((f'### {names[device]}',
                       table(('Layout', '512 B', '4 KiB', '16 KiB', 'Device limit',
                              'External 4 KiB', 'External WA'), summary),
                       details('Timing components and ranges (ms)',
                               table(('Layout', 'DAG', 'Cap B', 'Repeats', 'Plan', 'Schedule',
                                      'Record', 'GPU', 'GPU min–max', 'First total',
                                      'Total', 'Total min–max'), timings)),
                       details('Boundary storage and logical writes',
                               table(('Layout', 'DAG', 'Cap B', 'Shared B/group', 'Shared groups',
                                      'Sum B', 'Peak external B',
                                      'Managed writes B', 'External writes B', 'Dispatches', 'WA'),
                                     traffic))))
    if (folder / 'errors.csv').exists():
        errors = read_csv(folder / 'errors.csv')
        blocks.append(table(('Device', 'Layout', 'Profile', 'Error'),
                            ((names[r['device']], r['case'], r['profiles'], r['status'])
                             for r in errors)))
    return '\n\n'.join(blocks)


def rtx_comparison(trials, devices):
    cases = {}
    routes = {}
    traffic = {}
    auto_counts = {}
    auto_writes = {}
    for row in trials:
        if devices[row['device']][0] != 'RTX 5060 Ti' or row['profile'] not in ('auto', 'full', 'copy'):
            continue
        if row['status'] != 'ok' or row['trial'] == '0':
            continue
        # Split each wall-clock sample before taking medians. GPU timestamps
        # exclude queue submission and the host's wait for the fence.
        plan = sum(float(row[field]) for field in ('plan_ms', 'schedule_ms', 'record_ms'))
        execute = float(row['total_ms']) - plan
        key = row['device'], row['case']
        if row['profile'] == 'auto':
            method = {'dag': 'DAG', 'waves': 'Reverse waves', 'waves+dag': 'Waves + DAG'}.get(
                row['route'], row['route'].capitalize())
            routes[key] = method + (' + Bands' if row.get('recorder') == 'bands' else '')
            auto_writes[key] = int(row['managed_bytes']), int(row['scratch_writes'])
            auto_counts[key] = (row['copy_commands'], row['dispatches'], row['total_wa'])
        if row['profile'] == 'copy':
            traffic[key] = int(row['scratch_writes']), int(row['moved_bytes'])
        profiles = cases.setdefault(key, {})
        profiles.setdefault(row['profile'], []).append((plan, execute, row['gpu_ms']))

    lines, copies, ranges, writes = [], [], [], []
    for key, profiles in sorted(cases.items()):
        if len(profiles) != 3:
            continue
        times = []
        for phase in (0, 1):
            medians = [statistics.median(sample[phase] for sample in profiles[m])
                       for m in ('auto', 'full')]
            pair = [f'{value:,.3f}' for value in medians]
            if phase == 1 and pair[0] != pair[1]:
                faster = medians.index(min(medians))
                pair[faster] = f'**{pair[faster]}**'
            times.extend(pair)
        copy = profiles['copy']
        record = statistics.median(sample[0] for sample in copy)
        execute = statistics.median(sample[1] for sample in copy)

        def gpu_median(mode):
            values = [float(sample[2]) for sample in profiles[mode] if sample[2]]
            return f'{statistics.median(values):.3f}' if values else '—'

        def exec_range(mode):
            values = [sample[1] for sample in profiles[mode]]
            return f'{min(values):.3f}–{max(values):.3f}'

        size, moved = traffic[key]
        managed, scratch = auto_writes[key]
        written = managed + scratch
        auto_exec = statistics.median(sample[1] for sample in profiles['auto'])
        lines.append((key[1], routes[key], *times, f'{execute:,.3f}',
                      f'{written / 1e9:.3f} / {size / 1e9:.3f}'))
        writes.append((key[1], f'{managed:,}', f'{scratch:,}', f'{written:,}', f'{size:,}',
                       f'{written / 1e6 / auto_exec:.1f}', f'{size / 1e6 / execute:.1f}'))
        copies.append((key[1], f'{size:,}', f'{moved:,}', f'{size + moved:,}',
                       f'{record:.4f}', f'{execute:.3f}',
                       gpu_median('copy')))
        ranges.append((key[1], exec_range('auto'), exec_range('copy'), gpu_median('auto'),
                       gpu_median('full'), gpu_median('copy'), *auto_counts[key]))
    if lines:
        summary = table(('Layout', 'Auto route', 'Auto Plan', 'Full Plan', 'Auto Exec',
                         'Full Exec', 'Copy Exec', 'GB written (Auto / Copy)'), lines)
        sizes = table(('Layout', 'Copy bytes', 'Moved bytes', 'Full bytes', 'Copy Plan',
                       'Copy Exec', 'Copy GPU'), copies)
        spread = table(('Layout', 'Auto Exec range', 'Copy Exec range', 'Auto GPU', 'Full GPU',
                        'Copy GPU', 'Auto copies', 'Auto dispatches', 'Auto WA'), ranges)
        volume = table(('Layout', 'Auto backing B', 'Auto scratch B', 'Auto total B',
                        'Copy total B', 'Auto GB/s', 'Copy GB/s'), writes)
        return summary, '\n\n'.join((
            sizes,
            details('Logical writes (bytes) and logical write rates (GB/s)', volume),
            details('Exec ranges and median GPU times (ms), Auto command counts and WA', spread)))


def hybrid_results(folder, extended=False):
    names = dict(line.split('\t', 1) for line in
                 json.loads((folder / 'environment.json').read_text())['devices'])
    groups = {}
    for row in read_csv(folder / 'summary.csv'):
        key = row['device'], row['case']
        groups.setdefault(key, {})[row['profile'], int(row['grant_bytes'])] = row
    grants = (512, 4096) if extended else (32, 128, 512, 2048, 4096)
    profiles = [('shared', 512)] + [('hybrid', cap) for cap in grants]
    columns = ['Shared only', *(f'Hybrid {n} B' for n in grants)]
    references = {}
    main_summary = folder.parent / 'main' / 'summary.csv'
    if extended and main_summary.is_file():
        for row in read_csv(main_summary):
            if row['profile'] in ('auto', 'dag') and row['status'] == 'ok':
                references[row['device'], row['case'], row['profile']] = metric(row, 'total')
        if references:
            columns[:0] = ['Auto', 'Direct DAG']
    if not extended:
        profiles.insert(0, ('dag', 4096))
        columns.insert(0, 'External 4 KiB')
    failures = {}
    if (folder / 'errors.csv').exists():
        for error in read_csv(folder / 'errors.csv'):
            mode, cap, _ = error['profiles'].split(':')
            key = error['device'], error['case']
            groups.setdefault(key, {})
            failures[key, mode, int(cap)] = error['status']
    blocks = []
    for device in sorted({dev for dev, case in groups}):
        summary, timings, traffic = [], [], []
        for (dev, case), trials in groups.items():
            if dev != device:
                continue
            totals = []
            if references:
                totals.extend(references.get((dev, case, mode), '—') for mode in ('auto', 'dag'))
            for profile, grant in profiles:
                if extended and case.startswith('Capture-') and (profile, grant) != ('hybrid', 512):
                    totals.append('—')
                    continue
                failure = failures.get(((dev, case), profile, grant))
                if failure:
                    totals.append(failure)
                    continue
                if (profile, grant) not in trials:
                    raise ValueError(f'Incomplete hybrid comparison for {dev} {case}')
                row = trials[profile, grant]
                if row['status'] != 'ok' or not row['gpu_ms_median']:
                    raise ValueError(f'Missing GPU timing for {dev} {case} {profile} {grant}')
                totals.append(metric(row, 'total'))
                label = profile if profile != 'hybrid' else f'hybrid {grant} B'
                workers = int(row['dag_workers'])
                lanes = 128 if profile == 'dag' else 1
                count = min(65535, (workers + lanes - 1) // lanes)
                save_groups = min(65535, (workers + 127) // 128) if int(row['scratch_writes']) else 0
                rate = int(row['moved_bytes']) / float(row['gpu_ms_median']) / 1e6
                timings.append((case, label, row['warm_trials'], metric(row, 'total', 'first'),
                                metric(row, 'total'), extents(row, 'total'), metric(row, 'gpu'),
                                extents(row, 'gpu'), f'{rate:.2f}'))
                wa = 1 + int(row['scratch_writes']) / int(row['moved_bytes'])
                traffic.append((case, label, row['route'], save_groups, count,
                                integer(row['shared_bytes_per_group']), integer(row['peak_scratch']),
                                integer(row['scratch_writes']), f'{wa:.9f}'))
            summary.append((case, *totals))
        title = 'additional layouts' if extended else 'hybrid comparison'
        blocks.extend((f'### {names[device]} — {title}',
                       table(('Layout', *columns), summary),
                       details('Timings (ms) and effective payload rate',
                               table(('Layout', 'Profile', 'Repeats', 'First total', 'Total',
                                      'Total min–max', 'GPU', 'GPU min–max', 'GB/s'), timings)),
                       details('Workgroups and writes',
                               table(('Layout', 'Profile', 'Route', 'Save WGs', 'Move WGs',
                                      'Shared B/WG', 'External peak B', 'External writes B', 'WA'),
                                     traffic))))
    return '\n\n'.join(blocks)


def selection_results(folder):
    names = dict(line.split('\t', 1) for line in
                 json.loads((folder / 'environment.json').read_text())['devices'])
    groups = {}
    for row in read_csv(folder / 'summary.csv'):
        if row['status'] != 'ok' or not row['total_ms_median']:
            raise ValueError(f"Incomplete recorder comparison for {row['case']}")
        groups.setdefault(row['device'], {}).setdefault(row['case'], {})[row['profile']] = row

    blocks = []
    for device, cases in groups.items():
        lines = []
        for name, profiles in cases.items():
            standard, auto = profiles['standard'], profiles['auto']
            lines.append((name, route(auto), metric(standard, 'total'), metric(auto, 'total'),
                          metric(auto, 'schedule'), integer(standard['movement_commands']),
                          integer(auto['movement_commands'])))
        blocks.append(details(names[device] + ' — recorder selection',
                              table(('Layout', 'Auto route', 'Standard ms', 'Auto ms',
                                     'Auto schedule ms', 'Standard commands', 'Auto commands'), lines)))
    return '\n\n'.join(blocks)


def cooperative_results(folder):
    names = dict(line.split('\t', 1) for line in
                 json.loads((folder / 'environment.json').read_text())['devices'])
    groups = {}
    for r in read_csv(folder / 'summary.csv'):
        if r['status'] != 'ok' or not r['total_ms_median']:
            raise ValueError(f"Incomplete cooperative measurement for {r['case']}")
        groups.setdefault(r['device'], {}).setdefault(r['case'], {})[r['profile']] = r

    def wa(row):
        return f"{(int(row['managed_bytes']) + int(row['scratch_writes'])) / int(row['moved_bytes']):.9f}"

    blocks = []
    for device, cases in groups.items():
        totals, timings, traffic_rows, parallel = [], [], [], []
        for case, profiles in cases.items():
            baseline = 'standard' if 'standard' in profiles else 'auto'
            base, bands = profiles[baseline], profiles['coop-bands']
            uniform = profiles.get('coop')
            totals.append((case, base['route'], metric(base, 'total'), metric(bands, 'total'),
                           metric(uniform, 'total') if uniform else '—', metric(base, 'gpu'),
                           metric(bands, 'gpu'), metric(uniform, 'gpu') if uniform else '—'))
            for label in sorted(profiles):
                r = profiles[label]
                timings.append((case, label, *(metric(r, x) for x in ('plan', 'schedule', 'record', 'gpu')),
                                extents(r, 'gpu'), metric(r, 'total', 'first'), metric(r, 'total'),
                                extents(r, 'total')))
                traffic_rows.append((case, label, *(integer(r[k]) for k in (
                    'managed_bytes', 'scratch_writes', 'peak_scratch', 'metadata_bytes')), wa(r),
                    integer(r['movement_commands']), integer(r['barriers'])))
                if not int(r['lane_slots']):
                    continue
                fill = int(r['active_lanes']) / int(r['lane_slots'])
                parallel.append((case, label, *(integer(r[k]) for k in (
                    'rotations', 'rotation_batches', 'cycle_groups', 'cooperative_groups', 'active_lanes')),
                    f'{100*fill:.2f}%'))
        title = 'zero-grant shifts' if folder.name == 'cooperative-shifts' else 'cooperative execution'
        headers = ('Layout', 'Route', baseline.title(), 'Bands', 'Uniform', 'GPU ' + baseline, 'GPU bands', 'GPU uniform')
        if folder.name == 'cooperative-shifts':
            headers = ('Layout', 'Route', baseline.title(), 'Bands', 'GPU ' + baseline, 'GPU bands')
            totals = [r[:4] + r[5:7] for r in totals]
        blocks.extend((f'### {names[device]} — {title}', table(headers, totals),
                       details('All profiles and timings (ms)',
                               table(('Layout', 'Profile', 'Plan', 'Schedule', 'Record', 'GPU',
                                      'GPU min–max', 'First total', 'Total', 'Total min–max'), timings)),
                       details('Writes, scratch and command counts',
                               table(('Layout', 'Profile', 'Managed B', 'Scratch writes B', 'Peak B',
                                      'Metadata B', 'WA', 'Commands', 'Barriers'), traffic_rows))))
        if parallel:
            blocks.append(details('Cooperative shader work assignment',
                                  table(('Layout', 'Profile', 'Rotations', 'Batches', 'Tail WGs',
                                         'Logical WGs', 'Active lanes', 'Fill'), parallel)))
    return '\n\n'.join(blocks)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('results', type=Path)
    parser.add_argument('--upstream', type=Path)
    args = parser.parse_args()
    selection = args.results / 'selection'
    if (selection / 'summary.csv').is_file():
        update(ROOT / 'VULKAN_BENCHMARKS.md', 'selection', selection_results(selection))
    shifts = args.results / 'cooperative-shifts'
    if (shifts / 'summary.csv').is_file():
        update(ROOT / 'VULKAN_BENCHMARKS.md', 'cooperative-shifts', cooperative_results(shifts))
    cooperative = args.results / 'cooperative'
    if (cooperative / 'summary.csv').is_file():
        update(ROOT / 'VULKAN_BENCHMARKS.md', 'cooperative', cooperative_results(cooperative))
    extended = args.results / 'extended'
    if (extended / 'summary.csv').is_file():
        update(ROOT / 'VULKAN_BENCHMARKS.md', 'extended', hybrid_results(extended, extended=True))
    hybrid = args.results / 'hybrid'
    if (hybrid / 'summary.csv').is_file():
        update(ROOT / 'VULKAN_BENCHMARKS.md', 'hybrid', hybrid_results(hybrid))
    shared = args.results / 'shared'
    if (shared / 'summary.csv').is_file():
        update(ROOT / 'VULKAN_BENCHMARKS.md', 'shared', shared_results(shared))
    paired = args.results / 'large'
    if (paired / 'trials.csv').is_file():
        names = dict(line.split('\t', 1) for line in
                     json.loads((paired / 'environment.json').read_text())['devices'])
        devices = {dev: ('RTX 5060 Ti' if 'RTX 5060 Ti' in name else name, name)
                   for dev, name in names.items()}
        trials = read_csv(paired / 'trials.csv')
        comparison = rtx_comparison(trials, devices)
        if comparison:
            # A run with --layout or without the capture archive must not
            # silently replace the full README comparison with a subset.
            samples = [r for r in trials if devices[r['device']][0] == 'RTX 5060 Ti']
            keys = {(r['case'], r['profile'], r['trial']) for r in samples}
            layouts = {r['case'] for r in samples}
            expected = {(name, method, str(t)) for name in layouts
                        for method in ('auto', 'full', 'copy') for t in range(4)}
            if (len(layouts) != 29 or keys != expected or len(samples) != len(keys)
                    or any(r['status'] != 'ok' or abs(int(r['moved_bytes']) - 4_000_000_000) > 2048
                           for r in samples)):
                raise ValueError('README requires all 29 large layouts with three timed trials')
            update(ROOT / 'README.md', 'vulkan', comparison[0])
            update(ROOT / 'VULKAN_BENCHMARKS.md', 'copy', comparison[1])
    if not (args.results / 'main' / 'summary.csv').is_file():
        return
    env = json.loads((args.results / 'main' / 'environment.json').read_text())
    datasets = {suite: read_csv(args.results / suite / 'summary.csv') for suite in SUITES}
    names = dict(line.split('\t', 1) for line in env['devices'])
    tested = {row['device'] for rows in datasets.values() for row in rows}
    devices = {dev: ('RTX 5060 Ti' if 'RTX 5060 Ti' in names[dev] else
                     'Arc A770' if 'Arc(tm) A770' in names[dev] else names[dev], names[dev])
               for dev in sorted(tested, key=int)}

    short = compact(datasets['main'], devices)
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
