#!/bin/sh
set -eu
dir=$1
cc=$2
# Both libm and libc use GLIBC_2.2.5. Only libc's requirements count.
cat > "$dir/report.c" <<'SRC'
#include <math.h>
#include <stdio.h>
#include <unistd.h>
int main(int argc, char **argv)
{
    return printf("%s %f %ld", argv[0], sin(argc), gethostid());
}
SRC
"$cc" -fno-builtin "$dir/report.c" -lm -o "$dir/report fixture"
python3 tools/abi_report.py "$dir/report fixture" "$dir/libc.so.6" > "$dir/report.txt"
# Use an intentionally incomplete provider for the missing-import check.
# This stays meaningful as Iris adds more exports.
"$cc" -shared -fPIC -nostdlib -x c -o "$dir/empty.so" - <<'SRC'
int placeholder;
SRC
python3 tools/abi_report.py "$dir/report fixture" "$dir/empty.so" > "$dir/missing.txt"
grep -q '^  gethostid@GLIBC_2.2.5$' "$dir/missing.txt"
grep -q '^  printf@GLIBC_2.2.5$' "$dir/missing.txt"
if grep -q '^  sin@' "$dir/missing.txt"; then exit 1; fi
if grep -Eq '^  (printf|gethostid|sin)@' "$dir/report.txt"; then
    cat "$dir/report.txt"
    exit 1
fi
if python3 tools/abi_report.py "$dir/report.c" "$dir/libc.so.6" 2>/dev/null; then
    echo 'Expected non-ELF input to fail' >&2
    exit 1
fi
