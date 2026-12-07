"""Benchmark: 10 runs of seq and of every CUDA configuration, for each Lab 2 size.
Every output must be identical to the sequential one. Writes times.csv and averages.csv."""
import filecmp
import subprocess

import pandas as pd

SIZES = [10, 1000, 10000]     # N = M, kernel 3 x 3
BLOCKS = [20, 40, 80, 160]    # the T4 has 40 multiprocessors
THREADS = [128, 256, 512, 1024]
RUNS = 10


def run(*command):
    """Runs a program and returns the times it prints."""
    result = subprocess.run([str(part) for part in command], check=True, capture_output=True, text=True)
    return [float(value) for value in result.stdout.split()]


times = []
for n in SIZES:
    rows = cols = n
    run("./generate_input", rows, cols, "date.txt", rows * 31 + cols * 17 + 3)  # Lab 2's seed; same input every run
    run("./seq", "date.txt", "reference.txt")                        # the correct answer
    # conv uses max(1, min(blocks, n // 32, 160)) bands, so some configurations are the same: run them once.
    configs = sorted({(max(1, min(b, n // 32, 160)), t) for b in BLOCKS for t in THREADS})
    for r in range(1, RUNS + 1):
        programs = [("seq", 1, 1, ["./seq", "date.txt", "output.txt"])]
        programs += [("cuda", b, t, ["./conv", "date.txt", "output.txt", b, t]) for b, t in configs]
        for name, blocks, threads, command in programs:
            measured = run(*command)
            if not filecmp.cmp("output.txt", "reference.txt", shallow=False):
                raise SystemExit(f"WRONG OUTPUT: {name} {n}x{n}, {blocks} blocks, {threads} threads")
            times.append({"program": name, "size": n, "blocks": blocks, "threads": threads, "run": r,
                          "time_ms": measured[0],
                          "with_transfers_ms": measured[1] if name == "cuda" else None})
        print(f"{n}x{n}: run {r}/{RUNS} done, {len(programs)} programs, all outputs correct")

times = pd.DataFrame(times)
times.to_csv("times.csv", index=False)
averages = times.groupby(["program", "size", "blocks", "threads"], as_index=False)[
    ["time_ms", "with_transfers_ms"]].mean()
seq_time = averages[averages.program == "seq"].set_index("size").time_ms
averages["speedup"] = averages["size"].map(seq_time) / averages.time_ms
averages["speedup_with_transfers"] = averages["size"].map(seq_time) / averages.with_transfers_ms
averages.round(4).to_csv("averages.csv", index=False)
print(f"PASS: {len(times)} runs, every output identical to the sequential one -> times.csv, averages.csv")
