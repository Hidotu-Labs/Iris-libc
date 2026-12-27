"""Summarize repeated, unmodified 'make benchmark' logs by named case."""
import argparse
import csv
from collections import Counter
from math import isfinite
from pathlib import Path
from statistics import median

EXPECTED_COUNTS = {"string": 49, "stdio": 31, "unistd": 34, "stdlib": 38,
                   "c11": 16, "filesystem": 25}


def read_run(path):
    suite = None
    rows = {}
    for line in path.read_text().splitlines():
        if line.startswith("./build/bench_"):
            suite = line.removeprefix("./build/bench_").strip()
        if not line.startswith("|"):
            continue
        fields = [field.strip() for field in line.strip("|").split("|")]
        # The unnamed write vs buffered fputc demonstration compares different
        # operations. It is separate from the named libc comparisons.
        if len(fields) == 3 or fields[0] in ("Function", "Operation"):
            continue
        if len(fields) not in (4, 5) or not fields[-1].endswith("x"):
            raise ValueError(f"Malformed benchmark in {path}: {line}")
        key = (suite, fields[0], fields[1] if len(fields) == 5 else "")
        if key in rows:
            raise ValueError(f"Duplicate case in {path}: {key}")
        rows[key] = float(fields[-3]), float(fields[-2]), float(fields[-1][:-1])
        if not all(isfinite(value) and value > 0 for value in rows[key]):
            raise ValueError(f"Invalid measurement in {path}: {line}")
    counts = Counter(key[0] for key in rows)
    if counts != EXPECTED_COUNTS:
        raise ValueError(f"Unexpected benchmark counts in {path}: {counts}")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--output", type=Path, default=Path("build/glibc/report.csv"))
    parser.add_argument("--check", action="store_true", help="fail on any median below 1.00x")
    args = parser.parse_args()
    runs = [read_run(p) for p in args.logs]
    for path, run in zip(args.logs, runs):
        if run.keys() != runs[0].keys():
            raise ValueError(f"Inconsistent cases in {path}: {run.keys() ^ runs[0].keys()}")
    rows = []
    for key in runs[0]:
        host, iris, ratios = zip(*(run[key] for run in runs))
        rows.append((*key, median(host), median(iris), median(ratios), *ratios))
    rows.sort(key=lambda row: row[5])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["suite", "operation", "size", "glibc_ns", "iris_ns", "median_speedup",
                         *(f"run_{i+1}_speedup" for i in range(len(runs)))])
        writer.writerows(rows)
    below = 0
    for suite, name, size, _, _, ratio, *samples in rows:
        if ratio < 1:
            below += 1
            print(f"{suite:11} {name:20} {size:>8} {ratio:.3f}x  "
                  f"({sum(x < 1 for x in samples)}/{len(samples)} below)")
    print(f"{len(rows)-below}/{len(rows)} at or above 1.00x across {len(runs)} runs")
    print(args.output.resolve())
    if args.check and below:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
