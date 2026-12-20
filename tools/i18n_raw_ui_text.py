#!/usr/bin/env python
"""Find UI text that reaches the screen without going through TR().

The other scanners grade the translation tables: they can only speak about
literals that were already wrapped. This one asks the opposite question - is
there a call that draws text whose argument is a plain English string? Such a
line is invisible to every table check and stays perfectly English in all four
languages, which is exactly the defect Task 2 was meant to end.

It is deliberately narrow: only calls that put their first argument on the
screen are graded, and only when the literal holds a real word (three letters
running, so `%s`, `-> ` and `x3` are scaffolding and stay out of the report).

    python tools/i18n_raw_ui_text.py            # report
    python tools/i18n_raw_ui_text.py --self-test  # prove it can see a leak
"""
import re
import sys

SRC = r"F:\Project_Simulation\main.cpp"

# ImGui's own text calls, plus the project's helpers that end up drawing the
# same text on a fitted-width line (they take a const char*, so a raw literal
# passed to one of them is just as untranslated as one passed to ImGui::Text).
DRAWERS = (
    "Text", "TextColored", "TextWrapped", "TextDisabled", "TextUnformatted",
    "BulletText", "SeparatorText", "Button", "ButtonWithHoverTooltip",
    "Checkbox", "RadioButton", "MenuItem", "LabelText", "OpenPopup",
    "TabItemButton", "BeginTooltip", "PushItemTooltip", "SetTooltip",
    "PlotLines", "ProgressBar",
)
# TTextColored is the themed wrapper of ImGui::TextColored (tech_document.txt (12/5c) item 6):
# it takes the color first and the format second, exactly like the call it replaces, so every
# argument slot of it needs the same grading.
HELPERS = ("LabelW", "FitLabel", "PLF_Button", "SameLineTextIfFits", "TTextColored")
CALL = re.compile(
    r"ImGui::(?P<imgui>%s)\s*\(|(?P<helper>%s)\s*\("
    % ("|".join(DRAWERS), "|".join(HELPERS))
)
# One string literal, allowing C's adjacent-string concatenation ("a" "b").
LIT = r'"(?:[^"\\]|\\.)*"'
# A single argument, written the way C allows: one literal, or several touching
# ones with only whitespace between them.
CONCAT = re.compile(r"%s(?:\s+%s)*" % (LIT, LIT))
WORD = re.compile(r"[A-Za-z]{3,}")

# Not UI prose. ImGui's own id/short-cut syntax, ellipsis, and the handful of
# strings whose letters are format scaffolding rather than words.
IGNORE = re.compile(r"^(#{1,3}|\.\.\.|…|\s*$)|^%s$" % "|".join(map(re.escape, [
    "%s", "%d", "%s%s", "OK?", "N/A", "n/a", "%s (%s)",
])))


def body(lit):
    """The visible text of a (possibly concatenated) literal argument."""
    parts = re.findall(LIT, lit)
    return "".join(p[1:-1] for p in parts)


def args(source, start):
    """The text of a call's argument list, following the line breaks it may span."""
    depth, out, i = 1, [], start
    while i < len(source) and depth:
        ch = source[i]
        if ch == '"':
            # a literal may contain a bracket (":)" ends the depth count early),
            # so jump over it whole rather than reading it character by character
            end = re.compile(r'"(?:[^"\\]|\\.)*"').search(source, i)
            if not end:
                break
            out.append(source[i:end.end()])
            i = end.end()
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                break
        out.append(ch)
        i += 1
    return "".join(out)


def leaks(source):
    """Every literal in a draw-call argument list that is neither a TR() key,
    an id token, nor pure format scaffolding."""
    out = []
    for m in CALL.finditer(source):
        n = source.count("\n", 0, m.start()) + 1
        blob = args(source, m.end())
        for lit in CONCAT.finditer(blob):
            # one argument may be written as several adjacent literals; CONCAT
            # has already swallowed them as a single match, so the next match is
            # the next argument.
            text = body(lit.group(0))
            if IGNORE.search(text) or not WORD.search(text):
                continue
            before = blob[max(0, lit.start() - 24):lit.start()]
            if re.search(r"\b(TR|TRA|TRF)\s*\(\s*$", before):
                continue  # this literal is a table key, the table scanners own it
            draw = "ImGui::" + m.group("imgui") if m.group("imgui") else m.group("helper")
            out.append((n, draw, text))
    return out


def main():
    if "--self-test" in sys.argv:
        probe = (
            'ImGui::Text("Matter decays over time");\n'      # must be reported
            'ImGui::TextColored(c, "Matter decays over time");\n'  # 2nd arg too
            'ImGui::Text("Ready :) more words");\n'          # bracket inside a literal
            'ImGui::TextColored(c, "%s", TR("Matter").c_str());\n'  # must not
            'ImGui::Text("##hiddenid");\n'                   # must not
            'ImGui::Text("%s/s");\n'                         # must not
            'TTextColored(c, "Matter decays over time");\n'  # themed wrapper, must be reported
            'TTextColored(c, "%s", TR("Matter").c_str());\n' # must not
            'LabelW("Auto buy matters now");\n'              # helper, must be reported
        )
        got = [t for _, _, t in leaks(probe)]
        want = ["Matter decays over time", "Matter decays over time",
                "Ready :) more words", "Matter decays over time", "Auto buy matters now"]
        if got != want:
            print("FAIL [raw-ui-text self-test]: planted leak not isolated, got %r" % (got,))
            return 1
        print("PASS [raw-ui-text self-test]: an unwrapped literal is reported "
              "in any argument slot; a TR() key / id token / unit-only string is not")
        return 0

    with open(SRC, encoding="utf-8", newline="") as fh:
        source = fh.read()
    found = leaks(source)
    calls = len(list(CALL.finditer(source)))
    for n, draw, text in found:
        print("LEAK  main.cpp:%d  %s(...)  \"%s\"  -- no TR() on the drawn literal"
              % (n, draw, text[:70]))
    if found:
        print("%d draw call(s) render a hardcoded English literal" % len(found))
        return 1
    print("PASS [raw_ui_text]: %d draw calls graded, none renders a literal that "
          "did not come from TR()/TRF()" % calls)
    return 0


if __name__ == "__main__":
    sys.exit(main())
