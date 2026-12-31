#include "TonalMapWidget.h"
#include "composition/ChordTextDialog.h"
#include "composition/ModulationDialog.h"

namespace mbox
{

TonalMapWidget::TonalMapWidget (AppState& s) : Widget (s), strip (s)
{
    map.onChordChosen = [this] (const theory::RomanChord& rc)
    {
        const auto index = state.appendChord (toProgressionChord (rc));
        state.setSelectedChordIndex (index);
        playNotes (*this, state, state.getProgression()[static_cast<std::size_t> (index)].notes, std::nullopt, 0.75f, 0.0, 2.0);
    };

    map.onPatternAdd = [this] (const std::vector<theory::RomanChord>& chords)
    {
        int last = -1;
        for (const auto& rc : chords)
            last = state.appendChord (toProgressionChord (rc));
        state.setSelectedChordIndex (last);
    };

    map.onPatternPlay = [this] (const std::vector<theory::RomanChord>& chords)
    {
        stopAllNotes (*this);
        const double step = 0.9;
        for (std::size_t i = 0; i < chords.size(); ++i)
            playNotes (*this, state, toProgressionChord (chords[i]).notes, std::nullopt, 0.75f,
                       step * static_cast<double> (i), step * 0.95);
    };

    map.onKeyRequested = [this] (const theory::Key& k) { requestKey (k); };

    map.onModulationPlanRequested = [this] (std::optional<theory::Key> target)
    {
        if (modulationWindow != nullptr)
            delete modulationWindow.getComponent();
        modulationWindow = composition::ModulationDialog::launch (
            *this, std::make_unique<composition::ModulationDialog> (state, target, composition::ChordTextPlacement::append, 1));
    };

    strip.onZoneClicked = [this] (int zone)
    {
        if (zone >= 0 && zone < static_cast<int> (zoneKeys.size()))
            requestKey (zoneKeys[static_cast<std::size_t> (zone)]);
    };

    strip.chipColour = [this] (const ProgressionChord& c)
    {
        auto rc = findInKey (c);
        if (! rc)
            rc = theory::spellInKey (map.getKey(), theory::Chord (c.chord.root().convertedTo (theory::kDefaultDivisions),
                                                                  c.chord.quality()));
        return rc ? functionColour (rc->function) : colours::textDim;
    };

    map.onAnalysisToggled = [this] (bool on) { setAnalysing (on); };
    map.onTraceChordClicked = [this] (const theory::RomanChord& rc)
    {
        // The next place of this chord in the progression, from the current one on.
        const int count = journeyLast - journeyFirst + 1;
        const int from = journeyCurrent >= 0 ? journeyCurrent + 1 : journeyFirst;
        for (int k = 0; k < count; ++k)
        {
            const int i = journeyFirst + (from - journeyFirst + k) % count;
            const auto placed = theory::placeOnMap (journey.steps[static_cast<std::size_t> (i)], map.getKey());
            if (placed && placed->chord.root() == rc.chord.root() && placed->degree == rc.degree && placed->origin == rc.origin
                && placed->targetDegree == rc.targetDegree && placed->special == rc.special)
            {
                goToChord (i);
                return;
            }
        }
    };
    map.onTraceKeyClicked = [this] (const theory::Key& k)
    {
        for (const auto& region : journey.regions)
            if (region.key == k)
            {
                stopPlaying();
                showJourney (region.first, region.last, -1);
                return;
            }
    };

    journeyPanel.onSourceChosen = [this] { stopPlaying(); refreshJourney (false); };
    journeyPanel.onChordClicked = [this] (int chord) { goToChord (chord); };
    journeyPanel.onRangeChosen  = [this] (int first, int last) { stopPlaying(); showJourney (first, last, -1); };
    journeyPanel.onWholePath    = [this] { stopPlaying(); showJourney (0, static_cast<int> (journey.steps.size()) - 1, -1); };
    journeyPanel.onPlayStop     = [this] { if (playing) stopPlaying(); else playFromHere(); };
    journeyPanel.onStep = [this] (int delta)
    {
        if (journeyLast < journeyFirst)
            return;
        const int next = journeyCurrent >= 0 ? journeyCurrent + delta : (delta > 0 ? journeyFirst : journeyLast);
        goToChord (juce::jlimit (journeyFirst, journeyLast, next));
    };

    addAndMakeVisible (map);
    map.onTimelineToggled   = [this] { resized(); };
    timeline.onChordClicked = [this] (int chord) { goToChord (chord); };
    timeline.onRangeChosen  = journeyPanel.onRangeChosen;
    addChildComponent (journeyPanel);
    addChildComponent (timeline);
    addAndMakeVisible (strip);
    addAndMakeVisible (soundBox); // over the right end of the map's toolbar

    syncKey();
}

TonalMapWidget::~TonalMapWidget()
{
    if (modulationWindow != nullptr)
        delete modulationWindow.getComponent();
}

// ---------------------------------------------------------------------------
// "Analyse" mode
// ---------------------------------------------------------------------------

void TonalMapWidget::setAnalysing (bool on)
{
    if (on == analysing)
        return;
    stopPlaying();
    analysing = on;
    strip.setVisible (! on);
    journeyPanel.setVisible (on);

    if (on)
    {
        map.setModeNotes (std::nullopt, {});
        syncSpaces();
        refreshJourney (false);
    }
    else
    {
        map.setTrace (std::nullopt);
        keepHome = true; // the key itself has not changed
        syncKey();
        keepHome = false;
    }
    resized();
}

bool TonalMapWidget::syncSpaces()
{
    std::vector<TonalJourneyPanel::Space> spaces;
    const auto add = [&] (int id) { spaces.push_back ({ id, juce::String::fromUTF8 (state.getSpaceName (id).c_str()) }); };
    add (Project::kPiece);
    for (const auto& s : state.getProject().sections)
        add (s.id);
    return journeyPanel.setSpaces (std::move (spaces));
}

bool TonalMapWidget::isJourneyOpen() const
{
    return journeyPanel.getSource() == nullptr && journeyPanel.getSpace().value_or (state.getCurrentSpace()) == state.getCurrentSpace();
}

bool TonalMapWidget::isJourneyUpToDate (const SpaceContent& content) const
{
    return content.progression == journeyChords && journeyKey == keyFromScale (content.key) && content.timeSignature == journeyMeter;
}

void TonalMapWidget::refreshJourney (bool keepPosition)
{
    const auto* famous = journeyPanel.getSource();
    const auto previousCount = journey.steps.size();
    auto home = analysisHome;
    auto meter = state.getTimeSignature();
    journeyKey.reset();

    if (famous != nullptr)
    {
        home = theory::keyForProgression (*famous, keyFromScale (state.getKey()));
        journeyChords = composition::voiceTypedChords (state, theory::realiseFamous (*famous, home.tonic, state.getTimeSignature()), {});
    }
    else if (const auto space = journeyPanel.getSpace())
    {
        const auto content = state.getSpaceContent (*space);
        journeyChords = content->progression;
        home = keyFromScale (content->key);
        meter = content->timeSignature;
        journeyKey = home;
    }
    else
    {
        journeyChords = state.getProgression();
    }
    journeyMeter = meter;

    std::vector<theory::JourneyChord> chords;
    std::vector<juce::String> symbols;
    for (const auto& c : journeyChords)
    {
        std::optional<theory::PitchClass> bass;
        if (! c.notes.empty())
            bass = theory::PitchClass::fromNote (c.notes.front(), state.getDivisions());
        chords.push_back ({ c.chord, bass, c.ticks });
        symbols.push_back (juce::String::fromUTF8 ((c.symbol.empty() ? c.chord.symbol() : c.symbol).c_str()));
    }
    journey = theory::traceJourney (chords, home, meter);
    timeline.setJourney (journey, symbols);
    journeyPanel.setJourney (journey, std::move (symbols));

    if (keepPosition && journey.steps.size() == previousCount)
        showJourney (journeyFirst, journeyLast, journeyCurrent);
    else
        showJourney (0, static_cast<int> (journey.steps.size()) - 1, -1);
}

void TonalMapWidget::showJourney (int first, int last, int current)
{
    journeyFirst = first;
    journeyLast = last;
    journeyCurrent = current;

    // The map of the key the chord is in. The whole path: the key it starts in; a passage: the
    // one it arrives in (a ii-V-I that begins on a pivot is read in its new key).
    const bool whole = first == 0 && last == static_cast<int> (journey.steps.size()) - 1;
    const int keyChord = current >= 0 ? current : (whole ? first : last);
    TonalMapComponent::Trace trace;
    const auto stepAt = [this] (int i) -> const theory::JourneyStep& { return journey.steps[static_cast<std::size_t> (i)]; };
    const auto key = journey.steps.empty() ? journeyKey.value_or (keyFromScale (state.getKey())) : stepAt (keyChord).reading.key;
    map.setKey (key);

    for (int i = first; i <= last; ++i)
        trace.stops.push_back ({ theory::placeOnMap (stepAt (i), key), stepAt (i).move, i + 1 });
    trace.current = current >= 0 ? current - first : -1;
    for (const auto& region : journey.regions)
        trace.keys.push_back (region.key);
    map.setTrace (std::move (trace));
    timeline.setPosition (first, last, current);
    journeyPanel.setPosition (first, last, current, playing);
}

void TonalMapWidget::goToChord (int chord)
{
    if (! juce::isPositiveAndBelow (chord, static_cast<int> (journey.steps.size())))
        return;
    stopPlaying();
    const bool inside = chord >= journeyFirst && chord <= journeyLast;
    showJourney (inside ? journeyFirst : 0, inside ? journeyLast : static_cast<int> (journey.steps.size()) - 1, chord);
    playNotes (*this, state, journeyChords[static_cast<std::size_t> (chord)].notes, std::nullopt, 0.75f, 0.0, 1.6);
    if (isJourneyOpen())
        state.setSelectedChordIndex (chord);
}

void TonalMapWidget::playFromHere()
{
    if (journeyLast < journeyFirst)
        return;
    stopAllNotes (*this);
    playing = true;
    const bool atEnd = journeyCurrent == journeyLast;
    journeyCurrent = (journeyCurrent >= 0 && ! atEnd ? journeyCurrent : journeyFirst) - 1;
    timerCallback();
}

void TonalMapWidget::timerCallback()
{
    if (journeyCurrent >= journeyLast)
    {
        stopPlaying();
        return;
    }

    // The durations written, at 120 quarter notes a minute; long chords are cut short: it is the path that matters.
    const auto next = static_cast<std::size_t> (journeyCurrent + 1);
    const double seconds = juce::jlimit (0.35, 1.5, 0.5 * journey.steps[next].ticks / theory::kTicksPerQuarter);
    playNotes (*this, state, journeyChords[next].notes, std::nullopt, 0.75f, 0.0, seconds * 0.95);
    showJourney (journeyFirst, journeyLast, static_cast<int> (next));
    startTimer (juce::roundToInt (seconds * 1000.0));
}

void TonalMapWidget::stopPlaying()
{
    stopTimer();
    if (! playing)
        return;
    playing = false;
    stopAllNotes (*this);
    journeyPanel.setPosition (journeyFirst, journeyLast, journeyCurrent, false);
}

void TonalMapWidget::visibilityChanged()
{
    if (! isVisible())
        stopPlaying();
}

void TonalMapWidget::requestKey (const theory::Key& k)
{
    // Keep the kind of minor scale already chosen (harmonic, melodic...) when staying in minor.
    const auto& current = state.getKey().type();
    const bool currentMinor = keyFromScale (state.getKey()).mode == theory::Mode::Minor;
    const auto& type = k.mode == theory::Mode::Major ? theory::scales::major
                     : (currentMinor ? current : theory::scales::harmonicMinor);
    keepHome = true;
    state.setKey (k.tonic.convertedTo (state.getDivisions()), type);
    keepHome = false;
}

ProgressionChord TonalMapWidget::toProgressionChord (const theory::RomanChord& rc) const
{
    const int n = state.getDivisions();
    if (const auto x = theory::extendChord (rc, map.getExtension()))
        return { theory::Chord (x->base.root().convertedTo (n), x->base.quality()),
                 theory::extendedVoicing (rc, map.getExtension(), n, 48),
                 x->numeral,
                 x->symbol };

    return { theory::Chord (rc.chord.root().convertedTo (n), rc.chord.quality()),
             rc.voicingIn (n, 48),
             rc.numeral(),
             rc.symbol() };
}

theory::Key TonalMapWidget::keyFromScale (const theory::Scale& scale)
{
    const auto steps = scale.type().stepsIn (theory::kDefaultDivisions);
    const bool minorThird = std::find (steps.begin(), steps.end(), 3) != steps.end()
                         && std::find (steps.begin(), steps.end(), 4) == steps.end();
    return { scale.tonic().convertedTo (theory::kDefaultDivisions),
             minorThird ? theory::Mode::Minor : theory::Mode::Major };
}

void TonalMapWidget::appStateChanged (AppState&, int changes)
{
    if (analysing)
    {
        if ((changes & AppState::projectChanged) && ! syncSpaces())
        {
            stopPlaying();
            refreshJourney (false);
            return;
        }

        // A chosen space is studied while another one is written: only its own changes matter.
        const auto space = journeyPanel.getSpace();
        const int read = AppState::keyChanged | AppState::progressionChanged | AppState::meterChanged | AppState::projectChanged;
        if (space && ! (changes & (AppState::tuningChanged | AppState::notationChanged)))
        {
            if ((changes & AppState::keyChanged) && state.getCurrentSpace() == *space)
                analysisHome = keyFromScale (state.getKey());
            if ((changes & read) && ! isJourneyUpToDate (*state.getSpaceContent (*space)))
            {
                stopPlaying();
                refreshJourney (true);
                return;
            }
            changes &= ~read;
        }

        if (changes & (AppState::keyChanged | AppState::tuningChanged | AppState::progressionChanged | AppState::meterChanged
                       | AppState::notationChanged))
        {
            stopPlaying();
            if (changes & AppState::keyChanged)
                analysisHome = keyFromScale (state.getKey());
            refreshJourney (true);
        }
        else if ((changes & AppState::selectionChanged) && ! playing && isJourneyOpen())
        {
            const int selected = state.getSelectedChordIndex();
            if (selected != journeyCurrent && selected >= journeyFirst && selected <= journeyLast)
                showJourney (journeyFirst, journeyLast, selected);
        }
        return;
    }

    if (changes & (AppState::keyChanged | AppState::tuningChanged))
        syncKey();
    else if (changes & (AppState::progressionChanged | AppState::selectionChanged))
        syncSelection();
}

void TonalMapWidget::syncKey()
{
    const auto key = keyFromScale (state.getKey());
    map.setKey (key);

    // A mode (Dorian, Lydian, Phrygian dominant...) is shown on the map of its major / minor key,
    // with its own chords marked. Plain major / minor scales and microtonal scales mark nothing.
    const auto& scale = state.getKey();
    const auto& type = scale.type();
    const bool plain = &type == &theory::scales::major || &type == &theory::scales::naturalMinor
                    || &type == &theory::scales::harmonicMinor || &type == &theory::scales::melodicMinor;
    if (! plain && type.divisions == theory::kDefaultDivisions)
    {
        auto notes = theory::PitchClassSet::withDivisions (theory::kDefaultDivisions);
        for (const auto& pc : scale.pitchClasses().toVector())
            notes.insert (pc.convertedTo (theory::kDefaultDivisions));
        const theory::Scale scale12 (scale.tonic().convertedTo (theory::kDefaultDivisions), type);
        map.setModeNotes (notes, juce::String::fromUTF8 ((theory::modes::noteNames (scale12).front() + " ").c_str())
                                     + juce::String::fromUTF8 (i18n::insideSentence (type.displayName()).c_str()));
    }
    else
    {
        map.setModeNotes (std::nullopt, {});
    }
    if (! keepHome || state.getProgression().empty())
        analysisHome = key;

    // Chords as generated first (so "i6/4" is the cadential 6/4), then every other inversion.
    allChords = theory::chordsInKey (key);
    const auto generated = allChords;
    for (const auto& rc : generated)
        for (int inv = 0; inv < rc.size(); ++inv)
            if (const auto v = rc.withInversion (inv); v.inversion == inv && inv != rc.inversion)
                allChords.push_back (v);

    syncSelection();
}

std::optional<theory::RomanChord> TonalMapWidget::findInKey (const ProgressionChord& c) const
{
    const auto root12 = c.chord.root().convertedTo (theory::kDefaultDivisions);
    for (const auto& rc : allChords)
        if (rc.chord.root() == root12 && &rc.chord.quality() == &c.chord.quality() && rc.numeral() == c.degree)
            return rc;
    return std::nullopt;
}

void TonalMapWidget::syncSelection()
{
    const auto& progression = state.getProgression();
    const auto mapKey = map.getKey();
    if (progression.empty())
        analysisHome = mapKey;

    std::vector<theory::Chord> chords;
    for (const auto& c : progression)
        chords.emplace_back (c.chord.root().convertedTo (theory::kDefaultDivisions), c.chord.quality());

    // Map highlights: the chord as labelled, else as the map's key hears it.
    std::vector<theory::RomanChord> selection;
    for (std::size_t i = 0; i < progression.size(); ++i)
    {
        if (auto rc = findInKey (progression[i]))
            selection.push_back (*rc);
        else if (auto heard = theory::spellInKey (mapKey, chords[i]))
            selection.push_back (*heard);
    }
    map.setSelection (selection);

    // Keys of the progression: bands, pivots and numerals in each chord's own key.
    std::vector<ProgressionStrip::KeyZone> zones;
    std::vector<ProgressionStrip::ChipStyle> styles;
    zoneKeys.clear();

    const auto analysis = theory::analyseKeys (chords, analysisHome);
    if (analysis.regions.size() >= 2)
    {
        for (const auto& region : analysis.regions)
        {
            const auto colour = region.key == mapKey ? functionColour (theory::HarmonicFunction::Tonic)
                                                     : juce::Colour (0xffffb74d);
            zones.push_back ({ region.first, region.last, keyDisplayName (region.key), colour });
            zoneKeys.push_back (region.key);
        }

        for (std::size_t r = 0; r < analysis.regions.size(); ++r)
        {
            const auto& region = analysis.regions[r];
            for (int i = region.first; i <= region.last; ++i)
            {
                const auto idx = static_cast<std::size_t> (i);
                const auto& reading = analysis.chords[idx];
                ProgressionStrip::ChipStyle style;
                style.colour = reading ? functionColour (reading->function) : colours::textDim;

                // The stored label when it is right in this key (it keeps the inversion), else the analysis'.
                const auto stored = theory::findChord (region.key, progression[idx].degree);
                if (stored && stored->chord == chords[idx])
                    style.label = juce::String::fromUTF8 (progression[idx].degree.c_str());
                else if (reading)
                    style.label = juce::String::fromUTF8 (reading->numeral().c_str());
                styles.push_back (style);
            }
        }

        // Pivots: "vi -> ii".
        for (std::size_t r = 1; r < analysis.regions.size(); ++r)
        {
            const auto& region = analysis.regions[r];
            if (! region.pivot)
                continue;
            const auto idx = static_cast<std::size_t> (*region.pivot);
            const auto before = theory::spellInKey (analysis.regions[r - 1].key, chords[idx]);
            const auto after  = theory::spellInKey (region.key, chords[idx]);
            if (before && after)
                styles[idx].label = juce::String::fromUTF8 ((before->numeral() + " \xE2\x86\x92 " + after->numeral()).c_str());
            styles[idx].pivot = true;
        }
    }

    strip.setAnalysis (std::move (zones), std::move (styles));
    strip.refresh();
}

void TonalMapWidget::resized()
{
    auto area = getLocalBounds();
    if (! analysing)
        strip.setBounds (area.removeFromBottom (84));
    map.setBounds (area);
    journeyPanel.setBounds (map.getSideArea());
    timeline.setVisible (map.showsTimeline());
    timeline.setBounds (map.getMapArea());
    soundBox.setBounds (toolbarControlsArea (area.reduced (10, 8).removeFromTop (TonalMapComponent::kToolbarRowHeight))
                            .removeFromRight (TonalMapComponent::kToolbarReserve - 10).reduced (0, 1));
}

void TonalMapWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
}

} // namespace mbox
