#include "Toolbar.h"

#include "Widget.h"

namespace mbox
{

namespace
{
    // Icons are drawn in a 24 x 24 box: `stroke` paths are outlined, `fill` paths filled.
    struct IconPaths
    {
        juce::Path stroke, fill;
    };

    void line (juce::Path& p, float x1, float y1, float x2, float y2)
    {
        p.startNewSubPath (x1, y1);
        p.lineTo (x2, y2);
    }

    void arrowHead (juce::Path& p, float x, float y, float angle, float size = 3.5f)
    {
        // Two strokes from the tip (x, y), the arrow pointing at `angle` (radians, 0 = right).
        const float a1 = angle + juce::MathConstants<float>::pi * 0.8f;
        const float a2 = angle - juce::MathConstants<float>::pi * 0.8f;
        line (p, x, y, x + size * std::cos (a1), y + size * std::sin (a1));
        line (p, x, y, x + size * std::cos (a2), y + size * std::sin (a2));
    }

    void note (IconPaths& i, float x, float y, float stemHeight = 10.0f)
    {
        // A filled note head (x, y = centre) with its stem up on the right.
        i.fill.addEllipse (x - 2.6f, y - 2.0f, 5.2f, 4.0f);
        line (i.stroke, x + 2.4f, y, x + 2.4f, y - stemHeight);
    }

    IconPaths pathsFor (Icon icon)
    {
        IconPaths i;
        auto& s = i.stroke;
        auto& f = i.fill;
        constexpr float pi = juce::MathConstants<float>::pi;

        switch (icon)
        {
            case Icon::none:
                break;

            case Icon::play:
                f.addTriangle (7.0f, 4.5f, 7.0f, 19.5f, 19.5f, 12.0f);
                break;

            case Icon::stop:
                f.addRoundedRectangle (6.0f, 6.0f, 12.0f, 12.0f, 1.5f);
                break;

            case Icon::loop:
                s.addCentredArc (12.0f, 12.0f, 7.0f, 7.0f, 0.0f, 0.35f, pi - 0.25f, true);
                arrowHead (s, 12.0f + 7.0f * std::sin (pi - 0.25f), 12.0f - 7.0f * std::cos (pi - 0.25f), pi * 0.95f);
                s.addCentredArc (12.0f, 12.0f, 7.0f, 7.0f, 0.0f, pi + 0.35f, 2.0f * pi - 0.25f, true);
                arrowHead (s, 12.0f + 7.0f * std::sin (2.0f * pi - 0.25f), 12.0f - 7.0f * std::cos (2.0f * pi - 0.25f), -0.05f);
                break;

            case Icon::sync:
                // Two links of a chain.
                s.addRoundedRectangle (2.5f, 8.0f, 11.5f, 8.0f, 4.0f);
                s.addRoundedRectangle (10.0f, 8.0f, 11.5f, 8.0f, 4.0f);
                break;

            case Icon::sound:
                f.startNewSubPath (4.0f, 9.5f);
                f.lineTo (7.5f, 9.5f);
                f.lineTo (12.0f, 5.5f);
                f.lineTo (12.0f, 18.5f);
                f.lineTo (7.5f, 14.5f);
                f.lineTo (4.0f, 14.5f);
                f.closeSubPath();
                s.addCentredArc (12.0f, 12.0f, 4.5f, 4.5f, 0.0f, pi * 0.25f, pi * 0.75f, true);
                s.addCentredArc (12.0f, 12.0f, 8.0f, 8.0f, 0.0f, pi * 0.25f, pi * 0.75f, true);
                break;

            case Icon::keyboard:
                s.addRoundedRectangle (2.5f, 6.0f, 19.0f, 12.0f, 2.0f);
                for (float x : { 6.0f, 9.5f, 13.0f, 16.5f })
                    f.addRectangle (x - 0.9f, 8.5f, 1.8f, 1.8f);
                for (float x : { 7.5f, 11.0f, 14.5f })
                    f.addRectangle (x - 0.9f, 11.5f, 1.8f, 1.8f);
                line (s, 8.0f, 15.5f, 16.0f, 15.5f);
                break;

            case Icon::modulate:
                // From one key to another: a curve from a circle to an arrow.
                s.addEllipse (3.0f, 13.0f, 6.0f, 6.0f);
                s.startNewSubPath (8.5f, 13.5f);
                s.cubicTo (11.0f, 6.0f, 16.0f, 5.0f, 20.5f, 7.5f);
                arrowHead (s, 20.5f, 7.5f, 0.45f);
                break;

            case Icon::file:
                s.startNewSubPath (6.0f, 3.5f);
                s.lineTo (14.0f, 3.5f);
                s.lineTo (18.5f, 8.0f);
                s.lineTo (18.5f, 20.5f);
                s.lineTo (6.0f, 20.5f);
                s.closeSubPath();
                line (s, 14.0f, 3.5f, 14.0f, 8.0f);
                line (s, 14.0f, 8.0f, 18.5f, 8.0f);
                note (i, 10.5f, 16.5f, 6.0f);
                break;

            case Icon::trash:
                line (s, 4.5f, 6.5f, 19.5f, 6.5f);
                s.startNewSubPath (9.5f, 6.5f);
                s.lineTo (9.5f, 4.0f);
                s.lineTo (14.5f, 4.0f);
                s.lineTo (14.5f, 6.5f);
                s.startNewSubPath (6.5f, 6.5f);
                s.lineTo (7.5f, 20.0f);
                s.lineTo (16.5f, 20.0f);
                s.lineTo (17.5f, 6.5f);
                line (s, 10.5f, 10.0f, 10.5f, 16.5f);
                line (s, 13.5f, 10.0f, 13.5f, 16.5f);
                break;

            case Icon::backspace:
                s.startNewSubPath (8.0f, 6.0f);
                s.lineTo (20.5f, 6.0f);
                s.lineTo (20.5f, 18.0f);
                s.lineTo (8.0f, 18.0f);
                s.lineTo (3.0f, 12.0f);
                s.closeSubPath();
                line (s, 11.0f, 9.5f, 16.0f, 14.5f);
                line (s, 16.0f, 9.5f, 11.0f, 14.5f);
                break;

            case Icon::eraser:
                s.startNewSubPath (3.5f, 15.5f);
                s.lineTo (13.0f, 6.0f);
                s.lineTo (20.5f, 13.5f);
                s.lineTo (14.0f, 20.0f);
                s.lineTo (8.0f, 20.0f);
                s.closeSubPath();
                line (s, 8.5f, 10.5f, 16.0f, 18.0f);
                line (s, 14.0f, 20.0f, 21.0f, 20.0f);
                break;

            case Icon::insert:
                // Into the progression: an arrow down into a row of boxes.
                line (s, 12.0f, 3.0f, 12.0f, 12.0f);
                arrowHead (s, 12.0f, 12.0f, pi * 0.5f);
                s.addRoundedRectangle (3.0f, 15.0f, 5.0f, 5.0f, 1.0f);
                s.addRoundedRectangle (9.5f, 15.0f, 5.0f, 5.0f, 1.0f);
                s.addRoundedRectangle (16.0f, 15.0f, 5.0f, 5.0f, 1.0f);
                break;

            case Icon::plus:
                line (s, 12.0f, 5.0f, 12.0f, 19.0f);
                line (s, 5.0f, 12.0f, 19.0f, 12.0f);
                break;

            case Icon::refresh:
                s.addCentredArc (12.0f, 12.5f, 7.0f, 7.0f, 0.0f, 0.5f, 2.0f * pi - 0.4f, true);
                arrowHead (s, 12.0f + 7.0f * std::sin (2.0f * pi - 0.4f), 12.5f - 7.0f * std::cos (2.0f * pi - 0.4f), 0.0f);
                break;

            case Icon::detect:
                s.addEllipse (4.0f, 4.0f, 12.0f, 12.0f);
                line (s, 14.5f, 14.5f, 20.0f, 20.0f);
                note (i, 9.0f, 12.0f, 5.5f);
                break;

            case Icon::midiIn:
                // MIDI DIN socket.
                s.addEllipse (3.5f, 3.5f, 17.0f, 17.0f);
                for (float a : { -0.5f * pi, -0.9f * pi, -0.1f * pi, -1.25f * pi, 0.25f * pi })
                    f.addEllipse (12.0f + 5.0f * std::cos (a) - 1.1f, 12.0f + 5.0f * std::sin (a) - 1.1f, 2.2f, 2.2f);
                line (s, 10.5f, 20.0f, 13.5f, 20.0f);
                break;

            case Icon::dragOut:
                // An arrow leaving a box by its corner.
                s.startNewSubPath (11.0f, 5.0f);
                s.lineTo (4.5f, 5.0f);
                s.lineTo (4.5f, 19.5f);
                s.lineTo (19.0f, 19.5f);
                s.lineTo (19.0f, 13.0f);
                line (s, 10.5f, 13.5f, 20.0f, 4.0f);
                arrowHead (s, 20.0f, 4.0f, -pi / 4.0f, 6.0f);
                break;

            case Icon::mirror:
                // Two triangles facing each other across a dashed axis: one plain, one outlined.
                for (float y : { 3.0f, 8.0f, 13.0f, 18.0f })
                    line (s, 12.0f, y, 12.0f, y + 3.0f);
                f.addTriangle (9.0f, 6.0f, 9.0f, 18.0f, 3.0f, 18.0f);
                s.addTriangle (15.5f, 7.0f, 15.5f, 17.5f, 20.5f, 17.5f);
                break;

            case Icon::chordNotes:
                // A chord: three stacked heads on one stem.
                f.addEllipse (7.5f, 15.0f, 5.5f, 4.0f);
                f.addEllipse (7.5f, 10.5f, 5.5f, 4.0f);
                f.addEllipse (7.5f, 6.0f, 5.5f, 4.0f);
                line (s, 12.8f, 17.0f, 12.8f, 3.0f);
                line (s, 16.0f, 8.0f, 20.0f, 8.0f);
                line (s, 16.0f, 12.5f, 20.0f, 12.5f);
                line (s, 16.0f, 17.0f, 20.0f, 17.0f);
                break;

            case Icon::octaveUp:
            case Icon::octaveDown:
            {
                const bool up = icon == Icon::octaveUp;
                // "8" on the left, an arrow on the right.
                s.addEllipse (3.5f, 5.0f, 6.0f, 6.0f);
                s.addEllipse (3.0f, 11.0f, 7.0f, 7.5f);
                line (s, 16.0f, 4.5f, 16.0f, 19.5f);
                arrowHead (s, 16.0f, up ? 4.5f : 19.5f, up ? -0.5f * pi : 0.5f * pi, 4.0f);
                break;
            }

            case Icon::previous:
                s.startNewSubPath (15.0f, 5.0f);
                s.lineTo (8.0f, 12.0f);
                s.lineTo (15.0f, 19.0f);
                break;

            case Icon::next:
                s.startNewSubPath (9.0f, 5.0f);
                s.lineTo (16.0f, 12.0f);
                s.lineTo (9.0f, 19.0f);
                break;

            case Icon::form:
                // Sections A A B A.
                s.addRoundedRectangle (2.5f, 8.0f, 4.0f, 8.0f, 1.0f);
                s.addRoundedRectangle (7.5f, 8.0f, 4.0f, 8.0f, 1.0f);
                f.addRoundedRectangle (12.5f, 8.0f, 4.0f, 8.0f, 1.0f);
                s.addRoundedRectangle (17.5f, 8.0f, 4.0f, 8.0f, 1.0f);
                break;

            case Icon::tension:
                s.startNewSubPath (2.5f, 18.0f);
                s.cubicTo (6.0f, 18.0f, 7.0f, 6.0f, 11.0f, 6.0f);
                s.cubicTo (14.0f, 6.0f, 14.5f, 14.0f, 17.0f, 14.0f);
                s.cubicTo (19.0f, 14.0f, 20.0f, 10.0f, 21.5f, 9.0f);
                line (s, 2.5f, 21.0f, 21.5f, 21.0f);
                break;

            case Icon::warning:
                s.startNewSubPath (12.0f, 3.5f);
                s.lineTo (21.5f, 20.0f);
                s.lineTo (2.5f, 20.0f);
                s.closeSubPath();
                line (s, 12.0f, 9.5f, 12.0f, 14.0f);
                f.addEllipse (11.0f, 16.0f, 2.0f, 2.0f);
                break;

            case Icon::voiceLeading:
                // Three voices moving by step.
                s.startNewSubPath (3.0f, 6.0f);
                s.lineTo (9.0f, 6.0f);
                s.lineTo (14.0f, 8.0f);
                s.lineTo (21.0f, 8.0f);
                s.startNewSubPath (3.0f, 12.5f);
                s.lineTo (9.0f, 12.5f);
                s.lineTo (14.0f, 11.5f);
                s.lineTo (21.0f, 11.5f);
                s.startNewSubPath (3.0f, 19.0f);
                s.lineTo (9.0f, 19.0f);
                s.lineTo (14.0f, 16.0f);
                s.lineTo (21.0f, 16.0f);
                break;

            case Icon::analysis:
                // Roman numerals under a chord: "I V".
                line (s, 4.0f, 6.0f, 4.0f, 18.0f);
                line (s, 9.0f, 6.0f, 13.0f, 18.0f);
                line (s, 13.0f, 18.0f, 17.0f, 6.0f);
                line (s, 2.0f, 21.0f, 22.0f, 21.0f);
                f.addEllipse (19.0f, 3.0f, 3.0f, 3.0f);
                break;

            case Icon::tablature:
                for (float y : { 5.0f, 8.5f, 12.0f, 15.5f, 19.0f })
                    line (s, 3.0f, y, 21.0f, y);
                f.addEllipse (7.0f, 6.7f, 3.6f, 3.6f);
                f.addEllipse (13.0f, 13.7f, 3.6f, 3.6f);
                break;

            case Icon::harmonize:
                // A melody note with chord blocks under it.
                note (i, 9.0f, 7.0f, 4.5f);
                s.addRoundedRectangle (3.0f, 12.5f, 8.0f, 7.5f, 1.5f);
                s.addRoundedRectangle (13.0f, 12.5f, 8.0f, 7.5f, 1.5f);
                break;

            case Icon::layers:
                s.startNewSubPath (12.0f, 4.0f);
                s.lineTo (21.0f, 8.5f);
                s.lineTo (12.0f, 13.0f);
                s.lineTo (3.0f, 8.5f);
                s.closeSubPath();
                s.startNewSubPath (3.0f, 12.5f);
                s.lineTo (12.0f, 17.0f);
                s.lineTo (21.0f, 12.5f);
                s.startNewSubPath (3.0f, 16.5f);
                s.lineTo (12.0f, 21.0f);
                s.lineTo (21.0f, 16.5f);
                break;

            case Icon::melody:
                note (i, 8.0f, 17.0f, 12.0f);
                s.startNewSubPath (10.4f, 5.0f);
                s.quadraticTo (15.0f, 6.5f, 16.5f, 11.0f);
                break;

            case Icon::chords:
                for (float x : { 6.0f, 15.0f })
                {
                    f.addEllipse (x - 2.6f, 15.0f, 5.2f, 4.0f);
                    f.addEllipse (x - 2.6f, 10.5f, 5.2f, 4.0f);
                    line (s, x + 2.4f, 17.0f, x + 2.4f, 4.5f);
                }
                break;

            case Icon::radial:
                s.addEllipse (3.0f, 3.0f, 18.0f, 18.0f);
                s.addEllipse (7.5f, 7.5f, 9.0f, 9.0f);
                f.addEllipse (10.5f, 10.5f, 3.0f, 3.0f);
                break;

            case Icon::columns:
                s.addRoundedRectangle (3.0f, 4.0f, 5.0f, 16.0f, 1.0f);
                s.addRoundedRectangle (9.5f, 4.0f, 5.0f, 16.0f, 1.0f);
                s.addRoundedRectangle (16.0f, 4.0f, 5.0f, 16.0f, 1.0f);
                break;

            case Icon::motions:
                f.addEllipse (3.0f, 9.5f, 5.0f, 5.0f);
                s.startNewSubPath (8.0f, 11.0f);
                s.quadraticTo (13.0f, 5.0f, 20.0f, 5.5f);
                arrowHead (s, 20.0f, 5.5f, 0.05f);
                s.startNewSubPath (8.0f, 13.0f);
                s.quadraticTo (13.0f, 19.0f, 20.0f, 18.5f);
                arrowHead (s, 20.0f, 18.5f, -0.05f);
                break;

            case Icon::recentre:
                s.addEllipse (5.0f, 5.0f, 14.0f, 14.0f);
                line (s, 12.0f, 2.0f, 12.0f, 7.0f);
                line (s, 12.0f, 17.0f, 12.0f, 22.0f);
                line (s, 2.0f, 12.0f, 7.0f, 12.0f);
                line (s, 17.0f, 12.0f, 22.0f, 12.0f);
                f.addEllipse (10.5f, 10.5f, 3.0f, 3.0f);
                break;

            case Icon::compose:
                // A pen writing on a staff line.
                s.startNewSubPath (5.0f, 19.0f);
                s.lineTo (6.0f, 15.0f);
                s.lineTo (16.5f, 4.5f);
                s.lineTo (19.5f, 7.5f);
                s.lineTo (9.0f, 18.0f);
                s.closeSubPath();
                line (s, 14.5f, 6.5f, 17.5f, 9.5f);
                line (s, 12.0f, 21.0f, 21.0f, 21.0f);
                break;

            case Icon::harmony:
                // Circle of fifths: a ring of points joined by a star.
                s.addEllipse (3.0f, 3.0f, 18.0f, 18.0f);
                for (int k = 0; k < 12; ++k)
                {
                    const float a = k * pi / 6.0f;
                    f.addEllipse (12.0f + 9.0f * std::cos (a) - 1.2f, 12.0f + 9.0f * std::sin (a) - 1.2f, 2.4f, 2.4f);
                }
                s.startNewSubPath (12.0f, 3.0f);
                s.lineTo (12.0f + 9.0f * std::sin (2.0f * pi / 3.0f), 12.0f - 9.0f * std::cos (2.0f * pi / 3.0f));
                s.lineTo (12.0f + 9.0f * std::sin (4.0f * pi / 3.0f), 12.0f - 9.0f * std::cos (4.0f * pi / 3.0f));
                s.closeSubPath();
                break;

            case Icon::scales:
                // A staircase of notes (a scale) over a tuning fork-like bar.
                for (int k = 0; k < 5; ++k)
                    f.addEllipse (3.0f + k * 4.0f, 16.0f - k * 3.0f, 3.6f, 3.0f);
                line (s, 2.5f, 21.0f, 21.5f, 21.0f);
                break;

            case Icon::analyse:
                // Bar chart.
                f.addRoundedRectangle (4.0f, 12.0f, 3.5f, 8.0f, 0.8f);
                f.addRoundedRectangle (10.0f, 6.0f, 3.5f, 14.0f, 0.8f);
                f.addRoundedRectangle (16.0f, 9.5f, 3.5f, 10.5f, 0.8f);
                line (s, 2.5f, 21.0f, 21.5f, 21.0f);
                break;

            case Icon::practice:
                // Headphones.
                s.addCentredArc (12.0f, 13.0f, 8.0f, 8.0f, 0.0f, -pi * 0.5f, pi * 0.5f, true);
                f.addRoundedRectangle (3.0f, 12.5f, 4.0f, 7.5f, 1.5f);
                f.addRoundedRectangle (17.0f, 12.5f, 4.0f, 7.5f, 1.5f);
                break;
        }
        return i;
    }
} // namespace

void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    if (icon == Icon::none)
        return;
    auto paths = pathsFor (icon);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto box = juce::Rectangle<float> (size, size).withCentre (area.getCentre());
    const auto transform = juce::AffineTransform::scale (size / 24.0f).translated (box.getX(), box.getY());

    g.setColour (colour);
    if (! paths.fill.isEmpty())
        g.fillPath (paths.fill, transform);
    if (! paths.stroke.isEmpty())
        g.strokePath (paths.stroke,
                      juce::PathStrokeType (juce::jmax (1.2f, size / 24.0f * 1.7f), juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded),
                      transform);
}

// ---------------------------------------------------------------------------

namespace
{
    constexpr float kTextSize = 13.5f;
    constexpr int kIconSize = 16;

    juce::Font buttonFont() { return juce::Font (juce::FontOptions (kTextSize)); }
} // namespace

ToolButton::ToolButton (Icon i, const juce::String& buttonText, bool isToggle)
    : juce::Button (buttonText), icon (i)
{
    setClickingTogglesState (isToggle);
}

void ToolButton::setIcon (Icon i)
{
    if (i != icon)
    {
        icon = i;
        repaint();
    }
}

void ToolButton::setShowsText (bool shouldShow)
{
    if (shouldShow != withText)
    {
        withText = shouldShow;
        repaint();
    }
}

void ToolButton::setIconOnly (bool shouldBeIconOnly)
{
    iconOnly = shouldBeIconOnly;
    repaint();
}

int ToolButton::getIdealWidth (bool showText) const
{
    const bool hasIcon = icon != Icon::none;
    if (! (showText && ! iconOnly) && hasIcon)
        return kIconSize + 12;
    const int textWidth = juce::GlyphArrangement::getStringWidthInt (buttonFont(), getButtonText());
    return (hasIcon ? kIconSize + 6 : 0) + textWidth + 16;
}

void ToolButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const bool enabled = isEnabled();

    const auto onColour = isColourSpecified (juce::TextButton::buttonOnColourId)
                              ? findColour (juce::TextButton::buttonOnColourId)
                              : colours::accent.withAlpha (0.26f);
    auto fill = on ? onColour : colours::panel.brighter (0.08f);
    if (enabled && highlighted)
        fill = fill.brighter (0.12f);
    if (enabled && down)
        fill = fill.brighter (0.22f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? onColour.withAlpha (1.0f).withMultipliedAlpha (0.9f) : colours::dim);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const auto ink = (on || ! getClickingTogglesState() ? colours::text : colours::textDim)
                         .withMultipliedAlpha (enabled ? 1.0f : 0.35f);
    auto content = getLocalBounds().reduced (6, 0);
    const bool drawText = (withText && ! iconOnly) || icon == Icon::none;
    if (icon != Icon::none)
    {
        const auto iconArea = drawText ? content.removeFromLeft (kIconSize) : content;
        drawIcon (g, icon, iconArea.toFloat().withSizeKeepingCentre ((float) kIconSize, (float) kIconSize), ink);
        content.removeFromLeft (6);
    }
    if (drawText)
    {
        g.setColour (ink);
        g.setFont (buttonFont());
        g.drawFittedText (getButtonText(), content, icon == Icon::none ? juce::Justification::centred : juce::Justification::centredLeft, 1, 0.8f);
    }
}

// ---------------------------------------------------------------------------

ToolGroup::ToolGroup (const juce::String& c) : caption (c)
{
    setInterceptsMouseClicks (false, false);
}

int ToolGroup::widthFor (std::initializer_list<Item> items, bool withTexts)
{
    int width = 2 * kPadding;
    bool first = true;
    for (const auto& item : items)
    {
        if (item.component == nullptr || ! item.component->isVisible())
            continue;
        if (! first)
            width += kGap + item.gapBefore;
        first = false;
        if (item.width > 0)
            width += item.width;
        else if (auto* b = dynamic_cast<ToolButton*> (item.component))
            width += b->getIdealWidth (withTexts);
    }
    return width;
}

void ToolGroup::layout (juce::Rectangle<int>& row, std::initializer_list<Item> items, bool withTexts, bool fromRight)
{
    const int width = juce::jmin (row.getWidth(), widthFor (items, withTexts));
    const auto bounds = fromRight ? row.removeFromRight (width) : row.removeFromLeft (width);
    setBounds (bounds);
    setVisible (width > 2 * kPadding);

    auto area = toolbarControlsArea (bounds).reduced (kPadding, 0).withTrimmedTop (1).withTrimmedBottom (2);
    bool first = true;
    for (const auto& item : items)
    {
        if (item.component == nullptr || ! item.component->isVisible())
            continue;
        if (! first)
            area.removeFromLeft (kGap + item.gapBefore);
        first = false;
        int w = item.width;
        if (auto* b = dynamic_cast<ToolButton*> (item.component))
        {
            b->setShowsText (withTexts);
            if (w <= 0)
                w = b->getIdealWidth (withTexts);
        }
        item.component->setBounds (area.removeFromLeft (juce::jmin (w, area.getWidth())));
    }
}

void ToolGroup::paint (juce::Graphics& g)
{
    const auto font = juce::Font (juce::FontOptions (11.0f));
    const int captionWidth = juce::GlyphArrangement::getStringWidthInt (font, caption);
    auto frame = getLocalBounds().toFloat().withTrimmedTop (6.0f).reduced (0.5f);

    // Outline, interrupted under the caption.
    juce::Path outline;
    outline.addRoundedRectangle (frame, 5.0f);
    g.saveState();
    g.excludeClipRegion ({ 6, 0, captionWidth + 8, 12 });
    g.setColour (colours::dim.withAlpha (0.9f));
    g.strokePath (outline, juce::PathStrokeType (1.0f));
    g.restoreState();

    g.setColour (colours::textDim);
    g.setFont (font);
    g.drawText (caption, 10, 0, captionWidth + 2, 12, juce::Justification::centredLeft, false);
}

} // namespace mbox
