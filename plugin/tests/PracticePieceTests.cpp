// The pieces of the library as the "Entraînement" tab practises them.
#include "state/AppState.h"
#include "state/PracticePiece.h"
#include "widgets/composition/LibraryPanel.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace mbox;
namespace practice = theory::practice;

TEST_CASE ("Every piece of the library can be practised", "[practice]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    for (const int divisions : { 12, 31 })
        for (const auto& piece : theory::pieceLibrary())
        {
            INFO (piece.id << " in " << divisions << "-TET");
            AppState state;
            state.setTuning (theory::Tuning::equal (divisions));
            composition::openLibraryPiece (state, piece);
            const auto practised = practicePieceOf (state);

            REQUIRE_FALSE (practised.empty());
            CHECK (practised.numBars() >= 4);
            CHECK (std::is_sorted (practised.bars.begin(), practised.bars.end()));
            CHECK (practised.length() == Catch::Approx (performComposition (state).secondsAt (performComposition (state).quarters())));
            CHECK (practised.barAt (practised.bars[2]) == 2);

            // Played as written, it is perfect, whatever the hand.
            for (const auto hands : { practice::Hands::both, practice::Hands::right, practice::Hands::left })
            {
                practice::Run::Settings settings;
                settings.hands = hands;
                practice::Run run (practised.notes, settings);
                REQUIRE (run.total() > 0);
                for (const auto& n : practised.notes)
                    if (practice::plays (hands, n.hand))
                        CHECK (run.strike (n.key, n.start).answer == practice::Run::Answer::right);
                CHECK (run.finished());
                CHECK (run.score() == Catch::Approx (100.0));
            }
        }
}

TEST_CASE ("An empty space has nothing to practise", "[practice]")
{
    const juce::ScopedJuceInitialiser_GUI gui;
    CHECK (practicePieceOf (AppState()).empty());
}
