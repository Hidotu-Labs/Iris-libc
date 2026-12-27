"""Measure complete invocations of the same binary with two libc builds."""
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter_ns


def measure(loader, library, temporary, arguments, expected):
    binary = "/usr/bin/" + arguments[0]
    commands = [[loader], [loader, "--library-path", library]]
    samples = [[], []]
    for index, prefix in enumerate(commands):
        listing = subprocess.check_output(prefix + ["--list", binary], text=True)
        selected = f"libc.so.6 => {library}/libc.so.6 " in listing
        if selected != bool(index):
            raise RuntimeError(f"Unexpected libc selection for {binary}: {listing}")

    for trial in range(32):
        for index in (trial % 2, 1 - trial % 2):
            cmd = commands[index] + [binary] + arguments[1:]
            start = perf_counter_ns()
            output = subprocess.check_output(cmd, cwd=temporary)
            elapsed = perf_counter_ns() - start
            if output != expected:
                raise RuntimeError(f"Unexpected output from {cmd}")
            if arguments[0] == "mkdir":
                (temporary / "child").rmdir()
            if trial >= 2:
                samples[index].append(elapsed / 1000)
    host, iris = map(median, samples)
    print(f"{' '.join(arguments):22} {host:12.2f} {iris:12.2f} {host / iris:8.2f}x")


def main(loader, library):
    for key in ("LD_PRELOAD", "LD_LIBRARY_PATH", "POSIXLY_CORRECT"):
        os.environ.pop(key, None)
    os.environ.update(LC_ALL="C", LD_BIND_NOW="1")
    print("End-to-end latency including process launch (30 trials)")
    print(f"{'Command':22} {'host us/op':>12} {'Iris us/op':>12} {'speedup':>9}")
    with TemporaryDirectory() as directory:
        temp = Path(directory).resolve()
        line = b"benchmark line\n"
        (temp / "input").write_bytes(line * 4096)
        measure(loader, library, temp, ["head", "-n", "10", "input"], line * 10)
        measure(loader, library, temp, ["ls", "-1"], b"input\n")
        measure(loader, library, temp, ["pwd", "-P"], os.fsencode(temp) + b"\n")
        measure(loader, library, temp, ["mkdir", "child"], b"")


if __name__ == "__main__":
    main(*sys.argv[1:])
