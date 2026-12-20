#!/usr/bin/env python3
"""Export the story pages as the Chinese UI currently renders them (tech_document.txt (12/1-12/4) item 108).

Three arrays in main.cpp make up one story page: story_hint, story_reward and
story_text, all indexed by story number and all handed to TR() at run time. The
Chinese of each is whatever row the zh sentence tables carry for those exact key
bytes, so this file cannot drift from the game: it reads the same arrays the
runtime lookup reads.

    python tools/i18n_export_story.py [-o story_chinese.txt]

Output is UTF-8 with LF endings, one block per story, in story order. A story
whose key has no zh row is reported on stderr and exported with the English,
because an untranslated story is a finding, not a reason to skip the page.
"""
import io
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from i18n_scan import unescape

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "main.cpp")
IDIR = os.path.join(ROOT, "src", "i18n")

ARRAY_RE = re.compile(r"\b(const\s+)?string\s+(story_text|story_hint|story_reward)\s*\[[^\]\n]*\]\s*=\s*\{")


def scan_literals(block):
    """Every quoted literal in a `{ ... }` block, in order, splices resolved."""
    out, i, n = [], 0, len(block)
    while i < n:
        c = block[i]
        if c == "/" and block.startswith("//", i):
            j = block.find("\n", i)
            i = n if j < 0 else j + 1
            continue
        if c == '"':
            j = i + 1
            while j < n and block[j] != '"':
                j += 2 if block[j] == "\\" else 1
            out.append(unescape(block[i + 1:j]))
            i = j + 1
            continue
        i += 1
    return out


def read_array(name):
    text = io.open(SRC, encoding="utf-8", newline="").read()
    for m in ARRAY_RE.finditer(text):
        if m.group(2) != name:
            continue
        depth, i, n = 0, m.end() - 1, len(text)
        while i < n:
            c = text[i]
            if c == '"':
                j = i + 1
                while j < n and text[j] != '"':
                    j += 2 if text[j] == "\\" else 1
                i = j + 1
                continue
            if c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        return scan_literals(text[m.end():i])
    raise SystemExit("no %s[] declaration in main.cpp" % name)


def read_zh():
    """key -> Chinese, from every zh_sentence table in src/i18n."""
    table = {}
    for fn in sorted(os.listdir(IDIR)):
        if not fn.endswith(".cpp"):
            continue
        text = io.open(os.path.join(IDIR, fn), encoding="utf-8", newline="").read()
        for m in re.finditer(r"static const SentencePair\s+zh_\w+\s*\[\]\s*=\s*\{", text):
            depth, i, n = 0, m.end() - 1, len(text)
            while i < n:
                c = text[i]
                if c == '"':
                    j = i + 1
                    while j < n and text[j] != '"':
                        j += 2 if text[j] == "\\" else 1
                    i = j + 1
                    continue
                if c == "{":
                    depth += 1
                elif c == "}":
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            block = text[m.end():i]
            for row in re.finditer(r"\{\s*", block):
                k = row.end()
                if k >= len(block) or block[k] != '"':
                    continue
                j = k + 1
                while block[j] != '"':
                    j += 2 if block[j] == "\\" else 1
                key = unescape(block[k + 1:j])
                m2 = re.match(r'"\s*,\s*"((?:[^"\\]|\\.)*)"', block[j:])
                if not m2:
                    continue
                table[key] = unescape(m2.group(1))
    return table


def main():
    out = os.path.join(ROOT, "story_chinese.txt")
    if "-o" in sys.argv:
        out = sys.argv[sys.argv.index("-o") + 1]
    zh = read_zh()
    texts = read_array("story_text")
    hints = read_array("story_hint")
    rewards = read_array("story_reward")
    missing = []

    def tr(key):
        if not key:
            return ""
        if key in zh:
            return zh[key]
        missing.append(key[:60])
        return key

    lines = [
        "Story pages in the language the Chinese UI renders them in, exported by",
        "tools/i18n_export_story.py from main.cpp and the zh sentence tables. Do not edit by",
        "hand: a change belongs in the tables, and this file is then regenerated.",
        "",
    ]
    for i, body in enumerate(texts):
        hint = hints[i] if i < len(hints) else ""
        reward = rewards[i] if i < len(rewards) else ""
        if not body.strip():
            continue
        lines.append("Story %d:" % i)
        if hint.strip():
            lines.append("Hint: " + tr(hint))
        if reward.strip():
            lines.append("Reward: " + tr(reward))
        lines.append("Text:")
        for one in tr(body).split("\n"):
            lines.append(one.strip("\r"))
        lines.append("")
    with io.open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines).rstrip("\n") + "\n")
    sys.stderr.write("stories=%d blocks=%d untranslated=%d -> %s\n"
                     % (len(texts), sum(1 for b in texts if b.strip()), len(missing), out))
    for m in missing:
        sys.stderr.write("  no zh row: %r\n" % m)


if __name__ == "__main__":
    main()
