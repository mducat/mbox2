#include "mbox/notation/MusicXml.h"
#include "mbox/i18n/Translation.h"
#include "mbox/theory/NoteNaming.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <sstream>

namespace mbox::notation
{

namespace
{
    using theory::kTicksPerQuarter;

    constexpr int kTwelve = theory::kDefaultDivisions;

    // A written pitch: the closest 12-TET note, spelled, and its exact alteration in semitones (decimal off the 12-TET grid).
    struct Pitch
    {
        theory::SpelledNote spelled;
        double cents = 0.0; // off the spelled 12-TET note (0 in 12-TET), rounded to 0.1 cent

        int midi() const noexcept { return spelled.midi(); }

        // A quarter tone (40..60 cents off): written with a quarter-tone accidental.
        int quarterTone() const noexcept { return std::abs (cents) >= 40.0 && std::abs (cents) <= 60.0 ? (cents > 0 ? 1 : -1) : 0; }

        // The <alter> written: exact (decimal) or the 12-TET spelling, with quarter tones.
        double writtenAlter (bool exact) const noexcept
        {
            return spelled.pitch.alter + (exact ? cents / 100.0 : 0.5 * quarterTone());
        }

        // Cents left off what is written (0 when exact).
        double remainingCents (bool exact) const noexcept { return exact ? 0.0 : cents - 50.0 * quarterTone(); }
    };

    // Something sounding (or a silence) in one voice, in ticks from the start of the piece.
    struct Event
    {
        int start = 0, length = 0;
        std::vector<Pitch> pitches; // empty = rest
        bool tieFromPrevious = false, tieToNext = false;
        std::string lyric;
        theory::ChordGesture gesture = theory::ChordGesture::together;
    };

    // One <note> group (a single note, a chord or a rest) of a voice.
    struct XNote
    {
        int measure = 0;
        int start = 0;                    // ticks from the start of the piece
        std::vector<Pitch> pitches;       // empty = rest
        bool measureRest = false;
        theory::NoteValue value;
        bool tieStart = false, tieStop = false;
        bool tupletStart = false, tupletStop = false;
        std::string lyric;
        theory::ChordGesture gesture = theory::ChordGesture::together;
    };

    struct Voice
    {
        int number = 1, staff = 1;
        bool cents = false; // a line: the cents of its notes off the written pitch go under them
        std::vector<std::vector<XNote>> measures;
    };

    struct BarLines
    {
        bool forwardRepeat = false;   // left of the bar
        bool doubleBar = false;       // right of the bar: a new section starts after it
        int backwardRepeat = 0;       // right of the bar: times played (0 = none)
        bool final = false;
    };

    int floorDiv (int a, int b) noexcept { return a >= 0 ? a / b : -((-a + b - 1) / b); }

    // -- Pitches ----------------------------------------------------------------

    struct NoteIn12
    {
        int midi = 60;
        double cents = 0.0;
    };

    NoteIn12 toTwelve (int note, const theory::Tuning& tuning)
    {
        const double cents = tuning.centsFromMiddleC (note);
        NoteIn12 r;
        if (tuning.divisions() == kTwelve)
            r.midi = note; // a 12-note table (just intonation...): keep the step, the cents say how far it is
        else
            // Halfway between two notes (a quarter tone): the lower one, raised (C + 50 cents = C quarter-sharp, not C# quarter-flat).
            r.midi = 60 + static_cast<int> (std::ceil (cents / 100.0 - 0.5 - 1.0e-6));
        r.cents = cents - 100.0 * (r.midi - 60);
        if (std::abs (r.cents) < 0.5)
            r.cents = 0.0;
        r.cents = std::round (r.cents * 10.0) / 10.0;
        return r;
    }

    theory::Chord chordInTwelve (const theory::Chord& chord)
    {
        if (chord.divisions() == kTwelve)
            return chord;
        return theory::Chord (chord.root().convertedTo (kTwelve), chord.quality());
    }

    // Spelled as a chord tone when it is one, else by its degree in the key.
    Pitch spell (int note, const theory::Tuning& tuning, const std::vector<theory::SpelledPitchClass>& tones, const theory::SpelledKey& key)
    {
        const auto n12 = toTwelve (note, tuning);
        const auto pc = theory::PitchClass::fromMidi (n12.midi);
        for (const auto& t : tones)
            if (t.pitchClass() == pc)
                return { theory::SpelledNote::fromMidi (n12.midi, t), n12.cents };
        return { theory::SpelledNote::fromMidi (n12.midi, key.spellDegree (pc)), n12.cents };
    }

    const char* stepName (theory::Letter l) noexcept
    {
        constexpr const char* names[] { "C", "D", "E", "F", "G", "A", "B" };
        return names[static_cast<int> (l)];
    }

    std::string number (double v)
    {
        if (std::abs (v - std::round (v)) < 1.0e-9)
            return std::to_string (static_cast<long long> (std::llround (v)));
        char buffer[32];
        std::snprintf (buffer, sizeof (buffer), "%.3f", v);
        std::string s (buffer);
        while (! s.empty() && s.back() == '0')
            s.pop_back();
        return s;
    }

    // Quarter-tone accidentals have no default in readers: write them out. Others follow from <alter>.
    const char* quarterToneAccidental (double alter) noexcept
    {
        const double half = std::round (alter * 2.0) / 2.0;
        if (std::abs (alter - half) > 0.25 || std::abs (half - std::round (half)) < 1.0e-9)
            return nullptr;
        if (half == -1.5) return "three-quarters-flat";
        if (half == -0.5) return "quarter-flat";
        if (half == 0.5)  return "quarter-sharp";
        if (half == 1.5)  return "three-quarters-sharp";
        return nullptr;
    }

    // -- Chord symbols ----------------------------------------------------------

    const char* kindOf (const theory::ChordQuality& q) noexcept
    {
        using namespace theory::chords;
        const std::pair<const theory::ChordQuality*, const char*> table[] {
            { &major, "major" }, { &minor, "minor" }, { &diminished, "diminished" }, { &augmented, "augmented" },
            { &sus2, "suspended-second" }, { &sus4, "suspended-fourth" }, { &dominant7, "dominant" },
            { &major7, "major-seventh" }, { &minor7, "minor-seventh" }, { &minorMajor7, "major-minor" },
            { &halfDiminished7, "half-diminished" }, { &diminished7, "diminished-seventh" },
            { &augmented7, "augmented-seventh" }, { &major6, "major-sixth" }, { &minor6, "minor-sixth" }, { &power5, "power" },
        };
        for (const auto& [quality, kind] : table)
            if (quality == &q || quality->name == q.name)
                return kind;
        return "other";
    }

    struct Symbol
    {
        theory::SpelledPitchClass root;
        std::string suffix;
        std::optional<theory::SpelledPitchClass> bass;
    };

    // Reads "Bb7sus4/Ab" (English letters, b # x): root, suffix, bass.
    std::optional<Symbol> readSymbol (const std::string& text)
    {
        auto readName = [] (const std::string& s, std::size_t& i) -> std::optional<theory::SpelledPitchClass>
        {
            if (i >= s.size() || s[i] < 'A' || s[i] > 'G')
                return std::nullopt;
            constexpr theory::Letter letters[] { theory::Letter::A, theory::Letter::B, theory::Letter::C, theory::Letter::D,
                                                 theory::Letter::E, theory::Letter::F, theory::Letter::G };
            theory::SpelledPitchClass p { letters[s[i] - 'A'], 0 };
            ++i;
            for (; i < s.size(); ++i)
            {
                if (s[i] == '#')      p.alter += 1;
                else if (s[i] == 'x') p.alter += 2;
                else if (s[i] == 'b') p.alter -= 1;
                else break;
            }
            return p;
        };

        std::size_t i = 0;
        const auto root = readName (text, i);
        if (! root)
            return std::nullopt;
        Symbol s { *root, {}, std::nullopt };
        // "C6/9" is a suffix, not a slash bass: only a note name after the last '/' counts.
        const auto last = text.rfind ('/');
        if (last != std::string::npos && last >= i)
        {
            std::size_t j = last + 1;
            if (const auto bass = readName (text, j); bass && j == text.size())
            {
                s.bass = bass;
                s.suffix = text.substr (i, last - i);
                return s;
            }
        }
        s.suffix = text.substr (i);
        return s;
    }

    Symbol symbolOf (const MusicXmlChord& c, const std::vector<theory::SpelledPitchClass>& tones,
                     const std::optional<Pitch>& lowest)
    {
        if (! c.symbol.empty())
            // Of a polychord ("F#|C7"), the chord below: the notes on the staff tell the rest.
            if (auto s = readSymbol (theory::convertNoteNames (c.symbol.substr (c.symbol.rfind ('|') + 1), theory::noteNaming(), theory::NoteNaming::English)))
                return *s;

        Symbol s { tones.empty() ? theory::SpelledPitchClass {} : tones.front(), std::string (c.chord.quality().symbol), std::nullopt };
        if (lowest && ! tones.empty() && lowest->spelled.pitch.pitchClass() != tones.front().pitchClass())
            s.bass = lowest->spelled.pitch;
        return s;
    }

    // The MusicXML kind of a symbol's suffix: the chord's quality when it is written the usual way,
    // the common extended chords, else "other" (readers then go by the text).
    const char* kindOf (const std::string& suffix, const theory::ChordQuality& quality) noexcept
    {
        if (suffix == quality.symbol)
            return kindOf (quality);
        const std::pair<const char*, const char*> table[] {
            { "M7", "major-seventh" }, { "Maj7", "major-seventh" }, { "ma7", "major-seventh" },
            { "9", "dominant-ninth" }, { "maj9", "major-ninth" }, { "M9", "major-ninth" }, { "m9", "minor-ninth" },
            { "11", "dominant-11th" }, { "maj11", "major-11th" }, { "m11", "minor-11th" },
            { "13", "dominant-13th" }, { "maj13", "major-13th" }, { "m13", "minor-13th" },
        };
        for (const auto& [text, kind] : table)
            if (suffix == text)
                return kind;
        for (const auto* q : theory::chords::all())
            if (suffix == q->symbol)
                return kindOf (*q);
        return "other";
    }

    std::string harmonyXml (const Symbol& s, const theory::ChordQuality& quality)
    {
        std::ostringstream x;
        x << "      <harmony print-frame=\"no\">\n"
          << "        <root><root-step>" << stepName (s.root.letter) << "</root-step>";
        if (s.root.alter != 0)
            x << "<root-alter>" << s.root.alter << "</root-alter>";
        x << "</root>\n"
          << "        <kind text=\"" << escapeXml (s.suffix) << "\">" << kindOf (s.suffix, quality) << "</kind>\n";
        if (s.bass)
        {
            x << "        <bass><bass-step>" << stepName (s.bass->letter) << "</bass-step>";
            if (s.bass->alter != 0)
                x << "<bass-alter>" << s.bass->alter << "</bass-alter>";
            x << "</bass>\n";
        }
        x << "      </harmony>\n";
        return x.str();
    }

    // -- Voices -----------------------------------------------------------------

    const char* typeName (int base) noexcept
    {
        switch (base)
        {
            case 96: return "breve";
            case 48: return "whole";
            case 24: return "half";
            case 12: return "quarter";
            case 6:  return "eighth";
            case 3:  return "16th";
            default: return "32nd";
        }
    }

    // Lays the events of one voice (sorted, not overlapping) out in bars: rests in the gaps,
    // sounds cut at the bar lines and into writable values, tied; empty bars get a whole-bar rest.
    Voice layOut (std::vector<Event> events, int number, int staff, int numMeasures, const theory::TimeSignature& meter,
                  bool line = false)
    {
        const int bar = meter.barTicks();
        const int total = numMeasures * bar;

        std::vector<Event> filled;
        int cursor = 0;
        for (auto& e : events)
        {
            if (e.start > cursor)
                filled.push_back ({ cursor, e.start - cursor, {}, false, false, {} });
            cursor = e.start + e.length;
            filled.push_back (std::move (e));
        }
        if (cursor < total)
            filled.push_back ({ cursor, total - cursor, {}, false, false, {} });

        Voice v;
        v.number = number;
        v.staff = staff;
        v.cents = line;
        v.measures.resize (static_cast<std::size_t> (numMeasures));

        std::vector<XNote> all;
        for (const auto& e : filled)
        {
            int at = e.start;
            const auto pieces = theory::splitDuration (e.start, e.length, meter);
            for (std::size_t k = 0; k < pieces.size(); ++k)
            {
                XNote n;
                n.measure = std::min (numMeasures - 1, floorDiv (at, bar));
                n.start = at;
                n.pitches = e.pitches;
                n.value = pieces[k];
                if (! e.pitches.empty())
                {
                    n.tieStop = k > 0 || e.tieFromPrevious;
                    n.tieStart = k + 1 < pieces.size() || e.tieToNext;
                    if (k == 0)
                    {
                        n.lyric = e.lyric;
                        n.gesture = e.gesture;
                    }
                    else if (e.gesture == theory::ChordGesture::tremolo)
                    {
                        n.gesture = e.gesture; // goes on, where a roll is only at the start
                    }
                }
                at += pieces[k].ticks;
                all.push_back (std::move (n));
            }
        }

        // Triplet brackets: a group spans two of its undotted values (three notes of 2/3).
        int open = -1, filledTicks = 0;
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            auto& n = all[i];
            const bool sameBar = open < 0 || all[static_cast<std::size_t> (open)].measure == n.measure;
            if (open >= 0 && (! n.value.triplet || ! sameBar))
            {
                all[i - 1].tupletStop = true;
                open = -1;
            }
            if (! n.value.triplet)
                continue;
            if (open < 0)
            {
                open = static_cast<int> (i);
                filledTicks = 0;
                n.tupletStart = true;
            }
            filledTicks += n.value.ticks;
            if (filledTicks >= 2 * all[static_cast<std::size_t> (open)].value.base)
            {
                n.tupletStop = true;
                open = -1;
            }
        }
        if (open >= 0 && ! all.empty())
            all.back().tupletStop = true;

        for (auto& n : all)
            v.measures[static_cast<std::size_t> (n.measure)].push_back (std::move (n));

        for (std::size_t m = 0; m < v.measures.size(); ++m)
        {
            auto& notes = v.measures[m];
            const bool silent = std::all_of (notes.begin(), notes.end(), [] (const XNote& n) { return n.pitches.empty(); });
            if (silent)
            {
                XNote rest;
                rest.measure = static_cast<int> (m);
                rest.start = static_cast<int> (m) * bar;
                rest.measureRest = true;
                rest.value = { bar, bar, 0, false };
                notes = { rest };
            }
        }
        return v;
    }

    // "+14", "-23": cents off the written note, under the notes of a line.
    std::string centsText (double cents)
    {
        const auto c = std::lround (cents);
        return (c > 0 ? "+" : "") + std::to_string (c);
    }

    void writeNote (std::ostringstream& x, const XNote& n, const Voice& v, bool exact)
    {
        if (n.measureRest)
        {
            x << "      <note>\n        <rest measure=\"yes\"/>\n        <duration>" << n.value.ticks << "</duration>\n"
              << "        <voice>" << v.number << "</voice>\n        <staff>" << v.staff << "</staff>\n      </note>\n";
            return;
        }

        const std::size_t count = std::max<std::size_t> (1, n.pitches.size());
        for (std::size_t i = 0; i < count; ++i)
        {
            x << "      <note>\n";
            if (i > 0)
                x << "        <chord/>\n";
            const char* accidental = nullptr;
            if (n.pitches.empty())
            {
                x << "        <rest/>\n";
            }
            else
            {
                const auto& p = n.pitches[i];
                x << "        <pitch><step>" << stepName (p.spelled.pitch.letter) << "</step>";
                if (const double a = p.writtenAlter (exact); std::abs (a) > 1.0e-9)
                    x << "<alter>" << number (a) << "</alter>";
                x << "<octave>" << p.spelled.octave << "</octave></pitch>\n";
                if (p.cents != 0.0)
                    accidental = quarterToneAccidental (p.writtenAlter (exact));
            }
            x << "        <duration>" << n.value.ticks << "</duration>\n";
            if (n.tieStop)  x << "        <tie type=\"stop\"/>\n";
            if (n.tieStart) x << "        <tie type=\"start\"/>\n";
            x << "        <voice>" << v.number << "</voice>\n"
              << "        <type>" << typeName (n.value.base) << "</type>\n";
            for (int d = 0; d < n.value.dots; ++d)
                x << "        <dot/>\n";
            if (accidental != nullptr)
                x << "        <accidental>" << accidental << "</accidental>\n";
            if (n.value.triplet)
                x << "        <time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>\n";
            x << "        <staff>" << v.staff << "</staff>\n";

            const bool tuplet = i == 0 && (n.tupletStart || n.tupletStop);
            const bool rolled = n.gesture == theory::ChordGesture::rolled && ! n.pitches.empty();
            const bool tremolo = n.gesture == theory::ChordGesture::tremolo && ! n.pitches.empty() && i == 0;
            if (n.tieStop || n.tieStart || tuplet || rolled || tremolo)
            {
                x << "        <notations>\n";
                if (n.tieStop)  x << "          <tied type=\"stop\"/>\n";
                if (n.tieStart) x << "          <tied type=\"start\"/>\n";
                if (i == 0 && n.tupletStart) x << "          <tuplet type=\"start\" bracket=\"yes\"/>\n";
                if (i == 0 && n.tupletStop)  x << "          <tuplet type=\"stop\"/>\n";
                if (tremolo) x << "          <ornaments><tremolo type=\"single\">3</tremolo></ornaments>\n";
                if (rolled)  x << "          <arpeggiate/>\n";
                x << "        </notations>\n";
            }
            if (i == 0 && ! n.lyric.empty())
                x << "        <lyric number=\"1\" placement=\"below\"><syllabic>single</syllabic><text>" << escapeXml (n.lyric) << "</text></lyric>\n";
            // A single note off the written pitch (N-TET): its cents, on the first piece of the sound.
            if (v.cents && n.pitches.size() == 1 && ! n.tieStop)
                if (const double c = n.pitches.front().remainingCents (exact); std::abs (c) >= 0.5)
                    x << "        <lyric number=\"2\" placement=\"below\"><syllabic>single</syllabic><text>" << centsText (c) << "</text></lyric>\n";
            x << "      </note>\n";
        }
    }

    const char* modeName (int modeFifths) noexcept
    {
        switch (modeFifths)
        {
            case 0:  return "major";
            case -3: return "minor";
            case -2: return "dorian";
            case -4: return "phrygian";
            case 1:  return "lydian";
            case -1: return "mixolydian";
            case -5: return "locrian";
            default: return "none";
        }
    }

    struct Part
    {
        std::string id, name, abbreviation;
        int program = 1; // General MIDI, 1-based
        std::vector<Voice> voices;
        std::vector<const char*> clefs; // per staff: "G" or "F"
    };

    // Directions placed at a tick of a bar (tempo, rehearsal marks, chord symbols), on the top part.
    using Directions = std::map<int, std::vector<std::string>>; // ticks from the start of the bar -> xml, in order
} // namespace

// ---------------------------------------------------------------------------

std::string escapeXml (const std::string& text)
{
    std::string out;
    out.reserve (text.size());
    for (const char c : text)
    {
        switch (c)
        {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:   out += c;
        }
    }
    return out;
}

std::string writeMusicXml (const MusicXmlScore& score, MusicXmlInfo* info)
{
    const auto meter = score.meter.isValid() ? score.meter : theory::TimeSignature {};
    const int bar = meter.barTicks();
    const int numChords = static_cast<int> (score.chords.size());
    bool microtonal = false;

    // Chord starts, spelled chord tones.
    std::vector<int> chordStart;
    std::vector<std::vector<theory::SpelledPitchClass>> tones;
    int total = 0;
    for (const auto& c : score.chords)
    {
        chordStart.push_back (total);
        total += std::max (1, c.ticks);
        tones.push_back (theory::spellChord (chordInTwelve (c.chord), score.key));
    }
    const int numMeasures = std::max (1, (total + bar - 1) / bar);

    auto spellAt = [&] (int note, int chord)
    {
        static const std::vector<theory::SpelledPitchClass> none;
        auto p = spell (note, score.tuning,
                        chord >= 0 && chord < numChords ? tones[static_cast<std::size_t> (chord)] : none, score.key);
        microtonal = microtonal || p.cents != 0.0;
        return p;
    };

    // -- Chord staves --------------------------------------------------------
    std::vector<Event> treble, bassStaff;
    std::vector<Directions> perBar (static_cast<std::size_t> (numMeasures));

    for (int i = 0; i < numChords; ++i)
    {
        const auto& c = score.chords[static_cast<std::size_t> (i)];
        const int start = chordStart[static_cast<std::size_t> (i)];
        const int length = std::max (1, c.ticks);

        std::vector<Pitch> pitches;
        for (const int note : c.notes)
            pitches.push_back (spellAt (note, i));
        std::stable_sort (pitches.begin(), pitches.end(), [] (const Pitch& a, const Pitch& b) { return a.midi() + a.cents / 100.0 < b.midi() + b.cents / 100.0; });

        // Below middle C goes on the bass staff, and so does the lowest note unless it needs ledger lines there.
        Event up { start, length, {}, false, false, {}, c.gesture }, down { start, length, {}, false, false, {}, c.gesture };
        for (std::size_t k = 0; k < pitches.size(); ++k)
            (pitches[k].midi() < 60 || (k == 0 && pitches[k].midi() < 62) ? down : up).pitches.push_back (pitches[k]);
        (down.pitches.empty() ? up : down).lyric = c.roman;
        treble.push_back (std::move (up));
        bassStaff.push_back (std::move (down));

        const auto symbol = symbolOf (c, tones[static_cast<std::size_t> (i)],
                                      pitches.empty() ? std::nullopt : std::optional<Pitch> (pitches.front()));
        perBar[static_cast<std::size_t> (start / bar)][start % bar].push_back (harmonyXml (symbol, c.chord.quality()));
    }

    // -- Lines -----------------------------------------------------------------
    auto lineEvents = [&] (const std::vector<MusicXmlLineNote>& line)
    {
        struct Placed
        {
            MusicXmlLineNote note;
            int start, end;
        };
        std::vector<Placed> placed;
        for (const auto& n : line)
        {
            if (n.chordIndex < 0 || n.chordIndex >= numChords)
                continue;
            const int slot = std::max (1, score.chords[static_cast<std::size_t> (n.chordIndex)].ticks);
            const int s = std::clamp (n.start, 0, slot - 1);
            const int l = std::clamp (n.length, 1, slot - s);
            const int at = chordStart[static_cast<std::size_t> (n.chordIndex)] + s;
            placed.push_back ({ n, at, at + l });
        }
        std::stable_sort (placed.begin(), placed.end(), [] (const Placed& a, const Placed& b) { return a.start < b.start; });
        // One note at a time: a note is cut where the next one starts.
        std::vector<Placed> kept;
        for (auto& p : placed)
        {
            if (! kept.empty() && kept.back().end > p.start)
            {
                kept.back().end = p.start;
                if (kept.back().end <= kept.back().start)
                    kept.pop_back();
            }
            kept.push_back (p);
        }

        std::vector<Event> events;
        for (std::size_t i = 0; i < kept.size(); ++i)
        {
            const auto& p = kept[i];
            Event e { p.start, p.end - p.start, { spellAt (p.note.note, p.note.chordIndex) }, false, false, {} };
            if (i + 1 < kept.size())
            {
                const auto& next = kept[i + 1];
                e.tieToNext = p.note.tie && next.note.note == p.note.note && next.start == p.end;
            }
            if (i > 0)
                e.tieFromPrevious = events.back().tieToNext;
            events.push_back (std::move (e));
        }

        // A non-chord tone a semitone from the next note takes the neighbouring letter: C# up to D, Eb down to D.
        for (std::size_t i = 0; i + 1 < events.size(); ++i)
        {
            auto& note = events[i].pitches.front();
            const auto& target = events[i + 1].pitches.front();
            const int d = target.midi() - note.midi();
            if (kept[i].note.chordTone || std::abs (d) != 1)
                continue;
            const auto letter = theory::letterAt (static_cast<int> (target.spelled.pitch.letter) + (d > 0 ? -1 : 1));
            note.spelled = theory::SpelledNote::fromMidi (note.midi(),
                                                          theory::SpelledPitchClass::withLetter (letter, theory::PitchClass::fromMidi (note.midi())));
        }
        // Tied notes keep one spelling.
        for (std::size_t i = 1; i < events.size(); ++i)
            if (events[i].tieFromPrevious)
                events[i].pitches.front().spelled = events[i - 1].pitches.front().spelled;
        return events;
    };

    // -- Sections, bar lines -----------------------------------------------------
    std::vector<BarLines> barLines (static_cast<std::size_t> (numMeasures));
    const auto sections = theory::normaliseSections (score.sections, numChords);
    for (std::size_t s = 0; s < sections.size() && numChords > 0; ++s)
    {
        const auto& section = sections[s];
        const int last = theory::sectionLast (sections, s, numChords);
        const int start = chordStart[static_cast<std::size_t> (section.first)];
        const int end = chordStart[static_cast<std::size_t> (last)] + std::max (1, score.chords[static_cast<std::size_t> (last)].ticks);
        const bool aligned = start % bar == 0 && end % bar == 0;
        const bool repeated = section.repeats > 1 && aligned;

        auto label = section.label;
        if (section.repeats > 1 && ! aligned)
            label += " (\xc3\x97" + std::to_string (section.repeats) + ")"; // "A (×2)"
        if (! label.empty())
            perBar[static_cast<std::size_t> (start / bar)][start % bar].insert (
                perBar[static_cast<std::size_t> (start / bar)][start % bar].begin(),
                "      <direction placement=\"above\">\n        <direction-type><rehearsal>" + escapeXml (label)
                    + "</rehearsal></direction-type>\n      </direction>\n");

        if (repeated)
        {
            barLines[static_cast<std::size_t> (start / bar)].forwardRepeat = true;
            barLines[static_cast<std::size_t> (end / bar - 1)].backwardRepeat = section.repeats;
        }
        if (s > 0 && start % bar == 0 && start > 0)
            barLines[static_cast<std::size_t> (start / bar - 1)].doubleBar = true;
    }
    barLines.back().final = true;

    // Tempo (and the tuning when it is not 12-TET) at the very start, before everything else, then its changes.
    {
        // The tempo counts the beats of the meter (dotted quarters in 6/8, halves in 2/2); <sound tempo> counts quarters.
        const auto beat = theory::noteValueOf (meter.beatTicks());
        const auto metronome = [&beat] (double bpm)
        {
            const double quarters = bpm * (beat.ticks > 0 ? beat.ticks : kTicksPerQuarter) / kTicksPerQuarter;
            std::ostringstream t;
            t << "      <direction placement=\"above\">\n        <direction-type>\n          <metronome parentheses=\"no\">"
              << "<beat-unit>" << typeName (beat.ticks > 0 && ! beat.triplet ? beat.base : kTicksPerQuarter) << "</beat-unit>"
              << (beat.dots > 0 && ! beat.triplet ? "<beat-unit-dot/>" : "")
              << "<per-minute>" << std::lround (bpm) << "</per-minute></metronome>\n"
              << "        </direction-type>\n        <sound tempo=\"" << number (std::round (quarters * 100.0) / 100.0) << "\"/>\n"
              << "      </direction>\n";
            return t.str();
        };
        for (const auto& change : score.tempoChanges)
            if (change.chordIndex > 0 && change.chordIndex < numChords)
            {
                const int start = chordStart[static_cast<std::size_t> (change.chordIndex)];
                auto& there = perBar[static_cast<std::size_t> (start / bar)][start % bar];
                there.insert (there.begin(), metronome (change.tempoBpm));
            }
        auto& first = perBar.front()[0];
        first.insert (first.begin(), metronome (score.tempoBpm));
        if (! score.tuning.isTwelveTet())
            first.insert (first.begin() + 1, "      <direction placement=\"above\">\n        <direction-type><words font-style=\"italic\">"
                                                 + escapeXml (score.tuning.name()) + "</words></direction-type>\n      </direction>\n");
    }

    // -- Parts -------------------------------------------------------------------
    std::vector<Part> parts;
    if (const auto melody = lineEvents (score.melody); ! melody.empty())
        parts.push_back ({ "P1", tr ("Mélodie"), tr ("Mél."), 1, { layOut (melody, 1, 1, numMeasures, meter, true) }, { "G" } });
    parts.push_back ({ "P2", tr ("Accords"), tr ("Acc."), 1,
                       { layOut (treble, 1, 1, numMeasures, meter), layOut (bassStaff, 5, 2, numMeasures, meter) }, { "G", "F" } });
    if (const auto bassLine = lineEvents (score.bass); ! bassLine.empty())
        parts.push_back ({ "P3", tr ("Basse"), tr ("B.@@partition"), 33, { layOut (bassLine, 1, 1, numMeasures, meter, true) }, { "F" } });

    // -- Document ----------------------------------------------------------------
    std::ostringstream x;
    x << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"
      << "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" \"http://www.musicxml.org/dtds/partwise.dtd\">\n"
      << "<score-partwise version=\"4.0\">\n"
      << "  <work>\n    <work-title>" << escapeXml (score.title) << "</work-title>\n  </work>\n"
      << "  <identification>\n    <encoding>\n      <software>Music Box 2</software>\n"
      << "    </encoding>\n";
    if (! score.tuning.isTwelveTet())
        x << "    <miscellaneous>\n      <miscellaneous-field name=\"tuning\">" << escapeXml (score.tuning.name())
          << "</miscellaneous-field>\n    </miscellaneous>\n";
    x << "  </identification>\n";

    x << "  <part-list>\n";
    for (const auto& p : parts)
        x << "    <score-part id=\"" << p.id << "\">\n"
          << "      <part-name>" << escapeXml (p.name) << "</part-name>\n"
          << "      <part-abbreviation>" << escapeXml (p.abbreviation) << "</part-abbreviation>\n"
          << "      <score-instrument id=\"" << p.id << "-I1\"><instrument-name>" << (p.program == 33 ? "Bass" : "Piano") << "</instrument-name></score-instrument>\n"
          << "      <midi-instrument id=\"" << p.id << "-I1\"><midi-channel>" << (&p - parts.data()) + 1
          << "</midi-channel><midi-program>" << p.program << "</midi-program></midi-instrument>\n"
          << "    </score-part>\n";
    x << "  </part-list>\n";

    const auto signature = score.key.signature();
    for (std::size_t pi = 0; pi < parts.size(); ++pi)
    {
        const auto& part = parts[pi];
        x << "  <part id=\"" << part.id << "\">\n";
        for (int m = 0; m < numMeasures; ++m)
        {
            const auto& lines = barLines[static_cast<std::size_t> (m)];
            x << "    <measure number=\"" << (m + 1) << "\">\n";
            if (lines.forwardRepeat)
                x << "      <barline location=\"left\"><bar-style>heavy-light</bar-style><repeat direction=\"forward\"/></barline>\n";
            if (m == 0)
            {
                x << "      <attributes>\n        <divisions>" << kTicksPerQuarter << "</divisions>\n"
                  << "        <key><fifths>" << std::clamp (signature.fifths(), -7, 7) << "</fifths><mode>" << modeName (score.key.modeFifths) << "</mode></key>\n"
                  << "        <time><beats>" << meter.numerator << "</beats><beat-type>" << meter.denominator << "</beat-type></time>\n";
                if (part.clefs.size() > 1)
                    x << "        <staves>" << part.clefs.size() << "</staves>\n";
                for (std::size_t s = 0; s < part.clefs.size(); ++s)
                    x << "        <clef number=\"" << (s + 1) << "\"><sign>" << part.clefs[s] << "</sign><line>"
                      << (std::string (part.clefs[s]) == "G" ? 2 : 4) << "</line></clef>\n";
                x << "      </attributes>\n";
            }

            // Directions of the bar on the top part, each at its tick (moving with <forward>, then back).
            if (pi == 0)
            {
                int position = 0;
                for (const auto& [tick, items] : perBar[static_cast<std::size_t> (m)])
                {
                    if (tick > position)
                    {
                        x << "      <forward><duration>" << (tick - position) << "</duration></forward>\n";
                        position = tick;
                    }
                    for (const auto& item : items)
                        x << item;
                }
                if (position > 0)
                    x << "      <backup><duration>" << position << "</duration></backup>\n";
            }

            for (std::size_t vi = 0; vi < part.voices.size(); ++vi)
            {
                if (vi > 0)
                    x << "      <backup><duration>" << bar << "</duration></backup>\n";
                const auto& voice = part.voices[vi];
                for (const auto& n : voice.measures[static_cast<std::size_t> (m)])
                    writeNote (x, n, voice, score.exactAlter);
            }

            if (lines.backwardRepeat > 0)
            {
                x << "      <barline location=\"right\"><bar-style>light-heavy</bar-style><repeat direction=\"backward\"";
                if (lines.backwardRepeat > 2)
                    x << " times=\"" << lines.backwardRepeat << "\"";
                x << "/></barline>\n";
            }
            else if (lines.final)
                x << "      <barline location=\"right\"><bar-style>light-heavy</bar-style></barline>\n";
            else if (lines.doubleBar)
                x << "      <barline location=\"right\"><bar-style>light-light</bar-style></barline>\n";
            x << "    </measure>\n";
        }
        x << "  </part>\n";
    }
    x << "</score-partwise>\n";

    if (info != nullptr)
        *info = { numMeasures, static_cast<int> (parts.size()), microtonal };
    return x.str();
}

} // namespace mbox::notation
