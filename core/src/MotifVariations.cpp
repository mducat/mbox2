#include "mbox/theory/MotifVariations.h"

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
        return names[d - 1];
    }
    return std::to_string (d) + (d > 1 ? " degr\xc3\xa9s" : " degr\xc3\xa9");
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
    const auto direction = std::string (up ? (heptatonic ? " sup\xc3\xa9rieure" : " plus haut") : (heptatonic ? " inf\xc3\xa9rieure" : " plus bas"));
    const auto by = heptatonic ? std::string ("\xc3\xa0 la ") + interval + direction : interval + direction;

    add (MotifVariationKind::inversion, true, "Renversement tonal",
         "Miroir dans la gamme autour de la premi\xc3\xa8re note : chaque intervalle change de sens "
         "(une tierce montante devient une tierce descendante), la ligne reste dans la tonalit\xc3\xa9.",
         motif::invertedDiatonic (motif, key));
    add (MotifVariationKind::inversion, false, "Renversement r\xc3\xa9" "el",
         "Miroir exact autour de la premi\xc3\xa8re note : chaque intervalle garde sa taille en demi-tons (en pas du temp\xc3\xa9rament) "
         "et change de sens, quitte \xc3\xa0 sortir de la gamme.",
         motif::invertedReal (motif));
    add (MotifVariationKind::retrograde, true, "R\xc3\xa9trograde",
         "Le motif \xc3\xa0 l'envers : de la derni\xc3\xa8re note \xc3\xa0 la premi\xc3\xa8re, rythme et silences renvers\xc3\xa9s aussi.",
         motif::retrograde (motif));
    add (MotifVariationKind::retrogradeInversion, true, "R\xc3\xa9trograde du renversement",
         "Le renversement tonal lu \xc3\xa0 l'envers (les deux transformations du contrepoint sur la m\xc3\xaame figure).",
         motif::retrograde (motif::invertedDiatonic (motif, key)));
    if (auto doubled = motif::rhythmScaled (motif, 2, 1)) // nullopt only for a note of length <= 0
        add (MotifVariationKind::augmentation, true, "Augmentation",
         "Toutes les valeurs doubl\xc3\xa9" "es (noire \xe2\x86\x92 blanche) : le motif s'\xc3\xa9largit, souvent pour une fin de phrase ou un sujet en valeurs longues.",
         std::move (*doubled));
    if (auto halved = motif::rhythmScaled (motif, 1, 2))
        add (MotifVariationKind::diminution, true, "Diminution",
             "Toutes les valeurs divis\xc3\xa9" "es par deux (noire \xe2\x86\x92 croche) : le motif s'acc\xc3\xa9l\xc3\xa8re.",
             std::move (*halved));

    const int copies = std::clamp (options.copies, 2, 6);
    const auto copiesText = std::to_string (copies) + " fois";
    add (MotifVariationKind::sequence, true, std::string ("S\xc3\xa9quence tonale ") + (up ? "montante" : "descendante"),
         "Le motif r\xc3\xa9p\xc3\xa9t\xc3\xa9 " + copiesText + ", chaque fois " + by
         + " dans la gamme : les intervalles s'adaptent \xc3\xa0 la tonalit\xc3\xa9 (une tierce majeure peut devenir mineure).",
         motif::sequence (motif, copies, degrees, key, true));
    add (MotifVariationKind::sequence, false, std::string ("S\xc3\xa9quence r\xc3\xa9" "elle ") + (up ? "montante" : "descendante"),
         "Le motif r\xc3\xa9p\xc3\xa9t\xc3\xa9 " + copiesText + ", chaque copie d\xc3\xa9part " + by
         + " et garde exactement ses intervalles : la s\xc3\xa9quence sort de la gamme et tonicise de nouveaux degr\xc3\xa9s.",
         motif::sequence (motif, copies, degrees, key, false));

    const auto first = motif.front().note;
    auto target = diatonicPosition (first, key);
    target.degree += degrees;
    add (MotifVariationKind::transposition, true, "Transposition diatonique",
         "Le motif d\xc3\xa9plac\xc3\xa9 " + by + " dans la gamme (imitation tonale).",
         motif::transposedDiatonic (motif, degrees, key));
    add (MotifVariationKind::transposition, false, "Transposition r\xc3\xa9" "elle",
         "Le motif d\xc3\xa9plac\xc3\xa9 " + by + " avec ses intervalles exacts (imitation r\xc3\xa9" "elle, sort de la tonalit\xc3\xa9 si besoin).",
         motif::transposedReal (motif, noteAt (target, key) - first));
    return out;
}

} // namespace mbox::theory
