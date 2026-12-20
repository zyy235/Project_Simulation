#include "i18n.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <unordered_map>

Lang g_lang = Lang::English;

namespace {

struct Entry {
	std::vector<std::pair<std::string, std::string>> terms;      // en -> translated
	std::unordered_map<std::string, std::string> sentences;
};

Entry g_entries[static_cast<int>(Lang::COUNT)];

// Glossary lookup needs longest-match-first so "Alpha Amplifier" wins over
// "Amplifier" when both are registered.
bool g_terms_sorted[static_cast<int>(Lang::COUNT)] = {false, false, false, false};

std::unordered_map<std::string, std::string> g_cache;           // "lang|key" -> result
std::set<std::string> g_seen_keys;                               // for --dump-keys
bool g_ready = false;

const char* lang_tag(Lang l) {
	switch (l) {
		case Lang::Chinese:  return "zh";
		case Lang::Japanese: return "ja";
		case Lang::French:   return "fr";
		default:             return "en";
	}
}

void ensure_ready() {
	if (g_ready) return;
	for (int l = 0; l < static_cast<int>(Lang::COUNT); l++) {
		if (g_terms_sorted[l]) continue;
		std::stable_sort(g_entries[l].terms.begin(), g_entries[l].terms.end(),
			[](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b) {
				return a.first.size() > b.first.size();
			});
		g_terms_sorted[l] = true;
	}
	g_ready = true;
}

bool boundary_ok(const std::string& s, size_t pos, size_t len) {
	auto alnum = [](unsigned char c) { return std::isalnum(c) != 0; };
	if (pos > 0 && alnum(static_cast<unsigned char>(s[pos - 1]))) return false;
	if (pos + len < s.size() && alnum(static_cast<unsigned char>(s[pos + len]))) return false;
	return true;
}

// Replace every glossary term found in `in` with its translation.
// TODO.txt (12/12) item 57 dropped the "<translated> (<English>)" parenthetical: the
// non-English UI is meant to read in its own language, so a term is simply swapped.
std::string annotate_terms(const std::string& in, Lang l) {
	const Entry& e = g_entries[static_cast<int>(l)];
	if (e.terms.empty() || in.empty()) return in;
	std::string out;
	out.reserve(in.size() + 32);
	size_t i = 0;
	while (i < in.size()) {
		bool hit = false;
		for (const auto& t : e.terms) {
			const std::string& en = t.first;
			if (en.size() > in.size() - i) continue;
			if (in.compare(i, en.size(), en) != 0) continue;
			if (!boundary_ok(in, i, en.size())) continue;
			if (t.second == en) { out += en; i += en.size(); hit = true; break; }
			out += t.second;
			i += en.size();
			hit = true;
			break;
		}
		if (!hit) { out += in[i]; i++; }
	}
	return out;
}

std::string translate(const std::string& base, Lang l) {
	if (l == Lang::English) return base;
	const Entry& e = g_entries[static_cast<int>(l)];
	auto it = e.sentences.find(base);
	// An exact sentence match is the author's final wording and is returned verbatim;
	// running the glossary over it a second time would rewrite terms the author left
	// in English on purpose.
	if (it != e.sentences.end()) return it->second;
	return annotate_terms(base, l);
}

} // namespace

void i18n_register(Lang l, const TermPair* terms, int term_count,
				   const SentencePair* sentences, int sentence_count) {
	Entry& e = g_entries[static_cast<int>(l)];
	for (int i = 0; i < term_count; i++)
		if (terms[i].en && terms[i].target) e.terms.emplace_back(terms[i].en, terms[i].target);
	for (int i = 0; i < sentence_count; i++)
		if (sentences[i].en && sentences[i].target) e.sentences[sentences[i].en] = sentences[i].target;
	g_terms_sorted[static_cast<int>(l)] = false;
	g_ready = false;
}

void i18n_init() {
	// The per-language tables live in their own translation units; registering is
	// additive, so only do it once even if init is called twice.
	static bool registered = false;
	if (!registered) {
		registered = true;
		register_zh();
		register_ja();
		register_fr();
		register_ui_extra();
		register_lang_bulk();
		register_lang_todo_ach();
		register_lang_todo_early();
		register_lang_todo_late();
		register_lang_todo_ui();
	}
	ensure_ready();
}

void i18n_set_language(Lang l) {
	if (static_cast<int>(l) < 0 || l >= Lang::COUNT) l = Lang::English;
	if (l == g_lang) return;
	g_lang = l;
	g_cache.clear();
	ensure_ready();
}

Lang i18n_get_language() { return g_lang; }

Lang i18n_language_from_index(int i) {
	if (i < 0 || i >= static_cast<int>(Lang::COUNT)) return Lang::English;
	return static_cast<Lang>(i);
}

const char* i18n_language_name(Lang l) {
	// Names are shown in their own language plus the English caption, which is
	// what a language picker needs regardless of the current language.
	switch (l) {
		case Lang::Chinese:  return "简体中文 (Chinese)";
		case Lang::Japanese: return "日本語 (Japanese)";
		case Lang::French:   return "Français (French)";
		default:             return "English";
	}
}

// Rotating storage: two ImGui calls in the same statement must both survive. The ring has to be
// wider than the largest set of labels a caller holds at once -- the top tab bar keeps seven
// translated labels alive before it draws any of them, and with six slots the seventh overwrote the
// first, so "Production" rendered as "Condense" and the two buttons shared an ImGui ID.
static std::string g_ring[64];
static int g_ring_pos = 0;

const char* TR(const char* key) {
	if (!key || !*key) return "";
	ensure_ready();
	g_seen_keys.insert(key);

	const char* sep = std::strstr(key, "##");
	std::string base = sep ? std::string(key, sep - key) : std::string(key);
	const char* suffix = sep ? sep : "";

	std::string ckid;
	ckid.reserve(base.size() + 8);
	ckid += lang_tag(g_lang);
	ckid += '|';
	ckid += base;

	auto it = g_cache.find(ckid);
	if (it == g_cache.end()) {
		std::string t = translate(base, g_lang);
		it = g_cache.emplace(std::move(ckid), std::move(t)).first;
	}

	std::string& slot = g_ring[g_ring_pos];
	g_ring_pos = (g_ring_pos + 1) % 64;
	slot = it->second;
	slot += suffix;
	return slot.c_str();
}

std::string TRA(const char* key) {
	std::string r = TR(key);
	return r;
}

std::string TRF(const char* key, ...) {
	// Translate the template first: the target language owns the word order, so
	// formatting after translation is the only way to keep arguments in place.
	std::string fmt = TR(key);
	va_list ap;
	va_start(ap, key);
	int n = std::vsnprintf(nullptr, 0, fmt.c_str(), ap);
	va_end(ap);
	if (n < 0) return fmt;
	std::vector<char> buf(static_cast<size_t>(n) + 1);
	va_start(ap, key);
	std::vsnprintf(buf.data(), buf.size(), fmt.c_str(), ap);
	va_end(ap);
	return std::string(buf.data(), static_cast<size_t>(n));
}

void i18n_dump_keys(const char* path) {
	FILE* f = std::fopen(path, "w");
	if (!f) return;
	for (const std::string& k : g_seen_keys) std::fprintf(f, "%s\n", k.c_str());
	std::fclose(f);
}

bool i18n_has_sentence(Lang l, const char* key) {
	if (!key || l == Lang::English) return false;
	const char* sep = std::strstr(key, "##");
	std::string base = sep ? std::string(key, sep - key) : std::string(key);
	const auto& s = g_entries[static_cast<int>(l)].sentences;
	return s.find(base) != s.end();
}

bool i18n_term_covers(Lang l, const char* key) {
	if (!key || l == Lang::English) return false;
	const char* sep = std::strstr(key, "##");
	std::string base = sep ? std::string(key, sep - key) : std::string(key);
	// Terms are sorted longest-first, so the first exact match is the one TR() uses.
	for (const auto& t : g_entries[static_cast<int>(l)].terms) {
		if (t.first == base) return t.second != base;
	}
	return false;
}
