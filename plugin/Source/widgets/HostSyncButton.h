#pragma once

#include "../sound/HostPlayback.h"
#include "../state/AppState.h"
#include "Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace mbox
{

/**
    "DAW" toggle of a transport: while on, the DAW's own Play / Stop plays
    what the tab shows (AppState::getHostSync), at its tempo and position. Only
    one tab follows the DAW at a time. A right click sets the bar of the DAW where
    the piece starts. Hidden in the standalone app, which has no DAW to follow.
*/
class HostSyncButton final : public ToolButton,
                             private AppState::Listener
{
public:
    HostSyncButton (AppState&, HostSync::Source);
    ~HostSyncButton() override;

    /** True while this tab follows the DAW. */
    bool isFollowing() const;

    /** What the DAW does; not available outside of a plugin or while the tab is not on screen. */
    sound::HostPlayback::Status getHost() const;

    /** Tempo of the DAW, to show in place of the tab's own: "DAW 128 BPM". */
    juce::String getTempoText() const;

    void mouseDown (const juce::MouseEvent&) override;

private:
    void appStateChanged (AppState&, int changes) override;
    void showMenu();

    AppState& state;
    const HostSync::Source source;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostSyncButton)
};

} // namespace mbox
