"""Differential fuzzing: generated programs and single-token mutations of them, run through
tools/compare.sh (oracle vs the C implementations).

    python3 tools/fuzz.py [--n 2000] [--jobs 8] [--impls genai,yacc] [--productions-only]

Each seed gives one valid program (5-60 statements) and one mutated copy. Programs on which
an implementation differs from the oracle are copied to results/fuzz_diffs/ and listed.
"""
import argparse
import os
import random
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(LAB, "tools"))
from gen import Generator, mutate  # noqa: E402


class Sink(list):
    def write(self, text):
        self.append(text)


def make_programs(seed, directory):
    rng = random.Random(seed)
    sink = Sink()
    Generator(rng, max_depth=3).program(rng.randint(5, 60), sink)
    valid = "".join(sink)
    paths = []
    for kind, text in (("valid", valid), ("mutated", mutate(valid, rng))):
        path = os.path.join(directory, f"{seed:06d}_{kind}.txt")
        with open(path, "w") as f:
            f.write(text)
        paths.append(path)
    return paths


def main():
    args = argparse.ArgumentParser()
    args.add_argument("--n", type=int, default=2000)
    args.add_argument("--jobs", type=int, default=os.cpu_count())
    args.add_argument("--impls", default="")
    args.add_argument("--productions-only", action="store_true")
    options = args.parse_args()

    command = [os.path.join(LAB, "tools", "compare.sh")]
    if options.productions_only:
        command.append("-p")
    if options.impls:
        command += ["-i", options.impls]

    work = tempfile.mkdtemp()
    out = os.path.join(LAB, "results", "fuzz_diffs")
    os.makedirs(out, exist_ok=True)
    batches = [make_programs(seed, work) for seed in range(options.n)]

    def run(paths):
        result = subprocess.run(command + paths, capture_output=True, text=True)
        return result.stdout.splitlines()

    lines = []
    with ThreadPoolExecutor(options.jobs) as pool:
        for batch in pool.map(run, batches):
            lines += batch

    diffs = [line for line in lines if line.startswith("DIFF")]
    for line in diffs:
        shutil.copy(line.split()[1], out)
    shutil.rmtree(work)

    accepted = sum(1 for line in lines if "_valid" in line)
    print(f"{len(lines)} programs ({accepted} generated, {len(lines) - accepted} mutated), "
          f"{len(diffs)} with differences")
    for line in diffs:
        print(line.replace(work + "/", ""))
    return 1 if diffs else 0


if __name__ == "__main__":
    sys.exit(main())
