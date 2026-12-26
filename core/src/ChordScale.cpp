#include "mbox/theory/ChordScale.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/Modes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace mbox::theory
{

namespace
{
    double centsOf (int steps, int divisions)
    {
        return 1200.0 * static_cast<double> (((steps % divisions) + divisions) % divisions) / divisions;
    }

    /** Nearest 12-TET semitone of an interval of `steps` (0..11). */
    int semitoneOf (int steps, int divisions)
    {
        return static_cast<int> (std::lround (centsOf (steps, divisions) / 100.0)) % 12;
    }

    /** What the chord is made of, read at the nearest semitones. */
    struct ChordShape
    {
        std::array<bool, 12> has {};
        bool minorThird() const { return has[3] && ! has[4]; }
        bool majorThird() const { return has[4]; }
    };

    ChordShape shapeOf (const Chord& chord)
    {
        ChordShape s;
        for (const int step : chord.steps())
            s.has[static_cast<std::size_t> (semitoneOf (step, chord.divisions()))] = true;
        return s;
    }

    enum class Family { Major, Minor, Dominant, HalfDiminished, Diminished, Augmented, Suspended };

    Family familyOf (const ChordShape& s)
    {
        if (s.majorThird() && s.has[10])
            return Family::Dominant;
        if (s.majorThird())
            return s.has[8] && ! s.has[7] ? Family::Augmented : Family::Major;
        if (s.has[3])
        {
            if (s.has[6] && ! s.has[7])
                return s.has[10] ? Family::HalfDiminished : Family::Diminished;
            return Family::Minor;
        }
        return Family::Suspended;
    }

    bool isDominantChord (const ChordShape& s) { return s.majorThird() && s.has[10]; }

    /** Usual scales of each chord family: how natural the choice is, and what it brings. */
    struct Usual
    {
        Family family;
        const ScaleType* type;
        double prior;
        const char* hint;
    };

    const std::vector<Usual>& usualScales()
    {
        static const std::vector<Usual> table {
            { Family::Major, &scales::major, 1.0, "la gamme de l'accord ; la 4 frotte contre la tierce" },
            { Family::Major, &scales::lydian, 0.85, "#11 au lieu de la 4 : rien ne frotte, couleur lumineuse" },
            { Family::Major, &scales::majorPentatonic, 0.45, "sans 4 ni 7 : aucune note à éviter" },
            { Family::Major, &scales::mixolydian, 0.35, "b7 bluesy sur un accord majeur" },
            { Family::Major, &scales::majorBlues, 0.3, "la blue note b3 glisse vers la tierce" },
            { Family::Major, &scales::lydianAugmented, 0.3, "#5 et #11 : pour le maj7(#5)" },
            { Family::Major, &scales::harmonicMajor, 0.2, "b6 : le iv mineur en filigrane" },

            { Family::Minor, &scales::dorian, 1.0, "6 majeure : le mineur lumineux du jazz modal" },
            { Family::Minor, &scales::naturalMinor, 0.8, "b6 sombre, à ne pas tenir sur la quinte" },
            { Family::Minor, &scales::phrygian, 0.5, "b2 : couleur sombre, espagnole" },
            { Family::Minor, &scales::melodicMinor, 0.55, "6 et 7 majeures : pour m6 et m(maj7)" },
            { Family::Minor, &scales::minorPentatonic, 0.45, "sans 2 ni 6 : aucune note à éviter" },
            { Family::Minor, &scales::harmonicMinor, 0.45, "sensible et b6 : mineur classique" },
            { Family::Minor, &scales::blues, 0.3, "la blue note b5" },
            { Family::Minor, &scales::dorianSharp4, 0.2, "#4 : couleur d'Europe de l'Est" },

            { Family::Dominant, &scales::mixolydian, 1.0, "la gamme de la dominante ; la 11 frotte contre la tierce" },
            { Family::Dominant, &scales::lydianDominant, 0.75, "#11 : aucune note à éviter, couleur de la substitution tritonique" },
            { Family::Dominant, &scales::altered, 0.6, "toutes les tensions altérées (b9 #9 #11 b13) : tension maximale avant la résolution" },
            { Family::Dominant, &scales::phrygianDominant, 0.6, "b9 et b13 : la dominante d'une tonalité mineure" },
            { Family::Dominant, &scales::diminishedHalfWhole, 0.55, "symétrique : b9, #9, #11 et 13 naturelle" },
            { Family::Dominant, &scales::mixolydianFlat6, 0.45, "b13 : une dominante qui annonce le mineur" },
            { Family::Dominant, &scales::wholeTone, 0.35, "par tons : pour le 7(#5)" },
            { Family::Dominant, &scales::blues, 0.3, "la blue note #9 sur la dominante" },
            { Family::Dominant, &scales::majorPentatonic, 0.25, "sans 11 : aucune note à éviter" },

            { Family::HalfDiminished, &scales::locrian, 1.0, "la b2 frotte contre la fondamentale" },
            { Family::HalfDiminished, &scales::locrianNatural2, 0.85, "neuvième juste : rien ne frotte" },
            { Family::HalfDiminished, &scales::locrianNatural6, 0.4, "6 majeure : mode II du mineur harmonique" },

            { Family::Diminished, &scales::diminishedWholeHalf, 1.0, "ton / demi-ton : une tension un ton au-dessus de chaque note de l'accord" },
            { Family::Diminished, &scales::superLocrian, 0.6, "mode VII du mineur harmonique : le dim7 sur la sensible" },
            { Family::Diminished, &scales::locrian, 0.3, "le mode du vii° dans le majeur" },

            { Family::Augmented, &scales::wholeTone, 1.0, "par tons : la gamme de l'accord augmenté" },
            { Family::Augmented, &scales::lydianAugmented, 0.8, "#5 et #11, avec la septième majeure" },
            { Family::Augmented, &scales::augmentedScale, 0.5, "deux accords augmentés imbriqués" },
            { Family::Augmented, &scales::ionianAugmented, 0.4, "#5 avec la 4 juste" },

            { Family::Suspended, &scales::mixolydian, 1.0, "le 7sus4 : la 4 remplace la tierce" },
            { Family::Suspended, &scales::suspendedPentatonic, 0.6, "ni tierce majeure ni mineure, ouverte" },
            { Family::Suspended, &scales::dorian, 0.5, "couleur mineure par-dessus la suspension" },
            { Family::Suspended, &scales::major, 0.4, "couleur majeure par-dessus la suspension" },
        };
        return table;
    }

    const Usual* usualFor (Family family, const ScaleType& type)
    {
        for (const auto& u : usualScales())
            if (u.family == family && u.type == &type)
                return &u;
        return nullptr;
    }

    bool isNative (const ScaleType& type, int divisions)
    {
        return type.divisions != kDefaultDivisions && type.divisions == divisions;
    }

    std::string lowerFirst (std::string s)
    {
        if (! s.empty() && s[0] >= 'A' && s[0] <= 'Z')
            s[0] = static_cast<char> (s[0] - 'A' + 'a');
        return s;
    }

    /** "Altéré (super-locrien)" -> "altéré"; Major and Natural Minor read as modes: "ionien", "éolien". */
    std::string shortLabel (const ScaleType& type, bool asMode)
    {
        if (asMode && &type == &scales::major)
            return tr ("ionien");
        if (asMode && &type == &scales::naturalMinor)
            return tr ("éolien");
        auto label = type.displayName();
        if (const auto paren = label.find (" ("); paren != std::string::npos)
            label.erase (paren);
        return lowerFirst (label);
    }

    std::string romanNumber (int n)
    {
        static const char* const numerals[] { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" };
        return n >= 1 && n <= 12 ? numerals[n - 1] : std::to_string (n);
    }

    /** The tonic spelled as in the scale (Bb, not A#: one letter per degree, fewest accidentals). */
    std::string tonicName (const Scale& scale)
    {
        const auto names = modes::noteNames (scale);
        return names.empty() ? modes::noteName (scale.tonic()) : names.front();
    }

    std::string keyName (const Key& key, int divisions)
    {
        const bool major = key.mode == Mode::Major;
        return trf (major ? "{0} majeur" : "{0} mineur", tonicName (Scale (key.tonic.convertedTo (divisions), major ? scales::major : scales::naturalMinor)));
    }

    std::string scaleName (const Scale& scale, bool asMode)
    {
        return tonicName (scale) + " " + shortLabel (scale.type(), asMode);
    }

    /** "mode V de Do majeur" for a mode of a built-in scale; empty for the parent itself or symmetric scales. */
    std::string sourceOf (const Scale& scale)
    {
        const auto& type = scale.type();
        const auto& parent = scales::parentOf (type);
        if (&parent == &type)
            return {};
        const int n = scale.divisions();
        const auto parentSteps = parent.stepsIn (n);
        for (int r = 1; r < parent.size(); ++r)
            if (&scales::modeOf (parent, r) == &type)
            {
                const Scale parentScale (scale.tonic().transposed (-parentSteps[static_cast<std::size_t> (r)]), parent);
                return trf ("mode {0} de {1}", romanNumber (r + 1), scaleName (parentScale, false));
            }
        return {};
    }

    /**
        Label of a note `steps` above the chord root. Chord tones read as chord
        degrees (1, b3, 5, b7, bb7...), other notes as tensions (9, #11, b13...).
    */
    std::string noteLabel (int steps, int divisions, bool chordTone, int scaleIndex, int scaleSize, const ChordShape& shape)
    {
        const int semi = semitoneOf (steps, divisions);
        int degree = -1;
        if (chordTone)
        {
            static constexpr std::array<int, 12> chordDegree { 0, 1, 1, 2, 2, 3, 4, 4, 4, 5, 6, 6 };
            degree = chordDegree[static_cast<std::size_t> (semi)];
            if (semi == 9 && shape.has[3] && shape.has[6] && ! shape.has[7])
                degree = 6; // bb7 of the diminished seventh
            if (semi == 6 && shape.has[7])
                degree = 3; // #4 next to a perfect fifth
        }
        else if (scaleSize == 7)
            degree = scaleIndex;

        const auto label = modes::intervalLabel (steps, divisions, degree);
        if (chordTone)
            return label;

        // Tension names: 2 -> 9, 4 -> 11, 6 -> 13, and the altered tensions of a dominant.
        const auto firstDigit = label.find_first_of ("0123456789");
        if (firstDigit == std::string::npos)
            return label;
        auto lastDigit = label.find_first_not_of ("0123456789", firstDigit);
        if (lastDigit == std::string::npos)
            lastDigit = label.size();
        const std::string accidental = label.substr (0, firstDigit);
        const std::string suffix = label.substr (lastDigit);
        const int d = std::stoi (label.substr (firstDigit, lastDigit - firstDigit));

        std::string acc = accidental;
        int number = d;
        if (d == 2 || d == 4 || d == 6)
            number = d + 7;
        else if (d == 3 && accidental == "b" && shape.majorThird())
            acc = "#", number = 9;
        else if (d == 5 && accidental == "b")
            acc = "#", number = 11;
        else if (d == 5 && accidental == "#")
            acc = "b", number = 13;
        return acc + std::to_string (number) + suffix;
    }

    const char* chordToneName (int semi)
    {
        switch (semi)
        {
            case 0:  return tr ("la fondamentale");
            case 3: case 4: return tr ("la tierce");
            case 6: case 7: case 8: return tr ("la quinte");
            case 9: case 10: case 11: return tr ("la septième");
            default: return tr ("une note de l'accord");
        }
    }

    struct Reference
    {
        Scale scale;
        double penalty = 0.0; // added when this reading of the context is the one used
    };

    std::vector<Reference> referencesOf (const ChordScaleContext& context, int divisions)
    {
        std::vector<Reference> refs { { contextScale (context, divisions), 0.0 } };
        // A minor key also lends its harmonic and melodic forms (raised 6 and 7).
        if (! context.target && context.origin != ChordOrigin::Borrowed && context.key.mode == Mode::Minor)
        {
            const auto tonic = context.key.tonic.convertedTo (divisions);
            refs.push_back ({ Scale (tonic, scales::harmonicMinor), 0.35 });
            refs.push_back ({ Scale (tonic, scales::melodicMinor), 0.45 });
        }
        return refs;
    }

    /** The degree of `pc` in the key's natural scale, or -1. */
    int degreeIn (const Key& key, PitchClass pc12)
    {
        const auto scale = key.scale();
        for (int d = 0; d < 7; ++d)
            if (scale.degree (d) == pc12)
                return d;
        return -1;
    }

    /** The chord a dominant-type chord points to (its resolution), read in the key. */
    std::optional<Chord> impliedTarget (const Chord& chord, const ChordShape& shape, const Key& key)
    {
        const int n = chord.divisions();
        const auto root12 = chord.root().convertedTo (kDefaultDivisions);
        const bool leadingTone = ! shape.majorThird() && shape.has[3] && shape.has[6];
        const auto target12 = root12.transposed (leadingTone ? 1 : 5);
        bool minor = false;
        if (const int d = degreeIn (key, target12); d >= 0)
        {
            const auto third = key.scale().degree (d + 2);
            minor = target12.intervalTo (third) == 3;
        }
        return Chord (target12.convertedTo (n), minor ? chords::minor : chords::major);
    }
} // namespace

// ---------------------------------------------------------------------------
int ChordScale::avoidCount() const noexcept
{
    return static_cast<int> (std::count_if (notes.begin(), notes.end(), [] (const ChordScaleNote& n) { return n.role == ChordScaleRole::Avoid; }));
}

std::string ChordScale::avoidLabels() const
{
    std::string s;
    for (const auto& n : notes)
        if (n.role == ChordScaleRole::Avoid)
            s += (s.empty() ? "" : ", ") + n.label;
    return s;
}

std::string ChordScale::tensionLabels() const
{
    std::string s;
    for (const auto& n : notes)
        if (n.role == ChordScaleRole::Tension)
            s += (s.empty() ? "" : ", ") + n.label;
    return s;
}

// ---------------------------------------------------------------------------
Scale contextScale (const ChordScaleContext& context, int divisions)
{
    if (context.target)
    {
        const auto root = context.target->root().convertedTo (divisions);
        const bool minor = shapeOf (*context.target).minorThird();
        return Scale (root, minor ? scales::harmonicMinor : scales::major);
    }
    const auto tonic = context.key.tonic.convertedTo (divisions);
    const bool major = context.key.mode == Mode::Major;
    if (context.origin == ChordOrigin::Borrowed)
        return Scale (tonic, major ? scales::naturalMinor : scales::major);
    return Scale (tonic, major ? scales::major : scales::naturalMinor);
}

std::vector<ChordScale> chordScales (const Chord& chord, const ChordScaleContext& context, int maxScales)
{
    const int n = chord.divisions();
    const auto root = chord.root();
    const auto chordSet = chord.pitchClasses();
    const auto shape = shapeOf (chord);
    const auto family = familyOf (shape);
    const bool dominant = isDominantChord (shape);
    const auto refs = referencesOf (context, n);

    PitchClassSet melody = PitchClassSet::withDivisions (n);
    for (const auto& m : context.melody)
        melody.insert (m.convertedTo (n));

    // How strongly the context counts: a chord no key explains is free to colour.
    // A dominant on its way to its target may colour more freely (altered tensions).
    const double contextWeight = context.target ? 0.7 : context.explained ? 1.2 : 0.4;
    const bool resolvingDominant = dominant && context.target.has_value();
    const bool towardsMinor = resolvingDominant && shapeOf (*context.target).minorThird();

    struct Candidate
    {
        ChordScale scale;
        PitchClassSet set;
        double raw = 0.0;
    };
    std::vector<Candidate> candidates;

    for (const auto* type : scales::availableIn (n))
    {
        if (type == &scales::chromatic)
            continue;
        const Scale scale (root, *type);
        const auto set = scale.pitchClasses();
        // Every chord tone, except the fifth of a dominant seventh (left out for the altered / whole-tone scales).
        bool holdsChord = true, omitsFifth = false;
        for (const auto pc : chordSet.toVector())
            if (! set.contains (pc))
            {
                if (dominant && semitoneOf (root.intervalTo (pc), n) == 7)
                    omitsFifth = true;
                else
                    holdsChord = false;
            }
        if (! holdsChord)
            continue;

        const auto* usual = usualFor (family, *type);
        double prior = usual ? usual->prior : 0.0;
        if (isNative (*type, n))
            prior = std::max (prior, 0.35);
        else if (! usual)
            prior = type->size() == 7 ? 0.0 : -0.3;
        if (resolvingDominant && type == &scales::altered)
            prior += 0.35;
        if (resolvingDominant && type == &scales::diminishedHalfWhole)
            prior += 0.15;
        if (towardsMinor && type == &scales::phrygianDominant)
            prior += 0.3;
        if (towardsMinor && type == &scales::mixolydianFlat6)
            prior += 0.1;

        ChordScale cs { scale, scaleName (scale, true), sourceOf (scale), {}, {}, 0.0, 0, 0, omitsFifth };

        // Notes outside the context, read with its best form (natural / harmonic / melodic minor).
        const auto steps = scale.steps();
        int bestOutside = 1000;
        double refPenalty = 0.0;
        const Scale* usedRef = &refs.front().scale;
        for (const auto& ref : refs)
        {
            const auto refSet = ref.scale.pitchClasses();
            int outside = 0;
            for (const int s : steps)
            {
                const auto pc = root.transposed (s);
                if (! chordSet.contains (pc) && ! refSet.contains (pc))
                    ++outside;
            }
            if (outside + ref.penalty < bestOutside + refPenalty)
                bestOutside = outside, refPenalty = ref.penalty, usedRef = &ref.scale;
        }
        cs.outsideCount = bestOutside;
        const auto refSet = usedRef->pitchClasses();

        const auto characteristic = modes::characteristicDegrees (scale);
        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            ChordScaleNote note;
            note.steps = steps[i];
            note.pitch = root.transposed (steps[i]);
            const bool tone = chordSet.contains (note.pitch);
            note.role = tone ? ChordScaleRole::ChordTone : ChordScaleRole::Tension;
            note.label = noteLabel (steps[i], n, tone, static_cast<int> (i), static_cast<int> (steps.size()), shape);
            note.characteristic = std::find (characteristic.begin(), characteristic.end(), static_cast<int> (i)) != characteristic.end();
            note.outsideKey = ! tone && ! refSet.contains (note.pitch);
            note.inMelody = melody.contains (note.pitch);

            if (! tone)
            {
                // A half step above a chord tone (b9 and b13 of a dominant excepted).
                for (const int c : chord.steps())
                {
                    const double above = centsOf (steps[i] - c, n);
                    if (above <= 40.0 || above >= 150.0)
                        continue;
                    const int chordSemi = semitoneOf (c, n);
                    if (dominant && (chordSemi == 0 || chordSemi == 7))
                        continue;
                    note.role = ChordScaleRole::Avoid;
                    note.avoidReason = trf ("demi-ton au-dessus de {0}", chordToneName (chordSemi));
                    break;
                }
            }
            cs.notes.push_back (std::move (note));
        }

        for (const auto pc : melody.toVector())
            if (! set.contains (pc))
                ++cs.melodyMisses;

        const double raw = prior
                         - contextWeight * (bestOutside + refPenalty)
                         - 0.25 * cs.avoidCount()
                         - 3.0 * cs.melodyMisses
                         - (type->size() < 7 ? 0.15 : 0.0)
                         - (omitsFifth ? 0.3 : 0.0);

        // Why: the fit with the context, then what the scale brings.
        std::string reason;
        if (bestOutside == 0)
            reason = trf ("Tout dans {0}", scaleName (*usedRef, false));
        else
        {
            std::string outsideNames;
            for (const auto& note : cs.notes)
                if (note.outsideKey)
                    outsideNames += (outsideNames.empty() ? "" : ", ") + note.label;
            reason = trf ("{0} hors de {1}", outsideNames, scaleName (*usedRef, false));
        }
        reason += " : ";
        reason += usual ? tr (std::string_view (usual->hint)) : type->displayDescription();
        if (omitsFifth)
            reason += tr (" (sans la quinte de l'accord)");
        if (cs.melodyMisses > 0)
            reason += tr (" (ne contient pas toute la mélodie)");
        cs.reason = std::move (reason);

        candidates.push_back ({ std::move (cs), set, raw });
    }

    std::stable_sort (candidates.begin(), candidates.end(), [] (const Candidate& a, const Candidate& b) { return a.raw > b.raw; });

    std::vector<ChordScale> out;
    std::vector<PitchClassSet> seen;
    const double best = candidates.empty() ? 0.0 : candidates.front().raw;
    for (auto& c : candidates)
    {
        if (static_cast<int> (out.size()) >= maxScales)
            break;
        if (std::find (seen.begin(), seen.end(), c.set) != seen.end())
            continue;
        seen.push_back (c.set);
        c.scale.score = std::clamp (1.0 + (c.raw - best) / 3.0, 0.05, 1.0);
        out.push_back (std::move (c.scale));
    }
    return out;
}

std::vector<ChordScaleChoice> progressionChordScales (const ChordScaleRequest& request)
{
    std::vector<ChordScaleChoice> out;
    if (request.chords.empty())
        return out;

    std::vector<AnalysisChord> input;
    for (std::size_t i = 0; i < request.chords.size(); ++i)
    {
        const auto& c = request.chords[i];
        AnalysisChord a { Chord (c.root().convertedTo (kDefaultDivisions), c.quality()), std::nullopt };
        if (i < request.basses.size() && request.basses[i])
            a.bass = request.basses[i]->convertedTo (kDefaultDivisions);
        input.push_back (a);
    }
    const auto analysis = analyseFunctions (input, request.home);

    for (std::size_t i = 0; i < request.chords.size(); ++i)
    {
        const auto& chord = request.chords[i];
        const int n = chord.divisions();
        const auto& f = analysis.chords[i];
        const auto shape = shapeOf (chord);

        ChordScaleChoice choice;
        auto& ctx = choice.context;
        ctx.key = f.key;
        ctx.origin = f.origin();
        ctx.explained = f.explained;
        ctx.numeral = f.numeral;
        if (i < request.melody.size())
            ctx.melody = request.melody[i];

        // Dominant-type chords: the chord they resolve to (the next one when it is there).
        const bool dominantType = f.isDominantType() || isDominantChord (shape)
                               || (shape.has[3] && shape.has[6] && shape.has[9]); // dim7
        bool tritoneSub = false;
        if (dominantType)
        {
            const std::optional<Chord> next = i + 1 < request.chords.size() ? std::optional (request.chords[i + 1]) : std::nullopt;
            const auto rootTo = [&] (const Chord& c) { return chord.root().convertedTo (kDefaultDivisions).intervalTo (c.root().convertedTo (kDefaultDivisions)); };
            const bool leadingTone = ! shape.majorThird();
            if (next && rootTo (*next) == (leadingTone ? 1 : 5))
                ctx.target = next;
            else if (next && isDominantChord (shape) && rootTo (*next) == 11)
                tritoneSub = true; // subV7: a half step above its target
            else if (f.isDominantType())
                ctx.target = impliedTarget (chord, shape, f.key);
        }
        if (tritoneSub)
            ctx.explained = false; // free colour: Lydian dominant comes first

        choice.scales = chordScales (chord, ctx, request.maxScales);
        if (tritoneSub)
        {
            // The tritone substitution's own colour: Lydian dominant (= the altered scale of the V it replaces).
            auto it = std::find_if (choice.scales.begin(), choice.scales.end(), [] (const ChordScale& s) { return &s.scale.type() == &scales::lydianDominant; });
            if (it != choice.scales.end() && it != choice.scales.begin())
            {
                auto lyd = std::move (*it);
                choice.scales.erase (it);
                lyd.reason = tr ("Substitution tritonique : #11 et 9, les notes de l'altéré du V qu'il remplace");
                lyd.score = 1.0;
                choice.scales.insert (choice.scales.begin(), std::move (lyd));
            }
        }

        const auto reference = contextScale (ctx, n);
        choice.referenceLabel = scaleName (reference, false);
        const std::string numeral = f.numeral.empty() ? chord.symbol() : f.numeral;
        if (tritoneSub)
            choice.contextLabel = trf ("subV7 → {0}", request.chords[i + 1].symbol());
        else if (ctx.target)
            choice.contextLabel = numeral + " \xe2\x86\x92 " + ctx.target->symbol();
        else if (ctx.origin == ChordOrigin::Borrowed)
            choice.contextLabel = trf ("{0} emprunté à {1}", numeral, keyName (f.key.parallel(), n));
        else if (! f.explained)
            choice.contextLabel = trf ("{0} (chromatique en {1})", numeral, keyName (f.key, n));
        else
            choice.contextLabel = trf ("{0} de {1}", numeral, keyName (f.key, n));
        out.push_back (std::move (choice));
    }
    return out;
}

} // namespace mbox::theory
