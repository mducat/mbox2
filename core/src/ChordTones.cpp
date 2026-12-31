#include "mbox/theory/ChordTones.h"
#include "mbox/i18n/Translation.h"
#include "mbox/theory/ChordSymbol.h"
#include "mbox/theory/Voicing.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>

namespace mbox::theory
{

namespace
{
    int wrap (int x, int n) noexcept { return ((x % n) + n) % n; }


    /** Closest 12-TET interval class (0..11) of a step of an N-division octave. */
    int semitoneClass (int step, int divisions) noexcept
    {
        return wrap (edo::convert (step, divisions, kDefaultDivisions), kDefaultDivisions);
    }

    struct Label
    {
        ToneRole role;
        const char* degree;
        const char* name;
    };

    /** Role of an interval of the chord's own quality (12-TET interval class). */
    Label qualityLabel (int semis, bool diminished7)
    {
        switch (semis)
        {
            case 0:  return { ToneRole::Root, "1", tr ("fondamentale") };
            case 2:  return { ToneRole::Suspension, "2", tr ("seconde (sus2)") };
            case 3:  return { ToneRole::Third, "b3", tr ("tierce mineure") };
            case 4:  return { ToneRole::Third, "3", tr ("tierce majeure") };
            case 5:  return { ToneRole::Suspension, "4", tr ("quarte (sus4)") };
            case 6:  return { ToneRole::AlteredFifth, "b5", tr ("quinte diminuée") };
            case 7:  return { ToneRole::Fifth, "5", tr ("quinte juste") };
            case 8:  return { ToneRole::AlteredFifth, "#5", tr ("quinte augmentée") };
            case 9:  return diminished7 ? Label { ToneRole::Seventh, "bb7", tr ("septième diminuée") }
                                        : Label { ToneRole::Sixth, "6", tr ("sixte") };
            case 10: return { ToneRole::Seventh, "b7", tr ("septième mineure") };
            case 11: return { ToneRole::Seventh, "7", tr ("septième majeure") };
            default: return { ToneRole::Added, "?", tr ("note ajoutée") };
        }
    }

    /** Role of a note outside the quality: a tension above the chord. */
    Label tensionLabel (int semis)
    {
        switch (semis)
        {
            case 1:  return { ToneRole::Ninth, "b9", tr ("neuvième mineure") };
            case 2:  return { ToneRole::Ninth, "9", tr ("neuvième") };
            case 3:  return { ToneRole::Ninth, "#9", tr ("neuvième augmentée") }; // a minor third would be a quality tone
            case 4:  return { ToneRole::Added, "3", tr ("tierce majeure ajoutée") };
            case 5:  return { ToneRole::Eleventh, "11", tr ("onzième") };
            case 6:  return { ToneRole::Eleventh, "#11", tr ("onzième augmentée") };
            case 7:  return { ToneRole::Added, "5", tr ("quinte ajoutée") };
            case 8:  return { ToneRole::Thirteenth, "b13", tr ("treizième mineure") };
            case 9:  return { ToneRole::Thirteenth, "13", tr ("treizième") };
            case 10: return { ToneRole::Added, "b7", tr ("septième ajoutée") };
            case 11: return { ToneRole::Added, "7", tr ("septième majeure ajoutée") };
            default: return { ToneRole::Added, "1", tr ("note ajoutée") };
        }
    }
} // namespace

std::vector<ChordTone> chordTones (const Chord& chord, const std::vector<int>& notes, const std::vector<int>& omitted)
{
    const int n = chord.divisions();
    const auto& quality = chord.quality();
    const int root = chord.root().value();

    std::vector<int> present;
    for (const int note : notes)
        present.push_back (wrap (note - root, n));

    const auto steps = chord.steps();
    std::vector<int> qualitySemis;
    for (const int i : quality.intervals)
        qualitySemis.push_back (wrap (edo::convert (i, quality.divisions, kDefaultDivisions), kDefaultDivisions));

    const auto hasSemis = [&] (int s) { return std::find (qualitySemis.begin(), qualitySemis.end(), s) != qualitySemis.end(); };
    const bool diminished7 = hasSemis (9) && hasSemis (6) && hasSemis (3);
    const bool majorThird = hasSemis (4);

    // Every tone, once: the quality's own tones first, then the other notes and the omitted ones.
    std::map<int, ChordTone> tones;
    for (std::size_t i = 0; i < steps.size(); ++i)
    {
        const int step = wrap (steps[i], n);
        if (tones.contains (step))
            continue;
        const auto label = qualityLabel (qualitySemis[i], diminished7);
        tones[step] = ChordTone { step, label.role, label.degree, label.name, false, false, {} };
    }
    std::vector<int> others = present;
    for (const int o : omitted)
        others.push_back (wrap (o, n));
    for (const int step : others)
    {
        if (tones.contains (step))
            continue;
        const auto label = tensionLabel (semitoneClass (step, n));
        tones[step] = ChordTone { step, label.role, label.degree, label.name, false, false, {} };
    }
    for (auto& [step, t] : tones)
        t.present = std::find (present.begin(), present.end(), step) != present.end();

    const auto hasRole = [&] (ToneRole r, bool naturalOnly = false)
    {
        return std::any_of (tones.begin(), tones.end(), [&] (const auto& kv)
                            { return kv.second.role == r && (! naturalOnly || kv.second.degree.find_first_of ("b#") == std::string::npos); });
    };
    const bool hasEleventh = hasRole (ToneRole::Eleventh), hasThirteenth = hasRole (ToneRole::Thirteenth);
    const bool hasSeventh = hasRole (ToneRole::Seventh); // without one, a 9th or an 11th is added ("add9"), not implied
    const bool power = qualitySemis.size() == 2;
    const bool fourOrMore = tones.size() >= 4;
    const bool triad = ! power && tones.size() == 3;

    for (auto& [step, t] : tones)
    {
        const bool natural = t.degree.find_first_of ("b#") == std::string::npos;
        switch (t.role)
        {
            case ToneRole::Root:
                t.optional = fourOrMore;
                t.reason = fourOrMore
                    ? tr ("Souvent laissée à la basse (ou au bassiste) : avec la tierce et la septième, l'oreille reconnaît l'accord sans elle. C'est "
                          "le « voicing sans fondamentale » du jazz ; le nom de l'accord ne change pas.")
                    : tr ("Dans une triade, sans fondamentale il ne resterait que deux notes : l'accord deviendrait ambigu (ou un autre accord).");
                break;
            case ToneRole::Third:
                t.reason = tr ("La tierce dit si l'accord est majeur ou mineur : on la garde toujours.");
                break;
            case ToneRole::Suspension:
                t.reason = tr ("Elle remplace la tierce : c'est elle qui fait l'accord suspendu (sus), on la garde.");
                break;
            case ToneRole::Fifth:
                t.optional = ! power;
                t.reason = power
                    ? tr ("Dans un accord de puissance (« 5 »), la quinte est la seule note avec la fondamentale.")
                    : (triad ? tr ("La quinte juste est déjà présente dans le son de la fondamentale (3e harmonique) : elle n'apporte pas de couleur. Sans elle, "
                                   "une triade s'écrit « (no5) » car elle devient plus ambiguë.")
                             : tr ("La quinte juste est déjà présente dans le son de la fondamentale (3e harmonique) : elle n'apporte pas de couleur. C'est la "
                                   "première note qu'on retire ; le nom de l'accord ne change pas."));
                break;
            case ToneRole::AlteredFifth:
                t.reason = tr ("Quinte altérée : elle fait la couleur de l'accord (dim, m7b5, aug). Sans elle, ce serait un autre accord.");
                break;
            case ToneRole::Sixth:
                t.reason = tr ("La sixte donne son nom à l'accord (« 6 ») : sans elle il ne reste qu'une triade.");
                break;
            case ToneRole::Seventh:
                t.reason = tr ("Avec la tierce, la septième définit l'accord : c'est elle qui distingue 7, maj7, m7… On la garde.");
                break;
            case ToneRole::Ninth:
                t.optional = natural && hasSeventh && (hasEleventh || hasThirteenth);
                t.reason = t.optional
                    ? tr ("Dans un accord de 11e ou de 13e, la 9e est sous-entendue : on peut la retirer pour alléger, le nom ne change pas.")
                    : natural && ! hasSeventh ? tr ("Ajoutée à un accord sans septième (« add9 », « add11 », « 6/9 ») : elle est écrite dans le symbole. Sans elle, il reste l'accord de base.")
                    : (natural ? tr ("C'est la note qui donne son nom à l'accord de 9e : sans elle ce serait un simple accord de septième.")
                               : tr ("Tension altérée : elle est écrite dans le symbole et fait la couleur de l'accord."));
                break;
            case ToneRole::Eleventh:
                t.optional = natural && hasSeventh && hasThirteenth;
                t.reason = t.optional
                    ? (majorThird ? tr ("Dans un accord de 13e, la 11e juste est la première tension qu'on retire : elle frotte un demi-ton au-dessus de la tierce "
                                        "majeure.")
                                  : tr ("Dans un accord de 13e, la 11e est sous-entendue : on peut la retirer pour alléger, le nom ne change pas."))
                    : natural && ! hasSeventh ? tr ("Ajoutée à un accord sans septième (« add9 », « add11 », « 6/9 ») : elle est écrite dans le symbole. Sans elle, il reste l'accord de base.")
                    : (natural ? tr ("C'est la note qui donne son nom à l'accord de 11e.")
                               : tr ("Tension altérée (#11) : elle est écrite dans le symbole et fait la couleur de l'accord."));
                break;
            case ToneRole::Thirteenth:
                t.reason = natural ? tr ("La 13e donne son nom à l'accord : on la garde (on retire plutôt la 11e, puis la 9e).")
                                   : tr ("Tension altérée (b13) : elle est écrite dans le symbole et fait la couleur de l'accord.");
                break;
            case ToneRole::Added:
                t.optional = true;
                t.reason = tr ("Note ajoutée en plus de l'accord : elle colore mais n'est pas nécessaire.");
                break;
        }
    }

    std::vector<ChordTone> out;
    for (auto& [step, t] : tones)
        out.push_back (std::move (t));
    std::stable_sort (out.begin(), out.end(), [] (const ChordTone& a, const ChordTone& b) { return a.role < b.role; });
    return out;
}

std::optional<std::vector<int>> withoutChordTone (const Chord& chord, const std::vector<int>& notes, int step)
{
    const int n = chord.divisions();
    const int pc = wrap (chord.root().value() + step, n);
    auto v = notes;
    const auto before = v.size();
    std::erase_if (v, [&] (int note) { return wrap (note, n) == pc; });
    if (v.size() == before || v.size() < 2)
        return std::nullopt;
    std::sort (v.begin(), v.end());
    return v;
}

std::optional<std::vector<int>> withChordTone (const Chord& chord, const std::vector<int>& notes, int step)
{
    const int n = chord.divisions();
    const int pc = wrap (chord.root().value() + step, n);
    if (notes.empty() || std::any_of (notes.begin(), notes.end(), [&] (int note) { return wrap (note, n) == pc; }))
        return std::nullopt;

    auto v = notes;
    std::sort (v.begin(), v.end());
    const int low = static_cast<int> (std::lround (21 * n / 12.0));   // A0
    const int high = static_cast<int> (std::lround (108 * n / 12.0)); // C8
    const int front = v.front(), back = v.back();

    // The highest note of the pitch class at or below x.
    const auto atOrBelow = [&] (int x) { return x - wrap (x - pc, n); };

    ToneRole role = ToneRole::Added;
    for (const auto& t : chordTones (chord, notes, { step }))
        if (t.step == wrap (step, n))
            role = t.role;

    int placed = 0;
    if (role == ToneRole::Root)
    {
        placed = atOrBelow (front - 1); // under the bass
        if (placed < low)
            placed += n; // no room below: just above the bass
    }
    else
    {
        double mean = 0.0;
        for (const int note : v)
            mean += note;
        mean /= static_cast<double> (v.size());

        // Tensions sit at least an octave above the bass (a 9th, not a 2nd) when the voicing leaves room.
        const bool tension = role == ToneRole::Ninth || role == ToneRole::Eleventh || role == ToneRole::Thirteenth;
        int from = front + 1;
        if (tension && atOrBelow (back + n) >= front + n)
            from = front + n;

        placed = atOrBelow (back + n);
        for (int c = placed; c >= from; c -= n)
            if (std::abs (c - mean) <= std::abs (placed - mean))
                placed = c;
    }

    if (placed < low || placed > high)
        return std::nullopt;
    v.insert (std::upper_bound (v.begin(), v.end(), placed), placed);
    return v;
}

namespace
{
    constexpr const char* kNoFifth = "(no5)";

    std::set<int> heardSteps (const EditableChord& c)
    {
        std::set<int> steps;
        for (const int note : c.notes)
            steps.insert (wrap (note - c.chord.root().value(), c.chord.divisions()));
        return steps;
    }

    /**
        The steps the name of the chord stands for, heard or implied, with the root.
        A slash bass foreign to the chord (the G of Dm7/G) is not one of them.
    */
    std::set<int> namedSteps (const EditableChord& c)
    {
        const int n = c.chord.divisions();
        std::set<int> quality;
        for (const int s : c.chord.steps())
            quality.insert (wrap (s, n));

        auto heard = heardSteps (c);

        // What the symbol says of the tones that are not heard: "C7" has a fifth, "C7(b5)" and "C(no5)" do not.
        std::optional<std::set<int>> written;
        if (const auto parsed = parseChordSymbol (c.symbol); parsed
            && (parsed->rootIn (n) == c.chord.root() || parsed->root.convertedTo (n) == c.chord.root())) // older projects: the closest step
        {
            written.emplace();
            for (const int s : parsed->stepsIn (n))
                written->insert (wrap (s, n));
            if (! c.notes.empty())
                if (const int bass = wrap (c.notes.front() - c.chord.root().value(), n); ! written->contains (bass) && ! quality.contains (bass))
                    heard.erase (bass);
        }

        std::set<int> named { 0 };
        for (const int s : quality)
            if (! written || written->contains (s))
                named.insert (s);
        for (const int s : c.omitted)
            named.insert (wrap (s, n));
        for (const int s : heard)
        {
            // A voicing converted from 12-TET can miss a tone of the chord by a step: it is that tone.
            const bool rounded = n > kDefaultDivisions && ! named.contains (s)
                && std::any_of (quality.begin(), quality.end(), [&] (int q)
                                { return std::abs (q - s) == 1 && ! heard.contains (q) && named.contains (q) && semitoneClass (q, n) == semitoneClass (s, n); });
            if (! rounded)
                named.insert (s);
        }
        return named;
    }

    /** Quality, omitted tones and symbol after a change of the notes: `named` is what the chord now stands for. */
    EditableChord renamed (EditableChord c, const std::set<int>& before, std::set<int> named)
    {
        const int n = c.chord.divisions();
        const auto root = c.chord.root();

        // A 9th left out of a C13 is no longer implied once the 13th has gone.
        for (bool again = true; again;)
        {
            again = false;
            if (named != before)
            {
                std::vector<int> semitones;
                for (int s = 0; s < kDefaultDivisions; ++s)
                    if (named.contains (wrap (edo::fromSemitones (s, n), n)))
                        semitones.push_back (s);
                if (const Chord core (root, coreQuality (semitones)); core.pitchClasses() != c.chord.pitchClasses())
                    c.chord = core;
            }
            const auto own = c.chord.steps();
            for (const auto& t : chordTones (c.chord, c.notes, c.omitted))
            {
                const bool ofQuality = std::any_of (own.begin(), own.end(), [&] (int s) { return wrap (s, n) == t.step; });
                if (! t.present && ! t.optional && ! ofQuality
                    && std::erase_if (c.omitted, [&] (int s) { return wrap (s, n) == t.step; }) > 0)
                {
                    named.erase (t.step);
                    again = true;
                    break;
                }
            }
        }

        if (const auto at = c.symbol.find (kNoFifth); at != std::string::npos && named.contains (wrap (edo::fifth (n), n)))
            c.symbol.erase (at, std::string_view (kNoFifth).size());
        if (named != before)
        {
            auto classes = PitchClassSet::withDivisions (n);
            for (const int s : named)
                classes.insert (root.transposed (s));
            const bool flats = c.symbol.starts_with (root.name (true)) && ! c.symbol.starts_with (root.name (false));
            c.symbol = describeChordOn (root, classes, flats);
        }

        // A triad without its fifth is ambiguous: "C(no5)". A larger chord keeps its name.
        const bool fifthLeftOut = std::any_of (c.omitted.begin(), c.omitted.end(), [&] (int s) { return wrap (s, n) == wrap (edo::fifth (n), n); });
        if (fifthLeftOut && named.size() == 3 && c.symbol.find (kNoFifth) == std::string::npos)
            c.symbol += kNoFifth;
        return c;
    }
} // namespace

std::optional<EditableChord> chordWithInterval (const EditableChord& chord, int step)
{
    step = wrap (step, chord.chord.divisions());
    auto notes = withChordTone (chord.chord, chord.notes, step);
    if (! notes)
        return std::nullopt;

    const auto before = namedSteps (chord);
    auto after = before;
    after.insert (step);

    auto result = chord;
    result.notes = std::move (*notes);
    std::erase_if (result.omitted, [&] (int s) { return wrap (s, chord.chord.divisions()) == step; });
    return renamed (std::move (result), before, std::move (after));
}

std::optional<EditableChord> chordWithoutInterval (const EditableChord& chord, int step)
{
    const int n = chord.chord.divisions();
    step = wrap (step, n);
    const auto tones = chordTones (chord.chord, chord.notes, chord.omitted);
    const auto tone = std::find_if (tones.begin(), tones.end(), [&] (const ChordTone& t) { return t.step == step; });
    if (tone == tones.end() || ! tone->present || (tone->role == ToneRole::Root && ! tone->optional))
        return std::nullopt;

    auto notes = withoutChordTone (chord.chord, chord.notes, step);
    if (! notes)
        return std::nullopt;

    const auto before = namedSteps (chord);
    auto after = before;
    auto result = chord;
    result.notes = std::move (*notes);
    if (heardSteps (result).size() < 2)
        return std::nullopt;

    if (tone->optional && tone->role != ToneRole::Added)
        result.omitted.push_back (step);
    else
        after.erase (step);
    return renamed (std::move (result), before, std::move (after));
}

std::vector<std::vector<int>> voicingsWithTensions (const Chord& chord, const std::vector<int>& notes)
{
    if (notes.empty())
        return {};
    auto voicings = keyboardVoicings (chord, notes.front());

    const auto own = chord.pitchClasses();
    std::vector<int> tensions;
    for (const auto& t : chordTones (chord, notes))
        if (t.present && ! own.contains (chord.root().transposed (t.step)))
            tensions.push_back (t.step);

    if (tensions.empty())
        return voicings;

    std::vector<std::vector<int>> result;
    for (auto& voicing : voicings)
    {
        for (const int step : tensions)
            if (auto with = withChordTone (chord, voicing, step))
                voicing = std::move (*with);
        if (std::find (result.begin(), result.end(), voicing) == result.end())
            result.push_back (std::move (voicing));
    }
    std::stable_sort (result.begin(), result.end(), [] (const auto& a, const auto& b)
                      {
                          const auto mean = [] (const std::vector<int>& v) { return std::accumulate (v.begin(), v.end(), 0.0) / static_cast<double> (v.size()); };
                          return mean (a) < mean (b);
                      });
    return result;
}

} // namespace mbox::theory
