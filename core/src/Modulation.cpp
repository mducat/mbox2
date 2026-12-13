#include "mbox/theory/Modulation.h"
#include "mbox/theory/Progressions.h"
#include "mbox/theory/Voicing.h"

#include <algorithm>
#include <array>
#include <limits>

namespace mbox::theory
{

namespace
{
    Key keyOn (const Key& from, int degree, Mode mode)
    {
        return { from.degree (degree), mode };
    }

    std::vector<RomanChord> diatonicTriads (const Key& key)
    {
        HarmonyOptions o;
        o.sevenths = false;
        o.secondaryDominants = false;
        o.borrowedChords = false;
        o.chromaticChords = false;
        o.cadentialSixFour = false;
        return chordsInKey (key, o);
    }

    bool isTonic (const RomanChord& c) { return c.degree == 0 && c.alteration == 0; }

    int functionRank (const RomanChord& inTarget)
    {
        // Best pivots prepare the new dominant: subdominant first, then tonic-function chords.
        switch (inTarget.function)
        {
            case HarmonicFunction::Subdominant: return 0;
            case HarmonicFunction::Tonic:       return 1;
            case HarmonicFunction::Dominant:    return 2;
        }
        return 3;
    }
} // namespace

std::vector<RelatedKey> relatedKeys (const Key& key)
{
    using M = Mode;
    if (key.mode == M::Major)
        return {
            { keyOn (key, 5, M::Minor), "vi",  "relatif mineur" },
            { keyOn (key, 2, M::Minor), "iii", "médiante" },
            { keyOn (key, 4, M::Major), "V",   "dominante" },
            { keyOn (key, 3, M::Major), "IV",  "sous-dominante" },
            { keyOn (key, 1, M::Minor), "ii",  "sus-tonique" },
            { key.parallel(),           "i",   "homonyme mineur", true },
        };

    return {
        { keyOn (key, 5, M::Major), "VI",  "sus-dominante" },
        { keyOn (key, 2, M::Major), "III", "relatif majeur" },
        { keyOn (key, 4, M::Minor), "v",   "dominante" },
        { keyOn (key, 3, M::Minor), "iv",  "sous-dominante" },
        { keyOn (key, 6, M::Major), "VII", "sous-tonique" },
        { key.parallel(),           "I",   "homonyme majeur", true },
    };
}

std::vector<PivotChord> pivotChords (const Key& from, const Key& to)
{
    std::vector<PivotChord> out;
    if (from == to)
        return out;

    const auto target = diatonicTriads (to);
    for (const auto& s : diatonicTriads (from))
    {
        const auto it = std::find_if (target.begin(), target.end(), [&] (const RomanChord& t) { return t.chord == s.chord; });
        if (it != target.end())
            out.push_back ({ s, *it });
    }
    return out;
}

std::optional<RomanChord> spellInKey (const Key& key, const Chord& chord)
{
    const auto all = chordsInKey (key);
    for (const auto origin : { ChordOrigin::Diatonic, ChordOrigin::Secondary, ChordOrigin::Borrowed, ChordOrigin::Chromatic })
        for (const auto& c : all)
            if (c.origin == origin && c.inversion == 0 && c.chord == chord)
                return c;
    return std::nullopt;
}

Modulation planModulation (const Key& from, const Key& to)
{
    Modulation m { from, to, pivotChords (from, to), std::nullopt, {}, {} };
    if (from == to)
        return m;

    // The pivot: neither tonic, best function in the new key, then in the source key.
    for (const auto& p : m.pivots)
    {
        if (isTonic (p.inSource) || isTonic (p.inTarget) || functionRank (p.inTarget) > 1)
            continue;
        // Ties: a chord that is already a pre-dominant in the source key flows best (ii of C = vi of F).
        const auto rank = [] (const PivotChord& x) { return functionRank (x.inTarget) * 4 + functionRank (x.inSource); };
        if (! m.pivot || rank (p) < rank (*m.pivot))
            m.pivot = p;
    }

    const auto tonicName = [] (const Key& k) { return k.mode == Mode::Major ? "I" : "i"; };
    const auto sourceTonic = findChord (from, tonicName (from));
    const auto dominant    = findChord (to, "V7");
    const auto targetTonic = findChord (to, tonicName (to));

    if (sourceTonic)
        m.path.push_back (*sourceTonic);

    if (m.pivot)
    {
        m.path.push_back (m.pivot->inTarget);
    }
    else if (const auto sd = findChord (to, to.mode == Mode::Major ? "IV" : "iv"))
    {
        m.path.push_back (*sd); // no common pre-dominant: the new subdominant, reached directly
    }

    if (dominant)
        m.path.push_back (*dominant);
    if (targetTonic)
        m.path.push_back (*targetTonic);

    for (std::size_t i = 0; i < m.path.size(); ++i)
    {
        if (i == 0)
            m.pathInSource.push_back (m.path[0]);
        else if (m.pivot && i == 1)
            m.pathInSource.push_back (m.pivot->inSource);
        else
            m.pathInSource.push_back (spellInKey (from, m.path[i].chord));
    }
    return m;
}

namespace
{
    struct KeyChords
    {
        Key key;
        std::vector<RomanChord> chords;

        std::optional<RomanChord> read (const Chord& c) const
        {
            for (const auto origin : { ChordOrigin::Diatonic, ChordOrigin::Secondary, ChordOrigin::Borrowed, ChordOrigin::Chromatic })
                for (const auto& rc : chords)
                    if (rc.origin == origin && rc.inversion == 0 && rc.chord == c)
                        return rc;
            return std::nullopt;
        }
    };

    float fitCost (const std::optional<RomanChord>& rc)
    {
        if (! rc)
            return 4.0f;
        switch (rc->origin)
        {
            case ChordOrigin::Diatonic:  return 0.0f;
            case ChordOrigin::Secondary: return 0.8f;
            default:                     return 1.0f;
        }
    }

    bool isDominantOfKey (const RomanChord& rc)
    {
        const auto& iv = rc.chord.quality().intervals;
        const bool majorThird = std::find (iv.begin(), iv.end(), 4) != iv.end();
        return rc.origin == ChordOrigin::Diatonic && rc.degree == 4 && rc.alteration == 0 && majorThird;
    }

    bool isTonicTriad (const RomanChord& rc)
    {
        return rc.origin == ChordOrigin::Diatonic && rc.degree == 0 && rc.alteration == 0;
    }
} // namespace

KeyAnalysis analyseKeys (const std::vector<Chord>& input, const Key& home)
{
    KeyAnalysis out;
    if (input.empty())
        return out;

    std::vector<Chord> chords;
    for (const auto& c : input)
        chords.emplace_back (c.root().convertedTo (kDefaultDivisions), c.quality());

    // The 24 keys, the home key first.
    const Key home12 { home.tonic.convertedTo (kDefaultDivisions), home.mode };
    std::vector<KeyChords> keys { { home12, chordsInKey (home12) } };
    for (int t = 0; t < 12; ++t)
        for (const auto mode : { Mode::Major, Mode::Minor })
            if (const Key k { PitchClass (t), mode }; k != home12)
                keys.push_back ({ k, chordsInKey (k) });

    constexpr float kSwitch = 2.5f, kCadence = 1.0f, kForeignStart = 3.0f;
    const std::size_t n = chords.size(), nk = keys.size();

    std::vector<std::vector<std::optional<RomanChord>>> reading (n, std::vector<std::optional<RomanChord>> (nk));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t k = 0; k < nk; ++k)
            reading[i][k] = keys[k].read (chords[i]);

    std::vector<std::vector<float>> cost (n, std::vector<float> (nk));
    std::vector<std::vector<std::size_t>> from (n, std::vector<std::size_t> (nk, 0));

    for (std::size_t k = 0; k < nk; ++k)
        cost[0][k] = fitCost (reading[0][k]) + (k == 0 ? 0.0f : kForeignStart);

    for (std::size_t i = 1; i < n; ++i)
    {
        // Best previous key, for a change of key.
        std::size_t best = 0;
        for (std::size_t k = 1; k < nk; ++k)
            if (cost[i - 1][k] < cost[i - 1][best])
                best = k;

        for (std::size_t k = 0; k < nk; ++k)
        {
            float stay = cost[i - 1][k];
            if (reading[i - 1][k] && reading[i][k] && isDominantOfKey (*reading[i - 1][k]) && isTonicTriad (*reading[i][k]))
                stay -= 2.0f * kCadence;

            const float change = cost[i - 1][best] + kSwitch;
            const bool changes = change <= stay && best != k; // ties: change as late as possible
            cost[i][k] = fitCost (reading[i][k]) + (changes ? change : stay);
            from[i][k] = changes ? best : k;
        }
    }

    // Back-track the cheapest path.
    std::vector<std::size_t> path (n);
    path[n - 1] = 0;
    for (std::size_t k = 1; k < nk; ++k)
        if (cost[n - 1][k] < cost[n - 1][path[n - 1]])
            path[n - 1] = k;
    for (std::size_t i = n - 1; i > 0; --i)
        path[i - 1] = from[i][path[i]];

    for (std::size_t i = 0; i < n; ++i)
    {
        const auto k = path[i];
        out.chords.push_back (reading[i][k]);
        if (out.regions.empty() || out.regions.back().key != keys[k].key)
            out.regions.push_back ({ keys[k].key, static_cast<int> (i), static_cast<int> (i), std::nullopt });
        else
            out.regions.back().last = static_cast<int> (i);
    }

    // Pivots: the last chord before the change, else the first after it, when diatonic in both keys.
    for (std::size_t r = 1; r < out.regions.size(); ++r)
    {
        auto& region = out.regions[r];
        const auto& previous = out.regions[r - 1];
        const auto diatonicIn = [&] (const Key& key, int index)
        {
            const auto rc = spellInKey (key, chords[(std::size_t) index]);
            return rc && rc->origin == ChordOrigin::Diatonic;
        };
        for (const int candidate : { region.first - 1, region.first })
            if (diatonicIn (previous.key, candidate) && diatonicIn (region.key, candidate))
            {
                region.pivot = candidate;
                break;
            }
    }
    return out;
}

// ===========================================================================
// Modulation plans
// ===========================================================================

const char* techniqueName (ModulationTechnique t) noexcept
{
    switch (t)
    {
        case ModulationTechnique::DiatonicPivot:  return "Accord pivot";
        case ModulationTechnique::ChromaticPivot: return "Pivot chromatique";
        case ModulationTechnique::Enharmonic:     return "Enharmonie";
        case ModulationTechnique::ChromaticShift: return "Glissement chromatique";
        case ModulationTechnique::CommonTone:     return "Médiante chromatique";
        case ModulationTechnique::DominantChain:  return "Chaîne de dominantes";
        case ModulationTechnique::ViaKey:         return "Par une tonalité voisine";
        case ModulationTechnique::Direct:         return "Modulation directe";
    }
    return "";
}

std::vector<RomanChord> ModulationPlan::chords() const
{
    std::vector<RomanChord> out;
    for (const auto& s : steps)
        out.push_back (s.roman);
    return out;
}

namespace
{
    std::string keyName (const Key& k)
    {
        return k.tonic.convertedTo (kDefaultDivisions).name (k.prefersFlats()) + (k.mode == Mode::Major ? " majeur" : " mineur");
    }

    /** "en C majeur" / "en A mineur". */
    std::string inKey (const Key& k) { return "en " + keyName (k); }

    SpelledPitchClass spelledTonic (const Key& k)
    {
        const auto name = k.tonic.convertedTo (kDefaultDivisions).name (k.prefersFlats());
        const char c = name.empty() ? 'C' : name[0];
        const int letter = c == 'C' ? 0 : c == 'D' ? 1 : c == 'E' ? 2 : c == 'F' ? 3 : c == 'G' ? 4 : c == 'A' ? 5 : 6;
        return SpelledPitchClass::withLetter (static_cast<Letter> (letter), k.tonic.convertedTo (kDefaultDivisions));
    }

    /** Chord tones spelled from the chord's place in its key, in quality order (root first). */
    std::vector<SpelledPitchClass> spelledTones (const RomanChord& rc)
    {
        const auto tonic = spelledTonic (rc.key);
        const auto root = SpelledPitchClass::withLetter (letterAt (static_cast<int> (tonic.letter) + rc.degree), rc.chord.root());
        return spellChord (rc.chord, root);
    }

    std::string noteName (const SpelledPitchClass& p)
    {
        return p.name();
    }

    // -- chords of a key ----------------------------------------------------

    bool isTonicOf (const RomanChord& rc) { return rc.degree == 0 && rc.alteration == 0 && rc.origin != ChordOrigin::Secondary; }
    bool isSeventh (const RomanChord& rc) { return rc.size() >= 4; }

    std::vector<RomanChord> readings (const Key& key)
    {
        auto all = chordsInKey (key);
        std::erase_if (all, [] (const RomanChord& rc) { return rc.origin == ChordOrigin::Cadential; });
        return all;
    }

    RomanChord tonicOf (const Key& k)
    {
        return *findChord (k, k.mode == Mode::Major ? "I" : "i");
    }

    RomanChord dominantOf (const Key& k)
    {
        return *findChord (k, "V7");
    }

    std::optional<RomanChord> cadentialOf (const Key& k)
    {
        for (const auto& rc : chordsInKey (k))
            if (rc.origin == ChordOrigin::Cadential)
                return rc;
        return std::nullopt;
    }

    /** A pre-dominant of the key that is not `avoid`: ii then IV (major), iv then iiø (minor). */
    RomanChord predominantOf (const Key& k, const std::optional<Chord>& avoid = std::nullopt)
    {
        const std::array<const char*, 2> names = k.mode == Mode::Major ? std::array<const char*, 2> { "ii", "IV" }
                                                                        : std::array<const char*, 2> { "iv", "ii\xc3\xb8" "7" };
        for (const auto* n : names)
            if (const auto rc = findChord (k, n); rc && (! avoid || rc->chord.pitchClasses() != avoid->pitchClasses()))
                return *rc;
        return *findChord (k, names[1]);
    }

    std::optional<RomanChord> diatonicOn (const Key& k, int degree)
    {
        for (const auto& rc : diatonicTriads (k))
            if (rc.degree == degree)
                return rc;
        return std::nullopt;
    }

    bool isPlainDominant (const RomanChord& rc)
    {
        return rc.origin == ChordOrigin::Diatonic && rc.degree == 4 && rc.alteration == 0 && rc.function == HarmonicFunction::Dominant
            && rc.chord.pitchClasses().contains (rc.key.tonic.transposed (11));
    }

    /** What follows a chord heard in the new key, down to its tonic: always ends ... V7 - I. */
    std::vector<ModulationStep> cadenceAfter (const Key& to, const RomanChord& pivot)
    {
        std::vector<ModulationStep> out;
        const auto add = [&] (const RomanChord& rc, const char* role) { out.push_back ({ rc, std::nullopt, std::nullopt, role }); };
        const auto tonic = tonicOf (to);
        const auto v7 = dominantOf (to);

        if (isPlainDominant (pivot))
        {
            if (! isSeventh (pivot))
                add (v7, "dominante");
            add (tonic, "arrivée");
            return out;
        }

        const bool augmentedSixth = pivot.special == RomanChord::Special::GermanSixth || pivot.special == RomanChord::Special::FrenchSixth
                                 || pivot.special == RomanChord::Special::ItalianSixth;
        const bool leadingToneChord = pivot.origin != ChordOrigin::Secondary && pivot.function == HarmonicFunction::Dominant
                                   && pivot.degree == 6 && pivot.alteration >= 0;
        if (augmentedSixth || leadingToneChord)
        {
            if (const auto c64 = cadentialOf (to))
                add (*c64, "cadence");
            add (v7, "dominante");
            add (tonic, "arrivée");
            return out;
        }

        if (pivot.origin == ChordOrigin::Secondary && pivot.targetDegree && *pivot.targetDegree != 4)
            if (const auto goal = diatonicOn (to, *pivot.targetDegree))
                add (*goal, "résolution");

        if (pivot.function == HarmonicFunction::Tonic && pivot.origin != ChordOrigin::Secondary)
            add (predominantOf (to, pivot.chord), "pré-dominante");

        add (v7, "dominante");
        add (tonic, "arrivée");
        return out;
    }

    float originCost (const RomanChord& rc)
    {
        switch (rc.origin)
        {
            case ChordOrigin::Diatonic:  return 0.0f;
            case ChordOrigin::Secondary: return 0.3f;
            case ChordOrigin::Borrowed:  return 0.3f;
            default:                     return 0.5f;
        }
    }

    const char* originText (const RomanChord& rc)
    {
        if (rc.special == RomanChord::Special::Neapolitan)   return "l'accord napolitain";
        if (rc.special == RomanChord::Special::GermanSixth)  return "la sixte allemande";
        if (rc.special == RomanChord::Special::FrenchSixth)  return "la sixte française";
        if (rc.special == RomanChord::Special::ItalianSixth) return "la sixte italienne";
        switch (rc.origin)
        {
            case ChordOrigin::Diatonic:  return "diatonique";
            case ChordOrigin::Secondary: return "dominante secondaire";
            case ChordOrigin::Borrowed:  return rc.key.mode == Mode::Major ? "emprunt au mineur" : "emprunt au majeur";
            default:                     return "chromatique";
        }
    }

    std::string numeralsOf (const std::vector<ModulationStep>& steps, std::size_t first)
    {
        std::string text;
        for (std::size_t i = first; i < steps.size(); ++i)
            text += (text.empty() ? "" : " \xe2\x80\x93 ") + steps[i].roman.numeral();
        return text;
    }

    std::string symbolsOf (const std::vector<ModulationStep>& steps)
    {
        std::string text;
        for (const auto& s : steps)
            text += (text.empty() ? "" : " ") + s.roman.symbol();
        return text;
    }

    // -- pivots (common or enharmonic chords) --------------------------------

    std::optional<ModulationPlan> pivotPlan (const Key& from, const Key& to, const RomanChord& src, const RomanChord& tgt)
    {
        const bool enharmonic = ! (src.chord == tgt.chord);
        const bool diatonic = ! enharmonic && src.origin == ChordOrigin::Diatonic && tgt.origin == ChordOrigin::Diatonic;

        ModulationPlan p;
        p.from = from;
        p.to = to;
        p.technique = enharmonic ? ModulationTechnique::Enharmonic
                                 : (diatonic ? ModulationTechnique::DiatonicPivot : ModulationTechnique::ChromaticPivot);

        const bool startsOnPivot = isTonicOf (src) && ! isSeventh (src) && src.origin == ChordOrigin::Diatonic;
        if (! startsOnPivot)
            p.steps.push_back ({ tonicOf (from), std::nullopt, std::nullopt, "départ" });
        p.pivotIndex = static_cast<int> (p.steps.size());
        p.steps.push_back ({ tgt, src, enharmonic ? std::optional (src) : std::nullopt, enharmonic ? "enharmonie" : "pivot" });
        for (auto& s : cadenceAfter (to, tgt))
            p.steps.push_back (std::move (s));

        // Cost: simple common chords first, then borrowed / applied, then respellings.
        float c = enharmonic ? 1.8f : (diatonic ? 0.0f : 1.2f);
        c += originCost (src) + originCost (tgt) * (tgt.origin == ChordOrigin::Secondary ? 2.5f : 1.0f);
        switch (tgt.function)
        {
            case HarmonicFunction::Subdominant: break;
            case HarmonicFunction::Dominant:    c += isPlainDominant (tgt) ? 0.25f : 0.5f; break;
            case HarmonicFunction::Tonic:       c += 0.7f; break;
        }
        if (isTonicOf (src))
            c += 0.45f;
        else if (src.function == HarmonicFunction::Dominant && ! enharmonic)
            c += 0.3f;
        if (! enharmonic && isSeventh (src))
            c += 0.2f;
        c += 0.1f * static_cast<float> (p.steps.size());
        p.cost = c;

        const auto srcText = src.numeral() + " " + inKey (from);
        const auto tgtText = tgt.numeral() + " " + inKey (to);
        if (! enharmonic)
        {
            p.summary = src.symbol() + " : " + srcText + " = " + tgtText;
            if (diatonic)
                p.explanation = "L'accord de " + src.symbol() + " appartient aux deux tonalit\xc3\xa9s : " + srcText + ", " + tgtText
                              + ". On l'entend d'abord dans l'ancienne tonalit\xc3\xa9, puis la suite (" + numeralsOf (p.steps, (std::size_t) p.pivotIndex + 1)
                              + ") le r\xc3\xa9interpr\xc3\xa8te dans la nouvelle. C'est la modulation la plus douce.";
            else
                p.explanation = "L'accord de " + src.symbol() + " est " + originText (src) + " " + inKey (from) + " (" + src.numeral() + ") et "
                              + originText (tgt) + " " + inKey (to) + " (" + tgt.numeral() + "). Le chromatisme qu'il apporte annonce la nouvelle tonalit\xc3\xa9, "
                              + "que la suite (" + numeralsOf (p.steps, (std::size_t) p.pivotIndex + 1) + ") confirme.";
        }
        else
        {
            p.summary = src.symbol() == tgt.symbol() ? src.symbol() + " : " + srcText + " = " + tgtText
                                                     : src.symbol() + " (" + srcText + ") = " + tgt.symbol() + " (" + tgtText + ")";

            // Which notes change name.
            const auto a = spelledTones (src), b = spelledTones (tgt);
            std::vector<std::string> renamed;
            for (const auto& x : a)
                for (const auto& y : b)
                    if (x.pitchClass() == y.pitchClass() && ! (x == y))
                        renamed.push_back (noteName (x) + " = " + noteName (y));
            std::string names;
            for (const auto& r : renamed)
                names += (names.empty() ? "" : ", ") + r;

            const bool dim7 = &src.chord.quality() == &chords::diminished7;
            const bool aug6 = tgt.special == RomanChord::Special::GermanSixth || src.special == RomanChord::Special::GermanSixth;
            if (dim7)
                p.explanation = "La septi\xc3\xa8me diminu\xc3\xa9" "e " + src.symbol() + " (" + srcText + ") est sym\xc3\xa9trique : ses quatre notes, r\xc3\xa9\xc3\xa9" "crites "
                              + tgt.symbol() + (names.empty() ? "" : " (" + names + ")") + ", forment " + tgtText
                              + ". Elle se r\xc3\xa9sout alors dans la nouvelle tonalit\xc3\xa9 (" + numeralsOf (p.steps, (std::size_t) p.pivotIndex + 1) + ").";
            else if (aug6)
                p.explanation = src.symbol() + " est " + srcText + (src.special == RomanChord::Special::GermanSixth ? " (sixte allemande)" : "")
                              + " ; r\xc3\xa9\xc3\xa9" "crit" + (names.empty() ? "" : " (" + names + ")") + ", c'est " + tgtText
                              + (tgt.special == RomanChord::Special::GermanSixth ? " (sixte allemande)" : "")
                              + " : la septi\xc3\xa8me de dominante et la sixte allemande ont les m\xc3\xaa" "mes notes en 12-TET. "
                              + "L'accord part alors dans la direction de la nouvelle lecture (" + numeralsOf (p.steps, (std::size_t) p.pivotIndex + 1)
                              + "), effet de surprise garanti.";
            else
                p.explanation = src.symbol() + " (" + srcText + ") et " + tgt.symbol() + " (" + tgtText + ") ont les m\xc3\xaa" "mes notes"
                              + (names.empty() ? "" : " (" + names + ")") + " : on r\xc3\xa9\xc3\xa9" "crit l'accord et il se r\xc3\xa9sout dans la nouvelle tonalit\xc3\xa9 ("
                              + numeralsOf (p.steps, (std::size_t) p.pivotIndex + 1) + ").";
        }
        return p;
    }

    std::vector<ModulationPlan> pivotPlans (const Key& from, const Key& to, bool diatonicOnly)
    {
        std::vector<ModulationPlan> out;
        const auto source = diatonicOnly ? diatonicTriads (from) : readings (from);
        const auto target = diatonicOnly ? diatonicTriads (to) : readings (to);
        for (const auto& s : source)
            for (const auto& t : target)
            {
                if (isTonicOf (t) || s.chord.pitchClasses() != t.chord.pitchClasses())
                    continue;
                // A respelling must lead somewhere in the new key: its own vii°7, V7 or augmented sixth, not an applied chord.
                if (! (s.chord == t.chord) && t.origin == ChordOrigin::Secondary)
                    continue;
                // Enharmonic pairs only between true respellings (not the same chord read twice).
                if (! (s.chord == t.chord) && s.chord.root() == t.chord.root() && &s.chord.quality() != &chords::dominant7
                    && &t.chord.quality() != &chords::dominant7)
                    continue;
                if (const auto p = pivotPlan (from, to, s, t))
                    out.push_back (*p);
            }
        return out;
    }

    // -- chromatic voice leading ------------------------------------------------

    int circular (int a, int b) { const int d = mod12 (b - a); return std::min (d, 12 - d); }

    std::optional<ModulationPlan> chromaticShiftPlan (const Key& from, const Key& to)
    {
        const auto start = tonicOf (from);
        const auto startPcs = start.chord.pitchClasses().toVector();
        const auto sourceScale = from.scale();
        const auto sourceDiatonic = readings (from);

        std::optional<ModulationPlan> best;
        for (const auto& t : readings (to))
        {
            if (isTonicOf (t) || t.origin == ChordOrigin::Secondary || t.special != RomanChord::Special::None)
                continue;
            if (t.function == HarmonicFunction::Tonic)
                continue;
            if (std::any_of (sourceDiatonic.begin(), sourceDiatonic.end(), [&] (const RomanChord& s)
                             { return s.origin == ChordOrigin::Diatonic && s.chord.pitchClasses() == t.chord.pitchClasses(); }))
                continue; // a common chord: that's a pivot

            const auto pcs = t.chord.pitchClasses().toVector();
            int total = 0;
            bool ok = true;
            std::vector<std::pair<PitchClass, PitchClass>> moves;
            for (const auto& x : pcs)
            {
                int d = 12;
                PitchClass nearest = x;
                for (const auto& s : startPcs)
                    if (circular (s.value(), x.value()) < d)
                    {
                        d = circular (s.value(), x.value());
                        nearest = s;
                    }
                if (d > 2) { ok = false; break; }
                total += d;
                if (d == 1 && ! sourceScale.contains (x))
                    moves.emplace_back (nearest, x);
            }
            for (const auto& s : startPcs)
            {
                int d = 12;
                for (const auto& x : pcs)
                    d = std::min (d, circular (s.value(), x.value()));
                ok = ok && d <= 2;
            }
            if (! ok || moves.empty())
                continue;

            ModulationPlan p;
            p.technique = ModulationTechnique::ChromaticShift;
            p.from = from;
            p.to = to;
            p.steps.push_back ({ start, std::nullopt, std::nullopt, "départ" });
            p.pivotIndex = 1;
            p.steps.push_back ({ t, std::nullopt, std::nullopt, "glissement" });
            for (auto& s : cadenceAfter (to, t))
                p.steps.push_back (std::move (s));
            p.cost = 2.0f + 0.3f * static_cast<float> (total) + 0.1f * static_cast<float> (p.steps.size())
                   + (isSeventh (t) ? 0.1f : 0.0f) + originCost (t);

            // Names of the moving notes, spelled in their chords.
            const auto startNames = spelledTones (start);
            const auto targetNames = spelledTones (t);
            const auto spelled = [] (const std::vector<SpelledPitchClass>& names, PitchClass pc)
            {
                for (const auto& n : names)
                    if (n.pitchClass() == pc)
                        return n.name();
                return pc.name();
            };
            std::string motion;
            for (const auto& [a, b] : moves)
                motion += (motion.empty() ? "" : ", ") + spelled (startNames, a) + " \xe2\x86\x92 " + spelled (targetNames, b);

            p.summary = start.symbol() + " \xe2\x86\x92 " + t.symbol() + " (" + motion + ")";
            p.explanation = "Pas d'accord commun : depuis " + start.symbol() + ", " + motion + " (demi-ton chromatique)"
                          + (total > static_cast<int> (moves.size()) ? ", les autres voix bougent d'un pas au plus" : "")
                          + ", et l'on obtient " + t.symbol() + ", " + t.numeral() + " " + inKey (to)
                          + ". La note alt\xc3\xa9r\xc3\xa9" "e fait basculer l'oreille vers la nouvelle tonalit\xc3\xa9, que la cadence ("
                          + numeralsOf (p.steps, 2) + ") confirme.";
            if (! best || p.cost < best->cost)
                best = p;
        }
        return best;
    }

    std::optional<ModulationPlan> commonTonePlan (const Key& from, const Key& to)
    {
        const int interval = mod12 (to.tonic.convertedTo (kDefaultDivisions).value() - from.tonic.convertedTo (kDefaultDivisions).value());
        if (interval != 3 && interval != 4 && interval != 8 && interval != 9)
            return std::nullopt;

        const auto a = tonicOf (from), b = tonicOf (to);
        const auto pa = a.chord.pitchClasses().toVector();
        std::vector<PitchClass> common;
        for (const auto& x : pa)
            if (b.chord.pitchClasses().contains (x))
                common.push_back (x);
        if (common.empty())
            return std::nullopt;

        for (const auto& s : diatonicTriads (from))
            if (s.chord.pitchClasses() == b.chord.pitchClasses())
                return std::nullopt; // relative keys: a pivot does better

        ModulationPlan p;
        p.technique = ModulationTechnique::CommonTone;
        p.from = from;
        p.to = to;
        p.steps.push_back ({ a, std::nullopt, std::nullopt, "départ" });
        p.pivotIndex = 1;
        p.steps.push_back ({ b, spellInKey (from, b.chord), std::nullopt, "médiante" });
        p.steps.push_back ({ predominantOf (to), std::nullopt, std::nullopt, "pré-dominante" });
        p.steps.push_back ({ dominantOf (to), std::nullopt, std::nullopt, "dominante" });
        p.steps.push_back ({ b, std::nullopt, std::nullopt, "arrivée" });
        p.cost = 2.3f + 0.1f * static_cast<float> (p.steps.size());

        std::string commonNames;
        const auto names = spelledTones (a);
        for (const auto& c : common)
            for (const auto& n : names)
                if (n.pitchClass() == c)
                    commonNames += (commonNames.empty() ? "" : ", ") + n.name();

        p.summary = a.symbol() + " \xe2\x86\x92 " + b.symbol() + " (note commune : " + commonNames + ")";
        p.explanation = "Les toniques sont \xc3\xa0 distance de tierce et ne partagent que " + std::string (common.size() > 1 ? "les notes " : "la note ") + commonNames
                      + " : on la garde pendant que les autres voix glissent, et " + b.symbol() + " arrive sans pr\xc3\xa9paration. "
                      + "Couleur romantique (Schubert, musiques de film). La cadence " + numeralsOf (p.steps, 2) + " installe ensuite " + keyName (to) + ".";
        return p;
    }

    std::optional<ModulationPlan> dominantChainPlan (const Key& from, const Key& to)
    {
        const auto v7 = dominantOf (to);
        if (spellInKey (from, v7.chord))
            return std::nullopt; // the new dominant is already an applied chord of the source key: a pivot

        // Walk back up the circle of fifths from the new V7 until a dominant seventh the source key knows.
        std::vector<RomanChord> chain { v7 };
        for (int k = 1; k <= 3; ++k)
        {
            const Chord c (v7.chord.root().transposed (7 * k), chords::dominant7);
            if (const auto inSource = spellInKey (from, c); inSource && ! (inSource->origin == ChordOrigin::Borrowed && k > 1))
            {
                ModulationPlan p;
                p.technique = ModulationTechnique::DominantChain;
                p.from = from;
                p.to = to;
                p.steps.push_back ({ tonicOf (from), std::nullopt, std::nullopt, "départ" });
                p.steps.push_back ({ *inSource, spellInKey (to, c), std::nullopt, "dominante secondaire" });
                p.pivotIndex = 2;
                for (auto it = chain.rbegin(); it != chain.rend(); ++it)
                    p.steps.push_back ({ *it, std::nullopt, std::nullopt, it + 1 == chain.rend() ? "dominante" : "dominante secondaire" });
                p.steps.push_back ({ tonicOf (to), std::nullopt, std::nullopt, "arrivée" });
                p.cost = 2.0f + 0.3f * static_cast<float> (k) + 0.1f * static_cast<float> (p.steps.size());

                std::string arrows;
                for (std::size_t i = 1; i + 1 < p.steps.size(); ++i)
                    arrows += (arrows.empty() ? "" : " \xe2\x86\x92 ") + p.steps[i].roman.symbol();
                p.summary = arrows + " \xe2\x86\x92 " + tonicOf (to).symbol();
                p.explanation = "Une cha\xc3\xaene de septi\xc3\xa8mes de dominante descend le cercle des quintes (" + arrows
                              + ") : chacune se r\xc3\xa9sout sur la suivante, si bien que l'oreille perd l'ancienne tonique. Le premier accord, "
                              + inSource->symbol() + ", est encore " + inSource->numeral() + " " + inKey (from) + " ; le dernier, "
                              + v7.symbol() + ", conclut " + inKey (to) + ".";
                return p;
            }
            const auto inTarget = spellInKey (to, c);
            if (! inTarget)
                return std::nullopt; // the chain would need chords neither key explains
            chain.push_back (*inTarget);
        }
        return std::nullopt;
    }

    std::optional<ModulationPlan> best (std::vector<ModulationPlan> plans)
    {
        if (plans.empty())
            return std::nullopt;
        return *std::min_element (plans.begin(), plans.end(), [] (const ModulationPlan& a, const ModulationPlan& b) { return a.cost < b.cost; });
    }

    std::optional<ModulationPlan> viaKeyPlan (const Key& from, const Key& to)
    {
        std::vector<Key> candidates;
        for (const auto& r : relatedKeys (from))
            candidates.push_back (r.key);
        for (const auto& r : relatedKeys (to))
            if (std::find (candidates.begin(), candidates.end(), r.key) == candidates.end())
                candidates.push_back (r.key);

        std::optional<ModulationPlan> out;
        for (const auto& k : candidates)
        {
            if (k == from || k == to)
                continue;
            const auto first = best (pivotPlans (from, k, true));
            const auto second = best (pivotPlans (k, to, true));
            if (! first || ! second)
                continue;

            ModulationPlan p;
            p.technique = ModulationTechnique::ViaKey;
            p.from = from;
            p.to = to;
            p.via = k;
            p.steps = first->steps;
            p.pivotIndex = first->pivotIndex;
            const auto& more = second->steps;
            std::size_t skip = 0;
            if (! more.empty() && more[0].roman.chord == p.steps.back().roman.chord)
            {
                if (more[0].alsoIn)        // K's tonic is the second pivot: keep its double reading
                    p.steps.back() = more[0];
                skip = 1;
            }
            for (std::size_t i = skip; i < more.size(); ++i)
                p.steps.push_back (more[i]);
            p.steps[(std::size_t) p.pivotIndex].role = "pivot 1";
            for (std::size_t i = (std::size_t) p.pivotIndex + 1; i < p.steps.size(); ++i)
                if (p.steps[i].role == "pivot")
                    p.steps[i].role = "pivot 2";

            p.cost = 2.4f + first->cost + second->cost;
            p.summary = "Par " + keyName (k) + " : " + first->summary + ", puis " + second->summary;
            p.explanation = keyName (from) + " et " + keyName (to) + " n'ont pas d'accord commun simple : on passe par " + keyName (k)
                          + ", voisine des deux. Premier pivot " + first->summary + ", second pivot " + second->summary + ".";
            if (! out || p.cost < out->cost)
                out = p;
        }
        return out;
    }

    ModulationPlan directPlan (const Key& from, const Key& to)
    {
        ModulationPlan p;
        p.technique = ModulationTechnique::Direct;
        p.from = from;
        p.to = to;
        p.steps.push_back ({ tonicOf (from), std::nullopt, std::nullopt, "départ" });
        p.pivotIndex = 1;
        p.steps.push_back ({ *findChord (to, to.mode == Mode::Major ? "IV" : "iv"), std::nullopt, std::nullopt, "pré-dominante" });
        p.steps.push_back ({ dominantOf (to), std::nullopt, std::nullopt, "dominante" });
        p.steps.push_back ({ tonicOf (to), std::nullopt, std::nullopt, "arrivée" });
        p.cost = 4.0f;
        p.summary = tonicOf (from).symbol() + " | " + symbolsOf ({ p.steps.begin() + 1, p.steps.end() });
        p.explanation = "Modulation directe (ou de phrase) : apr\xc3\xa8s une cadence " + inKey (from) + ", la phrase suivante commence d'embl\xc3\xa9" "e "
                      + inKey (to) + " (" + numeralsOf (p.steps, 1) + "), sans accord de transition. Radical, mais naturel entre deux sections "
                      + "et efficace pour les tonalit\xc3\xa9s \xc3\xa9loign\xc3\xa9" "es.";
        return p;
    }
} // namespace

std::vector<ModulationPlan> modulationPlans (const Key& requestedFrom, const Key& requestedTo, int maxPlans)
{
    const Key from { requestedFrom.tonic.convertedTo (kDefaultDivisions), requestedFrom.mode };
    const Key to { requestedTo.tonic.convertedTo (kDefaultDivisions), requestedTo.mode };
    if (from == to || maxPlans <= 0)
        return {};

    auto candidates = pivotPlans (from, to, false);
    const bool hasDiatonicPivot = std::any_of (candidates.begin(), candidates.end(), [] (const ModulationPlan& p)
                                               { return p.technique == ModulationTechnique::DiatonicPivot; });
    for (auto plan : { chromaticShiftPlan (from, to), commonTonePlan (from, to), dominantChainPlan (from, to),
                       hasDiatonicPivot ? std::nullopt : viaKeyPlan (from, to) })
        if (plan)
            candidates.push_back (std::move (*plan));
    if (! hasDiatonicPivot)
        candidates.push_back (directPlan (from, to));

    std::stable_sort (candidates.begin(), candidates.end(), [] (const ModulationPlan& a, const ModulationPlan& b) { return a.cost < b.cost; });

    // Variety: two plans per technique at most, no two plans with the same chords.
    std::vector<ModulationPlan> out;
    for (auto& p : candidates)
    {
        const auto same = std::count_if (out.begin(), out.end(), [&] (const ModulationPlan& o) { return o.technique == p.technique; });
        const auto duplicate = std::any_of (out.begin(), out.end(), [&] (const ModulationPlan& o)
        {
            if (o.steps.size() != p.steps.size())
                return false;
            for (std::size_t i = 0; i < o.steps.size(); ++i)
                if (o.steps[i].roman.chord.pitchClasses() != p.steps[i].roman.chord.pitchClasses())
                    return false;
            return true;
        });
        if (same >= 2 || duplicate)
            continue;
        out.push_back (std::move (p));
        if (static_cast<int> (out.size()) >= maxPlans)
            break;
    }

    // Between distant keys the direct modulation is always on the list (last), as a reference.
    if (! hasDiatonicPivot && std::none_of (out.begin(), out.end(), [] (const ModulationPlan& p) { return p.technique == ModulationTechnique::Direct; }))
    {
        if (static_cast<int> (out.size()) >= maxPlans)
            out.pop_back();
        out.push_back (directPlan (from, to));
    }
    return out;
}

namespace
{
    /** Chromatic semitone (C -> C#) of the tuning's chain of fifths, in steps: 0 or less when there is no usable chain. */
    int chromaIn (int n) { return 7 * edo::fifth (n) - 4 * n; }

    bool spelledTuning (int n) { return n != kDefaultDivisions && chromaIn (n) > 0; }

    /** Natural letter on the chain of fifths of the tuning (F C G D A E B = -1 .. 5), in steps above C. */
    int naturalStep (Letter l, int n)
    {
        constexpr int lof[] { 0, 2, 4, -1, 1, 3, 5 };
        return modN (lof[static_cast<int> (l)] * edo::fifth (n), n);
    }

    int spelledNoteIn (const SpelledNote& note, int n)
    {
        if (! spelledTuning (n))
        {
            const int midi = note.midi();
            const int octave = midi >= 0 ? midi / 12 : (midi - 11) / 12;
            return octave * n + edo::fromSemitones (mod12 (midi), n);
        }
        return (note.octave + 1) * n + naturalStep (note.pitch.letter, n) + note.pitch.alter * chromaIn (n);
    }

    PitchClass spelledPitchIn (const SpelledPitchClass& p, int n)
    {
        return PitchClass (spelledNoteIn (SpelledNote { p, 4 }, n), n);
    }

    std::optional<SpelledPitchClass> toneWithPitch (const std::vector<SpelledPitchClass>& tones, int midi)
    {
        for (const auto& t : tones)
            if (t.pitchClass().value() == mod12 (midi))
                return t;
        return std::nullopt;
    }
} // namespace

std::vector<VoicedStep> voicePlan (const ModulationPlan& plan, int divisions)
{
    std::vector<VoicedStep> out;
    KeyboardVoicer voicer;
    for (const auto& step : plan.steps)
    {
        const auto& written = step.spelledBefore ? *step.spelledBefore : step.roman;
        const auto tones = spelledTones (written);
        const auto rootTone = tones.front();
        const auto g = voicer.next (tones, written.inversion);

        VoicedStep v;
        v.root = spelledPitchIn (rootTone, divisions);
        v.notes.push_back (spelledNoteIn (g.bass, divisions));
        for (const auto& u : g.upper)
            v.notes.push_back (spelledNoteIn (u, divisions));

        if (step.spelledBefore)
        {
            // Same keys of the keyboard, the new key's spelling.
            const auto newTones = spelledTones (step.roman);
            std::vector<int> again;
            bool complete = true;
            for (const auto& note : std::vector<SpelledNote> { g.bass })
                if (const auto t = toneWithPitch (newTones, note.midi()))
                    again.push_back (spelledNoteIn (SpelledNote::fromMidi (note.midi(), *t), divisions));
                else
                    complete = false;
            for (const auto& note : g.upper)
                if (const auto t = toneWithPitch (newTones, note.midi()))
                    again.push_back (spelledNoteIn (SpelledNote::fromMidi (note.midi(), *t), divisions));
                else
                    complete = false;
            if (complete && again != v.notes)
            {
                v.respelled = again;
                v.respelledRoot = spelledPitchIn (newTones.front(), divisions);
                for (const auto& a : tones)
                    for (const auto& b : newTones)
                        if (a.pitchClass() == b.pitchClass() && ! (a == b)
                            && spelledPitchIn (a, divisions) != spelledPitchIn (b, divisions))
                            v.slide += (v.slide.empty() ? "" : ", ") + a.name() + " \xe2\x86\x92 " + b.name();
            }
        }
        std::sort (v.notes.begin(), v.notes.end());
        if (v.respelled)
            std::sort (v.respelled->begin(), v.respelled->end());
        out.push_back (std::move (v));
    }
    return out;
}

std::vector<int> spelledVoicingIn (const RomanChord& rc, int divisions, int bassOctaveStart)
{
    const int n = divisions;
    if (! spelledTuning (n))
        return rc.voicingIn (n, bassOctaveStart);

    const auto midi = rc.voicing (bassOctaveStart);
    const auto tones = spelledTones (rc);
    const int size = rc.size();
    const int inv = std::clamp (rc.inversion, 0, size - 1);

    std::vector<int> out;
    for (std::size_t i = 0; i < midi.size(); ++i)
    {
        const auto& spelling = tones[static_cast<std::size_t> ((inv + static_cast<int> (i)) % size)];
        out.push_back (spelledNoteIn (SpelledNote::fromMidi (midi[i], spelling), n));
    }
    std::sort (out.begin(), out.end());
    return out;
}

bool enharmonicSplitsIn (const ModulationStep& step, int divisions)
{
    if (! step.spelledBefore)
        return false;
    const auto pcs = [divisions] (const std::vector<int>& notes)
    {
        std::vector<int> v;
        for (const int x : notes)
            v.push_back (modN (x, divisions));
        std::sort (v.begin(), v.end());
        v.erase (std::unique (v.begin(), v.end()), v.end());
        return v;
    };
    return pcs (spelledVoicingIn (*step.spelledBefore, divisions)) != pcs (spelledVoicingIn (step.roman, divisions));
}

} // namespace mbox::theory
