#include "mbox/i18n/Translation.h"

#include "Catalogues.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <initializer_list>
#include <unordered_map>

namespace mbox::i18n
{

namespace
{
    std::atomic<Language> currentLanguage { Language::french };

    struct Info
    {
        const char* code;
        const char* name;
        std::span<const Entry> (*entries)() noexcept;
    };

    constexpr std::array<Info, std::size (kLanguages)> kInfos { {
        { "fr", "Français", catalogues::french },
        { "en", "English", catalogues::english },
        { "de", "Deutsch", catalogues::german },
        { "es", "Español", catalogues::spanish },
        { "it", "Italiano", catalogues::italian },
        { "pt", "Português", catalogues::portuguese },
        { "pl", "Polski", catalogues::polish },
    } };

    const Info& info (Language l) noexcept { return kInfos[static_cast<std::size_t> (l)]; }

    using Map = std::unordered_map<std::string_view, const char*>;

    const Map& mapOf (Language l)
    {
        static const auto maps = []
        {
            std::array<Map, std::size (kLanguages)> all;
            for (const auto language : kLanguages)
            {
                auto& map = all[static_cast<std::size_t> (language)];
                const auto entries = catalogue (language);
                map.reserve (entries.size());
                for (const auto& e : entries)
                    map.emplace (e.french, e.translation);
            }
            return all;
        }();
        return maps[static_cast<std::size_t> (l)];
    }

    const char* find (Language l, std::string_view french)
    {
        const auto& map = mapOf (l);
        const auto it = map.find (french);
        return it != map.end() ? it->second : nullptr;
    }

    /** Which form of {0|one|few|many|fraction} goes with a number: 1 | 2, 3, 4, 22... | 0, 5, 12... | 2,5. */
    std::size_t pluralForm (std::string_view number)
    {
        if (! number.empty() && number.front() == '-')
            number.remove_prefix (1);
        const auto digits = std::min (number.find_first_not_of ("0123456789"), number.size());
        if (digits == 0)
            return 2;
        if (digits + 1 < number.size() && (number[digits] == ',' || number[digits] == '.'))
            return 3;
        if (number.substr (0, digits) == "1")
            return 0;
        const char unit = number[digits - 1];
        const bool teen = digits > 1 && number[digits - 2] == '1';
        return unit >= '2' && unit <= '4' && ! teen ? 1 : 2;
    }

    /** The form at `index` in "one|few|many"; the last one when there are fewer. */
    std::string_view formAt (std::string_view forms, std::size_t index)
    {
        for (;;)
        {
            const auto bar = forms.find ('|');
            if (index == 0 || bar == std::string_view::npos)
                return forms.substr (0, bar);
            forms.remove_prefix (bar + 1);
            --index;
        }
    }
} // namespace

const char* code (Language l) noexcept       { return info (l).code; }
const char* nativeName (Language l) noexcept { return info (l).name; }

std::optional<Language> fromCode (std::string_view text) noexcept
{
    if (text.size() < 2 || (text.size() > 2 && text[2] != '-' && text[2] != '_'))
        return std::nullopt;
    const auto lower = [] (char c) { return c >= 'A' && c <= 'Z' ? static_cast<char> (c - 'A' + 'a') : c; };
    for (const auto l : kLanguages)
        if (lower (text[0]) == code (l)[0] && lower (text[1]) == code (l)[1])
            return l;
    return std::nullopt;
}

void setLanguage (Language l) noexcept { currentLanguage.store (l, std::memory_order_relaxed); }
Language language() noexcept           { return currentLanguage.load (std::memory_order_relaxed); }

const char* tr (const char* french) noexcept
{
    const auto* found = find (language(), french);
    return found != nullptr ? found : french;
}

std::string tr (std::string_view french)
{
    const auto* found = find (language(), french);
    return found != nullptr ? std::string (found) : std::string (french);
}

bool isPlural (double count) noexcept
{
    return language() == Language::french ? std::abs (count) >= 2.0 : std::abs (count) != 1.0;
}

char decimalSeparator() noexcept { return language() == Language::english ? '.' : ','; }

std::string insideSentence (std::string name)
{
    const std::string_view first = std::string_view (name).substr (0, name.find (' '));
    const auto endsWithOneOf = [first] (std::initializer_list<std::string_view> ends)
    {
        for (const auto end : ends)
            if (first.ends_with (end))
                return true;
        return false;
    };
    if (name.empty()
        || (language() == Language::english && endsWithOneOf ({ "ian", "ean" }))                                          // Dorian, Aeolian
        || (language() == Language::german && ! endsWithOneOf ({ "isch", "isches", "iches", "\xC3\x9Fig", "iert" }))) // the nouns keep their capital
        return name;

    const auto letter = static_cast<unsigned char> (name[0]);
    if (letter >= 'A' && letter <= 'Z')
        name[0] = static_cast<char> (letter + 0x20);
    else if (letter == 0xC3 && name.size() > 1 && static_cast<unsigned char> (name[1]) < 0x9F) // the accented letters of UTF-8
        name[1] = static_cast<char> (static_cast<unsigned char> (name[1]) | 0x20);
    else if (letter == 0xC5 && name.size() > 1 && name[1] == '\x81') // the Polish letters
        name[1] = '\x82';
    else if (letter == 0xC5 && name.size() > 1 && (name[1] == '\x9A' || name[1] == '\xB9' || name[1] == '\xBB'))
        ++name[1];
    else if (letter == 0xC4 && name.size() > 1 && name[1] == '\x86')
        name[1] = '\x87';
    return name;
}

bool hasTranslation (Language l, std::string_view french) noexcept
{
    return find (l, french) != nullptr || (l == Language::french && french.find ("@@") == std::string_view::npos);
}

std::span<const Entry> catalogue (Language l) noexcept { return info (l).entries(); }

std::string fill (std::string_view text, std::span<const std::string> values)
{
    std::string out;
    out.reserve (text.size() + 16 * values.size());
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '{' && i + 2 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9')
        {
            std::size_t end = i + 1, index = 0;
            while (end < text.size() && text[end] >= '0' && text[end] <= '9')
                index = index * 10 + static_cast<std::size_t> (text[end++] - '0');
            if (end < text.size() && text[end] == '}' && index < values.size())
            {
                out += values[index];
                i = end;
                continue;
            }
            if (end < text.size() && text[end] == '|' && index < values.size())
                if (const auto close = text.find ('}', end); close != std::string_view::npos)
                {
                    out += formAt (text.substr (end + 1, close - end - 1), pluralForm (values[index]));
                    i = close;
                    continue;
                }
        }
        out += text[i];
    }
    return out;
}

} // namespace mbox::i18n
