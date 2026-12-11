#include "ScaleExplorerWidget.h"

#include <cmath>

namespace mbox
{

namespace
{

    const juce::Colour characteristicColour { 0xffffb74d };
    const juce::Colour tonicColour { 0xffef5350 };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String utf8 (std::string_view s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }

    juce::FontOptions font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }

    float textWidth (const juce::FontOptions& f, const juce::String& text)
    {
        return juce::GlyphArrangement::getStringWidth (juce::Font (f), text);
    }

    /** Short name of a mode chip: "mode 3" for a generated mode, the label otherwise. */
    juce::String chipName (const theory::ScaleType& t)
    {
        const auto label = utf8 (t.displayName());
        const int comma = label.lastIndexOf (", mode ");
        return comma > 0 ? label.substring (comma + 2) : label;
    }

    juce::String formatCents (double c)
    {
        return juce::String (c, std::abs (c - std::round (c)) < 0.05 ? 0 : 1).replace (".", ",");
    }

    /** What the explorer shows: a chord-scale opened from the composition, or the key. */
    const theory::Scale& shownScale (const AppState& state)
    {
        return state.getExploredScale() ? *state.getExploredScale() : state.getKey();
    }

    /** Another scale type on the same tonic: changes the explored scale, or the key when nothing is explored. */
    void chooseType (AppState& state, const theory::ScaleType& type)
    {
        if (const auto& explored = state.getExploredScale())
            state.setExploredScale (theory::Scale (explored->tonic(), type), state.getExploredCaption());
        else
            state.setKey (state.getKey().tonic(), type);
    }

    constexpr int kListWidth = 250;
    constexpr int kChipHeight = 30;
    constexpr int kChipGap = 6;
    constexpr int kCaptionHeight = 22;
} // namespace

//==============================================================================
/** The scales usable in the current tuning, grouped by family. Click = set the key. */
class ScaleExplorerWidget::ScaleList final : public juce::Component
{
public:
    explicit ScaleList (AppState& s) : state (s) {}

    void rebuild()
    {
        rows.clear();
        std::string_view family;
        for (const auto* t : theory::scales::availableIn (state.getDivisions()))
        {
            if (t->family != family)
            {
                family = t->family;
                if (const auto* f = theory::scales::familyOf (*t))
                    rows.push_back ({ nullptr, utf8 (f->label) });
            }
            rows.push_back ({ t, utf8 (t->displayName()) });
        }

        int h = 0;
        for (const auto& r : rows)
            h += r.type != nullptr ? kRowHeight : kHeadingHeight;
        setSize (juce::jmax (1, getWidth()), h + 6);
        repaint();
    }

    /** Top of the row showing the current key type (-1 if not listed, e.g. a generated mode). */
    int selectedRowY() const
    {
        int y = 0;
        for (const auto& r : rows)
        {
            if (r.type == &shownScale (state).type())
                return y;
            y += r.type != nullptr ? kRowHeight : kHeadingHeight;
        }
        return -1;
    }

    void paint (juce::Graphics& g) override
    {
        const auto* current = &shownScale (state).type();
        const auto* currentParent = &theory::scales::parentOf (*current);
        int y = 0;
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& r = rows[i];
            if (r.type == nullptr)
            {
                g.setColour (colours::textDim);
                g.setFont (font (12.0f, true));
                g.drawText (r.label, juce::Rectangle<int> (8, y + 8, getWidth() - 12, kHeadingHeight - 8),
                            juce::Justification::centredLeft, true);
                y += kHeadingHeight;
                continue;
            }

            const auto row = juce::Rectangle<int> (0, y, getWidth(), kRowHeight).reduced (2, 1);
            const bool selected = r.type == current;
            // A generated mode is not listed: its parent scale is marked instead.
            const bool parentOfCurrent = ! selected && r.type == currentParent && selectedRowY() < 0;
            if (selected || static_cast<int> (i) == hoveredRow || parentOfCurrent)
            {
                g.setColour (selected ? colours::accent.withAlpha (0.25f) : colours::dim.withAlpha (parentOfCurrent ? 0.8f : 0.45f));
                g.fillRoundedRectangle (row.toFloat(), 4.0f);
            }
            g.setColour (selected ? colours::accent : colours::text);
            g.setFont (font (14.0f, selected));
            g.drawText (r.label, row.withTrimmedLeft (14), juce::Justification::centredLeft, true);
            y += kRowHeight;
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int r = rowAt (e.y);
        if (r != hoveredRow)
        {
            hoveredRow = r;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hoveredRow = -1;
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const int r = rowAt (e.y);
        if (r >= 0 && rows[static_cast<std::size_t> (r)].type != nullptr)
            chooseType (state, *rows[static_cast<std::size_t> (r)].type);
    }

private:
    struct Row
    {
        const theory::ScaleType* type; // nullptr = family heading
        juce::String label;
    };

    int rowAt (int py) const
    {
        int y = 0;
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const int h = rows[i].type != nullptr ? kRowHeight : kHeadingHeight;
            if (py >= y && py < y + h)
                return rows[i].type != nullptr ? static_cast<int> (i) : -1;
            y += h;
        }
        return -1;
    }

    static constexpr int kRowHeight = 24, kHeadingHeight = 30;

    AppState& state;
    std::vector<Row> rows;
    int hoveredRow = -1;
};

//==============================================================================
/** Everything right of the list, in a viewport so that a small window scrolls instead of overlapping. */
class ScaleExplorerWidget::Content final : public juce::Component
{
public:
    explicit Content (ScaleExplorerWidget& o) : owner (o) {}

    void paint (juce::Graphics& g) override                { owner.paintContent (g); }
    void mouseUp (const juce::MouseEvent& e) override      { owner.contentMouseUp (e); }
    void mouseMove (const juce::MouseEvent& e) override    { owner.contentMouseMove (e); }
    void mouseExit (const juce::MouseEvent&) override      { owner.contentMouseExit(); }

private:
    ScaleExplorerWidget& owner;
};

//==============================================================================
ScaleExplorerWidget::ScaleExplorerWidget (AppState& s)
    : Widget (s), list (std::make_unique<ScaleList> (s)), content (std::make_unique<Content> (*this))
{
    contentViewport.setViewedComponent (content.get(), false);
    contentViewport.setScrollBarsShown (true, false);
    contentViewport.setScrollBarThickness (8);
    addAndMakeVisible (contentViewport);

    listViewport.setViewedComponent (list.get(), false);
    listViewport.setScrollBarsShown (true, false);
    listViewport.setScrollBarThickness (8);
    addAndMakeVisible (listViewport);

    playButton.setButtonText (juce::String::fromUTF8 ("\xe2\x96\xb6 Écouter la gamme"));
    playButton.setTooltip (juce::String::fromUTF8 ("Joue la gamme en montant, de la tonique à son octave"));
    playButton.onClick = [this] { playScale(); };
    content->addAndMakeVisible (playButton);

    triadsButton.setButtonText ("Triades");
    seventhsButton.setButtonText (juce::String::fromUTF8 ("Septièmes"));
    for (auto* b : { &triadsButton, &seventhsButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (0x5ca1e);
        b->setColour (juce::TextButton::buttonOnColourId, colours::accent.withAlpha (0.45f));
        content->addAndMakeVisible (b);
    }
    triadsButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    seventhsButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    triadsButton.setToggleState (true, juce::dontSendNotification);
    triadsButton.onClick = [this] { if (triadsButton.getToggleState()) { chordSize = 3; rebuild(); } };
    seventhsButton.onClick = [this] { if (seventhsButton.getToggleState()) { chordSize = 4; rebuild(); } };

    content->addAndMakeVisible (soundBox);

    backButton.setButtonText (juce::String::fromUTF8 ("\xe2\x86\xa9 Revenir \xc3\xa0 la tonalit\xc3\xa9"));
    backButton.setTooltip (juce::String::fromUTF8 ("Montre de nouveau la tonalit\xc3\xa9 de l'\xc3\xa9" "diteur"));
    backButton.onClick = [this] { state.setExploredScale (std::nullopt); };
    keyButton.setButtonText (juce::String::fromUTF8 ("En faire la tonalit\xc3\xa9"));
    keyButton.setTooltip (juce::String::fromUTF8 ("Cette gamme devient la tonalit\xc3\xa9 de tout l'\xc3\xa9" "diteur"));
    keyButton.onClick = [this]
    {
        if (const auto explored = state.getExploredScale())
        {
            state.setExploredScale (std::nullopt);
            state.setKey (*explored);
        }
    };
    content->addChildComponent (backButton);
    content->addChildComponent (keyButton);

    list->rebuild();
    rebuild();
}

ScaleExplorerWidget::~ScaleExplorerWidget() = default;

void ScaleExplorerWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::tuningChanged | AppState::keyChanged | AppState::notationChanged | AppState::exploredChanged)) == 0)
        return;

    if ((changes & AppState::tuningChanged) != 0)
    {
        list->setSize (listViewport.getMaximumVisibleWidth(), list->getHeight());
        list->rebuild();
    }
    else
    {
        list->repaint();
    }
    rebuild();
}

//==============================================================================
void ScaleExplorerWidget::rebuild()
{
    const auto& key = shownScale (state);
    const auto& type = key.type();
    const int n = key.divisions();

    degrees = theory::modes::degrees (key);
    names = theory::modes::noteNames (key);
    pattern = theory::modes::stepPattern (key);
    characteristic = theory::modes::characteristicDegrees (key);
    chords = theory::modes::chordsOnDegrees (key, chordSize);

    rotations = theory::modes::modesOf (type, n);
    std::stable_sort (rotations.begin(), rotations.end(), [] (const auto& a, const auto& b) { return a.brightness > b.brightness; });

    title = utf8 (names.empty() ? key.tonic().name() : names.front()) + " " + utf8 (type.displayName());
    subtitle = {};
    const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
    if (state.getExploredScale())
        subtitle << juce::String::fromUTF8 ("Gamme de l'accord ") << utf8 (state.getExploredCaption()) << dot;
    if (const auto* f = theory::scales::familyOf (type))
        subtitle << utf8 (f->label);
    subtitle << dot << juce::String (key.numDegrees()) << " notes" << dot << juce::String (n) << "-TET";
    description = utf8 (type.description);

    // "Mode II of C major (same notes)"
    relative = {};
    const auto& parent = theory::scales::parentOf (type);
    if (&parent != &type)
        for (int r = 1; r < parent.size(); ++r)
            if (&theory::scales::modeOf (parent, r) == &type)
            {
                const auto parentSteps = parent.stepsIn (n);
                const theory::Scale parentScale (key.tonic().transposed (-parentSteps[static_cast<std::size_t> (r)]), parent);
                const auto parentNames = theory::modes::noteNames (parentScale);
                static const char* roman[] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" };
                relative = juce::String::fromUTF8 ("Mode ") + (r < 12 ? roman[r] : juce::String (r + 1).toRawUTF8())
                         + " de " + utf8 (parentNames.front()) + " " + utf8 (parent.displayName())
                         + juce::String::fromUTF8 (" : les mêmes notes, à partir de ") + utf8 (names[0]) + ".";
                break;
            }

    resized(); // the number of mode rows depends on the scale
    content->repaint();
}

int ScaleExplorerWidget::noteNumber (int degree) const
{
    const auto& key = shownScale (state);
    const int n = key.divisions();
    int tonic = 5 * n + key.tonic().value(); // tonic from middle C...
    if (key.tonic().value() * 2 > n)
        tonic -= n;                          // ...or below it, to stay near the middle of the keyboard
    const int count = juce::jmax (1, key.numDegrees());
    const auto d = static_cast<std::size_t> (degree % count);
    return tonic + (degree / count) * n + (d < degrees.size() ? degrees[d].steps : 0);
}

void ScaleExplorerWidget::playScale()
{
    stopAllNotes (*this);
    const int count = shownScale (state).numDegrees();
    const double step = count > 8 ? 0.22 : 0.3;
    for (int i = 0; i <= count; ++i)
        playNotes (*this, state, { noteNumber (i) }, std::nullopt, 0.75f, step * i, i == count ? 1.2 : step * 1.4);
}

void ScaleExplorerWidget::click (const Hit& hit)
{
    switch (hit.kind)
    {
        case Hit::note:
            playNotes (*this, state, { noteNumber (hit.index) }, std::nullopt, 0.8f, 0.0, 1.2);
            break;

        case Hit::mode:
            if (const auto* t = rotations[static_cast<std::size_t> (hit.index)].type)
                chooseType (state, *t);
            break;

        case Hit::chord:
        {
            const auto& dc = chords[static_cast<std::size_t> (hit.index)];
            const int n = state.getDivisions();

            // Root around C3..B3, each chord tone stacked above the previous one.
            std::vector<int> notes;
            notes.push_back (4 * n + dc.notes.front().value());
            for (std::size_t i = 1; i < dc.notes.size(); ++i)
            {
                const int interval = dc.notes[i - 1].intervalTo (dc.notes[i]);
                notes.push_back (notes.back() + (interval == 0 ? n : interval));
            }
            playNotes (*this, state, notes, std::nullopt, 0.75f, 0.0, 2.0);

            if (dc.chord)
            {
                ProgressionChord pc { *dc.chord, notes, dc.numeral, dc.symbol };
                state.setSelectedChordIndex (state.appendChord (std::move (pc)));
            }
            break;
        }
    }
}

//==============================================================================
void ScaleExplorerWidget::resized()
{
    auto area = getLocalBounds().reduced (10);

    auto left = area.removeFromLeft (juce::jlimit (170, 250, getWidth() * 22 / 100));
    listViewport.setBounds (left);
    list->setSize (listViewport.getMaximumVisibleWidth(), list->getHeight());
    if (const int y = list->selectedRowY(); y >= 0 && (y < listViewport.getViewPositionY() || y > listViewport.getViewPositionY() + left.getHeight() - 30))
        listViewport.setViewPosition (0, juce::jmax (0, y - left.getHeight() / 3));

    area.removeFromLeft (12);
    contentViewport.setBounds (area);

    // Content height: what the window gives, but never less than the fixed rows plus a readable circle.
    const int needed = layoutRight ({ 0, 0, area.getWidth(), 100000 }, true);
    const bool scrolls = needed > area.getHeight();
    const int width = area.getWidth() - (scrolls ? contentViewport.getScrollBarThickness() + 4 : 0);
    content->setSize (width, juce::jmax (area.getHeight(), layoutRight ({ 0, 0, width, 100000 }, true)));
    layoutRight (content->getLocalBounds(), false);
    layoutContent();
}

int ScaleExplorerWidget::layoutRight (juce::Rectangle<int> area, bool measureOnly)
{
    constexpr int kMinMiddle = 240; // circle + info table
    const int top = area.getY();

    // Buttons right of the title, or on their own row when the space is narrow.
    const bool narrowHeader = area.getWidth() < 900;
    const auto header = area.removeFromTop (narrowHeader ? 92 : 58);
    const bool compact = getHeight() < 600;
    const auto description = area.removeFromTop (compact ? 22 : 44);
    area.removeFromTop (6);
    const int chordsHeight = chords.empty() ? 24 : (compact ? 72 : 92);
    const int modesHeight = kCaptionHeight + modeRows (area.getWidth()) * (kChipHeight + kChipGap);
    const int fixed = (header.getHeight() + description.getHeight() + 6) + chordsHeight + 6 + modesHeight + 6;
    if (measureOnly)
        return fixed + kMinMiddle;

    headerArea = header;
    descriptionArea = description;
    titleReserve = narrowHeader ? 0 : 450;
    auto buttons = narrowHeader ? headerArea.withTrimmedTop (60).removeFromTop (28).removeFromLeft (440)
                                : headerArea.withTrimmedTop (4).removeFromRight (440).removeFromTop (28);
    soundBox.setBounds (buttons.removeFromRight (120));
    buttons.removeFromRight (8);
    seventhsButton.setBounds (buttons.removeFromRight (86));
    triadsButton.setBounds (buttons.removeFromRight (70));
    buttons.removeFromRight (8);
    playButton.setBounds (buttons.removeFromRight (150));

    // Chord-scale opened from the composition: the way back, right of the subtitle.
    const bool exploring = state.getExploredScale().has_value();
    backButton.setVisible (exploring);
    keyButton.setVisible (exploring);
    auto exploreRow = headerArea.withTrimmedTop (32).removeFromTop (24).removeFromRight (juce::jmin (360, headerArea.getWidth() / 2));
    keyButton.setBounds (exploreRow.removeFromRight (150).reduced (0, 1));
    exploreRow.removeFromRight (6);
    backButton.setBounds (exploreRow.reduced (0, 1));

    chordsArea = area.removeFromBottom (chordsHeight);
    area.removeFromBottom (6);
    // As many rows as the mode chips need at this width, so they never run into the chords below.
    modesArea = area.removeFromBottom (modesHeight);
    area.removeFromBottom (6);

    const int side = juce::jmin (area.getHeight(), area.getWidth() * 42 / 100);
    circleArea = area.removeFromLeft (side);
    area.removeFromLeft (20);
    infoArea = area;
    return area.getBottom() - top;
}

namespace
{
    struct CircleGeometry
    {
        juce::Point<float> centre;
        float radius = 0.0f;

        juce::Point<float> at (double fraction, float r) const
        {
            const auto a = static_cast<float> (fraction * juce::MathConstants<double>::twoPi);
            return centre + juce::Point<float> (std::sin (a), -std::cos (a)) * r;
        }
    };

    CircleGeometry circleGeometry (juce::Rectangle<int> area)
    {
        const auto r = area.toFloat();
        return { r.getCentre(), juce::jmax (10.0f, juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 46.0f) };
    }
} // namespace

std::vector<std::pair<int, juce::Rectangle<float>>> ScaleExplorerWidget::modeChips (juce::Rectangle<int> bounds) const
{
    std::vector<std::pair<int, juce::Rectangle<float>>> out;
    const auto area = bounds.toFloat();
    const auto f = font (14.0f, true);
    float x = area.getX(), y = area.getY();
    for (std::size_t i = 0; i < rotations.size(); ++i)
    {
        const float w = juce::jmin (area.getWidth(), textWidth (f, chipName (*rotations[i].type)) + 24.0f);
        if (x + w > area.getRight() && x > area.getX())
        {
            x = area.getX();
            y += kChipHeight + kChipGap;
        }
        out.emplace_back (static_cast<int> (i), juce::Rectangle<float> (x, y, w, static_cast<float> (kChipHeight)));
        x += w + kChipGap;
    }
    return out;
}

int ScaleExplorerWidget::modeRows (int width) const
{
    const auto chips = modeChips ({ 0, 0, juce::jmax (1, width), 10000 });
    return chips.empty() ? 1 : juce::roundToInt (chips.back().second.getY() / (kChipHeight + kChipGap)) + 1;
}

void ScaleExplorerWidget::layoutContent()
{
    hits.clear();
    hovered = -1;
    if (content->getWidth() <= 0)
        return;

    // Notes on the circle
    const auto geo = circleGeometry (circleArea);
    const int n = state.getDivisions();
    for (std::size_t i = 0; i < degrees.size(); ++i)
    {
        const auto p = geo.at (degrees[i].steps / static_cast<double> (n), geo.radius);
        hits.push_back ({ Hit::note, juce::Rectangle<float> (26.0f, 26.0f).withCentre (p), static_cast<int> (i) });
    }

    // Mode chips, flowing on rows under a caption
    for (const auto& chip : modeChips (modesArea.withTrimmedTop (kCaptionHeight)))
        hits.push_back ({ Hit::mode, chip.second, chip.first });

    // Chord chips: one column per degree
    if (! chords.empty())
    {
        auto area = chordsArea.withTrimmedTop (kCaptionHeight).toFloat();
        const float w = juce::jmin (120.0f, (area.getWidth() - 6.0f * (chords.size() - 1)) / static_cast<float> (chords.size()));
        for (std::size_t i = 0; i < chords.size(); ++i)
            hits.push_back ({ Hit::chord, { area.getX() + i * (w + 6.0f), area.getY(), w, juce::jmin (60.0f, area.getHeight()) },
                              static_cast<int> (i) });
    }
}

const ScaleExplorerWidget::Hit* ScaleExplorerWidget::hitAt (juce::Point<float> p) const
{
    for (const auto& h : hits)
        if (h.bounds.contains (p))
            return &h;
    return nullptr;
}

void ScaleExplorerWidget::contentMouseUp (const juce::MouseEvent& e)
{
    if (const auto* h = hitAt (e.position))
        click (*h);
}

void ScaleExplorerWidget::contentMouseMove (const juce::MouseEvent& e)
{
    const auto* h = hitAt (e.position);
    const int index = h != nullptr ? static_cast<int> (h - hits.data()) : -1;
    if (index != hovered)
    {
        hovered = index;
        content->setMouseCursor (h != nullptr ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        content->repaint();
    }
}

void ScaleExplorerWidget::contentMouseExit()
{
    if (hovered >= 0)
    {
        hovered = -1;
        content->repaint();
    }
}

//==============================================================================
void ScaleExplorerWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // List background
    g.setColour (colours::panel);
    g.fillRoundedRectangle (listViewport.getBounds().toFloat().expanded (2.0f), 6.0f);
}

void ScaleExplorerWidget::paintContent (juce::Graphics& g)
{
    g.fillAll (colours::background);

    const auto& key = shownScale (state);
    const int n = key.divisions();
    const double stepCents = 1200.0 / n;
    auto isCharacteristic = [this] (int d) { return std::find (characteristic.begin(), characteristic.end(), d) != characteristic.end(); };

    // Header
    {
        auto h = headerArea;
        g.setColour (colours::text);
        g.setFont (font (26.0f, true));
        g.drawText (title, h.removeFromTop (32).withTrimmedRight (titleReserve), juce::Justification::centredLeft, true);
        h = h.removeFromTop (22);
        g.setColour (colours::textDim);
        g.setFont (font (13.0f));
        g.drawText (subtitle, h.withTrimmedRight (backButton.isVisible() ? juce::jmin (360, headerArea.getWidth() / 2) + 8 : 0),
                    juce::Justification::centredLeft, true);
    }

    g.setColour (colours::text.withAlpha (0.85f));
    g.setFont (font (14.0f));
    g.drawFittedText (description, descriptionArea, juce::Justification::topLeft, descriptionArea.getHeight() > 30 ? 2 : 1, 1.0f);

    // Circle: the N steps of the octave, 12-TET positions marked, the scale as a polygon.
    const auto geo = circleGeometry (circleArea);
    {
        g.setColour (colours::panel);
        g.fillEllipse (juce::Rectangle<float> (geo.radius * 2.0f, geo.radius * 2.0f).withCentre (geo.centre));
        g.setColour (colours::dim);
        g.drawEllipse (juce::Rectangle<float> (geo.radius * 2.0f, geo.radius * 2.0f).withCentre (geo.centre), 1.2f);

        for (int s = 0; s < n; ++s)
        {
            const double f = s / static_cast<double> (n);
            g.drawLine ({ geo.at (f, geo.radius - 4.0f), geo.at (f, geo.radius + 4.0f) }, 1.0f);
        }
        if (n != 12)
            for (int s = 0; s < 12; ++s)
            {
                // 12-TET reference: small grey marks just outside the circle.
                g.setColour (colours::textDim.withAlpha (0.6f));
                g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (geo.at (s / 12.0, geo.radius + 9.0f)));
            }

        juce::Path poly;
        for (std::size_t i = 0; i < degrees.size(); ++i)
        {
            const auto p = geo.at (degrees[i].steps / static_cast<double> (n), geo.radius);
            if (i == 0) poly.startNewSubPath (p);
            else        poly.lineTo (p);
        }
        poly.closeSubPath();
        g.setColour (colours::accent.withAlpha (0.12f));
        g.fillPath (poly);
        g.setColour (colours::accent.withAlpha (0.7f));
        g.strokePath (poly, juce::PathStrokeType (1.6f));

        for (std::size_t i = 0; i < degrees.size(); ++i)
        {
            const double f = degrees[i].steps / static_cast<double> (n);
            const auto p = geo.at (f, geo.radius);
            const bool tonic = i == 0;
            const bool charac = isCharacteristic (static_cast<int> (i));
            const auto colour = tonic ? tonicColour : (charac ? characteristicColour : colours::accent);

            const auto dot = juce::Rectangle<float> (22.0f, 22.0f).withCentre (p);
            const bool hot = hovered >= 0 && hits[static_cast<std::size_t> (hovered)].kind == Hit::note
                          && hits[static_cast<std::size_t> (hovered)].index == static_cast<int> (i);
            g.setColour (colour);
            g.fillEllipse (hot ? dot.expanded (3.0f) : dot);

            // Degree label inside the dot when it fits, the note name outside.
            g.setColour (colours::background);
            g.setFont (font (11.0f, true));
            g.drawFittedText (juce::String (static_cast<int> (i) + 1), dot.toNearestInt(), juce::Justification::centred, 1, 0.7f);

            const auto outside = geo.at (f, geo.radius + 32.0f);
            g.setColour (colours::text);
            g.setFont (font (14.0f, true));
            g.drawText (i < names.size() ? utf8 (names[i]) : juce::String(),
                        juce::Rectangle<float> (70.0f, 18.0f).withCentre (outside.translated (0.0f, -7.0f)), juce::Justification::centred);
            g.setColour (charac ? characteristicColour : colours::textDim);
            g.setFont (font (12.0f));
            g.drawText (utf8 (degrees[i].label), juce::Rectangle<float> (80.0f, 16.0f).withCentre (outside.translated (0.0f, 9.0f)),
                        juce::Justification::centred);
        }

        // Centre: tonic and size
        g.setColour (colours::textDim);
        g.setFont (font (12.0f));
        g.drawText (juce::String (n) + juce::String::fromUTF8 (" pas / octave"),
                    juce::Rectangle<float> (140.0f, 18.0f).withCentre (geo.centre), juce::Justification::centred);
    }

    // Info table
    {
        auto area = infoArea;
        const int labelWidth = infoArea.getWidth() < 420 ? 92 : 120;
        auto row = [&] (const juce::String& label, auto drawValue, int height = 26)
        {
            auto r = area.removeFromTop (height);
            g.setColour (colours::textDim);
            g.setFont (font (13.0f));
            g.drawText (label, r.removeFromLeft (labelWidth), juce::Justification::topLeft);
            drawValue (r);
            area.removeFromTop (4);
        };

        // Cells aligned on degrees: names, labels, steps, cents.
        const int cells = juce::jmax (1, static_cast<int> (degrees.size()));
        const float cellW = juce::jmin (64.0f, (infoArea.getWidth() - labelWidth) / static_cast<float> (cells));
        auto cellRow = [&] (auto textOf, auto colourOf, float size, bool bold)
        {
            return [&, textOf, colourOf, size, bold] (juce::Rectangle<int> r)
            {
                g.setFont (font (size, bold));
                for (int i = 0; i < cells; ++i)
                {
                    g.setColour (colourOf (i));
                    g.drawFittedText (textOf (i), juce::Rectangle<float> (r.getX() + i * cellW, static_cast<float> (r.getY()), cellW, 20.0f).toNearestInt(),
                                      juce::Justification::centredLeft, 1, 0.6f);
                }
            };
        };

        row ("Notes", cellRow ([this] (int i) { return utf8 (names[static_cast<std::size_t> (i)]); },
                               [&] (int i) { return i == 0 ? tonicColour : (isCharacteristic (i) ? characteristicColour : colours::text); }, 15.0f, true));
        row (juce::String::fromUTF8 ("Degrés"), cellRow ([this] (int i) { return utf8 (degrees[static_cast<std::size_t> (i)].label); },
                               [&] (int i) { return isCharacteristic (i) ? characteristicColour : colours::text; }, 14.0f, false));
        if (cellW >= 44.0f) // cents only when they fit (hidden in a narrow window with 10+ notes)
            row (juce::String::fromUTF8 ("Cents"), cellRow ([this] (int i) { return formatCents (degrees[static_cast<std::size_t> (i)].cents); },
                                   [] (int) { return colours::textDim; }, 12.0f, false));

        area.removeFromTop (4);
        auto textRow = [&] (const juce::String& label, const juce::String& value, juce::Colour colour, int lines = -1)
        {
            if (value.isEmpty())
                return;
            if (lines < 0) // as many lines as the text needs at this width (up to 3)
            {
                const float w = juce::jmax (40.0f, static_cast<float> (infoArea.getWidth() - labelWidth));
                lines = juce::jlimit (1, 3, static_cast<int> (std::ceil (textWidth (font (14.0f), value) / w)));
            }
            row (label, [&] (juce::Rectangle<int> r)
            {
                g.setColour (colour);
                g.setFont (font (14.0f));
                g.drawFittedText (value, r, juce::Justification::topLeft, lines, 1.0f);
            }, 18 * lines + 4);
        };

        juce::StringArray stepText;
        for (const int p : pattern)
            stepText.add (juce::String (p));
        textRow ("Structure", stepText.joinIntoString (" ") + juce::String::fromUTF8 ("   (pas de ") + formatCents (stepCents)
                                  + juce::String::fromUTF8 (" \xc2\xa2)"), colours::text, 1);

        if (! characteristic.empty())
        {
            juce::StringArray c;
            for (const int d : characteristic)
                c.add (utf8 (degrees[static_cast<std::size_t> (d)].label) + " (" + utf8 (names[static_cast<std::size_t> (d)]) + ")");
            const bool minorRef = ! degrees.empty() && degrees.size() == 7
                               && degrees[2].steps == theory::scales::naturalMinor.stepsIn (n)[2];
            textRow (juce::String::fromUTF8 ("Caractéristique"),
                     c.joinIntoString (", ") + juce::String::fromUTF8 (minorRef ? "  : ce qui le distingue du mineur naturel"
                                                                                : "  : ce qui le distingue du majeur"),
                     characteristicColour);
        }
        textRow ("Gamme parente", relative, colours::text);
    }

    // Modes
    {
        g.setColour (colours::textDim);
        g.setFont (font (13.0f));
        g.drawText (rotations.size() > 1 ? juce::String::fromUTF8 ("Modes sur la même tonique, du plus lumineux au plus sombre (clic : passer à ce mode)")
                                     : juce::String::fromUTF8 ("Gamme symétrique : toutes ses rotations donnent la même gamme"),
                    modesArea.removeFromTop (20), juce::Justification::centredLeft);

        for (std::size_t i = 0; i < hits.size(); ++i)
        {
            const auto& h = hits[i];
            if (h.kind != Hit::mode)
                continue;
            const auto& m = rotations[static_cast<std::size_t> (h.index)];
            const bool current = m.type == &key.type();
            const bool hot = static_cast<int> (i) == hovered;
            g.setColour (current ? colours::accent.withAlpha (0.3f) : (hot ? colours::dim : colours::panel));
            g.fillRoundedRectangle (h.bounds, 6.0f);
            g.setColour (current ? colours::accent : colours::dim);
            g.drawRoundedRectangle (h.bounds.reduced (0.5f), 6.0f, 1.0f);
            g.setColour (current ? colours::accent : colours::text);
            g.setFont (font (14.0f, true));
            g.drawText (chipName (*m.type), h.bounds, juce::Justification::centred);
        }
    }

    // Chords
    {
        auto caption = chordsArea.withHeight (20);
        g.setColour (colours::textDim);
        g.setFont (font (13.0f));
        g.drawText (chords.empty() ? juce::String::fromUTF8 ("Accords par degrés : pour les gammes à 7 notes")
                                   : juce::String::fromUTF8 (chordSize == 3 ? "Triades sur chaque degré (clic : écouter et ajouter à la progression)"
                                                                            : "Accords de septième sur chaque degré (clic : écouter et ajouter à la progression)"),
                    caption, juce::Justification::centredLeft);

        for (std::size_t i = 0; i < hits.size(); ++i)
        {
            const auto& h = hits[i];
            if (h.kind != Hit::chord)
                continue;
            const auto& dc = chords[static_cast<std::size_t> (h.index)];
            const bool hot = static_cast<int> (i) == hovered;
            const bool charac = isCharacteristic (dc.degree);
            g.setColour (hot ? colours::dim : colours::panel);
            g.fillRoundedRectangle (h.bounds, 6.0f);
            g.setColour (dc.degree == 0 ? tonicColour.withAlpha (0.8f) : (charac ? characteristicColour.withAlpha (0.8f) : colours::dim));
            g.drawRoundedRectangle (h.bounds.reduced (0.5f), 6.0f, dc.degree == 0 || charac ? 1.6f : 1.0f);

            auto r = h.bounds.reduced (4.0f, 6.0f);
            g.setColour (colours::text);
            g.setFont (font (17.0f, true));
            g.drawFittedText (utf8 (dc.numeral), r.removeFromTop (r.getHeight() * 0.5f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            g.setColour (dc.chord ? colours::accent : colours::textDim);
            g.setFont (font (13.0f));
            g.drawFittedText (utf8 (dc.symbol), r.toNearestInt(), juce::Justification::centred, 1, 0.5f);
        }
    }
}

} // namespace mbox
