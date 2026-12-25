#pragma once

#include <juce_data_structures/juce_data_structures.h>

/**
    The format of what is saved: the same tree in the .mbox2 files, in the
    projects of a DAW and in the session of the standalone application.

    What older versions saved is always read, and saved again in the current
    format. To keep it that way when the saved data change:

    - Something added: read it with a default value that means "as before".
      Nothing else to do, the format number stays.
    - Something renamed, moved or given another meaning: add 1 to kCurrent and
      a step in StateFormat.cpp that rewrites the tree of the previous format.
      The rest of the code only knows the current format.
    - In both cases, add a project saved by the new version to
      plugin/tests/saves, and what it holds to SavedStateTests.cpp. The saves
      already there are never edited: they stand for the projects of the users.
*/
namespace mbox::stateformat
{

/** 0: before the format had a number. */
constexpr int kCurrent = 1;

/** Marks a tree just written in the current format. */
void stamp (juce::ValueTree& state);

int formatOf (const juce::ValueTree& state);

/** True if it was saved by a later version, in a format this one can't be sure to understand. */
bool isTooRecent (const juce::ValueTree& state);

/** The same project in the current format (`state` itself is left as it is). */
juce::ValueTree upgraded (const juce::ValueTree& state);

} // namespace mbox::stateformat
