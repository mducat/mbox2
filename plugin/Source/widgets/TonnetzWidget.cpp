#include "TonnetzWidget.h"

#include "SoundSupport.h"

#include <mbox/analysis/Transcription.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace mbox
{

namespace neo = theory::neo;

namespace
{
    const juce::Colour kMajorFill { 0xffff8a65 }; // same hues as the 3D chord space
    const juce::Colour kMinorFill { 0xff64b5f6 };
    const float kRowHeight = 0.8660254f;          // sqrt(3) / 2

    constexpr std::array<const char*, 6> kWords { "P", "L", "R", "N", "S", "H" };

    const char* tooltipOf (int index)
    {
        switch (index)
        {
            case 0: return "P (parallèle) : garde la fondamentale et la quinte, la tierce bouge (do ↔ do mineur)";
            case 1: return "L (sensible) : garde la tierce et la quinte, la fondamentale descend sur la sensible (do ↔ mi mineur)";
            case 2: return "R (relatif) : garde la fondamentale et la tierce, la quinte monte d'un ton (do ↔ la mineur)";
            case 3: return "N = R puis L puis P (do ↔ fa mineur)";
            case 4: return "S (slide) = L puis P puis R : la tierce reste, les deux autres notes glissent (do ↔ do# mineur)";
            case 5: return "H (pôle hexatonique) = L puis P puis L (do ↔ lab mineur)";
            default: return "";
        }
    }

    std::optional<theory::Mode> modeOf (const theory::Scale& key)
    {
        const auto* type = &key.type();
        if (type == &theory::scales::major)
            return theory::Mode::Major;
        if (type == &theory::scales::naturalMinor || type == &theory::scales::harmonicMinor || type == &theory::scales::melodicMinor)
            return theory::Mode::Minor;
        return std::nullopt;
    }

    /** Compound letters spelled out: "N" -> "RLP". */
    std::string expand (const juce::String& word)
    {
        std::string out;
        for (const auto c : word)
        {
            if (c == 'N') out += "RLP";
            else if (c == 'S') out += "LPR";
            else if (c == 'H') out += "LPL";
            else out += static_cast<char> (c);
        }
        return out;
    }

    std::optional<neo::Op> opOf (char c)
    {
        switch (c)
        {
            case 'P': return neo::Op::P;
            case 'L': return neo::Op::L;
            case 'R': return neo::Op::R;
            default: return std::nullopt;
        }
    }

    bool triangleContains (const std::array<juce::Point<float>, 3>& t, juce::Point<float> p)
    {
        auto side = [] (juce::Point<float> a, juce::Point<float> b, juce::Point<float> q)
        {
            return (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x);
        };
        const float d0 = side (t[0], t[1], p), d1 = side (t[1], t[2], p), d2 = side (t[2], t[0], p);
        const bool neg = d0 < 0 || d1 < 0 || d2 < 0;
        const bool pos = d0 > 0 || d1 > 0 || d2 > 0;
        return ! (neg && pos);
    }
} // namespace

TonnetzWidget::TonnetzWidget (AppState& s) : Widget (s)
{
    for (std::size_t i = 0; i < opButtons.size(); ++i)
    {
        auto& b = opButtons[i];
        const juce::String word (kWords[i]);
        b.setButtonText (word);
        b.setTooltip (juce::String::fromUTF8 (tooltipOf (static_cast<int> (i))));
        if (i < 3)
            b.setColour (juce::TextButton::buttonColourId, plr::colourOf (plr::kOps[i]).withAlpha (0.35f));
        b.onClick = [this, word] { applyWord (word); };
        addAndMakeVisible (b);
    }

    addButton.setTooltip (juce::String::fromUTF8 ("Insère la triade jouée après l'accord sélectionné de la progression"));
    addButton.onClick = [this] { addCurrentToProgression(); };
    addAndMakeVisible (addButton);

    chainToggle.setTooltip (juce::String::fromUTF8 ("Chaque transformation insère directement son résultat dans la progression, "
                                                    "après l'accord sélectionné"));
    addAndMakeVisible (chainToggle);
}

void TonnetzWidget::appStateChanged (AppState&, int)
{
    const bool supported = neo::triadSteps (state.getDivisions()).has_value();
    const bool hasCurrent = supported && plr::currentTriad (state).has_value();
    for (auto& b : opButtons)
        b.setEnabled (hasCurrent);
    addButton.setEnabled (hasCurrent && ! plr::currentTriad (state)->fromProgression);
    repaint();
}

void TonnetzWidget::resized()
{
    auto area = getLocalBounds().reduced (10);
    auto header = area.removeFromTop (40);
    header.removeFromTop (14);
    header = header.removeFromBottom (26);

    // Title on the left, controls on the right.
    chainToggle.setBounds (header.removeFromRight (230));
    header.removeFromRight (6);
    addButton.setBounds (header.removeFromRight (180));
    header.removeFromRight (12);
    for (int i = static_cast<int> (opButtons.size()); --i >= 0;)
    {
        opButtons[static_cast<std::size_t> (i)].setBounds (header.removeFromRight (34));
        header.removeFromRight (i == 3 ? 12 : 4);
    }

    area.removeFromTop (8);
    panelArea = area.removeFromRight (juce::jmin (290, area.getWidth() / 3));
    area.removeFromRight (10);
    helpArea = area.removeFromBottom (16);
    area.removeFromBottom (4);
    latticeArea = area;
    cellSize = juce::jlimit (50.0f, 96.0f, static_cast<float> (latticeArea.getWidth()) / 10.0f);

    appStateChanged (state, AppState::allChanged);
}

juce::Point<float> TonnetzWidget::nodePosition (neo::TonnetzCoord c) const
{
    const auto centre = latticeArea.toFloat().getCentre();
    return { centre.x + (static_cast<float> (c.i) + 0.5f * static_cast<float> (c.j)) * cellSize,
             centre.y - static_cast<float> (c.j) * kRowHeight * cellSize };
}

std::vector<TonnetzWidget::Cell> TonnetzWidget::visibleCells() const
{
    std::vector<Cell> out;
    const int n = state.getDivisions();
    if (! neo::triadSteps (n))
        return out;

    const neo::Tonnetz tonnetz (n);
    const auto area = latticeArea.toFloat();
    const auto centre = area.getCentre();
    const int rows = static_cast<int> (std::ceil (area.getHeight() * 0.5f / (kRowHeight * cellSize))) + 1;
    const int cols = static_cast<int> (std::ceil (area.getWidth() * 0.5f / cellSize)) + 2;

    for (int j = -rows; j <= rows; ++j)
    {
        const int iCentre = static_cast<int> (std::floor ((centre.x - nodePosition ({ 0, j }).x) / cellSize));
        for (int i = iCentre - cols; i <= iCentre + cols; ++i)
            for (const bool major : { true, false })
            {
                const neo::TonnetzCoord root { i, j };
                const auto tri = tonnetz.triangle (major, root);
                Cell cell { neo::Triad { tonnetz.noteAt (root), major }, root,
                            { nodePosition (tri[0]), nodePosition (tri[1]), nodePosition (tri[2]) } };

                const auto bounds = juce::Rectangle<float>::findAreaContainingPoints (cell.corners.data(), 3);
                if (bounds.intersects (area))
                    out.push_back (cell);
            }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Actions

void TonnetzWidget::play (const std::vector<int>& notes)
{
    playNotes (*this, state, notes, std::nullopt, 0.75f, 0.0, 1.6);
}

void TonnetzWidget::applyWord (const juce::String& word)
{
    const auto ct = plr::currentTriad (state);
    if (! ct)
        return;

    auto triad = ct->triad;
    auto notes = ct->notes.empty() ? plr::closeVoicing (state, triad) : ct->notes;
    for (const char c : expand (word))
        if (const auto op = opOf (c))
        {
            notes = plr::transformedNotes (notes, triad, *op);
            triad = neo::apply (*op, triad);
        }

    if (chainToggle.getToggleState())
        insertInProgression (triad, notes);
    else
        state.setManualNotes (notes);
    play (notes);
}

void TonnetzWidget::addCurrentToProgression()
{
    const auto ct = plr::currentTriad (state);
    if (! ct || ct->fromProgression)
        return;
    insertInProgression (ct->triad, ct->notes);
}

void TonnetzWidget::insertInProgression (const neo::Triad& triad, std::vector<int> notes)
{
    const int n = state.getDivisions();
    const auto chord = triad.chord();
    std::string degree;
    if (const auto mode = modeOf (state.getKey()); mode && ! notes.empty())
        degree = analysis::romanNumeral (chord, theory::PitchClass (notes.front(), n), state.getKey().tonic(), *mode);

    const int selected = state.getSelectedChordIndex();
    const int index = selected >= 0 ? selected + 1 : static_cast<int> (state.getProgression().size());
    state.insertChord (index, ProgressionChord { chord, std::move (notes), degree, {} });
    state.setSelectedChordIndex (index);
    // The new chord is now the current triad: the next transformation starts from it.
    state.clearManualNotes();
}

void TonnetzWidget::mouseUp (const juce::MouseEvent& e)
{
    if (! latticeArea.contains (e.getPosition()) || e.mouseWasDraggedSinceMouseDown())
        return;

    for (const auto& cell : visibleCells())
    {
        if (! triangleContains (cell.corners, e.position))
            continue;

        if (e.mods.isShiftDown())
        {
            insertInProgression (cell.triad, plr::closeVoicing (state, cell.triad));
            return;
        }

        const auto ct = plr::currentTriad (state);
        if (ct && ! ct->fromProgression && ct->triad == cell.triad)
        {
            state.clearManualNotes();
            return;
        }
        const auto notes = plr::closeVoicing (state, cell.triad);
        state.setManualNotes (notes);
        play (notes);
        return;
    }
}

// ---------------------------------------------------------------------------
// Drawing

void TonnetzWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    const int n = state.getDivisions();
    const auto steps = neo::triadSteps (n);

    // Title
    {
        auto header = getLocalBounds().reduced (10).removeFromTop (40);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText ("Tonnetz", header.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        juce::String sub;
        sub << n << "-TET";
        if (steps)
            sub << juce::String::fromUTF8 (" - quintes (") << steps->fifth << juce::String::fromUTF8 (" pas) →, tierces majeures (")
                << steps->majorThird << juce::String::fromUTF8 (" pas) ↗ - transformations néo-riemanniennes");
        g.drawText (sub, header.removeFromTop (16), juce::Justification::centredLeft);
    }

    if (! steps)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Pas de Tonnetz en ") + juce::String (n)
                              + juce::String::fromUTF8 ("-TET : ses triades majeures et mineures ne partagent pas deux notes "
                                                       "(tierce majeure + tierce mineure ≠ quinte), donc P, L et R n'y existent pas."),
                          latticeArea.reduced (40), juce::Justification::centred, 4);
        return;
    }

    const neo::Tonnetz tonnetz (n);
    const auto ct = plr::currentTriad (state);
    const auto active = state.getActivePitchClasses();
    const auto keySet = state.getKey().pitchClasses();

    std::array<std::optional<neo::Triad>, 3> neighbours;
    if (ct)
        for (std::size_t k = 0; k < 3; ++k)
            neighbours[k] = neo::apply (plr::kOps[k], ct->triad);

    // Progression triads (nullopt for other chords).
    std::vector<std::optional<neo::Triad>> progression;
    for (const auto& pc : state.getProgression())
        progression.push_back (neo::triadOf (pc.chord.pitchClasses()));

    const auto cells = visibleCells();

    // Progression path: each chord on the copy closest to the previous one
    // (the lattice repeats, so a progression is a walk across it).
    struct PathStep
    {
        juce::Point<float> at;
        std::optional<juce::String> word; // P/L/R word from the previous triad
    };
    std::vector<std::optional<PathStep>> path (progression.size());
    {
        std::optional<juce::Point<float>> previous;
        std::optional<neo::Triad> previousTriad;
        for (std::size_t k = 0; k < progression.size(); ++k)
        {
            const auto& t = progression[k];
            if (! t)
                continue;

            const auto reference = previous.value_or (latticeArea.toFloat().getCentre());
            const Cell* best = nullptr;
            float bestDist = std::numeric_limits<float>::max();
            for (const auto& cell : cells)
                if (cell.triad == *t)
                    if (const float d = cell.centre().getDistanceFrom (reference); d < bestDist)
                    {
                        bestDist = d;
                        best = &cell;
                    }
            if (best == nullptr)
                continue;

            PathStep step { best->centre(), std::nullopt };
            if (previous && previousTriad && ! (*previousTriad == *t))
                if (const auto word = neo::shortestPath (*previousTriad, *t))
                    step.word = juce::String (neo::abbreviate (*word));
            path[k] = step;
            previous = step.at;
            previousTriad = t;
        }
    }

    // The copy of the current triad that gets the P / L / R letters: where the
    // path shows the selected chord, else the one nearest the centre.
    const Cell* primary = nullptr;
    if (ct)
    {
        auto reference = latticeArea.toFloat().getCentre();
        const int sel = state.getSelectedChordIndex();
        if (ct->fromProgression && sel >= 0 && sel < static_cast<int> (path.size()) && path[static_cast<std::size_t> (sel)])
            reference = path[static_cast<std::size_t> (sel)]->at;

        float bestDist = std::numeric_limits<float>::max();
        for (const auto& cell : cells)
            if (cell.triad == ct->triad)
                if (const float d = cell.centre().getDistanceFrom (reference); d < bestDist)
                {
                    bestDist = d;
                    primary = &cell;
                }
    }

    auto sharesEdge = [] (const Cell& a, const Cell& b)
    {
        int common = 0;
        for (const auto& p : a.corners)
            for (const auto& q : b.corners)
                common += p.getDistanceFrom (q) < 1.0f ? 1 : 0;
        return common == 2;
    };

    g.saveState();
    g.reduceClipRegion (latticeArea);

    // Triangles
    struct Letter { juce::Point<float> at; juce::String text; bool major; };
    std::vector<Letter> letters;
    for (const auto& cell : cells)
    {
        juce::Path tri;
        tri.addTriangle (cell.corners[0], cell.corners[1], cell.corners[2]);

        const auto notes = cell.triad.notes();
        const bool diatonic = std::all_of (notes.begin(), notes.end(), [&] (theory::PitchClass pc) { return keySet.contains (pc); });
        auto fill = (cell.triad.major ? kMajorFill : kMinorFill).withAlpha (diatonic ? 0.22f : 0.07f);

        for (const auto& t : progression)
            if (t && *t == cell.triad)
                fill = colours::secondary.withAlpha (0.16f);

        const bool nearPrimary = primary != nullptr && sharesEdge (cell, *primary);
        for (std::size_t k = 0; k < 3; ++k)
            if (neighbours[k] && *neighbours[k] == cell.triad)
            {
                fill = plr::colourOf (plr::kOps[k]).withAlpha (nearPrimary ? 0.6f : 0.14f);
                if (nearPrimary)
                    letters.push_back ({ cell.centre(), juce::String::charToString (static_cast<juce::juce_wchar> (neo::letter (plr::kOps[k]))),
                                         cell.triad.major });
            }

        const bool isCurrent = ct && ct->triad == cell.triad;
        if (isCurrent)
            fill = colours::accent.withAlpha (&cell == primary ? 0.75f : 0.2f);

        g.setColour (fill);
        g.fillPath (tri);

        if (isCurrent)
        {
            g.setColour (colours::accent.withAlpha (&cell == primary ? 1.0f : 0.5f));
            g.strokePath (tri, juce::PathStrokeType (&cell == primary ? 2.5f : 1.0f));
        }
    }

    // Lattice lines (fifths, major thirds, minor thirds)
    g.setColour (colours::dim);
    for (const auto& cell : cells)
        if (cell.triad.major)
        {
            g.drawLine ({ cell.corners[0], cell.corners[1] }, 1.0f);
            g.drawLine ({ cell.corners[0], cell.corners[2] }, 1.0f);
            g.drawLine ({ cell.corners[1], cell.corners[2] }, 1.0f);
        }

    // Progression path
    {
        std::optional<juce::Point<float>> previous;
        for (const auto& step : path)
        {
            if (! step)
                continue;
            if (previous && step->at.getDistanceFrom (*previous) > 1.0f)
            {
                g.setColour (colours::secondary);
                juce::Path arrow;
                arrow.addArrow ({ *previous, step->at }, 3.0f, 12.0f, 11.0f);
                g.fillPath (arrow);
            }
            previous = step->at;
        }

        previous.reset();
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        for (const auto& step : path)
        {
            if (! step)
                continue;
            g.setColour (colours::secondary);
            g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (step->at));
            if (previous && step->word)
            {
                const auto mid = (*previous + step->at) * 0.5f;
                const auto w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), *step->word) + 10.0f;
                const auto box = juce::Rectangle<float> (w, 18.0f).withCentre (mid);
                g.setColour (colours::background.withAlpha (0.9f));
                g.fillRoundedRectangle (box, 3.0f);
                g.setColour (colours::secondary);
                g.drawRoundedRectangle (box, 3.0f, 1.0f);
                g.drawText (*step->word, box, juce::Justification::centred);
            }
            previous = step->at;
        }
    }

    // P, L, R letters around the main copy of the current triad, and its symbol.
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (cellSize * 0.3f, juce::Font::bold));
    for (const auto& l : letters)
        g.drawText (l.text, juce::Rectangle<float> (cellSize * 0.6f, cellSize * 0.34f).withCentre (l.at + juce::Point<float> (0.0f, l.major ? 3.0f : -3.0f)),
                    juce::Justification::centred);
    if (primary != nullptr)
    {
        g.setFont (juce::FontOptions (cellSize * 0.2f, juce::Font::bold));
        // Towards the wide side of the triangle, clear of the path dot on the centre.
        const auto at = primary->centre() + juce::Point<float> (0.0f, (primary->triad.major ? 0.17f : -0.17f) * cellSize);
        g.drawText (plr::symbolOf (primary->triad), juce::Rectangle<float> (cellSize, cellSize * 0.3f).withCentre (at),
                    juce::Justification::centred);
    }

    // Nodes
    {
        const float r = cellSize * 0.24f;
        g.setFont (juce::FontOptions (juce::jmin (14.0f, cellSize * 0.2f), juce::Font::bold));
        std::vector<neo::TonnetzCoord> drawn;
        for (const auto& cell : cells)
        {
            const auto tri = tonnetz.triangle (cell.triad.major, cell.root);
            for (std::size_t k = 0; k < 3; ++k)
            {
                if (std::find (drawn.begin(), drawn.end(), tri[k]) != drawn.end())
                    continue;
                drawn.push_back (tri[k]);

                const auto pc = tonnetz.noteAt (tri[k]);
                const auto at = cell.corners[k];
                const auto disc = juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (at);
                const bool on = active.contains (pc);
                g.setColour (on ? colours::accent : colours::panel);
                g.fillEllipse (disc);
                g.setColour (keySet.contains (pc) ? colours::text.withAlpha (0.8f) : colours::dim);
                g.drawEllipse (disc, 1.2f);
                g.setColour (on ? colours::background : (keySet.contains (pc) ? colours::text : colours::textDim));
                g.drawFittedText (juce::String::fromUTF8 (pc.name().c_str()), disc.toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
        }
    }

    g.restoreState();

    // Help line
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String::fromUTF8 ("clic : jouer la triade   maj+clic : l'insérer dans la progression"),
                helpArea.toFloat(), juce::Justification::centredLeft);

    // Side panel
    auto panel = panelArea.reduced (10);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (panelArea.toFloat(), 6.0f);

    auto line = [&] (juce::String text, juce::Colour colour, float size = 13.0f, bool bold = false, int height = 18)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (text, panel.removeFromTop (height), juce::Justification::centredLeft, 1, 0.8f);
    };

    if (ct)
    {
        line (juce::String::fromUTF8 ("Accord courant : ") + plr::symbolOf (ct->triad), juce::Colours::white, 15.0f, true, 22);
        line (ct->fromProgression ? juce::String::fromUTF8 ("accord sélectionné de la progression") : juce::String ("accord joué"),
              colours::textDim, 12.0f);
        panel.removeFromTop (6);
        for (const auto op : plr::kOps)
            line (plr::describeMove (op, ct->triad), plr::colourOf (op));
        juce::String compounds;
        for (const char* w : { "N", "S", "H" })
            if (const auto t = neo::applyWord (w, ct->triad))
                compounds << w << " : " << plr::symbolOf (*t) << "    ";
        line (compounds.trimEnd(), colours::text);
    }
    else
    {
        line (juce::String::fromUTF8 ("Aucune triade"), juce::Colours::white, 15.0f, true, 22);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Jouez une triade majeure ou mineure, cliquez un triangle "
                                                 "ou sélectionnez un accord de la progression."),
                          panel.removeFromTop (48), juce::Justification::topLeft, 3);
    }

    panel.removeFromTop (14);
    line ("Progression en P / L / R", juce::Colours::white, 14.0f, true, 22);

    const auto& prog = state.getProgression();
    if (prog.size() < 2)
        line (juce::String::fromUTF8 ("Ajoutez des accords pour voir les transformations qui les relient."), colours::textDim, 12.0f);

    for (std::size_t i = 1; i < prog.size() && panel.getHeight() >= 18; ++i)
    {
        const auto& a = progression[i - 1];
        const auto& b = progression[i];
        auto symbolOf = [&] (std::size_t k)
        {
            if (progression[k]) // rebuilt, so it follows the current tuning and naming
                return plr::symbolOf (*progression[k]);
            return juce::String::fromUTF8 ((prog[k].symbol.empty() ? prog[k].chord.symbol() : prog[k].symbol).c_str());
        };

        juce::String text = symbolOf (i - 1) + juce::String::fromUTF8 (" → ") + symbolOf (i) + "   ";
        juce::Colour colour = colours::text;
        if (! a || ! b)
        {
            text << juce::String::fromUTF8 ("(pas une triade)");
            colour = colours::textDim;
        }
        else if (const auto word = neo::shortestPath (*a, *b))
        {
            const auto shortWord = neo::abbreviate (*word);
            text << (word->empty() ? juce::String::fromUTF8 ("identique") : juce::String (shortWord));
            if (shortWord != *word)
                text << "  (" << juce::String (*word) << ")";
            colour = word->size() <= 1 ? colours::secondary : colours::text;
        }
        else
        {
            text << juce::String::fromUTF8 ("non relié");
            colour = colours::textDim;
        }

        const bool selected = static_cast<int> (i) == state.getSelectedChordIndex();
        line (text, selected ? juce::Colours::white : colour, 13.0f, selected);
    }
}

} // namespace mbox
