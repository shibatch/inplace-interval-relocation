"""Format the general relocation comparison, including the cost of construction."""
from collections import defaultdict
import math
from statistics import median
import subprocess
import sys


def summary(values, unit=''):
    """Show the median followed by the observed range, including all ten rounds."""
    def fmt(value):
        if unit and 0.995 < value < 1.005:
            return f'{value:.3f}{unit}'
        return f'{value:.2f}{unit}' if unit else f'{value:,.3f}'
    return f'{fmt(median(values))} ({fmt(min(values))}–{fmt(max(values))})'


def timing_table(lines):
    """Pair measurements by layout and round before computing speedups."""
    rows = defaultdict(dict)
    for line in lines:
        name, number, method, _, _, total = line.split()
        key = (int(number), method)
        if not math.isfinite(float(total)) or float(total) <= 0:
            raise ValueError(f"Invalid duration for {name} {key}")
        if key in rows[name]:
            raise ValueError(f'Duplicate measurement for {name} {key}')
        rows[name][key] = float(total)

    if len(rows) != 10:
        raise ValueError('Expected ten layouts')
    print('| Layout | Direct (ms) | Fast (ms) | Speedup | Fast wins |')
    print('|---|---:|---:|---:|---:|')
    expected = {(i, method) for i in range(11) for method in ('Direct', 'Fast')}
    for name, times in rows.items():
        if times.keys() != expected:
            raise ValueError(f'Expected a warm-up and ten paired rounds for {name}')
        direct = [times[i, 'Direct'] for i in range(1, 11)]
        fast = [times[i, 'Fast'] for i in range(1, 11)]
        ratios = [d / f for d, f in zip(direct, fast)]
        wins = sum(r > 1 for r in ratios)
        print('|', name.replace('_', ' '), '|', summary(direct), '|', summary(fast),
              '|', summary(ratios, '×'), '|', f'{wins}/10', '|')


def compare(binary, data, metadata=False):
    """Print a Markdown table. Forward raw measurements to stderr for optional capture."""
    result = subprocess.run([binary], input=data, stdout=subprocess.PIPE,
                            text=True, check=True)
    sys.stderr.write(result.stdout)
    if not metadata:
        timing_table(result.stdout.splitlines())
        return
    print('| Layout | Direct peak B | Direct retained B | Fast peak B | Fast retained B |')
    print('|---|---:|---:|---:|---:|')
    for line in result.stdout.splitlines():
        label, *sizes = line.split()
        print('|', label.replace('_', ' '), '|', ' | '.join(f'{int(n):,}' for n in sizes), '|')
