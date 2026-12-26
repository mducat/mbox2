#include "ChordShapesPanel.h"

#include "../SectionMenu.h"
#include "../SoundSupport.h"
#include "../Widget.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace mbox::composition
{

namespace
{
    constexpr int kRow = 28, kRowGap = 5, kHeaderHeight = 32, kCardGap = 5;
    constexpr int kControls = 3 * (kRow + kRowGap) + kHeaderHeight + 4;

    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }
    juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }

    juce::String shapeText (const instrument::GuitarVoicing& shape)
    {
        juce::StringArray frets;
        for (const int f : shape.frets)
            frets.add (f < 0 ? juce::String ("x") : juce::String (f));
        return frets.joinIntoString (shape.highestFret() > 9 ? "-" : "");
    }

    juce::String degreesText (const instrument::FrettingRequest& request, const std::vector<int>& classes, int divisions)
    {
        juce::StringArray names;
        for (const int c : classes)
            names.add (utf8 (request.degreeOf (c, divisions)));
        return names.joinIntoString (", ");
    }
} // namespace

void drawSheetItems (juce::Graphics& g, const std::vector<notation::SheetItem>& items, juce::Colour ink, juce::Colour paper)
{
    using Kind = notation::SheetItem::Kind;
    using Align = notation::SheetItem::Align;
    const auto f = [] (double v) { return static_cast<float> (v); };

    for (const auto& i : items)
    {
        g.setColour (ink.interpolatedWith (paper, f (i.grey)));
        switch (i.kind)
        {
            case Kind::line:
            {
                juce::Path path;
                path.startNewSubPath (f (i.x), f (i.y));
                path.lineTo (f (i.x2), f (i.y2));
                g.strokePath (path, juce::PathStrokeType (f (i.size), juce::PathStrokeType::mitered,
                                                          i.round ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt));
                break;
            }
            case Kind::disc:
                g.fillEllipse (f (i.x - i.size), f (i.y - i.size), f (2.0 * i.size), f (2.0 * i.size));
                break;
            case Kind::ring:
                g.drawEllipse (f (i.x - i.size), f (i.y - i.size), f (2.0 * i.size), f (2.0 * i.size), f (i.thickness));
                break;
            case Kind::text:
            {
                const juce::Font font (juce::FontOptions().withPointHeight (f (i.size)).withStyle (i.bold ? "Bold" : "Regular"));
                const auto text = utf8 (i.text);
                const float width = juce::GlyphArrangement::getStringWidth (font, text);
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (font, text, f (i.x) - (i.align == Align::centre ? 0.5f * width : i.align == Align::right ? width : 0.0f), f (i.y));
                glyphs.draw (g);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------

ChordShapesPanel::ChordShapesPanel (AppState& s, const ScoreComponent& shownScore)
    : state (s), score (shownScore),
      automaticButton (Icon::recentre, loc ("Automatique")), exportButton (Icon::file, loc ("Exporter…"))
{
    const auto presets = instrument::stringTunings::presets();
    for (std::size_t i = 0; i < presets.size(); ++i)
        instrumentBox.addItem (loc (presets[i]->name), static_cast<int> (i) + 1);
    instrumentBox.setSelectedItemIndex (0, juce::dontSendNotification);
    instrumentBox.setTooltip (loc ("Instrument et accordage de la tablature"));
    instrumentBox.onChange = [this]
    {
        const auto all = instrument::stringTunings::presets();
        if (const int i = instrumentBox.getSelectedItemIndex(); i >= 0 && i < static_cast<int> (all.size()) && onInstrumentChanged)
            onInstrumentChanged (*all[static_cast<std::size_t> (i)]);
        refresh();
    };
    addAndMakeVisible (instrumentBox);

    modeBox.addItem (loc ("Auto : les plus faciles"), 1);
    modeBox.addItem (loc ("Auto : proches de la portée"), 2);
    modeBox.setTooltip (loc ("Comment l'application choisit les doigtés : les plus faciles, avec le moins de déplacements de la main, ou ceux qui jouent "
                             "les notes écrites sur la portée (mêmes octaves, même basse, même note du haut), au plus près quand la main ne peut pas "
                             "toutes les prendre. Les doigtés choisis à la main sont gardés."));
    modeBox.onChange = [this] { state.setShapesFollowNotes (modeBox.getSelectedId() == 2); };
    addAndMakeVisible (modeBox);

    automaticButton.setTooltip (loc ("Oublier le doigté choisi pour cet accord et laisser l'application choisir"));
    automaticButton.onClick = [this] { choose ({}); };
    addAndMakeVisible (automaticButton);

    exportButton.setTooltip (loc ("Exporter les diagrammes et la tablature de toute la composition (PDF, SVG, PNG, texte)"));
    exportButton.onClick = [this] { exportMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&exportButton)); };
    addAndMakeVisible (exportButton);

    addAndMakeVisible (cards);
}

void ChordShapesPanel::setInstrument (const instrument::TuningPreset& preset)
{
    const auto all = instrument::stringTunings::presets();
    for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i] == &preset)
            instrumentBox.setSelectedItemIndex (static_cast<int> (i), juce::sendNotificationSync);
}

int ChordShapesPanel::selectedChord() const
{
    const int size = static_cast<int> (state.getProgression().size());
    const int selected = state.getSelectedChordIndex();
    return juce::isPositiveAndBelow (selected, size) ? selected : (size > 0 ? 0 : -1);
}

void ChordShapesPanel::refresh()
{
    modeBox.setSelectedId (state.getShapesFollowNotes() ? 2 : 1, juce::dontSendNotification);
    shapes.clear();
    current = -1;
    const int chord = selectedChord();
    const auto* shown = score.shapeOf (chord);
    if (const auto* request = score.frettingOf (chord))
    {
        shapes = instrument::frettedShapes (score.getFretboard(), *request, 18);
        if (shown != nullptr)
        {
            auto same = std::find_if (shapes.begin(), shapes.end(), [&] (const auto& s) { return s.voicing == shown->voicing; });
            if (same == shapes.end())
                same = shapes.insert (shapes.begin(), *shown);
            current = static_cast<int> (same - shapes.begin());
        }
    }

    automaticButton.setEnabled (shown != nullptr && shown->chosen);
    exportButton.setEnabled (chord >= 0);
    resized();
    repaint();
    cards.repaint();
    if (onHeightChanged)
        onHeightChanged();
}

// ---------------------------------------------------------------------------

juce::Rectangle<int> ChordShapesPanel::Grid::card (int index) const
{
    return { (index % columns) * (cardWidth + kCardGap), (index / columns) * (cardHeight + kCardGap), cardWidth, cardHeight };
}

ChordShapesPanel::Grid ChordShapesPanel::gridFor (int width) const
{
    Grid grid;
    const int strings = score.getFretboard().numStrings();
    const double unitWidth = notation::diagramSize (strings, 1.0).width;
    // As many cards per row as stay readable.
    grid.columns = juce::jlimit (1, 4, static_cast<int> ((width + kCardGap) / (unitWidth * 9.0 + 6.0 + kCardGap)));
    grid.cardWidth = (width - (grid.columns - 1) * kCardGap) / grid.columns;
    grid.stringGap = juce::jlimit (6.0, 13.0, (grid.cardWidth - 6.0) / unitWidth);
    grid.cardHeight = juce::roundToInt (notation::diagramSize (strings, grid.stringGap).height) + 6;
    return grid;
}

int ChordShapesPanel::heightForWidth (int width) const
{
    const auto grid = gridFor (width);
    const int rows = (static_cast<int> (shapes.size()) + grid.columns - 1) / grid.columns;
    return kControls + rows * (grid.cardHeight + kCardGap);
}

void ChordShapesPanel::resized()
{
    auto area = getLocalBounds();
    instrumentBox.setBounds (area.removeFromTop (kRow).reduced (0, 1));
    area.removeFromTop (kRowGap);
    modeBox.setBounds (area.removeFromTop (kRow).reduced (0, 1));
    area.removeFromTop (kRowGap);
    auto row = area.removeFromTop (kRow);
    const int half = (row.getWidth() - kRowGap) / 2;
    automaticButton.setBounds (row.removeFromLeft (half));
    exportButton.setBounds (row.removeFromRight (half));
    cards.setBounds (getLocalBounds().withTrimmedTop (kControls));
}

void ChordShapesPanel::paint (juce::Graphics& g)
{
    const auto header = getLocalBounds().withTrimmedTop (3 * (kRow + kRowGap)).withHeight (kHeaderHeight);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colours::textDim);

    const int chord = selectedChord();
    if (chord < 0)
    {
        drawSectionText (g, loc ("Ajoutez des accords pour voir\ncomment les jouer."), header);
        return;
    }
    if (shapes.empty())
    {
        drawSectionText (g, loc ("{0} : aucun doigté possible\nsur cet instrument.", score.symbolOf (chord)), header);
        return;
    }

    auto text = score.symbolOf (chord);
    if (current >= 0)
    {
        const auto& shape = shapes[static_cast<std::size_t> (current)];
        text << loc (" : ") << shapeText (shape.voicing) << (automaticButton.isEnabled() ? loc (", choisi") : loc (", automatique"));
        if (const auto* request = score.frettingOf (chord); request != nullptr && ! shape.dropped.empty())
            text << loc (", sans {0}", degreesText (*request, shape.dropped, state.getDivisions()));
        if (! shape.bassKept)
            text << loc (", autre basse");
    }
    const auto* request = score.frettingOf (chord);
    const auto second = current >= 0 && request != nullptr && ! request->written.empty()
                          ? staffText (*request, shapes[static_cast<std::size_t> (current)].voicing) : loc ("Clic : écouter et choisir");
    drawSectionText (g, text + "\n" + second, header);
}

/** What a shape plays of the notes on the staff. */
juce::String ChordShapesPanel::staffText (const instrument::FrettingRequest& request, const instrument::GuitarVoicing& shape) const
{
    auto played = shape.pitches (score.getFretboard());
    auto written = request.written;
    for (auto* notes : { &played, &written })
    {
        std::sort (notes->begin(), notes->end());
        notes->erase (std::unique (notes->begin(), notes->end()), notes->end());
    }
    if (played == written)
        return loc ("Mêmes notes que la portée");

    // The whole chord in another octave (a low piano part on a ukulele).
    const int n = score.getFretboard().stepsPerOctave();
    if (const int shift = played.front() - written.front(); played.size() == written.size() && shift % n == 0
        && std::equal (played.begin(), played.end(), written.begin(), [shift] (int p, int w) { return p == w + shift; }))
        return loc ("Mêmes notes, {0}{1}{2}", juce::String (std::abs (shift) / n), std::abs (shift) > n ? loc (" octaves ", std::abs (shift) / n) : loc (" octave "), shift > 0 ? loc ("au-dessus de la portée") : loc ("sous la portée"));

    std::vector<int> common;
    std::set_intersection (played.begin(), played.end(), written.begin(), written.end(), std::back_inserter (common));
    return loc ("{0} des {1} notes de la portée", juce::String (static_cast<int> (common.size())), juce::String (static_cast<int> (written.size())));
}

std::vector<std::string> ChordShapesPanel::degreesOf (const instrument::FrettingRequest& request, const instrument::GuitarVoicing& shape) const
{
    const auto& board = score.getFretboard();
    std::vector<std::string> result;
    for (std::size_t s = 0; s < shape.frets.size(); ++s)
        result.push_back (shape.frets[s] < 0 ? std::string()
                                             : request.degreeOf (board.pitchAt (static_cast<int> (s), shape.frets[s]), board.stepsPerOctave()));
    return result;
}

void ChordShapesPanel::Cards::paint (juce::Graphics& g)
{
    const auto* request = panel.score.frettingOf (panel.selectedChord());
    if (request == nullptr)
        return;

    const auto grid = panel.gridFor (getWidth());
    for (int i = 0; i < static_cast<int> (panel.shapes.size()); ++i)
    {
        const auto& shape = panel.shapes[static_cast<std::size_t> (i)].voicing;
        const auto card = grid.card (i);
        const bool isCurrent = i == panel.current;
        const auto paper = colours::panel.brighter (i == hovered ? 0.2f : 0.08f);
        g.setColour (paper);
        g.fillRoundedRectangle (card.toFloat().reduced (0.5f), 5.0f);
        g.setColour (isCurrent ? colours::accent : colours::accent.withAlpha (0.25f));
        g.drawRoundedRectangle (card.toFloat().reduced (isCurrent ? 1.0f : 0.5f), 5.0f, isCurrent ? 2.0f : 1.0f);

        const auto size = notation::diagramSize (static_cast<int> (shape.frets.size()), grid.stringGap);
        std::vector<notation::SheetItem> items;
        notation::drawDiagram (items, card.getX() + 0.5 * (card.getWidth() - size.width), card.getY() + 3.0, grid.stringGap,
                               shape, panel.score.getFretboard().stepsPerOctave(), panel.degreesOf (*request, shape));
        drawSheetItems (g, items, isCurrent ? colours::accent : colours::text, paper);
    }
}

void ChordShapesPanel::Cards::setHovered (int index)
{
    if (index != hovered)
    {
        hovered = index;
        repaint();
    }
}

void ChordShapesPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const auto grid = panel.gridFor (getWidth());
    int over = -1;
    for (int i = 0; i < static_cast<int> (panel.shapes.size()); ++i)
        if (grid.card (i).contains (e.getPosition()))
            over = i;
    setHovered (over);
    setMouseCursor (over >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (over < 0 ? juce::String()
                         : loc ("{0} : clic pour l'écouter et l'écrire sur la tablature. Dans les ronds, les doigts (1 index à 4 auriculaire) ; sous les "
                                "cordes, les degrés de l'accord.", shapeText (panel.shapes[static_cast<std::size_t> (over)].voicing)));
}

void ChordShapesPanel::Cards::mouseExit (const juce::MouseEvent&) { setHovered (-1); }

void ChordShapesPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    const auto grid = panel.gridFor (getWidth());
    for (int i = 0; i < static_cast<int> (panel.shapes.size()); ++i)
        if (grid.card (i).contains (e.getPosition()))
        {
            const auto shape = panel.shapes[static_cast<std::size_t> (i)].voicing; // choosing refreshes the list
            panel.choose (shape.frets);
            panel.play (shape);
            return;
        }
}

void ChordShapesPanel::choose (std::vector<int> frets)
{
    const int index = selectedChord();
    if (index < 0)
        return;
    auto chord = state.getProgression()[static_cast<std::size_t> (index)];
    if (chord.frets == frets)
        return;
    chord.frets = std::move (frets);
    const AppState::NamedUndoStep step (state, tr ("choisir un doigté"));
    state.replaceChord (index, std::move (chord));
}

void ChordShapesPanel::play (const instrument::GuitarVoicing& shape)
{
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);
    playNotes (*this, state, shape.pitches (score.getFretboard()), sound::Instrument::guitar, 0.8f, 0.0, 2.0);
}

// ---------------------------------------------------------------------------

void ChordShapesPanel::notify (const juce::String& text) const
{
    if (onNotice)
        onNotice (text);
}

notation::ChordSheet ChordShapesPanel::makeSheet (const juce::String& title) const
{
    const auto& board = score.getFretboard();
    const int n = state.getDivisions();
    const auto& key = state.getKey();
    const auto& meter = state.getTimeSignature();
    const bool flats = theory::SpelledKey::fromScale (key).tonic.alter < 0;

    notation::ChordSheet sheet;
    sheet.title = title.toStdString();
    sheet.stepsPerOctave = n;
    sheet.meter = meter;
    sheet.sections = state.getSections();
    for (auto& s : sheet.sections)
        s.label = theory::displaySectionLabel (s.label);

    juce::StringArray details;
    const auto& type = key.type();
    details.add (utf8 (key.tonic().name (flats)) + " "
                 + (type.name == theory::scales::major.name ? loc ("majeur")
                    : type.name == theory::scales::naturalMinor.name ? loc ("mineur") : utf8 (type.displayName())));
    details.add (utf8 (meter.text()));
    if (tempoBpm)
        details.add (loc ("{0} bpm", juce::String (juce::roundToInt (tempoBpm()))));
    details.add (loc (score.getStringTuning().name));
    if (! state.getTuning().isTwelveTet())
        details.add (loc ("frettes en {0}-TET", juce::String (n)));
    sheet.subtitle = details.joinIntoString (u8 (" \xc2\xb7 ")).toStdString();

    // Open strings by the name of their 12-TET note, the highest in lower case when the lowest has the same name (E ... e).
    for (const int note : score.getStringTuning().openNotes)
        sheet.stringNames.push_back (theory::PitchClass::fromMidi (note).name());
    if (sheet.stringNames.size() > 1 && sheet.stringNames.front() == sheet.stringNames.back())
        sheet.stringNames.back() = utf8 (sheet.stringNames.back()).toLowerCase().toStdString();

    const auto& progression = state.getProgression();
    for (int i = 0; i < static_cast<int> (progression.size()); ++i)
    {
        notation::ChordSheetChord c;
        c.symbol = score.symbolOf (i).toStdString();
        c.ticks = progression[static_cast<std::size_t> (i)].ticks;
        if (const auto* shape = score.shapeOf (i))
        {
            c.shape = *shape;
            if (const auto* request = score.frettingOf (i))
            {
                c.degrees = degreesOf (*request, shape->voicing);
                for (const int pc : shape->dropped)
                    c.dropped.push_back (request->degreeOf (pc, board.stepsPerOctave()));
            }
        }
        sheet.chords.push_back (std::move (c));
    }
    return sheet;
}

juce::PopupMenu ChordShapesPanel::exportMenu()
{
    juce::PopupMenu menu;
    const bool any = ! state.getProgression().empty();
    menu.addItem (loc ("PDF, pages A4 à imprimer…"), any, false, [this] { exportSheet (Format::pdf); });
    menu.addItem (loc ("Image PNG…"), any, false, [this] { exportSheet (Format::png); });
    menu.addItem (loc ("Dessin SVG…"), any, false, [this] { exportSheet (Format::svg); });
    menu.addItem (loc ("Tablature en texte…"), any, false, [this] { exportSheet (Format::text); });
    menu.addSeparator();
    menu.addItem (loc ("Copier la tablature en texte"), any, false, [this]
    {
        juce::SystemClipboard::copyTextToClipboard (utf8 (notation::writeTextTab (makeSheet (tr ("Composition")))));
        notify (loc ("Tablature copiée."));
    });
    return menu;
}

void ChordShapesPanel::exportSheet (Format format)
{
    const juce::String extension = format == Format::pdf ? "pdf" : format == Format::svg ? "svg" : format == Format::png ? "png" : "txt";
    const auto suggested = (lastExport != juce::File() ? lastExport
                                                       : juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("composition"))
                               .withFileExtension (extension);
    chooser = std::make_unique<juce::FileChooser> (loc ("Exporter les diagrammes et la tablature"), suggested, "*." + extension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, format, extension] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File() || state.getProgression().empty())
            return;
        if (! file.hasFileExtension (extension))
            file = file.withFileExtension (extension);

        const auto sheet = makeSheet (file.getFileNameWithoutExtension());
        juce::MemoryOutputStream data;
        juce::String details;
        if (format == Format::pdf)
        {
            const auto pages = notation::layoutChordSheet (sheet);
            const auto pdf = notation::writePdf (pages, sheet.title);
            data.write (pdf.data(), pdf.size());
            details = " (" + juce::String (static_cast<int> (pages.size())) + (i18n::isPlural (pages.size()) ? loc (" pages)", pages.size()) : loc (" page)"));
        }
        else if (format == Format::svg)
        {
            const auto svg = notation::writeSvg (notation::layoutChordSheet (sheet, 0.0).front());
            data.write (svg.data(), svg.size());
        }
        else if (format == Format::text)
        {
            const auto text = notation::writeTextTab (sheet);
            data.write (text.data(), text.size());
        }
        else
        {
            // One image as high as needed, about 200 dpi, less for a very long piece.
            const auto page = notation::layoutChordSheet (sheet, 0.0).front();
            const double scale = juce::jmin (2.8, 20000.0 / page.height);
            juce::Image image (juce::Image::RGB, juce::roundToInt (page.width * scale), juce::roundToInt (page.height * scale), false,
                               juce::SoftwareImageType());
            {
                juce::Graphics g (image);
                g.fillAll (juce::Colours::white);
                g.addTransform (juce::AffineTransform::scale (static_cast<float> (scale)));
                drawSheetItems (g, page.items, juce::Colours::black, juce::Colours::white);
            }
            juce::PNGImageFormat().writeImageToStream (image, data);
        }

        if (file.replaceWithData (data.getData(), data.getDataSize()))
        {
            lastExport = file;
            notify (loc ("Exporté : {0}{1}", file.getFileName(), details));
        }
        else
        {
            notify (loc ("Impossible d'écrire {0}", file.getFullPathName()));
        }
    });
}

} // namespace mbox::composition
