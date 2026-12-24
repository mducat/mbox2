#include "IntonationPanel.h"

#include "../../PluginProcessor.h"
#include "../../state/CompositionPerformance.h"
#include "../SoundSupport.h"
#include "../Widget.h"

#include <mbox/theory/ChordTones.h>

#include <algorithm>
#include <cmath>

namespace mbox::composition
{

namespace
{
    constexpr int kRowHeight = 28, kRowGap = 5, kControlRows = 5, kLabelWidth = 64;
    constexpr int kControlsHeight = kControlRows * (kRowHeight + kRowGap) + 4;
    constexpr int kTitleHeight = 20, kNoteHeight = 18, kRemarkHeight = 32, kMessageHeight = 48;

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    /** "+3,9", "−13,7". */
    juce::String signedCents (double cents)
    {
        const auto digits = juce::String (std::abs (cents), 1).replaceCharacter ('.', ',');
        return std::abs (cents) < 0.05 ? digits : juce::String::fromUTF8 (cents > 0.0 ? "+" : "\xe2\x88\x92") + digits;
    }

    juce::String beatsText (double perSecond)
    {
        if (perSecond < 0.05)
            return "aucun";
        return perSecond < 9.95 ? juce::String (perSecond, 1).replaceCharacter ('.', ',') : juce::String (juce::roundToInt (perSecond));
    }
} // namespace

IntonationPanel::IntonationPanel (AppState& s) : state (s)
{
    temperedButton.setTooltip (juce::String::fromUTF8 ("Écouter les hauteurs du tempérament. Change tout de suite, même au milieu d'un accord"));
    pureButton.setTooltip (juce::String::fromUTF8 ("Écouter chaque accord ajusté vers les rapports justes (Play, suivi du DAW, export WAV). "
                                                   "Change tout de suite : les notes qui sonnent glissent vers leur hauteur juste"));
    temperedButton.onClick = [this] { change ([] (AdaptiveIntonation& i) { i.enabled = false; }); };
    pureButton.onClick = [this] { change ([] (AdaptiveIntonation& i) { i.enabled = true; }); };
    addAndMakeVisible (temperedButton);
    addAndMakeVisible (pureButton);

    amountLabel.setText ("Justesse", juce::dontSendNotification);
    limitLabel.setText ("Accords", juce::dontSendNotification);
    anchorLabel.setText ("Hauteur", juce::dontSendNotification);
    for (auto* label : { &amountLabel, &limitLabel, &anchorLabel })
    {
        label->setColour (juce::Label::textColourId, colours::textDim);
        label->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (*label);
    }

    amountSlider.setRange (0.0, 100.0, 1.0);
    amountSlider.setTextValueSuffix (" %");
    amountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
    amountSlider.setColour (juce::Slider::backgroundColourId, colours::dim);
    amountSlider.setColour (juce::Slider::trackColourId, colours::accent);
    amountSlider.setDoubleClickReturnValue (true, 100.0);
    amountSlider.setTooltip (juce::String::fromUTF8 ("Jusqu'où « Juste » ajuste les accords : 100 % = rapports purs, sans battements"));
    amountSlider.onValueChange = [this] { change ([this] (AdaptiveIntonation& i) { i.amount = amountSlider.getValue() / 100.0; }); };
    addAndMakeVisible (amountSlider);

    limitBox.addItem ("Tierces pures", 5);
    limitBox.addItem (juce::String::fromUTF8 ("Septièmes pures aussi"), 7);
    limitBox.setTooltip (juce::String::fromUTF8 ("Tierces pures (5-limite) : 5/4 et 6/5. Septièmes pures aussi (7-limite) : un accord de septième "
                                                 "devient 4:5:6:7, sa septième baisse nettement (31 cents sous le 12-TET)"));
    limitBox.onChange = [this] { change ([this] (AdaptiveIntonation& i) { i.primeLimit = limitBox.getSelectedId(); }); };
    addAndMakeVisible (limitBox);

    anchorBox.addItem ("Stable", 1);
    anchorBox.addItem (juce::String::fromUTF8 ("Notes communes tenues"), 2);
    anchorBox.setTooltip (juce::String::fromUTF8 ("Stable : le morceau garde sa hauteur, une note commune à deux accords peut bouger de quelques cents. "
                                                  "Notes communes tenues : elles ne bougent pas, mais le morceau peut dériver "
                                                  "(I vi ii V I finit un comma plus bas)"));
    anchorBox.onChange = [this]
    {
        change ([this] (AdaptiveIntonation& i)
                { i.anchor = anchorBox.getSelectedId() == 2 ? theory::ji::Anchor::heldNotes : theory::ji::Anchor::steady; });
    };
    addAndMakeVisible (anchorBox);

    compareButton.setTooltip (juce::String::fromUTF8 ("Joue l'accord sélectionné deux fois : tempéré, puis juste"));
    compareButton.onClick = [this] { compare(); };
    addAndMakeVisible (compareButton);

    refresh();
}

void IntonationPanel::change (const std::function<void (AdaptiveIntonation&)>& edit)
{
    auto settings = state.getIntonation();
    edit (settings);
    state.setIntonation (settings);
    refresh(); // a click on the button already on switched it off
}

void IntonationPanel::refresh()
{
    const auto& settings = state.getIntonation();
    const auto& tuning = state.getTuning();
    const int height = heightForWidth (getWidth());

    temperedButton.setToggleState (! settings.enabled, juce::dontSendNotification);
    pureButton.setToggleState (settings.enabled, juce::dontSendNotification);
    amountSlider.setValue (settings.amount * 100.0, juce::dontSendNotification);
    limitBox.setSelectedId (settings.primeLimit, juce::dontSendNotification);
    anchorBox.setSelectedId (settings.anchor == theory::ji::Anchor::heldNotes ? 2 : 1, juce::dontSendNotification);

    const bool possible = theory::ji::canAdapt (tuning);
    for (auto* c : std::initializer_list<juce::Component*> { &pureButton, &amountSlider, &limitBox, &anchorBox })
        c->setEnabled (possible);

    rows.clear();
    remarks.clear();
    title.clear();
    message.clear();
    intonation = {};
    const auto* chord = state.getSelectedChord();
    if (! possible)
        message = juce::String::fromUTF8 ("Ce tempérament ne se répète pas à l'octave : ses accords ne peuvent pas être ajustés.");
    else if (chord == nullptr)
        message = juce::String::fromUTF8 ("Sélectionne un accord pour voir et comparer ses hauteurs justes.");
    else
        intonation = intoneChord (state, state.getSelectedChordIndex());

    if (! intonation.empty())
    {
        const int n = state.getDivisions();
        const auto tones = theory::chordTones (chord->chord, chord->notes, chord->omitted);
        const auto nameOf = [&] (int note)
        {
            const auto pc = theory::PitchClass::fromNote (note, n);
            const bool flats = std::any_of (tones.begin(), tones.end(), [&] (const theory::ChordTone& t)
                                            { return t.degree.find ('b') != std::string::npos && chord->chord.root().transposed (t.step) == pc; });
            return utf8 (pc.name (flats));
        };

        const auto symbol = utf8 (chord->symbol.empty() ? chord->chord.symbol() : chord->symbol);
        title = symbol;
        if (intonation.chord.ratios.size() <= 11) // "36:45:54:64"; beyond, the numbers say nothing
            title << " = " << utf8 (intonation.chord.ratios);

        std::vector<int> seen;
        for (const auto& note : intonation.chord.notes)
        {
            const int pc = tuning.pitchClassOf (note.note).value();
            if (std::find (seen.begin(), seen.end(), pc) != seen.end())
                continue;
            seen.push_back (pc);
            rows.push_back ({ nameOf (note.note), utf8 (note.point.ratio().toString()), theory::ji::centsFor (tuning, intonation, note.note) });
        }

        if (const auto beating = theory::ji::fastestBeating (tuning, intonation, 0.0))
            remarks.add (juce::String::fromUTF8 ("Battements ") + nameOf (beating->low) + juce::String::fromUTF8 (" \xe2\x80\x93 ") + nameOf (beating->high)
                         + juce::String::fromUTF8 (" : ") + beatsText (beating->perSecond) + juce::String::fromUTF8 (" par seconde en tempéré, ")
                         + beatsText (theory::ji::beatsPerSecond (tuning, intonation, *beating, settings.amount)) + " en juste.");
        if (settings.anchor == theory::ji::Anchor::heldNotes)
            remarks.add (juce::String::fromUTF8 ("Dérive du morceau à cet accord : ") + signedCents (intonation.driftCents * settings.amount) + " cents.");
    }
    else if (message.isEmpty())
        message = juce::String::fromUTF8 ("Cet accord n'a pas de notes à ajuster.");

    compareButton.setEnabled (! intonation.empty());
    compareButton.setButtonText (intonation.empty() ? juce::String ("Comparer") : juce::String::fromUTF8 ("Comparer : tempéré, puis juste"));

    repaint();
    if (onHeightChanged && heightForWidth (getWidth()) != height)
        onHeightChanged();
}

void IntonationPanel::compare()
{
    const auto* chord = state.getSelectedChord();
    auto* processor = findProcessor (*this);
    const auto instrument = SoundSelector::chosenInstrument (*this);
    if (chord == nullptr || processor == nullptr || ! instrument || intonation.empty())
        return;
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    constexpr double kSeconds = 2.2;
    auto notes = chord->notes;
    std::sort (notes.begin(), notes.end());
    for (const double amount : { 0.0, state.getIntonation().amount })
    {
        // Written into the frequencies: the comparison does not depend on what is switched on.
        std::vector<double> hz;
        for (const int note : notes)
            hz.push_back (state.getTuning().frequencyOf (note)
                          * std::exp2 (amount * theory::ji::centsFor (state.getTuning(), intonation, note) / 1200.0));
        processor->getSpectrumEngine().getInstruments().playChord (hz, *instrument, 0.75f, amount > 0.0 ? kSeconds : 0.0, kSeconds * 0.95);
    }
}

int IntonationPanel::heightForWidth (int) const
{
    if (rows.empty())
        return kControlsHeight + kMessageHeight;
    return kControlsHeight + kTitleHeight + static_cast<int> (rows.size()) * kNoteHeight + 6 + remarks.size() * kRemarkHeight;
}

void IntonationPanel::resized()
{
    auto area = getLocalBounds();
    const auto nextRow = [&area]
    {
        const auto row = area.removeFromTop (kRowHeight);
        area.removeFromTop (kRowGap);
        return row;
    };
    auto row = nextRow();
    temperedButton.setBounds (row.removeFromLeft ((row.getWidth() - kRowGap) / 2));
    pureButton.setBounds (row.withTrimmedLeft (kRowGap));
    for (const auto& [label, control] : { std::pair<juce::Component*, juce::Component*> { &amountLabel, &amountSlider },
                                          { &limitLabel, &limitBox }, { &anchorLabel, &anchorBox } })
    {
        row = nextRow();
        label->setBounds (row.removeFromLeft (kLabelWidth));
        control->setBounds (row.reduced (0, 1));
    }
    compareButton.setBounds (nextRow());
}

void IntonationPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().withTrimmedTop (kControlsHeight);
    if (rows.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (message, area, juce::Justification::topLeft, 3);
        return;
    }

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawFittedText (title, area.removeFromTop (kTitleHeight), juce::Justification::centredLeft, 1, 0.7f);

    // One line per note: its name, its ratio to the root, and how far it moves from the tuning (middle line).
    const auto& settings = state.getIntonation();
    constexpr double kFullScale = 25.0; // cents at the end of a bar
    for (const auto& r : rows)
    {
        auto line = area.removeFromTop (kNoteHeight);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (colours::text);
        g.drawFittedText (r.name, line.removeFromLeft (38), juce::Justification::centredLeft, 1, 0.7f);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (colours::textDim);
        g.drawFittedText (r.ratio, line.removeFromLeft (42), juce::Justification::centredLeft, 1, 0.7f);

        const double cents = r.cents * settings.amount;
        g.setColour (settings.enabled ? colours::text : colours::textDim);
        g.drawText (signedCents (cents), line.removeFromRight (42), juce::Justification::centredRight);

        const auto track = line.reduced (4, 5).toFloat();
        g.setColour (colours::panel.brighter (0.1f));
        g.fillRoundedRectangle (track, 2.0f);
        const float length = 0.5f * track.getWidth() * static_cast<float> (juce::jlimit (-1.0, 1.0, cents / kFullScale));
        g.setColour (settings.enabled ? colours::accent : colours::textDim);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (track.getCentreX() + juce::jmin (0.0f, length), track.getY(),
                                                                track.getCentreX() + juce::jmax (0.0f, length), track.getBottom()));
        g.setColour (colours::textDim);
        g.fillRect (track.getCentreX() - 0.5f, track.getY() - 2.0f, 1.0f, track.getHeight() + 4.0f);
    }

    area.removeFromTop (6);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    for (const auto& remark : remarks)
        g.drawFittedText (remark, area.removeFromTop (kRemarkHeight), juce::Justification::topLeft, 2, 1.0f);
}

} // namespace mbox::composition
