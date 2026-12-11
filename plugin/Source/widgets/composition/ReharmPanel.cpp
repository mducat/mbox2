#include "ReharmPanel.h"

#include "../SoundSupport.h"
#include "../Widget.h"

#include <mbox/theory/NextChord.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 20;
    constexpr int kCardWidth = 196, kCardGap = 6, kInsertSize = 20;

    juce::Colour familyColour (theory::ReharmFamily family)
    {
        switch (family)
        {
            case theory::ReharmFamily::Dominant:    return juce::Colour (0xffff8a65); // coral
            case theory::ReharmFamily::Preparation: return juce::Colour (0xffffb74d); // orange
            case theory::ReharmFamily::Passing:     return juce::Colour (0xff4fc3f7); // blue
            case theory::ReharmFamily::Colour:      return juce::Colour (0xffba68c8); // purple
        }
        return colours::accent;
    }

    theory::Key keyFromScale (const theory::Scale& scale)
    {
        const auto steps = scale.type().stepsIn (theory::kDefaultDivisions);
        const bool minorThird = std::find (steps.begin(), steps.end(), 3) != steps.end()
                             && std::find (steps.begin(), steps.end(), 4) == steps.end();
        return { scale.tonic().convertedTo (theory::kDefaultDivisions), minorThird ? theory::Mode::Minor : theory::Mode::Major };
    }

    juce::String keyName (const theory::Key& k)
    {
        return juce::String (k.tonic.name (k.prefersFlats())) + (k.mode == theory::Mode::Major ? " majeur" : " mineur");
    }

    int inversionOf (const theory::Chord& chord, const std::vector<int>& notes, int divisions)
    {
        if (notes.empty())
            return 0;
        const auto bass = theory::PitchClass::fromNote (notes.front(), divisions);
        const auto steps = chord.steps();
        for (std::size_t i = 0; i < steps.size(); ++i)
            if (chord.root().transposed (steps[i]) == bass)
                return static_cast<int> (i);
        return 0;
    }

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    /** Voicing of a new chord close to `previous`; a bass that is not a chord tone (a pedal) goes under the chord. */
    std::vector<int> voiceChord (const theory::Chord& chord, theory::PitchClass bass, const std::vector<int>& previous)
    {
        if (chord.pitchClasses().contains (bass))
            return theory::voiceAfter (chord, bass, previous);

        auto upper = theory::voiceAfter (chord, chord.root(), previous);
        const int n = chord.divisions();
        // The pedal: the previous bass's octave when it is the same note, else below the chord.
        int pedal = upper.empty() ? 4 * n : upper.front() - 1;
        if (! previous.empty() && theory::PitchClass::fromNote (previous.front(), n) == bass)
            pedal = previous.front();
        else
            while (theory::PitchClass::fromNote (pedal, n) != bass)
                --pedal;
        if (! upper.empty())
            upper.erase (upper.begin()); // the root moves up into the chord: keep three or four voices above the pedal
        std::erase_if (upper, [pedal] (int x) { return x <= pedal; });
        upper.insert (upper.begin(), pedal);
        return upper;
    }
} // namespace

ReharmPanel::ReharmPanel (AppState& s) : state (s)
{
    viewport.setViewedComponent (&cardsView, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
    refresh();
}

int ReharmPanel::selectedChord() const
{
    const int size = static_cast<int> (state.getProgression().size());
    const int selected = state.getSelectedChordIndex();
    return juce::isPositiveAndBelow (selected, size) ? selected : (size > 0 ? 0 : -1);
}

std::vector<theory::MelodyNote> ReharmPanel::writtenMelody() const
{
    std::vector<theory::MelodyNote> melody;
    if (melodyShown && ! melodyShown())
        return melody;

    std::vector<double> starts;
    double t = 0.0;
    for (const auto& pc : state.getProgression())
    {
        starts.push_back (t);
        t += pc.beats();
    }
    for (const auto& w : state.getWrittenLine (WrittenVoice::melody))
        if (juce::isPositiveAndBelow (w.chordIndex, static_cast<int> (starts.size())))
            melody.push_back ({ w.note, starts[static_cast<std::size_t> (w.chordIndex)] + static_cast<double> (w.start) / WrittenNote::kTicksPerBeat,
                                static_cast<double> (w.length) / WrittenNote::kTicksPerBeat });
    return melody;
}

void ReharmPanel::refresh()
{
    const auto& progression = state.getProgression();
    const int n = state.getDivisions();
    const int selected = selectedChord();

    cards.clear();
    hovered = heard = -1;

    if (selected < 0)
    {
        contextText = juce::String::fromUTF8 ("Ajoutez des accords pour les réharmoniser.");
        layoutCards();
        repaint();
        return;
    }

    theory::ReharmRequest request;
    request.home = keyFromScale (state.getKey());
    request.selected = selected;
    request.divisions = n;
    request.maxProposals = 18;

    // The reharmoniser counts in whole beats: quarter notes, or eighths (or shorter) when a chord
    // does not last a whole number of quarters (6/8: a dotted quarter is 3 eighths).
    unitTicks = theory::kTicksPerQuarter;
    for (const auto& pc : progression)
        unitTicks = std::gcd (unitTicks, pc.ticks);
    unitTicks = juce::jmax (1, unitTicks);
    const double unitsPerQuarter = static_cast<double> (theory::kTicksPerQuarter) / unitTicks;
    request.melody = writtenMelody();
    for (auto& m : request.melody)
    {
        m.start *= unitsPerQuarter;
        m.beats *= unitsPerQuarter;
    }
    for (const auto& pc : progression)
    {
        request.chords.push_back (pc.chord);
        request.inversions.push_back (inversionOf (pc.chord, pc.notes, n));
        request.beats.push_back (pc.ticks / unitTicks);
    }

    const auto result = theory::suggestReharmonizations (request);
    for (const auto& p : result.proposals)
    {
        Card card { p, {}, {}, {}, {}, {} };
        std::vector<int> previous = p.first > 0 ? progression[static_cast<std::size_t> (p.first - 1)].notes : std::vector<int>();
        for (const auto& rc : p.chords)
        {
            std::vector<int> notes;
            if (rc.keptFrom >= 0)
                notes = progression[static_cast<std::size_t> (rc.keptFrom)].notes;
            else
                notes = voiceChord (theory::Chord (rc.chord.root().convertedTo (n), rc.chord.quality()), rc.bass.convertedTo (n), previous);
            card.notes.push_back (notes);
            previous = notes;
        }
        cards.push_back (std::move (card));
    }

    const auto& current = progression[static_cast<std::size_t> (selected)];
    contextText = juce::String::fromUTF8 ("Autour de ") + utf8 (current.symbol);
    if (result.current)
        contextText << " (" << utf8 (result.current->numeral()) << ")";
    contextText << " en " << keyName (result.localKey);
    if (! request.melody.empty())
        contextText << juce::String::fromUTF8 (", avec la mélodie");

    layoutCards();
    repaint();
}

void ReharmPanel::layoutCards()
{
    const int height = juce::jmax (40, viewport.getHeight() - viewport.getScrollBarThickness() - 2);
    int x = 0;
    for (auto& c : cards)
    {
        c.bounds = { x, 0, kCardWidth, height };
        c.insertBounds = c.bounds.withTrimmedLeft (kCardWidth - kInsertSize - 4).withTrimmedTop (4).withSize (kInsertSize, kInsertSize);
        auto buttons = c.bounds.reduced (7, 0).withTrimmedBottom (8);
        buttons = buttons.removeFromBottom (16);
        c.beforeBounds = buttons.removeFromLeft (50);
        buttons.removeFromLeft (4);
        c.afterBounds = buttons.removeFromLeft (50);
        x += kCardWidth + kCardGap;
    }
    cardsView.setSize (juce::jmax (x - kCardGap, viewport.getWidth()), height);
    cardsView.repaint();
}

void ReharmPanel::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (kHeaderHeight + 2));
    layoutCards();
}

void ReharmPanel::paint (juce::Graphics& g)
{
    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    const int shown = hovered >= 0 ? hovered : heard;
    g.setFont (juce::FontOptions (12.0f));
    if (juce::isPositiveAndBelow (shown, static_cast<int> (cards.size())))
    {
        const auto& p = cards[static_cast<std::size_t> (shown)].proposal;
        const auto& progression = state.getProgression();

        // What is replaced, then why.
        juce::String replaced;
        for (int i = p.first; i <= p.last && i < static_cast<int> (progression.size()); ++i)
            replaced << (replaced.isEmpty() ? "" : " ") << utf8 (progression[static_cast<std::size_t> (i)].symbol);
        juce::String lead = utf8 (p.label) + juce::String::fromUTF8 (" (remplace ") + replaced + ")";
        if (p.melodyFit >= 0.0)
            lead << juce::String::fromUTF8 (" · mélodie ") << juce::roundToInt (p.originalFit * 100.0) << juce::String::fromUTF8 (" % → ")
                 << juce::roundToInt (p.melodyFit * 100.0) << " %";
        lead << " : ";
        g.setColour (familyColour (theory::familyOf (p.technique)));
        const int leadWidth = juce::jmin (header.getWidth() / 2, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), lead) + 4);
        g.drawText (lead, header.removeFromLeft (leadWidth), juce::Justification::centredLeft, true);
        g.setColour (colours::text);
        g.drawFittedText (utf8 (p.reason), header, juce::Justification::centredLeft, 1, 0.8f);
    }
    else
    {
        g.setColour (colours::textDim);
        g.drawText (contextText + juce::String::fromUTF8 ("  ·  clic : avant puis après  ·  + ou double-clic : remplacer"),
                    header, juce::Justification::centredLeft, true);
    }

    if (cards.empty() && ! state.getProgression().empty())
    {
        g.setColour (colours::textDim);
        g.drawText (juce::String::fromUTF8 ("Aucune réharmonisation pour cet accord."), viewport.getBounds(), juce::Justification::centredLeft);
    }
}

void ReharmPanel::Cards::paint (juce::Graphics& g)
{
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
    {
        const auto& card = panel.cards[i];
        const auto& p = card.proposal;
        const auto colour = familyColour (theory::familyOf (p.technique));
        const bool isHovered = static_cast<int> (i) == panel.hovered;
        const bool isHeard = static_cast<int> (i) == panel.heard;
        auto r = card.bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isHeard ? colour : colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 5.0f, isHeard ? 2.0f : 1.0f);

        // Score bar along the bottom.
        const auto bar = card.bounds.toFloat().reduced (6.0f, 0.0f).removeFromBottom (5.0f).withTrimmedBottom (2.0f);
        g.setColour (colours::dim);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (colour.withAlpha (0.8f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * static_cast<float> (p.score)), 1.5f);

        auto content = card.bounds.reduced (7, 3).withTrimmedBottom (26);
        auto top = content.removeFromTop (20);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawFittedText (utf8 (p.symbols()), top.withTrimmedRight (kInsertSize + 2), juce::Justification::centredLeft, 1, 0.6f);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (utf8 (p.numerals()), content.removeFromTop (15), juce::Justification::centredLeft, 1, 0.7f);

        g.setColour (colour);
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (utf8 (p.label), content, juce::Justification::topLeft, 1, 0.8f);

        // "Avant" / "Après" buttons, and the melody fit on the right.
        const bool beforeLit = isHeard && panel.heardVersion == Version::before;
        const bool afterLit = isHeard && panel.heardVersion == Version::after;
        for (const auto& [bounds, text, lit] : { std::tuple { card.beforeBounds, juce::String ("Avant"), beforeLit },
                                                 std::tuple { card.afterBounds, juce::String::fromUTF8 ("Apr\xc3\xa8s"), afterLit } })
        {
            const auto b = bounds.toFloat();
            g.setColour (lit ? colour : colours::dim.withAlpha (isHovered ? 1.0f : 0.7f));
            g.fillRoundedRectangle (b, 3.0f);
            g.setColour (lit ? colours::background : colours::text);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (text, bounds, juce::Justification::centred);
        }
        if (p.melodyFit >= 0.0)
        {
            const auto fitArea = card.bounds.reduced (7, 0).withTrimmedBottom (8).removeFromBottom (16).withTrimmedLeft (108);
            const bool worse = p.melodyFit < p.originalFit - 0.05;
            g.setColour (worse ? juce::Colour (0xffffb74d) : colours::textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 ("\xe2\x99\xaa ") + juce::String (juce::roundToInt (p.melodyFit * 100.0)) + " %", fitArea,
                        juce::Justification::centredRight);
        }

        // "+" replace button.
        const auto plus = card.insertBounds.toFloat();
        g.setColour (isHovered ? colour : colours::dim);
        g.fillEllipse (plus);
        g.setColour (isHovered ? colours::background : colours::text);
        const auto c = plus.getCentre();
        g.fillRect (juce::Rectangle<float> (9.0f, 2.0f).withCentre (c));
        g.fillRect (juce::Rectangle<float> (2.0f, 9.0f).withCentre (c));
    }
}

int ReharmPanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
        if (panel.cards[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void ReharmPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    panel.setHovered (i);
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void ReharmPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void ReharmPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0)
        return;
    const auto& card = panel.cards[static_cast<std::size_t> (i)];
    const auto pos = e.getPosition();
    if (card.insertBounds.expanded (2).contains (pos))
        panel.apply (i);
    else if (card.beforeBounds.contains (pos))
        panel.preview (i, Version::before);
    else if (card.afterBounds.contains (pos))
        panel.preview (i, Version::after);
    else
        panel.preview (i, Version::both);
}

void ReharmPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0)
        return;
    const auto& card = panel.cards[static_cast<std::size_t> (i)];
    const auto pos = e.getPosition();
    if (! card.insertBounds.expanded (2).contains (pos) && ! card.beforeBounds.contains (pos) && ! card.afterBounds.contains (pos))
        panel.apply (i);
}

void ReharmPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    repaint();
    cardsView.repaint();
}

void ReharmPanel::preview (int index, Version version)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    const auto& card = cards[static_cast<std::size_t> (index)];
    const auto& p = card.proposal;
    const auto& progression = state.getProgression();
    const double beat = secondsPerBeat ? juce::jlimit (0.15, 2.0, secondsPerBeat()) : 0.5;
    const auto melody = writtenMelody();

    double spanStart = 0.0; // in quarter notes, from the start of the progression
    for (int i = 0; i < p.first; ++i)
        spanStart += progression[static_cast<std::size_t> (i)].beats();
    double spanBeats = 0.0;
    for (int i = p.first; i <= p.last; ++i)
        spanBeats += progression[static_cast<std::size_t> (i)].beats();
    const auto proposalBeats = [this] (const theory::ReharmChord& rc) { return static_cast<double> (rc.beats * unitTicks) / theory::kTicksPerQuarter; };

    // Context: up to two beats of the chord before and of the chord after.
    const double beforeBeats = p.first > 0 ? juce::jmin (2.0, progression[static_cast<std::size_t> (p.first - 1)].beats()) : 0.0;
    const double afterBeats = p.last + 1 < static_cast<int> (progression.size()) ? juce::jmin (2.0, progression[static_cast<std::size_t> (p.last + 1)].beats()) : 0.0;
    const double windowStart = spanStart - beforeBeats, windowEnd = spanStart + spanBeats + afterBeats;

    // Plays one version from `at` seconds; returns its length.
    const auto playVersion = [&] (bool reharmonised, double at)
    {
        double t = at;
        if (beforeBeats > 0)
        {
            playNotes (*this, state, progression[static_cast<std::size_t> (p.first - 1)].notes, std::nullopt, 0.7f, t, beforeBeats * beat * 0.97);
            t += beforeBeats * beat;
        }
        if (reharmonised)
            for (std::size_t k = 0; k < p.chords.size(); ++k)
            {
                playNotes (*this, state, card.notes[k], std::nullopt, 0.75f, t, proposalBeats (p.chords[k]) * beat * 0.97);
                t += proposalBeats (p.chords[k]) * beat;
            }
        else
            for (int i = p.first; i <= p.last; ++i)
            {
                const auto& pc = progression[static_cast<std::size_t> (i)];
                playNotes (*this, state, pc.notes, std::nullopt, 0.75f, t, pc.beats() * beat * 0.97);
                t += pc.beats() * beat;
            }
        if (afterBeats > 0)
        {
            playNotes (*this, state, progression[static_cast<std::size_t> (p.last + 1)].notes, std::nullopt, 0.7f, t, afterBeats * beat * 1.5);
            t += afterBeats * beat;
        }
        for (const auto& m : melody)
        {
            const double from = juce::jmax (windowStart, m.start), to = juce::jmin (windowEnd, m.end());
            if (to > from + 1.0e-6)
                playNotes (*this, state, { m.note }, std::nullopt, 0.8f, at + (from - windowStart) * beat, (to - from) * beat * 0.95);
        }
        return t - at;
    };

    if (version == Version::before)
        playVersion (false, 0.0);
    else if (version == Version::after)
        playVersion (true, 0.0);
    else
    {
        const double length = playVersion (false, 0.0);
        playVersion (true, length + 0.6);
    }

    heard = index;
    heardVersion = version;
    repaint();
    cardsView.repaint();
}

void ReharmPanel::apply (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    const auto card = cards[static_cast<std::size_t> (index)]; // refresh() rebuilds the cards
    const auto& p = card.proposal;
    const int n = state.getDivisions();
    const auto& progression = state.getProgression();

    std::vector<ProgressionChord> chords;
    for (std::size_t k = 0; k < p.chords.size(); ++k)
    {
        const auto& rc = p.chords[k];
        if (rc.keptFrom >= 0)
        {
            auto kept = progression[static_cast<std::size_t> (rc.keptFrom)];
            kept.ticks = rc.beats * unitTicks;
            chords.push_back (std::move (kept));
            continue;
        }
        ProgressionChord chord { theory::Chord (rc.chord.root().convertedTo (n), rc.chord.quality()), card.notes[k], rc.numeral, rc.symbol };
        chord.ticks = rc.beats * unitTicks;
        chords.push_back (std::move (chord));
    }

    if (onWillPlay)
        onWillPlay();
    state.replaceChords (p.first, p.last, std::move (chords));
    state.setSelectedChordIndex (p.first);
}

} // namespace mbox::composition
