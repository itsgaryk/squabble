#!/usr/bin/env python3
"""Checks that squabble still has every deliberate difference listed in docs/DIFFERENCES.md.

    python3 tools/check_differences.py

Each row of the first table names an id and the tests that cover it. The source must carry a
KEEP(id) comment where the difference is made, and the tests must exist. ctest runs this.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read_all(folder):
    return "\n".join(p.read_text(errors="replace") for p in sorted((ROOT / folder).rglob("*"))
                     if p.suffix in (".cpp", ".h"))


def problems():
    table = (ROOT / "docs/DIFFERENCES.md").read_text(encoding="utf-8").split("## ")[1]
    rows = re.findall(r"^\| `([a-z-]+)` \|(.*)\|$", table, re.M)
    tags = set(re.findall(r"KEEP\(([a-z-]+)\)", read_all("src")))
    tests = set(re.findall(r"^TEST\((\w+)\)", read_all("tests"), re.M))
    if not rows:
        yield "docs/DIFFERENCES.md lists no differences"
    for name, cells in rows:
        if name not in tags:
            yield f"{name}: no KEEP({name}) comment left in src"
        covering = re.findall(r"`(\w+)`", cells.split("|")[-1])
        if not covering:
            yield f"{name}: names no test"
        for test in covering:
            if test not in tests:
                yield f"{name}: its test {test} is gone"
    for name in sorted(tags - {name for name, _ in rows}):
        yield f"KEEP({name}) is not listed in docs/DIFFERENCES.md"


if __name__ == "__main__":
    found = list(problems())
    print("\n".join(found) or "Every deliberate difference is in place.")
    sys.exit(bool(found))
