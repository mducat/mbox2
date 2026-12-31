#pragma once

#include "ProgressionStrip.h"
#include "SoundSupport.h"
#include "TonalJourneyPanel.h"
#include "TonalJourneyTimeline.h"
#include "TonalMapComponent.h"
#include "Widget.h"

namespace mbox
{

/**
    "Carte tonale" tab: the tonal function map of the current key (Tonic /
    Subdominant / Dominant columns) above the shared progression.

    - The key follows the editor header (AppState key). Scales whose third is
      minor (minor, dorian, phrygian...) are shown as the minor key.
    - Clicking a chord appends it to the AppState progression with its Roman
      numeral ("V6/5/V") and a close voicing in the current tuning.
    - Chords already in the progression are highlighted on the map.
    - A chosen chord is also played (piano or guitar, "Son" selector).
    - Progressions picked on the map ("Enchaînement") can be played or
      appended to the progression in one click; so can a modulation to a
      related key, and "Recentrer" switches the app to the new key.
      "Plan détaillé, autre tonalité…" opens the modulation planner of the
      composition (composition::ModulationDialog): every way to reach any key.
    - The progression is analysed into keys (theory::analyseKeys): when it
      modulates, the strip shows the key regions, the pivot chords, and each
      chord's numeral in its own key; clicking a region recentres on its key.
    - "Analyse": the progression, that of a chosen section, or a famous one, is retraced on the map
      (theory::Journey), whole, passage by passage or chord by chord, with the
      TonalJourneyPanel beside it in place of the strip. It is first shown as a
      frieze (TonalJourneyTimeline), or on the target or the columns. The map shows the key
      each chord is in; nothing is written, and the key of the piece stays.
*/
class TonalMapWidget final : public Widget,
                             private juce::Timer
{
public:
    explicit TonalMapWidget (AppState&);
    ~TonalMapWidget() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void visibilityChanged() override;

    /** Major / minor key closest to an AppState key (any scale type, any tuning). */
    static theory::Key keyFromScale (const theory::Scale&);

private:
    void appStateChanged (AppState&, int changes) override;
    void syncKey();
    ProgressionChord toProgressionChord (const theory::RomanChord&) const;
    void syncSelection();

    /** Switches the app key (from the map or the strip) without changing the analysis' home key. */
    void requestKey (const theory::Key&);

    /** Map chord matching a progression chord (same chord and numeral in the current key), if any. */
    std::optional<theory::RomanChord> findInKey (const ProgressionChord&) const;

    // -- "Analyse" mode --------------------------------------------------------
    void setAnalysing (bool);
    /** Reads the progression (or the famous one chosen) again. */
    void refreshJourney (bool keepPosition);
    /** Follows the sections of the project; false if the one analysed is gone. */
    bool syncSpaces();
    /** True if the chords analysed are those of the space open in the other tabs. */
    bool isJourneyOpen() const;
    /** True if the space analysed still holds what the journey was made of. */
    bool isJourneyUpToDate (const SpaceContent&) const;
    /** Shows chords first..last, or one of them (current >= 0), on the map and in the panel. */
    void showJourney (int first, int last, int current);
    void goToChord (int chord);
    void playFromHere();
    void stopPlaying();
    void timerCallback() override; // the next chord

    bool analysing = false, playing = false;
    std::vector<ProgressionChord> journeyChords;
    theory::Journey journey;
    std::optional<theory::Key> journeyKey; // of the space analysed, when it is a chosen one
    theory::TimeSignature journeyMeter;
    int journeyFirst = 0, journeyLast = -1, journeyCurrent = -1;
    TonalJourneyPanel journeyPanel;
    TonalJourneyTimeline timeline; // over the map, in its "Frise" layout

    juce::Component::SafePointer<juce::DialogWindow> modulationWindow; // "Plan détaillé…" (composition::ModulationDialog)

    TonalMapComponent map;
    ProgressionStrip strip;
    SoundSelector soundBox;
    std::vector<theory::RomanChord> allChords; // every chord of the key, all inversions, for lookups

    // Key the progression starts in (for the analysis); kept when we recentre on a region.
    theory::Key analysisHome { theory::PitchClass (0), theory::Mode::Major };
    bool keepHome = false;
    std::vector<theory::Key> zoneKeys;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonalMapWidget)
};

} // namespace mbox
