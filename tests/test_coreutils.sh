#!/bin/sh
# Integration tests for the installed GNU coreutils. Imports vary by distro.
set -eu
loader=$1
dir=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unset LD_LIBRARY_PATH LD_PRELOAD POSIXLY_CORRECT
export LC_ALL=C TZ=UTC LD_BIND_NOW=1

compare()
{
    echo "Comparing $*"
    host=0
    iris=0
    "$@" < "$tmp/input" > "$tmp/host" 2> "$tmp/host.err" || host=$?
    "$loader" --library-path "$dir" "$@" < "$tmp/input" > "$tmp/iris" 2> "$tmp/iris.err" || iris=$?
    diff -u "$tmp/host.err" "$tmp/iris.err"
    cmp "$tmp/host" "$tmp/iris"
    test "$iris" = "$host"
}

for name in true echo cat head pwd mkdir ls; do
    "$loader" --library-path "$dir" --list "/usr/bin/$name" |
        grep -F "libc.so.6 => $dir/libc.so.6 "
done
printf 'one\n\ntwo\tthree\n\000\377\n' > "$tmp/input"
compare /usr/bin/true
compare /usr/bin/echo hello world
compare /usr/bin/echo -ne 'a\tb\n\x41'
compare /usr/bin/cat
compare /usr/bin/cat "$tmp/input" "$tmp/input"
compare /usr/bin/cat -n "$tmp/input"
compare /usr/bin/cat "$tmp/input" --show-all
compare /usr/bin/cat "$tmp/missing"
compare /usr/bin/cat --help
compare /usr/bin/true --version
compare /usr/bin/echo --help
compare /usr/bin/cat --version
compare /usr/bin/head -n 2
compare /usr/bin/head -c 5 "$tmp/input"
compare /usr/bin/head -n -1 "$tmp/input"
compare /usr/bin/head -n bad
compare /usr/bin/head "$tmp/missing"
compare /usr/bin/pwd
compare /usr/bin/pwd -P
compare /usr/bin/mkdir "$tmp"
compare /usr/bin/mkdir "$tmp/missing/sub"
# Run both commands with the same relative names in separate sandboxes.
mkdir "$tmp/host-tree" "$tmp/iris-tree"
(
    cd "$tmp/host-tree"
    /usr/bin/mkdir -pv -m 750 parent/child
    stat -c '%a %n' parent parent/child
) > "$tmp/host"
(
    cd "$tmp/iris-tree"
    "$loader" --library-path "$dir" /usr/bin/mkdir -pv -m 750 parent/child
    stat -c '%a %n' parent parent/child
) > "$tmp/iris"
diff -u "$tmp/host" "$tmp/iris"

tree="$tmp/listing"
mkdir -p "$tree/sub"
printf data > "$tree/sub/file"
touch "$tree/.hidden" "$tree/a b" "$tree/item2" "$tree/item3"
ln -s sub/file "$tree/link"
ln -s missing "$tree/broken"
compare /usr/bin/ls -la "$tree"
compare /usr/bin/ls -ln "$tree"
compare /usr/bin/ls -l --full-time "$tree"
compare /usr/bin/ls -FR "$tree"
compare /usr/bin/ls --ignore='item[2-4]' "$tree"
compare /usr/bin/ls --color=always "$tree"
compare /usr/bin/ls "$tree/missing"
