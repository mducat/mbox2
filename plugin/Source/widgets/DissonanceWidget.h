#pragma once

#include "../spectrum/SpectrumEngine.h"
#include "Widget.h"

#include <mbox/analysis/TimbreScale.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace mbox
{

/**
    "Dissonance": which intervals, and so which scales, suit a timbre
    (analysis/TimbreScale.h, after Sethares).

    - Top: the timbre of the lower note and of the upper one (same or another:
      a gong with a voice), the register, the stretching of the partials, and
      "Mesurer un son" (a file, or the sidechain input).
    - Curve: roughness of the interval between the two notes, from the unison
      to past the octave. Its dips are the consonant intervals (dots, with
      their ratio). The ticks at the bottom are the steps of the current
      tuning; the grey curve is the one of harmonic tones. Click: hear the
      interval with these very timbres (it snaps to a close dip).
    - Partials of the two notes at the interval pointed at or chosen: where
      they meet, the curve dips. Drag a partial of the lower note to change its
      frequency and its level, double-click to add one, right-click to remove it.
    - Right: the consonant intervals next to the steps of the current tuning,
      the scale made of the deepest ones ("Utiliser" makes it the tuning of the
      whole editor), and the equal divisions that come close to them.
*/
class DissonanceWidget final : public Widget
{
public:
    explicit DissonanceWidget (AppState&);
    ~DissonanceWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void appStateChanged (AppState&, int changes) override;

    // Settings (kept in AppState) -> controls, spectra, curve, dips, scale
    void loadSettings();
    void changeSettings (const std::function<void (TimbreSettings&)>&);
    void refreshControls();
    void rebuild();
    void rebuildScale();
    analysis::Spectrum spectrumOf (const juce::String& id) const;
    double lowFrequency() const;

    // Measuring a sound
    void showMeasureMenu();
    void measureFile();
    void measureInput();
    void useMeasured (const std::optional<analysis::MeasuredSpectrum>&, const juce::String& name);

    // Sound
    void play (std::vector<analysis::SpectrumNote> notes, double noteSeconds);
    void playInterval (double cents);
    void playScale();
    bool isMuted() const;

    void useTuning (const theory::Tuning&);
    theory::Tuning divisionTuning (int divisions) const;

    // Geometry
    juce::Rectangle<float> plot() const;
    float xForCents (double cents) const;
    double centsForX (float x) const;
    float yForRoughness (double roughness) const;
    const analysis::ConsonantInterval* dipAt (double cents, float pixels) const;
    float xForPartial (double ratio) const;
    double ratioForX (float x) const;
    juce::Rectangle<float> partialPlot() const;
    int partialAt (juce::Point<float>) const; // index in `low`, -1 if none
    double shownCents() const { return hoverCents.value_or (selectedCents); }

    void paintCurve (juce::Graphics&);
    void paintPartials (juce::Graphics&);
    void paintIntervals (juce::Graphics&);
    /** The partials shown (stretching included) become the custom timbre of the lower note. */
    void editPartials (const analysis::Spectrum&);

    TimbreSettings settings;
    analysis::Spectrum low, high;
    std::vector<double> grid, curve, reference; // one value per cent
    double curveTop = 1.0, referenceTop = 1.0;
    std::vector<analysis::ConsonantInterval> dips; // up to the period
    analysis::TimbreScale scale;
    double range = 1300.0;

    double selectedCents = 702.0;
    std::optional<double> hoverCents;
    int hoverPartial = -1, draggedPartial = -1;
    double minRatio = 0.8, maxRatio = 12.0; // ends of the partials' axis
    spectrum::SpectrumEngine* listeningEngine = nullptr; // set while measureInput() listens
    spectrum::Source sourceBeforeListening = spectrum::Source::internalSynth;
    juce::String message; // result of a measure, or why nothing sounds

    struct Row { juce::Rectangle<int> area; double cents = 0.0; };
    std::vector<Row> rows;
    int hoverRow = -1;

    juce::ComboBox lowBox, highBox, octaveBox;
    juce::Label stretchLabel;
    juce::Slider stretchSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton measureButton, playScaleButton, useScaleButton;
    juce::Slider notesSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::OwnedArray<juce::TextButton> divisionButtons;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> curveArea, partialArea, listArea, scaleArea, divisionArea, statusArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DissonanceWidget)
};

} // namespace mbox
