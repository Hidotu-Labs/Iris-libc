# Iris-libc

Iris-libc is a C library for AvoryOS, with the long-term goal of running
programs built for the glibc API.

Iris builds a static library and startup object by default. An experimental
x86-64 Linux shared library supports a small subset of the glibc binary
interface. You can run it with the host glibc loader or Iris's own
experimental ELF interpreter.

## Quick start

Run `make` to build the static library and `make test` to run the unit tests.

| Task | Command |
| --- | --- |
| [Build the standalone loader](#running-the-standalone-iris-loader) | `make loader` |
| [Check GNU coreutils compatibility](#gnu-coreutils-compatibility-dashboard) | `make test-dashboard` |
| [Test Bash](#running-bash-on-iris) | `make test-bash` |
| [Compare against glibc](#build-test-and-benchmark) | `make benchmark` |
| [Measure coreutils memory and runtime](#coreutils-memory-and-runtime) | `make benchmark-ram` |

## Running the standalone Iris loader

Use trusted, single-threaded x86-64 Linux programs only. Keep the loader,
libc and libm together under `build/iris`. Never replace the system loader or libc.

```sh
make loader
build/iris/ld-iris-x86-64.so.1 --list /usr/bin/ls
LC_ALL=C TZ=UTC build/iris/ld-iris-x86-64.so.1 /usr/bin/ls -la
make test-loader
```

The interpreter looks for `libc.so.6` and `libm.so.6` beside itself.
Other dependencies such as libcap can come from `--library-path DIR`,
the requesting object's
RUNPATH or RPATH (including a leading `$ORIGIN`), or standard Linux library
directories. The loader skips the system linker cache and ignores
LD_PRELOAD and LD_LIBRARY_PATH. Direct invocation needs /proc/self/exe
to locate the interpreter. In this mode /proc/self/exe points to the loader.
To let the kernel start a test program with Iris, link the program with
`-Wl,--dynamic-linker,"$PWD/build/iris/ld-iris-x86-64.so.1"`.

The loader maps PIE and fixed-address programs and resolves imports eagerly.
It uses the GNU hash Bloom filter and bucket chains when present, with
System V lookup for older objects. It caches symbol bindings and version
names during startup. It processes RELA and RELR relocations, defers IFUNC
calls until ordinary relocations finish, then copies initialized data,
applies RELRO and runs constructors and destructors. It supports up to 32 objects
including the executable, with 256 KiB of initial static TLS. Dynamic TLS,
threads, secure execution and some relocation types are unsupported.
This is an experimental runtime for trusted inputs. It has no dependency on
the host glibc loader. It still uses Linux system calls.

`make test-loader` checks process mappings and initialized thread-local data
for direct and kernel invocation. It also tests invalid input, missing libc,
PIE and fixed-address executables, a host-built shared object, zlib and
installed coreutils. The integration tests require compatible host binaries,
zlib development files and GNU readelf.

## Loading plugins at runtime

The standalone Iris loader and its matching libc implement `dlopen`,
`dlsym`, `dlerror` and `dlclose` for trusted, single-threaded x86-64 Linux
programs. The host-loader build and the static archive do not provide this
functionality. Rebuild the interpreter and libc together with `make loader`.

```sh
make test-dlopen
# On systems with the Bash basename plugin installed here
LC_ALL=C build/iris/ld-iris-x86-64.so.1 /usr/bin/bash --noprofile --norc -c '
    enable -f /usr/lib/bash/basename basename &&
    builtin basename /tmp/iris &&
    enable -d basename
'
```

Use a path containing a slash, such as `./plugin.so`, to open a file
directly. A bare name uses the loader search paths described above.
Link the main program with `-rdynamic` if plugins need its symbols.
An explicit handle searches the named object and its dependencies in
breadth-first order. `dlopen(NULL, RTLD_NOW)` searches the global scope.
`RTLD_DEFAULT` and `RTLD_NEXT` support ordinary global lookups.

Both `RTLD_NOW` and `RTLD_LAZY` resolve imports at open time. The loader
supports local and global visibility, `RTLD_NOLOAD` and `RTLD_NODELETE`.
Repeated opens share a mapping. Keep a handle open while using its symbols.
The last close runs destructors and unloads objects when no remaining
handle, dependency or relocation keeps them live. Failed opens roll back
new mappings. Call `dlerror()` to retrieve and clear the diagnostic.

The 32-object limit includes startup objects. Runtime-loaded objects with
TLS, recursive loading or closing during plugin initialization and
finalization, separate namespaces and deep binding are unsupported.
The interpreter does not provide full glibc lookup or lifetime semantics.

`make test-loader` includes `make test-dlopen`. The latter builds a host
probe and plugins, runs the probe with glibc and both Iris startup paths,
and checks callbacks, symbol visibility, dependency lifetimes, repeated
load/unload, error recovery and runtime loading of libz. The Bash builtin
check runs when `/usr/lib/bash/basename` is installed.

## Running Bash on Iris

On the tested x86-64 Linux system, the installed Bash 5.3.20 runs with
Iris and the installed Readline and ncurses shared libraries. Start an
isolated interactive shell with

```sh
make loader
LC_ALL=C TZ=UTC HISTFILE=/dev/null INPUTRC=/dev/null \
  build/iris/ld-iris-x86-64.so.1 /usr/bin/bash --noprofile --norc -i
```

Use `exit` to return to the original shell. Shell builtins run inside
Bash. An external command normally starts with its own ELF interpreter.
To run both sides of a pipeline on Iris, pass the loader explicitly.

```sh
ld="$PWD/build/iris/ld-iris-x86-64.so.1"
LC_ALL=C TZ=UTC "$ld" /usr/bin/bash --noprofile --norc -c \
  'printf "hello from %s\n" "$BASH_VERSION" | "$1" /usr/bin/cat' bash "$ld"
make test-bash
```

The Python test compares output, diagnostics and exit codes against the same
Bash on the host. It checks scripts, stdin, arrays, loops, pipelines, traps,
background jobs, redirection and more. It reads Bash's own /proc/self/maps
using builtins, then exercises an interactive prompt in a pseudo-terminal.
Set `BASH_BINARY` to select another Bash build. Distribution-specific
dependencies may require additional symbols.

When a static PCRE2-8 archive is available, the shared builds include
a backend for common extended expressions used by `[[ string =~ regex ]]`.
It needs the PCRE2 headers and a position-independent archive. Alternation
and escaping follow PCRE2 semantics and can differ from POSIX. To build
without it, use `make PCRE2_ARCHIVE= loader`. The regex test is then skipped
and the shell reports an error for regex compilation.

Use the C locale. The wide-character conversions handle single-byte
locales only. Iconv conversions, address resolution
and the services database are unavailable. These ABI entry points report
errors or no results. Numeric conversion and terminal support are partial.
Symbol counts include these entry points and cannot establish feature
compatibility. The tests do not exercise a user's normal shell startup files.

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

## GNU coreutils compatibility dashboard

Run `make dashboard`, then open [the local report](build/dashboard/index.html).
The HTML includes its data and works offline. Search by command, missing
symbol or loader message. Select a command to see the tested arguments,
exit statuses, direct versioned imports and any differences. The same
results are available in `build/dashboard/results.json`.

The runner checks a fixed inventory of 102 command names in /usr/bin.
It uses Python 3, GNU readelf and the standalone Iris build. For each
selected workload, it runs the installed program with its regular
interpreter and with Iris. It checks the selected libc using the Iris
loader's `--list` output, uses a minimal environment with the C locale and
UTC, and recreates the same temporary directory for each execution.

A command passes when every selected workload matches the host exit
status, stdout, stderr and resulting file tree. The file comparison covers
contents, symlink targets, modes, owners, groups and link counts. It checks
modification times for touch. Cases include expected errors. For example,
`false` returns 1 and `yes` is limited to 1 MiB of output. Commands without
a selected workload or with an inconclusive host result are unverified.
A dependency inspection failure can block a command before any cases run.
A missing direct symbol and the first runtime error can differ because a
dependency can have its own unmet requirements. The dashboard is a sample
of behavior on the current machine. It measures neither conformance nor speed.

The 102-command run uses the optional static PCRE2 backend. The GNU regex
interface supports common basic and Emacs operators, forward and backward
searches, and capture registers. PCRE2 match selection and some syntax
differ from GNU regex. Without PCRE2, commands needing these GNU imports
remain blocked. Availability of login records and local host configuration
can also affect the result.

The runner checks mktemp's printed path against the created object before
normalizing just the random suffix. It compares stty settings on private
pseudo-terminals. The shred test runs a zero pass on a disposable file and
compares the resulting bytes. The who and users tests read synthetic
session records. The chroot case checks the exit status and diagnostic for
a missing directory. It does not require privileges or test a successful
root change. Every command also runs with `--help` and `--version`.

The dashboard exercises GMP through basenc, expr and factor, and checks
the installed checksum tools against binary input, files and missing paths.
On hosts where libcrypto pulls in Brotli, Iris supplies its own versioned
libm for Brotli's log2 import. The digest tests do not exercise libcrypto's
optional context switching, name resolution, dladdr or syslog facilities,
which remain unavailable.

Iris supports single-thread initialization, thread-specific keys and signal
masks. Lock operations assume a single thread and `pthread_create` returns
`EAGAIN`. The large `sort --parallel=4` test checks the resulting serial
fallback against the host output.

Commands such as env, timeout, nohup and stdbuf run under Iris and may
execute an external program. The child follows its own ELF interpreter.
Process spawning currently supports PATH lookup, signal settings, process
groups and close/dup2 actions in the single-threaded runtime. The timer
API supports kernel signal notifications. Login lookup uses the Linux
login UID, and host ID lookup uses /etc/hostid or local IPv4 entries in
/etc/hosts.

To track changes, keep a copy of the JSON outside the build directory.

```sh
make dashboard
cp build/dashboard/results.json /tmp/iris-coreutils-before.json
# After changing Iris, compare the two runs.
make test-dashboard DASHBOARD_BASELINE=/tmp/iris-coreutils-before.json
```

`make test-dashboard` also runs a host-built ABI probe against both
runtimes. It exercises account lookups, delimiter handling, sorting with
context, decimal stream scanning, aligned allocation, pthread keys, log2,
long-double formatting, spawn actions and GNU regex captures
when PCRE2 is enabled. The target fails on behavioral
mismatches, an empty passing set, or a previously passing command losing
that status when a baseline is provided. Without a baseline, blocked or
unverified commands alone do not cause a failure. The Changed filter
compares command statuses by name. Use the same binaries and test cases
for a meaningful comparison.

## Checking binary compatibility

```sh
make abi-report BINARY=/usr/bin/ls
```

The report uses Python 3 and GNU readelf to inspect an x86-64 Linux ELF
executable or shared object without running it. It compares direct versioned
imports from libc.so.6 with Iris exports, including data symbols, and lists
missing version nodes and optional weak imports separately. A successful
report can still list gaps. Zero missing symbols does not guarantee correct
layouts or behavior. Check each additional dependency separately.

## Testing existing glibc binaries

```sh
make shared
make test-abi
make test-coreutils
make test-filesystem
make test-abi-report
make test-zlib
```

The shared target builds `build/abi/libc.so.6`. Keep it isolated. Do not
install it over the system libc or export its directory in LD_LIBRARY_PATH.
To try a trusted single-threaded test executable in a separate process, run

```sh
/lib64/ld-linux-x86-64.so.2 --library-path "$PWD/build/abi" ./your-program
```

`make test-abi` builds PIE and non-PIE probes with the host headers and
glibc. It runs each executable unchanged against both libraries, checks
the loader's choice of libc, and compares output and exit status. The
probes exercise constructors, arguments, environment, allocation, both
versions of memcpy, errno, printf, exit handlers and destructors.
They also load a host-built shared object that sets an environment variable
in its constructor and passes allocated memory back to the executable.

`make test-coreutils` compares stdout, stderr and exit status for selected
invocations of GNU `true`, `echo`, `cat`, `head`, `pwd`, `mkdir` and `ls` installed
in `/usr/bin` in the C locale with UTC. It compares nested directory modes,
long and recursive listings, filters, color and broken links. User and
group lookup reads /etc/passwd and /etc/group directly. Other name service
providers and local time zone rules are unsupported.

`make test-zlib` requires zlib development headers and a shared
libz. It round-trips 128 KiB and compares compressed bytes with the host
run. Both integration tests depend on the imports of the installed binaries.
Override `ABI_LOADER` if the host loader is installed elsewhere.

The static and shared x86-64 Linux builds use Linux UAPI headers and
kernel layouts for stat, statx and directory entries. `make test-filesystem`
checks metadata, extended attributes where available, links, signal delivery,
filename matching, buffered directory reads, descriptor ownership,
working directory changes and fork/wait in a temporary directory. It runs
the same test with Iris headers and static startup, then with host headers
under both libraries. The new functions target single-threaded programs.
The getcwd implementation is limited to kernel-supported path lengths.
On systems without fchmodat2, lchmod reports ENOTSUP.

[abi/libc.map](abi/libc.map) lists the exported symbols. A version node
covers only the listed symbols. The host-loader build's early
initialization and mutex hooks are single-threaded placeholders. They provide no
locking. The shared build supports a limited FILE prefix for inline byte
I/O. It lacks full glibc stream internals, threads, translated catalogs,
and UTF-8. Runtime loading requires the standalone Iris interpreter. The option parser and fortified
formatting functions cover a subset of GNU behavior. Programs requiring
other symbols or versions may fail at
load time or during execution. This target has been tested with the
x86-64 Linux glibc 2.44 loader, not on AvoryOS.

The source is split between portable implementations in `src/memory.c` and
`src/string.c`, and x86-64 SIMD implementations in `src/string_x86_64.c`.
`ctype.h` supports the `C`/`POSIX` locales and the built-in
`en_US.ISO-8859-1` locale for byte classification and case conversion. Locale
category selection is available, but collation and numeric conventions remain
bytewise/C-style. UTF-8 decoding and wide-character functions are not
implemented. Calendar conversion and formatting currently use UTC only.

## Build, test, and benchmark

```sh
make
make test
make benchmark
make benchmark-filesystem
make benchmark-coreutils
make hello
make examples
make file-copy SOURCE=input.bin DESTINATION=output.bin
make kilo KILO_SOURCE=/path/to/kilo.c
```

The build produces `libc.a`. Stdio includes `printf`, `vprintf`, `fprintf`,
`vfprintf`, `sprintf`, `vsprintf`, `snprintf`, `vsnprintf`, and buffered `FILE`
streams with `fopen`, `freopen`, `tmpfile`, `tmpnam`, `fclose`, `fflush`,
`setvbuf`, `fseek`, `ftell`, `rewind`, `fread`, `fwrite`, `fgetc`, `getc`,
`ungetc`, `fputc`, `fgets`, `fputs`, `puts`, `remove`, and `rename`. Formatting
supports integer, character, string, pointer, and common `%f`, `%e`, and `%g`
conversions.
File streams currently use a fixed-size internal pool and do not support
caller-supplied `setvbuf` buffers. `localtime` currently uses UTC, and
`system` reports that command execution is unavailable. Tests run against the host compiler and do not yet
exercise AvoryOS integration. `make hello` builds and runs a host executable
linked against Iris's archive; host startup code is still used. `make examples`
builds the hello and file-copy examples. `make file-copy SOURCE=... DESTINATION=...`
copies a file using Iris's buffered streams. `make benchmark`
compares the implemented memory, string, unistd, `snprintf`, `fprintf`, and
`vfprintf` functions against the host libc in one process, and measures buffered
`fputc` against one-byte writes. A separate stdio benchmark compares a selected
set of `stdio.h` functions; `fopen` timing includes the paired
`fclose` needed to release each stream.
`make kilo KILO_SOURCE=...` builds a freestanding Kilo editor binary using
Iris's startup code and library archive.
`make benchmark-musl` runs the same
benchmark against musl, using `musl-gcc` by default; set `MUSL_CC` to use a
different musl compiler wrapper. An Iris speedup above `1.00x` means Iris was
faster for that case. Results are host-specific and do not represent AvoryOS
performance.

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

On Linux, `mkstemp` batches suffix candidates from `getrandom` and
creates each file with `O_EXCL`. The single-threaded runtime discards
unused candidates in the child of Iris's `fork`. A failed random-data
request can now cause `mkstemp` to return -1 with errno set.

On x86-64, memory and string routines use runtime-checked SSE2, AVX2, and
AVX-512 paths when supported by both the CPU and operating system. Other targets
use the portable C implementations.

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

### Coreutils memory and runtime

Run `make benchmark-ram` on x86-64 Linux with the dashboard dependencies.
The [CSV report](build/benchmarks/ram.csv) contains median peak resident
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
