#!/bin/sh
set -eu
loader=$1
dir=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unset LD_LIBRARY_PATH LD_PRELOAD
export LD_BIND_NOW=1 LC_ALL=C
(
    cd "$tmp"
    printf test > data
    ln -s data link
    # Force readdir to refill its getdents64 buffer.
    i=0
    while [ "$i" -lt 400 ]; do
        : > "file-$i"
        i=$((i + 1))
    done
    "$dir/fs-static"
    "$dir/fs-host"
    "$loader" --library-path "$dir" "$dir/fs-host"
)
