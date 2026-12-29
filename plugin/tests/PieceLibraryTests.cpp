// The pieces of the library and the invented ones, opened in a project.
#include "state/AppState.h"
#include "state/CompositionPerformance.h"
#include "widgets/composition/LibraryPanel.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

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

TEST_CASE ("An opened piece is saved with the project", "[library]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    AppState state;
    openLibraryPiece (state, *theory::findLibraryPiece ("petzold-minuet-g"));
    const int section = openLibraryPiece (state, theory::generateStylePiece (theory::PieceStyle::Swing, 7));

    AppState reopened;
    reopened.restoreFromValueTree (state.toValueTree());
    REQUIRE (reopened.getProject().sections.size() == 2);
    const auto was = *state.getSpaceContent (section), now = *reopened.getSpaceContent (section);
    CHECK (now.progression == was.progression);
    CHECK (now.writtenMelody == was.writtenMelody);
    CHECK (now.writtenBass == was.writtenBass);
    CHECK (now.rhythmSection.tempo == was.rhythmSection.tempo);
    CHECK (now.rhythmSection.withComposition);
}
