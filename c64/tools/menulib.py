#!/usr/bin/env python3
"""menulib.py OBJECT OUT_LIB - the functions of cc65's library that the
menu needs, and those that they need, in the segment MLIB instead of CODE.
Nothing that runs during a flight calls them, so they are loaded with the
menu (cfg/stuka64.cfg). Zero page and addresses stay in the C64's library."""
import os
import re
import subprocess
import sys

menu, out = (os.path.abspath(p) for p in sys.argv[1:3])
where = out + ".d"
os.makedirs(where, exist_ok=True)


def run(*a):
    return subprocess.run(a, cwd=where, capture_output=True, text=True, check=True).stdout


def names(what, files):
    """file -> the names it imports or exports"""
    found, now = {}, None
    for line in run("od65", "--dump-" + what, *files).split("\n"):
        m = re.match(r"(\S+\.o):$", line)
        if m:
            now = found.setdefault(m[1], [])
        m = re.match(r'\s+Name:\s+"(.*)"', line)
        if m:
            now.append(m[1])
    return found


# where ld65 finds it, too
lib = os.path.join(run("cl65", "--print-target-path").strip(), "..", "lib", "c64.lib")
modules = re.findall(r"^\s*(\S+\.o)\b", run("ar65", "t", lib), re.M)
run("ar65", "x", lib, *modules)
home = {n: f for f, ns in names("exports", modules).items() for n in ns}
needs = names("imports", modules)
todo, chosen = names("imports", [menu])[menu], set()
while todo:
    f = home.get(todo.pop())
    if f and f not in chosen and b"\4CODE" in open(os.path.join(where, f), "rb").read():
        sizes = dict(re.findall(r"^\s+(\w+):\s+(\d+)$", run("od65", "--dump-segsize", f), re.M))
        if int(sizes.get("CODE", 0)):
            if any(int(v) for k, v in sizes.items() if k != "CODE"):
                sys.exit("menulib.py: %s has more than code: %s" % (f, sizes))
            chosen.add(f)
            todo += needs.get(f, [])
moved = []
for f in sorted(chosen):
    b = open(os.path.join(where, f), "rb").read()
    if b.count(b"\4CODE") != 1:                 # the name in the object's table of strings
        sys.exit("menulib.py: %s: not one CODE" % f)
    moved.append("m_" + f)
    # a longer name would move everything behind it: four letters
    open(os.path.join(where, moved[-1]), "wb").write(b.replace(b"\4CODE", b"\4MLIB"))
if os.path.exists(out):
    os.remove(out)
run("ar65", "a", out, *moved)
print("menulib.py: " + " ".join(f[:-2] for f in sorted(chosen)))
