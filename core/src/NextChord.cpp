#include "mbox/theory/NextChord.h"

#include "mbox/theory/Voicing.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace mbox::theory
{

namespace
{
    int mod7 (int v) noexcept { return ((v % 7) + 7) % 7; }

    std::string keyName (const Key& k)
    {
        return k.tonic.name (k.prefersFlats()) + (k.mode == Mode::Major ? " majeur" : " mineur");
    }

    bool hasMajorThird (const Chord& c)
    {
        const auto& iv = c.quality().intervals;
        return std::find (iv.begin(), iv.end(), 4) != iv.end();
    }

    bool isDominantSeventh (const Chord& c) noexcept { return &c.quality() == &chords::dominant7; }

    bool isSecondary (const RomanChord& c) noexcept { return c.targetDegree.has_value(); }
    bool isCadential (const RomanChord& c) noexcept { return c.origin == ChordOrigin::Cadential; }
    bool isSpecial (const RomanChord& c) noexcept { return c.special != RomanChord::Special::None; }
    bool isPlain (const RomanChord& c) noexcept { return ! isSecondary (c) && ! isCadential (c) && ! isSpecial (c); }

    bool isTonicChord (const RomanChord& c) noexcept
    {
        return c.degree == 0 && c.alteration == 0 && isPlain (c);
    }

    bool isMajorDominant (const RomanChord& c)
    {
        return c.degree == 4 && c.alteration == 0 && isPlain (c) && hasMajorThird (c.chord);
    }

    double strengthScore (MotionStrength s) noexcept
    {
        switch (s)
        {
            case MotionStrength::Strong:    return 1.0;
            case MotionStrength::Common:    return 0.7;
            case MotionStrength::Deceptive: return 0.6;
        }
        return 0.0;
    }

    /** Chord symbol of a RomanChord with the bass of its inversion. */
    std::string nameOf (const RomanChord& rc) { return rc.symbol(); }

    /** Name of a chord the way the key spells it. */
    std::string nameIn (const Chord& c, const Key& k) { return c.symbol (k.prefersFlats()); }

    /** One candidate before ranking: the suggestion + its reading in the local key (for the "what follows" bonus). */
    struct Candidate
    {
        ChordSuggestion s;
        std::optional<RomanChord> reading;
        int family = 0; // candidates of one family (V / V7, ii / ii7) keep only their best member
    };

    int familyOf (const RomanChord& rc) noexcept
    {
        // degree, alteration, origin, special, target, inversion: same Roman numeral but for the 7th.
        int f = rc.degree;
        f = f * 5 + (rc.alteration + 2);
        f = f * 8 + static_cast<int> (rc.origin);
        f = f * 8 + static_cast<int> (rc.special);
        f = f * 9 + (rc.targetDegree ? *rc.targetDegree + 1 : 0);
        f = f * 4 + rc.inversion;
        return f + 1;
    }

    class Ranker
    {
    public:
        Ranker (const Key& h, const Key& local) : home (h), localKey (local) {}

        ChordSuggestion make (const RomanChord& rc, SuggestionKind kind, std::string label, std::string reason, double score) const
        {
            ChordSuggestion s { rc.chord, rc.inversion, rc.key, rc.numeral(), nameOf (rc), {}, kind,
                                std::move (label), std::move (reason), score, std::nullopt };
            s.homeNumeral = numeralInHome (s, rc);
            return s;
        }

        std::string numeralInHome (const ChordSuggestion& s, const std::optional<RomanChord>& rc) const
        {
            if (rc && rc->key == home)
                return s.numeral;
            if (const auto inHome = spellInKey (home, s.chord))
                return inHome->withInversion (s.inversion).numeral();
            return s.numeral;
        }

        void add (ChordSuggestion s, std::optional<RomanChord> reading, int family = 0)
        {
            candidates.push_back ({ std::move (s), std::move (reading), family });
        }

        std::vector<Candidate> candidates;
        Key home, localKey;
    };

    // -- Functional motions ------------------------------------------------------

    void addFunctionalMotions (Ranker& r, const RomanChord& cur, const std::vector<RomanChord>& all, bool sevenths)
    {
        for (const auto& d : all)
        {
            if (isSecondary (d))
                continue;
            const auto strength = motionStrength (cur, d);
            if (! strength)
                continue;

            double score = strengthScore (*strength);
            // Sevenths in a progression that already has some (jazz), triads otherwise; dominants like their seventh.
            const bool seventh = d.size() == 4;
            score += (seventh == sevenths) ? 0.04 : -0.04;
            if (seventh && (isMajorDominant (d) || (d.function == HarmonicFunction::Dominant && d.degree == 6)))
                score += 0.1;

            const auto from = nameOf (cur), to = nameOf (d);
            const int step = mod7 (d.degree - cur.degree);
            SuggestionKind kind = SuggestionKind::Functional;
            std::string label, reason;

            if (isSpecial (d))
            {
                kind = SuggestionKind::Chromatic;
                score *= 0.75;
                label = d.special == RomanChord::Special::Neapolitan ? "Sixte napolitaine" : "Sixte augmentée";
                reason = to + " colore la sous-dominante et prépare fortement la dominante.";
            }
            else if (isCadential (d))
            {
                kind = SuggestionKind::Cadence;
                label = "Quarte et sixte de cadence";
                reason = to + " pose la basse sur le 5e degré et retarde la dominante : la cadence s'annonce.";
            }
            else if (*strength == MotionStrength::Deceptive)
            {
                kind = SuggestionKind::Cadence;
                label = "Cadence rompue";
                reason = from + " évite la tonique et va sur " + to + " (" + d.numeral() + "), qui garde deux de ses notes.";
            }
            else if (isTonicChord (d) && ! isSecondary (cur) && cur.function == HarmonicFunction::Dominant)
            {
                kind = SuggestionKind::Cadence;
                label = isMajorDominant (cur) ? "Cadence parfaite" : "Résolution sur la tonique";
                reason = isMajorDominant (cur) || cur.degree == 6
                           ? "La sensible monte vers la tonique : " + from + " résout sur " + to + "."
                           : from + " revient à la tonique sans sensible (couleur modale).";
            }
            else if (isTonicChord (d) && cur.function == HarmonicFunction::Subdominant)
            {
                kind = SuggestionKind::Cadence;
                label = "Cadence plagale";
                reason = from + " → " + to + " : la sous-dominante revient à la tonique (« Amen »).";
            }
            else if (isSecondary (cur))
            {
                kind = SuggestionKind::Cadence;
                label = "Résolution";
                reason = from + " (" + cur.numeral() + ") se résout sur son accord cible, " + to + ".";
            }
            else if (isMajorDominant (d) && cur.function != HarmonicFunction::Dominant)
            {
                kind = SuggestionKind::Cadence;
                label = seventh ? "Vers la dominante" : "Demi-cadence";
                reason = from + " prépare la dominante " + to + (seventh ? ", qui appelle la tonique." : " : une phrase peut s'y suspendre.");
            }
            else if (d.function == HarmonicFunction::Dominant && cur.function != HarmonicFunction::Dominant)
            {
                label = "Vers la dominante";
                reason = to + " (" + d.numeral() + ") joue le rôle de dominante, plus discrètement que V.";
                score *= 0.7; // vii°, v: less expected than V itself
            }
            else if (step == 3)
            {
                label = "Quinte descendante";
                reason = "La basse descend d'une quinte (" + from + " → " + to + ") : l'enchaînement le plus naturel.";
            }
            else if (step == 5)
            {
                label = "Tierce descendante";
                reason = from + " → " + to + " : deux notes communes, un mouvement très doux.";
            }
            else if (d.function == HarmonicFunction::Subdominant && cur.function == HarmonicFunction::Tonic)
            {
                label = "Vers la sous-dominante";
                reason = "On quitte la tonique pour la prédominante " + to + " (" + d.numeral() + ").";
            }
            else
            {
                label = "Enchaînement courant";
                reason = from + " → " + to + " est un enchaînement usuel de la tonalité.";
            }

            if (d.origin == ChordOrigin::Borrowed && kind != SuggestionKind::Cadence)
            {
                kind = SuggestionKind::Borrowed;
                label = "Emprunt au mode homonyme";
                reason = to + " (" + d.numeral() + ") vient de " + keyName (d.key.parallel()) + " : couleur plus sombre (ou plus claire).";
                score *= 0.75;
            }
            else if (d.origin == ChordOrigin::Borrowed)
            {
                score *= 0.7; // Picardy third, minor v...
            }

            r.add (r.make (d, kind, std::move (label), std::move (reason), score), d, familyOf (d));
        }
    }

    // -- Secondary dominants -----------------------------------------------------

    void addSecondaryDominants (Ranker& r, const RomanChord& cur, const std::vector<RomanChord>& all)
    {
        if (cur.function == HarmonicFunction::Dominant)
        {
            // A dominant resolves; the one exception: the tonic turned into the dominant of IV (cadence évitée).
            if (! isMajorDominant (cur))
                return;
            for (const auto& d : all)
                if (d.targetDegree == 3 && isDominantSeventh (d.chord) && d.degree == 0)
                    r.add (r.make (d, SuggestionKind::SecondaryDominant, "Cadence évitée",
                                   nameOf (cur) + " va bien sur la tonique, mais " + nameOf (d)
                                       + " y ajoute une septième mineure : elle devient la dominante de la sous-dominante et relance la phrase.",
                                   0.45),
                           d, familyOf (d));
            return;
        }
        if (! isPlain (cur))
            return;

        for (const auto& d : all)
        {
            if (! isSecondary (d) || ! isDominantSeventh (d.chord))
                continue;

            // The chord it tonicises, as a plain diatonic triad.
            std::optional<RomanChord> target;
            for (const auto& t : all)
                if (t.origin == ChordOrigin::Diatonic && t.degree == *d.targetDegree && t.alteration == 0 && t.size() == 3 && isPlain (t))
                {
                    target = t;
                    break;
                }
            if (! target || target->chord == cur.chord)
                continue;

            double score = 0.0;
            if (const auto s = motionStrength (cur, *target))
                score = 0.55 * strengthScore (*s);
            else if (isTonicChord (cur))
                score = 0.4;
            else
                continue;

            const auto tonicised = nameOf (*target);
            r.add (r.make (d, SuggestionKind::SecondaryDominant, "Dominante secondaire",
                           nameOf (d) + " est la dominante de " + tonicised + " (" + target->numeral() + ") : il le met en valeur comme une petite tonique.",
                           score),
                   d, familyOf (d));
        }
    }

    // -- Tritone substitutions ---------------------------------------------------

    void addTritoneSubstitutions (Ranker& r)
    {
        const auto existing = r.candidates;
        for (const auto& c : existing)
        {
            if (! isDominantSeventh (c.s.chord) || c.s.inversion != 0 || c.s.kind == SuggestionKind::Modulation
                || c.s.kind == SuggestionKind::TritoneSubstitution || c.s.label == "Cadence évitée")
                continue;

            const auto root = c.s.chord.root();
            const Chord sub (root.transposed (6), chords::dominant7);
            const auto target = root.transposed (5);
            const bool flats = true; // Db7, Gb7, Ab7: the usual spellings of a tritone substitute
            const auto subName = sub.symbol (flats);
            const auto tritone = root.transposed (4).name (r.localKey.prefersFlats()) + "–" + root.transposed (10).name (flats);

            ChordSuggestion s { sub, 0, c.s.key, "sub" + c.s.numeral, subName, {}, SuggestionKind::TritoneSubstitution,
                                "Substitution tritonique",
                                subName + " remplace " + c.s.symbol + " : même triton (" + tritone + "), et la basse descend d'un demi-ton vers "
                                    + target.name (r.localKey.prefersFlats()) + ".",
                                c.s.score * 0.7, std::nullopt };
            s.homeNumeral = r.numeralInHome (s, std::nullopt);
            r.add (std::move (s), std::nullopt);
        }
    }

    // -- Modulations -------------------------------------------------------------

    void addModulations (Ranker& r, const RomanChord& cur)
    {
        if (! isPlain (cur))
            return;

        for (const auto& related : relatedKeys (cur.key))
        {
            if (related.parallel)
                continue;
            const auto& target = related.key;
            const auto inTarget = spellInKey (target, cur.chord);

            if (cur.function == HarmonicFunction::Dominant)
                continue; // a dominant resolves first

            if (inTarget && inTarget->origin == ChordOrigin::Diatonic && ! isTonicChord (*inTarget)
                && inTarget->function != HarmonicFunction::Dominant)
            {
                // The current chord is the pivot: the new key's dominant follows.
                const auto v7 = findChord (target, "V7");
                if (! v7)
                    continue;
                double score = 0.42 + (inTarget->function == HarmonicFunction::Subdominant ? 0.1 : 0.0);
                auto s = r.make (*v7, SuggestionKind::Modulation, "Modulation vers " + keyName (target),
                                 nameOf (cur) + " est " + cur.numeral() + " de " + keyName (cur.key) + " et " + inTarget->numeral()
                                     + " de " + keyName (target) + " : il sert de pivot, " + nameOf (*v7) + " (V7) installe la nouvelle tonalité.",
                                 score);
                s.modulatesTo = target;
                r.add (std::move (s), spellInKey (cur.key, v7->chord));
                continue;
            }

            // Otherwise a pivot chord shared by both keys, reachable from here.
            std::optional<PivotChord> best;
            double bestScore = 0.0;
            for (const auto& p : pivotChords (cur.key, target))
            {
                if (isTonicChord (p.inSource) || isTonicChord (p.inTarget) || p.inSource.chord == cur.chord)
                    continue;
                const auto strength = motionStrength (cur, p.inSource);
                if (! strength)
                    continue;
                const double score = 0.38 * strengthScore (*strength) + (p.inTarget.function == HarmonicFunction::Subdominant ? 0.06 : 0.0);
                if (score > bestScore)
                {
                    bestScore = score;
                    best = p;
                }
            }
            if (! best)
                continue;

            const auto v7 = findChord (target, "V7");
            auto s = r.make (best->inSource, SuggestionKind::Modulation, "Pivot vers " + keyName (target),
                             nameOf (best->inSource) + " est " + best->inSource.numeral() + " de " + keyName (cur.key) + " et "
                                 + best->inTarget.numeral() + " de " + keyName (target) + " : après lui, "
                                 + (v7 ? nameOf (*v7) + " (V7)" : std::string ("la dominante")) + " fera moduler.",
                             bestScore);
            s.modulatesTo = target;
            r.add (std::move (s), best->inSource, familyOf (best->inSource));
        }
    }

    // -- Without a readable current chord ----------------------------------------

    void addStart (Ranker& r, const Key& key)
    {
        const bool major = key.mode == Mode::Major;
        struct Entry { const char* numeral; double score; const char* label; const char* reason; };
        const Entry entries[] {
            { major ? "I" : "i", 1.0, "Départ sur la tonique", "Commencer sur la tonique installe la tonalité." },
            { major ? "vi" : "VI", 0.55, "Départ sur le relatif", "Un début plus voilé, qui rejoint vite la tonique." },
            { major ? "IV" : "iv", 0.5, "Départ sur la sous-dominante", "Commencer hors de la tonique crée une attente." },
            { major ? "ii" : "iv7", 0.4, "Départ sur la prédominante", "Le début d'un ii-V-I : la tonique arrive en point d'orgue." },
            { "V7", 0.35, "Anacrouse de dominante", "La dominante en levée appelle la tonique." },
        };
        for (const auto& e : entries)
            if (const auto rc = findChord (key, e.numeral))
                r.add (r.make (*rc, SuggestionKind::Start, e.label, e.reason, e.score),
                       *rc, familyOf (*rc));
    }

    void addResolutionsOfForeign (Ranker& r, const Chord& current, const Key& key)
    {
        // A dominant seventh outside the key: down a fifth, or down a half step (tritone substitute).
        if (isDominantSeventh (current))
        {
            const struct { int steps; double score; const char* label; const char* how; } moves[] {
                { 5, 0.8, "Résolution", "descend d'une quinte, comme une dominante" },
                { 11, 0.7, "Résolution", "descend d'un demi-ton, comme un substitut tritonique" },
            };
            for (const auto& m : moves)
            {
                const auto root = current.root().transposed (m.steps);
                std::optional<RomanChord> reading;
                for (const auto* q : { &chords::major, &chords::minor })
                    if (! reading)
                        if (auto rc = spellInKey (key, Chord (root, *q)); rc && rc->origin == ChordOrigin::Diatonic)
                            reading = rc;
                const Chord target = reading ? reading->chord : Chord (root, chords::major);
                ChordSuggestion s { target, 0, key, reading ? reading->numeral() : std::string(), nameIn (target, key), {},
                                    SuggestionKind::Cadence, m.label,
                                    nameIn (current, key) + " " + m.how + " vers " + nameIn (target, key) + ".",
                                    m.score + (reading && isTonicChord (*reading) ? 0.15 : 0.0), std::nullopt };
                s.homeNumeral = r.numeralInHome (s, reading);
                r.add (std::move (s), reading);
            }
        }

        // Back home in any case, and the key's usual chords.
        if (const auto tonic = findChord (key, key.mode == Mode::Major ? "I" : "i"))
            r.add (r.make (*tonic, SuggestionKind::Cadence, "Retour à la tonique",
                           nameOf (*tonic) + " ramène la tonalité de " + keyName (key) + " après cet accord étranger.", 0.5),
                   *tonic, familyOf (*tonic));
        if (const auto v7 = findChord (key, "V7"))
            r.add (r.make (*v7, SuggestionKind::Functional, "Vers la dominante",
                           nameOf (*v7) + " recadre la tonalité en appelant sa tonique.", 0.4),
                   *v7, familyOf (*v7));
    }

    // -- Context: the chord that follows ---------------------------------------

    void rewardWhatFollows (Ranker& r, const Chord& next, const Key& key)
    {
        const auto nextReading = spellInKey (key, next);
        const auto nextName = nameIn (next, key);
        for (auto& c : r.candidates)
        {
            if (c.s.chord == next)
            {
                c.s.score *= 0.6; // the same chord twice in a row
                continue;
            }

            bool leads = false;
            if (c.reading && nextReading)
                leads = motionStrength (*c.reading, *nextReading).has_value();
            if (! leads && isDominantSeventh (c.s.chord))
                leads = next.root() == c.s.chord.root().transposed (5) || next.root() == c.s.chord.root().transposed (11);

            if (leads)
            {
                c.s.score += 0.15;
                c.s.reason += " Il mène bien vers " + nextName + ", l'accord suivant.";
            }
            else
            {
                c.s.score -= 0.1;
            }
        }
    }

    std::vector<ChordSuggestion> rank (std::vector<Candidate> candidates, int maxCount)
    {
        std::stable_sort (candidates.begin(), candidates.end(),
                          [] (const Candidate& a, const Candidate& b) { return a.s.score > b.s.score; });

        std::vector<ChordSuggestion> out;
        std::vector<int> families;
        for (auto& c : candidates)
        {
            // One chord per symbol; a modulation through a chord already suggested is noted on it.
            // One chord per symbol and per family (V / V7); a modulation through a chord already
            // suggested is noted on it.
            auto same = std::find_if (out.begin(), out.end(), [&] (const ChordSuggestion& s) { return s.symbol == c.s.symbol; });
            const bool sameSymbol = same != out.end();
            if (same == out.end() && c.family != 0)
                if (const auto f = std::find (families.begin(), families.end(), c.family); f != families.end())
                    same = out.begin() + (f - families.begin());
            if (same != out.end())
            {
                if (sameSymbol && c.s.modulatesTo && ! same->modulatesTo && same->kind != SuggestionKind::Modulation)
                {
                    static const std::string note = " Accord pivot possible vers ";
                    if (same->reason.find (note) == std::string::npos)
                        same->reason += note + keyName (*c.s.modulatesTo) + ".";
                    else
                        same->reason.insert (same->reason.size() - 1, ", " + keyName (*c.s.modulatesTo));
                }
                continue;
            }
            families.push_back (c.family);
            c.s.score = std::clamp (c.s.score, 0.0, 1.0);
            out.push_back (std::move (c.s));
        }

        if (maxCount > 0 && static_cast<int> (out.size()) > maxCount)
            out.erase (out.begin() + maxCount, out.end());
        return out;
    }
} // namespace

PitchClass ChordSuggestion::bass() const
{
    const auto steps = chord.quality().stepsIn (chord.divisions());
    if (steps.empty())
        return chord.root();
    return chord.root().transposed (steps[static_cast<std::size_t> (std::clamp (inversion, 0, static_cast<int> (steps.size()) - 1))]);
}

const char* suggestionKindName (SuggestionKind kind) noexcept
{
    switch (kind)
    {
        case SuggestionKind::Start:               return "Départ";
        case SuggestionKind::Cadence:             return "Cadence";
        case SuggestionKind::Functional:          return "Fonctionnel";
        case SuggestionKind::Borrowed:            return "Emprunt";
        case SuggestionKind::Chromatic:           return "Chromatique";
        case SuggestionKind::SecondaryDominant:   return "Dominante secondaire";
        case SuggestionKind::TritoneSubstitution: return "Substitution tritonique";
        case SuggestionKind::Modulation:          return "Modulation";
    }
    return "";
}

SuggestionResult suggestNextChords (const SuggestionRequest& request)
{
    const Key home { request.home.tonic.convertedTo (kDefaultDivisions), request.home.mode };

    std::vector<Chord> chords12;
    for (const auto& c : request.chords)
        chords12.emplace_back (c.root().convertedTo (kDefaultDivisions), c.quality());

    const int count = static_cast<int> (chords12.size());
    const int after = std::clamp (request.after, -1, count - 1);

    SuggestionResult result;
    result.context.localKey = home;

    if (after < 0)
    {
        Ranker r (home, home);
        addStart (r, home);
        if (count > 0)
            rewardWhatFollows (r, chords12.front(), home);
        result.suggestions = rank (std::move (r.candidates), request.maxSuggestions);
        return result;
    }

    // The chord in its local key.
    const std::vector<Chord> prefix (chords12.begin(), chords12.begin() + after + 1);
    const auto analysis = analyseKeys (prefix, home);
    Key local = analysis.regions.empty() ? home : analysis.regions.back().key;
    std::optional<RomanChord> current = analysis.chords.empty() ? std::nullopt : analysis.chords.back();

    // A new key that starts on this very chord is not confirmed yet: hear it in the previous key
    // (D7 after C stays V7/V; a chord foreign to it is resolved as such).
    if (analysis.regions.size() >= 2 && analysis.regions.back().first == after)
    {
        local = analysis.regions[analysis.regions.size() - 2].key;
        current = spellInKey (local, prefix.back());
    }
    result.context.localKey = local;
    const int inversion = after < static_cast<int> (request.inversions.size()) ? request.inversions[static_cast<std::size_t> (after)] : 0;
    if (current && inversion > 0)
    {
        // The tonic triad over its fifth is the cadential 6/4.
        if (isTonicChord (*current) && current->size() == 3 && inversion == 2)
        {
            if (const auto cadential = findChord (local, local.mode == Mode::Major ? "I6/4" : "i6/4"))
                current = cadential;
        }
        else
        {
            current = current->withInversion (inversion);
        }
    }
    result.context.current = current;

    Ranker r (home, local);
    if (current)
    {
        const auto all = chordsInKey (local);
        const bool sevenths = std::any_of (prefix.begin(), prefix.end(), [] (const Chord& c)
        {
            const auto* q = &c.quality();
            return q == &chords::major7 || q == &chords::minor7 || q == &chords::minorMajor7; // not ø7: iiø7 - V7 - i is classical too
        });
        addFunctionalMotions (r, *current, all, sevenths);
        addSecondaryDominants (r, *current, all);
        addTritoneSubstitutions (r);
        addModulations (r, *current);
    }
    else
    {
        addResolutionsOfForeign (r, prefix.back(), local);
        addTritoneSubstitutions (r);
    }

    // Going straight back to where we came from is weaker (except back to the tonic: V -> I).
    if (after >= 1)
        for (auto& c : r.candidates)
            if (c.s.chord == chords12[static_cast<std::size_t> (after - 1)] && ! (c.reading && isTonicChord (*c.reading)))
                c.s.score *= 0.9;

    if (after + 1 < count)
        rewardWhatFollows (r, chords12[static_cast<std::size_t> (after + 1)], local);

    result.suggestions = rank (std::move (r.candidates), request.maxSuggestions);
    return result;
}

std::vector<int> voiceAfter (const Chord& chord, PitchClass bass, const std::vector<int>& previousNotes)
{
    const int n = chord.divisions();
    const auto scaled = [n] (int midi) { return static_cast<int> (std::lround (midi * n / 12.0)); };
    const int b = bass.convertedTo (n).value();

    // Bass: the closest octave of the previous bass, between G2 and A3 (C3 octave without a previous chord).
    const int reference = previousNotes.empty() ? scaled (48) : previousNotes.front();
    int bassNote = scaled (48) + b;
    int bestDistance = std::numeric_limits<int>::max();
    for (int octave = 2; octave <= 5; ++octave)
    {
        const int candidate = octave * n + b;
        if (candidate < scaled (43) || candidate > scaled (57))
            continue;
        if (const int d = std::abs (candidate - reference); d < bestDistance)
        {
            bestDistance = d;
            bassNote = candidate;
        }
    }

    const auto voicings = keyboardVoicings (chord, bassNote);
    if (voicings.empty())
        return chord.voicing (bassNote);

    if (! previousNotes.empty())
        return voicings[static_cast<std::size_t> (closestVoicingIndex (voicings, previousNotes))];

    // No previous chord: the voicing centred closest to G4.
    std::size_t best = 0;
    double bestCost = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i < voicings.size(); ++i)
    {
        double sum = 0.0;
        for (std::size_t k = 1; k < voicings[i].size(); ++k)
            sum += voicings[i][k];
        const double cost = std::abs (sum / static_cast<double> (voicings[i].size() - 1) - scaled (67));
        if (cost < bestCost)
        {
            bestCost = cost;
            best = i;
        }
    }
    return voicings[best];
}

} // namespace mbox::theory
