#include "RhythmSerialization.h"

namespace mbox
{

namespace
{
    namespace ids
    {
        const juce::Identifier rhythm { "Rhythm" };
        const juce::Identifier voice { "Voice" };
        const juce::Identifier numerator { "numerator" };
        const juce::Identifier denominator { "denominator" };
        const juce::Identifier grouping { "grouping" };
        const juce::Identifier tempo { "tempo" };
        const juce::Identifier swing { "swing" };
        const juce::Identifier swingUnit { "swingUnit" };
        const juce::Identifier name { "name" };
        const juce::Identifier kind { "kind" };
        const juce::Identifier drum { "drum" };
        const juce::Identifier guitar { "guitar" };
        const juce::Identifier note { "note" };
        const juce::Identifier pattern { "pattern" };
        const juce::Identifier volume { "volume" };
        const juce::Identifier muted { "muted" };
        const juce::Identifier solo { "solo" };
        const juce::Identifier withComposition { "withComposition" };
    } // namespace ids
} // namespace

juce::ValueTree rhythmToTree (const rhythm::Section& s)
{
    juce::ValueTree t (ids::rhythm);
    t.setProperty (ids::numerator, s.meter.numerator, nullptr);
    t.setProperty (ids::denominator, s.meter.denominator, nullptr);
    juce::StringArray groups;
    for (const int g : s.meter.grouping)
        groups.add (juce::String (g));
    t.setProperty (ids::grouping, groups.joinIntoString ("+"), nullptr);
    t.setProperty (ids::tempo, s.tempo, nullptr);
    t.setProperty (ids::swing, s.swing, nullptr);
    t.setProperty (ids::swingUnit, static_cast<int> (s.swingUnit), nullptr);
    t.setProperty (ids::withComposition, s.withComposition, nullptr);

    for (const auto& v : s.voices)
    {
        juce::ValueTree vt (ids::voice);
        vt.setProperty (ids::name, juce::String::fromUTF8 (v.name.c_str()), nullptr);
        vt.setProperty (ids::kind, static_cast<int> (v.sound.kind), nullptr);
        vt.setProperty (ids::drum, static_cast<int> (v.sound.drum), nullptr);
        vt.setProperty (ids::guitar, v.sound.guitar, nullptr);
        vt.setProperty (ids::note, v.sound.note, nullptr);
        vt.setProperty (ids::pattern, juce::String (rhythm::toString (v.pattern)), nullptr);
        vt.setProperty (ids::volume, v.volume, nullptr);
        vt.setProperty (ids::muted, v.muted, nullptr);
        vt.setProperty (ids::solo, v.solo, nullptr);
        t.appendChild (vt, nullptr);
    }
    return t;
}

rhythm::Section rhythmFromTree (const juce::ValueTree& t)
{
    if (! t.isValid() || ! t.hasType (ids::rhythm))
        return rhythm::defaultSection();

    rhythm::Section s;
    rhythm::Meter m;
    m.numerator = juce::jlimit (1, 32, static_cast<int> (t.getProperty (ids::numerator, 4)));
    m.denominator = juce::jlimit (1, 32, static_cast<int> (t.getProperty (ids::denominator, 4)));
    for (const auto& g : juce::StringArray::fromTokens (t.getProperty (ids::grouping).toString(), "+", ""))
        if (g.getIntValue() > 0)
            m.grouping.push_back (g.getIntValue());
    if (m.groups() != m.grouping)
        m.grouping.clear(); // invalid grouping: the usual one
    s.meter = m;
    s.tempo = juce::jlimit (20.0, 300.0, static_cast<double> (t.getProperty (ids::tempo, 100.0)));
    s.swing = juce::jlimit (0.5, 0.8, static_cast<double> (t.getProperty (ids::swing, 0.5)));
    s.withComposition = t.getProperty (ids::withComposition, false);
    s.swingUnit = static_cast<int> (t.getProperty (ids::swingUnit, 1)) == 0 ? rhythm::SwingUnit::eighth : rhythm::SwingUnit::sixteenth;

    for (const auto& vt : t)
    {
        if (! vt.hasType (ids::voice) || static_cast<int> (s.voices.size()) >= rhythm::Section::kMaxVoices)
            continue;
        rhythm::Voice v;
        v.name = vt.getProperty (ids::name).toString().toStdString();
        v.sound.kind = static_cast<rhythm::VoiceSound::Kind> (juce::jlimit (0, 3, static_cast<int> (vt.getProperty (ids::kind, 0))));
        v.sound.drum = static_cast<sound::Drum> (juce::jlimit (0, sound::kNumDrums - 1, static_cast<int> (vt.getProperty (ids::drum, 0))));
        v.sound.guitar = vt.getProperty (ids::guitar, false);
        v.sound.note = vt.getProperty (ids::note, 60);
        v.pattern = rhythm::parsePattern (vt.getProperty (ids::pattern).toString().toStdString());
        if (v.steps() < rhythm::Section::kMinSteps || v.steps() > rhythm::Section::kMaxSteps)
            v.pattern.assign (static_cast<std::size_t> (juce::jlimit (rhythm::Section::kMinSteps, rhythm::Section::kMaxSteps, m.defaultSteps())), rhythm::Step::rest);
        v.volume = juce::jlimit (0.0f, 1.0f, static_cast<float> (vt.getProperty (ids::volume, 0.8f)));
        v.muted = vt.getProperty (ids::muted, false);
        v.solo = vt.getProperty (ids::solo, false);
        s.voices.push_back (std::move (v));
    }
    return s;
}

} // namespace mbox
