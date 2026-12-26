#include "VoiceLane.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace
{
    using Kind = rhythm::VoiceSound::Kind;
    constexpr int kPitchedBase = 100;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::Colour laneColour (int index)
    {
        static const juce::Colour palette[] { juce::Colour (0xff4fc3f7), juce::Colour (0xffffb74d), juce::Colour (0xff81c784),
                                              juce::Colour (0xffe57373), juce::Colour (0xffba68c8), juce::Colour (0xfffff176),
                                              juce::Colour (0xff4db6ac), juce::Colour (0xfff06292) };
        return palette[static_cast<std::size_t> (index) % std::size (palette)];
    }
} // namespace

int VoiceLane::soundId (const rhythm::VoiceSound& s)
{
    if (s.kind == Kind::drum)
        return static_cast<int> (s.drum) + 1;
    return kPitchedBase + 2 * (static_cast<int> (s.kind) - 1) + (s.guitar ? 1 : 0);
}

rhythm::VoiceSound VoiceLane::soundFromId (int id, const rhythm::VoiceSound& previous)
{
    auto s = previous;
    if (id >= 1 && id <= sound::kNumDrums)
    {
        s.kind = Kind::drum;
        s.drum = static_cast<sound::Drum> (id - 1);
    }
    else if (id >= kPitchedBase && id < kPitchedBase + 6)
    {
        s.kind = static_cast<Kind> ((id - kPitchedBase) / 2 + 1);
        s.guitar = (id - kPitchedBase) % 2 == 1;
    }
    return s;
}

void VoiceLane::fillSoundBox (juce::ComboBox& box)
{
    box.clear (juce::dontSendNotification);
    box.addSectionHeading (loc ("Percussions"));
    for (int d = 0; d < sound::kNumDrums; ++d)
        box.addItem (loc (sound::drumName (static_cast<sound::Drum> (d))), d + 1);
    box.addSectionHeading (loc ("Notes (accordage courant)"));
    box.addItem (loc ("Piano : note fixe"), kPitchedBase + 0);
    box.addItem (loc ("Guitare : note fixe"), kPitchedBase + 1);
    box.addItem (loc ("Piano : basse (fondamentale)"), kPitchedBase + 2);
    box.addItem (loc ("Guitare : basse (fondamentale)"), kPitchedBase + 3);
    box.addItem (loc ("Piano : accords"), kPitchedBase + 4);
    box.addItem (loc ("Guitare : accords"), kPitchedBase + 5);
}

VoiceLane::VoiceLane()
{
    nameLabel.setEditable (false, true, false);
    nameLabel.setColour (juce::Label::textColourId, colours::text);
    nameLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    nameLabel.setTooltip (loc ("Double-clic pour renommer la voix"));
    nameLabel.onTextChange = [this]
    {
        voice.name = nameLabel.getText().toStdString();
        emit();
    };
    addAndMakeVisible (nameLabel);

    fillSoundBox (soundBox);
    soundBox.setTooltip (loc ("Son de la voix : percussion, ou note / basse / accords de la progression"));
    soundBox.onChange = [this]
    {
        voice.sound = soundFromId (soundBox.getSelectedId(), voice.sound);
        emit();
    };
    addAndMakeVisible (soundBox);

    muteButton.setClickingTogglesState (true);
    muteButton.setTooltip (loc ("Couper la voix (mute)"));
    muteButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffc0504d));
    muteButton.onClick = [this] { voice.muted = muteButton.getToggleState(); emit(); };
    addAndMakeVisible (muteButton);

    soloButton.setClickingTogglesState (true);
    soloButton.setTooltip (loc ("N'écouter que cette voix (solo)"));
    soloButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd4a017));
    soloButton.onClick = [this] { voice.solo = soloButton.getToggleState(); emit(); };
    addAndMakeVisible (soloButton);

    volume.setRange (0.0, 1.0, 0.01);
    volume.setTooltip (loc ("Volume de la voix"));
    volume.onDragEnd = [this] { voice.volume = static_cast<float> (volume.getValue()); emit(); };
    addAndMakeVisible (volume);

    removeButton.setTooltip (loc ("Supprimer la voix"));
    removeButton.onClick = [this] { if (onRemove) onRemove(); };
    addAndMakeVisible (removeButton);

    infoLabel.setColour (juce::Label::textColourId, colours::textDim);
    infoLabel.setFont (juce::FontOptions (11.0f));
    infoLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (infoLabel);
}

void VoiceLane::setVoice (const rhythm::Section& s, int i, bool isSelected, const juce::String& noteLabel)
{
    section = s;
    index = i;
    selected = isSelected;
    voice = s.voices[static_cast<std::size_t> (i)];
    weights = rhythm::metricalWeights (s.meter, voice.steps());

    nameLabel.setText (loc (voice.name), juce::dontSendNotification);
    soundBox.setSelectedId (soundId (voice.sound), juce::dontSendNotification);
    muteButton.setToggleState (voice.muted, juce::dontSendNotification);
    soloButton.setToggleState (voice.solo, juce::dontSendNotification);
    if (! volume.isMouseButtonDown())
        volume.setValue (voice.volume, juce::dontSendNotification);

    auto info = loc ("{0} pas  {1} coups", juce::String (voice.steps()), juce::String (rhythm::countOnsets (voice.pattern)));
    if (noteLabel.isNotEmpty())
        info = noteLabel + "  " + info;
    infoLabel.setText (info, juce::dontSendNotification);
    repaint();
}

void VoiceLane::setPlayhead (double q)
{
    if (std::abs (q - playhead) > 1.0e-4)
    {
        playhead = q;
        repaint (grid.expanded (2));
    }
}

void VoiceLane::resized()
{
    auto r = getLocalBounds().reduced (4, 3);
    auto header = r.removeFromLeft (kHeaderWidth - 8);
    r.removeFromLeft (8);
    grid = r;

    auto top = header.removeFromTop (header.getHeight() / 2);
    nameLabel.setBounds (top.removeFromLeft (118));
    soundBox.setBounds (top.reduced (0, 1));

    auto bottom = header.reduced (0, 1);
    muteButton.setBounds (bottom.removeFromLeft (24));
    bottom.removeFromLeft (2);
    soloButton.setBounds (bottom.removeFromLeft (24));
    bottom.removeFromLeft (4);
    volume.setBounds (bottom.removeFromLeft (64));
    removeButton.setBounds (bottom.removeFromRight (22));
    infoLabel.setBounds (bottom);
}

juce::Rectangle<float> VoiceLane::cellBounds (int step) const
{
    const int n = juce::jmax (1, voice.steps());
    const float w = static_cast<float> (grid.getWidth()) / static_cast<float> (n);
    return { static_cast<float> (grid.getX()) + w * static_cast<float> (step), static_cast<float> (grid.getY()), w,
             static_cast<float> (grid.getHeight()) };
}

void VoiceLane::paint (juce::Graphics& g)
{
    const auto colour = laneColour (index);
    g.setColour (selected ? colours::panel.brighter (0.12f) : colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f);
    if (selected)
    {
        g.setColour (colour.withAlpha (0.8f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 5.0f, 1.5f);
    }
    g.setColour (colour);
    g.fillRect (getLocalBounds().toFloat().reduced (1.0f).removeFromLeft (4.0f).reduced (0.0f, 4.0f));

    const int n = voice.steps();
    if (n == 0)
        return;

    const bool audible = section.isAudible (index);
    const double barQ = section.meter.quarterNotes();
    const auto groups = section.meter.groups();

    // Shade the beats (groups of the meter) in alternation.
    const float gx = static_cast<float> (grid.getX()), gw = static_cast<float> (grid.getWidth());
    for (int k = 0, start = 0; k < static_cast<int> (groups.size()); start += groups[static_cast<std::size_t> (k)], ++k)
    {
        const float x0 = gx + gw * static_cast<float> (start) / static_cast<float> (section.meter.numerator);
        const float x1 = gx + gw * static_cast<float> (start + groups[static_cast<std::size_t> (k)]) / static_cast<float> (section.meter.numerator);
        g.setColour (k % 2 == 0 ? juce::Colour (0xff282c35) : juce::Colour (0xff18191e));
        g.fillRect (juce::Rectangle<float> (x0, static_cast<float> (grid.getY()), x1 - x0, static_cast<float> (grid.getHeight())));
        if (k > 0)
        {
            g.setColour (colours::textDim.withAlpha (0.35f));
            g.drawVerticalLine (juce::roundToInt (x0), static_cast<float> (grid.getY()), static_cast<float> (grid.getBottom()));
        }
    }

    const int maxWeight = weights.empty() ? 1 : juce::jmax (1, *std::max_element (weights.begin(), weights.end()));
    const int current = playhead >= 0.0 ? [&]
    {
        int found = -1;
        for (int i = 0; i < n; ++i)
            if (rhythm::stepTime (section, n, i) <= playhead + 1.0e-9)
                found = i;
        return found;
    }() : -1;

    for (int i = 0; i < n; ++i)
    {
        const auto cell = cellBounds (i).reduced (1.5f, 3.0f);

        // Metrical weight as a small bar at the bottom of the cell.
        const float wh = 3.0f + 5.0f * static_cast<float> (weights[static_cast<std::size_t> (i)]) / static_cast<float> (maxWeight);
        g.setColour (colours::dim.withAlpha (0.9f));
        g.fillRect (cell.withTop (cell.getBottom() - wh).reduced (cell.getWidth() * 0.3f, 0.0f));

        g.setColour (colours::dim.withAlpha (0.45f));
        g.drawRoundedRectangle (cell.withTrimmedBottom (9.0f), 3.0f, 1.0f);
    }

    // Hits on top of every cell (swing may move them over the next one).
    for (int i = 0; i < n; ++i)
    {
        const auto st = voice.pattern[static_cast<std::size_t> (i)];
        const auto box = cellBounds (i).reduced (1.5f, 3.0f).withTrimmedBottom (9.0f);
        if (rhythm::isOnset (st))
        {
            // Where the hit really sounds (swing moves the off-beat steps).
            const double t = rhythm::stepTime (section, n, i);
            const float x = gx + gw * static_cast<float> (t / barQ);
            const float cw = box.getWidth();
            auto hitBox = box.withX (x + 1.5f).withWidth (cw);
            auto c = audible ? colour : colours::textDim.withAlpha (0.5f);
            if (st != rhythm::Step::accent)
                c = c.withAlpha (0.65f);
            if (i == current)
                c = c.brighter (0.6f);
            g.setColour (c);
            g.fillRoundedRectangle (hitBox, 3.0f);
            if (st == rhythm::Step::accent)
            {
                g.setColour (juce::Colours::white.withAlpha (0.85f));
                g.drawRoundedRectangle (hitBox.reduced (1.0f), 3.0f, 1.6f);
                g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                g.drawText (">", hitBox, juce::Justification::centred);
            }
        }
    }

    if (playhead >= 0.0)
    {
        const float x = gx + gw * static_cast<float> (playhead / barQ);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawLine (x, static_cast<float> (grid.getY()), x, static_cast<float> (grid.getBottom()), 1.5f);
    }
}

int VoiceLane::stepAt (juce::Point<int> p) const
{
    if (! grid.contains (p) || voice.steps() == 0)
        return -1;
    const int i = static_cast<int> (static_cast<float> (p.x - grid.getX()) * static_cast<float> (voice.steps()) / static_cast<float> (grid.getWidth()));
    return juce::jlimit (0, voice.steps() - 1, i);
}

void VoiceLane::mouseDown (const juce::MouseEvent& e)
{
    if (onSelect)
        onSelect();

    const int i = stepAt (e.getPosition());
    if (i < 0)
        return;

    const auto st = voice.pattern[static_cast<std::size_t> (i)];
    const bool accentClick = e.mods.isPopupMenu() || e.mods.isShiftDown();
    if (accentClick)
        paintValue = st == rhythm::Step::accent ? rhythm::Step::hit : rhythm::Step::accent;
    else
        paintValue = rhythm::isOnset (st) ? rhythm::Step::rest : rhythm::Step::hit;

    painting = true;
    lastPainted = i;
    voice.pattern[static_cast<std::size_t> (i)] = paintValue;
    if (! rhythm::isOnset (st) && rhythm::isOnset (paintValue) && onStepAdded)
        onStepAdded (i);
    repaint();
}

void VoiceLane::mouseDrag (const juce::MouseEvent& e)
{
    if (! painting)
        return;
    const int i = stepAt (e.getPosition());
    if (i < 0 || i == lastPainted)
        return;
    lastPainted = i;
    voice.pattern[static_cast<std::size_t> (i)] = paintValue;
    repaint();
}

void VoiceLane::mouseUp (const juce::MouseEvent&)
{
    if (! painting)
        return;
    painting = false;
    emit();
}

void VoiceLane::emit()
{
    if (onChange)
        onChange (voice);
}

} // namespace mbox
