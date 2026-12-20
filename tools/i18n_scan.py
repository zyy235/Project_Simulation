#!/usr/bin/env python3
"""Shared walk over main.cpp's TR()/TRA()/TRF() call sites.

Both tools that police the translation tables need to know, for a given literal,
whether the translated string ends up as a printf format string or only as an
argument to one. clang cannot tell us: -Wformat-security fires only when a
non-literal format has no arguments. So the answer comes from the parentheses.
"""
import re, sys

SRC = r"F:\Project_Simulation\main.cpp"

# one printf specifier at the current position; "%%" never matches, so it stays a literal
SPECS = re.compile(r"%[-+ #0]*[0-9]*(?:\.[0-9]+)?[hlzjtL]*[diuoxXfFeEgGaAcspn]")
# TR("...") / TRA("...") / TRF("...") with the literal straight after the paren.
# Group 2 is the paren, so callers can walk the real call and not a parenthesis in the label.
TR_CALL = re.compile(r'\b(TR[AF]?)\s*(\()\s*"((?:[^"\\]|\\.)*)"')

_ESCAPES = {"n": "\n", "t": "\t", "r": "\r", '"': '"', "\\": "\\"}


def unescape(raw):
    out, i = [], 0
    while i < len(raw):
        if raw[i] == "\\" and i + 1 < len(raw):
            nxt = raw[i + 1]
            if nxt == "\n" or (nxt == "\r" and i + 2 < len(raw) and raw[i + 2] == "\n"):
                # A backslash immediately followed by a newline is a line splice:
                # translation deletes both characters and keeps what follows, so the
                # continuation line's indentation stays inside the string. Emitting a
                # newline here instead gave every wrapped literal in main.cpp one LF
                # too many -- and a table key with an extra LF is unreachable, because
                # i18n matches runtime bytes. main.cpp is stored with CRLF endings, so
                # the splice can be "\\\r\n" as well; both splices delete everything up
                # to and including the LF, otherwise the story literals were filed with
                # a stray CR+LF and every hand-written table row for them looked dead.
                i += 3 if nxt == "\r" else 2
                continue
            out.append(_ESCAPES.get(nxt, nxt))
            i += 2
        else:
            out.append(raw[i])
            i += 1
    return "".join(out)


def read_src():
    return open(SRC, "r", encoding="utf-8", newline="").read()


def skip_string(text, i):
    """`text[i]` is an opening quote; return the index just past the closing one."""
    i += 1
    while i < len(text) and text[i] != '"':
        i += 2 if text[i] == "\\" else 1
    return i + 1


def close_paren(text, open_at):
    """Index of the ')' that closes the '(' at `open_at`, or None if a line ends first."""
    depth, i = 0, open_at
    while i < len(text):
        c = text[i]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return i
        elif c == '"':
            i = skip_string(text, i)
            continue
        elif c == "\n":
            return None
        i += 1
    return None


def enclosing_call_end(text, i):
    """Index of the ')' that ends the call `i` is an argument of, or None.

    Starts one level inside that call, so `i` is just past its argument's own ')'.
    A ';' at that level means the TR was not an argument of a call at all.
    """
    depth, k = 1, i
    while k < len(text):
        c = text[k]
        if c == ";":
            if depth == 1:
                return None
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return k
        elif c == '"':
            k = skip_string(text, k)
            continue
        k += 1
    return None


# Which argument of each ImGui text call is the format (imgui.h IM_FMTARGS). TextColored
# and LabelText take a colour or a label first, so a TR() in the first position there is
# not a format string at all.
FORMAT_ARG = {
    "Text": 1, "TextDisabled": 1, "TextWrapped": 1, "BulletText": 1,
    "SetTooltip": 1, "SetItemTooltip": 1, "LogText": 1, "DebugLog": 1,
    "TextColored": 2, "TTextColored": 2, "LabelText": 2, "TreeNode": 2, "TreeNodeEx": 3,
}

NAME_BEFORE_PAREN = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)\s*$")


def enclosing_call(text, i):
    """(index of the '(' of the call whose argument list contains `i`, its function name)."""
    depth, k = 0, i - 1
    while k >= 0:
        c = text[k]
        if c == ")":
            depth += 1
        elif c == "(":
            if depth == 0:
                m = NAME_BEFORE_PAREN.search(text, 0, k)
                return k, (m.group(1) if m else None)
            depth -= 1
        elif c == '"':                       # walk backwards over a string literal
            k -= 1
            while k >= 0 and text[k] != '"':
                k -= 2 if k > 0 and text[k - 1] == "\\" else 1
        k -= 1
    return None, None


def argument_index(text, open_at, i):
    """1-based position of the argument that contains index `i` of the call at `open_at`."""
    depth, n, p = 0, 1, open_at + 1
    while p < i:
        c = text[p]
        if c == ",":
            if depth == 0:
                n += 1
        elif c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        elif c == '"':
            p = skip_string(text, p)
            continue
        p += 1
    return n


def format_arguments_span(text, open_at):
    """(TR's ')', enclosing call's ')') when the TR literal is formatted with arguments.

    `open_at` is the index of the TR's own '(' -- it comes from the TR_CALL match,
    because a label may contain parentheses of its own. `Text("%s", TR(k))` has no
    comma at the enclosing level, so it is None; `Text(TR(k), a, b)` is there for the
    translation to be the format string -- the only reason the compiler cannot check
    it against a, b is that it is not a literal.
    """
    close = close_paren(text, open_at)
    if close is None:
        return None
    call_open, name = enclosing_call(text, open_at)
    if call_open is None:
        return None
    # Only a call imgui.h annotates with IM_FMTARGS formats its arguments. Button's label
    # is followed by a size, not by format arguments, and guessing "first argument" for an
    # unknown name turns every Button(TR(x), ImVec2(...)) into a false positive.
    if FORMAT_ARG.get(name) != argument_index(text, call_open, open_at):
        return None
    end = enclosing_call_end(text, close + 1)
    if end is None:
        return None
    depth, i = 1, close + 1
    while i < end:
        c = text[i]
        if c == "," and depth == 1:
            return close, end
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif c == '"':
            i = skip_string(text, i)
            continue
        i += 1
    return None


def formats_arguments(text, open_at):
    return format_arguments_span(text, open_at) is not None


def spec_list(text):
    """printf specifiers in order, skipping escaped percents."""
    out, i = [], 0
    while i < len(text):
        if text[i] != "%":
            i += 1
        elif text[i + 1:i + 2] == "%":
            i += 2
        else:
            m = SPECS.match(text, i)
            if not m:
                i += 1
                continue
            out.append(m.group(0))
            i = m.end()
    return out


def visible_key(body):
    """What TR() actually translates: the part before the ImGui "##" id marker."""
    return body.split("##", 1)[0]


def stray_percents(text):
    """Pieces of `text` where a % is neither "%%" nor the head of a specifier.

    In a format string that is undefined behaviour: French writes "50 %", which reads
    as the `% d` conversion and consumes an argument the call site never passed.
    """
    out, i = [], 0
    while i < len(text):
        if text[i] != "%":
            i += 1
        elif text[i + 1:i + 2] == "%":
            i += 2
        else:
            m = SPECS.match(text, i)
            if m:
                i = m.end()
                continue
            out.append(text[max(0, i - 14):i + 14])
            i += 1
    return out


# A wrong verdict here quietly turns off the specifier policing in i18n_validate.py, so
# the walk is checked on synthetic sites before anything reads the real file.
# (source, expected verdict, what it is guarding)
CASES = [
    ('ImGui::Text("%s", TR("Cost: %s"));', False, "translation used as an argument"),
    ("ImGui::Text(TR(\"Cost: %s\"), N2S(x).c_str());", True, "translation used as the format"),
    ('ImGui::Text(TR("Amp (raw) %s -> %s"), a, b);', True, "parentheses inside the label"),
    ('ImGui::Text("%s", TR("x%s (y)"));', False, "parentheses inside an argument-position label"),
    ('ImGui::TextDisabled(TR("x%s"), f("%s", v));', True, "parentheses inside the arguments"),
    ('ImGui::Text(TR("x%s"));', False, "no arguments at all"),
    ('ImGui::Text("%s", TRF("%s done", a));', True, "TRF always formats its key"),
    ('auto s = TR("x%s") + tail;', False, "concatenated, never formatted"),
    ('if (p) ImGui::Text(TR("%s up"), N2S(v).c_str());', True, "guarded call"),
    ('ImGui::Text(TR("%s up"),\n\t      N2S(v).c_str());', True, "arguments on the next line"),
    ('ImGui::Text("%s", TR("a (b) %s"));', False, "parentheses in an argument-position label"),
    ('ImGui::TextColored(ImVec4(1,1,1,1), TR("x%s"), v);', True, "TextColored formats its second argument"),
    ('ImGui::TextColored(ImVec4(1,1,1,1), TR("x%s"));', False, "colour first, still no format arguments"),
    ('ImGui::Text("%s %s", TR("a %s"), TR("b %s"));', False, "literal format: these TRs are arguments"),
    ('ImGui::LabelText(TR("x%s"), v);', False, "LabelText formats its second argument, not its first"),
    ('ImGui::Button(TR("Matter"), ImVec2(UX(200), 0));', False, "Button takes a label, not a format"),
    ('AlphaButton(TR("Alpha##alphatab"), ImVec2(UX(200), 0));', False, "project button helper"),
]

SPEC_CASES = [
    ("x%s y%d", ["%s", "%d"]),
    ("50%% off", []),
    ("+%-12.4g / %d", ["%-12.4g", "%d"]),
    # "50 % off" is not a typo to the C library: "% o" is the octal conversion, and
    # "5% per" gives "% p". Those show up as a specifier-count mismatch, which is how a
    # French translation silently starts reading an argument that was never passed.
    ("50 % off", ["% o"]),
    ("5% per level", ["% p"]),
    # MSVC has no positional arguments, so "%5$d" must never reach a table. It is not a
    # specifier as far as the scan is concerned, which is what makes it a stray percent.
    ("TM%5$d done", []),
]

# (source, whether a stray percent is expected)
STRAY_CASES = [
    ("50 % off", False),            # reads as "% o", caught by the parity check instead
    ("50%% off", False),
    ("x%s", False),
    ("5%! done", True),
    ("TM%5$d done", True),
]


def _selftest():
    bad = total = 0
    for src, want, why in CASES:
        total += 1
        m = TR_CALL.search(src)
        got = m is not None and (m.group(1) == "TRF" or formats_arguments(src, m.start(2)))
        if got != want:
            bad += 1
            print("FAIL  %-46s (%s) wanted %s, got %s" % (src[:46], why, want, got))
    for src, want in SPEC_CASES:
        total += 1
        got = spec_list(src)
        if got != want:
            bad += 1
            print("FAIL  %-46s spec %s, got %s" % (src[:46], want, got))
    for src, want in STRAY_CASES:
        total += 1
        if bool(stray_percents(src)) != want:
            bad += 1
            print("FAIL  %-46s expected stray=%s" % (src[:46], want))
    print("selftest: %d cases, %d failed" % (total, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(_selftest())
