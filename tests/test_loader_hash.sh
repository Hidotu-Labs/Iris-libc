#!/bin/sh
set -eu
loader=$1
cc=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unset LD_LIBRARY_PATH LD_PRELOAD
printf 'TEST_1 {};\nTEST_2 {} TEST_1;\n' > "$tmp/hash.map"
for style in gnu sysv both; do
    "$cc" -O2 -fPIC -shared -DPROVIDER tests/test_loader_hash.c \
        -Wl,--hash-style="$style",--version-script="$tmp/hash.map" -o "$tmp/libhash.so"
    "$cc" -O2 -fno-pie -no-pie tests/test_loader_hash.c -L"$tmp" -lhash \
        -Wl,--hash-style="$style",-rpath,'$ORIGIN' -o "$tmp/consumer"
    readelf -Wr "$tmp/consumer" | grep -q 'R_X86_64_COPY.*callbacks'
    "$loader" "$tmp/consumer"
    echo "Verified $style hash lookup, versions, IFUNC and COPY"
done
