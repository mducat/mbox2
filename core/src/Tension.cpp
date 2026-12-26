#include "mbox/theory/Tension.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mbox::theory
{

namespace
{
    std::string keyNameFr (const Key& k)
    {
        return trf (k.mode == Mode::Major ? "{0} majeur" : "{0} mineur", std::string (k.tonic.name (k.prefersFlats())));
    }

    // Steps between two key signatures on the circle of fifths (+ half a step when the mode differs).
    double keyDistance (const Key& a, const Key& b)
    {
        const auto signature = [] (const Key& k)
        {
            const auto t = k.tonic.convertedTo (kDefaultDivisions);
            return k.mode == Mode::Major ? t : t.transposed (3);
        };
        const double d = std::abs (fifths::distance (signature (a), signature (b)));
        return d + (a.mode != b.mode ? 0.5 : 0.0);
    }

    bool hasInterval (const Chord& chord, int semitones)
    {
        const auto steps = chord.quality().stepsIn (kDefaultDivisions);
        return std::find (steps.begin(), steps.end(), semitones) != steps.end();
    }

    int inversionOf (const Chord& chord, const std::vector<int>& notes)
    {
        if (notes.empty())
            return 0;
        const auto bass = PitchClass::fromNote (notes.front(), chord.divisions());
        const auto steps = chord.steps();
        for (std::size_t i = 0; i < steps.size(); ++i)
            if (chord.root().transposed (steps[i]) == bass)
                return static_cast<int> (i);
        return 0;
    }

    FunctionalAnalysis analyse (const std::vector<PlayedChord>& chords, const Key& home)
    {
        std::vector<AnalysisChord> input;
        input.reserve (chords.size());
        for (const auto& c : chords)
        {
            AnalysisChord a { c.chord, std::nullopt };
            if (! c.notes.empty())
                a.bass = PitchClass::fromNote (c.notes.front(), c.chord.divisions());
            input.push_back (a);
        }
        return analyseFunctions (input, home);
    }

    ChordTension measure (const ChordFunction& function, const std::vector<int>& notes, const Tuning& tuning,
                          const Key& home, const TensionSettings& settings)
    {
        ChordTension t;
        t.roughness = voicedRoughness (notes, tuning, settings.timbre);
        t.sensory   = analysis::sensoryDissonance (t.roughness, settings.timbre);
        t.tonal     = tonalTension (function, home, &t.tonalReason);
        const double w = std::clamp (settings.sensoryWeight, 0.0, 1.0);
        t.total     = w * t.sensory + (1.0 - w) * t.tonal;
        t.key       = function.key;
        t.function  = function.function();
        t.explained = function.explained;
        return t;
    }

    double rankScore (double harmonic, double fit, bool hasTarget)
    {
        return hasTarget ? 0.35 * harmonic + 0.65 * fit : harmonic;
    }
} // namespace

double tonalTension (const ChordFunction& cf, const Key& home, std::string* why)
{
    const auto& r = cf.roman;
    std::vector<std::string> reasons;
    double t = 0.0;

    if (! cf.explained)
    {
        t = 0.7;
        reasons.push_back (tr ("accord étranger à la tonalité"));
    }
    else
    {
        // Function, and the degree within it.
        switch (r.function)
        {
            case HarmonicFunction::Tonic:
                t = r.degree == 0 ? 0.05 : (r.degree == 5 ? 0.25 : 0.3);
                reasons.push_back (r.degree == 0 ? tr ("tonique") : tr ("fonction de tonique"));
                break;
            case HarmonicFunction::Subdominant:
                t = r.degree == 1 ? 0.4 : 0.35;
                reasons.push_back (tr ("sous-dominante"));
                break;
            case HarmonicFunction::Dominant:
                t = r.degree == 6 ? 0.65 : 0.6;
                reasons.push_back (tr ("dominante"));
                break;
        }

        switch (r.origin)
        {
            case ChordOrigin::Diatonic:  break;
            case ChordOrigin::Secondary: t += 0.12; reasons.push_back (tr ("dominante secondaire")); break;
            case ChordOrigin::Borrowed:  t += 0.1;  reasons.push_back (tr ("emprunt au mode homonyme")); break;
            case ChordOrigin::Chromatic: t += 0.2;  reasons.push_back (tr ("accord chromatique")); break;
            case ChordOrigin::Cadential: t = 0.55;  reasons.back() = tr ("quarte et sixte de cadence"); break;
        }
    }

    if (r.size() >= 4)
    {
        const bool diminishedSeventh = hasInterval (r.chord, 3) && hasInterval (r.chord, 6) && hasInterval (r.chord, 9);
        const bool dominantType = hasInterval (r.chord, 4) && hasInterval (r.chord, 10);
        t += diminishedSeventh ? 0.15 : (dominantType ? 0.12 : 0.08);
        reasons.push_back (diminishedSeventh ? tr ("septième diminuée") : tr ("septième"));
    }

    if (r.origin != ChordOrigin::Cadential && r.inversion > 0)
    {
        t += r.inversion == 1 ? 0.04 : (r.inversion == 2 ? 0.1 : 0.08);
        reasons.push_back (r.inversion == 2 ? tr ("second renversement") : tr ("renversé"));
    }

    if (const double d = keyDistance (cf.key, home); d > 0.0)
    {
        t += std::min (0.25, 0.06 * d);
        reasons.push_back (trf ("en {0}, loin de {1}", keyNameFr (cf.key), keyNameFr (home)));
    }

    if (why != nullptr)
    {
        why->clear();
        for (std::size_t i = 0; i < reasons.size(); ++i)
            *why += (i == 0 ? "" : ", ") + reasons[i];
    }
    return std::clamp (t, 0.0, 1.0);
}

double voicedRoughness (const std::vector<int>& notes, const Tuning& tuning, analysis::Timbre timbre)
{
    std::vector<double> hz;
    hz.reserve (notes.size());
    for (const auto n : notes)
        hz.push_back (tuning.frequencyOf (n));
    return analysis::chordRoughness (hz, timbre);
}

std::vector<ChordTension> progressionTension (const std::vector<PlayedChord>& chords, const Tuning& tuning,
                                              const Key& home, const TensionSettings& settings)
{
    std::vector<ChordTension> result;
    if (chords.empty())
        return result;

    const auto analysis = analyse (chords, home);
    result.reserve (chords.size());
    for (std::size_t i = 0; i < chords.size(); ++i)
        result.push_back (measure (analysis.chords[i], chords[i].notes, tuning, home, settings));
    return result;
}

// -- Curve ---------------------------------------------------------------------------

double TensionCurve::at (double beat) const noexcept
{
    if (values.empty())
        return 0.0;
    const double x = std::clamp (beat, 0.0, static_cast<double> (values.size() - 1));
    const auto i = static_cast<std::size_t> (std::floor (x));
    const auto j = std::min (i + 1, values.size() - 1);
    const double f = x - static_cast<double> (i);
    return values[i] * (1.0 - f) + values[j] * f;
}

double TensionCurve::over (double startBeat, double lengthBeats) const noexcept
{
    if (values.empty())
        return 0.0;
    // A chord is heard as a whole: average the curve over its duration (sampled every half beat).
    const int samples = std::max (1, static_cast<int> (std::round (lengthBeats * 2.0)));
    double sum = 0.0;
    for (int k = 0; k < samples; ++k)
        sum += at (startBeat + (k + 0.5) * lengthBeats / samples);
    return sum / samples;
}

const char* curveShapeName (CurveShape shape) noexcept
{
    switch (shape)
    {
        case CurveShape::arc:   return "Arc";
        case CurveShape::rise:  return tr ("Montée");
        case CurveShape::fall:  return tr ("Détente");
        case CurveShape::waves: return tr ("Deux vagues");
    }
    return "";
}

TensionCurve makeCurve (CurveShape shape, int beats)
{
    TensionCurve curve;
    if (beats <= 0)
        return curve;

    const double low = 0.15, high = 0.8;
    // Rises from `low` to `high` at `peak` (0..1), then falls back to `end`.
    const auto arc = [&] (double x, double peak, double end)
    {
        const auto smooth = [] (double u) { return 0.5 - 0.5 * std::cos (std::numbers::pi * std::clamp (u, 0.0, 1.0)); };
        return x <= peak ? low + (high - low) * smooth (x / peak)
                         : high + (end - high) * smooth ((x - peak) / (1.0 - peak));
    };

    curve.values.resize (static_cast<std::size_t> (beats));
    for (int b = 0; b < beats; ++b)
    {
        const double x = beats == 1 ? 0.0 : static_cast<double> (b) / (beats - 1);
        double v = 0.0;
        switch (shape)
        {
            case CurveShape::arc:   v = arc (x, 2.0 / 3.0, 0.1); break;
            case CurveShape::rise:  v = low + (high - low) * x; break;
            case CurveShape::fall:  v = high + (0.1 - high) * x; break;
            case CurveShape::waves: v = x < 0.5 ? arc (x * 2.0, 0.6, 0.3) : arc ((x - 0.5) * 2.0, 0.65, 0.1) + (x < 0.5 ? 0.0 : 0.05); break;
        }
        curve.values[static_cast<std::size_t> (b)] = std::clamp (v, 0.0, 1.0);
    }
    return curve;
}

double tensionFit (double tension, double target) noexcept
{
    return std::clamp (1.0 - std::abs (tension - target) / 0.35, 0.0, 1.0);
}

// -- Suggestions ----------------------------------------------------------------------

std::vector<TensionSuggestion> suggestForTension (const TensionRequest& request)
{
    const int n = request.tuning.divisions();
    const int size = static_cast<int> (request.chords.size());
    const int after = std::clamp (request.after, -1, size - 1);

    SuggestionRequest s;
    s.home = request.home;
    s.after = after;
    s.maxSuggestions = std::max (request.maxSuggestions, 30); // a wider pool to re-rank
    for (const auto& c : request.chords)
    {
        s.chords.push_back (c.chord);
        s.inversions.push_back (inversionOf (c.chord, c.notes));
    }
    auto pool = suggestNextChords (s);

    // To follow a curve the usual continuations are not enough (after V7 there
    // are three or four): every chord of the local key joins the pool, below
    // the idiomatic ones, so a tense or calm colour can be reached when asked.
    if (request.target)
    {
        HarmonyOptions options;
        options.cadentialSixFour = false;
        const auto& local = pool.context.localKey;
        for (const auto& rc : chordsInKey (local, options))
        {
            const auto symbol = rc.symbol();
            const bool known = std::any_of (pool.suggestions.begin(), pool.suggestions.end(),
                                            [&] (const ChordSuggestion& c) { return c.symbol == symbol; });
            const bool current = after >= 0 && rc.chord == request.chords[static_cast<std::size_t> (after)].chord;
            if (known || current)
                continue;

            ChordSuggestion c { rc.chord, rc.inversion, local, rc.numeral(), symbol, rc.numeral(),
                                SuggestionKind::Functional, tr ("Couleur de la tonalité"),
                                trf ("Accord de {0} choisi pour sa tension, proche de la courbe voulue.", keyNameFr (local)),
                                rc.origin == ChordOrigin::Diatonic ? 0.2 : 0.12, std::nullopt };
            switch (rc.origin)
            {
                case ChordOrigin::Secondary: c.kind = SuggestionKind::SecondaryDominant; c.label = tr ("Dominante secondaire"); break;
                case ChordOrigin::Borrowed:  c.kind = SuggestionKind::Borrowed;          c.label = tr ("Emprunt"); break;
                case ChordOrigin::Chromatic: c.kind = SuggestionKind::Chromatic;         c.label = tr ("Accord chromatique"); break;
                default: break;
            }
            if (! (local == request.home))
                c.homeNumeral = rc.numeral() + " (" + keyNameFr (local) + ")";
            pool.suggestions.push_back (std::move (c));
        }
    }

    const std::vector<int> previous = after >= 0 ? request.chords[static_cast<std::size_t> (after)].notes : std::vector<int>();
    std::vector<TensionSuggestion> result;
    auto context = request.chords;
    for (const auto& suggestion : pool.suggestions)
    {
        const Chord chord (suggestion.chord.root().convertedTo (n), suggestion.chord.quality());
        TensionSuggestion t { suggestion, voiceAfter (chord, suggestion.bass(), previous), {}, 0.0, 0.0 };

        // Measured in context: the key analysis of the progression with this chord inserted.
        context.insert (context.begin() + (after + 1), PlayedChord { chord, t.notes });
        const auto analysis = analyse (context, request.home);
        t.tension = measure (analysis.chords[static_cast<std::size_t> (after + 1)], t.notes, request.tuning, request.home, request.settings);
        context.erase (context.begin() + (after + 1));

        t.fit = request.target ? tensionFit (t.tension.total, *request.target) : 0.0;
        t.score = rankScore (suggestion.score, t.fit, request.target.has_value());
        result.push_back (std::move (t));
    }

    std::stable_sort (result.begin(), result.end(), [] (const TensionSuggestion& a, const TensionSuggestion& b) { return a.score > b.score; });
    if (static_cast<int> (result.size()) > request.maxSuggestions)
        result.erase (result.begin() + std::max (0, request.maxSuggestions), result.end());
    return result;
}

std::vector<TensionSuggestion> completeAlongCurve (const TensionRequest& request, const TensionCurve& curve,
                                                   double startBeat, int beatsPerChord)
{
    beatsPerChord = std::clamp (beatsPerChord, 1, 8);
    if (curve.empty() || startBeat >= curve.beats())
        return {};
    const int count = std::min (16, static_cast<int> (std::ceil ((curve.beats() - startBeat) / beatsPerChord)));

    struct Path
    {
        std::vector<TensionSuggestion> chords;
        double score = 0.0;
    };
    constexpr std::size_t kBeam = 6;
    constexpr int kBranches = 6;

    std::vector<Path> beam { Path {} };
    for (int step = 0; step < count; ++step)
    {
        const double start = startBeat + step * beatsPerChord;
        const bool last = step == count - 1;
        std::vector<Path> next;
        for (const auto& path : beam)
        {
            TensionRequest r = request;
            for (const auto& c : path.chords)
                r.chords.push_back ({ Chord (c.suggestion.chord.root().convertedTo (request.tuning.divisions()), c.suggestion.chord.quality()), c.notes });
            r.after = static_cast<int> (r.chords.size()) - 1;
            r.target = curve.over (start, std::min<double> (beatsPerChord, curve.beats() - start));
            r.maxSuggestions = kBranches + (last ? 6 : 0);

            for (auto& candidate : suggestForTension (r))
            {
                double gain = candidate.score;
                // Ending: home tonic in root position.
                if (last)
                {
                    const bool homeTonic = candidate.suggestion.chord.root().convertedTo (kDefaultDivisions) == request.home.tonic.convertedTo (kDefaultDivisions)
                                        && candidate.suggestion.inversion == 0 && candidate.tension.key == request.home;
                    gain += homeTonic ? 1.0 : 0.0;
                }
                // Drifting away from home costs more and more towards the end (the piece must come back).
                if (! (candidate.tension.key == request.home))
                {
                    const double progress = static_cast<double> (step + 1) / count;
                    gain -= 0.4 * progress * progress;
                }
                // Do not stay on the same chord.
                const auto& previous = path.chords.empty() ? (request.chords.empty() ? std::optional<Chord>() : std::optional<Chord> (request.chords.back().chord))
                                                           : std::optional<Chord> (path.chords.back().suggestion.chord);
                if (previous && previous->root().convertedTo (kDefaultDivisions) == candidate.suggestion.chord.root().convertedTo (kDefaultDivisions)
                    && previous->quality().symbol == candidate.suggestion.chord.quality().symbol)
                    gain -= 0.5;

                Path p = path;
                p.chords.push_back (std::move (candidate));
                p.score += gain;
                next.push_back (std::move (p));
            }
        }
        if (next.empty())
            break;
        std::stable_sort (next.begin(), next.end(), [] (const Path& a, const Path& b) { return a.score > b.score; });
        if (next.size() > kBeam)
            next.erase (next.begin() + kBeam, next.end());
        beam = std::move (next);
    }
    return beam.front().chords;
}

} // namespace mbox::theory
