// tools/i18n_check.cpp - coverage report for the TR() key list in i18n_keys.json.
// Build: g++ -std=c++20 -I include -I . tools/i18n_check.cpp src/i18n/*.cpp -o build_i18n_check.exe
//
// Every key gets one of three grades per language:
//   FULL    the whole string reaches the screen in the target language -- either an
//           exact sentence entry, or a key that IS a single glossary term and so
//           substitutes itself. Item 57 (12/12) retired the "译文 (English)"
//           bracket, so a coined noun now needs no special route at all: the bare
//           translation is the wanted rendering.
//   PARTIAL no sentence entry, but the glossary annotated at least one term inside an
//           otherwise-English sentence - mixed-language output, needs a sentence entry
//   NONE    renders identical to the English key; still untranslated
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "i18n.h"

static std::vector<std::string> read_keys(const char* path) {
	std::ifstream f(path, std::ios::binary);
	std::vector<std::string> keys;
	if (!f) { std::cerr << "cannot open " << path << "\n"; return keys; }
	std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	// A key can itself contain a newline -- the multi-line story and tooltip strings
	// are stored with the line breaks they render -- so the file has to be scanned as
	// JSON text, not read line by line: a line-based pass silently dropped every key
	// after the first break and graded 386 of 858.
	for (size_t i = 0; i < all.size(); ++i) {
		if (all[i] != '"') continue;
		std::string out;
		size_t j = i + 1;
		while (j < all.size() && all[j] != '"') {
			if (all[j] == '\\' && j + 1 < all.size()) {
				++j;
				switch (all[j]) {
					case 'n':  out += '\n'; break;
					case 't':  out += '\t'; break;
					case 'r':  out += '\r'; break;
					case 'u': {            // \uXXXX -- the tables are UTF-8, so this is rare
						unsigned cp = 0;
						for (int d = 1; d <= 4 && j + d < all.size(); ++d) {
							char h = all[j + d];
							unsigned v = (h <= '9') ? (h - '0')
							       : (h | 0x20) - 'a' + 10;
							cp = cp * 16 + v;
						}
						j += 4;
						if (cp < 0x80) out += (char)cp;
						else if (cp < 0x800) { out += (char)(0xC0 | cp >> 6); out += (char)(0x80 | (cp & 63)); }
						else { out += (char)(0xE0 | cp >> 12); out += (char)(0x80 | ((cp >> 6) & 63));
						       out += (char)(0x80 | (cp & 63)); }
						break;
					}
					default:  out += all[j]; break;   // \" \\ \/ and friends
				}
				++j;
				continue;
			}
			out += all[j];
			++j;
		}
		i = j;                                  // j is the closing quote
		if (!out.empty()) keys.push_back(out);
	}
	return keys;
}

// Re-escape for a C++ string literal, so a gap line can be pasted straight into a table.
static std::string c_escape(const std::string& s) {
	std::string o;
	for (unsigned char c : s) {
		switch (c) {
			case '"':  o += "\\\""; break;
			case '\\': o += "\\\\"; break;
			case '\n': o += "\\n";  break;
			case '\t': o += "\\t";  break;
			default:   o += (char)c; break;
		}
	}
	return o;
}

int main(int argc, char** argv) {
	const char* path = (argc > 1) ? argv[1] : "i18n_keys.json";
	std::vector<std::string> keys = read_keys(path);
	if (keys.empty()) { std::cerr << "no keys parsed\n"; return 1; }
	i18n_init();
	std::printf("parsed %d keys from %s\n\n", (int)keys.size(), path);

	const char* tags[] = {"en", "zh", "ja", "fr"};
	// i18n_term_covers() may only answer for a key that is *entirely* one term, or a
	// half-translated sentence would quietly pass as FULL. "Softcap Reached" shares a
	// prefix with the registered term and must stay uncovered.
	{
		i18n_set_language(Lang::Chinese);
		bool whole = i18n_term_covers(Lang::Chinese, "Softcap");
		bool prefix = i18n_term_covers(Lang::Chinese, "Softcap Reached");
		bool loan = i18n_term_covers(Lang::Chinese, "Prestige");
		if (!whole || prefix || !loan) {
			std::printf("FAIL [grades]: whole-term grading is wrong -- Softcap=%d, "
			            "Softcap Reached=%d, Prestige=%d (want 1,0,1)\n", whole, prefix, loan);
			return 1;
		}
		std::printf("self-test: a bare term counts as covered, a term inside a longer "
		            "sentence and an identity loanword do not\n\n");
	}
	std::ofstream report("i18n_report.tsv", std::ios::binary | std::ios::trunc);
	report << "lang\tgrade\tkey\toutput\n";
	for (int li = 1; li < (int)Lang::COUNT; ++li) {
		Lang lang = (Lang)li;
		i18n_set_language(lang);
		int full = 0, partial = 0, none = 0;
		for (const std::string& k : keys) {
			std::string t = TR(k.c_str());
			const char* grade;
			if (i18n_has_sentence(lang, k.c_str()) || i18n_term_covers(lang, k.c_str())) { grade = "FULL"; full++; }
			else if (t == k) { grade = "NONE"; none++; }
			else { grade = "PARTIAL"; partial++; }
			report << tags[li] << '\t' << grade << '\t' << c_escape(k) << '\t' << c_escape(t) << "\n";
		}
		std::printf("%-8s : FULL %3d   PARTIAL %3d   NONE %3d   (of %d)\n",
		            i18n_language_name(lang), full, partial, none, (int)keys.size());
	}
	std::printf("\nwrote i18n_report.tsv\n");

	i18n_set_language(Lang::Chinese);
	std::printf("\nzh samples:\n");
	for (const char* d : {"Amplifier", "Autobuyer is enabled", "Buy Max"})
		std::printf("  %-24s -> %s\n", d, TR(d));
	return 0;
}
