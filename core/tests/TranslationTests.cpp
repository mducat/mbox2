#include <mbox/analysis/TimbreScale.h>
#include <mbox/i18n/Translation.h>
#include <mbox/instrument/Fretboard.h>
#include <mbox/rhythm/Rhythm.h>
#include <mbox/theory/FamousProgressions.h>
#include <mbox/theory/Form.h>
#include <mbox/theory/JustIntonation.h>
#include <mbox/theory/NoteNaming.h>
#include <mbox/theory/PieceLibrary.h>
#include <mbox/theory/Scale.h>
#include <mbox/theory/StylePiece.h>
#include <mbox/theory/ToneRow.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>
#include <string>

using namespace mbox;
using i18n::Language;
using i18n::ScopedLanguage;

namespace
{

/** The {0}, {1}... of a text, without the plurals {0|one|few|many}. */
std::set<std::string> placeholders (std::string_view text)
{
    std::set<std::string> found;
    for (auto at = text.find ('{'); at != std::string_view::npos; at = text.find ('{', at + 1))
        if (const auto end = text.find ('}', at); end != std::string_view::npos)
            if (const auto name = text.substr (at, end - at + 1); name.find ('|') == std::string_view::npos)
                found.insert (std::string (name));
    return found;
}

void checkTranslated (std::string_view french)
{
    if (french.find_first_not_of ("iIvVb7 \xE2\x80\x93") == std::string_view::npos) // nothing, or numerals: "I \xE2\x80\x93 bVII \xE2\x80\x93 IV"
        return;
    INFO (french);
    for (const auto language : i18n::kLanguages)
        CHECK (i18n::hasTranslation (language, french));
}

} // namespace

TEST_CASE ("The catalogues hold the same texts in every language", "[i18n]")
{
    std::set<std::string_view> english;
    for (const auto& e : i18n::catalogue (Language::english))
        english.insert (e.french);
    CHECK (english.size() > 3000);

    for (const auto language : i18n::kLanguages)
    {
        INFO (i18n::code (language));
        std::set<std::string_view> keys;
        for (const auto& e : i18n::catalogue (language))
        {
            INFO (e.french);
            if (! keys.insert (e.french).second)
                FAIL_CHECK ("twice in the catalogue");
            if (*e.translation == 0 || placeholders (e.french) != placeholders (e.translation))
                FAIL_CHECK ("empty, or not the same values: " << e.translation);
        }
        if (language == Language::french) // only the keys with a context
        {
            CHECK (std::all_of (keys.begin(), keys.end(), [] (auto k) { return k.find ("@@") != std::string_view::npos; }));
            for (const auto key : english)
                if (key.find ("@@") != std::string_view::npos)
                    CHECK (keys.contains (key));
        }
        else
        {
            CHECK (keys == english);
        }
    }
}

TEST_CASE ("The tables of the core are translated", "[i18n]")
{
    for (const auto* scale : theory::scales::all())
    {
        checkTranslated (scale->label.empty() ? scale->name : scale->label);
        checkTranslated (scale->description);
    }
    for (const auto& family : theory::scales::families())
    {
        checkTranslated (family.label);
        checkTranslated (family.description);
    }
    for (const auto& p : theory::famousProgressions())
    {
        checkTranslated (p.name);
        checkTranslated (p.description);
        checkTranslated (p.examples);
    }
    for (const auto& p : theory::pieceLibrary())
    {
        checkTranslated (p.title);
        checkTranslated (p.description);
        if (p.genre == theory::PieceGenre::Traditional || p.genre == theory::PieceGenre::Style) // the others are names
            checkTranslated (p.author);
    }
    for (const auto style : theory::kPieceStyles)
    {
        const auto p = theory::generateStylePiece (style, 0);
        checkTranslated (p.description);
        checkTranslated (p.author);
    }
    for (const auto& row : theory::famousRows())
        checkTranslated (row.name);
    for (const auto& comma : theory::ji::commas (13))
    {
        checkTranslated (comma.name);
        checkTranslated (comma.meaning);
    }
    for (const auto& preset : analysis::spectrumPresets())
    {
        checkTranslated (preset.name);
        checkTranslated (preset.description);
    }
    for (const auto* tuning : instrument::stringTunings::presets())
        checkTranslated (tuning->name);
    for (const auto& timeline : rhythm::timelines())
    {
        checkTranslated (timeline.name);
        checkTranslated (timeline.description);
    }
    for (const auto& groove : rhythm::grooves())
    {
        checkTranslated (groove.name);
        for (const auto& line : groove.lines)
            checkTranslated (line.name);
    }
}

TEST_CASE ("Translating a text", "[i18n]")
{
    CHECK (i18n::language() == Language::french);
    CHECK (std::string (tr ("Cadence rompue")) == "Cadence rompue");
    CHECK (std::string (tr ("forte@@progression")) == "forte");

    const ScopedLanguage english (Language::english);
    CHECK (std::string (tr ("Majeur")) == "Major");
    CHECK (std::string (tr ("forte@@progression")) == "strong");
    CHECK (std::string (tr ("Un texte absent")) == "Un texte absent");
    CHECK (tr (std::string_view ("Bloc de Mathilde")) == "Bloc de Mathilde");
    {
        const ScopedLanguage german (Language::german);
        CHECK (std::string (tr ("Majeur")) == "Dur");
    }
    CHECK (i18n::language() == Language::english);
}

TEST_CASE ("The values of a text", "[i18n]")
{
    const std::string values[] { "a", "{0}", "c" };
    CHECK (i18n::fill ("{1} then {0}", values) == "{0} then a");
    CHECK (i18n::fill ("{2}{2} {3} {x} {", values) == "cc {3} {x} {");
    CHECK (trf ("{0} accords", 3) == "3 accords");
    const ScopedLanguage english (Language::english);
    CHECK (trf ("{0} accords", 3) == "3 chords");
}

TEST_CASE ("The plurals of a text", "[i18n]")
{
    const auto notes = [] (const std::string& count)
    {
        const std::string values[] { count };
        return i18n::fill ("{0} {0|nuta|nuty|nut|nuty}", values);
    };
    CHECK (notes ("1") == "1 nuta");
    CHECK (notes ("2") == "2 nuty");
    CHECK (notes ("4") == "4 nuty");
    CHECK (notes ("5") == "5 nut");
    CHECK (notes ("0") == "0 nut");
    CHECK (notes ("12") == "12 nut");
    CHECK (notes ("21") == "21 nut");
    CHECK (notes ("22") == "22 nuty");
    CHECK (notes ("112") == "112 nut");
    CHECK (notes ("1,5") == "1,5 nuty");

    const std::string one[] { "3" };
    CHECK (i18n::fill ("{1|a|b|c} {0|a|b", one) == "{1|a|b|c} {0|a|b"); // no such value, or not closed: left as is
    CHECK (i18n::fill ("{0|a|b}", one) == "b");

    const ScopedLanguage polish (Language::polish);
    CHECK (trf ("{0} accords", 1) == "1 akord");
    CHECK (trf ("{0} accords", 3) == "3 akordy");
    CHECK (trf ("{0} accords", 8) == "8 akord\xC3\xB3w");
}

TEST_CASE ("Codes, plurals and decimals of the languages", "[i18n]")
{
    CHECK (i18n::fromCode ("fr") == Language::french);
    CHECK (i18n::fromCode ("pt-BR") == Language::portuguese);
    CHECK (i18n::fromCode ("ES_mx") == Language::spanish);
    CHECK (i18n::fromCode ("pl_PL") == Language::polish);
    CHECK_FALSE (i18n::fromCode ("ja"));
    CHECK_FALSE (i18n::fromCode ("deu"));
    CHECK_FALSE (i18n::fromCode (""));

    CHECK_FALSE (i18n::isPlural (0));
    CHECK_FALSE (i18n::isPlural (1));
    CHECK (i18n::isPlural (2));
    CHECK (i18n::decimalSeparator() == ',');
    const ScopedLanguage english (Language::english);
    CHECK (i18n::isPlural (0));
    CHECK_FALSE (i18n::isPlural (1));
    CHECK (i18n::decimalSeparator() == '.');
}

TEST_CASE ("What projects save does not depend on the language", "[i18n][saves]")
{
    // The ids of the scales stay, their names follow.
    CHECK (theory::scales::dorian.displayName() == "Dorien");
    for (const auto language : i18n::kLanguages)
    {
        INFO (i18n::code (language));
        const ScopedLanguage scope (language);
        CHECK (theory::scales::dorian.name == "Dorian");

        // The labels of the sections are saved in French.
        for (const std::string label : { "Couplet", "Refrain", "Pont", "Intro", "Coda", "A", "Couplet 2", "Mon passage" })
            CHECK (theory::canonicalSectionLabel (theory::displaySectionLabel (label)) == label);

        // So is the solfege, and the names written in any language are read.
        using theory::NoteNaming;
        CHECK (theory::storedNoteNames ("Dm7/A", NoteNaming::English) == "Dm7/A");
        const auto shown = theory::convertNoteNames ("Dm7/A", NoteNaming::English, NoteNaming::Solfege);
        CHECK (theory::storedNoteNames (shown, NoteNaming::Solfege) == "R\xC3\xA9m7/La");
        CHECK (theory::convertNoteNames (shown, NoteNaming::Solfege, NoteNaming::English) == "Dm7/A");
        CHECK (theory::convertNoteNames ("R\xC3\xA9m7/La", NoteNaming::Solfege, NoteNaming::English) == "Dm7/A");
    }
}

TEST_CASE ("The names inside a sentence", "[i18n]")
{
    using i18n::insideSentence;
    CHECK (insideSentence ("Dorien") == "dorien");
    CHECK (insideSentence ("\xC3\x89olien") == "\xC3\xA9olien");
    CHECK (insideSentence ("").empty());
    {
        const ScopedLanguage english (Language::english);
        CHECK (insideSentence ("Dorian") == "Dorian");
        CHECK (insideSentence ("Harmonic minor") == "harmonic minor");
    }
    {
        const ScopedLanguage polish (Language::polish);
        CHECK (insideSentence ("Dorycka") == "dorycka");
        CHECK (insideSentence ("\xC5\x81uk") == "\xC5\x82uk");
        CHECK (insideSentence ("\xC5\x9A" "r") == "\xC5\x9B" "r");
        CHECK (insideSentence ("\xC4\x86w") == "\xC4\x87w");
    }
    const ScopedLanguage german (Language::german);
    CHECK (insideSentence ("Dur") == "Dur");
    CHECK (insideSentence ("Dorisch") == "dorisch");
    CHECK (insideSentence ("Nat\xC3\xBCrliches Moll") == "nat\xC3\xBCrliches Moll");
    CHECK (insideSentence ("\xC3\x9C" "berm\xC3\xA4\xC3\x9Fig") == "\xC3\xBC" "berm\xC3\xA4\xC3\x9Fig");
}
