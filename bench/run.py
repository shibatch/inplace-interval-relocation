"""Build one optional benchmark in a temporary directory and print its results."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from synthetic_generator import generate_cases

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('suite', choices=['direct', 'metadata', 'audit', 'pairs',
                                     'policies', 'comparison', 'extended'])
parser.add_argument('--shared', action='store_true', help='use one byte loop for all methods')
args = parser.parse_args()
general = args.suite in ('direct', 'metadata')
if args.shared and (general or args.suite == 'audit'):
    parser.error('--shared applies to pairs, policies, comparison and extended')
root = Path(__file__).resolve().parents[1]
sources = 'planner.cpp mapping.cpp plan.cpp compiler.cpp blocking.cpp execute.cpp'.split()
flags = ['-std=c++17', '-O3']
if general:
    sources.insert(0, 'bench/direct.cpp')
    flags.append('-I.')
    if args.suite == 'metadata':
        flags.append('-DMEASURE_METADATA')
else:
    sources.insert(0, 'benchmark.cpp')
    flags.append('-fno-builtin-memmove')
    if args.suite == 'audit':
        flags = ['-std=c++17', '-O2', '-DSHARED_COPY', '-DAUDIT']
    elif args.shared:
        flags += ['-DSHARED_COPY', '-fno-tree-loop-distribute-patterns']
        sources.insert(1, 'shared_copy.cpp')

with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp)/'benchmark'
    subprocess.run([os.getenv('CXX','g++'), *flags, *sources, '-o', binary], cwd=root, check=True)
    cases = generate_cases()
    if general:
        cases = sorted(cases, key=lambda case: len(case[1]))
    def label(name):
        return name.replace(' ', '_') if general else name.lower().replace(' ', '-')
    data = ''.join(f"{label(name)} {len(moves)}\n" +
                   ''.join(f'{s} {d} {n}\n' for s,d,n in moves)
                   for name,moves in cases)
    if general:
        from direct import compare
        compare(binary, data, metadata=args.suite == 'metadata')
    else:
        option = [] if args.suite in ('audit','comparison') else ['--'+args.suite]
        subprocess.run([binary,*option],input=data,text=True,check=True)
