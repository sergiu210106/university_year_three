#!/usr/bin/env python3

import csv
from pathlib import Path
import random
import statistics
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
SEQ = ("seq", "", "", "")
SETUPS = [SEQ] + [
    ("par", readers, workers, maximum)
    for readers in (2, 4, 6) for workers in (2, 4, 12) for maximum in (20, 50)
]
RUNS = 10
STRESS_RUNS = 100
SEED = 5100


def run(setup, directory):
    """Runs one program. Returns its time and both output files."""
    program, *arguments = setup
    command = [str(BUILD / program)] + [str(a) for a in arguments if a != ""]
    for name in ("Results.txt", "Cheaters.txt"):
        (directory / name).unlink(missing_ok=True)
    result = subprocess.run(
        command, cwd=directory, capture_output=True, text=True, timeout=30, check=True
    )
    outputs = [(directory / name).read_text() for name in ("Results.txt", "Cheaters.txt")]
    return float(result.stdout), outputs


def write_projects(directory, projects):
    directory.mkdir()
    for number, records in enumerate(projects, 1):
        text = "".join(f"({student}, {grade})\n" for student, grade in records)
        (directory / f"project{number}.txt").write_text(text)


def check_small_example(directory):
    # Student 1: -1 first.  2: -1 in the middle.  3: -1 last.  4: -1 twice.
    # 5: only -1.  6, 7 and 8: normal grades (8 has the top total, 100).
    projects = [
        [(8, 10), (1, -1), (2, 5), (3, 4), (4, -1), (6, 3)],
        [(1, 9), (2, -1), (3, 6), (4, -1), (5, -1), (6, 6), (8, 10)],
        [(7, 0), (1, 8), (2, 7), (3, -1), (4, 10), (8, 10)],
    ] + [[(8, 10)]] * 7
    write_projects(directory, projects)
    expected = ["(6, 0.9)\n(7, 0.0)\n(8, 10.0)\n", "1\n2\n3\n4\n5\n"]
    for setup in SETUPS:
        for _ in range(RUNS):
            _, outputs = run(setup, directory)
            if outputs != expected:
                raise RuntimeError(f"{setup}: wrong output {outputs}")
    print("Small example: all correct.")


def check_same_ids(directory):
    # All ten files list the same five students in the same order, so workers
    # often handle the same ID at once. Students 2 and 4 get one -1 each.
    projects = [[(student, 5) for student in range(1, 6)] for _ in range(10)]
    projects[0][1] = (2, -1)
    projects[5][3] = (4, -1)
    write_projects(directory, projects)
    expected = ["(1, 5.0)\n(3, 5.0)\n(5, 5.0)\n", "2\n4\n"]
    for maximum in (1, 20):
        for _ in range(STRESS_RUNS):
            _, outputs = run(("par", 6, 12, maximum), directory)
            if outputs != expected:
                raise RuntimeError(f"same IDs, MAX {maximum}: wrong output {outputs}")
    print("Same IDs and MAX = 1: all correct.")


def generate(directory):
    randomizer = random.Random(SEED)
    projects = []
    for _ in range(10):
        students = randomizer.sample(range(1, 301), randomizer.randint(250, 300))
        projects.append([
            (s, -1 if randomizer.random() < 0.01 else randomizer.randint(0, 10))
            for s in students
        ])
    assert any(grade == -1 for records in projects for _, grade in records)
    write_projects(directory, projects)


def benchmark(directory):
    generate(directory)
    _, reference = run(SEQ, directory)
    times = {setup: [] for setup in SETUPS}
    rows = []
    for trial in range(1, RUNS + 1):
        for setup in SETUPS:
            milliseconds, outputs = run(setup, directory)
            if outputs != reference:
                raise RuntimeError(f"{setup}, trial {trial}: output differs")
            times[setup].append(milliseconds)
            rows.append((*setup, trial, milliseconds))

    with (ROOT / "times.csv").open("w", newline="") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(("program", "p_r", "p_w", "MAX", "trial", "elapsed_ms"))
        writer.writerows(rows)

    print(f"Benchmark: {len(rows)} runs match the sequential output.")
    baseline = statistics.median(times[SEQ])
    print("| Program | p_r | p_w | MAX | Median ms | Speedup |")
    print("| --- | ---: | ---: | ---: | ---: | ---: |")
    for setup, values in times.items():
        median = statistics.median(values)
        columns = " | ".join(str(value) or "-" for value in setup)
        print(f"| {columns} | {median:.3f} | {baseline / median:.3f} |")


def main():
    subprocess.run(["bash", str(ROOT / "scripts/build.sh")], check=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as temporary:
        check_small_example(Path(temporary) / "small")
        check_same_ids(Path(temporary) / "same_ids")
        benchmark(Path(temporary) / "random")


if __name__ == "__main__":
    main()
