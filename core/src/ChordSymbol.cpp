#include "mbox/theory/ChordSymbol.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <set>

namespace mbox::theory
{

namespace
{
    bool startsWith (std::string_view s, std::size_t i, std::string_view prefix) noexcept
    {
        return s.substr (i, prefix.size()) == prefix;
    }

    bool startsWithNoCase (std::string_view s, std::size_t i, std::string_view prefix) noexcept
    {
        if (s.size() < i + prefix.size())
            return false;
        for (std::size_t k = 0; k < prefix.size(); ++k)
            if (std::tolower (static_cast<unsigned char> (s[i + k])) != std::tolower (static_cast<unsigned char> (prefix[k])))
                return false;
        return true;
    }

    std::string replaceAll (std::string s, std::string_view from, std::string_view to)
    {
        for (std::size_t pos = 0; (pos = s.find (from, pos)) != std::string::npos; pos += to.size())
            s.replace (pos, from.size(), to);
        return s;
    }

    /** Unicode accidentals and signs in ASCII, spaces removed. */
    std::string cleanedUp (std::string_view text)
    {
        std::string s;
        for (const char c : text)
            if (! std::isspace (static_cast<unsigned char> (c)))
                s += c;

        s = replaceAll (std::move (s), "\xe2\x99\xad", "b");     // ♭
        s = replaceAll (std::move (s), "\xe2\x99\xaf", "#");     // ♯
        s = replaceAll (std::move (s), "\xe2\x99\xae", "");      // ♮
        s = replaceAll (std::move (s), "\xe2\x88\x92", "-");     // − (minus sign)
        s = replaceAll (std::move (s), "\xe2\x80\x93", "-");     // – (en dash)
        s = replaceAll (std::move (s), "\xc3\xb8" "7", "m7b5");  // ø7
        s = replaceAll (std::move (s), "\xc3\x98" "7", "m7b5");  // Ø7
        s = replaceAll (std::move (s), "\xc3\xb8", "m7b5");      // ø
        s = replaceAll (std::move (s), "\xc3\x98", "m7b5");      // Ø
        s = replaceAll (std::move (s), "\xce\x94", "maj");       // Δ
        s = replaceAll (std::move (s), "\xe2\x88\x86", "maj");   // ∆
        s = replaceAll (std::move (s), "\xe2\x96\xb3", "maj");   // △
        s = replaceAll (std::move (s), "\xc2\xb0", "dim");       // °
        s = replaceAll (std::move (s), "\xc2\xba", "dim");       // º
        return s;
    }

    struct NoteName
    {
        int letter = 0;      // 0 = C .. 6 = B
        int semitone = 0;    // 0..11
        std::string accidentals;
        std::size_t length = 0;
    };

    constexpr std::array<int, 7> kLetterSemitones { 0, 2, 4, 5, 7, 9, 11 };

    /** A note name at the start of s: English letter or solfege syllable, then b / # accidentals. */
    std::optional<NoteName> readNoteName (std::string_view s, bool solfegeNames, bool solfegeDo)
    {
        NoteName n;
        n.letter = -1;

        // Solfege ("Sol" before "Si"...), "Do" only when solfegeDo (else D diminished).
        static const std::array<std::pair<std::string_view, int>, 12> solfege { {
            { "sol", 4 }, { "r\xc3\xa9", 1 }, { "R\xc3\xa9", 1 }, { "do", 0 }, { "re", 1 }, { "mi", 2 }, { "fa", 3 }, { "la", 5 }, { "si", 6 },
            { "d\xc3\xb3", 0 }, { "f\xc3\xa1", 3 }, { "l\xc3\xa1", 5 } // Portuguese
        } };
        for (const auto& [name, letter] : solfege)
        {
            if (! solfegeNames || ! startsWithNoCase (s, 0, name))
                continue;
            if (letter == 0 && ! solfegeDo)
                continue;
            n.letter = letter;
            n.length = name.size();
            break;
        }

        if (n.letter < 0)
        {
            if (s.empty())
                return std::nullopt;
            const char c = static_cast<char> (std::toupper (static_cast<unsigned char> (s.front())));
            if (c < 'A' || c > 'G')
                return std::nullopt;
            n.letter = c >= 'C' ? c - 'C' : c - 'A' + 5;
            n.length = 1;
        }

        int semitone = kLetterSemitones[static_cast<std::size_t> (n.letter)];
        while (n.length < s.size() && (s[n.length] == 'b' || s[n.length] == '#'))
        {
            semitone += s[n.length] == '#' ? 1 : -1;
            n.accidentals += s[n.length];
            ++n.length;
            if (n.accidentals.size() == 2)
                break;
        }
        n.semitone = ((semitone % 12) + 12) % 12;
        return n;
    }

    /** Reads digits at s[i]; returns 0 if there are none. */
    int readNumber (std::string_view s, std::size_t& i) noexcept
    {
        int value = 0;
        std::size_t k = i;
        while (k < s.size() && std::isdigit (static_cast<unsigned char> (s[k])) && k - i < 2)
            value = value * 10 + (s[k++] - '0');
        if (k == i)
            return 0;
        i = k;
        return value;
    }

    /** Semitones above the root of a degree (2, 4, 6, 9, 11, 13...) with an accidental (-1, 0, +1); -1 if no such degree. */
    int degreeSemitones (int degree, int accidental) noexcept
    {
        int base = -1;
        switch (degree)
        {
            case 2:  base = 2;  break;
            case 3:  base = 4;  break;
            case 4:  base = 5;  break;
            case 5:  base = 7;  break;
            case 6:  base = 9;  break;
            case 7:  base = 10; break; // "add7" / "b7"
            case 9:  base = 14; break;
            case 11: base = 17; break;
            case 13: base = 21; break;
            default: return -1;
        }
        return base + accidental;
    }

    struct Quality
    {
        enum class Third { major, minor, sus2, sus4, none } third = Third::major;
        enum class Fifth { perfect, diminished, augmented } fifth = Fifth::perfect;
        bool power = false;
        bool diminished = false;   // "dim" / "o": dim7 when a seventh is asked
        bool majorSeventh = false; // M / maj / Δ seen
        bool majWord = false;      // "maj", "Δ", "^": maj alone means maj7
        bool sixth = false;
        int extension = 0;         // 7, 9, 11, 13
        bool alt = false;
        bool noThird = false, noFifth = false;
        std::set<int> alterations; // semitones above the root (b5 = 6, #9 = 15...)
        std::set<int> adds;        // semitones above the root
        bool qualitySet = false;   // a triad quality was read (m, dim, aug, sus)
    };

    /** Reads the quality part of a symbol (after the root, before the slash bass). */
    bool readQuality (std::string_view s, Quality& q, std::string& error)
    {
        std::size_t i = 0;
        auto fail = [&] (std::string_view what)
        {
            error = trf ("« {0} » non reconnu", what);
            return false;
        };

        while (i < s.size())
        {
            const char c = s[i];
            const bool noNumberYet = q.extension == 0 && ! q.sixth && ! q.power;

            if (c == '(' || c == ')' || c == ',' || c == '[' || c == ']')
            {
                ++i;
                continue;
            }
            if (startsWith (s, i, "maj") || startsWith (s, i, "Maj") || startsWith (s, i, "MAJ"))
            {
                q.majorSeventh = q.majWord = true;
                i += 3;
                continue;
            }
            if (startsWith (s, i, "Ma") && ! startsWith (s, i, "Maj"))
            {
                q.majorSeventh = true;
                i += 2;
                continue;
            }
            if (c == 'M' || c == '^')
            {
                q.majorSeventh = true;
                q.majWord = q.majWord || c == '^';
                ++i;
                continue;
            }
            if (startsWith (s, i, "min") || startsWith (s, i, "mi") || c == 'm' || (c == '-' && noNumberYet && ! q.qualitySet))
            {
                if (q.qualitySet && q.third != Quality::Third::minor)
                    return fail (s.substr (i));
                q.third = Quality::Third::minor;
                q.qualitySet = true;
                i += startsWith (s, i, "min") ? 3 : startsWith (s, i, "mi") ? 2 : 1;
                continue;
            }
            if (startsWith (s, i, "aug") || (c == '+' && noNumberYet && ! q.qualitySet
                                             && ! (i + 1 < s.size() && std::isdigit (static_cast<unsigned char> (s[i + 1])) && s[i + 1] != '7')))
            {
                q.fifth = Quality::Fifth::augmented;
                q.qualitySet = true;
                i += c == '+' ? 1 : 3;
                continue;
            }
            if (startsWith (s, i, "sus"))
            {
                i += 3;
                if (i < s.size() && s[i] == '2')
                {
                    q.third = Quality::Third::sus2;
                    ++i;
                }
                else
                {
                    q.third = Quality::Third::sus4;
                    if (i < s.size() && s[i] == '4')
                        ++i;
                }
                q.qualitySet = true;
                continue;
            }
            if (startsWith (s, i, "alt"))
            {
                q.alt = true;
                if (q.extension < 7)
                    q.extension = 7;
                i += 3;
                continue;
            }
            if (startsWith (s, i, "add"))
            {
                i += 3;
                int accidental = 0;
                if (i < s.size() && (s[i] == 'b' || s[i] == '#' || s[i] == '+' || s[i] == '-'))
                    accidental = (s[i++] == 'b' || s[i - 1] == '-') ? -1 : 1;
                const int degree = readNumber (s, i);
                const int semis = degreeSemitones (degree, accidental);
                if (semis < 0)
                    return fail ("add" + std::string (s.substr (i)));
                q.adds.insert (semis);
                continue;
            }
            if (startsWith (s, i, "omit") || startsWith (s, i, "no"))
            {
                i += startsWith (s, i, "omit") ? 4 : 2;
                const int degree = readNumber (s, i);
                if (degree == 3)
                    q.noThird = true;
                else if (degree == 5)
                    q.noFifth = true;
                else
                    return fail ("no" + std::to_string (degree));
                continue;
            }
            if (startsWith (s, i, "dim") || c == 'o')
            {
                q.third = Quality::Third::minor;
                q.fifth = Quality::Fifth::diminished;
                q.qualitySet = true;
                q.diminished = true;
                i += c == 'o' ? 1 : 3;
                continue;
            }
            if (c == 'b' || c == '#' || c == '+' || c == '-')
            {
                const int accidental = (c == 'b' || c == '-') ? -1 : 1;
                ++i;
                const int degree = readNumber (s, i);
                if (degree == 5)
                    q.fifth = accidental < 0 ? Quality::Fifth::diminished : Quality::Fifth::augmented;
                else if (degree == 6)
                    q.alterations.insert (accidental < 0 ? 8 : 10);
                else if (degree == 4)
                    q.alterations.insert (accidental < 0 ? 4 : 6);
                else if (degree == 9 || degree == 11 || degree == 13)
                    q.alterations.insert (degreeSemitones (degree, accidental));
                else
                    return fail (s.substr (i == 0 ? 0 : i - 1));
                if (q.extension == 0 && ! q.sixth && degree != 5 && degree != 4 && degree != 6)
                    q.extension = 7; // "C(b9)" alone reads as C7(b9)
                continue;
            }
            if (std::isdigit (static_cast<unsigned char> (c)))
            {
                // 6/9 or 69
                if (startsWith (s, i, "6/9") || startsWith (s, i, "69"))
                {
                    q.sixth = true;
                    q.adds.insert (14);
                    i += startsWith (s, i, "6/9") ? 3 : 2;
                    continue;
                }
                const int number = readNumber (s, i);
                switch (number)
                {
                    case 2:  q.adds.insert (2); break;
                    case 4:  q.third = Quality::Third::sus4; q.qualitySet = true; break;
                    case 5:
                        if (q.qualitySet || q.extension != 0)
                            return fail ("5");
                        q.power = true;
                        break;
                    case 6:  q.sixth = true; break;
                    case 7: case 9: case 11: case 13:
                        q.extension = std::max (q.extension, number);
                        break;
                    default:
                        return fail (std::to_string (number));
                }
                continue;
            }
            return fail (s.substr (i));
        }
        return true;
    }

    std::vector<int> intervalsOf (const Quality& q)
    {
        std::set<int> notes { 0 };
        if (q.power)
        {
            notes.insert (7);
            return { notes.begin(), notes.end() };
        }

        const bool minorThird = q.third == Quality::Third::minor;
        int third = -1;
        switch (q.third)
        {
            case Quality::Third::major: third = 4; break;
            case Quality::Third::minor: third = 3; break;
            case Quality::Third::sus2:  third = 2; break;
            case Quality::Third::sus4:  third = 5; break;
            case Quality::Third::none:  break;
        }
        const int fifth = q.fifth == Quality::Fifth::diminished ? 6 : q.fifth == Quality::Fifth::augmented ? 8 : 7;

        int extension = q.extension;
        if (q.majorSeventh && extension == 0 && ! q.sixth && q.majWord)
            extension = 7; // "Cmaj", "CΔ"

        if (third >= 0 && ! q.noThird)
            notes.insert (third);
        if (! q.noFifth && ! q.alt)
            notes.insert (fifth);
        if (q.sixth)
            notes.insert (9);

        if (extension >= 7)
        {
            const bool fullyDiminished = q.diminished && ! q.majorSeventh; // "Cdim7" (but "Cm7b5" keeps its minor seventh)
            notes.insert (q.majorSeventh ? 11 : fullyDiminished ? 9 : 10);
        }
        if (extension >= 9)
            notes.insert (14);
        if (extension >= 11 && (extension == 11 || minorThird))
            notes.insert (17);
        if (extension >= 13)
            notes.insert (21);
        // An 11th over a major third clashes with it: the third is left out (C11 = C G Bb D F).
        if (extension == 11 && q.third == Quality::Third::major)
            notes.erase (4);

        if (q.alt)
            for (const int a : { 13, 15, 20 })
                notes.insert (a);

        for (const int a : q.alterations)
        {
            // An altered tension replaces the natural one.
            if (a == 13 || a == 15)
                notes.erase (14);
            if (a == 18 || a == 16)
                notes.erase (17);
            if (a == 20 || a == 22)
                notes.erase (21);
            notes.insert (a);
        }
        for (const int a : q.adds)
            notes.insert (a);

        return { notes.begin(), notes.end() };
    }
} // namespace

// ---------------------------------------------------------------------------
const ChordQuality& coreQuality (const std::vector<int>& intervals)
{
    std::set<int> pcs;
    for (const int i : intervals)
        pcs.insert (i % 12);

    const auto has = [&] (int i) { return pcs.count (i) > 0; };
    const int third = has (4) ? 4 : has (3) ? 3 : has (5) ? 5 : has (2) ? 2 : -1;
    const int fifth = has (7) ? 7 : has (6) && third == 3 ? 6 : has (8) && third == 4 ? 8 : 7;
    int seventh = has (10) ? 10 : has (11) ? 11 : -1;
    if (seventh < 0 && third == 3 && fifth == 6 && has (9))
        seventh = 9;
    const int sixth = seventh < 0 && has (9) ? 9 : -1;

    const auto match = [] (std::vector<int> core) -> const ChordQuality*
    {
        std::sort (core.begin(), core.end());
        for (const auto* q : chords::all())
            if (std::equal (q->intervals.begin(), q->intervals.end(), core.begin(), core.end()))
                return q;
        return nullptr;
    };

    if (third < 0)
        return chords::power5;

    std::vector<int> core { 0, third, fifth };
    if (seventh >= 0 || sixth >= 0)
    {
        auto full = core;
        full.push_back (seventh >= 0 ? seventh : sixth);
        if (const auto* q = match (full))
            return *q;
    }
    if (const auto* q = match (core))
        return *q;
    if (const auto* q = match ({ 0, third, 7 }))
        return *q;
    return third == 3 ? chords::minor : chords::major;
}

std::vector<int> ChordSymbol::stepsIn (int divisions) const
{
    std::vector<int> out;
    out.reserve (intervals.size());
    for (const int i : intervals)
        out.push_back (edo::fromSemitones (i, divisions));
    return out;
}

PitchClass ChordSymbol::rootIn (int divisions) const
{
    return writtenRoot ? spelledPitchIn (*writtenRoot, divisions) : root.convertedTo (divisions);
}

Chord ChordSymbol::chordIn (int divisions) const
{
    return Chord (rootIn (divisions), *quality);
}

PitchClass ChordSymbol::bassIn (int divisions) const
{
    if (! bass)
        return rootIn (divisions);
    return writtenBass ? spelledPitchIn (*writtenBass, divisions) : bass->convertedTo (divisions);
}

std::optional<ChordSymbol> parseChordSymbol (std::string_view text, std::string* error, NoteNaming naming)
{
    std::string reason;
    auto fail = [&] (std::string why) -> std::optional<ChordSymbol>
    {
        if (error != nullptr)
            *error = std::move (why);
        return std::nullopt;
    };

    const auto s = cleanedUp (text);
    if (s.empty())
        return fail (tr ("symbole vide"));

    // Solfege reading first (with "Do" only in solfege naming), then English: "Fadd9" is F add9, not Fa + "dd9".
    std::string firstReason;
    for (const bool solfege : { true, false })
    {
        const auto rootName = readNoteName (s, solfege, naming == NoteNaming::Solfege);
        if (! rootName)
            continue;

        std::string_view rest (s);
        rest.remove_prefix (rootName->length);

        // Slash bass: the last '/' followed by a note name and nothing else (not the '/' of 6/9).
        std::optional<NoteName> bassName;
        bool badBass = false;
        if (const auto slash = rest.rfind ('/'); slash != std::string_view::npos)
        {
            const auto after = rest.substr (slash + 1);
            if (auto b = readNoteName (after, true, true); b && b->length == after.size())
                bassName = b;
            else if (auto e = readNoteName (after, false, false); e && e->length == after.size())
                bassName = e;
            else if (! (slash > 0 && rest[slash - 1] == '6' && ! after.empty() && after.front() == '9'))
            {
                reason = trf ("basse « {0} » inconnue", after);
                badBass = true;
            }
            if (bassName)
                rest = rest.substr (0, slash);
        }

        Quality q;
        if (badBass || ! readQuality (rest, q, reason))
        {
            if (firstReason.empty())
                firstReason = reason;
            continue;
        }

        ChordSymbol out;
        out.root = PitchClass (rootName->semitone);
        if (bassName && bassName->semitone != rootName->semitone)
            out.bass = PitchClass (bassName->semitone);
        const auto written = [] (const NoteName& n)
        {
            return SpelledPitchClass { letterAt (n.letter), static_cast<int> (std::count (n.accidentals.begin(), n.accidentals.end(), '#'))
                                                                - static_cast<int> (std::count (n.accidentals.begin(), n.accidentals.end(), 'b')) };
        };
        out.writtenRoot = written (*rootName);
        out.writtenBass = written (bassName ? *bassName : *rootName);
        out.intervals = intervalsOf (q);
        out.quality = &coreQuality (out.intervals);

        out.text = letterName (rootName->letter, naming) + rootName->accidentals + std::string (rest);
        if (bassName)
            out.text += "/" + letterName (bassName->letter, naming) + bassName->accidentals;
        return out;
    }
    return fail (firstReason.empty() ? std::string (tr ("pas de note au début")) : firstReason);
}

// ---------------------------------------------------------------------------
namespace
{
    /** `count` parts of `units`, the first ones one bigger when it does not divide. */
    std::vector<int> split (int units, int count)
    {
        std::vector<int> parts (static_cast<std::size_t> (count), units / count);
        for (int k = 0; k < units % count; ++k)
            ++parts[static_cast<std::size_t> (k)];
        return parts;
    }

    std::vector<std::string_view> tokens (std::string_view text)
    {
        std::vector<std::string_view> out;
        std::size_t i = 0;
        while (i < text.size())
        {
            const char c = text[i];
            if (std::isspace (static_cast<unsigned char> (c)) || c == ',' || c == ';')
            {
                ++i;
                continue;
            }
            if (c == '|')
            {
                out.push_back (text.substr (i, 1));
                ++i;
                continue;
            }
            std::size_t j = i;
            int depth = 0; // commas inside parentheses belong to the symbol: C7(b9,#11)
            while (j < text.size())
            {
                const char d = text[j];
                if (d == '(')
                    ++depth;
                else if (d == ')')
                    depth = std::max (0, depth - 1);
                else if (std::isspace (static_cast<unsigned char> (d)) || d == '|' || d == ';' || (d == ',' && depth == 0))
                    break;
                ++j;
            }
            out.push_back (text.substr (i, j - i));
            i = j;
        }
        return out;
    }

    bool isHold (std::string_view t) noexcept { return t == "/" || t == "." || t == "-" || t == "_"; }
} // namespace

std::vector<int> barShares (const TimeSignature& meter, int shares)
{
    const int bar = meter.barTicks();
    const int beat = meter.beatTicks();
    const int eighth = kTicksPerQuarter / 2;
    for (const int unit : { beat, meter.unitTicks(), eighth })
    {
        if (unit <= 0 || bar % unit != 0 || bar / unit < shares)
            continue;
        auto parts = split (bar / unit, shares);
        for (auto& p : parts)
            p *= unit;
        return parts;
    }
    return split (bar, shares);
}

ParsedProgression parseChordProgression (std::string_view text, const TimeSignature& meter, NoteNaming naming)
{
    ParsedProgression out;
    const auto all = tokens (text);
    const bool bars = std::find (all.begin(), all.end(), std::string_view ("|")) != all.end();

    // Each chord with its number of shares (holds add one).
    struct Item
    {
        ChordSymbol symbol;
        int shares = 1;
    };

    if (! bars)
    {
        std::vector<Item> items;
        for (const auto t : all)
        {
            if (isHold (t) || t == "%")
            {
                if (items.empty())
                    out.errors.push_back ({ std::string (t), tr ("rien à prolonger") });
                else if (t == "%")
                    items.push_back (items.back());
                else
                    ++items.back().shares;
                continue;
            }
            std::string reason;
            if (auto c = parseChordSymbol (t, &reason, naming))
                items.push_back ({ std::move (*c), 1 });
            else
                out.errors.push_back ({ std::string (t), reason });
        }
        for (auto& item : items)
            out.chords.push_back ({ std::move (item.symbol), item.shares == 1 ? 0 : item.shares * meter.barTicks() });
        return out;
    }

    std::vector<std::vector<Item>> barItems (1);
    for (const auto t : all)
    {
        auto& bar = barItems.back();
        if (t == "|")
        {
            if (! bar.empty())
                barItems.emplace_back();
            continue;
        }
        if (t == "%")
        {
            if (bar.empty() && barItems.size() > 1)
                bar = barItems[barItems.size() - 2];
            else
                out.errors.push_back ({ "%", tr ("« % » doit être seul dans sa mesure, après une autre") });
            continue;
        }
        if (isHold (t))
        {
            if (! bar.empty())
                ++bar.back().shares;
            else if (barItems.size() > 1 && ! barItems[barItems.size() - 2].empty())
                bar.push_back (barItems[barItems.size() - 2].back()), bar.back().shares = 1; // a held chord over the bar line
            else
                out.errors.push_back ({ std::string (t), tr ("rien à prolonger") });
            continue;
        }
        std::string reason;
        if (auto c = parseChordSymbol (t, &reason, naming))
            bar.push_back ({ std::move (*c), 1 });
        else
            out.errors.push_back ({ std::string (t), reason });
    }

    for (const auto& bar : barItems)
    {
        if (bar.empty())
            continue;
        int shares = 0;
        for (const auto& item : bar)
            shares += item.shares;
        const auto parts = barShares (meter, shares);
        std::size_t part = 0;
        for (const auto& item : bar)
        {
            int ticks = 0;
            for (int k = 0; k < item.shares; ++k)
                ticks += parts[part++];
            out.chords.push_back ({ item.symbol, bar.size() == 1 ? 0 : ticks });
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
std::vector<std::vector<int>> chordSymbolVoicings (const ChordSymbol& symbol, int divisions, int bassNote, int upperLow)
{
    const int n = std::max (1, divisions);
    const int rootStep = symbol.rootIn (n).value();
    const int bassStep = symbol.bassIn (n).value();

    // Pitch classes of the upper voices. A big chord (5 notes or more) leaves out
    // its perfect fifth, and its root when the root is in the bass.
    std::vector<int> classes;
    for (const int step : symbol.stepsIn (n))
        classes.push_back (modN (rootStep + step, n));
    std::sort (classes.begin(), classes.end());
    classes.erase (std::unique (classes.begin(), classes.end()), classes.end());
    if (classes.size() >= 5)
    {
        const int fifth = modN (rootStep + edo::fromSemitones (7, n), n);
        const auto drop = [&] (int pc)
        {
            if (classes.size() > 4)
                classes.erase (std::remove (classes.begin(), classes.end(), pc), classes.end());
        };
        drop (fifth);
        if (bassStep == rootStep)
            drop (rootStep);
    }

    std::vector<std::vector<int>> out;
    for (const int start : classes)
    {
        std::vector<int> v { bassNote };
        const int lowest = upperLow + modN (start - upperLow, n);
        for (const int pc : classes)
            v.push_back (lowest + modN (pc - start, n));
        std::sort (v.begin() + 1, v.end());
        out.push_back (std::move (v));
    }

    const auto mean = [] (const std::vector<int>& v)
    {
        double sum = 0.0;
        for (const int x : v)
            sum += x;
        return v.empty() ? 0.0 : sum / static_cast<double> (v.size());
    };
    std::sort (out.begin(), out.end(), [&] (const auto& a, const auto& b) { return mean (a) < mean (b); });
    return out;
}

} // namespace mbox::theory
