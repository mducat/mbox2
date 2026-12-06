#include "ScoreComponent.h"

#include "SmuflGlyphs.h"

#include <cmath>
#include <limits>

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
    } // namespace colours

    // Diatonic index (octave * 7 + letter) of the bottom line of each staff.
    constexpr int kTrebleBottomLine = 4 * 7 + 2; // E4
    constexpr int kBassBottomLine   = 2 * 7 + 4; // G2

    // Key signature positions, as staff steps above the bottom line of the treble staff
    // (the bass clef uses the same shapes two steps lower).
    constexpr int kSharpSteps[] { 8, 5, 9, 6, 3, 7, 4 };
    constexpr int kFlatSteps[]  { 4, 7, 3, 6, 2, 5, 1 };

    constexpr int kBeatsPerBar = 4;

    // Slot width in staff spaces: longer chords get more room, a whole note keeps the classic 11.
    float slotWidthFor (int beats) noexcept { return 6.0f + 1.25f * static_cast<float> (juce::jlimit (1, 8, beats)); }

    smufl::Glyph noteheadFor (int beats) noexcept
    {
        if (beats >= 8) return smufl::noteheadDoubleWhole;
        if (beats >= 4) return smufl::noteheadWhole;
        if (beats >= 2) return smufl::noteheadHalf;
        return smufl::noteheadBlack;
    }

    bool hasStem (int beats) noexcept   { return beats < 4; }
    bool isDotted (int beats) noexcept  { return beats == 3 || beats == 6; }

    juce::String chordSymbol (const std::vector<theory::SpelledPitchClass>& tones, const theory::Chord& chord, int inversion)
    {
        if (tones.empty())
            return {};

        auto s = juce::String (tones.front().name()) + juce::String (std::string (chord.quality().symbol));
        if (inversion > 0 && inversion < static_cast<int> (tones.size()))
            s << "/" << tones[static_cast<std::size_t> (inversion)].name();
        return s;
    }

    std::optional<instrument::GuitarVoicing> pickFingering (const instrument::Fretboard& board,
                                                            const std::vector<int>& classes,
                                                            std::optional<int> bass,
                                                            int previousPosition)
    {
        if (classes.empty())
            return std::nullopt;

        auto candidates = instrument::findVoicings (board, classes, bass);
        if (candidates.empty() && bass)
            candidates = instrument::findVoicings (board, classes);
        if (candidates.empty())
            return std::nullopt;

        // Stay near the previous hand position among the best-ranked shapes.
        std::size_t best = 0;
        int bestCost = std::numeric_limits<int>::max();
        for (std::size_t i = 0; i < std::min<std::size_t> (candidates.size(), 8); ++i)
        {
            const int position = candidates[i].lowestFret();
            const int cost = static_cast<int> (i) + (previousPosition < 0 ? 0 : 2 * std::abs (position - previousPosition));
            if (cost < bestCost)
            {
                bestCost = cost;
                best = i;
            }
        }
        return candidates[best];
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

void ScoreComponent::setStaffSpace (float pixels)
{
    staffSpace = juce::jlimit (5.0f, 20.0f, pixels);
    setSize (preferredWidth(), preferredHeight());
    repaint();
}

void ScoreComponent::rebuild()
{
    engraved.clear();
    theory::KeyboardVoicer voicer;
    int previousPosition = -1;
    contentWidth = 0.0f;
    int elapsedBeats = 0;

    for (std::size_t index = 0; index < input.chords.size(); ++index)
    {
        const auto& item = input.chords[index];
        EngravedChord e;
        e.beats = juce::jlimit (1, 8, item.beats);
        e.tones = theory::spellChord (item.chord, input.key);

        // Generated lines: the notes of this slot, spelled like the chord.
        int shortest = e.beats;
        for (const auto& [line, out] : { std::pair { &input.counterLine, &e.counterNotes }, std::pair { &input.bassLine, &e.bassLineNotes } })
            for (const auto& n : *line)
                if (n.chordIndex == static_cast<int> (index))
                {
                    out->push_back ({ spellNote (n.midi, e.tones, input.key), n.beat, juce::jlimit (1, 8, n.beats), n.chordTone });
                    shortest = juce::jmin (shortest, juce::jlimit (1, 8, n.beats));
                }

        e.x = contentWidth;
        // Room for every line note: about 3.2 staff spaces per note of the shortest value.
        e.width = juce::jmax (slotWidthFor (e.beats), 6.0f + 3.2f * static_cast<float> (e.beats) / static_cast<float> (shortest));
        contentWidth += e.width;
        elapsedBeats += e.beats;
        e.barLineAfter = elapsedBeats % kBeatsPerBar == 0;

        std::vector<theory::SpelledNote> notes;
        if (voiceLeading || item.notes.empty())
        {
            const auto v = voicer.next (e.tones, item.inversion);
            notes.push_back (v.bass);
            notes.insert (notes.end(), v.upper.begin(), v.upper.end());
        }
        else
        {
            for (const int midi : item.notes)
                notes.push_back (spellNote (midi, e.tones, input.key));
        }

        // Below middle C goes on the bass staff; so does the lowest note unless it is
        // high enough to need several ledger lines there.
        for (std::size_t i = 0; i < notes.size(); ++i)
            (notes[i].midi() < 60 || (i == 0 && notes[i].midi() < 62) ? e.bassNotes : e.trebleNotes).push_back (notes[i]);

        e.fingering = pickFingering (fretboard, item.tabClasses, item.tabBass, previousPosition);
        if (e.fingering)
            previousPosition = e.fingering->lowestFret();

        e.symbol = item.symbol.empty() ? chordSymbol (e.tones, item.chord, item.inversion) : juce::String::fromUTF8 (item.symbol.c_str());
        e.roman = juce::String::fromUTF8 (item.roman.c_str());
        e.romanColour = juce::Colour (item.romanColour);
        e.analysisNote = juce::String::fromUTF8 (item.analysisNote.c_str());
        engraved.push_back (std::move (e));
    }
    if (! engraved.empty())
        engraved.back().barLineAfter = true;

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

ScoreComponent::Metrics ScoreComponent::metrics() const
{
    Metrics m {};
    m.sp = staffSpace;
    m.hasCounter = ! input.counterLine.empty();
    m.hasBassLine = ! input.bassLine.empty();
    m.systemTop = 6.0f * m.sp;
    m.counterTop = m.systemTop;
    m.trebleTop = m.hasCounter ? m.counterTop + 10.0f * m.sp : m.systemTop;
    m.bassTop = m.trebleTop + 10.0f * m.sp;
    m.bassLineTop = m.bassTop + 10.0f * m.sp;
    m.systemBottom = (m.hasBassLine ? m.bassLineTop : m.bassTop) + 4.0f * m.sp;
    m.romanBaseline = m.systemBottom + (m.hasBassLine ? 4.5f : 3.0f) * m.sp;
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
    m.firstBarX = m.keySigX + static_cast<float> (numAccidentals) * 1.1f * m.sp + 1.0f * m.sp;
    m.right = m.firstBarX + juce::jmax (slotWidthFor (kBeatsPerBar), contentWidth) * m.sp;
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

void ScoreComponent::mouseMove (const juce::MouseEvent& e)
{
    if (const int bar = barAt (e.position); bar != hoveredBar)
    {
        hoveredBar = bar;
        repaint();
    }
}

void ScoreComponent::mouseExit (const juce::MouseEvent&)
{
    hoveredBar = -1;
    repaint();
}

void ScoreComponent::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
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

void ScoreComponent::drawNotes (juce::Graphics& g, const Metrics& m, float x, float staffBottom, int bottomLineIndex,
                                const std::vector<theory::SpelledNote>& notes, int beats, juce::Colour ink) const
{
    if (notes.empty())
        return;

    auto& font = SmuflFont::instance();
    const auto head = noteheadFor (beats);
    const float headWidth = smufl::advanceOf (head) * m.sp;
    const auto sig = input.key.signature();

    struct Placed { int step; int alter; bool showAccidental; float headX; bool shifted; };
    std::vector<Placed> placed;
    for (const auto& n : notes)
        placed.push_back ({ n.diatonicIndex() - bottomLineIndex, n.pitch.alter,
                            n.pitch.alter != sig.alterationOf (n.pitch.letter), x, false });

    // Stem away from the note farthest from the middle line (step 4).
    const bool stem = hasStem (beats);
    const int lowest = placed.front().step, highest = placed.back().step;
    const bool stemUp = (4 - lowest) >= (highest - 4);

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
            const float y1 = juce::jmin (yOf (highest) - 3.5f * m.sp, yOf (4));
            g.fillRect (juce::Rectangle<float> (sx, y1, thickness, y0 - y1));
        }
        else
        {
            const float y0 = yOf (highest) + 0.17f * m.sp;
            const float y1 = juce::jmax (yOf (lowest) + 3.5f * m.sp, yOf (4));
            g.fillRect (juce::Rectangle<float> (x, y0, thickness, y1 - y0));
        }
    }

    // Augmentation dots, right of the rightmost head, in the space (a note on a line dots the space above).
    if (isDotted (beats))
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
        const auto& fingering = engraved[i].fingering;

        if (! fingering)
        {
            g.setColour (colours::secondary);
            g.drawText ("?", juce::Rectangle<float> (cx - m.sp, (m.tabTop + tabBottom) * 0.5f - m.sp, 2.0f * m.sp, 2.0f * m.sp),
                        juce::Justification::centred);
            continue;
        }

        for (int s = 0; s < numStrings && s < static_cast<int> (fingering->frets.size()); ++s)
        {
            const int fret = fingering->frets[static_cast<std::size_t> (s)];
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

void ScoreComponent::drawLine (juce::Graphics& g, const Metrics& m, const EngravedChord& e, bool counter) const
{
    const auto& notes = counter ? e.counterNotes : e.bassLineNotes;
    const float staffBottom = (counter ? m.counterTop : m.bassLineTop) + 4.0f * m.sp;
    const int bottomLine = counter ? kTrebleBottomLine : kBassBottomLine;

    // Beat 0 lines up with the chord; the other notes share the rest of the slot.
    const float firstX = m.slotX (e) + 4.0f * m.sp;
    const float perBeat = (m.slotWidth (e) - 6.0f * m.sp) / static_cast<float> (e.beats);
    for (const auto& n : notes)
        drawNotes (g, m, firstX + static_cast<float> (n.beat) * perBeat, staffBottom, bottomLine, { n.note }, n.beats,
                   counter ? colours::counterInk : colours::bassInk);
}

std::optional<juce::Point<float>> ScoreComponent::noteCentre (const Metrics& m, int chord, int voice) const
{
    if (! juce::isPositiveAndBelow (chord, static_cast<int> (engraved.size())) || voice < 0)
        return std::nullopt;

    const auto& e = engraved[static_cast<std::size_t> (chord)];
    const auto bassCount = static_cast<int> (e.bassNotes.size());
    const bool onBass = voice < bassCount;
    const int index = onBass ? voice : voice - bassCount;
    const auto& staff = onBass ? e.bassNotes : e.trebleNotes;
    if (index >= static_cast<int> (staff.size()))
        return std::nullopt;

    const float staffBottom = (onBass ? m.bassTop : m.trebleTop) + 4.0f * m.sp;
    const int step = staff[static_cast<std::size_t> (index)].diatonicIndex() - (onBass ? kBassBottomLine : kTrebleBottomLine);
    const float headWidth = smufl::advanceOf (noteheadFor (e.beats)) * m.sp;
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

            for (const int voice : mark.voices)
            {
                const auto from = noteCentre (m, mark.chord, voice);
                if (! from)
                    continue;
                g.drawEllipse (juce::Rectangle<float> (2.0f * radius, 1.6f * radius).withCentre (*from), thickness);

                if (! mark.transition)
                    continue;
                const auto to = noteCentre (m, mark.chord + 1, voice);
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
    const float barTop = m.systemTop, barHeight = m.systemBottom - m.systemTop;
    g.fillRect (juce::Rectangle<float> (m.staffLeft, barTop, thin, barHeight));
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

    // Clefs and key signatures
    g.setColour (colours::ink);
    font.draw (g, smufl::gClef, m.clefX, trebleBottom - 1.0f * m.sp, m.sp); // on the G line
    font.draw (g, smufl::fClef, m.clefX, bassBottom - 3.0f * m.sp, m.sp);   // on the F line
    drawKeySignature (g, m, trebleBottom, 0);
    drawKeySignature (g, m, bassBottom, -2);
    if (m.hasCounter)
    {
        g.setColour (colours::counterInk);
        font.draw (g, smufl::gClef, m.clefX, counterBottom - 1.0f * m.sp, m.sp);
        drawKeySignature (g, m, counterBottom, 0);
    }
    if (m.hasBassLine)
    {
        g.setColour (colours::bassInk);
        font.draw (g, smufl::fClef, m.clefX, bassLineBottom - 3.0f * m.sp, m.sp);
        drawKeySignature (g, m, bassLineBottom, -2);
    }

    // Chords
    for (std::size_t i = 0; i < engraved.size(); ++i)
    {
        const auto& e = engraved[i];
        const float barX = m.slotX (e);
        const float noteX = barX + 4.0f * m.sp;

        drawNotes (g, m, noteX, trebleBottom, kTrebleBottomLine, e.trebleNotes, e.beats, colours::ink);
        drawNotes (g, m, noteX, bassBottom, kBassBottomLine, e.bassNotes, e.beats, colours::ink);
        drawLine (g, m, e, true);
        drawLine (g, m, e, false);

        const auto labelBox = [&] (float baseline, float size)
        {
            return juce::Rectangle<float> (barX, baseline - size, m.slotWidth (e), size * 1.3f);
        };

        g.setColour (colours::accent);
        g.setFont (juce::FontOptions (1.7f * m.sp, juce::Font::bold));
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

    if (input.analysis)
        drawBrackets (g, m);
    drawIssueMarks (g, m);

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
