#include "MidiOutputPanel.h"

#include "Widget.h"

#include <cmath>
#include <cstdlib>

namespace mbox
{

namespace
{
    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    const int kBendRanges[] { 1, 2, 3, 4, 6, 7, 12, 24, 48, 96 };

    juce::String cents (double c)
    {
        const int decimals = c < 0.1 ? 3 : (c < 1.0 ? 2 : 1);
        return juce::String (c, decimals).replaceCharacter ('.', ',') + " cent" + (c >= 2.0 ? "s" : "");
    }
} // namespace

MidiOutputPanel::MidiOutputPanel (ManualNoteOutput& o, AppState& s)
    : output (o), state (s)
{
    auto setUpLabel = [this] (juce::Label& l, const juce::String& text, juce::Colour colour)
    {
        l.setText (text, juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, colour);
        l.setFont (juce::FontOptions (14.0f));
        addAndMakeVisible (l);
    };

    setUpLabel (title, utf8 ("Sortie MIDI microtonale"), colours::text);
    title.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    setUpLabel (modeLabel, "Mode", colours::textDim);
    setUpLabel (channelLabel, "Canal", colours::textDim);
    setUpLabel (rangeLabel, utf8 ("Plage du bend"), colours::textDim);
    setUpLabel (toLabel, utf8 ("\xc3\xa0"), colours::textDim);
    toLabel.setJustificationType (juce::Justification::centred);
    setUpLabel (help, {}, colours::text);
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    setUpLabel (precision, {}, colours::accent);
    precision.setJustificationType (juce::Justification::topLeft);
    setUpLabel (mtsStatus, {}, colours::secondary);
    mtsStatus.setJustificationType (juce::Justification::topLeft);

    for (int m = 0; m <= static_cast<int> (midi::OutputMode::mappedKeys); ++m)
        modeBox.addItem (utf8 (midi::modeName (static_cast<midi::OutputMode> (m)).c_str()), m + 1);
    modeBox.setTooltip (utf8 ("Comment les notes du temp\xc3\xa9rament sont envoy\xc3\xa9" "es au synth\xc3\xa9 (sortie live et export MIDI)"));

    for (auto* box : { &modeBox, &channelBox, &lastChannelBox, &rangeBox })
    {
        box->onChange = [this] { apply(); };
        addAndMakeVisible (*box);
    }
    rangeBox.setTooltip (utf8 ("Plage de pitch bend r\xc3\xa9gl\xc3\xa9" "e sur le synth\xc3\xa9 (elle lui est aussi envoy\xc3\xa9" "e par RPN 0)"));

    for (auto* button : { &mtsEspButton, &enabledButton })
    {
        button->setColour (juce::ToggleButton::textColourId, colours::text);
        addAndMakeVisible (*button);
    }
    mtsEspButton.onClick = [this] { output.setMtsEspWanted (mtsEspButton.getToggleState()); };
    enabledButton.onClick = [this] { output.setEnabled (enabledButton.getToggleState()); };

    resendButton.setTooltip (utf8 ("Renvoie les plages de pitch bend et la zone MPE (apr\xc3\xa8s avoir charg\xc3\xa9 ou r\xc3\xa9initialis\xc3\xa9 le synth\xc3\xa9)"));
    resendButton.onClick = [this] { output.resendSetup(); };
    addAndMakeVisible (resendButton);

    output.addChangeListener (this);
    state.addListener (this);
    refresh();
    startTimer (1000);
}

MidiOutputPanel::~MidiOutputPanel()
{
    output.removeChangeListener (this);
    state.removeListener (this);
}

void MidiOutputPanel::changeListenerCallback (juce::ChangeBroadcaster*) { refresh(); }

void MidiOutputPanel::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0)
        refresh();
}

void MidiOutputPanel::timerCallback()
{
    // Another MTS-ESP master may have gone away; the client count changes as synths load.
    output.getMtsEsp().retry();
    if (output.getSettings().mode == midi::OutputMode::mappedKeys)
        mtsStatus.setText (mtsEspText(), juce::dontSendNotification);
}

void MidiOutputPanel::refresh()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto& s = output.getSettings();
    const auto mode = s.mode;

    modeBox.setSelectedId (static_cast<int> (mode) + 1, juce::dontSendNotification);

    channelBox.clear (juce::dontSendNotification);
    lastChannelBox.clear (juce::dontSendNotification);
    rangeBox.clear (juce::dontSendNotification);

    const bool multi = mode == midi::OutputMode::pitchBend || mode == midi::OutputMode::mpe;
    if (mode == midi::OutputMode::mpe)
    {
        channelLabel.setText (utf8 ("Canaux membres"), juce::dontSendNotification);
        for (int n = 1; n <= 15; ++n)
            channelBox.addItem (n == 1 ? juce::String ("2") : utf8 ("2 \xc3\xa0 ") + juce::String (1 + n), n);
        channelBox.setSelectedId (s.mpeMemberChannels, juce::dontSendNotification);
        channelBox.setTooltip (utf8 ("Zone MPE basse : canal ma\xc3\xae" "tre 1, une note par canal membre"));
    }
    else
    {
        channelLabel.setText (mode == midi::OutputMode::pitchBend ? "Canaux" : "Canal", juce::dontSendNotification);
        for (int c = 1; c <= 16; ++c)
        {
            channelBox.addItem (juce::String (c), c);
            lastChannelBox.addItem (juce::String (c), c);
        }
        channelBox.setSelectedId (mode == midi::OutputMode::pitchBend ? s.firstChannel : s.channel, juce::dontSendNotification);
        lastChannelBox.setSelectedId (s.lastChannel, juce::dontSendNotification);
        channelBox.setTooltip (mode == midi::OutputMode::pitchBend ? utf8 ("Premier canal utilis\xc3\xa9") : utf8 ("Canal MIDI des notes"));
        lastChannelBox.setTooltip (utf8 ("Dernier canal utilis\xc3\xa9 (une note par canal, un canal partag\xc3\xa9 seulement par des notes de m\xc3\xaame bend)"));
    }
    if (multi)
    {
        for (const int r : kBendRanges)
            rangeBox.addItem (utf8 ("\xc2\xb1") + juce::String (r) + utf8 (" demi-ton") + (r > 1 ? "s" : ""), r);
        rangeBox.setSelectedId (mode == midi::OutputMode::mpe ? s.mpeBendRange : s.bendRange, juce::dontSendNotification);
    }

    lastChannelBox.setVisible (mode == midi::OutputMode::pitchBend);
    toLabel.setVisible (mode == midi::OutputMode::pitchBend);
    rangeBox.setVisible (multi);
    rangeLabel.setVisible (multi);
    mtsEspButton.setVisible (mode == midi::OutputMode::mappedKeys);
    mtsStatus.setVisible (mode == midi::OutputMode::mappedKeys);
    mtsEspButton.setToggleState (output.isMtsEspWanted(), juce::dontSendNotification);
    enabledButton.setToggleState (output.isEnabled(), juce::dontSendNotification);
    resendButton.setEnabled (multi);

    help.setText (helpText(), juce::dontSendNotification);
    precision.setText (precisionText(), juce::dontSendNotification);
    mtsStatus.setText (mtsEspText(), juce::dontSendNotification);
    setSize (kWidth, preferredHeight());
    resized();
    repaint();
}

int MidiOutputPanel::preferredHeight() const
{
    const auto mode = output.getSettings().mode;
    int h = 12 + 26 + 8 + 2 * 32;                     // title, mode, channels
    if (mode == midi::OutputMode::pitchBend || mode == midi::OutputMode::mpe)
        h += 32;                                       // bend range
    h += 4 + kHelpHeight + kPrecisionHeight;
    if (mode == midi::OutputMode::mappedKeys)
        h += 30 + kMtsStatusHeight;
    return h + 10 + 28 + 12;                           // buttons
}

void MidiOutputPanel::apply()
{
    if (updating)
        return;
    auto s = output.getSettings();
    const auto newMode = static_cast<midi::OutputMode> (juce::jmax (0, modeBox.getSelectedId() - 1));
    if (newMode == s.mode)
    {
        switch (s.mode)
        {
            case midi::OutputMode::pitchBend:
                s.firstChannel = juce::jmax (1, channelBox.getSelectedId());
                s.lastChannel = juce::jmax (s.firstChannel, lastChannelBox.getSelectedId());
                s.bendRange = juce::jmax (1, rangeBox.getSelectedId());
                break;
            case midi::OutputMode::mpe:
                s.mpeMemberChannels = juce::jmax (1, channelBox.getSelectedId());
                s.mpeBendRange = juce::jmax (1, rangeBox.getSelectedId());
                break;
            case midi::OutputMode::nearest12:
            case midi::OutputMode::mtsSysex:
            case midi::OutputMode::mappedKeys:
                s.channel = juce::jmax (1, channelBox.getSelectedId());
                break;
        }
    }
    s.mode = newMode;
    output.setSettings (s); // refreshes through the change message
}

juce::String MidiOutputPanel::helpText() const
{
    const auto& s = output.getSettings();
    switch (s.mode)
    {
        case midi::OutputMode::nearest12:
            return utf8 ("Chaque note est arrondie \xc3\xa0 la touche 12-TET la plus proche. Tous les synth\xc3\xa9s la jouent, "
                         "mais le 19 ou le 31-TET y sonnent comme du 12-TET.");
        case midi::OutputMode::pitchBend:
            return utf8 ("Chaque note re\xc3\xa7oit la touche la plus proche et un pitch bend, sur un canal \xc3\xa0 elle (canaux ")
                 + juce::String (juce::jmin (s.firstChannel, s.lastChannel)) + utf8 (" \xc3\xa0 ") + juce::String (juce::jmax (s.firstChannel, s.lastChannel))
                 + (s.noteChannels().size() < static_cast<std::size_t> (std::abs (s.lastChannel - s.firstChannel) + 1) ? utf8 (", sauf le 10 des percussions") : juce::String())
                 + utf8 ("). R\xc3\xa9glez le synth\xc3\xa9 en multitimbral, le m\xc3\xaame son sur ces canaux, avec une plage de pitch bend de \xc2\xb1")
                 + juce::String (s.bendRange) + utf8 (" demi-tons (envoy\xc3\xa9" "e aussi par RPN).");
        case midi::OutputMode::mpe:
            return utf8 ("Zone MPE basse : canal ma\xc3\xae" "tre 1, une note par canal (2 \xc3\xa0 ") + juce::String (1 + s.mpeMemberChannels)
                 + utf8 ("), plage de \xc2\xb1") + juce::String (s.mpeBendRange)
                 + utf8 (" demi-tons. Activez le MPE dans le synth\xc3\xa9 (Surge XT, Vital, Pigments, Equator, Kontakt...). "
                         "La zone et la plage lui sont annonc\xc3\xa9" "es par RPN.");
        case midi::OutputMode::mtsSysex:
            return utf8 ("Un seul canal : avant chaque note, un message MIDI Tuning Standard (accord d'une note en temps r\xc3\xa9" "el) "
                         "r\xc3\xa9" "accorde la touche qui va la jouer. Pour les synth\xc3\xa9s qui lisent le MTS (Surge XT, Pianoteq, "
                         "nombreux synth\xc3\xa9s mat\xc3\xa9riels) ; l'h\xc3\xb4te doit transmettre les SysEx.");
        case midi::OutputMode::mappedKeys:
            return utf8 ("Une touche par note : do central sur la touche 60, puis ") + juce::String (state.getDivisions())
                 + utf8 (" touches par octave. Le synth\xc3\xa9 doit \xc3\xaatre accord\xc3\xa9 sur la m\xc3\xaame gamme : par MTS-ESP "
                         "(le plugin en est alors le ma\xc3\xae" "tre) ou en chargeant l'export Scala (.scl + .kbm).");
    }
    return {};
}

juce::String MidiOutputPanel::precisionText() const
{
    const auto& tuning = state.getTuning();
    const auto& s = output.getSettings();
    const auto name = juce::String::fromUTF8 (tuning.name().c_str());

    if (tuning.isTwelveTet() && s.mode != midi::OutputMode::mappedKeys)
        return utf8 ("En 12-TET, tous les modes jouent les notes justes.");

    switch (s.mode)
    {
        case midi::OutputMode::nearest12:
        {
            // Worst rounding over one period of the tuning.
            double worst = 0.0;
            for (int step = 0; step < tuning.divisions(); ++step)
            {
                const double c = tuning.stepCents (step) / 100.0;
                worst = std::max (worst, std::abs (c - std::round (c)) * 100.0);
            }
            return utf8 ("En ") + name + utf8 (" : jusqu'\xc3\xa0 ") + cents (worst) + utf8 (" d'\xc3\xa9" "cart.");
        }
        case midi::OutputMode::pitchBend:
        case midi::OutputMode::mpe:
        {
            const int range = s.mode == midi::OutputMode::mpe ? s.mpeBendRange : s.bendRange;
            return utf8 ("En ") + name + utf8 (" : notes justes \xc3\xa0 ") + cents (range * 100.0 / 8192.0 / 2.0)
                 + utf8 (" pr\xc3\xa8s, ") + juce::String (static_cast<int> (s.noteChannels().size())) + utf8 (" notes simultan\xc3\xa9" "es au plus.");
        }
        case midi::OutputMode::mtsSysex:
            return utf8 ("En ") + name + utf8 (" : notes justes \xc3\xa0 ") + cents (100.0 / 16384.0 / 2.0) + utf8 (" pr\xc3\xa8s.");
        case midi::OutputMode::mappedKeys:
        {
            const double octaves = 128.0 * tuning.periodCents() / 1200.0 / tuning.divisions();
            return utf8 ("En ") + name + utf8 (" : 128 touches couvrent ") + juce::String (octaves, 1).replaceCharacter ('.', ',')
                 + utf8 (" octaves (du ") + juce::String::fromUTF8 (tuning.noteName (tuning.middleC() - 60).c_str())
                 + utf8 (" au ") + juce::String::fromUTF8 (tuning.noteName (tuning.middleC() + 67).c_str()) + ").";
        }
    }
    return {};
}

juce::String MidiOutputPanel::mtsEspText() const
{
    auto& mts = output.getMtsEsp();
    switch (mts.status())
    {
        case MtsEspMaster::Status::connected:
        {
            const int n = mts.numClients();
            return utf8 ("MTS-ESP : connect\xc3\xa9, ") + juce::String (n) + utf8 (n > 1 ? " synth\xc3\xa9s accord\xc3\xa9s." : " synth\xc3\xa9 accord\xc3\xa9.");
        }
        case MtsEspMaster::Status::unavailable:
            return utf8 ("MTS-ESP absent de cet ordinateur (installez la biblioth\xc3\xa8que libMTS d'ODDSound, gratuite), "
                         "ou chargez l'export Scala dans le synth\xc3\xa9.");
        case MtsEspMaster::Status::otherMaster:
            return utf8 ("Un autre ma\xc3\xae" "tre MTS-ESP est d\xc3\xa9j\xc3\xa0 actif dans la session : c'est lui qui accorde les synth\xc3\xa9s.");
        case MtsEspMaster::Status::off:
            return utf8 ("MTS-ESP d\xc3\xa9sactiv\xc3\xa9 : accordez le synth\xc3\xa9 avec l'export Scala (.scl + .kbm).");
    }
    return {};
}

void MidiOutputPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);
}

void MidiOutputPanel::resized()
{
    auto area = getLocalBounds().reduced (16, 12);
    title.setBounds (area.removeFromTop (26));
    area.removeFromTop (8);

    auto row = [&] (int height = 26)
    {
        auto r = area.removeFromTop (height);
        area.removeFromTop (6);
        return r;
    };

    auto r = row();
    modeLabel.setBounds (r.removeFromLeft (110));
    modeBox.setBounds (r);

    r = row();
    channelLabel.setBounds (r.removeFromLeft (110));
    channelBox.setBounds (r.removeFromLeft (output.getSettings().mode == midi::OutputMode::mpe ? 110 : 64));
    toLabel.setBounds (r.removeFromLeft (24));
    lastChannelBox.setBounds (r.removeFromLeft (64));

    if (rangeBox.isVisible())
    {
        r = row();
        rangeLabel.setBounds (r.removeFromLeft (110));
        rangeBox.setBounds (r.removeFromLeft (160));
    }

    area.removeFromTop (4);
    help.setBounds (area.removeFromTop (kHelpHeight));
    precision.setBounds (area.removeFromTop (kPrecisionHeight));

    if (mtsEspButton.isVisible())
    {
        mtsEspButton.setBounds (row (24));
        mtsStatus.setBounds (area.removeFromTop (kMtsStatusHeight));
    }

    auto bottom = getLocalBounds().reduced (16, 12).removeFromBottom (28);
    resendButton.setBounds (bottom.removeFromRight (190));
    enabledButton.setBounds (bottom);
}

} // namespace mbox
