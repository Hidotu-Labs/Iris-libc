"""Run the installed Bash unchanged. Keep startup files and history isolated."""
import os
from pathlib import Path
import pty
import select
import signal
import subprocess
import sys
import tempfile
import time


loader, bash, regex = sys.argv[1:]
env = dict(LC_ALL="C", TZ="UTC", PATH="/usr/bin:/bin", TERM="xterm",
           HISTFILE="/dev/null", INPUTRC="/dev/null", PS1="iris> ")
shell = [bash, "--noprofile", "--norc"]


def run(cmd, stdin=b""):
    result = subprocess.run(cmd, env=env, input=stdin, capture_output=True, timeout=8)
    return result.returncode, result.stdout, result.stderr


def compare(name, args, stdin=b""):
    host = run(shell + args, stdin)
    iris = run([loader] + shell + args, stdin)
    if host != iris:
        raise AssertionError(f"{name}: host {host!r}, Iris {iris!r}")
    print(f"Bash matched: {name}")


def interactive():
    pid, fd = pty.fork()
    if not pid:
        os.execve(loader, [loader] + shell + ["-i"], env)
    data = b""
    deadline = time.monotonic() + 8
    try:
        os.write(fd, b"echo $((120+3))\nexit 19\n")
        while time.monotonic() < deadline:
            if not select.select([fd], [], [], 0.1)[0]:
                continue
            try:
                part = os.read(fd, 4096)
            except OSError as exc:
                if exc.errno != 5:  # Linux PTY hangup
                    raise
                break
            if not part:
                break
            data += part
        else:
            raise TimeoutError(data)
        _, status = os.waitpid(pid, 0)
        pid = None
        if (os.waitstatus_to_exitcode(status) != 19 or b"123\r\n" not in data
                or b"iris> " not in data):
            raise AssertionError(data)
    finally:
        os.close(fd)
        if pid:
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
    print("Bash interactive prompt and exit verified")


with tempfile.TemporaryDirectory() as tmp:
    env["HOME"] = tmp
    os.chdir(tmp)
    compare("version", ["--version"])
    compare("stdin", [], b'echo "$BASH_VERSION"; echo "$HOME"; exit 7\n')
    cases = {
        "functions and arrays": 'f() { local a=(one two three); printf "%s\\n" "${a[@]}"; }; f',
        "arithmetic and loops": 'for ((i=0;i<4;i++)); do echo "$((i*i))"; done',
        "pipeline": 'echo hello | while read -r x; do echo "$x world"; done; echo "${PIPESTATUS[*]}"',
        "subshells": 'f() { printf "%03d" 42; }; x=$(f); (exit 9); echo "$? $x"',
        "signals": "trap 'echo caught' USR1; kill -USR1 $$; echo after",
        "traps": "trap 'echo done' EXIT; echo error >&2; exit 17",
        "here string": 'read -r a b <<< "one two"; echo "$b $a"',
        "background job": '(exit 13) & wait $!; echo "$?"',
        "redirection": 'echo hello >data; echo again >>data; while read -r x; do echo "$x"; done <data',
        "glob": 'files=(data*); echo "${files[@]}"',
        "errors": 'echo unfinished |',
    }
    if regex == "yes":
        cases["regular expression"] = '[[ abc42 =~ ^([a-z]+)([0-9]+)$ ]] && echo "${BASH_REMATCH[@]}"'
    for name, script in cases.items():
        compare(name, ["-c", script])
    Path("script").write_text('echo "$1"; echo "$((6*7))"\n')
    compare("script file", ["script", "argument"])

    # Read maps with shell builtins so /proc/self belongs to Bash.
    status, maps, err = run([loader] + shell + ["-c",
        'while IFS= read -r line; do printf "%s\\n" "$line"; done </proc/self/maps'])
    libc = os.fsencode(Path(loader).with_name("libc.so.6"))
    if (status or err or os.fsencode(loader) not in maps or libc not in maps
            or b"ld-linux" in maps or any(b"/libc.so" in l and libc not in l
                                        for l in maps.splitlines())):
        raise AssertionError((status, maps, err))
    print("Bash uses Iris libc and loader")
    # External exec follows the child's PT_INTERP unless Iris is explicit.
    result = run([loader] + shell + ["-c", 'echo iris | "$1" /usr/bin/cat', "bash", loader])
    if result != (0, b"iris\n", b""):
        raise AssertionError(result)
    interactive()
