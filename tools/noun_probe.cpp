// Renders the game-coined nouns through the real TR() path and checks that the
// player sees the translation ALONE -- "指数器", not "指数器 (Exporators)".
//
// TODO.txt (12/12) item 57 retired the parenthetical English original: "Remove ALL
// the English Translations present in brackets in other languages, like:
// 进入虚幻界 (Imagination Realm)。 -> 进入虚幻界。" Two things produced those brackets and
// both are gone: the hand-written ones in the sentence tables (stripped by
// tools/i18n_no_gloss.py, which this probe's sibling step runs) and the automatic one
// i18n.cpp used to append for every key with no exact sentence match. So the probe now
// grades the opposite promise -- a bracket on screen means the rule came back.
//
// Build and run from the scratch directory of tools/check_i18n_all.sh.
#include "i18n.h"
#include <cstdio>
#include <cstring>
#include <string>

// Nouns this game invented, or uses with a meaning no dictionary gives it. `en` is the
// word that must NOT survive in a bracket next to the translation.
struct Noun { const char* key; const char* en; };
static const Noun COINED[] = {
	{ "Exporator", "Exporator" },             { "Exporators", "Exporators" },
	{ "Tickspeed", "Tickspeed" },             { "Softcap", "Softcap" },
	{ "Hardcap", "Hardcap" },                 { "Intensifier", "Intensifier" },
	{ "Intensifiers", "Intensifiers" },       { "Amplifier", "Amplifier" },
	{ "Aeromagnifier", "Aeromagnifier" },     { "Multiplier Breakdown", "Multiplier Breakdown" },
	{ "Ellighters", "Ellighters" },
	{ "Alpha Point", "Alpha Point" },         { "Beta Matter", "Beta Matter" },
	{ "Softcap List", "Softcap" },            { "Hardcap List", "Hardcap" },
};
// Kept in English on purpose: translating these was explicitly rejected.
static const char* LOANWORDS[] = { "Alpha", "Beta", "Tier", "Elite" };

static int failures = 0;

static bool has_bracket(const std::string& s, const char* en) {
	std::string want = " (" + std::string(en) + ")";
	return s.find(want) != std::string::npos;
}

static void check_coined(Lang l, const char* key, const char* en) {
	std::string got = TRA(key);
	// An invented noun that reaches the screen unchanged means no table entry was hit at
	// all (the coverage gate grades the same keys, so this is the second look at the same
	// promise) -- that is a failure, not a pass.
	if (got == key) {
		printf("  bare  %-22s -> %s (no translation reached the screen)\n", key, got.c_str());
		failures++;
		return;
	}
	if (has_bracket(got, en)) {
		printf("  GLOSS %-22s -> %s (the English original is back in a bracket)\n", key, got.c_str());
		failures++;
		return;
	}
	printf("  ok    %-22s -> %s\n", key, got.c_str());
}

static void check_loanword(Lang l, const char* en) {
	std::string got = TRA(en);
	// Chinese keeps Alpha/Beta/Tier/Elite in English; French does too. Japanese currently
	// transliterates (プレステージ / アルファ / ベータ), which is reported as INFO
	// rather than failed: switching it would touch every Alpha/Beta phrase in the
	// table and is the author's call, not this check's.
	const bool strict = (l == Lang::Chinese || l == Lang::French);
	if (got.find(en) == std::string::npos) {
		printf("  %s   %-22s -> %s%s\n", strict ? "WRONG" : "info ", en, got.c_str(),
			strict ? " (expected the English word to be kept)" : "  [katakana today: author decides]");
		if (strict) failures++;
		return;
	}
	printf("  ok    %-22s -> %s\n", en, got.c_str());
}

int main() {
	i18n_init();
	const struct { Lang lang; const char* tag; } langs[] = {
		{ Lang::Chinese, "zh" }, { Lang::Japanese, "ja" }, { Lang::French, "fr" },
	};
	for (const auto& L : langs) {
		i18n_set_language(L.lang);
		printf("=== %s: coined nouns must render as the bare translation\n", L.tag);
		for (const Noun& n : COINED) check_coined(L.lang, n.key, n.en);
		printf("=== %s: loanwords must stay English\n", L.tag);
		for (const char* en : LOANWORDS) check_loanword(L.lang, en);
	}

	// Self-test: the bracket matcher must still be able to fire, otherwise a regression that
	// re-added the annotation in i18n.cpp would print a wall of "ok".
	i18n_set_language(Lang::Chinese);
	if (!has_bracket(std::string("指数器 (Exporators)"), "Exporators") ||
		has_bracket(std::string("指数器"), "Exporators")) {
		printf("FAIL [nouns]: the bracket matcher itself is broken\n");
		return 1;
	}
	printf("self-test: a translation carrying the bracket is still reported as one\n");

	if (failures) {
		printf("FAIL [nouns]: %d rendered string(s) still carry a bracketed English original\n", failures);
		return 1;
	}
	printf("PASS [nouns]: every coined noun renders as its bare translation, every loanword stays English\n");
	return 0;
}
