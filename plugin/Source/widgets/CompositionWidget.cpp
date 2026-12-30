#include "../PluginProcessor.h"
#include "WidgetRegistry.h"

#include "CompositionWidget.h"

#include "../PluginProcessor.h"

#include "MidiOutputLookup.h"
#include "TonalMapComponent.h"
#include "TonalMapWidget.h"
#include "../state/CompositionMidi.h"
#include "../state/CompositionPerformance.h"
#include "../state/MidiExport.h"
#include "../state/MidiImport.h"
#include <mbox/notation/MusicXml.h>

#include <algorithm>
#include <cctype>
#include <limits>
#include <map>
#include <numeric>
#include <tuple>

namespace mbox
{

namespace
{
    // Position of the slash bass of a chord symbol ("C/E", "C(no5)/E"; not the "/9" of "C6/9"), or npos.
    std::size_t slashBassPosition (const std::string& symbol)
    {
        const auto slash = symbol.rfind ('/');
        if (slash != std::string::npos && slash + 1 < symbol.size() && ! std::isdigit (static_cast<unsigned char> (symbol[slash + 1])))
            return slash;
        return std::string::npos;
    }

    // The symbol with a slash bass that follows the bass of the voicing. A rootless voicing keeps
    // the plain name: the root is left to the bass (player), as in jazz.
    std::string withSlashBass (std::string symbol, const ProgressionChord& c, int divisions)
    {
        if (const auto slash = slashBassPosition (symbol); slash != std::string::npos)
            symbol.erase (slash);
        if (c.notes.empty())
            return symbol;

        const auto root = c.chord.root();
        const bool rootless = std::none_of (c.notes.begin(), c.notes.end(), [&] (int note)
                                            { return theory::PitchClass::fromNote (note, divisions) == root; });
        const auto bass = theory::PitchClass::fromNote (c.notes.front(), divisions);
        if (! rootless && bass != root)
            symbol += "/" + bass.name (symbol.size() > 1 && symbol[1] == 'b'); // flats when the root has one (Eb/Bb)
        return symbol;
    }

    const std::string noFifth = "(no5)";

    std::string withoutNoFifth (std::string symbol)
    {
        if (const auto at = symbol.find (noFifth); at != std::string::npos)
            symbol.erase (at, noFifth.size());
        return symbol;
    }

    // A triad stacked on a chord, written as such ("F#|C").
    bool isPolychord (const ProgressionChord& c) { return c.symbol.find ('|') != std::string::npos; }

    // The voicings to choose from: every interval of the chord stays (the 9th of a C9), but a polychord goes back to its lower chord.
    std::vector<std::vector<int>> voicingsToCycle (const ProgressionChord& c)
    {
        return isPolychord (c) ? theory::keyboardVoicings (c.chord, c.notes.front()) : theory::voicingsWithTensions (c.chord, c.notes);
    }

    // Chord tone sitting in the bass of `notes` (0 = root), or 0 if the bass is not a chord tone.
    int inversionOf (const theory::Chord& chord, const std::vector<int>& notes, int divisions)
    {
        if (notes.empty())
            return 0;
        const auto bass = theory::PitchClass::fromNote (notes.front(), divisions);
        const auto steps = chord.steps();
        for (std::size_t i = 0; i < steps.size(); ++i)
            if (chord.root().transposed (steps[i]) == bass)
                return static_cast<int> (i);
        return 0;
    }

    int noteTo12 (int note, int divisions)
    {
        if (divisions == theory::kDefaultDivisions)
            return note;
        const int octave = static_cast<int> (std::floor (static_cast<double> (note) / divisions));
        const int step = note - octave * divisions;
        return octave * 12 + theory::edo::convert (step, divisions, theory::kDefaultDivisions);
    }

    struct DurationChoice { int ticks; const char* label; };
    // Ids of the "Basse" / "Mélodie" boxes: 1 = none, then the rhythms of a generated line, then written by hand.
    constexpr int kNoLine = 1;
    constexpr int kWrittenLine = 5;
    int idForRhythm (theory::LineRhythm r) noexcept { return static_cast<int> (r) + 2; }
    theory::LineRhythm rhythmForId (int id) noexcept { return static_cast<theory::LineRhythm> (juce::jlimit (0, 2, id - 2)); }

    // Durations offered for a chord in a time signature: every number of beats up to the bar, half a bar,
    // one and two bars, and (in a meter counted in eighths) one eighth more or less than a beat... in ticks.
    std::vector<std::pair<int, juce::String>> durationChoices (const theory::TimeSignature& meter)
    {
        std::vector<std::pair<int, juce::String>> choices;
        const int beat = meter.beatTicks(), bar = meter.barTicks();
        const auto add = [&choices] (int ticks, juce::String label)
        {
            if (ticks < ProgressionChord::kMinTicks || ticks > ProgressionChord::kMaxTicks)
                return;
            for (const auto& c : choices)
                if (c.first == ticks)
                    return;
            choices.emplace_back (ticks, std::move (label));
        };
        const auto withValue = [] (juce::String label, int ticks)
        {
            const auto value = theory::noteValueName (ticks);
            return value.empty() ? label : label + " (" + juce::String::fromUTF8 (value.c_str()) + ")";
        };
        for (int k = 1; k < meter.beatsPerBar(); ++k)
            add (k * beat, withValue (loc ("{0} temps", juce::String (k)), k * beat));
        add (bar, withValue (loc ("1 mesure"), bar));
        add (2 * bar, loc ("2 mesures"));
        std::sort (choices.begin(), choices.end());
        return choices;
    }

    // Note values of the lines written by hand, in ticks (theory::kTicksPerQuarter per quarter note).
    constexpr DurationChoice kNoteValues[] {
        { 3, "Double croche" }, { 4, "Croche de triolet" }, { 6, "Croche" }, { 9, "Croche point\xc3\xa9" "e" },
        { 8, "Noire de triolet" }, { 12, "Noire" }, { 18, "Noire point\xc3\xa9" "e" }, { 24, "Blanche" },
        { 36, "Blanche point\xc3\xa9" "e" }, { 48, "Ronde" },
    };

    WrittenVoice voiceOf (bool bass) noexcept { return bass ? WrittenVoice::bass : WrittenVoice::melody; }

    // "temps 2", "temps 2,5": a position in a chord, counted from 1 in beats of the time signature.
    juce::String beatName (int tick, const theory::TimeSignature& meter)
    {
        const int beat = meter.beatTicks();
        auto text = loc ("temps {0}", juce::String (tick / beat + 1));
        if (const int rest = tick % beat; rest != 0)
            text << "," << juce::String (static_cast<double> (rest) / beat, 2).fromFirstOccurrenceOf (".", false, false).trimCharactersAtEnd ("0");
        return text;
    }

    // Notes joined by ties, heard as one: (note, start, length) in absolute ticks.
    struct HeardNote { int note, start, length; };
    template <typename Line, typename Get>
    std::vector<HeardNote> heardNotes (const Line& line, const std::vector<int>& chordStarts, Get getNote)
    {
        std::vector<HeardNote> heard;
        bool tiedFromPrevious = false;
        for (const auto& item : line)
        {
            const WrittenNote& w = getNote (item);
            if (! juce::isPositiveAndBelow (w.chordIndex, static_cast<int> (chordStarts.size()) - 1))
                continue;
            const int start = chordStarts[static_cast<std::size_t> (w.chordIndex)] + w.start;
            if (tiedFromPrevious && ! heard.empty() && heard.back().note == w.note && heard.back().start + heard.back().length == start)
                heard.back().length += w.length;
            else
                heard.push_back ({ w.note, start, w.length });
            tiedFromPrevious = w.tie;
        }
        return heard;
    }
} // namespace

CompositionWidget::~CompositionWidget()
{
    if (audioExporter != nullptr)
        audioExporter->removeChangeListener (this); // the export itself goes on

    // The window's callbacks point to this widget.
    if (chordEntryWindow != nullptr)
        delete chordEntryWindow.getComponent();
    if (modulationWindow != nullptr)
        delete modulationWindow.getComponent();
}

CompositionWidget::CompositionWidget (AppState& s) : Widget (s)
{
    title.setText (loc ("Composition"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addChildComponent (title); // the tab bar names the tab

    for (auto* b : { &previousVoicing, &nextVoicing, &rollDown, &rollUp, &bassAgain, &counterAgain, &loopToggle })
        b->setIconOnly (true);

    notice.setFont (juce::FontOptions (12.0f));
    notice.setColour (juce::Label::textColourId, colours::secondary);
    addAndMakeVisible (notice);

    voiceLeadingToggle.setTooltip (loc ("Réécrit les accords avec une conduite des voix douce au lieu des voicings de la progression"));
    voiceLeadingToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    voiceLeadingToggle.onClick = [this]
    {
        score.setVoiceLeading (voiceLeadingToggle.getToggleState());
        updateVoicingControls();
        updateVoiceLeadingCheck(); // the written notes changed
        updateReduction();
    };
    viewPane.addAndMakeVisible (voiceLeadingToggle);

    checkToggle.setToggleState (true, juce::dontSendNotification);
    checkToggle.setTooltip (loc ("Signale les fautes de conduite des voix (quintes et octaves parallèles, sensible non résolue...) et les explique"));
    checkToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    checkToggle.onClick = [this]
    {
        updateVoiceLeadingCheck();
        resized();
    };
    viewPane.addAndMakeVisible (checkToggle);

    tensionToggle.setTooltip (loc ("Courbe de tension : rugosité et fonction de chaque accord, courbe voulue à dessiner, suggestions qui la suivent"));
    tensionToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    tensionToggle.onClick = [this]
    {
        tensionPanel.setVisible (tensionToggle.getToggleState());
        suggestions.setFollowCurve (tensionToggle.getToggleState());
        if (tensionToggle.getToggleState())
            tensionPanel.refresh();
        resized();
    };
    viewPane.addAndMakeVisible (tensionToggle);

    formToggle.setTooltip (loc ("Forme du morceau : sections (A, B, pont, couplet, refrain...), reprises, phrases de 4 ou 8 mesures et leurs cadences, "
                                "analyse de chaque section"));
    formToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    formToggle.onClick = [this]
    {
        refreshScore();
        resized();
    };
    viewPane.addAndMakeVisible (formToggle);
    formPanel.onWillEdit = [this] { stopPlayback(); };
    addChildComponent (formPanel);

    voiceLeadingPanel.onIssueClicked = [this] (int index)
    {
        if (! juce::isPositiveAndBelow (index, static_cast<int> (voiceLeadingIssues.size())))
            return;
        const auto& issue = voiceLeadingIssues[static_cast<std::size_t> (index)];
        highlightedIssue = index;
        state.setSelectedChordIndex (issue.chord);
        updateIssueMarks();
        bringChordIntoView (issue.chord);
    };
    voiceLeadingPanel.onExpandedChanged = [this] { resized(); };
    addChildComponent (voiceLeadingPanel);

    reductionLabel.setText (loc ("Schenker"), juce::dontSendNotification);
    reductionLabel.setFont (juce::FontOptions (13.0f));
    reductionLabel.setColour (juce::Label::textColourId, colours::text);
    reductionLabel.setJustificationType (juce::Justification::centredLeft);
    viewPane.addAndMakeVisible (reductionLabel);
    reductionBox.addItem (loc ("Non"), 1);
    reductionBox.addItem (loc ("Premier plan"), 2);
    reductionBox.addItem (loc ("Plan moyen"), 3);
    reductionBox.addItem (loc ("Arrière-plan"), 4);
    reductionBox.setSelectedId (1, juce::dontSendNotification);
    reductionBox.setTooltip (loc ("Analyse schenkérienne simplifiée de la mélodie : ligne fondamentale (Urlinie), arpègement de la basse I-V-I, notes "
                                  "structurelles et ornements, lus au premier plan, au plan moyen ou à l'arrière-plan"));
    reductionBox.onChange = [this]
    {
        updateReduction();
        resized(); // the panel appears / disappears
    };
    viewPane.addAndMakeVisible (reductionBox);

    schenkerPanel.onChordClicked = [this] (int chord) { state.setSelectedChordIndex (chord); };
    addChildComponent (schenkerPanel);

    tabToggle.setToggleState (true, juce::dontSendNotification);
    tabToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    tabToggle.onClick = [this]
    {
        score.setShowTablature (tabToggle.getToggleState());
        updateScoreSize();
    };
    viewPane.addAndMakeVisible (tabToggle);

    rhythmToggle.setToggleState (true, juce::dontSendNotification);
    rhythmToggle.setTooltip (loc ("Écrit sur la portée les notes telles qu'elles sont jouées : arpèges, rythme de l'accompagnement ou du morceau. Sinon, chaque accord est écrit en un bloc tenu"));
    rhythmToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    rhythmToggle.onClick = [this] { refreshScore(); };
    viewPane.addAndMakeVisible (rhythmToggle);

    analysisToggle.setToggleState (true, juce::dontSendNotification);
    analysisToggle.setTooltip (loc ("Analyse fonctionnelle : degrés dans la tonalité locale, couleurs de fonction de la carte tonale, modulations, cadences et "
                                    "ii-V-I"));
    analysisToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    analysisToggle.onClick = [this] { refreshScore(); };
    viewPane.addAndMakeVisible (analysisToggle);

    shapesPanel.onInstrumentChanged = [this] (const instrument::TuningPreset& preset)
    {
        score.setTuning (preset);
        updateScoreSize();
    };
    shapesPanel.onWillPlay = [this] { stopPlayback(); };
    shapesPanel.onNotice = [this] (const juce::String& text) { notice.setText (text, juce::dontSendNotification); };
    shapesPanel.tempoBpm = [this] { return tempoBpm(); };

    playButton.setTooltip (loc ("Joue la progression (depuis l'accord sélectionné s'il y en a un)"));
    playButton.setClickingTogglesState (false);
    playButton.onClick = [this] { playing ? stopPlayback() : startPlayback(); };
    addAndMakeVisible (playButton);

    tempoLabel.setText (loc ("Tempo"), juce::dontSendNotification);
    tempoLabel.setColour (juce::Label::textColourId, colours::textDim);
    tempoLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (tempoLabel);

    tempoSlider.setRange (20.0, 300.0, 1.0);
    tempoSlider.setTextValueSuffix (" BPM");
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
    tempoSlider.setTooltip (loc ("Temps par minute : la noire en 4/4 ou 3/4, la noire pointée en 6/8, la blanche en 2/2"));
    tempoSlider.onValueChange = [this] { state.setTempo (tempoSlider.getValue() * state.getTimeSignature().beatTicks() / WrittenNote::kTicksPerBeat); };
    addAndMakeVisible (tempoSlider);

    projectTempoButton.setTooltip (loc ("Suivre le tempo du projet. Changer le tempo dans une section lui donne le sien, qu'elle garde dans le morceau"));
    projectTempoButton.onClick = [this] { state.setFollowsProjectTempo (projectTempoButton.getToggleState()); };
    addChildComponent (projectTempoButton);

    hostTempoLabel.setColour (juce::Label::textColourId, colours::accent);
    hostTempoLabel.setJustificationType (juce::Justification::centred);
    hostTempoLabel.setTooltip (loc ("Tempo du DAW, en noires par minute"));
    addChildComponent (hostTempoLabel);
    addAndMakeVisible (syncButton);
    syncButton.setVisible (! juce::JUCEApplicationBase::isStandaloneApp());

    loopToggle.setToggleState (state.getHostSync().loop, juce::dontSendNotification);
    loopToggle.onClick = [this]
    {
        auto sync = state.getHostSync();
        sync.loop = loopToggle.getToggleState();
        state.setHostSync (sync);
    };
    loopToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    loopToggle.setTooltip (loc ("Boucle : reprend au début à la fin de la progression"));
    addAndMakeVisible (loopToggle);
    addAndMakeVisible (soundBox);

    midiButton.setTooltip (loc ("Importer un fichier MIDI (accords, mélodie, basse et tonalité analysés pour étudier un morceau existant), ou exporter la "
                                "composition en .mid, en audio (.wav, tempérament exact) ou en partition MusicXML (MuseScore, Dorico, Finale...). Glisser ce "
                                "bouton vers le DAW y pose toute la composition"));
    midiButton.onClick = [this] { showMidiMenu(); };
    addAndMakeVisible (midiButton);
    setupMidiDrag();

    typeChordsButton.setTooltip (loc ("Saisir une progression en texte (Ebm7 Em7 GbM7 Bb7sus4) ou en tablature de guitare, et l'insérer dans la composition"));
    typeChordsButton.onClick = [this] { showChordEntry(); };
    addAndMakeVisible (typeChordsButton);

    modulateButton.setTooltip (loc ("Planifier une modulation vers une autre tonalité (accord pivot, enharmonie, chromatisme...) et l'insérer dans la composition"));
    modulateButton.onClick = [this] { showModulationDialog(); };
    addAndMakeVisible (modulateButton);

    for (std::size_t i = 0; i < std::size (theory::kAccompanimentStyles); ++i)
        accompanimentBox.addItem (loc (theory::accompanimentName (theory::kAccompanimentStyles[i])),
                                  static_cast<int> (i) + 1);
    accompanimentBox.setTooltip (loc ("Accompagnement : comment « Play » joue les accords (plaqués, arpèges, basse d'Alberti, pompe, comping jazz, strumming "
                                      "guitare). Le motif part de chaque accord et reprend le voicing écrit, dans le tempérament courant."));
    accompanimentBox.onChange = [this]
    {
        const int i = accompanimentBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow (i, static_cast<int> (std::size (theory::kAccompanimentStyles))))
            state.setAccompaniment (theory::kAccompanimentStyles[static_cast<std::size_t> (i)]);
    };
    updateAccompanimentBox();
    addAndMakeVisible (accompanimentBox);

    voicingLabel.setColour (juce::Label::textColourId, colours::textDim);
    voicingLabel.setJustificationType (juce::Justification::centred);
    chordPane.addAndMakeVisible (voicingLabel);
    previousVoicing.setTooltip (loc ("Voicing précédent de l'accord sélectionné (même basse)"));
    nextVoicing.setTooltip (loc ("Voicing suivant de l'accord sélectionné (même basse)"));
    previousVoicing.onClick = [this] { cycleVoicing (-1); };
    nextVoicing.onClick = [this] { cycleVoicing (1); };
    chordPane.addAndMakeVisible (previousVoicing);
    chordPane.addAndMakeVisible (nextVoicing);
    rollDown.setTooltip (loc ("Roulement d'octave : la note la plus haute de l'accord sélectionné descend d'une octave"));
    rollUp.setTooltip (loc ("Roulement d'octave : la note la plus basse de l'accord sélectionné monte d'une octave"));
    rollDown.onClick = [this] { rollSelectedVoicing (-1); };
    rollUp.onClick = [this] { rollSelectedVoicing (1); };
    chordPane.addAndMakeVisible (rollDown);
    chordPane.addAndMakeVisible (rollUp);
    chordTonesButton.setTooltip (loc ("Notes de l'accord sélectionné : ajouter n'importe quel intervalle (7e, 9e, 11e, 13e, altérations…) ou en retirer, avec le "
                                      "rôle de chaque note"));
    chordTonesButton.onClick = [this] { showChordTones(); };
    chordPane.addAndMakeVisible (chordTonesButton);

    gestureBox.addItem (loc ("Comme l'accompagnement"), 1 + static_cast<int> (theory::ChordGesture::together));
    gestureBox.addItem (loc ("Arpégé (égrené)"), 1 + static_cast<int> (theory::ChordGesture::rolled));
    gestureBox.addItem (loc ("Trémolo"), 1 + static_cast<int> (theory::ChordGesture::tremolo));
    gestureBox.setTooltip (loc ("Façon de jouer l'accord sélectionné : égrené de la note la plus grave à la plus aiguë (ligne ondulée sur la partition), ou en "
                                "trémolo, notes graves et aiguës en alternance rapide"));
    gestureBox.onChange = [this]
    {
        const auto* selected = state.getSelectedChord();
        if (selected == nullptr || gestureBox.getSelectedId() == 0)
            return;
        auto chord = *selected;
        chord.gesture = static_cast<theory::ChordGesture> (gestureBox.getSelectedId() - 1);
        if (chord.gesture != selected->gesture)
            state.replaceChord (state.getSelectedChordIndex(), chord);
    };
    chordPane.addAndMakeVisible (gestureBox);

    durationLabel.setText (loc ("Durée"), juce::dontSendNotification);
    durationLabel.setColour (juce::Label::textColourId, colours::textDim);
    durationLabel.setJustificationType (juce::Justification::centredLeft);
    chordPane.addAndMakeVisible (durationLabel);
    fillDurationBox();
    durationBox.setTooltip (loc ("Durée de l'accord sélectionné (touches 1 à 4 : nombre de temps, 8 : deux mesures)"));
    durationBox.onChange = [this]
    {
        if (const int ticks = durationBox.getSelectedId(); ticks > 0)
            setChordTicks (state.getSelectedChordIndex(), ticks);
    };
    chordPane.addAndMakeVisible (durationBox);

    const auto& meters = theory::commonTimeSignatures();
    for (std::size_t i = 0; i < meters.size(); ++i)
        meterBox.addItem (juce::String (meters[i].text()), static_cast<int> (i) + 1);
    meterBox.setTooltip (loc ("Mesure (chiffrage) : 3/4 pour une valse, 6/8 ou 12/8 en mesure composée (temps = noire pointée)... Les accords qui duraient "
                              "une mesure gardent une mesure."));
    meterBox.onChange = [this]
    {
        const auto& all = theory::commonTimeSignatures();
        if (const int i = meterBox.getSelectedId() - 1; juce::isPositiveAndBelow (i, static_cast<int> (all.size())))
            state.setTimeSignature (all[static_cast<std::size_t> (i)]);
    };
    addAndMakeVisible (meterBox);
    updateMeterControls();

    deleteButton.setTooltip (loc ("Supprime l'accord sélectionné (Suppr)"));
    deleteButton.onClick = [this] { deleteChord (state.getSelectedChordIndex()); };
    chordPane.addAndMakeVisible (deleteButton);

    for (auto* label : { &bassLabel, &counterLabel })
    {
        label->setColour (juce::Label::textColourId, colours::textDim);
        label->setJustificationType (juce::Justification::centredLeft);
        linesPane.addAndMakeVisible (*label);
    }
    bassLabel.setText (loc ("Basse"), juce::dontSendNotification);
    counterLabel.setText (loc ("Mélodie"), juce::dontSendNotification);

    for (auto* box : { &bassBox, &counterBox })
    {
        const bool bass = box == &bassBox;
        box->addItem (loc ("Aucune"), kNoLine);
        box->addItem (loc ("Écrite à la main"), kWrittenLine);
        box->addSectionHeading (bass ? loc ("Basse générée") : loc ("Contrechant généré"));
        box->addItem (juce::String::fromUTF8 (bass ? tr ("Générée, 1 note/accord") : tr ("Contrechant, 1 note/accord")), idForRhythm (theory::LineRhythm::perChord));
        box->addItem (bass ? loc ("Générée, blanches") : loc ("Contrechant, blanches"), idForRhythm (theory::LineRhythm::halves));
        box->addItem (bass ? loc ("Walking bass (noires)") : loc ("Contrechant, noires"), idForRhythm (theory::LineRhythm::quarters));
        linesPane.addAndMakeVisible (*box);
    }
    bassBox.setTooltip (loc ("Ligne de basse sous les accords : écrite à la main (clic sur la portée orange), ou générée (garde le renversement des "
                             "voicings, notes de passage, approches chromatiques en noires, pas de quintes ni d'octaves parallèles). Modifier une ligne "
                             "générée la fait passer en « Écrite à la main »."));
    counterBox.setTooltip (loc ("Mélodie au-dessus des accords : écrite à la main (clic sur la portée verte), ou contrechant généré (tierces et septièmes, "
                                "mouvement contraire à la basse, notes de passage et broderies, sensible vers la tonique, septième qui descend). Modifier une "
                                "ligne générée la fait passer en « Écrite à la main »."));

    valueLabel.setText (loc ("Valeur"), juce::dontSendNotification);
    valueLabel.setColour (juce::Label::textColourId, colours::textDim);
    valueLabel.setJustificationType (juce::Justification::centredLeft);
    linesPane.addAndMakeVisible (valueLabel);
    for (const auto& v : kNoteValues)
        valueBox.addItem (loc (v.label), v.ticks);
    valueBox.setSelectedId (WrittenNote::kTicksPerBeat, juce::dontSendNotification);
    valueBox.setTooltip (loc ("Valeur des notes écrites en cliquant sur la portée de la mélodie ou de la basse, et de la note sélectionnée (touches 1 à 4 : "
                              "noire à ronde, 8 : croche, 6 : double croche, « . » : pointée, T : triolet, L : liée à la note suivante). Une note plus "
                              "longue que la fin de l'accord continue sur le suivant, liée."));
    valueBox.onChange = [this]
    {
        score.setGrid (gridForValue (valueBox.getSelectedId()));
        if (selectedLineIndex >= 0)
            setLineNoteLength (selectedLineBass, selectedLineIndex, valueBox.getSelectedId());
    };
    score.setGrid (gridForValue (valueBox.getSelectedId()));
    linesPane.addAndMakeVisible (valueBox);

    harmonizeButton.setTooltip (loc ("Envoie la mélodie à l'onglet Harmonisation pour lui chercher des accords (insérer une harmonisation la ramène ici, avec la "
                                     "mélodie)"));
    harmonizeButton.onClick = [this] { harmonizeMelody(); };
    linesPane.addAndMakeVisible (harmonizeButton);
    bassBox.onChange = [this] { setLineFromBox (false); };
    counterBox.onChange = [this] { setLineFromBox (true); };

    bassAgain.setTooltip (loc ("Une autre ligne de basse"));
    counterAgain.setTooltip (loc ("Un autre contrechant"));
    bassAgain.onClick = [this] { nextLineVariant (false); };
    counterAgain.onClick = [this] { nextLineVariant (true); };
    linesPane.addAndMakeVisible (bassAgain);
    linesPane.addAndMakeVisible (counterAgain);

    score.onChordClicked = [this] (int index)
    {
        highlightedIssue = -1;
        clearLineSelection();
        state.setSelectedChordIndex (index);
        // Hear the chord clicked on the staff (not while the progression plays).
        if (! playing && hostChord < 0 && juce::isPositiveAndBelow (index, static_cast<int> (state.getProgression().size())))
        {
            const auto& notes = state.getProgression()[static_cast<std::size_t> (index)].notes;
            playNotes (*this, state, notes, std::nullopt, 0.75f, 0.0, 2.0, false,
                       centsForNotes (state.getTuning(), intoneChord (state, index), notes));
        }
    };
    score.onChordMenuRequested = [this] (int index) { showChordMenu (index); };
    score.onDeleteRequested = [this] (int index) { deleteChord (index); };
    score.onBeatsRequested = [this] (int index, int beats)
    {
        const auto& meter = state.getTimeSignature();
        setChordTicks (index, beats == 8 ? 2 * meter.barTicks() : beats * meter.beatTicks());
    };
    score.onLineNoteAdded = [this] (bool bass, int chord, int tick, int midi) { addLineNote (bass, chord, tick, midi); };
    score.onLineNoteClicked = [this] (bool bass, int index) { selectLineNote (bass, index, true); };
    score.onLineNotePitch = [this] (bool bass, int index, int midi, bool done)
    {
        if (done)
            setLineNotePitch (bass, index, noteFrom12 (midi));
        else
            playLineNote (noteFrom12 (midi));
    };
    score.onLineMenuRequested = [this] (bool bass, int index, int chord, int tick) { showLineMenu (bass, index, chord, tick); };
    score.onLineNoteKey = [this] (bool bass, int index, const juce::KeyPress& key) { return lineNoteKey (bass, index, key); };
    viewport.setViewedComponent (&score, false);
    viewport.setScrollBarsShown (true, true); // vertical: only when a written line keeps the staves from shrinking
    addAndMakeVisible (viewport);

    gridPanel.onWillPlay = [this] { stopPlayback(); };
    gridPanel.onWillWrite = [this] { stopPlayback(); clearLineSelection(); };
    gridPanel.secondsPerQuarter = [this] { return secondsPerQuarter(); };
    gridPanel.onWritten = [this] (const juce::String& summary) { notice.setText (summary, juce::dontSendNotification); };

    suggestions.onWillPlay = [this] { stopPlayback(); };
    tensionPanel.onWillEdit = [this] { stopPlayback(); };
    addChildComponent (tensionPanel);
    soundBox.onChange = [this]
    {
        // The roughness depends on the instrument heard.
        if (sideMenu.getOpenSection() == nextSection)
            suggestions.refresh();
        if (tensionPanel.isVisible())
            tensionPanel.refresh();
    };

    reharmPanel.onWillPlay = [this] { stopPlayback(); };
    reharmPanel.secondsPerBeat = [this] { return secondsPerQuarter(); };
    reharmPanel.melodyShown = [this] { return state.getCounterLine().enabled && state.getCounterLine().written; };

    negativePanel.onWillPlay = [this] { stopPlayback(); };
    negativePanel.secondsPerBeat = [this] { return secondsPerQuarter(); };

    scalesPanel.onWillPlay = [this] { stopPlayback(); };
    scalesPanel.melodyShown = [this] { return state.getCounterLine().enabled && state.getCounterLine().written; };

    famousPanel.onWillPlay = [this] { stopPlayback(); };
    famousPanel.secondsPerBeat = [this] { return secondsPerQuarter(); };
    famousPanel.onShowChord = [this] (int chord) { bringChordIntoView (chord); };

    libraryPanel.onWillPlay = [this] { stopPlayback(); };
    libraryPanel.onOpened = [this] (const theory::LibraryPiece& piece)
    {
        viewport.setViewPosition (0, 0);
        notice.setText (loc ("« {0} » est ouvert dans une nouvelle section du projet", loc (piece.title)), juce::dontSendNotification);
    };

    polychordPanel.onWillPlay = [this] { stopPlayback(); };
    polychordPanel.melodyShown = [this] { return state.getCounterLine().enabled && state.getCounterLine().written; };
    polychordPanel.onWritten = [this]
    {
        // Show the voicing as written, not re-voiced.
        if (voiceLeadingToggle.getToggleState())
            voiceLeadingToggle.setToggleState (false, juce::sendNotificationSync);
    };

    melodyPanel.onWillPlay = [this] { stopPlayback(); };
    melodyPanel.onWillWrite = [this] { stopPlayback(); clearLineSelection(); };
    melodyPanel.onPlay = [this] (const theory::Motif& notes, bool withChords) { playMotif (notes, withChords); };

    choralPanel.onWillPlay = [this] { stopPlayback(); };
    choralPanel.secondsPerBeat = [this] { return secondsPerQuarter(); };
    choralPanel.melodyNotes = [this] { return melodyOverChords(); };
    choralPanel.onWritten = [this]
    {
        // Show the voicings as written (not re-voiced) and what the check finds in them.
        if (voiceLeadingToggle.getToggleState())
            voiceLeadingToggle.setToggleState (false, juce::sendNotificationSync);
        if (! checkToggle.getToggleState())
            checkToggle.setToggleState (true, juce::sendNotificationSync);
    };

    intonationPanel.onWillPlay = [this] { stopPlayback(); };

    // Motifs: Shift + click selects several notes of a line, the panel varies them.
    score.onLineNoteShiftClicked = [this] (bool bass, int index) { extendLineSelection (bass, index); };
    motifPanel.onPlay = [this] (const theory::Motif& notes, bool withChords) { playMotif (notes, withChords); };
    motifPanel.onInsert = [this] (const theory::Motif& notes, composition::MotifVariationsPanel::Placement placement) { writeVariation (notes, placement); };
    motifPanel.onClose = [this] { clearLineSelection(); };

    buildMenu();

    refreshScore();
    updateVoicingControls();
    updateEditControls();
    updateLineControls();
    updateMenuTitles();
    updateHostSync();
    updateTempoControls();
}

void CompositionWidget::buildMenu()
{
    // Selected chord.
    for (auto* label : { &voicingCaption, &octaveCaption, &gestureCaption })
    {
        label->setColour (juce::Label::textColourId, colours::textDim);
        chordPane.addAndMakeVisible (*label);
    }
    voicingCaption.setText (loc ("Voicing"), juce::dontSendNotification);
    octaveCaption.setText (loc ("Octave"), juce::dontSendNotification);
    gestureCaption.setText (loc ("Jeu"), juce::dontSendNotification);

    constexpr int kRow = 28, kRowGap = 5, kLabel = 74;
    const auto rowsHeight = [] (int rows) { return rows * (kRow + kRowGap) - kRowGap; };
    const auto nextRow = [] (juce::Rectangle<int>& area)
    {
        const auto row = area.removeFromTop (kRow);
        area.removeFromTop (kRowGap);
        return row;
    };
    const auto halves = [] (juce::Rectangle<int> row, juce::Component& left, juce::Component& right)
    {
        const int width = (row.getWidth() - kRowGap) / 2;
        left.setBounds (row.removeFromLeft (width));
        right.setBounds (row.removeFromRight (width));
    };

    chordPane.onLayout = [=, this] (juce::Rectangle<int> area)
    {
        auto row = nextRow (area);
        durationLabel.setBounds (row.removeFromLeft (kLabel));
        durationBox.setBounds (row.reduced (0, 1));
        row = nextRow (area);
        voicingCaption.setBounds (row.removeFromLeft (kLabel));
        previousVoicing.setBounds (row.removeFromLeft (32));
        nextVoicing.setBounds (row.removeFromRight (32));
        voicingLabel.setBounds (row);
        row = nextRow (area);
        octaveCaption.setBounds (row.removeFromLeft (kLabel));
        halves (row, rollDown, rollUp);
        row = nextRow (area);
        gestureCaption.setBounds (row.removeFromLeft (kLabel));
        gestureBox.setBounds (row.reduced (0, 1));
        halves (nextRow (area), chordTonesButton, deleteButton);
    };

    linesPane.onLayout = [=, this] (juce::Rectangle<int> area)
    {
        for (const auto& [label, box, again] : { std::tuple { &counterLabel, &counterBox, &counterAgain },
                                                 std::tuple { &bassLabel, &bassBox, &bassAgain } })
        {
            auto row = nextRow (area);
            label->setBounds (row.removeFromLeft (kLabel - 14));
            again->setBounds (row.removeFromRight (28));
            box->setBounds (row.withTrimmedRight (kRowGap).reduced (0, 1));
        }
        auto row = nextRow (area);
        valueLabel.setBounds (row.removeFromLeft (kLabel - 14));
        valueBox.setBounds (row.reduced (0, 1));
        harmonizeButton.setBounds (nextRow (area));
    };

    viewPane.onLayout = [=, this] (juce::Rectangle<int> area)
    {
        halves (nextRow (area), analysisToggle, tabToggle);
        halves (nextRow (area), voiceLeadingToggle, checkToggle);
        halves (nextRow (area), formToggle, tensionToggle);
        rhythmToggle.setBounds (nextRow (area));
        auto row = nextRow (area);
        reductionLabel.setBounds (row.removeFromLeft (kLabel));
        reductionBox.setBounds (row.reduced (0, 1));
    };

    dragPane.onLayout = [=, this] (juce::Rectangle<int> area)
    {
        halves (nextRow (area), dragAll, dragChords);
        halves (nextRow (area), dragMelody, dragBass);
    };

    const auto addPanel = [this] (Icon icon, const char* name, const char* tooltip, auto& panel)
    {
        panel.onHeightChanged = [this] { sideMenu.contentChanged(); };
        return sideMenu.addSection (icon, juce::String::fromUTF8 (name), juce::String::fromUTF8 (tooltip), panel,
                                [&panel] (int width) { return panel.heightForWidth (width); });
    };

    chordSection = sideMenu.addSection (Icon::chordNotes, loc ("Accord sélectionné"),
                                    loc ("Durée, voicing, octave et notes de l'accord sélectionné sur la portée"),
                                    chordPane, [=] (int) { return rowsHeight (5); });
    motifSection = addPanel (Icon::melody, tr ("Variations du motif"),
                             tr ("Renversement, rétrograde, augmentation, séquences... du motif sélectionné"), motifPanel);
    sideMenu.setSectionVisible (motifSection, false);
    gridSection = addPanel (Icon::chords, tr ("Générer une grille"),
                            tr ("Partir d'une grille d'accords complète dans un style : jazz, pop, modal ou baroque"), gridPanel);
    nextSection = addPanel (Icon::insert, tr ("Prochain accord"),
                            tr ("Suggestions pour l'accord à insérer après l'accord sélectionné"), suggestions);
    famousSection = addPanel (Icon::chords, tr ("Progressions célèbres"),
                              tr ("Anatole, Pachelbel, blues, rhythm changes, cadence andalouse… à écouter et à insérer dans toutes les tonalités, et celles "
                                   "reconnues dans le morceau"), famousPanel);
    librarySection = addPanel (Icon::layers, tr ("Bibliothèque de morceaux"),
                               tr ("Thèmes connus du domaine public et exemples de style, rangés par genre, avec mélodie, accords, basse et rythme : à écouter, "
                                   "à analyser et à modifier"), libraryPanel);
    reharmSection = addPanel (Icon::refresh, tr ("Réharmoniser"),
                              tr ("Réharmoniser l'accord sélectionné : substitution tritonique, ii – V, diminués de passage, emprunts, médiantes, pédales, "
                                   "Coltrane… avec écoute avant / après"), reharmPanel);
    negativeSection = addPanel (Icon::mirror, tr ("Harmonie négative"),
                                tr ("Refléter la progression autour de l'axe tonique – quinte : majeur et mineur s'échangent, G7 → C devient Fm6 → Cm, avec "
                                     "écoute avant / après"), negativePanel);
    scalesSection = addPanel (Icon::scales, tr ("Gammes"),
                              tr ("Quelle gamme jouer sur chaque accord : modes, tensions disponibles et notes à éviter, selon la tonalité locale et la mélodie "
                                   "écrite"), scalesPanel);
    polychordSection = addPanel (Icon::chords, tr ("Polyaccords"),
                                 tr ("Superposer une triade à l'accord sélectionné : structures supérieures (mi sur G7 = G13(b9)) ou polyaccords (F#|C)"), polychordPanel);
    shapesSection = addPanel (Icon::tablature, tr ("Doigtés et tablature"),
                              tr ("Doigtés de l'accord sélectionné à la guitare, à la basse ou au ukulélé : les écouter, en choisir un pour la tablature, et "
                                   "exporter les diagrammes et la tablature (PDF, SVG, PNG, texte)"), shapesPanel);
    sideMenu.addSection (Icon::layers, loc ("Mélodie et basse"),
                     loc ("Lignes au-dessus et au-dessous des accords : écrites à la main ou générées"),
                     linesPane, [=] (int) { return rowsHeight (4); });
    melodySection = addPanel (Icon::melody, tr ("Générer une mélodie"),
                              tr ("Générer une mélodie sur la grille d'accords : contour, densité, sauts, registre, qui suit la courbe de tension, puis "
                                   "l'écrire sur la portée"), melodyPanel);
    choralSection = addPanel (Icon::voiceLeading, tr ("Choral à 4 voix"),
                              tr ("Écrire la progression à quatre voix (soprano, alto, ténor, basse) selon les règles de l'harmonie classique, sans quintes ni "
                                   "octaves parallèles, la mélodie au soprano ou non"), choralPanel);
    intonationSection = addPanel (Icon::sound, tr ("Intonation"),
                                  tr ("Intonation adaptative : chaque accord s'ajuste vers la justesse pure pendant la lecture, à comparer à l'oreille avec le "
                                       "tempérament"), intonationPanel);
    sideMenu.addSection (Icon::analysis, loc ("Affichage et analyses"),
                     loc ("Ce que montre la partition (degrés, tablature...) et les analyses sous la portée"),
                     viewPane, [=] (int) { return rowsHeight (5); });
    sideMenu.addSection (Icon::dragOut, loc ("Glisser vers le DAW"),
                     loc ("Boutons à attraper et à lâcher sur une piste du DAW : tout, ou une seule ligne en MIDI"),
                     dragPane, [=] (int) { return rowsHeight (2); });

    sideMenu.open (nextSection);
    sideMenu.onOpenChanged = [this] { refreshOpenSection(); };
    addAndMakeVisible (sideMenu);
}

void CompositionWidget::updateMenuTitles()
{
    sideMenu.setTitle (intonationSection, state.getIntonation().enabled ? loc ("Intonation : juste") : loc ("Intonation"));
    const auto* chord = state.getSelectedChord();
    if (chord == nullptr)
    {
        sideMenu.setTitle (chordSection, loc ("Accord sélectionné"));
        sideMenu.setTitle (reharmSection, loc ("Réharmoniser"));
        sideMenu.setTitle (scalesSection, loc ("Gammes"));
        sideMenu.setTitle (polychordSection, loc ("Polyaccords"));
        return;
    }
    const auto symbol = juce::String::fromUTF8 ((chord->symbol.empty() ? chord->chord.symbol() : chord->symbol).c_str());
    const auto starts = state.chordStartTicks();
    const int bar = starts[static_cast<std::size_t> (state.getSelectedChordIndex())] / juce::jmax (1, state.getTimeSignature().barTicks()) + 1;
    sideMenu.setTitle (chordSection, loc ("Accord {0}, mesure {1}", symbol, juce::String (bar)));
    sideMenu.setTitle (reharmSection, loc ("Réharmoniser {0}", symbol));
    sideMenu.setTitle (scalesSection, loc ("Gammes sur {0}", symbol));
    sideMenu.setTitle (polychordSection, loc ("Polyaccords sur {0}", symbol.fromLastOccurrenceOf ("|", false, false)));
}

void CompositionWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::hostSyncChanged) != 0)
        updateHostSync();
    if ((changes & AppState::tempoChanged) != 0)
        stopPlayback(); // the notes are scheduled at the old tempo
    if ((changes & (AppState::tempoChanged | AppState::meterChanged | AppState::projectChanged)) != 0)
        updateTempoControls();
    if ((changes & AppState::meterChanged) != 0)
    {
        updateMeterControls();
        stopPlayback();
        refreshScore(); // bar lines and the time signature, even when no chord changed
        if (tensionPanel.isVisible())
            tensionPanel.refresh();
    }
    if ((changes & AppState::notationChanged) != 0 && (changes & ~AppState::notationChanged) == 0)
        refreshScore(); // labels only: keep playing
    if ((changes & AppState::linesChanged) != 0)
    {
        updateLineControls();
        resized(); // the score gets more room while a line is written by hand
    }
    if ((changes & (AppState::progressionChanged | AppState::keyChanged | AppState::tuningChanged)) != 0)
        clearLineSelection(); // note indices may have moved
    if ((changes & (AppState::progressionChanged | AppState::keyChanged | AppState::tuningChanged | AppState::linesChanged)) != 0)
    {
        stopPlayback(); // the scheduled notes no longer match the score
        refreshScore();
    }
    else if ((changes & AppState::shapesChanged) != 0)
        refreshScore();
    if ((changes & AppState::accompanimentChanged) != 0)
    {
        updateAccompanimentBox();
        refreshScore(); // arpeggio signs, tremolos
        if (playing)
        {
            // Heard at once: start again from the chord being played.
            stopPlayback();
            startPlayback();
        }
    }
    if ((changes & AppState::rhythmChanged) != 0)
        refreshScore(); // an "accords" voice of the rhythms replaces the accompaniment
    if ((changes & AppState::formChanged) != 0)
    {
        stopPlayback(); // the repeats changed
        refreshScore();
    }
    if ((changes & AppState::selectionChanged) != 0)
    {
        score.setSelectedIndex (state.getSelectedChordIndex());
        updateIssueMarks();
        formPanel.updateControls();
    }
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::meterChanged)) != 0
        && sideMenu.getOpenSection() == gridSection)
        gridPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::tensionChanged)) != 0
        && sideMenu.getOpenSection() == nextSection)
        suggestions.refresh();
    if (tensionPanel.isVisible()
        && (changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                       | AppState::keyChanged | AppState::notationChanged | AppState::tensionChanged)) != 0)
        tensionPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::linesChanged)) != 0
        && sideMenu.getOpenSection() == reharmSection)
        reharmPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::linesChanged
                    | AppState::formChanged)) != 0
        && sideMenu.getOpenSection() == negativeSection)
        negativePanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::linesChanged
                    | AppState::meterChanged)) != 0
        && sideMenu.getOpenSection() == scalesSection)
        scalesPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::tuningChanged | AppState::keyChanged
                    | AppState::notationChanged | AppState::meterChanged)) != 0
        && sideMenu.getOpenSection() == famousSection)
        famousPanel.refresh();
    if ((changes & AppState::notationChanged) != 0 && sideMenu.getOpenSection() == librarySection)
        libraryPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::shapesChanged)) != 0
        && sideMenu.getOpenSection() == shapesSection)
        shapesPanel.refresh(); // after refreshScore: it shows the shapes of the score
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::notationChanged | AppState::linesChanged)) != 0
        && sideMenu.getOpenSection() == polychordSection)
        polychordPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged
                    | AppState::keyChanged | AppState::linesChanged | AppState::meterChanged | AppState::tensionChanged)) != 0
        && sideMenu.getOpenSection() == melodySection)
        melodyPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::tuningChanged | AppState::keyChanged
                    | AppState::notationChanged | AppState::linesChanged | AppState::meterChanged)) != 0
        && sideMenu.getOpenSection() == choralSection)
        choralPanel.refresh();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged | AppState::formChanged
                    | AppState::notationChanged | AppState::intonationChanged)) != 0
        && sideMenu.getOpenSection() == intonationSection)
        intonationPanel.refresh();
    if ((changes & AppState::intonationChanged) != 0)
    {
        updateMenuTitles();
        // On / off and the amount are heard at once; the other settings give the notes other pitches.
        const auto& now = state.getIntonation();
        if (playing && (now.primeLimit != playedIntonation.primeLimit || now.anchor != playedIntonation.anchor))
        {
            stopPlayback();
            startPlayback();
        }
    }
    if ((changes & AppState::notationChanged) != 0)
        updateMenuTitles();
    if ((changes & (AppState::progressionChanged | AppState::selectionChanged | AppState::tuningChanged | AppState::meterChanged)) != 0)
    {
        updateVoicingControls();
        updateEditControls();
        updateMenuTitles();
    }
}

void CompositionWidget::updateMeterControls()
{
    const auto& meter = state.getTimeSignature();
    const auto& all = theory::commonTimeSignatures();
    const auto it = std::find (all.begin(), all.end(), meter);
    if (it != all.end())
        meterBox.setSelectedId (static_cast<int> (it - all.begin()) + 1, juce::dontSendNotification);
    else
        meterBox.setText (juce::String (meter.text()), juce::dontSendNotification);
    fillDurationBox();
}

void CompositionWidget::fillDurationBox()
{
    durationBox.clear (juce::dontSendNotification);
    for (const auto& [ticks, label] : durationChoices (state.getTimeSignature()))
        durationBox.addItem (label, ticks);
    updateEditControls();
}

int CompositionWidget::gridForValue (int ticks)
{
    // Clicks land on eighths, or on the grid of a shorter value or of a triplet.
    const auto value = theory::noteValueOf (ticks);
    if (value.triplet)
        return ticks;
    return ticks < 6 ? 3 : 6;
}

void CompositionWidget::updateAccompanimentBox()
{
    const auto current = state.getAccompaniment();
    for (std::size_t i = 0; i < std::size (theory::kAccompanimentStyles); ++i)
        if (theory::kAccompanimentStyles[i] == current)
            accompanimentBox.setSelectedItemIndex (static_cast<int> (i), juce::dontSendNotification);
}

void CompositionWidget::updateLineControls()
{
    const auto& b = state.getBassLine();
    const auto& c = state.getCounterLine();
    const auto idOf = [] (const GeneratedLineSettings& l) { return ! l.enabled ? kNoLine : l.written ? kWrittenLine : idForRhythm (l.rhythm); };
    bassBox.setSelectedId (idOf (b), juce::dontSendNotification);
    counterBox.setSelectedId (idOf (c), juce::dontSendNotification);
    bassAgain.setEnabled (b.enabled && ! b.written);
    counterAgain.setEnabled (c.enabled && ! c.written);
    for (auto* button : { &bassAgain, &counterAgain })
    {
        const bool written = (button == &bassAgain ? b : c).written;
        button->setTooltip (written ? loc ("Ligne écrite à la main : choisis une ligne générée dans la liste pour en demander une autre")
                                    : juce::String::fromUTF8 (button == &bassAgain ? tr ("Une autre ligne de basse") : tr ("Un autre contrechant")));
    }
}

void CompositionWidget::setLineFromBox (bool counter)
{
    const int id = (counter ? counterBox : bassBox).getSelectedId();
    auto settings = counter ? state.getCounterLine() : state.getBassLine();
    const bool bass = ! counter;
    settings.enabled = id > kNoLine;
    settings.written = id == kWrittenLine;
    if (settings.enabled && ! settings.written)
        settings.rhythm = rhythmForId (id);

    // Writing by hand starts from the generated line on the staff, if nothing was written yet.
    if (settings.written && state.getWrittenLine (voiceOf (bass)).empty())
    {
        std::vector<WrittenNote> notes;
        for (const auto& n : shownLine (bass))
            notes.push_back (n.note);
        state.setWrittenLine (voiceOf (bass), std::move (notes));
    }
    clearLineSelection();
    counter ? state.setCounterLine (settings) : state.setBassLine (settings);
}

void CompositionWidget::nextLineVariant (bool counter)
{
    auto settings = counter ? state.getCounterLine() : state.getBassLine();
    if (! settings.enabled)
        return;
    ++settings.variant;
    counter ? state.setCounterLine (settings) : state.setBassLine (settings);

    // Hear the new line with its chords.
    if (! playing)
        startPlayback();
}

void CompositionWidget::writeLines()
{
    auto lines = computeShownLines (state);
    bassLine = std::move (lines.bass);
    counterLine = std::move (lines.melody);
    updateMidiDrag();
}

// ---------------------------------------------------------------------------
// Lines written by hand

int CompositionWidget::noteFrom12 (int midi12) const
{
    const int n = state.getDivisions();
    if (n == theory::kDefaultDivisions)
        return midi12;

    // The closest step; among the steps written with the same 12-TET note, one of the key.
    const int octave = static_cast<int> (std::floor (midi12 / 12.0));
    const int closest = octave * n + theory::edo::convert (midi12 - octave * 12, theory::kDefaultDivisions, n);
    for (int d : { 0, -1, 1, -2, 2 })
        if (const int note = closest + d; noteTo12 (note, n) == midi12 && state.getKey().contains (theory::PitchClass::fromNote (note, n)))
            return note;
    return closest;
}

int CompositionWidget::scaleStep (int note, int direction) const
{
    const int n = state.getDivisions();
    for (int candidate = note + direction; std::abs (candidate - note) <= n; candidate += direction)
        if (state.getKey().contains (theory::PitchClass::fromNote (candidate, n)))
            return candidate;
    return note + direction;
}

std::vector<WrittenNote> CompositionWidget::lineForEditing (bool bass) const
{
    std::vector<WrittenNote> notes;
    for (const auto& s : bass ? bassLine : counterLine)
        notes.push_back (s.note);
    return notes;
}

void CompositionWidget::commitLine (bool bass, std::vector<WrittenNote> notes, std::optional<WrittenNote> select)
{
    // Editing a generated line turns it into a written one, starting from its notes.
    state.setWrittenLine (voiceOf (bass), std::move (notes));
    auto settings = bass ? state.getBassLine() : state.getCounterLine();
    if (! settings.enabled || ! settings.written)
    {
        settings.enabled = settings.written = true;
        bass ? state.setBassLine (settings) : state.setCounterLine (settings);
    }

    int index = -1;
    if (select)
    {
        const auto& line = shownLine (bass);
        for (std::size_t i = 0; i < line.size(); ++i)
            if (line[i].note.chordIndex == select->chordIndex && line[i].note.start == select->start)
                index = static_cast<int> (i);
    }
    index >= 0 ? selectLineNote (bass, index, false) : clearLineSelection();
}

WrittenNote CompositionWidget::placeNote (std::vector<WrittenNote>& notes, int note, int chord, int tick, int length) const
{
    // In absolute ticks: a note sounding there is cut, the new note stops where the next one starts
    // (or at the end of the progression) and is cut at every chord change into notes joined by ties.
    const auto starts = chordStartTicks();
    const int from = starts[static_cast<std::size_t> (chord)] + tick;
    int to = juce::jmin (from + length, starts.back());
    for (auto& w : notes)
    {
        const int at = starts[static_cast<std::size_t> (w.chordIndex)] + w.start;
        if (at < from && at + w.length > from)
        {
            w.length = from - at;
            w.tie = false;
        }
        else if (at > from)
            to = juce::jmin (to, at);
    }
    std::erase_if (notes, [&] (const WrittenNote& w) { return starts[static_cast<std::size_t> (w.chordIndex)] + w.start == from; });

    WrittenNote first {};
    for (int t = from, c = chord; t < to; ++c)
    {
        const int pieceEnd = juce::jmin (to, starts[static_cast<std::size_t> (c) + 1]);
        WrittenNote piece { note, c, t - starts[static_cast<std::size_t> (c)], pieceEnd - t, pieceEnd < to };
        if (t == from)
            first = piece;
        notes.push_back (piece);
        t = pieceEnd;
    }
    return first;
}

void CompositionWidget::addLineNote (bool bass, int chord, int tick, int midi12)
{
    const auto& progression = state.getProgression();
    if (! juce::isPositiveAndBelow (chord, static_cast<int> (progression.size())))
        return;

    auto notes = lineForEditing (bass);
    const auto added = placeNote (notes, noteFrom12 (midi12), chord, tick, juce::jmax (1, valueBox.getSelectedId()));
    commitLine (bass, std::move (notes), added);
    state.setSelectedChordIndex (chord);
    playLineNote (added.note);
}

void CompositionWidget::setLineNotePitch (bool bass, int index, int note)
{
    auto notes = lineForEditing (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (notes.size())))
        return;
    auto& w = notes[static_cast<std::size_t> (index)];
    w.note = note;
    const auto selected = w;
    commitLine (bass, std::move (notes), selected);
    playLineNote (note);
}

void CompositionWidget::setLineNoteLength (bool bass, int index, int ticks)
{
    auto notes = lineForEditing (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (notes.size())) || ticks <= 0)
        return;
    const auto w = notes[static_cast<std::size_t> (index)];

    // The whole tied note (this one and the notes tied after it) is written again with its new length:
    // it takes the place of the notes it now covers, over the next chords if needed (tied there).
    int total = w.length;
    auto last = static_cast<std::size_t> (index);
    while (notes[last].tie && last + 1 < notes.size())
        total += notes[++last].length;
    if (total == ticks && last == static_cast<std::size_t> (index))
        return;
    notes.erase (notes.begin() + index, notes.begin() + static_cast<std::ptrdiff_t> (last) + 1);

    const auto starts = chordStartTicks();
    const int from = starts[static_cast<std::size_t> (w.chordIndex)] + w.start;
    std::erase_if (notes, [&] (const WrittenNote& o)
    {
        const int at = starts[static_cast<std::size_t> (o.chordIndex)] + o.start;
        return at > from && at < from + ticks;
    });
    const auto selected = placeNote (notes, w.note, w.chordIndex, w.start, ticks);
    commitLine (bass, std::move (notes), selected);
}

void CompositionWidget::toggleLineTie (bool bass, int index)
{
    auto notes = lineForEditing (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (notes.size())))
        return;
    auto& w = notes[static_cast<std::size_t> (index)];
    const auto starts = chordStartTicks();
    const int end = starts[static_cast<std::size_t> (w.chordIndex)] + w.end();

    if (w.tie)
    {
        w.tie = false;
    }
    else
    {
        // A tie joins two notes of the same pitch: the next one, right after, takes this one's pitch.
        auto* next = static_cast<std::size_t> (index) + 1 < notes.size() ? &notes[static_cast<std::size_t> (index) + 1] : nullptr;
        if (next == nullptr || starts[static_cast<std::size_t> (next->chordIndex)] + next->start != end)
        {
            notice.setText (loc ("Pour lier une note, écris la note suivante juste après elle (ou allonge la note : au-delà de l'accord, elle continue liée "
                                 "sur le suivant)."),
                            juce::dontSendNotification);
            return;
        }
        next->note = w.note;
        w.tie = true;
    }
    const auto selected = w;
    commitLine (bass, std::move (notes), selected);
}

void CompositionWidget::removeLineNote (bool bass, int index)
{
    auto notes = lineForEditing (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (notes.size())))
        return;
    notes.erase (notes.begin() + index);
    commitLine (bass, std::move (notes));

    // Keep a selection to delete several notes in a row.
    const int size = static_cast<int> (shownLine (bass).size());
    if (size > 0)
        selectLineNote (bass, juce::jmin (index, size - 1), false);
}

void CompositionWidget::selectLineNote (bool bass, int index, bool play)
{
    const auto& line = shownLine (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (line.size())))
        return clearLineSelection();

    selectedLineBass = bass;
    selectedLineIndex = index;
    lineAnchor = index;
    score.setSelectedLineNote (bass, index);
    updateValueBox();
    updateMotifPanel();
    const auto& note = line[static_cast<std::size_t> (index)].note;
    if (play)
    {
        state.setSelectedChordIndex (note.chordIndex);
        playLineNote (note.note);
    }
}

void CompositionWidget::clearLineSelection()
{
    selectedLineIndex = -1;
    lineAnchor = -1;
    score.setSelectedLineNote (false, -1);
    updateMotifPanel();
}

// ---------------------------------------------------------------------------
// Motifs: several notes of a line, and their variations

std::pair<int, int> CompositionWidget::selectedLineRange() const
{
    const int size = static_cast<int> ((selectedLineBass ? bassLine : counterLine).size());
    if (! juce::isPositiveAndBelow (selectedLineIndex, size))
        return { -1, -1 };
    const int anchor = juce::isPositiveAndBelow (lineAnchor, size) ? lineAnchor : selectedLineIndex;
    return { juce::jmin (anchor, selectedLineIndex), juce::jmax (anchor, selectedLineIndex) };
}

void CompositionWidget::extendLineSelection (bool bass, int index)
{
    const auto& line = shownLine (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (line.size())))
        return;
    if (selectedLineIndex < 0 || bass != selectedLineBass)
        return selectLineNote (bass, index, true);

    if (lineAnchor < 0)
        lineAnchor = selectedLineIndex;
    selectedLineIndex = index;
    const auto [first, last] = selectedLineRange();
    score.setSelectedLineRange (bass, index, first, last);
    updateValueBox();
    updateMotifPanel();
    playLineNote (line[static_cast<std::size_t> (index)].note.note);
}

std::vector<int> CompositionWidget::chordStartTicks() const
{
    return state.chordStartTicks(); // one more than the chords: the end of the progression
}

theory::Motif CompositionWidget::lineMotif (bool bass, int first, int last) const
{
    const auto& line = bass ? bassLine : counterLine;
    const auto starts = chordStartTicks();
    theory::Motif motif;
    for (int i = juce::jmax (0, first); i <= last && i < static_cast<int> (line.size()); ++i)
    {
        const auto& w = line[static_cast<std::size_t> (i)].note;
        if (juce::isPositiveAndBelow (w.chordIndex, static_cast<int> (starts.size()) - 1))
            motif.push_back ({ w.note, starts[static_cast<std::size_t> (w.chordIndex)] + w.start, w.length });
    }
    return motif;
}

void CompositionWidget::updateMotifPanel()
{
    const auto [first, last] = selectedLineRange();
    const bool show = first >= 0 && last > first;
    if (show)
    {
        const auto motif = lineMotif (selectedLineBass, first, last);
        const int ticksPerBar = state.getTimeSignature().barTicks();
        const int fromBar = motif.front().start / ticksPerBar + 1;
        const int toBar = (motif.back().end() - 1) / ticksPerBar + 1;
        auto where = loc ("{0} notes de la {1}{2}", juce::String (last - first + 1), selectedLineBass ? loc ("basse") : loc ("mélodie"), fromBar == toBar ? loc (", mesure {0}", juce::String (fromBar))
                                       : loc (", mesures {0} à {1}", juce::String (fromBar), juce::String (toBar)));
        motifPanel.setMotif (motif, selectedLineBass, where);
    }
    if (show == motifShown)
        return;
    motifShown = show;
    if (show)
    {
        sectionBeforeMotif = sideMenu.getOpenSection();
        sideMenu.setSectionVisible (motifSection, true);
        sideMenu.open (motifSection);
    }
    else
    {
        // Back to the section left for the motif, unless another one was opened meanwhile.
        const bool wasOpen = sideMenu.getOpenSection() == motifSection;
        sideMenu.setSectionVisible (motifSection, false);
        if (wasOpen)
            sideMenu.open (sectionBeforeMotif);
    }
}

void CompositionWidget::playMotif (const theory::Motif& notes, bool withChords)
{
    if (notes.empty())
        return;
    stopPlayback();
    stopAllNotes (*this);

    const double tick = secondsPerQuarter() / WrittenNote::kTicksPerBeat;
    int origin = notes.front().start, end = notes.front().end();
    for (const auto& n : notes)
    {
        origin = juce::jmin (origin, n.start);
        end = juce::jmax (end, n.end());
    }
    for (const auto& n : notes)
        playNotes (*this, state, { n.note }, std::nullopt, 0.8f, (n.start - origin) * tick, n.length * tick * 0.95);

    if (withChords)
    {
        // The chords sounding under the notes, cut to their span.
        const auto starts = chordStartTicks();
        const auto& progression = state.getProgression();
        for (std::size_t i = 0; i < progression.size(); ++i)
        {
            const int from = juce::jmax (starts[i], origin), to = juce::jmin (starts[i + 1], end);
            if (from < to)
                playNotes (*this, state, progression[i].notes, std::nullopt, 0.5f, (from - origin) * tick, (to - from) * tick * 0.97);
        }
    }
}

void CompositionWidget::writeVariation (const theory::Motif& variation, composition::MotifVariationsPanel::Placement placement)
{
    const auto [first, last] = selectedLineRange();
    if (first < 0 || variation.empty())
        return;
    const bool bass = selectedLineBass;
    const auto motif = lineMotif (bass, first, last);
    if (motif.empty())
        return;

    int motifStart = motif.front().start, motifEnd = motif.front().end();
    for (const auto& n : motif)
    {
        motifStart = juce::jmin (motifStart, n.start);
        motifEnd = juce::jmax (motifEnd, n.end());
    }

    // Right after the motif, or in its place.
    const bool after = placement == composition::MotifVariationsPanel::Placement::after;
    auto placed = variation;
    if (after)
        for (auto& n : placed)
            n.start += motifEnd - motifStart;
    int variationStart = placed.front().start, variationEnd = placed.front().end();
    for (const auto& n : placed)
    {
        variationStart = juce::jmin (variationStart, n.start);
        variationEnd = juce::jmax (variationEnd, n.end());
    }
    const int regionStart = after ? variationStart : motifStart;
    const int regionEnd = after ? variationEnd : juce::jmax (motifEnd, variationEnd);

    // The notes of the line outside that place stay (one sounding into it is cut).
    const auto starts = chordStartTicks();
    const int total = starts.back();
    std::vector<WrittenNote> notes;
    for (auto w : lineForEditing (bass))
    {
        const int at = starts[static_cast<std::size_t> (w.chordIndex)] + w.start;
        if (at >= regionStart && at < regionEnd)
            continue;
        if (at < regionStart && at + w.length > regionStart)
            w.length = regionStart - at;
        notes.push_back (w);
    }

    // The variation, note by note in its chords (a note over a chord change is tied there).
    std::vector<WrittenNote> added;
    int dropped = 0;
    for (const auto& n : placed)
    {
        if (n.start >= total)
        {
            ++dropped;
            continue;
        }
        for (int t = n.start, e = juce::jmin (n.end(), total); t < e;)
        {
            const auto chord = static_cast<int> (std::upper_bound (starts.begin(), starts.end(), t) - starts.begin()) - 1;
            const int pieceEnd = juce::jmin (e, starts[static_cast<std::size_t> (chord) + 1]);
            added.push_back ({ n.note, chord, t - starts[static_cast<std::size_t> (chord)], pieceEnd - t, pieceEnd < e }); // tied over the chord change
            t = pieceEnd;
        }
    }
    if (added.empty())
    {
        notice.setText (loc ("La variation tombe après la fin de la progression : ajoute des accords."), juce::dontSendNotification);
        return;
    }
    notes.insert (notes.end(), added.begin(), added.end());
    commitLine (bass, std::move (notes));

    // Select what was written: it can be varied again.
    const auto& line = shownLine (bass);
    const auto indexOf = [&line] (const WrittenNote& w)
    {
        for (std::size_t i = 0; i < line.size(); ++i)
            if (line[i].note.chordIndex == w.chordIndex && line[i].note.start == w.start)
                return static_cast<int> (i);
        return -1;
    };
    const int newFirst = indexOf (added.front()), newLast = indexOf (added.back());
    if (newFirst >= 0 && newLast >= 0)
    {
        selectedLineBass = bass;
        selectedLineIndex = newLast;
        lineAnchor = newFirst;
        score.setSelectedLineRange (bass, newLast, newFirst, newLast);
        state.setSelectedChordIndex (added.front().chordIndex);
        updateMotifPanel();
    }
    if (dropped > 0)
        notice.setText (loc ("{0}{1} la fin de la progression : ajoute des accords pour les écrire.", juce::String (dropped), i18n::isPlural (dropped) ? loc (" notes de la variation dépassent", dropped) : loc (" note de la variation dépasse")),
                        juce::dontSendNotification);
}

void CompositionWidget::moveSelectedMotif (int direction, const juce::ModifierKeys& mods)
{
    const auto [first, last] = selectedLineRange();
    if (first < 0)
        return;
    const bool bass = selectedLineBass;
    const int index = selectedLineIndex, anchor = lineAnchor;
    const int n = state.getDivisions();

    auto notes = lineForEditing (bass);
    for (int i = first; i <= last && i < static_cast<int> (notes.size()); ++i)
    {
        auto& w = notes[static_cast<std::size_t> (i)];
        if (mods.isCommandDown() || mods.isCtrlDown())
            w.note += direction * n; // an octave
        else if (mods.isShiftDown())
            w.note += direction;     // a step of the tuning
        else
            w.note = theory::motif::transposedDiatonic ({ { w.note, 0, 1 } }, direction, state.getKey()).front().note;
    }
    commitLine (bass, std::move (notes));

    // Only the pitches changed: same notes, same selection.
    selectedLineBass = bass;
    selectedLineIndex = index;
    lineAnchor = anchor;
    score.setSelectedLineRange (bass, index, first, last);
    updateMotifPanel();
    playMotif (motifPanel.getMotif(), false);
}

void CompositionWidget::updateValueBox()
{
    if (selectedLineIndex < 0)
        return;
    const auto& line = shownLine (selectedLineBass);
    if (! juce::isPositiveAndBelow (selectedLineIndex, static_cast<int> (line.size())))
        return;
    const int length = line[static_cast<std::size_t> (selectedLineIndex)].note.length;
    if (valueBox.indexOfItemId (length) >= 0)
        valueBox.setSelectedId (length, juce::dontSendNotification);
}

void CompositionWidget::playLineNote (int note)
{
    if (! playing)
        playNotes (*this, state, { note }, std::nullopt, 0.8f, 0.0, 0.6);
}

bool CompositionWidget::lineNoteKey (bool bass, int index, const juce::KeyPress& key)
{
    const auto& line = shownLine (bass);
    if (! juce::isPositiveAndBelow (index, static_cast<int> (line.size())))
        return false;
    const auto& w = line[static_cast<std::size_t> (index)].note;
    const int n = state.getDivisions();

    // Shift + left / right: extend the selection to a motif.
    if (key.getModifiers().isShiftDown() && (key.isKeyCode (juce::KeyPress::leftKey) || key.isKeyCode (juce::KeyPress::rightKey)))
    {
        extendLineSelection (bass, juce::jlimit (0, static_cast<int> (line.size()) - 1, index + (key.isKeyCode (juce::KeyPress::rightKey) ? 1 : -1)));
        return true;
    }

    // A whole motif selected: the arrows move it, Suppr deletes it.
    if (const auto [first, last] = selectedLineRange(); bass == selectedLineBass && first >= 0 && last > first)
    {
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        {
            auto notes = lineForEditing (bass);
            notes.erase (notes.begin() + first, notes.begin() + juce::jmin (last + 1, static_cast<int> (notes.size())));
            commitLine (bass, std::move (notes));
            if (const int size = static_cast<int> (shownLine (bass).size()); size > 0)
                selectLineNote (bass, juce::jmin (first, size - 1), false);
            return true;
        }
        if (key.isKeyCode (juce::KeyPress::upKey) || key.isKeyCode (juce::KeyPress::downKey))
        {
            moveSelectedMotif (key.isKeyCode (juce::KeyPress::upKey) ? 1 : -1, key.getModifiers());
            return true;
        }
    }

    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        removeLineNote (bass, index);
        return true;
    }
    if (key.isKeyCode (juce::KeyPress::escapeKey))
    {
        clearLineSelection();
        return true;
    }
    if (key.isKeyCode (juce::KeyPress::upKey) || key.isKeyCode (juce::KeyPress::downKey))
    {
        const int direction = key.isKeyCode (juce::KeyPress::upKey) ? 1 : -1;
        const auto mods = key.getModifiers();
        const int note = mods.isCommandDown() || mods.isCtrlDown() ? w.note + direction * n
                       : mods.isShiftDown() ? w.note + direction // one step of the tuning (a semitone in 12-TET)
                                            : scaleStep (w.note, direction);
        setLineNotePitch (bass, index, note);
        return true;
    }
    if (key.isKeyCode (juce::KeyPress::leftKey) || key.isKeyCode (juce::KeyPress::rightKey))
    {
        selectLineNote (bass, juce::jlimit (0, static_cast<int> (line.size()) - 1, index + (key.isKeyCode (juce::KeyPress::rightKey) ? 1 : -1)), true);
        return true;
    }

    const auto c = key.getTextCharacter();
    if (c >= '1' && c <= '4')
    {
        setLineNoteLength (bass, index, static_cast<int> (c - '0') * WrittenNote::kTicksPerBeat);
        return true;
    }
    if (c == '8' || c == '6')
    {
        setLineNoteLength (bass, index, c == '8' ? 6 : 3); // eighth, sixteenth
        return true;
    }
    if (c == '.')
    {
        // Dotted: half as long again (undotted back when it already is).
        const auto value = theory::noteValueOf (w.length);
        const int dotted = value.dots > 0 ? value.base : (value.ticks > 0 && ! value.triplet ? value.ticks * 3 / 2 : w.length);
        setLineNoteLength (bass, index, dotted);
        return true;
    }
    if (c == 't' || c == 'T')
    {
        // Triplet: two thirds of the value (back to the plain value when it already is one).
        const auto value = theory::noteValueOf (w.length);
        const int length = value.triplet ? value.base : (value.ticks > 0 && value.dots == 0 && value.ticks % 3 == 0 ? value.ticks * 2 / 3 : w.length);
        setLineNoteLength (bass, index, length);
        return true;
    }
    if (c == 'l' || c == 'L')
    {
        toggleLineTie (bass, index);
        return true;
    }
    return false;
}

void CompositionWidget::showLineMenu (bool bass, int index, int chord, int tick)
{
    juce::ignoreUnused (chord, tick);
    const auto& line = shownLine (bass);
    juce::PopupMenu menu;

    if (juce::isPositiveAndBelow (index, static_cast<int> (line.size())))
    {
        selectLineNote (bass, index, false);
        const int current = line[static_cast<std::size_t> (index)].note.length;
        menu.addSectionHeader (loc ("Note"));
        for (const auto& v : kNoteValues)
            menu.addItem (loc (v.label), true, v.ticks == current,
                          [this, bass, index, ticks = v.ticks] { setLineNoteLength (bass, index, ticks); });
        menu.addSeparator();
        menu.addItem (loc ("Liée à la note suivante (L)"), true, line[static_cast<std::size_t> (index)].note.tie,
                      [this, bass, index] { toggleLineTie (bass, index); });
        menu.addItem (loc ("Supprimer la note"), [this, bass, index] { removeLineNote (bass, index); });
        menu.addSeparator();
    }

    menu.addSectionHeader (bass ? loc ("Ligne de basse") : loc ("Mélodie"));
    juce::PopupMenu generatedMenu;
    for (const auto rhythm : { theory::LineRhythm::perChord, theory::LineRhythm::halves, theory::LineRhythm::quarters })
        generatedMenu.addItem (juce::String::fromUTF8 (rhythm == theory::LineRhythm::perChord ? tr ("Une note par accord")
                                                       : rhythm == theory::LineRhythm::halves ? tr ("Blanches") : tr ("Noires")),
                               [this, bass, rhythm]
                               {
                                   // Replaces the written notes by a generated line (which can be edited again).
                                   state.setWrittenLine (voiceOf (bass), {});
                                   auto settings = bass ? state.getBassLine() : state.getCounterLine();
                                   settings.enabled = true;
                                   settings.written = false;
                                   settings.rhythm = rhythm;
                                   clearLineSelection();
                                   bass ? state.setBassLine (settings) : state.setCounterLine (settings);
                               });
    menu.addSubMenu (loc ("Remplacer par une ligne générée"), generatedMenu);
    menu.addItem (loc ("Effacer toutes les notes"), ! line.empty(), false, [this, bass]
    {
        clearLineSelection();
        commitLine (bass, {});
    });

    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void CompositionWidget::harmonizeMelody()
{
    const auto& progression = state.getProgression();
    if (counterLine.empty())
        return;

    // Absolute times, in quarter-note beats, from the start of the progression; tied notes as one.
    juce::ignoreUnused (progression);
    std::vector<theory::MelodyNote> melody;
    for (const auto& h : heardNotes (counterLine, chordStartTicks(), [] (const ShownLineNote& s) -> const WrittenNote& { return s.note; }))
        melody.push_back ({ h.note, static_cast<double> (h.start) / WrittenNote::kTicksPerBeat,
                            static_cast<double> (h.length) / WrittenNote::kTicksPerBeat });
    stopPlayback();
    state.setMelody (std::move (melody));

    if (auto* tabs = findParentComponentOfClass<juce::TabbedComponent>())
        tabs->setCurrentTabIndex (findWidget ("harmonization"));
}

void CompositionWidget::refreshOpenSection()
{
    // These panels are not kept up to date while their section is closed.
    const int section = sideMenu.getOpenSection();
    if (section != gridSection)
        gridPanel.stopPreview();
    if (section != librarySection)
        libraryPanel.stopPreview();
    if (section == gridSection)
        gridPanel.refresh();
    else if (section == nextSection)
        suggestions.refresh();
    else if (section == reharmSection)
        reharmPanel.refresh();
    else if (section == negativeSection)
        negativePanel.refresh();
    else if (section == scalesSection)
        scalesPanel.refresh();
    else if (section == shapesSection)
        shapesPanel.refresh();
    else if (section == famousSection)
        famousPanel.refresh();
    else if (section == librarySection)
        libraryPanel.refresh();
    else if (section == polychordSection)
        polychordPanel.refresh();
    else if (section == melodySection)
        melodyPanel.refresh();
    else if (section == choralSection)
        choralPanel.refresh();
    else if (section == intonationSection)
        intonationPanel.refresh();
}

std::vector<std::optional<int>> CompositionWidget::melodyOverChords() const
{
    std::vector<std::optional<int>> notes (state.getProgression().size());
    std::vector<int> firstTick (notes.size(), std::numeric_limits<int>::max());
    if (! state.getCounterLine().enabled)
        return notes;
    for (const auto& shown : counterLine)
    {
        const auto& n = shown.note;
        if (! juce::isPositiveAndBelow (n.chordIndex, static_cast<int> (notes.size())))
            continue;
        const auto k = static_cast<std::size_t> (n.chordIndex);
        if (n.start < firstTick[k])
        {
            firstTick[k] = n.start;
            notes[k] = n.note;
        }
    }
    return notes;
}

void CompositionWidget::updateEditControls()
{
    const auto* chord = state.getSelectedChord();
    deleteButton.setEnabled (chord != nullptr);
    durationBox.setEnabled (chord != nullptr);
    gestureBox.setEnabled (chord != nullptr);
    gestureBox.setSelectedId (chord != nullptr ? 1 + static_cast<int> (chord->gesture) : 0, juce::dontSendNotification);
    durationLabel.setEnabled (chord != nullptr);

    if (chord == nullptr)
    {
        durationBox.setSelectedId (0, juce::dontSendNotification);
    }
    else if (durationBox.indexOfItemId (chord->ticks) >= 0)
    {
        durationBox.setSelectedId (chord->ticks, juce::dontSendNotification);
    }
    else
    {
        const auto& meter = state.getTimeSignature();
        const double beats = static_cast<double> (chord->ticks) / meter.beatTicks();
        durationBox.setText (loc ("{0} temps", juce::String (beats, chord->ticks % meter.beatTicks() == 0 ? 0 : 1).replaceCharacter ('.', i18n::decimalSeparator())), juce::dontSendNotification);
    }
}

void CompositionWidget::setChordTicks (int index, int ticks)
{
    const auto& progression = state.getProgression();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;

    auto chord = progression[static_cast<std::size_t> (index)];
    if (chord.ticks == ticks)
        return;
    chord.ticks = ticks;
    state.replaceChord (index, chord);
}

void CompositionWidget::deleteChord (int index)
{
    const int size = static_cast<int> (state.getProgression().size());
    if (! juce::isPositiveAndBelow (index, size))
        return;

    state.removeChord (index);
    // Keep a selection so that several chords can be deleted in a row.
    if (size > 1)
        state.setSelectedChordIndex (juce::jmin (index, size - 2));
}

void CompositionWidget::showChordMenu (int index)
{
    const auto& progression = state.getProgression();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;

    state.setSelectedChordIndex (index);
    const int current = progression[static_cast<std::size_t> (index)].ticks;
    juce::PopupMenu menu;
    menu.addSectionHeader (loc ("Durée"));
    for (const auto& [ticks, label] : durationChoices (state.getTimeSignature()))
        menu.addItem (label, true, ticks == current, [this, index, t = ticks] { setChordTicks (index, t); });
    menu.addSeparator();
    {
        // Form: start a section on this chord.
        const auto& sections = state.getSections();
        const int section = theory::sectionOf (sections, index);
        const bool startsHere = section >= 0 && sections[static_cast<std::size_t> (section)].first == index;
        juce::PopupMenu labels;
        const auto suggested = theory::suggestSectionLabel (sections, index);
        labels.addItem (loc ("{0} (suivante)", suggested),
                        [this, index, suggested] { startSectionAt (index, suggested); });
        labels.addSeparator();
        for (const auto& label : theory::sectionLabels())
            labels.addItem (juce::String::fromUTF8 (theory::displaySectionLabel (label).c_str()), true,
                            startsHere && sections[static_cast<std::size_t> (section)].label == label,
                            [this, index, label] { startSectionAt (index, label); });
        menu.addSubMenu (startsHere ? loc ("Renommer la section") : loc ("Commencer une section ici"), labels);
        if (startsHere)
            menu.addItem (loc ("Retirer la section"), [this, index]
            {
                auto s = state.getSections();
                std::erase_if (s, [index] (const theory::FormSection& f) { return f.first == index; });
                state.setSections (std::move (s));
            });
    }
    menu.addSeparator();
    menu.addItem (loc ("Supprimer l'accord"), [this, index] { deleteChord (index); });

    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void CompositionWidget::startSectionAt (int chord, const std::string& label)
{
    auto sections = state.getSections();
    std::erase_if (sections, [chord] (const theory::FormSection& f) { return f.first == chord; });
    sections.push_back ({ label, chord, 1 });
    state.setSections (std::move (sections));
    if (! formToggle.getToggleState())
    {
        formToggle.setToggleState (true, juce::dontSendNotification);
        refreshScore();
        resized();
    }
}

void CompositionWidget::updateVoicingControls()
{
    const auto& progression = state.getProgression();
    const int index = state.getSelectedChordIndex();
    const bool hasChord = juce::isPositiveAndBelow (index, static_cast<int> (progression.size()))
                          && ! progression[static_cast<std::size_t> (index)].notes.empty();

    juce::String text;
    bool enabled = false;
    if (hasChord && ! voiceLeadingToggle.getToggleState())
    {
        const auto& chord = progression[static_cast<std::size_t> (index)];
        const auto voicings = voicingsToCycle (chord);
        if (! voicings.empty())
        {
            const int current = theory::closestVoicingIndex (voicings, chord.notes);
            text << (voicings[static_cast<std::size_t> (current)] == chord.notes ? juce::String (current + 1) : juce::String ("-"))
                 << "/" << static_cast<int> (voicings.size());
            enabled = voicings.size() > 1 || voicings.front() != chord.notes;
        }
    }

    voicingLabel.setText (text.isEmpty() ? juce::String::fromUTF8 ("–") : text, juce::dontSendNotification);
    voicingLabel.setTooltip (voiceLeadingToggle.getToggleState()
                                 ? loc ("Désactive « Conduite des voix » pour choisir le voicing de chaque accord")
                                 : (hasChord ? juce::String() : loc ("Sélectionne un accord sur la portée")));
    previousVoicing.setEnabled (enabled);
    nextVoicing.setEnabled (enabled);

    const int n = state.getDivisions();
    const bool canRoll = hasChord && ! voiceLeadingToggle.getToggleState();
    const auto& notes = canRoll ? progression[static_cast<std::size_t> (index)].notes : std::vector<int> {};
    rollDown.setEnabled (canRoll && theory::rollVoicing (notes, -1, n).has_value());
    rollUp.setEnabled (canRoll && theory::rollVoicing (notes, 1, n).has_value());
    chordTonesButton.setEnabled (canRoll);
}

void CompositionWidget::cycleVoicing (int delta)
{
    const auto& progression = state.getProgression();
    const int index = state.getSelectedChordIndex();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;

    auto chord = progression[static_cast<std::size_t> (index)];
    if (chord.notes.empty())
        return;

    const auto voicings = voicingsToCycle (chord);
    if (voicings.empty())
        return;

    const int count = static_cast<int> (voicings.size());
    const int current = theory::closestVoicingIndex (voicings, chord.notes);

    // From a voicing that is not in the list (set elsewhere), the first step lands on the closest one.
    const int next = voicings[static_cast<std::size_t> (current)] == chord.notes ? (current + delta + count) % count : current;

    if (isPolychord (chord))
    {
        // The voicings hold the chord alone: the stacked triad goes, and its name with it (F#|C -> C).
        const auto name = chord.symbol.substr (chord.symbol.rfind ('|') + 1);
        const bool flats = name.starts_with (chord.chord.root().name (true));
        chord.symbol = withSlashBass (chord.chord.symbol (flats), chord, state.getDivisions());
    }
    chord.notes = voicings[static_cast<std::size_t> (next)];
    chord.omitted.clear(); // the voicings take every tone of the chord again
    chord.symbol = withoutNoFifth (chord.symbol);
    state.replaceChord (index, chord);
    playNotes (*this, state, chord.notes, std::nullopt, 0.75f, 0.0, 2.0);
}

void CompositionWidget::rollSelectedVoicing (int direction)
{
    const auto& progression = state.getProgression();
    const int index = state.getSelectedChordIndex();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;

    auto chord = progression[static_cast<std::size_t> (index)];
    const int n = state.getDivisions();
    const auto rolled = theory::rollVoicing (chord.notes, direction, n);
    if (! rolled)
        return;

    // Every note is kept (the 9th of a C6/9 too): only the octave of one note changes.
    chord.notes = *rolled;

    // The bass may have changed: a slash bass in the symbol ("C/E", not the "/9" of "C6/9") follows it.
    chord.symbol = withSlashBass (chord.symbol.empty() ? chord.chord.symbol() : chord.symbol, chord, n);

    state.replaceChord (index, chord);
    playNotes (*this, state, chord.notes, std::nullopt, 0.75f, 0.0, 2.0);
}

void CompositionWidget::showChordTones()
{
    auto panel = std::make_unique<composition::ChordTonesPanel> (state);
    panel->onToneToggled = [this] (int step, bool add) { setSelectedChordTone (step, add); };
    // Inside the editor (a plugin window may not host desktop pop-ups well).
    auto* top = getTopLevelComponent();
    panel->setMaximumHeight (top->getHeight() - 40);
    juce::CallOutBox::launchAsynchronously (std::move (panel), top->getLocalArea (&chordTonesButton, chordTonesButton.getLocalBounds()), top);
}

void CompositionWidget::setSelectedChordTone (int step, bool add)
{
    const auto& progression = state.getProgression();
    const int index = state.getSelectedChordIndex();
    if (! juce::isPositiveAndBelow (index, static_cast<int> (progression.size())))
        return;

    auto chord = progression[static_cast<std::size_t> (index)];
    const int n = state.getDivisions();
    const auto before = chord;
    const auto symbol = chord.symbol.empty() ? chord.chord.symbol() : chord.symbol;
    const theory::EditableChord edited { chord.chord, chord.notes, chord.omitted, symbol.substr (0, slashBassPosition (symbol)) };
    const auto changed = add ? theory::chordWithInterval (edited, step) : theory::chordWithoutInterval (edited, step);
    if (! changed)
        return;

    chord.chord = changed->chord;
    chord.notes = changed->notes;
    chord.omitted = changed->omitted;
    // Taking away (or adding) the lowest note changes the bass: a slash bass follows it.
    chord.symbol = withSlashBass (changed->symbol, chord, n);
    chord.degree = composition::degreeAfterChange (state, before, chord);
    state.replaceChord (index, chord);
    playNotes (*this, state, chord.notes, std::nullopt, 0.75f, 0.0, 2.0);
}

std::optional<double> CompositionWidget::hostTempo() const
{
    if (syncButton.isFollowing())
        if (const auto host = syncButton.getHost(); host.available && host.bpm > 0.0)
            return host.bpm;
    return std::nullopt;
}

double CompositionWidget::tempoBpm() const
{
    // The boxes count the beats of the time signature (dotted quarters in 6/8), the state quarter notes.
    return hostTempo().value_or (state.getTempo()) * WrittenNote::kTicksPerBeat / state.getTimeSignature().beatTicks();
}

void CompositionWidget::updateTempoControls()
{
    // While the piece plays, the tempo of the section heard.
    const bool heard = playing && juce::isPositiveAndBelow (playingIndex, static_cast<int> (playTempos.size()));
    const double tempo = heard ? playTempos[static_cast<std::size_t> (playingIndex)] : state.getTempo();
    tempoSlider.setValue (tempo * WrittenNote::kTicksPerBeat / state.getTimeSignature().beatTicks(), juce::dontSendNotification);
    projectTempoButton.setToggleState (state.followsProjectTempo(), juce::dontSendNotification);
    if (const bool shown = ! state.isInPiece() && ! syncButton.isFollowing(); shown != projectTempoButton.isVisible())
    {
        projectTempoButton.setVisible (shown);
        resized();
    }
}

double CompositionWidget::secondsPerQuarter() const
{
    // To hear a few chords or notes: at the tempo of the selected chord.
    if (const auto host = hostTempo())
        return 60.0 / *host;
    const int selected = state.getSelectedChordIndex();
    return 60.0 / (selected >= 0 ? state.chordTempos()[static_cast<std::size_t> (selected)] : state.getTempo());
}

void CompositionWidget::startPlayback()
{
    const auto& progression = state.getProgression();
    if (progression.empty() || ! SoundSelector::chosenInstrument (*this))
        return;
    if (syncButton.isFollowing() && syncButton.getHost().playing)
        return; // the DAW is playing it

    gridPanel.stopPreview();
    stopAllNotes (*this);

    // The chords in playing order: repeated sections come back.
    const auto order = theory::playOrder (state.getSections(), static_cast<int> (progression.size()));
    const int selected = state.getSelectedChordIndex();
    playStartIndex = 0;
    if (juce::isPositiveAndBelow (selected, static_cast<int> (progression.size())) && selected < static_cast<int> (progression.size()) - 1)
        playStartIndex = static_cast<int> (std::find (order.begin(), order.end(), selected) - order.begin());
    auto performance = performComposition (state, playStartIndex);
    if (const auto host = hostTempo())
        performance.setTempo (*host);

    // Everything is scheduled now, sample-accurately, on the audio thread.
    playEnds.clear();
    playTempos.clear();
    playChords.clear();
    for (const auto& step : performance.steps)
    {
        playChords.push_back (step.chord);
        playEnds.push_back (performance.secondsAt (step.end));
        playTempos.push_back (step.tempo);
    }
    for (const auto& e : performance.events)
    {
        const double start = performance.secondsAt (e.start);
        if (e.drum)
            playDrum (*this, *e.drum, e.velocity, start);
        else
            playNotes (*this, state, e.notes, e.instrument, e.velocity, start, performance.secondsAt (e.start + e.length) - start, e.strumUp, e.cents, e.rollFrom, e.rollCount);
    }

    playing = true;
    playedIntonation = state.getIntonation();
    playingIndex = -1;
    playStartMs = juce::Time::getMillisecondCounterHiRes();
    playButton.setButtonText (loc ("Stop"));
    playButton.setIcon (Icon::stop);
    tempoSlider.setEnabled (false);
    projectTempoButton.setEnabled (false);
    startTimerHz (30);
    timerCallback();
}

juce::File CompositionWidget::suggestedExport (const juce::File& last, const juce::String& extension) const
{
    // Named after the project, and the section when one is open: "Nocturne - Couplet.mid".
    const auto utf8 = [] (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); };
    juce::StringArray names;
    if (const auto name = utf8 (state.getProject().name); name.isNotEmpty())
        names.add (name);
    if (! state.isInPiece())
        names.add (utf8 (theory::displaySectionLabel (state.getSpaceName (state.getCurrentSpace()))));
    const auto fileName = juce::File::createLegalFileName (names.joinIntoString (" - ")).trim();
    if (last != juce::File() && fileName.isEmpty())
        return last;
    const auto folder = last != juce::File() ? last.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    return folder.getChildFile ((fileName.isEmpty() ? loc ("composition") : fileName) + "." + extension);
}

void CompositionWidget::exportMidi()
{
    if (state.getProgression().empty())
    {
        notice.setText (loc ("Rien à exporter : la progression est vide."), juce::dontSendNotification);
        return;
    }

    const auto suggested = suggestedExport (lastExport, "mid");
    exportChooser = std::make_unique<juce::FileChooser> (loc ("Exporter la composition en MIDI"), suggested, "*.mid");
    exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this] (const juce::FileChooser& fc)
    {
        const auto file = midiexport::withMidiExtension (fc.getResult());
        if (file == juce::File() || state.getProgression().empty())
            return;

        auto song = compositionSong (state, hostTempo());
        song.output = midiExportSettings (*this);
        bool approximated = false;
        if (midiexport::write (midiexport::build (song, &approximated), file))
        {
            lastExport = file;
            notice.setText (loc ("Exporté : {0}{1}", file.getFileName(), midiexport::exportRemark (song.output, song.tuning, approximated)),
                            juce::dontSendNotification);
        }
        else
        {
            notice.setText (loc ("Impossible d'écrire {0}", file.getFullPathName()), juce::dontSendNotification);
        }
    });
}

void CompositionWidget::setupMidiDrag()
{
    const std::tuple<MidiDragButton*, CompositionPart, const char*> buttons[] {
        { &midiButton, CompositionPart::all, nullptr },
        { &dragAll, CompositionPart::all, tr ("Glisser vers le DAW toute la composition : une piste MIDI pour les accords, la mélodie, la basse et chaque voix de l'onglet "
                                               "Rythmes envoyée à la composition") },
        { &dragChords, CompositionPart::chords, tr ("Glisser les accords sur une piste, un canal ou le piano roll du DAW") },
        { &dragMelody, CompositionPart::melody, tr ("Glisser la mélodie (écrite ou générée) sur une piste, un canal ou le piano roll du DAW") },
        { &dragBass, CompositionPart::bass, tr ("Glisser la basse (écrite ou générée) sur une piste, un canal ou le piano roll du DAW") },
    };
    for (const auto& [button, part, tip] : buttons)
    {
        button->getContent = [this, part = part]() -> std::optional<MidiDragContent>
        {
            auto song = compositionSong (state, hostTempo(), part);
            if (std::all_of (song.tracks.begin(), song.tracks.end(), [] (const auto& t) { return t.notes.empty(); }))
                return std::nullopt;
            return MidiDragContent { std::move (song), partName (part) };
        };
        button->onMessage = [this] (const juce::String& text) { notice.setText (text, juce::dontSendNotification); };
        if (tip != nullptr)
        {
            button->setTooltip (juce::String::fromUTF8 (tip));
            dragPane.addAndMakeVisible (*button);
        }
    }
}

void CompositionWidget::updateMidiDrag()
{
    const bool any = ! state.getProgression().empty();
    dragAll.setEnabled (any);
    dragChords.setEnabled (any);
    dragMelody.setEnabled (! counterLine.empty());
    dragBass.setEnabled (! bassLine.empty());
}

void CompositionWidget::exportMusicXml()
{
    if (state.getProgression().empty())
    {
        notice.setText (loc ("Rien à exporter : la progression est vide."), juce::dontSendNotification);
        return;
    }

    const auto suggested = suggestedExport (lastMusicXmlExport, "musicxml");
    exportChooser = std::make_unique<juce::FileChooser> (loc ("Exporter la partition en MusicXML"), suggested,
                                                         "*.musicxml;*.xml");
    exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        const auto& progression = state.getProgression();
        if (file == juce::File() || progression.empty())
            return;
        if (! file.hasFileExtension ("musicxml;xml"))
            file = file.withFileExtension ("musicxml");

        notation::MusicXmlScore piece;
        piece.title = file.getFileNameWithoutExtension().toStdString();
        piece.tempoBpm = tempoBpm();
        piece.meter = state.getTimeSignature();
        if (! hostTempo())
        {
            const auto tempos = state.chordTempos();
            const double perBeat = static_cast<double> (WrittenNote::kTicksPerBeat) / piece.meter.beatTicks();
            piece.tempoBpm = tempos.front() * perBeat;
            for (std::size_t i = 1; i < tempos.size(); ++i)
                if (! juce::approximatelyEqual (tempos[i], tempos[i - 1]))
                    piece.tempoChanges.push_back ({ static_cast<int> (i), tempos[i] * perBeat });
        }
        piece.key = theory::SpelledKey::fromScale (state.getKey());
        piece.tuning = state.getTuning();
        piece.sections = state.getSections();
        piece.exactAlter = musicXmlExactPitches;

        for (const auto& pc : progression)
        {
            notation::MusicXmlChord c { pc.chord, pc.notes, {}, pc.degree, pc.ticks, shownGesture (state, pc) };
            // Like the staff: the symbol is rebuilt from the spelling (Db, not C#), unless the stored one
            // says more than the chord's quality (an extended chord, a symbol typed by hand).
            if (const auto written = pc.symbol.substr (0, pc.symbol.find ('/'));
                ! written.empty() && written != pc.chord.symbol (false) && written != pc.chord.symbol (true))
                c.symbol = pc.symbol;
            piece.chords.push_back (std::move (c));
        }

        // The lines as shown on the staves (kept up to date with the progression by refreshScore).
        for (const auto& [from, to] : { std::pair { &counterLine, &piece.melody }, std::pair { &bassLine, &piece.bass } })
            for (const auto& s : *from)
                to->push_back ({ s.note.note, s.note.chordIndex, s.note.start, s.note.length, s.note.tie, s.chordTone });

        notation::MusicXmlInfo info;
        const auto xml = notation::writeMusicXml (piece, &info);
        if (file.replaceWithText (juce::String::fromUTF8 (xml.c_str()), false, false, "\n"))
        {
            lastMusicXmlExport = file;
            auto text = loc ("Exporté : {0} ({1} mesures)", file.getFileName(), juce::String (info.measures));
            if (info.microtonal)
                text << (musicXmlExactPitches ? loc (" · hauteurs exactes en altérations décimales")
                                              : loc (" · notes approchées en 12-TET, écarts en cents sous la mélodie et la basse"));
            notice.setText (text, juce::dontSendNotification);
        }
        else
        {
            notice.setText (loc ("Impossible d'écrire {0}", file.getFullPathName()), juce::dontSendNotification);
        }
    });
}

void CompositionWidget::exportAudio()
{
    if (state.getProgression().empty())
    {
        notice.setText (loc ("Rien à exporter : la progression est vide."), juce::dontSendNotification);
        return;
    }

    const auto suggested = suggestedExport (lastAudioExport, "wav");
    exportChooser = std::make_unique<juce::FileChooser> (loc ("Exporter l'audio de la composition"), suggested, "*.wav");
    exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        auto* processor = findProcessor (*this);
        if (file == juce::File() || processor == nullptr || state.getProgression().empty())
            return;
        if (! file.hasFileExtension ("wav"))
            file = file.withFileExtension ("wav");

        // The whole piece as "Play" performs it (repeats included), at the sample rate of the session.
        // "Muet" only silences the preview: the file then has the piano.
        const double rate = processor->getSpectrumEngine().getInstruments().getSampleRate();
        auto performance = performComposition (state);
        if (const auto host = hostTempo())
            performance.setTempo (*host);
        auto events = toNoteEvents (performance, state.getTuning(), SoundSelector::chosenInstrument (*this).value_or (sound::Instrument::piano), rate);
        sound::applyIntonation (events, state.getIntonation().heardAmount());
        if (audioExporter == nullptr)
        {
            audioExporter = &processor->getAudioExporter();
            audioExporter->addChangeListener (this);
        }
        if (audioExporter->start (std::move (events), rate, file))
            lastAudioExport = file;
        else
            notice.setText (loc ("Un export audio est déjà en cours."), juce::dontSendNotification);
    });
}

void CompositionWidget::changeListenerCallback (juce::ChangeBroadcaster*)
{
    using Status = sound::AudioExporter::Status;
    const auto outcome = audioExporter->getOutcome();
    juce::String text;
    switch (outcome.status)
    {
        case Status::idle:
            return;
        case Status::running:
            text = loc ("Export audio : {0} %", juce::String (juce::roundToInt (outcome.progress * 100.0f)));
            break;
        case Status::cancelled:
            text = loc ("Export audio annulé.");
            break;
        case Status::failed:
            text = loc ("Impossible d'écrire {0}", outcome.file.getFullPathName());
            break;
        case Status::done:
        {
            const int seconds = juce::roundToInt (outcome.seconds);
            text = loc ("Exporté : {0} ({1}:{2})", outcome.file.getFileName(), juce::String (seconds / 60), juce::String (seconds % 60).paddedLeft ('0', 2));
            if (outcome.gain < 0.999f)
                text << loc (" · niveau baissé de {0} dB pour éviter la saturation", juce::String (-juce::Decibels::gainToDecibels (outcome.gain), 1).replaceCharacter ('.', i18n::decimalSeparator()));
            break;
        }
    }
    notice.setText (text, juce::dontSendNotification);
}

void CompositionWidget::showMidiMenu()
{
    using analysis::ChordRhythm;
    juce::PopupMenu rhythm;
    const std::pair<ChordRhythm, const char*> rhythms[] {
        { ChordRhythm::automatic, tr ("Automatique (selon la musique)") },
        { ChordRhythm::bar, tr ("Un accord par mesure") },
        { ChordRhythm::halfBar, tr ("Jusqu'à deux accords par mesure") },
        { ChordRhythm::beat, tr ("Jusqu'à un accord par temps") },
    };
    for (const auto& [r, label] : rhythms)
        rhythm.addItem (juce::String::fromUTF8 (label), true, importRhythm == r, [this, r = r] { importRhythm = r; showMidiMenu(); });

    juce::PopupMenu menu;
    menu.addSectionHeader (loc ("Importer"));
    menu.addItem (loc ("Importer un fichier MIDI…"), [this] { importMidi (true); });
    menu.addItem (loc ("Importer à la suite de la progression…"), ! state.getProgression().empty(),
                  false, [this] { importMidi (false); });
    menu.addSubMenu (loc ("Rythme harmonique de l'import"), rhythm);
    menu.addItem (loc ("Appliquer la tonalité détectée"), true, importApplyKey,
                  [this] { importApplyKey = ! importApplyKey; showMidiMenu(); });
    menu.addSectionHeader (loc ("Exporter"));
    menu.addItem (loc ("Exporter la composition en MIDI…"), ! state.getProgression().empty(), false,
                  [this] { exportMidi(); });
    menu.addItem (loc ("Exporter la partition en MusicXML…"), ! state.getProgression().empty(), false,
                  [this] { exportMusicXml(); });
    menu.addSubMenu (loc ("Exporter les diagrammes et la tablature"), shapesPanel.exportMenu(), ! state.getProgression().empty());
    if (audioExporter != nullptr && audioExporter->isRunning())
        menu.addItem (loc ("Annuler l'export audio en cours"), [this] { audioExporter->cancel(); });
    else
        menu.addItem (loc ("Exporter l'audio en WAV…"), ! state.getProgression().empty(), false,
                      [this] { exportAudio(); });
    if (! state.getTuning().isTwelveTet())
        menu.addItem (loc ("MusicXML : hauteurs exactes (altérations décimales, pas pour MuseScore)"), true,
                      musicXmlExactPitches, [this] { musicXmlExactPitches = ! musicXmlExactPitches; showMidiMenu(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&midiButton));
}

void CompositionWidget::showChordEntry()
{
    if (chordEntryWindow != nullptr)
    {
        chordEntryWindow->toFront (true);
        return;
    }

    auto dialog = std::make_unique<composition::ChordTextDialog> (state, lastChordText, lastChordPlacement);
    dialog->beforeInsert = [this] { stopPlayback(); };
    dialog->onInserted = [this] (const juce::String& text, composition::ChordTextPlacement placement, const juce::String& summary)
    {
        lastChordText = text;
        lastChordPlacement = placement;
        notice.setText (summary, juce::dontSendNotification);
    };

    lastTab.tuning = &score.getStringTuning();
    auto tablature = std::make_unique<composition::TabEntryPane> (state, lastTab, this);
    tablature->beforeInsert = [this] { stopPlayback(); };
    tablature->onInserted = [this] (const composition::TabEntryPane::Session& session, const juce::String& summary)
    {
        lastTab = session;
        shapesPanel.setInstrument (*session.tuning); // the shapes are drawn on the instrument they were written for
        if (! tabToggle.getToggleState())
        {
            tabToggle.setToggleState (true, juce::dontSendNotification);
            score.setShowTablature (true);
            updateScoreSize();
        }
        notice.setText (summary, juce::dontSendNotification);
    };

    auto tabs = std::make_unique<composition::ChordEntryTabs> (std::move (dialog), std::move (tablature), lastEntryWasTab);
    tabs->onTabChanged = [this] (bool tab) { lastEntryWasTab = tab; };
    chordEntryWindow = composition::ChordEntryTabs::launch (*this, std::move (tabs));
}

void CompositionWidget::showModulationDialog()
{
    if (modulationWindow != nullptr)
    {
        modulationWindow->toFront (true);
        return;
    }

    auto dialog = std::make_unique<composition::ModulationDialog> (state, lastModulationTarget, lastModulationPlacement, lastModulationRhythm);
    dialog->beforeInsert = [this] { stopPlayback(); };
    dialog->onInserted = [this] (const theory::Key& target, composition::ChordTextPlacement placement, int rhythm, const juce::String& summary)
    {
        lastModulationTarget = target;
        lastModulationPlacement = placement;
        lastModulationRhythm = rhythm;
        notice.setText (summary, juce::dontSendNotification);
    };
    modulationWindow = composition::ModulationDialog::launch (*this, std::move (dialog));
}

void CompositionWidget::importMidi (bool replace)
{
    const auto start = lastImport != juce::File() ? lastImport : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    importChooser = std::make_unique<juce::FileChooser> (loc ("Importer un fichier MIDI"), start, "*.mid;*.midi;*.kar");
    importChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                [this, replace] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file == juce::File())
            return;
        lastImport = file;
        stopPlayback();

        const auto content = midiimport::read (file, state.getTuning());
        if (content.error.isNotEmpty() || content.notes.empty())
        {
            notice.setText (content.error.isNotEmpty() ? content.error
                                                       : loc ("Aucune note dans {0}", file.getFileName()),
                            juce::dontSendNotification);
            return;
        }

        analysis::ScoreImportOptions options;
        options.beatsPerBar = midiimport::beatsPerBar (content.numerator, content.denominator);
        options.rhythm = importRhythm;
        options.melodyPart = content.melodyPart;
        options.bassPart = content.bassPart;
        const auto analysed = analysis::analyseScore (content.notes, state.getDivisions(), options);

        // A new piece takes the time signature of the file when its bars are whole quarter notes
        // (the analysis counts in quarter notes): 3/4, 6/8, 12/8... but not 7/8.
        const theory::TimeSignature fileMeter { content.numerator, content.denominator };
        if (replace && fileMeter.isValid()
            && midiimport::beatsPerBar (content.numerator, content.denominator) * content.denominator == content.numerator * 4)
            state.setTimeSignature (fileMeter);

        midiimport::ApplyOptions apply;
        apply.replace = replace;
        apply.applyKey = importApplyKey;
        const auto summary = midiimport::apply (state, analysed, apply);
        if (content.tempoBpm > 0.0)
            state.setTempo (content.tempoBpm);

        juce::String text = loc ("{0} : {1} mesures, {2} accords", file.getFileNameWithoutExtension(), juce::String (summary.bars), juce::String (summary.chords));
        if (summary.melodyNotes > 0)
            text << loc (", mélodie");
        if (summary.bassNotes > 0)
            text << loc (", basse");
        if (options.beatsPerBar != 4)
            text << " (" << content.numerator << "/" << content.denominator << ")";
        if (content.approximated)
            text << loc (" · notes arrondies au tempérament");
        if (const auto famous = composition::famousSummary (composition::famousIn (state)); famous.isNotEmpty())
            text << loc (" · reconnu : {0}", famous);
        notice.setText (text, juce::dontSendNotification);
    });
}

void CompositionWidget::stopPlayback()
{
    if (! playing)
        return;
    playbackEnded();
    stopAllNotes (*this);
}

void CompositionWidget::playbackEnded()
{
    playing = false;
    if (! syncButton.isFollowing())
        stopTimer();
    playButton.setButtonText (loc ("Play"));
    playButton.setIcon (Icon::play);
    tempoSlider.setEnabled (true);
    projectTempoButton.setEnabled (true);
    updateTempoControls();
}

void CompositionWidget::updateHostSync()
{
    const bool following = syncButton.isFollowing();
    loopToggle.setToggleState (state.getHostSync().loop, juce::dontSendNotification);
    tempoSlider.setVisible (! following);
    hostTempoLabel.setVisible (following);
    updateTempoControls();
    if (following)
    {
        startTimerHz (30);
        followHost();
    }
    else
    {
        if (! playing)
            stopTimer();
        hostChord = -1;
        playButton.setEnabled (true);
    }
    resized();
}

void CompositionWidget::followHost()
{
    const auto host = syncButton.getHost();
    hostTempoLabel.setText (syncButton.getTempoText(), juce::dontSendNotification);
    playButton.setEnabled (! host.playing);
    if (! host.playing)
    {
        hostChord = -1;
        return;
    }
    if (playing)
        playbackEnded(); // the DAW took over (the notes are already cut on the audio thread)

    auto* processor = findProcessor (*this);
    const int chord = processor != nullptr ? processor->getHostPlayback().getPlayingChord() : -1;
    if (chord != hostChord)
    {
        hostChord = chord;
        if (chord >= 0)
            state.setSelectedChordIndex (chord); // the other widgets follow along
    }
}

void CompositionWidget::timerCallback()
{
    if (syncButton.isFollowing())
        followHost();
    if (! playing)
        return;

    const double elapsed = (juce::Time::getMillisecondCounterHiRes() - playStartMs) / 1000.0;
    const auto step = static_cast<int> (std::upper_bound (playEnds.begin(), playEnds.end(), elapsed) - playEnds.begin());

    if (step >= static_cast<int> (playEnds.size()))
    {
        const bool again = loopToggle.getToggleState();
        playbackEnded(); // the last chord rings
        if (again)
        {
            state.setSelectedChordIndex (-1); // loop from the start
            startPlayback();
        }
        return;
    }

    if (step != playingIndex)
    {
        playingIndex = step;
        updateTempoControls();
        state.setSelectedChordIndex (playChords[static_cast<std::size_t> (step)]); // the other widgets follow along
    }
}

void CompositionWidget::refreshScore()
{
    // Rebuilding resizes the score (and briefly shrinks it in updateScoreSize), which
    // would pull the horizontal scroll bar back, e.g. when changing a voicing: keep it.
    const auto viewPosition = viewport.getViewPosition();
    const int n = state.getDivisions();

    composition::ScoreInput in;
    in.divisions = n;
    in.shapesFollowNotes = state.getShapesFollowNotes();
    in.approximated = n != theory::kDefaultDivisions;
    in.key = theory::SpelledKey::fromScale (state.getKey());
    in.meter = state.getTimeSignature();
    in.playedRhythm = rhythmToggle.getToggleState();

    for (const auto& pc : state.getProgression())
    {
        composition::ScoreChord c { theory::Chord (pc.chord.root().convertedTo (theory::kDefaultDivisions), pc.chord.quality()), {}, 0, {}, 0, {}, {}, {}, {} };

        for (const int note : pc.notes)
            c.notes.push_back (noteTo12 (note, n));
        c.inversion = inversionOf (pc.chord, pc.notes, n);
        c.roman = pc.degree;
        c.ticks = pc.ticks;
        // The chord symbol is recomputed from the spelling so it matches the staff (Db, not C#),
        // unless the stored symbol says more than the chord's quality: an extended chord
        // ("Dm9") or a symbol typed by hand ("Bb7sus4", "C6/9", "GbM7"), shown as written.
        if (const auto written = pc.symbol.substr (0, pc.symbol.find ('/'));
            ! written.empty() && written != pc.chord.symbol (false) && written != pc.chord.symbol (true))
            c.symbol = pc.symbol;

        // Tablature in the real tuning: N-TET frets, with the notes the voicing adds to the chord (9th, 11th...).
        c.fretting = instrument::frettingRequest (pc.chord, pc.notes, pc.omitted, pc.frets);
        c.voicing = pc.notes;

        c.gesture = shownGesture (state, pc);
        c.strokes = shownStrokes (state, pc);
        for (auto& s : c.strokes)
            for (int& note : s.notes)
                note = noteTo12 (note, n);

        in.chords.push_back (std::move (c));
    }

    const bool needsFunctions = analysisToggle.getToggleState() || formToggle.getToggleState();
    const auto functions = needsFunctions && ! state.getProgression().empty() ? functionalAnalysis() : theory::FunctionalAnalysis {};
    if (analysisToggle.getToggleState())
        applyAnalysis (in, functions);
    applyForm (in, functions);
    writeLines();
    for (const auto& [from, to] : { std::pair { &bassLine, &in.bassLine }, std::pair { &counterLine, &in.counterLine } })
        for (const auto& s : *from)
            to->push_back ({ noteTo12 (s.note.note, n), s.note.chordIndex, s.note.start, s.note.length, s.chordTone, s.note.tie });
    in.bassLineStaff = state.getBassLine().enabled && state.getBassLine().written;
    in.counterStaff = state.getCounterLine().enabled && state.getCounterLine().written;
    harmonizeButton.setEnabled (! counterLine.empty());

    notice.setText (in.approximated ? loc ("Portée approchée en 12-TET · tablature en {0}-TET", juce::String (n))
                                    : juce::String(),
                    juce::dontSendNotification);

    score.setInput (in);
    score.setSelectedIndex (state.getSelectedChordIndex());
    if (! juce::isPositiveAndBelow (selectedLineIndex, static_cast<int> (shownLine (selectedLineBass).size())))
        clearLineSelection();
    const auto [rangeFirst, rangeLast] = selectedLineRange();
    score.setSelectedLineRange (selectedLineBass, selectedLineIndex, rangeFirst, rangeLast);
    updateVoiceLeadingCheck();
    updateReduction();
    if (voiceLeadingPanel.isVisible() != (checkToggle.getToggleState() && ! state.getProgression().empty())
        || schenkerPanel.isVisible() != showsReduction()
        || formPanel.isVisible() != (formToggle.getToggleState() && ! state.getProgression().empty()))
        resized(); // a panel appears / disappears
    updateScoreSize();
    viewport.setViewPosition (viewPosition);
    repaint();
}

theory::FunctionalAnalysis CompositionWidget::functionalAnalysis() const
{
    const int n = state.getDivisions();
    std::vector<theory::AnalysisChord> chords;
    for (const auto& pc : state.getProgression())
    {
        std::optional<theory::PitchClass> bass;
        if (! pc.notes.empty())
            bass = theory::PitchClass::fromNote (pc.notes.front(), n);
        chords.push_back ({ pc.chord, bass });
    }
    return theory::analyseFunctions (chords, TonalMapWidget::keyFromScale (state.getKey()));
}

void CompositionWidget::applyForm (composition::ScoreInput& in, const theory::FunctionalAnalysis& functions)
{
    const auto& progression = state.getProgression();
    const auto& sections = state.getSections();
    const int numChords = static_cast<int> (progression.size());

    // Section marks and repeat signs: always (they are part of the score).
    for (std::size_t i = 0; i < sections.size(); ++i)
        in.sections.push_back ({ sections[i].first, theory::sectionLast (sections, i, numChords), theory::displaySectionLabel (sections[i].label), sections[i].repeats,
                                 composition::sectionColour (sections[i].label).getARGB() });

    if (! formToggle.getToggleState() || numChords == 0 || functions.chords.size() != progression.size())
        return;

    std::vector<theory::Chord> chords;
    std::vector<int> ticks;
    for (const auto& pc : progression)
    {
        chords.push_back (pc.chord);
        ticks.push_back (pc.ticks);
    }
    // Durations in ticks, so that bars of any time signature (3/4, 6/8, 7/8...) are counted right.
    auto form = theory::analyseForm (chords, ticks, functions, sections, state.getPhraseBars(), state.getTimeSignature().barTicks());

    // Phrases: "4 mes. · demi-cadence".
    for (const auto& section : form.sections)
        for (const auto& p : section.phrases)
        {
            const auto halves = static_cast<int> (std::lround (p.bars * 2.0));
            auto label = loc ("{0}{1} mes. · {2}", juce::String (halves / 2), halves % 2 != 0 ? std::string (1, i18n::decimalSeparator()) + "5" : std::string(), p.cadence ? juce::String::fromUTF8 (theory::cadenceName (*p.cadence)) : loc ("ouverte"));
            if (! p.role.empty())
                label = juce::String::fromUTF8 (p.role.c_str()) + juce::String::fromUTF8 (" \xc2\xb7 ") + label;
            in.phrases.push_back ({ p.first, p.last, label.toStdString(), p.regular });
        }
    formPanel.setAnalysis (std::move (form));
}

void CompositionWidget::applyAnalysis (composition::ScoreInput& in, const theory::FunctionalAnalysis& analysis) const
{
    const auto home = TonalMapWidget::keyFromScale (state.getKey());
    if (analysis.chords.size() != in.chords.size())
        return;

    const auto utf8 = [] (const juce::String& s) { return s.toStdString(); };
    in.analysis = true;

    for (std::size_t i = 0; i < analysis.chords.size(); ++i)
    {
        const auto& f = analysis.chords[i];
        auto& c = in.chords[i];

        c.roman = f.numeral;
        c.romanColour = (f.explained ? functionColour (f.function()) : colours::textDim).getARGB();

        std::vector<std::string> notes;
        // A key change (and the key itself when the piece does not start in the chosen key).
        const auto& region = analysis.regions[static_cast<std::size_t> (f.region)];
        if (region.first == static_cast<int> (i) && (f.region > 0 || region.key != home))
            notes.push_back (utf8 (keyDisplayName (region.key)));

        if (f.pivot)
        {
            c.roman = f.pivot->inSource.numeral() + " \xE2\x86\x92 " + f.pivot->inTarget.numeral();
            notes.push_back (tr ("pivot"));
        }

        for (const auto& cadence : analysis.cadences)
            if (cadence.index == static_cast<int> (i))
                notes.push_back (theory::cadenceName (cadence.kind));

        std::string joined;
        for (const auto& note : notes)
            joined += (joined.empty() ? "" : " \xC2\xB7 ") + note;
        c.analysisNote = joined;
    }

    for (const auto& tf : analysis.twoFives)
        in.brackets.push_back ({ tf.first, tf.last, tf.label });
}

void CompositionWidget::updateVoiceLeadingCheck()
{
    using NoteRef = composition::ScoreComponent::NoteRef;
    voiceLeadingIssues.clear();
    issuePlaces.clear();
    highlightedIssue = -1;
    const auto& progression = state.getProgression();
    std::vector<juce::String> locations;

    if (checkToggle.getToggleState() && ! progression.empty())
    {
        // The chords as written on the staff.
        int divisions = state.getDivisions();
        std::vector<std::vector<int>> chordNotes;
        std::vector<theory::Chord> chordOf;
        const bool voiced = voiceLeadingToggle.getToggleState();
        if (voiced)
        {
            // Check what the staff shows: the voicer's notes, in 12-TET.
            divisions = theory::kDefaultDivisions;
            const auto written = score.writtenNotes();
            for (std::size_t i = 0; i < written.size() && i < progression.size(); ++i)
            {
                chordNotes.push_back (written[i]);
                chordOf.push_back (theory::Chord (progression[i].chord.root().convertedTo (divisions), progression[i].chord.quality()));
            }
        }
        else
        {
            // The progression's own voicings, in the real tuning (a 19-TET fifth is 11 steps).
            for (const auto& pc : progression)
            {
                chordNotes.push_back (pc.notes);
                chordOf.push_back (pc.chord);
            }
        }
        const auto lineNote = [&] (int note) { return voiced ? noteTo12 (note, state.getDivisions()) : note; };

        // One vertical at the start of each chord and wherever a note of the melody or of the bass
        // line starts: the chord, under the melody and over the bass line sounding then.
        struct Vertical
        {
            int chord = 0, tick = 0;
            std::vector<std::pair<int, NoteRef>> notes; // ascending
        };
        std::vector<Vertical> verticals;
        for (std::size_t i = 0; i < chordNotes.size(); ++i)
        {
            std::vector<int> ticks { 0 };
            for (const auto* line : { &bassLine, &counterLine })
                for (const auto& s : *line)
                    if (s.note.chordIndex == static_cast<int> (i))
                        ticks.push_back (s.note.start);
            std::sort (ticks.begin(), ticks.end());
            ticks.erase (std::unique (ticks.begin(), ticks.end()), ticks.end());

            auto sorted = chordNotes[i];
            std::sort (sorted.begin(), sorted.end());
            for (const int tick : ticks)
            {
                Vertical v { static_cast<int> (i), tick, {} };
                for (std::size_t k = 0; k < sorted.size(); ++k)
                    v.notes.push_back ({ sorted[k], NoteRef { NoteRef::Part::chord, static_cast<int> (i), static_cast<int> (k) } });
                for (const bool bass : { true, false })
                {
                    const auto& line = bass ? bassLine : counterLine;
                    for (std::size_t k = 0; k < line.size(); ++k)
                        if (const auto& w = line[k].note; w.chordIndex == static_cast<int> (i) && w.start <= tick && w.end() > tick)
                            v.notes.push_back ({ lineNote (w.note), NoteRef { bass ? NoteRef::Part::bassLine : NoteRef::Part::melody, static_cast<int> (i), static_cast<int> (k) } });
                }
                std::stable_sort (v.notes.begin(), v.notes.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
                verticals.push_back (std::move (v));
            }
        }

        std::vector<theory::VoicedChord> chords;
        for (const auto& v : verticals)
        {
            theory::VoicedChord c;
            for (const auto& [note, ref] : v.notes)
                c.notes.push_back (note);
            c.chord = chordOf[static_cast<std::size_t> (v.chord)];
            chords.push_back (std::move (c));
        }

        const auto sameRef = [] (const NoteRef& a, const NoteRef& b) { return a.part == b.part && a.chord == b.chord && a.index == b.index; };
        std::vector<std::pair<theory::VoiceLeadingRule, std::vector<NoteRef>>> seen;
        for (auto issue : theory::checkVoiceLeading (chords, divisions, state.getKey()))
        {
            if (! juce::isPositiveAndBelow (issue.chord, static_cast<int> (verticals.size())))
                continue;
            const auto& a = verticals[static_cast<std::size_t> (issue.chord)];
            const bool transition = issue.transition && issue.chord + 1 < static_cast<int> (verticals.size());
            const auto* b = transition ? &verticals[static_cast<std::size_t> (issue.chord + 1)] : nullptr;

            // Inside one chord, the chord does not resolve yet: its leading tone and seventh are free.
            if (b != nullptr && b->chord == a.chord
                && (issue.rule == theory::VoiceLeadingRule::unresolvedLeadingTone || issue.rule == theory::VoiceLeadingRule::unresolvedSeventh))
                continue;

            IssuePlace place;
            place.firstChord = a.chord;
            place.lastChord = b != nullptr ? b->chord : a.chord;
            std::vector<NoteRef> involved;
            for (const int voice : issue.voices)
            {
                if (! juce::isPositiveAndBelow (voice, static_cast<int> (a.notes.size())))
                    continue;
                std::vector<NoteRef> path { a.notes[static_cast<std::size_t> (voice)].second };
                if (b != nullptr && ! b->notes.empty())
                {
                    // Same voice in the next vertical; the outer voices when the counts differ.
                    const int top = static_cast<int> (a.notes.size()) - 1;
                    const int other = a.notes.size() == b->notes.size() ? voice
                                    : voice == top ? static_cast<int> (b->notes.size()) - 1
                                    : voice == 0 ? 0 : -1;
                    if (juce::isPositiveAndBelow (other, static_cast<int> (b->notes.size())))
                        path.push_back (b->notes[static_cast<std::size_t> (other)].second);
                }
                involved.insert (involved.end(), path.begin(), path.end());
                place.voices.push_back (std::move (path));
            }

            // Notes held over several verticals would report the same problem again.
            const bool repeated = std::any_of (seen.begin(), seen.end(), [&] (const auto& s)
            {
                return s.first == issue.rule && s.second.size() == involved.size()
                    && std::equal (involved.begin(), involved.end(), s.second.begin(), sameRef);
            });
            if (repeated)
                continue;
            seen.push_back ({ issue.rule, involved });

            // Where: the chord numbers, with the beats when the issue is inside a chord.
            juce::String location;
            const bool onChords = a.tick == 0 && (b == nullptr || (b->tick == 0 && b->chord == a.chord + 1));
            if (! onChords)
            {
                location = loc ("Accord {0}, {1}", juce::String (a.chord + 1), beatName (a.tick, state.getTimeSignature()));
                if (b != nullptr)
                    location << juce::String::fromUTF8 (" \xe2\x86\x92 ")
                             << (b->chord == a.chord ? beatName (b->tick, state.getTimeSignature())
                                                     : loc ("accord {0}{1}", juce::String (b->chord + 1), b->tick > 0 ? ", " + beatName (b->tick, state.getTimeSignature()) : juce::String()));
            }

            issue.chord = a.chord; // clicking the issue selects its chord
            issue.transition = b != nullptr && b->chord != a.chord;
            voiceLeadingIssues.push_back (std::move (issue));
            issuePlaces.push_back (std::move (place));
            locations.push_back (location);
        }
    }

    voiceLeadingPanel.setIssues (voiceLeadingIssues, static_cast<int> (progression.size()), std::move (locations));
    updateIssueMarks();
}

void CompositionWidget::updateIssueMarks()
{
    const int selected = state.getSelectedChordIndex();
    std::vector<composition::ScoreComponent::IssueMark> marks;
    for (std::size_t i = 0; i < voiceLeadingIssues.size() && i < issuePlaces.size(); ++i)
    {
        const auto& issue = voiceLeadingIssues[i];
        const auto& place = issuePlaces[i];
        const bool emphasised = highlightedIssue >= 0
                                    ? static_cast<int> (i) == highlightedIssue
                                    : (selected >= place.firstChord && selected <= place.lastChord);
        marks.push_back ({ place.voices, composition::voiceLeadingColours::of (issue.severity), emphasised });
    }
    score.setIssueMarks (std::move (marks));
    voiceLeadingPanel.setHighlightedIssue (highlightedIssue);
}

// ---------------------------------------------------------------------------
// Schenkerian reduction

bool CompositionWidget::showsReduction() const
{
    return reductionBox.getSelectedId() > 1 && ! state.getProgression().empty();
}

void CompositionWidget::updateReduction()
{
    using NoteRef = composition::ScoreComponent::NoteRef;
    using Entry = composition::SchenkerPanel::Entry;

    if (! showsReduction())
    {
        score.setReduction (std::nullopt);
        return;
    }

    const auto& progression = state.getProgression();
    const int n = state.getDivisions();

    // Without a melody, the top voice of the chords as written on the staff (the voicer's
    // notes, in 12-TET, with "Conduite des voix"; else the progression's, in the real tuning).
    const bool melody = ! counterLine.empty();
    const bool voiced = ! melody && voiceLeadingToggle.getToggleState();
    const int divisions = voiced ? theory::kDefaultDivisions : n;
    const auto& key = state.getKey();
    const theory::Scale scale (key.tonic().convertedTo (divisions), key.type());

    std::vector<theory::ReductionChord> chords;
    std::vector<double> chordStart;
    double t = 0.0;
    for (const auto& pc : progression)
    {
        const theory::Chord chord (pc.chord.root().convertedTo (divisions), pc.chord.quality());
        std::optional<int> bass;
        if (! pc.notes.empty())
            bass = voiced ? noteTo12 (pc.notes.front(), n) : pc.notes.front();
        chords.push_back ({ chord, bass, t, pc.beats() });
        chordStart.push_back (t);
        t += pc.beats();
    }

    constexpr double tpb = WrittenNote::kTicksPerBeat;
    std::vector<theory::ReductionNote> notes;
    std::vector<NoteRef> refs;
    if (melody)
    {
        std::vector<std::size_t> order (counterLine.size());
        for (std::size_t k = 0; k < order.size(); ++k)
            order[k] = k;
        const auto startOf = [&] (std::size_t k)
        {
            const auto& w = counterLine[k].note;
            return chordStart[static_cast<std::size_t> (w.chordIndex)] + w.start / tpb;
        };
        std::stable_sort (order.begin(), order.end(), [&] (auto a, auto b) { return startOf (a) < startOf (b); });
        for (const auto k : order)
        {
            const auto& w = counterLine[k].note;
            notes.push_back ({ w.note, startOf (k), w.length / tpb, w.chordIndex });
            refs.push_back ({ NoteRef::Part::melody, w.chordIndex, static_cast<int> (k) });
        }
    }
    else
    {
        const auto written = voiced ? score.writtenNotes() : std::vector<std::vector<int>> {};
        for (std::size_t i = 0; i < progression.size(); ++i)
        {
            const auto& voicing = voiced ? (i < written.size() ? written[i] : std::vector<int> {}) : progression[i].notes;
            if (voicing.empty())
                continue;
            const int top = *std::max_element (voicing.begin(), voicing.end());
            notes.push_back ({ top, chordStart[i], progression[i].beats(), static_cast<int> (i) });
            refs.push_back ({ NoteRef::Part::chord, static_cast<int> (i), static_cast<int> (voicing.size()) - 1 });
        }
    }

    std::vector<theory::ReductionNote> bass;
    for (const auto& b : bassLine)
        bass.push_back ({ b.note.note, chordStart[static_cast<std::size_t> (b.note.chordIndex)] + b.note.start / tpb, b.note.length / tpb, b.note.chordIndex });

    const auto analysis = theory::analyseSchenker (notes, chords, scale, bass);

    // -- On the score ---------------------------------------------------------
    composition::ScoreComponent::Reduction r;
    r.shownLevel = 4 - reductionBox.getSelectedId(); // premier plan 2, plan moyen 1, arrière-plan 0
    for (std::size_t i = 0; i < analysis.notes.size(); ++i)
    {
        const auto& a = analysis.notes[i];
        r.notes.push_back ({ refs[i], static_cast<int> (a.level),
                             a.level == theory::ReductionLevel::foreground ? juce::String::fromUTF8 (theory::noteRoleAbbreviation (a.role)) : juce::String() });
    }
    if (analysis.urlinie)
    {
        for (const int i : analysis.urlinie->notes)
        {
            r.upperBeam.push_back (refs[static_cast<std::size_t> (i)]);
            r.upperLabels.push_back (juce::String (analysis.notes[static_cast<std::size_t> (i)].urlinieDegree));
        }
        r.interrupted = analysis.urlinie->interrupted;
    }
    const auto& b = analysis.bass;
    const int bassChords[] { b.openingTonic, b.dominant, b.closingTonic };
    const char* bassNames[] { "I", "V", "I" };
    for (std::size_t k = 0; k < 3; ++k)
    {
        const int c = bassChords[k];
        if (c < 0)
            continue;
        const int lineNote = k < analysis.bassNotes.size() ? analysis.bassNotes[k] : -1;
        r.lowerBeam.push_back (lineNote >= 0 ? NoteRef { NoteRef::Part::bassLine, c, lineNote } : NoteRef { NoteRef::Part::chord, c, 0 });
        r.lowerLabels.push_back (bassNames[k]);
    }
    // The bass line: the Bassbrechung in the background, the other chord tones in the middleground.
    for (std::size_t k = 0; k < bassLine.size(); ++k)
    {
        const bool ursatz = std::find (analysis.bassNotes.begin(), analysis.bassNotes.end(), static_cast<int> (k)) != analysis.bassNotes.end();
        r.notes.push_back ({ { NoteRef::Part::bassLine, bassLine[k].note.chordIndex, static_cast<int> (k) },
                             ursatz ? 0 : bassLine[k].chordTone ? 1 : 2, {} });
    }
    for (const auto& p : analysis.progressions)
        if (r.shownLevel >= 1)
            r.arcs.push_back ({ refs[static_cast<std::size_t> (p.notes.front())], refs[static_cast<std::size_t> (p.notes.back())],
                                juce::String::fromUTF8 (theory::linearProgressionName (p.span)) });
    if (! analysis.ascent.empty() && analysis.urlinie && r.shownLevel >= 1)
        r.arcs.push_back ({ refs[static_cast<std::size_t> (analysis.ascent.front())], refs[static_cast<std::size_t> (analysis.urlinie->notes.front())], loc ("Anstieg") });
    score.setReduction (std::move (r));

    // -- In the panel ---------------------------------------------------------
    const auto spelled = theory::SpelledKey::fromScale (state.getKey());
    const auto nameOf = [&] (int i)
    {
        const int note = notes[static_cast<std::size_t> (i)].note;
        const int midi = divisions == theory::kDefaultDivisions ? note : noteTo12 (note, divisions);
        return juce::String::fromUTF8 (spelled.spellDegree (theory::PitchClass::fromMidi (midi)).name().c_str());
    };
    const auto whereIs = [&] (int i)
    {
        const auto& note = notes[static_cast<std::size_t> (i)];
        const double inChord = note.start - chordStart[static_cast<std::size_t> (note.chord)];
        auto s = loc ("accord {0}", juce::String (note.chord + 1));
        if (inChord > 0.0)
            s << ", " << beatName (juce::roundToInt (inChord * tpb), state.getTimeSignature());
        return s;
    };
    const auto degreeName = [] (int d) { return "^" + juce::String (d); };
    const auto arrow = juce::String::fromUTF8 (" \xe2\x86\x92 ");
    const juce::Colour ursatzColour { 0xffce93d8 }, zugColour { 0xff80cbc4 }, good { 0xff81c784 };

    std::vector<Entry> entries;
    juce::String summary;
    juce::Colour summaryColour = colours::secondary;
    if (analysis.ursatzComplete)
    {
        summary = loc ("structure fondamentale complète");
        summaryColour = good;
    }
    else if (analysis.urlinie && analysis.urlinie->interrupted)
        summary = loc ("ligne interrompue sur ^2 (Unterbrechung)");
    else if (analysis.urlinie)
        summary = loc ("ligne fondamentale trouvée, basse incomplète");
    else
        summary = loc ("pas de ligne fondamentale");
    summary << juce::String::fromUTF8 (melody ? tr ("  ·  mélodie") : tr ("  ·  voix supérieure des accords"));

    if (analysis.urlinie)
    {
        juce::String line;
        for (const int i : analysis.urlinie->notes)
            line << (line.isEmpty() ? juce::String() : arrow) << degreeName (analysis.notes[static_cast<std::size_t> (i)].urlinieDegree)
                 << " " << nameOf (i) << " (" << whereIs (i) << ")";
        const int head = analysis.urlinie->notes.front();
        entries.push_back ({ loc ("Ligne fondamentale (Urlinie)"), line,
                             loc ("Descente par degrés conjoints de la note de tête (Kopfton {0}) vers la tonique : l'arrière-plan de la mélodie. Toutes les "
                                  "autres notes la prolongent.", degreeName (analysis.urlinie->head)),
                             ursatzColour, analysis.notes[static_cast<std::size_t> (head)].chord });
    }

    if (b.openingTonic >= 0 || b.dominant >= 0 || b.closingTonic >= 0)
    {
        juce::String line;
        const auto add = [&] (int c, const char* name, const char* role)
        {
            if (c < 0)
                return;
            line << loc ("{0}{1} (accord {2}{3})", line.isEmpty() ? juce::String() : arrow, name, juce::String (c + 1), juce::String::fromUTF8 (role));
        };
        add (b.openingTonic, "I", "");
        add (b.predominant, progression[static_cast<std::size_t> (juce::jmax (0, b.predominant))].degree.empty() ? tr ("prédominante")
                                                                                                                  : progression[static_cast<std::size_t> (juce::jmax (0, b.predominant))].degree.c_str(),
             tr (", plan moyen"));
        add (b.dominant, "V", "");
        add (b.closingTonic, "I", "");
        entries.push_back ({ loc ("Arpègement de la basse (Bassbrechung)"), line,
                             loc ("La basse va de la tonique à la dominante et revient : la quinte de l'accord de tonique déployée dans le temps, sous la ligne "
                                  "fondamentale."),
                             ursatzColour, b.dominant >= 0 ? b.dominant : juce::jmax (b.openingTonic, b.closingTonic) });
    }

    if (! analysis.ascent.empty() && analysis.urlinie)
    {
        juce::String line;
        for (const int i : analysis.ascent)
            line << nameOf (i) << arrow;
        line << nameOf (analysis.urlinie->notes.front());
        entries.push_back ({ loc ("Montée initiale (Anstieg)"), line,
                             loc ("La mélodie monte par degrés jusqu'à la note de tête avant de commencer sa descente."),
                             zugColour, notes[static_cast<std::size_t> (analysis.ascent.front())].chord });
    }

    for (const auto& p : analysis.progressions)
    {
        juce::String line;
        for (const int i : p.notes)
            line << (line.isEmpty() ? juce::String() : juce::String ("-")) << nameOf (i);
        static const char* const intervals[] { "", "", "", "tierce", "quarte", "quinte", "sixte", "septi\xc3\xa8me", "octave" };
        const auto interval = loc (p.span >= 3 && p.span <= 8 ? intervals[p.span] : "intervalle");
        entries.push_back ({ juce::String::fromUTF8 (theory::linearProgressionName (p.span)) + (p.descending ? juce::String::fromUTF8 (" \xe2\x86\x98") : juce::String::fromUTF8 (" \xe2\x86\x97")),
                             line + " (" + whereIs (p.notes.front()) + ")",
                             loc ("Progression linéaire : une {0} remplie par degrés conjoints entre deux notes structurelles.", interval),
                             zugColour, notes[static_cast<std::size_t> (p.notes.front())].chord });
    }

    // Ornaments, by kind.
    {
        std::map<theory::NoteRole, int> counts;
        int structural = 0;
        for (const auto& a : analysis.notes)
            a.level == theory::ReductionLevel::foreground ? ++counts[a.role] : ++structural;
        juce::String line;
        for (const auto& [role, count] : counts)
        {
            // "2 notes de passage", "3 broderies".
            const auto name = juce::String::fromUTF8 ((count > 1 ? theory::noteRolePluralName (role, count) : std::string (theory::noteRoleName (role))).c_str());
            line << (line.isEmpty() ? juce::String() : juce::String (", ")) << juce::String (count) << " "
                 << name << " (" << juce::String::fromUTF8 (theory::noteRoleAbbreviation (role)) << ")";
        }
        entries.push_back ({ loc ("Premier plan"), loc ("{0} notes structurelles sur {1}{2}", juce::String (structural), juce::String (static_cast<int> (analysis.notes.size())), line.isEmpty() ? juce::String() : " ; " + line),
                             loc ("Les ornements (fondus au plan moyen) prolongent la note structurelle la plus proche : np note de passage, br broderie, app "
                                  "appoggiature, ret retard, ant anticipation, éch échappée, arp arpègement, rép répétition."),
                             colours::textDim, -1 });
    }

    for (std::size_t k = analysis.ursatzComplete ? 1 : 0; k < analysis.remarks.size(); ++k)
        entries.push_back ({ loc ("Remarque"), juce::String::fromUTF8 (analysis.remarks[k].c_str()), {}, colours::secondary, -1 });

    schenkerPanel.setContent (summary, summaryColour, std::move (entries));
}

void CompositionWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    if (state.getProgression().empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (loc ("Ajoute des accords depuis la carte tonale, ou tape-les avec « Saisir… », pour les voir sur la portée."),
                    viewport.getBounds().removeFromTop (40), juce::Justification::centred);
    }
}

void CompositionWidget::resized()
{
    auto area = getLocalBounds();

    // Top bar: playback on the left, the ways of writing chords on the right.
    {
        auto row = area.removeFromTop (40).reduced (8, 6);
        const bool texts = row.getWidth() >= 960;
        const auto place = [&row] (juce::Component& c, int width, bool fromRight = false)
        {
            c.setBounds (fromRight ? row.removeFromRight (width) : row.removeFromLeft (width));
            fromRight ? row.removeFromRight (5) : row.removeFromLeft (5);
        };
        for (auto* b : std::initializer_list<ToolButton*> { &midiButton, &modulateButton, &typeChordsButton })
        {
            b->setShowsText (texts);
            place (*b, b->getIdealWidth (texts), true);
        }
        place (playButton, playButton.getIdealWidth (true));
        tempoLabel.setVisible (texts);
        if (texts)
            place (tempoLabel, 48);
        hostTempoLabel.setBounds (row.withWidth (140)); // instead of the tempo while following the DAW
        place (tempoSlider, 140);
        if (projectTempoButton.isVisible())
            place (projectTempoButton, projectTempoButton.getIdealWidth (true));
        if (syncButton.isVisible())
        {
            syncButton.setShowsText (texts);
            place (syncButton, syncButton.getIdealWidth (texts));
        }
        place (meterBox, 66);
        place (loopToggle, loopToggle.getIdealWidth (false));
        place (soundBox, 120);
        // The accompaniment takes what the fixed controls leave.
        accompanimentBox.setVisible (row.getWidth() >= 80);
        accompanimentBox.setBounds (row.withWidth (juce::jmin (200, row.getWidth())));
    }

    sideMenu.setBounds (area.removeFromLeft (juce::jlimit (226, 290, area.getWidth() / 4)));
    area = area.reduced (8, 0).withTrimmedBottom (6);
    notice.setBounds (area.removeFromTop (20));

    if (tensionPanel.isVisible())
    {
        tensionPanel.setBounds (area.removeFromBottom (juce::jlimit (100, 150, area.getHeight() / 4)));
        area.removeFromBottom (6);
    }

    const bool showPanel = checkToggle.getToggleState() && ! state.getProgression().empty();
    const bool showReduction = showsReduction();
    const bool showForm = formToggle.getToggleState() && ! state.getProgression().empty();
    voiceLeadingPanel.setVisible (showPanel);
    schenkerPanel.setVisible (showReduction);
    formPanel.setVisible (showForm);
    // The faults: one line, or their list with the other panels.
    if (showPanel && ! voiceLeadingPanel.isExpanded())
    {
        voiceLeadingPanel.setBounds (area.removeFromBottom (composition::VoiceLeadingPanel::kCollapsedHeight));
        area.removeFromBottom (4);
    }
    const bool listFaults = showPanel && voiceLeadingPanel.isExpanded();
    if (listFaults || showReduction || showForm)
    {
        // Smaller while a line is written by hand: the staves need the room.
        const bool writing = (state.getBassLine().enabled && state.getBassLine().written)
                          || (state.getCounterLine().enabled && state.getCounterLine().written);
        const int minimum = showForm ? 120 : (writing ? 60 : 70);
        auto panels = area.removeFromBottom (juce::jlimit (minimum, 220, area.getHeight() / (writing ? 4 : 3)));
        area.removeFromBottom (4);
        // The form on the left of the others.
        if (showForm)
        {
            const int others = (listFaults ? 1 : 0) + (showReduction ? 1 : 0);
            formPanel.setBounds (others == 0 ? panels : panels.removeFromLeft ((panels.getWidth() - 6 * others) / (others + 1)));
            if (others > 0)
                panels.removeFromLeft (6);
        }
        // Both: side by side, the reduction on the right.
        if (listFaults && showReduction)
        {
            schenkerPanel.setBounds (panels.removeFromRight ((panels.getWidth() - 6) / 2));
            panels.removeFromRight (6);
        }
        else if (showReduction)
        {
            schenkerPanel.setBounds (panels);
        }
        if (listFaults)
            voiceLeadingPanel.setBounds (panels);
    }
    viewport.setBounds (area);
    updateScoreSize();
}

void CompositionWidget::bringChordIntoView (int chord)
{
    const auto chordX = score.getWidth() * chord / juce::jmax (1, static_cast<int> (state.getProgression().size()));
    if (chordX < viewport.getViewPositionX() || chordX > viewport.getViewPositionX() + viewport.getViewWidth() - 100)
        viewport.setViewPosition (juce::jmax (0, chordX - 60), viewport.getViewPositionY());
}

void CompositionWidget::updateScoreSize()
{
    viewport.setVisible (! state.getProgression().empty());

    const auto viewPosition = viewport.getViewPosition();

    // Fit the system to the available height (minus the horizontal scroll bar).
    const float available = static_cast<float> (viewport.getHeight() - viewport.getScrollBarThickness());
    score.setStaffSpace (9.0f);
    const float neededAt9 = static_cast<float> (score.preferredHeight());
    // A line written by hand needs notes big enough to click: scroll vertically rather than shrink below that.
    const bool writing = (state.getBassLine().enabled && state.getBassLine().written)
                      || (state.getCounterLine().enabled && state.getCounterLine().written);
    if (available > 0.0f && neededAt9 > 0.0f)
        score.setStaffSpace (juce::jmax (writing ? 7.0f : 5.0f, 9.0f * available / neededAt9));
    viewport.setViewPosition (viewPosition);
}

} // namespace mbox
