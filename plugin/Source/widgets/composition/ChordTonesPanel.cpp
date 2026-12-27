#include "ChordTonesPanel.h"

#include "../Widget.h"

namespace mbox::composition
{

ChordTonesPanel::IntervalButton::IntervalButton (juce::String d, juce::String n, bool isLit)
    : juce::Button (d + " " + n), degree (std::move (d)), note (std::move (n)), lit (isLit)
{
}

void ChordTonesPanel::IntervalButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat().reduced (1.5f);
    auto fill = lit ? colours::accent.withAlpha (0.85f) : colours::background;
    if (isEnabled() && (over || down))
        fill = lit ? fill.brighter (0.2f) : colours::dim;
    g.setColour (fill);
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (lit ? colours::accent : colours::dim);
    g.drawRoundedRectangle (area, 4.0f, 1.0f);

    const float alpha = isEnabled() || lit ? 1.0f : 0.4f;
    auto text = getLocalBounds().reduced (2, 3);
    g.setColour ((lit ? colours::background : colours::text).withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawFittedText (degree, text.removeFromTop (text.getHeight() / 2 + 1), juce::Justification::centred, 1, 0.7f);
    g.setColour ((lit ? colours::background : colours::textDim).withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (11.0f));
    g.drawFittedText (note, text, juce::Justification::centred, 1, 0.7f);
}

// ---------------------------------------------------------------------------
ChordTonesPanel::ChordTonesPanel (AppState& s) : state (s)
{
    viewport.setViewedComponent (&body, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
    state.addListener (this);
    rebuild();
}

ChordTonesPanel::~ChordTonesPanel()
{
    state.removeListener (this);
}

void ChordTonesPanel::setMaximumHeight (int height)
{
    maximumHeight = juce::jmax (kHeader + kCellHeight + kRowHeight, height);
    updateSize();
}

void ChordTonesPanel::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged | AppState::notationChanged)) != 0)
        rebuild();
}

void ChordTonesPanel::toggleLater (int step, bool add)
{
    // The callback changes the state, which rebuilds the buttons (and deletes the one clicked): defer it.
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ChordTonesPanel> (this), step, add]
                                     {
                                         if (safe != nullptr && safe->onToneToggled)
                                             safe->onToneToggled (step, add);
                                     });
}

void ChordTonesPanel::rebuild()
{
    body.rows.clear();
    body.intervals.clear();
    title = loc ("Sélectionne un accord sur la portée");

    const auto& progression = state.getProgression();
    const int index = state.getSelectedChordIndex();
    if (juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
    {
        const auto& chord = progression[static_cast<std::size_t> (index)];
        const auto symbol = chord.symbol.empty() ? chord.chord.symbol() : chord.symbol;
        title = loc ("Notes de l'accord {0}", symbol);

        const theory::EditableChord edited { chord.chord, chord.notes, chord.omitted, symbol };
        const auto noteName = [&] (const theory::ChordTone& t)
        {
            return juce::String::fromUTF8 (chord.chord.root().transposed (t.step).name (t.degree.find ('b') != std::string::npos).c_str());
        };
        const auto text = [] (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); };
        const auto toneAt = [] (const std::vector<theory::ChordTone>& tones, int step) -> const theory::ChordTone*
        {
            const auto it = std::find_if (tones.begin(), tones.end(), [step] (const theory::ChordTone& t) { return t.step == step; });
            return it != tones.end() ? &*it : nullptr;
        };

        const auto tones = theory::chordTones (chord.chord, chord.notes, chord.omitted);
        for (int step = 0; step < chord.chord.divisions(); ++step)
        {
            const auto* own = toneAt (tones, step);
            const bool heard = own != nullptr && own->present;
            const auto changed = heard ? theory::chordWithoutInterval (edited, step) : theory::chordWithInterval (edited, step);

            // An interval that is not in the chord is named by the part it would play there.
            const auto named = heard ? tones
                                     : (changed ? theory::chordTones (changed->chord, changed->notes, changed->omitted)
                                                : theory::chordTones (chord.chord, chord.notes, { step }));
            const auto* tone = toneAt (named, step);
            if (tone == nullptr)
                continue;

            auto button = std::make_unique<IntervalButton> (text (tone->degree), noteName (*tone), heard);
            auto tip = text (tone->name) + " (" + noteName (*tone) + ")";
            if (changed)
                tip << "\n" << (heard ? loc ("Clic : retirer") : loc ("Clic : ajouter")) << juce::String::fromUTF8 (" \xe2\x86\x92 ") << text (changed->symbol);
            button->setTooltip (tip);
            button->setEnabled (changed.has_value());
            button->onClick = [this, step, heard] { toggleLater (step, ! heard); };
            body.addAndMakeVisible (*button);
            body.intervals.push_back (std::move (button));
        }

        for (const auto& tone : tones)
        {
            Row row { tone, std::make_unique<juce::ToggleButton>() };
            auto& toggle = *row.toggle;
            toggle.setButtonText (text (tone.degree) + "  " + text (tone.name) + "  (" + noteName (tone) + ")");
            toggle.setToggleState (tone.present, juce::dontSendNotification);
            toggle.setEnabled (! tone.present || theory::chordWithoutInterval (edited, tone.step).has_value());
            toggle.setColour (juce::ToggleButton::textColourId, colours::text);
            toggle.setColour (juce::ToggleButton::tickColourId, colours::accent);
            toggle.setTooltip (text (tone.reason));
            toggle.onClick = [this, step = tone.step, &toggle] { toggleLater (step, toggle.getToggleState()); };
            body.addAndMakeVisible (toggle);
            body.rows.push_back (std::move (row));
        }
    }

    updateSize();
    body.resized();
    body.repaint();
    repaint();
}

void ChordTonesPanel::updateSize()
{
    body.setSize (kWidth - viewport.getScrollBarThickness(), body.heightNeeded());
    // The same height whatever the number of tones: the pop-up must not move under the mouse while intervals are added.
    setSize (kWidth, juce::jmin (maximumHeight, kHeader + body.gridHeight() + kRowsShown * kRowHeight + 8));
}

void ChordTonesPanel::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (kHeader));
}

void ChordTonesPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (title, 10, 6, getWidth() - 20, 20, juce::Justification::centredLeft);

    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (loc ("Clique un intervalle pour l'ajouter à l'accord ou l'en retirer. Retirer une note optionnelle allège le voicing sans changer le nom ; "
                           "les autres notes changent l'accord, et son nom suit."),
                      10, 26, getWidth() - 20, 30, juce::Justification::topLeft, 2);
}

// ---------------------------------------------------------------------------
int ChordTonesPanel::Body::gridHeight() const
{
    const int lines = (static_cast<int> (intervals.size()) + kColumns - 1) / kColumns;
    return lines > 0 ? lines * kCellHeight + 12 : 0;
}

int ChordTonesPanel::Body::heightNeeded() const
{
    return gridHeight() + static_cast<int> (rows.size()) * kRowHeight + 8;
}

void ChordTonesPanel::Body::resized()
{
    const int cell = (getWidth() - 12) / kColumns;
    for (std::size_t i = 0; i < intervals.size(); ++i)
        intervals[i]->setBounds (8 + static_cast<int> (i) % kColumns * cell, static_cast<int> (i) / kColumns * kCellHeight + 2, cell, kCellHeight);

    int y = gridHeight();
    for (auto& row : rows)
    {
        row.toggle->setBounds (8, y, getWidth() - 120, 22);
        y += kRowHeight;
    }
}

void ChordTonesPanel::Body::paint (juce::Graphics& g)
{
    for (const auto& row : rows)
    {
        const auto& t = row.tone;
        const int y = row.toggle->getY();

        juce::String status;
        juce::Colour colour = colours::textDim;
        if (! t.present)
        {
            status = t.optional ? loc ("retirée") : loc ("absente");
            colour = t.optional ? colours::secondary : juce::Colours::indianred;
        }
        else if (t.optional)
        {
            status = loc ("optionnelle");
            colour = colours::accent;
        }
        else
            status = loc ("essentielle");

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
