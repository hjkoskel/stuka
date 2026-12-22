#!/usr/bin/env python3
"""signcheck.py FILE.c... - finds code that means something else to cc65.

cc65 2.18 treats an expression as unsigned as soon as one operand is
unsigned, also a u8 (or a u16), where C promotes to a signed int as the
host does. So with s16 a = -3 and u8 b = 2, "a > b" is true on the C64.
This reports comparisons, divisions, remainders and right shifts that mix
an unsigned operand with one that can be negative. Cast the unsigned one:
"a > (s16)b"."""
import json
import subprocess
import sys

UNSIGNED = {"unsigned char", "unsigned short", "unsigned int"}
PASS = {"ParenExpr", "ConstantExpr"}


def typ(n):
    t = n.get("type", {})
    return (t.get("desugaredQualType") or t.get("qualType", "")).replace("const ", "").replace("volatile ", "").strip()


def info(n):
    """(unsigned to cc65, can be negative)"""
    k, sub = n["kind"], n.get("inner", [])
    if k in PASS:
        return info(sub[0])
    if k == "ImplicitCastExpr":
        if n.get("castKind") in ("IntegralCast", "NoOp"):
            return info(sub[0])
        return leaf(n)
    if k == "UnaryOperator":
        u, neg = info(sub[0])
        op = n["opcode"]
        return (u, True) if op in "-~" else (False, False) if op == "!" else leaf(n)
    if k == "ConditionalOperator":
        a, b = info(sub[1]), info(sub[2])
        return a[0] or b[0], a[1] or b[1]
    if k == "BinaryOperator":
        op = n["opcode"]
        a, b = info(sub[0]), info(sub[1])
        if op in ("<<", ">>"):
            left = sub[0]
            while left["kind"] in PASS | {"ImplicitCastExpr"} and left.get("inner"):
                left = left["inner"][0]
            return a[0] and typ(left) != "unsigned char", a[1]
        if op in ("+", "*", "/", "%", "|", "^"):
            return a[0] or b[0], a[1] or b[1]
        if op == "-":
            return a[0] or b[0], True
        if op == "&":
            return a[0] or b[0], a[1] and b[1]
        return False, False
    if k == "IntegerLiteral":
        return typ(n) in UNSIGNED, False
    if k == "CharacterLiteral":
        return False, False
    return leaf(n)


def leaf(n):
    u = typ(n) in UNSIGNED
    return u, not u


def seen(loc, state):
    for part in (loc.get("spellingLoc"), loc.get("expansionLoc"), loc):
        if part:
            state["line"] = part.get("line", state["line"])
            state["file"] = part.get("file", state["file"])


def walk(n, state, found):
    # clang leaves out a line or file that is the same as in the last
    # location it printed
    r = n.get("range", {})
    seen(n.get("loc", {}), state)
    seen(r.get("begin", {}), state)
    line = state["line"]
    seen(r.get("end", {}), state)
    if n.get("kind") == "BinaryOperator" and typ(n["inner"][0]) and "*" not in typ(n["inner"][0]):
        op = n["opcode"]
        a, b = info(n["inner"][0]), info(n["inner"][1])
        if op in ("<", ">", "<=", ">=", "/", "%") and (a[0] or b[0]) and (a[1] or b[1]) or op == ">>" and a[0] and a[1]:
            found.add((state["file"], line, op))
    if n.get("kind") == "CompoundAssignOperator" and n["opcode"] in ("/=", "%=", ">>="):
        a, b = info(n["inner"][0]), info(n["inner"][1])
        if (a[0] or b[0]) and (a[1] or b[1]) and n["opcode"] != ">>=":
            found.add((state["file"], line, n["opcode"]))
    for c in n.get("inner", []):
        if c:
            walk(c, state, found)


bad = 0
for path in sys.argv[1:]:
    out = subprocess.run(["clang", "-std=c89", "-w", "-Idata", "-Igame", "-Ibuild", "-fsyntax-only", "-Xclang",
                          "-ast-dump=json", path], capture_output=True, text=True)
    if out.returncode:
        sys.exit("signcheck.py: clang failed on %s\n%s" % (path, out.stderr))
    found = set()
    walk(json.loads(out.stdout), {"line": 0, "file": path}, found)
    text = open(path).read().split("\n")
    for f, line, op in sorted(found):
        if f == path:
            bad += 1
            print("%s:%d: %s mixes signed and unsigned: %s" % (f, line, op, text[line - 1].strip()))
print("signcheck: %d files, %d problems" % (len(sys.argv) - 1, bad))
sys.exit(bad != 0)
