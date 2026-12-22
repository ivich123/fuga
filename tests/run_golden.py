#!/usr/bin/env python3
"""Golden tests for Fuga.

Each .fuga file declares what the compiler should report in comment lines:

    // EXPECT: ok                              -> no diagnostics at all
    // EXPECT: warning parallel-fifths line 10 -> one diagnostic of that kind

fugac is expected to print diagnostics in clang style (to stdout or stderr):

    file.fuga:10:15: warning: parallel fifths between soprano and bass [parallel-fifths]

Tests can be grouped in subdirectories. Directories named `lib` hold files
that tests use, so they are not run as tests.

Expected and actual diagnostics are compared as multisets of
(severity, rule-id, line). Columns are not checked yet.
fugac must exit with 0 (no errors) or 1 (errors reported); any other exit
code counts as a crash and fails the test.

Usage: run_golden.py <path/to/fugac> <tests/golden dir>
"""
import collections
import pathlib
import re
import subprocess
import sys

EXPECT_RE = re.compile(r"//\s*EXPECT:\s*(.+)")
EXPECT_DIAG_RE = re.compile(r"(error|warning)\s+([\w-]+)\s+line\s+(\d+)")
DIAG_RE = re.compile(r":(\d+):\d+:\s*(error|warning):.*\[([\w-]+)\]\s*$")


def expected(path):
    diags, ok = [], False
    for line in path.read_text(encoding="utf-8").splitlines():
        m = EXPECT_RE.search(line)
        if not m:
            continue
        body = m.group(1).strip()
        if body == "ok":
            ok = True
            continue
        d = EXPECT_DIAG_RE.fullmatch(body)
        if not d:
            raise ValueError(f"{path.name}: malformed EXPECT line: {body!r}")
        diags.append((d.group(1), d.group(2), int(d.group(3))))
    if ok and diags:
        raise ValueError(f"{path.name}: 'ok' mixed with expected diagnostics")
    return collections.Counter(diags)


def actual(fugac, path):
    proc = subprocess.run([fugac, "--check", str(path)],
                          capture_output=True, text=True)
    diags = []
    for line in (proc.stdout + proc.stderr).splitlines():
        m = DIAG_RE.search(line)
        if m:
            diags.append((m.group(2), m.group(3), int(m.group(1))))
    return collections.Counter(diags), proc


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    fugac, test_dir = sys.argv[1], pathlib.Path(sys.argv[2])
    files = sorted(f for f in test_dir.rglob("*.fuga")
                   if "lib" not in f.relative_to(test_dir).parts[:-1])
    failures = 0
    for f in files:
        want = expected(f)
        got, proc = actual(fugac, f)
        # Exit codes: 0 = no errors, 1 = errors reported. Anything else is a crash.
        if want == got and proc.returncode in (0, 1):
            print(f"PASS  {f.relative_to(test_dir)}")
            continue
        failures += 1
        print(f"FAIL  {f.relative_to(test_dir)}")
        for d in sorted((want - got).elements()):
            print(f"      missing:    {d}")
        for d in sorted((got - want).elements()):
            print(f"      unexpected: {d}")
        if proc.returncode not in (0, 1):
            print(f"      fugac exited with {proc.returncode}: "
                  f"{(proc.stderr or proc.stdout).strip()[:200]}")
    print(f"\n{len(files) - failures}/{len(files)} passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
