#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Toolbar.h"
#include "../state/Localisation.h"

#include <mbox/theory/Harmony.h>
#include <mbox/theory/Journey.h>
#include <mbox/theory/Progressions.h>
#include <mbox/theory/Modulation.h>
#include <mbox/theory/Extensions.h>

#include <array>
#include <functional>
#include <vector>

/**
    Tonal function map: every chord of the chosen key (mbox::theory::chordsInKey())
    placed by function, Tonic / Subdominant / Dominant, in one of two layouts:
    - "Cible" (default): a target with I / i at the centre and three sectors
      (T at the top, SD on the left, D on the right); rings go from the key's
      own chords (inner) to borrowed / cadential, then applied / chromatic ones.
    - "Colonnes": three columns.

    - The key comes from setKey() (the editor header); toolbar toggles show or
      hide chord families (sevenths, secondary dominants, borrowed, chromatic).
    - Click a chord to choose it (onChordChosen). Right-click it, or Ctrl+wheel
      over it, to change its inversion (I, I6, I6/4...).
    - Chords listed in setSelection() are highlighted, so the map reflects the
      progression held in the shared state.
    - "Mouvements": arrows from the hovered chord (or the last chord of the
      progression) to the chords that usually follow it, by strength
      (theory::motionStrength).
    - "Enchaînement": a common progression (ii-V-I, cadences...) drawn as a
      numbered path over the map, that can be played or added at once.
    - "Moduler vers": one of the closely related keys (also a crown of pills
      around the target): pivot chords are circled with their degree in the new
      key, and the modulation (pivot -> V7 -> new tonic) is drawn as a path.
    - "Analyse" (setTrace()): the path of a progression already written, whole
      or up to one of its chords. The host leads it (TonalJourneyPanel).
*/
namespace mbox
{

/** Colour of a tonal function (shared by the tonal map widgets). */
juce::Colour functionColour (theory::HarmonicFunction);

/** "Do majeur"-style display of a key, with chord-name spelling: "C majeur", "F# mineur". */
juce::String keyDisplayName (const theory::Key&);

/** "dominante secondaire", "emprunt au mode parallèle"... */
juce::String chordOriginName (theory::ChordOrigin);

/** A small horizontal arrow in the style the map draws this kind of move with. */
void drawJourneyMove (juce::Graphics&, juce::Rectangle<float> area, theory::JourneyMove, float alpha = 1.0f);

/** The same style of arrow along any line, a little thicker. */
void drawJourneyArrow (juce::Graphics&, juce::Line<float>, theory::JourneyMove, float alpha = 1.0f);

class TonalMapComponent final : public juce::Component
{
public:
    TonalMapComponent();
    ~TonalMapComponent() override;

    /** Called when the user picks a chord (with the inversion shown on its cell). */
    std::function<void (const theory::RomanChord&)> onChordChosen;

    /** "Ajouter" / "Écouter" of the progression picker (and of a modulation). */
    std::function<void (const std::vector<theory::RomanChord>&)> onPatternAdd, onPatternPlay;

    /** "Recentrer" after a modulation: the host should switch to this key (then call setKey). */
    std::function<void (const theory::Key&)> onKeyRequested;

    /** "Plan détaillé…" of the modulation picker: the host opens the modulation planner (toward the target shown, if any). */
    std::function<void (std::optional<theory::Key> target)> onModulationPlanRequested;

    /** A progression retraced on the map of the current key. */
    struct Trace
    {
        struct Stop
        {
            std::optional<theory::RomanChord> chord; // read in the map's key; nullopt: not on this map
            theory::JourneyMove move = theory::JourneyMove::Start; // how it is reached
            int number = 1;
        };
        std::vector<Stop> stops;
        int current = -1;              // index into stops: only the last moves are drawn; -1: the whole path
        std::vector<theory::Key> keys; // keys the progression goes through
    };

    /** Enters, updates or leaves (nullopt) the "Analyse" mode: nothing is added to the progression there. */
    void setTrace (std::optional<Trace>);

    /** "Analyse" pressed: the host answers with setTrace(). */
    std::function<void (bool shouldAnalyse)> onAnalysisToggled;
    /** In the "Analyse" mode: a chord of the map, or one of the keys gone through, was clicked. */
    std::function<void (const theory::RomanChord&)> onTraceChordClicked;
    std::function<void (const theory::Key&)> onTraceKeyClicked;

    /** Room for the host's side panel in the "Analyse" mode, right of the map under the toolbars (empty otherwise). */
    juce::Rectangle<int> getSideArea() const noexcept { return sideArea; }

    /**
        "Frise" layout of the "Analyse" mode: the map gives its place, getMapArea(),
        to the host's TonalJourneyTimeline. onTimelineToggled: that has changed.
    */
    bool showsTimeline() const noexcept { return trace.has_value() && timelineChosen; }
    std::function<void()> onTimelineToggled;
    juce::Rectangle<int> getMapArea() const noexcept { return viewport.getBounds(); }

    void setKey (const theory::Key& key);
    const theory::Key& getKey() const noexcept { return key; }

    /**
        Notes of a mode chosen in the header or the scale explorer (Dorian,
        Lydian...), in 12-TET, with its name: chords made only of these notes
        get a green dot. nullopt (plain major / minor) = no dots.
    */
    void setModeNotes (std::optional<theory::PitchClassSet> notes, const juce::String& name);

    /** Whether every note of the chord belongs to the mode set with setModeNotes(). */
    bool isInMode (const theory::RomanChord&) const;

    /** Chords to highlight (e.g. the current progression). Inversion is ignored for matching. */
    void setSelection (const std::vector<theory::RomanChord>& chords);

    /** Extensions added to the chords of the map (shown on the cells, used by the host when a chord is chosen). */
    theory::Extension getExtension() const noexcept { return extension; }

    /** Width kept free at the right of the first toolbar row (for a host control). */
    static constexpr int kToolbarReserve = 140;
    static constexpr int kToolbarRowHeight = ToolGroup::kRowHeight;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class ChordCell;
    class Canvas;
    class Overlay;
    class KeyPill;
    enum class Layout { Radial, Columns };

    struct Column
    {
        theory::HarmonicFunction function;
        juce::Rectangle<int> bounds;
        std::vector<ChordCell*> cells;
    };

    void rebuild();

    /** Numeral and symbol shown on a cell (with the extensions). */
    std::pair<juce::String, juce::String> labelsFor (const theory::RomanChord&) const;

    void setLayout (Layout);
    void layoutColumns (juce::Rectangle<int> area);
    void layoutRadial (juce::Rectangle<int> area);
    int layoutColumn (Column&); // returns the column's content bottom
    void paintCanvas (juce::Graphics&);
    void paintColumns (juce::Graphics&);
    void paintRadial (juce::Graphics&);
    void paintOverlay (juce::Graphics&);
    void paintTrace (juce::Graphics&);
    void paintMoveLegend (juce::Graphics&);
    void showCurrentStop();
    void updateHighlights();
    void updateFocus();
    void chooseChord (const theory::RomanChord&);
    void setHoveredCell (ChordCell*);
    void patternChanged();
    void modulationChanged();
    void setModulationTarget (std::optional<theory::Key>);
    void layoutKeyPills();

    /** Cells of the path shown (pattern or modulation), nullptr where a chord is not on the map. */
    std::vector<ChordCell*> pathCells() const;

    /** Cell showing a chord (any inversion; falls back to the triad when sevenths are hidden). */
    ChordCell* findCell (const theory::RomanChord&) const;

    /** Cells reached from `from`, one per chord (triad preferred to its seventh). */
    std::vector<std::pair<ChordCell*, theory::MotionStrength>> motionsFrom (const theory::RomanChord& from) const;

    int currentPatternIndex() const; // -1 = none
    std::vector<theory::RomanChord> currentPattern() const;

    theory::Key key { theory::PitchClass (0), theory::Mode::Major };
    std::optional<theory::PitchClassSet> modeNotes;
    juce::String modeName;
    theory::HarmonyOptions options;
    std::vector<theory::RomanChord> selection;
    ChordCell* hoveredCell = nullptr;

    Layout layout = Layout::Radial;

    theory::Extension extension = theory::Extension::None;
    juce::ComboBox extensionBox;

    juce::Label keyLabel;
    ToolGroup layoutGroup { loc ("Disposition") }, chordsGroup { loc ("Accords affichés") },
              motionsGroup { loc ("Guide") }, patternGroup { loc ("Enchaînements et modulations") };
    ToolButton radialButton { Icon::radial, loc ("Cible"), true }, columnsButton { Icon::columns, loc ("Colonnes"), true },
               timelineButton { Icon::voiceLeading, loc ("Frise"), true };
    ToolButton seventhsToggle { Icon::none, {}, true }, secondaryToggle { Icon::none, {}, true }, borrowedToggle { Icon::none, {}, true },
               chromaticToggle { Icon::none, {}, true }, motionsToggle { Icon::motions, {}, true },
               analysisToggle { Icon::analysis, {}, true };
    juce::ComboBox patternBox, modulationBox;
    ToolButton playPatternButton { Icon::play, {} }, addPatternButton { Icon::plus, {} }, recentreButton { Icon::recentre, {} };
    std::vector<theory::RelatedKey> related;          // modulationBox ids 2.. and the pills, same order
    std::optional<theory::Modulation> modulation;     // set while a modulation is shown
    std::vector<std::unique_ptr<KeyPill>> keyPills;   // crown around the target (radial layout)
    std::optional<Trace> trace;                       // set in the "Analyse" mode
    bool timelineChosen = true;                       // layout of the "Analyse" mode: "Frise", else that of the map
    void chooseTimeline (bool);
    std::vector<ChordCell*> traceCells;               // cell of each stop, nullptr when it is not on the map
    juce::Rectangle<int> legendArea, sideArea;

    // Columns live on a canvas inside a viewport, so long keys (many borrowed /
    // applied chords) scroll instead of being squashed. The overlay draws the
    // motion arrows above the cells.
    std::unique_ptr<Canvas> canvas;
    std::unique_ptr<Overlay> overlay;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<ChordCell>> cells;
    std::array<Column, 3> columns;
    juce::Rectangle<int> bannerArea; // in canvas coordinates (columns layout)

    // Target geometry (canvas coordinates): rings are radius ranges, empty when unused.
    struct Radial
    {
        juce::Point<float> centre;
        float hubRadius = 0.0f, outerRadius = 0.0f, gap = 6.0f;
        std::array<juce::Range<float>, 3> rings;
    } radial;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonalMapComponent)
};

} // namespace mbox
