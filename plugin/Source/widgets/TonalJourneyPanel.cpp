#include "TonalJourneyPanel.h"
#include "TonalMapComponent.h"
#include "Widget.h"

namespace mbox
{

namespace
{
    // Items of the list of sources.
    constexpr int kOpenId = 1;            // the space open in the other tabs
    constexpr int kFirstFamousId = 2;     // + index in the library
    constexpr int kFirstSpaceId = 100000; // + id of the space
    constexpr int kChordHeight = 28, kRemarkHeight = 15, kKeyHeight = 24, kPassageHeight = 30;
    const juce::Colour kKeyColour { 0xffffb74d };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::String cadenceTitle (theory::CadenceKind kind)
    {
        switch (kind)
        {
            case theory::CadenceKind::Perfect:   return loc ("Cadence parfaite");
            case theory::CadenceKind::Imperfect: return loc ("Cadence imparfaite");
            case theory::CadenceKind::Half:      return loc ("Demi-cadence");
            case theory::CadenceKind::Plagal:    return loc ("Cadence plagale");
            case theory::CadenceKind::Deceptive: return loc ("Cadence rompue");
        }
        return {};
    }

    juce::Colour passageColour (theory::PassageKind kind)
    {
        switch (kind)
        {
            case theory::PassageKind::Key:     return kKeyColour;
            case theory::PassageKind::Famous:  return juce::Colour (0xfff06292);
            case theory::PassageKind::TwoFive: return juce::Colour (0xffffd54f);
            case theory::PassageKind::Cadence: return colours::accent;
        }
        return colours::accent;
    }

    juce::String rangeText (int first, int last)
    {
        return first == last ? juce::String (first + 1)
                             : juce::String (first + 1) + juce::String::fromUTF8 ("–") + juce::String (last + 1);
    }
} // namespace

TonalJourneyPanel::TonalJourneyPanel()
    : previousButton (Icon::previous, loc ("Accord précédent")),
      playButton (Icon::play, loc ("Écouter")),
      nextButton (Icon::next, loc ("Accord suivant")),
      wholeButton (Icon::motions, loc ("Tout le trajet"), true),
      chordsButton (Icon::none, loc ("Accords"), true),
      passagesButton (Icon::none, loc ("Passages@@analyse"), true)
{
    fillSourceBox();
    sourceBox.setTooltip (loc ("Suite d'accords à analyser : celle qui est ouverte dans les autres onglets, celle du morceau ou d'une section quoi que tu ouvres, ou une progression célèbre (elle n'est pas ajoutée au morceau)"));
    sourceBox.onChange = [this]
    {
        const int id = sourceBox.getSelectedId();
        const auto& all = theory::famousProgressions();
        source = juce::isPositiveAndBelow (id - kFirstFamousId, static_cast<int> (all.size())) ? &all[static_cast<std::size_t> (id - kFirstFamousId)] : nullptr;
        space = id >= kFirstSpaceId ? std::optional<int> (id - kFirstSpaceId) : std::nullopt;
        resized();
        if (onSourceChosen)
            onSourceChosen();
    };
    addAndMakeVisible (sourceBox);

    previousButton.setIconOnly (true);
    nextButton.setIconOnly (true);
    previousButton.setTooltip (loc ("Accord précédent"));
    nextButton.setTooltip (loc ("Accord suivant"));
    playButton.setTooltip (loc ("Écouter les accords en suivant leur trajet sur la carte"));
    wholeButton.setTooltip (loc ("Montrer tout le trajet (sur la cible et les colonnes, plus une flèche est épaisse, plus l'enchaînement revient souvent)"));
    wholeButton.setClickingTogglesState (false);
    previousButton.onClick = [this] { if (onStep) onStep (-1); };
    nextButton.onClick     = [this] { if (onStep) onStep (1); };
    playButton.onClick     = [this] { if (onPlayStop) onPlayStop(); };
    wholeButton.onClick    = [this] { if (onWholePath) onWholePath(); };
    for (auto* b : { &previousButton, &playButton, &nextButton, &wholeButton })
        addAndMakeVisible (b);

    chordsButton.setTooltip (loc ("Accord par accord. Clic : aller à cet accord  -  Glisser sur plusieurs : n'étudier que ce passage"));
    passagesButton.setTooltip (loc ("Tonalités, progressions célèbres, ii-V-I et cadences. Clic : n'étudier que ce passage"));
    for (auto* b : { &chordsButton, &passagesButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (0x7a12);
        b->onClick = [this, b]
        {
            if (! b->getToggleState())
                return;
            rebuildRows();
            viewport.setViewPosition (0, 0);
        };
        addAndMakeVisible (b);
    }
    chordsButton.setToggleState (true, juce::dontSendNotification);

    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
}

void TonalJourneyPanel::fillSourceBox()
{
    sourceBox.clear (juce::dontSendNotification);
    sourceBox.addItem (loc ("La progression ouverte"), kOpenId);
    if (spaces.size() > 1) // without sections, the piece is always what is open
    {
        sourceBox.addSectionHeading (loc ("Morceau et sections"));
        for (const auto& s : spaces)
            sourceBox.addItem (s.name.isNotEmpty() ? s.name : juce::String ("-"), kFirstSpaceId + s.id);
    }

    const auto& library = theory::famousProgressions();
    std::optional<theory::ProgressionFamily> family;
    for (std::size_t i = 0; i < library.size(); ++i)
    {
        if (family != library[i].family)
            sourceBox.addSectionHeading (juce::String::fromUTF8 (theory::familyName (library[i].family)));
        family = library[i].family;
        sourceBox.addItem (loc (library[i].name), kFirstFamousId + static_cast<int> (i));
    }

    const int id = source != nullptr ? kFirstFamousId + static_cast<int> (source - library.data())
                 : space             ? kFirstSpaceId + *space
                                     : kOpenId;
    sourceBox.setSelectedId (id, juce::dontSendNotification);
}

bool TonalJourneyPanel::setSpaces (std::vector<Space> newSpaces)
{
    if (newSpaces == spaces)
        return true;
    spaces = std::move (newSpaces);
    const bool gone = space && (spaces.size() <= 1 || std::none_of (spaces.begin(), spaces.end(), [this] (const Space& s) { return s.id == *space; }));
    if (gone)
        space.reset();
    fillSourceBox();
    return ! gone;
}

void TonalJourneyPanel::setJourney (theory::Journey newJourney, std::vector<juce::String> newSymbols)
{
    journey = std::move (newJourney);
    symbols = std::move (newSymbols);
    passages = journey.passages;
    std::erase_if (passages, [this] (const theory::Passage& p) { return p.famous != nullptr && p.famous == source; });
    chordsButton.setButtonText (loc ("Accords") + " (" + juce::String (journey.steps.size()) + ")");
    passagesButton.setButtonText (loc ("Passages@@analyse") + " (" + juce::String (passages.size()) + ")");
    resized();
}

void TonalJourneyPanel::setPosition (int newFirst, int newLast, int newCurrent, bool playing)
{
    first = newFirst;
    last = newLast;
    current = newCurrent;

    const bool any = ! journey.steps.empty();
    for (auto* b : { &previousButton, &playButton, &nextButton, &wholeButton })
        b->setEnabled (any);
    playButton.setIcon (playing ? Icon::stop : Icon::play);
    playButton.setButtonText (playing ? loc ("Arrêter") : loc ("Écouter"));
    wholeButton.setToggleState (any && isWholePath(), juce::dontSendNotification);

    // Keep the current chord in sight.
    for (const auto& r : rows)
        if (r.kind == Row::Kind::chord && r.index == current)
        {
            const auto view = viewport.getViewArea();
            if (r.bounds.getY() < view.getY() || r.bounds.getBottom() > view.getBottom())
                viewport.setViewPosition (0, juce::jmax (0, r.bounds.getCentreY() - view.getHeight() / 2));
        }
    repaint();
}

juce::String TonalJourneyPanel::chordRemark (int chord) const
{
    const auto& step = journey.steps[static_cast<std::size_t> (chord)];
    const auto& reading = step.reading;
    juce::StringArray parts;

    if (reading.pivot)
        parts.add (loc ("pivot") + " " + utf8 (reading.pivot->inSource.numeral()) + juce::String::fromUTF8 (" → ")
                   + utf8 (reading.pivot->inTarget.numeral()));
    if (! reading.explained)
        parts.add (loc ("étranger à la tonalité"));
    else if (reading.origin() != theory::ChordOrigin::Diatonic)
        parts.add (chordOriginName (reading.origin()));
    if (step.move == theory::JourneyMove::Retrograde)
        parts.add (loc ("retour D vers SD"));
    for (const auto& p : journey.passages)
        if (p.kind == theory::PassageKind::Cadence && p.last == chord)
            parts.add (juce::String::fromUTF8 (i18n::insideSentence (cadenceTitle (p.cadence).toStdString()).c_str()));
    if (! theory::placeOnMap (step, reading.key))
        parts.add (loc ("absent de la carte"));
    return parts.joinIntoString (juce::String::fromUTF8 (" · "));
}

juce::String TonalJourneyPanel::passageName (const theory::Passage& p) const
{
    juce::String text;
    switch (p.kind)
    {
        case theory::PassageKind::Key:     return keyDisplayName (p.key);
        case theory::PassageKind::Famous:  text = loc (p.famous->name); break;
        case theory::PassageKind::TwoFive: text = utf8 (p.label); break;
        case theory::PassageKind::Cadence: text = cadenceTitle (p.cadence); break;
    }
    text << " (" << keyDisplayName (p.key) << ")";
    if (p.repeats > 1)
        text << juce::String::fromUTF8 (" ×") << p.repeats;
    if (! p.exact)
        text << loc (" · variante");
    return text;
}

void TonalJourneyPanel::rebuildRows()
{
    rows.clear();
    const int width = juce::jmax (0, viewport.getWidth() - viewport.getScrollBarThickness() - 2);
    int y = 0;
    const auto add = [&] (Row::Kind kind, int index, int height, juce::String text, juce::String remark)
    {
        rows.push_back ({ kind, index, { 0, y, width, height }, std::move (text), std::move (remark) });
        y += height + 2;
    };

    if (passagesButton.getToggleState())
    {
        for (int i = 0; i < static_cast<int> (passages.size()); ++i)
            add (Row::Kind::passage, i, kPassageHeight, passageName (passages[static_cast<std::size_t> (i)]), {});
    }
    else
    {
        for (int i = 0; i < static_cast<int> (journey.steps.size()); ++i)
        {
            const auto& reading = journey.steps[static_cast<std::size_t> (i)].reading;
            const auto& region = journey.regions[static_cast<std::size_t> (reading.region)];
            if (i == region.first)
                add (Row::Kind::key, reading.region, kKeyHeight, keyDisplayName (region.key), {});
            const auto remark = chordRemark (i);
            add (Row::Kind::chord, i, kChordHeight + (remark.isEmpty() ? 0 : kRemarkHeight), utf8 (reading.numeral), remark);
        }
    }
    list.setSize (width, juce::jmax (y, viewport.getHeight()));
    list.repaint();
}

void TonalJourneyPanel::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    sourceBox.setBounds (area.removeFromTop (26));
    area.removeFromTop (6);

    descriptionArea = {};
    if (source != nullptr)
    {
        descriptionArea = area.removeFromTop (64);
        area.removeFromTop (6);
    }

    auto buttons = area.removeFromTop (26);
    previousButton.setBounds (buttons.removeFromLeft (28));
    buttons.removeFromLeft (3);
    const int whole = juce::jmin (wholeButton.getIdealWidth (true), buttons.getWidth() / 2);
    wholeButton.setBounds (buttons.removeFromRight (whole));
    buttons.removeFromRight (6);
    nextButton.setBounds (buttons.removeFromRight (28));
    buttons.removeFromRight (3);
    playButton.setBounds (buttons);
    playButton.setShowsText (playButton.getIdealWidth (true) <= buttons.getWidth());
    area.removeFromTop (8);

    sharesArea = area.removeFromTop (34);
    area.removeFromTop (6);

    auto tabs = area.removeFromTop (24);
    chordsButton.setBounds (tabs.removeFromLeft (tabs.getWidth() / 2 - 2));
    tabs.removeFromLeft (4);
    passagesButton.setBounds (tabs);
    area.removeFromTop (6);

    viewport.setBounds (area);
    rebuildRows();
}

void TonalJourneyPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);

    if (source != nullptr)
    {
        auto r = descriptionArea;
        g.setColour (colours::accent);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawFittedText (utf8 (source->numerals), r.removeFromTop (18), juce::Justification::centredLeft, 1, 0.6f);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (loc (source->description), r, juce::Justification::topLeft, 3, 0.8f);
    }

    // Time in each function, over the chords looked at.
    if (! journey.steps.empty())
    {
        const auto shares = journey.functionShares (first, last);
        auto bar = sharesArea.toFloat().withHeight (12.0f);
        auto labels = sharesArea.withTrimmedTop (15);
        const int third = labels.getWidth() / 3;
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        for (const auto f : { theory::HarmonicFunction::Tonic, theory::HarmonicFunction::Subdominant, theory::HarmonicFunction::Dominant })
        {
            const double share = shares[static_cast<std::size_t> (f)];
            const auto part = bar.removeFromLeft (static_cast<float> (share) * static_cast<float> (sharesArea.getWidth()));
            g.setColour (functionColour (f));
            if (part.getWidth() > 1.0f)
                g.fillRect (part.withTrimmedRight (1.0f));
            g.drawText (juce::String (theory::functionName (f, true)) + "  " + juce::String (juce::roundToInt (share * 100.0)) + " %",
                        labels.removeFromLeft (third), juce::Justification::centredLeft);
        }
    }

    if (rows.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (journey.steps.empty() ? loc ("Pas encore d'accords. Écrivez une progression, ou choisissez-en une célèbre ci-dessus.")
                                                : loc ("Aucun passage remarquable reconnu."),
                          viewport.getBounds().reduced (4), juce::Justification::topLeft, 4);
    }
}

// ---------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------

int TonalJourneyPanel::List::rowAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.rows.size(); ++i)
        if (panel.rows[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void TonalJourneyPanel::List::paintChord (juce::Graphics& g, const Row& row, bool hovered) const
{
    const auto& step = panel.journey.steps[static_cast<std::size_t> (row.index)];
    const auto colour = functionColour (step.reading.function());
    const bool isCurrent = row.index == panel.current;
    const bool dragging = dragTo >= 0 && dragTo != dragFrom;
    const int from = dragging ? juce::jmin (dragFrom, dragTo) : panel.first, to = dragging ? juce::jmax (dragFrom, dragTo) : panel.last;
    const bool inRange = row.index >= from && row.index <= to;

    const auto r = row.bounds.toFloat().reduced (0.5f);
    g.setColour (isCurrent ? colour.withAlpha (0.30f) : (hovered ? colours::dim : colours::background).withMultipliedAlpha (inRange ? 1.0f : 0.4f));
    g.fillRoundedRectangle (r, 5.0f);
    if (isCurrent)
    {
        g.setColour (colour);
        g.drawRoundedRectangle (r, 5.0f, 1.4f);
    }

    const float alpha = inRange ? 1.0f : 0.45f;
    auto line = row.bounds.withHeight (kChordHeight).reduced (6, 0);
    g.setColour (colours::textDim.withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String (row.index + 1), line.removeFromLeft (24), juce::Justification::centredLeft);

    // The move that leads here, in the colours of the map's arrows.
    const auto arrow = line.removeFromLeft (24).toFloat();
    if (step.move != theory::JourneyMove::Start && step.move != theory::JourneyMove::Same)
        drawJourneyMove (g, arrow.withTrimmedRight (5.0f), step.move, alpha);

    g.setColour (colours::text.withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    const auto index = static_cast<std::size_t> (row.index);
    g.drawFittedText (index < panel.symbols.size() ? panel.symbols[index] : juce::String(),
                      line.removeFromLeft (line.getWidth() / 2), juce::Justification::centredLeft, 1, 0.6f);
    g.setColour (colour.withMultipliedAlpha (alpha));
    g.drawFittedText (row.text, line, juce::Justification::centredLeft, 1, 0.6f);

    if (row.remark.isNotEmpty())
    {
        g.setColour (colours::textDim.brighter (0.2f).withMultipliedAlpha (alpha));
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (row.remark, row.bounds.withTrimmedTop (kChordHeight - 3).withTrimmedLeft (54).withTrimmedRight (4),
                          juce::Justification::topLeft, 1, 0.65f);
    }
}

void TonalJourneyPanel::List::paint (juce::Graphics& g)
{
    for (std::size_t i = 0; i < panel.rows.size(); ++i)
    {
        const auto& row = panel.rows[i];
        if (! g.clipRegionIntersects (row.bounds))
            continue;
        const bool hovered = static_cast<int> (i) == hoveredRow;

        if (row.kind == Row::Kind::chord)
        {
            paintChord (g, row, hovered);
        }
        else if (row.kind == Row::Kind::key)
        {
            g.setColour (hovered ? kKeyColour.brighter (0.4f) : kKeyColour);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawFittedText (row.text, row.bounds.reduced (6, 0), juce::Justification::centredLeft, 1, 0.7f);
        }
        else
        {
            const auto& p = panel.passages[static_cast<std::size_t> (row.index)];
            const auto colour = passageColour (p.kind);
            const bool shown = p.first == panel.first && p.last == panel.last;
            const auto r = row.bounds.toFloat().reduced (0.5f);
            g.setColour (colour.withAlpha (shown ? 0.34f : (hovered ? 0.24f : 0.10f)));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (colour);
            g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f);

            auto text = row.bounds.reduced (10, 0);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (rangeText (p.first, p.last), text.removeFromRight (56), juce::Justification::centredRight);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawFittedText (row.text, text, juce::Justification::centredLeft, 2, 0.7f);
        }
    }
}

void TonalJourneyPanel::List::mouseMove (const juce::MouseEvent& e)
{
    const int row = rowAt (e.getPosition());
    setMouseCursor (row >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (row != hoveredRow)
    {
        hoveredRow = row;
        repaint();
    }
}

void TonalJourneyPanel::List::mouseExit (const juce::MouseEvent&)
{
    hoveredRow = -1;
    repaint();
}

void TonalJourneyPanel::List::mouseDown (const juce::MouseEvent& e)
{
    const int row = rowAt (e.getPosition());
    const bool chord = row >= 0 && panel.rows[static_cast<std::size_t> (row)].kind == Row::Kind::chord;
    dragFrom = dragTo = chord ? panel.rows[static_cast<std::size_t> (row)].index : -1;
}

void TonalJourneyPanel::List::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0)
        return;
    panel.viewport.autoScroll (panel.viewport.getLocalPoint (this, e.getPosition()).x, panel.viewport.getLocalPoint (this, e.getPosition()).y, 24, 8);
    const int row = rowAt ({ getWidth() / 2, e.y });
    if (row >= 0 && panel.rows[static_cast<std::size_t> (row)].kind == Row::Kind::chord)
        dragTo = panel.rows[static_cast<std::size_t> (row)].index;
    repaint();
}

void TonalJourneyPanel::List::mouseUp (const juce::MouseEvent& e)
{
    const int from = dragFrom, to = dragTo;
    dragFrom = dragTo = -1;
    repaint();

    if (from >= 0)
    {
        if (from != to && panel.onRangeChosen)
            panel.onRangeChosen (juce::jmin (from, to), juce::jmax (from, to));
        else if (from == to && panel.onChordClicked)
            panel.onChordClicked (from);
        return;
    }

    const int i = rowAt (e.getPosition());
    if (i < 0 || ! panel.onRangeChosen)
        return;
    const auto row = panel.rows[static_cast<std::size_t> (i)];
    if (row.kind == Row::Kind::key)
    {
        const auto& region = panel.journey.regions[static_cast<std::size_t> (row.index)];
        panel.onRangeChosen (region.first, region.last);
    }
    else if (row.kind == Row::Kind::passage)
    {
        const auto& p = panel.passages[static_cast<std::size_t> (row.index)];
        panel.onRangeChosen (p.first, p.last);
    }
}

} // namespace mbox
