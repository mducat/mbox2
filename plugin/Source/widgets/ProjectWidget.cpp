#include "ProjectWidget.h"

#include "WidgetRegistry.h"
#include "composition/FormPanel.h"

#include <cmath>
#include <optional>
#include <vector>

namespace mbox
{

namespace
{
    using Kind = theory::PlanNode::Kind;

    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::Colour colourOf (const AppState& state, const theory::PlanNode& n)
    {
        if (n.kind == Kind::section)
            return composition::sectionColour (state.getSpaceName (n.section));
        return n.kind == Kind::passage ? juce::Colour (0xff90a4ae) : colours::textDim;
    }

    juce::String nameOf (const AppState& state, const theory::PlanNode& n)
    {
        return utf8 (theory::displaySectionLabel (n.kind == Kind::section ? state.getSpaceName (n.section) : n.name));
    }

    juce::String barsText (double bars)
    {
        const int tenths = juce::roundToInt (bars * 10.0);
        const auto number = tenths % 10 == 0 ? juce::String (tenths / 10) : juce::String (tenths / 10) + "," + juce::String (tenths % 10);
        return number + (tenths >= 20 ? loc (" mesures", number) : loc (" mesure"));
    }

    /** Start and end of each node of the plan in the piece, in ticks. */
    struct Span { int start = 0, end = 0; };

    std::vector<Span> spansOf (const theory::ProjectPlan& plan, const SpaceContent& piece)
    {
        std::vector<int> starts { 0 };
        for (const auto& c : piece.progression)
            starts.push_back (starts.back() + c.ticks);
        const auto tickOf = [&] (int chord) { return starts[static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (starts.size()) - 1, chord))]; };
        std::vector<Span> spans;
        for (int i = 0; i < static_cast<int> (plan.size()); ++i)
        {
            const int first = theory::planFirstChord (plan, i);
            spans.push_back ({ tickOf (first), tickOf (first + theory::planChords (plan, i)) });
        }
        return spans;
    }

    juce::String barRange (Span s, int barTicks)
    {
        if (s.end <= s.start)
            return loc ("vide");
        const int first = s.start / barTicks + 1, last = (s.end - 1) / barTicks + 1;
        return first == last ? loc ("mes. {0}", juce::String (first)) : loc ("mes. {0}–{1}", juce::String (first), juce::String (last));
    }

    juce::String chordsText (const std::vector<ProgressionChord>& chords, int first, int count)
    {
        juce::StringArray names;
        for (int i = first; i < juce::jmin (first + count, first + 24, static_cast<int> (chords.size())); ++i)
            names.add (utf8 (chords[static_cast<std::size_t> (i)].symbol));
        return names.joinIntoString ("  ");
    }

    const juce::String kSectionDrag = "section:", kNodeDrag = "node:";
} // namespace

// ---------------------------------------------------------------------------

/** Text box over a name, to rename in place: Enter or a click elsewhere keeps the text, Escape drops it. */
class ProjectWidget::NameEditor final : public juce::TextEditor
{
public:
    static void open (std::unique_ptr<NameEditor>& holder, juce::Component& parent, juce::Rectangle<int> area, const juce::String& text,
                      std::function<void (const juce::String&)> onDone)
    {
        holder = std::make_unique<NameEditor>();
        auto& e = *holder;
        e.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        e.setText (text, false);
        parent.addAndMakeVisible (e);
        e.setBounds (area);
        const auto close = [&holder, onDone, safe = juce::Component::SafePointer<NameEditor> (&e)] (bool keep)
        {
            if (safe == nullptr || safe->closing)
                return;
            safe->closing = true;
            const auto chosen = safe->getText();
            // Deleting the box from its own callback is not allowed.
            juce::MessageManager::callAsync ([&holder, onDone, safe, chosen, keep]
            {
                if (safe == nullptr)
                    return;
                holder.reset();
                if (keep)
                    onDone (chosen);
            });
        };
        e.onReturnKey = [close] { close (true); };
        e.onFocusLost = [close] { close (true); };
        e.onEscapeKey = [close] { close (false); };
        e.grabKeyboardFocus();
        e.selectAll();
    }

private:
    bool closing = false;
};

// ---------------------------------------------------------------------------

/** The sections, one card each. */
class ProjectWidget::SectionList final : public juce::Component
{
public:
    explicit SectionList (ProjectWidget& o) : owner (o) {}

    static constexpr int kCard = 84, kGap = 6;

    void refresh (int width)
    {
        cards.clear();
        const auto& state = owner.state;
        for (const auto& s : state.getProject().sections)
        {
            Card c;
            c.id = s.id;
            c.name = utf8 (theory::displaySectionLabel (s.name));
            c.colour = composition::sectionColour (s.name);
            const auto content = state.getSpaceContent (s.id);
            c.details = utf8 (content->key.tonic().name()) + " " + utf8 (i18n::insideSentence (content->key.type().displayName())) + utf8 (" · ") + utf8 (content->timeSignature.text())
                      + utf8 (" · ") + (content->progression.empty() ? loc ("vide") : barsText (content->bars()));
            if (content->tempo) // its own
                c.details << utf8 (" · ") << juce::roundToInt (*content->tempo * theory::kTicksPerQuarter / content->timeSignature.beatTicks()) << " BPM";
            const int placed = state.countPlacements (s.id);
            c.placed = placed == 0 ? loc ("pas encore placée") : (placed == 1 ? loc ("placée 1 fois") : loc ("placée {0} fois", juce::String (placed)));
            c.chords = chordsText (content->progression, 0, 24);
            c.current = s.id == state.getCurrentSpace();
            cards.push_back (std::move (c));
        }

        // Kept from one refresh to the next: a click on one of them refreshes the list.
        openButtons.resize (juce::jmin (openButtons.size(), cards.size()));
        placeButtons.resize (juce::jmin (placeButtons.size(), cards.size()));
        for (std::size_t i = openButtons.size(); i < cards.size(); ++i)
        {
            auto open = std::make_unique<ToolButton> (Icon::compose, loc ("Ouvrir"));
            open->setTooltip (loc ("Travailler sur cette section, seule, dans tous les onglets (double-clic sur la carte)"));
            open->onClick = [this, i] { owner.openSpace (cards[i].id); };
            addAndMakeVisible (*open);
            openButtons.push_back (std::move (open));
            auto place = std::make_unique<ToolButton> (Icon::plus, loc ("Placer"));
            place->setTooltip (loc ("Ajouter au morceau, après l'élément sélectionné du plan (ou glisser la carte dans le plan)"));
            place->onClick = [this, i]
            {
                const auto [index, depth] = owner.insertionPlace();
                owner.selectNode (owner.state.placeSection (cards[i].id, index, depth));
            };
            addAndMakeVisible (*place);
            placeButtons.push_back (std::move (place));
        }
        setSize (width, juce::jmax (120, static_cast<int> (cards.size()) * (kCard + kGap)));
        resized();
        repaint();
    }

    void rename (int section)
    {
        for (std::size_t i = 0; i < cards.size(); ++i)
            if (cards[i].id == section)
            {
                if (auto* view = findParentComponentOfClass<juce::Viewport>())
                    view->autoScroll (10, cardArea (i).getCentreY() - view->getViewPositionY(), kCard, view->getMaximumVisibleHeight());
                NameEditor::open (editor, *this, cardArea (i).withTrimmedLeft (12).withHeight (26).withTrimmedRight (kButtons + 8).translated (0, 3),
                                  cards[i].name, [this, section] (const juce::String& name) { owner.state.renameSection (section, theory::canonicalSectionLabel (name.toStdString())); });
            }
    }

    void resized() override
    {
        for (std::size_t i = 0; i < openButtons.size(); ++i)
        {
            auto r = cardArea (i).reduced (8, 7).removeFromRight (kButtons);
            openButtons[i]->setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            placeButtons[i]->setBounds (r.removeFromTop (24));
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (cards.empty())
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (loc ("Aucune section pour l'instant.\n« Nouvelle section » crée un espace vide pour essayer une idée à part, à placer ensuite dans "
                                   "le morceau."),
                              getLocalBounds().reduced (12), juce::Justification::centredTop, 5, 1.0f);
            return;
        }
        for (std::size_t i = 0; i < cards.size(); ++i)
        {
            const auto& c = cards[i];
            auto r = cardArea (i);
            g.setColour (static_cast<int> (i) == hovered ? colours::panel.brighter (0.08f) : colours::panel);
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
            if (c.current)
            {
                g.setColour (colours::accent);
                g.drawRoundedRectangle (r.toFloat().reduced (0.75f), 6.0f, 1.5f);
            }
            g.setColour (c.colour);
            g.fillRoundedRectangle (r.toFloat().withWidth (5.0f), 2.5f);

            auto text = r.withTrimmedLeft (14).withTrimmedRight (kButtons + 14).reduced (0, 6);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawFittedText (c.name + (c.current ? loc ("  (ouverte)") : juce::String()), text.removeFromTop (20), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.5f));
            g.drawFittedText (c.details, text.removeFromTop (17), juce::Justification::centredLeft, 1, 0.8f);
            g.drawFittedText (c.placed, text.removeFromTop (17), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour (c.colour.withAlpha (0.9f));
            g.setFont (juce::FontOptions (12.5f));
            g.drawText (c.chords, text, juce::Justification::centredLeft, true);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (cardAt (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int i = cardAt (e.getPosition()); i >= 0 && e.mods.isPopupMenu())
            owner.showSectionMenu (cards[static_cast<std::size_t> (i)].id);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (const int i = cardAt (e.getPosition()); i >= 0)
            owner.openSpace (cards[static_cast<std::size_t> (i)].id);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int i = cardAt (e.getMouseDownPosition());
        if (i < 0 || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6 || owner.isDragAndDropActive())
            return;
        owner.startDragging (kSectionDrag + juce::String (cards[static_cast<std::size_t> (i)].id), this,
                             juce::ScaledImage (createComponentSnapshot (cardArea (static_cast<std::size_t> (i)).withHeight (28))), false);
    }

private:
    static constexpr int kButtons = 82;

    struct Card
    {
        int id = 0;
        juce::String name, details, placed, chords;
        juce::Colour colour;
        bool current = false;
    };

    juce::Rectangle<int> cardArea (std::size_t i) const { return { 0, static_cast<int> (i) * (kCard + kGap), getWidth(), kCard }; }

    int cardAt (juce::Point<int> p) const
    {
        for (std::size_t i = 0; i < cards.size(); ++i)
            if (cardArea (i).contains (p))
                return static_cast<int> (i);
        return -1;
    }

    void setHovered (int i)
    {
        if (i != hovered)
        {
            hovered = i;
            repaint();
        }
    }

    ProjectWidget& owner;
    std::vector<Card> cards;
    std::vector<std::unique_ptr<ToolButton>> openButtons, placeButtons;
    std::unique_ptr<NameEditor> editor;
    int hovered = -1;
};

// ---------------------------------------------------------------------------

/** The piece to scale: a row per level of the plan, the groups over what they hold. */
class ProjectWidget::PlanMap final : public juce::Component,
                                     public juce::SettableTooltipClient
{
public:
    explicit PlanMap (ProjectWidget& o) : owner (o) {}

    static constexpr int kRow = 24, kRuler = 16;

    void refresh()
    {
        const auto& state = owner.state;
        const auto& plan = state.getProject().plan;
        const auto piece = state.getSpaceContent (Project::kPiece);
        spans = spansOf (plan, *piece);
        total = piece->totalTicks();
        barTicks = juce::jmax (1, piece->timeSignature.barTicks());
        levels = 0;
        for (const auto& n : plan)
            levels = juce::jmax (levels, n.depth + 1);
        repaint();
    }

    int idealHeight() const { return total > 0 ? kRuler + levels * kRow : 0; }

    void paint (juce::Graphics& g) override
    {
        if (total <= 0)
            return;
        const auto& state = owner.state;
        const auto& plan = state.getProject().plan;

        // Bar numbers, spaced so that they stay readable.
        const int bars = (total + barTicks - 1) / barTicks;
        int step = 1;
        while (static_cast<float> (getWidth()) * static_cast<float> (step) / static_cast<float> (juce::jmax (1, bars)) < 34.0f)
            step = step < 4 ? step * 2 : step + 4;
        g.setFont (juce::FontOptions (11.0f));
        for (int bar = 0; bar < bars; bar += step)
        {
            const float x = xOf (bar * barTicks);
            g.setColour (colours::dim);
            g.fillRect (x, 0.0f, 1.0f, static_cast<float> (getHeight()));
            g.setColour (colours::textDim);
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 3.0f, 0.0f, 32.0f, static_cast<float> (kRuler)), juce::Justification::centredLeft);
        }

        for (std::size_t i = 0; i < plan.size(); ++i)
        {
            const auto& n = plan[i];
            if (spans[i].end <= spans[i].start)
                continue;
            const auto r = areaOf (i);
            const auto colour = colourOf (state, n);
            const bool selected = n.id == owner.selectedNode;
            g.setColour (colour.withAlpha (n.isGroup() ? 0.16f : 0.42f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (selected ? colours::text : colour.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, selected ? 1.8f : 1.0f);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (12.5f, n.isGroup() ? juce::Font::plain : juce::Font::bold));
            if (r.getWidth() > 20.0f)
                g.drawText (nameOf (state, n), r.reduced (5.0f, 0.0f), n.isGroup() ? juce::Justification::centred : juce::Justification::centredLeft, true);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int id = nodeAt (e.position); id != 0)
        {
            owner.selectNode (id);
            if (e.mods.isPopupMenu())
                owner.showNodeMenu (id);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto& plan = owner.state.getProject().plan;
        const int i = theory::findPlanNode (plan, nodeAt (e.position));
        setTooltip (i < 0 ? juce::String()
                          : nameOf (owner.state, plan[static_cast<std::size_t> (i)]) + ", " + barRange (spans[static_cast<std::size_t> (i)], barTicks));
    }

private:
    float xOf (int tick) const { return static_cast<float> (getWidth()) * static_cast<float> (tick) / static_cast<float> (juce::jmax (1, total)); }

    juce::Rectangle<float> areaOf (std::size_t i) const
    {
        const auto& n = owner.state.getProject().plan[i];
        const float x = xOf (spans[i].start), right = xOf (spans[i].end);
        // A leaf goes down to the last row, so that the bottom reads as the whole piece.
        const float y = static_cast<float> (kRuler + n.depth * kRow);
        const float bottom = n.isGroup() ? y + kRow : static_cast<float> (kRuler + levels * kRow);
        return { x + 0.5f, y + 1.0f, juce::jmax (2.0f, right - x - 1.0f), bottom - y - 2.0f };
    }

    int nodeAt (juce::Point<float> p) const
    {
        const auto& plan = owner.state.getProject().plan;
        for (std::size_t i = 0; i < plan.size() && i < spans.size(); ++i)
            if (spans[i].end > spans[i].start && areaOf (i).contains (p))
                return plan[i].id;
        return 0;
    }

    ProjectWidget& owner;
    std::vector<Span> spans;
    int total = 0, barTicks = 1, levels = 0;
};

// ---------------------------------------------------------------------------

/** The plan as an outline, reordered by dragging. */
class ProjectWidget::PlanList final : public juce::Component,
                                      public juce::DragAndDropTarget
{
public:
    explicit PlanList (ProjectWidget& o) : owner (o) { setWantsKeyboardFocus (true); }

    static constexpr int kRow = 34, kIndent = 22;

    void refresh (int width, int visibleHeight)
    {
        const auto& state = owner.state;
        const auto piece = state.getSpaceContent (Project::kPiece);
        const auto& plan = state.getProject().plan;
        const auto spans = spansOf (plan, *piece);
        const int barTicks = juce::jmax (1, piece->timeSignature.barTicks());

        rows.clear();
        for (std::size_t i = 0; i < plan.size(); ++i)
        {
            const auto& n = plan[i];
            Row r { n.id, n.depth, n.kind, nameOf (state, n), barRange (spans[i], barTicks), {}, colourOf (state, n), {} };
            if (! n.isGroup())
                r.chords = chordsText (piece->progression, theory::planFirstChord (plan, static_cast<int> (i)), n.chords);
            if (n.kind == Kind::section)
            {
                const auto section = state.getSpaceContent (n.section);
                if (! (section->timeSignature == piece->timeSignature))
                    r.warning = loc ("écrite en {0}", utf8 (section->timeSignature.text()));
            }
            rows.push_back (std::move (r));
        }
        setSize (width, juce::jmax (visibleHeight, static_cast<int> (rows.size()) * kRow + kRow));
        repaint();
    }

    void rename (int node)
    {
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (rows[i].id == node)
                NameEditor::open (editor, *this, rowArea (i).withTrimmedLeft (rows[i].depth * kIndent + 34).withWidth (180).reduced (0, 4),
                                  rows[i].name, [this, node] (const juce::String& name) { owner.state.renamePlanNode (node, theory::canonicalSectionLabel (name.toStdString())); });
    }

    void paint (juce::Graphics& g) override
    {
        if (rows.empty() && ! drop)
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (loc ("Le morceau est vide. Placez-y des sections (« Placer », ou en les glissant ici), réunissez-les en groupes, ou écrivez "
                                   "directement dans le morceau avec « Ouvrir »."),
                              getLocalBounds().reduced (12).withHeight (90), juce::Justification::centredTop, 5, 1.0f);
        }
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& r = rows[i];
            auto area = rowArea (i).reduced (0, 1);
            const bool selected = r.id == owner.selectedNode;
            g.setColour (selected ? colours::accent.withAlpha (0.2f) : (static_cast<int> (i) == hovered ? colours::panel.brighter (0.08f) : colours::panel));
            g.fillRoundedRectangle (area.toFloat(), 4.0f);

            // Lines from the groups down to what they hold.
            g.setColour (colours::dim);
            for (int d = 0; d < r.depth; ++d)
                g.fillRect (area.getX() + d * kIndent + 17, rowArea (i).getY(), 1, kRow);

            area.removeFromLeft (r.depth * kIndent + 8);
            const auto mark = area.removeFromLeft (18).toFloat();
            if (r.kind == Kind::group)
            {
                drawIcon (g, Icon::layers, mark.withSizeKeepingCentre (18.0f, 18.0f), colours::text);
            }
            else
            {
                g.setColour (r.colour);
                const auto dot = mark.withSizeKeepingCentre (12.0f, 12.0f);
                if (r.kind == Kind::section)
                    g.fillRoundedRectangle (dot, 3.0f);
                else
                    g.drawRoundedRectangle (dot.reduced (1.0f), 3.0f, 1.6f);
            }
            area.removeFromLeft (8);
            area.removeFromRight (8);

            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.5f));
            g.drawText (r.bars, area.removeFromRight (86), juce::Justification::centredRight, true);
            if (r.warning.isNotEmpty() && area.getWidth() > 220)
            {
                g.setColour (colours::secondary);
                g.drawText (r.warning, area.removeFromRight (92), juce::Justification::centredRight, true);
            }

            const juce::Font font (juce::FontOptions (15.0f, r.kind == Kind::passage ? juce::Font::plain : juce::Font::bold));
            const int nameWidth = juce::jmin (area.getWidth(), juce::GlyphArrangement::getStringWidthInt (font, r.name) + 14);
            g.setColour (colours::text);
            g.setFont (font);
            g.drawText (r.name, area.removeFromLeft (nameWidth), juce::Justification::centredLeft, true);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.5f));
            if (area.getWidth() > 40)
                g.drawText (r.chords, area, juce::Justification::centredLeft, true);
        }

        if (drop)
        {
            const int y = drop->index * kRow, x = drop->depth * kIndent + 8;
            g.setColour (colours::accent);
            g.fillRoundedRectangle (static_cast<float> (x), static_cast<float> (juce::jmax (0, y - 2)), static_cast<float> (getWidth() - x), 3.0f, 1.5f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (rowAt (e.y)); }
    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const int i = rowAt (e.y);
        const int id = i >= 0 ? rows[static_cast<std::size_t> (i)].id : 0;
        owner.selectNode (id);
        if (id != 0 && e.mods.isPopupMenu())
            owner.showNodeMenu (id);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = rowAt (e.y);
        if (i < 0)
            return;
        const auto& plan = owner.state.getProject().plan;
        const auto& n = plan[static_cast<std::size_t> (i)];
        if (n.isGroup())
            rename (n.id);
        else if (n.kind == Kind::section)
            owner.openSpace (n.section);
        else
            owner.openSpace (Project::kPiece, n.chords > 0 ? theory::planFirstChord (plan, i) : -1);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int i = rowAt (e.getMouseDownY());
        if (i < 0 || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6 || owner.isDragAndDropActive())
            return;
        owner.startDragging (kNodeDrag + juce::String (rows[static_cast<std::size_t> (i)].id), this,
                             juce::ScaledImage (createComponentSnapshot (rowArea (static_cast<std::size_t> (i)).withWidth (juce::jmin (getWidth(), 260)))), false);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const int node = owner.selectedNode;
        const auto& plan = owner.state.getProject().plan;
        const int i = theory::findPlanNode (plan, node);
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        {
            if (i >= 0)
                owner.state.removePlanNode (node);
            return i >= 0;
        }
        if (key == juce::KeyPress::F2Key && i >= 0)
        {
            rename (node);
            return true;
        }
        if ((key == juce::KeyPress::upKey || key == juce::KeyPress::downKey) && ! plan.empty())
        {
            const int step = key == juce::KeyPress::upKey ? -1 : 1;
            owner.selectNode (plan[static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (plan.size()) - 1, i + step))].id);
            return true;
        }
        return false;
    }

    // -- Drop of a section or of a row ------------------------------------------

    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        const auto what = d.description.toString();
        return what.startsWith (kSectionDrag) || what.startsWith (kNodeDrag);
    }

    void itemDragMove (const SourceDetails& d) override
    {
        const auto& plan = owner.state.getProject().plan;
        const int size = static_cast<int> (plan.size());
        const int y = d.localPosition.y;
        int index = juce::jlimit (0, size, (y + kRow / 2) / kRow);

        // On the middle of a group: into it, at the end.
        if (const int over = rowAt (y); over >= 0 && plan[static_cast<std::size_t> (over)].isGroup())
        {
            const int inRow = y - over * kRow;
            if (inRow > kRow / 4 && inRow < kRow * 3 / 4 && theory::planSubtreeEnd (plan, over) == over + 1)
                index = over + 1;
        }

        // The horizontal position chooses the level, among those that the place allows.
        const int highest = theory::maxPlanDepth (plan, index), lowest = juce::jmin (highest, theory::minPlanDepth (plan, index));
        int depth = juce::jlimit (lowest, highest, (d.localPosition.x - 10) / kIndent);
        if (index > 0 && plan[static_cast<std::size_t> (index - 1)].isGroup())
            depth = highest; // right under a group: into it
        drop = Drop { index, depth };
        repaint();
    }

    void itemDragExit (const SourceDetails&) override
    {
        drop.reset();
        repaint();
    }

    void itemDropped (const SourceDetails& d) override
    {
        itemDragMove (d);
        const auto place = *drop;
        drop.reset();
        repaint();
        const auto what = d.description.toString();
        const int id = what.fromFirstOccurrenceOf (":", false, false).getIntValue();
        if (what.startsWith (kSectionDrag))
        {
            owner.selectNode (owner.state.placeSection (id, place.index, place.depth));
        }
        else
        {
            owner.state.movePlanNode (id, place.index, place.depth);
            owner.selectNode (id);
        }
    }

private:
    struct Row
    {
        int id = 0, depth = 0;
        Kind kind = Kind::group;
        juce::String name, bars, chords;
        juce::Colour colour;
        juce::String warning;
    };
    struct Drop { int index = 0, depth = 0; };

    juce::Rectangle<int> rowArea (std::size_t i) const { return { 0, static_cast<int> (i) * kRow, getWidth(), kRow }; }
    int rowAt (int y) const { return y >= 0 && y / kRow < static_cast<int> (rows.size()) ? y / kRow : -1; }

    void setHovered (int i)
    {
        if (i != hovered)
        {
            hovered = i;
            repaint();
        }
    }

    ProjectWidget& owner;
    std::vector<Row> rows;
    std::unique_ptr<NameEditor> editor;
    std::optional<Drop> drop;
    int hovered = -1;
};

// ---------------------------------------------------------------------------

ProjectWidget::ProjectWidget (AppState& s)
    : Widget (s), sectionList (std::make_unique<SectionList> (*this)), planMap (std::make_unique<PlanMap> (*this)),
      planList (std::make_unique<PlanList> (*this))
{
    for (auto* l : { &sectionsTitle, &pieceTitle })
    {
        l->setFont (juce::FontOptions (17.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, colours::text);
        l->setBorderSize ({ 0, 0, 0, 0 });
        l->setMinimumHorizontalScale (0.7f);
        addAndMakeVisible (l);
    }

    newSectionButton.setTooltip (loc ("Ajouter une section vide, dans la tonalité et la mesure de l'espace ouvert"));
    newSectionButton.onClick = [this] { createSection(); };
    openPieceButton.setTooltip (loc ("Travailler sur le morceau complet : l'écouter, l'exporter, écrire entre les sections"));
    openPieceButton.onClick = [this] { openSpace (Project::kPiece); };
    groupButton.setTooltip (loc ("Ajouter un groupe (« Exposition », « Première partie »...) : glisser ensuite des lignes dessous, décalées à droite"));
    groupButton.onClick = [this]
    {
        // Next to a selected group, not inside it: groups are usually made one after the other.
        const auto [index, inside] = insertionPlace();
        const int selected = theory::findPlanNode (state.getProject().plan, selectedNode);
        const int depth = selected >= 0 ? state.getProject().plan[static_cast<std::size_t> (selected)].depth : inside;
        const int id = state.addPlanGroup (tr ("Groupe"), index, depth);
        selectNode (id);
        planList->rename (id);
    };
    passageButton.setTooltip (loc ("Ajouter un passage vide au morceau, pour une transition qui n'appartient à aucune section : les accords insérés à cet "
                                   "endroit dans le morceau iront dedans"));
    passageButton.onClick = [this]
    {
        const auto [index, depth] = insertionPlace();
        selectNode (state.addPlanPassage ({}, index, depth));
    };
    for (auto* b : { &newSectionButton, &openPieceButton, &groupButton, &passageButton })
        addAndMakeVisible (b);

    sectionView.setViewedComponent (sectionList.get(), false);
    planView.setViewedComponent (planList.get(), false);
    for (auto* v : { &sectionView, &planView })
    {
        v->setScrollBarsShown (true, false);
        addAndMakeVisible (v);
    }
    addAndMakeVisible (*planMap);
}

ProjectWidget::~ProjectWidget() = default;

void ProjectWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::projectChanged | AppState::progressionChanged | AppState::keyChanged | AppState::meterChanged
                    | AppState::notationChanged | AppState::tuningChanged | AppState::tempoChanged)) == 0)
        return;
    stale = true;
    if (isShowing())
        refresh();
}

void ProjectWidget::visibilityChanged()
{
    if (isVisible() && stale)
        refresh();
}

void ProjectWidget::refresh()
{
    stale = false;
    const auto& project = state.getProject();
    if (theory::findPlanNode (project.plan, selectedNode) < 0)
        selectedNode = 0;

    const auto piece = state.getSpaceContent (Project::kPiece);
    sectionsTitle.setText (project.sections.empty() ? loc ("Sections") : loc ("Sections ({0})", juce::String (static_cast<int> (project.sections.size()))),
                           juce::dontSendNotification);
    pieceTitle.setText (loc ("Morceau complet{0}", piece->progression.empty() ? juce::String() : utf8 (" · ") + barsText (piece->bars())),
                        juce::dontSendNotification);
    planMap->refresh();
    resized();
}

void ProjectWidget::openSpace (int space, int chord)
{
    state.openSpace (space);
    if (chord >= 0)
        state.setSelectedChordIndex (chord);
    if (auto* tabs = findParentComponentOfClass<juce::TabbedComponent>())
        tabs->setCurrentTabIndex (findWidget ("composition"));
}

void ProjectWidget::createSection()
{
    const int id = state.addSection (trf ("Section {0}", std::to_string (state.getProject().sections.size() + 1)));
    sectionList->rename (id);
}

void ProjectWidget::selectNode (int node)
{
    if (node == selectedNode)
        return;
    selectedNode = node;
    planMap->repaint();
    planList->repaint();
}

std::pair<int, int> ProjectWidget::insertionPlace() const
{
    const auto& plan = state.getProject().plan;
    const int i = theory::findPlanNode (plan, selectedNode);
    if (i < 0)
        return { static_cast<int> (plan.size()), 0 };
    const auto& n = plan[static_cast<std::size_t> (i)];
    return { theory::planSubtreeEnd (plan, i), n.depth + (n.isGroup() ? 1 : 0) };
}

void ProjectWidget::showSectionMenu (int section)
{
    juce::PopupMenu menu;
    menu.addItem (1, loc ("Ouvrir"));
    menu.addItem (2, loc ("Placer dans le morceau"));
    menu.addSeparator();
    menu.addItem (3, loc ("Renommer…"));
    menu.addItem (4, loc ("Dupliquer"));
    const int placed = state.countPlacements (section);
    menu.addItem (5, placed == 0 ? loc ("Supprimer") : loc ("Supprimer, et la retirer du morceau"));
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ProjectWidget> (this), section] (int chosen)
    {
        if (safe == nullptr)
            return;
        auto& app = safe->state;
        if (chosen == 1)
            safe->openSpace (section);
        else if (chosen == 2)
        {
            const auto [index, depth] = safe->insertionPlace();
            safe->selectNode (app.placeSection (section, index, depth));
        }
        else if (chosen == 3)
            safe->sectionList->rename (section);
        else if (chosen == 4)
            safe->sectionList->rename (app.duplicateSection (section));
        else if (chosen == 5)
            app.removeSection (section);
    });
}

void ProjectWidget::showNodeMenu (int node)
{
    const auto& plan = state.getProject().plan;
    const int i = theory::findPlanNode (plan, node);
    if (i < 0)
        return;
    const auto n = plan[static_cast<std::size_t> (i)];

    juce::PopupMenu menu;
    if (n.kind == Kind::section)
        menu.addItem (1, loc ("Ouvrir la section"));
    if (! n.isGroup())
        menu.addItem (2, loc ("Voir dans le morceau"), n.chords > 0);
    if (n.kind == Kind::passage)
        menu.addItem (3, loc ("Transformer en sections (selon sa forme)"), n.chords > 0);
    if (n.kind == Kind::section)
        menu.addItem (4, loc ("Rendre indépendante (variante)"), state.countPlacements (n.section) > 1);
    if (n.isGroup())
        menu.addItem (5, loc ("Dégrouper"));
    menu.addSeparator();
    menu.addItem (6, loc ("Renommer…"));
    menu.addItem (7, loc ("Dupliquer"));
    menu.addItem (8, loc ("Retirer du morceau"));
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ProjectWidget> (this), n, first = theory::planFirstChord (plan, i)] (int chosen)
    {
        if (safe == nullptr)
            return;
        auto& app = safe->state;
        switch (chosen)
        {
            case 1: safe->openSpace (n.section); break;
            case 2: safe->openSpace (Project::kPiece, first); break;
            case 3: app.passageToSections (n.id); break;
            case 4: app.unlinkPlanNode (n.id); break;
            case 5: app.ungroupPlanNode (n.id); break;
            case 6: safe->planList->rename (n.id); break;
            case 7: app.duplicatePlanNode (n.id); break;
            case 8: app.removePlanNode (n.id); break;
            default: break;
        }
    });
}

void ProjectWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
}

void ProjectWidget::resized()
{
    auto area = getLocalBounds().reduced (12, 10);
    auto left = area.removeFromLeft (juce::jlimit (250, 380, area.getWidth() * 2 / 5));
    area.removeFromLeft (16);

    auto row = left.removeFromTop (28);
    newSectionButton.setBounds (row.removeFromRight (juce::jmin (row.getWidth() - 90, newSectionButton.getIdealWidth (true))));
    sectionsTitle.setBounds (row);
    left.removeFromTop (8);
    sectionView.setBounds (left);

    row = area.removeFromTop (28);
    const bool texts = row.getWidth() > 470;
    for (auto* b : { &passageButton, &groupButton, &openPieceButton })
    {
        b->setShowsText (texts || b == &openPieceButton);
        b->setBounds (row.removeFromRight (b->getIdealWidth (b->showsText())));
        row.removeFromRight (6);
    }
    pieceTitle.setBounds (row);
    area.removeFromTop (8);
    if (const int height = planMap->idealHeight(); height > 0)
    {
        planMap->setBounds (area.removeFromTop (juce::jmin (height, area.getHeight() / 2)));
        area.removeFromTop (10);
    }
    else
    {
        planMap->setBounds ({});
    }
    planView.setBounds (area);

    // The lists keep room for their scroll bar.
    sectionList->refresh (sectionView.getWidth() - sectionView.getScrollBarThickness() - 2);
    planList->refresh (planView.getWidth() - planView.getScrollBarThickness() - 2, planView.getHeight() - 2);
}

} // namespace mbox
