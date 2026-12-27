"""Compare Linux peak RSS and elapsed time for installed GNU coreutils."""
import argparse
import csv
from pathlib import Path
import random
import shlex
from statistics import median
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from coreutils import CASES, INVENTORY, run


def measure(launcher, loader, tmp, trials, invoke):
    stats = tmp / "stats"
    samples = [[], []]
    for trial in range(trials + 2):
        results = [None, None]
        for side in (trial % 2, 1 - trial % 2):
            stats.unlink(missing_ok=True)
            prefix = [launcher, stats] + ([loader] if side else [])
            results[side] = invoke(prefix)
            ns, kib = map(int, stats.read_text().split())
            if ns <= 0 or kib <= 0:
                raise RuntimeError(f"Invalid wait4 measurement: {ns} ns, {kib} KiB")
            if trial >= 2:
                samples[side].append((kib, ns / 1000))
        if results[0] != results[1]:
            raise RuntimeError("Runtime results differ")
    host, iris = ([median(col) for col in zip(*rows)] for rows in samples)
    return host[0], iris[0], host[0] - iris[0], round(host[1], 2), round(iris[1], 2)


def fixture(prefix, name, tmp):
    args, data, code = CASES[name][0]
    result = run(prefix, Path("/usr/bin") / name, args, data, tmp)
    if name == "yes":
        if len(result[1]) != 1048576 or not result[1].startswith(b"iris\niris\n"):
            raise RuntimeError("Invalid bounded yes output")
    elif result[0] != code:
        raise RuntimeError(f"Unexpected exit {result[0]}: {result[2][:200]!r}")
    return result


def sort_file(prefix, workers, tmp):
    # Use a regular file for both input and output to avoid timing pipe drains.
    with (tmp / "sorted").open("wb") as output:
        subprocess.run([*prefix, "/usr/bin/sort", f"--parallel={workers}", "numbers"],
                       cwd=tmp, env=dict(LC_ALL="C", TZ="UTC", PATH="/usr/bin:/bin"),
                       stdin=subprocess.DEVNULL, stdout=output, check=True, timeout=10)
    return (tmp / "sorted").read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--loader", type=Path, default=Path("build/iris/ld-iris-x86-64.so.1"))
    parser.add_argument("--launcher", type=Path, default=Path("build/benchmarks/measure-command"))
    parser.add_argument("--trials", type=int, default=7)
    parser.add_argument("--output", type=Path, default=Path("build/benchmarks/ram.csv"))
    parser.add_argument("commands", nargs="*", help="default: all dashboard commands")
    args = parser.parse_args()
    names = args.commands or INVENTORY
    if args.trials < 1 or set(names) - set(INVENTORY):
        parser.error("Use a positive trial count and names from the coreutils inventory")
    loader, launcher = args.loader.resolve(), args.launcher.resolve()
    rows = []
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)

        def record(label, invoke):
            try:
                values = measure(launcher, loader, tmp, args.trials, invoke)
            except Exception as error:
                raise RuntimeError(f"Benchmark failed for {label}: {error}") from error
            rows.append([label, *values])
            print(f"{label:43} {values[0]:9g} {values[1]:9g} {values[2]:+9g}")

        print(f"{'Peak RSS (KiB)':43} {'Host':>9} {'Iris':>9} {'Saved':>9}")
        for name in names:
            label = shlex.join([name, *CASES[name][0][0]])
            record(label, lambda prefix: fixture(prefix, name, tmp))
        print(f"Median across {len(names)} commands: "
              f"{median(r[1] for r in rows):g} KiB host, {median(r[2] for r in rows):g} KiB Iris")
        if "sort" in names:
            rng = random.Random(123)
            with (tmp / "numbers").open("wb") as numbers:
                numbers.writelines(b"%09d\n" % rng.randrange(10**9) for _ in range(400000))
            for workers in (1, 4):
                record(f"sort --parallel={workers} numbers", lambda prefix: sort_file(prefix, workers, tmp))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["command", "host_peak_kib", "iris_peak_kib", "saved_kib", "host_us", "iris_us"])
        writer.writerows(rows)
    print(args.output.resolve())


if __name__ == "__main__":
    main()
