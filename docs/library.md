# Library implementation notes

[← Iris-libc](../README.md)

## Examples

```sh
make examples
make file-copy SOURCE=input.bin DESTINATION=output.bin
make kilo KILO_SOURCE=/path/to/kilo.c
```

The file-copy example reads an existing input file and writes the destination
using buffered streams. The Kilo target needs a local copy of the editor source
and links it with Iris startup code and `libc.a`.

## Memory and strings

See [memory.c](../src/memory.c) and [string.c](../src/string.c) for the
portable implementations and [string_x86_64.c](../src/string_x86_64.c) for SIMD routines.

On x86-64, memory and string routines use runtime-checked SSE2, AVX2, and
AVX-512 paths when supported by both the CPU and operating system. Other targets
use the portable C implementations.

## Locale and time

`ctype.h` supports the `C`/`POSIX` locales and the built-in
`en_US.ISO-8859-1` locale for byte classification and case conversion. Locale
category selection is available, but collation and numeric conventions remain
bytewise/C-style. Wide-character conversions are limited to single-byte locales.
UTF-8 decoding is unavailable. Calendar conversion and formatting currently use UTC only.

## Standard I/O

Stdio includes `printf`, `vprintf`, `fprintf`,
`vfprintf`, `sprintf`, `vsprintf`, `snprintf`, `vsnprintf`, and buffered `FILE`
streams with `fopen`, `freopen`, `tmpfile`, `tmpnam`, `fclose`, `fflush`,
`setvbuf`, `fseek`, `ftell`, `rewind`, `fread`, `fwrite`, `fgetc`, `getc`,
`ungetc`, `fputc`, `fgets`, `fputs`, `puts`, `remove`, and `rename`. Formatting
supports integer, character, string, pointer, and common `%f`, `%e`, and `%g`
conversions.
File streams currently use a fixed-size internal pool and do not support
caller-supplied `setvbuf` buffers. `localtime` currently uses UTC, and
`system` reports that command execution is unavailable.

## Temporary files

On Linux, `mkstemp` batches suffix candidates from `getrandom` and
creates each file with `O_EXCL`. The single-threaded runtime discards
unused candidates in the child of Iris's `fork`. A failed random-data
request can cause `mkstemp` to return -1 with errno set.
