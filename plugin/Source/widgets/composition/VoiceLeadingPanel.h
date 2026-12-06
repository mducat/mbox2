#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/VoiceLeadingCheck.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox::composition
{

/** Colours of the voice-leading marks, shared by the panel and the score. */
namespace voiceLeadingColours
{
    inline const juce::Colour error   { 0xffef5350 };
    inline const juce::Colour warning { 0xffffb74d };

    inline juce::Colour of (theory::VoiceLeadingSeverity s) { return s == theory::VoiceLeadingSeverity::error ? error : warning; }
} // namespace voiceLeadingColours

/**
    List of the voice-leading issues of the progression (from
    theory::checkVoiceLeading): a summary line, then one entry per issue with
    where it is, what it is and why it is a problem. Clicking an entry calls
    onIssueClicked (to select its chord on the score).
*/
class VoiceLeadingPanel final : public juce::Component
{
public:
    VoiceLeadingPanel();
    ~VoiceLeadingPanel() override;

    void setIssues (std::vector<theory::VoiceLeadingIssue> issues, int numChords);

    /** Index of the issue to highlight (e.g. the clicked one), -1 for none. */
    void setHighlightedIssue (int index);

    std::function<void (int issueIndex)> onIssueClicked;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class List;

    std::vector<theory::VoiceLeadingIssue> issues;
    int chordCount = 0;
    int highlighted = -1;
    juce::Viewport viewport;
    std::unique_ptr<List> list;
};

} // namespace mbox::composition
