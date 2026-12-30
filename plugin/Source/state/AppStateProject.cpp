// The project side of AppState: spaces, sections, and the plan that gathers them into the piece.

#include "AppState.h"

#include "CompositionLines.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <set>
#include <utility>

namespace mbox
{

namespace
{
    namespace ids
    {
        const juce::Identifier project { "Project" };
        const juce::Identifier name { "name" };
        const juce::Identifier current { "current" };
        const juce::Identifier nextId { "nextId" };
        const juce::Identifier section { "Section" };
        const juce::Identifier content { "Content" };
        const juce::Identifier plan { "Plan" };
        const juce::Identifier node { "Node" };
        const juce::Identifier id { "id" };
        const juce::Identifier kind { "kind" };
        const juce::Identifier depth { "depth" };
        const juce::Identifier sectionId { "section" };
        const juce::Identifier chords { "chords" };
        const juce::Identifier tempo { "tempo" };
    } // namespace ids

    using Kind = theory::PlanNode::Kind;

    constexpr const char* kPassageName = "Passage libre";
    constexpr const char* kFormSeparator = " \xc2\xb7 "; // between a section and a part of its own form: "Couplet · A"

    std::string trimmed (const std::string& s) { return juce::String::fromUTF8 (s.c_str()).trim().toStdString(); }

    /** The last note can't be tied to what follows the slice. */
    void endTies (std::vector<WrittenNote>& notes)
    {
        if (! notes.empty())
            notes.back().tie = false;
    }

    std::vector<WrittenNote> notesIn (const std::vector<WrittenNote>& line, int first, int count)
    {
        std::vector<WrittenNote> result;
        for (auto w : line)
            if (w.chordIndex >= first && w.chordIndex < first + count)
            {
                w.chordIndex -= first;
                result.push_back (w);
            }
        endTies (result);
        return result;
    }

    std::vector<WrittenNote> writtenNotes (const std::vector<ShownLineNote>& line)
    {
        std::vector<WrittenNote> result;
        for (const auto& s : line)
            result.push_back (s.note);
        endTies (result);
        return result;
    }

    /** Marks of a section on the piece: its name, or its own form under its name ("Couplet · A"). */
    std::vector<theory::FormSection> formInPiece (const std::vector<theory::FormSection>& own, const std::string& name)
    {
        std::vector<theory::FormSection> marks;
        if (own.empty() || own.front().first > 0)
            marks.push_back ({ name, 0, 1 });
        for (auto s : own)
        {
            if (s.label != name)
                s.label = name + kFormSeparator + s.label;
            marks.push_back (std::move (s));
        }
        return marks;
    }

    /** The other way: the form of the section from its marks on the piece. */
    std::vector<theory::FormSection> formInSection (const std::vector<theory::FormSection>& marks, const std::string& name)
    {
        std::vector<theory::FormSection> own;
        const auto prefix = name + kFormSeparator;
        for (auto s : marks)
        {
            if (s.label.starts_with (prefix))
                s.label = s.label.substr (prefix.size());
            if (! (s == theory::FormSection { name, 0, 1 }))
                own.push_back (std::move (s));
        }
        return own;
    }
} // namespace

int SpaceContent::totalTicks() const noexcept
{
    int ticks = 0;
    for (const auto& c : progression)
        ticks += c.ticks;
    return ticks;
}

double SpaceContent::bars() const noexcept
{
    return static_cast<double> (totalTicks()) / juce::jmax (1, timeSignature.barTicks());
}

const ProjectSection* Project::findSection (int id) const noexcept
{
    for (const auto& s : sections)
        if (s.id == id)
            return &s;
    return nullptr;
}

ProjectSection* AppState::sectionWithId (int id) noexcept
{
    return const_cast<ProjectSection*> (std::as_const (project).findSection (id));
}

// ---------------------------------------------------------------------------
// Spaces

std::string AppState::getSpaceName (int space) const
{
    const auto* s = project.findSection (space);
    return s != nullptr ? s->name : std::string (tr ("Morceau complet"));
}

std::shared_ptr<const SpaceContent> AppState::getSpaceContent (int space) const
{
    if (space == project.currentSpace)
        return std::make_shared<SpaceContent> (captureContent());
    if (const auto* s = project.findSection (space))
        return s->content;
    return project.piece;
}

void AppState::storeCurrentSpace()
{
    auto content = std::make_shared<SpaceContent> (captureContent());
    if (auto* s = sectionWithId (project.currentSpace))
        s->content = std::move (content);
    else
        project.piece = std::move (content);
}

void AppState::convertStoredSpaces (const std::function<void (SpaceContent&)>& convert)
{
    const auto converted = [&] (std::shared_ptr<const SpaceContent>& content)
    {
        auto copy = std::make_shared<SpaceContent> (*content); // the history may share the original
        convert (*copy);
        content = std::move (copy);
    };
    converted (project.piece);
    for (auto& s : project.sections)
        converted (s.content);
}

void AppState::openSpace (int space)
{
    if (space == project.currentSpace || (space != Project::kPiece && project.findSection (space) == nullptr))
        return;
    closeUndoStep();
    storeCurrentSpace();
    project.currentSpace = space;
    applyContent (*(space == Project::kPiece ? project.piece : project.findSection (space)->content));
    exploredScale.reset();
    exploredCaption.clear();
    {
        const juce::ScopedValueSetter<bool> guard (restoring, true); // not a step of the history
        notify (spaceChanged | exploredChanged);
    }
    committed = capture();
}

// ---------------------------------------------------------------------------
// Tempo

void AppState::setTempo (double quartersPerMinute)
{
    quartersPerMinute = juce::jlimit (kMinTempo, kMaxTempo, quartersPerMinute);
    if (isInPiece() ? juce::approximatelyEqual (project.tempo, quartersPerMinute)
                    : ownTempo && juce::approximatelyEqual (*ownTempo, quartersPerMinute))
        return;
    if (isInPiece())
        project.tempo = quartersPerMinute;
    else
        ownTempo = quartersPerMinute;
    notify (tempoChanged, tr ("changer de tempo"));
}

void AppState::setFollowsProjectTempo (bool shouldFollow)
{
    if (isInPiece() || shouldFollow == followsProjectTempo())
        return;
    if (shouldFollow)
        ownTempo.reset();
    else
        ownTempo = project.tempo;
    notify (tempoChanged, shouldFollow ? tr ("suivre le tempo du projet") : tr ("changer de tempo"));
}

std::vector<double> AppState::chordTempos() const
{
    std::vector<double> tempos (progression.size(), getTempo());
    if (! isInPiece())
        return tempos;
    std::size_t chord = 0;
    for (const auto& n : project.plan)
    {
        const auto* section = n.kind == Kind::section ? project.findSection (n.section) : nullptr;
        for (int i = 0; i < n.chords && chord < tempos.size(); ++i, ++chord)
            if (section != nullptr)
                tempos[chord] = section->content->tempo.value_or (project.tempo);
    }
    return tempos;
}

// ---------------------------------------------------------------------------
// Between the piece and its sections

AppState::Slice AppState::sliceOf (const SpaceContent& piece, int first, int count)
{
    Slice s;
    const int size = static_cast<int> (piece.progression.size());
    first = juce::jlimit (0, size, first);
    count = juce::jlimit (0, size - first, count);
    s.progression.assign (piece.progression.begin() + first, piece.progression.begin() + first + count);
    s.melody = notesIn (piece.writtenMelody, first, count);
    s.bass = notesIn (piece.writtenBass, first, count);
    for (auto f : piece.sections)
        if (f.first >= first && f.first < first + count)
        {
            f.first -= first;
            s.form.push_back (std::move (f));
        }
    return s;
}

AppState::Slice AppState::sectionSlice (const SpaceContent& section) const
{
    AppState scratch;
    scratch.tuning = tuning;
    scratch.applyContent (section);
    const auto lines = computeShownLines (scratch);
    return { section.progression, writtenNotes (lines.melody), writtenNotes (lines.bass), section.sections };
}

std::map<int, AppState::Slice> AppState::passageSlices() const
{
    const auto piece = getSpaceContent (Project::kPiece);
    std::map<int, Slice> slices;
    int first = 0;
    for (const auto& n : project.plan)
    {
        if (n.kind == Kind::passage)
        {
            auto slice = sliceOf (*piece, first, n.chords);
            std::erase (slice.form, theory::FormSection { n.name, 0, 1 }); // the mark assemblePiece adds
            slices.emplace (n.id, std::move (slice));
        }
        first += n.chords;
    }
    return slices;
}

SpaceContent AppState::assemblePiece (const std::map<int, Slice>& passages, const theory::ProjectPlan& oldPlan)
{
    SpaceContent piece = *getSpaceContent (Project::kPiece);

    // The selected chord, by its place in its block.
    int selectedNode = 0, selectedOffset = 0, selectedFromEnd = 0;
    std::optional<ProgressionChord> selected;
    if (const int leaf = theory::planLeafOfChord (oldPlan, piece.selectedIndex); leaf >= 0)
    {
        selectedNode = oldPlan[static_cast<std::size_t> (leaf)].id;
        selectedOffset = piece.selectedIndex - theory::planFirstChord (oldPlan, leaf);
        selectedFromEnd = oldPlan[static_cast<std::size_t> (leaf)].chords - selectedOffset;
        selected = piece.progression[static_cast<std::size_t> (piece.selectedIndex)];
    }

    const bool hadMelody = ! piece.writtenMelody.empty(), hadBass = ! piece.writtenBass.empty();
    piece.progression.clear();
    piece.writtenMelody.clear();
    piece.writtenBass.clear();
    piece.sections.clear();
    piece.selectedIndex = -1;

    std::map<int, Slice> sectionSlices;
    for (auto& n : project.plan)
    {
        if (n.isGroup())
            continue;
        const int first = static_cast<int> (piece.progression.size());
        Slice slice;
        if (n.kind == Kind::section)
        {
            if (sectionSlices.find (n.section) == sectionSlices.end())
                sectionSlices.emplace (n.section, sectionSlice (*getSpaceContent (n.section)));
            slice = sectionSlices[n.section];
            slice.form = formInPiece (slice.form, getSpaceName (n.section));
        }
        else
        {
            if (const auto it = passages.find (n.id); it != passages.end())
                slice = it->second;
            // Else the passage would read as the end of the section before it.
            if (! piece.sections.empty() && (slice.form.empty() || slice.form.front().first > 0))
                slice.form.insert (slice.form.begin(), theory::FormSection { n.name, 0, 1 });
        }

        n.chords = static_cast<int> (slice.progression.size());
        if (n.id == selectedNode && n.chords > 0)
        {
            // Chords added or removed before it, through another placement of the section: counted from the end.
            const auto isSelected = [&] (int offset) { return offset >= 0 && offset < n.chords && slice.progression[static_cast<std::size_t> (offset)] == *selected; };
            const int fromEnd = n.chords - selectedFromEnd;
            piece.selectedIndex = first + (! isSelected (selectedOffset) && isSelected (fromEnd) ? fromEnd : juce::jmin (selectedOffset, n.chords - 1));
        }
        piece.progression.insert (piece.progression.end(), slice.progression.begin(), slice.progression.end());
        for (auto [from, to] : { std::pair { &slice.melody, &piece.writtenMelody }, std::pair { &slice.bass, &piece.writtenBass } })
            for (auto w : *from)
            {
                w.chordIndex += first;
                to->push_back (w);
            }
        if (n.chords > 0)
            for (auto f : slice.form)
            {
                f.first += first;
                piece.sections.push_back (std::move (f));
            }
    }
    piece.sections = theory::normaliseSections (std::move (piece.sections), static_cast<int> (piece.progression.size()));

    piece.writtenMelody = cleanedUp (std::move (piece.writtenMelody), piece.progression);
    piece.writtenBass = cleanedUp (std::move (piece.writtenBass), piece.progression);

    // The first melody or bass brought by a section is shown and heard.
    if (! hadMelody && ! piece.writtenMelody.empty())
        piece.counterLine.enabled = piece.counterLine.written = true;
    if (! hadBass && ! piece.writtenBass.empty())
        piece.bassLine.enabled = piece.bassLine.written = true;
    return piece;
}

void AppState::fitPlanToPiece()
{
    auto& plan = project.plan;
    const int size = static_cast<int> (progression.size());
    int covered = theory::planFirstChord (plan, static_cast<int> (plan.size()));

    // Chords added at the end belong to the piece alone, not to the section placed last.
    if (covered < size)
    {
        if (plan.empty() || plan.back().kind != Kind::passage)
            plan.push_back ({ project.nextId++, Kind::passage, 0, kPassageName, 0, 0 });
        plan.back().chords += size - covered;
    }
    for (auto it = plan.rbegin(); covered > size && it != plan.rend(); ++it)
    {
        const int cut = juce::jmin (covered - size, it->chords);
        it->chords -= cut;
        covered -= cut;
    }
}

void AppState::followPlan (const std::function<void (theory::ProjectPlan&)>& edit)
{
    if (! isInPiece())
        return;
    if (edit)
        edit (project.plan);
    fitPlanToPiece();
}

void AppState::writeBackToSections (const UndoStep& step)
{
    const auto piece = captureContent();
    const auto oldMeter = step.document.content.timeSignature;
    const bool meter = (step.changes & meterChanged) != 0 && ! (oldMeter == piece.timeSignature);
    const bool lines = (step.changes & linesChanged) != 0;

    std::map<int, Slice> before; // what each placed section looked like
    std::map<int, std::shared_ptr<const SpaceContent>> updated;
    std::set<int> emptied;
    int first = 0;
    for (std::size_t i = 0; i < project.plan.size(); ++i)
    {
        const int start = first;
        first += project.plan[i].chords;
        if (project.plan[i].kind != Kind::section)
            continue;
        const int id = project.plan[i].section, chords = project.plan[i].chords;
        const auto* section = project.findSection (id);
        const auto old = section->content; // kept alive while the section changes

        if (chords == 0 && ! old->progression.empty() && updated.find (id) == updated.end())
        {
            emptied.insert (project.plan[i].id); // its chords were deleted here: it is no longer placed, the section stays
            continue;
        }

        if (before.find (id) == before.end())
            before.emplace (id, sectionSlice (*old));
        const auto& was = before[id];
        const auto now = sliceOf (piece, start, chords);

        // The first mark renamed on the piece renames the section.
        auto name = section->name;
        if ((step.changes & formChanged) != 0 && (was.form.empty() || was.form.front().first > 0) && ! now.form.empty()
            && now.form.front().first == 0 && now.form.front().label != name
            && ! juce::String::fromUTF8 (now.form.front().label.c_str()).contains (juce::String::fromUTF8 (kFormSeparator)))
        {
            // A mark put there by a new neighbour (chords moved) is not a new name.
            const auto& label = now.form.front().label;
            const auto& oldMarks = step.document.content.sections;
            const bool known = std::any_of (oldMarks.begin(), oldMarks.end(), [&] (const auto& f) { return f.label == label; });
            if (! known)
                name = freeSectionName (label);
        }

        SpaceContent content = *old;
        const bool chordsEdited = now.progression != was.progression;
        content.progression = now.progression;
        const auto writeLine = [&] (GeneratedLineSettings& settings, std::vector<WrittenNote>& written,
                                    const std::vector<WrittenNote>& notes, const std::vector<WrittenNote>& oldNotes)
        {
            const bool byHand = settings.enabled && settings.written;
            const bool edited = notes != oldNotes;
            // A generated line is only fixed when its notes were edited, not when it lost some with their chord.
            if (! edited || (! byHand && (! lines || meter)))
                return false;
            written = notes;
            settings.enabled = settings.written = true;
            return true;
        };
        const bool melodyEdited = writeLine (content.counterLine, content.writtenMelody, now.melody, was.melody);
        const bool bassEdited = writeLine (content.bassLine, content.writtenBass, now.bass, was.bass);

        auto form = formInSection (now.form, section->name);
        if (name != section->name && ! form.empty() && form.front().first == 0)
        {
            form.front().label = name;
            if (form.front() == theory::FormSection { name, 0, 1 })
                form.erase (form.begin());
        }
        const bool formEdited = form != formInSection (formInPiece (was.form, section->name), section->name);
        if (formEdited)
            content.sections = std::move (form);

        const bool meterEdited = meter && old->timeSignature == oldMeter;
        if (meterEdited)
        {
            content.timeSignature = piece.timeSignature;
            content.rhythmSection = withSignature (std::move (content.rhythmSection), content.timeSignature);
        }

        content.writtenMelody = cleanedUp (std::move (content.writtenMelody), content.progression); // a line not shown may have lost its chords
        content.writtenBass = cleanedUp (std::move (content.writtenBass), content.progression);

        if (name != section->name)
            sectionWithId (id)->name = name;
        if (! (chordsEdited || melodyEdited || bassEdited || formEdited || meterEdited))
            continue;
        if (content.selectedIndex >= chords)
            content.selectedIndex = -1;

        const auto done = updated.find (id);
        if (done == updated.end())
        {
            updated.emplace (id, std::make_shared<SpaceContent> (std::move (content)));
            continue;
        }
        const auto& other = *done->second;
        if (other.progression == content.progression && other.writtenMelody == content.writtenMelody
            && other.writtenBass == content.writtenBass && other.sections == content.sections)
            continue;
        // Two placements were given different contents at once: nothing is lost, the second becomes a section of its own.
        ProjectSection variant { project.nextId++, freeSectionName (trf ("{0} (variante)", section->name)),
                                 std::make_shared<SpaceContent> (std::move (content)) };
        project.plan[i].section = variant.id;
        const auto place = std::find_if (project.sections.begin(), project.sections.end(), [id] (const auto& s) { return s.id == id; });
        project.sections.insert (place + 1, std::move (variant));
    }

    for (auto& [id, content] : updated)
        sectionWithId (id)->content = content;
    std::erase_if (project.plan, [&] (const theory::PlanNode& n) { return emptied.count (n.id) > 0; });
    theory::normalisePlan (project.plan);
}

int AppState::syncProject (const UndoStep& step)
{
    if (! isInPiece())
    {
        storeCurrentSpace();
        if (countPlacements (project.currentSpace) == 0)
            return 0;
        project.piece = std::make_shared<SpaceContent> (assemblePiece (passageSlices(), project.plan));
        return projectChanged;
    }

    fitPlanToPiece();
    if (std::none_of (project.plan.begin(), project.plan.end(), [] (const auto& n) { return n.kind == Kind::section; }))
        return 0; // a piece written in one go

    const auto passages = passageSlices();
    const auto oldPlan = project.plan;
    const auto namesBefore = project.sections;
    writeBackToSections (step);
    const auto assembled = assemblePiece (passages, oldPlan);

    int changes = 0;
    if (assembled.progression != progression)
        changes |= progressionChanged | linesChanged | formChanged;
    if (assembled.writtenMelody != writtenMelody || assembled.writtenBass != writtenBass
        || ! (assembled.bassLine == bassLine) || ! (assembled.counterLine == counterLine))
        changes |= linesChanged;
    if (assembled.sections != sections)
        changes |= formChanged;
    if (assembled.selectedIndex != selectedIndex)
        changes |= selectionChanged;
    const bool sectionsChanged = ! std::equal (namesBefore.begin(), namesBefore.end(), project.sections.begin(), project.sections.end(),
                                               [] (const auto& a, const auto& b) { return a.id == b.id && a.name == b.name && a.content == b.content; });
    if (sectionsChanged || project.plan != oldPlan)
        changes |= projectChanged;
    if (changes != 0)
        applyContent (assembled);
    return changes;
}

// ---------------------------------------------------------------------------
// Edits of the project

void AppState::setProjectName (const std::string& name)
{
    const auto cleaned = trimmed (name);
    if (cleaned == project.name)
        return;
    project.name = cleaned;
    notify (projectChanged, tr ("nommer le projet"));
}

std::string AppState::freeSectionName (const std::string& wanted) const
{
    const auto base = trimmed (wanted).empty() ? std::string (tr ("Section")) : trimmed (wanted);
    const auto taken = [this] (const std::string& name)
    {
        return std::any_of (project.sections.begin(), project.sections.end(), [&] (const auto& s) { return s.name == name; });
    };
    auto name = base;
    for (int i = 2; taken (name); ++i)
        name = base + " " + std::to_string (i);
    return name;
}

int AppState::addSection (const std::string& name)
{
    SpaceContent content;
    content.key = key;
    content.timeSignature = timeSignature;
    content.accompaniment = accompaniment;
    content.rhythmSection = withSignature (std::move (content.rhythmSection), timeSignature);
    return addSection (name, std::move (content));
}

int AppState::addSection (const std::string& name, SpaceContent content)
{
    closeUndoStep();
    const int id = project.nextId++;
    project.sections.push_back ({ id, freeSectionName (name), std::make_shared<SpaceContent> (std::move (content)) });
    notify (projectChanged, tr ("créer une section"));
    closeUndoStep();
    return id;
}

int AppState::duplicateSection (int section)
{
    closeUndoStep();
    const auto place = std::find_if (project.sections.begin(), project.sections.end(), [section] (const auto& s) { return s.id == section; });
    if (place == project.sections.end())
        return 0;
    ProjectSection copy { project.nextId++, freeSectionName (place->name), getSpaceContent (section) };
    const int id = copy.id;
    project.sections.insert (place + 1, std::move (copy));
    notify (projectChanged, tr ("dupliquer une section"));
    closeUndoStep();
    return id;
}

int AppState::countPlacements (int section) const
{
    return static_cast<int> (std::count_if (project.plan.begin(), project.plan.end(), [section] (const auto& n)
    {
        return n.kind == Kind::section && n.section == section;
    }));
}

void AppState::editPlan (const char* what, const std::function<void (std::map<int, Slice>&)>& edit)
{
    closeUndoStep();
    auto passages = passageSlices();
    const auto oldPlan = project.plan;
    edit (passages);
    theory::normalisePlan (project.plan);
    const auto piece = assemblePiece (passages, oldPlan);
    int changes = projectChanged;
    if (isInPiece())
    {
        applyContent (piece);
        changes = spaceChanged;
    }
    else
    {
        changes |= formChanged;
        project.piece = std::make_shared<SpaceContent> (piece);
    }
    notify (changes, what);
    closeUndoStep();
}

void AppState::renameSection (int section, const std::string& name)
{
    const auto cleaned = trimmed (name);
    const auto* s = project.findSection (section);
    if (s == nullptr || cleaned.empty() || cleaned == s->name)
        return;
    editPlan (tr ("renommer une section"), [&] (auto&)
    {
        const auto old = sectionWithId (section)->name;
        const auto chosen = freeSectionName (cleaned);
        const auto renameMarks = [&] (std::vector<theory::FormSection>& form) // a repeat of the whole section carries its name
        {
            for (auto& f : form)
                if (f.label == old)
                    f.label = chosen;
        };
        auto content = *project.findSection (section)->content;
        renameMarks (content.sections);
        sectionWithId (section)->content = std::make_shared<SpaceContent> (std::move (content));
        if (project.currentSpace == section)
            renameMarks (sections);
        sectionWithId (section)->name = chosen;
    });
}

void AppState::removeSection (int section)
{
    if (project.findSection (section) == nullptr)
        return;
    if (project.currentSpace == section)
        openSpace (Project::kPiece);
    editPlan (tr ("supprimer une section"), [&] (auto&)
    {
        std::erase_if (project.plan, [section] (const auto& n) { return n.kind == Kind::section && n.section == section; });
        std::erase_if (project.sections, [section] (const auto& s) { return s.id == section; });
    });
}

int AppState::placeSection (int section, int beforeIndex, int depth)
{
    if (project.findSection (section) == nullptr)
        return 0;
    const int id = project.nextId++;
    editPlan (tr ("placer une section"), [&] (auto&)
    {
        // The piece starts in the key and the time signature of its first section.
        if (const auto old = getSpaceContent (Project::kPiece); old->progression.empty() && countPlacements (section) == 0
            && std::none_of (project.plan.begin(), project.plan.end(), [] (const auto& n) { return n.kind == Kind::section; }))
        {
            const auto from = getSpaceContent (section);
            auto piece = *old;
            piece.key = from->key;
            piece.timeSignature = from->timeSignature;
            piece.accompaniment = from->accompaniment;
            piece.rhythmSection = from->rhythmSection;
            if (isInPiece())
                applyContent (piece);
            else
                project.piece = std::make_shared<SpaceContent> (std::move (piece));
        }
        theory::insertPlanNodes (project.plan, beforeIndex < 0 ? static_cast<int> (project.plan.size()) : beforeIndex, depth,
                                 { { id, Kind::section, 0, {}, section, 0 } });
    });
    return id;
}

int AppState::addPlanGroup (const std::string& name, int beforeIndex, int depth)
{
    const int id = project.nextId++;
    editPlan (tr ("créer un groupe"), [&] (auto&)
    {
        theory::insertPlanNodes (project.plan, beforeIndex < 0 ? static_cast<int> (project.plan.size()) : beforeIndex, depth,
                                 { { id, Kind::group, 0, trimmed (name).empty() ? std::string (tr ("Groupe")) : trimmed (name), 0, 0 } });
    });
    return id;
}

int AppState::addPlanPassage (const std::string& name, int beforeIndex, int depth)
{
    const int id = project.nextId++;
    editPlan (tr ("ajouter un passage libre"), [&] (auto&)
    {
        theory::insertPlanNodes (project.plan, beforeIndex < 0 ? static_cast<int> (project.plan.size()) : beforeIndex, depth,
                                 { { id, Kind::passage, 0, trimmed (name).empty() ? kPassageName : trimmed (name), 0, 0 } });
    });
    return id;
}

void AppState::renamePlanNode (int node, const std::string& name)
{
    const int i = theory::findPlanNode (project.plan, node);
    const auto cleaned = trimmed (name);
    if (i < 0 || cleaned.empty())
        return;
    const auto& n = project.plan[static_cast<std::size_t> (i)];
    if (n.kind == Kind::section)
        return renameSection (n.section, cleaned);
    if (n.name != cleaned)
        editPlan (n.isGroup() ? tr ("renommer un groupe") : tr ("renommer un passage"), [&] (auto&)
        {
            project.plan[static_cast<std::size_t> (i)].name = cleaned;
        });
}

void AppState::movePlanNode (int node, int beforeIndex, int depth)
{
    auto moved = project.plan;
    if (! theory::movePlanNode (moved, theory::findPlanNode (moved, node), beforeIndex, depth) || moved == project.plan)
        return;
    editPlan (tr ("déplacer dans le plan"), [&] (auto&)
    {
        theory::movePlanNode (project.plan, theory::findPlanNode (project.plan, node), beforeIndex, depth);
    });
}

void AppState::duplicatePlanNode (int node)
{
    if (theory::findPlanNode (project.plan, node) < 0)
        return;
    editPlan (tr ("dupliquer dans le plan"), [&] (auto& passages)
    {
        const int index = theory::findPlanNode (project.plan, node), end = theory::planSubtreeEnd (project.plan, index);
        std::vector<theory::PlanNode> copy (project.plan.begin() + index, project.plan.begin() + end);
        for (auto& n : copy)
        {
            const int id = project.nextId++;
            if (const auto it = passages.find (n.id); it != passages.end())
                passages[id] = Slice (it->second);
            n.id = id;
        }
        // Same depths, straight after: always a valid place.
        project.plan.insert (project.plan.begin() + end, copy.begin(), copy.end());
    });
}

void AppState::removePlanNode (int node)
{
    if (theory::findPlanNode (project.plan, node) < 0)
        return;
    editPlan (tr ("retirer du morceau"), [&] (auto&)
    {
        const int index = theory::findPlanNode (project.plan, node);
        project.plan.erase (project.plan.begin() + index, project.plan.begin() + theory::planSubtreeEnd (project.plan, index));
    });
}

void AppState::ungroupPlanNode (int node)
{
    if (const int i = theory::findPlanNode (project.plan, node); i < 0 || ! project.plan[static_cast<std::size_t> (i)].isGroup())
        return;
    editPlan (tr ("dégrouper"), [&] (auto&)
    {
        const int index = theory::findPlanNode (project.plan, node), end = theory::planSubtreeEnd (project.plan, index);
        for (int i = index + 1; i < end; ++i)
            --project.plan[static_cast<std::size_t> (i)].depth;
        project.plan.erase (project.plan.begin() + index);
    });
}

void AppState::unlinkPlanNode (int node)
{
    const int i = theory::findPlanNode (project.plan, node);
    if (i < 0 || project.plan[static_cast<std::size_t> (i)].kind != Kind::section)
        return;
    editPlan (tr ("rendre une section indépendante"), [&] (auto&)
    {
        auto& n = project.plan[static_cast<std::size_t> (theory::findPlanNode (project.plan, node))];
        const int source = n.section;
        const auto place = std::find_if (project.sections.begin(), project.sections.end(), [source] (const auto& s) { return s.id == source; });
        ProjectSection copy { project.nextId++, freeSectionName (trf ("{0} (variante)", place->name)), getSpaceContent (source) };
        n.section = copy.id;
        project.sections.insert (place + 1, std::move (copy));
    });
}

void AppState::passageToSections (int node)
{
    closeUndoStep();
    const int i = theory::findPlanNode (project.plan, node);
    if (i < 0 || project.plan[static_cast<std::size_t> (i)].kind != Kind::passage || project.plan[static_cast<std::size_t> (i)].chords == 0)
        return;
    editPlan (tr ("découper en sections"), [&] (auto& passages)
    {
        const int index = theory::findPlanNode (project.plan, node);
        const auto passage = project.plan[static_cast<std::size_t> (index)];
        const auto slice = passages[passage.id];
        const auto pieceContent = getSpaceContent (Project::kPiece);

        // Each part of its form, with what comes before the first one.
        auto parts = slice.form;
        if (parts.empty() || parts.front().first > 0)
        {
            const std::string label = passage.name != kPassageName ? passage.name : (parts.empty() ? std::string (tr ("Section")) : std::string ("Intro"));
            parts.insert (parts.begin(), theory::FormSection { label, 0, 1 });
        }

        struct Made { std::string label; int id; SpaceContent content; };
        std::vector<Made> made;
        std::vector<theory::PlanNode> nodes;
        SpaceContent whole = *pieceContent;
        whole.progression = slice.progression;
        whole.writtenMelody = slice.melody;
        whole.writtenBass = slice.bass;
        for (std::size_t p = 0; p < parts.size(); ++p)
        {
            const int first = parts[p].first;
            const int last = p + 1 < parts.size() ? parts[p + 1].first : static_cast<int> (slice.progression.size());
            auto part = sliceOf (whole, first, last - first);
            SpaceContent content = *pieceContent; // key, time signature, sound, generated lines
            content.progression = std::move (part.progression);
            content.writtenMelody = std::move (part.melody);
            content.writtenBass = std::move (part.bass);
            content.sections.clear();
            content.melody.clear();
            content.tensionCurve = {};
            content.selectedIndex = -1;

            const auto same = std::find_if (made.begin(), made.end(), [&] (const Made& m)
            {
                return m.label == parts[p].label && m.content.progression == content.progression
                    && m.content.writtenMelody == content.writtenMelody && m.content.writtenBass == content.writtenBass;
            });
            int id = same != made.end() ? same->id : 0;
            if (id == 0)
            {
                id = project.nextId++;
                project.sections.push_back ({ id, freeSectionName (parts[p].label), std::make_shared<SpaceContent> (content) });
                made.push_back ({ parts[p].label, id, std::move (content) });
            }
            for (int repeat = 0; repeat < parts[p].repeats; ++repeat)
                nodes.push_back ({ project.nextId++, Kind::section, passage.depth, {}, id, 0 });
        }
        project.plan.erase (project.plan.begin() + index);
        project.plan.insert (project.plan.begin() + index, nodes.begin(), nodes.end());
    });
}

// ---------------------------------------------------------------------------
// Persistence

juce::ValueTree AppState::projectToTree() const
{
    juce::ValueTree t (ids::project);
    t.setProperty (ids::name, juce::String::fromUTF8 (project.name.c_str()), nullptr);
    t.setProperty (ids::current, project.currentSpace, nullptr);
    t.setProperty (ids::nextId, project.nextId, nullptr);
    t.setProperty (ids::tempo, project.tempo, nullptr);
    for (const auto& s : project.sections)
    {
        juce::ValueTree st (ids::section);
        st.setProperty (ids::id, s.id, nullptr);
        st.setProperty (ids::name, juce::String::fromUTF8 (s.name.c_str()), nullptr);
        AppState scratch;
        scratch.tuning = tuning;
        scratch.applyContent (*getSpaceContent (s.id));
        st.appendChild (scratch.contentToTree (ids::content), nullptr);
        t.appendChild (st, nullptr);
    }
    juce::ValueTree plan (ids::plan);
    for (const auto& n : project.plan)
    {
        juce::ValueTree nt (ids::node);
        nt.setProperty (ids::id, n.id, nullptr);
        nt.setProperty (ids::kind, n.kind == Kind::group ? "group" : (n.kind == Kind::section ? "section" : "passage"), nullptr);
        nt.setProperty (ids::depth, n.depth, nullptr);
        if (n.kind == Kind::section)
            nt.setProperty (ids::sectionId, n.section, nullptr);
        else
            nt.setProperty (ids::name, juce::String::fromUTF8 (n.name.c_str()), nullptr);
        if (! n.isGroup())
            nt.setProperty (ids::chords, n.chords, nullptr);
        plan.appendChild (nt, nullptr);
    }
    t.appendChild (plan, nullptr);
    return t;
}

void AppState::projectFromTree (const juce::ValueTree& t)
{
    // The piece was just read (contentFromTree); a project saved before the sections is that piece alone.
    project = {};
    // Before the tempo was saved, the tempo box showed 90 beats of the time signature.
    project.tempo = t.hasProperty (ids::tempo)
                      ? juce::jlimit (kMinTempo, kMaxTempo, static_cast<double> (t.getProperty (ids::tempo)))
                      : Project::kDefaultTempo * timeSignature.beatTicks() / theory::kTicksPerQuarter;
    if (t.isValid())
    {
        project.name = t.getProperty (ids::name).toString().toStdString();
        int highestId = 0;
        std::set<int> used;
        for (const auto& st : t)
        {
            const int id = st.getProperty (ids::id, 0);
            if (! st.hasType (ids::section) || id <= 0 || ! used.insert (id).second)
                continue;
            AppState scratch;
            scratch.tuning = tuning;
            scratch.contentFromTree (st.getChildWithName (ids::content));
            project.sections.push_back ({ id, st.getProperty (ids::name).toString().toStdString(),
                                          std::make_shared<SpaceContent> (scratch.captureContent()) });
            highestId = juce::jmax (highestId, id);
        }
        for (const auto& nt : t.getChildWithName (ids::plan))
        {
            const auto kind = nt.getProperty (ids::kind).toString();
            theory::PlanNode n { nt.getProperty (ids::id, 0), kind == "group" ? Kind::group : (kind == "section" ? Kind::section : Kind::passage),
                                 nt.getProperty (ids::depth, 0), nt.getProperty (ids::name).toString().toStdString(),
                                 nt.getProperty (ids::sectionId, 0), juce::jmax (0, static_cast<int> (nt.getProperty (ids::chords, 0))) };
            if (n.id <= 0 || ! used.insert (n.id).second)
                continue;
            if (n.isGroup())
                n.chords = 0;
            if (n.kind == Kind::section && project.findSection (n.section) == nullptr)
            {
                n.kind = Kind::passage; // its chords are in the piece
                n.section = 0;
            }
            if (n.kind == Kind::passage && n.name.empty())
                n.name = kPassageName;
            highestId = juce::jmax (highestId, n.id);
            project.plan.push_back (std::move (n));
        }
        theory::normalisePlan (project.plan);
        project.nextId = juce::jmax (highestId + 1, static_cast<int> (t.getProperty (ids::nextId, 1)));
    }
    fitPlanToPiece();

    if (const int current = t.isValid() ? static_cast<int> (t.getProperty (ids::current, 0)) : 0; project.findSection (current) != nullptr)
    {
        storeCurrentSpace(); // the piece
        project.piece = std::make_shared<SpaceContent> (assemblePiece (passageSlices(), project.plan));
        project.currentSpace = current;
        applyContent (*project.findSection (current)->content);
    }
}

} // namespace mbox
