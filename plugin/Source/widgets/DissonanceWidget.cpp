#include "DissonanceWidget.h"

#include "../PluginProcessor.h"
#include "SoundSupport.h"

#include <mbox/theory/JustIntonation.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace mbox
{

using analysis::ConsonantInterval;
using analysis::Spectrum;

namespace
{
    constexpr int kTopBarHeight = 28;
    constexpr int kStatusHeight = 18;
    constexpr int kRowHeight = 18;
    constexpr double kMeasuredSeconds = 10.0;

    const juce::Colour kLow { 0xff4fc3f7 };
    const juce::Colour kHigh { 0xffffb74d };
    const juce::Colour kDip { 0xff81c784 };
    const juce::Colour kFair { 0xffffd54f };
    const juce::Colour kPoor { 0xffe57373 };
    const juce::Colour kGrid { 0xff2c313c };

    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::FontOptions font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }

    juce::Colour errorColour (double absCents)
    {
        const auto e = static_cast<float> (absCents);
        if (e <= 15.0f)
            return kDip.interpolatedWith (kFair, juce::jmax (0.0f, e - 4.0f) / 11.0f);
        return kFair.interpolatedWith (kPoor, juce::jmin (1.0f, (e - 15.0f) / 15.0f));
    }

    juce::String signedCents (double c)
    {
        const int r = juce::roundToInt (c);
        return r == 0 ? juce::String ("0") : (r > 0 ? "+" : utf8 ("\xe2\x88\x92")) + juce::String (std::abs (r));
    }

    bool isOctave (double cents) { return std::abs (cents - 1200.0) < 0.5; }

    juce::String periodName (double cents)
    {
        if (isOctave (cents))
            return "l'octave";
        if (std::abs (cents - 1901.955) < 0.5)
            return "3/1";
        return juce::String (juce::roundToInt (cents)) + " c";
    }

    juce::String presetName (const juce::String& id)
    {
        for (const auto& p : analysis::spectrumPresets())
            if (id == p.id)
                return utf8 (p.name);
        return {};
    }

    constexpr int kCustomItem = 100, kSameItem = 101; // combo box ids; presets: index + 1

    int itemFor (const juce::String& id)
    {
        if (id == TimbreSettings::customId)
            return kCustomItem;
        const auto presets = analysis::spectrumPresets();
        for (std::size_t i = 0; i < presets.size(); ++i)
            if (id == presets[i].id)
                return static_cast<int> (i) + 1;
        return kSameItem;
    }

    juce::String idFor (int item)
    {
        if (item == kCustomItem)
            return TimbreSettings::customId;
        const auto presets = analysis::spectrumPresets();
        if (juce::isPositiveAndBelow (item - 1, static_cast<int> (presets.size())))
            return presets[static_cast<std::size_t> (item - 1)].id;
        return TimbreSettings::sameId;
    }
} // namespace

//==============================================================================
DissonanceWidget::DissonanceWidget (AppState& s) : Widget (s)
{
    lowBox.setTooltip (utf8 ("Timbre de la note grave"));
    lowBox.onChange = [this] { changeSettings ([this] (auto& t) { t.lowTimbre = idFor (lowBox.getSelectedId()); }); };
    highBox.setTooltip (utf8 ("Timbre de la note aiguë. Avec deux timbres différents (un gong et une voix), les intervalles consonants changent."));
    highBox.onChange = [this] { changeSettings ([this] (auto& t) { t.highTimbre = idFor (highBox.getSelectedId()); }); };

    for (int octave = 2; octave <= 6; ++octave)
        octaveBox.addItem (utf8 ("Octave ") + juce::String (octave), octave);
    octaveBox.setTooltip (utf8 ("Hauteur de la note grave (un do). Dans le grave, l'oreille entend plus de rugosité : les petits intervalles y sont moins consonants."));
    octaveBox.onChange = [this] { changeSettings ([this] (auto& t) { t.octave = octaveBox.getSelectedId(); }); };

    stretchLabel.setText (utf8 ("Étirement"), juce::dontSendNotification);
    stretchLabel.setFont (font (13.0f));
    stretchLabel.setColour (juce::Label::textColourId, colours::textDim);
    stretchLabel.setJustificationType (juce::Justification::centredRight);
    stretchSlider.setRange (TimbreSettings::kMinOctave, TimbreSettings::kMaxOctave, 1.0);
    stretchSlider.setDoubleClickReturnValue (true, 1200.0);
    stretchSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    stretchSlider.setTextValueSuffix (" c");
    stretchSlider.setTooltip (utf8 ("Étire ou resserre les partiels : place du partiel d'octave, en cents (1200 = pas d'étirement, double-clic pour y revenir). "
                                    "Les intervalles consonants suivent, l'octave aussi."));
    stretchSlider.onValueChange = [this] { changeSettings ([this] (auto& t) { t.octaveCents = stretchSlider.getValue(); }); };

    measureButton.setButtonText (utf8 ("Mesurer un son"));
    measureButton.setTooltip (utf8 ("Relève les partiels d'une note de votre synthé ou d'un échantillon (fichier audio, ou entrée sidechain)"));
    measureButton.onClick = [this] { showMeasureMenu(); };

    notesSlider.setRange (TimbreSettings::kMinNotes, TimbreSettings::kMaxNotes, 1.0);
    notesSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 34, 22);
    notesSlider.setTooltip (utf8 ("Nombre de notes voulu. La gamme en a moins si le timbre a moins d'intervalles consonants."));
    notesSlider.onValueChange = [this] { changeSettings ([this] (auto& t) { t.scaleNotes = juce::roundToInt (notesSlider.getValue()); }); };

    playScaleButton.setButtonText (utf8 ("Écouter"));
    playScaleButton.setTooltip (utf8 ("Joue la gamme avec ce timbre"));
    playScaleButton.onClick = [this] { playScale(); };
    useScaleButton.setButtonText (utf8 ("Utiliser"));
    useScaleButton.setTooltip (utf8 ("Fait de cette gamme le tempérament de tout l'éditeur (Ctrl+Z pour revenir). "
                                     "Le bouton « Scala » de l'en-tête l'exporte ensuite en .scl."));
    useScaleButton.onClick = [this]
    {
        const auto nameOf = [this] (const juce::String& id) { return id == TimbreSettings::customId ? settings.customName : presetName (id); };
        auto name = nameOf (settings.lowTimbre);
        if (settings.highTimbre != TimbreSettings::sameId && settings.highTimbre != settings.lowTimbre)
            name << " + " << nameOf (settings.highTimbre);
        useTuning (theory::Tuning::fromCents ((name + " (" + juce::String (static_cast<int> (scale.stepCents.size())) + " notes)").toStdString(),
                                              scale.stepCents, scale.periodCents));
    };

    for (auto* c : std::initializer_list<juce::Component*> { &lowBox, &highBox, &octaveBox, &stretchLabel, &stretchSlider, &measureButton,
                                                             &notesSlider, &playScaleButton, &useScaleButton })
        addAndMakeVisible (c);

    loadSettings();
}

DissonanceWidget::~DissonanceWidget()
{
    // The window closed while listening to the input (the processor outlives its editor).
    if (listeningEngine != nullptr)
        listeningEngine->source.store (sourceBeforeListening);
}

void DissonanceWidget::appStateChanged (AppState&, int changes)
{
    if (changes == AppState::allChanged) // a project was loaded
        loadSettings();
    else if ((changes & (AppState::tuningChanged | AppState::notationChanged)) != 0)
        repaint();
}

//==============================================================================
void DissonanceWidget::loadSettings()
{
    settings = state.getTimbreSettings();
    message.clear();
    refreshControls();
    rebuild();
}

void DissonanceWidget::changeSettings (const std::function<void (TimbreSettings&)>& change)
{
    change (settings);
    state.setTimbreSettings (settings);
    message.clear();
    refreshControls();
    rebuild();
}

void DissonanceWidget::refreshControls()
{
    const auto presets = analysis::spectrumPresets();
    for (auto* box : { &lowBox, &highBox })
    {
        box->clear (juce::dontSendNotification);
        if (box == &highBox)
        {
            box->addItem (utf8 ("Aiguë : même timbre"), kSameItem);
            box->addSeparator();
        }
        const auto prefix = box == &highBox ? utf8 ("Aiguë : ") : utf8 ("Grave : ");
        for (std::size_t i = 0; i < presets.size(); ++i)
            box->addItem (prefix + utf8 (presets[i].name), static_cast<int> (i) + 1);
        if (! settings.custom.empty())
        {
            box->addSeparator();
            box->addItem (prefix + settings.customName, kCustomItem);
        }
    }
    lowBox.setSelectedId (itemFor (settings.lowTimbre), juce::dontSendNotification);
    highBox.setSelectedId (itemFor (settings.highTimbre), juce::dontSendNotification);
    octaveBox.setSelectedId (settings.octave, juce::dontSendNotification);
    stretchSlider.setValue (settings.octaveCents, juce::dontSendNotification);
    notesSlider.setValue (settings.scaleNotes, juce::dontSendNotification);
}

double DissonanceWidget::lowFrequency() const
{
    return state.getTuning().concertA() * std::exp2 (settings.octave - 4 - 0.75); // C of that octave
}

Spectrum DissonanceWidget::spectrumOf (const juce::String& id) const
{
    if (id == TimbreSettings::customId)
        return settings.custom;
    for (const auto& p : analysis::spectrumPresets())
        if (id == p.id)
            return analysis::presetSpectrum (p.preset, lowFrequency());
    return {};
}

void DissonanceWidget::rebuild()
{
    const double f0 = lowFrequency();
    low = analysis::stretchSpectrum (spectrumOf (settings.lowTimbre), settings.octaveCents);
    high = settings.highTimbre == TimbreSettings::sameId ? low
                                                         : analysis::stretchSpectrum (spectrumOf (settings.highTimbre), settings.octaveCents);

    dips = analysis::consonantIntervals (f0, low, high);
    const double period = analysis::timbrePeriod (dips).periodCents;
    std::erase_if (dips, [period] (const auto& d) { return d.cents > period + 0.5; });
    range = juce::jmax (1300.0, period + 100.0);

    grid.resize (static_cast<std::size_t> (range) + 1);
    std::iota (grid.begin(), grid.end(), 0.0);
    curve = analysis::dissonanceCurve (f0, low, high, grid);
    curveTop = juce::jmax (1e-9, *std::max_element (curve.begin(), curve.end()));

    // Harmonic tones, for comparison (not when they are what is shown).
    reference.clear();
    const bool harmonic = settings.lowTimbre == "harmonic" && (settings.highTimbre == TimbreSettings::sameId || settings.highTimbre == "harmonic")
                       && juce::approximatelyEqual (settings.octaveCents, 1200.0);
    if (! harmonic)
    {
        const auto h = analysis::presetSpectrum (analysis::SpectrumPreset::harmonic, f0);
        reference = analysis::dissonanceCurve (f0, h, h, grid);
        referenceTop = juce::jmax (1e-9, *std::max_element (reference.begin(), reference.end()));
    }

    if (draggedPartial < 0) // the axis stays put under a dragged partial
    {
        minRatio = 0.8;
        maxRatio = 4.0;
        for (const auto* s : { &low, &high })
            if (! s->empty())
            {
                minRatio = juce::jmin (minRatio, s->front().ratio * 0.8);
                maxRatio = juce::jmax (maxRatio, s->back().ratio * 1.3);
            }
        hoverPartial = -1;
    }
    selectedCents = juce::jmin (selectedCents, range);
    rebuildScale();
    resized();
    repaint();
}

void DissonanceWidget::rebuildScale()
{
    scale = analysis::timbreScale (dips, settings.scaleNotes);
    if (isOctave (scale.periodCents))
        scale.periodCents = 1200.0;
    useScaleButton.setEnabled (scale.stepCents.size() >= 2);
    playScaleButton.setEnabled (scale.stepCents.size() >= 2);

    divisionButtons.clear();
    for (const auto& fit : analysis::bestDivisions (dips, scale.periodCents))
    {
        auto* b = divisionButtons.add (new juce::TextButton (juce::String (fit.divisions)));
        b->setTooltip (utf8 ("Passer tout l'éditeur en ") + juce::String (fit.divisions) + utf8 (" pas égaux pour ") + periodName (scale.periodCents)
                       + utf8 (" : ") + juce::String (fit.meanErrorCents, 1) + utf8 (" c d'écart moyen avec les intervalles consonants (Ctrl+Z pour revenir)"));
        b->onClick = [this, n = fit.divisions]
        {
            useTuning (divisionTuning (n));
        };
        addAndMakeVisible (b);
    }
}

theory::Tuning DissonanceWidget::divisionTuning (int divisions) const
{
    if (isOctave (scale.periodCents))
        return theory::Tuning::equal (divisions);
    // A table, so that the name tells it from the usual N-TET.
    std::vector<double> steps;
    for (int k = 0; k < divisions; ++k)
        steps.push_back (scale.periodCents * k / divisions);
    return theory::Tuning::fromCents ((juce::String (divisions) + " pas pour " + periodName (scale.periodCents)).toStdString(), steps, scale.periodCents);
}

void DissonanceWidget::useTuning (const theory::Tuning& tuning)
{
    state.setTuning (tuning.withConcertA (state.getTuning().concertA()));
}

//==============================================================================
// Measuring a sound

void DissonanceWidget::showMeasureMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, utf8 ("Une note dans un fichier audio…"));
    menu.addItem (2, utf8 ("Le son qui arrive sur l'entrée sidechain"));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (measureButton),
                        [safe = juce::Component::SafePointer<DissonanceWidget> (this)] (int chosen)
                        {
                            if (safe == nullptr)
                                return;
                            if (chosen == 1)
                                safe->measureFile();
                            else if (chosen == 2)
                                safe->measureInput();
                        });
}

void DissonanceWidget::measureFile()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Enregistrement d'une seule note"),
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        {
            message = utf8 ("Format audio non reconnu : ") + file.getFileName();
            repaint();
            return;
        }
        const auto length = static_cast<int> (juce::jmin (static_cast<double> (reader->lengthInSamples), kMeasuredSeconds * reader->sampleRate));
        const int channels = juce::jmax (1, static_cast<int> (reader->numChannels));
        juce::AudioBuffer<float> buffer (channels, length);
        reader->read (buffer.getArrayOfWritePointers(), channels, 0, length);
        std::vector<float> mono (static_cast<std::size_t> (length), 0.0f);
        for (int ch = 0; ch < channels; ++ch)
            juce::FloatVectorOperations::addWithMultiply (mono.data(), buffer.getReadPointer (ch), 1.0f / static_cast<float> (channels), length);

        useMeasured (analysis::measureSpectrum (mono, reader->sampleRate), file.getFileNameWithoutExtension());
    });
}

void DissonanceWidget::measureInput()
{
    auto* processor = findProcessor (*this);
    if (processor == nullptr || listeningEngine != nullptr)
        return;

    // The spectrogram's engine keeps the last samples: listen to the input just long enough to fill them.
    listeningEngine = &processor->getSpectrumEngine();
    sourceBeforeListening = listeningEngine->source.exchange (spectrum::Source::sidechain);
    message = utf8 ("Écoute de l'entrée…");
    repaint();
    juce::Timer::callAfterDelay (500, [safe = juce::Component::SafePointer<DissonanceWidget> (this)]
    {
        if (safe == nullptr || safe->listeningEngine == nullptr)
            return;
        auto& engine = *std::exchange (safe->listeningEngine, nullptr);
        engine.source.store (safe->sourceBeforeListening);
        safe->useMeasured (analysis::measureSpectrum (engine.getRecentSamples(), engine.getSampleRate()), utf8 ("Son mesuré"));
    });
}

void DissonanceWidget::useMeasured (const std::optional<analysis::MeasuredSpectrum>& measured, const juce::String& name)
{
    if (! measured)
    {
        message = utf8 ("Aucun son mesurable : il faut une note seule, assez forte.");
        repaint();
        return;
    }
    changeSettings ([&] (auto& t)
    {
        t.custom = measured->spectrum;
        t.customName = name;
        t.lowTimbre = TimbreSettings::customId;
        t.octaveCents = 1200.0;
    });
    message = name + " : " + juce::String (static_cast<int> (measured->spectrum.size())) + utf8 (" partiels, note mesurée à ")
            + juce::String (measured->fundamentalHz, 1) + " Hz";
    repaint();
}

//==============================================================================
// Sound

bool DissonanceWidget::isMuted() const
{
    return ! SoundSelector::chosenInstrument (*this).has_value();
}

void DissonanceWidget::play (std::vector<analysis::SpectrumNote> notes, double noteSeconds)
{
    auto* processor = findProcessor (*this);
    if (processor == nullptr)
        return;
    if (isMuted())
    {
        message = utf8 ("Le son est coupé (sélecteur « Son » des autres onglets).");
        repaint();
        return;
    }
    auto& engine = processor->getSpectrumEngine();
    const double rate = engine.getSampleRate();
    auto& player = engine.getPreviewPlayer();
    player.setRecording (std::make_shared<const std::vector<float>> (analysis::renderSpectrumNotes (notes, rate, noteSeconds)), rate);
    player.play (0.0);
}

void DissonanceWidget::playInterval (double cents)
{
    const double f0 = lowFrequency();
    play ({ { f0, low, 0.0 }, { f0 * std::exp2 (cents / 1200.0), high, 0.0 } }, 2.0);
}

void DissonanceWidget::playScale()
{
    std::vector<analysis::SpectrumNote> notes;
    auto cents = scale.stepCents;
    cents.push_back (scale.periodCents);
    for (std::size_t i = 0; i < cents.size(); ++i)
        notes.push_back ({ lowFrequency() * std::exp2 (cents[i] / 1200.0), low, 0.32 * static_cast<double> (i) });
    play (std::move (notes), 0.7);
}

//==============================================================================
// Layout

void DissonanceWidget::resized()
{
    auto area = getLocalBounds().reduced (8);

    auto bar = area.removeFromTop (kTopBarHeight).reduced (0, 1);
    const int boxWidth = juce::jlimit (140, 220, bar.getWidth() / 5);
    lowBox.setBounds (bar.removeFromLeft (boxWidth));
    bar.removeFromLeft (6);
    highBox.setBounds (bar.removeFromLeft (boxWidth));
    bar.removeFromLeft (6);
    octaveBox.setBounds (bar.removeFromLeft (92));
    measureButton.setBounds (bar.removeFromRight (116));
    bar.removeFromRight (6);
    stretchLabel.setBounds (bar.removeFromLeft (74));
    stretchSlider.setBounds (bar.withWidth (juce::jmin (bar.getWidth(), 260)));
    area.removeFromTop (6);

    statusArea = area.removeFromBottom (kStatusHeight);
    area.removeFromBottom (4);

    auto side = area.removeFromRight (juce::jlimit (250, 330, area.getWidth() / 3));
    area.removeFromRight (8);

    partialArea = area.removeFromBottom (juce::jlimit (92, 190, area.getHeight() / 3));
    area.removeFromBottom (6);
    curveArea = area;

    // Side panel: divisions at the bottom, the scale above, the list takes the rest.
    divisionArea = side.removeFromBottom (58);
    side.removeFromBottom (6);
    scaleArea = side.removeFromBottom (92);
    side.removeFromBottom (6);
    listArea = side;

    auto s = scaleArea.reduced (8, 6);
    s.removeFromTop (18 + 32); // title, cents (painted)
    s = s.removeFromTop (26);
    notesSlider.setBounds (s.removeFromLeft (78));
    s.removeFromLeft (40);     // "notes" (painted)
    useScaleButton.setBounds (s.removeFromRight (juce::jmin (74, (s.getWidth() - 4) / 2)));
    s.removeFromRight (4);
    playScaleButton.setBounds (s.removeFromRight (74));

    auto d = divisionArea.reduced (8, 6);
    d.removeFromTop (20);
    const int width = divisionButtons.isEmpty() ? 0 : juce::jmin (40, (d.getWidth() + 4) / divisionButtons.size() - 4);
    for (auto* b : divisionButtons)
    {
        b->setBounds (d.removeFromLeft (width));
        d.removeFromLeft (4);
    }

    // Rows of the list: the deepest dips that fit, in ascending order.
    rows.clear();
    auto list = listArea.reduced (6, 6);
    list.removeFromTop (36);
    auto shown = dips;
    const auto fitting = static_cast<std::size_t> (juce::jmax (0, list.getHeight() / kRowHeight));
    if (shown.size() > fitting)
    {
        std::stable_sort (shown.begin(), shown.end(), [] (const auto& a, const auto& b) { return a.prominence > b.prominence; });
        shown.resize (fitting);
        std::stable_sort (shown.begin(), shown.end(), [] (const auto& a, const auto& b) { return a.cents < b.cents; });
    }
    for (const auto& dip : shown)
        rows.push_back ({ list.removeFromTop (kRowHeight), dip.cents });
}

juce::Rectangle<float> DissonanceWidget::plot() const
{
    return curveArea.toFloat().withTrimmedTop (34.0f).withTrimmedBottom (20.0f).withTrimmedLeft (10.0f).withTrimmedRight (10.0f);
}

float DissonanceWidget::xForCents (double cents) const
{
    const auto p = plot();
    return p.getX() + static_cast<float> (cents / range) * p.getWidth();
}

double DissonanceWidget::centsForX (float x) const
{
    const auto p = plot();
    return juce::jlimit (0.0, range, static_cast<double> ((x - p.getX()) / juce::jmax (1.0f, p.getWidth())) * range);
}

float DissonanceWidget::yForRoughness (double roughness) const
{
    const auto p = plot();
    return p.getBottom() - static_cast<float> (roughness / curveTop) * p.getHeight();
}

const ConsonantInterval* DissonanceWidget::dipAt (double cents, float pixels) const
{
    const ConsonantInterval* best = nullptr;
    double distance = pixels / juce::jmax (1.0f, plot().getWidth()) * range;
    for (const auto& d : dips)
        if (const double e = std::abs (d.cents - cents); e <= distance)
        {
            distance = e;
            best = &d;
        }
    return best;
}

juce::Rectangle<float> DissonanceWidget::partialPlot() const
{
    return partialArea.toFloat().withTrimmedTop (18.0f).withTrimmedBottom (16.0f).reduced (10.0f, 0.0f);
}

// Log frequency axis, from under the lowest partial to past the last one.
float DissonanceWidget::xForPartial (double ratio) const
{
    const auto p = partialPlot();
    return p.getX() + static_cast<float> (std::log (ratio / minRatio) / std::log (maxRatio / minRatio)) * p.getWidth();
}

double DissonanceWidget::ratioForX (float x) const
{
    const auto p = partialPlot();
    return minRatio * std::pow (maxRatio / minRatio, juce::jlimit (0.0, 1.0, static_cast<double> ((x - p.getX()) / juce::jmax (1.0f, p.getWidth()))));
}

int DissonanceWidget::partialAt (juce::Point<float> pos) const
{
    const auto p = partialPlot();
    if (! p.expanded (6.0f, 8.0f).contains (pos))
        return -1;
    int best = -1;
    float distance = 7.0f;
    for (std::size_t i = 0; i < low.size(); ++i)
        if (const float e = std::abs (xForPartial (low[i].ratio) - pos.x); e < distance)
        {
            distance = e;
            best = static_cast<int> (i);
        }
    return best;
}

//==============================================================================
// Mouse

void DissonanceWidget::mouseMove (const juce::MouseEvent& e)
{
    hoverCents.reset();
    hoverPartial = partialAt (e.position);
    hoverRow = -1;
    if (curveArea.contains (e.getPosition()))
    {
        const double cents = centsForX (e.position.x);
        const auto* dip = dipAt (cents, 5.0f);
        hoverCents = dip != nullptr ? dip->cents : cents;
    }
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (rows[i].area.contains (e.getPosition()))
        {
            hoverRow = static_cast<int> (i);
            hoverCents = rows[i].cents;
        }
    setMouseCursor (hoverPartial >= 0 ? juce::MouseCursor::DraggingHandCursor
                    : hoverCents      ? juce::MouseCursor::PointingHandCursor
                                      : juce::MouseCursor::NormalCursor);
    repaint();
}

void DissonanceWidget::mouseExit (const juce::MouseEvent&)
{
    hoverCents.reset();
    hoverPartial = hoverRow = -1;
    repaint();
}

void DissonanceWidget::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e);
    if (hoverCents)
    {
        message.clear();
        selectedCents = *hoverCents;
        playInterval (selectedCents);
        repaint();
        return;
    }
    if (hoverPartial < 0)
        return;
    if (e.mods.isPopupMenu())
    {
        if (low.size() > 1)
        {
            auto edited = low;
            edited.erase (edited.begin() + hoverPartial);
            editPartials (edited);
        }
        return;
    }
    draggedPartial = hoverPartial;
}

void DissonanceWidget::mouseDrag (const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (draggedPartial, static_cast<int> (low.size())) || e.getDistanceFromDragStart() < 3)
        return;

    const auto p = partialPlot();
    auto edited = low;
    auto& partial = edited[static_cast<std::size_t> (draggedPartial)];
    double ratio = ratioForX (e.position.x);
    // Shift: free; otherwise a harmonic close to the mouse attracts the partial.
    if (const double whole = std::round (ratio); ! e.mods.isShiftDown() && whole >= 1.0 && std::abs (xForPartial (whole) - e.position.x) < 4.0f)
        ratio = whole;
    partial.ratio = ratio;
    partial.amplitude = juce::jlimit (0.02, 1.0, static_cast<double> ((p.getCentreY() - e.position.y) / (0.5f * p.getHeight())));

    // Follow the partial if it passes another one.
    const auto moved = partial;
    std::stable_sort (edited.begin(), edited.end(), [] (const auto& a, const auto& b) { return a.ratio < b.ratio; });
    draggedPartial = static_cast<int> (std::find (edited.begin(), edited.end(), moved) - edited.begin());
    hoverPartial = draggedPartial;
    editPartials (edited);
}

void DissonanceWidget::mouseUp (const juce::MouseEvent&)
{
    if (draggedPartial < 0)
        return;
    draggedPartial = -1;
    if (settings.lowTimbre == TimbreSettings::customId)
        editPartials (analysis::normaliseSpectrum (low)); // the strongest partial back at full level
}

void DissonanceWidget::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = partialPlot();
    if (! p.contains (e.position) || partialAt (e.position) >= 0 || low.size() >= analysis::kMaxSpectrumPartials)
        return;
    auto edited = low;
    edited.push_back ({ ratioForX (e.position.x),
                        juce::jlimit (0.05, 1.0, static_cast<double> ((p.getCentreY() - e.position.y) / (0.5f * p.getHeight()))) });
    editPartials (analysis::normaliseSpectrum (std::move (edited)));
}

void DissonanceWidget::editPartials (const Spectrum& edited)
{
    changeSettings ([&] (auto& t)
    {
        if (t.lowTimbre != TimbreSettings::customId)
            t.customName = presetName (t.lowTimbre) + utf8 (" modifié");
        t.custom = analysis::stretchSpectrum (edited, 1200.0 * 1200.0 / t.octaveCents); // the stretching is applied again by rebuild()
        t.lowTimbre = TimbreSettings::customId;
    });
}

//==============================================================================
// Painting

void DissonanceWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);
    paintCurve (g);
    paintPartials (g);
    paintIntervals (g);

    juce::String status = message;
    if (status.isEmpty())
    {
        if (hoverPartial >= 0 && hoverPartial < static_cast<int> (low.size()))
        {
            const auto& p = low[static_cast<std::size_t> (hoverPartial)];
            status = utf8 ("Partiel à ") + juce::String (p.ratio, 3) + utf8 (" × la note, niveau ") + juce::String (juce::roundToInt (100.0 * p.amplitude))
                   + utf8 (" %. Glisser : le déplacer ; clic droit : le retirer.");
        }
        else if (hoverCents)
            status = utf8 ("Clic : écouter l'intervalle avec ce timbre.");
        else if (settings.lowTimbre != TimbreSettings::customId)
            for (const auto& p : analysis::spectrumPresets())
                if (settings.lowTimbre == p.id)
                    status = utf8 (p.name) + ". " + utf8 (p.description);
    }
    g.setColour (colours::textDim);
    g.setFont (font (12.0f));
    g.drawText (status, statusArea, juce::Justification::centredLeft);
}

void DissonanceWidget::paintCurve (juce::Graphics& g)
{
    g.setColour (colours::background);
    g.fillRoundedRectangle (curveArea.toFloat(), 5.0f);
    const auto p = plot();
    if (p.getHeight() < 20.0f || curve.empty())
        return;

    // Cents axis
    g.setFont (font (11.0f));
    const int spacing = p.getWidth() * 100.0f / static_cast<float> (range) >= 34.0f ? 100 : 200;
    for (int c = 0; c <= static_cast<int> (range); c += spacing)
    {
        const float x = xForCents (c);
        g.setColour (kGrid);
        g.drawVerticalLine (juce::roundToInt (x), p.getY(), p.getBottom());
        g.setColour (colours::textDim);
        g.drawText (juce::String (c), juce::Rectangle<float> (x - 20.0f, p.getBottom() + 5.0f, 40.0f, 13.0f), juce::Justification::centred);
    }

    const auto pathOf = [&] (const std::vector<double>& values, double top)
    {
        juce::Path path;
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const juce::Point<float> pt (xForCents (grid[i]), yForRoughness (values[i] / top * curveTop));
            if (i == 0)
                path.startNewSubPath (pt);
            else
                path.lineTo (pt);
        }
        return path;
    };

    if (! reference.empty())
    {
        g.setColour (colours::textDim.withAlpha (0.45f));
        g.strokePath (pathOf (reference, referenceTop), juce::PathStrokeType (1.0f));
    }
    const auto path = pathOf (curve, curveTop);
    auto fill = path;
    fill.lineTo (p.getRight(), p.getBottom());
    fill.lineTo (p.getX(), p.getBottom());
    fill.closeSubPath();
    g.setColour (kLow.withAlpha (0.12f));
    g.fillPath (fill);
    g.setColour (kLow);
    g.strokePath (path, juce::PathStrokeType (1.8f));

    // Steps of the current tuning
    const auto& tuning = state.getTuning();
    g.setColour (kHigh);
    for (int s = 0; s <= 4 * theory::kMaxDivisions; ++s)
    {
        const double c = tuning.intervalCents (s);
        if (c > range)
            break;
        g.fillRect (juce::Rectangle<float> (xForCents (c) - 0.75f, p.getBottom() - 5.0f, 1.5f, 9.0f));
    }

    // Dips: dots, and their ratio (or cents) above the plot, the deepest first where they would overlap.
    auto byDepth = dips;
    std::stable_sort (byDepth.begin(), byDepth.end(), [] (const auto& a, const auto& b) { return a.prominence > b.prominence; });
    std::vector<juce::Range<float>> taken;
    for (const auto& d : byDepth)
    {
        const float x = xForCents (d.cents), y = yForRoughness (d.roughness);
        const bool inScale = std::any_of (scale.stepCents.begin(), scale.stepCents.end(), [&] (double c) { return std::abs (c - d.cents) < 0.01; })
                          || std::abs (d.cents - scale.periodCents) < 0.6;
        const auto text = d.hasRatio() ? utf8 (d.ratioText()) : juce::String (juce::roundToInt (d.cents));
        const float half = 0.5f * juce::GlyphArrangement::getStringWidth (juce::Font (font (12.0f, true)), text) + 3.0f;
        const juce::Range<float> span (x - half, x + half);
        if (std::none_of (taken.begin(), taken.end(), [&] (const auto& r) { return r.intersects (span); }))
        {
            taken.push_back (span);
            g.setColour (kDip.withAlpha (0.35f));
            g.drawVerticalLine (juce::roundToInt (x), p.getY() - 1.0f, y);
            g.setColour (inScale ? kDip : colours::textDim);
            g.setFont (font (12.0f, true));
            g.drawText (text, juce::Rectangle<float> (x - half - 4.0f, p.getY() - 15.0f, 2.0f * half + 8.0f, 14.0f), juce::Justification::centred);
        }
        const auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ x, y });
        g.setColour (kDip);
        if (inScale)
            g.fillEllipse (dot);
        else
            g.drawEllipse (dot.reduced (1.0f), 1.5f);
    }

    // Chosen interval, and the one under the mouse
    const auto drawCursor = [&] (double cents, float alpha)
    {
        const float x = xForCents (cents);
        g.setColour (colours::text.withAlpha (alpha));
        g.drawLine (x, p.getY(), x, p.getBottom(), 1.2f);
    };
    drawCursor (selectedCents, 0.45f);
    if (hoverCents)
        drawCursor (*hoverCents, 0.9f);

    // Heading: what is under the cursor
    auto heading = curveArea.reduced (10, 3).removeFromTop (15);
    g.setFont (font (12.0f, true));
    g.setColour (colours::text);
    const double c = shownCents();
    juce::String text = juce::String (juce::roundToInt (c)) + " c";
    if (const auto* d = dipAt (c, 0.5f); d != nullptr && d->hasRatio())
    {
        text << utf8 (" = ") << utf8 (d->ratioText());
        if (const auto name = theory::ji::intervalName ({ d->num, d->den }); ! name.empty())
            text << " (" << utf8 (name).toLowerCase() << ")";
    }
    const double r = analysis::intervalRoughness (lowFrequency(), low, high, c);
    text << utf8 (" : rugosité ") << juce::roundToInt (100.0 * r / curveTop) << utf8 (" % du maximum");
    g.drawText (text, heading, juce::Justification::centredLeft);

    g.setFont (font (11.0f));
    auto legend = heading;
    const auto legendItem = [&] (const juce::String& label, juce::Colour colour)
    {
        const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (font (11.0f)), label)) + 12;
        g.setColour (colour);
        g.drawText (label, legend.removeFromRight (w), juce::Justification::centredRight);
    };
    if (heading.getWidth() > 520)
    {
        legendItem (utf8 ("| pas du tempérament"), kHigh);
        if (! reference.empty())
            legendItem (utf8 ("— son harmonique"), colours::textDim);
    }
}

void DissonanceWidget::paintPartials (juce::Graphics& g)
{
    g.setColour (colours::background);
    g.fillRoundedRectangle (partialArea.toFloat(), 5.0f);
    const auto p = partialPlot();
    if (p.getHeight() < 20.0f)
        return;

    const double shift = std::exp2 (shownCents() / 1200.0);
    const float middle = p.getCentreY(), half = 0.5f * p.getHeight();

    auto heading = partialArea.reduced (10, 2).removeFromTop (15);
    g.setFont (font (12.0f, true));
    g.setColour (kLow);
    g.drawText (utf8 ("Partiels de la note grave"), heading, juce::Justification::centredLeft);
    g.setColour (kHigh);
    g.drawText (utf8 ("de la note aiguë, à ") + juce::String (juce::roundToInt (shownCents())) + " c", heading.withTrimmedLeft (158), juce::Justification::centredLeft);
    if (heading.getWidth() > 500)
    {
        g.setColour (kDip);
        g.setFont (font (11.0f));
        g.drawText (utf8 ("vert : ils se rejoignent"), heading, juce::Justification::centredRight);
    }

    // Axis: multiples of the lower note
    g.setFont (font (10.5f));
    float lastLabel = -100.0f;
    for (int n = 1; n < static_cast<int> (maxRatio) + 1; ++n)
    {
        const float x = xForPartial (n);
        if (x > p.getRight())
            break;
        g.setColour (kGrid);
        g.drawVerticalLine (juce::roundToInt (x), p.getY(), p.getBottom());
        if (x - lastLabel > 24.0f)
        {
            g.setColour (colours::textDim);
            g.drawText (utf8 ("×") + juce::String (n), juce::Rectangle<float> (x - 16.0f, p.getBottom() + 2.0f, 32.0f, 12.0f), juce::Justification::centred);
            lastLabel = x;
        }
    }
    g.setColour (colours::dim);
    g.drawHorizontalLine (juce::roundToInt (middle), p.getX(), p.getRight());

    const auto meets = [&] (double ratio, const Spectrum& other, double otherShift)
    {
        return std::any_of (other.begin(), other.end(), [&] (const auto& o) { return std::abs (1200.0 * std::log2 (o.ratio * otherShift / ratio)) < 8.0; });
    };
    const juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (partialArea);
    for (std::size_t i = 0; i < low.size(); ++i)
    {
        const float x = xForPartial (low[i].ratio), h = static_cast<float> (low[i].amplitude) * half;
        const bool hot = static_cast<int> (i) == hoverPartial;
        g.setColour (hot ? juce::Colours::white : meets (low[i].ratio, high, shift) ? kDip : kLow);
        g.fillRect (juce::Rectangle<float> (x - 1.5f, middle - h, 3.0f, h));
        g.fillEllipse (juce::Rectangle<float> (hot ? 9.0f : 7.0f, hot ? 9.0f : 7.0f).withCentre ({ x, middle - h }));
    }
    for (const auto& partial : high)
    {
        const double ratio = partial.ratio * shift;
        const float x = xForPartial (ratio), h = static_cast<float> (partial.amplitude) * half;
        if (x > p.getRight() + 4.0f)
            continue;
        g.setColour (meets (ratio, low, 1.0) ? kDip : kHigh);
        g.fillRect (juce::Rectangle<float> (x - 1.5f, middle, 3.0f, h));
    }
}

void DissonanceWidget::paintIntervals (juce::Graphics& g)
{
    for (const auto& r : { listArea, scaleArea, divisionArea })
    {
        g.setColour (colours::background);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
    }

    const auto& tuning = state.getTuning();
    const auto title = [&] (juce::Rectangle<int> area, const juce::String& text)
    {
        g.setColour (colours::text);
        g.setFont (font (13.0f, true));
        g.drawText (text, area, juce::Justification::centredLeft);
    };

    // Consonant intervals next to the current tuning
    {
        auto area = listArea.reduced (8, 6);
        title (area.removeFromTop (18), utf8 ("Intervalles consonants"));
        auto line = area.removeFromTop (18);
        g.setFont (font (11.5f));
        if (dips.empty())
        {
            g.setColour (colours::textDim);
            g.drawFittedText (utf8 ("Ce timbre n'a pas assez de partiels pour préférer un intervalle à un autre."), area.removeFromTop (36), juce::Justification::topLeft, 2);
        }
        else
        {
            std::vector<double> steps;
            for (int s = 0; s < tuning.divisions(); ++s)
                steps.push_back (tuning.stepCents (s));
            const auto fit = analysis::fitSteps (dips, steps, tuning.periodCents());
            g.setColour (errorColour (fit.meanErrorCents));
            g.drawText (utf8 ("Écart moyen ") + juce::String (fit.meanErrorCents, 1) + utf8 (" c en ") + utf8 (tuning.name()), line, juce::Justification::centredLeft, true);
        }

        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto* d = dipAt (rows[i].cents, 0.5f);
            if (d == nullptr)
                continue;
            auto r = rows[i].area;
            if (static_cast<int> (i) == hoverRow || std::abs (selectedCents - d->cents) < 0.05)
            {
                g.setColour (colours::dim.withAlpha (static_cast<int> (i) == hoverRow ? 0.8f : 0.45f));
                g.fillRoundedRectangle (r.toFloat(), 3.0f);
            }
            r = r.reduced (4, 0);
            g.setFont (font (12.0f));
            g.setColour (colours::text);
            g.drawText (juce::String (juce::roundToInt (d->cents)) + " c", r.removeFromLeft (46), juce::Justification::centredRight);
            r.removeFromLeft (8);

            const int step = tuning.stepsFromCents (d->cents);
            const double error = tuning.intervalCents (step) - d->cents;
            g.setColour (errorColour (std::abs (error)));
            g.drawText (juce::String (step) + " pas " + signedCents (error), r.removeFromRight (70), juce::Justification::centredRight);

            juce::String name = utf8 (d->ratioText());
            if (d->hasRatio())
                if (const auto known = theory::ji::intervalName ({ d->num, d->den }); ! known.empty())
                    name << "  " << utf8 (known);
            g.setColour (d->hasRatio() ? kDip : colours::textDim);
            g.drawText (name.isEmpty() ? juce::String (utf8 ("—")) : name, r, juce::Justification::centredLeft, true);
        }
    }

    // Scale of the timbre
    {
        auto area = scaleArea.reduced (8, 6);
        title (area.removeFromTop (18), utf8 ("Gamme du timbre"));
        juce::StringArray cents;
        for (const double c : scale.stepCents)
            cents.add (juce::String (juce::roundToInt (c)));
        cents.add ("[" + juce::String (juce::roundToInt (scale.periodCents)) + "]");
        g.setColour (kDip);
        g.setFont (font (12.0f));
        g.drawFittedText (scale.stepCents.size() < 2 ? utf8 ("Aucune : pas d'intervalle consonant net") : cents.joinIntoString ("  "),
                          area.removeFromTop (30), juce::Justification::centredLeft, 2, 0.8f);
        g.setColour (colours::textDim);
        g.drawText ("notes", notesSlider.getBounds().withX (notesSlider.getRight() + 4).withWidth (36), juce::Justification::centredLeft);
    }

    // Equal divisions
    {
        auto area = divisionArea.reduced (8, 6);
        title (area.removeFromTop (18), utf8 ("Divisions égales de ") + periodName (scale.periodCents));
        if (divisionButtons.isEmpty())
        {
            g.setColour (colours::textDim);
            g.setFont (font (12.0f));
            g.drawText (utf8 ("Aucune ne s'en approche nettement"), area, juce::Justification::centredLeft);
        }
    }
}

} // namespace mbox
