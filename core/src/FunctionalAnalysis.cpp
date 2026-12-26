#include "mbox/theory/FunctionalAnalysis.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>

namespace mbox::theory
{

namespace
{
    // UTF-8 written as escapes so the source compiles the same with or without /utf-8.
    constexpr const char* kEnDash = "\xE2\x80\x93"; // –
    constexpr const char* kArrow  = "\xE2\x86\x92"; // →

    constexpr std::array<const char*, 7> kRomanUpper { "I", "II", "III", "IV", "V", "VI", "VII" };
    constexpr std::array<const char*, 7> kRomanLower { "i", "ii", "iii", "iv", "v", "vi", "vii" };

    int signedSemitones (int v) noexcept
    {
        const int m = mod12 (v);
        return m > 6 ? m - 12 : m;
    }

    bool hasInterval (const ChordQuality& q, int semitones) noexcept
    {
        return std::find (q.intervals.begin(), q.intervals.end(), semitones) != q.intervals.end();
    }

    bool isMajorLike (const ChordQuality& q) noexcept { return hasInterval (q, 4); }

    bool isDiminishedLike (const ChordQuality& q) noexcept
    {
        return &q == &chords::diminished || &q == &chords::diminished7 || &q == &chords::halfDiminished7;
    }

    bool isMinorLike (const ChordQuality& q) noexcept
    {
        return &q == &chords::minor || &q == &chords::minor7 || &q == &chords::halfDiminished7
            || &q == &chords::diminished;
    }

    /** The functional model only knows triads and plain sevenths: read colour chords as their core. */
    const ChordQuality& functionalQuality (const ChordQuality& q) noexcept
    {
        if (&q == &chords::major6 || &q == &chords::sus2 || &q == &chords::sus4 || &q == &chords::power5)
            return chords::major;
        if (&q == &chords::minor6 || &q == &chords::minorMajor7)
            return chords::minor;
        if (&q == &chords::augmented7)
            return chords::dominant7;
        return q;
    }

    /** Chord tone in the bass (0 = root), 0 when the bass is not a chord tone. */
    int inversionOf (const Chord& chord, std::optional<PitchClass> bass)
    {
        if (! bass)
            return 0;
        const auto& iv = chord.quality().intervals;
        for (std::size_t i = 0; i < iv.size(); ++i)
            if (chord.root().transposed (iv[i]) == *bass)
                return static_cast<int> (i);
        return 0;
    }

    /** Degree (0..6) and alteration of a chromatic root, spelled the usual way (bII, bIII, #IV, bVI, bVII). */
    std::pair<int, int> chromaticDegree (const Key& key, PitchClass root)
    {
        static constexpr std::array<int, 12> degrees { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };
        const int degree = degrees[static_cast<std::size_t> (key.tonic.intervalTo (root))];
        return { degree, signedSemitones (root.value() - key.degree (degree).value()) };
    }

    HarmonicFunction functionOfDegree (int degree, int alteration) noexcept
    {
        switch (degree)
        {
            case 0: case 2: return HarmonicFunction::Tonic;
            case 1: case 3: return HarmonicFunction::Subdominant;
            case 5:         return alteration < 0 ? HarmonicFunction::Subdominant : HarmonicFunction::Tonic;
            default:        return HarmonicFunction::Dominant;
        }
    }

    RomanChord makeRoman (const Key& key, const Chord& chord, int degree, int alteration, HarmonicFunction f, ChordOrigin origin)
    {
        return RomanChord { key, chord, degree, alteration, 0, f, std::nullopt, origin, std::nullopt, RomanChord::Special::None };
    }

    /** "bVI", "iv", "ii": a chord as the target of an applied chord (case from its quality, no figure). */
    std::string targetName (const RomanChord& t)
    {
        std::string text;
        const bool minorLeadingTone = t.key.mode == Mode::Minor && t.degree == 6 && t.alteration == 1;
        if (! minorLeadingTone)
            for (int i = 0; i < std::abs (t.alteration); ++i)
                text += t.alteration < 0 ? "b" : "#";
        const auto d = static_cast<std::size_t> (((t.degree % 7) + 7) % 7);
        text += isMajorLike (t.chord.quality()) ? kRomanUpper[d] : kRomanLower[d];
        return text;
    }

    /** Numeral of an applied chord, up to (and without) its "/target". */
    std::string appliedHead (const RomanChord& rc)
    {
        auto text = rc.numeral();
        if (const auto slash = text.rfind ('/'); slash != std::string::npos && rc.targetDegree)
            text.erase (slash);
        return text;
    }

    bool isTonicChord (const RomanChord& rc) noexcept
    {
        return rc.degree == 0 && rc.alteration == 0 && ! rc.targetDegree && rc.special == RomanChord::Special::None
            && rc.origin != ChordOrigin::Cadential;
    }

    /** V or V7 of the key (not applied, not a cadential 6/4). */
    bool isPrimaryDominant (const RomanChord& rc) noexcept
    {
        return rc.degree == 4 && rc.alteration == 0 && ! rc.targetDegree && isMajorLike (rc.chord.quality())
            && (rc.origin == ChordOrigin::Diatonic || rc.origin == ChordOrigin::Borrowed);
    }

    /** vii° / viiø7 / vii°7 of the key, on the leading tone. */
    bool isPrimaryLeadingTone (const RomanChord& rc) noexcept
    {
        return ! rc.targetDegree && isDiminishedLike (rc.chord.quality())
            && rc.chord.root() == rc.key.tonic.transposed (11)
            && (rc.origin == ChordOrigin::Diatonic || rc.origin == ChordOrigin::Borrowed);
    }

    /** Pitch class a dominant-type chord points at: a fifth below (V) or a semitone above (vii°). */
    PitchClass resolutionOf (const RomanChord& rc) noexcept
    {
        return isDiminishedLike (rc.chord.quality()) ? rc.chord.root().transposed (1) : rc.chord.root().transposed (5);
    }
} // namespace

bool ChordFunction::isDominantType() const noexcept
{
    if (! explained)
        return false;
    if (roman.origin == ChordOrigin::Secondary)
        return true;
    return isPrimaryDominant (roman) || isPrimaryLeadingTone (roman);
}

const char* cadenceName (CadenceKind kind) noexcept
{
    switch (kind)
    {
        case CadenceKind::Perfect:   return tr ("parfaite");
        case CadenceKind::Imperfect: return tr ("imparfaite");
        case CadenceKind::Half:      return tr ("demi-cadence");
        case CadenceKind::Plagal:    return tr ("plagale");
        case CadenceKind::Deceptive: return tr ("rompue");
    }
    return "";
}

FunctionalAnalysis analyseFunctions (const std::vector<AnalysisChord>& input, const Key& home)
{
    FunctionalAnalysis out;
    if (input.empty())
        return out;

    // 12-TET chords, colour chords read as their core.
    std::vector<Chord> chords;
    std::vector<int> inversions;
    for (const auto& c : input)
    {
        const Chord chord (c.chord.root().convertedTo (kDefaultDivisions), functionalQuality (c.chord.quality()));
        chords.push_back (chord);
        inversions.push_back (inversionOf (chord, c.bass ? std::optional (c.bass->convertedTo (kDefaultDivisions)) : std::nullopt));
    }

    const auto keys = analyseKeys (chords, home);
    out.regions = keys.regions;

    const std::size_t n = chords.size();
    std::vector<int> regionOf (n, 0);
    for (std::size_t r = 0; r < keys.regions.size(); ++r)
        for (int i = keys.regions[r].first; i <= keys.regions[r].last; ++i)
            regionOf[static_cast<std::size_t> (i)] = static_cast<int> (r);

    // 1. The key's own reading (any inversion: the Neapolitan only exists as N6).
    for (std::size_t i = 0; i < n; ++i)
    {
        const int region = regionOf[i];
        const auto& key = keys.regions[static_cast<std::size_t> (region)].key;
        std::optional<RomanChord> reading = keys.chords[i];
        if (! reading)
            for (const auto& rc : chordsInKey (key))
                if (rc.chord == chords[i] && rc.origin != ChordOrigin::Cadential)
                {
                    reading = rc;
                    break;
                }

        ChordFunction f { region, key, makeRoman (key, chords[i], 0, 0, HarmonicFunction::Tonic, ChordOrigin::Chromatic),
                          {}, reading.has_value(), false, std::nullopt };
        if (reading)
        {
            f.roman = reading->withInversion (inversions[i]);
        }
        else
        {
            const auto [degree, alteration] = chromaticDegree (key, chords[i].root());
            f.roman = makeRoman (key, chords[i], degree, alteration, functionOfDegree (degree, alteration), ChordOrigin::Chromatic)
                          .withInversion (inversions[i]);
        }
        f.numeral = f.roman.numeral();
        out.chords.push_back (std::move (f));
    }

    // 2. Applied chords the map does not have (or reads as borrowed): from the end, so that
    //    the chord they lead to is already settled.
    for (std::size_t i = n - 1; i-- > 0;)
    {
        auto& f = out.chords[i];
        const auto& next = out.chords[i + 1];
        if (next.region != f.region || ! next.explained || next.roman.targetDegree
            || next.roman.special != RomanChord::Special::None || isTonicChord (next.roman))
            continue;
        if (f.explained && (f.roman.origin == ChordOrigin::Diatonic || f.roman.origin == ChordOrigin::Secondary))
            continue;

        // A borrowed chord keeps its reading unless it is a real dominant / leading-tone seventh
        // (bVII7 -> bIII is V7/bIII, but bIII -> bVI stays modal mixture).
        const auto& q = chords[i].quality();
        const bool sevenths = &q == &chords::dominant7 || &q == &chords::diminished7;
        if (f.explained && ! sevenths)
            continue;
        const bool dominant = &q == &chords::major || &q == &chords::dominant7;
        const bool leading = &q == &chords::diminished7 || &q == &chords::diminished || &q == &chords::halfDiminished7;
        const int motion = chords[i].root().intervalTo (next.roman.chord.root());
        if (! ((dominant && motion == 5) || (leading && motion == 1)))
            continue;

        const int degree = (next.roman.degree + (dominant ? 4 : 6)) % 7;
        auto rc = makeRoman (f.key, chords[i], degree, signedSemitones (chords[i].root().value() - f.key.degree (degree).value()),
                             next.roman.function, ChordOrigin::Secondary);
        rc.targetDegree = next.roman.degree;
        rc = rc.withInversion (inversions[i]);
        f.roman = rc;
        f.numeral = appliedHead (rc) + "/" + targetName (next.roman);
        f.explained = true;
    }

    // 3. Cadential 6/4: I6/4 (i6/4) -> V.
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        auto& f = out.chords[i];
        const auto& next = out.chords[i + 1];
        if (! f.explained || next.region != f.region || ! isTonicChord (f.roman) || f.roman.inversion != 2
            || f.roman.size() != 3 || ! isPrimaryDominant (next.roman))
            continue;
        for (const auto& rc : chordsInKey (f.key))
            if (rc.origin == ChordOrigin::Cadential && rc.chord == f.roman.chord)
            {
                f.roman = rc;
                f.numeral = rc.numeral();
                break;
            }
    }

    // 4. Resolutions.
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        auto& f = out.chords[i];
        f.resolves = f.isDominantType() && out.chords[i + 1].roman.chord.root() == resolutionOf (f.roman);
    }

    // 5. Pivots of the modulations, read in both keys.
    for (std::size_t r = 1; r < keys.regions.size(); ++r)
        if (const auto pivot = keys.regions[r].pivot)
        {
            const auto idx = static_cast<std::size_t> (*pivot);
            const auto before = spellInKey (keys.regions[r - 1].key, chords[idx]);
            const auto after  = spellInKey (keys.regions[r].key, chords[idx]);
            if (before && after)
                out.chords[idx].pivot = PivotChord { before->withInversion (inversions[idx]), after->withInversion (inversions[idx]) };
        }

    // 6. Cadences.
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto& a = out.chords[i - 1];
        const auto& b = out.chords[i];
        if (a.region != b.region || ! a.explained || ! b.explained)
            continue;

        const int index = static_cast<int> (i);
        if ((isPrimaryDominant (a.roman) || isPrimaryLeadingTone (a.roman)) && isTonicChord (b.roman))
        {
            const bool perfect = isPrimaryDominant (a.roman) && a.roman.inversion == 0 && b.roman.inversion == 0;
            out.cadences.push_back ({ index, perfect ? CadenceKind::Perfect : CadenceKind::Imperfect });
        }
        else if (isPrimaryDominant (a.roman) && b.roman.degree == 5 && ! b.roman.targetDegree
                 && (b.roman.alteration == 0 || b.roman.origin == ChordOrigin::Borrowed))
        {
            out.cadences.push_back ({ index, CadenceKind::Deceptive });
        }
        else if (a.roman.degree == 3 && a.roman.alteration == 0 && ! a.roman.targetDegree
                 && a.roman.special == RomanChord::Special::None && isTonicChord (b.roman))
        {
            out.cadences.push_back ({ index, CadenceKind::Plagal });
        }
    }
    if (const auto& last = out.chords.back(); last.explained && isPrimaryDominant (last.roman))
        out.cadences.push_back ({ static_cast<int> (n - 1), CadenceKind::Half });

    // 7. ii-V(-I) units.
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        const auto& a = out.chords[i];
        const auto& b = out.chords[i + 1];
        const bool pivotIntoB = a.pivot && out.regions[static_cast<std::size_t> (b.region)].pivot == static_cast<int> (i);
        if ((a.region != b.region && ! pivotIntoB) || ! a.explained || ! b.explained)
            continue;
        if (! isMinorLike (a.roman.chord.quality()) || a.roman.chord.root().intervalTo (b.roman.chord.root()) != 5)
            continue;

        const bool primary = isPrimaryDominant (b.roman);
        const bool applied = b.roman.origin == ChordOrigin::Secondary && isMajorLike (b.roman.chord.quality());
        if (! primary && ! applied)
            continue;

        TwoFive tf;
        tf.first = static_cast<int> (i);
        tf.last = tf.first + 1;
        if (i + 2 < n && out.chords[i + 2].region == b.region && out.chords[i + 2].roman.chord.root() == resolutionOf (b.roman)
            && out.chords[i + 2].explained && out.chords[i + 2].roman.origin != ChordOrigin::Cadential)
        {
            tf.resolved = true;
            tf.last = tf.first + 2;
        }

        if (primary)
        {
            tf.label = std::string ("ii") + kEnDash + "V" + (tf.resolved ? std::string (kEnDash) + "I" : std::string());
        }
        else
        {
            tf.targetDegree = b.roman.targetDegree;
            const auto slash = b.numeral.rfind ('/');
            tf.label = std::string ("ii") + kEnDash + "V " + kArrow + " " + (slash != std::string::npos ? b.numeral.substr (slash + 1) : std::string());
        }
        out.twoFives.push_back (std::move (tf));
    }

    return out;
}

} // namespace mbox::theory
