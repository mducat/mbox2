#include "mbox/theory/Substitutions.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>

namespace mbox::theory
{

ReharmFamily familyOf (ReharmTechnique t) noexcept
{
    using T = ReharmTechnique;
    switch (t)
    {
        case T::TritoneSubstitution:
        case T::Backdoor:
        case T::AeolianCadence:       return ReharmFamily::Dominant;
        case T::SecondaryDominant:
        case T::TwoFive:
        case T::DominantChain:
        case T::ColtraneChanges:      return ReharmFamily::Preparation;
        case T::PassingDiminished:
        case T::CommonToneDiminished:
        case T::LineCliche:
        case T::Pedal:                return ReharmFamily::Passing;
        case T::DiatonicSubstitution:
        case T::ModalBorrowing:
        case T::ChromaticMediant:
        case T::ChromaticPredominant: return ReharmFamily::Colour;
    }
    return ReharmFamily::Colour;
}

const char* reharmTechniqueName (ReharmTechnique t) noexcept
{
    using T = ReharmTechnique;
    switch (t)
    {
        case T::TritoneSubstitution:  return tr ("Substitution tritonique");
        case T::Backdoor:             return tr ("Dominante backdoor");
        case T::AeolianCadence:       return tr ("Cadence éolienne");
        case T::SecondaryDominant:    return tr ("Dominante secondaire");
        case T::TwoFive:              return "ii – V";
        case T::DominantChain:        return tr ("Cycle des dominantes");
        case T::ColtraneChanges:      return tr ("Changements de Coltrane");
        case T::PassingDiminished:    return tr ("Diminué de passage");
        case T::CommonToneDiminished: return tr ("Diminué à note commune");
        case T::LineCliche:           return tr ("Line cliché");
        case T::Pedal:                return tr ("Pédale");
        case T::DiatonicSubstitution: return tr ("Substitution diatonique");
        case T::ModalBorrowing:       return tr ("Emprunt modal");
        case T::ChromaticMediant:     return tr ("Médiante chromatique");
        case T::ChromaticPredominant: return tr ("Pré-dominante chromatique");
    }
    return "";
}

const char* reharmFamilyName (ReharmFamily f) noexcept
{
    switch (f)
    {
        case ReharmFamily::Dominant:    return tr ("Dominantes");
        case ReharmFamily::Preparation: return tr ("Préparations");
        case ReharmFamily::Passing:     return tr ("Passages");
        case ReharmFamily::Colour:      return tr ("Couleurs");
    }
    return "";
}

namespace
{
    constexpr const char* kDash = " – ";

    std::string join (const std::vector<ReharmChord>& chords, bool numerals)
    {
        std::string s;
        for (const auto& c : chords)
        {
            if (! s.empty())
                s += kDash;
            s += numerals ? c.numeral : c.symbol;
        }
        return s;
    }
} // namespace

std::string ReharmProposal::symbols() const  { return join (chords, false); }
std::string ReharmProposal::numerals() const { return join (chords, true); }

namespace
{
    int mod12 (int v) noexcept { return ((v % 12) + 12) % 12; }

    Chord to12 (const Chord& c) { return Chord (c.root().convertedTo (kDefaultDivisions), c.quality()); }

    bool hasInterval (const Chord& c, int semitones)
    {
        for (const int i : c.quality().intervals)
            if (mod12 (i) == semitones)
                return true;
        return false;
    }

    bool majorThird (const Chord& c) { return hasInterval (c, 4); }
    bool minorThird (const Chord& c) { return hasInterval (c, 3) && ! hasInterval (c, 4); }
    bool perfectFifth (const Chord& c) { return hasInterval (c, 7); }

    bool isDominantLike (const Chord& c)
    {
        const auto* q = &c.quality();
        return q == &chords::major || q == &chords::dominant7;
    }

    /** A chord that can be tonicised (major or minor with a perfect fifth). */
    bool canBeTarget (const Chord& c) { return perfectFifth (c) && (majorThird (c) || minorThird (c)); }

    bool isSeventh (const Chord& c) { return c.quality().intervals.size() >= 4; }

    // -- Naming -----------------------------------------------------------------

    constexpr std::array<const char*, 7> kUpper { "I", "II", "III", "IV", "V", "VI", "VII" };
    constexpr std::array<const char*, 7> kLower { "i", "ii", "iii", "iv", "v", "vi", "vii" };

    /** Roman numeral of a root in a key ("bVI", "#iv"), case from `upper`. */
    std::string rootNumeral (const Key& key, int root, bool upper)
    {
        const int offset = mod12 (root - key.tonic.value());
        const auto scale = key.scale();
        int bestDegree = 0, bestAlteration = 99;
        for (int d = 0; d < 7; ++d)
        {
            int alt = mod12 (offset - key.tonic.intervalTo (scale.degree (d)));
            if (alt > 6)
                alt -= 12;
            if (std::abs (alt) > 1)
                continue;
            // Natural first, then flat, then sharp; in minor, the raised third, sixth and seventh
            // are "#iii", "#vi", "#vii" (not "biv", "bvii", "bi").
            const bool raised = key.mode == Mode::Minor && (offset == 4 || offset == 9 || offset == 11);
            const auto rank = [raised] (int a) { return a == 0 ? 0 : ((a < 0) != raised ? 1 : 2); };
            if (bestAlteration == 99 || rank (alt) < rank (bestAlteration))
            {
                bestDegree = d;
                bestAlteration = alt;
            }
        }
        std::string s = bestAlteration < 0 ? "b" : (bestAlteration > 0 ? "#" : "");
        s += upper ? kUpper[static_cast<std::size_t> (bestDegree)] : kLower[static_cast<std::size_t> (bestDegree)];
        return s;
    }

    /** Numeral suffix of a quality, as RomanChord::numeral writes it. */
    std::string qualitySuffix (const Chord& c)
    {
        const auto* q = &c.quality();
        if (q == &chords::diminished)       return "°";
        if (q == &chords::diminished7)      return "°7";
        if (q == &chords::halfDiminished7)  return "ø7";
        if (q == &chords::augmented)        return "+";
        if (q == &chords::augmented7)       return "+7";
        if (q == &chords::major7)           return "M7";
        if (q == &chords::dominant7 || q == &chords::minor7) return "7";
        if (q == &chords::minorMajor7)      return "(M7)";
        if (q == &chords::major6 || q == &chords::minor6) return "(6)";
        if (q == &chords::sus2)             return "sus2";
        if (q == &chords::sus4)             return "sus4";
        return "";
    }

    std::string genericNumeral (const Key& key, const Chord& c)
    {
        const bool upper = majorThird (c) || (! minorThird (c) && &c.quality() != &chords::diminished
                                              && &c.quality() != &chords::diminished7 && &c.quality() != &chords::halfDiminished7);
        return rootNumeral (key, c.root().value(), upper) + qualitySuffix (c);
    }
} // namespace

std::string numeralIn (const Key& key, const Chord& c)
{
    if (const auto rc = spellInKey (key, c))
        return rc->numeral();
    return genericNumeral (key, c);
}

namespace
{
    /** Numeral of the chord a secondary chord points to: "ii", "V", "bVI". */
    std::string targetNumeral (const Key& key, const Chord& target)
    {
        return rootNumeral (key, target.root().value(), ! minorThird (target));
    }

    bool isKeyTonic (const Key& key, const Chord& c)
    {
        return c.root() == key.tonic && (key.mode == Mode::Major ? majorThird (c) : minorThird (c));
    }

    std::string noteName (const Key& key, int pc) { return PitchClass (pc).name (key.prefersFlats()); }
    std::string flatName (int pc) { return PitchClass (pc).name (true); }

    const char* functionNameFr (HarmonicFunction f) noexcept
    {
        switch (f)
        {
            case HarmonicFunction::Tonic:       return tr ("tonique");
            case HarmonicFunction::Subdominant: return tr ("sous-dominante");
            case HarmonicFunction::Dominant:    return tr ("dominante");
        }
        return "";
    }

    // -- Melody -------------------------------------------------------------------

    /** How well a 12-TET pitch class sits on a chord, 0..1 (before the passing-note tolerance). */
    double noteRating (const Chord& c, int pc)
    {
        const int iv = mod12 (pc - c.root().value());
        if (hasInterval (c, iv))
            return 1.0;

        const bool maj3 = majorThird (c), min3 = minorThird (c);
        const bool dom = maj3 && hasInterval (c, 10);
        const bool dim = hasInterval (c, 6) && ! perfectFifth (c);
        const bool hasSeventh = hasInterval (c, 10) || hasInterval (c, 11) || (dim && hasInterval (c, 9));

        switch (iv)
        {
            case 2:  return dim ? 0.6 : 0.8;                       // 9th
            case 5:  return min3 ? 0.8 : (dim ? 0.6 : 0.1);         // 11th: avoid note over a major third
            case 9:  return dim ? 0.3 : (min3 && ! hasSeventh ? 0.6 : 0.75); // 13th / added 6th
            case 11: return dom ? 0.0 : (maj3 ? 0.7 : (min3 ? 0.5 : 0.3));   // major 7th
            case 10: return hasSeventh ? 0.0 : 0.6;                 // minor 7th added to a triad
            case 1:  return dom ? 0.6 : (dim ? 0.3 : 0.0);          // b9: only on a dominant
            case 3:  return dom ? 0.6 : 0.0;                        // #9
            case 6:  return dom ? 0.6 : (maj3 && ! dom ? 0.5 : 0.0); // #11 (Lydian)
            case 8:  return dom ? 0.6 : (min3 ? 0.4 : 0.0);         // b13
            default: return 0.0;
        }
    }

    struct FitSum
    {
        double weighted = 0.0, weight = 0.0;
        double value() const { return weight > 0.0 ? weighted / weight : -1.0; }
    };

    void accumulateFit (FitSum& sum, const Chord& c12, const std::vector<MelodyNote>& melody, double start, double beats, int divisions)
    {
        const double end = start + beats;
        for (const auto& m : melody)
        {
            const double from = std::max (start, m.start), to = std::min (end, m.end());
            if (to - from <= 1.0e-6)
                continue;
            const int pc = PitchClass::fromNote (m.note, divisions).convertedTo (kDefaultDivisions).value();
            // Heard on the chord's arrival or on a beat: it is "strong".
            const bool heldIn = m.start < start - 1.0e-6;
            const bool onBeat = std::abs (m.start - std::round (m.start)) < 1.0e-6;
            const bool strong = heldIn || onBeat;
            double r = noteRating (c12, pc);
            if (r < 0.45 && ! heldIn && (m.beats <= 0.5 || ! onBeat))
                r = 0.45; // short or off-beat: a passing or neighbour note
            const double w = (to - from) * (strong ? 1.5 : 1.0);
            sum.weighted += w * r;
            sum.weight += w;
        }
    }

    // -- Context --------------------------------------------------------------------

    struct Context
    {
        std::vector<Chord> chords;    // 12-TET
        std::vector<int> inversions, beats;
        std::vector<double> starts;
        KeyAnalysis keys;
        std::vector<Key> keyOf;       // local key of each chord
        std::vector<MelodyNote> melody;
        int divisions = kDefaultDivisions;
        int s = 0;
        bool sevenths = false;        // the progression already uses seventh chords

        int size() const { return static_cast<int> (chords.size()); }
        const Key& key() const { return keyOf[static_cast<std::size_t> (s)]; }
        const Chord& chord (int i) const { return chords[static_cast<std::size_t> (i)]; }
        int beatsOf (int i) const { return beats[static_cast<std::size_t> (i)]; }
        bool flats() const { return key().prefersFlats(); }

        int spanBeats (int first, int last) const
        {
            int b = 0;
            for (int i = first; i <= last; ++i)
                b += beatsOf (i);
            return b;
        }

        PitchClass bassOf (int i) const
        {
            const auto& c = chord (i);
            const auto& iv = c.quality().intervals;
            const int inv = std::clamp (inversions[static_cast<std::size_t> (i)], 0, static_cast<int> (iv.size()) - 1);
            return c.root().transposed (iv[static_cast<std::size_t> (inv)]);
        }

        std::string numeralOf (int i) const
        {
            const auto& r = keys.chords[static_cast<std::size_t> (i)];
            if (r && keyOf[static_cast<std::size_t> (i)] == key())
                return r->withInversion (inversions[static_cast<std::size_t> (i)]).numeral();
            return numeralIn (key(), chord (i));
        }

        std::string name (int i) const { return chord (i).symbol (flats()); }
    };

    /** How to spell a new chord's root: as the key does, or with flats (bII, bVI, bVII...) or sharps (leading tones). */
    enum class Spell { key, flats, sharps };

    ReharmChord make (const Context& ctx, const Chord& c, int beats, std::string numeral = {}, Spell spell = Spell::key)
    {
        const bool useFlats = spell == Spell::key ? ctx.flats() : spell == Spell::flats;
        return { c, c.root(), beats, numeral.empty() ? numeralIn (ctx.key(), c) : std::move (numeral), c.symbol (useFlats), -1 };
    }

    ReharmChord keep (const Context& ctx, int i, int beats)
    {
        const auto bass = ctx.bassOf (i);
        std::string symbol = ctx.name (i);
        if (bass != ctx.chord (i).root())
            symbol += "/" + bass.name (ctx.flats());
        return { ctx.chord (i), bass, beats, ctx.numeralOf (i), symbol, i };
    }

    ReharmChord withBass (const Context& ctx, ReharmChord c, PitchClass bass)
    {
        if (bass == c.bass)
            return c;
        c.bass = bass;
        const auto slash = c.symbol.find ('/');
        c.symbol = c.symbol.substr (0, slash) + "/" + bass.name (ctx.flats());
        // Over a pedal the numeral also shows the degree of the bass: "IV (péd. I)".
        c.numeral += trf (" (péd. {0})", rootNumeral (ctx.key(), bass.value(), true));
        return c;
    }

    /** Splits `total` beats into `parts` lengths >= 1, the longest first; empty if impossible. */
    std::vector<int> split (int total, int parts)
    {
        if (parts <= 0 || total < parts)
            return {};
        std::vector<int> r (static_cast<std::size_t> (parts), total / parts);
        for (int i = 0; i < total % parts; ++i)
            ++r[static_cast<std::size_t> (i)];
        return r;
    }

    struct Builder
    {
        const Context& ctx;
        std::vector<ReharmProposal> out;

        void add (ReharmTechnique t, int first, int last, std::vector<ReharmChord> chords, double score,
                  std::string label, std::string reason)
        {
            if (chords.empty())
                return;
            // Same chords as the original: nothing to propose.
            if (static_cast<int> (chords.size()) == last - first + 1)
            {
                bool same = true;
                for (int i = first; i <= last && same; ++i)
                {
                    const auto& c = chords[static_cast<std::size_t> (i - first)];
                    same = c.chord == ctx.chord (i) && c.bass == ctx.bassOf (i) && c.beats == ctx.beatsOf (i);
                }
                if (same)
                    return;
            }
            ReharmProposal p;
            p.technique = t;
            p.first = first;
            p.last = last;
            p.chords = std::move (chords);
            p.score = score;
            p.label = std::move (label);
            p.reason = std::move (reason);
            out.push_back (std::move (p));
        }
    };

    // -- Dominants -------------------------------------------------------------------

    /** The index of the chord the dominant at `i` resolves to (root a fifth below), or -1. */
    int dominantTarget (const Context& ctx, int i)
    {
        if (i + 1 >= ctx.size() || ! isDominantLike (ctx.chord (i)))
            return -1;
        const auto& t = ctx.chord (i + 1);
        return mod12 (ctx.chord (i).root().value() - t.root().value()) == 7 ? i + 1 : -1;
    }

    void addDominantSubstitutes (Builder& b)
    {
        const auto& ctx = b.ctx;
        const int s = ctx.s;
        const auto& cur = ctx.chord (s);
        if (! isDominantLike (cur))
            return;

        const auto& reading = ctx.keys.chords[static_cast<std::size_t> (s)];
        const int target = dominantTarget (ctx, s);
        const bool readAsDominant = reading && (reading->targetDegree.has_value()
                                                || (reading->degree == 4 && reading->alteration == 0));
        if (target < 0 && ! readAsDominant)
            return;

        const int root = cur.root().value();
        const int beats = ctx.beatsOf (s);
        const std::string from = ctx.name (s);
        const Key& key = ctx.key();
        const bool toTonic = target >= 0 && isKeyTonic (key, ctx.chord (target));
        const std::string targetName = target >= 0 ? ctx.name (target) : std::string();
        const std::string targetNum = target >= 0 ? targetNumeral (key, ctx.chord (target)) : std::string();

        // Tritone substitution.
        {
            const Chord sub (PitchClass (root + 6), chords::dominant7);
            const std::string numeral = target < 0 || toTonic ? "subV7" : "subV7/" + targetNum;
            const std::string tritone = noteName (key, root + 4) + " – " + noteName (key, root + 10);
            std::string reason = trf ("{0} partage avec {1} son triton ({2}) : il garde la tension de la dominante", sub.symbol (true), from, tritone);
            reason += target >= 0 ? trf (" et sa basse descend d'un demi-ton vers {0}.", targetName) : ".";
            b.add (ReharmTechnique::TritoneSubstitution, s, s, { make (ctx, sub, beats, numeral, Spell::flats) },
                   target >= 0 ? 0.78 : 0.5, reharmTechniqueName (ReharmTechnique::TritoneSubstitution), reason);
        }

        if (target < 0)
            return;
        const auto& t = ctx.chord (target);
        const int targetRoot = t.root().value();

        // Related ii before the dominant (ii - V), and ii - subV.
        if (const auto parts = split (beats, 2); ! parts.empty())
        {
            const Chord ii (PitchClass (targetRoot + 2), majorThird (t) ? chords::minor7 : chords::halfDiminished7);
            const Chord v (cur.root(), chords::dominant7);
            const std::string iiNum = toTonic ? numeralIn (key, ii) : "ii" + qualitySuffix (ii) + "/" + targetNum;
            b.add (ReharmTechnique::TwoFive, s, s,
                   { make (ctx, ii, parts[0], iiNum), make (ctx, v, parts[1], toTonic ? "V7" : "V7/" + targetNum) },
                   0.7, std::string (tr ("ii – V (ii relatif)")),
                   trf ("{0} prépare {1} : basse par quintes ({2} – {3} – {4}), le ii – V – {5} complet vers {6}.", ii.symbol (ctx.flats()), v.symbol (ctx.flats()), noteName (key, targetRoot + 2), noteName (key, root), noteName (key, targetRoot), majorThird (t) ? "I" : "i", targetName));

            const Chord sub (PitchClass (root + 6), chords::dominant7);
            b.add (ReharmTechnique::TwoFive, s, s,
                   { make (ctx, ii, parts[0], iiNum), make (ctx, sub, parts[1], toTonic ? "subV7" : "subV7/" + targetNum, Spell::flats) },
                   0.6, std::string (tr ("ii – subV7")),
                   trf ("{0} – {1} – {2} : la basse descend par demi-tons, le triton de la dominante reste.", ii.symbol (ctx.flats()), sub.symbol (true), targetName));
        }

        // Backdoor and Aeolian cadences land on a major tonic, not on another dominant.
        if (! majorThird (t) || hasInterval (t, 10))
            return;

        // Backdoor dominant: bVII7 (and iv7 before it), borrowed from the parallel minor.
        {
            const Chord iv (PitchClass (targetRoot + 5), chords::minor7);
            const Chord bVII (PitchClass (targetRoot + 10), chords::dominant7);
            const std::string reason = trf ("{0} arrive sur {1} par la « porte de derrière » : sa basse monte d'un ton et ses notes viennent du mode mineur ({2}, {3}), "
                                            "une cadence douce, sans sensible.", bVII.symbol (true), targetName, flatName (targetRoot + 8), flatName (targetRoot + 10));
            const std::string bVIINum = toTonic ? "bVII7" : "bVII7/" + targetNum;
            if (const auto parts = split (beats, 2); ! parts.empty())
                b.add (ReharmTechnique::Backdoor, s, s,
                       { make (ctx, iv, parts[0], toTonic ? "iv7" : "iv7/" + targetNum, Spell::flats), make (ctx, bVII, parts[1], bVIINum, Spell::flats) },
                       0.62, tr ("iv7 – bVII7 (backdoor)"), reason);
            b.add (ReharmTechnique::Backdoor, s, s, { make (ctx, bVII, beats, bVIINum, Spell::flats) },
                   0.55, tr ("bVII7 (backdoor)"), reason);
        }

        // Aeolian cadence bVI - bVII - I.
        if (const auto parts = split (beats, 2); ! parts.empty())
        {
            const Chord bVI (PitchClass (targetRoot + 8), chords::major), bVII (PitchClass (targetRoot + 10), chords::major);
            b.add (ReharmTechnique::AeolianCadence, s, s,
                   { make (ctx, bVI, parts[0], toTonic ? "bVI" : "bVI/" + targetNum, Spell::flats),
                     make (ctx, bVII, parts[1], toTonic ? "bVII" : "bVII/" + targetNum, Spell::flats) },
                   0.5, reharmTechniqueName (ReharmTechnique::AeolianCadence),
                   trf ("bVI – bVII – I : deux accords empruntés au mineur qui montent par tons vers {0} (rock, musique de film), à la place de la "
                        "dominante.", targetName));
        }
    }

    // -- Preparations ------------------------------------------------------------------

    void addPreparations (Builder& b)
    {
        const auto& ctx = b.ctx;
        const int s = ctx.s;
        if (s + 1 >= ctx.size())
            return;
        const int t = s + 1;
        const auto& target = ctx.chord (t);
        if (! canBeTarget (target))
            return;

        const Key& key = ctx.key();
        const int targetRoot = target.root().value();
        const int beats = ctx.beatsOf (s);
        const bool toTonic = isKeyTonic (key, target);
        const std::string targetName = ctx.name (t);
        const std::string targetNum = targetNumeral (key, target);
        const std::string vNum = toTonic ? "V7" : "V7/" + targetNum;
        const Chord v (PitchClass (targetRoot + 7), chords::dominant7);
        const bool alreadyDominant = dominantTarget (ctx, s) == t;
        const std::string leading = noteName (key, targetRoot + 11);

        // Secondary dominant of the next chord.
        if (! alreadyDominant)
        {
            const std::string label = toTonic ? std::string (tr ("Dominante (V7)")) : trf ("Dominante secondaire ({0})", vNum);
            const std::string reason = toTonic
                ? trf ("{0} amène la tonique {1} : sa sensible {2} monte vers {3}.", v.symbol (ctx.flats()), targetName, leading, noteName (key, targetRoot))
                : trf ("{0} ({1}) tonicise {2} : sa sensible {3} monte vers {4}, l'accord suivant sonne comme une petite tonique.", v.symbol (ctx.flats()), vNum, targetName, leading, noteName (key, targetRoot));
            if (const auto parts = split (beats, 2); ! parts.empty())
                b.add (ReharmTechnique::SecondaryDominant, s, s, { keep (ctx, s, parts[0]), make (ctx, v, parts[1], vNum, Spell::sharps) },
                       0.72, label, reason);
            const bool predominant = mod12 (ctx.chord (s).root().value() - targetRoot) == 2 || mod12 (ctx.chord (s).root().value() - targetRoot) == 5;
            b.add (ReharmTechnique::SecondaryDominant, s, s, { make (ctx, v, beats, vNum, Spell::sharps) },
                   predominant ? 0.5 : 0.6, label, reason);
        }

        // ii - V of the next chord (when the chord is not already its dominant: see addDominantSubstitutes).
        if (! alreadyDominant && ! (ctx.chord (s).root().value() == mod12 (targetRoot + 2) && ! majorThird (ctx.chord (s))))
        {
            const Chord ii (PitchClass (targetRoot + 2), majorThird (target) ? chords::minor7 : chords::halfDiminished7);
            const std::string iiNum = toTonic ? numeralIn (key, ii) : "ii" + qualitySuffix (ii) + "/" + targetNum;
            const std::string reason = trf ("{0} – {1} – {2} : le ii – V de {3}, basse par quintes, qui en fait une cible.", ii.symbol (ctx.flats()), v.symbol (ctx.flats()), targetName, targetName);
            if (const auto parts = split (beats, 4); beats >= 4 && ! parts.empty())
                b.add (ReharmTechnique::TwoFive, s, s,
                       { keep (ctx, s, parts[0] + parts[1]), make (ctx, ii, parts[2], iiNum), make (ctx, v, parts[3], vNum, Spell::sharps) },
                       0.58, trf ("ii – V vers {0}", targetName), reason);
            if (const auto parts = split (beats, 2); ! parts.empty())
                b.add (ReharmTechnique::TwoFive, s, s, { make (ctx, ii, parts[0], iiNum), make (ctx, v, parts[1], vNum, Spell::sharps) },
                       0.62, trf ("ii – V vers {0}", targetName), reason);
        }

        // Chain of dominants over one or two chords before a target.
        for (int span = 1; span <= 2; ++span)
        {
            const int last = s + span - 1, tt = last + 1;
            if (tt >= ctx.size() || ! canBeTarget (ctx.chord (tt)))
                continue;
            const int total = ctx.spanBeats (s, last);
            const int count = std::min (4, total >= 8 ? total / 2 : total);
            if (count < 2)
                continue;
            const auto parts = split (total, count);
            const int ttr = ctx.chord (tt).root().value();
            const bool ttTonic = isKeyTonic (key, ctx.chord (tt));
            std::vector<ReharmChord> chain;
            std::string line;
            for (int k = 0; k < count; ++k)
            {
                const int fifthsAbove = count - k; // the last one is V7 of the target
                const Chord d (PitchClass (ttr + 7 * fifthsAbove), chords::dominant7);
                std::string num = "V7";
                for (int f = 1; f < fifthsAbove; ++f)
                    num += "/V";
                if (! ttTonic)
                    num += "/" + targetNumeral (key, ctx.chord (tt));
                chain.push_back (make (ctx, d, parts[static_cast<std::size_t> (k)], num, Spell::sharps));
                line += d.symbol (ctx.flats()) + " → ";
            }
            line += ctx.name (tt);
            b.add (ReharmTechnique::DominantChain, s, last, std::move (chain), span == 2 ? 0.55 : 0.48,
                   reharmTechniqueName (ReharmTechnique::DominantChain),
                   trf ("Chaque accord est la dominante du suivant ({0}) : la basse descend par quintes et la tension se relance jusqu'à la cible.", line));
        }

        // Coltrane changes towards a major target.
        for (int span = 1; span <= 2; ++span)
        {
            const int last = s + span - 1, tt = last + 1;
            if (tt >= ctx.size() || ! majorThird (ctx.chord (tt)) || ! perfectFifth (ctx.chord (tt)))
                continue;
            const int total = ctx.spanBeats (s, last);
            if (total < 4)
                continue;
            const int T = ctx.chord (tt).root().value();
            std::vector<Chord> seq;
            if (total >= 5)
                seq.push_back (Chord (PitchClass (T + 3), chords::dominant7)); // V7 of bVI
            seq.push_back (Chord (PitchClass (T + 8), chords::major7));        // bVI
            seq.push_back (Chord (PitchClass (T + 11), chords::dominant7));    // V7 of III
            seq.push_back (Chord (PitchClass (T + 4), chords::major7));        // III
            seq.push_back (Chord (PitchClass (T + 7), chords::dominant7));     // V7
            const auto parts = split (total, static_cast<int> (seq.size()));
            const bool ttTonic = isKeyTonic (key, ctx.chord (tt));
            const std::string suffix = ttTonic ? "" : "/" + targetNumeral (key, ctx.chord (tt));
            const std::vector<std::string> nums = seq.size() == 5
                ? std::vector<std::string> { "V7/bVI", "bVIM7", "V7/III", "IIIM7", "V7" }
                : std::vector<std::string> { "bVIM7", "V7/III", "IIIM7", "V7" };
            std::vector<ReharmChord> chordsOut;
            for (std::size_t k = 0; k < seq.size(); ++k)
                chordsOut.push_back (make (ctx, seq[k], parts[k], nums[k] + suffix, k <= 1 ? Spell::flats : Spell::key));
            b.add (ReharmTechnique::ColtraneChanges, s, last, std::move (chordsOut), span == 2 ? 0.42 : 0.36,
                   reharmTechniqueName (ReharmTechnique::ColtraneChanges),
                   trf ("Comme dans Giant Steps : la tonalité tourne par tierces majeures ({0}, {1}, {2}), chaque nouvelle tonique amenée par sa "
                        "dominante.", flatName (T + 8), noteName (key, T + 4), noteName (key, T)));
        }
    }

    // -- Passing chords ------------------------------------------------------------------

    void addPassingChords (Builder& b)
    {
        const auto& ctx = b.ctx;
        const int s = ctx.s;
        const Key& key = ctx.key();
        const auto& cur = ctx.chord (s);
        const int beats = ctx.beatsOf (s);
        const int r = cur.root().value();

        if (s + 1 < ctx.size())
        {
            const int t = s + 1;
            const auto& target = ctx.chord (t);
            const int targetRoot = target.root().value();
            const int d = mod12 (targetRoot - r);
            const auto parts = split (beats, 2);

            if (! parts.empty() && canBeTarget (target))
            {
                if (d == 2)
                {
                    const Chord dim (PitchClass (r + 1), chords::diminished7);
                    b.add (ReharmTechnique::PassingDiminished, s, s, { keep (ctx, s, parts[0]), make (ctx, dim, parts[1], {}, Spell::sharps) },
                           0.72, reharmTechniqueName (ReharmTechnique::PassingDiminished),
                           trf ("{0} relie {1} à {2} par une basse chromatique ({3} – {4} – {5}) ; c'est aussi la sensible de {6} (vii°7), qui l'appelle.", dim.symbol (false), ctx.name (s), ctx.name (t), noteName (key, r), dim.root().name (false), noteName (key, targetRoot), ctx.name (t)));
                }
                else if (d == 10)
                {
                    const Chord dim (PitchClass (r - 1), chords::diminished7);
                    b.add (ReharmTechnique::PassingDiminished, s, s, { keep (ctx, s, parts[0]), make (ctx, dim, parts[1], {}, Spell::flats) },
                           0.55, tr ("Diminué de passage descendant"),
                           trf ("{0} remplit le ton entre {1} et {2} : la basse descend par demi-tons ({3} – {4} – {5}).", dim.symbol (true), ctx.name (s), ctx.name (t), noteName (key, r), dim.root().name (true), noteName (key, targetRoot)));
                }
                else if (d != 0)
                {
                    const Chord dim (PitchClass (targetRoot - 1), chords::diminished7);
                    b.add (ReharmTechnique::PassingDiminished, s, s, { keep (ctx, s, parts[0]), make (ctx, dim, parts[1], {}, Spell::sharps) },
                           0.5, tr ("Diminué de sensible (vii°7)"),
                           trf ("{0} est l'accord de septième diminuée sur la sensible de {1} : toutes ses notes tirent d'un demi-ton vers lui.", dim.symbol (false), ctx.name (t)));
                }
            }

            // Common-tone diminished before a major chord.
            const bool same = cur.root() == target.root();
            if (! parts.empty() && majorThird (target) && perfectFifth (target) && (same || isKeyTonic (key, target)))
            {
                const Chord ct (PitchClass (targetRoot), chords::diminished7);
                b.add (ReharmTechnique::CommonToneDiminished, s, s, { keep (ctx, s, parts[0]), make (ctx, ct, parts[1], {}, Spell::flats) },
                       same ? 0.6 : 0.38, reharmTechniqueName (ReharmTechnique::CommonToneDiminished),
                       trf ("{0} garde {1}, commune avec {2}, et ses autres notes glissent d'un demi-ton vers {3} et {4} : une broderie chromatique de "
                            "l'accord.", ct.symbol (true), noteName (key, targetRoot), ctx.name (t), noteName (key, targetRoot + 4), noteName (key, targetRoot + 7)));
            }
        }

        // Common-tone diminished inside a long major chord: I - ct°7 - I.
        if (majorThird (cur) && perfectFifth (cur) && beats >= 3)
        {
            const auto parts = split (beats, 3);
            const Chord ct (PitchClass (r), chords::diminished7);
            b.add (ReharmTechnique::CommonToneDiminished, s, s, { keep (ctx, s, parts[0]), make (ctx, ct, parts[1], {}, Spell::flats), keep (ctx, s, parts[2]) },
                   0.52, tr ("Broderie diminuée"),
                   trf ("{0} – {1} – {2} : {3} reste, les autres voix brodent d'un demi-ton et reviennent.", ctx.name (s), ct.symbol (true), ctx.name (s), noteName (key, r)));
        }

        // Line cliché over one long chord (or the same chord repeated).
        {
            int last = s;
            while (last + 1 < ctx.size() && last - s < 3 && ctx.chord (last + 1).root() == cur.root()
                   && minorThird (ctx.chord (last + 1)) == minorThird (cur))
                ++last;
            const int total = ctx.spanBeats (s, last);
            const int count = std::min (4, total);
            const bool minor = minorThird (cur) && perfectFifth (cur);
            const bool major = majorThird (cur) && perfectFifth (cur) && ! hasInterval (cur, 10);
            if (count >= 2 && (minor || major))
            {
                const auto parts = split (total, count);
                const auto build = [&] (std::array<const ChordQuality*, 4> qualities, std::array<int, 4> line, const char* label, double score)
                {
                    std::vector<ReharmChord> cs;
                    std::string notes;
                    for (int k = 0; k < count; ++k)
                    {
                        cs.push_back (make (ctx, Chord (cur.root(), *qualities[static_cast<std::size_t> (k)]), parts[static_cast<std::size_t> (k)], {}, Spell::flats));
                        notes += (k ? " – " : "") + noteName (key, r + line[static_cast<std::size_t> (k)]);
                    }
                    b.add (ReharmTechnique::LineCliche, s, last, std::move (cs), count >= 4 ? score : score - 0.15, label,
                           trf ("L'accord reste, une voix intérieure bouge par demi-tons ({0}) : un mouvement chromatique sous la mélodie.", notes));
                };
                if (minor)
                    build ({ &chords::minor, &chords::minorMajor7, &chords::minor7, &chords::minor6 }, { 0, 11, 10, 9 }, tr ("Line cliché"), 0.62);
                else
                {
                    build ({ &chords::major, &chords::augmented, &chords::major6, &chords::dominant7 }, { 7, 8, 9, 10 }, tr ("Line cliché (montant)"), 0.5);
                    build ({ &chords::major, &chords::major7, &chords::dominant7, &chords::major6 }, { 0, 11, 10, 9 }, tr ("Line cliché (descendant)"), 0.48);
                }
            }
        }

        // Pedals.
        const int tonic = key.tonic.value();
        const int dominant = mod12 (tonic + 7);
        if (s + 1 < ctx.size())
        {
            for (int last = s + 1; last <= std::min (ctx.size() - 1, s + 3); ++last)
            {
                for (const int pedal : { tonic, dominant })
                {
                    bool needsChange = false, holds = false;
                    for (int i = s; i <= last; ++i)
                    {
                        needsChange |= ctx.bassOf (i).value() != pedal;
                        holds |= ctx.chord (i).pitchClasses().contains (PitchClass (pedal));
                    }
                    const bool tonicPedal = pedal == tonic;
                    // A tonic pedal starts or ends on the tonic; a dominant pedal leads to it.
                    const bool fits = tonicPedal
                        ? (isKeyTonic (key, ctx.chord (s)) || isKeyTonic (key, ctx.chord (last)))
                        : (last + 1 < ctx.size() && isKeyTonic (key, ctx.chord (last + 1)));
                    if (! needsChange || ! holds || ! fits)
                        continue;
                    std::vector<ReharmChord> cs;
                    for (int i = s; i <= last; ++i)
                        cs.push_back (withBass (ctx, keep (ctx, i, ctx.beatsOf (i)), PitchClass (pedal)));
                    for (auto& c : cs)
                        c.keptFrom = -1; // the voicing changes
                    b.add (ReharmTechnique::Pedal, s, last, std::move (cs), (tonicPedal ? 0.5 : 0.48) + 0.02 * (last - s),
                           tonicPedal ? tr ("Pédale de tonique") : tr ("Pédale de dominante"),
                           trf ("La basse reste sur {0}{1} pendant que les accords changent au-dessus : la tension monte sans que l'harmonie s'éloigne.", noteName (key, pedal), tonicPedal ? tr (" (tonique)") : tr (" (dominante)")));
                }
            }
        }
        if (isKeyTonic (key, cur) && beats >= 2)
        {
            const Chord iv (PitchClass (tonic + 5), key.mode == Mode::Major ? chords::major : chords::minor);
            const auto parts = split (beats, beats >= 3 ? 3 : 2);
            std::vector<ReharmChord> cs { keep (ctx, s, parts[0]), withBass (ctx, make (ctx, iv, parts[1], {}, Spell::flats), cur.root()) };
            if (parts.size() == 3)
                cs.push_back (keep (ctx, s, parts[2]));
            b.add (ReharmTechnique::Pedal, s, s, std::move (cs), 0.5, tr ("Pédale de tonique (broderie)"),
                   trf ("{0} – {1}/{2} : la basse tient la tonique, les voix du dessus brodent vers la sous-dominante.", ctx.name (s), iv.symbol (ctx.flats()), noteName (key, tonic)));
        }
    }

    // -- Colours ---------------------------------------------------------------------------

    std::string addedNotes (const Key& key, const Chord& from, const Chord& to)
    {
        std::string s;
        const auto a = from.pitchClasses();
        for (const auto p : to.pitchClasses().toVector())
            if (! a.contains (p))
                s += (s.empty() ? "" : ", ") + PitchClass (p.value()).name (key.mode == Mode::Major || key.prefersFlats());
        return s;
    }

    int commonTones (const Chord& a, const Chord& b)
    {
        int n = 0;
        const auto bs = b.pitchClasses();
        for (const auto p : a.pitchClasses().toVector())
            n += bs.contains (p) ? 1 : 0;
        return n;
    }

    void addColours (Builder& b)
    {
        const auto& ctx = b.ctx;
        const int s = ctx.s;
        const Key& key = ctx.key();
        const auto& cur = ctx.chord (s);
        const int beats = ctx.beatsOf (s);
        const auto& reading = ctx.keys.chords[static_cast<std::size_t> (s)];
        const bool seventh = isSeventh (cur);
        const auto all = chordsInKey (key);
        const std::string from = ctx.name (s);

        if (reading && reading->origin == ChordOrigin::Diatonic && ! reading->targetDegree && reading->special == RomanChord::Special::None)
        {
            // Same function, another degree.
            for (const auto& c : all)
            {
                if (c.origin != ChordOrigin::Diatonic || c.inversion != 0 || c.degree == reading->degree || isSeventh (c.chord) != seventh)
                    continue;
                const bool sameFunction = c.function == reading->function || c.alternateFunction == reading->function
                                       || (reading->alternateFunction && c.function == *reading->alternateFunction);
                if (! sameFunction || commonTones (c.chord, cur) < 2)
                    continue;
                // V -> vii° only as a seventh (vii°7 / viiø7); iii as a dominant is weak.
                double score = 0.55;
                if (c.function == HarmonicFunction::Dominant && c.degree == 2)
                    score = 0.4;
                b.add (ReharmTechnique::DiatonicSubstitution, s, s, { make (ctx, c.chord, beats, c.numeral()) }, score,
                       reharmTechniqueName (ReharmTechnique::DiatonicSubstitution),
                       trf ("{0} ({1}) partage {2} notes avec {3} et joue la même fonction ({4}) : la couleur change, la phrase reste.", c.symbol(), c.numeral(), std::to_string (commonTones (c.chord, cur)), from, functionNameFr (reading->function)));
            }

            // Modal borrowing: the parallel key's chord on the same degree.
            const std::string parallelName = PitchClass (key.tonic).name (key.prefersFlats())
                                           + (key.mode == Mode::Major ? tr (" mineur") : tr (" majeur"));
            for (const auto& c : all)
            {
                if (c.origin != ChordOrigin::Borrowed || c.inversion != 0 || c.degree != reading->degree)
                    continue;
                if (isSeventh (c.chord) != seventh && ! (seventh && ! isSeventh (c.chord)))
                    continue;
                // The tonic itself only becomes the Picardy third at the very end.
                if (c.degree == 0 && key.mode == Mode::Major)
                    continue;
                if (c.degree == 0 && s + 1 < ctx.size())
                    continue;
                b.add (ReharmTechnique::ModalBorrowing, s, s, { make (ctx, c.chord, beats, c.numeral(), key.mode == Mode::Major ? Spell::flats : Spell::key) }, 0.52,
                       reharmTechniqueName (ReharmTechnique::ModalBorrowing),
                       trf ("{0} ({1}) vient de {2} : {3} à la place de {4}, une couleur {5}", c.chord.symbol (key.mode == Mode::Major || key.prefersFlats()), c.numeral(), parallelName, addedNotes (key, cur, c.chord), addedNotes (key, c.chord, cur), key.mode == Mode::Major ? tr ("plus sombre.") : tr ("plus claire.")));
            }
            // bVII instead of V (mixolydian).
            if (key.mode == Mode::Major && reading->degree == 4 && s + 1 < ctx.size() && isKeyTonic (key, ctx.chord (s + 1)))
            {
                const Chord bVII (PitchClass (key.tonic.value() + 10), chords::major);
                b.add (ReharmTechnique::ModalBorrowing, s, s, { make (ctx, bVII, beats, "bVII", Spell::flats) }, 0.45,
                       tr ("bVII (mixolydien)"),
                       trf ("{0} remplace la dominante : pas de sensible, {1} – {2} sonne rock ou modal (mixolydien).", bVII.symbol (true), bVII.symbol (true), ctx.name (s + 1)));
            }

            // Chromatic pre-dominants before a dominant.
            if (reading->function == HarmonicFunction::Subdominant && s + 1 < ctx.size())
            {
                const auto& next = ctx.chord (s + 1);
                const bool toDominant = next.root().value() == mod12 (key.tonic.value() + 7) && majorThird (next);
                if (toDominant)
                    for (const auto& c : all)
                    {
                        if (c.special == RomanChord::Special::None || c.special == RomanChord::Special::FrenchSixth)
                            continue;
                        const bool neapolitan = c.special == RomanChord::Special::Neapolitan;
                        ReharmChord rc { c.chord, c.bass(), beats, c.numeral(), c.symbol(), -1 };
                        b.add (ReharmTechnique::ChromaticPredominant, s, s, { rc }, neapolitan ? 0.5 : 0.46,
                               neapolitan ? tr ("Sixte napolitaine") : (c.special == RomanChord::Special::GermanSixth ? tr ("Sixte allemande") : tr ("Sixte italienne")),
                               neapolitan
                                   ? trf ("{0} (N6) : le 2e degré abaissé, en premier renversement ; sa basse {1} monte vers la dominante et {2} descend vers la "
                                          "sensible.", c.symbol(), c.bass().name (true), noteName (key, key.tonic.value() + 1))
                                   : trf ("{0} ({1}) : {2} descend et {3} monte vers les deux {4} de la dominante (sixte augmentée).", c.symbol(), c.numeral(), c.bass().name (true), noteName (key, key.tonic.value() + 6), noteName (key, key.tonic.value() + 7)));
                    }
            }
        }

        // Chromatic mediants (major or minor chords, one common tone).
        if ((majorThird (cur) || minorThird (cur)) && perfectFifth (cur))
        {
            const int r = cur.root().value();
            for (const int step : { 4, -4, 3, -3 })
            {
                const Chord m (PitchClass (r + step), cur.quality());
                const bool flatSide = step == 3 || step == -4;
                const Chord triadCur (cur.root(), majorThird (cur) ? chords::major : chords::minor);
                const Chord triadM (m.root(), majorThird (cur) ? chords::major : chords::minor);
                if (commonTones (triadCur, triadM) != 1)
                    continue;
                // A mediant that is diatonic is a plain substitution: covered above.
                if (const auto inKey = spellInKey (key, m); inKey && inKey->origin == ChordOrigin::Diatonic)
                    continue;
                std::string common;
                for (const auto p : triadCur.pitchClasses().toVector())
                    if (triadM.pitchClasses().contains (p))
                        common = noteName (key, p.value());
                const std::string where = trf ("une tierce {0}{1}", std::abs (step) == 4 ? tr ("majeure") : tr ("mineure"), step > 0 ? tr (" au-dessus") : tr (" en dessous"));
                b.add (ReharmTechnique::ChromaticMediant, s, s, { make (ctx, m, beats, {}, flatSide ? Spell::flats : Spell::key) }, std::abs (step) == 4 ? 0.36 : 0.33,
                       reharmTechniqueName (ReharmTechnique::ChromaticMediant),
                       trf ("{0}, {1} : une seule note commune ({2}), les autres voix glissent par demi-tons ; un changement de couleur saisissant "
                            "(musique de film).", m.symbol (flatSide || ctx.flats()), where, common));
            }
        }
    }

    // -- Ranking --------------------------------------------------------------------------

    double spanFit (const Context& ctx, int first, const std::vector<ReharmChord>& cs)
    {
        FitSum sum;
        double start = ctx.starts[static_cast<std::size_t> (first)];
        for (const auto& c : cs)
        {
            accumulateFit (sum, c.chord, ctx.melody, start, c.beats, ctx.divisions);
            start += c.beats;
        }
        return sum.value();
    }

    double originalFit (const Context& ctx, int first, int last)
    {
        FitSum sum;
        for (int i = first; i <= last; ++i)
            accumulateFit (sum, ctx.chord (i), ctx.melody, ctx.starts[static_cast<std::size_t> (i)], ctx.beatsOf (i), ctx.divisions);
        return sum.value();
    }
} // namespace

double melodyFit (const Chord& chord, const std::vector<MelodyNote>& melody, double start, double beats, int divisions)
{
    FitSum sum;
    accumulateFit (sum, to12 (chord), melody, start, beats, divisions);
    return sum.value();
}

ReharmResult suggestReharmonizations (const ReharmRequest& request)
{
    ReharmResult result;
    result.localKey = request.home;
    const int count = static_cast<int> (request.chords.size());
    if (count == 0 || request.selected < 0 || request.selected >= count)
        return result;

    Context ctx;
    ctx.divisions = request.divisions;
    ctx.melody = request.melody;
    ctx.s = request.selected;
    double start = 0.0;
    for (int i = 0; i < count; ++i)
    {
        const auto idx = static_cast<std::size_t> (i);
        ctx.chords.push_back (to12 (request.chords[idx]));
        ctx.inversions.push_back (idx < request.inversions.size() ? request.inversions[idx] : 0);
        ctx.beats.push_back (std::max (1, idx < request.beats.size() ? request.beats[idx] : 4));
        ctx.starts.push_back (start);
        start += ctx.beats.back();
        ctx.sevenths |= isSeventh (ctx.chords.back());
    }
    ctx.keys = analyseKeys (ctx.chords, request.home);
    ctx.keyOf.assign (static_cast<std::size_t> (count), request.home);
    for (const auto& region : ctx.keys.regions)
        for (int i = region.first; i <= region.last && i < count; ++i)
            ctx.keyOf[static_cast<std::size_t> (i)] = region.key;

    result.localKey = ctx.key();
    result.current = ctx.keys.chords[static_cast<std::size_t> (ctx.s)];

    Builder b { ctx, {} };
    addDominantSubstitutes (b);
    addPreparations (b);
    addPassingChords (b);
    addColours (b);

    // Melody: drop what clashes more than the original, rank the rest with it.
    std::vector<ReharmProposal> kept;
    for (auto& p : b.out)
    {
        p.originalFit = originalFit (ctx, p.first, p.last);
        p.melodyFit = spanFit (ctx, p.first, p.chords);
        if (p.melodyFit >= 0.0 && p.originalFit >= 0.0)
        {
            const double delta = p.melodyFit - p.originalFit;
            if (delta < -0.12 && p.melodyFit < 0.75)
                continue;
            p.score += 0.5 * std::clamp (delta, -0.3, 0.3);
            if (p.melodyFit >= 0.9)
                p.score += 0.05;
            // Chromatic mediants depend on the melody: one that holds it well is a real option.
            if (p.technique == ReharmTechnique::ChromaticMediant && p.melodyFit >= 0.85)
                p.score += 0.15;
        }
        // Proposals that keep the harmonic rhythm of a jazz progression (sevenths) or of a triadic one.
        int sevenths = 0;
        for (const auto& c : p.chords)
            sevenths += isSeventh (c.chord) ? 1 : 0;
        const double share = static_cast<double> (sevenths) / static_cast<double> (p.chords.size());
        p.score += ctx.sevenths ? 0.04 * share : -0.04 * share;
        p.score = std::clamp (p.score, 0.0, 1.0);
        kept.push_back (std::move (p));
    }

    std::stable_sort (kept.begin(), kept.end(), [] (const auto& a, const auto& b) { return a.score > b.score; });

    std::map<ReharmTechnique, int> perTechnique;
    std::vector<std::string> seen;
    for (auto& p : kept)
    {
        const std::string id = std::to_string (p.first) + ":" + std::to_string (p.last) + ":" + p.symbols()
                             + ":" + [&p] { std::string beats; for (const auto& c : p.chords) beats += std::to_string (c.beats) + ","; return beats; }();
        if (std::find (seen.begin(), seen.end(), id) != seen.end())
            continue;
        if (perTechnique[p.technique] >= 2)
            continue;
        seen.push_back (id);
        ++perTechnique[p.technique];
        result.proposals.push_back (std::move (p));
        if (static_cast<int> (result.proposals.size()) >= request.maxProposals)
            break;
    }
    return result;
}

} // namespace mbox::theory
