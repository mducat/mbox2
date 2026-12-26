#include "mbox/theory/VoiceLeadingCheck.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/Tuning.h"

#include <algorithm>
#include <cstdlib>

namespace mbox::theory
{

namespace
{
    // Voice name with its article: "la basse", "le ténor", "l'alto".
    std::string theVoice (int index, int count)
    {
        if (index == 0)
            return tr ("la basse");
        if (index == count - 1)
            return tr ("le soprano");
        if (count == 3 || (count == 4 && index == 2))
            return tr ("l'alto");
        if (count == 4)
            return tr ("le ténor");
        return trf ("la voix {0}", index + 1);
    }

    int modN (int x, int n) noexcept { return ((x % n) + n) % n; }

    bool isSeventhChord (const ChordQuality& q) noexcept
    {
        return &q == &chords::dominant7 || &q == &chords::major7 || &q == &chords::minor7
            || &q == &chords::minorMajor7 || &q == &chords::halfDiminished7 || &q == &chords::diminished7
            || &q == &chords::augmented7;
    }

    bool isDominantType (const ChordQuality& q) noexcept { return &q == &chords::major || &q == &chords::dominant7; }

    bool isDiminishedType (const ChordQuality& q) noexcept
    {
        return &q == &chords::diminished || &q == &chords::diminished7 || &q == &chords::halfDiminished7;
    }

    bool isTonalKey (const Scale& key) noexcept
    {
        const auto* t = &key.type();
        return t == &scales::major || t == &scales::naturalMinor || t == &scales::harmonicMinor || t == &scales::melodicMinor;
    }

    /** The leading tone of a dominant-function chord and the note it should rise to. */
    struct Resolution
    {
        PitchClass leadingTone, target;
    };

    class Checker
    {
    public:
        Checker (const std::vector<VoicedChord>& input, int n, const std::optional<Scale>& k)
            : divisions (n), tuning (Tuning::equal (n))
        {
            fifth = edo::fifth (n);
            semitone = edo::fromSemitones (1, n);
            wholeTone = edo::fromSemitones (2, n);
            tritone = edo::fromSemitones (6, n);

            if (k && isTonalKey (*k))
                key = Scale (k->tonic().convertedTo (n), k->type());

            for (const auto& c : input)
            {
                Item item;
                item.notes = c.notes;
                std::sort (item.notes.begin(), item.notes.end());
                if (c.chord)
                {
                    item.chord = Chord (c.chord->root().convertedTo (n), c.chord->quality());
                }
                else if (! item.notes.empty())
                {
                    const auto found = identifyChords (PitchClassSet::fromNotes (item.notes, n),
                                                       PitchClass::fromNote (item.notes.front(), n));
                    if (! found.empty())
                        item.chord = found.front();
                }
                items.push_back (std::move (item));
            }
        }

        std::vector<VoiceLeadingIssue> run()
        {
            for (std::size_t k = 0; k < items.size(); ++k)
            {
                checkChord (static_cast<int> (k));
                if (k + 1 < items.size())
                    checkTransition (static_cast<int> (k));
            }
            return std::move (issues);
        }

    private:
        struct Item
        {
            std::vector<int> notes;
            std::optional<Chord> chord;
        };

        int divisions, fifth = 7, semitone = 1, wholeTone = 2, tritone = 6;
        Tuning tuning;
        std::optional<Scale> key;
        std::vector<Item> items;
        std::vector<VoiceLeadingIssue> issues;

        PitchClass pc (int note) const noexcept { return PitchClass::fromNote (note, divisions); }
        std::string name (int note) const { return tuning.noteName (note); }
        std::string pcName (PitchClass p) const { return p.name(); }

        bool isFifth (int interval) const noexcept  { return interval > 0 && modN (interval, divisions) == fifth; }
        bool isOctave (int interval) const noexcept { return modN (interval, divisions) == 0; }

        static std::string capitalised (std::string s)
        {
            if (! s.empty() && s[0] >= 'a' && s[0] <= 'z')
                s[0] = static_cast<char> (s[0] - 'a' + 'A');
            return s;
        }

        void add (VoiceLeadingRule rule, VoiceLeadingSeverity severity, int chord, bool transition,
                  std::vector<int> voices, std::string detail, std::string explanation)
        {
            issues.push_back ({ rule, severity, chord, transition, std::move (voices),
                                std::string (voiceLeadingRuleName (rule)), std::move (detail), std::move (explanation) });
        }

        // -- Dominant function -------------------------------------------------

        bool isKeyDominant (const Chord& c) const noexcept
        {
            return key && c.root() == key->tonic().transposed (fifth) && isDominantType (c.quality());
        }

        bool isKeyLeadingToneChord (const Chord& c) const noexcept
        {
            return key && c.root() == key->tonic().transposed (-semitone) && isDiminishedType (c.quality());
        }

        /** Leading tone of chord `a` heard as a dominant, given the chord `b` that follows (if any). */
        std::optional<Resolution> resolutionOf (const Chord& a, const std::optional<Chord>& b) const
        {
            const auto steps = a.steps();
            if (isDominantType (a.quality()) && steps.size() >= 2)
            {
                const auto lt = a.root().transposed (steps[1]);
                const auto target = a.root().transposed (-fifth);
                if (! b)
                    return isKeyDominant (a) ? std::optional<Resolution> (Resolution { lt, target }) : std::nullopt;

                // V(7) -> I: a dominant seventh always, a plain major triad when it is the key's V.
                const bool authentic = b->root() == target && (&a.quality() == &chords::dominant7 || isKeyDominant (a));
                // V -> vi / VI (deceptive cadence): the leading tone still goes to the tonic, the third of vi.
                const bool deceptive = isKeyDominant (a) && b->root() != target && b->pitchClasses().contains (target)
                                       && (b->root() == target.transposed (-edo::fromSemitones (3, divisions))
                                           || b->root() == target.transposed (-edo::fromSemitones (4, divisions)));
                if (authentic || deceptive)
                    return Resolution { lt, target };
                return std::nullopt;
            }

            if (isDiminishedType (a.quality()))
            {
                const auto target = a.root().transposed (semitone);
                if (b ? b->root() == target : isKeyLeadingToneChord (a))
                    return Resolution { a.root(), target };
            }
            return std::nullopt;
        }

        // -- One chord -----------------------------------------------------------

        void checkChord (int k)
        {
            const auto& item = items[static_cast<std::size_t> (k)];
            const auto& v = item.notes;
            const int count = static_cast<int> (v.size());

            // Spacing: at most an octave between neighbouring upper voices (bass - tenor may be wider).
            if (count >= 3)
                for (int i = 1; i + 1 < count; ++i)
                {
                    const int gap = v[static_cast<std::size_t> (i + 1)] - v[static_cast<std::size_t> (i)];
                    if (gap > divisions)
                        add (VoiceLeadingRule::wideSpacing, VoiceLeadingSeverity::warning, k, false, { i, i + 1 },
                             voiceName (i, count) + " / " + voiceName (i + 1, count) + tr (" : ") + name (v[static_cast<std::size_t> (i)])
                                 + " - " + name (v[static_cast<std::size_t> (i + 1)]),
                             trf ("{0} et {1} sont à plus d'une octave l'un de l'autre. Entre voix supérieures voisines, on garde au plus une octave pour que "
                                  "l'accord sonne lié ; seul l'écart basse - ténor peut être plus grand. Correction : rapprocher les deux voix (monter la plus "
                                  "grave ou descendre la plus aiguë d'une octave), ou changer de position.", capitalised (theVoice (i, count)), theVoice (i + 1, count)));
                }

            // Doubled leading tone in a dominant chord.
            if (! item.chord)
                return;
            std::optional<Chord> next;
            if (k + 1 < static_cast<int> (items.size()))
                next = items[static_cast<std::size_t> (k + 1)].chord;
            const auto res = resolutionOf (*item.chord, next);
            if (! res)
                return;

            std::vector<int> holders;
            for (int i = 0; i < count; ++i)
                if (pc (v[static_cast<std::size_t> (i)]) == res->leadingTone)
                    holders.push_back (i);
            if (holders.size() >= 2)
            {
                std::string who;
                for (std::size_t h = 0; h < holders.size(); ++h)
                    who += (h == 0 ? "" : (h + 1 == holders.size() ? tr (" et ") : ", ")) + voiceName (holders[h], count);
                add (VoiceLeadingRule::doubledLeadingTone, VoiceLeadingSeverity::error, k, false, holders,
                     trf ("sensible {0} : {1}", pcName (res->leadingTone), who),
                     trf ("La sensible ({0}) est doublée ({1}). Elle doit monter vers la tonique ({2}) : si les deux voix la résolvent, elles font des "
                          "octaves parallèles ; si l'une ne la résout pas, la tension reste en l'air. Correction : redoubler plutôt la fondamentale de "
                          "l'accord.", pcName (res->leadingTone), who, pcName (res->target)));
            }
        }

        // -- Between two chords --------------------------------------------------

        /** Where voice i of chord k goes in chord k + 1. */
        int continuation (const std::vector<int>& a, const std::vector<int>& b, int i) const
        {
            if (a.size() == b.size())
                return b[static_cast<std::size_t> (i)];
            if (i == 0)
                return b.front();
            if (i + 1 == static_cast<int> (a.size()))
                return b.back();

            // Inner voice when the voice count changes: the closest note (upwards on ties).
            int best = b.front();
            for (const int note : b)
                if (std::abs (note - a[static_cast<std::size_t> (i)]) <= std::abs (best - a[static_cast<std::size_t> (i)]))
                    best = note;
            return best;
        }

        void checkTransition (int k)
        {
            const auto& first = items[static_cast<std::size_t> (k)];
            const auto& second = items[static_cast<std::size_t> (k + 1)];
            const auto& a = first.notes;
            const auto& b = second.notes;
            if (a.empty() || b.empty())
                return;

            const int count = static_cast<int> (a.size());
            const bool sameCount = a.size() == b.size();
            const int top = count - 1;
            const int topB = static_cast<int> (b.size()) - 1;

            // Pairs of voices followed from one chord to the next.
            std::vector<std::pair<int, int>> pairs;
            if (sameCount)
            {
                for (int i = 0; i < count; ++i)
                    for (int j = i + 1; j < count; ++j)
                        pairs.emplace_back (i, j);
            }
            else if (count >= 2 && topB >= 1)
            {
                pairs.emplace_back (0, top);
            }

            for (const auto& [i, j] : pairs)
            {
                const int a1 = a[static_cast<std::size_t> (i)], b1 = a[static_cast<std::size_t> (j)];
                const int a2 = continuation (a, b, i), b2 = continuation (a, b, j);
                checkPair (k, i, j, count, a1, b1, a2, b2, i == 0 && j == top);
            }

            if (sameCount)
                checkOverlaps (k, a, b);

            // Melodic leaps.
            for (int i = 0; i < count; ++i)
            {
                if (! sameCount && i != 0 && i != top)
                    continue;
                const int from = a[static_cast<std::size_t> (i)], to = continuation (a, b, i);
                const int leap = std::abs (to - from);
                const auto detail = voiceName (i, count) + tr (" : ") + name (from) + " → " + name (to);
                if (leap > divisions)
                    add (VoiceLeadingRule::largeLeap, VoiceLeadingSeverity::warning, k, true, { i }, detail,
                         trf ("{0} saute de plus d'une octave. Un si grand saut casse la ligne mélodique et est difficile à chanter. Correction : choisir "
                              "la même note une octave plus près, ou changer le voicing pour que cette voix bouge par degrés conjoints.", capitalised (theVoice (i, count))));
                else if (leap == tritone && tritone * 2 == divisions)
                    add (VoiceLeadingRule::melodicTritone, VoiceLeadingSeverity::warning, k, true, { i }, detail,
                         trf ("{0} fait un saut de triton (quarte augmentée ou quinte diminuée). Cet intervalle mélodique est dur à chanter et sonne "
                              "instable. Correction : passer par un autre chemin (degré conjoint, tierce, quarte juste) ou confier cette note à une autre "
                              "voix.", capitalised (theVoice (i, count))));
            }

            if (first.chord)
                checkTendencyTones (k, *first.chord, second.chord, a, b);
        }

        void checkPair (int k, int i, int j, int count, int a1, int b1, int a2, int b2, bool outer)
        {
            const int moveLow = a2 - a1, moveHigh = b2 - b1;
            const int before = b1 - a1, after = b2 - a2;
            const auto pairName = voiceName (i, count) + " / " + voiceName (j, count);
            const auto detail = pairName + tr (" : ") + name (a1) + "-" + name (b1) + " → " + name (a2) + "-" + name (b2);
            const auto who = trf ("{0} et {1}", capitalised (theVoice (i, count)), theVoice (j, count));

            const bool bothMove = moveLow != 0 && moveHigh != 0;
            // The same two pitch classes again (an octave jump) is not a new fifth/octave.
            const bool samePitchClasses = pc (a1) == pc (a2) && pc (b1) == pc (b2);
            const bool similar = (moveLow > 0) == (moveHigh > 0);

            if (bothMove && ! samePitchClasses)
            {
                if (isFifth (before) && isFifth (after))
                {
                    if (similar)
                        add (VoiceLeadingRule::parallelFifths, VoiceLeadingSeverity::error, k, true, { i, j }, detail,
                             trf ("{0} vont d'une quinte juste à une autre quinte juste dans le même sens. La quinte fusionne si bien que les deux voix "
                                  "s'entendent comme une seule ligne doublée : elles perdent leur indépendance et le son s'appauvrit. Correction : faire bouger "
                                  "une des deux voix par mouvement contraire ou oblique (note tenue), ou changer la note redoublée.", who));
                    else
                        add (VoiceLeadingRule::contraryFifths, VoiceLeadingSeverity::warning, k, true, { i, j }, detail,
                             trf ("{0} enchaînent deux quintes justes par mouvement contraire. C'est une quinte parallèle déguisée par un changement d'octave : "
                                  "toléré (surtout en fin de phrase), mais à éviter en écriture stricte. Correction : garder une note commune ou changer de "
                                  "redoublement.", who));
                    return;
                }
                if (isOctave (before) && isOctave (after))
                {
                    const bool unison = before == 0 && after == 0;
                    if (similar)
                        add (VoiceLeadingRule::parallelOctaves, VoiceLeadingSeverity::error, k, true, { i, j }, detail,
                             trf ("{0}{1} Les deux voix jouent alors la même mélodie : on n'entend plus qu'une voix de moins, et la note doublée ressort. "
                                  "Correction : faire bouger une des deux voix autrement (mouvement contraire ou oblique) ou redoubler une autre note de "
                                  "l'accord.", who, unison ? tr (" chantent deux unissons de suite en bougeant ensemble.") : tr (" vont d'une octave à une autre octave dans le même sens.")));
                    else
                        add (VoiceLeadingRule::contraryOctaves, VoiceLeadingSeverity::warning, k, true, { i, j }, detail,
                             trf ("{0} enchaînent deux octaves par mouvement contraire : la même ligne doublée, simplement déplacée d'octave. Fréquent à la "
                                  "basse et au soprano dans une cadence finale, à éviter ailleurs. Correction : changer le redoublement de l'un des deux "
                                  "accords.", who));
                    return;
                }
            }

            // Hidden (direct) fifths and octaves: outer voices only.
            if (outer && moveLow != 0 && moveHigh != 0 && similar && std::abs (moveHigh) > wholeTone)
            {
                if (isFifth (after) && ! isFifth (before))
                    add (VoiceLeadingRule::hiddenFifths, VoiceLeadingSeverity::warning, k, true, { i, j }, detail,
                         tr ("La basse et le soprano arrivent sur une quinte juste en allant dans le même sens, le soprano par saut. On entend une quinte "
                             "« directe » (ou cachée) : les voix extrêmes semblent se fondre. Correction : faire arriver le soprano par degré conjoint, ou "
                             "par mouvement contraire."));
                else if (isOctave (after) && ! isOctave (before))
                    add (VoiceLeadingRule::hiddenOctaves, VoiceLeadingSeverity::warning, k, true, { i, j }, detail,
                         tr ("La basse et le soprano arrivent sur une octave en allant dans le même sens, le soprano par saut. C'est une octave « directe "
                             "» (ou cachée) : la mélodie se confond un instant avec la basse. Correction : faire arriver le soprano par degré conjoint, ou "
                             "par mouvement contraire."));
            }
        }

        void checkOverlaps (int k, const std::vector<int>& a, const std::vector<int>& b)
        {
            const int count = static_cast<int> (a.size());
            for (int i = 0; i + 1 < count; ++i)
            {
                const auto lo = static_cast<std::size_t> (i), hi = static_cast<std::size_t> (i + 1);
                const bool upPast = b[lo] > a[hi];
                const bool downPast = b[hi] < a[lo];
                if (! upPast && ! downPast)
                    continue;

                const int mover = upPast ? i : i + 1, other = upPast ? i + 1 : i;
                add (VoiceLeadingRule::voiceOverlap, VoiceLeadingSeverity::warning, k, true, { i, i + 1 },
                     voiceName (mover, count) + tr (" : ") + name (a[static_cast<std::size_t> (mover)]) + " → " + name (b[static_cast<std::size_t> (mover)])
                         + (upPast ? tr (" au-dessus de ") : tr (" sous ")) + name (a[static_cast<std::size_t> (other)]) + " (" + voiceName (other, count) + ")",
                     trf ("{0}{1} que la note que {2} vient de jouer. Les deux lignes se chevauchent (et peuvent se croiser) : l'oreille risque de "
                          "suivre la mauvaise voix. Correction : garder chaque voix entre les notes précédentes de ses voisines, par exemple en "
                          "changeant le renversement ou la disposition de l'accord.", capitalised (theVoice (mover, count)), std::string (upPast ? tr (" monte plus haut") : tr (" descend plus bas")), theVoice (other, count)));
            }
        }

        void checkTendencyTones (int k, const Chord& chord, const std::optional<Chord>& next,
                                 const std::vector<int>& a, const std::vector<int>& b)
        {
            const int count = static_cast<int> (a.size());
            const int top = count - 1;

            // Leading tone of a dominant: up to the tonic.
            if (const auto res = resolutionOf (chord, next))
            {
                const auto fifthOfTarget = res->target.transposed (fifth);
                for (int i = 0; i < count; ++i)
                {
                    const int from = a[static_cast<std::size_t> (i)];
                    if (pc (from) != res->leadingTone)
                        continue;
                    const int to = continuation (a, b, i);
                    if (pc (to) == res->target && to > from && to - from < divisions / 2)
                        continue;

                    const bool inner = i != 0 && i != top;
                    const bool authentic = next && next->root() == res->target;
                    // Tolerated in an inner voice: falling to the fifth of the tonic chord ("sensible frustrée").
                    if (inner && authentic && to < from && pc (to) == fifthOfTarget)
                        continue;

                    add (VoiceLeadingRule::unresolvedLeadingTone, inner ? VoiceLeadingSeverity::warning : VoiceLeadingSeverity::error,
                         k, true, { i },
                         trf ("{0} : {1} → {2} (attendu : {3})", voiceName (i, count), name (from), name (to), pcName (res->target)),
                         trf ("Dans cet accord de dominante, {0} est la sensible : elle est attirée un demi-ton plus haut, vers la tonique {1}. {2} ne la "
                              "résout pas, ce qui laisse la tension en suspens{3} Correction : faire monter cette voix d'un demi-ton sur {4}.", pcName (res->leadingTone), pcName (res->target), capitalised (theVoice (i, count)), inner ? tr (" (toléré dans une voix intérieure seulement si elle descend sur la quinte de l'accord de tonique).")
                                  : tr (" ; dans une voix extrême, cela s'entend nettement."), pcName (res->target)));
                }
            }

            // Seventh of a seventh chord: down by step (unless the next chord keeps it).
            const auto steps = chord.steps();
            if (! isSeventhChord (chord.quality()) || steps.size() < 4)
                return;
            const auto seventh = chord.root().transposed (steps[3]);
            if (next && next->pitchClasses().contains (seventh))
                return;

            for (int i = 0; i < count; ++i)
            {
                const int from = a[static_cast<std::size_t> (i)];
                if (pc (from) != seventh)
                    continue;
                const int to = continuation (a, b, i);
                const int fall = from - to;
                if (fall > 0 && fall <= wholeTone)
                    continue;

                add (VoiceLeadingRule::unresolvedSeventh, VoiceLeadingSeverity::error, k, true, { i },
                     trf ("{0} : {1} → {2} (septième de {3})", voiceName (i, count), name (from), name (to), chord.symbol()),
                     trf ("{0} est la septième de l'accord {1} : c'est une dissonance qui doit se résoudre en descendant d'un degré conjoint. {2}{3} au "
                          "lieu de descendre, et la dissonance n'est pas résolue. Correction : faire descendre cette voix d'un demi-ton ou d'un ton "
                          "vers une note de l'accord suivant.", pcName (seventh), chord.symbol(), capitalised (theVoice (i, count)), fall < 0 ? tr (" monte") : (fall == 0 ? tr (" la répète") : tr (" saute"))));
            }
        }
    };
} // namespace

std::string_view voiceLeadingRuleName (VoiceLeadingRule rule) noexcept
{
    switch (rule)
    {
        case VoiceLeadingRule::parallelFifths:        return tr ("Quintes parallèles");
        case VoiceLeadingRule::parallelOctaves:       return tr ("Octaves parallèles");
        case VoiceLeadingRule::contraryFifths:        return tr ("Quintes par mouvement contraire");
        case VoiceLeadingRule::contraryOctaves:       return tr ("Octaves par mouvement contraire");
        case VoiceLeadingRule::hiddenFifths:          return tr ("Quinte directe");
        case VoiceLeadingRule::hiddenOctaves:         return tr ("Octave directe");
        case VoiceLeadingRule::voiceOverlap:          return tr ("Chevauchement des voix");
        case VoiceLeadingRule::unresolvedLeadingTone: return tr ("Sensible non résolue");
        case VoiceLeadingRule::doubledLeadingTone:    return tr ("Sensible doublée");
        case VoiceLeadingRule::unresolvedSeventh:     return tr ("Septième non résolue");
        case VoiceLeadingRule::wideSpacing:           return tr ("Écart trop grand");
        case VoiceLeadingRule::largeLeap:             return tr ("Saut de plus d'une octave");
        case VoiceLeadingRule::melodicTritone:        return tr ("Triton mélodique");
    }
    return {};
}

std::string voiceName (int index, int count)
{
    if (index == 0)
        return tr ("basse");
    if (index == count - 1)
        return tr ("soprano");
    if (count == 3)
        return tr ("alto");
    if (count == 4)
        return index == 1 ? tr ("ténor") : tr ("alto");
    return trf ("voix {0}", std::to_string (index + 1));
}

std::vector<VoiceLeadingIssue> checkVoiceLeading (const std::vector<VoicedChord>& chords, int divisions,
                                                  const std::optional<Scale>& key)
{
    return Checker (chords, divisions, key).run();
}

} // namespace mbox::theory
