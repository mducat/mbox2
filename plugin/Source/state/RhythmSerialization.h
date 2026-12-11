#pragma once

#include <mbox/rhythm/Rhythm.h>

#include <juce_data_structures/juce_data_structures.h>

namespace mbox
{

/** Rhythm section (tab "Rythmes") <-> ValueTree, saved with the project by AppState. */
juce::ValueTree rhythmToTree (const rhythm::Section& section);

/** Invalid or missing tree: the default section. */
rhythm::Section rhythmFromTree (const juce::ValueTree& tree);

} // namespace mbox
