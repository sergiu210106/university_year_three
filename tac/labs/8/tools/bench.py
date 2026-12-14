"""R3 measurements: compile time, run time / peak memory on large programs, code size.

    python3 tools/bench.py [--sizes 1000,10000,100000,1000000] [--runs 5] [--oracle-max 1000000]
                           [--compile-runs 10] [--skip compile,run,loc]

Writes results/compile.csv, results/run.csv, results/loc.csv and results/environment.txt.
run.csv keeps the rows of sizes that are not measured again, so one size can be re-run alone.
The Python oracle runs once (after a warm-up) above 10,000 statements; at 1,000,000 it takes
about 6 minutes and 8 GB. The C binaries must be the normal builds, not `make asan`.
Large generated programs go to bench_inputs/ (not committed). The bison and flex binaries
are taken from $BISON / $FLEX (default: bison, flex on PATH).
"""
import argparse
import csv
import os
import platform
import re
import shutil
import statistics
import subprocess
import tempfile
import time

LAB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RESULTS = os.path.join(LAB, "results")
INPUTS = os.path.join(LAB, "bench_inputs")
BISON = os.environ.get("BISON", "bison")
FLEX = os.environ.get("FLEX", "flex")
CC = os.environ.get("CC", "gcc")


def sh(command, cwd=None):
    return subprocess.run(command, cwd=cwd, check=True, capture_output=True, text=True)


def timed(command, cwd=None):
    start = time.perf_counter()
    sh(command, cwd)
    return time.perf_counter() - start


# ---------- compile time ----------

def genai_sources():
    return sorted(f for f in os.listdir(os.path.join(LAB, "genai")) if f.endswith(".c"))



def bench_compile(runs):
    rows = []
    with tempfile.TemporaryDirectory() as work:
        g = os.path.join(work, "genai")
        y = os.path.join(work, "yacc")
        shutil.copytree(os.path.join(LAB, "genai"), g)
        shutil.copytree(os.path.join(LAB, "yacc"), y)
        for f in os.listdir(y):
            if f.endswith((".o", ".tab.c", ".tab.h", ".output")) or f in ("lex.yy.c", "minidsl"):
                os.remove(os.path.join(y, f))

        generate = [timed([BISON, "-d", "minidsl.y"], y) + timed([FLEX, "minidsl.l"], y)
                    for _ in range(runs)]
        rows.append(("yacc", "bison+flex", "-", statistics.median(generate)))

        sources = {"genai": (g, genai_sources()),
                   "yacc": (y, ["support.c", "minidsl.tab.c", "lex.yy.c"])}
        for level in ("-O0", "-O2"):
            for impl, (cwd, files) in sources.items():
                command = [CC, "-std=c11", level, "-D_POSIX_C_SOURCE=200809L", "-o", "minidsl"] + files
                rows.append((impl, "gcc", level,
                             statistics.median(timed(command, cwd) for _ in range(runs))))
    write_csv("compile.csv", ["implementation", "step", "level", "median_seconds"], rows)
    return rows


# ---------- run time ----------

def make_input(size):
    os.makedirs(INPUTS, exist_ok=True)
    path = os.path.join(INPUTS, f"program_{size}.txt")
    if not os.path.exists(path):
        with open(path, "w") as f:
            subprocess.run(["python3", os.path.join(LAB, "tools", "gen.py"),
                            "--statements", str(size), "--seed", "2026"], stdout=f, check=True)
    return path


def run_once(command, cwd):
    result = subprocess.run(["/usr/bin/time", "-f", "%e %M"] + command, cwd=cwd,
                            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"{command} failed: {result.stderr[-500:]}")
    seconds, kilobytes = result.stderr.strip().splitlines()[-1].split()
    return float(seconds), int(kilobytes)


def is_sanitized(binary):
    return "__asan_init" in sh(["nm", binary]).stdout


def bench_run(sizes, runs, oracle_max):
    for impl in ("genai", "yacc"):
        if is_sanitized(os.path.join(LAB, impl, "minidsl")):
            raise SystemExit(f"{impl}/minidsl is the ASan build: run `make -C {impl} clean && make -C {impl}` first")
    implementations = {
        "genai": [os.path.join(LAB, "genai", "minidsl")],
        "yacc": [os.path.join(LAB, "yacc", "minidsl")],
        "python (Lab 7)": ["python3", os.path.join(LAB, "tools", "oracle.py")],
    }
    rows = []
    for size in sizes:
        program = make_input(size)
        megabytes = os.path.getsize(program) / 1e6
        for impl, command in implementations.items():
            if impl.startswith("python") and size > oracle_max:
                continue
            count = 1 if impl.startswith("python") and size > 10000 else runs
            with tempfile.TemporaryDirectory() as cwd:
                full = command + [program, "--out", "out", "--grammars",
                                  os.path.join(LAB, "grammars"), "--productions-only"]
                run_once(full, cwd)                                   # warm-up
                samples = [run_once(full, cwd) for _ in range(count)]
            times = [s for s, _ in samples]
            rows.append((impl, size, f"{megabytes:.1f}", count, statistics.median(times),
                         statistics.stdev(times) if count > 1 else 0.0,
                         max(kb for _, kb in samples) // 1024))
            print(f"{impl:>15} {size:>9} statements  {statistics.median(times):8.3f} s", flush=True)
    header = ["implementation", "statements", "input_mb", "runs", "median_seconds",
              "stdev_seconds", "peak_rss_mb"]
    previous = []
    path = os.path.join(RESULTS, "run.csv")
    if os.path.exists(path):
        with open(path, newline="") as f:
            previous = [row for row in list(csv.reader(f))[1:] if int(row[1]) not in sizes]
    order = list(implementations)
    rows = sorted(previous + [list(map(str, row)) for row in rows],
                  key=lambda row: (int(row[1]), order.index(row[0])))
    write_csv("run.csv", header, rows)
    return rows


# ---------- code size ----------

def sloc(path):
    """(blank, comment, code) lines; C-style comments for C/flex/bison, # for Python."""
    blank = comment = code = 0
    in_block = False
    python = path.endswith(".py")
    with open(path, errors="replace") as f:
        for line in f:
            s = line.strip()
            if not s:
                blank += 1
                continue
            if python:
                if s.startswith("#"):
                    comment += 1
                else:
                    code += 1
                continue
            rest, has_code = s, False
            while rest:
                if in_block:
                    end = rest.find("*/")
                    if end < 0:
                        rest = ""
                    else:
                        in_block, rest = False, rest[end + 2:].strip()
                elif rest.startswith("//"):
                    rest = ""
                elif rest.startswith("/*"):
                    in_block, rest = True, rest[2:]
                else:
                    has_code = True
                    start = rest.find("/*")
                    rest = "" if start < 0 else rest[start:]
            if has_code:
                code += 1
            else:
                comment += 1
    return blank, comment, code


def bench_loc():
    sh(["make", "-C", os.path.join(LAB, "yacc"), f"BISON={BISON}", f"FLEX={FLEX}"])
    lab7 = os.path.join(LAB, "..", "7")
    groups = {
        "GenAI C (genai/*.c, *.h)": [os.path.join(LAB, "genai", f)
                                    for f in sorted(os.listdir(os.path.join(LAB, "genai")))
                                    if f.endswith((".c", ".h")) and f != "unicode_tables.h"],
        "GenAI table generator (gen_unicode_tables.py)": [
            os.path.join(LAB, "genai", "gen_unicode_tables.py")],
        "generated by it (unicode_tables.h)": [os.path.join(LAB, "genai", "unicode_tables.h")],
        "bison/flex input (minidsl.y, minidsl.l)": [os.path.join(LAB, "yacc", f)
                                                    for f in ("minidsl.y", "minidsl.l")],
        "hand-written support (support.c, support.h)": [os.path.join(LAB, "yacc", f)
                                                         for f in ("support.c", "support.h")],
        "bison/flex generated (minidsl.tab.c/.h, lex.yy.c)": [
            os.path.join(LAB, "yacc", f) for f in ("minidsl.tab.c", "minidsl.tab.h", "lex.yy.c")],
        "original Python (Lab 7: main.py, lexer/, ll1/)": (
            [os.path.join(lab7, "main.py")]
            + [os.path.join(lab7, d, f) for d in ("lexer", "ll1")
               for f in sorted(os.listdir(os.path.join(lab7, d))) if f.endswith(".py")]),
    }
    rows = []
    for name, files in groups.items():
        totals = [sum(x) for x in zip(*(sloc(f) for f in files))]
        rows.append((name, len(files), *totals))
    for impl in ("genai", "yacc"):
        out = sh(["size", os.path.join(LAB, impl, "minidsl")]).stdout.splitlines()[1].split()
        rows.append((f"binary {impl}/minidsl, -O2 (text segment bytes)", 1, "", "", out[0]))
    write_csv("loc.csv", ["group", "files", "blank", "comment", "code"], rows)
    return rows


# ---------- output ----------

def write_csv(name, header, rows):
    os.makedirs(RESULTS, exist_ok=True)
    with open(os.path.join(RESULTS, name), "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(header)
        writer.writerows(rows)
    print(f"wrote results/{name}")


def environment():
    def first_line(command):
        try:
            return sh(command).stdout.splitlines()[0]
        except (OSError, subprocess.CalledProcessError, IndexError):
            return "not available"
    cpu = re.search(r"Model name:\s*(.+)", sh(["lscpu"]).stdout)
    lines = [
        f"date: {time.strftime('%Y-%m-%d %H:%M')}",
        f"cpu: {cpu.group(1) if cpu else platform.processor()} ({os.cpu_count()} threads)",
        f"os: {platform.platform()}",
        f"gcc: {first_line([CC, '--version'])}",
        f"bison: {first_line([BISON, '--version'])}",
        f"flex: {first_line([FLEX, '--version'])}",
        f"python: {platform.python_version()}",
    ]
    os.makedirs(RESULTS, exist_ok=True)
    with open(os.path.join(RESULTS, "environment.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")


def main():
    args = argparse.ArgumentParser()
    args.add_argument("--sizes", default="1000,10000,100000,1000000")
    args.add_argument("--runs", type=int, default=5)
    args.add_argument("--compile-runs", type=int, default=10)
    args.add_argument("--oracle-max", type=int, default=1000000)
    args.add_argument("--skip", default="")
    options = args.parse_args()
    skip = set(filter(None, options.skip.split(",")))

    environment()
    if "loc" not in skip:
        bench_loc()
    if "compile" not in skip:
        bench_compile(options.compile_runs)
    if "run" not in skip:
        bench_run([int(s) for s in options.sizes.split(",")], options.runs, options.oracle_max)


if __name__ == "__main__":
    main()
