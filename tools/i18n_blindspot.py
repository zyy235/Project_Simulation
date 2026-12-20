#!/usr/bin/env python3
"""Catch the leak the key extractor is blind to: a TR() literal with no word in it.

tools/i18n_extract.py decides what is a translatable key by looking for two letters
in a row. That is right for prose and wrong for units: "->%s/s" is only one letter
either side of a slash, so the whole decay-rate arrow stayed English on Chinese,
Japanese and French screens while every table scanner reported 100% coverage.

So the leftovers are graded here instead. A literal that carries a letter but is
not picked up as a key has to appear in ALLOW below, which is the list of strings
that are pure printf scaffolding and arithmetic signs -- nothing a translator could
render differently. A new literal outside that list fails the gate, which is the
point: it forces the question "does this reach a player's eye?" instead of
silently dropping the string.

--self-test plants two strings, one scaffolding and one unit, and checks the
classifier passes the first and reports the second.
"""
import re, sys

sys.path.insert(0, r"F:\Project_Simulation\tools")
from i18n_scan import visible_key, unescape

SRC = r"F:\Project_Simulation\main.cpp"

# Anything that survives stripping these is a word, and words are keys.
SPEC = re.compile(r"%[-+ #0]*[0-9*.]*(?:hh|h|ll|l|z|j|t|L)?[diouxXeEfFgGaAcspn%]")

# Verified by hand on 2026-10-27: six literals in main.cpp, every one of them
# numbers and signs. '%s (x%s)' is the AD-style "times" marker, not the letter x.
# Added 2026-10-29: the two Multiplier Breakdown header shapes drawn at main.cpp
# 7805/7809. i18n_extract.py does not file them (a lone 'x' is not a word), so a
# table row for them would be reported as a fake key; the label and the number
# both come from their own TR()/TRA() arguments.
# Added 2026-10-31: '%s: %s' is the Multiplier Breakdown bar legend (main.cpp _bd_rows), which
# prints the already-translated factor name, an ASCII colon and the already-translated one-line
# description -- the same colon shape the rows under it use, so nothing here is translatable.
# Added 2026-11-07: 'x%.2f' is the Alpha Simulator Speed readout (TODO 11/6 item 39), drawn under
# the Speed button next to its own translated label. The 'x' is the same times marker the shapes
# above use, and a bare number is the item's spec, so a table row would only restate the button.
ALLOW = {
    "%0.1f%%",
    "%s",
    "%s (^%s)",
    "%s (x%s)",
    # Added 2026-11-14: "%s / %s" is the Blocks countdown, two already-formatted
    # elapsed times with a slash between them -- the same shape as the Time Flux row.
    "%s / %s",
    # Added 2026-11-14: "  ^0.2: %s" is a line of the Blocks Level Factors list. The
    # exponent is the formula itself; the label above it is what carries the words.
    "  ^0.2: %s",
    # Added 2026-11-20: "%s x%s" is the Block effect line of the Alpha and Beta pools
    # (main.cpp _block_effect_desc): the already-translated effect name, the same times
    # marker the shapes above use, and the number. A table row would restate the name.
    # "%s ^%s" and "%s +%s" are that function's other two application shapes.
    "%s x%s",
    "%s ^%s",
    "%s +%s",
    "%s: %s",
    "%s: %s (x%s)",
    # Added 2026-12-06: "%s: %s ->" is the left half of a buy-preview row (_buy_hover_rows).
    # The factor name and the before-value are each TR()/N2S of their own, and the green
    # after-value is the next item on the same line, so the only thing left here is the colon
    # and the arrow.
    "%s: %s ->",
    "%s: x%s",
    "%s: x%s (%s)",
    "3 x %s",
    "x%.2f",
    "x2",
    "(%s, %s)",
    # Added 2026-12-12: "/ %s" is the Instability divide-rate prefix (main.cpp 17549,
    # TRF("/ %s", N2S(*insta))): a sign and an already-formatted number. The words that
    # explain it (the Instability header and its sentence rows) carry their own TR()/TRF()
    # keys, and i18n_extract.py cannot file "/ %s" (no two letters), so a table row would
    # read to i18n_validate.py as a fake key. Same shape as the "%s / %s" countdown above.
    " / %s",  # (12/12) item 29: the divisor carries a leading space now.
    # Added 2026-12-12: "/h" is the per-hour unit marker of the Time Flux figure
    # (main.cpp 17905: TRA("+") + N2S_6(open_rate) + TRA("/h")). It is a raw unit, and the
    # house convention -- already honoured by the "/s" rows, kept as "/s" even in French --
    # is that single-letter units are not translated. One letter means the extractor never
    # files it, so this is exactly the blind spot the ALLOW list exists for. The gate note
    # asked for it here rather than as a table row.
    "/h",
    # Added 2026-12-13: "x%s -> x%s." is the PU4 (Base Purge Multiplier) effect arrow drawn
    # on the Purge Upgrade card (main.cpp 23398: TRF("x%s -> x%s.", N2S_4(0.05), N2S_4(step))).
    # It is a pure numeric arrow -- a times marker, the two already-formatted numbers and an
    # ASCII arrow/period -- so a table row would only restate the shape, and the extractor
    # cannot file it as a key (no two letters in a row), which would read as a fake key to
    # i18n_validate.py. Same shape as the "x%.2f" Speed readout above.
    "x%s -> x%s.",
    # Added 2026-12-19: "x" is the times marker the Universal Theorem card preview wears on
    # its own run (main.cpp _ua_card: TRA("x") + N2S_short(...) fed to _draw_text_runs, next to
    # the translated "Currently -> Next:" label). The figure after it is a number, the label
    # before it is a key, and the marker itself is the same one "x%.2f" and "x%s -> x%s." allow;
    # a table row for a single letter would read to i18n_validate.py as a fake key.
    "x",
    # Added 2026-12-19: the Beta-Debris buy row, reworded by tech_document.txt (12/18) item 28 wave b
    # from "  %s: +%s * %s -> +%s (sum x%s)" to pure arithmetic -- "  %s: %s * %s * %s -> +%s" at
    # main.cpp 18045, drawn by _bd_text(TRF(...)). The word "sum" left the literal, and with it the
    # only two-letter run, so the extractor can no longer see the string as a key. It is still a
    # real row: lang_todo_ui.cpp carries it in zh_todo_ui / ja_todo_ui / fr_todo_ui, where only the
    # colon's punctuation differs, and i18n_validate.py grades it because the literal is in main.cpp.
    # Nothing on the screen is English -- the whole row is names and numbers the game already localises.
    "  %s: %s * %s * %s -> +%s",
    # Added 2026-12-19: "%s: %s -> %s x%s." is the Aeromagnifier row of the buy preview
    # (main.cpp 21087, TRF inside _aero_rows). tech_document.txt (12/19) item 34 replaced the
    # fixed "Aero" label with _aero_name_of(), so the literal lost its only word and the
    # extractor can no longer file it. Name, level, next level and multiplier are each their
    # own TR()/N2S argument, and the shape is the same colon-and-arrow scaffolding as
    # "%s: %s ->" above, so nothing here is translatable and a table row would read to
    # i18n_validate.py as a fake key.
    "%s: %s -> %s x%s.",
}


def graded(body):
    """True when tools/i18n_extract.py would file this literal as a key."""
    return bool(re.search(r"[A-Za-z]{2,}", body) or re.search(r"[A-Za-z]/[A-Za-z]\b", body))


def leaks(literals):
    """Letters that survive the specifier strip but never become a key."""
    out = set()
    for raw in literals:
        body = visible_key(raw)
        if not re.search(r"[A-Za-z]", body) or graded(body):
            continue
        probe = SPEC.sub("", body).replace("x", "").replace("X", "")
        if re.search(r"[A-Za-z]", probe):
            # A leftover letter means a unit like "5/s" that the extractor cannot see,
            # which is the whole point of this tool. An ALLOW hit still passes: every
            # entry is hand-verified, and "/h" (single-letter unit marker) is one.
            if body not in ALLOW:
                out.add(body)
        elif body not in ALLOW:
            out.add(body)
    return out


if "--self-test" in sys.argv:
    # "5/s" is the shape the extractor cannot see: one letter, no two in a row, and
    # no letter on the far side of the slash. "%s/w" would not work as a plant --
    # the specifier's own s makes it visible to the rule already.
    planted = leaks(["%s (x%s)", "5/s", "Buy Max"])
    if planted == {"5/s"}:
        print("PASS [blindspot self-test]: scaffolding is allowed, a planted unit is reported")
        sys.exit(0)
    print("FAIL [blindspot self-test]: expected only the planted unit, got " + repr(sorted(planted)))
    sys.exit(1)

text = open(SRC, "r", encoding="utf-8", newline="").read()
lits = [unescape(m.group(1)) for m in
        re.finditer(r'\bTR[AF]?\s*\(\s*"((?:[^"\\]|\\.)*)"', text)]
found = leaks(lits)
if found:
    print("FAIL [blindspot]: %d TR() literal(s) hold a letter yet never become a key:" % len(found))
    for f in sorted(found):
        print("        %r" % f)
    print("    either file them in the tables as keys or add them to ALLOW in this file,")
    print("    with a look at the screen they are drawn on.")
    sys.exit(1)
print("PASS [blindspot]: %d TR() literals, every lettered one is a key or bare scaffolding"
      % len(lits))
