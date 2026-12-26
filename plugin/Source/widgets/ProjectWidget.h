#pragma once

#include "Toolbar.h"
#include "Widget.h"

#include <functional>
#include <memory>

namespace mbox
{

/**
    "Projet" tab: the sections of the project, and the plan that gathers them
    into the piece (see Project in AppState.h).

    On the left, the sections: each one is a space of its own, where every tab
    of the editor works ("Ouvrir", or a double click). "Placer" adds it to the
    piece; it can also be dragged to a precise place of the plan.

    On the right, the piece: a map to scale (groups above, their sections
    below) and the plan as an outline. Rows are dragged to reorder them, into
    or out of a group. A section may be placed several times: its placements
    are linked, editing one edits them all, until "Rendre indépendante".
    A passage holds chords written straight in the piece (what was composed
    before there were sections, a transition): it can be cut into sections.
*/
class ProjectWidget final : public Widget,
                            public juce::DragAndDropContainer
{
public:
    explicit ProjectWidget (AppState&);
    ~ProjectWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class SectionList;
    class PlanMap;
    class PlanList;
    class NameEditor;

    void appStateChanged (AppState&, int changes) override;
    void visibilityChanged() override;
    void refresh();
    void openSpace (int space, int chord = -1); // and shows the "Composition" tab
    void createSection();
    void showSectionMenu (int section);
    void showNodeMenu (int node);
    void selectNode (int node);
    /** Where the "+" buttons add: after the selected node (inside it, for a group). */
    std::pair<int, int> insertionPlace() const; // index in the plan, depth

    juce::Label sectionsTitle, pieceTitle;
    ToolButton newSectionButton { Icon::plus, loc ("Nouvelle section") };
    ToolButton openPieceButton { Icon::compose, loc ("Ouvrir") };
    ToolButton groupButton { Icon::layers, loc ("Groupe") };
    ToolButton passageButton { Icon::insert, loc ("Passage libre") };
    juce::Viewport sectionView, planView;
    std::unique_ptr<SectionList> sectionList;
    std::unique_ptr<PlanMap> planMap;
    std::unique_ptr<PlanList> planList;
    int selectedNode = 0;
    bool stale = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProjectWidget)
};

} // namespace mbox
