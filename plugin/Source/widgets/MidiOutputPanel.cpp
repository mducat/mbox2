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
        return loc (i18n::isPlural (c) ? "{0} cents" : "{0} cent", juce::String (c, decimals).replaceCharacter ('.', i18n::decimalSeparator()));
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

    setUpLabel (title, loc ("Sortie MIDI microtonale"), colours::text);
    title.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    setUpLabel (modeLabel, loc ("Mode"), colours::textDim);
    setUpLabel (channelLabel, loc ("Canal"), colours::textDim);
    setUpLabel (rangeLabel, loc ("Plage du bend"), colours::textDim);
    setUpLabel (toLabel, loc ("à"), colours::textDim);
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
    modeBox.setTooltip (loc ("Comment les notes du tempérament sont envoyées au synthé (sortie live et export MIDI)"));

    for (auto* box : { &modeBox, &channelBox, &lastChannelBox, &rangeBox })
    {
        box->onChange = [this] { apply(); };
        addAndMakeVisible (*box);
    }
    rangeBox.setTooltip (loc ("Plage de pitch bend réglée sur le synthé (elle lui est aussi envoyée par RPN 0)"));

    for (auto* button : { &mtsEspButton, &enabledButton })
    {
        button->setColour (juce::ToggleButton::textColourId, colours::text);
        addAndMakeVisible (*button);
    }
    mtsEspButton.onClick = [this] { output.setMtsEspWanted (mtsEspButton.getToggleState()); };
    enabledButton.onClick = [this] { output.setEnabled (enabledButton.getToggleState()); };

    resendButton.setTooltip (loc ("Renvoie les plages de pitch bend et la zone MPE (après avoir chargé ou réinitialisé le synthé)"));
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
        channelLabel.setText (loc ("Canaux membres"), juce::dontSendNotification);
        for (int n = 1; n <= 15; ++n)
            channelBox.addItem (n == 1 ? juce::String ("2") : loc ("2 à {0}", juce::String (1 + n)), n);
        channelBox.setSelectedId (s.mpeMemberChannels, juce::dontSendNotification);
        channelBox.setTooltip (loc ("Zone MPE basse : canal maître 1, une note par canal membre"));
    }
    else
    {
        channelLabel.setText (mode == midi::OutputMode::pitchBend ? loc ("Canaux") : loc ("Canal"), juce::dontSendNotification);
        for (int c = 1; c <= 16; ++c)
        {
            channelBox.addItem (juce::String (c), c);
            lastChannelBox.addItem (juce::String (c), c);
        }
        channelBox.setSelectedId (mode == midi::OutputMode::pitchBend ? s.firstChannel : s.channel, juce::dontSendNotification);
        lastChannelBox.setSelectedId (s.lastChannel, juce::dontSendNotification);
        channelBox.setTooltip (mode == midi::OutputMode::pitchBend ? loc ("Premier canal utilisé") : loc ("Canal MIDI des notes"));
        lastChannelBox.setTooltip (loc ("Dernier canal utilisé (une note par canal, un canal partagé seulement par des notes de même bend)"));
    }
    if (multi)
    {
        for (const int r : kBendRanges)
            rangeBox.addItem (loc (r > 1 ? "±{0} demi-tons" : "±{0} demi-ton", r), r);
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
            return loc ("Chaque note est arrondie à la touche 12-TET la plus proche. Tous les synthés la jouent, mais le 19 ou le 31-TET y sonnent "
                        "comme du 12-TET.");
        case midi::OutputMode::pitchBend:
            return loc ("Chaque note reçoit la touche la plus proche et un pitch bend, sur un canal à elle (canaux {0} à {1}{2}). Réglez le synthé en "
                        "multitimbral, le même son sur ces canaux, avec une plage de pitch bend de ±{3} demi-tons (envoyée aussi par RPN).", juce::String (juce::jmin (s.firstChannel, s.lastChannel)), juce::String (juce::jmax (s.firstChannel, s.lastChannel)), s.noteChannels().size() < static_cast<std::size_t> (std::abs (s.lastChannel - s.firstChannel) + 1) ? loc (", sauf le 10 des percussions") : juce::String(), juce::String (s.bendRange));
        case midi::OutputMode::mpe:
            return loc ("Zone MPE basse : canal maître 1, une note par canal (2 à {0}), plage de ±{1} demi-tons. Activez le MPE dans le synthé (Surge "
                        "XT, Vital, Pigments, Equator, Kontakt...). La zone et la plage lui sont annoncées par RPN.", juce::String (1 + s.mpeMemberChannels), juce::String (s.mpeBendRange));
        case midi::OutputMode::mtsSysex:
            return loc ("Un seul canal : avant chaque note, un message MIDI Tuning Standard (accord d'une note en temps réel) réaccorde la touche qui "
                        "va la jouer. Pour les synthés qui lisent le MTS (Surge XT, Pianoteq, nombreux synthés matériels) ; l'hôte doit transmettre "
                        "les SysEx.");
        case midi::OutputMode::mappedKeys:
            return loc ("Une touche par note : do central sur la touche 60, puis {0} touches par octave. Le synthé doit être accordé sur la même "
                        "gamme : par MTS-ESP (le plugin en est alors le maître) ou en chargeant l'export Scala (.scl + .kbm).", juce::String (state.getDivisions()));
    }
    return {};
}

juce::String MidiOutputPanel::precisionText() const
{
    const auto& tuning = state.getTuning();
    const auto& s = output.getSettings();
    const auto name = juce::String::fromUTF8 (tuning.name().c_str());

    if (tuning.isTwelveTet() && s.mode != midi::OutputMode::mappedKeys)
        return loc ("En 12-TET, tous les modes jouent les notes justes.");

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
            return loc ("En {0} : jusqu'à {1} d'écart.", name, cents (worst));
        }
        case midi::OutputMode::pitchBend:
        case midi::OutputMode::mpe:
        {
            const int range = s.mode == midi::OutputMode::mpe ? s.mpeBendRange : s.bendRange;
            return loc ("En {0} : notes justes à {1} près, {2} notes simultanées au plus.", name, cents (range * 100.0 / 8192.0 / 2.0), juce::String (static_cast<int> (s.noteChannels().size())));
        }
        case midi::OutputMode::mtsSysex:
            return loc ("En {0} : notes justes à {1} près.", name, cents (100.0 / 16384.0 / 2.0));
        case midi::OutputMode::mappedKeys:
        {
            const double octaves = 128.0 * tuning.periodCents() / 1200.0 / tuning.divisions();
            return loc ("En {0} : 128 touches couvrent {1} octaves (du {2} au {3}).", name, juce::String (octaves, 1).replaceCharacter ('.', i18n::decimalSeparator()), tuning.noteName (tuning.middleC() - 60), tuning.noteName (tuning.middleC() + 67));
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
            return loc ("MTS-ESP : connecté, {0}{1}", juce::String (n), i18n::isPlural (n) ? loc (" synthés accordés.", n) : loc (" synthé accordé."));
        }
        case MtsEspMaster::Status::unavailable:
            return loc ("MTS-ESP absent de cet ordinateur (installez la bibliothèque libMTS d'ODDSound, gratuite), ou chargez l'export Scala dans le "
                        "synthé.");
        case MtsEspMaster::Status::otherMaster:
            return loc ("Un autre maître MTS-ESP est déjà actif dans la session : c'est lui qui accorde les synthés.");
        case MtsEspMaster::Status::off:
            return loc ("MTS-ESP désactivé : accordez le synthé avec l'export Scala (.scl + .kbm).");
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
