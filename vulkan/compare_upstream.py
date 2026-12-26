"""Replay selected public fixtures through an existing Vulformer measure binary."""

import argparse
import json
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('fixtures', type=Path)
    parser.add_argument('binary', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--device', action='append', required=True, metavar='LABEL=ICD')
    parser.add_argument('--rounds', type=int, default=3)
    parser.add_argument('--layout', action='append', required=True)
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error('at least one repeated round is required')
    fixtures = {row['case']: row['moves'] for row in
                map(json.loads, args.fixtures.read_text().splitlines())}
    binary = args.binary.resolve()

    with args.output.open('w') as output:
        for device in args.device:
            label, icd = device.split('=', 1)
            env = dict(os.environ, VK_DRIVER_FILES=icd, LD_LIBRARY_PATH=str(binary.parent))
            for name in args.layout:
                print(f'{label} Vulformer {name}', flush=True)
                fixture = dict(mode='compressed', schedule='auto', scratch=1048576,
                               limit=2000, moves=fixtures[name])
                data = (json.dumps(fixture) + '\n') * (1 + args.rounds)
                run = subprocess.run([binary, '0'], input=data, env=env,
                                     capture_output=True, text=True, timeout=600)
                if run.returncode:
                    raise RuntimeError(run.stderr)
                rows = [json.loads(line) for line in run.stdout.splitlines()]
                if len(rows) != args.rounds + 1 or not all(r['verified'] for r in rows):
                    raise RuntimeError(f'Incomplete replay on {label} for {name}')
                for trial, row in enumerate(rows):
                    row.pop('moves')
                    output.write(json.dumps(dict(device=label, case=name, trial=trial, **row)) + '\n')
                output.flush()


if __name__ == '__main__':
    main()
