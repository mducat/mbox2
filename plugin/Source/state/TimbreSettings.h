#pragma once

#include <mbox/analysis/TimbreScale.h>

#include <juce_data_structures/juce_data_structures.h>

namespace mbox
{

/** What the "Dissonance" tab studies: the timbres of the two notes and the size of the scale drawn from them. */
struct TimbreSettings
{
    static constexpr const char* treeType = "Timbre";
    static constexpr const char* customId = "custom"; // the spectrum measured in a sound or edited by hand
    static constexpr const char* sameId = "same";     // upper note: the timbre of the lower one

    static constexpr double kMinOctave = 1100.0, kMaxOctave = 1300.0;
    static constexpr int kMinNotes = 3, kMaxNotes = 24;

    juce::String lowTimbre { "harmonic" }; // SpectrumPresetInfo::id or customId
    juce::String highTimbre { sameId };    // the same, or sameId
    double octaveCents = 1200.0;           // where the partial 2 falls (analysis::stretchSpectrum)
    int octave = 4;                        // of the lower note, a C
    int scaleNotes = 7;                    // largest number of notes of the scale

    analysis::Spectrum custom;
    juce::String customName;

    juce::ValueTree toValueTree() const
    {
        juce::ValueTree t (treeType);
        t.setProperty ("low", lowTimbre, nullptr);
        t.setProperty ("high", highTimbre, nullptr);
        t.setProperty ("octaveCents", octaveCents, nullptr);
        t.setProperty ("octave", octave, nullptr);
        t.setProperty ("scaleNotes", scaleNotes, nullptr);
        if (! custom.empty())
        {
            juce::StringArray partials; // ratio:amplitude
            for (const auto& p : custom)
                partials.add (juce::String (p.ratio, 6) + ":" + juce::String (p.amplitude, 5));
            t.setProperty ("custom", partials.joinIntoString (" "), nullptr);
            t.setProperty ("customName", customName, nullptr);
        }
        return t;
    }

    static TimbreSettings fromValueTree (const juce::ValueTree& t)
    {
        TimbreSettings s;
        if (! t.isValid())
            return s;
        for (const auto& token : juce::StringArray::fromTokens (t.getProperty ("custom").toString(), " ", ""))
            if (token.containsChar (':'))
                s.custom.push_back ({ token.upToFirstOccurrenceOf (":", false, false).getDoubleValue(),
                                      token.fromFirstOccurrenceOf (":", false, false).getDoubleValue() });
        s.custom = analysis::normaliseSpectrum (std::move (s.custom));
        s.customName = t.getProperty ("customName").toString();

        const auto known = [&s] (const juce::String& id)
        {
            if (id == customId)
                return ! s.custom.empty();
            for (const auto& p : analysis::spectrumPresets())
                if (id == p.id)
                    return true;
            return false;
        };
        if (const auto id = t.getProperty ("low").toString(); known (id))
            s.lowTimbre = id;
        if (const auto id = t.getProperty ("high").toString(); known (id))
            s.highTimbre = id;
        s.octaveCents = juce::jlimit (kMinOctave, kMaxOctave, static_cast<double> (t.getProperty ("octaveCents", 1200.0)));
        s.octave = juce::jlimit (2, 6, static_cast<int> (t.getProperty ("octave", 4)));
        s.scaleNotes = juce::jlimit (kMinNotes, kMaxNotes, static_cast<int> (t.getProperty ("scaleNotes", 7)));
        return s;
    }
};

} // namespace mbox
