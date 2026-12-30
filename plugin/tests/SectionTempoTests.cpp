// The tempo of the project and those of its sections.
#include "state/AppState.h"
#include "state/CompositionMidi.h"
#include "state/CompositionPerformance.h"
#include "widgets/composition/LibraryPanel.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>

using namespace mbox;
using Catch::Approx;

namespace
{

ProgressionChord bar (int root)
{
    ProgressionChord c { theory::Chord (theory::PitchClass (root), theory::chords::major), {}, {}, {} };
    c.ticks = 4 * theory::kTicksPerQuarter;
    return c;
}

/** Two sections of one bar of 4/4, placed one after the other. */
struct TwoSections
{
    juce::ScopedJuceInitialiser_GUI gui;
    AppState state;
    int slow = 0, plain = 0;

    TwoSections()
    {
        state.setTempo (120.0);
        slow = add ("Lent", 0);
        plain = add ("Simple", 7);
        state.placeSection (slow);
        state.placeSection (plain);
    }

    int add (const char* name, int root)
    {
        const int id = state.addSection (name);
        state.openSpace (id);
        state.appendChord (bar (root));
        state.openSpace (Project::kPiece);
        return id;
    }

    void slowDown()
    {
        state.openSpace (slow);
        state.setTempo (60.0);
        state.openSpace (Project::kPiece);
    }
};

} // namespace

TEST_CASE ("A section follows the project's tempo until it has its own", "[tempo]")
{
    TwoSections t;
    auto& s = t.state;
    s.openSpace (t.slow);
    CHECK (s.followsProjectTempo());
    CHECK (s.getTempo() == Approx (120.0));

    s.setTempo (60.0);
    CHECK_FALSE (s.followsProjectTempo());
    s.openSpace (t.plain);
    CHECK (s.getTempo() == Approx (120.0));
    s.openSpace (Project::kPiece);
    CHECK (s.getTempo() == Approx (120.0));
    s.setTempo (100.0);
    s.openSpace (t.plain);
    CHECK (s.getTempo() == Approx (100.0));
    s.openSpace (t.slow);
    CHECK (s.getTempo() == Approx (60.0));

    s.setFollowsProjectTempo (true);
    CHECK (s.getTempo() == Approx (100.0));
    CHECK (s.undo());
    CHECK (s.getTempo() == Approx (60.0));
    CHECK (s.redo());
    CHECK (s.getTempo() == Approx (100.0));
}

TEST_CASE ("The piece changes tempo with its sections", "[tempo]")
{
    TwoSections t;
    auto& s = t.state;
    t.slowDown();
    s.appendChord (bar (5)); // a passage of the piece alone
    s.closeUndoStep();
    CHECK (s.chordTempos() == std::vector<double> { 60.0, 120.0, 120.0 });

    auto performance = performComposition (s);
    REQUIRE (performance.steps.size() == 3);
    CHECK (performance.secondsAt (2.0) == Approx (2.0));
    CHECK (performance.secondsAt (4.0) == Approx (4.0));
    CHECK (performance.secondsAt (8.0) == Approx (6.0));
    CHECK (performance.secondsAt (12.0) == Approx (8.0));
    std::int64_t last = 0;
    for (const auto& e : toNoteEvents (performance, s.getTuning(), sound::Instrument::piano, 1000.0))
        last = std::max (last, e.startSample);
    CHECK (last >= 6000); // the third chord, struck at once
    CHECK (last < 6100);
    CHECK (performComposition (s, 1).secondsAt (4.0) == Approx (2.0)); // from the second chord
    performance.setTempo (240.0); // the DAW's
    CHECK (performance.secondsAt (12.0) == Approx (3.0));

    const auto song = compositionSong (s);
    CHECK (song.tempoBpm == Approx (60.0));
    REQUIRE (song.tempoChanges.size() == 1);
    CHECK (song.tempoChanges[0].beat == Approx (4.0));
    CHECK (song.tempoChanges[0].tempoBpm == Approx (120.0));
    juce::MidiMessageSequence tempos;
    midiexport::build (song).findAllTempoEvents (tempos);
    REQUIRE (tempos.getNumEvents() == 2);
    CHECK (tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote() == Approx (1.0));
    CHECK (tempos.getEventPointer (1)->message.getTempoSecondsPerQuarterNote() == Approx (0.5));
    CHECK (tempos.getEventTime (1) == Approx (4 * 960.0));
    CHECK (compositionSong (s, 90.0).tempoChanges.empty());

    // Edits of the piece leave the tempo of the section alone.
    auto chord = s.getProgression()[0];
    chord.symbol = "C";
    chord.notes = { 48, 52, 55 };
    s.replaceChord (0, chord);
    s.closeUndoStep();
    CHECK (s.chordTempos()[0] == Approx (60.0));
    CHECK (s.getSpaceContent (t.slow)->tempo == std::optional<double> (60.0));
}

TEST_CASE ("The tempos are saved with the project", "[tempo]")
{
    TwoSections t;
    t.slowDown();
    for (const int open : { Project::kPiece, t.slow })
    {
        t.state.openSpace (open);
        AppState reopened;
        reopened.restoreFromValueTree (t.state.toValueTree());
        CHECK (reopened.getProject().tempo == Approx (120.0));
        CHECK (reopened.getTempo() == Approx (open == t.slow ? 60.0 : 120.0));
        reopened.openSpace (Project::kPiece);
        CHECK (reopened.chordTempos() == std::vector<double> { 60.0, 120.0 });
    }
}

TEST_CASE ("A piece of the library opens at its own tempo", "[tempo][library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    AppState state;
    for (const auto& piece : theory::pieceLibrary())
    {
        INFO (piece.id);
        composition::openLibraryPiece (state, piece);
        CHECK (state.getTempo() * theory::kTicksPerQuarter / piece.meter.beatTicks() == Approx (piece.tempo));
        CHECK (state.getProject().tempo == Approx (Project::kDefaultTempo));
    }
}
