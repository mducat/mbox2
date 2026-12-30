#include "../PluginProcessor.h"

#include "VideoWidget.h"
#include "SoundSupport.h"
#include "../state/CompositionPerformance.h"

#include <mbox/sound/OfflineRender.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace mbox
{

namespace
{
    constexpr double kMaxSeconds = 30.0 * 60.0;
    const char* const kFilePatterns = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3";

    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    juce::String clock (double seconds)
    {
        const int s = juce::jmax (0, static_cast<int> (seconds));
        return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    }

    /** Four chords, to show the motifs before any sound is chosen. */
    std::vector<sound::NoteEvent> demoEvents (const theory::Tuning& tuning, double sampleRate)
    {
        const int chords[4][5] { { 36, 60, 64, 67, 72 }, { 43, 59, 62, 67, 74 }, { 45, 60, 64, 69, 76 }, { 41, 60, 65, 69, 77 } };
        std::vector<sound::NoteEvent> events;
        for (int c = 0; c < 4; ++c)
            for (int i = 0; i < 5; ++i)
            {
                const double start = 0.1 + 2.0 * c + (i == 0 ? 0.0 : 0.22 * (i - 1));
                sound::NoteEvent e;
                e.frequencyHz = tuning.frequencyOf (tuning.convertNote (chords[c][i], theory::Tuning::equal (12)));
                e.velocity = 0.8f;
                e.startSample = static_cast<std::int64_t> (start * sampleRate);
                e.lengthSamples = static_cast<std::int64_t> ((2.0 * (c + 1) - start) * sampleRate);
                events.push_back (e);
            }
        return events;
    }
} // namespace

// -- Background job: read or play the sound, then analyse it ---------------------------

class VideoWidget::Job final : public juce::Thread
{
public:
    Job (VideoWidget& w, juce::String soundName, theory::Tuning t)
        : juce::Thread (loc ("Son de la vidéo")), owner (&w), progress (w.jobProgress), name (std::move (soundName)), tuning (std::move (t))
    {
    }

    ~Job() override { stopThread (10000); }

    // One of the three:
    juce::File file;
    std::shared_ptr<const std::vector<float>> recording; // when the file cannot be read again
    std::vector<sound::NoteEvent> events;
    double sampleRate = 44100.0;
    bool isDemo = false;
    int generation = 0;

    void run() override
    {
        const juce::ScopedNoDenormals noDenormals;
        auto result = std::make_shared<video::VideoSound>();
        result->name = name;
        juce::String error;
        if (! events.empty())
        {
            sound::OfflineRenderOptions options;
            options.sampleRate = sampleRate;
            options.onProgress = [this] (float p) { return report (0.5f * p); };
            auto rendered = sound::renderOffline (std::move (events), options);
            result->channels.push_back (std::move (rendered.samples));
            result->sampleRate = sampleRate;
        }
        else if (file.existsAsFile())
        {
            result->file = file;
            error = read (*result);
        }
        else if (recording != nullptr)
        {
            result->channels.push_back (*recording);
            result->sampleRate = sampleRate;
        }

        if (threadShouldExit())
            return;
        if (error.isEmpty() && (result->channels.empty() || result->channels.front().empty()))
            error = loc ("Aucun son");

        if (error.isEmpty())
        {
            auto mono = std::make_shared<std::vector<float>> (result->channels.front());
            if (result->channels.size() > 1)
                for (std::size_t i = 0; i < mono->size(); ++i)
                    (*mono)[i] = 0.5f * ((*mono)[i] + result->channels[1][i]);
            result->track = video::FeatureTrack::analyse (*mono, result->sampleRate, tuning, [this] (float p) { return report (0.5f + 0.5f * p); });
            result->mono = std::move (mono);
            if (threadShouldExit())
                return;
        }

        juce::MessageManager::callAsync ([safe = owner, result, error, demo = isDemo, me = generation]
        {
            // A job replaced meanwhile has nothing to say.
            if (auto* w = safe.getComponent(); w != nullptr && w->job != nullptr && w->job->generation == me)
                w->soundReady (error.isEmpty() ? result : nullptr, error, demo);
        });
    }

private:
    bool report (float p)
    {
        progress.store (p);
        return ! threadShouldExit();
    }

    juce::String read (video::VideoSound& result)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
            return loc ("Format audio non reconnu");
        if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
            return loc ("Fichier vide");

        const auto total = static_cast<juce::int64> (juce::jmin (static_cast<double> (reader->lengthInSamples), kMaxSeconds * reader->sampleRate));
        const int channels = juce::jlimit (1, 2, static_cast<int> (reader->numChannels));
        result.channels.assign (static_cast<std::size_t> (channels), std::vector<float> (static_cast<std::size_t> (total)));
        result.sampleRate = reader->sampleRate;
        constexpr int chunk = 1 << 16;
        juce::AudioBuffer<float> buffer (channels, chunk);
        for (juce::int64 at = 0; at < total; at += chunk)
        {
            const int n = static_cast<int> (std::min<juce::int64> (chunk, total - at));
            reader->read (&buffer, 0, n, at, true, true);
            for (int c = 0; c < channels; ++c)
                std::copy_n (buffer.getReadPointer (c), n, result.channels[static_cast<std::size_t> (c)].begin() + at);
            if (! report (0.5f * static_cast<float> (at) / static_cast<float> (total)))
                break;
        }
        return {};
    }

    juce::Component::SafePointer<VideoWidget> owner;
    std::atomic<float>& progress;
    juce::String name;
    theory::Tuning tuning;
};

// -- List of the renders ---------------------------------------------------------------

class VideoWidget::QueueList final : public juce::Component
{
public:
    static constexpr int kRowHeight = 40;

    explicit QueueList (video::RenderQueue& q) : queue (q) {}

    void refresh()
    {
        auto items = queue.getItems();
        std::reverse (items.begin(), items.end()); // the latest first
        while (static_cast<std::size_t> (buttons.size()) > items.size())
            buttons.removeLast();
        while (static_cast<std::size_t> (buttons.size()) < items.size())
            addAndMakeVisible (buttons.add (new juce::TextButton()));
        shown = std::move (items);

        using Status = video::RenderQueue::Status;
        for (int i = 0; i < buttons.size(); ++i)
        {
            const auto& item = shown[static_cast<std::size_t> (i)];
            auto& b = *buttons[i];
            const bool active = item.status == Status::waiting || item.status == Status::running;
            b.setButtonText (active ? loc ("Annuler") : loc ("Dossier"));
            b.setTooltip (active ? loc ("Arrêter ce rendu") : loc ("Montrer la vidéo dans son dossier"));
            b.setVisible (active || item.status == Status::done);
            b.onClick = [this, item, active]
            {
                if (active)
                    queue.cancel (item.id);
                else
                    item.file.revealToUser();
            };
        }
        setSize (getWidth(), juce::jmax (1, static_cast<int> (shown.size()) * kRowHeight));
        resized();
        repaint();
    }

    void resized() override
    {
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (getWidth() - 62, i * kRowHeight + 8, 60, 22);
    }

    void paint (juce::Graphics& g) override
    {
        using Status = video::RenderQueue::Status;
        for (std::size_t i = 0; i < shown.size(); ++i)
        {
            const auto& item = shown[i];
            auto row = juce::Rectangle<int> (0, static_cast<int> (i) * kRowHeight, getWidth(), kRowHeight - 3);
            g.setColour (colours::panel);
            g.fillRoundedRectangle (row.toFloat(), 4.0f);
            if (item.status == Status::running)
            {
                g.setColour (colours::accent.withAlpha (0.8f));
                g.fillRect (row.withTrimmedTop (row.getHeight() - 3).withWidth (juce::roundToInt (static_cast<float> (row.getWidth()) * item.progress)));
            }
            auto text = row.withTrimmedRight (64).reduced (6, 3);
            g.setFont (juce::FontOptions (12.0f));
            g.setColour (colours::text);
            g.drawText (item.file.getFileName(), text.removeFromTop (text.getHeight() / 2), juce::Justification::centredLeft, true);
            g.setFont (juce::FontOptions (11.0f));
            g.setColour (item.status == Status::failed ? colours::secondary : colours::textDim);
            juce::String status;
            switch (item.status)
            {
                case Status::waiting:   status = loc ("En attente"); break;
                case Status::running:   status = juce::String (juce::roundToInt (item.progress * 100.0f)) + " %"; break;
                case Status::done:      status = loc ("Terminé"); break;
                case Status::failed:    status = item.error; break;
                case Status::cancelled: status = loc ("Annulé"); break;
            }
            if (item.status != Status::failed)
                status = item.motif + utf8 (" · ") + status;
            g.drawFittedText (status, text, juce::Justification::centredLeft, 1, 0.7f);
        }
    }

private:
    video::RenderQueue& queue;
    std::vector<video::RenderQueue::Item> shown;
    juce::OwnedArray<juce::TextButton> buttons;
};

// -- Widget ------------------------------------------------------------------------------

VideoWidget::VideoWidget (AppState& appState) : Widget (appState)
{
    title.setText (loc ("Vidéo"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

    for (auto* l : { &soundLabel, &notice, &timeLabel, &tempoLabel, &paletteLabel, &reactionLabel, &haloLabel, &speedLabel, &formatLabel, &queueLabel, &presetLabel })
    {
        l->setFont (juce::FontOptions (12.0f));
        l->setColour (juce::Label::textColourId, colours::textDim);
        l->setMinimumHorizontalScale (0.7f);
        addAndMakeVisible (l);
    }
    notice.setColour (juce::Label::textColourId, colours::secondary);
    timeLabel.setJustificationType (juce::Justification::centredRight);
    tempoLabel.setText (loc ("Tempo"), juce::dontSendNotification);
    paletteLabel.setText (loc ("Couleurs"), juce::dontSendNotification);
    reactionLabel.setText (loc ("Réaction"), juce::dontSendNotification);
    presetLabel.setText (loc ("Ambiance"), juce::dontSendNotification);
    haloLabel.setText (loc ("Halo"), juce::dontSendNotification);
    speedLabel.setText (loc ("Mouvement"), juce::dontSendNotification);
    formatLabel.setText (loc ("Format"), juce::dontSendNotification);
    queueLabel.setText (loc ("Rendus"), juce::dontSendNotification);

    soundButton.setTooltip (loc ("Un fichier audio, l'enregistrement de l'onglet « Analyse audio » ou la composition"));
    soundButton.onClick = [this] { showSoundMenu(); };
    addAndMakeVisible (soundButton);

    playButton.onClick = [this] { togglePlayback(); };
    addAndMakeVisible (playButton);
    positionSlider.onValueChange = [this]
    {
        position = positionSlider.getValue();
        if (playing)
            startPlayback (position);
        timeLabel.setText (clock (position) + " / " + clock (positionSlider.getMaximum()), juce::dontSendNotification);
        updatePreview();
    };
    addAndMakeVisible (positionSlider);

    tempoSlider.setSliderStyle (juce::Slider::IncDecButtons);
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 64, 22);
    tempoSlider.setRange (20.0, 300.0, 1.0);
    tempoSlider.setTextValueSuffix (" BPM");
    tempoSlider.setTooltip (loc ("Tempo de la composition dans la vidéo"));
    tempoSlider.onValueChange = [this]
    {
        if (auto* s = studio())
        {
            s->settings.tempo = tempoSlider.getValue();
            if (s->sound != nullptr && s->sound->file == juce::File() && s->sound->name == "Composition")
                loadComposition();
        }
    };
    addAndMakeVisible (tempoSlider);

    for (int i = 0; i < static_cast<int> (video::Palette::count); ++i)
        paletteBox.addItem (utf8 (video::paletteName (static_cast<video::Palette> (i))), i + 1);
    for (int i = 0; i < static_cast<int> (video::videoSizes().size()); ++i)
        formatBox.addItem (loc (video::videoSizes()[static_cast<std::size_t> (i)].name), i + 1);
    rateBox.addItem (loc ("{0} i/s", 30), 30);
    rateBox.addItem (loc ("{0} i/s", 60), 60);
    rateBox.setTooltip (loc ("Images par seconde : 60 est plus fluide, le rendu dure deux fois plus longtemps"));
    for (auto* b : { &paletteBox, &formatBox, &rateBox })
    {
        b->onChange = [this] { settingsChanged(); };
        addAndMakeVisible (b);
    }

    const std::pair<juce::Slider*, const char*> sliders[] {
        { &reactionSlider, tr ("Force avec laquelle le son déforme les formes") },
        { &haloSlider, tr ("Lumière autour des traits") },
        { &speedSlider, tr ("Vitesse des rotations, du défilement et du passage d'un accord à l'autre (à gauche : le plus calme)") },
    };
    for (const auto& [slider, tip] : sliders)
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
        slider->setScrollWheelEnabled (false); // the wheel scrolls the settings
        slider->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (100.0 * v)) + " %"; };
        slider->valueFromTextFunction = [] (const juce::String& t) { return 0.01 * t.getDoubleValue(); };
        slider->setRange (0.0, 1.0);
        slider->setDoubleClickReturnValue (true, 0.5);
        slider->setTooltip (utf8 (tip));
        slider->onValueChange = [this] { settingsChanged(); };
        addAndMakeVisible (slider);
    }

    namesToggle.setTooltip (loc ("Écrit le nom des notes et des accords (motifs d'accords et de voix)"));
    namesToggle.setColour (juce::ToggleButton::textColourId, colours::textDim);
    namesToggle.onClick = [this] { settingsChanged(); };
    addAndMakeVisible (namesToggle);

    // -- The two pages of settings
    ownList.onChange = [this]
    {
        if (auto* s = studio())
            s->settings.own[s->settings.motif->id] = ownList.getValues();
        updatePreview();
    };
    resetButton.setTooltip (loc ("Remet les réglages propres à ce motif à leur valeur de départ (un double clic sur un curseur ne remet que lui)"));
    resetButton.onClick = [this]
    {
        if (auto* s = studio())
            s->settings.own.erase (s->settings.motif->id);
        refreshMotif();
        updatePreview();
    };
    for (auto* c : std::initializer_list<juce::Component*> { &paletteLabel, &paletteBox, &reactionLabel, &reactionSlider, &haloLabel, &haloSlider,
                                                             &speedLabel, &speedSlider, &namesToggle, &ownList, &resetButton })
        motifPage.addAndMakeVisible (c);

    const auto& presets = video::effectPresets();
    for (int i = 0; i < static_cast<int> (presets.size()); ++i)
        presetBox.addItem (loc (presets[static_cast<std::size_t> (i)].name), i + 1);
    presetBox.setTextWhenNothingSelected (loc ("Personnalisée"));
    presetBox.setTooltip (loc ("Des effets prêts à l'emploi, à retoucher ensuite"));
    presetBox.onChange = [this]
    {
        auto* s = studio();
        const int chosen = presetBox.getSelectedId() - 1;
        if (s == nullptr || chosen < 0)
            return;
        s->settings.style.effects = video::effectPresets()[static_cast<std::size_t> (chosen)].values;
        refreshEffects();
        updatePreview (false);
    };
    std::vector<ParameterList::Heading> headings;
    const auto& effects = video::allEffects();
    for (std::size_t i = 0; i < effects.size(); ++i)
        if (i == 0 || effects[i].group != effects[i - 1].group)
            headings.push_back ({ i, utf8 (video::effectGroupName (effects[i].group)) });
    effectList.setParameters (video::effectParameters(), std::move (headings));
    effectList.onChange = [this]
    {
        if (auto* s = studio())
            s->settings.style.effects = effectList.getValues();
        refreshEffects();
        updatePreview (false);
    };
    for (auto* c : std::initializer_list<juce::Component*> { &presetLabel, &presetBox, &effectList })
        effectsPage.addAndMakeVisible (c);

    motifTab.setTooltip (loc ("Couleurs, mouvement et réglages propres au motif choisi"));
    effectsTab.setTooltip (loc ("Effets appliqués à l'image finie, quel que soit le motif, dans l'aperçu comme dans la vidéo"));
    for (auto* b : { &motifTab, &effectsTab })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (1);
        b->setColour (juce::TextButton::buttonOnColourId, colours::accent.withAlpha (0.45f));
        b->onClick = [this, b] { if (b->getToggleState()) showPage (b == &effectsTab); };
        addAndMakeVisible (b);
    }
    motifTab.setToggleState (true, juce::dontSendNotification);
    settingsView.setScrollBarsShown (true, false);
    settingsView.setScrollBarThickness (8);
    settingsView.setViewedComponent (&motifPage, false);
    addAndMakeVisible (settingsView);

    renderButton.setTooltip (loc ("Écrit la vidéo MP4 avec le son, en tâche de fond. Plusieurs rendus peuvent attendre leur tour."));
    renderButton.onClick = [this] { chooseRender(); };
    addAndMakeVisible (renderButton);
    clearButton.setTooltip (loc ("Retire de la liste les rendus terminés (les fichiers restent)"));
    clearButton.onClick = [this]
    {
        if (auto* s = studio())
            s->queue.clearFinished();
    };
    addChildComponent (clearButton);
    queueView.setScrollBarsShown (true, false);
    addAndMakeVisible (queueView);

    addAndMakeVisible (preview);
    library.onChoose = [this] (const video::Motif& m)
    {
        if (auto* s = studio())
            s->settings.motif = &m;
        library.setSelected (&m);
        refreshMotif();
        updatePreview();
    };
    library.onViewChanged = [this] { updatePreview(); };
    addAndMakeVisible (library);
    painter.onPicture = [this] (juce::Image image) { preview.setPicture (std::move (image)); };
    painter.onThumbnail = [this] (int i, juce::Image image) { library.setThumbnail (i, std::move (image)); };
}

VideoWidget::~VideoWidget()
{
    stopTimer();
    stopJob();
    stopPlayback();
    queueView.setViewedComponent (nullptr, false);
    settingsView.setViewedComponent (nullptr, false);
    if (processor != nullptr)
    {
        processor->getVideoStudio().restored.removeChangeListener (this);
        processor->getVideoStudio().queue.removeChangeListener (this); // the renders go on
    }
}

void VideoWidget::parentHierarchyChanged()
{
    if (processor != nullptr)
        return;
    processor = findProcessor (*this);
    if (processor == nullptr)
        return;

    auto& s = processor->getVideoStudio();
    s.queue.addChangeListener (this);
    s.restored.addChangeListener (this);
    queueList = std::make_unique<QueueList> (s.queue);
    queueView.setViewedComponent (queueList.get(), false);
    refreshControls();
    changeListenerCallback (nullptr);

    if (s.sound == nullptr)
        prepareDemo();
    startTimerHz (30);
}

void VideoWidget::prepareDemo()
{
    auto next = std::make_unique<Job> (*this, loc ("Exemple"), state.getTuning());
    next->events = demoEvents (state.getTuning(), next->sampleRate);
    next->isDemo = true;
    startJob (std::move (next));
}

video::VideoStudio* VideoWidget::studio() const
{
    return processor != nullptr ? &processor->getVideoStudio() : nullptr;
}

std::shared_ptr<const video::VideoSound> VideoWidget::shownSound() const
{
    const auto* s = studio();
    return s != nullptr && s->sound != nullptr ? s->sound : demo;
}

void VideoWidget::appStateChanged (AppState&, int changes)
{
    // The notes are those of the tuning: the analysis is done again in the new one.
    if ((changes & AppState::tuningChanged) == 0 || processor == nullptr)
        return;
    const auto* s = studio();
    if (s->sound == nullptr)
    {
        if (job == nullptr || job->isDemo) // else a sound is on its way, analysed again once there
            prepareDemo();
    }
    else if (s->sound->file != juce::File())
        loadFile (s->sound->file);
    else if (s->sound->name == "Composition")
        loadComposition();
}

// -- The sound ------------------------------------------------------------------------------

void VideoWidget::showSoundMenu()
{
    if (processor == nullptr)
        return;
    const auto& analysed = processor->getAudioAnalysis();
    juce::PopupMenu menu;
    menu.addItem (loc ("Ouvrir un fichier audio…"), [this] { chooseFile(); });
    menu.addItem (analysed.samples != nullptr ? loc ("Enregistrement de l'onglet « Analyse audio » : {0}", analysed.file.getFileName())
                                              : loc ("Enregistrement de l'onglet « Analyse audio » (aucun)"),
                  analysed.samples != nullptr, false, [this] { loadAnalysedRecording(); });
    menu.addItem (state.getProgression().empty() ? loc ("La composition (vide)") : loc ("La composition, telle que « Play » la joue"),
                  ! state.getProgression().empty(), false, [this]
    {
        if (auto* s = studio())
            s->settings.tempo = juce::jlimit (20.0, 300.0, state.getTempo() * WrittenNote::kTicksPerBeat / state.getTimeSignature().beatTicks());
        loadComposition();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (soundButton));
}

void VideoWidget::chooseFile()
{
    const auto start = lastFolder != juce::File() ? lastFolder : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser> (loc ("Son de la vidéo"), start, kFilePatterns);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        if (const auto f = fc.getResult(); f.existsAsFile())
            loadFile (f);
    });
}

void VideoWidget::loadFile (const juce::File& file)
{
    lastFolder = file.getParentDirectory();
    auto next = std::make_unique<Job> (*this, file.getFileName(), state.getTuning());
    next->file = file;
    startJob (std::move (next));
}

void VideoWidget::loadAnalysedRecording()
{
    const auto& analysed = processor->getAudioAnalysis();
    if (analysed.samples == nullptr)
        return;
    auto next = std::make_unique<Job> (*this, analysed.file.getFileName(), state.getTuning());
    next->file = analysed.file; // read again: the tab only keeps it in mono
    next->recording = analysed.samples;
    next->sampleRate = analysed.sampleRate;
    startJob (std::move (next));
}

void VideoWidget::loadComposition()
{
    auto* s = studio();
    if (s == nullptr || state.getProgression().empty())
        return;
    auto next = std::make_unique<Job> (*this, "Composition", state.getTuning());
    // The tempo counts the beats of the time signature (dotted quarters in 6/8), as in the Composition tab.
    // The sections with a tempo of their own keep their proportion to it.
    auto performance = performComposition (state);
    performance.scaleTempo (s->settings.tempo * state.getTimeSignature().beatTicks() / WrittenNote::kTicksPerBeat / state.getTempo());
    next->events = toNoteEvents (performance, state.getTuning(),
                                 SoundSelector::chosenInstrument (*this).value_or (sound::Instrument::piano), next->sampleRate);
    sound::applyIntonation (next->events, state.getIntonation().heardAmount());
    startJob (std::move (next));
}

void VideoWidget::startJob (std::unique_ptr<Job> next)
{
    stopJob();
    jobProgress.store (0.0f);
    notice.setText ({}, juce::dontSendNotification);
    job = std::move (next);
    job->generation = ++lastGeneration;
    job->startThread();
}

void VideoWidget::stopJob()
{
    job.reset(); // waits for its thread
}

void VideoWidget::soundReady (std::shared_ptr<const video::VideoSound> ready, juce::String error, bool isDemo)
{
    const std::unique_ptr<Job> finished = std::move (job);
    if (error.isNotEmpty())
    {
        notice.setText (error, juce::dontSendNotification);
        refreshControls();
        return;
    }
    stopPlayback();
    position = 0.0;
    if (isDemo)
        demo = std::move (ready);
    else if (auto* s = studio())
        s->sound = std::move (ready);
    refreshControls();
    updatePreview();
    // The tuning changed during the analysis.
    if (const auto sound = shownSound(); sound != nullptr && ! (sound->track.getTuning() == state.getTuning()))
        appStateChanged (state, AppState::tuningChanged);
}

bool VideoWidget::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}

void VideoWidget::fileDragEnter (const juce::StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void VideoWidget::fileDragExit (const juce::StringArray&)
{
    dragOver = false;
    repaint();
}

void VideoWidget::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    repaint();
    loadFile (juce::File (files[0]));
}

// -- Playing ----------------------------------------------------------------------------------

void VideoWidget::togglePlayback()
{
    const auto* s = studio();
    if (playing)
        stopPlayback();
    else if (s != nullptr && s->sound != nullptr)
        startPlayback (position >= s->sound->track.duration() - 0.05 ? 0.0 : position);
}

void VideoWidget::startPlayback (double from)
{
    const auto* s = studio();
    if (s == nullptr || s->sound == nullptr)
        return;
    auto& player = processor->getSpectrumEngine().getPreviewPlayer();
    player.setRecording (s->sound->mono, s->sound->sampleRate);
    player.play (from);
    playing = true;
    position = startedFrom = from;
    startedAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    playButton.setButtonText (loc ("Stop"));
}

void VideoWidget::stopPlayback()
{
    if (! playing)
        return;
    playing = false;
    if (processor != nullptr)
        processor->getSpectrumEngine().getPreviewPlayer().stop();
    playButton.setButtonText (loc ("Play"));
}

double VideoWidget::currentTime()
{
    // The sound leads. When it does not move (no audio device, host asleep), the clock does.
    const double elapsed = juce::Time::getMillisecondCounterHiRes() * 0.001 - startedAt;
    const auto& player = processor->getSpectrumEngine().getPreviewPlayer();
    const double heard = player.getPosition();
    if (heard > startedFrom + 1.0e-6)
        return player.isPlaying() ? heard : shownSound()->track.duration();
    return elapsed < 0.4 ? startedFrom : startedFrom + elapsed;
}

void VideoWidget::timerCallback()
{
    if (job != nullptr && ! job->isDemo)
        soundLabel.setText (loc ("Analyse du son… {0} %", juce::String (juce::roundToInt (jobProgress.load() * 100.0f))), juce::dontSendNotification);

    const auto sound = shownSound();
    if (sound == nullptr || ! isShowing())
    {
        stopPlayback();
        return;
    }
    const double duration = sound->track.duration();
    if (playing)
    {
        position = currentTime();
        if (position >= duration)
        {
            stopPlayback();
            position = 0.0;
        }
        positionSlider.setValue (position, juce::dontSendNotification);
        timeLabel.setText (clock (position) + " / " + clock (duration), juce::dontSendNotification);
        updatePreview();
    }
    else if (sound == demo)
    {
        position = std::fmod (juce::Time::getMillisecondCounterHiRes() * 0.001, juce::jlimit (0.1, 8.0, duration)); // without the last chord dying out
        updatePreview();
    }
}

// -- Settings and preview -------------------------------------------------------------------------

void VideoWidget::refreshControls()
{
    const auto* s = studio();
    if (s == nullptr)
        return;
    const auto& settings = s->settings;
    paletteBox.setSelectedId (static_cast<int> (settings.style.palette) + 1, juce::dontSendNotification);
    formatBox.setSelectedId (settings.formatIndex + 1, juce::dontSendNotification);
    rateBox.setSelectedId (settings.framesPerSecond, juce::dontSendNotification);
    reactionSlider.setValue (settings.style.reaction, juce::dontSendNotification);
    haloSlider.setValue (settings.style.halo, juce::dontSendNotification);
    speedSlider.setValue (settings.style.speed, juce::dontSendNotification);
    namesToggle.setToggleState (settings.style.names, juce::dontSendNotification);
    refreshMotif();
    refreshEffects();
    tempoSlider.setValue (settings.tempo, juce::dontSendNotification);
    library.setSelected (settings.motif);
    const auto& size = video::videoSizes()[static_cast<std::size_t> (settings.formatIndex)];
    preview.setAspect (size.width, size.height);

    const bool hasSound = s->sound != nullptr;
    const double duration = hasSound ? s->sound->track.duration() : 0.0;
    positionSlider.setRange (0.0, juce::jmax (0.1, duration));
    positionSlider.setValue (position, juce::dontSendNotification);
    positionSlider.setEnabled (hasSound);
    playButton.setEnabled (hasSound);
    renderButton.setEnabled (hasSound);
    timeLabel.setText (hasSound ? clock (position) + " / " + clock (duration) : juce::String(), juce::dontSendNotification);
    soundLabel.setText (hasSound ? (s->sound->file == juce::File() ? loc (s->sound->name.toStdString()) : s->sound->name) : loc ("Aucun son choisi"), juce::dontSendNotification);
    preview.setCaption (hasSound ? juce::String() : loc ("Exemple sans son. Choisis un son ou glisse un fichier audio ici."));
    const bool composition = hasSound && s->sound->name == "Composition" && s->sound->file == juce::File();
    tempoSlider.setVisible (composition);
    tempoLabel.setVisible (composition);
    resized();
}

void VideoWidget::refreshMotif()
{
    const auto* s = studio();
    if (s == nullptr)
        return;
    const auto& m = *s->settings.motif;
    namesToggle.setEnabled (m.names);
    ownList.setParameters (m.parameters, { { 0, loc (m.name) } });
    ownList.setValues (s->settings.styleFor (m).own);
    layoutPages();
}

void VideoWidget::refreshEffects()
{
    const auto* s = studio();
    if (s == nullptr)
        return;
    const auto values = video::completed (video::effectParameters(), s->settings.style.effects);
    effectList.setValues (values);
    const auto& presets = video::effectPresets();
    const auto same = std::find_if (presets.begin(), presets.end(), [&] (const auto& p) { return p.values == values; });
    presetBox.setSelectedId (same != presets.end() ? static_cast<int> (same - presets.begin()) + 1 : 0, juce::dontSendNotification);
}

void VideoWidget::showPage (bool effects)
{
    settingsView.setViewedComponent (effects ? &effectsPage : &motifPage, false);
    settingsView.setViewPosition (0, 0);
    layoutPages();
}

void VideoWidget::layoutPages()
{
    constexpr int row = ParameterList::kRowHeight, label = ParameterList::kLabelWidth;
    const int width = settingsView.getWidth() - settingsView.getScrollBarThickness() - 2;
    int y = 0;
    const auto place = [&] (juce::Label& l, juce::Component& control)
    {
        l.setBounds (0, y, label, row - 3);
        control.setBounds (label, y, width - label, row - 3);
        y += row;
    };
    place (paletteLabel, paletteBox);
    place (reactionLabel, reactionSlider);
    place (haloLabel, haloSlider);
    place (speedLabel, speedSlider);
    namesToggle.setBounds (0, y, width, row - 3);
    y += row;
    ownList.setBounds (0, y, width, ownList.heightNeeded());
    y += ownList.getHeight() + 4;
    resetButton.setBounds (label, y, width - label, 22);
    motifPage.setSize (width, y + 24);

    y = 0;
    place (presetLabel, presetBox);
    effectList.setBounds (0, y, width, effectList.heightNeeded());
    effectsPage.setSize (width, y + effectList.getHeight());
}

void VideoWidget::settingsChanged()
{
    auto* s = studio();
    if (s == nullptr)
        return;
    auto& settings = s->settings;
    settings.style.palette = static_cast<video::Palette> (juce::jmax (0, paletteBox.getSelectedId() - 1));
    settings.formatIndex = juce::jmax (0, formatBox.getSelectedId() - 1);
    settings.framesPerSecond = juce::jmax (30, rateBox.getSelectedId());
    settings.style.reaction = static_cast<float> (reactionSlider.getValue());
    settings.style.halo = static_cast<float> (haloSlider.getValue());
    settings.style.speed = static_cast<float> (speedSlider.getValue());
    settings.style.names = namesToggle.getToggleState();
    const auto& size = video::videoSizes()[static_cast<std::size_t> (settings.formatIndex)];
    preview.setAspect (size.width, size.height);
    updatePreview();
}

void VideoWidget::updatePreview (bool thumbnails)
{
    const auto* s = studio();
    if (s == nullptr)
        return;
    MotifPainter::Request r;
    r.sound = shownSound();
    r.settings = s->settings;
    r.time = position;
    const auto area = preview.pictureArea();
    r.size = { area.getWidth(), area.getHeight() };
    r.thumbnailSize = library.thumbnailSize();
    r.thumbnails = library.motifsInView();
    r.allThumbnails = thumbnails && ! playing && r.sound != demo;
    painter.draw (r);
}

// -- Rendering ------------------------------------------------------------------------------------

void VideoWidget::chooseRender()
{
    auto* s = studio();
    if (s == nullptr || s->sound == nullptr)
        return;

    // What is on screen now is what will be drawn, whatever changes while the file is being chosen.
    video::RenderRequest request;
    const auto& size = video::videoSizes()[static_cast<std::size_t> (s->settings.formatIndex)];
    request.motif = s->settings.motif;
    request.style = s->settings.styleFor (*request.motif);
    request.format = { size.width, size.height, s->settings.framesPerSecond };

    const auto folder = juce::File::getSpecialLocation (juce::File::userMoviesDirectory);
    const auto baseName = juce::File::createLegalFileName (s->sound->name.upToLastOccurrenceOf (".", false, false).isNotEmpty() && s->sound->file != juce::File()
                                                               ? s->sound->file.getFileNameWithoutExtension() : s->sound->name);
    auto suggested = folder.getChildFile (baseName + " - " + loc (request.motif->name) + ".mp4");
    for (int i = 2; suggested.exists() || s->queue.isWriting (suggested); ++i)
        suggested = folder.getChildFile (baseName + " - " + loc (request.motif->name) + " " + juce::String (i) + ".mp4");

    chooser = std::make_unique<juce::FileChooser> (loc ("Enregistrer la vidéo"), suggested, "*.mp4");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, request, sound = s->sound] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        auto* target = studio();
        if (file == juce::File() || target == nullptr)
            return;
        if (! file.hasFileExtension ("mp4"))
            file = file.withFileExtension ("mp4");
        if (target->queue.isWriting (file))
        {
            notice.setText (loc ("Un rendu écrit déjà ce fichier."), juce::dontSendNotification);
            return;
        }
        notice.setText ({}, juce::dontSendNotification);
        target->queue.add (sound, request, file);
    });
}

void VideoWidget::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &processor->getVideoStudio().restored)
    {
        refreshControls();
        updatePreview();
        return;
    }
    const auto items = processor->getVideoStudio().queue.getItems();
    clearButton.setVisible (std::any_of (items.begin(), items.end(), [] (const auto& i)
    {
        return i.status != video::RenderQueue::Status::waiting && i.status != video::RenderQueue::Status::running;
    }));
    if (std::exchange (anyRender, ! items.empty()) != anyRender)
        resized(); // the settings make room for the list
    queueList->setSize (queueView.getMaximumVisibleWidth(), queueList->getHeight());
    queueList->refresh();
}

// -- Layout ---------------------------------------------------------------------------------------

void VideoWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    if (dragOver)
    {
        g.setColour (colours::accent);
        g.drawRect (getLocalBounds().reduced (2), 2);
    }
}

void VideoWidget::resized()
{
    auto area = getLocalBounds().reduced (10, 8);

    auto top = area.removeFromTop (26);
    title.setBounds (top.removeFromLeft (60));
    soundButton.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (8);
    if (tempoSlider.isVisible())
    {
        tempoSlider.setBounds (top.removeFromRight (124));
        tempoLabel.setBounds (top.removeFromRight (48));
    }
    notice.setBounds (top.removeFromRight (top.getWidth() / 2));
    soundLabel.setBounds (top);
    area.removeFromTop (8);

    auto side = area.removeFromRight (juce::jlimit (220, 300, area.getWidth() * 3 / 10));
    area.removeFromRight (10);
    // Under the preview, which keeps most of the room.
    library.setBounds (area.removeFromBottom (MotifLibrary::heightFor (area.getWidth(), area.getHeight() * 9 / 20)));
    area.removeFromBottom (8);

    auto tabs = side.removeFromTop (24);
    motifTab.setBounds (tabs.removeFromLeft (tabs.getWidth() / 2).withTrimmedRight (2));
    effectsTab.setBounds (tabs.withTrimmedLeft (2));
    side.removeFromTop (8);
    // The settings scroll, what follows them stays in sight.
    settingsView.setBounds (side.removeFromTop (side.getHeight() - 94 - (anyRender ? juce::jlimit (44, 126, side.getHeight() / 4) : 0)));
    side.removeFromTop (8);
    layoutPages();

    auto row = [&side] (int height = 24)
    {
        const auto r = side.removeFromTop (height);
        side.removeFromTop (5);
        return r;
    };
    auto format = row();
    formatLabel.setBounds (format.removeFromLeft (76));
    formatBox.setBounds (format);
    auto actions = row (26);
    rateBox.setBounds (actions.removeFromLeft (76));
    actions.removeFromLeft (6);
    renderButton.setBounds (actions);
    side.removeFromTop (4);
    auto queueRow = row (20);
    clearButton.setBounds (queueRow.removeFromRight (90));
    queueLabel.setBounds (queueRow);
    queueView.setBounds (side);
    if (queueList != nullptr)
        queueList->setSize (queueView.getMaximumVisibleWidth(), queueList->getHeight());

    auto transport = area.removeFromBottom (26);
    playButton.setBounds (transport.removeFromLeft (64));
    timeLabel.setBounds (transport.removeFromRight (90));
    positionSlider.setBounds (transport);
    area.removeFromBottom (6);
    preview.setBounds (area);
    updatePreview();
}

} // namespace mbox
