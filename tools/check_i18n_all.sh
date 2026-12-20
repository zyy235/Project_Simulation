#!/usr/bin/env bash
# Run every i18n gate in one pass, so "the tables are closed" is a single command
# with one exit code instead of eight scripts someone has to remember.
#
# The order matters: the coverage binary is compiled from src/i18n/*.cpp, so a
# report produced by a stale build_i18n_check.exe describes the *previous* tables.
# That trap has been hit twice, so step 1 refuses to grade anything unless the
# binary is newer than every file compiled into it.
set -uo pipefail
cd "$(dirname "$0")/.."
fails=0
log() { printf '%s' "$1" | tr -c 'A-Za-z0-9' '_'; }
step() { # step <label> <command...>
	local label=$1; shift
	local out=/tmp/i18n_all_$(log "$label").log
	if "$@" > "$out" 2>&1; then
		echo "PASS  $label  | $(tail -1 "$out")"
	else
		echo "FAIL  $label  | $(tail -3 "$out" | tr '\n' ' ')"
		fails=$((fails + 1))
	fi
}

echo "=== 1. the coverage binary must be newer than the tables it embeds ==="
newest=$(ls -t src/i18n/*.cpp tools/i18n_check.cpp | head -1)
fresh=1
if [ ! -f build_i18n_check.exe ]; then
	echo "FAIL  build | no build_i18n_check.exe"
	fresh=0
elif [ "$newest" -nt build_i18n_check.exe ]; then
	echo "FAIL  build | $newest is newer than build_i18n_check.exe, so the report below"
	echo "      would be last run's numbers."
	fresh=0
fi
if [ $fresh -eq 1 ]; then
	echo "PASS  build | build_i18n_check.exe is newer than every src/i18n/*.cpp"
else
	echo "      fix: g++ -std=c++20 -I include -I . tools/i18n_check.cpp src/i18n/*.cpp -o build_i18n_check.exe"
	fails=$((fails + 1))
fi

echo "=== 2. extract the key list from main.cpp ==="
step extract python tools/i18n_extract.py

echo "=== 3. grade the tables ==="
if [ $fresh -eq 0 ]; then
	echo "SKIP  grades  | not graded: the coverage binary is stale (step 1)"
else
	step coverage ./build_i18n_check.exe
	keys=$(python -c "import json;print(len(json.load(open('i18n_keys.json',encoding='utf-8'))))")
	bad=$(awk -F'\t' 'NR>1 && $2!="FULL"{n++} END{print n+0}' i18n_report.tsv)
	for lang in zh ja fr; do
		full=$(awk -F'\t' -v l="$lang" 'NR>1 && $1==l && $2=="FULL"{n++} END{print n+0}' i18n_report.tsv)
		if [ "$full" -eq "$keys" ]; then
			echo "PASS  $lang   | $full/$keys keys FULL"
		else
			echo "FAIL  $lang   | $full/$keys keys FULL"
			fails=$((fails + 1))
		fi
	done
	if [ "$bad" -ne 0 ]; then
		echo "FAIL  grades  | $bad rows are PARTIAL or NONE:"
		awk -F'\t' 'NR>1 && $2!="FULL"{print "        " $1 " " $2 " " substr($3,1,70)}' i18n_report.tsv | head -12
		fails=$((fails + 1))
	fi
fi

echo "=== 4. the literal and variable scanners ==="
step validate    python tools/i18n_validate.py
step dynkeys     python tools/i18n_dynamic_keys.py
step dynselftest python tools/i18n_dynamic_keys.py --self-test
step bareaudit   python tools/i18n_bare_audit.py
step bareargs    python tools/i18n_bare_args.py
step bareassign  python tools/i18n_bare_assign.py
step varselftest python tools/i18n_unwrapped_vars.py --self-test
# The extractor only files literals with two letters in a row, so a unit such as
# "->%s/s" is invisible to every scanner above and can sit untranslated in all
# three tables. This grades the leftovers instead.
step blindspot      python tools/i18n_blindspot.py
step rawuitext   python tools/i18n_raw_ui_text.py
step rawuitextst python tools/i18n_raw_ui_text.py --self-test
step blindspotcheck python tools/i18n_blindspot.py --self-test
# TRA()/TRF() return std::string while TR() returns const char*, and ImGui's text
# calls are variadic: an un-c_str()'d std::string is undefined behaviour that only
# looks fine most of the time (the Speed readout printed "??P" on screen).
step stringargs    python tools/i18n_string_args.py main.cpp
step stringargsst  python tools/i18n_string_args.py --self-test
# The acronym map lives in the fr_terms rows, but a filed sentence is returned verbatim,
# so the French tables can keep printing the English symbol (TODO 31). This grades them.
step acronym     python tools/i18n_acronym.py
step acronymst   python tools/i18n_acronym.py --self-test

echo "=== 5. display-site variables, in every file that draws text ==="
for f in main.cpp src/platform/*.cpp; do
	step "vars:$(basename "$f")" python tools/i18n_unwrapped_vars.py "$f"
done

echo "=== 6. coined nouns must reach the screen as the bare translation ==="
# Item 57 (12/12) retired the "译文 (English)" parenthetical, so what this grades is the
# opposite promise: a noun that renders as itself was never translated, and one that
# renders with the bracket means the annotation came back. noun_probe.cpp asks the
# rendered string, which no table scanner can see. Freshness rule as in step 1.
newest=$(ls -t src/i18n/*.cpp tools/noun_probe.cpp | head -1)
if [ ! -f build_noun_probe.exe ]; then
	echo "FAIL  nouns | no build_noun_probe.exe"
	echo "      fix: g++ -std=c++20 -I include tools/noun_probe.cpp src/i18n/*.cpp -o build_noun_probe.exe"
	fails=$((fails + 1))
elif [ "$newest" -nt build_noun_probe.exe ]; then
	echo "FAIL  nouns | $newest is newer than build_noun_probe.exe, so it grades last run's tables"
	echo "      fix: g++ -std=c++20 -I include tools/noun_probe.cpp src/i18n/*.cpp -o build_noun_probe.exe"
	fails=$((fails + 1))
else
	step nouns ./build_noun_probe.exe
fi

echo "=== 7. no bracketed English original left in the tables (TODO item 57) ==="
# A filed sentence row is returned verbatim, so the hand-written "译文 (English)" brackets
# never pass through annotate_terms and the renderer probe cannot see them. This reads the
# table sources themselves, plus the annotate_terms body, so the rule holds from both ends.
step nogloss     python tools/i18n_no_gloss.py

if [ $fails -eq 0 ]; then
	echo "PASS: i18n closed -- tables fresh, all languages FULL, every scanner clean, no bracketed English left"
else
	echo "$fails gate(s) failed"
fi
exit $fails
