#include "TensionPanel.h"

#include "../SoundSupport.h"
#include "../TonalMapComponent.h"
#include "../Widget.h"

#include <algorithm>
#include <cmath>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 22, kLabelHeight = 16, kAxisWidth = 26;
    const juce::Colour kTargetColour { 0xffffd54f };

    enum ShapeId
    {
        shapeNone = 1, // "Courbe cible…" placeholder (draw by hand)
        shapeArc,
        shapeRise,
        shapeFall,
        shapeWaves,
        shapeClear
    };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String number (double v) { return juce::String (v, 2).replaceCharacter ('.', ','); }
} // namespace

// -- Shared helpers ------------------------------------------------------------------

std::vector<theory::PlayedChord> voicedProgression (const AppState& state)
{
    std::vector<theory::PlayedChord> chords;
    const int n = state.getDivisions();
    for (const auto& pc : state.getProgression())
    {
        auto notes = pc.notes;
        if (notes.empty())
            notes = pc.chord.voicing (4 * n + pc.chord.root().value());
        std::sort (notes.begin(), notes.end());
        chords.push_back ({ pc.chord, std::move (notes) });
    }
    return chords;
}

theory::Key functionalKey (const theory::Scale& scale)
{
    const auto steps = scale.type().stepsIn (theory::kDefaultDivisions);
    const bool minorThird = std::find (steps.begin(), steps.end(), 3) != steps.end()
                         && std::find (steps.begin(), steps.end(), 4) == steps.end();
    return { scale.tonic().convertedTo (theory::kDefaultDivisions), minorThird ? theory::Mode::Minor : theory::Mode::Major };
}

theory::TensionSettings tensionSettings (const juce::Component& anyWidget, const AppState& state)
{
    const auto instrument = SoundSelector::chosenInstrument (anyWidget);
    return { instrument == sound::Instrument::guitar ? analysis::Timbre::guitar : analysis::Timbre::piano,
             state.getTensionSensoryWeight() };
}

std::vector<double> chordStartBeats (const AppState& state)
{
    std::vector<double> starts { 0.0 };
    for (const auto& pc : state.getProgression())
        starts.push_back (starts.back() + pc.beats());
    return starts;
}

// -- Panel -------------------------------------------------------------------------

TensionPanel::TensionPanel (AppState& s) : state (s)
{
    shapeBox.addItem (juce::String::fromUTF8 ("Courbe : à dessiner"), shapeNone);
    shapeBox.addItem (juce::String::fromUTF8 ("Arc (climax aux 2/3)"), shapeArc);
    shapeBox.addItem (juce::String::fromUTF8 ("Montée"), shapeRise);
    shapeBox.addItem (juce::String::fromUTF8 ("Détente"), shapeFall);
    shapeBox.addItem (juce::String::fromUTF8 ("Deux vagues"), shapeWaves);
    shapeBox.addSeparator();
    shapeBox.addItem (juce::String::fromUTF8 ("Effacer la courbe"), shapeClear);
    shapeBox.setSelectedId (shapeNone, juce::dontSendNotification);
    shapeBox.setTooltip (juce::String::fromUTF8 ("Forme de la tension voulue. On peut aussi la dessiner en glissant sur le graphique."));
    shapeBox.onChange = [this]
    {
        applyShape (shapeBox.getSelectedId());
        shapeBox.setSelectedId (shapeNone, juce::dontSendNotification);
    };
    addAndMakeVisible (shapeBox);

    weightLeft.setText ("Fonction", juce::dontSendNotification);
    weightRight.setText (juce::String::fromUTF8 ("Rugosité"), juce::dontSendNotification);
    for (auto* l : { &weightLeft, &weightRight })
    {
        l->setFont (juce::FontOptions (11.5f));
        l->setColour (juce::Label::textColourId, colours::textDim);
        addAndMakeVisible (*l);
    }
    weightLeft.setJustificationType (juce::Justification::centredRight);
    weightSlider.setRange (0.0, 1.0, 0.05);
    weightSlider.setValue (state.getTensionSensoryWeight(), juce::dontSendNotification);
    weightSlider.setTooltip (juce::String::fromUTF8 ("Ce qui fait la tension : la fonction tonale (gauche) ou la rugosité du son (droite)."));
    weightSlider.onValueChange = [this] { state.setTensionSensoryWeight (weightSlider.getValue()); };
    addAndMakeVisible (weightSlider);

    completeButton.setTooltip (juce::String::fromUTF8 ("Écrit des accords après la fin de la progression jusqu'au bout de la courbe, "
                                                       "en suivant sa tension et en revenant à la tonique."));
    completeButton.onClick = [this] { complete(); };
    addAndMakeVisible (completeButton);

    refresh();
}

void TensionPanel::refresh()
{
    const auto settings = tensionSettings (*this, state);
    timbre = settings.timbre;
    tensions = theory::progressionTension (voicedProgression (state), state.getTuning(), functionalKey (state.getKey()), settings);
    starts = chordStartBeats (state);
    weightSlider.setValue (state.getTensionSensoryWeight(), juce::dontSendNotification);
    if (hovered >= static_cast<int> (tensions.size()))
        hovered = -1;
    updateButtons();
    repaint();
}

void TensionPanel::checkTimbre()
{
    // The "Son" choice is not part of AppState: follow it when the strip is painted.
    if (tensionSettings (*this, state).timbre != timbre)
        refresh();
}

void TensionPanel::updateButtons()
{
    const auto& curve = state.getTensionCurve();
    completeButton.setEnabled (! curve.empty() && curve.beats() > starts.back());
}

void TensionPanel::resized()
{
    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    completeButton.setBounds (header.removeFromRight (92).reduced (0, 1));
    header.removeFromRight (8);
    shapeBox.setBounds (header.removeFromRight (170).reduced (0, 1));
    header.removeFromRight (10);
    weightRight.setBounds (header.removeFromRight (58));
    weightSlider.setBounds (header.removeFromRight (90));
    weightLeft.setBounds (header.removeFromRight (62));
}

juce::Rectangle<float> TensionPanel::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedTop (kHeaderHeight + 4.0f).withTrimmedBottom (kLabelHeight).withTrimmedLeft (kAxisWidth);
}

juce::Rectangle<float> TensionPanel::labelArea() const
{
    const auto plot = plotArea();
    return { plot.getX(), plot.getBottom(), plot.getWidth(), static_cast<float> (kLabelHeight) };
}

int TensionPanel::totalBeats() const
{
    // Progression + room for the next chord, at least the curve, at least 4 bars, whole bars.
    const int progressionBeats = starts.empty() ? 0 : static_cast<int> (std::ceil (starts.back()));
    const int beats = std::max ({ 16, progressionBeats + 4, state.getTensionCurve().beats() });
    return (beats + 3) / 4 * 4;
}

float TensionPanel::xOfBeat (double beat) const
{
    const auto plot = plotArea();
    return plot.getX() + static_cast<float> (beat / totalBeats()) * plot.getWidth();
}

double TensionPanel::beatAt (float x) const
{
    const auto plot = plotArea();
    return (x - plot.getX()) / juce::jmax (1.0f, plot.getWidth()) * totalBeats();
}

float TensionPanel::yOf (double tension) const
{
    const auto plot = plotArea().reduced (0.0f, 2.0f);
    return plot.getBottom() - static_cast<float> (juce::jlimit (0.0, 1.0, tension)) * plot.getHeight();
}

double TensionPanel::tensionAt (float y) const
{
    const auto plot = plotArea().reduced (0.0f, 2.0f);
    return juce::jlimit (0.0, 1.0, static_cast<double> ((plot.getBottom() - y) / juce::jmax (1.0f, plot.getHeight())));
}

int TensionPanel::chordAt (juce::Point<float> p) const
{
    if (p.x < plotArea().getX())
        return -1;
    const double beat = beatAt (p.x);
    for (std::size_t i = 0; i + 1 < starts.size(); ++i)
        if (beat >= starts[i] && beat < starts[i + 1])
            return static_cast<int> (i);
    return -1;
}

void TensionPanel::paint (juce::Graphics& g)
{
    checkTimbre();

    const auto plot = plotArea();
    const auto& curve = state.getTensionCurve();
    const double w = state.getTensionSensoryWeight();
    const int selected = state.getSelectedChordIndex();
    const int numChords = static_cast<int> (tensions.size());

    // Header: title, then the hovered chord explained, else what the strip shows.
    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    header.setRight (weightLeft.getX() - 6);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("Tension", header.removeFromLeft (64), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (12.0f));
    if (juce::isPositiveAndBelow (hovered, numChords))
    {
        const auto& t = tensions[static_cast<std::size_t> (hovered)];
        const auto& pc = state.getProgression()[static_cast<std::size_t> (hovered)];
        juce::String text = utf8 (pc.symbol) + " : " + number (t.total)
                          + juce::String::fromUTF8 (" = rugosité ") + number (t.sensory)
                          + " (" + analysis::timbreName (timbre) + ", " + state.getTuning().name() + ")"
                          + juce::String::fromUTF8 (" · tonale ") + number (t.tonal) + " (" + utf8 (t.tonalReason) + ")";
        if (! curve.empty())
            text << juce::String::fromUTF8 (" · cible ") << number (curve.over (starts[static_cast<std::size_t> (hovered)], pc.beats()));
        g.setColour (colours::text);
        g.drawText (text, header, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour (colours::textDim);
        g.drawText (curve.empty() ? juce::String::fromUTF8 ("Glisser pour dessiner la courbe voulue (montée, climax, détente) · survol : détail")
                                  : juce::String::fromUTF8 ("Jaune : tension voulue · colonnes : tension mesurée (sombre : rugosité)"),
                    header, juce::Justification::centredLeft, true);
    }

    // Background, grid (bars) and axis.
    g.setColour (colours::panel);
    g.fillRoundedRectangle (plot.expanded (0.0f, 1.0f), 3.0f);
    g.setFont (juce::FontOptions (10.0f));
    for (const double level : { 0.0, 0.5, 1.0 })
    {
        const float y = yOf (level);
        g.setColour (colours::dim.withAlpha (0.6f));
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (colours::textDim);
        g.drawText (juce::String (level, 1).replaceCharacter ('.', ','), juce::Rectangle<float> (0.0f, y - 6.0f, kAxisWidth - 4.0f, 12.0f),
                    juce::Justification::centredRight);
    }
    // Bar lines of the time signature (the curve counts quarter notes), every fourth one darker.
    const double barBeats = static_cast<double> (state.getTimeSignature().barTicks()) / theory::kTicksPerQuarter;
    int barNumber = 1;
    for (double beat = barBeats; beat < totalBeats(); beat += barBeats, ++barNumber)
    {
        g.setColour (colours::dim.withAlpha (barNumber % 4 == 0 ? 0.9f : 0.45f));
        g.drawVerticalLine (juce::roundToInt (xOfBeat (beat)), plot.getY(), plot.getBottom());
    }

    // Where the next chord goes (after the selection, or at the end): the slot the suggestions aim at.
    const int after = juce::isPositiveAndBelow (selected, numChords) ? selected : numChords - 1;
    {
        const double slotStart = starts[static_cast<std::size_t> (after + 1)];
        const double slotBeats = after >= 0 ? state.getProgression()[static_cast<std::size_t> (after)].beats() : 4.0;
        const juce::Rectangle<float> slot (xOfBeat (slotStart), plot.getY(), xOfBeat (slotStart + slotBeats) - xOfBeat (slotStart), plot.getHeight());
        juce::Path outline;
        outline.addRectangle (slot.reduced (1.0f));
        juce::Path dashed;
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (colours::textDim.withAlpha (0.6f));
        g.fillPath (dashed);
    }

    // Measured tension: one column per chord, roughness share at the bottom.
    juce::Path measured;
    for (int i = 0; i < numChords; ++i)
    {
        const auto& t = tensions[static_cast<std::size_t> (i)];
        const float x0 = xOfBeat (starts[static_cast<std::size_t> (i)]) + 1.5f;
        const float x1 = xOfBeat (starts[static_cast<std::size_t> (i) + 1]) - 1.5f;
        const auto colour = t.explained ? functionColour (t.function) : colours::textDim;
        const float yTotal = yOf (t.total), ySensory = yOf (w * t.sensory), yBase = yOf (0.0);

        g.setColour (colour.withAlpha (i == hovered ? 0.55f : 0.38f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, yTotal, x1, ySensory));
        g.setColour (colour.darker (0.9f).withAlpha (i == hovered ? 0.95f : 0.8f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, ySensory, x1, yBase));
        if (i == selected)
        {
            g.setColour (colours::text);
            g.drawRect (juce::Rectangle<float>::leftTopRightBottom (x0, yTotal, x1, yBase), 1.5f);
        }

        const juce::Point<float> centre ((x0 + x1) * 0.5f, yTotal);
        if (i == 0)
            measured.startNewSubPath (centre);
        else
            measured.lineTo (centre);
    }
    g.setColour (colours::text.withAlpha (0.85f));
    g.strokePath (measured, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
    for (int i = 0; i < numChords; ++i)
    {
        const float x = (xOfBeat (starts[static_cast<std::size_t> (i)]) + xOfBeat (starts[static_cast<std::size_t> (i) + 1])) * 0.5f;
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ x, yOf (tensions[static_cast<std::size_t> (i)].total) }));
    }

    // Target curve.
    if (! curve.empty())
    {
        juce::Path target;
        const float step = juce::jmax (2.0f, plot.getWidth() / 400.0f);
        const float end = xOfBeat (curve.beats());
        target.startNewSubPath (plot.getX(), yOf (curve.at (0.0)));
        for (float x = plot.getX() + step; x <= end + 0.5f; x += step)
            target.lineTo (x, yOf (curve.at (beatAt (x))));
        g.setColour (kTargetColour);
        g.strokePath (target, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Chord names under their columns (click: select).
    const auto labels = labelArea();
    g.setFont (juce::FontOptions (11.0f));
    for (int i = 0; i < numChords; ++i)
    {
        const float x0 = xOfBeat (starts[static_cast<std::size_t> (i)]);
        const float x1 = xOfBeat (starts[static_cast<std::size_t> (i) + 1]);
        g.setColour (i == selected ? colours::text : colours::textDim);
        g.drawFittedText (utf8 (state.getProgression()[static_cast<std::size_t> (i)].symbol),
                          juce::Rectangle<float> (x0, labels.getY(), x1 - x0, labels.getHeight()).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }
}

void TensionPanel::mouseMove (const juce::MouseEvent& e)
{
    const int index = chordAt (e.position);
    setMouseCursor (labelArea().contains (e.position) && index >= 0 ? juce::MouseCursor::PointingHandCursor
                    : plotArea().contains (e.position)                ? juce::MouseCursor::CrosshairCursor
                                                                      : juce::MouseCursor::NormalCursor);
    if (index != hovered)
    {
        hovered = index;
        repaint();
    }
}

void TensionPanel::mouseExit (const juce::MouseEvent&)
{
    if (hovered >= 0)
    {
        hovered = -1;
        repaint();
    }
}

void TensionPanel::mouseDown (const juce::MouseEvent& e)
{
    lastDraw.reset();
    if (labelArea().contains (e.position))
    {
        if (const int index = chordAt (e.position); index >= 0)
            state.setSelectedChordIndex (index);
        return;
    }
    if (plotArea().contains (e.position))
        drawTo (e.position);
}

void TensionPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (lastDraw || plotArea().contains (e.getMouseDownPosition().toFloat()))
        drawTo (e.position);
}

void TensionPanel::drawTo (juce::Point<float> p)
{
    auto curve = state.getTensionCurve();
    const int maxBeats = totalBeats();
    const int beat = juce::jlimit (0, maxBeats - 1, static_cast<int> (std::floor (beatAt (p.x))));
    const double value = tensionAt (p.y);

    // A new curve covers the progression (at least 4 bars) at a calm level.
    if (curve.empty())
        curve.values.assign (static_cast<std::size_t> (std::max (16, (static_cast<int> (std::ceil (starts.back())) + 3) / 4 * 4)), 0.2);
    // Drawing past its end lengthens it.
    if (beat >= curve.beats())
        curve.values.resize (static_cast<std::size_t> (beat + 1), curve.values.back());

    // Fill every beat between the previous point and this one (fast drags).
    int fromBeat = beat;
    double fromValue = value;
    if (lastDraw)
    {
        fromBeat = juce::jlimit (0, curve.beats() - 1, static_cast<int> (std::floor (beatAt (lastDraw->x))));
        fromValue = tensionAt (lastDraw->y);
    }
    const int lo = std::min (fromBeat, beat), hi = std::max (fromBeat, beat);
    for (int b = lo; b <= hi; ++b)
    {
        const double f = hi == lo ? 1.0 : static_cast<double> (b - fromBeat) / (beat - fromBeat);
        curve.values[static_cast<std::size_t> (b)] = fromValue + (value - fromValue) * f;
    }
    lastDraw = p;
    state.setTensionCurve (std::move (curve));
}

void TensionPanel::applyShape (int id)
{
    if (id == shapeNone)
        return;
    if (id == shapeClear)
    {
        state.setTensionCurve ({});
        return;
    }

    // Over the progression, at least 8 bars, whole bars.
    const int beats = std::max (32, (static_cast<int> (std::ceil (starts.back())) + 3) / 4 * 4);
    const auto shape = id == shapeArc ? theory::CurveShape::arc
                     : id == shapeRise ? theory::CurveShape::rise
                     : id == shapeFall ? theory::CurveShape::fall
                                       : theory::CurveShape::waves;
    state.setTensionCurve (theory::makeCurve (shape, beats));
}

void TensionPanel::complete()
{
    const auto& curve = state.getTensionCurve();
    const auto& progression = state.getProgression();
    if (curve.empty() || curve.beats() <= starts.back())
        return;

    if (onWillEdit)
        onWillEdit();

    theory::TensionRequest request;
    request.chords = voicedProgression (state);
    request.home = functionalKey (state.getKey());
    request.tuning = state.getTuning();
    request.settings = tensionSettings (*this, state);
    request.after = static_cast<int> (request.chords.size()) - 1;
    // The harmonic rhythm of the last chord (a bar when there is none).
    const int ticksPerChord = progression.empty() ? state.getTimeSignature().barTicks() : progression.back().ticks;
    const int beatsPerChord = juce::jmax (1, juce::roundToInt (static_cast<double> (ticksPerChord) / theory::kTicksPerQuarter));

    const auto added = theory::completeAlongCurve (request, curve, starts.back(), beatsPerChord);
    const int n = state.getDivisions();
    int last = -1;
    for (const auto& a : added)
    {
        const auto& s = a.suggestion;
        ProgressionChord chord { theory::Chord (s.chord.root().convertedTo (n), s.chord.quality()), a.notes,
                                 s.homeNumeral.empty() ? s.numeral : s.homeNumeral, s.symbol };
        chord.ticks = ticksPerChord;
        last = state.appendChord (chord);
    }
    if (last >= 0)
        state.setSelectedChordIndex (last);
}

} // namespace mbox::composition
