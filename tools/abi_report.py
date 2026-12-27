"""Compare direct libc.so.6 version requirements without executing the target."""
import os
import re
import subprocess
import sys


def inspect(path):
    output = subprocess.check_output(
        ["readelf", "-W", "-h", "-d", "-V", "--dyn-syms", "--", path],
        env=dict(os.environ, LC_ALL="C"), text=True, errors="replace")
    if not re.search(r"Class:\s+ELF64", output) or not re.search(
            r"Machine:\s+Advanced Micro Devices X86-64", output):
        raise ValueError(f"{path} is not an x86-64 ELF64 file")
    return output


def symbols(output):
    for line in output.splitlines():
        fields = line.split()
        if len(fields) >= 8 and re.fullmatch(r"\d+:", fields[0]):
            yield fields[4], fields[6], fields[7].replace("@@", "@"), fields[8:]


def requirements(binary):
    # Map version indices to providers so e.g. libm's GLIBC_* imports
    # are not attributed to libc. Include executable copy relocations.
    provider = None
    versions = {}
    for line in binary.splitlines():
        if "File: " in line:
            provider = line.split("File: ")[1].split()[0]
        match = re.search(r"Name: (\S+)\s+Flags:.*Version: (\d+)", line)
        if match and provider == "libc.so.6":
            versions[f"({match[2]})"] = match[1]
    required, optional = set(), set()
    for binding, section, name, suffix in symbols(binary):
        if suffix and suffix[0] in versions:
            group = optional if binding == "WEAK" and section == "UND" else required
            group.add(name)
    return versions, required, optional


def report(target, library):
    binary = inspect(target)
    iris = inspect(library)
    exports = {name for _, section, name, _ in symbols(iris) if section != "UND"}
    definitions = set(re.findall(r"Index:.*?Name: (\S+)", iris))
    needed = re.findall(r"\(NEEDED\).*?\[(.*?)\]", binary)
    print(f"{target} against {library}")
    print("Direct dependencies:", ", ".join(needed) or "none")
    if "libc.so.6" not in needed:
        print("No direct libc.so.6 dependency to compare.")
        return

    versions, required, optional = requirements(binary)
    if not versions:
        print("No versioned libc requirements found. Unversioned imports are not checked.")
        return
    missing = required - exports
    print(f"Required versioned libc symbols: {len(required)}  "
          f"Matched: {len(required & exports)}  Missing: {len(missing)}")
    for name in sorted(missing):
        print("  " + name)
    for name in sorted(optional - exports):
        print("Optional weak import missing:", name)
    for version in sorted(set(versions.values()) - definitions):
        print("Missing version node:", version)
    print("Direct symbol check only. Dependencies and runtime behavior are untested.")


if __name__ == "__main__":
    if len(sys.argv) != 3 or not sys.argv[1]:
        sys.exit("Usage: make abi-report BINARY=/path/to/program")
    try:
        report(*sys.argv[1:])
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
