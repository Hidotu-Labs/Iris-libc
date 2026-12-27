#!/bin/sh
set -eu
loader=$1
dir=$2
unset LD_PRELOAD LD_LIBRARY_PATH
export LC_ALL=C
for file in "$loader" "$dir/libc.so.6"; do
    if readelf -Wd "$file" | grep -q '(NEEDED)'; then exit 1; fi
done
if readelf -Wl "$loader" | grep -q INTERP; then exit 1; fi
if readelf -Wr "$loader" | grep -q R_X86_64; then exit 1; fi
"$loader" "$dir/maps" "$loader" "$dir/libc.so.6"
"$dir/kernel" "$loader" "$dir/libc.so.6"

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
reject() {
    code=0
    "$@" 2>"$tmp/error" || code=$?
    test "$code" = 127
    grep -q '^ld-iris:' "$tmp/error"
}
printf 'invalid\n' > "$tmp/invalid"
chmod +x "$tmp/invalid"
reject "$loader" "$tmp/invalid"
cp "$loader" "$tmp/loader"
reject "$tmp/loader" --library-path "$dir" "$dir/maps"
grep -F 'missing dependency: libc.so.6' "$tmp/error"
"$dir/zlib" > "$tmp/host"
"$loader" "$dir/zlib" > "$tmp/iris"
cmp "$tmp/host" "$tmp/iris"
