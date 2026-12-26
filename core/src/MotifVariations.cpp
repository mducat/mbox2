#include "mbox/theory/MotifVariations.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cstdlib>

namespace mbox::theory
{

namespace
{
    int floorDiv (int a, int b) noexcept
    {
        const int q = a / b;
        return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
    }
} // namespace

DiatonicPosition diatonicPosition (int note, const Scale& scale)
{
    const int n = scale.divisions();
    const auto steps = scale.steps();
    const int size = static_cast<int> (steps.size());
    if (size == 0)
        return { note, 0 };

    const int relative = note - scale.tonic().value();
    const int octave = floorDiv (relative, n);
    const int step = relative - octave * n;

    int degree = 0;
    for (int i = 0; i < size; ++i)
        if (steps[static_cast<std::size_t> (i)] <= step)
            degree = i;
    return { octave * size + degree, step - steps[static_cast<std::size_t> (degree)] };
}

int noteAt (DiatonicPosition position, const Scale& scale)
{
    const int n = scale.divisions();
    const auto steps = scale.steps();
    const int size = static_cast<int> (steps.size());
    if (size == 0)
        return position.degree + position.alteration;

    const int octave = floorDiv (position.degree, size);
    const int degree = position.degree - octave * size;
    return scale.tonic().value() + octave * n + steps[static_cast<std::size_t> (degree)] + position.alteration;
}

namespace motif
{
    Motif normalised (Motif m)
    {
        std::stable_sort (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; });
        if (! m.empty())
        {
            const int first = m.front().start;
            for (auto& n : m)
                n.start -= first;
        }
        return m;
    }

    int span (const Motif& m) noexcept
    {
        if (m.empty())
            return 0;
        int first = m.front().start, last = m.front().end();
        for (const auto& n : m)
        {
            first = std::min (first, n.start);
            last = std::max (last, n.end());
        }
        return last - first;
    }

    Motif transposedReal (Motif m, int steps)
    {
        for (auto& n : m)
            n.note += steps;
        return m;
    }

    Motif transposedDiatonic (Motif m, int degrees, const Scale& scale)
    {
        for (auto& n : m)
        {
            auto p = diatonicPosition (n.note, scale);
            p.degree += degrees;
            n.note = noteAt (p, scale);
        }
        return m;
    }

    Motif invertedReal (Motif m)
    {
        if (m.empty())
            return m;
        const int first = std::min_element (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; })->note;
        for (auto& n : m)
            n.note = 2 * first - n.note;
        return m;
    }

    Motif invertedDiatonic (Motif m, const Scale& scale)
    {
        if (m.empty())
            return m;
        const int first = std::min_element (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; })->note;
        const auto axis = diatonicPosition (first, scale);
        for (auto& n : m)
        {
            // Notes of the scale mirror by degrees; a chromatic note (no degree
            // of its own) mirrors exactly, like in the real inversion.
            const auto p = diatonicPosition (n.note, scale);
            n.note = p.alteration != 0 || axis.alteration != 0 ? 2 * first - n.note
                                                                : noteAt ({ 2 * axis.degree - p.degree, 0 }, scale);
        }
        return m;
    }

    Motif retrograde (Motif m)
    {
        if (m.empty())
            return m;
        int first = m.front().start, last = m.front().end();
        for (const auto& n : m)
        {
            first = std::min (first, n.start);
            last = std::max (last, n.end());
        }
        for (auto& n : m)
            n.start = first + (last - n.end());
        std::stable_sort (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; });
        return m;
    }

    std::optional<Motif> rhythmScaled (Motif m, int num, int den)
    {
        if (num <= 0 || den <= 0)
            return std::nullopt;
        if (m.empty())
            return m;
        const int origin = std::min_element (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; })->start;
        for (auto& n : m)
        {
            const int offset = (n.start - origin) * num;
            const int length = n.length * num;
            if (offset % den != 0 || length % den != 0 || length / den <= 0)
                return std::nullopt;
            n.start = origin + offset / den;
            n.length = length / den;
        }
        return m;
    }

    Motif sequence (const Motif& m, int copies, int degrees, const Scale& scale, bool tonal)
    {
        const auto base = normalised (m);
        if (base.empty())
            return {};
        const int origin = std::min_element (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; })->start;
        const int length = span (base);
        const auto firstPosition = diatonicPosition (base.front().note, scale);

        Motif out;
        for (int c = 0; c < std::max (1, copies); ++c)
        {
            Motif copy;
            if (tonal)
            {
                copy = transposedDiatonic (base, c * degrees, scale);
            }
            else
            {
                auto target = firstPosition;
                target.degree += c * degrees;
                copy = transposedReal (base, noteAt (target, scale) - base.front().note);
            }
            for (auto& n : copy)
            {
                n.start += origin + c * length;
                out.push_back (n);
            }
        }
        return out;
    }
} // namespace motif

std::string degreeIntervalName (int degrees, int scaleSize)
{
    const int d = std::abs (degrees);
    if (scaleSize == 7 && d >= 1 && d <= 7)
    {
        static const char* const names[] = { "seconde", "tierce", "quarte", "quinte", "sixte", "septi\xc3\xa8me", "octave" };
        return tr (names[d - 1]);
    }
    return std::to_string (d) + (i18n::isPlural (d) ? trf (" degrés", d) : tr (" degré"));
}

std::vector<MotifVariation> motifVariations (const Motif& input, const Scale& key, const MotifVariationOptions& options)
{
    std::vector<MotifVariation> out;
    if (input.empty())
        return out;

    Motif motif = input;
    std::stable_sort (motif.begin(), motif.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; });

    const auto add = [&] (MotifVariationKind kind, bool tonal, std::string name, std::string description, Motif notes)
    {
        if (notes == motif)
            return; // the motif itself (a symmetric motif...)
        for (const auto& v : out)
            if (v.kind == kind && v.notes == notes)
                return; // the real version of a variation identical to its tonal one
        out.push_back ({ kind, tonal, std::move (name), std::move (description), std::move (notes) });
    };

    const int size = key.numDegrees();
    const bool heptatonic = size == 7;
    const int degrees = options.degrees == 0 ? 1 : options.degrees;
    const bool up = degrees > 0;
    const auto interval = degreeIntervalName (degrees, size);
    // "à la tierce supérieure" in a heptatonic scale, "2 degrés plus haut" otherwise.
    const auto direction = std::string (up ? (heptatonic ? tr (" supérieure") : tr (" plus haut")) : (heptatonic ? tr (" inférieure") : tr (" plus bas")));
    const auto by = heptatonic ? trf ("à la {0}{1}", interval, direction) : interval + direction;

    add (MotifVariationKind::inversion, true, tr ("Renversement tonal"),
         tr ("Miroir dans la gamme autour de la première note : chaque intervalle change de sens (une tierce montante devient une tierce "
             "descendante), la ligne reste dans la tonalité."),
         motif::invertedDiatonic (motif, key));
    add (MotifVariationKind::inversion, false, tr ("Renversement réel"),
         tr ("Miroir exact autour de la première note : chaque intervalle garde sa taille en demi-tons (en pas du tempérament) et change "
             "de sens, quitte à sortir de la gamme."),
         motif::invertedReal (motif));
    add (MotifVariationKind::retrograde, true, tr ("Rétrograde"),
         tr ("Le motif à l'envers : de la dernière note à la première, rythme et silences renversés aussi."),
         motif::retrograde (motif));
    add (MotifVariationKind::retrogradeInversion, true, tr ("Rétrograde du renversement"),
         tr ("Le renversement tonal lu à l'envers (les deux transformations du contrepoint sur la même figure)."),
         motif::retrograde (motif::invertedDiatonic (motif, key)));
    if (auto doubled = motif::rhythmScaled (motif, 2, 1)) // nullopt only for a note of length <= 0
        add (MotifVariationKind::augmentation, true, tr ("Augmentation"),
         tr ("Toutes les valeurs doublées (noire → blanche) : le motif s'élargit, souvent pour une fin de phrase ou un sujet en valeurs "
             "longues."),
         std::move (*doubled));
    if (auto halved = motif::rhythmScaled (motif, 1, 2))
        add (MotifVariationKind::diminution, true, tr ("Diminution"),
             tr ("Toutes les valeurs divisées par deux (noire → croche) : le motif s'accélère."),
             std::move (*halved));

    const int copies = std::clamp (options.copies, 2, 6);
    const auto copiesText = trf ("{0} fois", std::to_string (copies));
    add (MotifVariationKind::sequence, true, trf ("Séquence tonale {0}", up ? tr ("montante") : tr ("descendante")),
         trf ("Le motif répété {0}, chaque fois {1} dans la gamme : les intervalles s'adaptent à la tonalité (une tierce majeure peut "
              "devenir mineure).", copiesText, by),
         motif::sequence (motif, copies, degrees, key, true));
    add (MotifVariationKind::sequence, false, trf ("Séquence réelle {0}", up ? tr ("montante") : tr ("descendante")),
         trf ("Le motif répété {0}, chaque copie départ {1} et garde exactement ses intervalles : la séquence sort de la gamme et tonicise "
              "de nouveaux degrés.", copiesText, by),
         motif::sequence (motif, copies, degrees, key, false));

    const auto first = motif.front().note;
    auto target = diatonicPosition (first, key);
    target.degree += degrees;
    add (MotifVariationKind::transposition, true, tr ("Transposition diatonique"),
         trf ("Le motif déplacé {0} dans la gamme (imitation tonale).", by),
         motif::transposedDiatonic (motif, degrees, key));
    add (MotifVariationKind::transposition, false, tr ("Transposition réelle"),
         trf ("Le motif déplacé {0} avec ses intervalles exacts (imitation réelle, sort de la tonalité si besoin).", by),
         motif::transposedReal (motif, noteAt (target, key) - first));
    return out;
}

} // namespace mbox::theory
