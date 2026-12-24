#include "NegativePanel.h"

#include "../../state/CompositionLines.h"
#include "../SectionMenu.h"
#include "../SoundSupport.h"
#include "../Widget.h"

#include <mbox/theory/Form.h>
#include <mbox/theory/Modulation.h>
#include <mbox/theory/Substitutions.h>

#include <algorithm>
#include <limits>
#include <tuple>

namespace mbox::composition
{

namespace
{
    constexpr int kControlHeight = 27, kPairsHeight = 32, kRowHeight = 38, kRowGap = 3, kLabelWidth = 46;
    constexpr int kListTop = 4 * kControlHeight + kPairsHeight + 4;
    enum AxisChoice { axisHome = 1, axisLocal };
    enum ScopeChoice { scopeAll = 1, scopeSection, scopeChord };

    const juce::Colour negativeColour { 0xffba68c8 };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    theory::Key keyFromScale (const theory::Scale& scale)
    {
        const auto steps = scale.type().stepsIn (theory::kDefaultDivisions);
        const bool minorThird = std::find (steps.begin(), steps.end(), 3) != steps.end()
                             && std::find (steps.begin(), steps.end(), 4) == steps.end();
        return { scale.tonic().convertedTo (theory::kDefaultDivisions), minorThird ? theory::Mode::Minor : theory::Mode::Major };
    }

    juce::String keyName (const theory::Key& k)
    {
        return utf8 (k.tonic.name (k.prefersFlats())) + (k.mode == theory::Mode::Major ? " majeur" : " mineur");
    }
} // namespace

NegativePanel::NegativePanel (AppState& s) : state (s)
{
    for (auto* label : { &axisLabel, &scopeLabel })
    {
        label->setFont (juce::FontOptions (12.0f));
        label->setColour (juce::Label::textColourId, colours::textDim);
        addAndMakeVisible (*label);
    }
    axisLabel.setText ("Axe", juce::dontSendNotification);
    scopeLabel.setText (juce::String::fromUTF8 ("Port\xc3\xa9" "e"), juce::dontSendNotification);

    axisBox.addItem (juce::String::fromUTF8 ("Tonalit\xc3\xa9 du morceau"), axisHome);
    axisBox.addItem (juce::String::fromUTF8 ("Tonalit\xc3\xa9 locale"), axisLocal);
    axisBox.setSelectedId (axisHome, juce::dontSendNotification);
    axisBox.setTooltip (juce::String::fromUTF8 ("L'axe du miroir passe entre la tonique et la quinte. Tonalit\xc3\xa9 locale : si la progression "
                                                "module, chaque accord est refl\xc3\xa9t\xc3\xa9 dans la tonalit\xc3\xa9 o\xc3\xb9 on l'entend."));

    scopeBox.addItem ("Toute la progression", scopeAll);
    scopeBox.addItem ("Section", scopeSection);
    scopeBox.addItem (juce::String::fromUTF8 ("Accord s\xc3\xa9lectionn\xc3\xa9"), scopeChord);
    scopeBox.setSelectedId (scopeAll, juce::dontSendNotification);
    scopeBox.setTooltip (juce::String::fromUTF8 ("Ce qui est refl\xc3\xa9t\xc3\xa9 : toute la progression, la section (Forme) de l'accord "
                                                 "s\xc3\xa9lectionn\xc3\xa9, ou cet accord seul"));

    for (auto* box : { &axisBox, &scopeBox })
    {
        box->onChange = [this] { refresh(); };
        addAndMakeVisible (*box);
    }

    linesToggle.setButtonText (juce::String::fromUTF8 ("M\xc3\xa9lodie et basse aussi"));
    linesToggle.setToggleState (true, juce::dontSendNotification);
    linesToggle.setTooltip (juce::String::fromUTF8 ("Retourne aussi la m\xc3\xa9lodie et la basse \xc3\xa9" "crites \xc3\xa0 la main, dans leur registre : "
                                                    "ce qui monte descend. Les lignes g\xc3\xa9n\xc3\xa9r\xc3\xa9" "es suivent d'elles-m\xc3\xaames les nouveaux accords."));
    linesToggle.onClick = [this] { stopPreview(); };
    addAndMakeVisible (linesToggle);

    beforeButton.setTooltip (juce::String::fromUTF8 ("\xc3\x89" "couter le passage tel qu'il est \xc3\xa9" "crit"));
    afterButton.setTooltip (juce::String::fromUTF8 ("\xc3\x89" "couter le passage refl\xc3\xa9t\xc3\xa9"));
    writeButton.setTooltip (juce::String::fromUTF8 ("Remplacer les accords coch\xc3\xa9s par leur reflet (Ctrl+Z pour revenir)"));
    beforeButton.onClick = [this] { playPassage (Version::before); };
    afterButton.onClick = [this] { playPassage (Version::after); };
    writeButton.onClick = [this] { write(); };
    for (auto* button : { &beforeButton, &afterButton, &writeButton })
        addAndMakeVisible (*button);

    refresh();
}

std::pair<int, int> NegativePanel::range() const
{
    const int size = static_cast<int> (state.getProgression().size());
    if (size == 0)
        return { -1, -1 };
    const int selected = juce::isPositiveAndBelow (state.getSelectedChordIndex(), size) ? state.getSelectedChordIndex() : 0;
    if (scopeBox.getSelectedId() == scopeChord)
        return { selected, selected };
    if (scopeBox.getSelectedId() == scopeSection)
    {
        const auto& sections = state.getSections();
        if (const int section = theory::sectionOf (sections, selected); section >= 0)
            return { sections[static_cast<std::size_t> (section)].first,
                     theory::sectionLast (sections, static_cast<std::size_t> (section), size) };
    }
    return { 0, size - 1 };
}

void NegativePanel::refresh()
{
    stopPreview();

    const auto& progression = state.getProgression();
    std::vector<std::vector<int>> notes;
    for (const auto& pc : progression)
        notes.push_back (pc.notes);
    if (notes != seenNotes)
    {
        leftAlone.clear();
        seenNotes = std::move (notes);
    }

    // "Section" only makes sense when the selected chord is in one.
    const auto& sections = state.getSections();
    const int section = theory::sectionOf (sections, juce::jmax (0, state.getSelectedChordIndex()));
    const bool inSection = section >= 0 && ! progression.empty();
    if (! inSection && scopeBox.getSelectedId() == scopeSection)
        scopeBox.setSelectedId (scopeAll, juce::dontSendNotification);
    scopeBox.changeItemText (scopeSection, inSection ? "Section " + utf8 (sections[static_cast<std::size_t> (section)].label) : juce::String ("Section"));
    scopeBox.setItemEnabled (scopeSection, inSection);

    compute();
    updateControls();
    hovered = -1;
    setTooltip ({});
    repaint();
    if (onHeightChanged)
        onHeightChanged();
}

void NegativePanel::compute()
{
    rows.clear();
    home = keyFromScale (state.getKey());
    const auto [first, last] = range();
    if (first < 0)
        return;

    const auto& progression = state.getProgression();
    const int n = state.getDivisions();

    std::vector<theory::Key> keys (progression.size(), home);
    if (axisBox.getSelectedId() == axisLocal)
    {
        std::vector<theory::Chord> chords;
        for (const auto& pc : progression)
            chords.push_back (pc.chord);
        for (const auto& region : theory::analyseKeys (chords, home).regions)
            for (int i = region.first; i <= region.last; ++i)
                keys[static_cast<std::size_t> (i)] = region.key;
    }

    std::vector<int> previous = first > 0 ? progression[static_cast<std::size_t> (first - 1)].notes : std::vector<int>();
    for (int i = first; i <= last; ++i)
    {
        const auto& pc = progression[static_cast<std::size_t> (i)];
        const auto& key = keys[static_cast<std::size_t> (i)];
        const auto tonic = key.tonic == home.tonic ? state.getKey().tonic() : key.tonic.convertedTo (n);
        Row row { i, key, tonic, theory::negativeChord (pc.chord, pc.notes, key, tonic), {}, ! leftAlone.contains (i) };
        row.notes = theory::voiceNegativeChord (row.negative, previous);
        previous = row.reflected ? row.notes : pc.notes;
        rows.push_back (std::move (row));
    }
}

bool NegativePanel::lineWritten (WrittenVoice voice) const
{
    const auto& settings = voice == WrittenVoice::bass ? state.getBassLine() : state.getCounterLine();
    return settings.enabled && settings.written && ! state.getWrittenLine (voice).empty();
}

bool NegativePanel::reflectsLines() const { return linesToggle.isEnabled() && linesToggle.getToggleState(); }

std::vector<WrittenNote> NegativePanel::reflectedLine (WrittenVoice voice) const
{
    auto line = state.getWrittenLine (voice);
    const auto rowOf = [this] (const WrittenNote& w) -> const Row*
    {
        const int i = rows.empty() ? -1 : w.chordIndex - rows.front().chord;
        return juce::isPositiveAndBelow (i, static_cast<int> (rows.size())) && rows[static_cast<std::size_t> (i)].reflected
                   ? &rows[static_cast<std::size_t> (i)] : nullptr;
    };

    // The mirror stands in the middle of the line, which stays in its register.
    int low = std::numeric_limits<int>::max(), high = std::numeric_limits<int>::min();
    for (const auto& w : line)
        if (rowOf (w) != nullptr)
        {
            low = juce::jmin (low, w.note);
            high = juce::jmax (high, w.note);
        }
    for (auto& w : line)
        if (const auto* row = rowOf (w))
            w.note = theory::negativeNote (w.note, row->tonic, 0.5 * (low + high));
    return line;
}

void NegativePanel::updateControls()
{
    const bool any = std::any_of (rows.begin(), rows.end(), [] (const Row& r) { return r.reflected; });
    linesToggle.setEnabled (lineWritten (WrittenVoice::melody) || lineWritten (WrittenVoice::bass));
    beforeButton.setEnabled (! rows.empty());
    afterButton.setEnabled (! rows.empty());
    writeButton.setEnabled (any);

    for (const auto& [button, version, text] : { std::tuple { &beforeButton, Version::before, "Avant" },
                                                 std::tuple { &afterButton, Version::after, "Apr\xc3\xa8s" } })
    {
        const bool lit = playing == version;
        button->setIcon (lit ? Icon::stop : Icon::play);
        button->setButtonText (juce::String::fromUTF8 (lit ? "Stop" : text));
    }
}

// -- Layout --------------------------------------------------------------------

int NegativePanel::heightForWidth (int) const
{
    return kListTop + juce::jmax (1, static_cast<int> (rows.size())) * (kRowHeight + kRowGap) - kRowGap;
}

juce::Rectangle<int> NegativePanel::rowBounds (int row) const
{
    return { 0, kListTop + row * (kRowHeight + kRowGap), getWidth(), kRowHeight };
}

int NegativePanel::rowAt (juce::Point<int> p) const
{
    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
        if (rowBounds (i).contains (p))
            return i;
    return -1;
}

void NegativePanel::resized()
{
    auto area = getLocalBounds();
    for (const auto& [label, box] : { std::pair { &axisLabel, &axisBox }, std::pair { &scopeLabel, &scopeBox } })
    {
        auto row = area.removeFromTop (kControlHeight).withTrimmedBottom (3);
        label->setBounds (row.removeFromLeft (kLabelWidth));
        box->setBounds (row);
    }
    linesToggle.setBounds (area.removeFromTop (kControlHeight).withTrimmedBottom (3));
    auto row = area.removeFromTop (kControlHeight).withTrimmedBottom (3);
    const int width = (row.getWidth() - 8) / 3;
    beforeButton.setBounds (row.removeFromLeft (width));
    row.removeFromLeft (4);
    afterButton.setBounds (row.removeFromLeft (width));
    row.removeFromLeft (4);
    writeButton.setBounds (row);
}

void NegativePanel::paint (juce::Graphics& g)
{
    // Which notes swap: the axis of the key.
    const auto pairs = theory::negativePairs (home);
    const juce::String separator = juce::String::fromUTF8 ("   ");
    juce::String text;
    for (std::size_t i = 0; i < pairs.size(); ++i)
        text << utf8 (pairs[i]) << (i == 2 ? juce::String ("\n") : separator);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colours::textDim);
    drawSectionText (g, text.trimEnd(), { 0, 4 * kControlHeight + 1, getWidth(), kPairsHeight });

    if (rows.empty())
    {
        g.drawFittedText (juce::String::fromUTF8 ("Ajoutez des accords pour les refl\xc3\xa9ter."), rowBounds (0), juce::Justification::topLeft, 2);
        return;
    }

    const auto& progression = state.getProgression();
    for (int i = 0; i < static_cast<int> (rows.size()); ++i)
    {
        const auto& row = rows[static_cast<std::size_t> (i)];
        const auto& pc = progression[static_cast<std::size_t> (row.chord)];
        const auto bounds = rowBounds (i);
        const auto r = bounds.toFloat().reduced (0.5f);
        const bool lit = i == playingRow;

        g.setColour (colours::panel.brighter (i == hovered ? 0.2f : 0.08f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (lit ? negativeColour : negativeColour.withAlpha (row.reflected ? 0.35f : 0.12f));
        g.drawRoundedRectangle (r, 5.0f, lit ? 2.0f : 1.0f);

        auto content = bounds.reduced (7, 3);
        const auto box = content.removeFromLeft (14).toFloat().withSizeKeepingCentre (13.0f, 13.0f);
        content.removeFromLeft (7);
        g.setColour (row.reflected ? negativeColour : colours::textDim);
        if (row.reflected)
        {
            g.fillRoundedRectangle (box, 3.0f);
            juce::Path tick;
            tick.startNewSubPath (box.getX() + 3.0f, box.getCentreY());
            tick.lineTo (box.getX() + 5.5f, box.getBottom() - 3.5f);
            tick.lineTo (box.getRight() - 2.5f, box.getY() + 3.5f);
            g.setColour (colours::background);
            g.strokePath (tick, juce::PathStrokeType (1.8f));
        }
        else
            g.drawRoundedRectangle (box, 3.0f, 1.0f);

        const int arrowWidth = 22, half = (content.getWidth() - arrowWidth) / 2;
        const auto before = content.removeFromLeft (half);
        const auto arrow = content.removeFromLeft (arrowWidth);
        const auto drawChord = [&g] (juce::Rectangle<int> area, const juce::String& symbol, const juce::String& numeral, juce::Colour colour)
        {
            g.setColour (colour);
            g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
            g.drawFittedText (symbol, area.removeFromTop (18), juce::Justification::centredLeft, 1, 0.6f);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawFittedText (numeral, area, juce::Justification::centredLeft, 1, 0.7f);
        };
        const auto quality12 = theory::Chord (pc.chord.root().convertedTo (theory::kDefaultDivisions), pc.chord.quality());
        drawChord (before, utf8 (pc.symbol), utf8 (theory::numeralIn (row.key, quality12)), colours::text.withAlpha (row.reflected ? 0.8f : 1.0f));
        g.setColour (colours::textDim.withAlpha (row.reflected ? 1.0f : 0.3f));
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92"), arrow, juce::Justification::centredLeft);
        if (row.reflected)
            drawChord (content, utf8 (row.negative.symbol), utf8 (row.negative.numeral), negativeColour.brighter (0.3f));
    }
}

// -- Mouse ---------------------------------------------------------------------

void NegativePanel::setHovered (int row)
{
    if (row == hovered)
        return;
    hovered = row;
    juce::String text;
    if (row >= 0)
    {
        const auto& r = rows[static_cast<std::size_t> (row)];
        const auto& pc = state.getProgression()[static_cast<std::size_t> (r.chord)];
        const int n = state.getDivisions();
        juce::StringArray swaps;
        std::set<int> done;
        const bool flats = home.mode == theory::Mode::Major || home.prefersFlats();
        for (const int note : pc.notes)
        {
            const auto from = theory::PitchClass::fromNote (note, n);
            if (done.insert (from.value()).second)
                swaps.add (utf8 (from.name (flats)) + juce::String::fromUTF8 (" \xe2\x86\x92 ")
                           + utf8 (theory::negativePitchClass (from, r.tonic).name (flats)));
        }
        text = utf8 (pc.symbol) + juce::String::fromUTF8 (" refl\xc3\xa9t\xc3\xa9 en ") + keyName (r.key) + " : " + utf8 (r.negative.symbol)
             + " (" + swaps.joinIntoString (", ") + juce::String::fromUTF8 (")\nClic : avant puis apr\xc3\xa8s. Case : refl\xc3\xa9ter ou garder cet accord.");
    }
    setTooltip (text);
    setMouseCursor (row >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void NegativePanel::mouseMove (const juce::MouseEvent& e) { setHovered (rowAt (e.getPosition())); }
void NegativePanel::mouseExit (const juce::MouseEvent&) { setHovered (-1); }

void NegativePanel::mouseDown (const juce::MouseEvent& e)
{
    const int i = rowAt (e.getPosition());
    if (i < 0)
        return;
    if (e.x < 26)
    {
        stopPreview();
        const int chord = rows[static_cast<std::size_t> (i)].chord;
        if (! leftAlone.insert (chord).second)
            leftAlone.erase (chord);
        compute(); // the voicings follow each other
        updateControls();
        repaint();
        return;
    }
    playRow (i);
}

// -- Playback ------------------------------------------------------------------

void NegativePanel::playRow (int index)
{
    stopPreview();
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);
    const auto& row = rows[static_cast<std::size_t> (index)];
    playNotes (*this, state, state.getProgression()[static_cast<std::size_t> (row.chord)].notes, std::nullopt, 0.75f, 0.0, 1.0);
    playNotes (*this, state, row.notes, std::nullopt, 0.75f, 1.2, 1.4);
}

void NegativePanel::playPassage (Version version)
{
    const bool again = playing == version;
    stopPreview();
    if (again || rows.empty())
        return;
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    const auto& progression = state.getProgression();
    const double beat = secondsPerBeat ? juce::jlimit (0.15, 2.0, secondsPerBeat()) : 0.5;
    const auto starts = state.chordStartTicks();
    const int from = starts[static_cast<std::size_t> (rows.front().chord)], to = starts[static_cast<std::size_t> (rows.back().chord) + 1];
    const auto seconds = [beat] (int ticks) { return static_cast<double> (ticks) / theory::kTicksPerQuarter * beat; };

    rowEnds.clear();
    for (const auto& row : rows)
    {
        const auto i = static_cast<std::size_t> (row.chord);
        playNotes (*this, state, version == Version::after && row.reflected ? row.notes : progression[i].notes, std::nullopt, 0.7f,
                   seconds (starts[i] - from), seconds (starts[i + 1] - starts[i]) * 0.97);
        rowEnds.push_back (seconds (starts[i + 1] - from));
    }
    for (const auto voice : { WrittenVoice::melody, WrittenVoice::bass })
    {
        if (! lineWritten (voice))
            continue;
        const auto line = version == Version::after && reflectsLines() ? reflectedLine (voice) : state.getWrittenLine (voice);
        for (const auto& h : lineAsMotif (line, starts)) // ties joined
        {
            const int a = juce::jmax (from, h.start), b = juce::jmin (to, h.start + h.length);
            if (b > a)
                playNotes (*this, state, { h.note }, std::nullopt, 0.8f, seconds (a - from), seconds (b - a) * 0.95);
        }
    }

    playing = version;
    playStartMs = juce::Time::getMillisecondCounterHiRes();
    playSeconds = seconds (to - from);
    playingRow = 0;
    startTimerHz (30);
    updateControls();
    repaint();
}

void NegativePanel::stopPreview()
{
    if (playing == Version::none)
        return;
    stopTimer();
    stopAllNotes (*this);
    playing = Version::none;
    playingRow = -1;
    updateControls();
    repaint();
}

void NegativePanel::timerCallback()
{
    const double t = (juce::Time::getMillisecondCounterHiRes() - playStartMs) / 1000.0;
    if (t >= playSeconds)
    {
        // Ended by itself: let the last chord ring.
        stopTimer();
        playing = Version::none;
        playingRow = -1;
        updateControls();
        repaint();
        return;
    }
    const auto row = static_cast<int> (std::upper_bound (rowEnds.begin(), rowEnds.end(), t) - rowEnds.begin());
    if (row != playingRow)
    {
        playingRow = row;
        repaint();
    }
}

// -- Writing -------------------------------------------------------------------

void NegativePanel::write()
{
    if (std::none_of (rows.begin(), rows.end(), [] (const Row& r) { return r.reflected; }))
        return;
    stopPreview();
    if (onWillPlay)
        onWillPlay();

    // Everything is read before the first change: refresh() rebuilds the rows.
    const bool lines = reflectsLines();
    const bool melody = lines && lineWritten (WrittenVoice::melody), bass = lines && lineWritten (WrittenVoice::bass);
    auto melodyNotes = reflectedLine (WrittenVoice::melody), bassNotes = reflectedLine (WrittenVoice::bass);
    const int first = rows.front().chord, last = rows.back().chord;
    std::vector<ProgressionChord> chords;
    for (const auto& row : rows)
    {
        const auto& original = state.getProgression()[static_cast<std::size_t> (row.chord)];
        if (! row.reflected)
        {
            chords.push_back (original);
            continue;
        }
        ProgressionChord chord { row.negative.chord, row.notes, row.negative.numeral, row.negative.symbol };
        chord.ticks = original.ticks;
        chords.push_back (std::move (chord));
    }

    const int selected = state.getSelectedChordIndex();
    const AppState::NamedUndoStep step (state, "\xc3\xa9" "crire l'harmonie n\xc3\xa9gative");
    state.replaceChords (first, last, std::move (chords));
    if (melody)
        state.setWrittenLine (WrittenVoice::melody, std::move (melodyNotes));
    if (bass)
        state.setWrittenLine (WrittenVoice::bass, std::move (bassNotes));
    state.setSelectedChordIndex (selected);
}

} // namespace mbox::composition
