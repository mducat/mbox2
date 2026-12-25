#include "FormPanel.h"

#include <cctype>
#include <cmath>

namespace mbox::composition
{

namespace
{
    const juce::Colour background { 0xff1d2027 };
    const juce::Colour text       { 0xffe6e6e6 };
    const juce::Colour textDim    { 0xff8a8f99 };
    const juce::Colour warning    { 0xffffb74d };

    constexpr float kPad = 5.0f;
    constexpr float kIndent = 18.0f;
    constexpr int kControlsHeight = 28;

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::String barRange (int startBeat, int beats, int beatsPerBar)
    {
        beatsPerBar = juce::jmax (1, beatsPerBar);
        const int first = startBeat / beatsPerBar + 1;
        const int last = (startBeat + juce::jmax (1, beats) - 1) / beatsPerBar + 1;
        return first == last ? "mes. " + juce::String (first) : "mes. " + juce::String (first) + juce::String::fromUTF8 ("\xe2\x80\x93") + juce::String (last);
    }

    juce::String sectionTitle (const theory::FormSection& s)
    {
        auto title = utf8 (s.label);
        if (s.repeats > 1)
            title << juce::String::fromUTF8 (" \xc3\x97") << s.repeats;
        return title;
    }
} // namespace

juce::Colour sectionColour (const std::string& label)
{
    // A part of a section of the project ("Couplet · A") has the colour of the section.
    if (const auto end = label.find (" \xc2\xb7 "); end != std::string::npos)
        return sectionColour (label.substr (0, end));
    if (label == "Intro" || label == "Coda" || label == "Outro")
        return juce::Colour (0xffb0bec5);
    if (label == "Couplet") return juce::Colour (0xff4fc3f7);
    if (label == "Refrain") return juce::Colour (0xfff06292);
    if (label == "Pont")    return juce::Colour (0xffffd54f);
    static const juce::Colour letters[] { juce::Colour (0xff4fc3f7), juce::Colour (0xff81c784), juce::Colour (0xffffb74d),
                                          juce::Colour (0xffce93d8), juce::Colour (0xff4db6ac), juce::Colour (0xffe57373) };
    if (! label.empty() && label[0] >= 'A' && label[0] <= 'Z' && (label.size() == 1 || label[1] == '\'' || std::isdigit (static_cast<unsigned char> (label[1]))))
    {
        return letters[static_cast<std::size_t> (label[0] - 'A') % std::size (letters)];
    }
    if (label.empty() || label.starts_with ("Passage"))
        return juce::Colour (0xff90a4ae);
    // Any other name: always the same colour for the same name.
    unsigned sum = 0;
    for (const char c : label)
        sum = sum * 31u + static_cast<unsigned char> (c);
    return letters[sum % std::size (letters)];
}

/** The scrolling list: the form, then one entry per section. */
class FormPanel::List final : public juce::Component
{
public:
    explicit List (FormPanel& p) : panel (p) {}

    void layoutRows (int width)
    {
        rows.clear();
        const float textWidth = juce::jmax (50.0f, static_cast<float> (width) - kIndent - kPad);
        const auto& a = panel.analysis;
        float y = 0.0f;

        const auto addRow = [&] (Row row)
        {
            row.headingLayout.createLayout (row.heading, textWidth);
            row.bodyLayout.createLayout (row.body, textWidth);
            row.top = y;
            row.height = kPad + row.headingLayout.getHeight() + (row.body.getText().isEmpty() ? 0.0f : 2.0f + row.bodyLayout.getHeight()) + kPad;
            y += row.height;
            rows.push_back (std::move (row));
        };

        // The form as a whole.
        {
            Row row;
            const juce::FontOptions bold (13.0f, juce::Font::bold);
            if (panel.state.getSections().empty())
            {
                row.heading.append (juce::String::fromUTF8 ("Pas encore de sections. "), bold, text);
                row.heading.append (juce::String::fromUTF8 ("Sélectionne un accord et clique « Nouvelle section » (ou clic droit sur l'accord). "
                                                            "En attendant, le morceau est lu d'un seul tenant :"),
                                    juce::FontOptions (12.5f), textDim);
            }
            else
            {
                row.heading.append (juce::String::fromUTF8 ("Forme : "), bold, text);
                row.heading.append (utf8 (a.sequence), bold, juce::Colour (0xff4fc3f7));
                if (! a.name.empty())
                    row.heading.append (juce::String::fromUTF8 (" \xe2\x80\x94 ") + utf8 (a.name), juce::FontOptions (13.0f), text);
                bool repeated = false;
                for (const auto& s : a.sections)
                    repeated = repeated || s.section.repeats > 1;
                row.heading.append (juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (a.totalBars) + " mesures"
                                        + (repeated ? juce::String::fromUTF8 (" avec les reprises") : juce::String()),
                                    juce::FontOptions (13.0f), textDim);
            }
            for (const auto& r : a.remarks)
                row.body.append (juce::String::fromUTF8 ("\xe2\x80\xa2 ") + utf8 (r) + "\n", juce::FontOptions (12.0f), warning);
            row.colour = juce::Colours::transparentBlack;
            addRow (std::move (row));
        }

        for (std::size_t i = 0; i < a.sections.size(); ++i)
        {
            const auto& s = a.sections[i];
            Row row;
            row.section = static_cast<int> (i);
            row.firstChord = s.section.first;
            row.colour = s.section.label.empty() ? textDim : sectionColour (s.section.label);

            const int startBeat = s.phrases.empty() ? 0 : s.phrases.front().startBeat;
            if (! s.section.label.empty())
                row.heading.append (sectionTitle (s.section) + "  ", juce::FontOptions (13.0f, juce::Font::bold), row.colour);
            auto keys = utf8 (theory::frenchKeyName (s.startKey));
            if (s.endKey != s.startKey)
                keys << juce::String::fromUTF8 (" \xe2\x86\x92 ") << utf8 (theory::frenchKeyName (s.endKey));
            row.heading.append (barRange (startBeat, s.beats, a.beatsPerBar) + juce::String::fromUTF8 (" \xc2\xb7 ")
                                    + juce::String (static_cast<int> (std::round (s.bars))) + (s.bars > 1.0 ? " mesures" : " mesure")
                                    + juce::String::fromUTF8 (" \xc2\xb7 ") + keys,
                                juce::FontOptions (13.0f), text);

            for (std::size_t k = 0; k < s.phrases.size(); ++k)
            {
                const auto& p = s.phrases[k];
                row.body.append ("Phrase " + juce::String (static_cast<int> (k) + 1) + " (" + barRange (p.startBeat, p.beats, a.beatsPerBar) + ") : ",
                                 juce::FontOptions (12.0f), textDim);
                row.body.append (utf8 (p.description) + "\n", juce::FontOptions (12.0f), p.regular ? text : warning);
            }
            for (const auto& r : s.remarks)
                row.body.append (juce::String::fromUTF8 ("\xe2\x80\xa2 ") + utf8 (r) + "\n", juce::FontOptions (12.0f), textDim);
            addRow (std::move (row));
        }

        setSize (width, juce::jmax (1, static_cast<int> (std::ceil (y))));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float width = static_cast<float> (getWidth());
        const int current = panel.currentSection();
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            const auto box = juce::Rectangle<float> (0.0f, row.top, width, row.height);
            const bool isCurrent = row.section >= 0 && row.section == current && ! panel.state.getSections().empty();
            if (isCurrent || (row.section >= 0 && static_cast<int> (i) == hovered))
            {
                g.setColour (juce::Colours::white.withAlpha (isCurrent ? 0.07f : 0.04f));
                g.fillRoundedRectangle (box.reduced (2.0f, 1.0f), 4.0f);
            }
            if (! row.colour.isTransparent())
            {
                g.setColour (row.colour);
                g.fillRoundedRectangle (5.0f, row.top + kPad + 2.0f, 8.0f, 11.0f, 2.0f);
            }

            row.headingLayout.draw (g, { kIndent, row.top + kPad, width - kIndent - kPad, row.headingLayout.getHeight() });
            row.bodyLayout.draw (g, { kIndent, row.top + kPad + row.headingLayout.getHeight() + 2.0f,
                                      width - kIndent - kPad, row.bodyLayout.getHeight() });

            if (i + 1 < rows.size())
            {
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                g.fillRect (kIndent, row.top + row.height - 0.5f, width - kIndent - kPad, 1.0f);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (rowAt (e.position.y)); }
    void mouseExit (const juce::MouseEvent&) override   { setHovered (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int row = rowAt (e.position.y); row >= 0 && rows[static_cast<std::size_t> (row)].section >= 0)
            panel.state.setSelectedChordIndex (rows[static_cast<std::size_t> (row)].firstChord);
    }

private:
    struct Row
    {
        juce::AttributedString heading, body;
        juce::TextLayout headingLayout, bodyLayout;
        juce::Colour colour;
        int section = -1, firstChord = 0;
        float top = 0.0f, height = 0.0f;
    };

    int rowAt (float y) const
    {
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (y >= rows[i].top && y < rows[i].top + rows[i].height)
                return static_cast<int> (i);
        return -1;
    }

    void setHovered (int row)
    {
        if (row >= 0 && rows[static_cast<std::size_t> (row)].section < 0)
            row = -1;
        if (row != hovered)
        {
            hovered = row;
            setMouseCursor (row >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    FormPanel& panel;
    std::vector<Row> rows;
    int hovered = -1;
};

// ---------------------------------------------------------------------------

FormPanel::FormPanel (AppState& s) : state (s), list (std::make_unique<List> (*this))
{
    for (const auto& label : theory::sectionLabels())
        labelBox.addItem (utf8 (label), labelBox.getNumItems() + 1);
    labelBox.setEditableText (true);
    labelBox.setTooltip (juce::String::fromUTF8 ("Nom de la section de l'accord sélectionné (A, B, A', pont, couplet, refrain...), "
                                                 "ou de la prochaine section créée. On peut taper un autre nom."));
    labelBox.onChange = [this] { renameSection(); };
    addAndMakeVisible (labelBox);

    startButton.setTooltip (juce::String::fromUTF8 ("Commence une nouvelle section sur l'accord sélectionné"));
    startButton.onClick = [this] { startSection(); };
    addAndMakeVisible (startButton);

    repeatLabel.setText (juce::String::fromUTF8 ("Jouée"), juce::dontSendNotification);
    phraseLabel.setText ("Phrases", juce::dontSendNotification);
    for (auto* label : { &repeatLabel, &phraseLabel })
    {
        label->setColour (juce::Label::textColourId, textDim);
        label->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (*label);
    }

    repeatBox.addItem (juce::String::fromUTF8 ("1 fois"), 1);
    repeatBox.addItem (juce::String::fromUTF8 ("2 fois (reprise)"), 2);
    repeatBox.addItem (juce::String::fromUTF8 ("3 fois"), 3);
    repeatBox.addItem (juce::String::fromUTF8 ("4 fois"), 4);
    repeatBox.setTooltip (juce::String::fromUTF8 ("Nombre de fois que la section est jouée : à partir de 2, elle est écrite entre "
                                                  "barres de reprise et la lecture la répète"));
    repeatBox.onChange = [this] { setRepeats (repeatBox.getSelectedId()); };
    addAndMakeVisible (repeatBox);

    duplicateButton.setTooltip (juce::String::fromUTF8 ("Copie les accords de la section (et les notes écrites dessus) à la fin du morceau, "
                                                        "comme une nouvelle section du même nom : pour construire un AABA à partir d'un A"));
    duplicateButton.onClick = [this] { duplicateSection(); };
    addAndMakeVisible (duplicateButton);

    removeButton.setTooltip (juce::String::fromUTF8 ("Retire la séparation de section (les accords restent)"));
    removeButton.onClick = [this] { removeSection(); };
    addAndMakeVisible (removeButton);

    phraseBox.addItem ("4 mesures", 4);
    phraseBox.addItem ("8 mesures", 8);
    phraseBox.setTooltip (juce::String::fromUTF8 ("Longueur de phrase attendue : les sections sont découpées en phrases de cette longueur, "
                                                  "ajustées sur les cadences"));
    phraseBox.onChange = [this] { state.setPhraseBars (phraseBox.getSelectedId()); };
    addAndMakeVisible (phraseBox);

    viewport.setViewedComponent (list.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    updateControls();
}

FormPanel::~FormPanel() = default;

void FormPanel::setAnalysis (theory::FormAnalysis newAnalysis)
{
    analysis = std::move (newAnalysis);
    list->layoutRows (viewport.getMaximumVisibleWidth());
    updateControls();
}

int FormPanel::currentSection() const
{
    const int selected = state.getSelectedChordIndex();
    if (selected < 0)
        return -1;
    return theory::sectionOf (state.getSections(), selected);
}

void FormPanel::updateControls()
{
    const auto& sections = state.getSections();
    const int selected = state.getSelectedChordIndex();
    const int numChords = static_cast<int> (state.getProgression().size());
    const int current = currentSection();
    const bool hasCurrent = current >= 0;

    // Start a section on the selected chord (or on the first one for the very first section).
    const int at = selected >= 0 ? selected : (sections.empty() && numChords > 0 ? 0 : -1);
    const bool startsHere = hasCurrent && sections[static_cast<std::size_t> (current)].first == at;
    startButton.setEnabled (at >= 0 && ! startsHere);
    startButton.setButtonText (sections.empty() || at == 0 ? juce::String::fromUTF8 ("Nouvelle section") : juce::String::fromUTF8 ("Section ici"));

    if (hasCurrent)
        labelBox.setText (utf8 (sections[static_cast<std::size_t> (current)].label), juce::dontSendNotification);
    else
        labelBox.setText (utf8 (theory::suggestSectionLabel (sections, at)), juce::dontSendNotification);

    repeatBox.setEnabled (hasCurrent);
    repeatLabel.setEnabled (hasCurrent);
    duplicateButton.setEnabled (hasCurrent);
    removeButton.setEnabled (hasCurrent);
    repeatBox.setSelectedId (hasCurrent ? juce::jlimit (1, 4, sections[static_cast<std::size_t> (current)].repeats) : 0, juce::dontSendNotification);
    phraseBox.setSelectedId (state.getPhraseBars(), juce::dontSendNotification);
    list->repaint();
}

void FormPanel::startSection()
{
    const int numChords = static_cast<int> (state.getProgression().size());
    int at = state.getSelectedChordIndex();
    if (at < 0)
        at = state.getSections().empty() && numChords > 0 ? 0 : -1;
    if (at < 0)
        return;

    auto sections = state.getSections();
    auto label = labelBox.getText().trim().toStdString();
    // The box shows the label of the section being split: take the next letter instead.
    if (const int current = currentSection(); current >= 0 && sections[static_cast<std::size_t> (current)].label == label)
        label = theory::suggestSectionLabel (sections, at);
    if (label.empty())
        label = theory::suggestSectionLabel (sections, at);

    sections.push_back ({ label, at, 1 });
    state.setSections (std::move (sections));
    state.setSelectedChordIndex (at);
    updateControls();
}

void FormPanel::renameSection()
{
    const int current = currentSection();
    const auto label = labelBox.getText().trim().toStdString();
    if (current < 0 || label.empty())
        return;
    auto sections = state.getSections();
    sections[static_cast<std::size_t> (current)].label = label;
    state.setSections (std::move (sections));
}

void FormPanel::setRepeats (int repeats)
{
    const int current = currentSection();
    if (current < 0 || repeats < 1)
        return;
    auto sections = state.getSections();
    sections[static_cast<std::size_t> (current)].repeats = repeats;
    if (onWillEdit)
        onWillEdit();
    state.setSections (std::move (sections));
}

void FormPanel::removeSection()
{
    const int current = currentSection();
    if (current < 0)
        return;
    auto sections = state.getSections();
    sections.erase (sections.begin() + current);
    state.setSections (std::move (sections));
    updateControls();
}

void FormPanel::duplicateSection()
{
    const int current = currentSection();
    if (current < 0)
        return;

    const auto progression = state.getProgression();
    auto sections = state.getSections();
    const int numChords = static_cast<int> (progression.size());
    const int first = sections[static_cast<std::size_t> (current)].first;
    const int last = theory::sectionLast (sections, static_cast<std::size_t> (current), numChords);

    if (onWillEdit)
        onWillEdit();

    // One change: the last chord replaced by itself followed by the copies.
    std::vector<ProgressionChord> chords { progression.back() };
    for (int i = first; i <= last; ++i)
        chords.push_back (progression[static_cast<std::size_t> (i)]);
    state.replaceChords (numChords - 1, numChords - 1, std::move (chords));

    // The notes written over the section come along.
    for (const auto voice : { WrittenVoice::melody, WrittenVoice::bass })
    {
        auto notes = state.getWrittenLine (voice);
        const auto count = notes.size();
        for (std::size_t k = 0; k < count; ++k)
            if (const auto n = notes[k]; n.chordIndex >= first && n.chordIndex <= last)
            {
                auto copy = n;
                copy.chordIndex = numChords + (n.chordIndex - first);
                notes.push_back (copy);
            }
        if (notes.size() != count)
            state.setWrittenLine (voice, std::move (notes));
    }

    sections = state.getSections();
    auto copy = sections[static_cast<std::size_t> (juce::jmin (current, static_cast<int> (sections.size()) - 1))];
    copy.first = numChords;
    copy.repeats = 1;
    sections.push_back (copy);
    state.setSections (std::move (sections));
    state.setSelectedChordIndex (numChords);
    updateControls();
}

void FormPanel::paint (juce::Graphics& g)
{
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
}

void FormPanel::resized()
{
    auto area = getLocalBounds().reduced (6, 4);
    auto controls = area.removeFromTop (kControlsHeight - 4);
    const bool roomy = controls.getWidth() >= 640;
    labelBox.setBounds (controls.removeFromLeft (88).reduced (0, 1));
    controls.removeFromLeft (4);
    startButton.setBounds (controls.removeFromLeft (112).reduced (0, 1));
    controls.removeFromLeft (8);
    repeatLabel.setVisible (roomy);
    if (roomy)
        repeatLabel.setBounds (controls.removeFromLeft (46));
    repeatBox.setBounds (controls.removeFromLeft (120).reduced (0, 1));
    controls.removeFromLeft (6);
    duplicateButton.setBounds (controls.removeFromLeft (80).reduced (0, 1));
    controls.removeFromLeft (4);
    removeButton.setBounds (controls.removeFromLeft (64).reduced (0, 1));
    phraseBox.setBounds (controls.removeFromRight (juce::jmin (100, juce::jmax (0, controls.getWidth()))).reduced (0, 1));
    phraseLabel.setVisible (roomy && controls.getWidth() >= 56);
    if (phraseLabel.isVisible())
        phraseLabel.setBounds (controls.removeFromRight (56));

    area.removeFromTop (4);
    viewport.setBounds (area);
    list->layoutRows (viewport.getMaximumVisibleWidth());
}

} // namespace mbox::composition
