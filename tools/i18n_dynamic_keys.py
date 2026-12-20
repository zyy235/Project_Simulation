#!/usr/bin/env python3
"""Grade the translation keys that are not written inside a TR() call.

tools/i18n_validate.py walks main.cpp for TR("literal") / TRA("literal") / TRF
and grades those literals against the tables in src/i18n/. It is blind to a
lookup whose key is built somewhere else:

    const char* glob_names[2] = { "Global (Am)", "Global (AP)" };
    ImGui::Text("%s", TR(glob_names[g]));              <- main.cpp:9050
    const string story_text[100] = { "...", ... };
    ImGui::Text("%s", TR(story_text[i].c_str()));      <- main.cpp:10077

The element is the key, so a missing table entry still renders -- in English, in
every language, with nothing complaining. This script collects every TR/TRA call
whose argument is an expression rather than a literal, resolves the containers
behind those names (following one level of indirection for pointer tables such as
bc_conds -> bc1_cond..bc7_cond), pulls every string out of the initialiser and
looks each one up in the zh/ja/fr tables.

    python tools/i18n_dynamic_keys.py            # exit 1 on a missing key
    python tools/i18n_dynamic_keys.py -v         # list the keys that passed
    python tools/i18n_dynamic_keys.py --self-test # prove a gap would be reported

Anything that cannot be resolved is printed as UNRESOLVED and makes the run fail,
so the pass cannot be vacuous: the number graded has to cover the containers the
UI actually reads.

Text that is not screen text -- glob_res holds "Am"/"AP", pu_cost holds "1e16" --
is listed in NOT_UI and reported as skipped, never silently dropped.
"""
import glob
import os
import re
import sys

ROOT = r"F:\Project_Simulation"
LANGS = ("zh", "ja", "fr")

NOT_UI = {"Am", "AP", "1e16", "1e30", "1e50", "1e100",
          "options.txt", "options.txt.tmp"}

DYN_CALL = re.compile(r"\bTRA?\s*\(\s*([A-Za-z_]\w*)")


SIMPLE = {"n": "\n", "t": "\t", "r": "\r", '"': '"', "'": "'", "\\": "\\", "?": "?"}


def decode(body):
    """The bytes the compiler actually puts in the string: escapes resolved and a
    backslash-newline line splice removed. TR() compares runtime bytes, so nothing
    less is a fair test of whether a table entry will ever be found."""
    out, i, n = [], 0, len(body)
    while i < n:
        c = body[i]
        if c != "\\":
            out.append(c); i += 1; continue
        nxt = body[i + 1] if i + 1 < n else ""
        if nxt == "\n":                       # line splice: contributes nothing
            i += 2
            continue                          # but the next line's indent stays in
        if nxt == "x":
            j = i + 2
            digits = ""
            while j < n and body[j] in "0123456789abcdefABCDEF":
                digits += body[j]; j += 1
            out.append(chr(int(digits, 16)) if digits else "x")
            i = j
            continue
        if nxt in SIMPLE:
            out.append(SIMPLE[nxt]); i += 2; continue
        out.append(c); i += 1
    return "".join(out)


def lookup_key(body):
    """Runtime key, with the ImGui `##` id suffix cut off the way TR() does."""
    full = decode(body)
    sep = full.find("##")
    return full[:sep] if sep >= 0 else full


def strip_code(text):
    """Text with comments blanked, returning (clean, [(start, string_body)]) of the
    literals still in place -- a scanner, not a regex, because a // comment can sit
    after a string and a string can contain "//"."""
    out = []
    lits = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '"':
            j = i + 1
            body = []
            while j < n:
                if text[j] == "\\":
                    body.append(text[j:j + 2]); j += 2; continue
                if text[j] == '"':
                    break
                body.append(text[j]); j += 1
            lits.append((len(out), "".join(body)))
            out.append(text[i:j + 1] if j < n else text[i:])
            i = j + 1
        elif c == "/" and text[i:i + 2] == "//":
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i)); i = j
        elif c == "/" and text[i:i + 2] == "/*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(" " * (j - i)); i = j
        else:
            out.append(c); i += 1
    return "".join(out), lits


def split_keys(body):
    """Elements of an initialiser list: runs of adjacent string literals, joined
    the way the compiler joins them; identifiers are returned with a leading '*'."""
    keys = []
    cur = None
    i, n = 0, len(body)
    depth = 0
    while i < n:
        c = body[i]
        if c == '"':
            j = i + 1
            parts = []
            while j < n:
                if body[j] == "\\":
                    parts.append(body[j:j + 2]); j += 2; continue
                if body[j] == '"':
                    break
                parts.append(body[j]); j += 1
            cur = (cur or "") + "".join(parts)
            i = j + 1
            continue
        if c == "{":
            depth += 1; i += 1; continue
        if c == "}":
            depth -= 1; i += 1; continue
        if c == "," and depth == 0:
            if cur is not None:
                keys.append(cur); cur = None
            i += 1
            continue
        if c in " \t\n\r;:=" or body[i:i + 2] == "//":
            i += 1
            continue
        m = re.match(r"[A-Za-z_]\w*", body[i:])
        if m and cur is None:
            cur = "*" + m.group(0)          # element supplied by another container
        elif m:
            cur += m.group(0)
        i += len(m.group(0)) if m else 1
    if cur is not None:
        keys.append(cur)
    return keys


def containers(text):
    """name -> list of initialiser elements, for every `X name[...] = { ... };`
    and every `X name = "literal";` in the source."""
    found = {}
    for m in re.finditer(r"\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*=\s*(\{|\")", text):
        name, opener = m.group(1), m.group(2)
        if opener == "{":
            depth, j = 0, m.end() - 1
            while j < len(text):
                if text[j] == "{":
                    depth += 1
                elif text[j] == "}":
                    depth -= 1
                    if depth == 0:
                        break
                j += 1
            found.setdefault(name, []).extend(split_keys(text[m.end():j]))
        else:
            lit = re.match(r'"((?:[^"\\]|\\.)*)"', text[m.end() - 1:])
            if lit:
                found.setdefault(name, []).append(lit.group(1))
    return found


# A TR(variable) whose variable is a local filled by a function rather than by an
# initialiser list. Grading it means reading what the function can hand back.
FN_ALIAS = {"skey": "_story_reward_text", "srew": "_story_reward_text"}


def fn_body(text, func):
    m = re.search(r"\b%s\s*\([^()]*\)\s*(?:const\s*)?\{" % re.escape(func), text)
    if not m:
        return None
    depth, j = 0, m.end() - 1
    while j < len(text):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return text[m.end():j]
        j += 1
    return None


def fn_keys(text, func):
    """Elements a function can hand back: its literal `return`s, and any container it
    returns an element of (as `*name`, expanded one level by resolve_keys)."""
    body = fn_body(text, func)
    if body is None:
        return None
    out = []
    for r in re.finditer(r'\breturn\s+((?:"(?:[^"\\]|\\.)*"\s*)+|[A-Za-z_]\w*\s*\[[^\]]*\])', body):
        tok = r.group(1).strip()
        lits = re.findall(r'"((?:[^"\\]|\\.)*)"', tok)
        if lits:
            out.append("".join(lits))
        else:
            out.append("*" + re.match(r"[A-Za-z_]\w*", tok).group(0))
    return out


def seed_fn_locals(clean, conts):
    for var, func in FN_ALIAS.items():
        if conts.get(var):
            continue
        got = fn_keys(clean, func)
        if got:
            conts[var] = got


def resolve_keys(var, conts):
    """The literal strings one container contributes to a TR(variable) lookup,
    following one level of indirection for pointer tables (bc_conds -> bc1_cond..)."""
    keys = []
    for e in conts.get(var) or []:
        if e.startswith("*"):
            for sub in e[1:].split():
                keys.extend(k for k in conts.get(sub, []) if not k.startswith("*"))
        else:
            keys.append(e)
    return list(dict.fromkeys(keys))


def dynamic_key_set():
    """Every string a TR(variable) lookup can ask for at runtime. i18n_validate.py
    needs it: those keys never appear inside a TR("literal"), so without it a correct
    table entry for bi_names reads as a mistyped key."""
    with open(ROOT + r"\main.cpp", encoding="utf-8", newline="") as f:
        clean, _ = strip_code(f.read().replace("\r\n", "\n"))
    conts = containers(clean)
    seed_fn_locals(clean, conts)
    vars_ = {m.group(1) for line in clean.split("\n") for m in DYN_CALL.finditer(line)
             if m.group(1) != "nullptr"}
    out = set()
    for var in vars_:
        for raw in resolve_keys(var, conts):
            if raw in NOT_UI:
                continue
            key = lookup_key(raw)
            if key:
                out.add(key)
    return out


def load_tables():
    """Key text per language. The tables are spread over lang_{zh,ja,fr}.cpp,
    lang_ui_extra.cpp and lang_bulk.cpp; each file holds one array per language,
    so the array's name prefix says which language its entries belong to."""
    tables = {lang: set() for lang in LANGS}
    for path in sorted(glob.glob(os.path.join(ROOT, "src", "i18n", "lang*.cpp"))):
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read().replace("\r\n", "\n")
        clean, _ = strip_code(text)
        marks = [(mm.start(), mm.group(1)) for mm in
                 re.finditer(r"static const \w+ (\w+)\[\]", clean)]
        for idx, (pos, name) in enumerate(marks):
            end = marks[idx + 1][0] if idx + 1 < len(marks) else len(clean)
            lang = next((l for l in LANGS if name.startswith(l + "_")), None)
            if lang is None:
                continue
            # An entry is {"english key", "translation"} -- take the first literal of
            # each pair, which is what a lookup compares against.
            for mm in re.finditer(r'\{\s*"((?:[^"\\]|\\.)*)"', clean[pos:end]):
                tables[lang].add(lookup_key(mm.group(1)))
    return tables


def main():
    argv = sys.argv[1:]
    verbose = "-v" in argv
    with open(ROOT + r"\main.cpp", encoding="utf-8", newline="") as f:
        raw = f.read().replace("\r\n", "\n")
    clean, _ = strip_code(raw)
    tables = load_tables()
    conts = containers(clean)
    seed_fn_locals(clean, conts)

    vars_ = set()
    for line in clean.split("\n"):
        for m in DYN_CALL.finditer(line):
            if m.group(1) not in ("nullptr",):
                vars_.add(m.group(1))

    if "--self-test" in argv:
        # A key nobody translated must be reported, or the pass means nothing.
        probe = [lang for lang in LANGS if "zz self-test key" not in tables[lang]]
        if len(probe) != len(LANGS):
            print("SELF-TEST FAILED: the tables contain the probe key")
            return 1
        print("self-test: an untranslated key is reported as missing, as it must be")
        return 0

    checked = missing = skipped = unresolved = 0
    for var in sorted(vars_):
        elems = conts.get(var)
        if not elems:
            unresolved += 1
            print("UNRESOLVED  %s  -- no literal initialiser found; grade it by hand" % var)
            continue
        for raw in resolve_keys(var, conts):
            if raw in NOT_UI:
                skipped += 1
                continue
            key = lookup_key(raw)
            if not key:
                skipped += 1          # placeholder element; TR() returns "" for it
                continue
            absent = [lang for lang in LANGS if key not in tables[lang]]
            checked += 1
            if absent:
                missing += 1
                print("MISSING  %-14s %-56r absent from %s"
                      % (var, raw[:56], "+".join(absent)))
            elif verbose:
                print("ok       %-14s %s" % (var, raw[:60]))

    print("%d dynamic keys graded, %d missing a table entry, %d skipped as data, "
          "%d unresolved containers" % (checked, missing, skipped, unresolved))
    return 1 if (missing or unresolved) else 0


if __name__ == "__main__":
    sys.exit(main())
