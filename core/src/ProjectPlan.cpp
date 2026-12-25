#include "mbox/theory/ProjectPlan.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace mbox::theory
{

namespace
{
    int size (const ProjectPlan& plan) { return static_cast<int> (plan.size()); }
    const PlanNode& at (const ProjectPlan& plan, int i) { return plan[static_cast<std::size_t> (i)]; }
    PlanNode& at (ProjectPlan& plan, int i) { return plan[static_cast<std::size_t> (i)]; }
} // namespace

int findPlanNode (const ProjectPlan& plan, int id)
{
    for (int i = 0; i < size (plan); ++i)
        if (at (plan, i).id == id)
            return i;
    return -1;
}

int planSubtreeEnd (const ProjectPlan& plan, int index)
{
    if (index < 0 || index >= size (plan))
        return size (plan);
    int end = index + 1;
    while (end < size (plan) && at (plan, end).depth > at (plan, index).depth)
        ++end;
    return end;
}

int maxPlanDepth (const ProjectPlan& plan, int beforeIndex)
{
    beforeIndex = std::clamp (beforeIndex, 0, size (plan));
    if (beforeIndex == 0)
        return 0;
    const auto& previous = at (plan, beforeIndex - 1);
    return previous.depth + (previous.isGroup() ? 1 : 0);
}

int minPlanDepth (const ProjectPlan& plan, int beforeIndex)
{
    return beforeIndex >= 0 && beforeIndex < size (plan) ? at (plan, beforeIndex).depth : 0;
}

void normalisePlan (ProjectPlan& plan)
{
    for (int i = 0; i < size (plan); ++i)
        at (plan, i).depth = std::clamp (at (plan, i).depth, 0, maxPlanDepth (plan, i));
}

void insertPlanNodes (ProjectPlan& plan, int beforeIndex, int depth, std::vector<PlanNode> nodes)
{
    beforeIndex = std::clamp (beforeIndex, 0, size (plan));
    const int highest = maxPlanDepth (plan, beforeIndex);
    depth = std::clamp (depth, std::min (minPlanDepth (plan, beforeIndex), highest), highest);
    for (auto& n : nodes)
        n.depth += depth;
    plan.insert (plan.begin() + beforeIndex, std::make_move_iterator (nodes.begin()), std::make_move_iterator (nodes.end()));
    normalisePlan (plan);
}

bool movePlanNode (ProjectPlan& plan, int index, int beforeIndex, int depth)
{
    if (index < 0 || index >= size (plan))
        return false;
    const int end = planSubtreeEnd (plan, index);
    beforeIndex = std::clamp (beforeIndex, 0, size (plan));
    if (beforeIndex > index && beforeIndex < end)
        return false;

    std::vector<PlanNode> moved (plan.begin() + index, plan.begin() + end);
    const int base = moved.front().depth;
    for (auto& n : moved)
        n.depth -= base;
    plan.erase (plan.begin() + index, plan.begin() + end);
    insertPlanNodes (plan, beforeIndex >= end ? beforeIndex - (end - index) : beforeIndex, depth, std::move (moved));
    return true;
}

int planFirstChord (const ProjectPlan& plan, int index)
{
    int chords = 0;
    for (int i = 0; i < std::min (index, size (plan)); ++i)
        chords += at (plan, i).chords;
    return chords;
}

int planChords (const ProjectPlan& plan, int index)
{
    int chords = 0;
    for (int i = index, end = planSubtreeEnd (plan, index); i >= 0 && i < end; ++i)
        chords += at (plan, i).chords;
    return chords;
}

int planLeafOfChord (const ProjectPlan& plan, int chord)
{
    if (chord < 0)
        return -1;
    int start = 0;
    for (int i = 0; i < size (plan); ++i)
    {
        start += at (plan, i).chords;
        if (chord < start)
            return i;
    }
    return -1;
}

// ---------------------------------------------------------------------------

void planChordInserted (ProjectPlan& plan, int index)
{
    int start = 0, before = -1, emptyPassage = -1, after = -1;
    for (int i = 0; i < size (plan); ++i)
    {
        auto& n = at (plan, i);
        if (n.isGroup())
            continue;
        const int end = start + n.chords;
        if (index > start && index < end)
        {
            ++n.chords;
            return;
        }
        if (end == index && n.chords > 0)
            before = i;
        if (start == index && n.chords > 0 && after < 0)
            after = i;
        if (start == index && n.chords == 0 && n.kind == PlanNode::Kind::passage && emptyPassage < 0)
            emptyPassage = i;
        start = end;
    }
    if (const int chosen = emptyPassage >= 0 ? emptyPassage : (before >= 0 ? before : after); chosen >= 0)
        ++at (plan, chosen).chords;
}

void planChordRemoved (ProjectPlan& plan, int index)
{
    if (const int leaf = planLeafOfChord (plan, index); leaf >= 0)
        --at (plan, leaf).chords;
}

void planChordsReplaced (ProjectPlan& plan, int first, int last, int count)
{
    if (last < first)
        return;
    const int delta = count - (last - first + 1);
    const auto moved = [&] (int limit)
    {
        if (limit <= first)
            return limit;
        if (limit > last)
            return limit + delta;
        return first + std::min (limit - first, count);
    };
    int start = 0;
    for (auto& n : plan)
    {
        const int end = start + n.chords;
        n.chords = moved (end) - moved (start);
        start = end;
    }
}

} // namespace mbox::theory
