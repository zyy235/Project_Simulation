#!/usr/bin/env python3
"""Rebuild i18n_keys.json from the text the UI actually shows.

Two sources, both read out of main.cpp so the list can never drift:
  * TR()/TRA()/TRF() literals at the call sites;
  * string literals inside the arrays that are passed to TR() as a runtime index
    (achievement and matter names, upgrade formula lines).
Escape handling matches i18n_wrap.py: a quoted literal on one line only.
"""
import re, json, sys

sys.path.insert(0, r"F:\Project_Simulation\tools")
from i18n_scan import SPECS, TR_CALL, formats_arguments, unescape, visible_key

SRC = r"F:\Project_Simulation\main.cpp"
KEYS = r"F:\Project_Simulation\i18n_keys.json"
FORMAT_KEYS = r"F:\Project_Simulation\i18n_format_keys.json"

text = open(SRC, "r", encoding="utf-8", newline="").read()

LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')


def add(body, sink):
    # TR() splits at "##" and only translates the part before it, so a literal whose
    # letters live after the marker (an ImGui id like "+##bdw_plus") is invisible to
    # the player and must not join the translation worklist.
    #
    # Two letters is the usual test, but a rate fragment such as "->%s/s" is prose for
    # all that: the unit is what a translator has to localise (Chinese renders it /秒),
    # and it was exactly the string that stayed English on a Chinese screen. A letter
    # glued to a slash-unit counts as a key too.
    body = visible_key(body)
    if re.search(r"[A-Za-z]{2,}", body) or re.search(r"[A-Za-z]/[A-Za-z]\b", body):
        sink.add(body)


# TR( "..." ) / TRA( "..." ) / TRF( "..." )
keys = set()
for m in re.finditer(r'\bTR[AF]?\s*\(\s*"((?:[^"\\]|\\.)*)"', text):
    add(unescape(m.group(1)), keys)

# Arrays indexed at runtime and handed to TR(): collect every literal in the
# block. The name list is what makes a runtime value localizable at all, so a new
# TR(name[i]) display site must add its array here. Declarations only (`name[N] =
# {`), and every occurrence: main.cpp reuses short names such as `labels`.
DYNAMIC_ARRAYS = [
    "am_name", "sm_name", "bm_name", "ach_name", "ach_desc", "au_formula",
    "au_names", "ua_names", "au_ext_names", "au_ext_formula", "aup_formula", "aup_names", "bau_names", "bu_names", "bcu_names", "pu_names",
    "bi_names", "sim_names", "bpu_names",
    "story_text", "story_hint", "story_reward", "ach_reward",
    "bc_desc", "pfu_names", "afu_names",
    "tfu_names", "dim_kind_name",
    "EMPH_NAME", "EMPH_DESC",
    "bc1_cond", "bc2_cond", "bc3_cond", "bc4_cond", "bc5_cond", "bc6_cond", "bc7_cond",
    "labels", "glob_names",
    "iu_name", "iu_desc", "im_rebirth_note", "pp_names", "eph_form",
]
for name in DYNAMIC_ARRAYS:
    blocks = 0
    for m in re.finditer(r"\b%s\s*\[[^\]\n]*\]\s*=\s*\{" % re.escape(name), text):
        brace = m.end() - 1
        depth, i, n = 0, brace, len(text)
        while i < n:
            c = text[i]
            if c == '"':
                j = i + 1
                while j < n and text[j] != '"':
                    j += 2 if text[j] == "\\" else 1
                add(unescape(text[i + 1:j]), keys)
                i = j + 1
                continue
            if c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        blocks += 1
    if blocks == 0:
        print("WARNING: array %s not found" % name)

# Single-string globals displayed through TR(name.c_str()): the initializer is
# the key, and it is not inside a TR() call, so name it here.
DYNAMIC_STRINGS = ["bc_goal"]
for name in DYNAMIC_STRINGS:
    for m in re.finditer(r'\b%s\s*=\s*"((?:[^"\\]|\\.)*)"' % re.escape(name), text):
        add(unescape(m.group(1)), keys)

# Of those keys, which ones reach a printf-style formatter.
# `ImGui::Text("%s", TR(k))` only ever hands the translation over as an argument, so a
# % written by a translator is literal text. `ImGui::Text(TR(k), args)` and `TRF(k, args)`
# instead give the translation to vsnprintf as the format string, so its specifier list has
# to match the key's exactly or the arguments are read with the wrong types. Translations
# are checked against this list by tools/i18n_validate.py.
format_keys = set()
for m in TR_CALL.finditer(text):
    body = visible_key(unescape(m.group(3)))
    if SPECS.search(body) and (m.group(1) == "TRF" or formats_arguments(text, m.start(2))):
        format_keys.add(body)

keys = sorted(keys)
json.dump(keys, open(KEYS, "w", encoding="utf-8"), ensure_ascii=False, indent=0)
json.dump(sorted(format_keys), open(FORMAT_KEYS, "w", encoding="utf-8"), ensure_ascii=False, indent=0)
print("extracted %d keys (%d of them formatted) from main.cpp -> %s" % (len(keys), len(format_keys), KEYS))

