#include "FamousPanel.h"

#include "../SectionMenu.h"
#include "../SoundSupport.h"
#include "../TonalMapWidget.h"
#include "../Widget.h"
#include "ChordTextDialog.h"

namespace mbox::composition
{

namespace
{
    constexpr int kTitleHeight = 18, kFoundHeight = 40, kGap = 5, kBoxHeight = 26, kHintHeight = 18;
    constexpr int kLineHeight = 15, kInsertSize = 20;
    constexpr int kAllFamilies = 1;

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::Colour familyColour (theory::ProgressionFamily family)
    {
        switch (family)
        {
            case theory::ProgressionFamily::Jazz:        return juce::Colour (0xffffb74d); // orange
            case theory::ProgressionFamily::Blues:       return juce::Colour (0xff4fc3f7); // blue
            case theory::ProgressionFamily::Pop:         return juce::Colour (0xfff06292); // pink
            case theory::ProgressionFamily::Traditional: return juce::Colour (0xff81c784); // green
        }
        return colours::accent;
    }

    juce::String keyName (const theory::Key& k)
    {
        return utf8 (k.tonic.name (k.prefersFlats())) + (k.mode == theory::Mode::Major ? " majeur" : " mineur");
    }

    /** Long grids take two lines. */
    int chordLines (const juce::String& chords) { return chords.length() > 44 ? 2 : 1; }
    int cardHeight (const juce::String& chords) { return 62 + chordLines (chords) * kLineHeight; }

    /** "C7 ×4 | F7 ×2 | Dm7 G7": the chords bar by bar, the same bar in a row written once. */
    juce::String barsText (const theory::ParsedProgression& parsed, int barTicks)
    {
        juce::StringArray bars;
        std::vector<int> times;
        juce::String bar;
        int t = 0;
        for (const auto& c : parsed.chords)
        {
            bar << (bar.isEmpty() ? "" : " ") << utf8 (c.symbol.text);
            t += c.ticks;
            if (t % juce::jmax (1, barTicks) != 0)
                continue;
            if (! bars.isEmpty() && bars[bars.size() - 1] == bar)
                ++times.back();
            else
            {
                bars.add (bar);
                times.push_back (1);
            }
            bar.clear();
        }
        for (int i = 0; i < bars.size(); ++i)
            if (const int n = times[static_cast<std::size_t> (i)]; n > 1)
                bars.set (i, bars[i] + utf8 (" ×") + juce::String (n));
        return bars.joinIntoString (" | ");
    }
} // namespace

std::vector<theory::FamousMatch> famousIn (const AppState& state)
{
    std::vector<theory::Chord> chords;
    std::vector<int> ticks;
    for (const auto& c : state.getProgression())
    {
        chords.push_back (c.chord);
        ticks.push_back (c.ticks);
    }
    return theory::recogniseFamous (chords, ticks, state.getTimeSignature());
}

juce::String famousSummary (const std::vector<theory::FamousMatch>& matches, int maxNames)
{
    juce::StringArray names;
    for (const auto& m : matches)
        names.addIfNotAlreadyThere (utf8 (m.progression->name) + " (" + keyName (m.key) + ")");
    const int others = names.size() - maxNames;
    if (others > 0)
        names.removeRange (maxNames, others);
    return names.joinIntoString (", ") + (others > 0 ? "..." : "");
}

FamousPanel::FamousPanel (AppState& s) : state (s)
{
    familyBox.addItem ("Tous les styles", kAllFamilies);
    for (const auto family : { theory::ProgressionFamily::Jazz, theory::ProgressionFamily::Blues,
                               theory::ProgressionFamily::Pop, theory::ProgressionFamily::Traditional })
        familyBox.addItem (utf8 (theory::familyName (family)), kAllFamilies + 1 + static_cast<int> (family));
    familyBox.setSelectedId (kAllFamilies, juce::dontSendNotification);
    familyBox.setTooltip (utf8 ("Style des progressions affichées"));
    familyBox.onChange = [this]
    {
        rebuildCards();
        if (onHeightChanged)
            onHeightChanged();
    };
    addAndMakeVisible (familyBox);

    tonicBox.setTooltip (utf8 ("Tonique sur laquelle écrire les progressions. « Tonalité du morceau » : une progression mineure "
                               "dans un morceau majeur s'écrit dans le ton relatif, et inversement."));
    tonicBox.onChange = familyBox.onChange; // the cards may take more or fewer lines
    addAndMakeVisible (tonicBox);

    addAndMakeVisible (view);
    refresh();
}

void FamousPanel::fillTonicBox()
{
    const int id = juce::jmax (1, tonicBox.getSelectedId());
    tonicBox.clear (juce::dontSendNotification);
    tonicBox.addItem (utf8 ("Tonalité du morceau"), 1);
    for (int pc = 0; pc < theory::kDefaultDivisions; ++pc)
    {
        const theory::PitchClass tonic (pc);
        const auto sharp = utf8 (tonic.name (false)), flat = utf8 (tonic.name (true));
        tonicBox.addItem ("En " + (sharp == flat ? sharp : sharp + " / " + flat), pc + 2);
    }
    tonicBox.setSelectedId (id, juce::dontSendNotification);
}

theory::Key FamousPanel::keyFor (const theory::FamousProgression& p) const
{
    if (const int id = tonicBox.getSelectedId(); id >= 2)
        return { theory::PitchClass (id - 2), p.mode };
    return theory::keyForProgression (p, TonalMapWidget::keyFromScale (state.getKey()));
}

void FamousPanel::refresh()
{
    fillTonicBox(); // the note naming may have changed
    found.clear();
    for (const auto& m : famousIn (state))
        found.push_back ({ m, {} });
    rebuildCards();
    if (onHeightChanged)
        onHeightChanged();
}

void FamousPanel::rebuildCards()
{
    hovered = hoveredFound = -1;
    view.setTooltip ({});
    cards.clear();
    const int family = familyBox.getSelectedId() - kAllFamilies - 1;
    const auto& meter = state.getTimeSignature();
    for (const auto& p : theory::famousProgressions())
        if (family < 0 || static_cast<int> (p.family) == family)
            cards.push_back ({ &p, barsText (theory::realiseFamous (p, keyFor (p).tonic, meter), meter.barTicks()), {}, {} });
    layoutContent();
    repaint();
}

int FamousPanel::foundHeight() const
{
    return kTitleHeight + juce::jmax (1, static_cast<int> (found.size())) * (found.empty() ? kHintHeight : kFoundHeight + kGap) + kGap;
}

int FamousPanel::heightForWidth (int) const
{
    int height = foundHeight() + kTitleHeight + 2 * (kBoxHeight + kGap) + kHintHeight;
    for (const auto& c : cards)
        height += cardHeight (c.chords) + kGap;
    return height;
}

void FamousPanel::layoutContent()
{
    view.setBounds (getLocalBounds());
    const int width = getWidth();
    int y = kTitleHeight;
    for (auto& f : found)
    {
        f.bounds = { 0, y, width, kFoundHeight };
        y += kFoundHeight + kGap;
    }
    y = foundHeight() + kTitleHeight;
    familyBox.setBounds (0, y, width, kBoxHeight);
    y += kBoxHeight + kGap;
    tonicBox.setBounds (0, y, width, kBoxHeight);
    y += kBoxHeight + kGap + kHintHeight;
    for (auto& c : cards)
    {
        c.bounds = { 0, y, width, cardHeight (c.chords) };
        c.insertBounds = { width - kInsertSize - 5, y + 5, kInsertSize, kInsertSize };
        y += c.bounds.getHeight() + kGap;
    }
    familyBox.toFront (false);
    tonicBox.toFront (false);
    view.repaint();
}

void FamousPanel::resized() { layoutContent(); }

juce::String FamousPanel::foundText (const theory::FamousMatch& m) const
{
    const int bar = juce::jmax (1, state.getTimeSignature().barTicks());
    const int from = m.startTick / bar + 1, to = juce::jmax (from, (m.endTick - 1) / bar + 1);
    juce::String text = keyName (m.key) + utf8 (" · ");
    text << (from == to ? "mesure " + juce::String (from) : "mesures " + juce::String (from) + utf8 (" à ") + juce::String (to));
    if (m.repeats > 1)
        text << utf8 (" · ×") << m.repeats;
    if (! m.exact)
        text << utf8 (" · variante");
    return text;
}

juce::String FamousPanel::explanation (int index) const
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return {};
    const auto& c = cards[static_cast<std::size_t> (index)];
    juce::String text = utf8 (c.progression->name) + " en " + keyName (keyFor (*c.progression)) + " : " + utf8 (c.progression->description)
                      + "\n" + c.chords;
    if (! c.progression->examples.empty())
        text << "\nExemples : " << utf8 (c.progression->examples);
    return text;
}

void FamousPanel::paint (juce::Graphics& g)
{
    const int library = foundHeight();
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("Dans ce morceau", 0, 0, getWidth(), kTitleHeight, juce::Justification::topLeft);
    g.drawText (utf8 ("Bibliothèque"), 0, library, getWidth(), kTitleHeight, juce::Justification::topLeft);

    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    if (found.empty())
        g.drawFittedText (state.getProgression().empty() ? utf8 ("Pas encore d'accords.") : utf8 ("Aucune progression célèbre reconnue."),
                          0, kTitleHeight, getWidth(), kHintHeight, juce::Justification::centredLeft, 1, 0.7f);
    g.drawFittedText (utf8 ("Clic : écouter  ·  + : insérer"),
                      0, library + kTitleHeight + 2 * (kBoxHeight + kGap) - 3, getWidth(), kHintHeight, juce::Justification::centredLeft, 1, 0.7f);
}

void FamousPanel::Cards::paint (juce::Graphics& g)
{
    for (std::size_t i = 0; i < panel.found.size(); ++i)
    {
        const auto& f = panel.found[i];
        const auto colour = familyColour (f.match.progression->family);
        const bool isHovered = static_cast<int> (i) == panel.hoveredFound;
        const auto r = f.bounds.toFloat().reduced (0.5f);
        g.setColour (colour.withAlpha (isHovered ? 0.28f : 0.16f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f);

        auto content = f.bounds.reduced (10, 3);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawFittedText (utf8 (f.match.progression->name), content.removeFromTop (18), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (colours::textDim.brighter (0.3f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (panel.foundText (f.match), content, juce::Justification::centredLeft, 1, 0.7f);
    }

    for (std::size_t i = 0; i < panel.cards.size(); ++i)
    {
        const auto& card = panel.cards[i];
        const auto& p = *card.progression;
        const auto colour = familyColour (p.family);
        const bool isHovered = static_cast<int> (i) == panel.hovered;
        const bool isHeard = card.progression == panel.heard;
        const auto r = card.bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.2f : 0.08f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isHeard ? colour : colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 5.0f, isHeard ? 2.0f : 1.0f);

        auto content = card.bounds.reduced (9, 4);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawFittedText (utf8 (p.name), content.removeFromTop (20).withTrimmedRight (kInsertSize + 2), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (utf8 (p.numerals), content.removeFromTop (16), juce::Justification::centredLeft, 1, 0.65f);
        g.setColour (colours::text.withAlpha (0.85f));
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (card.chords, content.removeFromTop (chordLines (card.chords) * kLineHeight + 2),
                          juce::Justification::centredLeft, chordLines (card.chords), 0.75f);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (utf8 (p.examples), content, juce::Justification::centredLeft, true);

        // "+" insert button.
        const auto plus = card.insertBounds.toFloat();
        g.setColour (isHovered ? colour : colours::dim);
        g.fillEllipse (plus);
        g.setColour (isHovered ? colours::background : colours::text);
        const auto c = plus.getCentre();
        g.fillRect (juce::Rectangle<float> (9.0f, 2.0f).withCentre (c));
        g.fillRect (juce::Rectangle<float> (2.0f, 9.0f).withCentre (c));
    }
}

namespace
{
    template <typename Items>
    int itemAt (const Items& items, juce::Point<int> p)
    {
        for (std::size_t i = 0; i < items.size(); ++i)
            if (items[i].bounds.contains (p))
                return static_cast<int> (i);
        return -1;
    }
}

void FamousPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int card = itemAt (panel.cards, e.getPosition()), foundItem = itemAt (panel.found, e.getPosition());
    panel.setHovered (card, foundItem);
    setMouseCursor (card >= 0 || foundItem >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void FamousPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1, -1); }

void FamousPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    if (const int f = itemAt (panel.found, e.getPosition()); f >= 0)
        panel.show (f);
    else if (const int i = itemAt (panel.cards, e.getPosition()); i >= 0)
    {
        if (panel.cards[static_cast<std::size_t> (i)].insertBounds.expanded (2).contains (e.getPosition()))
            panel.insert (i);
        else if (e.getNumberOfClicks() < 2)
            panel.preview (i);
    }
}

void FamousPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = itemAt (panel.cards, e.getPosition());
    if (i >= 0 && ! panel.cards[static_cast<std::size_t> (i)].insertBounds.expanded (2).contains (e.getPosition()))
        panel.insert (i);
}

void FamousPanel::setHovered (int card, int foundItem)
{
    if (card == hovered && foundItem == hoveredFound)
        return;
    hovered = card;
    hoveredFound = foundItem;
    if (juce::isPositiveAndBelow (foundItem, static_cast<int> (found.size())))
        view.setTooltip (utf8 (found[static_cast<std::size_t> (foundItem)].match.progression->description)
                         + utf8 ("\nClic : aller à cet endroit de la partition"));
    else
        view.setTooltip (explanation (card));
    view.repaint();
}

void FamousPanel::preview (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    const auto* p = cards[static_cast<std::size_t> (index)].progression;
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (heard == p && now < heardUntilMs) // a second click stops it
    {
        heard = nullptr;
        view.repaint();
        return;
    }

    const double beat = secondsPerBeat ? juce::jlimit (0.15, 2.0, secondsPerBeat()) : 0.5;
    double t = 0.0;
    for (const auto& c : voiceTypedChords (state, theory::realiseFamous (*p, keyFor (*p).tonic, state.getTimeSignature()), {}))
    {
        const double length = c.beats() * beat;
        playNotes (*this, state, c.notes, std::nullopt, 0.75f, t, length * 0.97);
        t += length;
    }
    heard = p;
    heardUntilMs = now + t * 1000.0;
    view.repaint();
}

void FamousPanel::insert (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    const auto* p = cards[static_cast<std::size_t> (index)].progression; // refresh() rebuilds the cards
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);
    heard = nullptr;

    const AppState::NamedUndoStep step (state, juce::String (utf8 ("insérer « ") + utf8 (p->name) + utf8 (" »")).toStdString());
    insertTypedChords (state, theory::realiseFamous (*p, keyFor (*p).tonic, state.getTimeSignature()), ChordTextPlacement::afterSelected);
    if (onShowChord)
        onShowChord (state.getSelectedChordIndex());
}

void FamousPanel::show (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (found.size())))
        return;
    const int chord = found[static_cast<std::size_t> (index)].match.first;
    state.setSelectedChordIndex (chord);
    if (onShowChord)
        onShowChord (chord);
}

} // namespace mbox::composition
