# Standalone loader, plugins and Bash

[← Iris-libc](../README.md)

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
the requesting object's RUNPATH or RPATH (including a leading `$ORIGIN`), or standard Linux library
directories. The loader skips the system linker cache and ignores
`LD_PRELOAD` and `LD_LIBRARY_PATH`. Direct invocation needs `/proc/self/exe`
to locate the interpreter. In this mode `/proc/self/exe` points to the loader.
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
