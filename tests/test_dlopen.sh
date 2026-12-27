#!/bin/sh
set -eu
loader=$1
cc=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unset LD_PRELOAD LD_LIBRARY_PATH BASH_ENV ENV
export LC_ALL=C
"$cc" -O2 -fPIC -shared -DDEPENDENCY tests/test_plugin.c -Wl,-soname,liboffset.so -o "$tmp/liboffset.so"
"$cc" -O2 -fPIC -shared tests/test_plugin.c -L"$tmp" -loffset -Wl,-rpath,'$ORIGIN' -o "$tmp/plugin.so"
"$cc" -O2 -fPIC -shared -DCONSUMER tests/test_plugin.c -o "$tmp/consumer.so"
"$cc" -O2 -fPIC -shared -DWITH_TLS tests/test_plugin.c -o "$tmp/tls.so"
"$cc" -O2 -Wall -Wextra -Werror -rdynamic tests/test_dlopen.c -ldl -o "$tmp/probe"
"$cc" -O2 -Wall -Wextra -Werror -rdynamic tests/test_dlopen.c -ldl \
    -Wl,--dynamic-linker,"$loader" -o "$tmp/kernel"
cd "$tmp"
printf 'invalid file\n' > invalid
mkdir broken
cp plugin.so broken/
ln -s plugin.so alias.so
./probe
"$loader" ./probe iris
./kernel iris

if test -f /usr/lib/bash/basename; then
    "$loader" /usr/bin/bash --noprofile --norc -c '
        enable -f /usr/lib/bash/basename basename &&
        builtin basename /tmp/iris &&
        enable -d basename &&
        ! builtin basename /tmp/iris 2>/dev/null
    ' > result
    test "$(cat result)" = iris
    echo 'Verified Bash builtin load and unload'
fi
