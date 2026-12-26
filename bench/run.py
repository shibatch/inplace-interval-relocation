"""Build one optional benchmark in a temporary directory and print trials to stdout."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from synthetic_generator import generate_cases

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('suite', choices=['audit','pairs','policies','comparison','extended','scaling'])
parser.add_argument('--shared', action='store_true', help='use one byte loop for all methods')
args = parser.parse_args()
if args.shared and args.suite in ('audit', 'scaling'):
    parser.error('--shared applies only to serial timing suites')
root = Path(__file__).resolve().parents[1]
sources = 'benchmark.cpp planner.cpp mapping.cpp plan.cpp compiler.cpp blocking.cpp execute.cpp'.split()
flags = ['-std=c++17', '-O3', '-fno-builtin-memmove']
if args.suite == 'audit':
    flags = ['-std=c++17', '-O2', '-DSHARED_COPY', '-DAUDIT']
elif args.suite == 'scaling':
    flags.append('-fopenmp')
elif args.shared:
    flags += ['-DSHARED_COPY', '-fno-tree-loop-distribute-patterns']
    sources.insert(1, 'shared_copy.cpp')

with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp)/'benchmark'
    subprocess.run([os.getenv('CXX','g++'), *flags, *sources, '-o', binary], cwd=root, check=True)
    option = [] if args.suite in ('audit','comparison') else ['--'+args.suite]
    # Stream deterministic layouts without installing fixtures or leaving output files.
    data = ''.join(f"{name.lower().replace(' ', '-')} {len(moves)}\n" +
                   ''.join(f'{s} {d} {n}\n' for s,d,n in moves)
                   for name,moves in generate_cases())
    subprocess.run([binary,*option],input=data,text=True,check=True)
