#include "mbox/theory/Extensions.h"

#include <algorithm>

namespace mbox::theory
{

namespace
{

    /** Scales the chord may come from, most likely first. */
    std::vector<Scale> candidateScales (const RomanChord& rc)
    {
        const auto& key = rc.key;
        const auto t = key.tonic;
        using namespace scales;

        if (rc.origin == ChordOrigin::Secondary && rc.targetDegree)
        {
            // The key the applied chord tonicises: minor when the target triad is minor.
            const auto target = key.degree (*rc.targetDegree);
            const bool minorTarget = mod12 (key.degree (*rc.targetDegree + 2).value() - target.value()) == 3;
            if (minorTarget)
                return { Scale (target, harmonicMinor), Scale (target, major) };
            return { Scale (target, major), Scale (target, harmonicMinor) };
        }

        const bool fromParallel = rc.origin == ChordOrigin::Borrowed;
        const bool minorScales = (key.mode == Mode::Minor) != fromParallel;
        if (minorScales)
            return { Scale (t, naturalMinor), Scale (t, harmonicMinor), Scale (t, melodicMinor) };
        return { Scale (t, major), Scale (t, melodicMinor) };
    }

    const ChordQuality* seventhQuality (const std::vector<int>& intervals)
    {
        for (const auto* q : chords::all())
            if (q->intervals.size() == 4 && std::equal (q->intervals.begin(), q->intervals.end(), intervals.begin()))
                return q;
        return nullptr;
    }

    /** "m7" -> "m9" / "m11"; "dim7" has no short form. */
    std::string replaceSeven (const std::string& s7, const char* with)
    {
        if (s7 == "dim7")
            return {};
        auto s = s7;
        if (const auto pos = s.find ('7'); pos != std::string::npos)
            s.replace (pos, 1, with);
        return s;
    }

    std::string withSuffix (std::string base, const std::string& suffix)
    {
        return suffix.empty() ? base : base + "(" + suffix + ")";
    }
} // namespace

std::optional<ExtendedChord> extendChord (const RomanChord& rc, Extension extension)
{
    if (extension == Extension::None || rc.special != RomanChord::Special::None
        || rc.origin == ChordOrigin::Cadential || rc.origin == ChordOrigin::Chromatic)
        return std::nullopt;

    const auto root = rc.chord.root().convertedTo (kDefaultDivisions);
    std::vector<int> chordTones;
    for (const int i : rc.chord.quality().intervals)
        chordTones.push_back (i);
    if (chordTones.size() < 3 || chordTones.size() > 4)
        return std::nullopt;

    // The first scale holding every chord tone, read from the chord's root.
    for (const auto& scale : candidateScales (rc))
    {
        if (! std::all_of (chordTones.begin(), chordTones.end(),
                           [&] (int i) { return scale.contains (root.transposed (i)); }))
            continue;

        int degree = -1;
        for (int d = 0; d < 7; ++d)
            if (scale.degree (d) == root)
                degree = d;
        if (degree < 0)
            continue;

        const auto above = [&] (int thirds) { return mod12 (scale.degree (degree + 2 * thirds).value() - root.value()); };

        auto intervals = chordTones;
        if (intervals.size() == 3)
            intervals.push_back (above (3));

        const auto* q7 = seventhQuality (intervals);
        if (q7 == nullptr)
            return std::nullopt;

        ExtendedChord out { Chord (root, *q7), intervals, {}, {}, false };

        // Numeral and symbol of the seventh chord.
        RomanChord seventh = rc;
        seventh.chord = Chord (root, *q7);
        seventh.inversion = 0;
        const auto n7 = seventh.numeral();
        const std::string s7 (q7->symbol);
        const bool flats = rc.alteration < 0 || (rc.alteration == 0 && rc.key.prefersFlats());
        std::string rootName = root.name (flats);

        std::string numeral = n7, suffix = s7;

        if (extension >= Extension::Ninth)
        {
            const int ninth = above (4);
            out.intervals.push_back (12 + ninth);
            const bool natural9 = ninth == 2;

            std::string n9 = n7, s9 = s7, alt;
            if (natural9 && ! replaceSeven (s7, "9").empty())
            {
                s9 = replaceSeven (s7, "9");
                if (const auto pos = n9.find ('7'); pos != std::string::npos)
                    n9.replace (pos, 1, "9");
            }
            else
            {
                alt = ninth == 1 ? "b9" : (ninth == 3 ? "#9" : "9");
            }
            numeral = withSuffix (n9, alt);
            suffix = withSuffix (s9, alt);

            if (extension >= Extension::Eleventh)
            {
                const int eleventh = above (5);
                out.intervals.push_back (12 + eleventh);
                const bool hasMajorThird = std::find (chordTones.begin(), chordTones.end(), 4) != chordTones.end();
                if (eleventh == 5 && hasMajorThird)
                {
                    out.omitsThird = true;
                    out.intervals.erase (std::find (out.intervals.begin(), out.intervals.end(), 4));
                }

                const std::string e = eleventh == 6 ? "#11" : (eleventh == 4 ? "b11" : "11");
                if (alt.empty() && e == "11" && ! replaceSeven (s7, "11").empty())
                {
                    std::string n11 = n7;
                    if (const auto pos = n11.find ('7'); pos != std::string::npos)
                        n11.replace (pos, 1, "11");
                    numeral = n11;
                    suffix = replaceSeven (s7, "11");
                }
                else
                {
                    const auto both = alt.empty() ? e : alt + "," + e;
                    numeral = withSuffix (alt.empty() ? n9 : n7, alt.empty() ? e : both);
                    suffix = withSuffix (alt.empty() ? s9 : s7, alt.empty() ? e : both);
                }
            }
        }

        out.numeral = numeral;
        out.symbol = rootName + suffix;
        if (rc.inversion > 0)
            out.symbol += "/" + rc.bass().convertedTo (kDefaultDivisions).name (flats);
        return out;
    }
    return std::nullopt;
}

std::vector<int> extendedVoicing (const RomanChord& rc, Extension extension, int divisions, int bassOctaveStart)
{
    const auto ext = extendChord (rc, extension);
    if (! ext)
        return rc.voicingIn (divisions, bassOctaveStart);

    auto notes = rc.voicing (bassOctaveStart);
    const auto root = rc.chord.root().convertedTo (kDefaultDivisions).value();
    const auto hasPc = [&] (int pc) { return std::any_of (notes.begin(), notes.end(), [&] (int n) { return mod12 (n) == pc; }); };

    // Added tones above the chord, in stacking order.
    for (const int i : ext->intervals)
    {
        const int pc = mod12 (root + i);
        if (hasPc (pc))
            continue;
        const int top = notes.back();
        notes.push_back (top + 1 + mod12 (pc - (top + 1)));
    }

    // A dropped third (G11): removed unless it is the bass.
    if (ext->omitsThird)
    {
        const int third = mod12 (root + 4);
        notes.erase (std::remove_if (notes.begin() + 1, notes.end(), [&] (int n) { return mod12 (n) == third; }), notes.end());
    }

    if (divisions != kDefaultDivisions)
        for (auto& n : notes)
        {
            const int octave = n >= 0 ? n / 12 : (n - 11) / 12;
            n = octave * divisions + edo::fromSemitones (mod12 (n), divisions);
        }
    return notes;
}

} // namespace mbox::theory
