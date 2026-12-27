# Benchmarks

[← Iris-libc](../README.md)

## Comparing libc functions

```sh
make benchmark
make benchmark-musl
```

The host benchmark times Iris and the host libc in the same process.
It covers strings, memory, streams, system calls, standard library functions,
C11 routines and filesystem operations. The `fopen` measurement includes
`fclose`. The separate buffered `fputc` demonstration compares against
one-byte writes.

`make benchmark-musl` runs the same
benchmark against musl, using `musl-gcc` by default. Set `MUSL_CC` to use a
different musl compiler wrapper. An Iris speedup above `1.00x` means Iris was
faster for that case. Results are host-specific and do not represent AvoryOS
performance.

### Repeated glibc comparisons

For repeatable comparisons, run the same binaries several times on one
CPU, for example with `taskset -c 0 make benchmark` on a system that
allows CPU 0. The tables round ratios to two decimal places. Small gaps
can change direction between runs, particularly for kernel operations.
The `isatty` case uses an invalid descriptor. The `system(NULL)` row
compares different shell capabilities and cannot establish a speedup
for executing commands.

To check all 193 named comparisons against glibc, capture complete
`make benchmark` logs including the echoed commands. Choose an available CPU.

```sh
mkdir -p build/glibc/runs
for i in 1 2 3 4 5; do
    taskset -c 0 make benchmark >"build/glibc/runs/$i.log" || exit 1
done
python3 benchmarks/report_glibc.py --check build/glibc/runs/*.log
```

The script writes per-run speedups and median timings to
`build/glibc/report.csv`. With `--check` it exits with status 1 if any
median of the printed speedups is below `1.00x`. It excludes the separate
direct write versus buffered fputc demonstration. The two timing columns
are independent medians, so their ratio can differ from the median speedup.

## Filesystem and command benchmarks

On x86-64 Linux, `make benchmark` and `make benchmark-musl` include 25
filesystem and process cases. Run `make benchmark-filesystem` for just the
host comparison. Each row reports median nanoseconds per operation across
six trials, alternating which library runs first. Paired calls are timed
together. A directory scan includes rewind and iteration through four
entries, with one open and close per batch. The benchmark uses a private
temporary directory. Ownership calls leave the owner and group unchanged,
lchmod measures the symlink error path, and raise(0) sends no signal.
The musl benchmark uses Iris's non-IFUNC dispatch because musl does not
resolve the GNU IFUNC relocations used in the host build.

`make benchmark-coreutils` separately measures the installed GNU head,
ls, pwd and mkdir commands under the same host glibc loader with either libc.
It requires Python 3 and the compatible system binaries used by the ABI
tests. Each result is the median of 30 runs after two warmups per library,
in microseconds per invocation. Timings include process launch, dynamic
loading, execution and output capture. Output checks and directory cleanup
happen outside the timed interval. These small workloads are sensitive to
scheduler noise and measure more than the underlying libc calls.

## Coreutils memory and runtime

Run `make benchmark-ram` on x86-64 Linux with the [dashboard dependencies](compatibility.md#gnu-coreutils-compatibility-dashboard).
The CSV report at `build/benchmarks/ram.csv` contains median peak resident
memory in KiB and median elapsed time in microseconds. Positive `saved_kib`
means Iris used less RAM. To repeat a subset with more trials, run

```sh
make benchmark-ram RAM_ARGS="--trials 15 --output build/benchmarks/subset.csv ls sort sha256sum"
```

The benchmark uses the first dashboard case for each of the 102 commands.
It compares the system interpreter with the standalone Iris loader and
checks exit status, output, diagnostics, files and terminal settings. It
also sorts 400,000 deterministic nine-digit lines with one and four requested
workers, comparing the output files. Iris runs both sorts serially.
The two large sorts are excluded from the summary across commands.

Each pair alternates launch order. Two warmups precede seven measured runs
per runtime by default. A small C helper forks and calls `execv` so Python's
memory footprint does not dominate the measurement. The timer runs from
before fork through `wait4`, excluding fixture setup and validation.
Linux `ru_maxrss` includes resident shared pages and can reflect the largest
reaped child for commands that launch other programs. It does not measure
private heap allocation or sum simultaneous memory use across processes.
Small timing differences may reflect scheduling and cache effects.

## Measuring loader startup

```sh
make benchmark-loader
```

The benchmark runs the same installed Bash with its system interpreter
and the standalone Iris interpreter. It verifies the selected libraries
via /proc/self/maps and times `bash --noprofile --norc -c :` from process
launch through exit. The table shows quartiles in microseconds across 150
launches per runtime after five warmups, in randomized order. It measures
the complete startup path, including the calling process and shell setup.
It does not measure interactive responsiveness or script throughput.

To isolate a loader change, save the original interpreter beside its libc
before editing the loader. After editing, pass that copy as the baseline.
Both Iris interpreters will load the same current Iris libc.

```sh
make loader
cp build/iris/ld-iris-x86-64.so.1 build/iris/ld-before
# Edit the loader, then run
make benchmark-loader BASELINE=build/iris/ld-before
```
