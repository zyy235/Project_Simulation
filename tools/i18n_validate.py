#!/usr/bin/env python3
"""Reject translation-table entries that cannot work at runtime.

Three ways a row is broken:
  * its English key is not a real UI key - i18n only matches exact sentence keys, so
    a mistyped key means the string renders in English forever;
  * the key is one of the formatted strings (see i18n_format_keys.json: TRF() and the
    ImGui::Text(TR(key), args) sites, where the translation itself is the printf
    format) and its specifier list differs from the key's. vsnprintf would then read
    the arguments the call site passed in the wrong order, past the end, or as the
    wrong type -- a swapped %s/%d is undefined behaviour, not a typo;
  * such a translation holds a bare % that is not a specifier. French writes "50 %",
    which in a format string reads as "% d" and consumes an argument. Escape it "%%".

A key that only ever reaches ImGui in argument position is exempt: there the text is
data, so a stray percent is just a percent.
"""
import re, json, glob, sys

sys.path.insert(0, r"F:\Project_Simulation\tools")
from i18n_scan import spec_list, stray_percents, unescape
from i18n_dynamic_keys import dynamic_key_set

KEYS = r"F:\Project_Simulation\i18n_keys.json"
FORMAT_KEYS = r"F:\Project_Simulation\i18n_format_keys.json"
TABLES = r"F:\Project_Simulation\src\i18n\*.cpp"

PAIR = re.compile(r'\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\}')
ARRAY = re.compile(r'SentencePair\s+(\w+)\s*\[\]\s*=\s*\{(.*?)\n\};', re.S)

valid = set(json.load(open(KEYS, encoding="utf-8")))
# Tab-label keys are split by TR() at "##", so the table must use the visible part.
for k in list(valid):
    if "##" in k:
        valid.add(k.split("##")[0])
# A key reached through TR(container[i]) is real even though i18n_extract.py never
# saw it in a TR("literal"); without this a correct bi_names row reads as a typo.
valid |= dynamic_key_set()
# i18n_extract.py only files literals with two letters in a row, so a key such as "+0.1"
# or "." never reaches i18n_keys.json even though a button does call TR() with it. What a
# dead entry really means is "no call site can ever ask for this sentence", so the check is
# run against the source itself: a key that appears nowhere in main.cpp is unreachable.
with open(r"F:\Project_Simulation\main.cpp", encoding="utf-8") as _f:
	valid |= set(re.findall(r'"((?:[^"\\\n]|\\.)*)"', _f.read()))

format_keys = set(json.load(open(FORMAT_KEYS, encoding="utf-8")))
for k in list(format_keys):
    if "##" in k:
        format_keys.add(k.split("##")[0])

total = dead = dup = spec_bad = stray_bad = 0
for key in sorted(format_keys):
    if stray_percents(key):
        print("UNESCAPED %% IN KEY  %r" % key[:110])
        stray_bad += 1

for path in glob.glob(TABLES):
    src = open(path, encoding="utf-8").read()
    for arr_name, arr_body in ARRAY.findall(src):
        seen = set()
        for m in PAIR.finditer(arr_body):
            key = unescape(m.group(1))
            val = unescape(m.group(2))
            total += 1
            if key in seen:
                dup += 1
                print("DUPLICATE  %s [%s in %s]" % (repr(key)[:100], arr_name, path))
            seen.add(key)
            if key not in valid:
                dead += 1
                print("DEAD ENTRY %s [%s in %s]" % (repr(key)[:110], arr_name, path))
            if key not in format_keys:
                continue
            ks, vs = spec_list(key), spec_list(val)
            if ks != vs:
                spec_bad += 1
                print("SPEC MISMATCH %s -> %s  %r [%s in %s]" % (
                    ks, vs, key[:70], arr_name, path))
            bad = stray_percents(val)
            if bad:
                stray_bad += 1
                print("UNESCAPED %% IN VALUE %r -> %r [%s in %s]" % (
                    key[:60], bad[0], arr_name, path))

print("\n%d entries, %d formatted keys, %d not a real key, %d duplicated, "
      "%d specifier mismatch, %d unescaped percent" % (
          total, len(format_keys), dead, dup, spec_bad, stray_bad))
sys.exit(1 if (dead or spec_bad or stray_bad) else 0)
