#include "RhythmWidget.h"

#include "../PluginProcessor.h"
#include "../state/RhythmPerformance.h"
#include "SoundSupport.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace mbox
{

namespace
{
    using Kind = rhythm::VoiceSound::Kind;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (std::string_view s) { return juce::String::fromUTF8 (s.data(), static_cast<int> (s.size())); }

    constexpr int kLaneHeight = 50;
    constexpr double kLookAheadSeconds = 0.2;
    constexpr double kStartDelaySeconds = 0.06;

    void setupLabel (juce::Label& l, const juce::String& text, juce::Colour c = colours::textDim)
    {
        l.setText (text, juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, c);
        l.setJustificationType (juce::Justification::centredRight);
    }

    sound::InstrumentPlayer* playerOf (const juce::Component& c)
    {
        if (auto* p = findProcessor (c))
            return &p->getSpectrumEngine().getInstruments();
        return nullptr;
    }
} // namespace

RhythmWidget::RhythmWidget (AppState& s) : Widget (s)
{
    // -- Top bar ------------------------------------------------------------
    playButton.setClickingTogglesState (false);
    playButton.setTooltip (loc ("Joue les voix en boucle (une mesure, ou toute la progression si « Suivre la progression »)"));
    playButton.onClick = [this] { playing ? stop() : start(); };
    addAndMakeVisible (playButton);

    setupLabel (tempoLabel, loc ("Tempo"));
    addAndMakeVisible (tempoLabel);
    tempoSlider.setRange (30.0, 260.0, 1.0);
    tempoSlider.setTextValueSuffix (" BPM");
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
    tempoSlider.onValueChange = [this]
    {
        if (updating) return;
        auto sec = state.getRhythm();
        sec.tempo = tempoSlider.getValue();
        setSection (std::move (sec));
    };
    addAndMakeVisible (tempoSlider);
    setupLabel (hostTempoLabel, {}, colours::accent);
    hostTempoLabel.setTooltip (loc ("Tempo du DAW, en noires par minute"));
    addChildComponent (hostTempoLabel);
    addAndMakeVisible (hostSyncButton);
    hostSyncButton.setVisible (! juce::JUCEApplicationBase::isStandaloneApp());

    setupLabel (meterLabel, loc ("Mesure"));
    addAndMakeVisible (meterLabel);
    const auto& meters = rhythm::commonMeters();
    for (std::size_t i = 0; i < meters.size(); ++i)
        meterBox.addItem (meters[i].name(), static_cast<int> (i) + 1);
    meterBox.setTooltip (loc ("Signature de la composition (la changer ici la change partout). Les temps (groupes) sont grisés en alternance, leur poids "
                              "métrique est la petite barre sous chaque pas"));
    meterBox.onChange = [this]
    {
        if (updating) return;
        const int i = meterBox.getSelectedId() - 1;
        if (! juce::isPositiveAndBelow (i, static_cast<int> (rhythm::commonMeters().size())))
            return;
        // The signature is the composition's: change it there first (chords, lines and the section follow), then the grouping.
        const auto& m = rhythm::commonMeters()[static_cast<std::size_t> (i)];
        state.setTimeSignature ({ m.numerator, m.denominator });
        auto sec = state.getRhythm();
        sec.meter.grouping = m.grouping;
        setSection (std::move (sec));
    };
    addAndMakeVisible (meterBox);

    setupLabel (swingLabel, loc ("Swing"));
    addAndMakeVisible (swingLabel);
    swingSlider.setRange (50.0, 75.0, 1.0);
    swingSlider.setTextValueSuffix (" %");
    swingSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    swingSlider.setTooltip (loc ("Part de la 1re note de chaque paire : 50 % = droit, 67 % = swing ternaire, 75 % = pointé"));
    swingSlider.onValueChange = [this]
    {
        if (updating) return;
        auto sec = state.getRhythm();
        sec.swing = swingSlider.getValue() / 100.0;
        setSection (std::move (sec));
    };
    addAndMakeVisible (swingSlider);

    swingUnitBox.addItem (loc ("sur les croches"), 1);
    swingUnitBox.addItem (loc ("sur les doubles"), 2);
    swingUnitBox.onChange = [this]
    {
        if (updating) return;
        auto sec = state.getRhythm();
        sec.swingUnit = swingUnitBox.getSelectedId() == 1 ? rhythm::SwingUnit::eighth : rhythm::SwingUnit::sixteenth;
        setSection (std::move (sec));
    };
    addAndMakeVisible (swingUnitBox);

    grooveBox.setTextWhenNothingSelected (loc ("Grooves…"));
    for (std::size_t i = 0; i < rhythm::grooves().size(); ++i)
        grooveBox.addItem (loc (rhythm::grooves()[i].name), static_cast<int> (i) + 1);
    grooveBox.setTooltip (loc ("Remplace toutes les voix par un groove type"));
    grooveBox.onChange = [this]
    {
        const int i = grooveBox.getSelectedId() - 1;
        if (! juce::isPositiveAndBelow (i, static_cast<int> (rhythm::grooves().size())))
            return;
        selected = 0;
        setSection (rhythm::fromGroove (rhythm::grooves()[static_cast<std::size_t> (i)], state.getRhythm().tempo));
        grooveBox.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (grooveBox);

    followButton.setColour (juce::ToggleButton::textColourId, colours::text);
    followButton.setTooltip (loc ("Basse et accords suivent les accords de la composition, une mesure après l'autre. Sinon : l'accord sélectionné, ou l'accord "
                                  "de tonique"));
    followButton.setToggleState (state.getHostSync().rhythmFollowsChords, juce::dontSendNotification);
    followButton.onClick = [this]
    {
        auto sync = state.getHostSync();
        sync.rhythmFollowsChords = followButton.getToggleState();
        state.setHostSync (sync);
    };
    addAndMakeVisible (followButton);

    compositionButton.setColour (juce::ToggleButton::textColourId, colours::text);
    compositionButton.setTooltip (loc ("Envoie ces voix sur la composition : « Play » de l'onglet Composition les joue sur toute la pièce (basse et accords sur ses "
                                       "accords, au tempo de la composition) et l'export MIDI les ajoute (percussions sur le canal 10, une piste par voix jouée). "
                                       "Une voix « accords » remplace alors l'accompagnement."));
    compositionButton.onClick = [this]
    {
        auto sec = state.getRhythm();
        sec.withComposition = compositionButton.getToggleState();
        setSection (std::move (sec));
    };
    addAndMakeVisible (compositionButton);

    addButton.setTooltip (loc ("Ajoute une voix (12 au plus)"));
    addButton.onClick = [this]
    {
        auto sec = state.getRhythm();
        if (static_cast<int> (sec.voices.size()) >= rhythm::Section::kMaxVoices)
            return;
        // First percussion not used yet.
        auto drum = sound::Drum::highTom;
        for (int d = 0; d < sound::kNumDrums; ++d)
            if (std::none_of (sec.voices.begin(), sec.voices.end(), [d] (const rhythm::Voice& v)
                              { return v.sound.kind == Kind::drum && static_cast<int> (v.sound.drum) == d; }))
            {
                drum = static_cast<sound::Drum> (d);
                break;
            }
        sec.voices.push_back (rhythm::makeVoice (sec.meter, { Kind::drum, drum, false, 60 }, std::string (sound::drumName (drum))));
        selected = static_cast<int> (sec.voices.size()) - 1;
        setSection (std::move (sec));
    };
    addAndMakeVisible (addButton);

    chordLabel.setColour (juce::Label::textColourId, colours::secondary);
    chordLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (chordLabel);

    // -- Lanes ----------------------------------------------------------------
    lanesView.setViewedComponent (&lanesHolder, false);
    lanesView.setScrollBarsShown (true, false);
    addAndMakeVisible (lanesView);

    // -- Generator ------------------------------------------------------------
    genTitle.setColour (juce::Label::textColourId, colours::accent);
    genTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    addAndMakeVisible (genTitle);

    auto setupInc = [this] (juce::Slider& sl, juce::Label& label, const char* text, const char* tip)
    {
        setupLabel (label, u8 (text));
        addAndMakeVisible (label);
        sl.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 36, 22);
        sl.setTooltip (u8 (tip));
        addAndMakeVisible (sl);
    };

    setupInc (stepsSlider, stepsLabel, tr ("Pas"), tr ("Nombre de pas de la voix sur une mesure. 12 pas contre 16 = 3 contre 4 (polyrythmie)"));
    stepsSlider.setRange (rhythm::Section::kMinSteps, rhythm::Section::kMaxSteps, 1.0);
    stepsSlider.onValueChange = [this]
    {
        if (updating) return;
        const int n = static_cast<int> (stepsSlider.getValue());
        editSelected ([n] (rhythm::Voice& v) { v.pattern = rhythm::resample (v.pattern, n); });
    };

    setupInc (pulsesSlider, pulsesLabel, tr ("Coups"), tr ("Rythme euclidien E(k, n) : k coups répartis le plus régulièrement possible sur les n pas"));
    pulsesSlider.setRange (0, rhythm::Section::kMaxSteps, 1.0);
    setupInc (rotationSlider, rotationLabel, tr ("Rotation"), tr ("Décale le rythme euclidien de r pas"));
    rotationSlider.setRange (0, rhythm::Section::kMaxSteps - 1, 1.0);

    auto applyEuclid = [this]
    {
        if (updating) return;
        const int k = static_cast<int> (pulsesSlider.getValue());
        const int r = static_cast<int> (rotationSlider.getValue());
        editSelected ([k, r] (rhythm::Voice& v) { v.pattern = rhythm::euclidean (k, v.steps(), r); });
    };
    pulsesSlider.onValueChange = applyEuclid;
    rotationSlider.onValueChange = applyEuclid;
    euclidButton.setTooltip (loc ("Remplace la voix par E(coups, pas) tourné de « Rotation » (algorithme de Bjorklund, Toussaint 2005)"));
    euclidButton.onClick = applyEuclid;
    addAndMakeVisible (euclidButton);

    timelineBox.setTextWhenNothingSelected (loc ("Claves et cloches…"));
    for (std::size_t i = 0; i < rhythm::timelines().size(); ++i)
        timelineBox.addItem (loc (rhythm::timelines()[i].name), static_cast<int> (i) + 1);
    timelineBox.setTooltip (loc ("Remplace la voix par une « timeline » traditionnelle"));
    timelineBox.onChange = [this]
    {
        const int i = timelineBox.getSelectedId() - 1;
        if (! juce::isPositiveAndBelow (i, static_cast<int> (rhythm::timelines().size())))
            return;
        const auto p = rhythm::parsePattern (rhythm::timelines()[static_cast<std::size_t> (i)].pattern);
        editSelected ([&p] (rhythm::Voice& v)
        {
            v.pattern = v.steps() % static_cast<int> (p.size()) == 0 ? rhythm::resample (p, v.steps()) : p;
        });
        timelineBox.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (timelineBox);

    setupLabel (syncLabel, loc ("Syncope"));
    addAndMakeVisible (syncLabel);
    syncAmount.setRange (0.0, 100.0, 5.0);
    syncAmount.setValue (50.0, juce::dontSendNotification);
    syncAmount.setTextValueSuffix (" %");
    syncAmount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
    syncAmount.setTooltip (loc ("Part des coups des temps forts à anticiper"));
    addAndMakeVisible (syncAmount);
    syncButton.setTooltip (loc ("Anticipe d'un pas les coups placés sur les temps les plus forts (le temps reste vide : syncope)"));
    syncButton.onClick = [this]
    {
        const double amount = syncAmount.getValue() / 100.0;
        const auto meter = state.getRhythm().meter;
        editSelected ([amount, &meter] (rhythm::Voice& v) { v.pattern = rhythm::syncopate (v.pattern, meter, amount); });
    };
    addAndMakeVisible (syncButton);

    offbeatButton.setTooltip (loc ("Un coup sur chaque contretemps (le « et » de chaque temps)"));
    offbeatButton.onClick = [this]
    {
        const auto meter = state.getRhythm().meter;
        editSelected ([&meter] (rhythm::Voice& v) { v.pattern = rhythm::offbeats (meter, v.steps()); });
    };
    addAndMakeVisible (offbeatButton);

    leftButton.setTooltip (loc ("Décale la voix d'un pas plus tôt"));
    rightButton.setTooltip (loc ("Décale la voix d'un pas plus tard"));
    leftButton.onClick = [this] { editSelected ([] (rhythm::Voice& v) { v.pattern = rhythm::rotate (v.pattern, 1); }); };
    rightButton.onClick = [this] { editSelected ([] (rhythm::Voice& v) { v.pattern = rhythm::rotate (v.pattern, -1); }); };
    addAndMakeVisible (leftButton);
    addAndMakeVisible (rightButton);

    clearButton.onClick = [this] { editSelected ([] (rhythm::Voice& v) { std::fill (v.pattern.begin(), v.pattern.end(), rhythm::Step::rest); }); };
    fillButton.setTooltip (loc ("Un coup sur chaque pas"));
    fillButton.onClick = [this] { editSelected ([] (rhythm::Voice& v) { std::fill (v.pattern.begin(), v.pattern.end(), rhythm::Step::hit); }); };
    addAndMakeVisible (clearButton);
    addAndMakeVisible (fillButton);

    setupInc (noteSlider, noteLabelTitle, tr ("Note"), tr ("Note jouée par la voix (accordage courant)"));
    noteSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 52, 22);
    noteSlider.textFromValueFunction = [this] (double v) { return u8 (state.getTuning().noteName (static_cast<int> (v)).c_str()); };
    noteSlider.onValueChange = [this]
    {
        if (updating) return;
        const int n = static_cast<int> (noteSlider.getValue());
        editSelected ([n] (rhythm::Voice& v) { v.sound.note = n; });
        preview (selected);
    };

    analysis.setColour (juce::Label::textColourId, colours::text);
    analysis.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::plain));
    analysis.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (analysis);

    refresh();
    updateHostSync();
}

RhythmWidget::~RhythmWidget()
{
    stopTimer();
}

//==============================================================================
void RhythmWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::rhythmChanged | AppState::meterChanged | AppState::tuningChanged | AppState::notationChanged
                    | AppState::progressionChanged | AppState::keyChanged)) != 0)
        refresh();
    if ((changes & AppState::hostSyncChanged) != 0)
        updateHostSync();
}

void RhythmWidget::setSection (rhythm::Section s)
{
    selected = juce::jlimit (0, juce::jmax (0, static_cast<int> (s.voices.size()) - 1), selected);
    state.setRhythm (std::move (s));
}

void RhythmWidget::editSelected (const std::function<void (rhythm::Voice&)>& edit)
{
    auto sec = state.getRhythm();
    if (! juce::isPositiveAndBelow (selected, static_cast<int> (sec.voices.size())))
        return;
    edit (sec.voices[static_cast<std::size_t> (selected)]);
    setSection (std::move (sec));
}

void RhythmWidget::refresh()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    const auto& sec = state.getRhythm();

    tempoSlider.setValue (sec.tempo, juce::dontSendNotification);
    swingSlider.setValue (std::round (sec.swing * 100.0), juce::dontSendNotification);
    swingUnitBox.setSelectedId (sec.swingUnit == rhythm::SwingUnit::eighth ? 1 : 2, juce::dontSendNotification);
    const auto& meters = rhythm::commonMeters();
    int meterId = 0;
    for (std::size_t i = 0; i < meters.size(); ++i)
        if (meters[i].numerator == sec.meter.numerator && meters[i].denominator == sec.meter.denominator
            && meters[i].groups() == sec.meter.groups())
            meterId = static_cast<int> (i) + 1;
    meterBox.setSelectedId (meterId, juce::dontSendNotification);
    if (meterId == 0)
        meterBox.setText (sec.meter.name(), juce::dontSendNotification);

    addButton.setEnabled (static_cast<int> (sec.voices.size()) < rhythm::Section::kMaxVoices);
    compositionButton.setToggleState (sec.withComposition, juce::dontSendNotification);
    selected = juce::jlimit (0, juce::jmax (0, static_cast<int> (sec.voices.size()) - 1), selected);

    syncLanes();
    updateGenerator();
}

juce::String RhythmWidget::noteLabel (const rhythm::Voice& v) const
{
    switch (v.sound.kind)
    {
        case Kind::note:      return u8 (state.getTuning().noteName (v.sound.note).c_str());
        case Kind::chordRoot: return loc ("basse");
        case Kind::chord:     return loc ("accords");
        case Kind::drum:      break;
    }
    return {};
}

void RhythmWidget::syncLanes()
{
    const auto& sec = state.getRhythm();
    const auto count = sec.voices.size();

    while (lanes.size() > count)
        lanes.pop_back();
    while (lanes.size() < count)
    {
        auto lane = std::make_unique<VoiceLane>();
        const int index = static_cast<int> (lanes.size());
        lane->onChange = [this, index] (rhythm::Voice v)
        {
            auto s = state.getRhythm();
            if (! juce::isPositiveAndBelow (index, static_cast<int> (s.voices.size())))
                return;
            s.voices[static_cast<std::size_t> (index)] = std::move (v);
            selected = index;
            setSection (std::move (s));
        };
        lane->onSelect = [this, index]
        {
            if (selected != index)
            {
                selected = index;
                // Deferred: the lane that was clicked must not be rebuilt inside its own mouseDown.
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<RhythmWidget> (this)]
                {
                    if (safe != nullptr)
                        safe->refresh();
                });
            }
        };
        lane->onRemove = [this, index]
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<RhythmWidget> (this), index]
            {
                if (safe == nullptr)
                    return;
                auto s = safe->state.getRhythm();
                if (! juce::isPositiveAndBelow (index, static_cast<int> (s.voices.size())))
                    return;
                s.voices.erase (s.voices.begin() + index);
                if (safe->selected >= index)
                    safe->selected = juce::jmax (0, safe->selected - 1);
                safe->setSection (std::move (s));
            });
        };
        lane->onStepAdded = [this, index] (int) { if (! playing) preview (index); };
        lanesHolder.addAndMakeVisible (*lane);
        lanes.push_back (std::move (lane));
    }

    for (std::size_t i = 0; i < count; ++i)
        lanes[i]->setVoice (sec, static_cast<int> (i), static_cast<int> (i) == selected, noteLabel (sec.voices[i]));

    const int w = lanesView.getMaximumVisibleWidth() > 0 ? lanesView.getMaximumVisibleWidth() : lanesView.getWidth();
    lanesHolder.setSize (w, static_cast<int> (count) * kLaneHeight);
    for (std::size_t i = 0; i < count; ++i)
        lanes[i]->setBounds (0, static_cast<int> (i) * kLaneHeight, w, kLaneHeight);
}

void RhythmWidget::updateGenerator()
{
    const auto& sec = state.getRhythm();
    const bool has = juce::isPositiveAndBelow (selected, static_cast<int> (sec.voices.size()));
    for (juce::Component* c : std::initializer_list<juce::Component*> { &stepsSlider, &pulsesSlider, &rotationSlider, &euclidButton,
                                                                         &timelineBox, &syncAmount, &syncButton, &offbeatButton,
                                                                         &leftButton, &rightButton, &clearButton, &fillButton })
        c->setEnabled (has);

    if (! has)
    {
        genTitle.setText (loc ("Aucune voix"), juce::dontSendNotification);
        analysis.setText ({}, juce::dontSendNotification);
        noteSlider.setVisible (false);
        noteLabelTitle.setVisible (false);
        return;
    }

    const auto& v = sec.voices[static_cast<std::size_t> (selected)];
    const int n = v.steps();
    const int k = rhythm::countOnsets (v.pattern);
    const auto euclid = rhythm::euclideanRotation (v.pattern);

    genTitle.setText (loc ("Voix : {0}", loc (v.name)), juce::dontSendNotification);
    stepsSlider.setValue (n, juce::dontSendNotification);
    pulsesSlider.setRange (0, n, 1.0);
    pulsesSlider.setValue (k, juce::dontSendNotification);
    rotationSlider.setRange (0, juce::jmax (1, n - 1), 1.0);
    if (euclid)
        rotationSlider.setValue (*euclid, juce::dontSendNotification);

    const bool fixedNote = v.sound.kind == Kind::note;
    noteSlider.setVisible (fixedNote);
    noteLabelTitle.setVisible (fixedNote);
    if (fixedNote)
    {
        const int N = state.getDivisions();
        noteSlider.setRange (2 * N, 8 * N, 1.0);
        noteSlider.setValue (v.sound.note, juce::dontSendNotification);
        noteSlider.updateText();
    }

    // Reading of the voice.
    juce::StringArray parts;
    parts.add (u8 (rhythm::toString (v.pattern).c_str()));
    if (k > 0)
        parts.add (loc ("intervalles {0}", juce::String (rhythm::intervalString (v.pattern))));
    if (const auto name = rhythm::recogniseTimeline (v.pattern); ! name.empty())
        parts.add (u8 ("= ") + u8 (name));
    if (euclid && k > 0 && k < n)
        parts.add ("E(" + juce::String (k) + "," + juce::String (n) + ")" + (*euclid != 0 ? loc (" rot. {0}", juce::String (*euclid)) : juce::String()));
    parts.add (loc ("syncope (LHL) {0}", juce::String (rhythm::syncopation (v.pattern, sec.meter))));
    const int grid = sec.meter.defaultSteps();
    if (n != grid && grid > 0)
    {
        const int g = std::gcd (n, grid);
        parts.add (loc ("polyrythmie {0} contre {1}", juce::String (n / g), juce::String (grid / g)));
    }
    analysis.setText (parts.joinIntoString (u8 ("  \xc2\xb7  ")), juce::dontSendNotification);
}

//==============================================================================
void RhythmWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (generatorArea.toFloat(), 6.0f);

    if (state.getRhythm().voices.empty())
    {
        g.setColour (colours::textDim);
        g.drawText (loc ("Aucune voix : « + Voix » ou un groove pour commencer."), lanesView.getBounds(), juce::Justification::centred);
    }
}

void RhythmWidget::resized()
{
    auto r = getLocalBounds().reduced (8);

    auto row1 = r.removeFromTop (28);
    playButton.setBounds (row1.removeFromLeft (96).reduced (0, 1));
    row1.removeFromLeft (6);
    const bool narrow = getWidth() < 860; // short of room: the DAW button loses its text and "Tempo" goes (the value says BPM)
    if (hostSyncButton.isVisible())
    {
        hostSyncButton.setShowsText (! narrow);
        hostSyncButton.setBounds (row1.removeFromLeft (hostSyncButton.getIdealWidth (! narrow)).reduced (0, 1));
    }
    tempoLabel.setVisible (! narrow);
    tempoLabel.setBounds (row1.removeFromLeft (narrow ? 6 : 52));
    tempoSlider.setBounds (row1.removeFromLeft (136).reduced (0, 2));
    hostTempoLabel.setBounds (tempoSlider.getBounds());
    meterLabel.setBounds (row1.removeFromLeft (58));
    meterBox.setBounds (row1.removeFromLeft (120).reduced (0, 2));
    swingLabel.setBounds (row1.removeFromLeft (52));
    swingSlider.setBounds (row1.removeFromLeft (150).reduced (0, 2));
    swingUnitBox.setBounds (row1.removeFromLeft (140).reduced (2, 2));

    r.removeFromTop (4);
    auto row2 = r.removeFromTop (28);
    grooveBox.setBounds (row2.removeFromLeft (200).reduced (0, 2));
    row2.removeFromLeft (8);
    addButton.setBounds (row2.removeFromLeft (70).reduced (0, 1));
    row2.removeFromLeft (10);
    followButton.setBounds (row2.removeFromLeft (180));
    compositionButton.setBounds (row2.removeFromLeft (210));
    chordLabel.setBounds (row2);

    r.removeFromTop (6);
    generatorArea = r.removeFromBottom (112);
    r.removeFromBottom (6);
    lanesView.setBounds (r);

    auto gen = generatorArea.reduced (8, 6);
    auto g1 = gen.removeFromTop (28);
    genTitle.setBounds (g1.removeFromLeft (200));
    const auto widthOf = [] (const juce::Label& l) { return juce::roundToInt (juce::GlyphArrangement::getStringWidth (l.getFont(), l.getText())) + 10; };
    stepsLabel.setBounds (g1.removeFromLeft (juce::jmax (34, widthOf (stepsLabel))));
    stepsSlider.setBounds (g1.removeFromLeft (96).reduced (0, 2));
    pulsesLabel.setBounds (g1.removeFromLeft (juce::jmax (52, widthOf (pulsesLabel))));
    pulsesSlider.setBounds (g1.removeFromLeft (96).reduced (0, 2));
    rotationLabel.setBounds (g1.removeFromLeft (juce::jmax (64, widthOf (rotationLabel))));
    rotationSlider.setBounds (g1.removeFromLeft (96).reduced (0, 2));
    g1.removeFromLeft (6);
    euclidButton.setBounds (g1.removeFromLeft (84).reduced (0, 2));
    g1.removeFromLeft (6);
    noteLabelTitle.setBounds (g1.removeFromLeft (juce::jmax (40, widthOf (noteLabelTitle))));
    noteSlider.setBounds (g1.removeFromLeft (112).reduced (0, 2));

    gen.removeFromTop (4);
    auto g2 = gen.removeFromTop (28);
    timelineBox.setBounds (g2.removeFromLeft (190).reduced (0, 2));
    syncLabel.setBounds (g2.removeFromLeft (64));
    syncAmount.setBounds (g2.removeFromLeft (130).reduced (0, 2));
    syncButton.setBounds (g2.removeFromLeft (80).reduced (2, 2));
    offbeatButton.setBounds (g2.removeFromLeft (96).reduced (2, 2));
    g2.removeFromLeft (6);
    leftButton.setBounds (g2.removeFromLeft (30).reduced (0, 2));
    rightButton.setBounds (g2.removeFromLeft (30).reduced (0, 2));
    g2.removeFromLeft (6);
    clearButton.setBounds (g2.removeFromLeft (70).reduced (2, 2));
    fillButton.setBounds (g2.removeFromLeft (70).reduced (2, 2));

    gen.removeFromTop (4);
    analysis.setBounds (gen.removeFromTop (24));

    syncLanes();
}

//==============================================================================
// Playback
//==============================================================================

double RhythmWidget::sampleToQuarter (std::int64_t sample) const
{
    return anchorQ + static_cast<double> (sample - anchorSample) / sampleRate * tempoInUse / 60.0;
}

std::int64_t RhythmWidget::quarterToSample (double q) const
{
    return anchorSample + static_cast<std::int64_t> (std::llround ((q - anchorQ) * 60.0 / tempoInUse * sampleRate));
}

double RhythmWidget::loopQuarterNotes() const
{
    return rhythmLoopQuarters (state, followButton.getToggleState());
}

double RhythmWidget::tempoBpm() const
{
    if (hostSyncButton.isFollowing())
        if (const auto host = hostSyncButton.getHost(); host.available)
            return host.bpm;
    return state.getRhythm().tempo;
}

void RhythmWidget::start()
{
    auto* player = playerOf (*this);
    if (player == nullptr)
        return;
    sampleRate = juce::jmax (8000.0, player->getSampleRate());
    tempoInUse = tempoBpm();
    anchorQ = 0.0;
    anchorSample = player->getSamplePosition() + static_cast<std::int64_t> (kStartDelaySeconds * sampleRate);
    scheduledUntil = 0.0;
    playing = true;
    playButton.setButtonText (loc ("■ Stop"));
    startTimerHz (60);
    timerCallback();
}

void RhythmWidget::stop()
{
    if (playing)
        stopAllNotes (*this);
    showStopped();
}

void RhythmWidget::updateHostSync()
{
    const bool following = hostSyncButton.isFollowing();
    followButton.setToggleState (state.getHostSync().rhythmFollowsChords, juce::dontSendNotification);
    tempoSlider.setVisible (! following);
    hostTempoLabel.setVisible (following);
    if (following)
    {
        startTimerHz (60);
        followHost();
    }
    else
    {
        playButton.setEnabled (true);
        if (! playing)
            showStopped();
    }
}

void RhythmWidget::followHost()
{
    const auto host = hostSyncButton.getHost();
    hostTempoLabel.setText (hostSyncButton.getTempoText(), juce::dontSendNotification);
    playButton.setEnabled (! host.playing);
    if (host.playing && playing)
        showStopped(); // the DAW took over (the notes are already cut on the audio thread)
    if (playing)
        return;

    auto* processor = findProcessor (*this);
    const double position = processor != nullptr ? processor->getHostPlayback().getLocalPosition() : -1.0;
    if (position >= 0.0)
    {
        playheadQ = position;
        showPlayhead();
    }
    else if (playheadQ >= 0.0)
    {
        showStopped();
    }
}

void RhythmWidget::showStopped()
{
    if (! hostSyncButton.isFollowing())
        stopTimer();
    playing = false;
    playheadQ = -1.0;
    playButton.setButtonText (loc ("▶ Lecture"));
    for (auto& l : lanes)
        l->setPlayhead (-1.0);
    chordLabel.setText ({}, juce::dontSendNotification);
}

void RhythmWidget::timerCallback()
{
    if (hostSyncButton.isFollowing())
        followHost();
    if (! playing)
        return;

    auto* player = playerOf (*this);
    if (player == nullptr)
    {
        stop();
        return;
    }

    if (const double tempo = tempoBpm(); std::abs (tempo - tempoInUse) > 1.0e-9)
    {
        // Keep what is already scheduled; the new tempo starts where scheduling stopped.
        anchorSample = quarterToSample (scheduledUntil);
        anchorQ = scheduledUntil;
        tempoInUse = tempo;
    }

    const auto now = player->getSamplePosition();
    const double horizon = sampleToQuarter (now + static_cast<std::int64_t> (kLookAheadSeconds * sampleRate));
    if (horizon > scheduledUntil)
    {
        schedule (scheduledUntil, horizon);
        scheduledUntil = horizon;
    }

    playheadQ = juce::jmax (0.0, sampleToQuarter (now));
    showPlayhead();
}

void RhythmWidget::showPlayhead()
{
    const double bar = juce::jmax (0.25, state.getRhythm().meter.quarterNotes());
    const double inBar = std::fmod (playheadQ, bar);
    for (auto& l : lanes)
        l->setPlayhead (inBar);

    juce::String text;
    const int bars = static_cast<int> (std::lround (loopQuarterNotes() / bar));
    if (bars > 1)
        text << loc ("Mesure {0}/{1}", static_cast<int> (std::fmod (playheadQ, loopQuarterNotes()) / bar) + 1, bars);
    int chordIndex = -1;
    rhythmChordAt (state, followButton.getToggleState(), playheadQ, &chordIndex);
    const auto& prog = state.getProgression();
    if (juce::isPositiveAndBelow (chordIndex, static_cast<int> (prog.size())))
    {
        const auto& c = prog[static_cast<std::size_t> (chordIndex)];
        text << (text.isEmpty() ? "" : u8 ("  \xc2\xb7  ")) << u8 (c.symbol.empty() ? c.chord.symbol().c_str() : c.symbol.c_str());
    }
    chordLabel.setText (text, juce::dontSendNotification);
}

void RhythmWidget::schedule (double fromQ, double toQ)
{
    const auto& sec = state.getRhythm();
    const double bar = juce::jmax (0.25, sec.meter.quarterNotes());
    const auto hits = rhythm::barHits (sec);
    if (hits.empty())
        return;

    for (auto b = static_cast<long long> (std::floor (fromQ / bar)); static_cast<double> (b) * bar < toQ; ++b)
        for (const auto& h : hits)
        {
            const double q = static_cast<double> (b) * bar + h.time;
            if (q < fromQ || q >= toQ)
                continue;
            const auto& v = sec.voices[static_cast<std::size_t> (h.voice)];
            // Pitched notes last until the next hit of their voice.
            trigger (v, q, h.velocity, rhythmHitQuarters (sec, h));
        }
}

void RhythmWidget::trigger (const rhythm::Voice& v, double q, float velocity, double lengthQ)
{
    auto* player = playerOf (*this);
    if (player == nullptr)
        return;

    const auto at = playing ? quarterToSample (q) : player->getSamplePosition();
    const double seconds = juce::jlimit (0.06, 4.0, lengthQ * 60.0 / juce::jmax (1.0, tempoInUse) * 0.92);
    for (const auto& e : performRhythmHit (state, followButton.getToggleState(), v, q, velocity))
    {
        const auto delay = static_cast<std::int64_t> (e.delaySeconds * player->getSampleRate());
        if (e.note.instrument == sound::Instrument::drum)
            player->playDrumAt (e.note.drum, e.note.velocity, at);
        else
            player->playAt (e.note.frequencyHz, e.note.instrument, e.note.velocity, at + delay, seconds);
    }
}

void RhythmWidget::preview (int voiceIndex)
{
    const auto& sec = state.getRhythm();
    if (! juce::isPositiveAndBelow (voiceIndex, static_cast<int> (sec.voices.size())))
        return;
    const auto& v = sec.voices[static_cast<std::size_t> (voiceIndex)];
    trigger (v, 0.0, v.volume, sec.meter.quarterNotes() / juce::jmax (1, v.steps()) * 2.0);
}

} // namespace mbox
