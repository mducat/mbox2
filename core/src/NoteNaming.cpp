#include "mbox/theory/NoteNaming.h"
#include "mbox/i18n/Translation.h"

#include <array>
#include <atomic>

namespace mbox::theory
{

namespace
{
    std::atomic<NoteNaming> currentNaming { NoteNaming::English };

    constexpr std::array<std::string_view, 7> kEnglish { "C", "D", "E", "F", "G", "A", "B" };
    // "R\xC3\xA9" = "Ré" in UTF-8 (escaped so the source encoding does not matter).
    constexpr std::array<std::string_view, 7> kSolfege { "Do", "R\xC3\xA9", "Mi", "Fa", "Sol", "La", "Si" };

    // The solfege of the language shown: Spanish, Italian (and the others) write "Re", Portuguese has its own accents.
    constexpr std::array<std::string_view, 7> kSolfegePlain { "Do", "Re", "Mi", "Fa", "Sol", "La", "Si" };
    constexpr std::array<std::string_view, 7> kSolfegePortuguese { "D\xC3\xB3", "R\xC3\xA9", "Mi", "F\xC3\xA1", "Sol", "L\xC3\xA1", "Si" };

    constexpr int wrap (int i) noexcept
    {
        const int r = i % 7;
        return r < 0 ? r + 7 : r;
    }

    const std::array<std::string_view, 7>& table (NoteNaming n) noexcept
    {
        if (n == NoteNaming::English)
            return kEnglish;
        switch (i18n::language())
        {
            case i18n::Language::french:     return kSolfege;
            case i18n::Language::portuguese: return kSolfegePortuguese;
            default:                         return kSolfegePlain;
        }
    }

    /** Letter index and length of the note name at the start of `s` in naming `n` (solfege of any language), or {-1, 0}. */
    std::pair<int, std::size_t> matchAt (std::string_view s, NoteNaming n) noexcept
    {
        // Longest match first ("Sol" before "Si" is not ambiguous, but keep it general).
        int best = -1;
        std::size_t bestLen = 0;
        const auto look = [&] (const std::array<std::string_view, 7>& names)
        {
            for (int i = 0; i < 7; ++i)
            {
                const auto name = names[static_cast<std::size_t> (i)];
                if (name.size() > bestLen && s.starts_with (name))
                {
                    best = i;
                    bestLen = name.size();
                }
            }
        };
        if (n == NoteNaming::English)
        {
            look (kEnglish);
        }
        else
        {
            look (kSolfege);
            look (kSolfegePlain);
            look (kSolfegePortuguese);
        }
        return { best, bestLen };
    }

    /** Rewrites the names of `text`; `write` gives the new name of a letter. */
    template <typename Write>
    std::string rewriteNames (std::string_view text, NoteNaming from, Write&& write)
    {
        std::string out;
        out.reserve (text.size() + 8);

        std::size_t i = 0;
        bool atNameStart = true;
        while (i < text.size())
        {
            if (atNameStart)
            {
                atNameStart = false;
                if (const auto [letter, len] = matchAt (text.substr (i), from); letter >= 0)
                {
                    out += write (letter);
                    i += len;
                    continue;
                }
            }
            const char c = text[i++];
            out += c;
            atNameStart = (c == '/' || c == '|');
        }
        return out;
    }
} // namespace

void setNoteNaming (NoteNaming naming) noexcept { currentNaming.store (naming, std::memory_order_relaxed); }
NoteNaming noteNaming() noexcept                { return currentNaming.load (std::memory_order_relaxed); }

std::string letterName (int letterIndex, NoteNaming naming)
{
    return std::string (table (naming)[static_cast<std::size_t> (wrap (letterIndex))]);
}

std::string letterName (int letterIndex)
{
    return letterName (letterIndex, noteNaming());
}

int letterIndexOf (std::string_view name) noexcept
{
    const auto solfege = matchAt (name, NoteNaming::Solfege);
    if (solfege.first >= 0)
        return solfege.first;
    return matchAt (name, NoteNaming::English).first;
}

std::string convertNoteNames (std::string_view text, NoteNaming from, NoteNaming to)
{
    if (from == NoteNaming::English && to == NoteNaming::English)
        return std::string (text);
    return rewriteNames (text, from, [to] (int letter) { return letterName (letter, to); });
}

std::string storedNoteNames (std::string_view text, NoteNaming naming)
{
    if (naming == NoteNaming::English)
        return std::string (text);
    return rewriteNames (text, naming, [] (int letter) { return std::string (kSolfege[static_cast<std::size_t> (letter)]); });
}

} // namespace mbox::theory
