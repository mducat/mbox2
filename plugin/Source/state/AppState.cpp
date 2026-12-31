#include "AppState.h"

#include "RhythmSerialization.h"

#include <mbox/theory/RetuneSpelling.h>

#include <algorithm>

namespace mbox
{

namespace
{
    namespace ids
    {
        const juce::Identifier state { "AppState" };
        const juce::Identifier tuning { "Tuning" };
        const juce::Identifier name { "name" };
        const juce::Identifier equal { "equal" };
        const juce::Identifier divisions { "divisions" };
        const juce::Identifier period { "period" };
        const juce::Identifier cents { "cents" };
        const juce::Identifier concertA { "concertA" };
        const juce::Identifier key { "Key" };
        const juce::Identifier tonic { "tonic" };
        const juce::Identifier scale { "scale" };
        const juce::Identifier progression { "Progression" };
        const juce::Identifier selected { "selected" };
        const juce::Identifier chord { "Chord" };
        const juce::Identifier root { "root" };
        const juce::Identifier quality { "quality" };
        const juce::Identifier notes { "notes" };
        const juce::Identifier degree { "degree" };
        const juce::Identifier symbol { "symbol" };
        const juce::Identifier ticks { "ticks" };
        const juce::Identifier frets { "frets" }; // shape picked for the tablature
        const juce::Identifier strokes { "strokes" }; // when the notes of a chord are played: "start:length:notes", then ":gesture" if any
        const juce::Identifier gesture { "gesture" }; // of a chord: "rolled", "tremolo"; absent: struck together
        const juce::Identifier shapesFollowNotes { "shapesFollowNotes" };
        const juce::Identifier omitted { "omitted" }; // chord tones left out, steps above the root
        const juce::Identifier meter { "meter" };
        const juce::Identifier tempo { "tempo" }; // of a section, in quarter notes per minute (absent: the project's)
        const juce::Identifier tickUnit { "ticksPerQuarter" }; // of the written notes (absent: 2, eighth notes)
        const juce::Identifier manualNotes { "manualNotes" };
        const juce::Identifier noteNaming { "noteNaming" };
        const juce::Identifier melody { "Melody" };
        const juce::Identifier lines { "Lines" };
        const juce::Identifier bassLine { "BassLine" };
        const juce::Identifier counterLine { "CounterLine" };
        const juce::Identifier enabled { "enabled" };
        const juce::Identifier rhythm { "rhythm" };
        const juce::Identifier variant { "variant" };
        const juce::Identifier written { "written" };
        const juce::Identifier tension { "Tension" };
        const juce::Identifier curve { "curve" };
        const juce::Identifier sensoryWeight { "sensoryWeight" };
        const juce::Identifier accompaniment { "accompaniment" };
        const juce::Identifier form { "Form" };
        const juce::Identifier section { "Section" };
        const juce::Identifier label { "label" };
        const juce::Identifier first { "first" };
        const juce::Identifier repeats { "repeats" };
        const juce::Identifier phraseBars { "phraseBars" };
        const juce::Identifier hostSync { "HostSync" };
        const juce::Identifier intonation { "Intonation" };
        const juce::Identifier intonationEnabled { "enabled" };
        const juce::Identifier intonationAmount { "amount" };
        const juce::Identifier primeLimit { "primeLimit" };
        const juce::Identifier holdsNotes { "holdsNotes" };
        const juce::Identifier source { "source" };
        const juce::Identifier origin { "origin" };
        const juce::Identifier loop { "loop" };
        const juce::Identifier followsChords { "rhythmFollowsChords" };
        const juce::Identifier patterns { "Patterns" };
        const juce::Identifier pattern { "Pattern" };
        const juce::Identifier length { "length" };
        const juce::Identifier chordRoot { "chordRoot" };
        const juce::Identifier bass { "bass" };
    } // namespace ids

    juce::ValueTree lineToTree (const juce::Identifier& type, const GeneratedLineSettings& l, const std::vector<WrittenNote>& notes)
    {
        juce::ValueTree t (type);
        t.setProperty (ids::enabled, l.enabled, nullptr);
        t.setProperty (ids::written, l.written, nullptr);
        juce::StringArray tokens; // note:chord:start:length, ":t" when tied to the next note
        for (const auto& n : notes)
            tokens.add (juce::String (n.note) + ":" + juce::String (n.chordIndex) + ":" + juce::String (n.start) + ":" + juce::String (n.length)
                        + (n.tie ? ":t" : ""));
        t.setProperty (ids::notes, tokens.joinIntoString (" "), nullptr);
        t.setProperty (ids::tickUnit, WrittenNote::kTicksPerBeat, nullptr);
        t.setProperty (ids::rhythm, static_cast<int> (l.rhythm), nullptr);
        t.setProperty (ids::variant, l.variant, nullptr);
        return t;
    }

    GeneratedLineSettings lineFromTree (const juce::ValueTree& t)
    {
        GeneratedLineSettings l;
        if (! t.isValid())
            return l;
        l.enabled = t.getProperty (ids::enabled, false);
        l.written = t.getProperty (ids::written, false);
        l.rhythm = static_cast<theory::LineRhythm> (juce::jlimit (0, 2, static_cast<int> (t.getProperty (ids::rhythm, 0))));
        l.variant = juce::jmax (0, static_cast<int> (t.getProperty (ids::variant, 0)));
        return l;
    }

    std::vector<WrittenNote> writtenNotesFromTree (const juce::ValueTree& t)
    {
        std::vector<WrittenNote> notes;
        if (! t.isValid())
            return notes;
        // Saved before triplets, times were in eighth notes.
        const int unit = juce::jmax (1, static_cast<int> (t.getProperty (ids::tickUnit, 2)));
        const auto convert = [unit] (int ticks) { return ticks * WrittenNote::kTicksPerBeat / unit; };
        for (const auto& token : juce::StringArray::fromTokens (t.getProperty (ids::notes).toString(), " ", ""))
        {
            const auto parts = juce::StringArray::fromTokens (token, ":", "");
            if (parts.size() == 4 || parts.size() == 5)
                notes.push_back ({ parts[0].getIntValue(), parts[1].getIntValue(), convert (parts[2].getIntValue()),
                                   convert (parts[3].getIntValue()), parts.size() == 5 && parts[4] == "t" });
        }
        return notes;
    }

    void sortUnique (std::vector<int>& v)
    {
        std::sort (v.begin(), v.end());
        v.erase (std::unique (v.begin(), v.end()), v.end());
    }

    juce::String gestureId (theory::ChordGesture gesture)
    {
        switch (gesture)
        {
            case theory::ChordGesture::rolled:   return "rolled";
            case theory::ChordGesture::tremolo:  return "tremolo";
            case theory::ChordGesture::together: break;
        }
        return {};
    }

    theory::ChordGesture gestureFromId (const juce::String& id)
    {
        return id == "rolled" ? theory::ChordGesture::rolled : id == "tremolo" ? theory::ChordGesture::tremolo : theory::ChordGesture::together;
    }

    juce::String intsToString (const std::vector<int>& v)
    {
        juce::StringArray s;
        for (const int i : v)
            s.add (juce::String (i));
        return s.joinIntoString (" ");
    }

    std::vector<int> intsFromString (const juce::String& text)
    {
        std::vector<int> v;
        for (const auto& t : juce::StringArray::fromTokens (text, " ", ""))
            if (t.isNotEmpty())
                v.push_back (t.getIntValue());
        return v;
    }

    const theory::ScaleType* findScale (const juce::String& name)
    {
        // Built-in scales and the modes generated by the scale explorer.
        return theory::scales::findByName (name.toStdString());
    }

    const theory::ChordQuality* findQuality (const juce::String& name)
    {
        for (const auto* q : theory::chords::all())
            if (name == juce::String (std::string (q->name)))
                return q;
        return nullptr;
    }

    /** Rewrites the chord symbols in another naming. */
    void renameNotes (SpaceContent& c, theory::NoteNaming naming)
    {
        if (naming == c.naming)
            return;
        for (auto& chord : c.progression)
            chord.symbol = theory::convertNoteNames (chord.symbol, c.naming, naming);
        c.naming = naming;
    }

    /** Moves everything a space holds to the closest pitches of another tuning. */
    void retune (SpaceContent& c, const theory::Tuning& from, const theory::Tuning& to)
    {
        const int n = to.divisions();

        // A scale native to another tuning (19-TET, 31-TET, quarter tones...) falls back to major where it does not fit.
        const auto& keyType = theory::scales::usableIn (c.key.type(), n) ? c.key.type() : theory::scales::major;

        // From 12-TET, the notes go where their names are: D#, the third of B, is not Eb in 31-TET.
        const bool named = from.divisions() == theory::kDefaultDivisions && from.isEqual() && to.isEqual()
                           && juce::approximatelyEqual (to.periodCents(), 1200.0);
        theory::RetuneSpelling names (theory::SpelledKey::fromScale (c.key));
        const auto moved = [&] (int note, theory::SpelledPitchClass name)
        {
            return to.convertNote (note, from) + (named ? theory::RetuneSpelling::shiftIn (note, name, n) : 0);
        };

        for (auto* line : { &c.writtenMelody, &c.writtenBass })
        {
            std::optional<theory::SpelledPitchClass> tied;
            for (std::size_t i = 0; i < line->size(); ++i)
            {
                auto& w = (*line)[i];
                names.clearChord();
                if (juce::isPositiveAndBelow (w.chordIndex, static_cast<int> (c.progression.size())))
                    names.setChord (c.progression[static_cast<std::size_t> (w.chordIndex)].chord, c.progression[static_cast<std::size_t> (w.chordIndex)].symbol, c.naming);
                const auto name = tied ? *tied : names.spell (w.note, i + 1 < line->size() ? std::optional ((*line)[i + 1].note) : std::nullopt);
                tied = w.tie ? std::optional (name) : std::nullopt;
                w.note = moved (w.note, name);
            }
        }
        names.clearChord();
        for (std::size_t i = 0; i < c.melody.size(); ++i)
            c.melody[i].note = moved (c.melody[i].note, names.spell (c.melody[i].note, i + 1 < c.melody.size() ? std::optional (c.melody[i + 1].note) : std::nullopt));

        c.key = theory::Scale (named ? theory::spelledPitchIn (theory::SpelledKey::fromScale (c.key).tonic, n) : c.key.tonic().convertedTo (n), keyType);

        for (auto& p : c.progression)
        {
            names.setChord (p.chord, p.symbol, c.naming);
            p.chord = theory::Chord (named ? theory::spelledPitchIn (names.root(), n) : p.chord.root().convertedTo (n), p.chord.quality());
            for (auto& note : p.notes)
                note = moved (note, names.spell (note));
            sortUnique (p.notes);
            for (auto& step : p.omitted)
                step = theory::edo::convert (step, from.divisions(), n);
        }

        for (auto& v : c.rhythmSection.voices)
            v.sound.note = to.convertNote (v.sound.note, from);
    }
} // namespace

AppState::AppState()
    : key (theory::PitchClass (0), theory::scales::major)
{
    committed = capture();
}

void AppState::notify (int changes, const char* what)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (! restoring)
    {
        if ((changes & undoableChanges) != 0)
        {
            if (! stepOpen)
            {
                // The piece as it was before this change is what undo brings back.
                jassert (committed.has_value());
                undoSteps.push_back ({ committed ? std::move (*committed) : capture(), 0, {} });
                committed.reset();
                if (undoSteps.size() > maxUndoSteps)
                    undoSteps.erase (undoSteps.begin());
                redoSteps.clear();
                stepOpen = true;
                changes |= historyChanged;
            }
            auto& step = undoSteps.back();
            step.changes |= changes & ~historyChanged;
            if (step.what.empty() && ! namedStep.empty())
                step.what = namedStep;
            else if (step.what.empty() && what != nullptr)
                step.what = what;
            stepTimer.startTimer (250); // restarted by each change of a burst
        }
        else if (! stepOpen && (changes & selectionChanged) != 0 && committed)
        {
            committed->content.selectedIndex = selectedIndex; // undo keeps the chord selected now
        }
    }

    listeners.call ([this, changes] (Listener& l) { l.appStateChanged (*this, changes); });
}

// ---------------------------------------------------------------------------
// Undo / redo

AppState::Document AppState::capture() const
{
    return { tuning, captureContent(), patterns, project };
}

SpaceContent AppState::captureContent() const
{
    return { key, timeSignature, progression, selectedIndex, bassLine, counterLine, writtenMelody, writtenBass,
             melody, tensionCurve, tensionSensoryWeight, accompaniment, sections, phraseBars, rhythmSection,
             theory::noteNaming(), ownTempo };
}

void AppState::applyContent (const SpaceContent& c)
{
    key = c.key;
    timeSignature = c.timeSignature;
    progression = c.progression;
    selectedIndex = juce::isPositiveAndBelow (c.selectedIndex, static_cast<int> (progression.size())) ? c.selectedIndex : -1;
    bassLine = c.bassLine;
    counterLine = c.counterLine;
    writtenMelody = c.writtenMelody;
    writtenBass = c.writtenBass;
    melody = c.melody;
    tensionCurve = c.tensionCurve;
    tensionSensoryWeight = c.tensionSensoryWeight;
    accompaniment = c.accompaniment;
    sections = c.sections;
    phraseBars = c.phraseBars;
    rhythmSection = c.rhythmSection;
    ownTempo = c.tempo;

    // The note naming is not undone: the symbols follow the current one.
    if (const auto naming = theory::noteNaming(); naming != c.naming)
        for (auto& chord : progression)
            chord.symbol = theory::convertNoteNames (chord.symbol, c.naming, naming);
}

void AppState::apply (const Document& d)
{
    const auto old = tuning;
    tuning = d.tuning;
    applyContent (d.content);
    patterns = d.patterns;
    project = d.project;
    convertStoredSpaces ([] (SpaceContent& c) { renameNotes (c, theory::noteNaming()); });

    // The notes being played stay, in the restored tuning.
    if (! (old == tuning))
    {
        for (auto* notes : { &manualNotes, &heldNotes })
        {
            for (auto& note : *notes)
                note = tuning.convertNote (note, old);
            sortUnique (*notes);
        }
        exploredScale.reset();
        exploredCaption.clear();
    }
}

void AppState::closeUndoStep()
{
    stepTimer.stopTimer();
    if (! stepOpen)
        return;
    stepOpen = false;
    // The step is over: the sections and the piece catch up with each other, as part of it.
    const int synced = syncProject (undoSteps.back());
    committed = capture();
    if (synced != 0)
    {
        undoSteps.back().changes |= synced & undoableChanges;
        const juce::ScopedValueSetter<bool> guard (restoring, true);
        notify (synced);
        committed = capture(); // listeners may have adjusted something
    }
}

AppState::NamedUndoStep::NamedUndoStep (AppState& s, std::string what) : state (s)
{
    if (state.namedStepDepth++ == 0)
    {
        state.closeUndoStep();
        state.namedStep = std::move (what);
    }
}

AppState::NamedUndoStep::~NamedUndoStep()
{
    if (--state.namedStepDepth == 0)
    {
        state.closeUndoStep();
        state.namedStep.clear();
    }
}

void AppState::stepTimerTick()
{
    if (namedStepDepth > 0 || (isGestureInProgress && isGestureInProgress()))
        return; // still in the action or dragging: wait for its end
    closeUndoStep();
}

void AppState::restoreStep (std::vector<UndoStep>& from, std::vector<UndoStep>& to)
{
    auto step = std::move (from.back());
    from.pop_back();

    // The other stack gets the piece as it is now, to come back to it.
    to.push_back ({ std::move (*committed), step.changes, step.what });

    int changes = step.changes | selectionChanged | historyChanged | projectChanged;
    if ((step.changes & projectChanged) != 0 || step.document.project.currentSpace != project.currentSpace)
        changes |= spaceChanged; // a step made in another space goes back there
    if ((changes & tuningChanged) != 0)
        changes = allChanged;

    {
        const juce::ScopedValueSetter<bool> guard (restoring, true);
        apply (step.document);
        notify (changes);
    }
    // Listeners may have adjusted something while catching up: start from what is there.
    committed = capture();
}

bool AppState::undo (int steps)
{
    closeUndoStep();
    if (undoSteps.empty())
        return false;
    for (; steps > 0 && ! undoSteps.empty(); --steps)
        restoreStep (undoSteps, redoSteps);
    return true;
}

bool AppState::redo (int steps)
{
    closeUndoStep();
    if (redoSteps.empty())
        return false;
    for (; steps > 0 && ! redoSteps.empty(); --steps)
        restoreStep (redoSteps, undoSteps);
    return true;
}

void AppState::clearUndoHistory()
{
    stepTimer.stopTimer();
    stepOpen = false;
    const bool had = ! undoSteps.empty() || ! redoSteps.empty();
    undoSteps.clear();
    redoSteps.clear();
    committed = capture();
    if (had)
    {
        const juce::ScopedValueSetter<bool> guard (restoring, true);
        notify (historyChanged);
    }
}

std::string AppState::describe (const UndoStep& step)
{
    if (! step.what.empty())
        return step.what;
    struct Name { int change; const char* text; };
    static constexpr Name names[] = {
        { projectChanged, "modifier le projet" },
        { tuningChanged, "changer de temp\xc3\xa9rament" }, { meterChanged, "changer de mesure" },
        { tempoChanged, "changer de tempo" },
        { keyChanged, "changer de tonalit\xc3\xa9" }, { progressionChanged, "modifier les accords" },
        { formChanged, "modifier la forme" }, { linesChanged, "modifier la basse ou la m\xc3\xa9lodie" },
        { melodyChanged, "modifier la m\xc3\xa9lodie \xc3\xa0 harmoniser" }, { tensionChanged, "modifier la courbe de tension" },
        { accompanimentChanged, "changer d'accompagnement" }, { rhythmChanged, "modifier les rythmes" },
        { patternsChanged, "modifier les blocs" } };
    for (const auto& n : names)
        if ((step.changes & n.change) != 0)
            return tr (n.text);
    return tr ("modification");
}

std::string AppState::getUndoDescription() const { return undoSteps.empty() ? std::string() : describe (undoSteps.back()); }
std::string AppState::getRedoDescription() const { return redoSteps.empty() ? std::string() : describe (redoSteps.back()); }

std::vector<std::string> AppState::getUndoDescriptions() const
{
    std::vector<std::string> result;
    for (auto it = undoSteps.rbegin(); it != undoSteps.rend(); ++it)
        result.push_back (describe (*it));
    return result;
}

std::vector<std::string> AppState::getRedoDescriptions() const
{
    std::vector<std::string> result;
    for (auto it = redoSteps.rbegin(); it != redoSteps.rend(); ++it)
        result.push_back (describe (*it));
    return result;
}

// ---------------------------------------------------------------------------
void AppState::setTuning (theory::Tuning newTuning)
{
    if (newTuning == tuning)
        return;

    const auto old = tuning;
    tuning = std::move (newTuning);
    const int n = tuning.divisions();

    auto content = captureContent();
    retune (content, old, tuning);
    applyContent (content);
    convertStoredSpaces ([&] (SpaceContent& c) { retune (c, old, tuning); });

    for (auto& note : manualNotes)
        note = tuning.convertNote (note, old);
    sortUnique (manualNotes);

    for (auto& p : patterns)
    {
        for (auto& note : p.notes)
            note.note = tuning.convertNote (note.note, old);
        if (p.chordRoot)
            p.chordRoot = p.chordRoot->convertedTo (n);
    }

    for (auto& note : heldNotes)
        note = tuning.convertNote (note, old);
    sortUnique (heldNotes);

    exploredScale.reset();
    exploredCaption.clear();

    notify (allChanged, tr ("changer de tempérament"));
}

// ---------------------------------------------------------------------------
rhythm::Section AppState::withSignature (rhythm::Section section, const theory::TimeSignature& timeSignature)
{
    // The rhythm tab follows the composition's time signature; it only adds the grouping of odd meters (7/8 = 2+2+3).
    if (section.meter.numerator == timeSignature.numerator && section.meter.denominator == timeSignature.denominator)
        return section;
    return rhythm::withMeter (std::move (section), { timeSignature.numerator, timeSignature.denominator, {} });
}

void AppState::setRhythm (rhythm::Section section)
{
    section = withSignature (std::move (section), timeSignature);
    if (section == rhythmSection)
        return;
    rhythmSection = std::move (section);
    notify (rhythmChanged, tr ("modifier les rythmes"));
}

// ---------------------------------------------------------------------------
void AppState::setPatterns (std::vector<theory::MelodyPattern> newPatterns, const char* what)
{
    for (auto& p : newPatterns)
    {
        std::erase_if (p.notes, [] (const theory::MotifNote& m) { return m.length <= 0 || m.start < 0; });
        std::stable_sort (p.notes.begin(), p.notes.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
        p.length = juce::jmax (1, p.length, p.span());
    }
    if (newPatterns == patterns)
        return;
    patterns = std::move (newPatterns);
    notify (patternsChanged, what != nullptr ? what : tr ("modifier les blocs"));
}

// ---------------------------------------------------------------------------
void AppState::setKey (theory::PitchClass tonic, const theory::ScaleType& type)
{
    const theory::Scale newKey (tonic.convertedTo (tuning.divisions()), type);
    if (newKey.tonic() == key.tonic() && &newKey.type() == &key.type())
        return;

    key = newKey;
    notify (keyChanged, tr ("changer de tonalité"));
}

// ---------------------------------------------------------------------------
void AppState::setExploredScale (std::optional<theory::Scale> scale, std::string caption)
{
    if (scale)
        scale = theory::Scale (scale->tonic().convertedTo (tuning.divisions()), scale->type());
    else
        caption.clear();
    const bool same = scale.has_value() == exploredScale.has_value()
                   && (! scale || (scale->tonic() == exploredScale->tonic() && &scale->type() == &exploredScale->type()));
    if (same && caption == exploredCaption)
        return;
    exploredScale = std::move (scale);
    exploredCaption = std::move (caption);
    notify (exploredChanged);
}

// ---------------------------------------------------------------------------
void AppState::setMelody (std::vector<theory::MelodyNote> notes)
{
    std::erase_if (notes, [] (const theory::MelodyNote& m) { return m.beats <= 0.0 || m.start < 0.0; });
    std::stable_sort (notes.begin(), notes.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    if (notes == melody)
        return;
    melody = std::move (notes);
    notify (melodyChanged, tr ("modifier la mélodie à harmoniser"));
}

// ---------------------------------------------------------------------------
void AppState::setNoteNaming (theory::NoteNaming naming)
{
    const auto previous = theory::noteNaming();
    if (naming == previous)
        return;

    theory::setNoteNaming (naming);
    for (auto& c : progression)
        c.symbol = theory::convertNoteNames (c.symbol, previous, naming);
    convertStoredSpaces ([naming] (SpaceContent& c) { renameNotes (c, naming); });
    notify (notationChanged);
}

void AppState::respellSolfege()
{
    if (theory::noteNaming() != theory::NoteNaming::Solfege)
        return;
    const auto respell = [] (std::vector<ProgressionChord>& chords)
    {
        for (auto& c : chords)
            c.symbol = theory::convertNoteNames (c.symbol, theory::NoteNaming::Solfege, theory::NoteNaming::Solfege);
    };
    respell (progression);
    convertStoredSpaces ([&respell] (SpaceContent& c) { respell (c.progression); });
    notify (notationChanged);
}

// ---------------------------------------------------------------------------
ProgressionChord AppState::normalised (ProgressionChord c) const
{
    const int n = tuning.divisions();
    if (c.chord.divisions() != n)
        c.chord = theory::Chord (c.chord.root().convertedTo (n), c.chord.quality());

    if (c.notes.empty())
    {
        // Root position, root in the octave starting at middle C.
        c.notes = c.chord.voicing (tuning.noteOf (c.chord.root(), 4));
    }
    sortUnique (c.notes);
    if (c.ticks <= 0)
        c.ticks = timeSignature.barTicks();
    c.ticks = juce::jlimit (ProgressionChord::kMinTicks, ProgressionChord::kMaxTicks, c.ticks);

    if (c.symbol.empty())
        c.symbol = c.chord.symbol();
    return c;
}

void AppState::setTimeSignature (theory::TimeSignature meter)
{
    if (! meter.isValid() || meter == timeSignature)
        return;

    // Chords of whole bars keep their number of bars.
    const int oldBar = timeSignature.barTicks(), newBar = meter.barTicks();
    timeSignature = meter;
    rhythmSection = withSignature (std::move (rhythmSection), timeSignature);
    bool resized = false;
    for (auto& c : progression)
        if (c.ticks % oldBar == 0)
        {
            const int ticks = juce::jlimit (ProgressionChord::kMinTicks, ProgressionChord::kMaxTicks, c.ticks / oldBar * newBar);
            resized = resized || ticks != c.ticks;
            c.ticks = ticks;
        }
    if (resized)
        cleanUpWrittenLines();
    notify (meterChanged | rhythmChanged | (resized ? progressionChanged | linesChanged : 0), tr ("changer de mesure"));
}

std::vector<int> AppState::chordStartTicks() const
{
    std::vector<int> starts { 0 };
    for (const auto& c : progression)
        starts.push_back (starts.back() + c.ticks);
    return starts;
}

int AppState::appendChord (ProgressionChord chord)
{
    progression.push_back (normalised (std::move (chord)));
    followPlan ({});
    notify (progressionChanged, tr ("ajouter un accord"));
    return static_cast<int> (progression.size()) - 1;
}

void AppState::appendChords (std::vector<ProgressionChord> chords)
{
    if (chords.empty())
        return;
    for (auto& c : chords)
        progression.push_back (normalised (std::move (c)));
    followPlan ({});
    notify (progressionChanged, tr ("ajouter des accords"));
}

void AppState::insertChord (int index, ProgressionChord chord)
{
    index = juce::jlimit (0, static_cast<int> (progression.size()), index);
    progression.insert (progression.begin() + index, normalised (std::move (chord)));
    followPlan ([index] (theory::ProjectPlan& plan) { theory::planChordInserted (plan, index); });
    remapWrittenLines ([index] (int i) { return i >= index ? i + 1 : i; });
    // At the start of a section, the new chord ends the section before it (except at the very start).
    int changes = progressionChanged;
    if (remapSections ([index] (int i) { return i > index || (i == index && i > 0) ? i + 1 : i; }))
        changes |= formChanged;

    if (selectedIndex >= index)
    {
        ++selectedIndex;
        changes |= selectionChanged;
    }
    notify (changes, tr ("insérer un accord"));
}

void AppState::replaceChord (int index, ProgressionChord chord)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;
    progression[static_cast<std::size_t> (index)] = normalised (std::move (chord));
    cleanUpWrittenLines(); // a shorter chord cuts its notes
    notify (progressionChanged, tr ("modifier un accord"));
}

void AppState::removeChord (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;
    progression.erase (progression.begin() + index);
    followPlan ([index] (theory::ProjectPlan& plan) { theory::planChordRemoved (plan, index); });
    remapWrittenLines ([index] (int i) { return i == index ? -1 : (i > index ? i - 1 : i); });

    int changes = progressionChanged;
    if (remapSections ([index] (int i) { return i > index ? i - 1 : i; }))
        changes |= formChanged;
    if (selectedIndex == index)
    {
        selectedIndex = -1;
        changes |= selectionChanged;
    }
    else if (selectedIndex > index)
    {
        --selectedIndex;
        changes |= selectionChanged;
    }
    notify (changes, tr ("supprimer un accord"));
}

void AppState::replaceChords (int first, int last, std::vector<ProgressionChord> chords)
{
    const int size = static_cast<int> (progression.size());
    if (! juce::isPositiveAndBelow (first, size) || ! juce::isPositiveAndBelow (last, size) || last < first || chords.empty())
        return;

    for (auto& c : chords)
        c = normalised (std::move (c));

    // Start of each replaced chord and of each new chord, in ticks from the start of the range.
    std::vector<int> oldStarts, newStarts;
    int t = 0;
    for (int i = first; i <= last; ++i)
    {
        oldStarts.push_back (t);
        t += progression[static_cast<std::size_t> (i)].ticks;
    }
    t = 0;
    for (const auto& c : chords)
    {
        newStarts.push_back (t);
        t += c.ticks;
    }
    newStarts.push_back (t);

    const int removed = last - first + 1;
    const int delta = static_cast<int> (chords.size()) - removed;

    for (auto* line : { &writtenMelody, &writtenBass })
    {
        std::vector<WrittenNote> result;
        for (const auto& w : *line)
        {
            if (w.chordIndex < first)
            {
                result.push_back (w);
                continue;
            }
            if (w.chordIndex > last)
            {
                auto moved = w;
                moved.chordIndex += delta;
                result.push_back (moved);
                continue;
            }
            const int from = oldStarts[static_cast<std::size_t> (w.chordIndex - first)] + w.start;
            const int to = from + w.length;
            for (std::size_t k = 0; k < chords.size(); ++k)
            {
                const int a = std::max (from, newStarts[k]), b = std::min (to, newStarts[k + 1]);
                if (b > a)
                    result.push_back ({ w.note, first + static_cast<int> (k), a - newStarts[k], b - a,
                                        b < to || w.tie }); // a note held across two new chords is tied
            }
        }
        *line = std::move (result);
    }

    progression.erase (progression.begin() + first, progression.begin() + last + 1);
    progression.insert (progression.begin() + first, chords.begin(), chords.end());
    followPlan ([&] (theory::ProjectPlan& plan) { theory::planChordsReplaced (plan, first, last, static_cast<int> (chords.size())); });
    cleanUpWrittenLines();

    int changes = progressionChanged;
    const int added = static_cast<int> (chords.size());
    if (remapSections ([first, last, delta, added] (int i)
                       {
                           if (i <= first) return i;
                           if (i > last) return i + delta;
                           return first + juce::jmin (i - first, added - 1);
                       }))
        changes |= formChanged;
    if (selectedIndex >= first && selectedIndex <= last && selectedIndex != first)
    {
        selectedIndex = first;
        changes |= selectionChanged;
    }
    else if (selectedIndex > last && delta != 0)
    {
        selectedIndex += delta;
        changes |= selectionChanged;
    }
    notify (changes, tr ("remplacer des accords"));
}

void AppState::moveChord (int fromIndex, int toIndex)
{
    const int size = static_cast<int> (progression.size());
    if (! juce::isPositiveAndBelow (fromIndex, size) || ! juce::isPositiveAndBelow (toIndex, size) || fromIndex == toIndex)
        return;

    auto c = std::move (progression[static_cast<std::size_t> (fromIndex)]);
    progression.erase (progression.begin() + fromIndex);
    progression.insert (progression.begin() + toIndex, std::move (c));
    remapWrittenLines ([fromIndex, toIndex] (int i)
    {
        if (i == fromIndex) return toIndex;
        if (fromIndex < toIndex && i > fromIndex && i <= toIndex) return i - 1;
        if (fromIndex > toIndex && i >= toIndex && i < fromIndex) return i + 1;
        return i;
    });

    int changes = progressionChanged;
    if (selectedIndex == fromIndex)
    {
        selectedIndex = toIndex;
        changes |= selectionChanged;
    }
    else if (selectedIndex >= 0)
    {
        const int before = selectedIndex;
        if (fromIndex < selectedIndex && toIndex >= selectedIndex) --selectedIndex;
        else if (fromIndex > selectedIndex && toIndex <= selectedIndex) ++selectedIndex;
        if (before != selectedIndex)
            changes |= selectionChanged;
    }
    notify (changes, tr ("déplacer un accord"));
}

void AppState::clearProgression()
{
    if (progression.empty())
        return;
    progression.clear();
    followPlan ([] (theory::ProjectPlan& plan) { plan.clear(); }); // the sections themselves stay in the project
    writtenMelody.clear();
    writtenBass.clear();
    const bool hadSections = ! sections.empty();
    sections.clear();
    const bool hadSelection = selectedIndex >= 0;
    selectedIndex = -1;
    notify (progressionChanged | (hadSelection ? selectionChanged : 0) | (hadSections ? formChanged : 0), tr ("effacer la progression"));
}

void AppState::setSelectedChordIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        index = -1;
    if (index == selectedIndex)
        return;
    selectedIndex = index;
    notify (selectionChanged);
}

const ProgressionChord* AppState::getSelectedChord() const noexcept
{
    return selectedIndex >= 0 ? &progression[static_cast<std::size_t> (selectedIndex)] : nullptr;
}

// ---------------------------------------------------------------------------
void AppState::setHeldMidiNotes (const std::vector<int>& midiNotes)
{
    static const theory::Tuning midiTuning; // MIDI keyboards are 12-TET

    std::vector<int> converted;
    converted.reserve (midiNotes.size());
    for (const int n : midiNotes)
        converted.push_back (tuning.convertNote (n, midiTuning));
    sortUnique (converted);

    if (converted == heldNotes)
        return;
    heldNotes = std::move (converted);
    notify (activeNotesChanged);
}

void AppState::setManualNotes (std::vector<int> notes)
{
    sortUnique (notes);
    if (notes == manualNotes)
        return;
    manualNotes = std::move (notes);
    notify (activeNotesChanged);
}

void AppState::toggleManualNote (int note)
{
    if (const auto it = std::lower_bound (manualNotes.begin(), manualNotes.end(), note);
        it != manualNotes.end() && *it == note)
        manualNotes.erase (it);
    else
        manualNotes.insert (it, note);
    notify (activeNotesChanged);
}

void AppState::clearManualNotes()
{
    setManualNotes ({});
}

std::vector<int> AppState::getActiveNotes() const
{
    std::vector<int> all;
    all.reserve (heldNotes.size() + manualNotes.size());
    std::set_union (heldNotes.begin(), heldNotes.end(), manualNotes.begin(), manualNotes.end(), std::back_inserter (all));
    return all;
}

theory::PitchClassSet AppState::getActivePitchClasses() const
{
    return theory::PitchClassSet::fromNotes (getActiveNotes(), tuning.divisions());
}

std::vector<theory::Chord> AppState::getRecognisedChords() const
{
    const auto notes = getActiveNotes();
    if (notes.empty())
        return {};
    return theory::identifyChords (theory::PitchClassSet::fromNotes (notes, tuning.divisions()),
                                   tuning.pitchClassOf (notes.front()));
}

std::string AppState::describeActiveChord() const
{
    const auto notes = getActiveNotes();
    if (notes.empty())
        return {};
    return theory::describeChord (theory::PitchClassSet::fromNotes (notes, tuning.divisions()),
                                  tuning.pitchClassOf (notes.front()));
}

// ---------------------------------------------------------------------------
void AppState::setBassLine (GeneratedLineSettings settings)
{
    if (settings == bassLine)
        return;
    bassLine = settings;
    notify (linesChanged, tr ("régler la ligne de basse"));
}

void AppState::setCounterLine (GeneratedLineSettings settings)
{
    if (settings == counterLine)
        return;
    counterLine = settings;
    notify (linesChanged, tr ("régler le contrechant"));
}

void AppState::setHostSync (HostSync settings)
{
    settings.origin = juce::jmax (0.0, settings.origin);
    if (settings == hostSync)
        return;
    hostSync = settings;
    notify (hostSyncChanged);
}

void AppState::setIntonation (AdaptiveIntonation settings)
{
    settings.amount = juce::jlimit (0.0, 1.0, settings.amount);
    settings.primeLimit = settings.primeLimit >= 7 ? 7 : 5;
    if (settings == intonation)
        return;
    intonation = settings;
    notify (intonationChanged);
}

void AppState::setShapesFollowNotes (bool shouldFollow)
{
    if (shouldFollow == shapesFollowNotes)
        return;
    shapesFollowNotes = shouldFollow;
    notify (shapesChanged);
}

void AppState::setAccompaniment (theory::AccompanimentStyle style)
{
    if (style == accompaniment)
        return;
    accompaniment = style;
    notify (accompanimentChanged, tr ("changer d'accompagnement"));
}

// ---------------------------------------------------------------------------
std::vector<WrittenNote> AppState::cleanedUp (std::vector<WrittenNote> notes, const std::vector<ProgressionChord>& progression)
{
    const int numChords = static_cast<int> (progression.size());
    std::erase_if (notes, [numChords] (const WrittenNote& w)
    {
        return ! juce::isPositiveAndBelow (w.chordIndex, numChords) || w.start < 0 || w.length <= 0;
    });

    // Later notes win when two start together (the last one written replaces the other).
    std::stable_sort (notes.begin(), notes.end(), [] (const WrittenNote& a, const WrittenNote& b)
    {
        return a.chordIndex != b.chordIndex ? a.chordIndex < b.chordIndex : a.start < b.start;
    });
    std::vector<WrittenNote> result;
    for (const auto& w : notes)
    {
        if (! result.empty() && result.back().chordIndex == w.chordIndex && result.back().start == w.start)
            result.pop_back();
        result.push_back (w);
    }

    for (std::size_t i = 0; i < result.size(); ++i)
    {
        auto& w = result[i];
        const int chordEnd = progression[static_cast<std::size_t> (w.chordIndex)].ticks;
        int end = juce::jmin (w.end(), chordEnd);
        if (i + 1 < result.size() && result[i + 1].chordIndex == w.chordIndex)
            end = juce::jmin (end, result[i + 1].start);
        w.length = end - w.start;
    }
    std::erase_if (result, [] (const WrittenNote& w) { return w.length <= 0; });

    // A tie needs a next note of the same pitch, right where this one ends (in this chord or at the start of the next).
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        auto& w = result[i];
        if (! w.tie)
            continue;
        const auto* next = i + 1 < result.size() ? &result[i + 1] : nullptr;
        const int chordEnd = progression[static_cast<std::size_t> (w.chordIndex)].ticks;
        w.tie = next != nullptr && next->note == w.note
             && ((next->chordIndex == w.chordIndex && next->start == w.end())
                 || (next->chordIndex == w.chordIndex + 1 && next->start == 0 && w.end() == chordEnd));
    }
    return result;
}

void AppState::cleanUpWrittenLines()
{
    writtenMelody = cleanedUp (std::move (writtenMelody), progression);
    writtenBass = cleanedUp (std::move (writtenBass), progression);
}

void AppState::remapWrittenLines (const std::function<int (int)>& newChordIndex)
{
    for (auto* line : { &writtenMelody, &writtenBass })
    {
        for (auto& w : *line)
            w.chordIndex = newChordIndex (w.chordIndex);
        std::erase_if (*line, [] (const WrittenNote& w) { return w.chordIndex < 0; });
    }
    cleanUpWrittenLines();
}

void AppState::setWrittenLine (WrittenVoice voice, std::vector<WrittenNote> notes)
{
    notes = cleanedUp (std::move (notes), progression);
    auto& line = voice == WrittenVoice::bass ? writtenBass : writtenMelody;
    if (notes == line)
        return;
    line = std::move (notes);
    notify (linesChanged, tr ("écrire des notes"));
}

bool AppState::remapSections (const std::function<int (int)>& newFirstChord)
{
    if (sections.empty())
        return false;
    auto remapped = theory::remapSections (sections, static_cast<int> (progression.size()), newFirstChord);
    if (remapped == sections)
        return false;
    sections = std::move (remapped);
    return true;
}

void AppState::setSections (std::vector<theory::FormSection> newSections)
{
    newSections = theory::normaliseSections (std::move (newSections), static_cast<int> (progression.size()));
    if (newSections == sections)
        return;
    sections = std::move (newSections);
    notify (formChanged, tr ("modifier les sections"));
}

void AppState::setPhraseBars (int bars)
{
    bars = bars >= 8 ? 8 : 4;
    if (bars == phraseBars)
        return;
    phraseBars = bars;
    notify (formChanged, tr ("changer la longueur des phrases"));
}

void AppState::setTensionCurve (theory::TensionCurve curve)
{
    for (auto& v : curve.values)
        v = juce::jlimit (0.0, 1.0, v);
    if (curve.values == tensionCurve.values)
        return;
    tensionCurve = std::move (curve);
    notify (tensionChanged, tr ("dessiner la courbe de tension"));
}

void AppState::setTensionSensoryWeight (double weight)
{
    weight = juce::jlimit (0.0, 1.0, weight);
    if (juce::approximatelyEqual (weight, tensionSensoryWeight))
        return;
    tensionSensoryWeight = weight;
    notify (tensionChanged, tr ("régler la tension"));
}

// ---------------------------------------------------------------------------
juce::ValueTree AppState::contentToTree (const juce::Identifier& type) const
{
    juce::ValueTree root (type);

    juce::ValueTree k (ids::key);
    k.setProperty (ids::tonic, key.tonic().value(), nullptr);
    k.setProperty (ids::scale, juce::String (std::string (key.type().name)), nullptr);
    root.appendChild (k, nullptr);

    juce::ValueTree p (ids::progression);
    p.setProperty (ids::selected, selectedIndex, nullptr);
    for (const auto& c : progression)
    {
        juce::ValueTree ct (ids::chord);
        ct.setProperty (ids::root, c.chord.root().value(), nullptr);
        ct.setProperty (ids::quality, juce::String (std::string (c.chord.quality().name)), nullptr);
        ct.setProperty (ids::notes, intsToString (c.notes), nullptr);
        ct.setProperty (ids::degree, juce::String (c.degree), nullptr);
        ct.setProperty (ids::symbol, juce::String::fromUTF8 (theory::storedNoteNames (c.symbol, theory::noteNaming()).c_str()), nullptr);
        ct.setProperty (ids::ticks, c.ticks, nullptr);
        if (! c.omitted.empty())
            ct.setProperty (ids::omitted, intsToString (c.omitted), nullptr);
        if (! c.frets.empty())
            ct.setProperty (ids::frets, intsToString (c.frets), nullptr);
        if (c.strokes)
        {
            juce::StringArray tokens;
            for (const auto& s : *c.strokes)
                tokens.add (juce::String (s.start) + ":" + juce::String (s.length) + ":" + juce::String (static_cast<juce::int64> (s.notes))
                            + (s.gesture == theory::ChordGesture::together ? juce::String() : ":" + gestureId (s.gesture)));
            ct.setProperty (ids::strokes, tokens.joinIntoString (" "), nullptr);
        }
        if (c.gesture != theory::ChordGesture::together)
            ct.setProperty (ids::gesture, gestureId (c.gesture), nullptr);
        p.appendChild (ct, nullptr);
    }
    root.appendChild (p, nullptr);

    juce::ValueTree m (ids::melody);
    juce::StringArray melodyNotes;
    for (const auto& note : melody)
        melodyNotes.add (juce::String (note.note) + ":" + juce::String (note.start) + ":" + juce::String (note.beats));
    m.setProperty (ids::notes, melodyNotes.joinIntoString (" "), nullptr);
    root.appendChild (m, nullptr);
    juce::ValueTree lines (ids::lines);
    lines.appendChild (lineToTree (ids::bassLine, bassLine, writtenBass), nullptr);
    lines.appendChild (lineToTree (ids::counterLine, counterLine, writtenMelody), nullptr);
    root.appendChild (lines, nullptr);

    juce::ValueTree tension (ids::tension);
    juce::StringArray curveValues;
    for (const auto v : tensionCurve.values)
        curveValues.add (juce::String (v, 3));
    tension.setProperty (ids::curve, curveValues.joinIntoString (" "), nullptr);
    tension.setProperty (ids::sensoryWeight, tensionSensoryWeight, nullptr);
    root.appendChild (tension, nullptr);

    root.setProperty (ids::meter, juce::String (timeSignature.text()), nullptr);
    if (ownTempo)
        root.setProperty (ids::tempo, *ownTempo, nullptr);
    root.setProperty (ids::accompaniment, juce::String (std::string (theory::accompanimentId (accompaniment))), nullptr);
    juce::ValueTree form (ids::form);
    form.setProperty (ids::phraseBars, phraseBars, nullptr);
    for (const auto& section : sections)
    {
        juce::ValueTree st (ids::section);
        st.setProperty (ids::label, juce::String::fromUTF8 (section.label.c_str()), nullptr);
        st.setProperty (ids::first, section.first, nullptr);
        st.setProperty (ids::repeats, section.repeats, nullptr);
        form.appendChild (st, nullptr);
    }
    root.appendChild (form, nullptr);
    root.appendChild (rhythmToTree (rhythmSection), nullptr);
    return root;
}

juce::ValueTree AppState::toValueTree() const
{
    // The piece is written at the top level, as before the projects had sections,
    // so that earlier versions open it.
    juce::ValueTree root (ids::state);
    if (isInPiece())
    {
        root = contentToTree (ids::state);
    }
    else
    {
        AppState piece;
        piece.tuning = tuning;
        piece.applyContent (*project.piece);
        root = piece.contentToTree (ids::state);
    }

    juce::ValueTree t (ids::tuning);
    t.setProperty (ids::name, juce::String (tuning.name()), nullptr);
    t.setProperty (ids::equal, tuning.isEqual(), nullptr);
    t.setProperty (ids::divisions, tuning.divisions(), nullptr);
    t.setProperty (ids::period, tuning.periodCents(), nullptr);
    t.setProperty (ids::concertA, tuning.concertA(), nullptr);
    if (! tuning.isEqual())
    {
        juce::StringArray cents;
        for (int i = 0; i < tuning.divisions(); ++i)
            cents.add (juce::String (tuning.stepCents (i), 6));
        t.setProperty (ids::cents, cents.joinIntoString (" "), nullptr);
    }
    root.appendChild (t, nullptr);

    juce::ValueTree library (ids::patterns);
    for (const auto& pattern : patterns)
    {
        juce::ValueTree pt (ids::pattern);
        pt.setProperty (ids::name, juce::String::fromUTF8 (pattern.name.c_str()), nullptr);
        juce::StringArray tokens; // note:start:length
        for (const auto& note : pattern.notes)
            tokens.add (juce::String (note.note) + ":" + juce::String (note.start) + ":" + juce::String (note.length));
        pt.setProperty (ids::notes, tokens.joinIntoString (" "), nullptr);
        pt.setProperty (ids::length, pattern.length, nullptr);
        if (pattern.chordRoot)
            pt.setProperty (ids::chordRoot, pattern.chordRoot->value(), nullptr);
        pt.setProperty (ids::bass, pattern.bass, nullptr);
        library.appendChild (pt, nullptr);
    }
    root.appendChild (library, nullptr);

    juce::ValueTree sync (ids::hostSync);
    sync.setProperty (ids::source, hostSync.source == HostSync::Source::composition ? "composition"
                                   : hostSync.source == HostSync::Source::rhythm    ? "rhythm"
                                                                                    : "off", nullptr);
    sync.setProperty (ids::origin, hostSync.origin, nullptr);
    sync.setProperty (ids::loop, hostSync.loop, nullptr);
    sync.setProperty (ids::followsChords, hostSync.rhythmFollowsChords, nullptr);
    root.appendChild (sync, nullptr);
    root.appendChild (timbreSettings.toValueTree(), nullptr);

    juce::ValueTree adaptive (ids::intonation);
    adaptive.setProperty (ids::intonationEnabled, intonation.enabled, nullptr);
    adaptive.setProperty (ids::intonationAmount, intonation.amount, nullptr);
    adaptive.setProperty (ids::primeLimit, intonation.primeLimit, nullptr);
    adaptive.setProperty (ids::holdsNotes, intonation.anchor == theory::ji::Anchor::heldNotes, nullptr);
    root.appendChild (adaptive, nullptr);

    root.setProperty (ids::shapesFollowNotes, shapesFollowNotes, nullptr);
    root.setProperty (ids::manualNotes, intsToString (manualNotes), nullptr);
    root.setProperty (ids::noteNaming, theory::noteNaming() == theory::NoteNaming::Solfege ? "solfege" : "english", nullptr);
    root.appendChild (projectToTree(), nullptr);
    return root;
}

void AppState::restoreFromValueTree (const juce::ValueTree& tree)
{
    if (! tree.hasType (ids::state))
        return;

    // Before the progression: its stored symbols were written in this naming.
    if (tree.hasProperty (ids::noteNaming))
        theory::setNoteNaming (tree.getProperty (ids::noteNaming).toString() == "solfege" ? theory::NoteNaming::Solfege
                                                                                          : theory::NoteNaming::English);

    if (const auto t = tree.getChildWithName (ids::tuning); t.isValid())
    {
        const double period = t.getProperty (ids::period, 1200.0);
        theory::Tuning restored;
        if (static_cast<bool> (t.getProperty (ids::equal, true)))
        {
            restored = theory::Tuning::equal (t.getProperty (ids::divisions, theory::kDefaultDivisions), period);
        }
        else
        {
            std::vector<double> cents;
            for (const auto& s : juce::StringArray::fromTokens (t.getProperty (ids::cents).toString(), " ", ""))
                if (s.isNotEmpty())
                    cents.push_back (s.getDoubleValue());
            restored = theory::Tuning::fromCents (t.getProperty (ids::name).toString().toStdString(), cents, period);
        }
        tuning = restored.withConcertA (t.getProperty (ids::concertA, 440.0));
    }

    contentFromTree (tree);

    patterns.clear();
    for (const auto& pt : tree.getChildWithName (ids::patterns))
    {
        if (! pt.hasType (ids::pattern))
            continue;
        theory::MelodyPattern pattern;
        pattern.name = pt.getProperty (ids::name).toString().toStdString();
        for (const auto& token : juce::StringArray::fromTokens (pt.getProperty (ids::notes).toString(), " ", ""))
        {
            const auto parts = juce::StringArray::fromTokens (token, ":", "");
            if (parts.size() == 3 && parts[2].getIntValue() > 0)
                pattern.notes.push_back ({ parts[0].getIntValue(), juce::jmax (0, parts[1].getIntValue()), parts[2].getIntValue() });
        }
        std::stable_sort (pattern.notes.begin(), pattern.notes.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
        pattern.length = juce::jmax (1, static_cast<int> (pt.getProperty (ids::length, 0)), pattern.span());
        if (pt.hasProperty (ids::chordRoot))
            pattern.chordRoot = theory::PitchClass (static_cast<int> (pt.getProperty (ids::chordRoot)), tuning.divisions());
        pattern.bass = pt.getProperty (ids::bass, false);
        patterns.push_back (std::move (pattern));
    }

    hostSync = {};
    if (const auto sync = tree.getChildWithName (ids::hostSync); sync.isValid())
    {
        const auto source = sync.getProperty (ids::source).toString();
        hostSync.source = source == "composition" ? HostSync::Source::composition
                        : source == "rhythm"      ? HostSync::Source::rhythm
                                                  : HostSync::Source::off;
        hostSync.origin = juce::jmax (0.0, static_cast<double> (sync.getProperty (ids::origin, 0.0)));
        hostSync.loop = sync.getProperty (ids::loop, false);
        hostSync.rhythmFollowsChords = sync.getProperty (ids::followsChords, true);
    }

    timbreSettings = TimbreSettings::fromValueTree (tree.getChildWithName (TimbreSettings::treeType));

    intonation = {};
    if (const auto adaptive = tree.getChildWithName (ids::intonation); adaptive.isValid())
    {
        intonation.enabled = adaptive.getProperty (ids::intonationEnabled, false);
        intonation.amount = juce::jlimit (0.0, 1.0, static_cast<double> (adaptive.getProperty (ids::intonationAmount, 1.0)));
        intonation.primeLimit = static_cast<int> (adaptive.getProperty (ids::primeLimit, 5)) >= 7 ? 7 : 5;
        intonation.anchor = adaptive.getProperty (ids::holdsNotes, false) ? theory::ji::Anchor::heldNotes : theory::ji::Anchor::steady;
    }

    shapesFollowNotes = tree.getProperty (ids::shapesFollowNotes, false);

    projectFromTree (tree.getChildWithName ("Project"));

    manualNotes = intsFromString (tree.getProperty (ids::manualNotes).toString());
    sortUnique (manualNotes);
    heldNotes.clear();

    // A loaded project starts a new history.
    stepTimer.stopTimer();
    stepOpen = false;
    undoSteps.clear();
    redoSteps.clear();
    {
        const juce::ScopedValueSetter<bool> guard (restoring, true);
        notify (allChanged);
    }
    committed = capture();
}

void AppState::contentFromTree (const juce::ValueTree& tree)
{
    const int n = tuning.divisions();

    key = theory::Scale (theory::PitchClass (0, n), theory::scales::major);
    if (const auto k = tree.getChildWithName (ids::key); k.isValid())
        if (const auto* type = findScale (k.getProperty (ids::scale).toString()))
            key = theory::Scale (theory::PitchClass (k.getProperty (ids::tonic), n), *type);

    // Before the progression: a chord without duration lasts one bar.
    timeSignature = tree.hasProperty (ids::meter) ? theory::TimeSignature::fromText (tree.getProperty (ids::meter).toString().toStdString())
                                                  : theory::TimeSignature {};

    ownTempo.reset();
    if (tree.hasProperty (ids::tempo))
        ownTempo = juce::jlimit (kMinTempo, kMaxTempo, static_cast<double> (tree.getProperty (ids::tempo)));

    progression.clear();
    selectedIndex = -1;
    if (const auto p = tree.getChildWithName (ids::progression); p.isValid())
    {
        for (const auto& ct : p)
        {
            if (! ct.hasType (ids::chord))
                continue;
            const auto* quality = findQuality (ct.getProperty (ids::quality).toString());
            if (quality == nullptr)
                continue; // custom quality not known to this build

            ProgressionChord c { theory::Chord (theory::PitchClass (ct.getProperty (ids::root), n), *quality),
                                 intsFromString (ct.getProperty (ids::notes).toString()),
                                 ct.getProperty (ids::degree).toString().toStdString(),
                                 theory::convertNoteNames (ct.getProperty (ids::symbol).toString().toStdString(), theory::noteNaming(), theory::noteNaming()),
                                 ct.getProperty (ids::ticks, 0),
                                 intsFromString (ct.getProperty (ids::omitted).toString()),
                                 intsFromString (ct.getProperty (ids::frets).toString()) };
            if (ct.hasProperty (ids::strokes)) // absent: from before the strokes, or a chord without any
            {
                c.strokes.emplace();
                for (const auto& token : juce::StringArray::fromTokens (ct.getProperty (ids::strokes).toString(), " ", ""))
                {
                    const auto parts = juce::StringArray::fromTokens (token, ":", "");
                    if (parts.size() >= 3 && parts[0].getIntValue() >= 0 && parts[1].getIntValue() > 0)
                        c.strokes->push_back ({ parts[0].getIntValue(), parts[1].getIntValue(), static_cast<std::uint32_t> (parts[2].getLargeIntValue()), gestureFromId (parts[3]) });
                }
            }
            c.gesture = gestureFromId (ct.getProperty (ids::gesture).toString());
            progression.push_back (normalised (std::move (c)));
        }

        const int sel = p.getProperty (ids::selected, -1);
        selectedIndex = juce::isPositiveAndBelow (sel, static_cast<int> (progression.size())) ? sel : -1;
    }

    melody.clear();
    if (const auto m = tree.getChildWithName (ids::melody); m.isValid())
    {
        for (const auto& token : juce::StringArray::fromTokens (m.getProperty (ids::notes).toString(), " ", ""))
        {
            const auto parts = juce::StringArray::fromTokens (token, ":", "");
            if (parts.size() == 3 && parts[2].getDoubleValue() > 0.0)
                melody.push_back ({ parts[0].getIntValue(), parts[1].getDoubleValue(), parts[2].getDoubleValue() });
        }
        std::stable_sort (melody.begin(), melody.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    }
    const auto lines = tree.getChildWithName (ids::lines);
    bassLine = lineFromTree (lines.getChildWithName (ids::bassLine));
    counterLine = lineFromTree (lines.getChildWithName (ids::counterLine));
    writtenBass = writtenNotesFromTree (lines.getChildWithName (ids::bassLine));
    writtenMelody = writtenNotesFromTree (lines.getChildWithName (ids::counterLine));
    cleanUpWrittenLines();

    tensionCurve = {};
    tensionSensoryWeight = 0.5;
    if (const auto tension = tree.getChildWithName (ids::tension); tension.isValid())
    {
        for (const auto& token : juce::StringArray::fromTokens (tension.getProperty (ids::curve).toString(), " ", ""))
            if (token.isNotEmpty())
                tensionCurve.values.push_back (juce::jlimit (0.0, 1.0, token.getDoubleValue()));
        tensionSensoryWeight = juce::jlimit (0.0, 1.0, static_cast<double> (tension.getProperty (ids::sensoryWeight, 0.5)));
    }

    accompaniment = theory::accompanimentFromId (tree.getProperty (ids::accompaniment, "block").toString().toStdString());
    sections.clear();
    phraseBars = 4;
    if (const auto form = tree.getChildWithName (ids::form); form.isValid())
    {
        phraseBars = static_cast<int> (form.getProperty (ids::phraseBars, 4)) >= 8 ? 8 : 4;
        std::vector<theory::FormSection> restored;
        for (const auto& st : form)
            if (st.hasType (ids::section))
                restored.push_back ({ st.getProperty (ids::label).toString().toStdString(),
                                      static_cast<int> (st.getProperty (ids::first, 0)),
                                      static_cast<int> (st.getProperty (ids::repeats, 1)) });
        sections = theory::normaliseSections (std::move (restored), static_cast<int> (progression.size()));
    }
    rhythmSection = withSignature (rhythmFromTree (tree.getChildWithName ("Rhythm")), timeSignature);
}

} // namespace mbox
