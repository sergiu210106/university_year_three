"""Correctness test: seq and conv must match a plain Python convolution on small images."""
import random
import subprocess


def reference(image, kernel):
    """The definition from Lab 1, out of place (only here, in the test)."""
    rows, cols = len(image), len(image[0])
    pixel = lambda i, j: image[min(max(i, 0), rows - 1)][min(max(j, 0), cols - 1)]  # edge clamping
    return [[sum(kernel[a][b] * pixel(i + a - 1, j + b - 1) for a in range(3) for b in range(3))
             for j in range(cols)] for i in range(rows)]


def write_input(image, kernel):
    lines = [f"{len(image)} {len(image[0])}"] + [" ".join(map(str, row)) for row in image]
    lines += ["3"] + [" ".join(map(str, row)) for row in kernel]
    with open("test_input.txt", "w") as file:
        file.write("\n".join(lines) + "\n")


def output_of(*command):
    subprocess.run([str(part) for part in command], check=True, capture_output=True)
    numbers = list(map(int, open("test_output.txt").read().split()))
    return numbers[2:]  # skip "rows cols"


# The worked example: image [[1,2],[3,4]], kernel 1..9 -> [[111,126],[141,156]] (computed by hand)
assert reference([[1, 2], [3, 4]], [[1, 2, 3], [4, 5, 6], [7, 8, 9]]) == [[111, 126], [141, 156]]

rng = random.Random(42)
cases = [([[1, 2], [3, 4]], [[1, 2, 3], [4, 5, 6], [7, 8, 9]]),  # worked example
         ([[7]], [[1, 2, 3], [4, 5, 6], [7, 8, 9]]),              # 1 x 1
         ([[1, 2, 3, 4]], [[0, 0, 0], [0, 1, 0], [0, 0, 0]]),     # one row, identity kernel
         ([[1], [2], [3], [4]], [[1, 1, 1], [1, 1, 1], [1, 1, 1]])]  # one column
# Random images; the tall ones (>= 64 rows) are split into 2..8 bands of uneven height.
for rows, cols in [(5, 9), (31, 17), (64, 7), (65, 3), (97, 13), (130, 1), (200, 300), (257, 33)]:
    image = [[rng.randrange(-50, 256) for _ in range(cols)] for _ in range(rows)]
    kernel = [[rng.randint(-5, 5) for _ in range(3)] for _ in range(3)]
    cases.append((image, kernel))

checks = 0
for image, kernel in cases:
    expected = [value for row in reference(image, kernel) for value in row]
    write_input(image, kernel)
    assert output_of("./seq", "test_input.txt", "test_output.txt") == expected, "seq"
    checks += 1
    for blocks in (1, 2, 3, 8, 1000):       # 1000 is capped by the 32-rows-per-band rule
        for threads in (32, 64, 1024):      # fewer and more threads than columns
            got = output_of("./conv", "test_input.txt", "test_output.txt", blocks, threads)
            assert got == expected, f"conv: {len(image)}x{len(image[0])}, {blocks} blocks, {threads} threads"
            checks += 1
print(f"PASS: {checks} checks, seq and conv equal the Python reference")
