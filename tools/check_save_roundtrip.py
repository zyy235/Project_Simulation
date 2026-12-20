#!/usr/bin/env python3
"""Check that every label a save file carries is also handled by load_game_state().

A field that is written but never read back silently resets to its default on every load.
That is how `unlocked_simulator` lost the Alpha Simulator tab: the writer emitted the line,
load_game_state() had no branch for it, and the flag came back false every boot.

Two views, because each catches what the other cannot:

  code   -- labels the writer can emit, matched against the loader's branches. The records are
            written by _write_records() through _rec(), which save_game_state() calls.
            Indexed labels ("upg_level %d") are reported as dynamic and skipped here.
  file   -- the label lines an actual save carries, matched against the loader. This is the
            one that bites, because it sees the dynamic labels once they are spelled out. It
            also checks the envelope, so a record that lost its newline is reported rather than
            read as a value.

Loader idioms recognised (both appear in load_game_state):
    if (line == "label")                 -> exact
    if (line.substr(0, N) == "prefix")   -> prefix, matches any label starting with it

Usage: python tools/check_save_roundtrip.py [main.cpp] [save1.txt ...]
Exit 1 when a label has no loader branch.
"""
import io
import re
import sys

SRC = "main.cpp"
args = sys.argv[1:]
if args:
    SRC = args[0]
    args = args[1:]
saves = args or ["save_2nd_beta.txt"]

text = io.open(SRC, encoding="utf-8", newline="").read()


def section(name):
    """Return the body of `void name(...) {` up to the brace that closes it."""
    m = re.search(r"\bvoid\s+" + re.escape(name) + r"\s*\([^)]*\)\s*\{", text)
    if not m:
        sys.exit("FAIL: could not find `void %s(...)` in %s" % (name, SRC))
    i = text.index("{", m.start()) + 1
    depth, j = 1, i
    while j < len(text) and depth:
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
        j += 1
    return text[i:j]


save_body = section("save_game_state") + section("_write_records")
load_body = section("load_game_state")

exact = set(re.findall(r'line\s*==\s*"((?:[^"\\]|\\.)*)"', load_body))
prefixes = set()
for m in re.finditer(r'line\.substr\(\s*0\s*,\s*(\d+)\s*\)\s*==\s*"((?:[^"\\]|\\.)*)"', load_body):
    prefixes.add(m.group(2))
for m in re.finditer(r'line\.rfind\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*0\s*\)\s*==\s*0', load_body):
    prefixes.add(m.group(1))


def handled(label):
    if label in exact:
        return True
    return any(label == p or label.startswith(p + " ") or label.startswith(p + "_")
               or label.startswith(p + "%") for p in prefixes) or any(label.startswith(p) for p in prefixes)


LABEL = re.compile(r"^[a-z_][A-Za-z_0-9]*(?: \d+)*$")


def file_records(raw):
    """-> (labels, malformed) for one save.

    A record is a label line plus however many value lines it needs -- an Achievement carries two,
    a Statistics history carries its ten on one line -- so the lines are classified, not paired. A
    `*_tag` record holds a name, and a name such as `millionmults` is shaped exactly like a label,
    so the line after a tag always counts as a value.
    """
    lines = raw.replace("\r\n", "\n").split("\n")
    labels, malformed = [], []
    for i, line in enumerate(lines):
        s = line.strip()
        if not s or s in ("{", "}", "version"):
            continue
        # Every label starts with a lower-case letter; every value starts with a digit, "N(" or "C(".
        if not re.match(r"^[a-z_]", s):
            continue
        if i and lines[i - 1].strip().endswith("_tag"):
            continue
        if LABEL.match(s):
            labels.append(s)
        else:
            malformed.append((i + 1, s[:48]))
    # The envelope is what proves the records are still lined up. A record that lost its newline
    # drags the closing brace onto a value line, and every label after it reads as a value.
    if lines[0].strip() != "{" or [l for l in lines if l.strip()][-1].strip() != "}":
        malformed.append((len(lines), "the file does not open with { and close with } on their own lines"))
    return labels, malformed


# ---------- view 1: code ----------
written, dynamic = [], []
for m in re.finditer(r'(?:fprintf|_rec)\(\s*\w+\s*,\s*"((?:[^"\\]|\\.)*)"', save_body):
    head = m.group(1).split("\\n")[0].strip()
    if not head or head in ("{", "}"):
        continue
    (dynamic if "%" in head else written).append(head)

bad_code = sorted({w for w in written if not handled(w)})
print("code view: %d fixed label(s) written, %d dynamic, %d exact + %d prefix branch(es) in the loader"
      % (len(set(written)), len(set(dynamic)), len(exact), len(prefixes)))
for w in bad_code:
    print("  NOT READ BACK: %s" % w)

# ---------- view 2: real save files ----------
bad_file = []
for path in saves:
    try:
        raw = io.open(path, encoding="utf-8", errors="replace", newline="").read()
    except OSError as e:
        print("  skip %s: %s" % (path, e))
        continue
    labels, malformed = file_records(raw)
    miss = sorted({l for l in labels if not handled(l)})
    print("file view: %-24s %d record(s), %d unhandled, %d malformed" % (path, len(labels), len(miss), len(malformed)))
    for l in miss:
        print("  NOT READ BACK: %s" % l)
    for n, l in malformed:
        print("  MALFORMED at record %d: %r" % (n, l))
    bad_file += [(path, l) for l in miss] + [(path, m) for _, m in malformed]

if bad_code or bad_file:
    print("FAIL [save-roundtrip]: %d code label(s) + %d file label(s) have no loader branch"
          % (len(bad_code), len(bad_file)))
    sys.exit(1)
print("PASS [save-roundtrip]: every saved label is handled by the loader")
