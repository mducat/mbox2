#include "ScoreComponent.h"

#include "SmuflGlyphs.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

namespace mbox::composition
{

namespace theory = mbox::theory;

namespace
{
    namespace colours
    {
        const juce::Colour background { 0xff15171c };
        const juce::Colour lines      { 0xff7d8392 };
        const juce::Colour ink        { 0xffe8eaf0 };
        const juce::Colour accent     { 0xff4fc3f7 };
        const juce::Colour secondary  { 0xffa0a6b4 };
        const juce::Colour counterInk { 0xff81c784 }; // generated counter-melody
        const juce::Colour bassInk    { 0xffffb74d }; // generated bass line
        const juce::Colour ursatz     { 0xffce93d8 }; // Schenkerian reduction: Urlinie and Bassbrechung
        const juce::Colour zug        { 0xff80cbc4 }; // linear progressions
        const juce::Colour warning    { 0xffffb74d }; // irregular phrase
    } // namespace colours

    // Room made above and under the system for the beams of a Schenkerian reduction, in staff spaces.
    constexpr float kReductionAbove = 5.0f;
    constexpr float kReductionBelow = 4.0f;

    // Diatonic index (octave * 7 + letter) of the bottom line of each staff.
    constexpr int kTrebleBottomLine = 4 * 7 + 2; // E4
    constexpr int kBassBottomLine   = 2 * 7 + 4; // G2

    // Key signature positions, as staff steps above the bottom line of the treble staff
    // (the bass clef uses the same shapes two steps lower).
    constexpr int kSharpSteps[] { 8, 5, 9, 6, 3, 7, 4 };
    constexpr int kFlatSteps[]  { 4, 7, 3, 6, 2, 5, 1 };

    constexpr int kWhole = 4 * kTicksPerBeat;

    // Rows of the form band, in staff spaces.
    constexpr float kSectionRow = 2.6f;
    constexpr float kPhraseRow = 2.4f;

    // Slot width in staff spaces: longer chords get more room, a whole note keeps the classic 11.
    float slotWidthFor (int ticks) noexcept
    {
        return 6.0f + 1.25f * juce::jlimit (1.0f, 8.0f, static_cast<float> (ticks) / static_cast<float> (kTicksPerBeat));
    }

    // Written values (theory::NoteValue): base 96 = breve, 48 = whole, 24 = half, 12 = quarter, 6 = eighth, 3 = sixteenth.
    smufl::Glyph noteheadFor (const theory::NoteValue& v) noexcept
    {
        if (v.base >= 2 * kWhole) return smufl::noteheadDoubleWhole;
        if (v.base >= kWhole)     return smufl::noteheadWhole;
        if (v.base >= kWhole / 2) return smufl::noteheadHalf;
        return smufl::noteheadBlack;
    }

    bool hasStem (const theory::NoteValue& v) noexcept { return v.base < kWhole; }
    int flagsOf (const theory::NoteValue& v) noexcept  { return v.base <= kTicksPerBeat / 4 ? 2 : v.base <= kTicksPerBeat / 2 ? 1 : 0; }

    // Away from the note farthest from the middle line; staff steps from the bottom line.
    bool stemGoesUp (int lowest, int highest) noexcept { return (4 - lowest) >= (highest - 4); }

    smufl::Glyph restFor (const theory::NoteValue& v) noexcept
    {
        if (v.base >= 2 * kWhole)          return smufl::restDoubleWhole;
        if (v.base >= kWhole)              return smufl::restWhole;
        if (v.base >= kWhole / 2)          return smufl::restHalf;
        if (v.base >= kTicksPerBeat)       return smufl::restQuarter;
        if (v.base >= kTicksPerBeat / 2)   return smufl::rest8th;
        return smufl::rest16th;
    }

    // The first written value of a note (a long note is several tied values).
    theory::NoteValue firstValue (const std::vector<theory::NoteValue>& pieces) noexcept
    {
        return pieces.empty() ? theory::NoteValue {} : pieces.front();
    }

    // The meter of the input, 4/4 when it is not a valid one.
    theory::TimeSignature meterOf (const ScoreInput& in) noexcept
    {
        return in.meter.isValid() ? in.meter : theory::TimeSignature {};
    }

    int floorDiv (int a, int b) noexcept { return a >= 0 ? a / b : -((-a + b - 1) / b); }

    juce::String chordSymbol (const std::vector<theory::SpelledPitchClass>& tones, const theory::Chord& chord, int inversion)
    {
        if (tones.empty())
            return {};

        auto s = juce::String (tones.front().name()) + juce::String (std::string (chord.quality().symbol));
        if (inversion > 0 && inversion < static_cast<int> (tones.size()))
            s << "/" << tones[static_cast<std::size_t> (inversion)].name();
        return s;
    }

    // Spells a written note: as a chord tone when it is one, else by its degree in the key.
    theory::SpelledNote spellNote (int midi, const std::vector<theory::SpelledPitchClass>& tones, const theory::SpelledKey& key)
    {
        const auto pc = theory::PitchClass::fromMidi (midi);
        for (const auto& t : tones)
            if (t.pitchClass() == pc)
                return theory::SpelledNote::fromMidi (midi, t);
        return theory::SpelledNote::fromMidi (midi, key.spellDegree (pc));
    }

    /** A note rounded from another tuning can miss the chord tone it stands for by a step or two: the closest of `classes`, else the note itself. */
    int closestTone (int pitch, const std::vector<int>& classes, int divisions)
    {
        for (int d = 0; d <= (divisions - 1) / 12; ++d)
            for (const int candidate : { pitch - d, pitch + d })
                if (std::find (classes.begin(), classes.end(), instrument::wrap (candidate, divisions)) != classes.end())
                    return candidate;
        return pitch;
    }
} // namespace

// ---------------------------------------------------------------------------

ScoreComponent::ScoreComponent()
    : tuningPreset (&instrument::stringTunings::guitarStandard),
      fretboard (instrument::Fretboard::fromPreset (instrument::stringTunings::guitarStandard))
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
}

void ScoreComponent::setInput (const ScoreInput& newInput)
{
    const bool divisionsChanged = newInput.divisions != input.divisions;
    input = newInput;
    if (divisionsChanged)
        rebuildFretboard();
    rebuild();
}

void ScoreComponent::setVoiceLeading (bool shouldVoiceLead)
{
    voiceLeading = shouldVoiceLead;
    rebuild();
}

void ScoreComponent::setSelectedIndex (int index)
{
    if (index != selectedBar)
    {
        selectedBar = index;
        repaint();
    }
}

void ScoreComponent::setReduction (std::optional<Reduction> newReduction)
{
    const bool sizeChanges = newReduction.has_value() != reduction.has_value();
    reduction = std::move (newReduction);
    if (sizeChanges)
        setSize (preferredWidth(), preferredHeight());
    repaint();
}

void ScoreComponent::setIssueMarks (std::vector<IssueMark> marks)
{
    issueMarks = std::move (marks);
    repaint();
}

std::vector<std::vector<int>> ScoreComponent::writtenNotes() const
{
    std::vector<std::vector<int>> result;
    for (const auto& e : engraved)
    {
        auto& notes = result.emplace_back();
        for (const auto* staff : { &e.bassNotes, &e.trebleNotes })
            for (const auto& n : *staff)
                notes.push_back (n.midi());
    }
    return result;
}

void ScoreComponent::rebuildFretboard()
{
    fretboard = instrument::Fretboard::fromPreset (*tuningPreset, 22, input.divisions);
}

void ScoreComponent::setShowTablature (bool shouldShow)
{
    showTab = shouldShow;
    setSize (preferredWidth(), preferredHeight());
    repaint();
}

void ScoreComponent::setTuning (const instrument::TuningPreset& preset)
{
    tuningPreset = &preset;
    rebuildFretboard();
    rebuild();
}

const instrument::FrettedChord* ScoreComponent::shapeOf (int chord) const
{
    if (! juce::isPositiveAndBelow (chord, static_cast<int> (engraved.size())))
        return nullptr;
    const auto& shape = engraved[static_cast<std::size_t> (chord)].shape;
    return shape ? &*shape : nullptr;
}

const instrument::FrettingRequest* ScoreComponent::frettingOf (int chord) const
{
    return juce::isPositiveAndBelow (chord, static_cast<int> (input.chords.size())) ? &input.chords[static_cast<std::size_t> (chord)].fretting : nullptr;
}

juce::String ScoreComponent::symbolOf (int chord) const
{
    return juce::isPositiveAndBelow (chord, static_cast<int> (engraved.size())) ? engraved[static_cast<std::size_t> (chord)].symbol : juce::String();
}

void ScoreComponent::setStaffSpace (float pixels)
{
    staffSpace = juce::jlimit (5.0f, 20.0f, pixels);
    setSize (preferredWidth(), preferredHeight());
    repaint();
}

void ScoreComponent::setGrid (int ticks)
{
    grid = juce::jlimit (1, kTicksPerBeat, ticks);
}

void ScoreComponent::rebuild()
{
    engraved.clear();
    theory::KeyboardVoicer voicer;
    contentWidth = 0.0f;
    const auto meter = meterOf (input);
    writePlayedRhythm();
    const int bar = meter.barTicks();
    int elapsed = 0;
    std::vector<instrument::FrettingRequest> requests;

    for (std::size_t index = 0; index < input.chords.size(); ++index)
    {
        auto& item = input.chords[index];
        EngravedChord e;
        e.ticks = juce::jlimit (1, 4 * kWhole, item.ticks);
        e.startTick = elapsed;
        e.gesture = item.gesture;
        e.pieces = theory::splitDuration (elapsed, e.ticks, meter);
        for (int b = elapsed - elapsed % bar + bar; b < elapsed + e.ticks; b += bar)
            e.innerBars.push_back (b - elapsed);
        e.tones = theory::spellChord (item.chord, input.key);

        // Melody / bass line: the notes of this slot, spelled like the chord.
        const int slotTicks = e.ticks;
        int shortest = slotTicks;
        for (const auto& p : e.pieces)
            shortest = juce::jmin (shortest, p.ticks);
        for (const auto& [line, out] : { std::pair { &input.counterLine, &e.counterNotes }, std::pair { &input.bassLine, &e.bassLineNotes } })
            for (std::size_t k = 0; k < line->size(); ++k)
                if (const auto& n = (*line)[k]; n.chordIndex == static_cast<int> (index))
                {
                    const int start = juce::jlimit (0, slotTicks - 1, n.start);
                    const int length = juce::jlimit (1, slotTicks - start, n.length);
                    EngravedLineNote note { spellNote (n.midi, e.tones, input.key), start, length, n.chordTone, n.tie, static_cast<int> (k),
                                            theory::splitDuration (elapsed + start, length, meter) };
                    for (const auto& p : note.pieces)
                        shortest = juce::jmin (shortest, p.ticks);
                    out->push_back (std::move (note));
                }

        if (played)
            for (const auto& staff : *played)
            {
                const auto inSlot = [&] (int start) { return start >= elapsed && start < elapsed + slotTicks; };
                for (const auto& s : staff.symbols)
                    if (inSlot (s.symbol.start))
                        shortest = juce::jmin (shortest, s.symbol.value.ticks);
                for (const auto& r : staff.rests)
                    if (inSlot (r.start))
                        shortest = juce::jmin (shortest, r.value.ticks);
            }

        // A staff being written gets room for a note per beat at least (to click on), more on a finer grid.
        if (input.counterStaff || input.bassLineStaff)
            shortest = juce::jmin (shortest, grid < kTicksPerBeat / 2 ? 2 * grid : kTicksPerBeat);

        e.x = contentWidth;
        // Room for every line note: about 3.2 staff spaces per note of the shortest value, and for the bar lines inside.
        e.width = juce::jmax (slotWidthFor (e.ticks), 6.0f + 3.2f * static_cast<float> (slotTicks) / static_cast<float> (juce::jmax (1, shortest)))
                + 1.5f * static_cast<float> (e.innerBars.size());
        contentWidth += e.width;
        elapsed += e.ticks;
        e.barLineAfter = elapsed % bar == 0;

        std::vector<theory::SpelledNote> notes;
        if (voiceLeading || item.notes.empty())
        {
            const auto v = voicer.next (e.tones, item.inversion);
            notes.push_back (v.bass);
            notes.insert (notes.end(), v.upper.begin(), v.upper.end());
        }
        else
        {
            // A triad stacked on the chord is spelled as a triad (E G# B over G7).
            const auto triad = e.tones.empty() ? std::nullopt : theory::upperTriadOf (item.chord, item.notes);
            const auto triadTones = triad ? theory::spellUpperTriad (*triad, e.tones.front()) : std::vector<theory::SpelledPitchClass> {};
            for (std::size_t k = 0; k < item.notes.size(); ++k)
                notes.push_back (spellNote (item.notes[k], triad && k + 3 >= item.notes.size() ? triadTones : e.tones, input.key));
        }

        // Below middle C goes on the bass staff; so does the lowest note unless it is
        // high enough to need several ledger lines there.
        for (std::size_t i = 0; i < notes.size(); ++i)
            (notes[i].midi() < 60 || (i == 0 && notes[i].midi() < 62) ? e.bassNotes : e.trebleNotes).push_back (notes[i]);

        // The notes of this staff for the tablature: the real ones of the voicing, or those of the voicer.
        item.fretting.written.clear();
        if (input.shapesFollowNotes)
        {
            if (voiceLeading || item.notes.empty())
                for (const auto& note : notes)
                    item.fretting.written.push_back (instrument::pitchFromTwelveTet (note.midi(), input.divisions));
            else
                item.fretting.written = item.voicing;
            for (auto& pitch : item.fretting.written)
                pitch = closestTone (pitch, item.fretting.classes, input.divisions);
        }
        requests.push_back (item.fretting);

        e.symbol = item.symbol.empty() ? chordSymbol (e.tones, item.chord, item.inversion) : juce::String::fromUTF8 (item.symbol.c_str());
        e.roman = juce::String::fromUTF8 (item.roman.c_str());
        e.romanColour = juce::Colour (item.romanColour);
        e.analysisNote = juce::String::fromUTF8 (item.analysisNote.c_str());
        engraved.push_back (std::move (e));
    }
    if (! engraved.empty())
        engraved.back().barLineAfter = true;
    spellPlayedRhythm();

    auto shapes = instrument::fretProgression (fretboard, requests);
    for (std::size_t i = 0; i < engraved.size(); ++i)
        engraved[i].shape = std::move (shapes[i]);

    // Brackets: first row where they do not overlap an earlier one.
    bracketRows.clear();
    numBracketRows = 0;
    std::vector<int> rowEnds; // last chord index taken in each row
    for (const auto& b : input.brackets)
    {
        std::size_t row = 0;
        while (row < rowEnds.size() && rowEnds[row] >= b.first)
            ++row;
        if (row == rowEnds.size())
            rowEnds.push_back (b.last);
        else
            rowEnds[row] = b.last;
        bracketRows.push_back (static_cast<int> (row));
    }
    numBracketRows = static_cast<int> (rowEnds.size());
    // A non-chord tone a semitone from the next note takes the neighbouring letter:
    // C# up to D, Eb down to D (not Db, D#).
    for (const bool counter : { true, false })
    {
        std::vector<EngravedLineNote*> line;
        for (auto& e : engraved)
            for (auto& n : counter ? e.counterNotes : e.bassLineNotes)
                line.push_back (&n);
        for (std::size_t i = 0; i + 1 < line.size(); ++i)
        {
            auto& note = line[i]->note;
            const auto& target = line[i + 1]->note;
            const int d = target.midi() - note.midi();
            if (line[i]->chordTone || std::abs (d) != 1)
                continue;
            const auto letter = theory::letterAt (static_cast<int> (target.pitch.letter) + (d > 0 ? -1 : 1));
            note = theory::SpelledNote::fromMidi (note.midi(), theory::SpelledPitchClass::withLetter (letter, theory::PitchClass::fromMidi (note.midi())));
        }
    }

    setSize (preferredWidth(), preferredHeight());
    repaint();
}

// ---------------------------------------------------------------------------

void ScoreComponent::writePlayedRhythm()
{
    played.reset();
    if (! input.playedRhythm || voiceLeading)
        return;
    // Chords all struck once and held are written as such.
    const bool held = std::all_of (input.chords.begin(), input.chords.end(), [] (const ScoreChord& c)
                                   { return c.strokes.size() == 1 && c.strokes.front().start == 0 && c.strokes.front().length == c.ticks; });
    if (held)
        return;

    std::array<std::vector<theory::StruckChord>, 2> staves;
    int start = 0;
    for (const auto& c : input.chords)
    {
        // The hands share the notes of the chord once for all, so that a broken chord does not jump between the staves.
        const auto lower = theory::notesOnLowerStaff (c.notes);
        const int highestBelow = lower > 0 ? c.notes[static_cast<std::size_t> (lower - 1)] : 52; // deeper than the chord: always below
        for (const auto& s : c.strokes)
        {
            theory::StruckChord treble { start + s.start, s.length, {}, s.gesture }, bass = treble;
            for (const int n : s.notes)
                (n <= highestBelow ? bass : treble).notes.push_back (n);
            staves[0].push_back (std::move (treble));
            staves[1].push_back (std::move (bass));
        }
        start += juce::jlimit (1, 4 * kWhole, c.ticks);
    }

    played.emplace();
    for (std::size_t i = 0; i < 2; ++i)
    {
        auto rhythm = theory::writeStaffRhythm (std::move (staves[i]), start, meterOf (input));
        for (auto& s : rhythm.symbols)
            (*played)[i].symbols.push_back ({ std::move (s), {}, {}, false });
        (*played)[i].rests = std::move (rhythm.rests);
    }
}

void ScoreComponent::spellPlayedRhythm()
{
    if (! played)
        return;
    const auto sig = input.key.signature();
    const int bar = meterOf (input).barTicks();
    for (auto& staff : *played)
    {
        std::vector<EngravedSymbol*> inOrder;
        for (auto& s : staff.symbols)
        {
            // Spelled like the held chord the sound was struck in.
            const auto& e = engraved[static_cast<std::size_t> (slotAt (s.symbol.onset))];
            for (const int midi : s.symbol.notes)
            {
                std::optional<theory::SpelledNote> spelled;
                for (const auto* notes : { &e.bassNotes, &e.trebleNotes })
                    for (const auto& n : *notes)
                        if (n.midi() == midi)
                            spelled = n;
                s.notes.push_back (spelled ? *spelled : spellNote (midi, e.tones, input.key));
            }
            inOrder.push_back (&s);
        }
        std::stable_sort (inOrder.begin(), inOrder.end(), [] (const auto* a, const auto* b) { return a->symbol.start < b->symbol.start; });

        // An accidental holds until the end of the bar.
        std::map<int, int> alterations;
        int currentBar = -1;
        for (auto* s : inOrder)
        {
            if (s->symbol.start / bar != currentBar)
            {
                currentBar = s->symbol.start / bar;
                alterations.clear();
            }
            for (const auto& n : s->notes)
            {
                const auto found = alterations.find (n.diatonicIndex());
                const int current = found != alterations.end() ? found->second : sig.alterationOf (n.pitch.letter);
                const bool shown = s->symbol.start == s->symbol.onset && n.pitch.alter != current;
                s->accidentals.push_back (shown);
                if (shown)
                    alterations[n.diatonicIndex()] = n.pitch.alter;
            }
        }

        // Two voices struck together, too close to share a column: the lower one moves aside.
        using Stem = theory::StaffSymbol::Stem;
        for (auto& low : staff.symbols)
            for (const auto& high : staff.symbols)
                if (low.symbol.stem == Stem::down && high.symbol.stem == Stem::up && low.symbol.start == high.symbol.start && low.symbol.voice != high.symbol.voice)
                {
                    const int gap = high.notes.front().diatonicIndex() - low.notes.back().diatonicIndex();
                    const bool sameHead = noteheadFor (low.symbol.value) == noteheadFor (high.symbol.value) && low.symbol.value.dots == high.symbol.value.dots;
                    low.shifted = gap < 0 || gap == 1 || (gap == 0 && ! sameHead);
                }
    }
}

int ScoreComponent::slotAt (int tick) const
{
    const auto next = std::upper_bound (engraved.begin(), engraved.end(), tick, [] (int t, const EngravedChord& e) { return t < e.startTick; });
    return juce::jmax (0, static_cast<int> (next - engraved.begin()) - 1);
}

float ScoreComponent::tickX (const Metrics& m, int tick) const
{
    const auto& e = engraved[static_cast<std::size_t> (slotAt (tick))];
    return lineTickX (m, e, tick - e.startTick);
}

// ---------------------------------------------------------------------------

ScoreComponent::Metrics ScoreComponent::metrics() const
{
    Metrics m {};
    m.sp = staffSpace;
    m.hasCounter = input.counterStaff || ! input.counterLine.empty();
    m.hasBassLine = input.bassLineStaff || ! input.bassLine.empty();
    // Form band above the chord symbols: a row of section marks, a row of phrase brackets.
    m.sectionTop = 0.6f * m.sp;
    m.phraseTop = m.sectionTop + (input.sections.empty() ? 0.0f : kSectionRow * m.sp);
    const float formBand = m.phraseTop - m.sectionTop + (input.phrases.empty() ? 0.0f : kPhraseRow * m.sp);
    m.systemTop = 6.0f * m.sp + formBand;
    const float above = reduction ? kReductionAbove * m.sp : 0.0f;
    const float below = reduction ? kReductionBelow * m.sp : 0.0f;
    m.counterTop = m.systemTop + above;
    m.trebleTop = m.hasCounter ? m.counterTop + 10.0f * m.sp : m.systemTop + above;
    m.bassTop = m.trebleTop + 10.0f * m.sp;
    m.bassLineTop = m.bassTop + 10.0f * m.sp;
    m.systemBottom = (m.hasBassLine ? m.bassLineTop : m.bassTop) + 4.0f * m.sp;
    m.romanBaseline = m.systemBottom + (m.hasBassLine ? 4.5f : 3.0f) * m.sp + below;
    m.noteBaseline = m.romanBaseline + 1.7f * m.sp;
    m.bracketTop = m.noteBaseline + 0.9f * m.sp;
    m.bracketRowHeight = 2.3f * m.sp;
    const float analysisBottom = input.analysis ? m.bracketTop + static_cast<float> (numBracketRows) * m.bracketRowHeight
                                                : m.romanBaseline;
    m.tabLineGap = 1.5f * m.sp;
    m.tabTop = analysisBottom + 2.5f * m.sp;

    const int numStrings = fretboard.numStrings();
    m.height = showTab ? m.tabTop + static_cast<float> (numStrings - 1) * m.tabLineGap + 2.5f * m.sp
                       : analysisBottom + 2.0f * m.sp;

    m.staffLeft = 2.2f * m.sp;
    m.clefX = m.staffLeft + 0.8f * m.sp;
    m.keySigX = m.clefX + 3.6f * m.sp;
    const int numAccidentals = std::abs (input.key.signature().fifths());
    m.timeSigX = m.keySigX + static_cast<float> (numAccidentals) * 1.1f * m.sp + 0.5f * m.sp;
    const auto meter = meterOf (input);
    const int digits = juce::jmax (juce::String (meter.numerator).length(), juce::String (meter.denominator).length());
    m.firstBarX = m.timeSigX + static_cast<float> (digits) * smufl::advanceOf (smufl::timeSig0) * m.sp + 1.0f * m.sp;
    m.right = m.firstBarX + juce::jmax (slotWidthFor (kWhole), contentWidth) * m.sp;
    return m;
}

int ScoreComponent::preferredHeight() const { return static_cast<int> (std::ceil (metrics().height)); }
int ScoreComponent::preferredWidth() const  { return static_cast<int> (std::ceil (metrics().right + 1.5f * staffSpace)); }

int ScoreComponent::barAt (juce::Point<float> p) const
{
    const auto m = metrics();
    for (std::size_t i = 0; i < engraved.size(); ++i)
    {
        const float x = m.slotX (engraved[i]);
        if (p.x >= x && p.x < x + m.slotWidth (engraved[i]))
            return static_cast<int> (i);
    }
    return -1;
}

void ScoreComponent::setSelectedLineNote (bool bass, int index)
{
    setSelectedLineRange (bass, index, index, index);
}

void ScoreComponent::setSelectedLineRange (bool bass, int index, int first, int last)
{
    if (index < 0)
        first = last = -1;
    if (bass == selectedLineBass && index == selectedLineIndex && first == selectedLineFirst && last == selectedLineLast)
        return;
    selectedLineBass = bass;
    selectedLineIndex = index;
    selectedLineFirst = std::min (first, last);
    selectedLineLast = std::max (first, last);
    repaint();
}

void ScoreComponent::mouseMove (const juce::MouseEvent& e)
{
    auto hit = lineHitAt (e.position);
    if (hit && hit->noteIndex >= 0)
        hit.reset(); // over a note: no ghost
    const bool ghostChanged = hit.has_value() != ghost.has_value()
                              || (hit && (hit->bass != ghost->bass || hit->chord != ghost->chord || hit->tick != ghost->tick || hit->diatonic != ghost->diatonic));
    ghost = hit;
    setMouseCursor (lineHitAt (e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);

    const int bar = ghost ? -1 : barAt (e.position);
    if (bar != hoveredBar || ghostChanged)
    {
        hoveredBar = bar;
        repaint();
    }
}

void ScoreComponent::mouseExit (const juce::MouseEvent&)
{
    hoveredBar = -1;
    ghost.reset();
    repaint();
}

void ScoreComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! drag)
        return;
    const int diatonic = drag->startDiatonic + juce::roundToInt ((drag->startY - e.position.y) / (0.5f * staffSpace));
    if (diatonic == drag->diatonic)
        return;
    drag->diatonic = diatonic;
    repaint();
    if (onLineNotePitch)
        onLineNotePitch (drag->bass, drag->index, midiForDiatonic (diatonic), false);
}

void ScoreComponent::mouseUp (const juce::MouseEvent&)
{
    if (! drag)
        return;
    const auto d = *drag;
    drag.reset();
    repaint();
    if (d.diatonic != d.startDiatonic && onLineNotePitch)
        onLineNotePitch (d.bass, d.index, midiForDiatonic (d.diatonic), true);
}

void ScoreComponent::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    // Melody / bass line staves: write and edit notes.
    if (const auto hit = lineHitAt (e.position))
    {
        ghost.reset();
        if (e.mods.isPopupMenu())
        {
            if (onLineMenuRequested)
                onLineMenuRequested (hit->bass, hit->noteIndex, hit->chord, hit->tick);
            return;
        }
        if (hit->noteIndex >= 0 && e.mods.isShiftDown() && onLineNoteShiftClicked)
        {
            onLineNoteShiftClicked (hit->bass, hit->noteIndex);
            return;
        }
        if (hit->noteIndex >= 0)
        {
            int diatonic = hit->diatonic;
            for (const auto& en : engraved)
                for (const auto& n : hit->bass ? en.bassLineNotes : en.counterNotes)
                    if (n.inputIndex == hit->noteIndex)
                        diatonic = n.note.diatonicIndex();
            drag = LineDrag { hit->bass, hit->noteIndex, diatonic, diatonic, e.position.y };
            if (onLineNoteClicked)
                onLineNoteClicked (hit->bass, hit->noteIndex);
        }
        else if (onLineNoteAdded)
        {
            onLineNoteAdded (hit->bass, hit->chord, hit->tick, midiForDiatonic (hit->diatonic));
        }
        return;
    }

    selectedBar = barAt (e.position);
    repaint();
    if (selectedBar < 0)
        return;
    if (e.mods.isPopupMenu())
    {
        if (onChordMenuRequested)
            onChordMenuRequested (selectedBar);
    }
    else if (onChordClicked)
    {
        onChordClicked (selectedBar);
    }
}

bool ScoreComponent::keyPressed (const juce::KeyPress& key)
{
    if (selectedLineIndex >= 0 && onLineNoteKey && onLineNoteKey (selectedLineBass, selectedLineIndex, key))
        return true;

    if (! juce::isPositiveAndBelow (selectedBar, static_cast<int> (engraved.size())))
        return false;

    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        if (onDeleteRequested)
            onDeleteRequested (selectedBar);
        return true;
    }

    const auto c = key.getTextCharacter();
    if ((c >= '1' && c <= '4') || c == '8')
    {
        if (onBeatsRequested)
            onBeatsRequested (selectedBar, static_cast<int> (c - '0'));
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------

void ScoreComponent::drawStaffLines (juce::Graphics& g, const Metrics& m, float top, int numLines, float gap) const
{
    g.setColour (colours::lines);
    const float thickness = juce::jmax (1.0f, 0.13f * m.sp);
    for (int i = 0; i < numLines; ++i)
        g.fillRect (juce::Rectangle<float> (m.staffLeft, top + static_cast<float> (i) * gap - thickness * 0.5f,
                                            m.right - m.staffLeft, thickness));
}

void ScoreComponent::drawKeySignature (juce::Graphics& g, const Metrics& m, float staffBottom, int stepOffset) const
{
    const auto sig = input.key.signature();
    const bool sharps = sig.fifths() > 0;
    const auto glyph = sharps ? smufl::accidentalSharp : smufl::accidentalFlat;

    g.setColour (colours::ink);
    float x = m.keySigX;
    for (std::size_t i = 0; i < sig.accidentalLetters().size(); ++i)
    {
        const int step = (sharps ? kSharpSteps[i] : kFlatSteps[i]) + stepOffset;
        SmuflFont::instance().draw (g, glyph, x, staffBottom - static_cast<float> (step) * m.sp * 0.5f, m.sp);
        x += 1.1f * m.sp;
    }
}

void ScoreComponent::drawTimeSignature (juce::Graphics& g, const Metrics& m, float staffBottom) const
{
    // Numerator on the upper half of the staff, denominator on the lower half, centred on each other.
    const auto meter = meterOf (input);
    const float digitWidth = smufl::advanceOf (smufl::timeSig0) * m.sp;
    const auto num = juce::String (meter.numerator), den = juce::String (meter.denominator);
    const float width = static_cast<float> (juce::jmax (num.length(), den.length())) * digitWidth;
    for (const auto& [text, y] : { std::pair { num, staffBottom - 3.0f * m.sp }, std::pair { den, staffBottom - 1.0f * m.sp } })
    {
        float x = m.timeSigX + 0.5f * (width - static_cast<float> (text.length()) * digitWidth);
        for (const auto c : text)
        {
            SmuflFont::instance().draw (g, static_cast<juce::juce_wchar> (smufl::timeSig0 + (c - '0')), x, y, m.sp);
            x += digitWidth;
        }
    }
}

void ScoreComponent::drawTie (juce::Graphics& g, const Metrics& m, float x0, float x1, float y, bool up, juce::Colour ink) const
{
    if (x1 - x0 < 0.6f * m.sp)
        return;
    // A thin crescent: two curves, thicker in the middle.
    const float dir = up ? -1.0f : 1.0f;
    const float y0 = y + dir * 0.55f * m.sp;
    const float rise = dir * juce::jlimit (0.5f * m.sp, 1.1f * m.sp, 0.12f * (x1 - x0));
    const float thickness = juce::jmax (0.8f, 0.14f * m.sp);
    juce::Path tie;
    tie.startNewSubPath (x0, y0);
    tie.cubicTo (x0 + 0.25f * (x1 - x0), y0 + rise, x1 - 0.25f * (x1 - x0), y0 + rise, x1, y0);
    tie.cubicTo (x1 - 0.25f * (x1 - x0), y0 + rise + dir * thickness, x0 + 0.25f * (x1 - x0), y0 + rise + dir * thickness, x0, y0);
    tie.closeSubPath();
    g.setColour (ink);
    g.fillPath (tie);
    g.strokePath (tie, juce::PathStrokeType (0.6f));
}

void ScoreComponent::drawChordStaff (juce::Graphics& g, const Metrics& m, const EngravedChord& e, float staffBottom, int bottomLineIndex,
                                     const std::vector<theory::SpelledNote>& notes, juce::Colour ink) const
{
    if (notes.empty())
        return;
    // Every value the chord is written with, tied to the next one (accidentals on the first only).
    int offset = 0;
    for (std::size_t k = 0; k < e.pieces.size(); ++k)
    {
        const auto& piece = e.pieces[k];
        const float x = lineTickX (m, e, offset);
        drawNotes (g, m, x, staffBottom, bottomLineIndex, notes, piece, ink, k == 0);
        offset += piece.ticks;
        if (k + 1 < e.pieces.size())
        {
            const float headWidth = smufl::advanceOf (noteheadFor (piece)) * m.sp;
            const float nextX = lineTickX (m, e, offset);
            for (const auto& n : notes)
            {
                const int step = n.diatonicIndex() - bottomLineIndex;
                drawTie (g, m, x + headWidth + 0.15f * m.sp, nextX - 0.15f * m.sp, staffBottom - static_cast<float> (step) * 0.5f * m.sp, step > 4, ink);
            }
        }
    }
}

void ScoreComponent::drawGesture (juce::Graphics& g, const Metrics& m, theory::ChordGesture gesture, float x, const std::vector<theory::SpelledNote>& trebleNotes,
                                  const std::vector<theory::SpelledNote>& bassNotes, const theory::NoteValue& value, float trebleBottom, float bassBottom,
                                  juce::Colour ink, std::optional<bool> forcedStem) const
{
    if (gesture == theory::ChordGesture::together || (trebleNotes.empty() && bassNotes.empty()))
        return;

    const auto yOf = [&m] (const theory::SpelledNote& n, float staffBottom, int bottomLineIndex)
    { return staffBottom - static_cast<float> (n.diatonicIndex() - bottomLineIndex) * 0.5f * m.sp; };
    g.setColour (ink);

    if (gesture == theory::ChordGesture::rolled)
    {
        // One wavy line for the two staves, left of the accidentals.
        const float top = trebleNotes.empty() ? yOf (bassNotes.back(), bassBottom, kBassBottomLine) : yOf (trebleNotes.back(), trebleBottom, kTrebleBottomLine);
        const float bottom = bassNotes.empty() ? yOf (trebleNotes.front(), trebleBottom, kTrebleBottomLine) : yOf (bassNotes.front(), bassBottom, kBassBottomLine);
        const auto sig = input.key.signature();
        bool accidentals = false, seconds = false;
        for (const auto* notes : { &trebleNotes, &bassNotes })
            for (std::size_t i = 0; i < notes->size(); ++i)
            {
                accidentals = accidentals || (*notes)[i].pitch.alter != sig.alterationOf ((*notes)[i].pitch.letter);
                seconds = seconds || (i > 0 && (*notes)[i].diatonicIndex() - (*notes)[i - 1].diatonicIndex() == 1);
            }
        const float left = x - (accidentals ? 2.0f : 0.8f) * m.sp - (seconds ? 1.1f : 0.0f) * m.sp;
        juce::Path wave;
        const float step = 0.5f * m.sp;
        wave.startNewSubPath (left, bottom + 0.5f * m.sp);
        int k = 0;
        for (float y = bottom + 0.5f * m.sp; y > top - 0.5f * m.sp; y -= step, ++k)
            wave.quadraticTo (left + (k % 2 == 0 ? 0.5f : -0.5f) * m.sp, y - 0.5f * step, left, y - step);
        g.strokePath (wave, juce::PathStrokeType (juce::jmax (1.2f, 0.18f * m.sp), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }

    // Tremolo: three beams across the stem, or over the head of a note that has none.
    const float headWidth = smufl::advanceOf (noteheadFor (value)) * m.sp;
    for (const auto& [notes, staffBottom, bottomLine] : { std::tuple { &trebleNotes, trebleBottom, kTrebleBottomLine }, std::tuple { &bassNotes, bassBottom, kBassBottomLine } })
    {
        if (notes->empty())
            continue;
        const int lowest = notes->front().diatonicIndex() - bottomLine, highest = notes->back().diatonicIndex() - bottomLine;
        const bool stemUp = forcedStem.value_or (stemGoesUp (lowest, highest)); // as drawNotes
        const float middle = stemUp ? yOf (notes->back(), staffBottom, bottomLine) - 1.9f * m.sp : yOf (notes->front(), staffBottom, bottomLine) + 1.9f * m.sp;
        const float centre = ! hasStem (value) ? x + 0.5f * headWidth : stemUp ? x + headWidth : x;
        for (int i = -1; i <= 1; ++i)
        {
            const float y = middle + static_cast<float> (i) * 0.6f * m.sp;
            g.drawLine (centre - 0.65f * m.sp, y + 0.22f * m.sp, centre + 0.65f * m.sp, y - 0.22f * m.sp, juce::jmax (1.5f, 0.32f * m.sp));
        }
    }
}

void ScoreComponent::drawPlayedStaff (juce::Graphics& g, const Metrics& m, const EngravedStaff& staff, float staffBottom, int bottomLineIndex, juce::Colour ink) const
{
    using Stem = theory::StaffSymbol::Stem;
    auto& font = SmuflFont::instance();
    const auto& symbols = staff.symbols;
    const auto stepOf = [bottomLineIndex] (const theory::SpelledNote& n) { return n.diatonicIndex() - bottomLineIndex; };
    const auto yOf = [&] (int step) { return staffBottom - static_cast<float> (step) * 0.5f * m.sp; };
    const auto xOf = [&] (const EngravedSymbol& s)
    { return tickX (m, s.symbol.start) + (s.shifted ? smufl::advanceOf (noteheadFor (s.symbol.value)) * m.sp : 0.0f); };
    const auto stemUpOf = [&] (const EngravedSymbol& s)
    { return s.symbol.stem == Stem::free ? stemGoesUp (stepOf (s.notes.front()), stepOf (s.notes.back())) : s.symbol.stem == Stem::up; };
    const float headWidth = smufl::advanceOf (smufl::noteheadBlack) * m.sp;
    const float stemWidth = juce::jmax (1.0f, 0.12f * m.sp);

    std::vector<bool> up (symbols.size());
    std::vector<std::optional<float>> stemEnds (symbols.size());
    for (std::size_t i = 0; i < symbols.size(); ++i)
        up[i] = stemUpOf (symbols[i]);

    // Beams: a line that leaves every stem long enough.
    for (std::size_t i = 0; i < symbols.size();)
    {
        std::size_t j = i + 1;
        while (symbols[i].symbol.beam >= 0 && j < symbols.size() && symbols[j].symbol.beam == symbols[i].symbol.beam)
            ++j;
        if (j - i < 2)
        {
            i = j;
            continue;
        }

        bool isUp = symbols[i].symbol.stem == Stem::up;
        bool sixteenths = false;
        int lowest = std::numeric_limits<int>::max(), highest = std::numeric_limits<int>::min();
        for (std::size_t k = i; k < j; ++k)
        {
            lowest = juce::jmin (lowest, stepOf (symbols[k].notes.front()));
            highest = juce::jmax (highest, stepOf (symbols[k].notes.back()));
            sixteenths = sixteenths || flagsOf (symbols[k].symbol.value) > 1;
        }
        if (symbols[i].symbol.stem == Stem::free)
            isUp = stemGoesUp (lowest, highest);

        const float away = isUp ? -1.0f : 1.0f; // from the heads to the beam
        const auto stemX = [&] (std::size_t k) { return xOf (symbols[k]) + (isUp ? headWidth - stemWidth : 0.0f); };
        const auto outer = [&] (std::size_t k) { return yOf (stepOf (isUp ? symbols[k].notes.back() : symbols[k].notes.front())); };
        const float x0 = stemX (i), x1 = stemX (j - 1);
        const float slope = juce::jlimit (-m.sp, m.sp, 0.5f * (outer (j - 1) - outer (i))) / juce::jmax (1.0f, x1 - x0);
        const float length = (sixteenths ? 3.4f : 3.0f) * m.sp;
        float base = outer (i) + away * length;
        for (std::size_t k = i; k < j; ++k)
        {
            const float wanted = outer (k) + away * length - slope * (stemX (k) - x0);
            base = isUp ? juce::jmin (base, wanted) : juce::jmax (base, wanted);
        }
        const auto beamY = [&] (float x) { return base + slope * (x - x0); };
        const auto drawBeam = [&] (float from, float to, int level)
        {
            const float inwards = -away * m.sp;
            const float near = static_cast<float> (level) * 0.75f * inwards, far = near + 0.5f * inwards;
            juce::Path beam;
            beam.addQuadrilateral (from, beamY (from) + near, to, beamY (to) + near, to, beamY (to) + far, from, beamY (from) + far);
            g.fillPath (beam);
        };
        g.setColour (ink);
        drawBeam (x0, x1 + stemWidth, 0);
        for (std::size_t k = i; k < j; ++k)
        {
            up[k] = isUp;
            stemEnds[k] = beamY (stemX (k));
            if (flagsOf (symbols[k].symbol.value) < 2)
                continue;
            const bool next = k + 1 < j && flagsOf (symbols[k + 1].symbol.value) > 1;
            const bool previous = k > i && flagsOf (symbols[k - 1].symbol.value) > 1;
            if (next)
                drawBeam (stemX (k), stemX (k + 1) + stemWidth, 1);
            else if (! previous)
                drawBeam (k > i ? stemX (k) - m.sp : stemX (k), k > i ? stemX (k) + stemWidth : stemX (k) + m.sp, 1); // alone: a stub towards its neighbour
        }
        i = j;
    }

    // Notes and ties.
    for (std::size_t i = 0; i < symbols.size(); ++i)
    {
        const auto& s = symbols[i];
        const float x = xOf (s);
        NoteStyle style;
        style.accidentals = &s.accidentals;
        style.stemUp = up[i];
        style.stemEnd = stemEnds[i];
        drawNotes (g, m, x, staffBottom, bottomLineIndex, s.notes, s.symbol.value, ink, true, &style);
        if (s.symbol.tied && i + 1 < symbols.size())
            for (const auto& n : s.notes)
            {
                const bool above = s.symbol.stem == Stem::free ? stepOf (n) > 4 : s.symbol.stem == Stem::up;
                drawTie (g, m, x + smufl::advanceOf (noteheadFor (s.symbol.value)) * m.sp + 0.15f * m.sp, xOf (symbols[i + 1]) - 0.15f * m.sp, yOf (stepOf (n)), above, ink);
            }
    }

    // Triplets: a "3" by the beam or the stems of each group (2 plain values long).
    g.setColour (ink.withMultipliedAlpha (0.9f));
    for (std::size_t i = 0; i < symbols.size();)
    {
        const auto& first = symbols[i].symbol;
        if (! first.value.triplet)
        {
            ++i;
            continue;
        }
        const bool isUp = up[i];
        float edge = isUp ? std::numeric_limits<float>::max() : std::numeric_limits<float>::lowest();
        std::size_t j = i;
        while (j < symbols.size() && symbols[j].symbol.value.triplet && symbols[j].symbol.voice == first.voice && symbols[j].symbol.start < first.start + 2 * first.value.base
               && (j == i || symbols[j].symbol.start == symbols[j - 1].symbol.start + symbols[j - 1].symbol.value.ticks))
        {
            const float end = stemEnds[j].value_or (isUp ? yOf (stepOf (symbols[j].notes.back())) - 3.5f * m.sp : yOf (stepOf (symbols[j].notes.front())) + 3.5f * m.sp);
            edge = isUp ? juce::jmin (edge, end) : juce::jmax (edge, end);
            ++j;
        }
        const float middle = 0.5f * (xOf (symbols[i]) + xOf (symbols[j - 1]) + headWidth);
        const float width = smufl::advanceOf (smufl::tuplet3) * m.sp * 0.8f;
        font.draw (g, smufl::tuplet3, middle - 0.5f * width, isUp ? edge - 0.4f * m.sp : edge + 1.5f * m.sp, m.sp * 0.8f);
        i = j;
    }

    // Rests
    g.setColour (ink.withMultipliedAlpha (0.75f));
    const int bar = meterOf (input).barTicks();
    for (const auto& r : staff.rests)
    {
        const bool wholeBar = r.value.ticks == bar && r.start % bar == 0;
        const auto glyph = wholeBar ? smufl::restWhole : restFor (r.value);
        const float x = tickX (m, r.start);
        font.draw (g, glyph, x, staffBottom - (glyph == smufl::restWhole || glyph == smufl::restDoubleWhole ? 3.0f : 2.0f) * m.sp, m.sp);
        if (! wholeBar && r.value.dots > 0)
            font.draw (g, smufl::augmentationDot, x + smufl::advanceOf (glyph) * m.sp + 0.3f * m.sp, staffBottom - 2.5f * m.sp, m.sp);
    }
}

void ScoreComponent::drawPlayedGestures (juce::Graphics& g, const Metrics& m, float trebleBottom, float bassBottom, juce::Colour ink) const
{
    using theory::ChordGesture;
    using Stem = theory::StaffSymbol::Stem;
    struct Roll { std::vector<theory::SpelledNote> notes[2]; };
    std::map<int, Roll> rolls; // a roll crosses the two staves
    for (std::size_t staff = 0; staff < 2; ++staff)
        for (const auto& s : (*played)[staff].symbols)
        {
            if (s.symbol.gesture == ChordGesture::rolled && s.symbol.start == s.symbol.onset)
            {
                auto& notes = rolls[s.symbol.start].notes[staff];
                notes.insert (notes.end(), s.notes.begin(), s.notes.end());
            }
            else if (s.symbol.gesture == ChordGesture::tremolo)
            {
                const std::vector<theory::SpelledNote> none;
                drawGesture (g, m, ChordGesture::tremolo, tickX (m, s.symbol.start), staff == 0 ? s.notes : none, staff == 1 ? s.notes : none, s.symbol.value,
                             trebleBottom, bassBottom, ink, s.symbol.stem == Stem::free ? std::nullopt : std::optional (s.symbol.stem == Stem::up));
            }
        }
    for (auto& [tick, roll] : rolls)
    {
        for (auto& notes : roll.notes)
            std::sort (notes.begin(), notes.end(), [] (const auto& a, const auto& b) { return a.diatonicIndex() < b.diatonicIndex(); });
        if (roll.notes[0].size() + roll.notes[1].size() > 1) // a note alone has nothing to roll
            drawGesture (g, m, ChordGesture::rolled, tickX (m, tick), roll.notes[0], roll.notes[1], {}, trebleBottom, bassBottom, ink);
    }
}

void ScoreComponent::drawNotes (juce::Graphics& g, const Metrics& m, float x, float staffBottom, int bottomLineIndex,
                                const std::vector<theory::SpelledNote>& notes, const theory::NoteValue& value, juce::Colour ink,
                                bool accidentals, const NoteStyle* givenStyle) const
{
    const auto style = givenStyle != nullptr ? *givenStyle : NoteStyle {};
    if (notes.empty())
        return;

    auto& font = SmuflFont::instance();
    const auto head = noteheadFor (value);
    const float headWidth = smufl::advanceOf (head) * m.sp;
    const auto sig = input.key.signature();

    struct Placed { int step; int alter; bool showAccidental; float headX; bool shifted; };
    std::vector<Placed> placed;
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        const bool shown = style.accidentals != nullptr ? i < style.accidentals->size() && (*style.accidentals)[i]
                                                        : n.pitch.alter != sig.alterationOf (n.pitch.letter);
        placed.push_back ({ n.diatonicIndex() - bottomLineIndex, n.pitch.alter, accidentals && shown, x, false });
    }

    // Stem away from the note farthest from the middle line (step 4).
    const bool stem = hasStem (value);
    const int numFlags = style.stemEnd ? 0 : flagsOf (value);
    const int lowest = placed.front().step, highest = placed.back().step;
    const bool stemUp = style.stemUp.value_or (stemGoesUp (lowest, highest));

    // Seconds can't share a column: with the stem up (or no stem) the upper note moves to the
    // right of the stem, with the stem down the lower note moves to its left.
    if (stem && ! stemUp)
    {
        for (std::size_t i = placed.size() - 1; i-- > 0;)
            if (placed[i + 1].step - placed[i].step == 1 && ! placed[i + 1].shifted)
            {
                placed[i].headX = x - headWidth;
                placed[i].shifted = true;
            }
    }
    else
    {
        for (std::size_t i = 1; i < placed.size(); ++i)
            if (placed[i].step - placed[i - 1].step == 1 && ! placed[i - 1].shifted)
            {
                placed[i].headX = x + headWidth;
                placed[i].shifted = true;
            }
    }

    auto yOf = [&] (int step) { return staffBottom - static_cast<float> (step) * m.sp * 0.5f; };

    // Ledger lines
    g.setColour (colours::lines);
    const float ledgerThickness = juce::jmax (1.0f, 0.16f * m.sp);
    for (const auto& p : placed)
    {
        const float x0 = p.headX - 0.4f * m.sp;
        const float x1 = p.headX + headWidth + 0.4f * m.sp;
        for (int s = -2; s >= p.step; s -= 2)
            g.fillRect (juce::Rectangle<float> (x0, yOf (s) - ledgerThickness * 0.5f, x1 - x0, ledgerThickness));
        for (int s = 10; s <= p.step; s += 2)
            g.fillRect (juce::Rectangle<float> (x0, yOf (s) - ledgerThickness * 0.5f, x1 - x0, ledgerThickness));
    }

    // Noteheads
    g.setColour (ink);
    for (const auto& p : placed)
        font.draw (g, head, p.headX, yOf (p.step), m.sp);

    // Stem: from the far note to an octave (3.5 spaces) past the other end, at least to the middle line.
    if (stem)
    {
        const float thickness = juce::jmax (1.0f, 0.12f * m.sp);
        if (stemUp)
        {
            const float sx = x + headWidth - thickness;
            const float y0 = yOf (lowest) - 0.17f * m.sp;
            const float y1 = style.stemEnd.value_or (juce::jmin (yOf (highest) - 3.5f * m.sp, yOf (4)));
            const float top = numFlags > 1 ? y1 - 0.75f * m.sp : y1;
            g.fillRect (juce::Rectangle<float> (sx, top, thickness, y0 - top));
            if (numFlags > 0)
                font.draw (g, numFlags > 1 ? smufl::flag16thUp : smufl::flag8thUp, sx, top, m.sp);
        }
        else
        {
            const float y0 = yOf (highest) + 0.17f * m.sp;
            const float y1 = style.stemEnd.value_or (juce::jmax (yOf (lowest) + 3.5f * m.sp, yOf (4)));
            const float bottom = numFlags > 1 ? y1 + 0.75f * m.sp : y1;
            g.fillRect (juce::Rectangle<float> (x, y0, thickness, bottom - y0));
            if (numFlags > 0)
                font.draw (g, numFlags > 1 ? smufl::flag16thDown : smufl::flag8thDown, x, bottom, m.sp);
        }
    }

    // Augmentation dots, right of the rightmost head, in the space (a note on a line dots the space above).
    if (value.dots > 0)
    {
        float rightmost = x + headWidth;
        for (const auto& p : placed)
            rightmost = juce::jmax (rightmost, p.headX + headWidth);
        const float dx = rightmost + 0.35f * m.sp;
        int lastDotStep = std::numeric_limits<int>::min();
        for (const auto& p : placed)
        {
            const int dotStep = p.step % 2 == 0 ? p.step + 1 : p.step;
            if (dotStep == lastDotStep)
                continue;
            lastDotStep = dotStep;
            font.draw (g, smufl::augmentationDot, dx, yOf (dotStep), m.sp);
        }
    }

    // Accidentals, stacked in columns from the top so that they never collide.
    float leftmost = x;
    for (const auto& p : placed)
        leftmost = juce::jmin (leftmost, p.headX);

    std::vector<std::pair<int, int>> columns; // (column, step)
    for (auto it = placed.rbegin(); it != placed.rend(); ++it)
    {
        if (! it->showAccidental)
            continue;

        int column = 0;
        for (bool clash = true; clash; )
        {
            clash = false;
            for (const auto& [c, s] : columns)
                if (c == column && std::abs (s - it->step) < 6)
                {
                    clash = true;
                    ++column;
                    break;
                }
        }
        columns.emplace_back (column, it->step);

        const auto glyph = smufl::accidentalFor (it->alter);
        const float ax = leftmost - 0.25f * m.sp - static_cast<float> (column + 1) * 1.25f * m.sp
                         - (glyph == smufl::accidentalDoubleFlat ? 0.6f * m.sp : 0.0f);
        font.draw (g, glyph, ax, yOf (it->step), m.sp);
    }
}

void ScoreComponent::drawTablature (juce::Graphics& g, const Metrics& m) const
{
    const int numStrings = fretboard.numStrings();
    const float tabBottom = m.tabTop + static_cast<float> (numStrings - 1) * m.tabLineGap;

    drawStaffLines (g, m, m.tabTop, numStrings, m.tabLineGap);

    // Clef: the SMuFL glyph for 6 strings, plain letters otherwise.
    g.setColour (colours::ink);
    if (numStrings == 6)
    {
        SmuflFont::instance().draw (g, smufl::tabClef6String, m.clefX + 0.4f * m.sp, (m.tabTop + tabBottom) * 0.5f, m.sp);
    }
    else
    {
        g.setFont (juce::FontOptions (1.3f * m.sp, juce::Font::bold));
        const auto box = juce::Rectangle<float> (m.clefX, m.tabTop, 2.0f * m.sp, tabBottom - m.tabTop);
        g.drawFittedText ("T\nA\nB", box.toNearestInt(), juce::Justification::centred, 3);
    }

    // Bar lines
    g.setColour (colours::lines);
    const float barThickness = juce::jmax (1.0f, 0.16f * m.sp);
    g.fillRect (juce::Rectangle<float> (m.staffLeft, m.tabTop, barThickness, tabBottom - m.tabTop));
    for (const auto& e : engraved)
    {
        if (! e.barLineAfter)
            continue;
        const float bx = m.slotX (e) + m.slotWidth (e);
        g.fillRect (juce::Rectangle<float> (bx - barThickness, m.tabTop, barThickness, tabBottom - m.tabTop));
    }

    // Fret numbers
    g.setFont (juce::FontOptions (1.35f * m.sp, juce::Font::bold));
    const float headCentre = 4.0f * m.sp + smufl::advanceOf (smufl::noteheadWhole) * m.sp * 0.5f;

    for (std::size_t i = 0; i < engraved.size(); ++i)
    {
        const float cx = m.slotX (engraved[i]) + headCentre;
        const auto& shape = engraved[i].shape;

        if (! shape)
        {
            g.setColour (colours::secondary);
            g.drawText ("?", juce::Rectangle<float> (cx - m.sp, (m.tabTop + tabBottom) * 0.5f - m.sp, 2.0f * m.sp, 2.0f * m.sp),
                        juce::Justification::centred);
            continue;
        }

        for (int s = 0; s < numStrings && s < static_cast<int> (shape->voicing.frets.size()); ++s)
        {
            const int fret = shape->voicing.frets[static_cast<std::size_t> (s)];
            if (fret < 0)
                continue;

            const float y = tabBottom - static_cast<float> (s) * m.tabLineGap;
            const auto text = juce::String (fret);
            const float w = (text.length() > 1 ? 1.7f : 1.1f) * m.sp;
            const auto box = juce::Rectangle<float> (cx - w * 0.5f, y - 0.7f * m.sp, w, 1.4f * m.sp);

            g.setColour (colours::background);
            g.fillRect (box);
            g.setColour (colours::ink);
            g.drawText (text, box, juce::Justification::centred, false);
        }
    }
}

void ScoreComponent::drawBrackets (juce::Graphics& g, const Metrics& m) const
{
    const float thin = juce::jmax (1.0f, 0.12f * m.sp);
    for (std::size_t i = 0; i < input.brackets.size(); ++i)
    {
        const auto& b = input.brackets[i];
        if (b.first < 0 || b.last < b.first || b.last >= static_cast<int> (engraved.size()))
            continue;

        const auto& first = engraved[static_cast<std::size_t> (b.first)];
        const auto& last = engraved[static_cast<std::size_t> (b.last)];
        const float x1 = m.slotX (first) + 1.2f * m.sp;
        const float x2 = m.slotX (last) + m.slotWidth (last) - 1.2f * m.sp;
        const float y = m.bracketTop + static_cast<float> (bracketRows[i]) * m.bracketRowHeight + 0.5f * m.sp;

        // ⌴-shaped: ticks up towards the numerals, label underneath.
        g.setColour (colours::secondary.withAlpha (0.8f));
        g.fillRect (juce::Rectangle<float> (x1, y, x2 - x1, thin));
        g.fillRect (juce::Rectangle<float> (x1, y - 0.5f * m.sp, thin, 0.5f * m.sp + thin));
        g.fillRect (juce::Rectangle<float> (x2 - thin, y - 0.5f * m.sp, thin, 0.5f * m.sp + thin));

        g.setColour (colours::ink.withAlpha (0.85f));
        g.setFont (juce::FontOptions (1.15f * m.sp));
        g.drawFittedText (juce::String::fromUTF8 (b.label.c_str()),
                          juce::Rectangle<float> (x1, y + 0.2f * m.sp, x2 - x1, 1.4f * m.sp).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }
}

void ScoreComponent::drawSectionBarLines (juce::Graphics& g, const Metrics& m) const
{
    if (input.sections.empty())
        return;

    const float thin = juce::jmax (1.0f, 0.16f * m.sp);
    const float thick = 0.5f * m.sp;
    const float barTop = m.counterTop, barHeight = m.systemBottom - barTop;
    const int size = static_cast<int> (engraved.size());

    // The two dots of a repeat sign, in the middle spaces of every staff.
    std::vector<float> staffTops { m.trebleTop, m.bassTop };
    if (m.hasCounter)
        staffTops.push_back (m.counterTop);
    if (m.hasBassLine)
        staffTops.push_back (m.bassLineTop);
    const auto dots = [&] (float x)
    {
        const float r = 0.25f * m.sp;
        for (const float top : staffTops)
            for (const float y : { top + 1.5f * m.sp, top + 2.5f * m.sp })
                g.fillEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
    };

    g.setColour (colours::lines);
    for (std::size_t i = 0; i < input.sections.size(); ++i)
    {
        const auto& s = input.sections[i];
        if (s.first < 0 || s.last < s.first || s.last >= size)
            continue;
        const auto& first = engraved[static_cast<std::size_t> (s.first)];
        const auto& last = engraved[static_cast<std::size_t> (s.last)];
        const float start = m.slotX (first);
        const float end = m.slotX (last) + m.slotWidth (last);
        const bool previousRepeated = i > 0 && input.sections[i - 1].repeats > 1 && input.sections[i - 1].last == s.first - 1;

        if (s.repeats > 1)
        {
            // Start repeat: thick, thin, dots (after the bar line of the bar before).
            g.fillRect (juce::Rectangle<float> (start + 0.15f * m.sp, barTop, thick, barHeight));
            g.fillRect (juce::Rectangle<float> (start + 0.95f * m.sp, barTop, thin, barHeight));
            dots (start + 1.55f * m.sp);
            // End repeat: dots, thin, thick.
            g.fillRect (juce::Rectangle<float> (end - thick, barTop, thick, barHeight));
            g.fillRect (juce::Rectangle<float> (end - 0.9f * m.sp - thin, barTop, thin, barHeight));
            dots (end - 1.5f * m.sp);
        }
        else if (s.first > 0 && ! previousRepeated)
        {
            // Double bar line between two sections.
            g.fillRect (juce::Rectangle<float> (start - thin, barTop, thin, barHeight));
            g.fillRect (juce::Rectangle<float> (start - 0.55f * m.sp - thin, barTop, thin, barHeight));
        }
    }
}

void ScoreComponent::drawForm (juce::Graphics& g, const Metrics& m) const
{
    const int size = static_cast<int> (engraved.size());
    const float thin = juce::jmax (1.0f, 0.12f * m.sp);

    for (const auto& s : input.sections)
    {
        if (s.first < 0 || s.last < s.first || s.last >= size)
            continue;
        const auto& first = engraved[static_cast<std::size_t> (s.first)];
        const auto& last = engraved[static_cast<std::size_t> (s.last)];
        const float x1 = m.slotX (first) + 0.3f * m.sp;
        const float x2 = m.slotX (last) + m.slotWidth (last) - 0.3f * m.sp;
        const auto colour = s.colour != 0 ? juce::Colour (s.colour) : colours::accent;

        auto label = juce::String::fromUTF8 (s.label.c_str());
        if (s.repeats > 1)
            label << juce::String::fromUTF8 (" \xc3\x97") << s.repeats;
        const juce::Font font (juce::FontOptions (1.5f * m.sp, juce::Font::bold));
        const float boxWidth = juce::jmin (x2 - x1, juce::GlyphArrangement::getStringWidth (font, label) + 1.2f * m.sp);
        const juce::Rectangle<float> box (x1, m.sectionTop, boxWidth, 2.0f * m.sp);

        // Line over the whole section, from the mark to its last chord.
        g.setColour (colour.withAlpha (0.55f));
        g.fillRect (juce::Rectangle<float> (box.getRight(), box.getCentreY() - thin * 0.5f, juce::jmax (0.0f, x2 - box.getRight()), thin));
        g.fillRect (juce::Rectangle<float> (x2 - thin, box.getCentreY(), thin, 0.7f * m.sp));

        g.setColour (colour.withAlpha (0.25f));
        g.fillRoundedRectangle (box, 0.35f * m.sp);
        g.setColour (colour);
        g.drawRoundedRectangle (box, 0.35f * m.sp, thin);
        g.setFont (font);
        g.drawFittedText (label, box.toNearestInt(), juce::Justification::centred, 1, 0.5f);
    }

    for (const auto& p : input.phrases)
    {
        if (p.first < 0 || p.last < p.first || p.last >= size)
            continue;
        const auto& first = engraved[static_cast<std::size_t> (p.first)];
        const auto& last = engraved[static_cast<std::size_t> (p.last)];
        const float x1 = m.slotX (first) + 0.6f * m.sp;
        const float x2 = m.slotX (last) + m.slotWidth (last) - 0.6f * m.sp;
        const float y = m.phraseTop + 1.7f * m.sp;
        const auto colour = p.regular ? colours::secondary : colours::warning;

        // ⌐¬-shaped: ticks down towards the chord symbols, label above.
        g.setColour (colour.withAlpha (0.8f));
        g.fillRect (juce::Rectangle<float> (x1, y, x2 - x1, thin));
        g.fillRect (juce::Rectangle<float> (x1, y, thin, 0.5f * m.sp));
        g.fillRect (juce::Rectangle<float> (x2 - thin, y, thin, 0.5f * m.sp));

        g.setColour (colour);
        g.setFont (juce::FontOptions (1.1f * m.sp));
        g.drawFittedText (juce::String::fromUTF8 (p.label.c_str()),
                          juce::Rectangle<float> (x1, y - 1.45f * m.sp, x2 - x1, 1.3f * m.sp).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }
}

float ScoreComponent::lineTickX (const Metrics& m, const EngravedChord& e, int tick) const
{
    // Beat 0 lines up with the chord; the other notes share the rest of the slot.
    const float firstX = m.slotX (e) + 4.0f * m.sp;
    const float perTick = (m.slotWidth (e) - 6.0f * m.sp) / static_cast<float> (e.ticks);
    return firstX + static_cast<float> (tick) * perTick;
}

void ScoreComponent::drawLine (juce::Graphics& g, const Metrics& m, const EngravedChord& e, bool counter) const
{
    const auto& notes = counter ? e.counterNotes : e.bassLineNotes;
    const float staffBottom = (counter ? m.counterTop : m.bassLineTop) + 4.0f * m.sp;
    const int bottomLine = counter ? kTrebleBottomLine : kBassBottomLine;
    const auto ink = counter ? colours::counterInk : colours::bassInk;

    for (const auto& n : notes)
    {
        auto note = n.note;
        const bool dragged = drag && drag->bass == ! counter && drag->index == n.inputIndex;
        if (dragged)
            note = theory::SpelledNote::fromMidi (midiForDiatonic (drag->diatonic),
                                                 theory::SpelledPitchClass::withLetter (theory::letterAt (drag->diatonic),
                                                                                         theory::PitchClass::fromMidi (midiForDiatonic (drag->diatonic))));
        const float x = lineTickX (m, e, n.start);
        const bool selected = selectedLineBass == ! counter && selectedLineIndex >= 0
                              && n.inputIndex >= selectedLineFirst && n.inputIndex <= selectedLineLast;
        const float y = staffBottom - static_cast<float> (note.diatonicIndex() - bottomLine) * 0.5f * m.sp;
        if (selected)
        {
            // A soft halo behind the selected note.
            const float w = smufl::advanceOf (noteheadFor (firstValue (n.pieces))) * m.sp;
            g.setColour (colours::accent.withAlpha (0.42f));
            g.fillEllipse (juce::Rectangle<float> (w + 1.1f * m.sp, 1.9f * m.sp).withCentre ({ x + 0.5f * w, y }));
        }
        const float alpha = reductionAlpha ({ counter ? NoteRef::Part::melody : NoteRef::Part::bassLine, 0, n.inputIndex });
        const auto colour = (selected ? ink.brighter (0.4f) : ink).withMultipliedAlpha (alpha);

        // The values it is written with (cut at the bar lines), tied.
        int offset = n.start;
        for (std::size_t k = 0; k < n.pieces.size(); ++k)
        {
            const float px = lineTickX (m, e, offset);
            drawNotes (g, m, px, staffBottom, bottomLine, { note }, n.pieces[k], colour, k == 0);
            offset += n.pieces[k].ticks;
            if (k + 1 < n.pieces.size())
                drawTie (g, m, px + smufl::advanceOf (noteheadFor (n.pieces[k])) * m.sp + 0.15f * m.sp, lineTickX (m, e, offset) - 0.15f * m.sp,
                         y, note.diatonicIndex() - bottomLine > 4, colour);
        }
    }
    drawTuplets (g, m, e, counter);
}

void ScoreComponent::drawTuplets (juce::Graphics& g, const Metrics& m, const EngravedChord& e, bool counter) const
{
    // Runs of triplet values in a row, cut into groups of three of the same value (2 plain values long): a "3" over each.
    const auto& notes = counter ? e.counterNotes : e.bassLineNotes;
    const float staffTop = counter ? m.counterTop : m.bassLineTop;
    const float staffBottom = staffTop + 4.0f * m.sp;
    const int bottomLine = counter ? kTrebleBottomLine : kBassBottomLine;
    const auto ink = (counter ? colours::counterInk : colours::bassInk).withAlpha (0.9f);

    struct Piece { int start; theory::NoteValue value; float y; };
    std::vector<Piece> pieces;
    for (const auto& n : notes)
    {
        int at = n.start;
        const float y = staffBottom - static_cast<float> (n.note.diatonicIndex() - bottomLine) * 0.5f * m.sp;
        for (const auto& p : n.pieces)
        {
            pieces.push_back ({ at, p, y });
            at += p.ticks;
        }
    }

    for (std::size_t i = 0; i < pieces.size();)
    {
        if (! pieces[i].value.triplet)
        {
            ++i;
            continue;
        }
        // A group: from this triplet value, as long as two of its plain values (or until the run stops).
        const int groupEnd = pieces[i].start + 2 * pieces[i].value.base;
        std::size_t j = i;
        float highest = pieces[i].y, lowest = pieces[i].y;
        while (j < pieces.size() && pieces[j].value.triplet && pieces[j].start < groupEnd
               && (j == i || pieces[j].start == pieces[j - 1].start + pieces[j - 1].value.ticks))
        {
            highest = juce::jmin (highest, pieces[j].y);
            lowest = juce::jmax (lowest, pieces[j].y);
            ++j;
        }
        const float x0 = lineTickX (m, e, pieces[i].start);
        const float x1 = lineTickX (m, e, pieces[j - 1].start) + smufl::advanceOf (smufl::noteheadBlack) * m.sp;
        const bool above = counter;
        const float y = above ? juce::jmin (staffTop - 1.2f * m.sp, highest - 3.2f * m.sp)
                              : juce::jmax (staffBottom + 2.2f * m.sp, lowest + 3.4f * m.sp);
        const float thin = juce::jmax (1.0f, 0.1f * m.sp);
        const float mid = 0.5f * (x0 + x1);
        const float glyphWidth = smufl::advanceOf (smufl::tuplet3) * m.sp;
        g.setColour (ink);
        if (j - i > 1)
        {
            // A bracket with the "3" in a gap in the middle.
            const float hook = (above ? 1.0f : -1.0f) * 0.6f * m.sp;
            g.fillRect (juce::Rectangle<float> (x0, y, mid - 0.7f * glyphWidth - x0, thin));
            g.fillRect (juce::Rectangle<float> (mid + 0.7f * glyphWidth, y, x1 - mid - 0.7f * glyphWidth, thin));
            g.fillRect (juce::Rectangle<float> (x0, juce::jmin (y, y + hook), thin, std::abs (hook)));
            g.fillRect (juce::Rectangle<float> (x1 - thin, juce::jmin (y, y + hook), thin, std::abs (hook)));
        }
        SmuflFont::instance().draw (g, smufl::tuplet3, mid - 0.5f * glyphWidth, y + 0.5f * m.sp, m.sp * 0.8f);
        i = j;
    }
}

void ScoreComponent::drawLineTies (juce::Graphics& g, const Metrics& m, bool counter) const
{
    // Ties from a note to the next note of the line (over a chord change).
    const float staffBottom = (counter ? m.counterTop : m.bassLineTop) + 4.0f * m.sp;
    const int bottomLine = counter ? kTrebleBottomLine : kBassBottomLine;
    const auto ink = counter ? colours::counterInk : colours::bassInk;

    struct Ends { float firstX = 0.0f, lastX = 0.0f, lastWidth = 0.0f; int step = 0; bool tie = false; };
    std::map<int, Ends> ends;
    for (const auto& e : engraved)
        for (const auto& n : counter ? e.counterNotes : e.bassLineNotes)
        {
            Ends en;
            en.firstX = lineTickX (m, e, n.start);
            int lastStart = n.start;
            for (std::size_t k = 0; k + 1 < n.pieces.size(); ++k)
                lastStart += n.pieces[k].ticks;
            en.lastX = lineTickX (m, e, lastStart);
            en.lastWidth = n.pieces.empty() ? 0.0f : smufl::advanceOf (noteheadFor (n.pieces.back())) * m.sp;
            en.step = n.note.diatonicIndex() - bottomLine;
            en.tie = n.tie;
            ends[n.inputIndex] = en;
        }
    for (const auto& [index, en] : ends)
    {
        if (! en.tie)
            continue;
        const auto next = ends.find (index + 1);
        if (next == ends.end())
            continue;
        drawTie (g, m, en.lastX + en.lastWidth + 0.15f * m.sp, next->second.firstX - 0.15f * m.sp,
                 staffBottom - static_cast<float> (en.step) * 0.5f * m.sp, en.step > 4, ink);
    }
}

void ScoreComponent::drawRests (juce::Graphics& g, const Metrics& m, const EngravedChord& e, bool counter) const
{
    const auto& notes = counter ? e.counterNotes : e.bassLineNotes;
    const float staffBottom = (counter ? m.counterTop : m.bassLineTop) + 4.0f * m.sp;
    const auto ink = (counter ? colours::counterInk : colours::bassInk).withAlpha (0.75f);
    auto& font = SmuflFont::instance();
    const int slotTicks = e.ticks;
    const auto meter = meterOf (input);

    // Silences between the notes, written like the notes (cut at the bar lines, aligned values).
    std::vector<std::pair<int, int>> gaps;
    int position = 0;
    for (const auto& n : notes)
    {
        if (n.start > position)
            gaps.emplace_back (position, n.start);
        position = juce::jmax (position, n.start + n.length);
    }
    if (position < slotTicks)
        gaps.emplace_back (position, slotTicks);

    g.setColour (ink);
    const int bar = meter.barTicks();
    for (const auto& [from, to] : gaps)
    {
        int p = from;
        for (const auto& value : theory::splitDuration (e.startTick + from, to - from, meter))
        {
            const int absolute = e.startTick + p;
            const bool wholeBar = value.ticks == bar && absolute % bar == 0;
            // A whole silent bar: a whole rest hanging from the fourth line, whatever the meter.
            const auto glyph = wholeBar ? smufl::restWhole : restFor (value);
            const float y = staffBottom - (glyph == smufl::restWhole || glyph == smufl::restDoubleWhole ? 3.0f : 2.0f) * m.sp;
            const float x = lineTickX (m, e, p);
            font.draw (g, glyph, x, y, m.sp);
            if (! wholeBar && value.dots > 0)
                font.draw (g, smufl::augmentationDot, x + smufl::advanceOf (glyph) * m.sp + 0.3f * m.sp, staffBottom - 2.5f * m.sp, m.sp);
            p += value.ticks;
        }
    }
}

void ScoreComponent::drawLineGhost (juce::Graphics& g, const Metrics& m) const
{
    if (! ghost || drag || ! juce::isPositiveAndBelow (ghost->chord, static_cast<int> (engraved.size())))
        return;

    const auto& e = engraved[static_cast<std::size_t> (ghost->chord)];
    const bool bass = ghost->bass;
    const float staffBottom = (bass ? m.bassLineTop : m.counterTop) + 4.0f * m.sp;
    const int step = ghost->diatonic - (bass ? kBassBottomLine : kTrebleBottomLine);
    const float x = lineTickX (m, e, ghost->tick);
    const float y = staffBottom - static_cast<float> (step) * 0.5f * m.sp;
    const float w = smufl::advanceOf (smufl::noteheadBlack) * m.sp;

    // Ledger lines up to the ghost, then the notehead.
    g.setColour (colours::lines.withAlpha (0.5f));
    const float t = juce::jmax (1.0f, 0.16f * m.sp);
    for (int s = -2; s >= step; s -= 2)
        g.fillRect (juce::Rectangle<float> (x - 0.4f * m.sp, staffBottom - static_cast<float> (s) * 0.5f * m.sp - t * 0.5f, w + 0.8f * m.sp, t));
    for (int s = 10; s <= step; s += 2)
        g.fillRect (juce::Rectangle<float> (x - 0.4f * m.sp, staffBottom - static_cast<float> (s) * 0.5f * m.sp - t * 0.5f, w + 0.8f * m.sp, t));
    g.setColour ((bass ? colours::bassInk : colours::counterInk).withAlpha (0.45f));
    SmuflFont::instance().draw (g, smufl::noteheadBlack, x, y, m.sp);
}

int ScoreComponent::midiForDiatonic (int diatonic) const
{
    const auto letter = theory::letterAt (diatonic);
    const theory::SpelledNote n { { letter, input.key.signature().alterationOf (letter) }, floorDiv (diatonic, theory::kNumLetters) };
    return n.midi();
}

std::optional<ScoreComponent::LineHit> ScoreComponent::lineHitAt (juce::Point<float> p) const
{
    const auto m = metrics();
    for (const bool bass : { false, true })
    {
        if (! (bass ? m.hasBassLine : m.hasCounter))
            continue;
        const float top = bass ? m.bassLineTop : m.counterTop;
        const float staffBottom = top + 4.0f * m.sp;
        // The staff and a few ledger lines around it (the counter staff stops under the chord symbols).
        const float above = bass ? 2.5f : 2.0f, below = bass ? 2.0f : 3.0f;
        if (p.y < top - above * m.sp || p.y > staffBottom + below * m.sp)
            continue;

        LineHit hit;
        hit.bass = bass;
        hit.diatonic = (bass ? kBassBottomLine : kTrebleBottomLine)
                       + juce::roundToInt ((staffBottom - p.y) / (0.5f * m.sp));

        for (std::size_t i = 0; i < engraved.size(); ++i)
        {
            const auto& e = engraved[i];
            const float x0 = m.slotX (e);
            if (p.x < x0 || p.x >= x0 + m.slotWidth (e))
                continue;
            hit.chord = static_cast<int> (i);

            // On a note: within its notehead's column, near its height.
            const float headWidth = smufl::advanceOf (smufl::noteheadBlack) * m.sp;
            for (const auto& n : bass ? e.bassLineNotes : e.counterNotes)
            {
                const float nx = lineTickX (m, e, n.start);
                const float ny = staffBottom - static_cast<float> (n.note.diatonicIndex() - (bass ? kBassBottomLine : kTrebleBottomLine)) * 0.5f * m.sp;
                if (std::abs (p.x - (nx + 0.5f * headWidth)) < 0.95f * m.sp && std::abs (p.y - ny) < 1.3f * m.sp)
                {
                    hit.noteIndex = n.inputIndex;
                    hit.tick = n.start;
                    return hit;
                }
            }

            // On the grid of the value being written (eighths, sixteenths or triplets), from the chord.
            const int slotTicks = e.ticks;
            const float perTick = (lineTickX (m, e, slotTicks) - lineTickX (m, e, 0)) / static_cast<float> (slotTicks);
            const int tick = juce::roundToInt ((p.x - lineTickX (m, e, 0)) / (perTick * static_cast<float> (grid))) * grid;
            hit.tick = juce::jlimit (0, (slotTicks - 1) / grid * grid, tick);
            return hit;
        }
        return std::nullopt;
    }
    return std::nullopt;
}

std::optional<juce::Point<float>> ScoreComponent::noteCentre (const Metrics& m, const NoteRef& ref) const
{
    if (ref.part != NoteRef::Part::chord)
    {
        const bool bass = ref.part == NoteRef::Part::bassLine;
        for (const auto& e : engraved)
            for (const auto& n : bass ? e.bassLineNotes : e.counterNotes)
                if (n.inputIndex == ref.index)
                {
                    const float staffBottom = (bass ? m.bassLineTop : m.counterTop) + 4.0f * m.sp;
                    const int step = n.note.diatonicIndex() - (bass ? kBassBottomLine : kTrebleBottomLine);
                    const float headWidth = smufl::advanceOf (noteheadFor (firstValue (n.pieces))) * m.sp;
                    return juce::Point<float> (lineTickX (m, e, n.start) + headWidth * 0.5f,
                                               staffBottom - static_cast<float> (step) * m.sp * 0.5f);
                }
        return std::nullopt;
    }

    const int chord = ref.chord, voice = ref.index;
    if (! juce::isPositiveAndBelow (chord, static_cast<int> (engraved.size())) || voice < 0)
        return std::nullopt;

    const auto& e = engraved[static_cast<std::size_t> (chord)];
    const auto bassCount = static_cast<int> (e.bassNotes.size());
    const bool onBass = voice < bassCount;
    const int index = onBass ? voice : voice - bassCount;
    const auto& staff = onBass ? e.bassNotes : e.trebleNotes;
    if (index >= static_cast<int> (staff.size()))
        return std::nullopt;

    if (played)
    {
        // Where the note is struck first during the chord.
        const int midi = staff[static_cast<std::size_t> (index)].midi();
        const EngravedSymbol* found = nullptr;
        std::size_t foundStaff = 0;
        for (std::size_t s = 0; s < 2; ++s)
            for (const auto& candidate : (*played)[s].symbols)
                if (const int at = candidate.symbol.start; at >= e.startTick && at < e.startTick + e.ticks && (found == nullptr || at < found->symbol.start)
                    && std::find (candidate.symbol.notes.begin(), candidate.symbol.notes.end(), midi) != candidate.symbol.notes.end())
                {
                    found = &candidate;
                    foundStaff = s;
                }
        if (found == nullptr)
            return std::nullopt;
        const auto position = static_cast<std::size_t> (std::find (found->symbol.notes.begin(), found->symbol.notes.end(), midi) - found->symbol.notes.begin());
        const float width = smufl::advanceOf (noteheadFor (found->symbol.value)) * m.sp;
        const int line = found->notes[position].diatonicIndex() - (foundStaff == 1 ? kBassBottomLine : kTrebleBottomLine);
        return juce::Point<float> (tickX (m, found->symbol.start) + (found->shifted ? 1.5f : 0.5f) * width,
                                   (foundStaff == 1 ? m.bassTop : m.trebleTop) + 4.0f * m.sp - static_cast<float> (line) * m.sp * 0.5f);
    }

    const float staffBottom = (onBass ? m.bassTop : m.trebleTop) + 4.0f * m.sp;
    const int step = staff[static_cast<std::size_t> (index)].diatonicIndex() - (onBass ? kBassBottomLine : kTrebleBottomLine);
    const float headWidth = smufl::advanceOf (noteheadFor (firstValue (e.pieces))) * m.sp;
    return juce::Point<float> (m.slotX (e) + 4.0f * m.sp + headWidth * 0.5f,
                               staffBottom - static_cast<float> (step) * m.sp * 0.5f);
}

void ScoreComponent::drawIssueMarks (juce::Graphics& g, const Metrics& m) const
{
    // Emphasised marks last, on top.
    for (const bool emphasisedPass : { false, true })
        for (const auto& mark : issueMarks)
        {
            if (mark.emphasised != emphasisedPass)
                continue;

            const float radius = 0.95f * m.sp;
            const float thickness = (mark.emphasised ? 0.26f : 0.16f) * m.sp;
            const auto colour = mark.colour.withAlpha (mark.emphasised ? 1.0f : 0.8f);
            g.setColour (colour);

            for (const auto& voice : mark.voices)
            {
                if (voice.empty())
                    continue;
                const auto from = noteCentre (m, voice.front());
                if (! from)
                    continue;
                g.drawEllipse (juce::Rectangle<float> (2.0f * radius, 1.6f * radius).withCentre (*from), thickness);

                if (voice.size() < 2)
                    continue;
                const auto to = noteCentre (m, voice[1]);
                if (! to)
                    continue;
                g.drawEllipse (juce::Rectangle<float> (2.0f * radius, 1.6f * radius).withCentre (*to), thickness);

                // Join the two notes of the voice, from ring edge to ring edge.
                const juce::Line<float> line (*from, *to);
                const float length = line.getLength();
                if (length > 2.0f * radius)
                    g.drawLine (juce::Line<float> (line.getPointAlongLine (radius), line.getPointAlongLine (length - radius)),
                                thickness * (mark.emphasised ? 1.0f : 0.8f));
            }
        }
}

float ScoreComponent::reductionAlpha (const NoteRef& ref) const
{
    if (! reduction)
        return 1.0f;
    for (const auto& n : reduction->notes)
        if (n.note.part == ref.part && n.note.index == ref.index && (ref.part != NoteRef::Part::chord || n.note.chord == ref.chord))
            return n.level > reduction->shownLevel ? 0.22f : 1.0f;
    return 1.0f;
}

void ScoreComponent::drawReduction (juce::Graphics& g, const Metrics& m) const
{
    if (! reduction)
        return;
    const auto& r = *reduction;
    const float thin = juce::jmax (1.0f, 0.13f * m.sp);
    const float headWidth = smufl::advanceOf (smufl::noteheadBlack) * m.sp;

    // Chord notes faded by the level (the line notes are drawn faded already): a veil over the notehead.
    for (const auto& n : r.notes)
        if (n.note.part == NoteRef::Part::chord && n.level > r.shownLevel)
            if (const auto c = noteCentre (m, n.note))
            {
                g.setColour (colours::background.withAlpha (0.7f));
                g.fillEllipse (juce::Rectangle<float> (headWidth * 1.3f, 1.3f * m.sp).withCentre (*c));
            }

    // Ornament labels under their note.
    g.setFont (juce::FontOptions (1.35f * m.sp, juce::Font::italic));
    for (const auto& n : r.notes)
    {
        if (n.label.isEmpty())
            continue;
        if (const auto c = noteCentre (m, n.note))
        {
            g.setColour (colours::secondary.withMultipliedAlpha (n.level > r.shownLevel ? 0.35f : 1.0f));
            g.drawText (n.label, juce::Rectangle<float> (c->x - 2.0f * m.sp, c->y + 0.9f * m.sp, 4.0f * m.sp, 1.6f * m.sp),
                        juce::Justification::centred, false);
        }
    }

    // Linear progressions and the initial ascent: slurs under the notes.
    for (const auto& arc : r.arcs)
    {
        const auto a = noteCentre (m, arc.from), b = noteCentre (m, arc.to);
        if (! a || ! b)
            continue;
        const float y = juce::jmax (a->y, b->y) + 2.8f * m.sp;
        juce::Path slur;
        slur.startNewSubPath (a->x, a->y + 1.0f * m.sp);
        slur.cubicTo (a->x + 0.25f * (b->x - a->x), y + 0.8f * m.sp, b->x - 0.25f * (b->x - a->x), y + 0.8f * m.sp, b->x, b->y + 1.0f * m.sp);
        g.setColour (colours::zug.withAlpha (0.9f));
        g.strokePath (slur, juce::PathStrokeType (thin * 1.2f));
        g.setFont (juce::FontOptions (1.3f * m.sp, juce::Font::italic));
        g.drawText (arc.label, juce::Rectangle<float> (a->x, y + 0.7f * m.sp, b->x - a->x, 1.4f * m.sp).expanded (2.0f * m.sp, 0.0f),
                    juce::Justification::centred, false);
    }

    // Beams: stems from every note to one beam, above (Urlinie) or under (Bassbrechung) the notes.
    const auto drawBeam = [&] (const std::vector<NoteRef>& refs, const std::vector<juce::String>& labels, bool up)
    {
        std::vector<juce::Point<float>> heads;
        std::vector<juce::String> headLabels;
        for (std::size_t i = 0; i < refs.size(); ++i)
            if (const auto c = noteCentre (m, refs[i]))
            {
                heads.push_back (*c);
                headLabels.push_back (i < labels.size() ? labels[i] : juce::String());
            }
        if (heads.empty())
            return;

        float beamY = up ? std::numeric_limits<float>::max() : 0.0f;
        for (const auto& h : heads)
            beamY = up ? juce::jmin (beamY, h.y - 3.5f * m.sp) : juce::jmax (beamY, h.y + 3.5f * m.sp);
        beamY = up ? juce::jmin (beamY, (m.hasCounter ? m.counterTop : m.trebleTop) - 1.5f * m.sp)
                   : juce::jmax (beamY, m.systemBottom + 1.5f * m.sp);

        g.setColour (colours::ursatz);
        const float stemThickness = juce::jmax (1.2f, 0.16f * m.sp);
        const float beamThickness = 0.5f * m.sp;
        for (const auto& h : heads)
        {
            // Stem on the right of an up note, on the left of a down one; the notehead circled.
            const float x = up ? h.x + 0.5f * headWidth : h.x - 0.5f * headWidth;
            g.drawEllipse (juce::Rectangle<float> (headWidth * 1.5f, 1.4f * m.sp).withCentre (h), stemThickness);
            g.fillRect (juce::Rectangle<float> (x - 0.5f * stemThickness, juce::jmin (h.y, beamY), stemThickness, std::abs (beamY - h.y)));
        }
        if (heads.size() > 1)
        {
            const float x1 = heads.front().x + (up ? 0.5f : -0.5f) * headWidth;
            const float x2 = heads.back().x + (up ? 0.5f : -0.5f) * headWidth;
            g.fillRect (juce::Rectangle<float> (x1, up ? beamY : beamY - beamThickness, x2 - x1 + stemThickness * 0.5f, beamThickness));
        }

        // Labels: degrees with a caret over the beam, numerals under it.
        for (std::size_t i = 0; i < heads.size(); ++i)
        {
            if (headLabels[i].isEmpty())
                continue;
            const float x = heads[i].x + (up ? 0.5f : -0.5f) * headWidth;
            if (up)
            {
                const auto box = juce::Rectangle<float> (x - 1.5f * m.sp, beamY - 2.3f * m.sp, 3.0f * m.sp, 1.8f * m.sp);
                g.setFont (juce::FontOptions (1.8f * m.sp, juce::Font::bold));
                g.drawText (headLabels[i], box, juce::Justification::centred, false);
                juce::Path caret;
                caret.startNewSubPath (x - 0.45f * m.sp, box.getY() + 0.05f * m.sp);
                caret.lineTo (x, box.getY() - 0.45f * m.sp);
                caret.lineTo (x + 0.45f * m.sp, box.getY() + 0.05f * m.sp);
                g.strokePath (caret, juce::PathStrokeType (stemThickness));
            }
            else
            {
                g.setFont (juce::FontOptions (1.8f * m.sp, juce::Font::bold));
                g.drawText (headLabels[i], juce::Rectangle<float> (x - 2.0f * m.sp, beamY + 0.3f * m.sp, 4.0f * m.sp, 2.0f * m.sp),
                            juce::Justification::centred, false);
            }
        }

        // An interruption: "||" after the last note of the line.
        if (up && r.interrupted)
        {
            const float x = heads.back().x + 1.6f * m.sp;
            for (const float dx : { 0.0f, 0.45f * m.sp })
                g.fillRect (juce::Rectangle<float> (x + dx, beamY - 0.4f * m.sp, stemThickness, 1.6f * m.sp));
        }
    };
    drawBeam (r.upperBeam, r.upperLabels, true);
    drawBeam (r.lowerBeam, r.lowerLabels, false);
}

void ScoreComponent::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    const auto m = metrics();
    auto& font = SmuflFont::instance();

    const float trebleBottom = m.trebleTop + 4.0f * m.sp;
    const float bassBottom = m.bassTop + 4.0f * m.sp;
    const float counterBottom = m.counterTop + 4.0f * m.sp;
    const float bassLineBottom = m.bassLineTop + 4.0f * m.sp;
    const float systemBottom = showTab ? m.tabTop + static_cast<float> (fretboard.numStrings() - 1) * m.tabLineGap : m.systemBottom;

    drawStaffLines (g, m, m.trebleTop, 5, m.sp);
    drawStaffLines (g, m, m.bassTop, 5, m.sp);
    if (m.hasCounter)
        drawStaffLines (g, m, m.counterTop, 5, m.sp);
    if (m.hasBassLine)
        drawStaffLines (g, m, m.bassLineTop, 5, m.sp);

    // Brace on the grand staff; systemic bar line + bar lines across every staff
    g.setColour (colours::ink);
    const float braceScale = (bassBottom - m.trebleTop) / (4.0f * m.sp);
    font.draw (g, smufl::brace, m.staffLeft - 1.3f * m.sp, bassBottom, m.sp * braceScale);

    g.setColour (colours::lines);
    const float thin = juce::jmax (1.0f, 0.16f * m.sp);
    const float barTop = m.counterTop, barHeight = m.systemBottom - barTop;
    g.fillRect (juce::Rectangle<float> (m.staffLeft, barTop, thin, barHeight));
    for (const auto& e : engraved)
        for (const int b : e.innerBars) // a bar line inside a chord, before the tied value that starts the bar
            g.fillRect (juce::Rectangle<float> (lineTickX (m, e, b) - 1.3f * m.sp, barTop, thin, barHeight));
    for (std::size_t i = 0; i < engraved.size(); ++i)
    {
        if (! engraved[i].barLineAfter)
            continue;
        const float bx = m.slotX (engraved[i]) + m.slotWidth (engraved[i]);
        const bool last = i + 1 == engraved.size();
        if (last)
        {
            g.fillRect (juce::Rectangle<float> (bx - 0.5f * m.sp, barTop, 0.5f * m.sp, barHeight));
            g.fillRect (juce::Rectangle<float> (bx - 0.9f * m.sp - thin, barTop, thin, barHeight));
        }
        else
        {
            g.fillRect (juce::Rectangle<float> (bx - thin, barTop, thin, barHeight));
        }
    }

    drawSectionBarLines (g, m);

    // Clefs and key signatures
    g.setColour (colours::ink);
    font.draw (g, smufl::gClef, m.clefX, trebleBottom - 1.0f * m.sp, m.sp); // on the G line
    font.draw (g, smufl::fClef, m.clefX, bassBottom - 3.0f * m.sp, m.sp);   // on the F line
    drawKeySignature (g, m, trebleBottom, 0);
    drawKeySignature (g, m, bassBottom, -2);
    g.setColour (colours::ink);
    drawTimeSignature (g, m, trebleBottom);
    drawTimeSignature (g, m, bassBottom);
    if (m.hasCounter)
    {
        g.setColour (colours::counterInk);
        font.draw (g, smufl::gClef, m.clefX, counterBottom - 1.0f * m.sp, m.sp);
        drawKeySignature (g, m, counterBottom, 0);
        g.setColour (colours::counterInk);
        drawTimeSignature (g, m, counterBottom);
    }
    if (m.hasBassLine)
    {
        g.setColour (colours::bassInk);
        font.draw (g, smufl::fClef, m.clefX, bassLineBottom - 3.0f * m.sp, m.sp);
        drawKeySignature (g, m, bassLineBottom, -2);
        g.setColour (colours::bassInk);
        drawTimeSignature (g, m, bassLineBottom);
    }

    // Reading a reduction of the melody layer by layer, the chords step back.
    const auto chordInk = reduction && reduction->shownLevel < 2 && m.hasCounter ? colours::ink.withAlpha (0.4f) : colours::ink;
    if (played)
    {
        drawPlayedStaff (g, m, (*played)[0], trebleBottom, kTrebleBottomLine, chordInk);
        drawPlayedStaff (g, m, (*played)[1], bassBottom, kBassBottomLine, chordInk);
        drawPlayedGestures (g, m, trebleBottom, bassBottom, chordInk);
    }

    // Chords
    for (std::size_t i = 0; i < engraved.size(); ++i)
    {
        const auto& e = engraved[i];
        const float barX = m.slotX (e);

        if (! played)
        {
            drawChordStaff (g, m, e, trebleBottom, kTrebleBottomLine, e.trebleNotes, chordInk);
            drawChordStaff (g, m, e, bassBottom, kBassBottomLine, e.bassNotes, chordInk);
            drawGesture (g, m, e.gesture, lineTickX (m, e, 0), e.trebleNotes, e.bassNotes, firstValue (e.pieces), trebleBottom, bassBottom, chordInk);
        }
        if (m.hasCounter)
        {
            drawRests (g, m, e, true);
            drawLine (g, m, e, true);
        }
        if (m.hasBassLine)
        {
            drawRests (g, m, e, false);
            drawLine (g, m, e, false);
        }

        const auto labelBox = [&] (float baseline, float size)
        {
            // Over the chord's first notes (a long slot with many line notes would push a centred label away).
            return juce::Rectangle<float> (barX, baseline - size, juce::jmin (m.slotWidth (e), 11.0f * m.sp), size * 1.3f);
        };

        g.setColour (colours::accent);
        g.setFont (juce::FontOptions (1.7f * m.sp, juce::Font::bold));
        if (const int bar = e.symbol.indexOfChar ('|'); bar > 0)
        {
            // A polychord: the upper chord over the lower one, like a fraction.
            const float size = 1.35f * m.sp;
            g.setFont (juce::FontOptions (size, juce::Font::bold));
            const auto upper = e.symbol.substring (0, bar), lower = e.symbol.substring (bar + 1);
            const auto box = labelBox (m.systemTop - 3.2f * m.sp, 1.7f * m.sp);
            const auto line = box.getCentreY() + 0.3f * m.sp;
            g.drawText (upper, box.withY (line - 1.2f * size).withHeight (1.2f * size), juce::Justification::centred, false);
            g.drawText (lower, box.withY (line + 0.05f * size).withHeight (1.2f * size), juce::Justification::centred, false);
            const float width = 0.4f * m.sp + juce::jmax (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), upper),
                                                          juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), lower));
            g.fillRect (juce::Rectangle<float> (width, juce::jmax (1.0f, 0.12f * m.sp)).withCentre ({ box.getCentreX(), line }));
        }
        else
            g.drawText (e.symbol, labelBox (m.systemTop - 3.2f * m.sp, 1.7f * m.sp), juce::Justification::centred, false);

        g.setColour (e.romanColour.isTransparent() ? colours::secondary : e.romanColour);
        g.setFont (juce::FontOptions (1.6f * m.sp, juce::Font::italic));
        g.drawFittedText (e.roman, labelBox (m.romanBaseline, 1.6f * m.sp).reduced (0.3f * m.sp, 0.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);

        if (input.analysis && e.analysisNote.isNotEmpty())
        {
            g.setColour (colours::secondary);
            g.setFont (juce::FontOptions (1.1f * m.sp));
            g.drawFittedText (e.analysisNote, labelBox (m.noteBaseline, 1.1f * m.sp).reduced (0.2f * m.sp, 0.0f).toNearestInt(),
                              juce::Justification::centred, 1, 0.6f);
        }
    }

    if (m.hasCounter)
        drawLineTies (g, m, true);
    if (m.hasBassLine)
        drawLineTies (g, m, false);

    if (input.analysis)
        drawBrackets (g, m);
    drawForm (g, m);
    drawReduction (g, m);
    drawIssueMarks (g, m);
    drawLineGhost (g, m);

    if (showTab)
        drawTablature (g, m);

    // Hover / selection highlight, drawn over the content
    for (const auto& [bar, alpha] : { std::pair { hoveredBar, 0.06f }, std::pair { selectedBar, 0.14f } })
    {
        if (! juce::isPositiveAndBelow (bar, static_cast<int> (engraved.size())))
            continue;
        const auto& e = engraved[static_cast<std::size_t> (bar)];
        const float bx = m.slotX (e);
        g.setColour (colours::accent.withAlpha (alpha));
        g.fillRoundedRectangle (juce::Rectangle<float> (bx + 0.2f * m.sp, m.systemTop - 4.5f * m.sp,
                                                        m.slotWidth (e) - 0.4f * m.sp, systemBottom - m.systemTop + 5.5f * m.sp),
                                0.6f * m.sp);
    }
}

} // namespace mbox::composition
