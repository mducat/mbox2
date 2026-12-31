// The pieces of the library and the invented ones, opened in a project.
#include "state/AppState.h"
#include "state/CompositionPerformance.h"
#include "widgets/composition/ChordTextDialog.h"
#include "widgets/composition/LibraryPanel.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>
#include <set>

using namespace mbox;
using composition::openLibraryPiece;

namespace
{

std::vector<theory::LibraryPiece> everyPiece()
{
    auto pieces = theory::pieceLibrary();
    for (const auto style : theory::kPieceStyles)
        for (unsigned variant = 0; variant < 4; ++variant)
            pieces.push_back (theory::generateStylePiece (style, variant));
    return pieces;
}

int ticksOf (const std::vector<WrittenNote>& line)
{
    int ticks = 0;
    for (const auto& n : line)
        ticks += n.length;
    return ticks;
}

} // namespace

TEST_CASE ("Every piece of the library opens in a section of its own", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    for (const int divisions : { 12, 31 })
        for (const auto& piece : everyPiece())
        {
            INFO (piece.id << " in " << divisions << "-TET");
            AppState state;
            state.setTuning (theory::Tuning::equal (divisions));
            const auto before = *state.getSpaceContent (Project::kPiece);

            const bool couldUndo = state.canUndo();
            const int section = openLibraryPiece (state, piece);
            REQUIRE (state.getCurrentSpace() == section);
            const auto content = *state.getSpaceContent (section);
            const int total = content.totalTicks();
            CHECK (total == theory::parseLibraryLine (piece.melody, piece.meter).ticks);
            CHECK (content.timeSignature == piece.meter);
            CHECK (content.key.divisions() == divisions);
            CHECK (content.counterLine.written);
            CHECK (content.bassLine.written);

            // Every note of the lines is there, cut at the chord changes.
            const auto lengthOf = [] (const std::vector<theory::LibraryNote>& notes)
            {
                int ticks = 0;
                for (const auto& n : notes)
                    ticks += n.length;
                return ticks;
            };
            CHECK (ticksOf (content.writtenMelody) == lengthOf (theory::parseLibraryLine (piece.melody, piece.meter).notes));
            CHECK (ticksOf (content.writtenBass) == lengthOf (theory::parseLibraryLine (piece.bass, piece.meter).notes));

            const auto performance = performComposition (state);
            CHECK_FALSE (performance.events.empty());
            CHECK (std::any_of (performance.events.begin(), performance.events.end(), [] (const auto& e) { return e.drum.has_value(); }) == ! piece.groove.empty());

            // One step of the history, and the piece of the project is as it was.
            CHECK (state.getSpaceContent (Project::kPiece)->progression == before.progression);
            CHECK (state.undo());
            CHECK (state.getProject().sections.empty());
            CHECK (state.getCurrentSpace() == Project::kPiece);
            CHECK (state.canUndo() == couldUndo); // the tuning
        }
}

TEST_CASE ("A piece is played as it is written, note for note", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    for (const auto& piece : theory::pieceLibrary())
    {
        if (piece.texture.empty())
            continue; // the chords are the app's

        INFO (piece.id);
        AppState state;
        openLibraryPiece (state, piece);

        std::map<std::pair<int, int>, int> written, played; // start and note, how many times
        std::vector<theory::LibraryNote> tremolos;
        for (const auto& line : { theory::parseLibraryLine (piece.melody, piece.meter), theory::parseLibraryLine (piece.bass, piece.meter), theory::libraryTexture (piece) })
            for (const auto& n : line.notes)
                if (n.gesture == theory::ChordGesture::tremolo)
                    tremolos.push_back (n);
                else
                    ++written[{ n.start, n.note }];
        for (const auto& e : performComposition (state).events)
            for (const int note : e.notes)
                ++played[{ juce::roundToInt (e.start * theory::kTicksPerQuarter), note }];
        for (const auto& n : tremolos) // one sign, struck again and again until its end
            CHECK (std::erase_if (played, [&n] (const auto& p) { return p.first.second == n.note && p.first.first >= n.start && p.first.first < n.start + n.length; }) > 1);
        CHECK (played == written);
        CHECK (std::count_if (written.begin(), written.end(), [] (const auto& n) { return n.second > 1; }) <= 1); // nothing doubled, but for a crossing of two violins or of a voice
    }
}

TEST_CASE ("The Menuet of Le Tombeau de Couperin ends on a pure B major in 31-TET", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    AppState state;
    state.setTuning (theory::Tuning::equal (31));
    openLibraryPiece (state, *theory::findLibraryPiece ("ravel-menuet-tombeau"));
    const auto& last = state.getProgression().back();
    CHECK (last.chord.root().value() == 28); // B
    std::set<int> heard;
    for (const int note : last.notes)
        heard.insert (theory::modN (note - 28, 31));
    CHECK (heard == std::set<int> { 0, 10, 18 }); // D# and not Eb, F#
}

TEST_CASE ("A piece opened in 12-TET keeps its sharps and flats in 31-TET", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    int notes = 0, moved = 0;
    for (const auto& piece : theory::pieceLibrary())
    {
        AppState there, switched;
        there.setTuning (theory::Tuning::equal (31));
        openLibraryPiece (there, piece);
        openLibraryPiece (switched, piece);
        switched.setTuning (theory::Tuning::equal (31));

        INFO (piece.id);
        CHECK (switched.getKey().tonic() == there.getKey().tonic());
        const auto &a = there.getProgression(), &b = switched.getProgression();
        const auto original = theory::libraryVoicings (piece);
        REQUIRE (a.size() == b.size());
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            CHECK (a[i].chord == b[i].chord);
            if (i >= original.size() || original[i].notes.size() < 3)
                continue; // voiced by the app, in its own way in each tuning
            REQUIRE (a[i].notes.size() == b[i].notes.size());
            for (std::size_t k = 0; k < a[i].notes.size(); ++k, ++notes)
                if (a[i].notes[k] != b[i].notes[k])
                    ++moved;
        }
        for (const auto voice : { WrittenVoice::melody, WrittenVoice::bass })
        {
            const auto &la = there.getWrittenLine (voice), &lb = switched.getWrittenLine (voice);
            REQUIRE (la.size() == lb.size());
            for (std::size_t k = 0; k < la.size(); ++k, ++notes)
                if (la[k].note != lb[k].note)
                    ++moved;
        }
    }
    CHECK (notes > 7000);
    CHECK (moved * 200 < notes); // chromatic notes that only the composer's spelling tells
}

TEST_CASE ("Typed chords are on the root that is typed, in 31-TET or before", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto parsed = theory::parseChordProgression ("C#m B/D# Db G#7", {}, theory::NoteNaming::English);
    const auto classes = [] (const ProgressionChord& c)
    {
        std::set<int> steps;
        for (const int note : c.notes)
            steps.insert (theory::modN (note, 31));
        return steps;
    };
    const auto check = [&] (const AppState& state)
    {
        const auto& chords = state.getProgression();
        REQUIRE (chords.size() == 4);
        CHECK (chords[0].chord.root().value() == 2);
        CHECK (classes (chords[0]) == std::set<int> { 2, 10, 20 }); // C# E G#
        CHECK (classes (chords[1]) == std::set<int> { 7, 15, 28 }); // D# F# B
        CHECK (chords[2].chord.root().value() == 3);
        CHECK (classes (chords[2]) == std::set<int> { 3, 13, 21 }); // Db F Ab
        CHECK (classes (chords[3]) == std::set<int> { 0 + 30, 7, 15, 20 }); // B# D# F# G#
    };

    AppState typed;
    typed.setTuning (theory::Tuning::equal (31));
    typed.appendChords (composition::voiceTypedChords (typed, parsed, {}));
    check (typed);

    AppState before;
    before.setKey (theory::PitchClass (1), theory::scales::naturalMinor);
    before.appendChords (composition::voiceTypedChords (before, parsed, {}));
    const auto in12 = before.getProgression();
    before.setTuning (theory::Tuning::equal (31));
    CHECK (before.getKey().tonic().value() == 2); // C# minor
    check (before);
    before.setTuning (theory::Tuning());
    CHECK (before.getProgression() == in12);
}

TEST_CASE ("An opened piece is saved with the project", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    AppState state;
    openLibraryPiece (state, *theory::findLibraryPiece ("petzold-minuet-g"));
    const int section = openLibraryPiece (state, theory::generateStylePiece (theory::PieceStyle::Swing, 7));

    REQUIRE (state.getSpaceContent (state.getProject().sections.front().id)->progression.front().strokes.has_value());
    REQUIRE (state.getSpaceContent (section)->progression.front().strokes == std::nullopt);

    AppState reopened;
    reopened.restoreFromValueTree (state.toValueTree());
    REQUIRE (reopened.getProject().sections.size() == 2);
    const int menuet = state.getProject().sections.front().id;
    CHECK (reopened.getSpaceContent (menuet)->progression == state.getSpaceContent (menuet)->progression);
    CHECK (reopened.getSpaceContent (menuet)->accompaniment == theory::AccompanimentStyle::written);
    const auto was = *state.getSpaceContent (section), now = *reopened.getSpaceContent (section);
    CHECK (now.progression == was.progression);
    CHECK (now.writtenMelody == was.writtenMelody);
    CHECK (now.writtenBass == was.writtenBass);
    CHECK (now.rhythmSection.tempo == was.rhythmSection.tempo);
    CHECK (now.rhythmSection.withComposition);
}

TEST_CASE ("A rolled chord is struck from its lowest note, with the bass and the melody", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    AppState state;
    openLibraryPiece (state, *theory::findLibraryPiece ("debussy-clair-de-lune"));

    // Bar 25: a chord of thirteen notes under its melody, rolled.
    const double start = 24 * 4.5;
    std::vector<std::pair<double, int>> struck;
    for (const auto& e : performComposition (state).events)
        if (std::abs (e.start - start) < 1.0e-6)
        {
            const double step = rollSecondsBetween (e.rollCount, 1.0);
            CHECK (step > 0.0);
            for (std::size_t i = 0; i < e.notes.size(); ++i)
                struck.push_back ({ (e.rollFrom + static_cast<double> (i)) * step, e.notes[i] });
        }
    REQUIRE (struck.size() >= 7);
    std::sort (struck.begin(), struck.end());
    CHECK (std::is_sorted (struck.begin(), struck.end(), [] (const auto& a, const auto& b) { return a.second < b.second; }));
    CHECK (struck.front().first == 0.0);
    CHECK (struck.back().first < 0.5);

    // Any chord can be, by hand; a tremolo replaces the accompaniment.
    AppState own;
    ProgressionChord c { theory::Chord (theory::PitchClass (0), theory::chords::major), { 48, 64, 67 }, {}, "C" };
    c.gesture = theory::ChordGesture::rolled;
    own.appendChords ({ c });
    CHECK (accompanimentOf (own, own.getProgression().front()).front().rolled);
    c.gesture = theory::ChordGesture::tremolo;
    own.replaceChord (0, c);
    CHECK (accompanimentOf (own, own.getProgression().front()).size() >= 16);

    AppState reopened;
    reopened.restoreFromValueTree (own.toValueTree());
    CHECK (reopened.getProgression() == own.getProgression());
}

TEST_CASE ("The score writes what is played", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;

    // Every note of a piece, once, except what a tremolo repeats.
    for (const char* id : { "debussy-reverie", "debussy-clair-de-lune", "satie-gymnopedie-1" })
    {
        AppState state;
        const auto* piece = theory::findLibraryPiece (id);
        REQUIRE (piece != nullptr);
        openLibraryPiece (state, *piece);
        for (const auto& chord : state.getProgression())
        {
            std::size_t written = 0, played = 0;
            for (const auto& s : shownStrokes (state, chord))
                written += s.notes.size();
            for (const auto& e : accompanimentOf (state, chord))
                played += e.notes.size();
            CHECK (written == played);
        }
    }

    AppState own;
    own.appendChords ({ { theory::Chord (theory::PitchClass (0), theory::chords::major), { 48, 64, 67 }, {}, "C" } });
    const auto& chord = own.getProgression().front();
    own.setAccompaniment (theory::AccompanimentStyle::arpeggioUp);
    auto strokes = shownStrokes (own, chord);
    REQUIRE (strokes.size() == 8);
    CHECK (strokes[1] == theory::StruckChord { 6, 6, { 64 } }); // written as an eighth, although the pedal holds it
    own.setAccompaniment (theory::AccompanimentStyle::tremolo);
    strokes = shownStrokes (own, chord);
    REQUIRE (strokes.size() == 1);
    CHECK (strokes.front().gesture == theory::ChordGesture::tremolo);
}
