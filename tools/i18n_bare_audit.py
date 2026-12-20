#!/usr/bin/env python3
"""Find UI text that TR() never sees because it was concatenated, not wrapped.

The coverage checker can only grade keys that already sit inside a TR()/TRA()/TRF()
call, so `s1 = ", and mults Amp. by x" + N2S(...)` is invisible to it and ships in
English. This lists prose-looking literals that no TR() opens, restricted to the
region of main.cpp where the UI is drawn.

Expect false positives: name arrays declared here are wrapped at the display site,
and tooltip ids / file names are not text. Judge each hit; a genuine one becomes
TRA("...") or, when it also carries values, TRF("...%s...", x.c_str()).
"""
import re
import sys

SRC = sys.argv[1] if len(sys.argv) > 1 else r"F:\Project_Simulation\main.cpp"
LO, HI = (int(a) for a in sys.argv[2:4]) if len(sys.argv) > 3 else (6000, 10800)

WRAP = re.compile(r"\bTR[AF]?\s*\($")
LIT = re.compile(r'"((?:[^"\\]|\\.)*)"')
# lines that build a string for something other than the screen
NON_UI = re.compile(r"<<|fputs|fprintf|strcmp|substr|rfind|find\(|==|!=")

hits = []
for ln, line in enumerate(open(SRC, encoding="utf-8", newline="").read().split("\n"), 1):
    if not LO <= ln <= HI or line.lstrip().startswith("//"):
        continue
    for m in LIT.finditer(line):
        body, head = m.group(1), line[:m.start()]
        plain = re.sub(r"\\.", "", body)
        if WRAP.search(head) or "##" in plain or NON_UI.search(head):
            continue
        if len(re.findall(r"[A-Za-z]{2,}", plain)) < 2 or not re.search(r"[a-z]{3}", plain):
            continue
        hits.append((ln, body, head.strip()[:64]))

seen = set()
for ln, body, head in hits:
    if body[:50] in seen:
        continue
    seen.add(body[:50])
    print("%5d | %-44s | %s" % (ln, body[:44], head))
print("%d unique of %d raw" % (len(seen), len(hits)))
