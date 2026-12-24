#pragma once

#include "mbox/video/Motifs.h"

namespace mbox::video
{

// Motifs that only follow the frequencies of the sound: no note, no chord, no tuning.

// Flat
void drawBars (Canvas&, const FeatureTrack&, double time, const Style&);
void drawSparks (Canvas&, const FeatureTrack&, double time, const Style&);
void drawLava (Canvas&, const FeatureTrack&, double time, const Style&);

// In space
void drawPlanet (Canvas&, const FeatureTrack&, double time, const Style&);
void drawCity (Canvas&, const FeatureTrack&, double time, const Style&);
void drawKnot (Canvas&, const FeatureTrack&, double time, const Style&);
void drawGalaxy (Canvas&, const FeatureTrack&, double time, const Style&);

} // namespace mbox::video
