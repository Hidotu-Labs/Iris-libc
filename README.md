# Iris-libc

A C standard library for **AvoryOS** with an experimental **x86-64 Linux** runtime for programs built against glibc.

Iris builds a static library by default. On Linux, you can also run existing ELF binaries with the Iris loader and compare their behavior, speed and memory use against the host runtime.

[Loader and Bash](docs/loader.md) · [Compatibility tests](docs/compatibility.md) · [Benchmarks](docs/benchmarks.md) · [Library internals](docs/library.md)

## Quick start

On x86-64 Linux, use GNU Make, GCC, binutils and Linux development headers. Run these commands from the repository root.

```sh
make          # Build libc.a and build/crt0.o
make test     # Run the unit tests
make hello    # Run the hello example using host startup code
```

Run `make examples` to build [hello](examples/hello.c), [file copy](examples/file_copy.c) and [line sort](examples/line_sort.c). See the [example commands](docs/library.md#examples) for file copying and building Kilo.

## Run an existing binary

> [!WARNING]
> Use the experimental runtime only with trusted, single-threaded programs. Keep its libraries under `build/`. Never replace the system loader or libc, or add Iris to your global `LD_LIBRARY_PATH`.

```sh
make loader
iris=./build/iris/ld-iris-x86-64.so.1
"$iris" --list /usr/bin/ls
LC_ALL=C TZ=UTC "$iris" /usr/bin/ls -la
```

The first invocation shows which libraries the loader selected. The second runs the installed `ls` with Iris. For commands that launch other programs, each child uses its own ELF interpreter unless you invoke Iris explicitly.

| Build | Output | Use |
| --- | --- | --- |
| `make` | `libc.a`, `build/crt0.o` | Link a program from source |
| `make loader` | `build/iris/` | Run binaries with the Iris loader, libc and libm |
| `make shared` | `build/abi/libc.so.6` | Test Iris libc with the host glibc loader |

## Check compatibility

The [coreutils dashboard](docs/compatibility.md#gnu-coreutils-compatibility-dashboard) compares **102 GNU commands** against the host. It checks exit status, output, diagnostics and filesystem changes for selected workloads. A passing command can still have untested options.

```sh
make dashboard
```

Open `build/dashboard/index.html` in a browser to inspect each command. The report works offline. Use `build/dashboard/results.json` for automated comparisons.

| Command | What it checks |
| --- | --- |
| `make abi-report BINARY=/usr/bin/ls` | Direct symbol imports and missing versions without executing the binary |
| `make test-dashboard` | Coreutils workloads and an ABI probe, with optional baseline comparison |
| `make test-loader` | ELF startup, plugins, shared libraries and selected commands |
| `make test-bash` | Bash scripts, pipelines and an interactive prompt |

The dashboard needs Python 3, GNU `readelf` and installed coreutils in `/usr/bin`. Full regex coverage requires PCRE2 headers and a position-independent static `libpcre2-8.a`. Loader integration tests also need zlib development files.

## Measure performance

| Command | Measurement |
| --- | --- |
| `make benchmark` | 193 named comparisons against the host libc |
| `make benchmark-musl` | The same suites against musl using `musl-gcc` |
| `make benchmark-coreutils` | End-to-end runtime for `head`, `ls`, `pwd` and `mkdir` |
| `make benchmark-ram` | Peak resident memory and elapsed time for coreutils |
| `make benchmark-loader` | Bash startup time with each loader |

A speedup above `1.00x` favors Iris. The RAM report at `build/benchmarks/ram.csv` uses positive `saved_kib` values when Iris uses less resident memory. See the [benchmark guide](docs/benchmarks.md) for repeated glibc comparisons, CPU pinning and workload details.

## Current limits

- **Binary compatibility** covers a [subset of glibc symbols](abi/libc.map). Library versions and distribution-specific dependencies can change results.
- **Threading** is limited to one thread. Lock operations assume single-threaded execution, and `pthread_create` returns `EAGAIN`.
- **Locale and time** support is partial. Use the C locale and UTC. UTF-8 decoding and local time zone rules are unavailable.
- **Testing** covers the Linux host. AvoryOS integration and performance remain unverified.

## License

[GNU General Public License v3.0](LICENSE)
