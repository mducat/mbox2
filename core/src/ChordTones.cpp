#include "mbox/theory/ChordTones.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cmath>
#include <map>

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
                t.optional = natural && (hasEleventh || hasThirteenth);
                t.reason = t.optional
                    ? tr ("Dans un accord de 11e ou de 13e, la 9e est sous-entendue : on peut la retirer pour alléger, le nom ne change pas.")
                    : (natural ? tr ("C'est la note qui donne son nom à l'accord de 9e : sans elle ce serait un simple accord de septième.")
                               : tr ("Tension altérée : elle est écrite dans le symbole et fait la couleur de l'accord."));
                break;
            case ToneRole::Eleventh:
                t.optional = natural && hasThirteenth;
                t.reason = t.optional
                    ? (majorThird ? tr ("Dans un accord de 13e, la 11e juste est la première tension qu'on retire : elle frotte un demi-ton au-dessus de la tierce "
                                        "majeure.")
                                  : tr ("Dans un accord de 13e, la 11e est sous-entendue : on peut la retirer pour alléger, le nom ne change pas."))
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

} // namespace mbox::theory
