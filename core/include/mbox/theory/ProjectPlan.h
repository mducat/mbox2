#pragma once

#include <functional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Plan of a piece made of sections written apart: an ordered tree of groups
    ("Exposition", "Couplets"), of placements of a section, and of passages
    that belong to the piece alone (a transition).

    The nodes are kept in reading order, each with its depth, as in an
    outline: the children of a group are the deeper nodes that follow it. The
    leaves (sections and passages) cut the progression of the piece into
    consecutive blocks: each one says how many chords it covers, possibly none.
*/
struct PlanNode
{
    enum class Kind
    {
        group,   // holds other nodes
        section, // a section of the project, linked: `section` is its id
        passage  // chords written straight in the piece
    };

    int id = 0;        // unique in the project
    Kind kind = Kind::group;
    int depth = 0;     // 0 = top level
    std::string name;  // of a group or a passage (a section has its own)
    int section = 0;   // id of the section placed here
    int chords = 0;    // leaves: chords of the piece it covers

    bool isGroup() const noexcept { return kind == Kind::group; }

    friend bool operator== (const PlanNode&, const PlanNode&) = default;
};

using ProjectPlan = std::vector<PlanNode>;

/** Index of the node with this id, -1 if none. */
int findPlanNode (const ProjectPlan& plan, int id);

/** One past the last descendant of plan[index] (index + 1 for a leaf or an empty group). */
int planSubtreeEnd (const ProjectPlan& plan, int index);

/** Makes the depths consistent: a node is at most one level under the group before it, never under a leaf. */
void normalisePlan (ProjectPlan& plan);

/**
    Moves a node and its descendants before the node now at `beforeIndex`
    (plan.size() = at the end), at `depth` (clamped to what the place
    allows). Returns false, without changes, when the target is inside the
    moved subtree and the move would make no sense.
*/
bool movePlanNode (ProjectPlan& plan, int index, int beforeIndex, int depth);

/** Inserts nodes (a subtree starting at depth 0) before `beforeIndex`, at `depth` (clamped). */
void insertPlanNodes (ProjectPlan& plan, int beforeIndex, int depth, std::vector<PlanNode> nodes);

/** Greatest depth allowed for a node inserted before `beforeIndex`. */
int maxPlanDepth (const ProjectPlan& plan, int beforeIndex);

/** Smallest depth that does not cut the group around `beforeIndex` in two. */
int minPlanDepth (const ProjectPlan& plan, int beforeIndex);

/** First chord of plan[index]: chords covered by the leaves before it. */
int planFirstChord (const ProjectPlan& plan, int index);

/** Chords covered by plan[index] and its descendants. */
int planChords (const ProjectPlan& plan, int index);

/** Index of the leaf that covers this chord, -1 if none. */
int planLeafOfChord (const ProjectPlan& plan, int chord);

// -- Following the edits of the piece ------------------------------------------

/**
    A chord was inserted at `index`: it joins the leaf it falls into. Between
    two leaves it joins an empty passage standing there, else the leaf before
    (the first leaf at the very start).
*/
void planChordInserted (ProjectPlan& plan, int index);

void planChordRemoved (ProjectPlan& plan, int index);

/** Chords first..last (inclusive) were replaced by `count` chords. A limit between leaves inside the range is kept as far as the new chords go. */
void planChordsReplaced (ProjectPlan& plan, int first, int last, int count);

} // namespace mbox::theory
