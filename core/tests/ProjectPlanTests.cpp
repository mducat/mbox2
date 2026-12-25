#include <catch2/catch_test_macros.hpp>

#include <mbox/theory/ProjectPlan.h>

using namespace mbox::theory;

namespace
{
    PlanNode group (int id, int depth) { return { id, PlanNode::Kind::group, depth, "G", 0, 0 }; }
    PlanNode section (int id, int depth, int chords) { return { id, PlanNode::Kind::section, depth, "", 100 + id, chords }; }
    PlanNode passage (int id, int depth, int chords) { return { id, PlanNode::Kind::passage, depth, "P", 0, chords }; }

    // 1 [ 2 (4 chords), 3 (2) ], 4 (3)
    ProjectPlan example() { return { group (1, 0), section (2, 1, 4), passage (3, 1, 2), section (4, 0, 3) }; }

    std::vector<int> ids (const ProjectPlan& p)
    {
        std::vector<int> v;
        for (const auto& n : p) v.push_back (n.id);
        return v;
    }
    std::vector<int> depths (const ProjectPlan& p)
    {
        std::vector<int> v;
        for (const auto& n : p) v.push_back (n.depth);
        return v;
    }
    std::vector<int> chords (const ProjectPlan& p)
    {
        std::vector<int> v;
        for (const auto& n : p) v.push_back (n.chords);
        return v;
    }
    using V = std::vector<int>;
} // namespace

TEST_CASE ("The plan of a project reads as a tree", "[project-plan]")
{
    const auto p = example();
    CHECK (findPlanNode (p, 3) == 2);
    CHECK (findPlanNode (p, 9) == -1);
    CHECK (planSubtreeEnd (p, 0) == 3);
    CHECK (planSubtreeEnd (p, 1) == 2);
    CHECK (planFirstChord (p, 3) == 6);
    CHECK (planChords (p, 0) == 6);
    CHECK (planLeafOfChord (p, 0) == 1);
    CHECK (planLeafOfChord (p, 4) == 2);
    CHECK (planLeafOfChord (p, 8) == 3);
    CHECK (planLeafOfChord (p, 9) == -1);
}

TEST_CASE ("Nodes of the plan move with their descendants", "[project-plan]")
{
    auto p = example();
    REQUIRE (movePlanNode (p, 0, 4, 0)); // the group after the last section
    CHECK (ids (p) == V { 4, 1, 2, 3 });
    CHECK (depths (p) == V { 0, 0, 1, 1 });

    p = example();
    CHECK_FALSE (movePlanNode (p, 0, 2, 1)); // into itself
    CHECK (p == example());

    REQUIRE (movePlanNode (p, 3, 1, 5)); // into the group, first; the depth is clamped
    CHECK (ids (p) == V { 1, 4, 2, 3 });
    CHECK (depths (p) == V { 0, 1, 1, 1 });

    p = example();
    REQUIRE (movePlanNode (p, 2, 3, 0)); // same place, out of the group
    CHECK (ids (p) == V { 1, 2, 3, 4 });
    CHECK (depths (p) == V { 0, 1, 0, 0 });

    p = example();
    REQUIRE (movePlanNode (p, 3, 2, 0)); // between two children: the group is not cut in two
    CHECK (depths (p) == V { 0, 1, 1, 1 });

    ProjectPlan broken { section (1, 3, 1), section (2, 1, 1), group (3, 0), section (4, 2, 1) };
    normalisePlan (broken);
    CHECK (depths (broken) == V { 0, 0, 0, 1 });
}

TEST_CASE ("The blocks of the plan follow the chords of the piece", "[project-plan]")
{
    auto p = example();
    planChordInserted (p, 2);
    CHECK (chords (p) == V { 0, 5, 2, 3 });
    planChordInserted (p, 5); // on a limit: joins the block before
    CHECK (chords (p) == V { 0, 6, 2, 3 });
    planChordInserted (p, 0);
    CHECK (chords (p) == V { 0, 7, 2, 3 });
    planChordInserted (p, 12); // at the end
    CHECK (chords (p) == V { 0, 7, 2, 4 });
    planChordRemoved (p, 7);
    CHECK (chords (p) == V { 0, 7, 1, 4 });

    ProjectPlan gap { section (1, 0, 2), passage (2, 0, 0), section (3, 0, 2) };
    planChordInserted (gap, 2); // an empty passage waits for its chords
    CHECK (chords (gap) == V { 2, 1, 2 });
}

TEST_CASE ("Replacing chords keeps the blocks around them", "[project-plan]")
{
    auto p = example();
    planChordsReplaced (p, 1, 2, 3); // inside a block
    CHECK (chords (p) == V { 0, 5, 2, 3 });

    p = example();
    planChordsReplaced (p, 0, 8, 9); // the whole piece, chord for chord
    CHECK (p == example());

    p = example();
    planChordsReplaced (p, 0, 8, 5); // shorter: the last blocks are emptied
    CHECK (chords (p) == V { 0, 4, 1, 0 });

    p = example();
    planChordsReplaced (p, 3, 6, 1); // across three blocks
    CHECK (chords (p) == V { 0, 4, 0, 2 });
}
