"""Compare trusted GNU coreutils with the same executables under Iris."""
import argparse
from collections import Counter
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import resource
import re
import struct
import shlex
import shutil
import stat
import subprocess
import tempfile
import termios

from abi_report import inspect, requirements, symbols

# Fixed inventory so a missing binary stays visible even without a package manager.
INVENTORY = """
[ b2sum base32 base64 basename basenc cat chgrp chmod chown chroot cksum comm cp
csplit cut date dd df dir dircolors dirname du echo env expand expr factor false
fmt fold groups head hostid id install join link ln logname ls md5sum mkdir mkfifo
mknod mktemp mv nice nl nohup nproc numfmt od paste pathchk pinky pr printenv
printf ptx pwd readlink realpath rm rmdir seq sha1sum sha224sum sha256sum sha384sum
sha512sum shred shuf sleep sort split stat stdbuf stty sum sync tac tail tee test
timeout touch tr true truncate tsort tty uname unexpand uniq unlink users vdir wc
who whoami yes
""".split()

TEXT = b"alpha one\nalpha one\nbeta two\ngamma three\n"
BINARY = bytes(range(256)) * 37
CASES = {}


def case(command, stdin=TEXT, code=0):
    args = shlex.split(command)
    CASES.setdefault(args[0], []).append((args[1:], stdin, code))


for cmd in """
true
echo hello iris
echo -ne 'one\\ttwo\\n'
cat data
cat -n
cat data data
head -n 2 data
head -c 8
head -n -1 data
tail -n 2 data
tail -c 7
tail -n +2 data
pwd -P
mkdir -p -m 750 created/sub
ls -la tree
ls -ln tree
ls --color=always tree
ls -FR tree
ls --ignore='item*' tree
dir tree
vdir tree
dircolors -b
basename /some/path/iris.c .c
dirname /some/path/iris.c
tr a-z A-Z
tr -s a
whoami
id -u
id -G
groups
realpath tree/../data
readlink tree/link
comm left right
comm -12 left right
tee output
link data copy
ln -s data symbolic
ln data other
unlink data
rm data
rm -r tree
rmdir empty
chmod 640 data
chmod -R u+x tree
mkfifo pipe
mknod pipe p
touch -d @946684800 data
truncate -s 5 data
truncate -s 128 data
dd if=data of=copy bs=4 count=3 status=none
cp data copy
cp -R tree backup
mv data moved
mv tree moved
install -m 700 data installed
stat -c '%s %a %F' data
du -sb tree
df --output=fstype,target .
hostid
logname
nice
nice -n 1 /usr/bin/nice
nohup printf iris
stdbuf -oL printf iris
stdbuf -oL printenv _STDBUF_O
timeout 2 printf iris
users sessions
who sessions
pinky -lbhp root
stty -g
stty speed
mktemp iris-XXXXXX
mktemp -d iris-XXXXXX
shred -n 0 -z -x data
ptx data
env -i IRIS_TEST=value printenv IRIS_TEST
csplit -s data /beta/
nl -bp^alpha data
tac -r -s 'a+' data
expr abc : 'a.*'
split -b 8 data chunk
uname -m
uname -s
arch
nproc
sleep 0.001
date -u -d @0 +%F
printf '%s:%04d\\n' iris 42
seq 1 5
seq -s , 2 2 10
numfmt --to=iec 2048
expr 3 + 2
factor 84
[ -f data ]
test -d tree
pathchk data
wc -lwc data
wc -L
wc -l left right
cut -d ' ' -f 2
cut -c 1-3 data
paste left right
join left right
fold -w 6
expand -t 4 tabs
unexpand -a blanks
fmt -w 16
pr -t data
uniq -c
uniq -d data
uniq -i
od -An -tx1 data
sort data
nl data
tac data
split -l 2 data part
csplit -s data 3
shuf -n 1 emptyfile
printenv IRIS_TEST
env -i IRIS_TEST=iris
sync -d data
""".strip().splitlines():
    case(cmd)
for name in ("false", "tty", "test -f missing", "[ 1 -eq 2 ]", "cat missing", "head missing"):
    case(name, code=1)
case("ls missing", code=2)
case("chroot missing /usr/bin/true", code=125)
case("timeout --foreground 0.05 /usr/bin/sleep 0.5", code=124)
case("env -S 'X=iris printenv X'")
case("ptx -W '[a-z]+' data")
case("split -l 2 --filter=cat data")
case("stty 9600")
case("nl -ba -w 3 data")
case("cat", BINARY)
case("tee -a data", BINARY)
case("tsort", b"alpha beta\nbeta gamma\n")
case("wc -c", BINARY)
case("cut -z -d : -f 2", b"one:1\0two:2\0")
case("paste -sd ,", b"x\ny\nz\n")
case("uniq -z", b"a\0a\0b\0")
case("cut -d : -f 2", b"a"*12000 + b":end\n")
case("cat -v", b"tabs\tand\0bytes\n")
case("printf %.2f 1.25")
case("tail missing", code=1)
case("cp missing copy", code=1)
case("yes iris")
case("shuf -n 1", b"iris\n")
case("touch -t 200001010000 created")
case("test 5 -gt 2")
case("chown " + str(os.getuid()) + " data")
case("chgrp " + str(os.getgid()) + " data")
for name in ("base32", "base64", "basenc --base64", "sum", "b2sum", "md5sum",
             "cksum", "sha1sum", "sha224sum", "sha256sum", "sha384sum", "sha512sum"):
    case(name, BINARY)
case("sort -nu", b"11\n-3\n2\n11\n")
case("sort --parallel=4 -rn", b"".join(b"%d\n" % i for i in range(140000)))
case("sort -z", b"pear\0apple\0")
case("basenc --base16", BINARY)
case("basenc --base64 -d", b"aXJpcw==\n")
case("expr 123456789012345678901234567890 + 11")
case("factor 18446744073709551616")
case("cksum -a sha256 data")
for name in ("md5sum", "sha1sum", "sha224sum", "sha256sum", "sha384sum", "sha512sum"):
    case(name + " data left")
    case(name + " missing", code=1)
case("base64 -d", b"aXJpcw==\n")
case("base32 -d", b"NFZGS4Y=\n")
for name in tuple(CASES):
    for option in ("--help", "--version"):
        case(f"{name} {option}", b"", code=int(name == "false"))


def setup(root):
    (root / "tree").mkdir()
    (root / "empty").mkdir()
    for path, value in {"data": TEXT, "emptyfile": b"", "left": b"a\nb\n",
                        "right": b"b\nc\n", "tabs": b"a\tb\tc\n", "blanks": b"        abc\n",
                        "tree/item2": TEXT, "tree/a b": b"test", "tree/.hidden": b""}.items():
        (root / path).write_bytes(value)
    # A Linux x86-64 USER_PROCESS record with a live PID and a fixed timestamp.
    session = struct.pack("<h2xi32s4s32s256siii40x", 7, os.getpid(), b"pts/99999",
                          b"iris", b"iris", b"local", 0, 1, 946684800)
    (root / "sessions").write_bytes(session)
    (root / "tree/link").symlink_to("../data")
    for p in [root.parent, root, *root.rglob("*")]:
        os.utime(p, (946684700, 946684700), follow_symlinks=False)


def snapshot(root, name):
    files = {}
    for p in root.rglob("*"):
        s = p.lstat()
        body = (os.readlink(p) if p.is_symlink() else p.read_bytes()
                if stat.S_ISREG(s.st_mode) else None)
        files[str(p.relative_to(root))] = (s.st_mode, s.st_uid, s.st_gid, s.st_nlink,
                                           s.st_mtime_ns if name == "touch" else None, body)
    return files


def limits():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_FSIZE, (1048576, 1048576))


def run(prefix, binary, args, stdin, tmp):
    name = binary.name
    root = tmp / "work"
    # Use exactly the same absolute path for both launches.
    if root.exists():
        shutil.rmtree(root)
    root.mkdir()
    setup(root)
    env = dict(LC_ALL="C", TZ="UTC", PATH="/usr/bin:/bin", HOME=str(root),
               IRIS_TEST="iris", TERM="dumb", TMPDIR=str(root))
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        # RLIMIT_FSIZE stops the infinite yes stream after a 1 MiB sample.
        master, slave = os.openpty() if name == "stty" else (None, None)
        try:
            result = subprocess.run([*prefix, binary, *args], cwd=root, env=env, stdin=slave,
                                    input=stdin if slave is None else None, stdout=out, stderr=err,
                                    timeout=3, preexec_fn=limits)
            tty_state = termios.tcgetattr(slave) if slave is not None else None
        finally:
            if master is not None:
                os.close(slave)
                os.close(master)
        out.seek(0)
        err.seek(0)
        stdout, files = out.read(), snapshot(root, name)
        if name == "mktemp" and "iris-XXXXXX" in args and result.returncode == 0:
            # Validate that the printed name was actually created. Compare all
            # metadata and contents, replacing just the six random characters.
            if re.fullmatch(rb"iris-[A-Za-z0-9_-]{6}\n", stdout) and stdout[:-1].decode() in files:
                files["iris-XXXXXX"] = files.pop(stdout[:-1].decode())
                stdout = b"iris-XXXXXX\n"
            else:
                raise ValueError("Invalid mktemp output")
        return result.returncode, stdout, err.read(), files, tty_state


def compare(loader, binary, test, tmp):
    args, data, code = test
    result = {"command": shlex.join([binary.name, *args]), "input": len(data)}
    for who, prefix in (("host", []), ("iris", [loader])):
        try:
            actual = run(prefix, binary, args, data, tmp)
        except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
            result.update(status="unverified" if who == "host" else "failed", detail=str(exc))
            return result
        result[who] = actual[0]
        if who == "host":
            if binary.name == "yes" and args == ["iris"]:
                valid = len(actual[1]) == 1048576 and actual[1].startswith(b"iris\niris\n")
            else:
                valid = actual[0] == code
            if not valid:
                result.update(status="unverified", detail=f"Host exit {actual[0]} (expected {code})")
                return result
            expected = actual
        elif actual == expected:
            result.update(status="passed", detail="Output, diagnostics, exit and files match")
        elif actual[2].startswith(b"ld-iris:") and actual[0] == 127:
            result.update(status="blocked", detail=actual[2][:200].decode(errors="replace").strip())
        else:
            diff = [label for label, a, b in zip(("exit", "stdout", "stderr", "files", "terminal settings"),
                                                 expected, actual) if a != b]
            detail = "Different " + ", ".join(diff)
            for label, host, iris in zip(("stdout", "stderr"), expected[1:3], actual[1:3]):
                if host != iris:
                    offset = next((i for i, (x, y) in enumerate(zip(host, iris)) if x != y),
                                  min(len(host), len(iris)))
                    detail += f" · {label} byte {offset}, host {host[offset:offset+40]!r}, Iris {iris[offset:offset+40]!r}"
            result.update(status="failed", detail=detail)
    return result


def collect(loader, directory):
    if not loader.is_file() or not directory.is_dir():
        raise SystemExit("Missing Iris loader or command directory")
    libc = loader.with_name("libc.so.6")
    exports = {name for _, section, name, _ in symbols(inspect(libc)) if section != "UND"}
    rows = []
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        for name in INVENTORY:
            binary = directory / name
            row = dict(name=name, status="unverified", cases=[], missing=[], detail="No safe fixture selected")
            rows.append(row)
            if not binary.is_file():
                row.update(status="absent", detail="Not installed")
                continue
            try:
                _, required, _ = requirements(inspect(binary))
            except (ValueError, subprocess.CalledProcessError) as error:
                row.update(detail=str(error))
                continue
            row.update(missing=sorted(required-exports), required=len(required))
            if not required:
                row.update(detail="No versioned libc imports found")
                continue
            if name not in CASES:
                continue
            try:
                probe = subprocess.run([loader, "--list", binary], capture_output=True, timeout=3,
                                       preexec_fn=limits, env={"LC_ALL": "C", "TZ": "UTC"})
            except subprocess.TimeoutExpired:
                row.update(status="failed", detail="Loader dependency inspection timed out")
                continue
            if probe.returncode or os.fsencode(f"libc.so.6 => {libc} ") not in probe.stdout:
                error = probe.stderr[:200].decode(errors="replace").strip()
                status = "blocked" if probe.returncode == 127 and error.startswith("ld-iris:") else "failed"
                row.update(status=status, detail=error or "Iris libc not selected")
                continue
            cases = [compare(loader, binary, test, tmp) for test in CASES[name]]
            row["cases"] = cases
            for status in ("failed", "blocked", "unverified", "passed"):
                matches = [c for c in cases if c["status"] == status]
                if matches:
                    row.update(status=status, detail=matches[0]["detail"])
                    break
    return dict(generated=datetime.now(timezone.utc).isoformat(timespec="seconds"), rows=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--loader", type=Path, default=Path("build/iris/ld-iris-x86-64.so.1"))
    parser.add_argument("--directory", type=Path, default=Path("/usr/bin"))
    parser.add_argument("--output", type=Path, default=Path("build/dashboard"))
    parser.add_argument("--baseline", type=Path, help="earlier results.json to compare")
    parser.add_argument("--check", action="store_true", help="fail on mismatches or lost passes")
    args = parser.parse_args()
    report = collect(args.loader.resolve(), args.directory.resolve())
    args.output.mkdir(parents=True, exist_ok=True)
    if baseline := args.baseline:
        previous = json.loads(baseline.read_text())
        history = {r["name"]: r for r in previous["rows"]}
        report["baseline"] = previous["generated"]
        for row in report["rows"]:
            old = history.get(row["name"])
            if old:
                row["previous"] = old["status"]
    payload = json.dumps(report, indent=2)
    (args.output / "results.json").write_text(payload+"\n")
    template = Path(__file__).with_name("dashboard.html").read_text()
    page = template.replace("/*REPORT*/", payload.replace("<", r"\u003c"))
    (args.output / "index.html").write_text(page)
    print((args.output / "index.html").resolve())
    counts = Counter(row["status"] for row in report["rows"])
    print(" · ".join(f"{counts[s]} {s}" for s in ("passed", "blocked", "failed", "unverified", "absent")))
    bad = not counts["passed"]
    for row in report["rows"]:
        if row["status"] in ("failed", "unverified") and row["cases"]:
            print(row["name"], row["detail"])
        if row["status"] == "failed" or (row.get("previous") == "passed" and row["status"] != "passed"):
            bad = True
    if args.check and bad:
        raise SystemExit("Behavioral mismatch or regression detected")


if __name__ == "__main__":
    main()
