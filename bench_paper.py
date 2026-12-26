"""Build or time relocation plans for the layouts in arXiv:2612.41375."""

import argparse
import csv
import io
from pathlib import Path
import random
import subprocess
from urllib.request import urlopen
from zipfile import ZipFile


ARCHIVE_URL = "https://arxiv.org/src/2612.41375v1/anc/interval_relocation_reproduction.zip"
ROOT = Path(__file__).resolve().parent
LOCALITY_SIZE = 65_536


def csv_rows(archive, path):
    return csv.DictReader(io.StringIO(archive.read(path).decode("utf-8")))


def paper_cases(archive):
    for case in csv_rows(archive, "synthetic_inputs/manifest.csv"):
        path = "synthetic_inputs/" + case["input"]
        moves = [(int(m["source"]), int(m["destination"]), int(m["length"]))
                 for m in csv_rows(archive, path)]
        yield case["scenario"], moves

    for case in csv_rows(archive, "pressure_inputs/capture_manifest.csv"):
        path = "pressure_inputs/" + case["input"]
        _, *rows = archive.read(path).decode("utf-8").splitlines()
        moves = [tuple(map(int, row.split())) for row in rows if row.strip()]
        # Section 7.6 maps each pool to its own span on a shared axis.
        highest_end = max(max(src, dst) + length for _, src, _, dst, length in moves)
        stride = 1 << highest_end.bit_length()
        yield case["scenario"], [(sp * stride + src, dp * stride + dst, length)
                                 for sp, src, dp, dst, length in moves]


def block_exchange(left, right):
    return [(0, right, left), (left, 0, right)]


def locality_cases():
    half = LOCALITY_SIZE // 2
    yield "Locality equal swap", block_exchange(half, half)
    yield "Locality coprime swap", block_exchange(half - 1, half + 1)

    for count in (16, 256, 1024):
        rng = random.Random(20261225 + count)
        starts = [0, *sorted(rng.sample(range(1, LOCALITY_SIZE), count - 1)), LOCALITY_SIZE]
        lengths = [end - start for start, end in zip(starts, starts[1:])]
        order = list(range(count))
        while True:
            rng.shuffle(order)
            dest = [0] * count
            offset = 0
            for i in order:
                dest[i] = offset
                offset += lengths[i]
            if all(src != dst for src, dst in zip(starts, dest)):
                break
        yield f"Locality random {count}", list(zip(starts, dest, lengths))

    rng = random.Random(20261225)
    dest = list(range(LOCALITY_SIZE))
    while True:
        rng.shuffle(dest)
        if all(src != dst for src, dst in enumerate(dest)):
            break
    yield "Locality random units", [(src, dst, 1) for src, dst in enumerate(dest)]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--archive", type=Path, help="use a local copy of the arXiv reproduction ZIP")
    execution = cli.add_mutually_exclusive_group()
    execution.add_argument("--execute", action="append", metavar="LAYOUT",
                           help="time execution for each named layout")
    execution.add_argument("--execute-all", action="store_true",
                           help="time execution for every paper layout")
    executor = cli.add_mutually_exclusive_group()
    executor.add_argument("--workers", type=int, help="run the parallel executor with this worker count")
    executor.add_argument("--bulk", action="store_true", help="run the single-thread bulk executor")
    executor.add_argument("--first-return", action="store_true", help="use the staged executor")
    cli.add_argument("--paper-policy", action="store_true",
                     help="use the exact Section 6 policy for partial layouts")
    cli.add_argument("--scratch-bytes", type=int, default=4096,
                     help="compare zero scratch with this capacity (default: 4096)")
    cli.add_argument("--threshold-kib", type=int, action="append", default=[],
                     help="intermediate first-return threshold in KiB, largest first")
    cli.add_argument("--runs", type=int, default=3, help="number of timed first-return executions")
    args = cli.parse_args()
    if (args.workers is not None and args.workers < 1) or args.scratch_bytes < 0:
        cli.error("worker count must be positive and scratch capacity must be nonnegative")
    if args.workers is not None or args.bulk:
        if not (args.execute or args.execute_all):
            cli.error("--workers and --bulk require --execute or --execute-all")
    if args.runs < 1 or any(threshold < 1 for threshold in args.threshold_kib):
        cli.error("run count and thresholds must be positive")
    if (args.threshold_kib or args.paper_policy) and not args.first_return:
        cli.error("--threshold-kib and --paper-policy require --first-return")

    if args.archive:
        source = args.archive
    else:
        with urlopen(ARCHIVE_URL, timeout=30) as response:
            source = io.BytesIO(response.read())
    with ZipFile(source) as archive:
        cases = dict(paper_cases(archive))
        units = {case["scenario"]: int(case["unit_bytes"])
                 for case in csv_rows(archive, "pressure_inputs/capture_manifest.csv")}
    cases.update(locality_cases())
    cases["Appendix A long shift"] = [(0, 256, 4 * (1 << 30))]

    unknown = set(args.execute or ()) - cases.keys()
    if unknown:
        cli.error(f"unknown layout: {', '.join(sorted(unknown))}")
    selected = args.execute or cases
    lines = []
    for name in selected:
        moves = cases[name]
        header = f"{len(moves)} {units.get(name, 1)}" if args.first_return else str(len(moves))
        lines.extend([name, header])
        lines.extend(f"{src} {dst} {length}" for src, dst, length in moves)
    if args.workers is not None:
        mode = ["--parallel", str(args.workers), str(args.scratch_bytes)]
    elif args.bulk:
        mode = ["--bulk", str(args.scratch_bytes)]
    elif args.first_return:
        runs = args.runs if args.execute_all or args.execute else 0
        mode = ["--paper-policy" if args.paper_policy else "--first-return",
                str(args.scratch_bytes), str(runs)]
        mode.extend(str(threshold * 1024) for threshold in args.threshold_kib)
    else:
        mode = ["--stdin" if args.execute_all or args.execute else "--plan-only"]
    subprocess.run([ROOT / "bench_relocate", *mode], input="\n".join(lines) + "\n",
                   text=True, check=True)


if __name__ == "__main__":
    main()
