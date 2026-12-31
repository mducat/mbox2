#include "LibraryPanel.h"

#include "../../state/CompositionPerformance.h"
#include "../SoundSupport.h"
#include "../Widget.h"
#include "ChordTextDialog.h"

#include <mbox/rhythm/Rhythm.h>

#include <algorithm>

namespace mbox::composition
{

namespace
{
    constexpr int kBoxHeight = 26, kHintHeight = 20, kHeadingHeight = 26, kGap = 5;
    constexpr int kPadX = 10, kPadY = 6, kLine = 16, kButtonHeight = 22;
    constexpr int kAllGenres = 1;

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::Colour genreColour (theory::PieceGenre genre)
    {
        switch (genre)
        {
            case theory::PieceGenre::Baroque:     return juce::Colour (0xffffb74d); // orange
            case theory::PieceGenre::Classical:   return juce::Colour (0xff4fc3f7); // blue
            case theory::PieceGenre::Romantic:    return juce::Colour (0xfff06292); // pink
            case theory::PieceGenre::Ragtime:     return juce::Colour (0xffffd54f); // yellow
            case theory::PieceGenre::Traditional: return juce::Colour (0xff81c784); // green
            case theory::PieceGenre::Style:       return juce::Colour (0xffba68c8); // purple
        }
        return colours::accent;
    }

    juce::AttributedString wrapped (const juce::String& words, const juce::Font& font, juce::Colour colour)
    {
        juce::AttributedString text;
        text.append (words, font, colour);
        text.setWordWrap (juce::AttributedString::byWord);
        return text;
    }

    juce::AttributedString titleOf (const theory::LibraryPiece& piece)
    {
        return wrapped (loc (piece.title), juce::FontOptions (14.0f, juce::Font::bold), colours::text);
    }

    juce::AttributedString descriptionOf (const theory::LibraryPiece& piece)
    {
        return wrapped (loc (piece.description), juce::FontOptions (12.0f), colours::text.withAlpha (0.8f));
    }

    int heightOf (const juce::AttributedString& words, int width)
    {
        juce::TextLayout text;
        text.createLayout (words, static_cast<float> (juce::jmax (40, width)));
        return static_cast<int> (std::ceil (text.getHeight())) + 2;
    }

    juce::String factsOf (const theory::LibraryPiece& piece)
    {
        const auto tonic = theory::PitchClass::fromName (piece.tonic).value_or (theory::PitchClass (0));
        const theory::Key key { tonic, piece.mode };
        int ticks = 0;
        for (const auto& c : theory::libraryChords (piece).chords)
            ticks += c.ticks;
        const int bars = ticks / juce::jmax (1, piece.meter.barTicks());
        return loc (piece.mode == theory::Mode::Major ? "{0} majeur" : "{0} mineur", utf8 (tonic.name (key.prefersFlats())))
             + utf8 (" · ") + juce::String (piece.meter.text()) + utf8 (" · ") + loc ("{0} mesures", bars);
    }

    /**
        The chords of a piece voiced by the app, on their written roots: typed
        chords are built on the closest step to the 12-TET root, Db for C# in 31-TET.
    */
    std::vector<ProgressionChord> spelledChords (const AppState& target, const theory::ParsedProgression& parsed)
    {
        auto chords = voiceTypedChords (target, parsed, {});
        const int n = target.getDivisions();
        const auto stepOf = [n] (const theory::SpelledPitchClass& p) { return theory::PitchClass (theory::libraryNoteIn ({ p, 4 }, n), n); };
        const auto moved = [n] (theory::PitchClass from, theory::PitchClass to)
        {
            const int up = from.intervalTo (to);
            return up > n / 2 ? up - n : up;
        };
        for (std::size_t i = 0; i < chords.size() && i < parsed.chords.size(); ++i)
        {
            const auto& symbol = parsed.chords[i].symbol;
            if (! symbol.writtenRoot || ! symbol.writtenBass)
                continue;
            auto& c = chords[i];
            const auto root = stepOf (*symbol.writtenRoot), bass = stepOf (*symbol.writtenBass);
            const int up = moved (symbol.root.convertedTo (n), root), bassUp = moved (symbol.bassIn (n), bass);
            if (up == 0 && bassUp == 0)
                continue;
            for (std::size_t k = 0; k < c.notes.size(); ++k)
                c.notes[k] += k == 0 ? bassUp : up;
            c.chord = theory::Chord (root, c.chord.quality());
            c.degree = degreeInKey (target, c.chord, symbol.bass ? std::optional (bass) : std::nullopt);
        }
        return chords;
    }

    /** The chords of a piece: the voicings and strokes of the original, or voicings of the app when there is none to follow. */
    std::vector<ProgressionChord> voicedChords (const AppState& target, const theory::LibraryPiece& piece)
    {
        auto chords = spelledChords (target, theory::libraryChords (piece));
        const auto voicings = theory::libraryVoicings (piece);
        const int n = target.getDivisions();
        for (std::size_t i = 0; i < chords.size() && i < voicings.size(); ++i)
        {
            const auto& original = voicings[i];
            std::vector<int> notes;
            for (const auto& note : original.written)
                notes.push_back (theory::libraryNoteIn (note, n));

            // One or two notes don't show a chord: the voicing of the app completes them, unplayed.
            const auto shown = notes.size() >= 3 ? notes : [&]
            {
                auto all = chords[i].notes;
                all.insert (all.end(), notes.begin(), notes.end());
                std::sort (all.begin(), all.end());
                all.erase (std::unique (all.begin(), all.end()), all.end());
                return all;
            }();

            auto strokes = original.strokes;
            for (auto& s : strokes)
            {
                std::uint32_t struck = 0;
                for (std::size_t k = 0; k < notes.size(); ++k)
                    if ((s.notes >> k & 1u) != 0)
                        struck |= std::uint32_t { 1 } << (std::lower_bound (shown.begin(), shown.end(), notes[k]) - shown.begin());
                s.notes = struck;
            }
            chords[i].notes = shown;
            chords[i].strokes = std::move (strokes);
        }
        return chords;
    }

    /** A line of the library as notes written over the chords: a note held across two chords is two notes, tied. */
    std::vector<WrittenNote> writtenOver (const std::vector<theory::LibraryNote>& line, const std::vector<int>& chordStarts, const theory::Tuning& tuning)
    {
        const int n = tuning.divisions();
        std::vector<WrittenNote> written;
        for (const auto& note : line)
        {
            const int pitch = theory::libraryNoteIn (note.written, n);
            for (int start = note.start; start < note.end();)
            {
                const auto next = std::upper_bound (chordStarts.begin(), chordStarts.end(), start);
                if (next == chordStarts.begin() || next == chordStarts.end())
                    break; // past the last chord
                const int end = juce::jmin (note.end(), *next);
                written.push_back ({ pitch, static_cast<int> (next - chordStarts.begin()) - 1, start - *(next - 1), end - start, end < note.end() });
                start = end;
            }
        }
        return written;
    }

    /** Writes a piece in an empty state. */
    void writePiece (AppState& target, const theory::LibraryPiece& piece)
    {
        target.setKey (theory::PitchClass::fromName (piece.tonic).value_or (theory::PitchClass (0)),
                       piece.mode == theory::Mode::Major ? theory::scales::major : theory::scales::naturalMinor);
        target.setTimeSignature (piece.meter);
        target.setAccompaniment (piece.texture.empty() ? piece.accompaniment : theory::AccompanimentStyle::written);

        auto rhythms = target.getRhythm();
        const auto& grooves = rhythm::grooves();
        if (const auto groove = std::find_if (grooves.begin(), grooves.end(), [&] (const auto& g) { return g.name == piece.groove; }); groove != grooves.end())
        {
            rhythms = rhythm::fromGroove (*groove);
            // The piece has a bass of its own.
            std::erase_if (rhythms.voices, [] (const rhythm::Voice& v) { return v.sound.kind == rhythm::VoiceSound::Kind::chordRoot; });
            rhythms.withComposition = true;
        }
        rhythms.tempo = static_cast<double> (piece.tempo) * piece.meter.beatTicks() / theory::kTicksPerQuarter;
        target.setTempo (rhythms.tempo);
        target.setRhythm (std::move (rhythms));

        target.appendChords (voicedChords (target, piece));
        const auto starts = target.chordStartTicks();
        target.setWrittenLine (WrittenVoice::melody, writtenOver (theory::parseLibraryLine (piece.melody, piece.meter).notes, starts, target.getTuning()));
        target.setWrittenLine (WrittenVoice::bass, writtenOver (theory::parseLibraryLine (piece.bass, piece.meter).notes, starts, target.getTuning()));

        GeneratedLineSettings shown;
        shown.enabled = shown.written = true;
        target.setCounterLine (shown);
        target.setBassLine (shown);
        target.setSelectedChordIndex (0);
    }
} // namespace

SpaceContent libraryPieceContent (const AppState& state, const theory::LibraryPiece& piece)
{
    AppState page;
    page.setTuning (state.getTuning());
    writePiece (page, piece);
    auto content = *page.getSpaceContent (Project::kPiece);
    content.tempo = page.getTempo(); // its own, whatever the project's
    return content;
}

int openLibraryPiece (AppState& state, const theory::LibraryPiece& piece)
{
    const AppState::NamedUndoStep step (state, juce::String (loc ("ouvrir « {0} »", loc (piece.title))).toStdString());
    const int section = state.addSection (juce::String (loc (piece.title)).toStdString(), libraryPieceContent (state, piece));
    state.openSpace (section);
    return section;
}

LibraryPanel::LibraryPanel (AppState& s) : state (s)
{
    for (const auto style : theory::kPieceStyles)
        styleBox.addItem (utf8 (theory::pieceStyleName (style)), 1 + static_cast<int> (style));
    styleBox.setSelectedId (1, juce::dontSendNotification);
    styleBox.setTooltip (loc ("Style du morceau à inventer"));
    addAndMakeVisible (styleBox);

    generateButton.setButtonText (loc ("Générer"));
    generateButton.setTooltip (loc ("Invente un petit morceau complet dans ce style (accords, rythme, mélodie, basse) et le joue : un autre à chaque clic"));
    generateButton.onClick = [this] { generate(); };
    addAndMakeVisible (generateButton);

    genreBox.addItem (loc ("Tous les genres"), kAllGenres);
    for (const auto genre : theory::kPieceGenres)
        genreBox.addItem (utf8 (theory::genreName (genre)), kAllGenres + 1 + static_cast<int> (genre));
    genreBox.setSelectedId (kAllGenres, juce::dontSendNotification);
    genreBox.setTooltip (loc ("Genre des morceaux affichés"));
    genreBox.onChange = [this] { refresh(); };
    addAndMakeVisible (genreBox);
    rebuildCards();
}

void LibraryPanel::refresh()
{
    rebuildCards(); // the note naming may have changed
    if (onHeightChanged)
        onHeightChanged();
}

void LibraryPanel::rebuildCards()
{
    setHovered (-1, false);
    cards.clear();
    if (generated)
        cards.push_back ({ &*generated, factsOf (*generated), 0, 0, {}, {} });
    const int genre = genreBox.getSelectedId() - kAllGenres - 1;
    for (const auto& p : theory::pieceLibrary())
        if (genre < 0 || static_cast<int> (p.genre) == genre)
            cards.push_back ({ &p, factsOf (p), 0, 0, {}, {} });
    resized();
    repaint();
}

int LibraryPanel::layout (int width, std::vector<Card>& items, std::vector<Heading>& titles) const
{
    titles.clear();
    const int buttonWidth = juce::jmax (70, juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (12.5f), loc ("Ouvrir")) + 22);
    const auto addHeading = [&] (const juce::String& text, juce::Colour colour, int& y)
    {
        titles.push_back ({ text, colour, { 0, y, width, kHeadingHeight } });
        y += kHeadingHeight;
    };
    const auto place = [&] (Card& card, int& y)
    {
        card.titleHeight = heightOf (titleOf (*card.piece), width - 2 * kPadX);
        card.descriptionHeight = heightOf (descriptionOf (*card.piece), width - 2 * kPadX);
        card.bounds = { 0, y, width, 2 * kPadY + card.titleHeight + kLine + card.descriptionHeight + kButtonHeight + 3 };
        card.openBounds = { width - kPadX - buttonWidth, card.bounds.getBottom() - kPadY - kButtonHeight + 2, buttonWidth, kButtonHeight };
        y = card.bounds.getBottom() + kGap;
    };

    int y = 0;
    addHeading (loc ("Inventer un morceau"), genreColour (theory::PieceGenre::Style), y);
    y += kBoxHeight + kGap;
    auto card = items.begin();
    if (generated && card != items.end())
        place (*card++, y);

    y += kGap;
    addHeading (loc ("Morceaux connus et exemples"), colours::text, y);
    y += kBoxHeight + kHintHeight;
    const theory::LibraryPiece* previous = nullptr;
    for (; card != items.end(); ++card)
    {
        const auto genre = card->piece->genre;
        if (previous == nullptr || previous->genre != genre)
            addHeading (utf8 (theory::genreName (genre)), genreColour (genre), y);
        previous = card->piece;
        place (*card, y);
    }
    return y;
}

int LibraryPanel::heightForWidth (int width) const
{
    auto items = cards;
    std::vector<Heading> titles;
    return layout (width, items, titles);
}

void LibraryPanel::resized()
{
    layout (getWidth(), cards, headings);
    auto line = juce::Rectangle<int> (0, kHeadingHeight, getWidth(), kBoxHeight);
    const int buttonWidth = juce::jmax (90, juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (14.0f), generateButton.getButtonText()) + 24);
    generateButton.setBounds (line.removeFromRight (buttonWidth));
    styleBox.setBounds (line.withTrimmedRight (6));
    genreBox.setBounds (0, headings[1].bounds.getBottom(), getWidth(), kBoxHeight);
}

void LibraryPanel::paint (juce::Graphics& g)
{
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (loc ("Clic : écouter  ·  « Ouvrir » : dans une nouvelle section"), 0, genreBox.getBottom() + 1, getWidth(), kHintHeight - 2,
                      juce::Justification::centredLeft, 1, 0.7f);

    for (const auto& h : headings)
    {
        g.setColour (h.colour);
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawFittedText (h.text, h.bounds.withTrimmedTop (4), juce::Justification::centredLeft, 1, 0.7f);
    }

    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        const auto& card = cards[i];
        const auto& p = *card.piece;
        const auto colour = genreColour (p.genre);
        const bool isHovered = static_cast<int> (i) == hovered, isHeard = card.piece == heard;
        const auto r = card.bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.2f : 0.08f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isHeard ? colour : colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 5.0f, isHeard ? 2.0f : 1.0f);

        auto content = card.bounds.reduced (kPadX, kPadY);
        titleOf (p).draw (g, content.removeFromTop (card.titleHeight).toFloat());
        g.setColour (colours::textDim.brighter (0.3f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (loc (p.author), content.removeFromTop (kLine), juce::Justification::centredLeft, 1, 0.7f);
        descriptionOf (p).draw (g, content.removeFromTop (card.descriptionHeight).toFloat());

        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (card.facts, juce::Rectangle<int>::leftTopRightBottom (content.getX(), card.openBounds.getY(), card.openBounds.getX() - 6, card.openBounds.getBottom()),
                          juce::Justification::centredLeft, 1, 0.7f);

        const bool lit = isHovered && openHovered;
        g.setColour (lit ? colour : colour.withAlpha (0.22f));
        g.fillRoundedRectangle (card.openBounds.toFloat(), 4.0f);
        g.setColour (lit ? colours::background : colours::text);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (loc ("Ouvrir"), card.openBounds, juce::Justification::centred);
    }
}

int LibraryPanel::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < cards.size(); ++i)
        if (cards[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void LibraryPanel::setHovered (int card, bool onButton)
{
    if (card == hovered && onButton == openHovered)
        return;
    hovered = card;
    openHovered = onButton;
    if (card < 0)
        setTooltip ({});
    else
        setTooltip (onButton ? loc ("Ouvre le morceau dans une nouvelle section du projet : ce qui est déjà écrit ne change pas")
                             : loc (cards[static_cast<std::size_t> (card)].piece->title) + "\n" + loc (cards[static_cast<std::size_t> (card)].piece->author));
    repaint();
}

void LibraryPanel::mouseMove (const juce::MouseEvent& e)
{
    const int card = cardAt (e.getPosition());
    setHovered (card, card >= 0 && cards[static_cast<std::size_t> (card)].openBounds.contains (e.getPosition()));
    setMouseCursor (card >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void LibraryPanel::mouseExit (const juce::MouseEvent&) { setHovered (-1, false); }

void LibraryPanel::mouseDown (const juce::MouseEvent& e)
{
    const int card = cardAt (e.getPosition());
    if (card < 0 || e.getNumberOfClicks() > 1)
        return;
    if (cards[static_cast<std::size_t> (card)].openBounds.contains (e.getPosition()))
        open (card);
    else
        preview (card);
}

void LibraryPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int card = cardAt (e.getPosition());
    if (card >= 0 && ! cards[static_cast<std::size_t> (card)].openBounds.contains (e.getPosition()))
        open (card);
}

void LibraryPanel::stopPreview()
{
    if (heard == nullptr)
        return;
    stopTimer();
    heard = nullptr;
    stopAllNotes (*this);
    repaint();
}

void LibraryPanel::timerCallback()
{
    stopTimer();
    heard = nullptr;
    repaint();
}

void LibraryPanel::generate()
{
    if (onWillPlay)
        onWillPlay();
    stopPreview();
    const auto style = static_cast<theory::PieceStyle> (juce::jmax (0, styleBox.getSelectedId() - 1));
    // Only the variant is left to chance: the generator itself is deterministic.
    auto piece = theory::generateStylePiece (style, static_cast<unsigned> (juce::Random::getSystemRandom().nextInt (1 << 24)));
    piece.title = juce::String (loc ("{0} n° {1}", utf8 (piece.title), ++generatedCount)).toStdString();
    generated = std::move (piece);
    refresh();
    play (*generated);
}

void LibraryPanel::preview (int index)
{
    const auto& piece = *cards[static_cast<std::size_t> (index)].piece;
    const bool wasHeard = heard == &piece;
    if (onWillPlay)
        onWillPlay();
    stopPreview();
    if (! wasHeard) // a second click stops it
        play (piece);
}

void LibraryPanel::play (const theory::LibraryPiece& piece)
{
    AppState page;
    page.setTuning (state.getTuning());
    page.setIntonation (state.getIntonation());
    writePiece (page, piece);
    const auto performance = performComposition (page);
    stopAllNotes (*this);
    for (const auto& e : performance.events)
        if (e.drum)
            playDrum (*this, *e.drum, e.velocity, performance.secondsAt (e.start));
        else
            playNotes (*this, page, e.notes, e.instrument, e.velocity, performance.secondsAt (e.start),
                       performance.secondsAt (e.start + e.length) - performance.secondsAt (e.start), e.strumUp, e.cents, e.rollFrom, e.rollCount);
    heard = &piece;
    startTimer (juce::jmax (1, juce::roundToInt (performance.secondsAt (performance.quarters()) * 1000.0)));
    repaint();
}

void LibraryPanel::open (int index)
{
    const auto& piece = *cards[static_cast<std::size_t> (index)].piece; // refresh() rebuilds the cards
    if (onWillPlay)
        onWillPlay();
    stopPreview();
    openLibraryPiece (state, piece);
    if (onOpened)
        onOpened (piece);
}

} // namespace mbox::composition
