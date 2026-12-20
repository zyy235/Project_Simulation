#!/usr/bin/env python3
"""Find prose that is staged into a variable before reaching the screen.

i18n_bare_args.py looks inside the calls that draw text. It cannot see a literal
that is assigned to a std::string first and passed in later, which is how the
Beta Decay step lines and the drop formulas stayed English:

    s = "1. Matter/s is being multiplied by ";          // never translated
    formula = "Drop value = 20^(t-1) * ...";            // fed to _HoverTooltip

Report every multi-word literal assigned to a variable outside a TR/TRA/TRF call
and outside the save/load, font and path plumbing, which is the fourth shape a
translation pass misses. Exits non-zero when any is found.
"""
import io
import re
import sys

ASSIGN = re.compile(r'(?<![=!<>+\-*/%])(\w+)\s*=\s*"((?:[^"\\]|\\.)*)"')
PROSE = re.compile(r"[a-z] [a-z]")
SKIP_VAR_HINTS = ("path", "font", "file", "key_", "save", "k ", "id")
SKIP_TEXT_HINTS = ("##", ".png", ".ttf", ".otf", ".txt", ".ini", ".wav", "http",
                   "PROJECTSIM", "SDL", "OpenGL", "VK_")


def main(path="main.cpp"):
    src = io.open(path, encoding="utf-8", errors="replace").read()
    hits = []
    for n, line in enumerate(src.splitlines(), 1):
        if "TR(" in line or "TRA(" in line or "TRF(" in line:
            continue
        for m in ASSIGN.finditer(line):
            lit = m.group(2)
            if not PROSE.search(lit) or len(lit) < 8:
                continue
            if any(h in lit for h in SKIP_TEXT_HINTS):
                continue
            hits.append((n, m.group(1), lit))
    for n, var, lit in hits:
        print("STAGED  %-6d %-10s %r" % (n, var, lit))
    print("total %d staged prose literals" % len(hits))
    return 1 if hits else 0


sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "main.cpp"))
