#include "widgets/practice/PiecePicker.h"

#include <catch2/catch_test_macros.hpp>

using mbox::PiecePicker;

TEST_CASE ("The search of the pieces ignores capitals, accents and the spelling of -ski", "[practice]")
{
    CHECK (PiecePicker::folded (juce::String::fromUTF8 ("Piotr Ilitch Tchaïkovski")).contains (PiecePicker::folded ("TCHAIKOVSKY")));
    CHECK (PiecePicker::folded (juce::String::fromUTF8 ("Lettre à Élise, Światło księżyca")) == "lettre a elise, swiatlo ksiezica");
}
