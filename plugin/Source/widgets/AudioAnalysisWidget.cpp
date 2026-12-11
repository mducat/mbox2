#include "../PluginProcessor.h"

#include "AudioAnalysisWidget.h"

#include <mbox/theory/Voicing.h>

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace
{
    constexpr double kMaxSeconds = 30.0 * 60.0;
    constexpr double kScheduleAhead = 0.2; // seconds of transcription queued ahead of the playhead

    const char* const kFilePatterns = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3";

    std::optional<theory::Mode> modeOf (const theory::Scale& key)
    {
        const auto* type = &key.type();
        if (type == &theory::scales::major)
            return theory::Mode::Major;
        if (type == &theory::scales::naturalMinor || type == &theory::scales::harmonicMinor || type == &theory::scales::melodicMinor)
            return theory::Mode::Minor;
        return std::nullopt;
    }

    bool prefersFlats (const analysis::Transcription& tr)
    {
        if (! tr.keyTonic)
            return false;
        return theory::Key { tr.keyTonic->convertedTo (theory::kDefaultDivisions), tr.keyMode }.prefersFlats();
    }
} // namespace

// -- Background job: decode the file (if any), then analyse --------------------------

class AudioAnalysisWidget::Job final : public juce::Thread
{
public:
    Job (AudioAnalysisWidget& w, juce::File f, std::shared_ptr<const std::vector<float>> s, double rate,
         theory::Tuning t, analysis::TranscriptionOptions o, int gen)
        : juce::Thread ("Analyse audio"), owner (&w), progress (w.jobProgress), file (std::move (f)),
          samples (std::move (s)), sampleRate (rate), tuning (std::move (t)), options (o), generation (gen)
    {
    }

    void run() override
    {
        if (file != juce::File())
        {
            juce::String error;
            load (error);
            auto safe = owner;
            juce::MessageManager::callAsync ([safe, f = file, s = samples, r = sampleRate, error]
            {
                if (auto* w = safe.getComponent())
                    w->recordingLoaded (f, s, r, error);
            });
            if (error.isNotEmpty() || samples == nullptr || threadShouldExit())
                return;
        }

        auto result = std::make_shared<analysis::Transcription> (
            analysis::analyseRecording (*samples, sampleRate, tuning, options, [this] (float p)
            {
                progress.store (p);
                return ! threadShouldExit();
            }));

        if (result->cancelled || threadShouldExit())
            return;

        auto safe = owner;
        juce::MessageManager::callAsync ([safe, result, gen = generation]
        {
            if (auto* w = safe.getComponent())
                w->analysisFinished (std::move (*result), gen);
        });
    }

private:
    void load (juce::String& error)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
        {
            error = juce::String::fromUTF8 ("Format audio non reconnu");
            return;
        }
        if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        {
            error = juce::String::fromUTF8 ("Fichier vide");
            return;
        }

        const auto total = static_cast<juce::int64> (juce::jmin (static_cast<double> (reader->lengthInSamples), kMaxSeconds * reader->sampleRate));
        const int channels = juce::jmax (1, static_cast<int> (reader->numChannels));
        auto mono = std::make_shared<std::vector<float>> (static_cast<std::size_t> (total), 0.0f);

        constexpr int chunk = 1 << 16;
        juce::AudioBuffer<float> buffer (channels, chunk);
        for (juce::int64 pos = 0; pos < total && ! threadShouldExit(); pos += chunk)
        {
            const int n = static_cast<int> (std::min<juce::int64> (chunk, total - pos));
            reader->read (&buffer, 0, n, pos, true, true);
            const float g = 1.0f / static_cast<float> (channels);
            for (int ch = 0; ch < channels; ++ch)
            {
                const auto* src = buffer.getReadPointer (ch);
                for (int i = 0; i < n; ++i)
                    (*mono)[static_cast<std::size_t> (pos + i)] += src[i] * g;
            }
            progress.store (-static_cast<float> (pos) / static_cast<float> (total)); // negative = loading
        }

        samples = std::move (mono);
        sampleRate = reader->sampleRate;
    }

    juce::Component::SafePointer<AudioAnalysisWidget> owner;
    std::atomic<float>& progress;
    juce::File file;
    std::shared_ptr<const std::vector<float>> samples;
    double sampleRate;
    theory::Tuning tuning;
    analysis::TranscriptionOptions options;
    int generation;
};

// -- Widget ---------------------------------------------------------------------------

AudioAnalysisWidget::AudioAnalysisWidget (AppState& appState) : Widget (appState)
{
    title.setText ("Analyse audio", juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

    for (auto* l : { &fileLabel, &statusLabel, &notice })
    {
        l->setFont (juce::FontOptions (12.0f));
        l->setColour (juce::Label::textColourId, colours::textDim);
        addAndMakeVisible (l);
    }
    notice.setColour (juce::Label::textColourId, colours::secondary);
    statusLabel.setJustificationType (juce::Justification::centredRight);
    fileLabel.setMinimumHorizontalScale (0.6f);

    openButton.onClick = [this] { chooseFile(); };
    addAndMakeVisible (openButton);

    analyseButton.setTooltip (juce::String::fromUTF8 ("Relance l'analyse dans le tempérament courant"));
    analyseButton.onClick = [this] { startAnalysis(); };
    addAndMakeVisible (analyseButton);

    cancelButton.onClick = [this] { cancelJob(); updateControls(); };
    addChildComponent (cancelButton);

    progressBar.setColour (juce::ProgressBar::foregroundColourId, colours::accent);
    progressBar.setColour (juce::ProgressBar::backgroundColourId, colours::panel);
    addChildComponent (progressBar);

    playButton.onClick = [this] { togglePlayback(); };
    addAndMakeVisible (playButton);

    originalToggle.setToggleState (true, juce::dontSendNotification);
    originalToggle.setTooltip (juce::String::fromUTF8 ("Entendre l'enregistrement"));
    chordsToggle.setTooltip (juce::String::fromUTF8 ("Rejouer les accords détectés avec le son choisi"));
    melodyToggle.setTooltip (juce::String::fromUTF8 ("Rejouer la mélodie détectée"));
    bassToggle.setTooltip (juce::String::fromUTF8 ("Rejouer la basse détectée"));
    for (auto* t : { &originalToggle, &chordsToggle, &melodyToggle, &bassToggle, &seventhsToggle, &noteModelToggle, &chromaToggle })
    {
        t->setColour (juce::ToggleButton::textColourId, colours::text);
        addAndMakeVisible (t);
    }
    originalToggle.onClick = [this]
    {
        if (auto* p = player())
            p->gain.store (originalToggle.getToggleState() ? 0.8f : 0.0f);
    };
    auto rescheduled = [this]
    {
        if (playing)
        {
            stopAllNotes (*this);
            resetSchedule (lastPosition);
        }
    };
    chordsToggle.onClick = rescheduled;
    melodyToggle.onClick = rescheduled;
    bassToggle.onClick = rescheduled;
    addAndMakeVisible (soundBox);

    seventhsToggle.setToggleState (true, juce::dontSendNotification);
    seventhsToggle.setTooltip (juce::String::fromUTF8 ("Reconnaître aussi les accords de septième (7, maj7, m7, m7b5, dim7)"));
    seventhsToggle.onClick = [this]
    {
        if (auto* s = session())
        {
            s->options.sevenths = seventhsToggle.getToggleState();
            if (s->samples != nullptr && ! loading)
                startAnalysis();
        }
    };

    noteModelToggle.setToggleState (true, juce::dontSendNotification);
    noteModelToggle.setTooltip (juce::String::fromUTF8 ("Accords : notes trouvées aussi par un petit réseau de neurones (Basic Pitch), plus juste sur les mixages denses mais analyse plus lente. 12-TET seulement."));
    noteModelToggle.onClick = [this]
    {
        if (auto* s = session())
        {
            s->options.noteModel = noteModelToggle.getToggleState();
            if (s->samples != nullptr && ! loading)
                startAnalysis();
        }
    };

    chromaToggle.setToggleState (true, juce::dontSendNotification);
    chromaToggle.setTooltip (juce::String::fromUTF8 ("Énergie de chaque note du tempérament à chaque temps"));
    chromaToggle.onClick = [this] { timeline.setShowChroma (chromaToggle.getToggleState()); };

    importButton.setTooltip (juce::String::fromUTF8 ("Écrit les accords détectés dans la progression (onglet Composition)"));
    importButton.onClick = [this] { showImportMenu(); };
    addAndMakeVisible (importButton);

    keyButton.setTooltip (juce::String::fromUTF8 ("Choisit la tonalité détectée comme tonalité courante"));
    keyButton.onClick = [this] { applyDetectedKey(); };
    addAndMakeVisible (keyButton);

    exportButton.setTooltip (juce::String::fromUTF8 ("Accords, mélodie et basse dans un fichier MIDI (3 pistes) calé sur les temps détectés"));
    exportButton.onClick = [this] { exportMidi(); };
    addAndMakeVisible (exportButton);

    timeline.onSeek = [this] (double t) { seek (t); };
    timeline.onChordClicked = [this] (int index)
    {
        if (const auto* s = session(); s != nullptr && s->transcription)
        {
            const auto& c = s->transcription->chords[static_cast<std::size_t> (index)];
            seek (c.start);
            if (! playing)
                playChord (index);
        }
    };
    timeline.onChordDoubleClicked = [this] (int index) { playChord (index); };
    addAndMakeVisible (timeline);

    updateControls();
}

AudioAnalysisWidget::~AudioAnalysisWidget()
{
    cancelJob();
    stopPlayback();
}

void AudioAnalysisWidget::parentHierarchyChanged()
{
    // The processor (and the session it keeps) is reachable once the widget is in the editor.
    if (processor == nullptr)
    {
        processor = findProcessor (*this);
        if (processor != nullptr)
        {
            if (auto* p = player())
                p->gain.store (originalToggle.getToggleState() ? 0.8f : 0.0f);
            refreshFromSession();
        }
    }
}

AudioAnalysisSession* AudioAnalysisWidget::session() const
{
    return processor != nullptr ? &processor->getAudioAnalysis() : nullptr;
}

sound::AudioFilePlayer* AudioAnalysisWidget::player() const
{
    return processor != nullptr ? &processor->getSpectrumEngine().getFilePlayer() : nullptr;
}

void AudioAnalysisWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0)
    {
        // The transcription is written in steps of the tuning: redo it (a file being
        // loaded is analysed again when its first analysis comes back, see analysisFinished).
        if (auto* s = session(); s != nullptr && s->samples != nullptr && ! loading)
            startAnalysis();
    }
    if ((changes & (AppState::notationChanged | AppState::keyChanged)) != 0)
        refreshFromSession();
}

// -- Loading and analysis ----------------------------------------------------------------

void AudioAnalysisWidget::chooseFile()
{
    const auto* s = session();
    const auto start = s != nullptr && s->file.existsAsFile() ? s->file.getParentDirectory()
                                                               : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Fichier audio à analyser"), start, kFilePatterns);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (const auto f = fc.getResult(); f.existsAsFile())
                                  loadFile (f);
                          });
}

void AudioAnalysisWidget::loadFile (const juce::File& file)
{
    auto* s = session();
    if (s == nullptr)
        return;

    cancelJob();
    stopPlayback();
    loading = true;
    analysing = true;
    jobProgress.store (0.0f);
    fileLabel.setText (file.getFileName(), juce::dontSendNotification);
    statusLabel.setText (juce::String::fromUTF8 ("Lecture du fichier…"), juce::dontSendNotification);

    jobOptions = s->options;
    job = std::make_unique<Job> (*this, file, nullptr, 0.0, state.getTuning(), s->options, ++generation);
    job->startThread();
    startTimerHz (30);
    updateControls();
}

void AudioAnalysisWidget::recordingLoaded (juce::File file, std::shared_ptr<const std::vector<float>> samples, double sampleRate, juce::String error)
{
    loading = false;
    auto* s = session();
    if (s == nullptr)
        return;

    if (error.isNotEmpty())
    {
        analysing = false;
        statusLabel.setText (error + " : " + file.getFileName(), juce::dontSendNotification);
        updateControls();
        return;
    }

    s->file = file;
    s->samples = samples;
    s->sampleRate = sampleRate;
    s->transcription.reset();
    if (auto* p = player())
        p->setRecording (samples, sampleRate);
    refreshFromSession();
    statusLabel.setText (juce::String::fromUTF8 ("Analyse…"), juce::dontSendNotification);
    updateControls();
}

void AudioAnalysisWidget::startAnalysis()
{
    auto* s = session();
    if (s == nullptr || s->samples == nullptr)
        return;

    cancelJob();
    analysing = true;
    jobProgress.store (0.0f);
    statusLabel.setText (juce::String::fromUTF8 ("Analyse…"), juce::dontSendNotification);
    jobOptions = s->options;
    job = std::make_unique<Job> (*this, juce::File(), s->samples, s->sampleRate, state.getTuning(), s->options, ++generation);
    job->startThread();
    startTimerHz (30);
    updateControls();
}

void AudioAnalysisWidget::cancelJob()
{
    if (job != nullptr)
    {
        job->signalThreadShouldExit();
        job->stopThread (5000);
        job.reset();
    }
    analysing = loading = false;
}

void AudioAnalysisWidget::analysisFinished (analysis::Transcription result, int gen)
{
    if (gen != generation)
        return; // an older job that was replaced
    if (job != nullptr)
    {
        job->stopThread (1000);
        job.reset();
    }
    analysing = false;

    auto* s = session();
    if (s == nullptr)
        return;
    const bool outdated = result.divisions != state.getDivisions() || jobOptions.sevenths != s->options.sevenths
                       || jobOptions.noteModel != s->options.noteModel;
    s->transcription = std::move (result);
    refreshFromSession();
    if (outdated)
        startAnalysis(); // the tuning or the options changed while the file was loading
}

juce::String AudioAnalysisWidget::keyName() const
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription || ! s->transcription->keyTonic)
        return {};
    const auto& tr = *s->transcription;
    return juce::String (tr.keyTonic->name (prefersFlats (tr))) + (tr.keyMode == theory::Mode::Major ? " majeur" : " mineur");
}

void AudioAnalysisWidget::refreshFromSession()
{
    auto* s = session();
    if (s == nullptr)
        return;

    seventhsToggle.setToggleState (s->options.sevenths, juce::dontSendNotification);
    noteModelToggle.setToggleState (s->options.noteModel, juce::dontSendNotification);
    noteModelToggle.setEnabled (state.getDivisions() == 12);
    if (s->file != juce::File())
        fileLabel.setText (s->file.getFileName(), juce::dontSendNotification);

    if (! s->transcription)
    {
        timeline.setTranscription (nullptr, state.getTuning(), {}, s->duration());
        chordVoicings.clear();
        updateControls();
        repaint();
        return;
    }

    const auto& tr = *s->transcription;
    const auto tuning = tr.divisions == state.getDivisions() ? state.getTuning() : theory::Tuning::equal (tr.divisions);
    const bool flats = prefersFlats (tr);

    std::vector<juce::String> labels;
    for (const auto& c : tr.chords)
    {
        juce::String label (c.symbol (flats));
        if (c.chord && tr.keyTonic)
            if (const auto numeral = analysis::romanNumeral (*c.chord, c.bass, *tr.keyTonic, tr.keyMode); ! numeral.empty())
                label << "\n" << juce::String::fromUTF8 (numeral.c_str());
        labels.push_back (label);
    }
    timeline.setTranscription (&tr, tuning, std::move (labels), juce::jmax (tr.duration, s->duration()));

    chordVoicings.clear();
    std::vector<int> previous;
    for (std::size_t i = 0; i < tr.chords.size(); ++i)
    {
        chordVoicings.push_back (voicingFor (i, previous));
        if (! chordVoicings.back().empty())
            previous = chordVoicings.back();
    }

    juce::String status;
    if (tr.tempoBpm > 0.0)
        status << juce::roundToInt (tr.tempoBpm) << " BPM";
    if (const auto key = keyName(); key.isNotEmpty())
        status << (status.isEmpty() ? "" : " · ") << key;
    const double a4 = tuning.concertA() * std::exp2 (tr.referenceOffsetCents / 1200.0);
    status << " · A4 = " << juce::String (a4, 1) << " Hz";
    status << " · " << static_cast<int> (std::count_if (tr.chords.begin(), tr.chords.end(), [] (const auto& c) { return c.chord.has_value(); }))
           << " accords";
    statusLabel.setText (status, juce::dontSendNotification);

    updateControls();
    repaint();
}

void AudioAnalysisWidget::updateControls()
{
    const auto* s = session();
    const bool hasAudio = s != nullptr && s->samples != nullptr;
    const bool hasResult = hasAudio && s->transcription.has_value();
    const bool matchesTuning = hasResult && s->transcription->divisions == state.getDivisions();

    progressBar.setVisible (analysing);
    cancelButton.setVisible (analysing);
    statusLabel.setVisible (! analysing);
    analyseButton.setEnabled (hasAudio && ! analysing);
    playButton.setEnabled (hasAudio && ! loading);
    importButton.setEnabled (matchesTuning && ! analysing);
    exportButton.setEnabled (hasResult && ! analysing);

    const auto key = keyName();
    keyButton.setButtonText (key.isEmpty() ? juce::String::fromUTF8 ("Tonalité : –") : juce::String::fromUTF8 ("Tonalité : ") + key);
    keyButton.setEnabled (matchesTuning && key.isNotEmpty() && ! analysing);

    if (hasResult && ! matchesTuning)
        notice.setText (juce::String::fromUTF8 ("Analyse faite en ") + juce::String (s->transcription->divisions) + "-TET",
                        juce::dontSendNotification);
    else if (hasResult && state.getDivisions() != theory::kDefaultDivisions)
        notice.setText (juce::String::fromUTF8 ("Notes et accords en ") + juce::String (state.getDivisions()) + "-TET", juce::dontSendNotification);
    else
        notice.setText ({}, juce::dontSendNotification);

    playButton.setButtonText (playing ? "Stop" : "Play");
    timeline.setPlaceholder (juce::String::fromUTF8 (
        analysing ? (loading ? "Lecture du fichier…" : "Analyse en cours…")
                  : (hasAudio ? "Clique sur « Analyser »."
                              : "Glisse un fichier audio ici ou clique sur « Ouvrir un fichier… » (WAV, AIFF, FLAC, OGG, MP3).\n\n"
                                "L'analyse retrouve le tempo, les accords, la mélodie et la basse,\ndans le tempérament courant.")));
    resized();
}

// -- Playback -----------------------------------------------------------------------------

void AudioAnalysisWidget::togglePlayback()
{
    playing ? stopPlayback() : startPlayback (lastPosition >= (session() != nullptr ? session()->duration() - 0.05 : 0.0) ? 0.0 : lastPosition);
}

void AudioAnalysisWidget::startPlayback (double fromSeconds)
{
    auto* p = player();
    const auto* s = session();
    if (p == nullptr || s == nullptr || s->samples == nullptr)
        return;

    p->gain.store (originalToggle.getToggleState() ? 0.8f : 0.0f);
    p->play (fromSeconds);
    playing = true;
    lastPosition = fromSeconds;
    stopAllNotes (*this);
    resetSchedule (fromSeconds);
    startTimerHz (30);
    playButton.setButtonText ("Stop");
}

void AudioAnalysisWidget::stopPlayback()
{
    if (! playing)
        return;
    playing = false;
    if (auto* p = player())
    {
        lastPosition = p->getPosition();
        p->stop();
    }
    stopAllNotes (*this);
    playButton.setButtonText ("Play");
}

void AudioAnalysisWidget::seek (double seconds)
{
    lastPosition = seconds;
    timeline.setPlayhead (seconds, false);
    if (playing)
        startPlayback (seconds);
}

void AudioAnalysisWidget::resetSchedule (double position)
{
    const auto* s = session();
    nextChord = nextMelody = nextBass = 0;
    if (s == nullptr || ! s->transcription)
        return;
    const auto& tr = *s->transcription;
    auto firstAfter = [position] (const auto& list)
    {
        std::size_t i = 0;
        while (i < list.size() && list[i].start < position - 0.01)
            ++i;
        return i;
    };
    nextChord = firstAfter (tr.chords);
    nextMelody = firstAfter (tr.melody);
    nextBass = firstAfter (tr.bass);
}

void AudioAnalysisWidget::scheduleTranscription (double position)
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription || s->transcription->divisions != state.getDivisions())
        return;
    const auto& tr = *s->transcription;
    const double horizon = position + kScheduleAhead;

    if (chordsToggle.getToggleState())
        for (; nextChord < tr.chords.size() && tr.chords[nextChord].start < horizon; ++nextChord)
            if (nextChord < chordVoicings.size() && ! chordVoicings[nextChord].empty())
            {
                const auto& c = tr.chords[nextChord];
                playNotes (*this, state, chordVoicings[nextChord], std::nullopt, 0.5f,
                           juce::jmax (0.0, c.start - position), (c.end - c.start) * 0.97);
            }

    auto playLine = [&] (const std::vector<analysis::TranscribedNote>& notes, std::size_t& next, float velocity)
    {
        for (; next < notes.size() && notes[next].start < horizon; ++next)
            playNotes (*this, state, { notes[next].note }, std::nullopt, velocity,
                       juce::jmax (0.0, notes[next].start - position), notes[next].end - notes[next].start);
    };
    if (melodyToggle.getToggleState())
        playLine (tr.melody, nextMelody, 0.8f);
    if (bassToggle.getToggleState())
        playLine (tr.bass, nextBass, 0.75f);
}

void AudioAnalysisWidget::timerCallback()
{
    if (analysing)
    {
        const float p = jobProgress.load();
        progressValue = p < 0.0f ? -p : p;
        progressBar.setTextToDisplay (p < 0.0f ? juce::String::fromUTF8 ("Lecture du fichier…") : juce::String::fromUTF8 ("Analyse…"));
    }

    if (playing)
    {
        auto* p = player();
        if (p == nullptr || ! p->isPlaying())
        {
            stopPlayback();
            lastPosition = 0.0;
        }
        else
        {
            lastPosition = p->getPosition();
            scheduleTranscription (lastPosition);
        }
        timeline.setPlayhead (lastPosition, playing);

        // Follow the chord being played.
        if (const auto* s = session(); s != nullptr && s->transcription)
        {
            const auto& chords = s->transcription->chords;
            for (std::size_t i = 0; i < chords.size(); ++i)
                if (lastPosition >= chords[i].start && lastPosition < chords[i].end)
                    timeline.setSelectedChord (static_cast<int> (i));
        }
    }

    if (! playing && ! analysing)
    {
        stopTimer();
        updateControls();
    }
}

void AudioAnalysisWidget::playChord (int index)
{
    if (juce::isPositiveAndBelow (index, static_cast<int> (chordVoicings.size())))
        playNotes (*this, state, chordVoicings[static_cast<std::size_t> (index)], std::nullopt, 0.75f, 0.0, 1.5);
}

// -- Import / export ---------------------------------------------------------------------------

std::vector<int> AudioAnalysisWidget::voicingFor (std::size_t index, const std::vector<int>& previous) const
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription || index >= s->transcription->chords.size())
        return {};
    const auto& seg = s->transcription->chords[index];
    if (! seg.chord)
        return {};

    const auto& tuning = state.getTuning();
    if (seg.chord->divisions() != tuning.divisions())
        return {};

    const auto& chord = *seg.chord;
    const int bassNote = tuning.noteOf (seg.bass.value_or (chord.root()), 3);
    const auto voicings = theory::keyboardVoicings (chord, bassNote);

    auto fallback = chord.voicing (tuning.noteOf (chord.root(), 4));
    if (voicings.empty())
    {
        fallback.insert (fallback.begin(), bassNote);
        std::sort (fallback.begin(), fallback.end());
        fallback.erase (std::unique (fallback.begin(), fallback.end()), fallback.end());
        return fallback;
    }
    // Smooth voice leading from the previous chord (or close to middle C for the first one).
    std::vector<int> reference = previous;
    if (reference.empty())
    {
        reference = fallback;
        reference.insert (reference.begin(), bassNote);
    }
    const int best = theory::closestVoicingIndex (voicings, reference);
    return voicings[static_cast<std::size_t> (juce::jmax (0, best))];
}

void AudioAnalysisWidget::showImportMenu()
{
    const auto key = keyName();
    juce::PopupMenu menu;
    menu.addItem (juce::String::fromUTF8 ("Remplacer la progression"), [this] { importChords (true, applyKeyOnImport); });
    menu.addItem (juce::String::fromUTF8 ("Ajouter à la fin de la progression"), [this] { importChords (false, applyKeyOnImport); });
    menu.addItem (juce::String::fromUTF8 ("Envoyer la mélodie à l'onglet Harmonisation"), [this] { importMelody(); });
    if (key.isNotEmpty())
    {
        menu.addSeparator();
        menu.addItem (juce::String::fromUTF8 ("Appliquer aussi la tonalité détectée (") + key + ")", true, applyKeyOnImport,
                      [this] { applyKeyOnImport = ! applyKeyOnImport; showImportMenu(); });
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&importButton));
}

void AudioAnalysisWidget::applyDetectedKey()
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription || ! s->transcription->keyTonic || s->transcription->divisions != state.getDivisions())
        return;
    const auto& tr = *s->transcription;
    state.setKey (*tr.keyTonic, tr.keyMode == theory::Mode::Major ? theory::scales::major : theory::scales::naturalMinor);
}

void AudioAnalysisWidget::importChords (bool replace, bool applyKey)
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription || s->transcription->divisions != state.getDivisions())
        return;

    if (applyKey)
        applyDetectedKey();
    if (replace)
        state.clearProgression();

    const auto& tr = *s->transcription;
    const auto mode = modeOf (state.getKey());
    const bool flats = prefersFlats (tr);
    const int firstIndex = static_cast<int> (state.getProgression().size());

    std::vector<int> previous;
    for (std::size_t i = 0; i < tr.chords.size(); ++i)
    {
        const auto& seg = tr.chords[i];
        if (! seg.chord || seg.beats <= 0)
            continue; // the progression has no rests: silences are skipped

        auto notes = voicingFor (i, previous);
        if (notes.empty())
            continue;
        previous = notes;

        const auto degree = mode ? analysis::romanNumeral (*seg.chord, seg.bass, state.getKey().tonic(), *mode) : std::string();
        // Chords longer than the longest duration (2 bars) are written as repeated bars.
        for (int left = seg.beats; left > 0;)
        {
            const int beats = left > 8 ? 4 : left; // the recording is read in 4/4
            state.appendChord (ProgressionChord { *seg.chord, notes, degree, seg.symbol (flats), beats * ProgressionChord::kTicksPerQuarter });
            left -= beats;
        }
    }

    if (static_cast<int> (state.getProgression().size()) > firstIndex)
        state.setSelectedChordIndex (firstIndex);
}

void AudioAnalysisWidget::importMelody()
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription || s->transcription->divisions != state.getDivisions())
        return;
    const auto& tr = *s->transcription;

    // Beat 0 on the first detected bar (as the MIDI export), quantised to sixteenth notes.
    double origin = tr.firstDownbeat;
    while (origin - tr.beatPosition (0.0) > 1.0)
        origin -= 4.0;
    auto quantise = [] (double beat) { return std::round (beat * 4.0) / 4.0; };

    std::vector<theory::MelodyNote> melody;
    for (const auto& n : tr.melody)
    {
        const double start = juce::jmax (0.0, quantise (tr.beatPosition (n.start) - origin));
        const double end = quantise (tr.beatPosition (n.end) - origin);
        if (end - start < 0.25)
            continue;
        if (! melody.empty() && melody.back().end() > start)
            melody.back().beats = start - melody.back().start; // monophonic
        if (! melody.empty() && melody.back().beats <= 0.0)
            melody.pop_back();
        melody.push_back ({ n.note, start, end - start });
    }
    state.setMelody (std::move (melody));
}

void AudioAnalysisWidget::exportMidi()
{
    const auto* s = session();
    if (s == nullptr || ! s->transcription)
        return;

    const auto suggested = (s->file != juce::File() ? s->file : juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("analyse"))
                               .withFileExtension ("mid");
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Exporter en MIDI"), suggested, "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        const auto* s2 = session();
        if (file == juce::File() || s2 == nullptr || ! s2->transcription)
            return;
        if (! file.hasFileExtension ("mid;midi"))
            file = file.withFileExtension ("mid");

        const auto& tr = *s2->transcription;
        const auto tuning = tr.divisions == state.getDivisions() ? state.getTuning() : theory::Tuning::equal (tr.divisions);
        const theory::Tuning twelve = theory::Tuning().withConcertA (tuning.concertA());
        auto toMidi = [&] (int note) { return juce::jlimit (0, 127, twelve.nearestNote (tuning.frequencyOf (note))); };

        constexpr int ppq = 960;
        const double tempo = tr.tempoBpm > 0.0 ? tr.tempoBpm : 120.0;
        // Bar lines of the file on the detected bars: tick 0 is a downbeat, at most one beat
        // after the start of the recording (a shorter lead-in is cut rather than adding a bar).
        double origin = tr.firstDownbeat;
        while (origin - tr.beatPosition (0.0) > 1.0)
            origin -= 4.0;
        auto ticks = [&] (double seconds) { return juce::jmax (0.0, (tr.beatPosition (seconds) - origin) * ppq); };

        juce::MidiFile midi;
        midi.setTicksPerQuarterNote (ppq);

        juce::MidiMessageSequence conductor;
        conductor.addEvent (juce::MidiMessage::textMetaEvent (3, "Music Box 2 - analyse audio"), 0.0);
        conductor.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / tempo)), 0.0);
        conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
        midi.addTrack (conductor);

        auto addTrack = [&] (const juce::String& name, int channel, auto&& fill)
        {
            juce::MidiMessageSequence seq;
            seq.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0.0);
            fill ([&] (int note, double start, double end, float velocity)
            {
                const auto n = toMidi (note);
                seq.addEvent (juce::MidiMessage::noteOn (channel, n, velocity), ticks (start));
                seq.addEvent (juce::MidiMessage::noteOff (channel, n), juce::jmax (ticks (start) + 1.0, ticks (end) - 1.0));
            });
            seq.updateMatchedPairs();
            midi.addTrack (seq);
        };

        addTrack ("Accords", 1, [&] (auto&& add)
        {
            for (std::size_t i = 0; i < tr.chords.size() && i < chordVoicings.size(); ++i)
                for (const int note : chordVoicings[i])
                    add (note, tr.chords[i].start, tr.chords[i].end, 0.6f);
        });
        addTrack ("Melodie", 2, [&] (auto&& add)
        {
            for (const auto& n : tr.melody)
                add (n.note, n.start, n.end, 0.8f);
        });
        addTrack ("Basse", 3, [&] (auto&& add)
        {
            for (const auto& n : tr.bass)
                add (n.note, n.start, n.end, 0.75f);
        });

        file.deleteFile();
        juce::FileOutputStream out (file);
        if (out.openedOk() && midi.writeTo (out))
            statusLabel.setText (juce::String::fromUTF8 ("Exporté : ") + file.getFileName()
                                     + (tr.divisions != 12 ? juce::String::fromUTF8 (" (notes arrondies en 12-TET)") : juce::String()),
                                 juce::dontSendNotification);
        else
            statusLabel.setText (juce::String::fromUTF8 ("Impossible d'écrire ") + file.getFullPathName(), juce::dontSendNotification);
    });
}

// -- Drag and drop -------------------------------------------------------------------------------

bool AudioAnalysisWidget::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"))
            return true;
    return false;
}

void AudioAnalysisWidget::fileDragEnter (const juce::StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void AudioAnalysisWidget::fileDragExit (const juce::StringArray&)
{
    dragOver = false;
    repaint();
}

void AudioAnalysisWidget::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    repaint();
    for (const auto& f : files)
        if (juce::File file (f); file.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"))
        {
            loadFile (file);
            return;
        }
}

// -- Layout ----------------------------------------------------------------------------------------

void AudioAnalysisWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    if (dragOver)
    {
        g.setColour (colours::accent.withAlpha (0.15f));
        g.fillRect (getLocalBounds());
        g.setColour (colours::accent);
        g.drawRect (getLocalBounds(), 2);
    }
}

void AudioAnalysisWidget::resized()
{
    auto area = getLocalBounds().reduced (8);

    auto row1 = area.removeFromTop (26);
    title.setBounds (row1.removeFromLeft (120));
    openButton.setBounds (row1.removeFromLeft (140).reduced (0, 1));
    row1.removeFromLeft (6);
    analyseButton.setBounds (row1.removeFromLeft (80).reduced (0, 1));
    row1.removeFromLeft (8);
    auto statusArea = row1.removeFromRight (juce::jmax (200, row1.getWidth() * 2 / 3));
    fileLabel.setBounds (row1);
    statusLabel.setBounds (statusArea);
    cancelButton.setBounds (statusArea.removeFromRight (70).reduced (0, 1));
    progressBar.setBounds (statusArea.reduced (4, 3));

    area.removeFromTop (4);
    auto row2 = area.removeFromTop (26);
    playButton.setBounds (row2.removeFromLeft (64).reduced (0, 1));
    row2.removeFromLeft (8);
    originalToggle.setBounds (row2.removeFromLeft (78));
    chordsToggle.setBounds (row2.removeFromLeft (78));
    melodyToggle.setBounds (row2.removeFromLeft (80));
    bassToggle.setBounds (row2.removeFromLeft (66));
    soundBox.setBounds (row2.removeFromLeft (130).reduced (0, 2));
    row2.removeFromLeft (8);
    notice.setBounds (row2);

    area.removeFromTop (4);
    auto row3 = area.removeFromTop (26);
    importButton.setBounds (row3.removeFromLeft (210).reduced (0, 1));
    row3.removeFromLeft (6);
    keyButton.setBounds (row3.removeFromLeft (180).reduced (0, 1));
    row3.removeFromLeft (6);
    exportButton.setBounds (row3.removeFromLeft (120).reduced (0, 1));
    chromaToggle.setBounds (row3.removeFromRight (80));
    seventhsToggle.setBounds (row3.removeFromRight (100));
    noteModelToggle.setBounds (row3.removeFromRight (140));

    area.removeFromTop (6);
    timeline.setBounds (area);
}

} // namespace mbox
