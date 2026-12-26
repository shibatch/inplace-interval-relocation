"""Format the general relocation comparison, including the cost of construction."""
from collections import defaultdict
from statistics import median
import subprocess
import sys


def compare(binary, data, metadata=False):
    """Print a Markdown table. Forward raw measurements to stderr for optional capture."""
    result = subprocess.run([binary], input=data, stdout=subprocess.PIPE,
                            text=True, check=True)
    sys.stderr.write(result.stdout)
    totals = defaultdict(lambda: defaultdict(list))
    if metadata:
        print('| Layout | Direct peak B | Direct retained B | Fast peak B | Fast retained B |')
        print('|---|---:|---:|---:|---:|')
    else:
        print('| Layout | Direct ms | Fast ms | Direct / Fast |')
        print('|---|---:|---:|---:|')
    for line in result.stdout.splitlines():
        fields = line.split()
        name = fields[0].replace('_', ' ')
        if metadata:
            print('|', name, '|', ' | '.join(f'{int(n):,}' for n in fields[1:]), '|', flush=True)
        elif int(fields[1]) > 0:
            pair = totals[name]
            pair[fields[2]].append(float(fields[-1]))
            if len(pair['Fast']) == len(pair['Direct']) == 3:
                d, p = median(pair['Direct']), median(pair['Fast'])
                print(f'| {name} | {d:,.3f} | {p:,.3f} | {d/p:.2f}× |', flush=True)
    if not metadata and (len(totals) != 10 or any(
            len(row[m]) != 3 for row in totals.values() for m in ('Direct', 'Fast'))):
        raise SystemExit('Missing timing results')
