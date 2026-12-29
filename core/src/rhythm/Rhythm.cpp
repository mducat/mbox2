#include <mbox/rhythm/Rhythm.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numeric>

namespace mbox::rhythm
{

//==============================================================================
// Meter
//==============================================================================

std::vector<int> Meter::groups() const
{
    if (! grouping.empty() && std::accumulate (grouping.begin(), grouping.end(), 0) == numerator
        && std::all_of (grouping.begin(), grouping.end(), [] (int g) { return g > 0; }))
        return grouping;

    if (numerator <= 0)
        return {};
    if (isCompound())
        return std::vector<int> (static_cast<std::size_t> (numerator / 3), 3);
    if (denominator <= 4)
        return std::vector<int> (static_cast<std::size_t> (numerator), 1);
    if (numerator <= 3)
        return { numerator };

    // Additive odd meters: 2+2+...+3 (5/8 = 2+3, 7/8 = 2+2+3).
    std::vector<int> g (static_cast<std::size_t> (numerator / 2), 2);
    if (numerator % 2 != 0)
        g.back() = 3;
    return g;
}

std::string Meter::name() const
{
    auto s = std::to_string (numerator) + "/" + std::to_string (denominator);
    const auto g = groups();
    const bool showGroups = ! grouping.empty() || (denominator >= 8 && ! isCompound() && numerator > 3);
    if (showGroups && g.size() > 1)
    {
        s += " (";
        for (std::size_t i = 0; i < g.size(); ++i)
            s += (i > 0 ? "+" : "") + std::to_string (g[i]);
        s += ")";
    }
    return s;
}

namespace
{
    std::vector<int> parseInts (std::string_view text, char separator)
    {
        std::vector<int> values;
        std::size_t pos = 0;
        while (pos <= text.size())
        {
            const auto end = std::min (text.find (separator, pos), text.size());
            auto part = text.substr (pos, end - pos);
            while (! part.empty() && part.front() == ' ') part.remove_prefix (1);
            while (! part.empty() && part.back() == ' ') part.remove_suffix (1);
            int v = 0;
            const auto [ptr, ec] = std::from_chars (part.data(), part.data() + part.size(), v);
            if (part.empty() || ec != std::errc() || ptr != part.data() + part.size())
                return {};
            values.push_back (v);
            pos = end + 1;
        }
        return values;
    }

    bool isPowerOfTwo (int v) noexcept { return v > 0 && (v & (v - 1)) == 0; }
} // namespace

std::optional<Meter> Meter::parse (std::string_view text)
{
    std::vector<int> grouping;
    if (const auto open = text.find ('('); open != std::string_view::npos)
    {
        const auto close = text.find (')', open);
        if (close == std::string_view::npos)
            return std::nullopt;
        grouping = parseInts (text.substr (open + 1, close - open - 1), '+');
        if (grouping.empty())
            return std::nullopt;
        text = text.substr (0, open);
    }

    const auto slash = text.find ('/');
    if (slash == std::string_view::npos)
        return std::nullopt;

    auto top = parseInts (text.substr (0, slash), '+');
    const auto bottom = parseInts (text.substr (slash + 1), '+');
    if (top.empty() || bottom.size() != 1)
        return std::nullopt;

    Meter m;
    m.denominator = bottom[0];
    if (top.size() > 1)
    {
        grouping = top;
        m.numerator = std::accumulate (top.begin(), top.end(), 0);
    }
    else
    {
        m.numerator = top[0];
    }
    if (m.numerator < 1 || m.numerator > 32 || ! isPowerOfTwo (m.denominator) || m.denominator > 32)
        return std::nullopt;
    if (! grouping.empty())
    {
        if (std::accumulate (grouping.begin(), grouping.end(), 0) != m.numerator
            || std::any_of (grouping.begin(), grouping.end(), [] (int g) { return g <= 0; }))
            return std::nullopt;
        m.grouping = grouping;
    }
    return m;
}

const std::vector<Meter>& commonMeters()
{
    static const std::vector<Meter> list {
        { 4, 4, {} },
        { 3, 4, {} },
        { 2, 4, {} },
        { 5, 4, {} },
        { 2, 2, {} },
        { 3, 8, {} },
        { 6, 8, {} },
        { 9, 8, {} },
        { 12, 8, {} },
        { 5, 8, { 2, 3 } },
        { 5, 8, { 3, 2 } },
        { 7, 8, { 2, 2, 3 } },
        { 7, 8, { 3, 2, 2 } },
    };
    return list;
}

std::vector<int> metricalWeights (const Meter& meter, int steps)
{
    std::vector<int> weights (static_cast<std::size_t> (std::max (0, steps)), 0);
    const int num = meter.numerator;
    if (steps <= 0 || num <= 0)
        return weights;

    const auto groups = meter.groups();
    std::vector<int> groupStarts;
    for (int pos = 0; const int g : groups)
    {
        groupStarts.push_back (pos);
        pos += g;
    }
    const bool halfBar = groups.size() >= 2 && groups.size() % 2 == 0
                      && std::all_of (groups.begin(), groups.end(), [&] (int g) { return g == groups.front(); });

    // Subdivisions of the pulse: halves, or thirds when the grid is ternary (12 steps in 4/4...).
    const bool ternary = steps % (3 * num) == 0 && ! isPowerOfTwo (steps / num);
    const std::vector<int> subdivisions = ternary ? std::vector<int> { 3, 6, 12 } : std::vector<int> { 2, 4, 8, 16 };

    for (int i = 0; i < steps; ++i)
    {
        int w = i == 0 ? 1 : 0;
        if ((i * num) % steps == 0)
        {
            const int unit = i * num / steps;
            if (halfBar && unit % (num / 2) == 0)
                ++w;
            if (std::find (groupStarts.begin(), groupStarts.end(), unit) != groupStarts.end())
                ++w;
            ++w; // pulse
        }
        for (const int m : subdivisions)
            if ((i * num * m) % steps == 0)
                ++w;
        weights[static_cast<std::size_t> (i)] = w;
    }
    return weights;
}

//==============================================================================
// Patterns
//==============================================================================

Pattern parsePattern (std::string_view text)
{
    Pattern p;
    for (const char c : text)
    {
        if (c == ' ' || c == '|')
            continue;
        p.push_back (c == 'x' ? Step::hit : (c == 'X' || c == '!') ? Step::accent : Step::rest);
    }
    return p;
}

std::string toString (const Pattern& pattern)
{
    std::string s;
    for (const auto st : pattern)
        s += st == Step::accent ? 'X' : st == Step::hit ? 'x' : '.';
    return s;
}

int countOnsets (const Pattern& pattern)
{
    return static_cast<int> (std::count_if (pattern.begin(), pattern.end(), isOnset));
}

std::vector<int> onsets (const Pattern& pattern)
{
    std::vector<int> o;
    for (std::size_t i = 0; i < pattern.size(); ++i)
        if (isOnset (pattern[i]))
            o.push_back (static_cast<int> (i));
    return o;
}

Pattern rotate (const Pattern& pattern, int by)
{
    const int n = static_cast<int> (pattern.size());
    if (n == 0)
        return pattern;
    Pattern out (pattern.size());
    for (int i = 0; i < n; ++i)
        out[static_cast<std::size_t> (i)] = pattern[static_cast<std::size_t> ((((i + by) % n) + n) % n)];
    return out;
}

Pattern resample (const Pattern& pattern, int steps)
{
    Pattern out (static_cast<std::size_t> (std::max (0, steps)), Step::rest);
    const int n = static_cast<int> (pattern.size());
    if (n == 0 || steps <= 0)
        return out;
    for (int i = 0; i < n; ++i)
    {
        const auto s = pattern[static_cast<std::size_t> (i)];
        if (! isOnset (s))
            continue;
        const int j = static_cast<int> (std::lround (static_cast<double> (i) * steps / n)) % steps;
        auto& dst = out[static_cast<std::size_t> (j)];
        dst = std::max (dst, s);
    }
    return out;
}

std::vector<int> intervals (const Pattern& pattern)
{
    const auto o = onsets (pattern);
    std::vector<int> iv;
    for (std::size_t k = 0; k < o.size(); ++k)
        iv.push_back (k + 1 < o.size() ? o[k + 1] - o[k] : o[0] + static_cast<int> (pattern.size()) - o[k]);
    return iv;
}

std::string intervalString (const Pattern& pattern)
{
    std::string s;
    for (const int v : intervals (pattern))
        s += (s.empty() ? "" : "-") + std::to_string (v);
    return s;
}

//==============================================================================
// Generators
//==============================================================================

Pattern euclidean (int pulses, int steps, int rotation)
{
    steps = std::max (0, steps);
    pulses = std::clamp (pulses, 0, steps);
    Pattern base;
    if (pulses == 0 || pulses == steps)
    {
        base.assign (static_cast<std::size_t> (steps), pulses == 0 ? Step::rest : Step::hit);
    }
    else
    {
        // Bjorklund: pair the remainders with the sequences until one remainder is left.
        std::vector<Pattern> a (static_cast<std::size_t> (pulses), Pattern { Step::hit });
        std::vector<Pattern> b (static_cast<std::size_t> (steps - pulses), Pattern { Step::rest });
        for (bool first = true; first || b.size() > 1; first = false)
        {
            const auto m = std::min (a.size(), b.size());
            std::vector<Pattern> paired, rest;
            for (std::size_t k = 0; k < m; ++k)
            {
                auto seq = a[k];
                seq.insert (seq.end(), b[k].begin(), b[k].end());
                paired.push_back (std::move (seq));
            }
            if (a.size() > m)
                rest.assign (a.begin() + static_cast<std::ptrdiff_t> (m), a.end());
            else
                rest.assign (b.begin() + static_cast<std::ptrdiff_t> (m), b.end());
            a = std::move (paired);
            b = std::move (rest);
        }
        for (const auto* list : { &a, &b })
            for (const auto& seq : *list)
                base.insert (base.end(), seq.begin(), seq.end());
    }
    return rotate (base, -rotation);
}

std::optional<int> euclideanRotation (const Pattern& pattern)
{
    const int n = static_cast<int> (pattern.size());
    const int k = countOnsets (pattern);
    if (n == 0)
        return std::nullopt;
    const auto target = onsets (pattern);
    for (int r = 0; r < n; ++r)
        if (onsets (euclidean (k, n, r)) == target)
            return r;
    return std::nullopt;
}

const std::vector<Timeline>& timelines()
{
    static const Meter fourFour { 4, 4, {} };
    static const std::vector<Timeline> list {
        { "Clave son 3-2",   "x..x..x...x.x...", "Cuba. Tresillo (3) puis deux coups (2) : la clave de la salsa.", fourFour },
        { "Clave son 2-3",   "..x.x...x..x..x.", "La m\xc3\xaame clave commenc\xc3\xa9" "e par sa moiti\xc3\xa9 \xc2\xab 2 \xc2\xbb.", fourFour },
        { "Clave rumba 3-2", "x..x...x..x.x...", "Comme la clave son, mais le 3e coup est retard\xc3\xa9 d'une double croche.", fourFour },
        { "Clave rumba 2-3", "..x.x...x..x...x", "Clave rumba commenc\xc3\xa9" "e par le c\xc3\xb4t\xc3\xa9 \xc2\xab 2 \xc2\xbb.", fourFour },
        { "Bossa nova",      "x..x..x...x..x..", "Br\xc3\xa9sil. La clave son dont le dernier coup est d\xc3\xa9plac\xc3\xa9.", fourFour },
        { "Tresillo",        "x..x..x.",         "3+3+2 croches = E(3,8). Base de la habanera, du reggaeton, de la pop.", fourFour },
        { "Habanera",        "x..xx.x.",         "Tresillo avec un coup sur le 3e temps.", fourFour },
        { "Cinquillo",       "x.xx.xx.",         "Cuba. E(5,8) : 2+1+2+1+2 croches.", fourFour },
        { "Shiko",           "x...x.x...x.x...", "Nigeria. Clave son sans syncope au d\xc3\xa9" "but.", fourFour },
        { "Gahu",            "x..x..x...x...x.", "Ghana (Ewe). Clave son avec un dernier coup tr\xc3\xa8s tardif.", fourFour },
        { "Soukous",         "x..x..x...xx....", "Congo. Le 2e c\xc3\xb4t\xc3\xa9 serre deux coups.", fourFour },
        { "Cloche bemb\xc3\xa9 (12/8)", "x.x.xx.x.x.x", "Afrique de l'Ouest / Cuba : la \xc2\xab cloche standard \xc2\xbb, E(7,12) tourn\xc3\xa9.", Meter { 12, 8, {} } },
    };
    return list;
}

std::string_view recogniseTimeline (const Pattern& pattern)
{
    const int n = static_cast<int> (pattern.size());
    const auto target = onsets (pattern);
    if (target.empty())
        return {};
    for (const auto& t : timelines())
    {
        const auto p = parsePattern (t.pattern);
        const int m = static_cast<int> (p.size());
        if (m == 0 || n % m != 0)
            continue;
        if (onsets (resample (p, n)) == target)
            return t.name;
    }
    return {};
}

//==============================================================================
// Syncopation
//==============================================================================

int syncopation (const Pattern& pattern, const Meter& meter)
{
    const int n = static_cast<int> (pattern.size());
    const auto w = metricalWeights (meter, n);
    const auto o = onsets (pattern);
    int score = 0;
    for (std::size_t k = 0; k < o.size(); ++k)
    {
        const int i = o[k];
        const int next = k + 1 < o.size() ? o[k + 1] : o[0] + n;
        int heaviestRest = -1;
        for (int j = i + 1; j < next; ++j)
            heaviestRest = std::max (heaviestRest, w[static_cast<std::size_t> (j % n)]);
        if (heaviestRest > w[static_cast<std::size_t> (i)])
            score += heaviestRest - w[static_cast<std::size_t> (i)];
    }
    return score;
}

Pattern syncopate (const Pattern& pattern, const Meter& meter, double amount)
{
    const int n = static_cast<int> (pattern.size());
    if (n < 2 || amount <= 0.0)
        return pattern;
    const auto w = metricalWeights (meter, n);

    std::vector<int> candidates;
    for (const int i : onsets (pattern))
    {
        const int prev = (i + n - 1) % n;
        if (! isOnset (pattern[static_cast<std::size_t> (prev)]) && w[static_cast<std::size_t> (prev)] < w[static_cast<std::size_t> (i)])
            candidates.push_back (i);
    }
    // Heaviest first; the downbeat last (anticipating it moves the bar's first hit to the previous bar).
    std::stable_sort (candidates.begin(), candidates.end(), [&] (int a, int b)
    {
        if ((a == 0) != (b == 0))
            return b == 0;
        return w[static_cast<std::size_t> (a)] > w[static_cast<std::size_t> (b)];
    });

    const auto count = static_cast<std::size_t> (std::lround (std::clamp (amount, 0.0, 1.0) * static_cast<double> (candidates.size())));
    Pattern out = pattern;
    for (std::size_t k = 0; k < count; ++k)
    {
        const int i = candidates[k];
        const int prev = (i + n - 1) % n;
        out[static_cast<std::size_t> (prev)] = out[static_cast<std::size_t> (i)];
        out[static_cast<std::size_t> (i)] = Step::rest;
    }
    return out;
}

Pattern offbeats (const Meter& meter, int steps)
{
    Pattern p (static_cast<std::size_t> (std::max (0, steps)), Step::rest);
    const int num = meter.numerator;
    for (int u = 0; u < num && steps > 0; ++u)
        if (((2 * u + 1) * steps) % (2 * num) == 0)
            p[static_cast<std::size_t> ((2 * u + 1) * steps / (2 * num))] = Step::hit;
    return p;
}

//==============================================================================
// Swing
//==============================================================================

double applySwing (double t, SwingUnit unit, double amount) noexcept
{
    const double u = unitQuarterNotes (unit);
    const double a = std::clamp (amount, 0.25, 0.85);
    const double pair = 2.0 * u;
    const double base = std::floor (t / pair) * pair;
    const double p = t - base;
    const double swung = p < u ? p * 2.0 * a : 2.0 * u * a + (p - u) * 2.0 * (1.0 - a);
    return base + swung;
}

//==============================================================================
// Section
//==============================================================================

bool Section::isAudible (int index) const
{
    if (index < 0 || index >= static_cast<int> (voices.size()))
        return false;
    const auto& v = voices[static_cast<std::size_t> (index)];
    const bool anySolo = std::any_of (voices.begin(), voices.end(), [] (const Voice& x) { return x.solo; });
    return ! v.muted && (! anySolo || v.solo);
}

double stepTime (const Section& section, int steps, int step) noexcept
{
    if (steps <= 0)
        return 0.0;
    const double t = static_cast<double> (step) * section.meter.quarterNotes() / steps;
    return std::abs (section.swing - 0.5) < 1.0e-6 ? t : applySwing (t, section.swingUnit, section.swing);
}

std::vector<Hit> barHits (const Section& section)
{
    std::vector<Hit> hits;
    for (int v = 0; v < static_cast<int> (section.voices.size()); ++v)
    {
        if (! section.isAudible (v))
            continue;
        const auto& voice = section.voices[static_cast<std::size_t> (v)];
        for (const int i : onsets (voice.pattern))
        {
            const bool accent = voice.pattern[static_cast<std::size_t> (i)] == Step::accent;
            hits.push_back ({ v, i, stepTime (section, voice.steps(), i), voice.volume * (accent ? 1.0f : 0.7f) });
        }
    }
    std::stable_sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.time < b.time; });
    return hits;
}

std::vector<TimedEvent> realise (const Section& section, double total, const std::vector<ChordSpan>& chords)
{
    std::vector<TimedEvent> events;
    const double bar = section.meter.quarterNotes();
    if (bar <= 0.0 || total <= 0.0)
        return events;

    const auto hits = barHits (section);
    auto chordAt = [&] (double q) -> const ChordSpan*
    {
        for (const auto& c : chords)
            if (q >= c.start - 1.0e-9 && q < c.start + c.length - 1.0e-9)
                return &c;
        return nullptr;
    };

    for (int b = 0; static_cast<double> (b) * bar < total - 1.0e-9; ++b)
        for (const auto& h : hits)
        {
            const double q = b * bar + h.time;
            if (q >= total - 1.0e-9)
                continue;
            const auto& v = section.voices[static_cast<std::size_t> (h.voice)];

            TimedEvent e;
            e.voice = h.voice;
            e.start = q;
            e.velocity = h.velocity;
            if (v.sound.kind == VoiceSound::Kind::drum)
            {
                e.isDrum = true;
                e.drum = v.sound.drum;
                e.length = bar / std::max (1, v.steps());
                events.push_back (std::move (e));
                continue;
            }

            // Until the next hit of the voice (swing included).
            const int n = v.steps();
            int gap = 1;
            while (gap < n && ! isOnset (v.pattern[static_cast<std::size_t> ((h.step + gap) % n)]))
                ++gap;
            const int nextStep = h.step + gap;
            double end = b * bar + (nextStep >= n ? bar + stepTime (section, n, nextStep - n) : stepTime (section, n, nextStep));
            end = std::min (end, total);

            const auto* chord = chordAt (q);
            e.guitar = v.sound.guitar;
            switch (v.sound.kind)
            {
                case VoiceSound::Kind::note:
                    e.notes = { v.sound.note };
                    break;
                case VoiceSound::Kind::chordRoot:
                    if (chord != nullptr)
                        e.notes = { chord->bass };
                    break;
                case VoiceSound::Kind::chord:
                    if (chord != nullptr)
                        e.notes = chord->voicing;
                    break;
                case VoiceSound::Kind::drum:
                    break;
            }
            if (chord != nullptr && v.sound.kind != VoiceSound::Kind::note)
                end = std::min (end, chord->start + chord->length);
            if (e.notes.empty() || end <= q)
                continue;
            std::sort (e.notes.begin(), e.notes.end());
            e.length = end - q;
            events.push_back (std::move (e));
        }

    std::stable_sort (events.begin(), events.end(), [] (const TimedEvent& a, const TimedEvent& c) { return a.start < c.start; });
    return events;
}

namespace
{
    VoiceSound drum (sound::Drum d) { return { VoiceSound::Kind::drum, d, false, 60 }; }
    VoiceSound bass() { return { VoiceSound::Kind::chordRoot, sound::Drum::kick, false, 60 }; }
    VoiceSound comping() { return { VoiceSound::Kind::chord, sound::Drum::kick, false, 60 }; }
} // namespace

const std::vector<Groove>& grooves()
{
    using D = sound::Drum;
    static const Meter fourFour { 4, 4, {} };
    static const std::vector<Groove> list {
        { "Rock", fourFour, 0.5, SwingUnit::sixteenth, {
            { "Grosse caisse", drum (D::kick),      "x.......x.x....." },
            { "Caisse claire", drum (D::snare),     "....X.......X..." },
            { "Charleston",    drum (D::closedHat), "x.x.x.x.x.x.x.x." },
            { "Basse",         bass(),              "x.......x.x....." } } },
        { "House (four on the floor)", fourFour, 0.5, SwingUnit::sixteenth, {
            { "Grosse caisse",  drum (D::kick),      "X...X...X...X..." },
            { "Clap",           drum (D::clap),      "....x.......x..." },
            { "Charleston",     drum (D::openHat),   "..x...x...x...x." },
            { "Shaker",         drum (D::shaker),    "xxxxxxxxxxxxxxxx" } } },
        { "Funk", fourFour, 0.56, SwingUnit::sixteenth, {
            { "Grosse caisse", drum (D::kick),      "X......x..x....." },
            { "Caisse claire", drum (D::snare),     "....X..x.x..X..x" },
            { "Charleston",    drum (D::closedHat), "XxxxXxxxXxxxXxxx" },
            { "Accords",       comping(),           "...x..x....x..x." } } },
        { "Swing jazz", fourFour, 2.0 / 3.0, SwingUnit::eighth, {
            { "Ride",          drum (D::openHat),   "x...X.x.x...X.x." },
            { "Charleston",    drum (D::closedHat), "....x.......x..." },
            { "Grosse caisse", drum (D::kick),      "x...x...x...x..." },
            { "Walking bass",  bass(),              "x...x...x...x..." } } },
        { "Bossa nova", fourFour, 0.5, SwingUnit::sixteenth, {
            { "Surdo",   drum (D::kick),   "x..xx..xx..xx..x" },
            { "Rimshot", drum (D::rim),    "x..x..x...x..x.." },
            { "Shaker",  drum (D::shaker), "X.x.X.x.X.x.X.x." },
            { "Accords", comping(),        "x..x..x...x..x.." } } },
        { "Son cubain", fourFour, 0.5, SwingUnit::sixteenth, {
            { "Clave",         drum (D::clave),   "x..x..x...x.x..." },
            { "Cloche",        drum (D::cowbell), "X.x.X.x.X.x.X.x." },
            { "Conga",         drum (D::conga),   "....x.......x.x." },
            { "Basse tumbao",  bass(),            "......x.....x..." } } },
        { "Bemb\xc3\xa9 (12/8)", Meter { 12, 8, {} }, 0.5, SwingUnit::sixteenth, {
            { "Cloche",        drum (D::cowbell), "x.x.xx.x.x.x" },
            { "Grosse caisse", drum (D::kick),    "x..x..x..x.." },
            { "Conga",         drum (D::conga),   "..x..x..x.xx" },
            { "Shaker",        drum (D::shaker),  "xxxxxxxxxxxx" } } },
        { "Polyrythmie 3 contre 4", fourFour, 0.5, SwingUnit::sixteenth, {
            { "4 (grosse caisse)", drum (D::kick),    "x...x...x...x..." },
            { "3 (cloche)",        drum (D::cowbell), "x...x...x..." },
            { "Pulsation",         drum (D::shaker),  "xxxxxxxxxxxx" } } },
        // The first bar of Ravel's two-bar ostinato: eighth notes and triplets of sixteenths.
        { "Bol\xc3\xa9ro", Meter { 3, 4, {} }, 0.5, SwingUnit::sixteenth, {
            { "Caisse claire", drum (D::snare), "X..xxxx..xxxx..x.." } } },
    };
    return list;
}

Section fromGroove (const Groove& groove, double tempo)
{
    Section s;
    s.meter = groove.meter;
    s.tempo = tempo;
    s.swing = groove.swing;
    s.swingUnit = groove.swingUnit;
    for (const auto& l : groove.lines)
    {
        Voice v;
        v.name = std::string (l.name);
        v.sound = l.sound;
        v.pattern = parsePattern (l.pattern);
        s.voices.push_back (std::move (v));
    }
    return s;
}

Voice makeVoice (const Meter& meter, VoiceSound sound, std::string name)
{
    Voice v;
    v.name = std::move (name);
    v.sound = sound;
    v.pattern.assign (static_cast<std::size_t> (std::clamp (meter.defaultSteps(), Section::kMinSteps, Section::kMaxSteps)), Step::rest);
    return v;
}

Section defaultSection()
{
    using D = sound::Drum;
    Section s;
    auto add = [&] (D d, std::string_view pattern)
    {
        auto v = makeVoice (s.meter, drum (d), std::string (sound::drumName (d)));
        v.pattern = parsePattern (pattern);
        s.voices.push_back (std::move (v));
    };
    add (D::kick,      "x.......x.......");
    add (D::snare,     "....x.......x...");
    add (D::closedHat, "x.x.x.x.x.x.x.x.");
    add (D::clave,     "x..x..x...x.x...");
    return s;
}

Section withMeter (Section section, const Meter& meter)
{
    const double ratio = meter.quarterNotes() / std::max (0.125, section.meter.quarterNotes());
    for (auto& v : section.voices)
    {
        const int steps = std::clamp (static_cast<int> (std::lround (v.steps() * ratio)), Section::kMinSteps, Section::kMaxSteps);
        v.pattern.resize (static_cast<std::size_t> (steps), Step::rest);
    }
    section.meter = meter;
    return section;
}

} // namespace mbox::rhythm
