#!/usr/bin/env python3
"""Find TRA()/TRF() results handed to a text-drawing call as a std::string.

TR() returns const char* and can go straight into ImGui::Text. TRA() and TRF()
return std::string (include/i18n.h:45,59), and ImGui's text calls are variadic,
so passing one of those is undefined behaviour: what snprintf reads is the first
word of the string object, not its characters. Long strings usually still print
right by luck -- a short one like the Speed readout "x1.00" printed "??P" on
real hardware, which is how this check was written.

Every argument that begins with TRA( or TRF( must therefore end with .c_str().
"""
import io
import re
import sys

# Calls whose arguments reach snprintf (or are const char* parameters).
TEXT_CALLS = ("Text", "TextWrapped", "TextDisabled", "TextColored", "BulletText",
              "LabelText", "SetTooltip", "Tooltip", "Button", "AlphaButton",
              "BeginMenu", "SeparatorText", "RadioButton", "Checkbox", "PlotLines",
              "TTextColored")
STRING_FUNCS = ("TRA", "TRF")


def match_paren(s, open_idx):
    """Given s[open_idx] == '(', return index just past the closing paren."""
    depth, i, n = 0, open_idx, len(s)
    while i < n:
        c = s[i]
        if c == '"':
            i += 1
            while i < n and s[i] != '"':
                if s[i] == "\\":
                    i += 1
                i += 1
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return n


def split_args(body):
    """body is '(...)' -- split on top-level commas."""
    args, cur, depth, i = [], "", 0, 1
    while i < len(body) - 1:
        c = body[i]
        if c == '"':
            j = i + 1
            while j < len(body) and body[j] != '"':
                if body[j] == "\\":
                    j += 1
                j += 1
            cur += body[i:j + 1]
            i = j + 1
            continue
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        if c == "," and depth == 0:
            args.append(cur)
            cur = ""
        else:
            cur += c
        i += 1
    args.append(cur)
    return args


def find_bads(src):
    """Return [(line, call, argument)] for every std::string passed un-c_str()'d."""
    hits = []
    for m in re.finditer(r'\b(?:ImGui::)?(' + "|".join(TEXT_CALLS) + r')\s*\(', src):
        call = m.group(1)
        open_idx = src.index("(", m.start())
        end = match_paren(src, open_idx)
        line_no = src.count("\n", 0, m.start()) + 1
        for raw in split_args(src[open_idx:end]):
            arg = raw.strip()
            if not re.match(r'^(?:' + "|".join(STRING_FUNCS) + r')\s*\(', arg):
                continue
            # .c_str() on the outermost call, not one buried in its arguments.
            close = match_paren(arg, arg.index("("))
            if arg[close:].strip() == ".c_str()":
                continue
            hits.append((line_no, call, " ".join(arg.split())[:78]))
    return hits


def main():
    if "--self-test" in sys.argv:
        sample = ('\tImGui::Text("%s", TRF("x%.2f", v));\n'
                  '\tImGui::Text("%s", TRF("Cost: %s", N2S(x)).c_str());\n'
                  '\tImGui::TextWrapped("%s", TRA("Some Key"));\n'
                  '\tImGui::Text("%s", TR("Plain Key"));\n')
        got = find_bads(sample)
        want = [(1, "Text", 'TRF("x%.2f", v)'), (3, "TextWrapped", 'TRA("Some Key")')]
        if [(ln, c, a) for ln, c, a in got] != want:
            print("FAIL self-test | expected %r, got %r" % (want, got))
            return 1
        print("PASS self-test | the two bad shapes are caught, the two good ones are not")
        return 0

    paths = [a for a in sys.argv[1:] if not a.startswith("--")] or ["main.cpp"]
    total = 0
    for p in paths:
        src = io.open(p, encoding="utf-8", errors="replace").read()
        for ln, call, arg in find_bads(src):
            print("STRING  %s:%d  %s( ... %s" % (p, ln, call, arg))
            total += 1
    print("total %d std::string argument(s) passed without .c_str()" % total)
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
