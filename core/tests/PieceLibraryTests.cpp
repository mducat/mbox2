#include <catch2/catch_test_macros.hpp>

#include "mbox/i18n/Translation.h"
#include "mbox/rhythm/Rhythm.h"
#include "mbox/theory/PieceLibrary.h"
#include "mbox/theory/StylePiece.h"

#include <algorithm>
#include <set>

using namespace mbox::theory;

namespace
{
    std::string joined (const std::vector<std::string>& texts)
    {
        std::string s;
        for (const auto& t : texts)
            s += t + "; ";
        return s;
    }

    /** Share of the time of a line spent on notes of the chord sounding under them. */
    double consonance (const LibraryPiece& piece, const LibraryLine& line)
    {
        int inside = 0, total = 0, start = 0;
        for (const auto& c : libraryChords (piece).chords)
        {
            const int end = start + c.ticks;
            for (const auto& n : line.notes)
                if (const int common = std::min (end, n.end()) - std::max (start, n.start); common > 0)
                {
                    total += common;
                    const int pc = mod12 (n.note - c.symbol.root.value());
                    const bool bass = c.symbol.bass && c.symbol.bass->value() == mod12 (n.note);
                    if (bass || std::any_of (c.symbol.intervals.begin(), c.symbol.intervals.end(), [pc] (int i) { return mod12 (i) == pc; }))
                        inside += common;
                }
            start = end;
        }
        return total > 0 ? static_cast<double> (inside) / total : 0.0;
    }
}

TEST_CASE ("Piece library: every piece is well written", "[library]")
{
    std::set<std::string> ids, titles;
    for (const auto& p : pieceLibrary())
    {
        INFO (p.id);
        CHECK (ids.insert (p.id).second);
        CHECK (titles.insert (p.title).second);
        CHECK (findLibraryPiece (p.id) == &p);
        CHECK_FALSE (p.author.empty());
        CHECK_FALSE (p.description.empty());
        CHECK (PitchClass::fromName (p.tonic).has_value());
        CHECK (p.meter.isValid());
        CHECK ((p.tempo >= 20 && p.tempo <= 220)); // range of the tempo box
        // A tempo counted in quarter notes where the beat is a dotted half would play three times too fast.
        const double quarters = static_cast<double> (p.tempo) * p.meter.beatTicks() / kTicksPerQuarter;
        CHECK ((quarters >= 35.0 && quarters <= 200.0));

        const auto chords = libraryChords (p);
        CHECK (chords.errors.empty());
        int ticks = 0;
        for (const auto& c : chords.chords)
        {
            CHECK (c.ticks >= kTicksPerQuarter / 2); // the shortest chord of a progression
            ticks += c.ticks;
        }

        for (const auto* text : { &p.melody, &p.bass })
        {
            INFO (*text);
            const auto line = parseLibraryLine (*text, p.meter);
            INFO (joined (line.errors));
            CHECK (line.errors.empty());
            CHECK (line.ticks == ticks); // the lines last as long as the chords
            CHECK_FALSE (line.notes.empty());
            for (std::size_t i = 1; i < line.notes.size(); ++i)
                CHECK (line.notes[i].start >= line.notes[i - 1].end());
        }
    }
    CHECK (findLibraryPiece ("nothing") == nullptr);
}

TEST_CASE ("Piece library: the lines belong to their chords", "[library]")
{
    // A wrong octave, a wrong note or a chord a bar too early shows here.
    for (const auto& p : pieceLibrary())
    {
        const auto melody = parseLibraryLine (p.melody, p.meter), bass = parseLibraryLine (p.bass, p.meter);
        INFO (p.id << ": melody " << consonance (p, melody) << ", bass " << consonance (p, bass));
        CHECK (consonance (p, melody) >= 0.5); // the melody of the Boléro wanders over a single chord
        CHECK (consonance (p, bass) >= 0.7);

        for (const auto& n : melody.notes)
            CHECK ((n.note >= 51 && n.note <= 93)); // the song of the Liebestraum lies low
        for (const auto& n : bass.notes)
            CHECK ((n.note >= 27 && n.note <= 76));
    }
}

TEST_CASE ("Piece library: every genre has pieces, in the order of the genres", "[library]")
{
    const auto& library = pieceLibrary();
    CHECK (std::is_sorted (library.begin(), library.end(), [] (const auto& a, const auto& b) { return a.genre < b.genre; }));
    for (const auto genre : kPieceGenres)
    {
        CHECK (std::string (genreName (genre)) != "");
        CHECK (std::any_of (library.begin(), library.end(), [genre] (const auto& p) { return p.genre == genre; }));
    }

    // Only the original pieces have drums, and the snare drum that never leaves the Boléro.
    const auto& grooves = mbox::rhythm::grooves();
    for (const auto& p : library)
    {
        INFO (p.id);
        CHECK ((p.genre == PieceGenre::Style || p.id == "ravel-bolero") == ! p.groove.empty());
        if (! p.groove.empty())
            CHECK (std::any_of (grooves.begin(), grooves.end(), [&] (const auto& g) { return g.name == p.groove; }));
    }
}

TEST_CASE ("Piece library: the other notes of the original", "[library]")
{
    for (const auto& p : pieceLibrary())
    {
        INFO (p.id);
        const auto chords = libraryChords (p).chords;
        const auto texture = libraryTexture (p);
        const auto voicings = libraryVoicings (p);
        INFO (joined (texture.errors));
        CHECK (texture.errors.empty());
        CHECK (voicings.size() == (p.texture.empty() ? 0 : chords.size()));
        if (p.texture.empty() || p.texture == "-")
        {
            CHECK (texture.notes.empty());
            continue;
        }
        CHECK (texture.ticks == parseLibraryLine (p.melody, p.meter).ticks);
        CHECK_FALSE (texture.notes.empty());

        // The strokes give back the notes, each once.
        std::vector<LibraryNote> struck;
        int start = 0;
        for (std::size_t i = 0; i < voicings.size(); ++i)
        {
            CHECK (voicings[i].notes.size() <= 32);
            CHECK (std::is_sorted (voicings[i].notes.begin(), voicings[i].notes.end()));
            for (const auto& s : voicings[i].strokes)
            {
                CHECK (s.notes != 0); // 0 would be all of them
                for (std::size_t k = 0; k < voicings[i].notes.size(); ++k)
                    if ((s.notes >> k & 1u) != 0)
                        struck.push_back ({ voicings[i].notes[k], start + s.start, s.length, s.gesture });
            }
            start += chords[i].ticks;
        }
        const auto sorted = [] (std::vector<LibraryNote> notes)
        {
            std::sort (notes.begin(), notes.end(), [] (const auto& a, const auto& b) { return std::pair (a.start, a.note) < std::pair (b.start, b.note); });
            return notes;
        };
        CHECK (sorted (struck) == sorted (texture.notes));
    }

    // The accompaniment of the Gymnop\xC3\xA9die: a low note alone, and the chord on the second beat only.
    const auto satie = libraryVoicings (*findLibraryPiece ("satie-gymnopedie-1"));
    CHECK (satie[0].notes == std::vector<int> { 59, 62, 66 });
    CHECK (satie[0].strokes == std::vector<ChordStroke> { { 12, 24, 0b111 } });
}

TEST_CASE ("Piece library: reading a line", "[library]")
{
    const TimeSignature waltz { 3, 4 };
    const auto line = parseLibraryLine ("rq A4e. Bb4s C5q | -h Cb5e B#4 | G4et A4 B4 C5h", waltz);
    CHECK (line.errors.empty());
    CHECK (line.ticks == 108);
    const std::vector<LibraryNote> expected { { 69, 12, 9 }, { 70, 21, 3 }, { 72, 24, 36 }, { 71, 60, 6 }, { 72, 66, 6 },
                                              { 67, 72, 4 }, { 69, 76, 4 }, { 71, 80, 4 }, { 72, 84, 24 } };
    CHECK (line.notes == expected);

    // Chords, held together, and ornaments given in ticks.
    const auto chords = parseLibraryLine ("[E4 G4 C5]h - | B4:1 C5:11 [D4 F4]h", waltz);
    CHECK (chords.errors.size() == 1); // the first bar is too long
    const std::vector<LibraryNote> struck { { 64, 0, 48 }, { 67, 0, 48 }, { 72, 0, 48 }, { 71, 48, 1 }, { 72, 49, 11 }, { 62, 60, 24 }, { 65, 60, 24 } };
    CHECK (chords.notes == struck);
    const auto rolled = parseLibraryLine ("[E4 G4]h~ [E4 G4]q% | C4h.", waltz);
    CHECK (rolled.errors.empty());
    REQUIRE (rolled.notes.size() == 5);
    CHECK (rolled.notes[1] == LibraryNote { 67, 0, 24, ChordGesture::rolled });
    CHECK (rolled.notes[2] == LibraryNote { 64, 24, 12, ChordGesture::tremolo });
    CHECK (rolled.notes[4] == LibraryNote { 60, 36, 36 });
    CHECK (parseLibraryLine ("[E4 G4]h. | r~ C4h", waltz).errors.size() >= 1); // nothing to roll

    CHECK (parseLibraryLine ("[E4 G4h", waltz).errors.size() >= 1);  // never closed
    CHECK (parseLibraryLine ("[E4 H4]h.", waltz).errors.size() >= 1); // no such note
    CHECK (parseLibraryLine ("E4:x E4h.", waltz).errors.size() == 1);

    CHECK (parseLibraryLine ("A4q A4", waltz).errors.size() == 1);     // a short bar
    CHECK (parseLibraryLine ("A4q H4 C5h", waltz).errors.size() == 1); // no such note
    CHECK (parseLibraryLine ("rq - -", waltz).errors.size() == 3);     // nothing to go on with, twice, so a short bar
}

TEST_CASE ("Piece library: sharps and flats are told apart in 31-TET", "[library]")
{
    const TimeSignature common { 4, 4 };
    const auto notesIn = [&] (const char* text, int n)
    {
        std::vector<int> notes;
        const auto line = parseLibraryLine (text, common);
        CHECK (line.errors.empty());
        for (const auto& note : line.notes)
            notes.push_back (spelledNoteIn (note.written, n));
        return notes;
    };
    const auto* scale = "C4q C#4 Db4 D4 | B#4 Cb5 F##4 Bbb4";
    CHECK (notesIn (scale, 12) == std::vector<int> { 60, 61, 61, 62, 72, 71, 67, 69 });
    CHECK (notesIn (scale, 24) == std::vector<int> { 120, 122, 122, 124, 144, 142, 134, 138 });
    CHECK (notesIn (scale, 31) == std::vector<int> { 155, 157, 158, 160, 185, 184, 172, 179 });
    CHECK (notesIn (scale, 22) == std::vector<int> { 110, 112, 112, 114, 132, 130, 123, 126 }); // the chain of fifths has other thirds: closest steps

    // The triads are in tune: every root, third and fifth is spelled as its chord is.
    for (const auto& p : pieceLibrary())
    {
        INFO (p.id);
        auto notes = libraryTexture (p).notes;
        for (const auto* text : { &p.melody, &p.bass })
            for (const auto& n : parseLibraryLine (*text, p.meter).notes)
                notes.push_back (n);
        int start = 0;
        for (const auto& chord : libraryChords (p).chords)
        {
            const auto& s = chord.symbol;
            const int end = start + chord.ticks;
            REQUIRE (s.writtenRoot.has_value());
            if (s.intervals == std::vector<int> { 0, 4, 7 } || s.intervals == std::vector<int> { 0, 3, 7 })
                for (const auto& n : notes)
                    for (const int interval : s.intervals)
                        if (n.start >= start && n.start < end && mod12 (n.note - s.root.value()) == interval)
                        {
                            INFO (s.text << ": " << n.written.pitch.name());
                            const int root = spelledNoteIn ({ *s.writtenRoot, 4 }, 31);
                            CHECK (modN (spelledNoteIn (n.written, 31) - root, 31) == edo::fromSemitones (interval, 31));
                        }
            start = end;
        }
    }
}

TEST_CASE ("Piece library: the chords follow the note naming", "[library]")
{
    const auto& bach = *findLibraryPiece ("bach-prelude-c");
    CHECK (libraryChords (bach).chords[1].symbol.text == "Dm7/C");
    const ScopedNoteNaming solfege (NoteNaming::Solfege);
    CHECK (libraryChords (bach).chords[1].symbol.text == "R\xC3\xA9m7/Do");
}

TEST_CASE ("Style pieces: complete, playable and different each time", "[library]")
{
    const TimeSignature common { 4, 4 };
    for (const auto style : kPieceStyles)
    {
        CHECK (std::string (pieceStyleName (style)) != "");
        std::set<std::string> melodies, basses, grids;
        double melodyFit = 0, bassFit = 0;
        constexpr unsigned count = 60;
        for (unsigned variant = 0; variant < count; ++variant)
        {
            const auto p = generateStylePiece (style, variant);
            INFO (p.id << "\n" << p.chords << "\n" << p.melody << "\n" << p.bass);
            const auto chords = libraryChords (p);
            REQUIRE (chords.errors.empty());
            int ticks = 0;
            for (const auto& c : chords.chords)
                ticks += c.ticks;
            CHECK (ticks == common.barTicks() * (style == PieceStyle::Blues ? 12 : 16));

            const auto melody = parseLibraryLine (p.melody, common), bass = parseLibraryLine (p.bass, common);
            for (const auto* line : { &melody, &bass })
            {
                INFO (joined (line->errors));
                REQUIRE (line->errors.empty());
                REQUIRE (line->notes.size() > 16);
                CHECK (line->ticks == ticks);
            }
            CHECK (std::all_of (bass.notes.begin(), bass.notes.end(), [] (const auto& n) { return n.note >= 33 && n.note <= 62; }));
            CHECK (std::all_of (melody.notes.begin(), melody.notes.end(), [] (const auto& n) { return n.note >= 60 && n.note <= 81; }));
            for (std::size_t i = 1; i < melody.notes.size(); ++i)
                CHECK (std::abs (melody.notes[i].note - melody.notes[i - 1].note) <= 12);
            CHECK (consonance (p, melody) >= 0.6);
            CHECK (consonance (p, bass) >= 0.6);
            melodyFit += consonance (p, melody);
            bassFit += consonance (p, bass);

            melodies.insert (p.melody);
            basses.insert (p.bass);
            grids.insert (p.chords);
            CHECK (generateStylePiece (style, variant).melody == p.melody);
            CHECK ((p.tempo >= 40 && p.tempo <= 220));
        }
        INFO (pieceStyleName (style) << ": " << melodies.size() << " melodies, " << grids.size() << " grids, " << melodyFit / count << " " << bassFit / count);
        CHECK (melodies.size() == count);
        CHECK (basses.size() > count / 3);
        CHECK (grids.size() > count / 4);
        CHECK (melodyFit / count > 0.75);
        CHECK (bassFit / count > 0.8);
    }
}

TEST_CASE ("Style pieces: written the same whatever the note naming", "[library]")
{
    const auto english = generateStylePiece (PieceStyle::Swing, 3);
    const ScopedNoteNaming solfege (NoteNaming::Solfege);
    const auto other = generateStylePiece (PieceStyle::Swing, 3);
    CHECK (other.chords == english.chords);
    CHECK (other.melody == english.melody);
    CHECK (other.bass == english.bass);
}
