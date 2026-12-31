#include "mbox/theory/FamousProgressions.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>

namespace mbox::theory
{

namespace
{
    std::size_t at (int i) noexcept { return static_cast<std::size_t> (i); }

    // ---- What a chord is worth for the recognition --------------------------

    enum class Third { Major, Minor, Diminished, Open };

    struct Sound
    {
        int root = 0; // 12-TET
        Third third = Third::Open;
        bool majorSeventh = false, minorSeventh = false;
    };

    Sound soundOf (const Chord& chord)
    {
        Sound s;
        s.root = chord.root().convertedTo (kDefaultDivisions).value();
        bool m3 = false, M3 = false, b5 = false, P5 = false;
        for (const int step : chord.steps())
            switch (mod12 (edo::convert (step, chord.divisions(), kDefaultDivisions)))
            {
                case 3:  m3 = true; break;
                case 4:  M3 = true; break;
                case 6:  b5 = true; break;
                case 7:  P5 = true; break;
                case 10: s.minorSeventh = true; break;
                case 11: s.majorSeventh = true; break;
                default: break;
            }
        s.third = M3 ? Third::Major : ! m3 ? Third::Open : (b5 && ! P5) ? Third::Diminished : Third::Minor;
        return s;
    }

    /** Chords in a row on the same root and third count as one (C C7: a C that becomes a dominant). */
    bool merges (const Sound& a, const Sound& b) noexcept { return a.root == b.root && a.third == b.third; }

    /** `played` can stand for the `wanted` chord of a progression, `shift` semitones higher. */
    bool fits (const Sound& wanted, const Sound& played, int shift) noexcept
    {
        if (mod12 (wanted.root + shift) != played.root)
            return false;
        if (played.third == Third::Open) // power chords and sus chords
            return wanted.third != Third::Diminished;
        if (wanted.third != played.third)
            return false;
        if (wanted.third == Third::Major)
        {
            const bool wantsMajor = wanted.majorSeventh && ! wanted.minorSeventh;
            const bool wantsMinor = wanted.minorSeventh && ! wanted.majorSeventh;
            if ((wantsMajor && played.minorSeventh && ! played.majorSeventh)
                || (wantsMinor && played.majorSeventh && ! played.minorSeventh))
                return false;
        }
        return true;
    }

    /** Chords in a row that merge. */
    struct Event
    {
        Sound sound;
        int first = 0, last = 0; // chord indices
    };

    std::vector<Event> eventsOf (const std::vector<Sound>& sounds)
    {
        std::vector<Event> events;
        for (int i = 0; i < static_cast<int> (sounds.size()); ++i)
        {
            const auto& s = sounds[at (i)];
            if (! events.empty() && merges (events.back().sound, s))
            {
                events.back().last = i;
                events.back().sound.majorSeventh |= s.majorSeventh;
                events.back().sound.minorSeventh |= s.minorSeventh;
            }
            else
                events.push_back ({ s, i, i });
        }
        return events;
    }

    /** One way of playing a progression of the library. */
    struct Pattern
    {
        std::vector<Sound> sounds; // one per chord
        std::vector<int> ends;     // end of each chord, in ticks
        std::vector<Event> events;

        int length() const noexcept { return ends.empty() ? 0 : ends.back(); }
    };

    ParsedProgression parseBars (std::string_view text, const TimeSignature& meter)
    {
        auto parsed = parseChordProgression (text, meter, NoteNaming::English);
        for (auto& e : parsed.chords)
            if (e.ticks <= 0)
                e.ticks = meter.barTicks();
        return parsed;
    }

    Pattern patternOf (std::string_view text, const TimeSignature& meter)
    {
        Pattern p;
        int t = 0;
        for (const auto& e : parseBars (text, meter).chords)
        {
            p.sounds.push_back (soundOf (e.symbol.chordIn (kDefaultDivisions)));
            p.ends.push_back (t += e.ticks);
        }
        p.events = eventsOf (p.sounds);
        return p;
    }

    int homeTonic (Mode mode) noexcept { return mode == Mode::Major ? 0 : 9; } // the library is written in C major and A minor

    // ---- Recognition ----------------------------------------------------------

    struct Hit
    {
        int progression = 0;                // index in the library
        int shift = 0;                      // semitones above the library's key
        int firstEvent = 0, lastEvent = 0;  // of the piece
        int startTick = 0, endTick = 0;
        int repeats = 1, edits = 0;
        double score = 1.0;                 // forms: share of the time that fits

        int numEvents() const noexcept { return lastEvent - firstEvent + 1; }
    };

    struct Piece
    {
        std::vector<Sound> sounds;
        std::vector<int> starts; // of each chord, plus the end
        std::vector<Event> events;
        std::vector<int> eventOf; // event of each chord

        int end() const noexcept { return starts.back(); }

        /** Chord sounding at a tick (0 <= tick < end). */
        int chordAt (int tick) const
        {
            return static_cast<int> (std::upper_bound (starts.begin(), starts.end(), tick) - starts.begin()) - 1;
        }
    };

    /** Reads pattern events from `p` on at piece events from `i` on; returns the last event read and the edits left, if it works. */
    std::optional<std::pair<int, int>> follow (const std::vector<Event>& pattern, const std::vector<Event>& piece,
                                               int p, int i, int shift, int edits)
    {
        const int numEvents = static_cast<int> (piece.size()), last = static_cast<int> (pattern.size()) - 1;
        if (i >= numEvents)
            return std::nullopt;
        if (fits (pattern[at (p)].sound, piece[at (i)].sound, shift))
        {
            if (p == last)
                return std::pair (i, edits);
            if (auto r = follow (pattern, piece, p + 1, i + 1, shift, edits))
                return r;
        }
        if (edits == 0 || p == 0)
            return std::nullopt;
        if (p < last) // another chord in its place
            if (auto r = follow (pattern, piece, p + 1, i + 1, shift, edits - 1))
                return r;
        return follow (pattern, piece, p, i + 1, shift, edits - 1); // a chord added before it
    }

    /** Chords that may differ: none in a short progression, where they are the whole identity. */
    int allowedEdits (const Pattern& p) noexcept { return p.events.size() >= 10 ? 2 : p.events.size() >= 6 ? 1 : 0; }

    /** Hits of a progression recognised by the order of its chords, repeats joined. */
    void findSequences (std::vector<Hit>& hits, int index, const std::vector<Pattern>& patterns, const Piece& piece, int minRepeats)
    {
        const int numEvents = static_cast<int> (piece.events.size());
        std::vector<Hit> found;

        // Exact readings first: one with a chord changed must not start a chord too early and hide them.
        for (const bool withEdits : { false, true })
            for (const auto& pattern : patterns)
            {
                const int edits = withEdits ? allowedEdits (pattern) : 0;
                if (withEdits && edits == 0)
                    continue;
                for (int i = 0; i < numEvents; ++i)
                {
                    const int shift = mod12 (piece.events[at (i)].sound.root - pattern.events.front().sound.root);
                    const auto r = follow (pattern.events, piece.events, 0, i, shift, edits);
                    if (! r)
                        continue;
                    // The last chord may be the first one of the next time.
                    const bool taken = std::any_of (found.begin(), found.end(), [&] (const Hit& h)
                                                    { return i < h.lastEvent && r->first > h.firstEvent && h.shift == shift; });
                    if (taken)
                        continue;
                    Hit h;
                    h.progression = index;
                    h.shift = shift;
                    h.firstEvent = i;
                    h.lastEvent = r->first;
                    h.edits = edits - r->second;
                    found.push_back (h);
                }
            }

        std::sort (found.begin(), found.end(), [] (const Hit& a, const Hit& b)
                   { return a.shift != b.shift ? a.shift < b.shift : a.firstEvent < b.firstEvent; });
        std::vector<Hit> joined;
        for (const auto& h : found)
        {
            // An altered reading is weighed on its own against the other progressions, not carried by the exact ones.
            if (! joined.empty() && joined.back().shift == h.shift && (joined.back().edits > 0) == (h.edits > 0)
                && (h.firstEvent == joined.back().lastEvent + 1 || h.firstEvent == joined.back().lastEvent))
            {
                joined.back().lastEvent = h.lastEvent;
                joined.back().edits += h.edits;
                ++joined.back().repeats;
            }
            else
                joined.push_back (h);
        }
        for (auto& h : joined)
            if (h.repeats >= minRepeats)
            {
                h.startTick = piece.starts[at (piece.events[at (h.firstEvent)].first)];
                h.endTick = piece.starts[at (piece.events[at (h.lastEvent)].last + 1)];
                hits.push_back (h);
            }
    }

    constexpr double kFormThreshold = 0.75;

    /** Share of the time during which the piece, from `start`, plays the pattern stretched by num / den; 0 if a main chord is missing. */
    double formScore (const Pattern& pattern, const Piece& piece, int start, int shift, int num, int den)
    {
        int fitting = 0;
        std::map<int, std::pair<int, int>> byRoot; // root -> fitting, total
        int t = 0;
        for (std::size_t k = 0; k < pattern.sounds.size(); ++k)
        {
            const int from = start + t * num / den, to = start + pattern.ends[k] * num / den;
            t = pattern.ends[k];
            int good = 0;
            for (int x = from; x < to && x < piece.end();)
            {
                const int chord = piece.chordAt (x);
                const int until = std::min (to, piece.starts[at (chord + 1)]);
                if (fits (pattern.sounds[k], piece.sounds[at (chord)], shift))
                    good += until - x;
                x = until;
            }
            fitting += good;
            auto& root = byRoot[pattern.sounds[k].root];
            root.first += good;
            root.second += to - from;
        }
        const int total = pattern.length() * num / den;
        for (const auto& [root, share] : byRoot)
            if (share.second * 8 >= total && share.first * 2 < share.second) // a chord that lasts an eighth of the form
                return 0.0;
        return total > 0 ? static_cast<double> (fitting) / total : 0.0;
    }

    void findForms (std::vector<Hit>& hits, int index, const std::vector<Pattern>& patterns, const Piece& piece, int barTicks)
    {
        std::vector<int> starts (piece.starts.begin(), piece.starts.end() - 1);
        for (int t = 0; t < piece.end(); t += barTicks)
            starts.push_back (t);
        std::sort (starts.begin(), starts.end());
        starts.erase (std::unique (starts.begin(), starts.end()), starts.end());

        std::vector<Hit> found;
        for (const auto& pattern : patterns)
            for (const auto& [num, den] : { std::pair (1, 1), std::pair (1, 2), std::pair (2, 1) }) // written twice as fast or slow
            {
                const int length = pattern.length() * num / den;
                for (const int start : starts)
                {
                    // The end of the last bar may be missing.
                    if (length <= 0 || start + length - barTicks >= piece.end())
                        break;
                    const int shift = mod12 (piece.sounds[at (piece.chordAt (start))].root - pattern.sounds.front().root);
                    const double score = formScore (pattern, piece, start, shift, num, den);
                    if (score < kFormThreshold)
                        continue;
                    Hit h;
                    h.progression = index;
                    h.shift = shift;
                    h.startTick = start;
                    h.endTick = std::min (piece.end(), start + length);
                    h.firstEvent = piece.eventOf[at (piece.chordAt (start))];
                    h.lastEvent = piece.eventOf[at (piece.chordAt (h.endTick - 1))];
                    h.edits = score > 0.999 ? 0 : 1;
                    h.score = score;
                    found.push_back (h);
                }
            }
        hits.insert (hits.end(), found.begin(), found.end());
    }

    bool overlaps (const Hit& a, const Hit& b) noexcept { return a.startTick < b.endTick && b.startTick < a.endTick; }

    /** Position on the line of fifths of a 12-TET note (C = 0, G = 1, F = -1), -5..6. */
    int fifthsOf (int pitchClass) noexcept
    {
        const int p = mod12 (pitchClass * 7);
        return p > 6 ? p - 12 : p;
    }

    /** The same from a name ("C#" = 7, "Db" = -5), and the length of the name in `length`. */
    int fifthsOfName (std::string_view name, std::size_t& length) noexcept
    {
        static constexpr int letters[] { 3, 5, 0, 2, 4, -1, 1 }; // A..G
        int f = letters[name[0] - 'A'];
        for (length = 1; length < name.size() && (name[length] == '#' || name[length] == 'b'); ++length)
            f += name[length] == '#' ? 7 : -7;
        return f;
    }
} // namespace

const char* familyName (ProgressionFamily family) noexcept
{
    switch (family)
    {
        case ProgressionFamily::Jazz:        return tr ("Jazz");
        case ProgressionFamily::Blues:       return tr ("Blues");
        case ProgressionFamily::Pop:         return tr ("Pop et rock");
        case ProgressionFamily::Traditional: return tr ("Baroque et traditions");
    }
    return "";
}

const std::vector<FamousProgression>& famousProgressions()
{
    using F = ProgressionFamily;
    constexpr auto M = Mode::Major, m = Mode::Minor;

    static const std::vector<FamousProgression> library {
        // ---- Jazz ----
        { "ii-V-I", "II – V – I", F::Jazz, M, "ii7 – V7 – Imaj7",
          "| Dm7 | G7 | Cmaj7 | % |",
          "La cadence de base du jazz : préparation, dominante, repos, par quintes descendantes.",
          "Autumn Leaves, Tune Up", {} },
        { "ii-V-i", "II – V – I mineur", F::Jazz, m, "iiø7 – V7 – i7",
          "| Bm7b5 | E7 | Am7 | % |",
          "La même cadence vers un accord mineur : le ii est demi-diminué.",
          "Blue Bossa, Autumn Leaves", {} },
        { "anatole", "Anatole", F::Jazz, M, "I – vi7 – ii7 – V7",
          "| Cmaj7 Am7 | Dm7 G7 |",
          "Le tour d'harmonie qui ramène sans cesse à la tonique. Le vi devient souvent VI7, dominante du ii.",
          "I Got Rhythm, Blue Moon",
          { "| C A7 | Dm7 G7 |", "| Em7 Am7 | Dm7 G7 |", "| Em7 A7 | Dm7 G7 |" } },
        { "backdoor", "Backdoor", F::Jazz, M, "iv7 – bVII7 – Imaj7",
          "| Fm7 | Bb7 | Cmaj7 | % |",
          "La tonique abordée par « la porte de derrière » : un ii – V emprunté au mineur, une tierce mineure trop haut.",
          "Lady Bird, Just Friends", {} },
        { "lady-bird", "Turnaround de Tadd Dameron", F::Jazz, M, "Imaj7 – bIIImaj7 – bVImaj7 – bIImaj7",
          "| Cmaj7 Ebmaj7 | Abmaj7 Dbmaj7 |",
          "Un anatole dont les trois derniers accords sont remplacés par leur substitut tritonique.",
          "Lady Bird",
          { "| C Eb | Ab Db |", "| C Eb7 | Ab Db7 |", "| C Eb7 | Ab7 Db7 |" } },
        { "a-train", "I – II7 – ii – V", F::Jazz, M, "I – II7 – ii7 – V7 – I",
          "| C6 | % | D7 | % | Dm7 | G7 | C6 | % |",
          "Le II7 fait attendre le V, puis redevient mineur ; en bossa, le V est souvent remplacé par bII7.",
          "Take the \"A\" Train, Garota de Ipanema",
          { "| C | % | D7 | % | Dm7 | Db7 | C | % |" } },
        { "circle", "Cycle des quintes diatonique", F::Jazz, m, "i – iv – VII – III – VI – iiø – V – i",
          "| Am7 | Dm7 | G7 | Cmaj7 | Fmaj7 | Bm7b5 | E7 | Am7 |",
          "Chaque fondamentale descend d'une quinte en restant dans la gamme, du mineur à son relatif majeur et retour.",
          "Autumn Leaves, Fly Me to the Moon, I Will Survive",
          { "| Dm7 | G7 | Cmaj7 | Fmaj7 | Bm7b5 | E7 | Am7 |" } },
        { "ragtime", "Chaîne de dominantes", F::Jazz, M, "III7 – VI7 – II7 – V7",
          "| E7 | % | A7 | % | D7 | % | G7 | % |",
          "Chaque septième de dominante mène à la suivante. C'est le pont des rhythm changes.",
          "I Got Rhythm (pont), Sweet Georgia Brown", {} },
        { "coltrane", "Coltrane changes", F::Jazz, M, "I – bIII7 – bVI – VII7 – III – V7 – I",
          "| Cmaj7 Eb7 | Abmaj7 B7 | Emaj7 G7 | Cmaj7 |",
          "L'octave divisée en trois tierces majeures, chaque nouvelle tonique précédée de sa dominante.",
          "Giant Steps, Countdown",
          { "| Cmaj7 Eb7 | Abmaj7 B7 | Emaj7 |" } },
        { "rhythm-changes", "Rhythm changes", F::Jazz, M, "AABA : anatoles, pont III7 – VI7 – II7 – V7",
          "| C6 A7 | Dm7 G7 | Em7 A7 | Dm7 G7 | C6 C7 | F6 F#dim7 | C6 G7 | C6 G7 |"
          "| C6 A7 | Dm7 G7 | Em7 A7 | Dm7 G7 | C6 C7 | F6 F#dim7 | C6 G7 | C6 |"
          "| E7 | % | A7 | % | D7 | % | G7 | % |"
          "| C6 A7 | Dm7 G7 | Em7 A7 | Dm7 G7 | C6 C7 | F6 F#dim7 | C6 G7 | C6 |",
          "La grille de 32 mesures de Gershwin, devenue avec le blues la forme la plus jouée du be-bop.",
          "I Got Rhythm, Oleo, Anthropology",
          { "| C Am7 | Dm7 G7 | C Am7 | Dm7 G7 | C C7 | F Fm | C G7 | C G7 |"
            "| C Am7 | Dm7 G7 | C Am7 | Dm7 G7 | C C7 | F Fm | C G7 | C |"
            "| E7 | % | A7 | % | D7 | % | G7 | % |"
            "| C Am7 | Dm7 G7 | C Am7 | Dm7 G7 | C C7 | F Fm | C G7 | C |",
            "| C A7 | Dm7 G7 | Em7 A7 | Dm7 G7 | Gm7 C7 | F7 Bb7 | Em7 A7 | Dm7 G7 |"
            "| C A7 | Dm7 G7 | Em7 A7 | Dm7 G7 | Gm7 C7 | F7 Bb7 | Dm7 G7 | C |"
            "| E7 | % | A7 | % | D7 | % | G7 | % |"
            "| C A7 | Dm7 G7 | Em7 A7 | Dm7 G7 | Gm7 C7 | F7 Bb7 | Dm7 G7 | C |" },
          true },
        { "so-what", "Modal AABA", F::Jazz, m, "i7 (16 mes.) – bii7 (8) – i7 (8)",
          "| Am7 | % | % | % | % | % | % | % | % | % | % | % | % | % | % | % |"
          "| Bbm7 | % | % | % | % | % | % | % | Am7 | % | % | % | % | % | % | % |",
          "Un seul accord dorien pendant toute la section A, le même un demi-ton plus haut dans le pont.",
          "So What, Impressions", {}, true },

        // ---- Blues ----
        { "blues", "Blues de 12 mesures", F::Blues, M, "I7 ×4 – IV7 ×2 – I7 ×2 – V7 – IV7 – I7 – V7",
          "| C7 | % | % | % | F7 | % | C7 | % | G7 | F7 | C7 | G7 |",
          "La grille de base : trois phrases de quatre mesures, avec un accord de septième sur chaque degré.",
          "Johnny B. Goode, Sweet Home Chicago",
          { "| C7 | % | % | % | F7 | % | C7 | % | G7 | F7 | C7 | % |", "| C7 | % | % | % | F7 | % | C7 | % | G7 | % | C7 | % |" }, true },
        { "blues-quick", "Blues « quick change »", F::Blues, M, "I7 – IV7 – I7 ×2 – IV7 ×2 – I7 ×2 – V7 – IV7 – I7 – V7",
          "| C7 | F7 | C7 | % | F7 | % | C7 | % | G7 | F7 | C7 | G7 |",
          "La même grille, avec un aller-retour au IV dès la deuxième mesure.",
          "",
          { "| C7 | F7 | C7 | % | F7 | % | C7 | % | G7 | F7 | C7 | % |" }, true },
        { "blues-jazz", "Blues jazz", F::Blues, M, "I7 – IV7 – I7 – v7 I7 – IV7 – #iv° – I7 – VI7 – ii7 – V7 – I7 VI7 – ii7 V7",
          "| C7 | F7 | C7 | Gm7 C7 | F7 | F#dim7 | C7 | A7 | Dm7 | G7 | C7 A7 | Dm7 G7 |",
          "Le blues des boppers : diminué de passage, ii – V à la place de V – IV, et anatole pour finir.",
          "Billie's Bounce, Now's the Time",
          { "| C7 | F7 | C7 | % | F7 | % | C7 | A7 | Dm7 | G7 | C7 | G7 |",
            "| C7 | F7 | C7 | % | F7 | F#dim7 | C7 | Em7 A7 | Dm7 | G7 | C7 A7 | Dm7 G7 |" }, true },
        { "blues-bird", "Blues de Charlie Parker", F::Blues, M, "Imaj7 – ii – V en cascade – IV7 – … – ii7 – V7",
          "| Cmaj7 | Bm7b5 E7 | Am7 D7 | Gm7 C7 | F7 | Fm7 Bb7 | Em7 A7 | Ebm7 Ab7 | Dm7 | G7 | Cmaj7 A7 | Dm7 G7 |",
          "Des ii – V qui descendent jusqu'au IV, puis par demi-tons jusqu'au ii.",
          "Blues for Alice", {}, true },
        { "blues-minor", "Blues mineur", F::Blues, m, "i7 ×4 – iv7 ×2 – i7 ×2 – VI7 – V7 – i7 ×2",
          "| Am7 | % | % | % | Dm7 | % | Am7 | % | F7 | E7 | Am7 | % |",
          "La tonique et la sous-dominante sont mineures ; le VI7 glisse d'un demi-ton vers le V7.",
          "Mr. P.C., The Thrill Is Gone",
          { "| Am7 | Dm7 | Am7 | % | Dm7 | % | Am7 | % | F7 | E7 | Am7 | % |",
            "| Am7 | % | % | % | Dm7 | % | Am7 | % | Bm7b5 | E7 | Am7 | % |" }, true },
        { "blues-8", "Blues de 8 mesures", F::Blues, M, "I7 – V7 – IV7 ×2 – I7 – V7 – I7 – V7",
          "| C7 | G7 | F7 | % | C7 | G7 | C7 | G7 |",
          "Une forme courte, où le V arrive dès la deuxième mesure.",
          "Key to the Highway", {}, true },

        // ---- Pop and rock ----
        { "axis", "Quatre accords pop", F::Pop, M, "I – V – vi – IV",
          "| C | G | Am | F |",
          "La boucle la plus répandue de la pop : elle n'a pas de vraie cadence et peut tourner sans fin.",
          "Let It Be, No Woman, No Cry, With or Without You", {} },
        { "axis-minor", "Quatre accords pop, côté mineur", F::Pop, m, "i – VI – III – VII",
          "| Am | F | C | G |",
          "La même boucle commencée sur l'accord mineur (vi – IV – I – V), plus sombre.",
          "Zombie, Save Tonight", {} },
        { "doo-wop", "Années 50 (doo-wop)", F::Pop, M, "I – vi – IV – V",
          "| C | Am | F | G |",
          "L'anatole de la variété : le ii y est remplacé par le IV.",
          "Stand by Me, Earth Angel, Every Breath You Take", {} },
        { "la-bamba", "I – IV – V", F::Pop, M, "I – IV – V",
          "| C F | G |",
          "Les trois accords majeurs de la tonalité, en boucle.",
          "La Bamba, Twist and Shout", {}, false, 2 },
        { "mixolydian", "I – bVII – IV", F::Pop, M, "I – bVII – IV",
          "| C Bb | F |",
          "Boucle mixolydienne du rock : deux quartes de suite (bVII, IV, I) à la place de la dominante.",
          "Sweet Home Alabama, Sweet Child o' Mine", {}, false, 3 },
        { "royal-road", "Royal road", F::Pop, M, "IV – V – iii – vi",
          "| Fmaj7 | G7 | Em7 | Am7 |",
          "La « voie royale » de la pop japonaise : le V évite la tonique et passe par le iii.",
          "Never Gonna Give You Up", {} },
        { "creep", "I – III – IV – iv", F::Pop, M, "I – III – IV – iv",
          "| C | E | F | Fm |",
          "Une ligne chromatique traverse les accords : sol, sol dièse, la, la bémol (en do).",
          "Creep, The Air That I Breathe", {} },
        { "watchtower", "i – VII – VI – VII", F::Pop, m, "i – VII – VI – VII",
          "| Am G | F G |",
          "Un aller-retour par tons en mineur naturel, sans dominante.",
          "All Along the Watchtower", {} },
        { "hotel", "Hotel California", F::Pop, m, "i – V – VII – IV – VI – III – iv – V",
          "| Am | E | G | D | F | C | Dm | E |",
          "Une marche de deux accords qui descend par tons, avant une demi-cadence.",
          "Hotel California", {} },

        // ---- Baroque and traditional ----
        { "pachelbel", "Canon de Pachelbel", F::Traditional, M, "I – V – vi – iii – IV – I – IV – V",
          "| C G | Am Em | F C | F G |",
          "Une marche harmonique : le même mouvement de quarte descendante, une tierce plus bas à chaque fois.",
          "Canon en ré, Go West",
          { "| C G | Am Em | F C | Dm G |", "| C G | Am Em | F C | G |" } },
        { "andalusian", "Cadence andalouse", F::Traditional, m, "i – VII – VI – V",
          "| Am | G | F | E |",
          "Le tétracorde descendant du flamenco. Dans le mode phrygien espagnol, c'est le dernier accord qui est la tonique.",
          "Hit the Road Jack, Stray Cat Strut", {} },
        { "folia", "La Folia", F::Traditional, m, "i – V – i – VII – III – VII – i – V",
          "| Am | E | Am | G | C | G | Am | E |"
          "| Am | E | Am | G | C | G | Am E | Am |",
          "Un des plus anciens thèmes à variations d'Europe, sur deux phrases de huit mesures.",
          "La Folia (Corelli, Vivaldi)",
          { "| Am | E | Am | G | C | G | Am | E |" } },
        { "passamezzo", "Passamezzo antico", F::Traditional, m, "i – VII – i – V – III – VII – i V – i",
          "| Am | G | Am | E | C | G | Am E | Am |",
          "Une basse de danse de la Renaissance.",
          "Greensleeves (couplet)",
          { "| Am | G | Am | E | Am | G | Am E | Am |" } },
        { "romanesca", "Romanesca", F::Traditional, m, "III – VII – i – V – III – VII – i V – i",
          "| C | G | Am | E | C | G | Am E | Am |",
          "La sœur du passamezzo antico, qui commence sur le relatif majeur.",
          "Greensleeves (refrain)", {} },
        { "rising-sun", "House of the Rising Sun", F::Traditional, m, "i – III – IV – VI – i – III – V",
          "| Am | C | D | F | Am | C | E | % |",
          "Chanson traditionnelle américaine ; le IV majeur lui donne une couleur dorienne.",
          "House of the Rising Sun", {} },
    };
    return library;
}

const FamousProgression* findFamousProgression (std::string_view id)
{
    for (const auto& p : famousProgressions())
        if (p.id == id)
            return &p;
    return nullptr;
}

Key keyForProgression (const FamousProgression& progression, const Key& piece)
{
    const auto tonic = piece.tonic.convertedTo (kDefaultDivisions);
    if (progression.mode == piece.mode)
        return { tonic, piece.mode };
    return { tonic.transposed (piece.mode == Mode::Major ? -3 : 3), progression.mode };
}

ParsedProgression realiseFamous (const FamousProgression& progression, PitchClass tonic, const TimeSignature& meter)
{
    const Key key { tonic.convertedTo (kDefaultDivisions), progression.mode };
    const int home = homeTonic (progression.mode);
    const int shift = key.tonic.value() - home;

    int tonicFifths = fifthsOf (key.tonic.value());
    if (key.prefersFlats() && tonicFifths == 6)
        tonicFifths = -6;
    const int fifthsShift = tonicFifths - fifthsOf (home);

    auto parsed = parseBars (progression.chords, meter);
    for (auto& e : parsed.chords)
    {
        // Spelled by degree, with the plain note for double accidentals and names such as E# or Cb.
        auto& s = e.symbol;
        std::size_t nameLength = 0;
        const int fifths = fifthsOfName (s.text, nameLength) + fifthsShift;
        s.root = s.root.transposed (shift);
        s.writtenRoot = s.writtenBass = SpelledPitchClass::fromLineOfFifths (fifths);
        s.text = s.root.name (fifths < 0) + s.text.substr (nameLength);
    }
    return parsed;
}

std::vector<FamousMatch> recogniseFamous (const std::vector<Chord>& chords, const std::vector<int>& ticks, const TimeSignature& meter)
{
    if (chords.empty())
        return {};

    const int bar = std::max (1, meter.barTicks());
    Piece piece;
    int t = 0;
    for (std::size_t i = 0; i < chords.size(); ++i)
    {
        piece.sounds.push_back (soundOf (chords[i]));
        piece.starts.push_back (t);
        t += i < ticks.size() && ticks[i] > 0 ? ticks[i] : bar;
    }
    piece.starts.push_back (t);
    piece.events = eventsOf (piece.sounds);
    for (int e = 0; e < static_cast<int> (piece.events.size()); ++e)
        for (int i = piece.events[at (e)].first; i <= piece.events[at (e)].last; ++i)
            piece.eventOf.push_back (e);

    const auto& library = famousProgressions();
    std::vector<Hit> forms, sequences;
    for (int k = 0; k < static_cast<int> (library.size()); ++k)
    {
        const auto& p = library[at (k)];
        std::vector<Pattern> patterns { patternOf (p.chords, meter) };
        for (const auto& v : p.variants)
            patterns.push_back (patternOf (v, meter));
        if (p.form)
            findForms (forms, k, patterns, piece, bar);
        else
            findSequences (sequences, k, patterns, piece, p.minRepeats);
    }

    // Forms: the best reading of each stretch of the piece.
    std::stable_sort (forms.begin(), forms.end(), [] (const Hit& a, const Hit& b)
                      { return a.score != b.score ? a.score > b.score : a.startTick < b.startTick; });
    std::vector<Hit> kept;
    for (const auto& h : forms)
        if (std::none_of (kept.begin(), kept.end(), [&h] (const Hit& k) { return overlaps (h, k); }))
            kept.push_back (h);

    // Then the progressions that read the most chords, mostly outside what is already read.
    std::stable_sort (sequences.begin(), sequences.end(), [] (const Hit& a, const Hit& b)
    {
        const int x = a.numEvents() - 3 * a.edits, y = b.numEvents() - 3 * b.edits;
        return x != y ? x > y : a.firstEvent < b.firstEvent;
    });
    for (const auto& h : sequences)
    {
        int shared = 0;
        for (int e = h.firstEvent; e <= h.lastEvent; ++e)
        {
            const int from = piece.starts[at (piece.events[at (e)].first)], to = piece.starts[at (piece.events[at (e)].last + 1)];
            shared += std::any_of (kept.begin(), kept.end(), [from, to] (const Hit& k) { return from < k.endTick && k.startTick < to; });
        }
        if (shared * 3 <= h.numEvents())
            kept.push_back (h);
    }

    std::sort (kept.begin(), kept.end(), [] (const Hit& a, const Hit& b) { return a.startTick < b.startTick; });

    std::vector<FamousMatch> matches;
    for (const auto& h : kept)
    {
        const auto& p = library[at (h.progression)];
        FamousMatch match;
        match.progression = &p;
        match.key = { PitchClass (homeTonic (p.mode) + h.shift), p.mode };
        match.first = piece.chordAt (h.startTick);
        match.last = piece.chordAt (h.endTick - 1);
        match.startTick = h.startTick;
        match.endTick = h.endTick;
        match.repeats = h.repeats;
        match.exact = h.edits == 0;
        // The same one in a row: choruses of a form, an altered repeat after an exact one.
        if (! matches.empty() && matches.back().progression == match.progression && matches.back().key == match.key
            && match.startTick <= matches.back().endTick)
        {
            matches.back().last = match.last;
            matches.back().endTick = match.endTick;
            matches.back().exact = matches.back().exact && match.exact;
            matches.back().repeats += match.repeats;
            continue;
        }
        matches.push_back (match);
    }
    return matches;
}

} // namespace mbox::theory
