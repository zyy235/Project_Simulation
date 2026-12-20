#!/usr/bin/env python3
"""TODO 31: a French screen must use the French acronym, not the English one.

src/i18n/lang_fr.cpp registers the mapping as glossary terms ({"SL","NS"}, {"AP","PA"},
...). Terms only reach a string that has no exact sentence row, because i18n.cpp returns
a filed sentence verbatim (src/i18n/i18n.cpp translate()). So the several hundred
hand-written French rows are where the English symbol actually survived: "Niveau de
Simulation (SL)", "log10(AP)", "Requiert SL >= %s".

This scanner re-derives the mapping from the term rows and grades the French sentence
arrays against it. Chinese and Japanese are exempt, which is the TODO's own exception --
their scripts cannot produce a Latin initialism, and the symbols double as formula
notation shared with the English screen.

Two boundary rules keep the rename from eating identifiers:
  * a token touching an upper-case letter or a digit on either side is not the acronym,
    so the upgrade ids SM3, BAU4 and "AP1 (10 Af)" stay as printed;
  * an article elision is rewritten with it ("d'AP" -> "de PA"), because the plain swap
    would leave "d'PA", which is not French.

The digit-suffixed ids of AUP are the exception, listed in ID_TOKENS: the French table
row for the cost formula already printed "PAU1 (matière)" before this rename, so under
the rule that an existing definition prevails, AUP1-4 follow the acronym and the gate
grades them too.

--self-test plants leaking rows, an exempt id, an id that must not be exempt and an
elision, and checks each decision.
"""
import re, sys

# The report prints French sentence text, and a cp936 console cannot encode an accented
# letter, so an untranslatable character would abort the gate instead of reporting the row.
for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(errors="replace")
    except (AttributeError, ValueError):
        pass

ROOT = r"F:\Project_Simulation"
TERMS = ROOT + r"\src\i18n\lang_fr.cpp"
SENTENCES = [ROOT + r"\src\i18n\lang_fr.cpp",
             ROOT + r"\src\i18n\lang_bulk.cpp", ROOT + r"\src\i18n\lang_ui_extra.cpp"]
FR_ARRAYS = {"fr_bulk", "fr_ui", "fr_ui2", "fr_ui3", "fr_sent"}
# Mapped acronyms whose digit-suffixed upgrade ids are renamed with them (see the header).
ID_TOKENS = {"AUP"}

hdr_re  = re.compile(r'static const\s+\w+\s+(\w+)\[\]\s*=\s*\{')
pair_re = re.compile(r'\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\}')


def read(path):
    return open(path, "r", encoding="utf-8", newline="").read()


def mapping():
    """English symbol -> French symbol, from the acronym rows of fr_terms."""
    src = read(TERMS)
    out = {}
    for en, fr in pair_re.findall(src):
        if re.fullmatch(r"[A-Z]{2,6}", en) and en != fr:
            out[en] = fr
    return out


def leaks(value, mapi):
    """French text that still carries an English acronym."""
    found = []
    for en in mapi:
        pat = re.compile(r"(?<![A-Z0-9])" + en + r"(?![A-Z0-9])")
        if en in ID_TOKENS:
            pat = re.compile(r"(?<![A-Z0-9])" + en + r"(?![A-Z])")
        if pat.search(value):
            found.append(en)
    return sorted(found)


def agreement(value, mapi):
    """French text whose article no longer fits the renamed symbol.

    The swap turns "d'AP" into "d'PA" if the elision is not rewritten with it, and
    "le BDW" into "le ODB", which is not French either: an elided article is required
    before a vowel-initial symbol and forbidden before a consonant-initial one. Both
    directions are graded, so a hand-written row cannot reintroduce the mistake.
    """
    cons = [s for s in mapi.values() if s[0] not in "AEIOUY"]
    vow  = [s for s in mapi.values() if s[0] in "AEIOUY"]
    bad = []
    if cons and re.search(r"(?<![A-Za-z0-9'])[dDlL]'(?=" + "|".join(cons) + r"(?![A-Za-z0-9]))",
                          value):
        bad.append("elided article before a consonant-initial symbol")
    for fr in vow:
        if re.search(r"(?<![A-Za-z0-9])(?:le|Le|de|De) " + fr + r"(?![A-Za-z0-9])", value):
            bad.append("unelided article before " + fr)
    return bad


def grade(mapi):
    bad = []
    rows = 0
    for path in SENTENCES:
        src = read(path)
        for m in hdr_re.finditer(src):
            if m.group(1) not in FR_ARRAYS:
                continue
            nxt = hdr_re.search(src, m.end())
            body = src[m.end(): nxt.start()] if nxt else src[m.end():]
            for p in pair_re.finditer(body):
                rows += 1
                hit = leaks(p.group(2), mapi)
                hit += agreement(p.group(2), mapi)
                if hit:
                    bad.append((path.rsplit("\\", 1)[-1], p.group(1), hit, p.group(2)))
    return rows, bad


MAP = mapping()

if "--self-test" in sys.argv:
    planted = [
        ('Niveau de Simulation (SL) est %s.', ["SL"]),        # a filed symbol, reported
        ('PAU4 (AP) = 2^exp', ["AP"]),                        # ditto, inside a bracket
        ("Achetez AP1 pour les Fragments.", []),              # an id, exempt
        ("Coût : %s AUP par 5 SL.", ["AUP", "SL"]),           # two symbols in one row
        ("Total AUP2+AUP3.", ["AUP"]),                        # an id form that is not exempt
        ("Total PAU2+PAU3.", []),                             # the French id
        ("k = [NDB^((10-x)/9)*FDB^((x-1)/9)]^e", []),         # the formula, renamed
        ("e = 0.1*BDIM + %s", ["BDIM"]),                      # the longest beta symbol first
        ("GIM = 10-logFP(log10(Prestiges)).", []),            # a renamed symbol inside a formula
        ("les gains de PA et d'Am", []),                      # already French
    ]
    ok = True
    for text, want in planted:
        got = leaks(text, MAP)
        if got != want:
            print("FAIL [acronym self-test]: %r expected %r, got %r" % (text, want, got))
            ok = False
    elision = re.compile(r"(?<![A-Z0-9])d'(AP)(?![A-Z0-9])")
    if not elision.search("Double le gain d'AP."):
        print("FAIL [acronym self-test]: the elided form is not found")
        ok = False
    if "d'AP3" in [m.group(0) for m in elision.finditer("multiplicateur d'AP3")]:
        print("FAIL [acronym self-test]: an id was matched as an elision")
        ok = False
    if not agreement("Double le gain d'PA.", MAP):
        print("FAIL [acronym self-test]: d'PA was accepted")
        ok = False
    if agreement("Double le gain de PA.", MAP):
        print("FAIL [acronym self-test]: the correct elision rewrite was flagged")
        ok = False
    if not agreement("et le ODB augmente.", MAP):
        print("FAIL [acronym self-test]: le ODB was accepted")
        ok = False
    if agreement("et l'ODB augmente.", MAP):
        print("FAIL [acronym self-test]: the correct vowel elision was flagged")
        ok = False
    sys.exit(0 if ok else 1)

if not MAP:
    print("FAIL [acronym]: no acronym rows found in lang_fr.cpp")
    sys.exit(1)

rows, bad = grade(MAP)
if bad:
    print("FAIL [acronym]: %d French row(s) still print an English acronym:" % len(bad))
    for f, key, hit, val in bad[:20]:
        print("        %s  %s  <- %s" % (f, ",".join(hit), val[:96]))
    print("    run the mapping through the French tables, or extend the acronym rows in")
    print("    src/i18n/lang_fr.cpp if a symbol really must stay English.")
    sys.exit(1)
print("PASS [acronym]: %d French rows, all %s rendered as %s"
      % (rows, "/".join(sorted(MAP)), "/".join(sorted(MAP.values()))))
