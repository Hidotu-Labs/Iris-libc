# Compatibility tests and ABI reports

[← Iris-libc](../README.md)

## GNU coreutils compatibility dashboard

Run `make dashboard`, then open `build/dashboard/index.html` in a browser.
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
of behavior on the current machine. A pass covers only the selected cases.

### Workload coverage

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

### Comparing runs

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

### Filesystem tests

The static and shared x86-64 Linux builds use Linux UAPI headers and
kernel layouts for stat, statx and directory entries. `make test-filesystem`
checks metadata, extended attributes where available, links, signal delivery,
filename matching, buffered directory reads, descriptor ownership,
working directory changes and fork/wait in a temporary directory. It runs
the same test with Iris headers and static startup, then with host headers
under both libraries. The new functions target single-threaded programs.
The getcwd implementation is limited to kernel-supported path lengths.
On systems without fchmodat2, lchmod reports ENOTSUP.

### ABI limits

[abi/libc.map](../abi/libc.map) lists the exported symbols. A version node
covers only the listed symbols. The host-loader build's early
initialization and mutex hooks are single-threaded placeholders. They provide no
locking. The shared build supports a limited FILE prefix for inline byte
I/O. It lacks full glibc stream internals, threads, translated catalogs,
and UTF-8. Runtime loading requires the standalone Iris interpreter. The option parser and fortified
formatting functions cover a subset of GNU behavior. Programs requiring
other symbols or versions may fail at
load time or during execution. This target has been tested with the
x86-64 Linux glibc 2.44 loader, not on AvoryOS.
