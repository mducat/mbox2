#include "ChordTonesPanel.h"

#include "../Widget.h"

namespace mbox::composition
{

ChordTonesPanel::ChordTonesPanel (AppState& s) : state (s)
{
    state.addListener (this);
    rebuild();
}

ChordTonesPanel::~ChordTonesPanel()
{
    state.removeListener (this);
}

void ChordTonesPanel::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged | AppState::notationChanged)) != 0)
        rebuild();
}

void ChordTonesPanel::rebuild()
{
    rows.clear();
    title = juce::String::fromUTF8 ("Sélectionne un accord sur la portée");

    const auto& progression = state.getProgression();
    const int index = state.getSelectedChordIndex();
    if (juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
    {
        const auto& chord = progression[static_cast<std::size_t> (index)];
        const auto symbol = chord.symbol.empty() ? chord.chord.symbol() : chord.symbol;
        title = juce::String::fromUTF8 ("Notes de l'accord ") + juce::String::fromUTF8 (symbol.c_str());

        for (auto& tone : theory::chordTones (chord.chord, chord.notes, chord.omitted))
        {
            const bool flats = tone.degree.find ('b') != std::string::npos;
            const auto noteName = chord.chord.root().transposed (tone.step).name (flats);

            Row row { tone, std::make_unique<juce::ToggleButton>() };
            auto& toggle = *row.toggle;
            toggle.setButtonText (juce::String::fromUTF8 ((tone.degree + "  " + tone.name + "  (" + noteName + ")").c_str()));
            toggle.setToggleState (tone.present, juce::dontSendNotification);
            toggle.setEnabled (! tone.present || tone.optional); // an essential tone that is heard stays
            toggle.setColour (juce::ToggleButton::textColourId, colours::text);
            toggle.setColour (juce::ToggleButton::tickColourId, colours::accent);
            toggle.setTooltip (juce::String::fromUTF8 (tone.reason.c_str()));
            const int step = tone.step;
            toggle.onClick = [this, step, &toggle]
            {
                const bool putBack = toggle.getToggleState();
                // The callback changes the state, which rebuilds the rows (and deletes this button): defer it.
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ChordTonesPanel> (this), step, putBack]
                                                 {
                                                     if (safe != nullptr && safe->onToneToggled)
                                                         safe->onToneToggled (step, putBack);
                                                 });
            };
            addAndMakeVisible (toggle);
            rows.push_back (std::move (row));
        }
    }

    setSize (kWidth, kHeader + static_cast<int> (rows.size()) * kRowHeight + 8);
    resized();
    repaint();
}

void ChordTonesPanel::resized()
{
    int y = kHeader;
    for (auto& row : rows)
    {
        row.toggle->setBounds (8, y, getWidth() - 120, 22);
        y += kRowHeight;
    }
}

void ChordTonesPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (title, 10, 6, getWidth() - 20, 20, juce::Justification::centredLeft);

    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (juce::String::fromUTF8 ("La tierce (et la septième s'il y en a une) font entendre l'accord. Les notes optionnelles peuvent être "
                                              "retirées pour alléger le voicing (ou laisser la place à la mélodie) sans changer son nom."),
                      10, 26, getWidth() - 20, 30, juce::Justification::topLeft, 2);

    for (const auto& row : rows)
    {
        const auto& t = row.tone;
        const int y = row.toggle->getY();

        juce::String status;
        juce::Colour colour = colours::textDim;
        if (! t.present)
        {
            status = t.optional ? juce::String::fromUTF8 ("retirée") : juce::String::fromUTF8 ("absente");
            colour = t.optional ? colours::secondary : juce::Colours::indianred;
        }
        else if (t.optional)
        {
            status = "optionnelle";
            colour = colours::accent;
        }
        else
            status = "essentielle";

        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (status, getWidth() - 108, y, 100, 22, juce::Justification::centredRight);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (juce::String::fromUTF8 (t.reason.c_str()), 34, y + 21, getWidth() - 44, kRowHeight - 23,
                          juce::Justification::topLeft, 3, 1.0f);

        g.setColour (colours::dim);
        g.drawHorizontalLine (y + kRowHeight - 3, 8.0f, static_cast<float> (getWidth() - 8));
    }
}

} // namespace mbox::composition
