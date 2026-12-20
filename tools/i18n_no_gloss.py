#!/usr/bin/env python3
# tools/i18n_no_gloss.py -- TODO.txt (12/12) item 57.
#
#   "Remove ALL the English Translations present in brackets in other languages,
#    like: 进入虚幻界 (Imagination Realm)。 -> 进入虚幻界。"
#
# The runtime side of that is src/i18n/i18n.cpp, which used to append "(English)" after
# every glossary substitution; tools/noun_probe.cpp grades the rendered strings. This
# scanner grades the other half: the hand-written brackets inside the sentence tables,
# which a filed row returns verbatim and no renderer check can re-derive.
#
# A bracket counts as a gloss only when a CJK character stands immediately in front of
# it, because every key is English -- so a match is inside a translated value by
# construction. Formula fragments are not glosses and are allowed on purpose.
#
# Build/run from tools/check_i18n_all.sh. Exit 0 clean, 1 with findings.
import io
import re
import sys
import os

CJK = "".join([
    "\u3040-\u30ff",        # hiragana + katakana
    "\u31f0-\u31ff",        # katakana ext
    "\u3400-\u9fff",        # ideographs
    "\uff66-\uff9d",        # half-width katakana
])
GLOSS = r"[A-Za-z][A-Za-z0-9 .,&'\-]{0,40}?"

# Not English glosses of the word in front of them: (x) / (x-1) / (M) are formula
# fragments and (TA1-TI8) an id range, all of which the English key carries too.
ALLOW = {"x", "x-1", "x-2", "M", "TA1-TI8", "lv-10", "ME/100"}
# （AU10） and （PP3） are designations, not translations -- but the digit has to be
# there, because （AUP） is "Alpha Upgrades" spelled out in English.
IDPAT = r"^[A-Z]{1,4}[0-9]{1,3}$"

PAT_SP = re.compile("([" + CJK + "]) \\((" + GLOSS + ")\\)")
PAT_NO = re.compile("([" + CJK + "])\\((" + GLOSS + ")\\)")
PAT_FW = re.compile("\uff08(" + GLOSS + ")\uff09")

TABLES = ["lang_bulk.cpp", "lang_ui_extra.cpp", "lang_todo_ui.cpp", "lang_todo_ach.cpp",
          "lang_todo_early.cpp", "lang_todo_late.cpp", "lang_zh.cpp", "lang_ja.cpp", "lang_fr.cpp"]

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
found = 0
for name in TABLES:
    path = os.path.join(root, "src", "i18n", name)
    if not os.path.exists(path):
        continue
    for n, ln in enumerate(io.open(path, encoding="utf-8", newline="").read().split("\n"), 1):
        s = ln.lstrip()
        if s.startswith("//") or s.startswith("*") or s.startswith("/*"):
            continue                       # the design notes may quote the old rule
        for m in PAT_SP.finditer(ln):
            if m.group(2) not in ALLOW:
                print("GLOSS %s:%d  %s" % (name, n, m.group(0)))
                found += 1
        for m in PAT_NO.finditer(ln):
            if m.group(2) not in ALLOW:
                print("GLOSS %s:%d  %s" % (name, n, m.group(0)))
                found += 1
        for m in PAT_FW.finditer(ln):
            if m.group(1) not in ALLOW and not re.match(IDPAT, m.group(1)):
                print("GLOSS %s:%d  %s" % (name, n, m.group(0)))
                found += 1

# Third class, and the one the CJK rule cannot see: the gloss stands after Latin letters, so
# "Matière Beta (Beta Matter)" looks like ordinary French to every pattern keyed on a kana or
# ideograph. The glossary says which English words the language has its own form of, so a
# value that still carries " (Term)" is repeating the translation it already made.
PAIR = re.compile(r'\{"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"')
terms = set()
for gl in ["lang_zh.cpp", "lang_ja.cpp", "lang_fr.cpp"]:
    gp = os.path.join(root, "src", "i18n", gl)
    if not os.path.exists(gp):
        continue
    g = io.open(gp, encoding="utf-8", newline="").read()
    a = g.find("_terms[]")
    if a < 0:
        continue
    for m in PAIR.finditer(g[a:g.find("};", a)]):
        if m.group(1) != m.group(2):
            terms.add(m.group(1))

for name in TABLES:
    path = os.path.join(root, "src", "i18n", name)
    if not os.path.exists(path):
        continue
    for n, ln in enumerate(io.open(path, encoding="utf-8", newline="").read().split("\n"), 1):
        if ln.lstrip().startswith("//"):
            continue
        for m in PAIR.finditer(ln):
            for t in terms:
                if " (" + t + ")" in m.group(2) or "\uff08" + t + "\uff09" in m.group(2):
                    print("TERMGLOSS %s:%d  (%s)" % (name, n, t))
                    found += 1
                    break

# The renderer is the other half of the promise: if annotate_terms ever appends the
# bracket again, every annotated key would print it.
ip = os.path.join(root, "src", "i18n", "i18n.cpp")
if os.path.exists(ip):
    body = io.open(ip, encoding="utf-8", newline="").read()
    i = body.find("std::string annotate_terms")
    j = body.find("std::string translate", i)
    seg = body[i:j]
    k = seg.find("*/", seg.find("/*"))          # skip the function's own doc comment
    code = seg[k + 2:] if k >= 0 else seg
    if 'out += " ("' in code:
        print("ANNOTATE i18n.cpp annotate_terms appends an English bracket again")
        found += 1

if found:
    print("FAIL [nogloss]: %d bracketed English translation(s) remain" % found)
    sys.exit(1)
print("PASS [nogloss]: no bracketed English original left in any non-English table")
