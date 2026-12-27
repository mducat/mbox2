#include "TonalMapComponent.h"
#include "Widget.h"

#include <cmath>
#include <map>

namespace mbox
{

namespace
{
    // Motion colours (legend + arrows).
    const juce::Colour kStrong    { 0xffffd54f };
    const juce::Colour kCommon    { 0xffb0bec5 };
    const juce::Colour kDeceptive { 0xfff06292 };
    const juce::Colour kPath      { 0xffffd54f };
    const juce::Colour kModeDot   { 0xff81c784 }; // chords of the chosen mode (same green as the instruments)
    const juce::Colour kParallel  { 0xffb39ddb };
    const juce::Colour kRetrograde { 0xffba68c8 };
    const juce::Colour kFree      { 0xff78828f };

    /** Of one chord, for its tooltip. */
    juce::String originName (theory::ChordOrigin o)
    {
        switch (o)
        {
            case theory::ChordOrigin::Diatonic:  return loc ("diatonique");
            case theory::ChordOrigin::Secondary: return loc ("dominante secondaire");
            case theory::ChordOrigin::Borrowed:  return loc ("emprunt au mode parallèle");
            case theory::ChordOrigin::Chromatic: return loc ("chromatique");
            case theory::ChordOrigin::Cadential: return loc ("cadence");
        }
        return {};
    }

    /** Heading of the legend. */
    juce::String originLabel (theory::ChordOrigin o)
    {
        switch (o)
        {
            case theory::ChordOrigin::Diatonic:  return loc ("DIATONIQUES");
            case theory::ChordOrigin::Secondary: return loc ("DOMINANTES SECONDAIRES");
            case theory::ChordOrigin::Borrowed:  return loc ("EMPRUNTS AU MODE PARALLÈLE");
            case theory::ChordOrigin::Chromatic: return loc ("CHROMATIQUES");
            case theory::ChordOrigin::Cadential: return loc ("CADENCE");
        }
        return {};
    }

    juce::String functionLabel (theory::HarmonicFunction f)
    {
        switch (f)
        {
            case theory::HarmonicFunction::Tonic:       return loc ("Tonique");
            case theory::HarmonicFunction::Subdominant: return loc ("Sous-dominante");
            case theory::HarmonicFunction::Dominant:    return loc ("Dominante");
        }
        return {};
    }

    juce::String functionRole (theory::HarmonicFunction f)
    {
        switch (f)
        {
            case theory::HarmonicFunction::Tonic:       return loc ("repos, stabilité");
            case theory::HarmonicFunction::Subdominant: return loc ("éloignement, préparation");
            case theory::HarmonicFunction::Dominant:    return loc ("tension vers la tonique");
        }
        return {};
    }

    juce::String strengthLabel (theory::MotionStrength s)
    {
        switch (s)
        {
            case theory::MotionStrength::Strong:    return loc ("forte");
            case theory::MotionStrength::Common:    return loc ("fréquente");
            case theory::MotionStrength::Deceptive: return loc ("rompue");
        }
        return {};
    }

    juce::Colour strengthColour (theory::MotionStrength s)
    {
        switch (s)
        {
            case theory::MotionStrength::Strong:    return kStrong;
            case theory::MotionStrength::Common:    return kCommon;
            case theory::MotionStrength::Deceptive: return kDeceptive;
        }
        return kCommon;
    }

    /** How the move to a chord of a retraced progression is drawn. */
    struct MoveStyle { juce::Colour colour; float thickness; bool dashed; };

    MoveStyle moveStyle (theory::JourneyMove m)
    {
        switch (m)
        {
            case theory::JourneyMove::Strong:     return { kStrong, 2.6f, false };
            case theory::JourneyMove::Common:     return { kCommon, 2.0f, false };
            case theory::JourneyMove::Deceptive:  return { kDeceptive, 2.0f, true };
            case theory::JourneyMove::Retrograde: return { kRetrograde, 2.0f, false };
            case theory::JourneyMove::Start:
            case theory::JourneyMove::Same:
            case theory::JourneyMove::Free:       break;
        }
        return { kFree, 1.6f, true };
    }

    /** Straight arrow of the legends. */
    void drawLegendArrow (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, float thickness, bool dashed)
    {
        juce::Path line, stroke, head;
        line.startNewSubPath (area.getX(), area.getCentreY());
        line.lineTo (area.getRight() - 6.0f, area.getCentreY());
        const juce::PathStrokeType type (thickness);
        if (dashed)
        {
            const float dashes[] { 5.0f, 3.0f };
            type.createDashedStroke (stroke, line, dashes, 2);
        }
        else
        {
            type.createStrokedPath (stroke, line);
        }
        g.setColour (colour);
        g.fillPath (stroke);
        const float x = area.getRight(), y = area.getCentreY();
        head.addTriangle (x, y, x - 7.0f, y - 4.0f, x - 7.0f, y + 4.0f);
        g.fillPath (head);
    }

    /** Same chord on the map: inversion ignored. */
    bool sameChord (const theory::RomanChord& a, const theory::RomanChord& b)
    {
        return a.withInversion (0) == b.withInversion (0);
    }

    /** Same chord up to its seventh (ii ~ ii7): used to fall back on visible cells. */
    bool sameFamily (const theory::RomanChord& a, const theory::RomanChord& b)
    {
        return a.degree == b.degree && a.alteration == b.alteration && a.origin == b.origin
            && a.targetDegree == b.targetDegree && a.special == b.special
            && a.chord.root() == b.chord.root();
    }

    /** Point where the segment from the rectangle's centre towards `towards` leaves the rectangle. */
    juce::Point<float> edgePoint (juce::Rectangle<float> r, juce::Point<float> towards)
    {
        const auto c = r.getCentre();
        const auto d = towards - c;
        const float ax = std::abs (d.x), ay = std::abs (d.y);
        if (ax < 1.0e-3f && ay < 1.0e-3f)
            return c;
        const float sx = ax >= 1.0e-3f ? (r.getWidth() * 0.5f) / ax : 1.0e9f;
        const float sy = ay >= 1.0e-3f ? (r.getHeight() * 0.5f) / ay : 1.0e9f;
        return c + d * juce::jmin (sx, sy, 1.0f);
    }

    /** Point where the segment from the circle's centre towards `towards` leaves the circle inscribed in r. */
    juce::Point<float> circleEdgePoint (juce::Rectangle<float> r, juce::Point<float> towards)
    {
        const auto c = r.getCentre();
        const auto d = towards - c;
        const float l = d.getDistanceFromOrigin();
        return l < 1.0e-3f ? c : c + d * (r.getWidth() * 0.5f / l);
    }

    /** Curved arrow from a to b (bowing to the left of the direction), with an arrowhead. */
    void drawCurvedArrow (juce::Graphics& g, juce::Rectangle<float> from, juce::Rectangle<float> to,
                          juce::Colour colour, float thickness, bool dashed, float bend = 0.22f, bool round = false)
    {
        const auto edge = round ? circleEdgePoint : edgePoint;
        const auto start = edge (from.expanded (3.0f), to.getCentre());
        const auto end   = edge (to.expanded (4.0f), from.getCentre());
        const auto delta = end - start;
        const float length = delta.getDistanceFromOrigin();
        if (length < 4.0f)
            return;

        // Long arrows (across a whole column) bend less, so they stay close to the cells they join.
        const float effectiveBend = length > 380.0f ? bend * 0.45f : bend;
        const juce::Point<float> normal (-delta.y / length, delta.x / length);
        const auto control = (start + end) * 0.5f + normal * (length * effectiveBend);

        juce::Path curve;
        curve.startNewSubPath (start);
        curve.quadraticTo (control, end);

        juce::Path stroke;
        juce::PathStrokeType type (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (dashed)
        {
            const float dashes[] { 6.0f, 4.0f };
            type.createDashedStroke (stroke, curve, dashes, 2);
        }
        else
        {
            type.createStrokedPath (stroke, curve);
        }

        // Soft halo so arrows stay readable over the cells.
        g.setColour (colours::background.withAlpha (0.55f));
        g.strokePath (curve, juce::PathStrokeType (thickness + 3.0f));
        g.setColour (colour);
        g.fillPath (stroke);

        const auto dir = (end - control);
        const float dl = juce::jmax (0.001f, dir.getDistanceFromOrigin());
        const auto u = dir / dl;
        const juce::Point<float> n (-u.y, u.x);
        const float headLength = 7.0f + thickness * 2.0f, headWidth = 4.0f + thickness * 1.5f;

        juce::Path head;
        head.addTriangle (end, end - u * headLength + n * headWidth, end - u * headLength - n * headWidth);
        g.fillPath (head);
    }

    constexpr int kBannerHeight  = 40;
    constexpr int kHeaderHeight  = 52;
    constexpr int kGroupHeight   = 22;
    constexpr int kCellWidth     = 80;
    constexpr int kCellHeight    = 46;
    constexpr int kHeroHeight    = 60;
    constexpr int kGap           = 6;
    constexpr int kColumnPadding = 10;
    constexpr int kNoPatternId   = 1000;

    // Target layout: sectors in degrees (0 = east, clockwise, y pointing down).
    struct Sector { theory::HarmonicFunction function; float from, to; };
    constexpr Sector kSectors[] {
        { theory::HarmonicFunction::Tonic,       -150.0f, -30.0f },
        { theory::HarmonicFunction::Dominant,     -30.0f,  90.0f },
        { theory::HarmonicFunction::Subdominant,   90.0f, 210.0f },
    };
    constexpr float kSectorSpan = 120.0f;
    constexpr float kTopMargin = 54.0f, kBottomMargin = 30.0f, kSideLabelWidth = 200.0f;

    // Crown of related keys: pills on a circle just outside the target.
    constexpr float kPillWidth = 124.0f, kPillHeight = 36.0f, kCrownGap = 14.0f;

    /** Distance from the centre to a pill's centre: its inner edge stays kCrownGap outside the target. */
    float crownRadius (float outer, float degrees)
    {
        const float a = juce::degreesToRadians (degrees);
        return outer + kCrownGap + kPillWidth * 0.5f * std::abs (std::cos (a)) + kPillHeight * 0.5f * std::abs (std::sin (a));
    }
    constexpr int kNoModulationId = 1;
    constexpr int kModulationPlanId = 99; // "Plan détaillé…": opens the modulation planner

    /** Where a related key sits on the crown (relatedKeys() order), and its colour. */
    float crownAngle (theory::Mode mode, std::size_t index)
    {
        static constexpr float major[] { -128.0f, -52.0f, 0.0f, 180.0f, 118.0f, 62.0f };  // vi iii V IV ii parallel
        static constexpr float minor[] { -128.0f, -52.0f, 0.0f, 180.0f, 62.0f, 118.0f };  // VI III v iv VII parallel
        return (mode == theory::Mode::Major ? major : minor)[juce::jmin<std::size_t> (index, 5)];
    }

    juce::Colour relationColour (const theory::RelatedKey& r, theory::Mode mode, std::size_t index)
    {
        if (r.parallel)
            return kParallel;
        static constexpr theory::HarmonicFunction F[] { theory::HarmonicFunction::Tonic, theory::HarmonicFunction::Tonic,
                                                        theory::HarmonicFunction::Dominant, theory::HarmonicFunction::Subdominant };
        if (index < 4)
            return functionColour (F[index]);
        return functionColour (mode == theory::Mode::Major ? theory::HarmonicFunction::Subdominant
                                                           : theory::HarmonicFunction::Dominant);
    }

    const Sector& sectorOf (theory::HarmonicFunction f)
    {
        for (const auto& s : kSectors)
            if (s.function == f)
                return s;
        return kSectors[0];
    }

    juce::Point<float> polar (juce::Point<float> c, float radius, float degrees)
    {
        const float a = juce::degreesToRadians (degrees);
        return { c.x + radius * std::cos (a), c.y + radius * std::sin (a) };
    }

    /** JUCE arcs measure angles clockwise from 12 o'clock. */
    float arcAngle (float degrees) { return juce::degreesToRadians (degrees + 90.0f); }

    /** 0 = the key's own chords, 1 = borrowed / cadential, 2 = applied / chromatic. */
    int ringOf (const theory::RomanChord& c)
    {
        switch (c.origin)
        {
            case theory::ChordOrigin::Diatonic:  return 0;
            case theory::ChordOrigin::Borrowed:
            case theory::ChordOrigin::Cadential: return 1;
            case theory::ChordOrigin::Secondary:
            case theory::ChordOrigin::Chromatic: return 2;
        }
        return 2;
    }

    const char* ringLabel (int ring)
    {
        switch (ring)
        {
            case 0:  return tr ("diatoniques");
            case 1:  return tr ("emprunts, cadence");
            default: return tr ("secondaires, chromatiques");
        }
    }

    /** The I / i triad: the centre of the target. */
    bool isHubChord (const theory::RomanChord& c)
    {
        return c.function == theory::HarmonicFunction::Tonic && c.origin == theory::ChordOrigin::Diatonic
            && c.degree == 0 && c.alteration == 0 && c.size() == 3;
    }
} // namespace

juce::Colour functionColour (theory::HarmonicFunction f)
{
    switch (f)
    {
        case theory::HarmonicFunction::Tonic:       return juce::Colour (0xff4fc3f7);
        case theory::HarmonicFunction::Subdominant: return juce::Colour (0xff81c784);
        case theory::HarmonicFunction::Dominant:    return juce::Colour (0xffff8a65);
    }
    return colours::text;
}

juce::String keyDisplayName (const theory::Key& k)
{
    return loc (k.mode == theory::Mode::Major ? "{0} majeur" : "{0} mineur", juce::String (k.tonic.name (k.prefersFlats())));
}

juce::String chordOriginName (theory::ChordOrigin origin) { return originName (origin); }

void drawJourneyMove (juce::Graphics& g, juce::Rectangle<float> area, theory::JourneyMove move, float alpha)
{
    const auto style = moveStyle (move);
    drawLegendArrow (g, area, style.colour.withMultipliedAlpha (alpha), style.thickness, style.dashed);
}

void drawJourneyArrow (juce::Graphics& g, juce::Line<float> line, theory::JourneyMove move, float alpha)
{
    const auto style = moveStyle (move);
    const float length = line.getLength();
    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (std::atan2 (line.getEndY() - line.getStartY(), line.getEndX() - line.getStartX()))
                        .translated (line.getStart()));
    drawLegendArrow (g, { 0.0f, -4.0f, length, 8.0f }, style.colour.withMultipliedAlpha (alpha), style.thickness + 0.4f, style.dashed);
}

// ---------------------------------------------------------------------------
// One clickable chord
// ---------------------------------------------------------------------------

class TonalMapComponent::ChordCell final : public juce::Component,
                                           public juce::SettableTooltipClient
{
public:
    ChordCell (TonalMapComponent& o, theory::RomanChord c) : owner (o), chord (std::move (c))
    {
        updateTooltip();
    }

    const theory::RomanChord& getChord() const noexcept { return chord; }

    bool isHighlighted() const noexcept { return highlighted; }
    void setHighlighted (bool h)
    {
        if (highlighted != h)
        {
            highlighted = h;
            repaint();
        }
    }

    bool isHero() const noexcept { return hero; }
    void setHero (bool h) { hero = h; }

    bool isRound() const noexcept { return round; }
    void setRound (bool r) { round = r; }

    bool hitTest (int x, int y) override
    {
        if (! round)
            return true;
        const auto c = getLocalBounds().toFloat().getCentre();
        return juce::Point<float> ((float) x, (float) y).getDistanceFrom (c) <= (float) getWidth() * 0.5f;
    }

    void paint (juce::Graphics& g) override
    {
        if (round)
        {
            paintRound (g);
            return;
        }

        const auto colour = functionColour (chord.function);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool hover = isMouseOver();
        const bool diatonic = chord.origin == theory::ChordOrigin::Diatonic;
        const float corner = hero ? 10.0f : 8.0f;

        if (highlighted)
        {
            g.setGradientFill (juce::ColourGradient (colour.brighter (0.15f), r.getTopLeft(),
                                                     colour.darker (0.25f), r.getBottomLeft(), false));
            g.fillRoundedRectangle (r, corner);
        }
        else
        {
            const auto top = hover ? colours::panel.interpolatedWith (colour, 0.22f) : colours::panel.brighter (0.06f);
            const auto bottom = hover ? colours::panel.interpolatedWith (colour, 0.10f) : colours::panel.darker (0.12f);
            g.setGradientFill (juce::ColourGradient (top, r.getTopLeft(), bottom, r.getBottomLeft(), false));
            g.fillRoundedRectangle (r, corner);

            if (diatonic)
            {
                // Coloured accent bar on the left of the key's own chords.
                juce::Path bar;
                bar.addRoundedRectangle (r.getX(), r.getY(), 4.0f, r.getHeight(), 2.0f, 2.0f, true, false, true, false);
                g.setColour (colour);
                g.fillPath (bar);
            }

            g.setColour (colour.withAlpha (hover ? 0.9f : (diatonic ? 0.45f : 0.28f)));
            if (diatonic || hover)
            {
                g.drawRoundedRectangle (r, corner, 1.0f);
            }
            else
            {
                juce::Path outline, dashed;
                outline.addRoundedRectangle (r, corner);
                const float dashes[] { 4.0f, 3.0f };
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
                g.fillPath (dashed);
            }
        }

        auto text = getLocalBounds().reduced (6, 3);
        if (diatonic && ! highlighted)
            text.removeFromLeft (2);

        const auto [numeral, symbol] = owner.labelsFor (chord);
        g.setColour (highlighted ? colours::background : colours::text);
        g.setFont (juce::FontOptions (hero ? 22.0f : 16.0f, juce::Font::bold));
        g.drawFittedText (numeral, text.removeFromTop (text.getHeight() * 3 / 5),
                          juce::Justification::centredBottom, 1, 0.6f);

        g.setColour (highlighted ? colours::background.withAlpha (0.75f) : colours::textDim);
        g.setFont (juce::FontOptions (hero ? 13.0f : 11.5f));
        g.drawFittedText (symbol, text, juce::Justification::centredTop, 1, 0.6f);

        if (owner.isInMode (chord))
            paintModeDot (g, { r.getRight() - 9.0f, r.getY() + 9.0f });
    }

    void mouseEnter (const juce::MouseEvent&) override { owner.setHoveredCell (this); repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { owner.setHoveredCell (nullptr); repaint(); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
            return;

        if (owner.trace)
        {
            if (owner.onTraceChordClicked)
                owner.onTraceChordClicked (chord);
        }
        else if (e.mods.isPopupMenu())
            showInversionMenu();
        else
            owner.chooseChord (chord);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        // Plain wheel scrolls the map; Ctrl/Cmd + wheel changes the inversion.
        if (! e.mods.isCommandDown() || owner.trace)
        {
            juce::Component::mouseWheelMove (e, wheel);
            return;
        }
        const int n = chord.size();
        const int step = (wheel.deltaY < 0.0f) ? 1 : -1;
        setInversion ((chord.inversion + step + n) % n);
    }

    void updateTooltip()
    {
        const auto [numeral, symbol] = owner.labelsFor (chord);
        juce::String tip = numeral + " - " + symbol;
        tip << "\n" << functionLabel (chord.function);
        if (chord.alternateFunction)
            tip << loc (" (aussi {0})", i18n::insideSentence (functionLabel (*chord.alternateFunction).toStdString()));
        tip << ", " << originName (chord.origin);
        tip << (owner.trace ? loc ("\nClic : aller à cet accord dans la progression analysée")
                            : loc ("\nClic : ajouter  -  Clic droit ou Ctrl+molette : renversement"));
        setTooltip (tip);
    }

private:
    static void paintModeDot (juce::Graphics& g, juce::Point<float> centre)
    {
        const auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre (centre);
        g.setColour (colours::background);
        g.fillEllipse (dot.expanded (1.5f));
        g.setColour (kModeDot);
        g.fillEllipse (dot);
    }

    void paintRound (juce::Graphics& g)
    {
        const auto colour = functionColour (chord.function);
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool hover = isMouseOver();
        const bool diatonic = chord.origin == theory::ChordOrigin::Diatonic;
        const float d = r.getWidth();

        if (highlighted)
        {
            g.setGradientFill (juce::ColourGradient (colour.brighter (0.2f), r.getCentreX(), r.getY(),
                                                     colour.darker (0.3f), r.getCentreX(), r.getBottom(), false));
            g.fillEllipse (r);
        }
        else
        {
            const auto top = hover ? colours::panel.interpolatedWith (colour, 0.30f)
                                   : colours::panel.interpolatedWith (colour, diatonic ? 0.10f : 0.04f).brighter (0.05f);
            const auto bottom = hover ? colours::panel.interpolatedWith (colour, 0.12f) : colours::panel.darker (0.15f);
            g.setGradientFill (juce::ColourGradient (top, r.getCentreX(), r.getY(), bottom, r.getCentreX(), r.getBottom(), false));
            g.fillEllipse (r);

            g.setColour (colour.withAlpha (hover ? 0.95f : (diatonic ? 0.75f : 0.40f)));
            if (diatonic || hover)
            {
                g.drawEllipse (r, hero ? 2.4f : (diatonic ? 1.7f : 1.2f));
            }
            else
            {
                juce::Path outline, dashed;
                outline.addEllipse (r);
                const float dashes[] { 4.0f, 3.0f };
                juce::PathStrokeType (1.1f).createDashedStroke (dashed, outline, dashes, 2);
                g.fillPath (dashed);
            }
        }

        // Text inside the circle: the numeral on the widest part, the chord name below.
        auto text = r.reduced (d * 0.07f, d * 0.16f);
        const auto [numeral, symbol] = owner.labelsFor (chord);
        g.setColour (highlighted ? colours::background : colours::text);
        g.setFont (juce::FontOptions (d * (hero ? 0.26f : 0.29f), juce::Font::bold));
        g.drawFittedText (numeral, text.removeFromTop (text.getHeight() * 0.58f).toNearestInt(),
                          juce::Justification::centredBottom, 1, 0.55f);

        g.setColour (highlighted ? colours::background.withAlpha (0.75f) : colours::textDim);
        g.setFont (juce::FontOptions (juce::jmax (9.5f, d * (hero ? 0.15f : 0.20f))));
        g.drawFittedText (symbol, text.reduced (d * 0.06f, 0.0f).toNearestInt(),
                          juce::Justification::centredTop, 1, 0.6f);

        if (owner.isInMode (chord))
            paintModeDot (g, { r.getCentreX() + d * 0.33f, r.getCentreY() - d * 0.33f });
    }

    void setInversion (int inversion)
    {
        chord = chord.withInversion (inversion);
        updateTooltip();
        repaint();
    }

    void showInversionMenu()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (loc ("Renversement"));
        for (int i = 0; i < chord.size(); ++i)
        {
            const auto candidate = chord.withInversion (i);
            if (candidate.inversion != i)
                break; // augmented sixths only exist in one position
            menu.addItem (i + 1, juce::String (candidate.numeral()) + "   (" + juce::String (candidate.symbol()) + ")",
                          true, i == chord.inversion);
        }

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [safe = juce::Component::SafePointer<ChordCell> (this)] (int result)
                            {
                                if (safe == nullptr || result == 0)
                                    return;
                                safe->setInversion (result - 1);
                                safe->owner.chooseChord (safe->chord);
                            });
    }

    TonalMapComponent& owner;
    theory::RomanChord chord;
    bool highlighted = false;
    bool hero = false;
    bool round = false;
};

// ---------------------------------------------------------------------------
// Canvas (columns) and overlay (arrows)
// ---------------------------------------------------------------------------

class TonalMapComponent::Canvas final : public juce::Component
{
public:
    explicit Canvas (TonalMapComponent& o) : owner (o) {}
    void paint (juce::Graphics& g) override { owner.paintCanvas (g); }

private:
    TonalMapComponent& owner;
};

class TonalMapComponent::Overlay final : public juce::Component
{
public:
    explicit Overlay (TonalMapComponent& o) : owner (o) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override { owner.paintOverlay (g); }

private:
    TonalMapComponent& owner;
};

// One related key on the crown: click to show (or hide) the modulation to it.
class TonalMapComponent::KeyPill final : public juce::Component,
                                         public juce::SettableTooltipClient
{
public:
    KeyPill (TonalMapComponent& o, theory::RelatedKey r, juce::Colour c) : owner (o), related (std::move (r)), colour (c)
    {
        updateTooltip();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    const theory::Key& getKey() const noexcept { return related.key; }

    void updateTooltip()
    {
        setTooltip (owner.trace ? loc ("La progression passe en {0}\nClic : n'étudier que ce passage", keyDisplayName (related.key))
                                : loc ("Moduler vers {0}\nAccords pivots et chemin de modulation sur la carte", keyDisplayName (related.key)));
    }

    void paint (juce::Graphics& g) override
    {
        const bool on = owner.modulation && owner.modulation->to == related.key;
        const bool hover = isMouseOver();
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float corner = r.getHeight() * 0.5f;

        g.setColour (on ? colour : colours::panel.interpolatedWith (colour, hover ? 0.22f : 0.06f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (colour.withAlpha (on || hover ? 1.0f : 0.6f));
        g.drawRoundedRectangle (r, corner, on ? 2.0f : 1.2f);

        auto text = getLocalBounds().reduced (8, 3);
        g.setColour (on ? colours::background : colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawFittedText (keyDisplayName (related.key), text.removeFromTop (text.getHeight() / 2 + 2),
                          juce::Justification::centredBottom, 1, 0.7f);
        g.setColour (on ? colours::background.withAlpha (0.8f) : colours::textDim);
        g.setFont (juce::FontOptions (10.5f));
        g.drawFittedText (juce::String::fromUTF8 (related.description.c_str()) + "  (" + juce::String (related.numeral) + ")",
                          text, juce::Justification::centredTop, 1, 0.7f);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
            return;
        if (owner.trace)
        {
            if (owner.onTraceKeyClicked)
                owner.onTraceKeyClicked (theory::Key (related.key)); // the pill may be rebuilt meanwhile
            return;
        }
        const bool on = owner.modulation && owner.modulation->to == related.key;
        owner.setModulationTarget (on ? std::nullopt : std::optional<theory::Key> (related.key));
    }

private:
    TonalMapComponent& owner;
    theory::RelatedKey related;
    juce::Colour colour;
};

// ---------------------------------------------------------------------------
// Map
// ---------------------------------------------------------------------------

TonalMapComponent::TonalMapComponent()
    : canvas (std::make_unique<Canvas> (*this)),
      overlay (std::make_unique<Overlay> (*this))
{
    columns[0].function = theory::HarmonicFunction::Tonic;
    columns[1].function = theory::HarmonicFunction::Subdominant;
    columns[2].function = theory::HarmonicFunction::Dominant;

    canvas->addAndMakeVisible (*overlay);
    viewport.setViewedComponent (canvas.get(), false);
    viewport.setScrollBarsShown (true, true);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    keyLabel.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    keyLabel.setColour (juce::Label::textColourId, colours::text);
    keyLabel.setText (keyDisplayName (key), juce::dontSendNotification);
    addAndMakeVisible (keyLabel);

    for (auto* g : { &layoutGroup, &chordsGroup, &motionsGroup, &patternGroup })
    {
        addAndMakeVisible (g);
        g->toBack(); // behind their controls
    }

    auto styleToggle = [this] (juce::Button& b, const char* text, const char* tip)
    {
        b.setButtonText (juce::String::fromUTF8 (text));
        b.setTooltip (juce::String::fromUTF8 (tip));
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonColourId, colours::panel);
        b.setColour (juce::TextButton::buttonOnColourId, colours::accent.withAlpha (0.28f));
        b.setColour (juce::TextButton::textColourOffId, colours::textDim);
        b.setColour (juce::TextButton::textColourOnId, colours::text);
        b.setColour (juce::ComboBox::outlineColourId, colours::dim);
        addAndMakeVisible (b);
    };

    auto setupFamily = [this, styleToggle] (juce::Button& b, const char* text, const char* tip, bool& flag)
    {
        styleToggle (b, text, tip);
        b.setToggleState (flag, juce::dontSendNotification);
        b.onClick = [this, &b, &flag]
        {
            flag = b.getToggleState();
            rebuild();
        };
    };
    setupFamily (seventhsToggle,  tr ("Septièmes"),    tr ("Afficher les accords de septième"), options.sevenths);
    setupFamily (secondaryToggle, tr ("Secondaires"),  tr ("Dominantes secondaires (V/x, V7/x, vii°7/x)"), options.secondaryDominants);
    setupFamily (borrowedToggle,  tr ("Emprunts"),     tr ("Accords empruntés au mode parallèle"), options.borrowedChords);
    setupFamily (chromaticToggle, tr ("Chromatiques"), tr ("Sixte napolitaine et sixtes augmentées"), options.chromaticChords);

    styleToggle (motionsToggle, tr ("Mouvements"),
                 tr ("Flèches vers les accords qui suivent naturellement l'accord survolé (ou le dernier de la progression)"));
    motionsToggle.setColour (juce::TextButton::buttonOnColourId, kStrong.withAlpha (0.30f));
    motionsToggle.setToggleState (true, juce::dontSendNotification);
    motionsToggle.onClick = [this] { updateFocus(); };

    styleToggle (analysisToggle, tr ("Analyse"),
                 tr ("Retracer sur la carte une progression déjà écrite, ou une progression célèbre : son trajet, ses tonalités, ses cadences"));
    analysisToggle.onClick = [this] { if (onAnalysisToggled) onAnalysisToggled (analysisToggle.getToggleState()); };

    for (auto* b : { &radialButton, &columnsButton, &timelineButton })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (0x7a11);
        b->setColour (juce::TextButton::buttonColourId, colours::panel);
        b->setColour (juce::TextButton::buttonOnColourId, colours::dim);
        b->setColour (juce::TextButton::textColourOffId, colours::textDim);
        b->setColour (juce::TextButton::textColourOnId, colours::text);
        addAndMakeVisible (b);
    }
    radialButton.setButtonText (loc ("Cible"));
    columnsButton.setButtonText (loc ("Colonnes"));
    radialButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    columnsButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    radialButton.setTooltip (loc ("Disposition en cible : la tonique au centre, trois secteurs T / SD / D"));
    columnsButton.setTooltip (loc ("Disposition en trois colonnes T / SD / D"));
    radialButton.setToggleState (true, juce::dontSendNotification);
    radialButton.onClick   = [this] { if (radialButton.getToggleState())   { chooseTimeline (false); setLayout (Layout::Radial); } };
    columnsButton.onClick  = [this] { if (columnsButton.getToggleState())  { chooseTimeline (false); setLayout (Layout::Columns); } };
    timelineButton.onClick = [this] { if (timelineButton.getToggleState()) chooseTimeline (true); };
    timelineButton.setTooltip (loc ("Disposition en frise : les accords de gauche à droite, chacun sur la ligne de sa fonction, sans flèches qui se croisent"));
    timelineButton.setVisible (false); // "Analyse" mode only

    extensionBox.addItem (loc ("Accords tels quels"), 1);
    extensionBox.addItem (loc ("Avec 7e"), 2);
    extensionBox.addItem (loc ("Avec 7e et 9e"), 3);
    extensionBox.addItem (loc ("Avec 7e, 9e et 11e"), 4);
    extensionBox.setSelectedId (1, juce::dontSendNotification);
    extensionBox.setTooltip (loc ("Enrichir automatiquement les accords de la carte (notes de leur gamme) : étiquettes, son et accords ajoutés à la progression"));
    extensionBox.onChange = [this]
    {
        static constexpr theory::Extension values[] { theory::Extension::None, theory::Extension::Seventh,
                                                      theory::Extension::Ninth, theory::Extension::Eleventh };
        extension = values[juce::jlimit (0, 3, extensionBox.getSelectedId() - 1)];
        rebuild();
    };
    addAndMakeVisible (extensionBox);

    patternBox.setTextWhenNothingSelected (loc ("Enchaînement..."));
    patternBox.setTooltip (loc ("Afficher un enchaînement courant sur la carte (numéroté), à écouter ou ajouter à la progression"));
    patternBox.onChange = [this] { patternChanged(); };
    addAndMakeVisible (patternBox);

    modulationBox.setTextWhenNothingSelected (loc ("Moduler vers..."));
    modulationBox.setTooltip (loc ("Montrer une modulation vers une tonalité voisine : accords pivots et chemin pivot - V7 - nouvelle tonique. « Plan détaillé » "
                                   ": toutes les façons de moduler, vers n'importe quelle tonalité"));
    modulationBox.onChange = [this] { modulationChanged(); };
    addAndMakeVisible (modulationBox);

    recentreButton.setColour (juce::TextButton::buttonColourId, functionColour (theory::HarmonicFunction::Tonic).withAlpha (0.25f));
    recentreButton.setColour (juce::TextButton::textColourOffId, colours::text);
    recentreButton.setTooltip (loc ("Passer la carte (et la tonalité de l'application) dans la nouvelle tonalité"));
    recentreButton.onClick = [this] { if (modulation && onKeyRequested) onKeyRequested (modulation->to); };
    addChildComponent (recentreButton);

    for (auto* b : { &playPatternButton, &addPatternButton })
    {
        b->setColour (juce::TextButton::buttonColourId, colours::panel);
        b->setColour (juce::TextButton::textColourOffId, colours::text);
        addAndMakeVisible (b);
    }
    playPatternButton.setButtonText (loc ("Écouter"));
    addPatternButton.setButtonText (loc ("Ajouter"));
    playPatternButton.setTooltip (loc ("Jouer l'enchaînement"));
    addPatternButton.setTooltip (loc ("Ajouter l'enchaînement à la progression"));
    playPatternButton.onClick = [this] { if (onPatternPlay) if (auto p = currentPattern(); ! p.empty()) onPatternPlay (p); };
    addPatternButton.onClick  = [this] { if (onPatternAdd)  if (auto p = currentPattern(); ! p.empty()) onPatternAdd (p); };

    rebuild();
}

TonalMapComponent::~TonalMapComponent() = default;

void TonalMapComponent::setKey (const theory::Key& newKey)
{
    if (newKey == key)
        return;

    key = newKey;
    modulation.reset();
    keyLabel.setText (keyDisplayName (key), juce::dontSendNotification);
    rebuild();
}

void TonalMapComponent::setModeNotes (std::optional<theory::PitchClassSet> notes, const juce::String& name)
{
    if (notes == modeNotes && name == modeName)
        return;
    modeNotes = notes;
    modeName = name;
    repaint();
    for (auto& c : cells)
        c->repaint();
}

bool TonalMapComponent::isInMode (const theory::RomanChord& rc) const
{
    if (! modeNotes)
        return false;
    for (const auto& pc : rc.chord.pitchClasses().toVector())
        if (! modeNotes->contains (pc))
            return false;
    return true;
}

void TonalMapComponent::setSelection (const std::vector<theory::RomanChord>& chords)
{
    selection = chords;
    updateHighlights();
    updateFocus();
}

void TonalMapComponent::setTrace (std::optional<Trace> newTrace)
{
    const bool modeChanged = trace.has_value() != newTrace.has_value();
    trace = std::move (newTrace);

    if (modeChanged)
    {
        analysisToggle.setToggleState (trace.has_value(), juce::dontSendNotification);
        motionsToggle.setEnabled (! trace);
        timelineButton.setVisible (trace.has_value());
        auto& chosen = showsTimeline() ? timelineButton : (layout == Layout::Radial ? radialButton : columnsButton);
        chosen.setToggleState (true, juce::dontSendNotification);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &patternBox, &modulationBox, &playPatternButton, &addPatternButton })
            c->setVisible (! trace);
        for (auto& cell : cells)
            cell->updateTooltip();
        for (auto& pill : keyPills)
            pill->updateTooltip();
        patternBox.setSelectedId (kNoPatternId, juce::dontSendNotification);
        setModulationTarget (std::nullopt); // lays everything out again
        if (layout == Layout::Radial)
            viewport.setViewPosition (juce::roundToInt (radial.centre.x) - viewport.getViewWidth() / 2,
                                      juce::roundToInt (radial.centre.y) - viewport.getViewHeight() / 2);
    }
    else
    {
        layoutKeyPills();
    }
    updateHighlights();
    updateFocus();
    showCurrentStop();
    repaint();
}

void TonalMapComponent::chooseTimeline (bool chosen)
{
    if (! trace || chosen == timelineChosen)
        return;
    timelineChosen = chosen;
    resized();
    showCurrentStop();
    if (onTimelineToggled)
        onTimelineToggled();
}

void TonalMapComponent::showCurrentStop()
{
    if (! trace || ! juce::isPositiveAndBelow (trace->current, static_cast<int> (traceCells.size())))
        return;
    const auto* cell = traceCells[static_cast<std::size_t> (trace->current)];
    if (cell == nullptr || viewport.getViewArea().contains (cell->getBounds()))
        return;
    const auto centre = cell->getBounds().getCentre();
    viewport.setViewPosition (juce::jmax (0, centre.x - viewport.getViewWidth() / 2), juce::jmax (0, centre.y - viewport.getViewHeight() / 2));
}

void TonalMapComponent::chooseChord (const theory::RomanChord& chord)
{
    if (onChordChosen)
        onChordChosen (chord);
}

void TonalMapComponent::setHoveredCell (ChordCell* cell)
{
    if (cell == nullptr && hoveredCell != nullptr && hoveredCell->isMouseOver())
        return; // mouseExit of a cell after the next one's mouseEnter
    if (hoveredCell != cell)
    {
        hoveredCell = cell;
        updateFocus();
    }
}

void TonalMapComponent::setLayout (Layout newLayout)
{
    if (layout == newLayout)
        return;
    layout = newLayout;
    viewport.setViewPosition (0, 0);
    resized();
    updateFocus();
}

std::pair<juce::String, juce::String> TonalMapComponent::labelsFor (const theory::RomanChord& chord) const
{
    if (const auto x = theory::extendChord (chord, extension))
        return { juce::String::fromUTF8 (x->numeral.c_str()), juce::String::fromUTF8 (x->symbol.c_str()) };
    return { juce::String::fromUTF8 (chord.numeral().c_str()), juce::String::fromUTF8 (chord.symbol().c_str()) };
}

void TonalMapComponent::rebuild()
{
    hoveredCell = nullptr;
    for (auto& column : columns)
        column.cells.clear();
    cells.clear();

    // With extensions every triad gets its seventh: a seventh cell would repeat its triad's
    // (sevenths with no triad of their own, vii°7/x or Ger+6, stay).
    auto chords = theory::chordsInKey (key, options);
    if (extension != theory::Extension::None)
    {
        const auto all = chords;
        std::erase_if (chords, [&] (const theory::RomanChord& c)
        {
            return c.size() == 4 && theory::extendChord (c, extension).has_value()
                && std::any_of (all.begin(), all.end(), [&] (const theory::RomanChord& t)
                                { return t.size() == 3 && sameFamily (t, c); });
        });
    }
    seventhsToggle.setEnabled (extension == theory::Extension::None);

    for (auto& chord : chords)
    {
        auto cell = std::make_unique<ChordCell> (*this, chord);
        canvas->addAndMakeVisible (*cell);
        columns[static_cast<std::size_t> (chord.function)].cells.push_back (cell.get());
        cells.push_back (std::move (cell));
    }
    overlay->toFront (false);

    // Progressions of the mode (the selected one is kept when the mode stays the same).
    const auto previous = patternBox.getSelectedId();
    patternBox.clear (juce::dontSendNotification);
    patternBox.addItem (loc ("Aucun enchaînement"), kNoPatternId);
    patternBox.addSeparator();
    const auto& patterns = theory::commonProgressions (key.mode);
    for (int i = 0; i < static_cast<int> (patterns.size()); ++i)
        patternBox.addItem (juce::String::fromUTF8 (patterns[(std::size_t) i].name.c_str()), i + 1);
    if (previous != kNoPatternId && previous > 0 && previous <= static_cast<int> (patterns.size()))
        patternBox.setSelectedId (previous, juce::dontSendNotification);

    // Related keys: the modulation picker and the crown.
    related = theory::relatedKeys (key);
    modulationBox.clear (juce::dontSendNotification);
    modulationBox.addItem (loc ("Pas de modulation"), kNoModulationId);
    modulationBox.addSeparator();
    keyPills.clear();
    for (std::size_t i = 0; i < related.size(); ++i)
    {
        const auto& r = related[i];
        modulationBox.addItem (keyDisplayName (r.key) + "  (" + juce::String::fromUTF8 (r.description.c_str()) + ")",
                               static_cast<int> (i) + 2);
        auto pill = std::make_unique<KeyPill> (*this, r, relationColour (r, key.mode, i));
        canvas->addChildComponent (*pill);
        keyPills.push_back (std::move (pill));
        if (modulation && modulation->to == r.key)
            modulationBox.setSelectedId (static_cast<int> (i) + 2, juce::dontSendNotification);
    }
    modulationBox.addSeparator();
    modulationBox.addItem (loc ("Plan détaillé, autre tonalité…"), kModulationPlanId);
    if (modulation && modulationBox.getSelectedId() < 2)
        modulation.reset(); // the target is not related to the new key
    overlay->toFront (false);

    updateHighlights();
    resized();
    patternChanged();
}

int TonalMapComponent::currentPatternIndex() const
{
    const int id = patternBox.getSelectedId();
    const int count = static_cast<int> (theory::commonProgressions (key.mode).size());
    return (id >= 1 && id <= count) ? id - 1 : -1;
}

std::vector<theory::RomanChord> TonalMapComponent::currentPattern() const
{
    if (modulation)
        return modulation->path;

    const int i = currentPatternIndex();
    const auto& patterns = theory::commonProgressions (key.mode);
    if (i < 0 || i >= static_cast<int> (patterns.size()))
        return {};
    return theory::realise (key, patterns[static_cast<std::size_t> (i)]);
}

void TonalMapComponent::patternChanged()
{
    // A progression and a modulation are not shown together.
    if (currentPatternIndex() >= 0 && modulation)
    {
        modulation.reset();
        modulationBox.setSelectedId (kNoModulationId, juce::dontSendNotification);
    }

    const bool any = currentPatternIndex() >= 0 || modulation.has_value();
    playPatternButton.setEnabled (any);
    addPatternButton.setEnabled (any);
    playPatternButton.setTooltip (juce::String::fromUTF8 (modulation ? tr ("Jouer la modulation") : tr ("Jouer l'enchaînement")));
    addPatternButton.setTooltip (juce::String::fromUTF8 (modulation ? tr ("Ajouter la modulation à la progression")
                                                                    : tr ("Ajouter l'enchaînement à la progression")));

    recentreButton.setVisible (modulation.has_value());
    if (modulation)
        recentreButton.setButtonText (loc ("Recentrer sur {0}", keyDisplayName (modulation->to)));

    for (auto& pill : keyPills)
        pill->repaint();
    resized();
    repaint(); // legend / description
    updateFocus();
}

void TonalMapComponent::modulationChanged()
{
    const int id = modulationBox.getSelectedId();
    if (id == kModulationPlanId)
    {
        // Not a target: open the planner, and put the picker back where it was.
        const auto target = modulation ? std::optional<theory::Key> (modulation->to) : std::nullopt;
        setModulationTarget (target);
        if (onModulationPlanRequested)
            onModulationPlanRequested (target);
        return;
    }
    const auto index = static_cast<std::size_t> (id - 2);
    setModulationTarget (id >= 2 && index < related.size() ? std::optional<theory::Key> (related[index].key) : std::nullopt);
}

void TonalMapComponent::setModulationTarget (std::optional<theory::Key> target)
{
    if (target && *target != key)
    {
        modulation = theory::planModulation (key, *target);
        patternBox.setSelectedId (kNoPatternId, juce::dontSendNotification);
        for (std::size_t i = 0; i < related.size(); ++i)
            if (related[i].key == *target)
                modulationBox.setSelectedId (static_cast<int> (i) + 2, juce::dontSendNotification);
    }
    else
    {
        modulation.reset();
        modulationBox.setSelectedId (kNoModulationId, juce::dontSendNotification);
    }
    patternChanged();
}

std::vector<TonalMapComponent::ChordCell*> TonalMapComponent::pathCells() const
{
    std::vector<ChordCell*> out;
    if (modulation)
    {
        for (const auto& c : modulation->pathInSource)
            out.push_back (c ? findCell (*c) : nullptr);
        return out;
    }
    for (const auto& c : currentPattern())
        out.push_back (findCell (c));
    return out;
}

void TonalMapComponent::updateHighlights()
{
    traceCells.clear();
    if (trace)
    {
        for (const auto& stop : trace->stops)
            traceCells.push_back (stop.chord ? findCell (*stop.chord) : nullptr);
        for (auto& cell : cells)
        {
            const auto at = std::find (traceCells.begin(), traceCells.end(), cell.get());
            cell->setHighlighted (trace->current < 0 ? at != traceCells.end()
                                                     : juce::isPositiveAndBelow (trace->current, static_cast<int> (traceCells.size()))
                                                           && traceCells[static_cast<std::size_t> (trace->current)] == cell.get());
        }
        canvas->repaint();
        return;
    }

    for (auto& cell : cells)
    {
        const auto& c = cell->getChord();
        const bool extended = extension != theory::Extension::None;
        cell->setHighlighted (std::any_of (selection.begin(), selection.end(), [&] (const theory::RomanChord& s)
                                           { return sameChord (s, c) || (extended && sameFamily (s, c)); }));
    }
    canvas->repaint();
}

TonalMapComponent::ChordCell* TonalMapComponent::findCell (const theory::RomanChord& chord) const
{
    for (const auto& cell : cells)
        if (sameChord (cell->getChord(), chord))
            return cell.get();
    for (const auto& cell : cells)
        if (sameFamily (cell->getChord(), chord))
            return cell.get();
    return nullptr;
}

std::vector<std::pair<TonalMapComponent::ChordCell*, theory::MotionStrength>>
TonalMapComponent::motionsFrom (const theory::RomanChord& from) const
{
    std::vector<std::pair<ChordCell*, theory::MotionStrength>> out;
    for (const auto& cell : cells)
    {
        const auto& to = cell->getChord();

        // One arrow per chord: skip the seventh when its triad is on the map.
        if (to.size() == 4 && std::any_of (cells.begin(), cells.end(), [&] (const auto& other)
                { return other->getChord().size() == 3 && sameFamily (other->getChord(), to); }))
            continue;

        if (const auto s = theory::motionStrength (from, to))
            out.emplace_back (cell.get(), *s);
    }
    return out;
}

void TonalMapComponent::updateFocus()
{
    // Dim every cell that is not part of what the arrows show.
    std::vector<ChordCell*> focused;

    if (trace)
    {
        for (auto* cell : traceCells)
            if (cell != nullptr)
                focused.push_back (cell);
    }
    else if (const auto path = pathCells(); ! path.empty())
    {
        for (auto* cell : path)
            if (cell != nullptr)
                focused.push_back (cell);
        if (modulation)
            for (const auto& p : modulation->pivots)
                if (auto* cell = findCell (p.inSource))
                    focused.push_back (cell);
    }
    else if (motionsToggle.getToggleState() && hoveredCell != nullptr)
    {
        focused.push_back (hoveredCell);
        for (const auto& [cell, strength] : motionsFrom (hoveredCell->getChord()))
            focused.push_back (cell);
    }

    for (auto& cell : cells)
    {
        const bool on = focused.empty() || cell->isHighlighted()
                     || std::find (focused.begin(), focused.end(), cell.get()) != focused.end();
        cell->setAlpha (on ? 1.0f : 0.32f);
    }

    overlay->repaint();
    canvas->repaint();
}

void TonalMapComponent::resized()
{
    auto area = getLocalBounds().reduced (10, 8);

    // What the frieze shows does not depend on the families of chords.
    viewport.setVisible (! showsTimeline());
    for (juce::Component* c : std::initializer_list<juce::Component*> { &seventhsToggle, &secondaryToggle, &borrowedToggle, &chromaticToggle, &extensionBox })
        c->setVisible (! showsTimeline());

    {
        auto row = area.removeFromTop (kToolbarRowHeight);
        row.removeFromRight (kToolbarReserve);
        keyLabel.setBounds (toolbarControlsArea (row.removeFromLeft (row.getWidth() >= 860 ? 130 : 104)));
        layoutGroup.layout (row, { { &radialButton }, { &columnsButton, 0, -ToolGroup::kGap },
                                    { &timelineButton, 0, -ToolGroup::kGap } }, ! trace || showsTimeline() || row.getWidth() >= 700);
        row.removeFromLeft (8);
        // The enrichment list takes what the family toggles leave.
        const int toggles = ToolGroup::widthFor ({ { &seventhsToggle }, { &secondaryToggle }, { &borrowedToggle }, { &chromaticToggle } }, true);
        chordsGroup.layout (row, { { &seventhsToggle }, { &secondaryToggle }, { &borrowedToggle }, { &chromaticToggle },
                                   { &extensionBox, juce::jlimit (110, 170, row.getWidth() - toggles - ToolGroup::kGap - 4), 4 } });
    }
    area.removeFromTop (2);
    {
        auto row = area.removeFromTop (kToolbarRowHeight);
        motionsGroup.layout (row, { { &motionsToggle }, { &analysisToggle } }, row.getWidth() >= 860);
        row.removeFromLeft (8);
        patternGroup.layout (row, { { &patternBox, 190 }, { &modulationBox, 210 }, { &playPatternButton, 0, 4 }, { &addPatternButton },
                                    { &recentreButton, 0, 4 } });
        row.removeFromLeft (12);
        legendArea = row;
    }
    area.removeFromTop (4);
    sideArea = trace ? area.removeFromRight (juce::jlimit (240, 340, area.getWidth() * 3 / 10)) : juce::Rectangle<int>();
    if (trace)
        area.removeFromRight (8);

    viewport.setBounds (area);

    for (auto& cell : cells)
        cell->setRound (layout == Layout::Radial);

    if (layout == Layout::Radial)
        layoutRadial (area);
    else
        layoutColumns (area);
    layoutKeyPills();

    overlay->setBounds (canvas->getLocalBounds());
    canvas->repaint();
}

void TonalMapComponent::layoutKeyPills()
{
    for (std::size_t i = 0; i < keyPills.size(); ++i)
    {
        auto& pill = *keyPills[i];
        const bool visited = ! trace || std::find (trace->keys.begin(), trace->keys.end(), pill.getKey()) != trace->keys.end();
        pill.setVisible (layout == Layout::Radial && visited);
        const float angle = crownAngle (key.mode, i);
        const auto centre = polar (radial.centre, crownRadius (radial.outerRadius, angle), angle);
        pill.setBounds (juce::Rectangle<float> (kPillWidth, kPillHeight).withCentre (centre).toNearestInt());
    }
}

void TonalMapComponent::layoutColumns (juce::Rectangle<int> area)
{
    const int width = area.getWidth() - viewport.getScrollBarThickness() - 2;
    bannerArea = { 0, 0, width, kBannerHeight };

    const int columnWidth = (width - 2 * kGap) / 3;
    int bottom = kBannerHeight;
    int x = 0;
    for (auto& column : columns)
    {
        column.bounds = { x, kBannerHeight, columnWidth, 0 };
        x += columnWidth + kGap;
        bottom = juce::jmax (bottom, layoutColumn (column));
    }

    // Columns share the same height: the viewport height, or the tallest content.
    const int height = juce::jmax (bottom + kGap, area.getHeight());
    for (auto& column : columns)
        column.bounds.setBottom (height - 1);

    canvas->setSize (width, height);
}

void TonalMapComponent::layoutRadial (juce::Rectangle<int> area)
{
    // Slots per [ring][sector], in generation order; the I / i triad goes to the centre.
    // In the two inner rings a slot holds a triad and, just outside it, its seventh.
    using Slot = std::array<ChordCell*, 2>; // { triad, seventh }
    ChordCell* hub = nullptr;
    for (auto& cell : cells)
    {
        cell->setHero (false);
        if (hub == nullptr && isHubChord (cell->getChord()))
            hub = cell.get();
    }

    std::array<std::array<std::vector<Slot>, 3>, 3> slots;
    for (auto& cell : cells)
    {
        if (cell.get() == hub)
            continue;
        const auto& c = cell->getChord();
        const auto& sector = sectorOf (c.function);
        const auto ring = (std::size_t) ringOf (c);
        auto& bucket = slots[ring][(std::size_t) std::distance (std::begin (kSectors), &sector)];

        if (ring < 2 && c.size() == 4)
        {
            const auto triad = std::find_if (bucket.begin(), bucket.end(), [&] (const Slot& slot)
                { return slot[0] != nullptr && slot[1] == nullptr && sameFamily (slot[0]->getChord(), c); });
            if (triad != bucket.end())
            {
                (*triad)[1] = cell.get();
                continue;
            }
            if (hub != nullptr && sameFamily (hub->getChord(), c))
            {
                bucket.push_back ({ nullptr, cell.get() }); // IM7 / i7: outside the centre
                continue;
            }
        }
        bucket.push_back ({ cell.get(), nullptr });
    }

    // Lays the rings out for a cell diameter d; returns the outer radius. Cells are
    // placed (relative to the centre) only when `place` is true.
    const auto plan = [&] (float d, bool place) -> float
    {
        const float gap = juce::jmax (3.0f, d * 0.09f);
        const float hubRadius = hub != nullptr ? d * 0.78f : d * 0.35f;
        const float span = juce::degreesToRadians (kSectorSpan);
        // The first ring starts far enough out to hold three chords per sector.
        float start = juce::jmax (hubRadius + gap * 1.6f, d * 1.12f);
        float outer = hubRadius;

        if (place)
        {
            radial.hubRadius = hubRadius;
            radial.gap = gap;
            if (hub != nullptr)
                hub->setBounds (juce::Rectangle<float> (hubRadius * 2.0f, hubRadius * 2.0f)
                                    .withCentre (radial.centre).toNearestInt());
        }

        // Rows (sub-rings) a ring needs when it starts at `from`; places its cells if asked.
        const auto layoutRing = [&] (std::size_t ring, float from, bool placeCells)
        {
            int rows = 0;
            for (std::size_t s = 0; s < 3; ++s)
            {
                const auto& bucket = slots[ring][s];
                const bool paired = std::any_of (bucket.begin(), bucket.end(), [] (const Slot& x) { return x[1] != nullptr; });
                int placed = 0, row = 0;
                while (placed < (int) bucket.size())
                {
                    const float rr = from + d * 0.5f + (float) row * (d + gap);
                    const float arc = rr * span - gap;
                    const int capacity = juce::jmax (1, (int) std::floor ((arc - d) / (d + gap)) + 1);
                    const int k = juce::jmin (capacity, (int) bucket.size() - placed);

                    if (placeCells)
                    {
                        const auto& sector = kSectors[s];
                        const float mid = (sector.from + sector.to) * 0.5f;
                        const float step = juce::radiansToDegrees ((d + gap) / rr);
                        // First chords nearest the tonic: clockwise in D, anticlockwise in SD.
                        const float dir = sector.function == theory::HarmonicFunction::Subdominant ? -1.0f : 1.0f;
                        for (int j = 0; j < k; ++j)
                        {
                            const float angle = mid + dir * ((float) j - (float) (k - 1) * 0.5f) * step;
                            const auto& slot = bucket[(std::size_t) (placed + j)];
                            for (std::size_t layer = 0; layer < 2; ++layer)
                                if (auto* cell = slot[layer])
                                    cell->setBounds (juce::Rectangle<float> (d, d)
                                                         .withCentre (polar (radial.centre, rr + (float) layer * (d + gap), angle))
                                                         .toNearestInt());
                        }
                    }
                    placed += k;
                    row += paired ? 2 : 1;
                }
                rows = juce::jmax (rows, row);
            }
            return rows;
        };

        for (std::size_t ring = 0; ring < 3; ++ring)
        {
            int rows = layoutRing (ring, start, false);

            // Pushing the ring outwards so the fullest sector fits on one line is often
            // more compact than wrapping it (and keeps triads and sevenths together).
            std::size_t most = 0;
            for (std::size_t s = 0; s < 3; ++s)
                most = juce::jmax (most, slots[ring][s].size());
            if (most > 1)
            {
                const float rr = ((float) (most - 1) * (d + gap) + d + gap) / span + 0.5f;
                const float wider = juce::jmax (start, rr - d * 0.5f);
                const int widerRows = layoutRing (ring, wider, false);
                if (wider + (float) widerRows * (d + gap) < start + (float) rows * (d + gap))
                {
                    start = wider;
                    rows = widerRows;
                }
            }

            if (place)
                layoutRing (ring, start, true);

            if (rows == 0)
            {
                if (place)
                    radial.rings[ring] = {};
                continue;
            }

            const float band = (float) rows * (d + gap) - gap;
            if (place)
                radial.rings[ring] = { start, start + band };
            outer = start + band;
            start += band + gap * 1.8f;
        }
        return outer;
    };

    const float viewW = (float) (area.getWidth() - viewport.getScrollBarThickness() - 2);
    const float viewH = (float) (area.getHeight() - 2);
    // Room for the sector labels and the crown of related keys.
    const auto neededWidth  = [] (float r) { return 2.0f * juce::jmax (r + kCrownGap + kPillWidth + 12.0f,
                                                                       r * 0.866f + 14.0f + kSideLabelWidth); };
    const auto below        = [] (float r) { return juce::jmax (r + kBottomMargin,
                                                                crownRadius (r, 62.0f) * 0.883f + kPillHeight * 0.5f + 10.0f); };
    const auto neededHeight = [below] (float r) { return r + kTopMargin + below (r); };

    float d = 64.0f, outer = plan (d, false);
    while (d > 36.0f && (neededWidth (outer) > viewW || neededHeight (outer) > viewH))
    {
        d -= 2.0f;
        outer = plan (d, false);
    }

    const float width  = juce::jmax (viewW, neededWidth (outer));
    const float height = juce::jmax (viewH, neededHeight (outer));
    radial.outerRadius = outer;
    radial.centre = { width * 0.5f, kTopMargin + outer + (height - neededHeight (outer)) * 0.5f };
    plan (d, true);
    if (hub != nullptr)
        hub->setHero (true);

    canvas->setSize ((int) width, (int) height);
}

int TonalMapComponent::layoutColumn (Column& column)
{
    auto inner = column.bounds.withHeight (10000).reduced (kColumnPadding).withTrimmedTop (kHeaderHeight - kColumnPadding + 4);

    // Even number of cells per row so a triad and its seventh stay side by side.
    int perRow = juce::jmax (1, (inner.getWidth() + kGap) / (kCellWidth + kGap));
    if (perRow > 1)
        perRow -= perRow % 2;
    const int cellWidth = (inner.getWidth() - (perRow - 1) * kGap) / perRow;

    int y = inner.getY();
    int x = 0;
    int rowHeight = kCellHeight;
    int rowIndex = 0;
    std::optional<theory::ChordOrigin> currentOrigin;
    std::optional<int> previousTarget;

    for (auto* cell : column.cells)
    {
        const auto origin = cell->getChord().origin;
        if (origin != currentOrigin)
        {
            if (currentOrigin)
                y += rowHeight + kGap;
            y += kGroupHeight;
            x = 0;
            rowIndex = 0;
            currentOrigin = origin;
        }
        else if (x == perRow
                 || (rowIndex == 0 && origin == theory::ChordOrigin::Diatonic && x == juce::jmin (2, perRow))
                 || (origin == theory::ChordOrigin::Secondary && x > 0
                     && cell->getChord().targetDegree != previousTarget))
        {
            // Rows wrap when full, after the primary chord and its seventh, and before
            // each group of applied chords (V/x, V7/x, vii°7/x).
            y += rowHeight + kGap;
            x = 0;
            ++rowIndex;
        }

        // The column's primary chord (I, IV, V and their sevenths) is drawn larger.
        const bool hero = origin == theory::ChordOrigin::Diatonic && rowIndex == 0;
        rowHeight = hero ? kHeroHeight : kCellHeight;
        cell->setHero (hero);

        cell->setBounds (inner.getX() + x * (cellWidth + kGap), y, cellWidth, rowHeight);
        previousTarget = cell->getChord().targetDegree;
        ++x;
    }

    return column.cells.empty() ? inner.getY() : y + rowHeight + kColumnPadding;
}

void TonalMapComponent::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // Description of the modulation or the chosen progression, else the legend of the motion arrows.
    if (modulation)
    {
        juce::String text = loc ("Vers {0} : ", keyDisplayName (modulation->to));
        if (modulation->pivot)
            text << loc ("pivot {0} ({1} = {2})", modulation->pivot->inSource.symbol(), modulation->pivot->inSource.numeral(), modulation->pivot->inTarget.numeral());
        else if (modulation->path.size() > 1)
            text << loc ("pas de pivot, passage par {0} ({1})", modulation->path[1].symbol(), modulation->path[1].numeral());
        if (modulation->path.size() > 2)
            text << loc (", puis {0} (V7 de la nouvelle tonalité)", modulation->path[modulation->path.size() - 2].symbol());
        g.setColour (kPath);
        g.setFont (juce::FontOptions (12.5f).withStyle ("Italic"));
        g.drawFittedText (text, legendArea, juce::Justification::centredLeft, 2);
    }
    else if (const int i = currentPatternIndex(); i >= 0)
    {
        const auto& p = theory::commonProgressions (key.mode)[static_cast<std::size_t> (i)];
        g.setColour (kPath);
        g.setFont (juce::FontOptions (12.5f).withStyle ("Italic"));
        g.drawFittedText (loc (p.description), legendArea, juce::Justification::centredLeft, 1);
    }
    else if (trace || motionsToggle.getToggleState())
    {
        paintMoveLegend (g);
    }

    // Chords of the chosen mode, at the right end of the legend row.
    if (modeNotes && ! legendArea.isEmpty())
    {
        const auto text = loc ("accords du mode {0}", modeName);
        const auto f = juce::FontOptions (12.0f);
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (f), text)) + 22;
        auto r = legendArea.withTrimmedLeft (legendArea.getWidth() - w).withSizeKeepingCentre (w, 18);
        g.setColour (kModeDot);
        g.fillEllipse (r.removeFromLeft (16).withSizeKeepingCentre (8, 8).toFloat());
        g.setColour (colours::textDim);
        g.setFont (f);
        g.drawText (text, r, juce::Justification::centredLeft);
    }
}

void TonalMapComponent::paintMoveLegend (juce::Graphics& g)
{
    struct Item { juce::Colour colour; float thickness; bool dashed; juce::String text; };
    std::vector<Item> items;
    for (const auto s : { theory::MotionStrength::Strong, theory::MotionStrength::Common, theory::MotionStrength::Deceptive })
        items.push_back ({ strengthColour (s), s == theory::MotionStrength::Strong ? 2.6f : 1.8f, s == theory::MotionStrength::Deceptive, strengthLabel (s) });
    if (trace)
        for (const auto m : { theory::JourneyMove::Retrograde, theory::JourneyMove::Free })
        {
            const auto style = moveStyle (m);
            items.push_back ({ style.colour, style.thickness, style.dashed,
                               m == theory::JourneyMove::Retrograde ? loc ("retour D vers SD") : loc ("autre enchaînement") });
        }

    auto r = legendArea.reduced (0, 6);
    const auto font = juce::FontOptions (11.5f);
    g.setFont (font);
    for (const auto& item : items)
    {
        const int width = juce::jmax (90, 26 + 4 + juce::GlyphArrangement::getStringWidthInt (juce::Font (font), item.text) + 14);
        if (r.getWidth() < width - 10)
            break;
        auto place = r.removeFromLeft (width);
        drawLegendArrow (g, place.removeFromLeft (26).toFloat(), item.colour, item.thickness, item.dashed);
        g.setColour (colours::textDim);
        g.drawText (item.text, place.withTrimmedLeft (4), juce::Justification::centredLeft);
    }
}

void TonalMapComponent::paintCanvas (juce::Graphics& g)
{
    g.fillAll (colours::background);

    if (layout == Layout::Radial)
        paintRadial (g);
    else
        paintColumns (g);

    // Glow under the chords of the progression.
    for (const auto& cell : cells)
        if (cell->isHighlighted() && cell->isVisible())
        {
            juce::Path p;
            if (cell->isRound())
                p.addEllipse (cell->getBounds().toFloat().reduced (1.5f));
            else
                p.addRoundedRectangle (cell->getBounds().toFloat(), 8.0f);
            juce::DropShadow (functionColour (cell->getChord().function).withAlpha (0.55f), 14, {}).drawForPath (g, p);
        }
}

void TonalMapComponent::paintRadial (juce::Graphics& g)
{
    const auto c = radial.centre;
    const float outer = radial.outerRadius;
    const float pad = radial.gap * 0.7f;
    static constexpr float ringAlpha[] { 0.16f, 0.10f, 0.06f };

    // Halo around the tonic at the centre.
    {
        const auto tc = functionColour (theory::HarmonicFunction::Tonic);
        const float r = radial.hubRadius * 1.9f;
        g.setGradientFill (juce::ColourGradient (tc.withAlpha (0.22f), c.x, c.y, tc.withAlpha (0.0f), c.x + r, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    }

    for (const auto& sector : kSectors)
    {
        const auto colour = functionColour (sector.function);
        const float a0 = arcAngle (sector.from + 0.9f), a1 = arcAngle (sector.to - 0.9f);

        // Ring bands, fading outwards.
        for (std::size_t ring = 0; ring < 3; ++ring)
        {
            const auto band = radial.rings[ring];
            if (band.isEmpty())
                continue;
            const float ro = band.getEnd() + pad, ri = band.getStart() - pad;
            juce::Path p;
            p.addPieSegment (c.x - ro, c.y - ro, ro * 2.0f, ro * 2.0f, a0, a1, ri / ro);
            g.setColour (colours::panel.interpolatedWith (colour, ringAlpha[ring]));
            g.fillPath (p);
            g.setColour (colour.withAlpha (0.22f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }

        // Label outside the sector: badge, name, role.
        const float mid = (sector.from + sector.to) * 0.5f;
        juce::Rectangle<float> box;
        juce::Justification just = juce::Justification::centredLeft;
        if (sector.function == theory::HarmonicFunction::Tonic)
        {
            box = { c.x - 120.0f, c.y - outer - pad - 46.0f, 240.0f, 40.0f };
        }
        else
        {
            const auto p = polar (c, outer + pad + 14.0f, mid);
            box = sector.function == theory::HarmonicFunction::Dominant
                      ? juce::Rectangle<float> (p.x, p.y - 4.0f, kSideLabelWidth, 40.0f)
                      : juce::Rectangle<float> (p.x - kSideLabelWidth, p.y - 4.0f, kSideLabelWidth, 40.0f);
            just = sector.function == theory::HarmonicFunction::Dominant ? juce::Justification::centredLeft
                                                                         : juce::Justification::centredRight;
        }

        const auto nameFont = juce::FontOptions (17.0f, juce::Font::bold);
        const auto roleFont = juce::FontOptions (11.5f);
        const auto name = functionLabel (sector.function), role = functionRole (sector.function);
        const float textWidth = (float) juce::jmax (juce::GlyphArrangement::getStringWidthInt (juce::Font (nameFont), name),
                                                    juce::GlyphArrangement::getStringWidthInt (juce::Font (roleFont), role)) + 4.0f;
        const float blockWidth = 34.0f + 8.0f + textWidth;
        float x = box.getX();
        if (just == juce::Justification::centredRight)  x = box.getRight() - blockWidth;
        if (sector.function == theory::HarmonicFunction::Tonic) x = box.getCentreX() - blockWidth * 0.5f;

        const auto badge = juce::Rectangle<float> (x, box.getCentreY() - 17.0f, 34.0f, 34.0f);
        g.setColour (colour);
        g.fillEllipse (badge);
        g.setColour (colours::background);
        g.setFont (juce::FontOptions (sector.function == theory::HarmonicFunction::Subdominant ? 13.0f : 16.0f, juce::Font::bold));
        g.drawText (theory::functionName (sector.function, true), badge, juce::Justification::centred);

        const auto text = juce::Rectangle<float> (badge.getRight() + 8.0f, box.getY(), textWidth, box.getHeight());
        g.setColour (colour);
        g.setFont (nameFont);
        g.drawText (name, text.withTrimmedBottom (text.getHeight() * 0.5f - 2.0f), juce::Justification::bottomLeft);
        g.setColour (colours::textDim);
        g.setFont (roleFont);
        g.drawText (role, text.withTrimmedTop (text.getHeight() * 0.5f + 2.0f), juce::Justification::topLeft);
    }

    // The functional cycle around the target: T -> SD -> D -> T, at the sector boundaries.
    {
        const float r = outer + pad + 9.0f;
        struct Hop { float boundary; theory::HarmonicFunction to; };
        const Hop hops[] { { 210.0f, theory::HarmonicFunction::Subdominant },
                           {  90.0f, theory::HarmonicFunction::Dominant },
                           { -30.0f, theory::HarmonicFunction::Tonic } };
        for (const auto& hop : hops)
        {
            // Anticlockwise on screen: from boundary + 11 to boundary - 11 degrees.
            const float from = hop.boundary + 11.0f, to = hop.boundary - 11.0f;
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, arcAngle (from), arcAngle (to), true);
            const auto colour = functionColour (hop.to).withAlpha (0.75f);
            g.setColour (colour);
            g.strokePath (arc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const auto end = polar (c, r, to);
            const float t = juce::degreesToRadians (to);
            const juce::Point<float> u (std::sin (t), -std::cos (t)); // direction of decreasing angle
            const juce::Point<float> n (-u.y, u.x);
            juce::Path head;
            head.addTriangle (end + u * 3.0f, end - u * 7.0f + n * 4.5f, end - u * 7.0f - n * 4.5f);
            g.fillPath (head);
        }

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f).withStyle ("Italic"));
        const auto p = polar (c, r + 10.0f, -30.0f);
        g.drawText (loc ("résolution"), juce::Rectangle<float> (p.x + 4.0f, p.y - 16.0f, 90.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    // The crown of related keys (pills are child components).
    if (! keyPills.empty())
    {
        const float r = outer + kCrownGap + kPillHeight * 0.5f;
        juce::Path circle, dotted;
        circle.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        const float dashes[] { 2.0f, 6.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dotted, circle, dashes, 2);
        g.setColour (colours::dim);
        g.fillPath (dotted);
    }

    // Ring legend, top left.
    {
        auto r = juce::Rectangle<float> (8.0f, 8.0f, 230.0f, 14.0f);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold).withKerningFactor (0.08f));
        g.setColour (colours::textDim);
        g.drawText (loc ("ANNEAUX, DU CENTRE VERS L'EXTÉRIEUR"), r, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.5f));
        int n = 1;
        for (std::size_t ring = 0; ring < 3; ++ring)
        {
            if (radial.rings[ring].isEmpty())
                continue;
            r.translate (0.0f, 17.0f);
            const auto dot = juce::Rectangle<float> (r.getX(), r.getY() + 1.0f, 12.0f, 12.0f);
            g.setColour (colours::panel.interpolatedWith (colours::text, ringAlpha[ring] * 1.6f));
            g.fillEllipse (dot);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            g.drawText (juce::String (n++), dot, juce::Justification::centred);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText (juce::String::fromUTF8 (ringLabel ((int) ring)), r.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
        }
    }
}

void TonalMapComponent::paintColumns (juce::Graphics& g)
{
    // Banner: T -> SD -> D, and back to T (resolution).
    {
        const auto mid = [&] (int i) { return static_cast<float> (columns[(std::size_t) i].bounds.getCentreX()); };
        const float y  = static_cast<float> (bannerArea.getBottom()) - 10.0f;
        const float yTop = static_cast<float> (bannerArea.getY()) + 8.0f;
        const auto tc = functionColour (theory::HarmonicFunction::Tonic);
        const auto sc = functionColour (theory::HarmonicFunction::Subdominant);
        const auto dc = functionColour (theory::HarmonicFunction::Dominant);

        auto straight = [&] (float x1, float x2, juce::Colour c1, juce::Colour c2)
        {
            juce::Path p;
            p.addArrow ({ x1, y, x2, y }, 2.0f, 10.0f, 9.0f);
            g.setGradientFill (juce::ColourGradient (c1.withAlpha (0.8f), x1, y, c2.withAlpha (0.8f), x2, y, false));
            g.fillPath (p);
        };
        straight (mid (0) + 60.0f, mid (1) - 60.0f, tc, sc);
        straight (mid (1) + 60.0f, mid (2) - 60.0f, sc, dc);

        juce::Path back;
        back.startNewSubPath (mid (2), y - 6.0f);
        back.cubicTo (mid (2), yTop - 4.0f, mid (0), yTop - 4.0f, mid (0), y - 6.0f);
        juce::Path stroked;
        const float dashes[] { 6.0f, 4.0f };
        juce::PathStrokeType (1.6f).createDashedStroke (stroked, back, dashes, 2);
        g.setGradientFill (juce::ColourGradient (dc.withAlpha (0.7f), mid (2), y, tc.withAlpha (0.7f), mid (0), y, false));
        g.fillPath (stroked);
        juce::Path head;
        head.addTriangle (mid (0), y - 1.0f, mid (0) - 5.0f, y - 10.0f, mid (0) + 5.0f, y - 10.0f);
        g.setColour (tc.withAlpha (0.8f));
        g.fillPath (head);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f).withStyle ("Italic"));
        g.drawText (loc ("résolution"),
                    juce::Rectangle<float> (mid (1) - 60.0f, yTop + 2.0f, 120.0f, 14.0f), juce::Justification::centred);
    }

    for (const auto& column : columns)
    {
        const auto colour = functionColour (column.function);
        const auto r = column.bounds.toFloat();

        g.setGradientFill (juce::ColourGradient (colours::panel.interpolatedWith (colour, 0.10f), r.getX(), r.getY(),
                                                 colours::panel.withAlpha (0.55f), r.getX(), r.getY() + 260.0f, false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (colour.withAlpha (0.28f));
        g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);

        // Header: badge + name + role.
        auto header = column.bounds.reduced (kColumnPadding, 0).withHeight (kHeaderHeight).withTrimmedTop (6);
        const auto badge = header.removeFromLeft (38).withSizeKeepingCentre (34, 34).toFloat();
        g.setColour (colour);
        g.fillEllipse (badge);
        g.setColour (colours::background);
        g.setFont (juce::FontOptions (column.function == theory::HarmonicFunction::Subdominant ? 13.0f : 16.0f, juce::Font::bold));
        g.drawText (theory::functionName (column.function, true), badge, juce::Justification::centred);

        header.removeFromLeft (6);
        g.setColour (colour);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (functionLabel (column.function), header.removeFromTop (header.getHeight() / 2 + 2),
                    juce::Justification::bottomLeft);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (functionRole (column.function), header, juce::Justification::topLeft);

        // Group labels above the first cell of each origin, with a hairline.
        std::optional<theory::ChordOrigin> currentOrigin;
        for (const auto* cell : column.cells)
        {
            const auto origin = cell->getChord().origin;
            if (origin == currentOrigin)
                continue;
            currentOrigin = origin;

            auto labelArea = juce::Rectangle<int> (column.bounds.getX() + kColumnPadding, cell->getY() - kGroupHeight,
                                                   column.bounds.getWidth() - 2 * kColumnPadding, kGroupHeight - 4);
            const auto text = originLabel (origin);
            const auto font = juce::FontOptions (9.5f, juce::Font::bold).withKerningFactor (0.08f);
            g.setFont (font);
            const int textWidth = juce::GlyphArrangement::getStringWidthInt (juce::Font (font), text) + 8;
            g.setColour (colours::textDim);
            g.drawText (text, labelArea, juce::Justification::bottomLeft);
            g.setColour (colours::dim.withAlpha (0.8f));
            g.drawHorizontalLine (labelArea.getBottom() - 4, static_cast<float> (labelArea.getX() + textWidth),
                                  static_cast<float> (labelArea.getRight()));
        }
    }
}

void TonalMapComponent::paintTrace (juce::Graphics& g)
{
    const bool round = layout == Layout::Radial;
    const int count = static_cast<int> (traceCells.size());
    const auto cellAt = [this] (int i) { return traceCells[static_cast<std::size_t> (i)]; };
    const auto moveAt = [this] (int i) { return trace->stops[static_cast<std::size_t> (i)].move; };
    const bool stepping = juce::isPositiveAndBelow (trace->current, count);
    constexpr int kTail = 4; // moves drawn behind the current chord

    const auto draw = [&] (int i, float thickness, float alpha)
    {
        const auto style = moveStyle (moveAt (i));
        drawCurvedArrow (g, cellAt (i - 1)->getBounds().toFloat(), cellAt (i)->getBounds().toFloat(),
                         style.colour.withMultipliedAlpha (alpha), style.thickness + thickness, style.dashed, 0.2f, round);
    };
    const auto joins = [&] (int i) { return cellAt (i - 1) != nullptr && cellAt (i) != nullptr && cellAt (i - 1) != cellAt (i); };

    int from = 0, to = count - 1;
    if (stepping)
    {
        // The last moves fading out, and faintly the next one.
        from = juce::jmax (0, trace->current - kTail);
        to = juce::jmin (count - 1, trace->current + 1);
        if (to > trace->current && joins (to))
            draw (to, 0.0f, 0.35f);
        for (int i = from + 1; i <= trace->current; ++i)
            if (joins (i))
                draw (i, i == trace->current ? 1.2f : 0.0f, 1.0f - 0.2f * static_cast<float> (trace->current - i));
    }
    else
    {
        // One arrow per pair of chords, thicker when the move comes back; the weakest first.
        std::map<std::pair<ChordCell*, ChordCell*>, std::pair<int, int>> times; // -> { index of the first one, count }
        for (int i = 1; i < count; ++i)
            if (joins (i))
                ++times.try_emplace ({ cellAt (i - 1), cellAt (i) }, i, 0).first->second.second;
        std::vector<std::pair<int, int>> moves;
        for (const auto& [cellsJoined, seen] : times)
            moves.push_back (seen);
        std::sort (moves.begin(), moves.end(), [&] (const auto& a, const auto& b)
        {
            const int x = static_cast<int> (moveAt (a.first)), y = static_cast<int> (moveAt (b.first));
            return x != y ? x > y : a.first < b.first;
        });
        for (const auto& [i, seen] : moves)
            draw (i, 1.1f * static_cast<float> (juce::jmin (seen, 5) - 1), 1.0f);
    }

    if (stepping)
        if (const auto* cell = cellAt (trace->current))
        {
            g.setColour (juce::Colours::white);
            if (round)
                g.drawEllipse (cell->getBounds().toFloat().expanded (2.0f), 2.0f);
            else
                g.drawRoundedRectangle (cell->getBounds().toFloat().expanded (2.0f), 9.0f, 2.0f);
        }

    // The places in the progression, on each chord: "1 · 5 · 9 +2".
    std::vector<std::pair<ChordCell*, std::vector<int>>> places;
    for (int i = from; i <= to; ++i)
        if (auto* cell = cellAt (i))
        {
            auto at = std::find_if (places.begin(), places.end(), [cell] (const auto& p) { return p.first == cell; });
            if (at == places.end())
                at = places.insert (places.end(), { cell, {} });
            at->second.push_back (i);
        }

    const auto font = juce::FontOptions (11.0f, juce::Font::bold);
    g.setFont (font);
    for (const auto& [cell, indices] : places)
    {
        const bool isCurrent = stepping && cell == cellAt (trace->current);
        juce::String text;
        if (isCurrent)
        {
            text = juce::String (trace->stops[static_cast<std::size_t> (trace->current)].number);
        }
        else
        {
            constexpr std::size_t kMax = 3;
            for (std::size_t k = 0; k < juce::jmin (kMax, indices.size()); ++k)
                text << (k > 0 ? juce::String::fromUTF8 (" · ") : juce::String()) << trace->stops[static_cast<std::size_t> (indices[k])].number;
            if (indices.size() > kMax)
                text << " +" << static_cast<int> (indices.size() - kMax);
        }

        const auto r = cell->getBounds().toFloat();
        const auto anchor = round ? polar (r.getCentre(), r.getWidth() * 0.5f, -90.0f) : juce::Point<float> (r.getCentreX(), r.getY() + 1.0f);
        const float width = juce::jmax (18.0f, static_cast<float> (juce::GlyphArrangement::getStringWidthInt (juce::Font (font), text)) + 10.0f);
        const auto pill = juce::Rectangle<float> (width, 17.0f).withCentre (anchor);
        g.setColour (colours::background);
        g.fillRoundedRectangle (pill.expanded (1.5f), 10.0f);
        g.setColour (isCurrent || ! stepping ? colours::text : colours::textDim);
        g.fillRoundedRectangle (pill, 8.5f);
        g.setColour (colours::background);
        g.drawText (text, pill, juce::Justification::centred);
    }
}

void TonalMapComponent::paintOverlay (juce::Graphics& g)
{
    if (trace)
    {
        paintTrace (g);
        return;
    }

    auto boundsOf = [] (const ChordCell* c) { return c->getBounds().toFloat(); };
    const bool round = layout == Layout::Radial;

    // Modulation: pivot chords circled, with their degree in the new key.
    if (modulation)
    {
        for (const auto& p : modulation->pivots)
        {
            auto* cell = findCell (p.inSource);
            if (cell == nullptr)
                continue;
            const bool chosen = modulation->pivot && modulation->pivot->inSource == p.inSource;
            const auto r = boundsOf (cell).expanded (4.0f);
            g.setColour (kPath.withAlpha (chosen ? 1.0f : 0.75f));
            if (round)
                g.drawEllipse (r, chosen ? 2.6f : 1.6f);
            else
                g.drawRoundedRectangle (r, 10.0f, chosen ? 2.6f : 1.6f);
        }
    }

    // Tags "= ii": the pivots' degrees in the new key, drawn above the arrows.
    const auto drawPivotTags = [&]
    {
        if (! modulation)
            return;
        for (const auto& p : modulation->pivots)
        {
            auto* cell = findCell (p.inSource);
            if (cell == nullptr)
                continue;
            const auto r = boundsOf (cell).expanded (4.0f);

            // Outside the cell: away from the centre of the target (below the hub), below in columns.
            auto at = juce::Point<float> (r.getCentreX(), r.getBottom() + 4.0f);
            if (round && ! cell->isHero())
            {
                const auto d = r.getCentre() - radial.centre;
                const float l = juce::jmax (1.0f, d.getDistanceFromOrigin());
                at = r.getCentre() + d * ((r.getWidth() * 0.5f + 6.0f) / l);
            }

            const auto label = juce::String::fromUTF8 ("= ") + juce::String (p.inTarget.numeral());
            const auto font = juce::FontOptions (11.0f, juce::Font::bold);
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (juce::Font (font), label) + 14.0f;
            const auto tag = juce::Rectangle<float> (w, 16.0f).withCentre (at);
            g.setColour (colours::background);
            g.fillRoundedRectangle (tag.expanded (1.5f), 9.0f);
            g.setColour (kPath);
            g.fillRoundedRectangle (tag, 8.0f);
            g.setColour (colours::background);
            g.setFont (font);
            g.drawText (label, tag, juce::Justification::centred);
        }
    };

    // A chosen progression or modulation: numbered path.
    if (const auto onPath = pathCells(); ! onPath.empty())
    {
        // Arrows join consecutive chords that are on the map (a missing one is skipped).
        ChordCell* previous = nullptr;
        for (auto* cell : onPath)
        {
            if (cell == nullptr)
                continue;
            if (previous != nullptr && previous != cell)
                drawCurvedArrow (g, boundsOf (previous), boundsOf (cell), kPath, 3.0f, false, 0.18f, round);
            previous = cell;
        }

        // Numbers (a chord used twice gets both, side by side).
        std::map<ChordCell*, int> usedOnCell;
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        for (std::size_t i = 0; i < onPath.size(); ++i)
        {
            auto* cell = onPath[i];
            if (cell == nullptr)
                continue;
            const int k = usedOnCell[cell]++;
            const auto r = boundsOf (cell);
            const auto anchor = round ? polar (r.getCentre(), r.getWidth() * 0.5f, -135.0f)
                                      : juce::Point<float> (r.getX() + 4.0f, r.getY() + 3.0f);
            const auto badge = juce::Rectangle<float> (19.0f, 19.0f)
                                   .withCentre (anchor.translated (21.0f * static_cast<float> (k), 0.0f));
            g.setColour (colours::background);
            g.fillEllipse (badge.expanded (2.0f));
            g.setColour (kPath);
            g.fillEllipse (badge);
            g.setColour (colours::background);
            g.drawText (juce::String (static_cast<int> (i) + 1), badge, juce::Justification::centred);
        }

        drawPivotTags();
        return;
    }

    if (! motionsToggle.getToggleState())
        return;

    // Hovered chord, else the last chord of the progression: where can it go?
    const ChordCell* source = hoveredCell;
    float alpha = 1.0f;
    if (source == nullptr && ! selection.empty())
    {
        source = findCell (selection.back());
        alpha = 0.55f;
    }
    if (source == nullptr)
        return;

    // Weak arrows first so the strong ones stay on top.
    auto motions = motionsFrom (source->getChord());
    std::stable_sort (motions.begin(), motions.end(), [] (const auto& a, const auto& b)
                      { return static_cast<int> (a.second) > static_cast<int> (b.second); });

    for (const auto& [cell, strength] : motions)
        drawCurvedArrow (g, boundsOf (source), boundsOf (cell), strengthColour (strength).withMultipliedAlpha (alpha),
                         strength == theory::MotionStrength::Strong ? 2.6f : 1.8f,
                         strength == theory::MotionStrength::Deceptive, 0.22f, round);

    // Outline the source.
    g.setColour (juce::Colours::white.withAlpha (0.8f * alpha));
    if (round)
        g.drawEllipse (boundsOf (source).expanded (2.0f), 1.5f);
    else
        g.drawRoundedRectangle (boundsOf (source).expanded (2.0f), 9.0f, 1.5f);
}

} // namespace mbox
