#include "NextChordPanel.h"

#include "../SoundSupport.h"
#include "TensionPanel.h"
#include "../Widget.h"

#include <algorithm>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 20;
    constexpr int kCardWidth = 124, kCardGap = 6, kInsertSize = 20;

    juce::Colour kindColour (theory::SuggestionKind kind)
    {
        using K = theory::SuggestionKind;
        switch (kind)
        {
            case K::Start:               return juce::Colour (0xff81c784);
            case K::Cadence:             return juce::Colour (0xff81c784); // green: resolution
            case K::Functional:          return juce::Colour (0xff4fc3f7); // blue
            case K::Borrowed:            return juce::Colour (0xffba68c8); // purple: modal mixture
            case K::Chromatic:           return juce::Colour (0xfff06292); // pink
            case K::SecondaryDominant:   return juce::Colour (0xffffb74d); // orange
            case K::TritoneSubstitution: return juce::Colour (0xffff8a65); // coral
            case K::Modulation:          return juce::Colour (0xffffd54f); // yellow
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

    // Chord tone sitting in the bass of `notes` (0 = root), or 0 if the bass is not a chord tone.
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
} // namespace

NextChordPanel::NextChordPanel (AppState& s) : state (s)
{
    viewport.setViewedComponent (&cardsView, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
    refresh();
}

int NextChordPanel::insertAfterIndex() const
{
    const int size = static_cast<int> (state.getProgression().size());
    const int selected = state.getSelectedChordIndex();
    return juce::isPositiveAndBelow (selected, size) ? selected : size - 1;
}

void NextChordPanel::refresh()
{
    const auto& progression = state.getProgression();
    const int n = state.getDivisions();
    const int after = insertAfterIndex();

    theory::SuggestionRequest request;
    request.home = keyFromScale (state.getKey());
    request.after = after;
    request.maxSuggestions = 12;
    for (const auto& pc : progression)
    {
        request.chords.push_back (pc.chord);
        request.inversions.push_back (inversionOf (pc.chord, pc.notes, n));
    }
    const auto result = theory::suggestNextChords (request); // for the context line

    // The same suggestions measured in context (and ranked by the curve when it is followed).
    theory::TensionRequest tensionRequest;
    tensionRequest.chords = voicedProgression (state);
    tensionRequest.after = after;
    tensionRequest.home = request.home;
    tensionRequest.tuning = state.getTuning();
    tensionRequest.settings = tensionSettings (*this, state);
    tensionRequest.maxSuggestions = 12;
    target.reset();
    if (const auto& curve = state.getTensionCurve(); followCurve && ! curve.empty())
    {
        const auto starts = chordStartBeats (state);
        const double slotBeats = after >= 0 ? progression[static_cast<std::size_t> (after)].beats() : 4.0;
        target = curve.over (starts[static_cast<std::size_t> (after + 1)], slotBeats);
    }
    tensionRequest.target = target;

    cards.clear();
    for (auto& t : theory::suggestForTension (tensionRequest))
        cards.push_back ({ std::move (t.suggestion), std::move (t.notes), std::move (t.tension), {}, {} });

    if (after < 0)
    {
        contextText = juce::String::fromUTF8 ("Premier accord en ") + keyName (result.context.localKey);
    }
    else
    {
        const auto& current = progression[static_cast<std::size_t> (after)];
        contextText = juce::String::fromUTF8 ("Après ") + utf8 (current.symbol);
        if (result.context.current)
            contextText << " (" << utf8 (result.context.current->numeral()) << ")";
        else
            contextText << juce::String::fromUTF8 (" (accord étranger)");
        contextText << " en " << keyName (result.context.localKey);
        if (after + 1 < static_cast<int> (progression.size()))
            contextText << ", avant " << utf8 (progression[static_cast<std::size_t> (after + 1)].symbol);
    }

    if (target)
        contextText << juce::String::fromUTF8 ("  ·  suit la courbe (tension voulue ") << juce::String (*target, 2).replaceCharacter ('.', ',') << ")";

    hovered = heard = -1;
    layoutCards();
    repaint();
}

void NextChordPanel::setFollowCurve (bool follow)
{
    if (follow == followCurve)
        return;
    followCurve = follow;
    refresh();
}

void NextChordPanel::layoutCards()
{
    const int height = juce::jmax (40, viewport.getHeight() - viewport.getScrollBarThickness() - 2);
    int x = 0;
    for (auto& c : cards)
    {
        c.bounds = { x, 0, kCardWidth, height };
        c.insertBounds = c.bounds.withTrimmedLeft (kCardWidth - kInsertSize - 4).withTrimmedTop (4).withSize (kInsertSize, kInsertSize);
        x += kCardWidth + kCardGap;
    }
    cardsView.setSize (juce::jmax (x - kCardGap, viewport.getWidth()), height);
    cardsView.repaint();
}

void NextChordPanel::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (kHeaderHeight + 2));
    layoutCards();
}

void NextChordPanel::paint (juce::Graphics& g)
{
    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    if (titleVisible)
    {
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        const juce::String title = juce::String::fromUTF8 ("Prochain accord");
        g.drawText (title, header.removeFromLeft (118), juce::Justification::centredLeft);
    }

    // The hovered (or last heard) suggestion's reason, else what the suggestions follow.
    const int shown = hovered >= 0 ? hovered : heard;
    g.setFont (juce::FontOptions (12.0f));
    if (juce::isPositiveAndBelow (shown, static_cast<int> (cards.size())))
    {
        const auto& s = cards[static_cast<std::size_t> (shown)].suggestion;
        g.setColour (kindColour (s.kind));
        g.drawText (utf8 (s.symbol) + juce::String::fromUTF8 (" · ") + utf8 (s.label) + " : ", header.removeFromLeft (juce::jmin (260, header.getWidth() / 3)),
                    juce::Justification::centredRight, true);
        const auto& t = cards[static_cast<std::size_t> (shown)].tension;
        g.setColour (colours::text);
        g.drawText (utf8 (s.reason) + juce::String::fromUTF8 ("  ·  tension ") + juce::String (t.total, 2).replaceCharacter ('.', ',')
                        + juce::String::fromUTF8 (" (rugosité ") + juce::String (t.sensory, 2).replaceCharacter ('.', ',')
                        + ", tonale " + juce::String (t.tonal, 2).replaceCharacter ('.', ',') + ")",
                    header, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour (colours::textDim);
        g.drawText (contextText + juce::String::fromUTF8 ("  ·  clic : écouter  ·  + ou double-clic : insérer"),
                    header, juce::Justification::centredLeft, true);
    }

    if (cards.empty())
    {
        g.setColour (colours::textDim);
        g.drawText (juce::String::fromUTF8 ("Aucune suggestion pour cet accord."), viewport.getBounds(), juce::Justification::centredLeft);
    }
}

void NextChordPanel::Cards::paint (juce::Graphics& g)
{
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
    {
        const auto& card = panel.cards[i];
        const auto& s = card.suggestion;
        const auto colour = kindColour (s.kind);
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
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * static_cast<float> (s.score)), 1.5f);

        auto content = card.bounds.reduced (7, 4).withTrimmedBottom (6);
        auto top = content.removeFromTop (22);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawFittedText (utf8 (s.symbol), top.withTrimmedRight (kInsertSize + 2), juce::Justification::centredLeft, 1, 0.7f);

        // Roman numeral in the piece's key; a modulation also names its new key.
        juce::String numeral = utf8 (s.homeNumeral.empty() ? s.numeral : s.homeNumeral);
        if (s.modulatesTo)
            numeral << juce::String::fromUTF8 ("  → ") << utf8 (s.modulatesTo->tonic.name (s.modulatesTo->prefersFlats()))
                    << (s.modulatesTo->mode == theory::Mode::Minor ? "m" : "");
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (numeral, content.removeFromTop (16).withTrimmedRight (kInsertSize - 4), juce::Justification::centredLeft, true);

        g.setColour (colour);
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (utf8 (s.label), content.withTrimmedRight (kInsertSize - 4), juce::Justification::topLeft, 2, 0.85f);

        // Tension gauge under the "+": how tense the chord is there, yellow tick = the curve's target.
        {
            const auto gauge = juce::Rectangle<float> (card.insertBounds.toFloat().getCentreX() - 2.5f, card.insertBounds.toFloat().getBottom() + 5.0f, 5.0f, 0.0f)
                                   .withBottom (bar.getY() - 4.0f);
            g.setColour (colours::dim);
            g.fillRoundedRectangle (gauge, 2.0f);
            g.setColour (colours::text.withAlpha (0.75f));
            g.fillRoundedRectangle (gauge.withTop (gauge.getBottom() - gauge.getHeight() * static_cast<float> (card.tension.total)), 2.0f);
            if (panel.target)
            {
                const float y = gauge.getBottom() - gauge.getHeight() * static_cast<float> (*panel.target);
                g.setColour (juce::Colour (0xffffd54f));
                g.fillRect (juce::Rectangle<float> (gauge.getX() - 3.0f, y - 1.0f, gauge.getWidth() + 6.0f, 2.0f));
            }
        }

        // "+" insert button.
        const auto plus = card.insertBounds.toFloat();
        g.setColour (isHovered ? colour : colours::dim);
        g.fillEllipse (plus);
        g.setColour (isHovered ? colours::background : colours::text);
        const auto c = plus.getCentre();
        g.fillRect (juce::Rectangle<float> (9.0f, 2.0f).withCentre (c));
        g.fillRect (juce::Rectangle<float> (2.0f, 9.0f).withCentre (c));
    }
}

int NextChordPanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
        if (panel.cards[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void NextChordPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    panel.setHovered (cardAt (e.getPosition()));
    const int i = cardAt (e.getPosition());
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void NextChordPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void NextChordPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0)
        return;
    if (panel.cards[static_cast<std::size_t> (i)].insertBounds.expanded (2).contains (e.getPosition()))
        panel.insert (i);
    else
        panel.preview (i);
}

void NextChordPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i >= 0 && ! panel.cards[static_cast<std::size_t> (i)].insertBounds.expanded (2).contains (e.getPosition()))
        panel.insert (i);
}

void NextChordPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    repaint(); // header + cards
    cardsView.repaint();
}

void NextChordPanel::preview (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    // The current chord, then the suggestion: the motion is what is being chosen.
    double start = 0.0;
    const auto& progression = state.getProgression();
    if (const int after = insertAfterIndex(); after >= 0 && ! progression[static_cast<std::size_t> (after)].notes.empty())
    {
        playNotes (*this, state, progression[static_cast<std::size_t> (after)].notes, std::nullopt, 0.7f, 0.0, 0.85);
        start = 0.9;
    }
    playNotes (*this, state, cards[static_cast<std::size_t> (index)].notes, std::nullopt, 0.75f, start, 1.6);

    heard = index;
    repaint();
    cardsView.repaint();
}

void NextChordPanel::insert (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    const auto card = cards[static_cast<std::size_t> (index)]; // refresh() below rebuilds the cards
    const auto& s = card.suggestion;
    const int n = state.getDivisions();
    const int after = insertAfterIndex();
    const auto& progression = state.getProgression();

    ProgressionChord chord { theory::Chord (s.chord.root().convertedTo (n), s.chord.quality()),
                             card.notes,
                             s.homeNumeral.empty() ? s.numeral : s.homeNumeral,
                             s.symbol };
    if (after >= 0)
        chord.ticks = progression[static_cast<std::size_t> (after)].ticks; // keep the harmonic rhythm

    state.insertChord (after + 1, chord);
    state.setSelectedChordIndex (after + 1); // the next suggestions follow on from it
}

} // namespace mbox::composition
