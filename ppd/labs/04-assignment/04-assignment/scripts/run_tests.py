#!/usr/bin/env python3

import csv
from pathlib import Path
import random
import statistics
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
CONFIGURATIONS = [("seq", 1, 1)] + [
    ("par", threads, readers) for threads in (4, 8, 16) for readers in (2, 3)
]
RUNS = 10
SEED = 4100


def run(configuration, directory, output=None, expect_error=None):
    method, threads, readers = configuration
    command = [str(BUILD / method)]
    if method == "par":
        command.extend((str(threads), str(readers)))
    if output is not None:
        command.extend((str(directory), str(output)))

    result = subprocess.run(
        command, cwd=directory, capture_output=True, text=True, timeout=30
    )
    if expect_error is not None:
        if result.returncode != 1 or result.stdout or expect_error not in result.stderr:
            raise RuntimeError(f"{command}: expected {expect_error!r}, got {result}")
        return
    result.check_returncode()
    return float(result.stdout)


def write_projects(directory, projects):
    directory.mkdir()
    for number, contents in enumerate(projects, 1):
        (directory / f"project{number}.txt").write_text(contents, encoding="utf-8")


def verify(directory):
    fixture = directory / "fixture"
    write_projects(
        fixture,
        ["(30, 10)\n (12 , 3) \n\n(2, 0)\n", "(12, 6)\n(30, 10)\n"]
        + ["(30, 10)\n"] * 7 + ["(30, 10)"],
    )
    empty = directory / "empty"
    write_projects(empty, [""] * 10)
    expected = b"(2, 0.0)\n(12, 0.9)\n(30, 10.0)\n"
    for configuration in CONFIGURATIONS:
        for inputs, expected_bytes in ((fixture, expected), (empty, b"")):
            output = inputs / "Results.txt"
            output.unlink(missing_ok=True)
            run(configuration, inputs)
            if output.read_bytes() != expected_bytes:
                raise RuntimeError(f"{configuration}: incorrect output for {inputs.name}")

    alternate_output = directory / "grades.txt"
    alternate_output.write_bytes(b"existing results\n")
    (fixture / "project2.txt").write_text("(12, 3.5)\n", encoding="utf-8")
    for configuration in CONFIGURATIONS:
        run(configuration, fixture, alternate_output, expect_error="project2.txt:1:")
        if alternate_output.read_bytes() != b"existing results\n":
            raise RuntimeError(f"{configuration}: parse failure changed output")

    (fixture / "project2.txt").unlink()
    for configuration in CONFIGURATIONS:
        run(configuration, fixture, alternate_output, expect_error="cannot open")
        if alternate_output.read_bytes() != b"existing results\n":
            raise RuntimeError(f"{configuration}: read failure changed output")

    run(("par", 4, 4), empty, expect_error="expected 1 <= p_r < p")
    print("Passed known-output, empty-input, invalid-input, and thread-count checks.")


def generate(directory):
    randomizer = random.Random(SEED)
    students = range(1, 101)
    while True:
        rosters = [randomizer.sample(students, randomizer.randint(70, 100))
                   for _ in range(10)]
        if len(set().union(*rosters)) == len(students):
            break
    write_projects(directory, [
        "".join(f"({student}, {randomizer.randint(0, 10)})\n" for student in roster)
        for roster in rosters
    ])


def benchmark(directory):
    inputs = directory / "random"
    generate(inputs)
    output = directory / "benchmark.txt"
    seq = CONFIGURATIONS[0]
    run(seq, inputs, output)
    reference = output.read_bytes()
    rows = []
    timings = {configuration: [] for configuration in CONFIGURATIONS}

    for trial in range(1, RUNS + 1):
        for configuration in CONFIGURATIONS:
            output.unlink()
            milliseconds = run(configuration, inputs, output)
            if output.read_bytes() != reference:
                raise RuntimeError(f"{configuration}, trial {trial}: output differs")
            timings[configuration].append(milliseconds)
            rows.append((*configuration, trial, f"{milliseconds:.6f}"))

    with (ROOT / "times.csv").open("w", newline="", encoding="utf-8") as results:
        writer = csv.writer(results, lineterminator="\n")
        writer.writerow(("method", "threads", "readers", "trial", "elapsed_ms"))
        writer.writerows(rows)

    print(f"Verified {len(rows)} timed outputs against the sequential reference.")
    baseline = statistics.median(timings[seq])
    print("| Method | Threads | Readers | Median ms | Speedup |")
    print("| --- | ---: | ---: | ---: | ---: |")
    for (method, threads, readers), measurements in timings.items():
        median = statistics.median(measurements)
        speedup = "Baseline" if method == "seq" else f"{baseline / median:.3f}×"
        print(f"| {method} | {threads} | {readers} | {median:.6f} | {speedup} |")


def main():
    subprocess.run(["bash", str(ROOT / "scripts/build.sh")], check=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as temporary:
        directory = Path(temporary)
        verify(directory)
        benchmark(directory)


if __name__ == "__main__":
    main()
