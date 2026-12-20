#ifndef I18N_H
#define I18N_H
// ============================================================================
//  i18n - runtime text layer for every user-visible string.
//
//  Design
//   * The English source text IS the key. Nothing to register for English:
//     an untranslated key simply renders as itself, so wrapping a call site
//     in TR() can never break it.
//   * Per-language sentence table: exact-match translation of a whole key.
//   * Per-language term glossary: game-coined nouns ("Amplifier", "Aeromagnifier",
//     "Disruptor", ...). A key with no exact sentence match has every glossary
//     term found in it rewritten as its translation alone. This works for
//     untranslated sentences too, so a technical paragraph still turns French or
//     Chinese wherever the glossary knows the word.
//     Item 57 (12/12) removed the "(<English original>)" parenthetical that used to
//     trail each substitution, and with it the hand-written brackets in the tables.
//     An exact sentence match is returned verbatim either way.
//   * ImGui "##id" label suffixes are preserved: TR() splits them off, translates
//     the visible part and re-appends the id.
//   * Results are memoised per (language,key); substitution runs once per string.
// ============================================================================
#include <string>
#include <vector>

enum class Lang : int { English = 0, Chinese = 1, Japanese = 2, French = 3, COUNT = 4 };

extern Lang g_lang;

// Call once at startup; registers the built-in tables.
void i18n_init();

// Look up / apply a language. Setting a new language invalidates the cache and
// asks the platform layer to reload a font that carries the right glyphs.
void i18n_set_language(Lang l);
Lang i18n_get_language();
const char* i18n_language_name(Lang l);          // localized name for the picker
Lang i18n_language_from_index(int i);            // clamped, for savefiles

// Localized C-string. Stable until the next TR() call in the same statement:
// pass it straight to ImGui, which consumes it before returning.
const char* TR(const char* key);
inline const char* TR(const std::string& key) { return TR(key.c_str()); }

// Localized std::string, for `"text" + to_string(x)` composition.
std::string TRA(const char* key);
inline std::string TRA(const std::string& key) { return TRA(key.c_str()); }

// printf-style localization: translate first, then format the arguments into the
// translated sentence. Use it when a label is composed from literals plus values,
// so the whole sentence (not the word order) comes from the language table.
// Every %s argument must be a C string (call .c_str()).
//
// The format check runs against the English key, which is also what the call site
// must match; tools/i18n_validate.py checks that every translation keeps the same
// specifier list, because a translation with an extra %s would read past these arguments.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
std::string TRF(const char* key, ...);

// Number of distinct keys requested at runtime; with --dump-keys this is
// written to i18n_keys.txt so the tables can be completed offline.
void i18n_dump_keys(const char* path);

// True when `key` has an exact sentence entry for `l`, i.e. TR() returns the
// translator's own wording instead of the term-annotated fallback. Only used by
// tools/i18n_check.cpp to grade coverage.
bool i18n_has_sentence(Lang l, const char* key);

// True when `key` IS one whole glossary term whose translation differs from the
// English, i.e. annotate_terms() consumes the entire string and the screen shows
// "translation (English)". A bare-noun label like "Softcap" needs no sentence entry to be
// fully translated, so coverage must not grade it PARTIAL. Identity pairs
// ("Prestige" -> "Prestige") answer false: staying English is a loanword decision,
// not coverage. Only used by tools/i18n_check.cpp.
bool i18n_term_covers(Lang l, const char* key);

// Used by the language files (src/i18n/lang_*.cpp); i18n_init() calls all three.
struct TermPair      { const char* en; const char* target; };  // maps an English noun to its target-language entry, e.g. "Amplifier" -> the Chinese entry
struct SentencePair  { const char* en; const char* target; };
void i18n_register(Lang l, const TermPair* terms, int term_count,
				   const SentencePair* sentences, int sentence_count);

void register_zh();
void register_ja();
void register_fr();
void register_ui_extra();   // src/i18n/lang_ui_extra.cpp
void register_lang_bulk();  // src/i18n/lang_bulk.cpp
void register_lang_todo_ach();
void register_lang_todo_early();
void register_lang_todo_late();
void register_lang_todo_ui();

#endif
