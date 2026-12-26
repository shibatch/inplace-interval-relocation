# Optional measurements

Run one command from the repository root with Python 3 and GCC. The script compiles a temporary executable, streams the deterministic inputs to it and prints results to standard output. No input files or installed packages are needed.

```sh
python3 bench/run.py audit
python3 bench/run.py pairs
python3 bench/run.py pairs --shared
python3 bench/run.py policies
python3 bench/run.py comparison
python3 bench/run.py extended
python3 bench/run.py scaling
```

| Suite | What it measures |
| --- | --- |
| audit | Count writes and calls and compare the three ordered Equal traces |
| pairs | Equal and Fibonacci, 42 rounds with rotated order |
| policies | Cycle, Snapshot and Reuse on five layouts |
| comparison | Standard comparisons including the full-buffer reference |
| extended | Near-equal swap, Three blocks, Random 64 and Random 256 |
| scaling | OpenMP Reuse with 1, 2, 4 and 8 workers and 4 KiB per worker |

The comparison and scaling runs use Random 1024. Allow at least 2 GiB free memory. The comparison can take several minutes. Use `--shared` on a serial timing suite to route all transfers through the same byte loop. The default uses standard library copies.

For an affinity-controlled serial run on Linux, use e.g. `taskset -c 2 python3 bench/run.py pairs` with an available logical CPU. For scaling, choose eight available CPU places. The recorded run used `OMP_PROC_BIND=close` and `OMP_PLACES='{2},{3},{4},{5},{6},{7},{8},{0}'`.

The root README reports the original measurements. These commands collect new trials. The captured-layout counts and threshold sweeps are from the separate paper evaluation kit.
