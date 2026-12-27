"""Generate aligned inputs and collect verified native Vulkan measurements."""

import argparse
import csv
import hashlib
import io
import json
import math
import os
import platform
from pathlib import Path
import random
import statistics
import subprocess
import sys
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent
MIB = 1024 * 1024

# Share the CPU sample's fixed synthetic layouts. The library, tests and
# benchmark executable have no CPU-sample dependency.
sys.path.insert(0, str(ROOT.parent / 'bench'))


def convert(moves, factor):
    return [(0, src * factor, 0, dst * factor, length * factor) for src, dst, length in moves]


def permutation(count, alignment, upper, seed):
    rng = random.Random(seed)
    widths = [rng.randint(1, upper // alignment) * alignment for i in range(count)]
    order = list(range(count))
    while any(i == j for i, j in enumerate(order)):
        rng.shuffle(order)
    dest = [0] * count
    at = 0
    for index in order:
        dest[index] = at
        at += widths[index]
    src = 0
    moves = []
    for i, width in enumerate(widths):
        moves.append((0, src, 0, dest[i], width))
        src += width
    return moves


def capture_inputs(path):
    if path is None:
        return
    with ZipFile(path) as archive:
        data = archive.read('pressure_inputs/capture_manifest.csv').decode()
        for row in csv.DictReader(io.StringIO(data)):
            records = archive.read('pressure_inputs/' + row['input']).splitlines()[1:]
            moves = [tuple(map(int, line.split())) for line in records if line.strip()]
            ids = sorted({m[i] for m in moves for i in (0, 2)})
            compact = {value: i for i, value in enumerate(ids)}
            yield row['scenario'], [(compact[a], s, compact[b], d, n) for a, s, b, d, n in moves]


def inputs(archive):
    from synthetic_generator import generate_cases

    cases = {name: convert(moves, 4) for name, moves in generate_cases()}
    left, right = 2**21, 2**21 - 1
    cases['Coprime rotation'] = convert([(0, right, left), (left, 0, right)], 4)
    cases['Disjoint copy'] = [(0, 0, 1, 0, 16 * MIB)]
    cases['Single cycle'] = [(0, 0, 0, 4, 16 * MIB - 4), (0, 16 * MIB - 4, 0, 0, 4)]
    for d in (256, 4096, MIB):
        cases[f'Right shift {d} B'] = [(0, 0, 0, d, 64 * MIB)]
        cases[f'Left shift {d} B'] = [(0, d, 0, 0, 64 * MIB)]
    for seed in (20261226, 20261227, 512):
        cases[f'Random 64 seed {seed}'] = permutation(64, 4, 176 * 1024, seed)
        cases[f'Aligned 256 seed {seed}'] = permutation(256, 4096, 176 * 1024, seed)
    cases['Aligned 1024'] = permutation(1024, 4096, 176 * 1024, 20261226)
    cases.update(capture_inputs(archive))
    return cases


def large_layout(name, moves):
    """Scale moved bytes, retaining block order, backing IDs and relative gaps."""
    target = 4_000_000_000
    if name == 'Disjoint copy' or ' shift ' in name:
        return [(*moves[0][:4], target)]
    if name in ('Equal swap', 'Skew swap', 'Near-equal swap', 'Single cycle'):
        # An even number of words cannot be split into halves one word apart.
        left, right = {
            'Equal swap': (target // 2, target // 2),
            'Skew swap': (target - 4, 4),
            'Single cycle': (target - 4, 4),
            'Near-equal swap': (target // 2 + 4, target // 2),
        }[name]
        return [(0, 0, 0, right, left), (0, left, 0, 0, right)]

    capture = name.startswith('Capture-')
    unit = 4096 if name.startswith('Aligned') else 16 if capture else 4
    if capture and any(m[-1] % unit for m in moves):
        raise ValueError(f'Expected whole 16-byte capture lengths in {name}')
    total = sum(m[-1] for m in moves)
    units = (target + unit // 2) // unit

    def scaled(n):
        return (n * units + total // 2) // total

    # Round cumulative lengths so both permutations have the same total.
    widths, end = [], 0
    for *_, size in moves:
        widths.append(scaled(end + size) - scaled(end))
        end += size
    if name in ('Coprime rotation', 'Fibonacci swap'):
        # Keep the rotation a single cycle after rounding.
        while math.gcd(*widths) != 1:
            widths[0] += 1
            widths[1] -= 1

    def offsets(side):
        result = [0] * len(moves)
        ends = {}
        for i in sorted(range(len(moves)), key=lambda i: moves[i][side:side + 2]):
            backing, start = moves[i][side:side + 2]
            old, new = ends.get(backing, (0, 0))
            if start < old:
                raise ValueError(f'Overlapping input intervals in {name}')
            gap = start - old
            if capture:
                # Preserve each original start modulo 16. Otherwise packing
                # the backings can misalign the entire next snapshot region.
                residue = gap % unit
                blocks = max(0, (gap * units - residue * total // unit + total // 2) // total)
                gap_bytes = blocks * unit + residue
            else:
                gap_bytes = scaled(gap) * unit
            result[i] = new + gap_bytes
            ends[backing] = start + moves[i][-1], result[i] + widths[i] * unit
        return result

    source, destination = offsets(0), offsets(2)
    result = [(a, source[i], b, destination[i], widths[i] * unit)
              for i, (a, _, b, _, _) in enumerate(moves)]
    if any(n <= 0 or (a, s) == (b, d) for a, s, b, d, n in result):
        raise ValueError(f'Scaling collapsed a move in {name}')
    return result


def profile(mode, scratch=MIB, wa=2000):
    return f'{mode}:{scratch}:{wa}'


def experiment(cases, suite):
    swaps = ('Equal swap', 'Skew swap', 'Near-equal swap', 'Fibonacci swap',
             'Coprime rotation', 'Single cycle')
    if suite == 'copy-tail':
        for extra in range(0, 17, 4):
            yield f'64 MiB + {extra} B', [(0, 0, 0, 4, 64 * MIB + extra - 4)], [
                profile(mode) for mode in ('copy-keep', 'copy', 'copy-commands')]
    elif suite == 'selection':
        for name, moves in cases.items():
            yield name, moves, [profile('auto'), profile('standard')]
    elif suite == 'large':
        for name, moves in cases.items():
            yield name, large_layout(name, moves), [profile('auto'), profile('full'), profile('copy')]
    elif suite == 'auto-full':
        for name, moves in cases.items():
            yield name, moves, [profile('auto'), profile('full'), profile('copy')]
    elif suite == 'main':
        for name, moves in cases.items():
            profiles = [profile(mode) for mode in ('auto', 'dag', 'full')]
            if name in swaps:
                profiles.append(profile('rotate'))
            if name in ('Equal swap', 'Coprime rotation', 'Fibonacci swap', 'Three blocks', 'Random 16'):
                profiles.extend(profile(mode) for mode in ('snapshot', 'reuse'))
            if name in ('Gaps 64', 'Disjoint copy', 'Right shift 4096 B'):
                profiles.append(profile('waves'))
            yield name, moves, profiles
    elif suite == 'cooperative-shifts':
        for name in ('Right shift 256 B', 'Left shift 256 B'):
            yield name, cases[name], [profile(mode, 0, 1000) for mode in ('standard', 'coop-bands')]
    elif suite == 'cooperative':
        for name, moves in cases.items():
            modes = ['standard', 'coop-bands']
            if not name.startswith(('Capture-', 'Left shift', 'Right shift', 'Disjoint copy', 'Equal swap')):
                modes.append('coop')
            if name in ('Random 1024', 'Fibonacci swap', 'Random 16', 'Aligned 1024'):
                modes.extend(('coop32x0', 'coop64x0', 'coop64x1', 'coop128x1'))
            if name in ('Near-equal swap', 'Coprime rotation'):
                modes.extend(('dag', 'coop-dag'))
            yield name, moves, [profile(mode) for mode in modes]
    elif suite == 'extended':
        covered = {name for name, _, _ in experiment(cases, 'hybrid')}
        for name, moves in cases.items():
            if name in covered:
                continue
            # All three capture grants yield identical, unsplit workgroup paths.
            if name.startswith('Capture-'):
                yield name, moves, [profile('hybrid', 512)]
            else:
                yield name, moves, [profile('hybrid', 4096), profile('hybrid', 512),
                                    profile('shared', 512, 1000)]
    elif suite in ('controls', 'shared', 'hybrid'):
        words = 2**15
        cases = {**cases, 'Near-equal swap, small':
                 convert([(0, words + 1, words), (words, 0, words + 1)], 4)}
        for name in ('Equal swap', 'Near-equal swap', 'Near-equal swap, small',
                     'Coprime rotation', 'Three blocks', 'Gaps 64', 'Right shift 4096 B', 'Left shift 4096 B', 'Aligned 256 seed 512'):
            if suite in ('shared', 'hybrid'):
                if name in ('Near-equal swap', 'Near-equal swap, small', 'Coprime rotation',
                            'Three blocks', 'Right shift 4096 B', 'Left shift 4096 B'):
                    profiles = [profile('dag', 4096), profile('shared', 512, 1000)]
                    if suite == 'hybrid':
                        profiles.extend(profile('hybrid', grant) for grant in (32, 128, 512, 2048, 4096))
                    else:
                        profiles.extend(profile('shared', cap, 1000) for cap in (4096, 16384, 0))
                    yield name, cases[name], profiles
                continue
            profiles = [profile('auto', cap, wa) for cap, wa in
                        ((0, 1000), (4096, 1000), (4096, 2000), (65536, 1250), (MIB, 2000))]
            yield name, cases[name], profiles
    else:
        layout_controls = {
            'Coprime rotation': ('no-block', 'no-boundary'),
            'Three blocks': ('no-block', 'no-chain', 'no-boundary', 'logical-limit', 'fixed'),
            'Gaps 64': ('no-chain', 'no-boundary', 'logical-limit'),
            'Right shift 4096 B': ('no-boundary',),
            'Left shift 4096 B': ('no-boundary',),
            'Aligned 256 seed 20261226': ('fixed', 'no-chain', 'no-block'),
            'Random 1024': ('fixed', 'no-chain', 'logical-limit'),
        }
        for name, variants in layout_controls.items():
            if name in cases:
                yield name, cases[name], [profile(mode) for mode in ('standard', *variants)]


def verify_trials(rows, profiles, rounds):
    expected = {tuple(p.split(':')) for p in profiles}

    def condition(profile, grant, wa):
        return (profile,) if profile in ('full', 'copy-keep', 'copy', 'copy-commands') else (profile, grant, wa)

    grouped = {condition(*p): [] for p in expected}
    for row in rows:
        grouped[condition(row['profile'], row['grant_bytes'], row['wa_milli'])].append(row)
    for key, trials in grouped.items():
        observed = [int(row['trial']) for row in trials]
        if not trials or observed != list(range(len(trials))):
            raise ValueError(f'Missing or duplicate trials for {key}')
        if trials[-1]['status'] == 'skipped':
            trials = trials[:-1]
        elif len(trials) != rounds + 1:
            raise ValueError(f'Incomplete trial set for {key}')
        if any(row['status'] != 'ok' for row in trials):
            raise ValueError(f'Invalid trial status for {key}')


def summarize(rows):
    groups = {}
    for row in rows:
        key = tuple(row[name] for name in ('device', 'case', 'profile', 'condition'))
        groups.setdefault(key, []).append(row)
    summary = []
    fields = ('plan_ms', 'schedule_ms', 'record_ms', 'gpu_ms', 'total_ms')
    for records in groups.values():
        cold = next((row for row in records if row['trial'] == '0'), None)
        warm = [row for row in records if row['trial'] != '0' and row['status'] == 'ok']
        representative = next((row for row in records if row['status'] != 'ok'), cold or records[0])
        output = {key: value for key, value in representative.items()
                  if key not in ('trial', *fields)}
        output['warm_trials'] = len(warm)
        for metric in fields:
            value = cold[metric] if cold else ''
            data = [float(row[metric]) for row in warm if row[metric]]
            output[f'{metric}_first'] = value
            output[f'{metric}_median'] = f'{statistics.median(data):.6f}' if data else ''
            output[f'{metric}_min'] = f'{min(data):.6f}' if data else ''
            output[f'{metric}_max'] = f'{max(data):.6f}' if data else ''
        for row in warm:
            if cold:
                assert all(row[key] == cold[key] for key in (
                    'route', 'moved_bytes', 'managed_bytes', 'scratch_writes', 'peak_scratch',
                    'logical_transfers', 'movement_commands', 'dispatches', 'barriers'))
        summary.append(output)
    return summary


def save(path, rows):
    with path.open('w', newline='') as stream:
        if rows:
            writer = csv.DictWriter(stream, list(rows[0]), lineterminator='\n')
            writer.writeheader()
            writer.writerows(rows)


def measure(binary, device, rounds, name, profiles, data, timeout):
    cmd = [binary, str(device), str(rounds), name, *profiles]
    try:
        result = subprocess.run(cmd, input=data, text=True, capture_output=True, timeout=timeout)
        code, stdout, stderr = result.returncode, result.stdout, result.stderr
    except subprocess.TimeoutExpired as err:
        code, stdout, stderr = 124, (err.stdout or b'').decode(), (err.stderr or b'').decode()
    measured = list(csv.DictReader(io.StringIO(stdout)))
    if any(None in r or None in r.values() or r['case'] != name for r in measured):
        raise ValueError(f'Unexpected benchmark output for {name}')
    if not code:
        verify_trials(measured, profiles, rounds)
    return code, measured, stderr


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--binary', required=True, type=Path)
    p.add_argument('--device', required=True, type=int, action='append')
    p.add_argument('--archive', type=Path, help='public arXiv reproduction ZIP for the exact captures')
    p.add_argument('--suite', choices=('main', 'selection', 'auto-full', 'large', 'copy-tail', 'controls', 'ablation', 'shared', 'hybrid', 'extended', 'cooperative', 'cooperative-shifts'), default='main')
    p.add_argument('--layout', action='append')
    p.add_argument('--isolate-profiles', action='store_true',
                   help='use a fresh device and process for each profile; record device-loss failures')
    p.add_argument('--rounds', type=int, default=3)
    p.add_argument('--timeout', type=int, default=600, help='maximum seconds per device/layout')
    p.add_argument('--output', required=True, type=Path)
    args = p.parse_args()
    if args.rounds < 1 or args.timeout <= 0:
        p.error('use at least one repeated round and a positive timeout')
    binary = args.binary.resolve()
    layouts = list(experiment(inputs(args.archive), args.suite))
    if args.layout:
        layouts = [row for row in layouts if row[0] in args.layout]
        if {row[0] for row in layouts} != set(args.layout):
            p.error('a requested layout is missing from this suite')
    args.output.mkdir(parents=True, exist_ok=True)
    environment = {
        'arguments': sys.argv[1:],
        'platform': platform.platform(),
        'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
        'compiler': subprocess.check_output([os.getenv('CXX', 'c++'), '--version'], text=True).splitlines()[0],
        'shader_compiler': subprocess.check_output(['glslc', '--version'], text=True).splitlines()[0],
        'archive_sha256': hashlib.sha256(args.archive.read_bytes()).hexdigest() if args.archive else None,
        'devices': subprocess.check_output([binary, '--list'], text=True).splitlines(),
    }
    (args.output / 'environment.json').write_text(json.dumps(environment, indent=2) + '\n')
    rows, errors = [], []
    with (args.output / 'fixtures.jsonl').open('w') as out:
        for name, moves, profiles in layouts:
            out.write(json.dumps({'case': name, 'moves': moves, 'profiles': profiles}) + '\n')
    for device in args.device:
        for name, moves, profiles in layouts:
            print(f'{device} {args.suite} {name}', flush=True)
            order = profiles.copy()
            random.Random('512:' + name).shuffle(order)
            data = str(len(moves)) + '\n' + ''.join(' '.join(map(str, m)) + '\n' for m in moves)
            batches = [[profile] for profile in order] if args.isolate_profiles else [order]
            for batch in batches:
                code, measured, stderr = measure(binary, device, args.rounds, name, batch, data, args.timeout)
                with (args.output / f'device-{device}.log').open('a') as log:
                    log.write(f'{name} {", ".join(batch)}\n{stderr}')
                rows.extend(dict(device=device, condition=f"{r['grant_bytes']} B / {r['wa_milli']}", **r)
                            for r in measured)
                if code:
                    if code == 124:
                        status = 'timeout'
                    elif 'Vulkan timestamp query failed' in stderr:
                        status = 'timestamp failed'
                    elif 'ErrorDeviceLost' in stderr:
                        status = 'device lost'
                    else:
                        status = 'failed'
                    errors.append(dict(device=device, case=name, profiles=', '.join(batch),
                                       status=status, detail=stderr.strip()))
                if errors:
                    save(args.output / 'errors.csv', errors)
                else:
                    (args.output / 'errors.csv').unlink(missing_ok=True)
                save(args.output / 'trials.csv', rows)
                save(args.output / 'summary.csv', summarize(rows))
                if code and not (code == 124 or (args.isolate_profiles and
                                                status in ('device lost', 'timestamp failed'))):
                    raise SystemExit(f'{name} failed on device {device}: {stderr}')


if __name__ == '__main__':
    main()
