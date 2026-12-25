#pragma once

#include "mbox/video/Canvas.h"
#include "mbox/video/FeatureTrack.h"
#include "mbox/video/Parameters.h"

#include <vector>

namespace mbox::video
{

/** What an effect changes, to sort them. */
enum class EffectGroup { lens, colour, texture, count };

const char* effectGroupName (EffectGroup) noexcept; // UTF-8, French

struct Effect
{
    EffectGroup group;
    Parameter parameter; // its usual value leaves the picture as it is
};

/** Post-production, whatever the motif. Values are read in this order: only add at the end. */
const std::vector<Effect>& allEffects();

/** The parameters alone, in the same order. */
const std::vector<Parameter>& effectParameters();

/** A combination ready to use. */
struct EffectPreset
{
    const char* name; // UTF-8, French
    Values values;
};

/** The first one is no effect at all. */
const std::vector<EffectPreset>& effectPresets();

/**
    Applies the effects to a finished picture, as a shader would: each pixel is
    a function of the picture, of its place and of the time. Nothing is kept
    from one frame to the next, like the motifs. Costs nothing when every value
    is the usual one.
*/
void applyEffects (Canvas&, const FeatureTrack&, double time, const Values&);

} // namespace mbox::video
