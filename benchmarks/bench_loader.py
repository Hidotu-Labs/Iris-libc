"""Compare end-to-end Bash startup, including process launch and exit."""
import argparse
import os
from pathlib import Path
import random
from statistics import median, quantiles
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter_ns


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("loader", type=Path)
    parser.add_argument("--baseline", type=Path, help="older loader beside the same Iris libc")
    parser.add_argument("--bash", type=Path, default=Path("/usr/bin/bash"))
    parser.add_argument("--trials", type=int, default=150)
    args = parser.parse_args()
    if args.trials < 4:
        parser.error("at least four trials are needed")
    loader = args.loader.resolve()
    commands = {"system": [], "Iris": [loader]}
    if args.baseline:
        baseline = args.baseline.resolve()
        if baseline.parent != loader.parent:
            parser.error("both interpreters must use the same libc directory")
        commands["baseline"] = [baseline]

    bash = [args.bash.resolve(), "--noprofile", "--norc", "-c"]
    env = dict(PATH="/usr/bin:/bin", LC_ALL="C", TZ="UTC", HISTFILE="/dev/null",
               INPUTRC="/dev/null", HOME="/nonexistent")
    samples = {key: [] for key in commands}
    order = list(commands)
    rng = random.Random(7)
    with TemporaryDirectory() as tmp:
        options = dict(env=env, cwd=tmp, stdin=subprocess.DEVNULL, check=True,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        for key, prefix in commands.items():
            probe = 'while IFS= read -r line; do echo "$line"; done </proc/self/maps'
            maps = subprocess.run(prefix + bash + [probe], **options).stdout
            iris = os.fsencode(loader.with_name("libc.so.6")) in maps
            if iris != bool(prefix) or (prefix and (os.fsencode(prefix[0]) not in maps
                                                    or b"ld-linux" in maps)):
                raise RuntimeError(f"Unexpected runtime for {key}")
            commands[key] = prefix + bash + [":"]
        for trial in range(args.trials+5):
            rng.shuffle(order)
            for key in order:
                start = perf_counter_ns()
                p = subprocess.run(commands[key], **options)
                elapsed = perf_counter_ns()-start
                if p.stdout or p.stderr:
                    raise RuntimeError((key, p.stdout, p.stderr))
                if trial >= 5:
                    samples[key].append(elapsed/1000)
    print(f"Bash startup in microseconds, {args.trials} trials per runtime")
    print(f"{'Runtime':12} {'p25':>10} {'median':>10} {'p75':>10}")
    for key, values in samples.items():
        low, mid, high = quantiles(values, method="inclusive")
        print(f"{key:12} {low:10.1f} {mid:10.1f} {high:10.1f}")
    if args.baseline:
        ratio = median(samples["baseline"])/median(samples["Iris"])
        print(f"Iris speedup over baseline: {ratio:.2f}x")


if __name__ == "__main__":
    main()
