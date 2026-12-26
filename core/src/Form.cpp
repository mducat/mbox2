#include "mbox/theory/Form.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace mbox::theory
{

namespace
{
    // UTF-8 written as escapes so the source compiles the same with or without /utf-8.
    constexpr const char* kEnDash = "\xE2\x80\x93"; // –
    constexpr const char* kArrow  = "\xE2\x86\x92"; // →

    bool isLetterLabel (const std::string& label)
    {
        return ! label.empty() && label[0] >= 'A' && label[0] <= 'Z'
            && std::all_of (label.begin() + 1, label.end(), [] (char c) { return c == '\'' || (c >= '0' && c <= '9'); });
    }

    /** "A'" and "A2" -> "A"; other labels unchanged. */
    std::string baseLabel (const std::string& label)
    {
        return isLetterLabel (label) ? label.substr (0, 1) : label;
    }

    bool isFrame (const std::string& label)
    {
        return label == "Intro" || label == "Coda" || label == "Outro";
    }

    std::string bars (double value)
    {
        const double rounded = std::round (value * 2.0) / 2.0;
        std::string s = std::to_string (static_cast<int> (rounded));
        if (rounded != std::floor (rounded))
            s += std::string (1, i18n::decimalSeparator()) + "5";
        return s + (rounded > 1.0 ? trf (" mesures", s) : std::string (tr (" mesure")));
    }

    // French adjective of a cadence, after "cadence ".
    std::string cadencePhrase (CadenceKind kind)
    {
        if (kind == CadenceKind::Half)
            return tr ("demi-cadence");
        return trf ("cadence {0}", cadenceName (kind));
    }

    /** Length of the longest common subsequence. */
    template <typename T>
    int lcs (const std::vector<T>& a, const std::vector<T>& b)
    {
        std::vector<int> row (b.size() + 1, 0);
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            int diagonal = 0;
            for (std::size_t j = 0; j < b.size(); ++j)
            {
                const int up = row[j + 1];
                row[j + 1] = a[i] == b[j] ? diagonal + 1 : std::max (row[j + 1], row[j]);
                diagonal = up;
            }
        }
        return row.back();
    }

    using Token = std::pair<int, std::string_view>; // root (12-TET, absolute or from the section's first chord), quality

    std::vector<Token> tokens (const std::vector<Chord>& chords, int first, int last, bool relative)
    {
        std::vector<Token> out;
        if (first > last)
            return out;
        const int origin = relative ? chords[static_cast<std::size_t> (first)].root().convertedTo (12).value() : 0;
        for (int i = first; i <= last; ++i)
        {
            const auto& c = chords[static_cast<std::size_t> (i)];
            out.push_back ({ ((c.root().convertedTo (12).value() - origin) % 12 + 12) % 12, c.quality().name });
        }
        return out;
    }

    double similarity (const std::vector<Token>& a, const std::vector<Token>& b)
    {
        if (a.empty() || b.empty())
            return 0.0;
        return 2.0 * lcs (a, b) / static_cast<double> (a.size() + b.size());
    }

    std::string percent (double v)
    {
        return std::to_string (static_cast<int> (std::round (v * 100.0))) + " %";
    }

    /** Name of the form read from the letters played (frames left out). */
    std::string formName (const std::vector<std::string>& played)
    {
        std::vector<std::string> body;
        bool intro = false, coda = false;
        for (std::size_t i = 0; i < played.size(); ++i)
        {
            const auto& l = played[i];
            if (isFrame (l))
            {
                (i == 0 && l == "Intro" ? intro : coda) = true;
                continue;
            }
            body.push_back (l);
        }
        if (body.empty())
            return {};

        const bool hasB = std::find (body.begin(), body.end(), "B") != body.end();
        const bool verse = std::find (body.begin(), body.end(), "Couplet") != body.end();
        const bool chorus = std::find (body.begin(), body.end(), "Refrain") != body.end();

        std::string name;
        if (verse && chorus)
        {
            name = tr ("forme couplet–refrain");
        }
        else
        {
            // One letter per section: the bridge is a B when there is no B.
            std::string letters;
            std::map<std::string, char> others;
            for (const auto& l : body)
            {
                if (l.size() == 1 && l[0] >= 'A' && l[0] <= 'Z')
                    letters += l[0];
                else if (l == "Pont" && ! hasB)
                    letters += 'B';
                else
                {
                    if (! others.contains (l))
                        others[l] = static_cast<char> ('P' + others.size());
                    letters += others[l];
                }
            }

            // Rondo: A comes back at least three times, with something else in between.
            const auto countA = std::count (letters.begin(), letters.end(), 'A');
            bool alternating = letters.size() >= 5 && letters.front() == 'A' && letters.back() == 'A';
            for (std::size_t i = 0; alternating && i + 1 < letters.size(); ++i)
                if ((letters[i] == 'A') == (letters[i + 1] == 'A'))
                    alternating = false;

            const auto distinct = std::set<char> (letters.begin(), letters.end()).size();
            if (distinct == 1)
                name = letters.size() == 1 ? tr ("une seule section") : trf ("forme strophique ({0})", letters);
            else if (letters == "AABA")
                name = tr ("forme AABA (chanson)");
            else if (letters == "ABA")
                name = tr ("forme ternaire (ABA)");
            else if (letters == "AB" || letters == "AABB")
                name = trf ("forme binaire ({0})", letters);
            else if (alternating && countA >= 3)
                name = trf ("rondo ({0})", letters);
            else
                name = trf ("forme {0}", letters);
        }

        if (intro && coda)
            name += tr (", avec introduction et coda");
        else if (intro)
            name += tr (", avec introduction");
        else if (coda)
            name += tr (", avec coda");
        return name;
    }
} // namespace

const std::vector<std::string>& sectionLabels()
{
    static const std::vector<std::string> labels { "A", "B", "C", "D", "A'", "B'", "Intro", "Couplet", "Refrain", "Pont", "Coda" };
    return labels;
}

namespace
{
    // Names with a translation: the labels proposed, those of the generated songs, and the free passages of a project.
    constexpr const char* kTranslatedLabels[] { "Intro", "Couplet", "Pré-refrain", "Refrain", "Pont", "Coda", "Passage libre" };

    /** `label` with the name it starts with replaced; the rest is a number or a part of the section. */
    std::string replaceName (const std::string& label, std::string_view from, std::string_view to)
    {
        if (! label.starts_with (from))
            return {};
        const auto rest = label.substr (from.size());
        const bool whole = rest.empty() || rest.starts_with (" · ")
                        || (rest.size() > 1 && rest[0] == ' ' && rest[1] >= '0' && rest[1] <= '9');
        return whole ? std::string (to) + rest : std::string();
    }
} // namespace

std::string displaySectionLabel (const std::string& label)
{
    for (const char* name : kTranslatedLabels)
        if (auto shown = replaceName (label, name, tr (name)); ! shown.empty())
            return shown;
    return label;
}

std::string canonicalSectionLabel (const std::string& shown)
{
    for (const char* name : kTranslatedLabels)
        if (auto label = replaceName (shown, tr (name), name); ! label.empty())
            return label;
    return shown;
}

std::vector<FormSection> normaliseSections (std::vector<FormSection> sections, int numChords)
{
    std::erase_if (sections, [numChords] (const FormSection& s) { return s.first < 0 || s.first >= numChords; });
    // Stable: of two sections on the same chord, the last one given wins.
    std::stable_sort (sections.begin(), sections.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<FormSection> out;
    for (auto& s : sections)
    {
        s.repeats = std::clamp (s.repeats, 1, FormSection::kMaxRepeats);
        if (! out.empty() && out.back().first == s.first)
            out.back() = s;
        else
            out.push_back (s);
    }
    for (std::size_t i = 0; i < out.size(); ++i)
        if (out[i].label.empty())
        {
            std::vector<FormSection> before (out.begin(), out.begin() + static_cast<std::ptrdiff_t> (i));
            out[i].label = suggestSectionLabel (before, out[i].first);
        }
    return out;
}

int sectionLast (const std::vector<FormSection>& sections, std::size_t index, int numChords)
{
    return index + 1 < sections.size() ? sections[index + 1].first - 1 : numChords - 1;
}

int sectionOf (const std::vector<FormSection>& sections, int chord)
{
    int result = -1;
    for (std::size_t i = 0; i < sections.size(); ++i)
        if (sections[i].first <= chord)
            result = static_cast<int> (i);
    return result;
}

std::string suggestSectionLabel (const std::vector<FormSection>& sections, int)
{
    char highest = 0;
    for (const auto& s : sections)
        if (isLetterLabel (s.label))
            highest = std::max (highest, s.label[0]);
    if (highest == 0)
        return "A";
    return std::string (1, static_cast<char> (std::min<int> ('Z', highest + 1)));
}

std::vector<int> playOrder (const std::vector<FormSection>& sections, int numChords)
{
    std::vector<int> order;
    const int start = sections.empty() ? numChords : std::min (numChords, sections.front().first);
    for (int i = 0; i < start; ++i)
        order.push_back (i);
    for (std::size_t s = 0; s < sections.size(); ++s)
    {
        const int last = std::min (numChords - 1, sectionLast (sections, s, numChords));
        for (int r = 0; r < sections[s].repeats; ++r)
            for (int i = sections[s].first; i <= last; ++i)
                order.push_back (i);
    }
    return order;
}

std::vector<FormSection> remapSections (const std::vector<FormSection>& sections, int newNumChords,
                                        const std::function<int (int)>& newIndexOfFirst)
{
    auto moved = sections;
    for (auto& s : moved)
        s.first = newIndexOfFirst (s.first);
    return normaliseSections (std::move (moved), newNumChords);
}

std::string frenchKeyName (const Key& key)
{
    return trf (key.mode == Mode::Major ? "{0} majeur" : "{0} mineur", key.tonic.convertedTo (12).name (key.prefersFlats()));
}

FormAnalysis analyseForm (const std::vector<Chord>& chords, const std::vector<int>& beats,
                          const FunctionalAnalysis& functions, const std::vector<FormSection>& sectionsIn,
                          int phraseBars, int beatsPerBar)
{
    FormAnalysis result;
    const int numChords = static_cast<int> (chords.size());
    if (numChords == 0 || beats.size() != chords.size() || functions.chords.size() != chords.size())
        return result;

    beatsPerBar = std::max (1, beatsPerBar);
    result.beatsPerBar = beatsPerBar;
    phraseBars = std::max (1, phraseBars);
    const int phraseBeats = phraseBars * beatsPerBar;

    auto sections = normaliseSections (sectionsIn, numChords);
    const bool labelled = ! sections.empty();
    if (sections.empty())
        sections.push_back ({ "", 0, 1 });

    std::vector<int> startBeat (chords.size() + 1, 0);
    for (std::size_t i = 0; i < chords.size(); ++i)
        startBeat[i + 1] = startBeat[i] + std::max (1, beats[i]);

    // Cadence arriving on each chord.
    std::map<int, CadenceKind> cadenceAt;
    for (const auto& c : functions.cadences)
        cadenceAt[c.index] = c.kind;

    // Cadence ending a phrase that ends on chord k (and starts on s): one arriving on k,
    // one arriving on the chord before (k prolongs the tonic), or a phrase stopping on the
    // key's own dominant (a half cadence, even when the next phrase starts on the tonic).
    const auto endingAt = [&] (int k, int s) -> std::optional<std::pair<CadenceKind, int>>
    {
        if (const auto it = cadenceAt.find (k); it != cadenceAt.end())
            return std::pair { it->second, k };
        const auto& f = functions.chords[static_cast<std::size_t> (k)];
        if (f.isDominantType() && f.origin() == ChordOrigin::Diatonic && f.function() == HarmonicFunction::Dominant)
            return std::pair { CadenceKind::Half, k };
        if (k > s)
            if (const auto it = cadenceAt.find (k - 1); it != cadenceAt.end() && it->second != CadenceKind::Half)
                return std::pair { it->second, k - 1 };
        return std::nullopt;
    };

    std::vector<std::vector<Token>> absolute, relative;
    int totalBeats = startBeat[static_cast<std::size_t> (sections.front().first)]; // before the first section

    for (std::size_t si = 0; si < sections.size(); ++si)
    {
        SectionAnalysis sa;
        sa.section = sections[si];
        const int first = sa.section.first;
        sa.last = sectionLast (sections, si, numChords);
        const int last = sa.last;
        sa.beats = startBeat[static_cast<std::size_t> (last + 1)] - startBeat[static_cast<std::size_t> (first)];
        sa.bars = static_cast<double> (sa.beats) / beatsPerBar;
        sa.startKey = functions.chords[static_cast<std::size_t> (first)].key;
        sa.endKey = functions.chords[static_cast<std::size_t> (last)].key;
        totalBeats += sa.beats * sa.section.repeats;

        // -- Phrases: the chord whose end comes closest to the expected length,
        //    drawn towards a cadence that lands near it.
        int s = first;
        while (s <= last)
        {
            const int sb = startBeat[static_cast<std::size_t> (s)];
            int best = last;
            double bestScore = 1e9;
            for (int k = s; k <= last; ++k)
            {
                const int length = startBeat[static_cast<std::size_t> (k + 1)] - sb;
                const int remaining = startBeat[static_cast<std::size_t> (last + 1)] - startBeat[static_cast<std::size_t> (k + 1)];
                if (k < last && (length < 2 * beatsPerBar || (remaining > 0 && remaining < beatsPerBar)))
                    continue; // too short, or would leave less than a bar behind
                double score = std::abs (length - phraseBeats) / static_cast<double> (beatsPerBar);
                if (endingAt (k, s))
                    score -= 0.75;
                if (length % beatsPerBar != 0)
                    score += 0.5; // phrases end on a bar line
                if (score < bestScore)
                {
                    bestScore = score;
                    best = k;
                }
                if (length > phraseBeats + 2 * beatsPerBar)
                    break;
            }

            Phrase p;
            p.first = s;
            p.last = best;
            p.startBeat = sb;
            p.beats = startBeat[static_cast<std::size_t> (best + 1)] - sb;
            p.bars = static_cast<double> (p.beats) / beatsPerBar;
            p.regular = p.beats == phraseBeats;
            if (const auto ending = endingAt (best, s))
            {
                p.cadence = ending->first;
                p.cadenceChord = ending->second;
            }
            sa.phrases.push_back (p);
            s = best + 1;
        }

        // -- Periods: an open phrase answered by a closed one of the same length.
        for (std::size_t i = 0; i + 1 < sa.phrases.size(); ++i)
        {
            auto& a = sa.phrases[i];
            auto& b = sa.phrases[i + 1];
            if (! a.role.empty() || a.beats != b.beats || ! a.cadence || ! b.cadence || *b.cadence != CadenceKind::Perfect
                || (*a.cadence != CadenceKind::Half && *a.cadence != CadenceKind::Imperfect && *a.cadence != CadenceKind::Deceptive))
                continue;
            a.role = tr ("antécédent");
            b.role = tr ("conséquent");

            // Parallel when both start alike (the first half of each).
            const int halfA = a.first + std::max (1, (a.last - a.first + 1) / 2) - 1;
            const int halfB = b.first + std::max (1, (b.last - b.first + 1) / 2) - 1;
            const bool parallel = similarity (tokens (chords, a.first, halfA, false), tokens (chords, b.first, halfB, false)) >= 0.75;
            sa.remarks.push_back (trf ("Phrases {0} et {1} : période {2} (antécédent sur {3}, conséquent sur la cadence parfaite)", std::to_string (i + 1), std::to_string (i + 2), parallel ? tr ("parallèle") : tr ("contrastante"), *a.cadence == CadenceKind::Half ? std::string (tr ("une demi-cadence")) : trf ("une {0}", cadencePhrase (*a.cadence))));
            ++i;
        }

        for (auto& p : sa.phrases)
        {
            p.description = bars (p.bars);
            if (! p.regular)
                p.description += p.beats < phraseBeats ? tr (" (courte)") : tr (" (longue)");
            p.description += ", " + (p.cadence ? cadencePhrase (*p.cadence) : std::string (tr ("sans cadence")));
            if (! p.role.empty())
                p.description += " " + std::string (kEnDash) + " " + p.role;
        }

        // -- Section-level remarks.
        if (! sa.phrases.empty())
            sa.ending = sa.phrases.back().cadence;
        sa.closed = sa.ending == CadenceKind::Perfect;

        if (sa.startKey != sa.endKey)
            sa.remarks.push_back (trf ("Module : {0} {1} {2}.", frenchKeyName (sa.startKey), kArrow, frenchKeyName (sa.endKey)));

        if (! sa.ending)
            sa.remarks.push_back (tr ("Se termine sans cadence : section ouverte, elle enchaîne sur la suite."));
        else if (*sa.ending == CadenceKind::Half)
            sa.remarks.push_back (tr ("Se termine sur une demi-cadence : section suspendue, qui appelle la suite."));
        else if (*sa.ending == CadenceKind::Perfect)
            sa.remarks.push_back (tr ("Se termine sur une cadence parfaite : section close."));
        else
            sa.remarks.push_back (trf ("Se termine sur une {0} : conclusion partielle.", cadencePhrase (*sa.ending)));

        if (sa.beats % phraseBeats != 0 && ! isFrame (sa.section.label))
            sa.remarks.push_back (trf ("{0} : pas un multiple de {1} mesures (phrase irrégulière ou extension).", bars (sa.bars), std::to_string (phraseBars)));

        // -- Resemblance to an earlier section.
        absolute.push_back (tokens (chords, first, last, false));
        relative.push_back (tokens (chords, first, last, true));
        for (std::size_t j = 0; j < si; ++j)
        {
            const double same = similarity (absolute.back(), absolute[j]);
            const double moved = similarity (relative.back(), relative[j]);
            const bool isTransposed = moved > same + 0.2 && moved >= 0.8;
            const double value = isTransposed ? moved : same;
            if (value > sa.similarity)
            {
                sa.similarity = value;
                sa.similarTo = static_cast<int> (j);
                sa.transposed = isTransposed;
            }
        }
        if (sa.similarity < 0.5)
        {
            sa.similarTo = -1;
            sa.similarity = 0.0;
            sa.transposed = false;
        }
        if (labelled)
        {
            // An earlier section with the same letter.
            int namesake = -1;
            for (std::size_t j = 0; j < si; ++j)
                if (baseLabel (sections[j].label) == baseLabel (sa.section.label))
                {
                    namesake = static_cast<int> (j);
                    break;
                }

            if (namesake >= 0)
            {
                const double v = similarity (absolute.back(), absolute[static_cast<std::size_t> (namesake)]);
                const auto& other = sections[static_cast<std::size_t> (namesake)].label;
                if (v >= 0.999)
                    sa.remarks.push_back (trf ("Reprend {0} à l'identique.", other));
                else if (v >= 0.5)
                    sa.remarks.push_back (trf ("Reprend {0} à {1} (variante).", other, percent (v)));
                else
                    sa.remarks.push_back (trf ("Porte la lettre de {0} mais n'en garde que {1} des accords.", other, percent (v)));
            }
            else if (sa.similarTo >= 0 && sa.similarity >= 0.9)
            {
                const auto& other = sections[static_cast<std::size_t> (sa.similarTo)].label;
                sa.remarks.push_back (trf ("{0}{1} à {2} : lui donner la même lettre ({3}') ?", std::string (sa.transposed ? tr ("Transpose ") : tr ("Reprend ")), other, percent (sa.similarity), baseLabel (other)));
            }
        }

        result.sections.push_back (std::move (sa));
    }

    result.totalBars = (totalBeats + beatsPerBar - 1) / beatsPerBar;

    // -- The form as a whole.
    if (labelled)
    {
        std::vector<std::string> played;
        for (const auto& sa : result.sections)
            for (int r = 0; r < sa.section.repeats; ++r)
            {
                played.push_back (baseLabel (sa.section.label));
                result.sequence += (result.sequence.empty() ? "" : " ") + sa.section.label;
            }
        result.name = formName (played);

        if (! result.sections.back().closed && ! isFrame (result.sections.back().section.label))
            result.remarks.push_back (tr ("Le morceau ne se termine pas sur une cadence parfaite."));
        const auto home = result.sections.front().startKey;
        if (result.sections.back().endKey != home)
            result.remarks.push_back (trf ("Le morceau commence en {0} et finit en {1}.", frenchKeyName (home), frenchKeyName (result.sections.back().endKey)));
        if (const int before = sections.front().first; before == 1)
            result.remarks.push_back (tr ("Le premier accord n'appartient à aucune section."));
        else if (before > 1)
            result.remarks.push_back (trf ("Les {0} premiers accords n'appartiennent à aucune section.", std::to_string (before)));
    }
    return result;
}

} // namespace mbox::theory
