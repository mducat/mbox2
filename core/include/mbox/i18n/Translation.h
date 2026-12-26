#pragma once

#include <concepts>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

/**
    Languages of the interface.

    French is the language of the source: a text is written in French where it is
    used, inside tr() or trf(), and that French text is its key in the catalogues
    (core/src/i18n/en.cpp, de.cpp...). A text without a translation shows in French.

      tr  ("Cadence rompue")                         a fixed text
      trf ("{0} prépare {1}.", from, to)             a sentence with values: translators can reorder them
      tr  ("Note@@durée")                            a word that needs a context: only "Note" is shown
                                                     (those keys have a line in fr.cpp too)

    Polish has two plurals (2 akordy, 5 akordów). A translation can choose between the
    forms with the value of its number, 1 | 2 to 4 | 5 and more | a fraction (optional):

      "{0} accords"    "{0} {0|akord|akordy|akordów|akordu}"

    So give the count to loc() or trf() even when the French text does not show it:
    loc (" accords", count).

    Tables of data (scales, famous progressions, video motifs...) keep their French
    text, and call tr() when it is shown: a `static` table is built once, before the
    language can change. Never translate what is saved or compared (ids, names of
    scale types): saves must open in every language.

    tools/check_translations.py lists the texts missing from the catalogues.
*/
namespace mbox::i18n
{

enum class Language : int { french, english, german, spanish, italian, portuguese, polish };

inline constexpr Language kLanguages[] { Language::french, Language::english, Language::german,
                                         Language::spanish, Language::italian, Language::portuguese, Language::polish };

/** ISO 639-1 code: "fr", "en"... */
const char* code (Language) noexcept;
/** In the language itself: "Français", "English"... */
const char* nativeName (Language) noexcept;
/** From a code or a locale ("de", "pt-BR", "es_MX"); nothing for a language the app does not have. */
std::optional<Language> fromCode (std::string_view) noexcept;

/** Language of the whole process, French at first. Not for the audio thread. */
void setLanguage (Language) noexcept;
Language language() noexcept;

/** The French text in the current language. The result is static (or `french` itself when nothing translates it). */
const char* tr (const char* french) noexcept;
/** The same for a text built at run time, such as the name of a preset: returned as is when it is not in the catalogue. */
std::string tr (std::string_view french);

/** Singular or plural of a count, by the rule of the language: French says "0 note", the others "0 notes". */
bool isPlural (double count) noexcept;
template <std::integral T>
bool isPlural (T count) noexcept { return isPlural (static_cast<double> (count)); }

/** The decimal separator of the language: '.' in English, ',' elsewhere. */
char decimalSeparator() noexcept;

/** A name such as "Dorien" as it is written inside a sentence: "dorien", but "Dorian" in English and "Dur" in German. */
std::string insideSentence (std::string name);

/** Is there an entry for this text (the French text itself for French)? */
bool hasTranslation (Language, std::string_view french) noexcept;

struct Entry
{
    const char* french;
    const char* translation;
};

/** The catalogue of a language; for French, the keys that carry a context. */
std::span<const Entry> catalogue (Language) noexcept;

/** Replaces {0}, {1}... of a text by the values, and {0|one|few|many} by the form that goes with the value. */
std::string fill (std::string_view text, std::span<const std::string> values);

inline std::string toText (std::string s)      { return s; }
inline std::string toText (std::string_view s) { return std::string (s); }
inline std::string toText (const char* s)      { return s; }
inline std::string toText (char c)             { return std::string (1, c); }
template <std::integral T>
std::string toText (T number)                  { return std::to_string (number); }

/** tr(), with {0}, {1}... replaced by the values. */
template <typename... Values>
std::string trf (const char* french, const Values&... values)
{
    const std::string texts[] { toText (values)... };
    return fill (tr (french), texts);
}

/** RAII helper (mainly for tests): switches the language for a scope. */
class ScopedLanguage
{
public:
    explicit ScopedLanguage (Language l) noexcept : previous (language()) { setLanguage (l); }
    ~ScopedLanguage() { setLanguage (previous); }

    ScopedLanguage (const ScopedLanguage&) = delete;
    ScopedLanguage& operator= (const ScopedLanguage&) = delete;

private:
    Language previous;
};

} // namespace mbox::i18n

namespace mbox
{
using i18n::tr;
using i18n::trf;
} // namespace mbox
