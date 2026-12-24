#include "HostSyncButton.h"

#include "../PluginProcessor.h"
#include "SoundSupport.h"

#include <cmath>

namespace mbox
{

HostSyncButton::HostSyncButton (AppState& s, HostSync::Source src)
    : ToolButton (Icon::sync, "DAW", true), state (s), source (src)
{
    setTooltip (juce::String::fromUTF8 ("Suivre le DAW : sa lecture joue ce que montre l'onglet, à son tempo et à sa position. "
                                        "Clic droit : choisir la mesure du DAW où commence la pièce"));
    onClick = [this]
    {
        auto sync = state.getHostSync();
        sync.source = getToggleState() ? source : HostSync::Source::off;
        state.setHostSync (sync);
    };
    setToggleState (state.getHostSync().source == source, juce::dontSendNotification);
    setVisible (! juce::JUCEApplicationBase::isStandaloneApp());
    state.addListener (this);
}

HostSyncButton::~HostSyncButton()
{
    state.removeListener (this);
}

void HostSyncButton::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::hostSyncChanged) != 0)
        setToggleState (state.getHostSync().source == source, juce::dontSendNotification);
}

bool HostSyncButton::isFollowing() const
{
    return state.getHostSync().source == source && ! juce::JUCEApplicationBase::isStandaloneApp();
}

sound::HostPlayback::Status HostSyncButton::getHost() const
{
    if (auto* processor = findProcessor (*this))
        return processor->getHostPlayback().getStatus();
    return {};
}

juce::String HostSyncButton::getTempoText() const
{
    const auto host = getHost();
    if (! host.available)
        return "DAW : ? BPM";
    const double rounded = std::round (host.bpm * 100.0) / 100.0;
    return "DAW : " + (juce::exactlyEqual (rounded, std::round (rounded)) ? juce::String (juce::roundToInt (rounded))
                                                                           : juce::String (rounded, 2).replaceCharacter ('.', ',')) + " BPM";
}

void HostSyncButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showMenu();
    else
        ToolButton::mouseDown (e);
}

void HostSyncButton::showMenu()
{
    const auto sync = state.getHostSync();
    const auto host = getHost();
    const double bar = 4.0 * state.getTimeSignature().numerator / state.getTimeSignature().denominator;
    const auto barName = [bar] (double quarter) { return "mesure " + juce::String (static_cast<int> (std::floor (quarter / bar + 1.0e-6)) + 1); };
    const auto startAt = [safe = juce::Component::SafePointer<HostSyncButton> (this)] (double origin)
    {
        return [safe, origin]
        {
            if (safe == nullptr)
                return;
            auto changed = safe->state.getHostSync();
            changed.origin = origin;
            safe->state.setHostSync (changed);
        };
    };

    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String::fromUTF8 ("La pièce commence dans le DAW à la"));
    menu.addItem (juce::String::fromUTF8 ("mesure 1 (début du morceau)"), true, sync.origin <= 0.0, startAt (0.0));
    if (sync.origin > 0.0)
        menu.addItem (barName (sync.origin), true, true, startAt (sync.origin));
    const double here = juce::jmax (0.0, host.barStart);
    if (! host.available || (here > 0.0 && std::abs (here - sync.origin) > 1.0e-6))
        menu.addItem (host.available ? barName (here) + juce::String::fromUTF8 (" (position actuelle du DAW)")
                                     : juce::String::fromUTF8 ("position actuelle du DAW"),
                      host.available, false, startAt (here));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

} // namespace mbox
