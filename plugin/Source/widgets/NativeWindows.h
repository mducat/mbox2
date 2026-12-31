#pragma once

/** The little that JUCE does not offer about the windows of the system (juce::ComponentPeer::getNativeHandle()). */
namespace mbox::nativewindows
{

/** True if keepAbove() works on this system (Windows). */
bool canKeepAbove();

/** Keeps `window` above the top-level window that holds `inside`, and minimised with it. Safe to call again. */
void keepAbove (void* window, void* inside);

/** False if the window, or one that holds it, was hidden by its owner (a DAW). True when the system can't tell. */
bool isShown (void* window);

} // namespace mbox::nativewindows
