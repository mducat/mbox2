#pragma once

#include <mbox/i18n/Translation.h>

#include <juce_core/juce_core.h>

/**
    loc(): the texts of the interface, in the language chosen by the user.
    The rules (French in the source, catalogues) are in mbox/i18n/Translation.h.
*/
namespace mbox
{

namespace i18n
{
inline std::string toText (const juce::String& s) { return s.toStdString(); }

/** Language of the interface: the user's choice, else the system's, else English. */
Language preferredLanguage();
/** The user's choice; nothing = follow the system. */
std::optional<Language> chosenLanguage();
/** Remembers the choice for every project (nothing = follow the system) and applies it. */
void chooseLanguage (std::optional<Language>);
/** Done when a window opens; the open ones follow a change by themselves (MusicBox2Editor). */
void applyPreferredLanguage();
} // namespace i18n

/** A text in the current language, with {0}, {1}... replaced by the values. */
template <typename... Values>
juce::String loc (const char* french, const Values&... values)
{
    if constexpr (sizeof... (values) == 0)
        return juce::String::fromUTF8 (i18n::tr (french));
    else
    {
        const std::string texts[] { i18n::toText (values)... };
        return juce::String::fromUTF8 (i18n::fill (i18n::tr (french), texts).c_str());
    }
}

/** A name of a table of the core (UTF-8). */
inline juce::String loc (std::string_view french)     { return juce::String::fromUTF8 (i18n::tr (french).c_str()); }
inline juce::String loc (const std::string& french)   { return loc (std::string_view (french)); }

/** A decimal number written as the language does. */
inline juce::String decimal (const juce::String& number) { return number.replaceCharacter ('.', static_cast<juce::juce_wchar> (i18n::decimalSeparator())); }
inline juce::String decimal (double number, int places)  { return decimal (juce::String (number, places)); }

} // namespace mbox
