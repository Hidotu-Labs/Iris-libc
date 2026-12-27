set -eu
loader=$1
dir=$2
unset LD_LIBRARY_PATH LD_PRELOAD
export IRIS_PROBE=iris LD_BIND_NOW=1
for binary in "$dir/pie" "$dir/exec"; do
    "$loader" --library-path "$dir" --list "$binary" |
        grep -F "libc.so.6 => $dir/libc.so.6 "
    status=0
    "$binary" iris > "$binary.host" || status=$?
    test "$status" = 23
    status=0
    "$loader" --library-path "$dir" "$binary" iris > "$binary.iris" || status=$?
    test "$status" = 23
    diff -u "$binary.host" "$binary.iris"
done
