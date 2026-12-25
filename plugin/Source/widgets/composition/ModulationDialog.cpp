#include "ModulationDialog.h"

#include "../SoundSupport.h"
#include "../TonalMapComponent.h"
#include "../TonalMapWidget.h"
#include "../Widget.h"

namespace mbox::composition
{

namespace
{
    juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }
    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    using theory::ModulationTechnique;

    juce::Colour techniqueColour (ModulationTechnique t)
    {
        switch (t)
        {
            case ModulationTechnique::DiatonicPivot:  return juce::Colour (0xff64b5f6);
            case ModulationTechnique::ChromaticPivot: return juce::Colour (0xff81c784);
            case ModulationTechnique::Enharmonic:     return juce::Colour (0xffce93d8);
            case ModulationTechnique::ChromaticShift: return juce::Colour (0xffffb74d);
            case ModulationTechnique::CommonTone:     return juce::Colour (0xfff06292);
            case ModulationTechnique::DominantChain:  return juce::Colour (0xffffd54f);
            case ModulationTechnique::ViaKey:         return juce::Colour (0xff4dd0e1);
            case ModulationTechnique::Direct:         return juce::Colour (0xff90a4ae);
        }
        return colours::text;
    }

    /** The 24 keys, chromatic order, major then minor on each tonic. */
    std::vector<theory::Key> allKeys()
    {
        std::vector<theory::Key> keys;
        for (int t = 0; t < 12; ++t)
            for (const auto mode : { theory::Mode::Major, theory::Mode::Minor })
                keys.push_back ({ theory::PitchClass (t), mode });
        return keys;
    }

    int keyIndex (const theory::Key& k)
    {
        return k.tonic.convertedTo (theory::kDefaultDivisions).value() * 2 + (k.mode == theory::Mode::Minor ? 1 : 0);
    }

    constexpr int kRelatedBase = 100; // ids of the related keys in "vers" (the same key also sits in the full list)

    juce::String numeralOf (const theory::ModulationStep& s)
    {
        return s.alsoIn ? utf8 (s.alsoIn->numeral() + "=" + s.roman.numeral()) : utf8 (s.roman.numeral());
    }
} // namespace

// ---------------------------------------------------------------------------
int insertModulationPlan (AppState& state, const theory::ModulationPlan& plan, ChordTextPlacement placement, int ticks)
{
    if (plan.steps.empty())
        return 0;

    const int n = state.getDivisions();
    const auto voiced = theory::voicePlan (plan, n);

    int index = static_cast<int> (state.getProgression().size());
    if (placement == ChordTextPlacement::replace)
        index = 0;
    else if (placement == ChordTextPlacement::afterSelected && state.getSelectedChord() != nullptr)
        index = state.getSelectedChordIndex() + 1;

    // Already on the departure tonic: start from the next chord.
    std::size_t first = 0;
    if (placement != ChordTextPlacement::replace && index > 0 && plan.pivotIndex > 0)
    {
        const auto& before = state.getProgression()[static_cast<std::size_t> (index - 1)];
        const theory::Chord start (voiced[0].root, plan.steps[0].roman.chord.quality());
        if (before.chord.pitchClasses() == start.pitchClasses())
            first = 1;
    }

    std::vector<ProgressionChord> chords;
    for (std::size_t i = first; i < plan.steps.size(); ++i)
    {
        const auto& step = plan.steps[i];
        const auto& v = voiced[i];
        if (v.respelled && step.spelledBefore)
        {
            // Two spellings, two chords: the old key's, then the new key's.
            const int half = juce::jmax (ProgressionChord::kMinTicks, (ticks > 0 ? ticks : state.getTimeSignature().barTicks()) / 2);
            chords.push_back ({ theory::Chord (v.root, step.spelledBefore->chord.quality()), v.notes,
                                step.spelledBefore->numeral(), step.spelledBefore->symbol(), half, {} });
            chords.push_back ({ theory::Chord (*v.respelledRoot, step.roman.chord.quality()), *v.respelled,
                                step.roman.numeral(), step.roman.symbol(), half, {} });
            continue;
        }
        const auto& written = step.spelledBefore ? *step.spelledBefore : step.roman;
        chords.push_back ({ theory::Chord (v.root, written.chord.quality()), v.notes,
                            numeralOf (step).toStdString(), written.symbol(), ticks, {} });
    }

    const int count = static_cast<int> (chords.size());
    const AppState::NamedUndoStep step (state, "ins\xc3\xa9rer une modulation");
    if (placement == ChordTextPlacement::replace)
    {
        state.clearProgression();
        state.appendChords (std::move (chords));
    }
    else if (index >= static_cast<int> (state.getProgression().size()))
        state.appendChords (std::move (chords));
    else
        for (int k = 0; k < count; ++k)
            state.insertChord (index + k, std::move (chords[static_cast<std::size_t> (k)]));

    state.setSelectedChordIndex (index + count - 1);
    return count;
}

theory::Key keyAtInsertionPoint (const AppState& state, ChordTextPlacement placement)
{
    const auto home = TonalMapWidget::keyFromScale (state.getKey());
    const auto& progression = state.getProgression();

    std::size_t end = progression.size();
    if (placement == ChordTextPlacement::replace)
        end = 0;
    else if (placement == ChordTextPlacement::afterSelected && state.getSelectedChord() != nullptr)
        end = static_cast<std::size_t> (state.getSelectedChordIndex() + 1);
    if (end == 0)
        return home;

    std::vector<theory::Chord> chords;
    for (std::size_t i = 0; i < end && i < progression.size(); ++i)
        chords.push_back (progression[i].chord);
    const auto analysis = theory::analyseKeys (chords, home);
    return analysis.regions.empty() ? home : analysis.regions.back().key;
}

// ---------------------------------------------------------------------------
/** The plans, one row each: technique (coloured) and summary. */
class ModulationDialog::PlanList final : public juce::Component
{
public:
    std::function<void (int)> onSelect;

    void setPlans (const std::vector<theory::ModulationPlan>* p, int sel)
    {
        plans = p;
        selected = sel;
        repaint();
    }

    void setSelected (int s) { selected = s; repaint(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::background);
        if (plans == nullptr)
            return;
        for (int i = 0; i < rows(); ++i)
        {
            const auto& p = (*plans)[static_cast<std::size_t> (i)];
            auto r = juce::Rectangle<int> (0, i * kRow, getWidth(), kRow).reduced (4, 2);
            if (i == selected)
            {
                g.setColour (colours::accent.withAlpha (0.18f));
                g.fillRoundedRectangle (r.toFloat(), 5.0f);
                g.setColour (colours::accent.withAlpha (0.7f));
                g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 5.0f, 1.0f);
            }
            const auto c = techniqueColour (p.technique);
            g.setColour (c);
            g.fillEllipse (static_cast<float> (r.getX() + 8), static_cast<float> (r.getY() + 10), 8.0f, 8.0f);

            auto text = r.withTrimmedLeft (24).reduced (0, 3);
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.setColour (colours::text);
            g.drawText (utf8 (theory::techniqueName (p.technique)), text.removeFromTop (19), juce::Justification::centredLeft, true);
            g.setFont (juce::FontOptions (12.0f));
            g.setColour (colours::textDim);
            g.drawFittedText (utf8 (p.summary), text, juce::Justification::topLeft, 2, 0.9f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int row = e.y / kRow;
        if (plans != nullptr && row >= 0 && row < rows() && onSelect)
            onSelect (row);
    }

    static constexpr int kRow = 52;

private:
    int rows() const { return plans == nullptr ? 0 : static_cast<int> (plans->size()); }

    const std::vector<theory::ModulationPlan>* plans = nullptr;
    int selected = -1;
};

// ---------------------------------------------------------------------------
/** The chosen plan: chord chips under bands naming the key each belongs to. */
class ModulationDialog::PlanView final : public juce::Component
{
public:
    std::function<void (int)> onStepClicked;

    void setPlan (const theory::ModulationPlan* p, const std::vector<theory::VoicedStep>* v)
    {
        plan = p;
        voiced = v;
        repaint();
    }

    void flash (int step) { lit = step; repaint(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::background);
        if (plan == nullptr || plan->steps.empty())
            return;

        const auto& steps = plan->steps;
        const int count = static_cast<int> (steps.size());
        auto area = getLocalBounds().reduced (10, 8);

        // Title: technique, keys.
        auto titleRow = area.removeFromTop (22);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (techniqueColour (plan->technique));
        const auto name = utf8 (theory::techniqueName (plan->technique));
        g.drawText (name, titleRow, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (14.0f));
        g.setColour (colours::textDim);
        auto keysText = keyDisplayName (plan->from) + utf8 ("  \xe2\x86\x92  ") + keyDisplayName (plan->to);
        if (plan->via)
            keysText = keyDisplayName (plan->from) + utf8 ("  \xe2\x86\x92  ") + keyDisplayName (*plan->via) + utf8 ("  \xe2\x86\x92  ") + keyDisplayName (plan->to);
        g.drawText (keysText, titleRow, juce::Justification::centredRight);
        area.removeFromTop (8);

        const int gap = 8;
        const int chipW = juce::jlimit (56, 118, (area.getWidth() - gap * (count - 1)) / juce::jmax (1, count));
        const int totalW = chipW * count + gap * (count - 1);
        const int x0 = area.getX() + (area.getWidth() - totalW) / 2;
        chipBounds.clear();

        // Key bands: each run of chords labelled in one key; a chord heard in both keys sits under both.
        auto bandRow = area.removeFromTop (24);
        std::vector<std::pair<int, int>> runs; // first, last step
        for (int i = 0; i < count; ++i)
        {
            if (runs.empty() || ! (steps[(std::size_t) i].roman.key == steps[(std::size_t) runs.back().first].roman.key))
                runs.push_back ({ i, i });
            else
                runs.back().second = i;
        }
        for (std::size_t r = 0; r < runs.size(); ++r)
        {
            auto [a, b] = runs[r];
            // Extend the previous key over a pivot (heard in both).
            if (r + 1 < runs.size() && steps[(std::size_t) runs[r + 1].first].alsoIn)
                b = runs[r + 1].first;
            const int left = x0 + a * (chipW + gap);
            const int right = x0 + b * (chipW + gap) + chipW;
            const auto key = steps[(std::size_t) runs[r].first].roman.key;
            const bool up = r % 2 == 0;
            auto band = juce::Rectangle<int> (left, bandRow.getY() + (up ? 0 : 12), right - left, 11);
            g.setColour (r == 0 ? colours::textDim.withAlpha (0.45f) : techniqueColour (plan->technique).withAlpha (0.5f));
            g.fillRoundedRectangle (band.toFloat(), 3.0f);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (keyDisplayName (key), band, juce::Justification::centred, true);
        }
        area.removeFromTop (6);

        auto chipsRow = area.removeFromTop (juce::jmin (112, area.getHeight()));
        for (int i = 0; i < count; ++i)
        {
            const auto& s = steps[(std::size_t) i];
            auto chip = juce::Rectangle<int> (x0 + i * (chipW + gap), chipsRow.getY(), chipW, chipsRow.getHeight());
            chipBounds.push_back (chip);
            const bool pivot = i == plan->pivotIndex;
            const auto fc = functionColour (s.roman.function);

            g.setColour (i == lit ? fc.withAlpha (0.45f) : fc.withAlpha (0.16f));
            g.fillRoundedRectangle (chip.toFloat(), 7.0f);
            g.setColour (pivot ? techniqueColour (plan->technique) : fc.withAlpha (0.8f));
            g.drawRoundedRectangle (chip.toFloat().reduced (0.5f), 7.0f, pivot ? 2.6f : 1.2f);

            auto inner = chip.reduced (4, 6);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (utf8 (s.role), inner.removeFromTop (14), juce::Justification::centred, true);

            const auto& written = s.spelledBefore ? *s.spelledBefore : s.roman;
            const bool split = voiced != nullptr && (std::size_t) i < voiced->size() && (*voiced)[(std::size_t) i].respelled.has_value();
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (chipW < 80 ? 15.0f : 19.0f, juce::Font::bold));
            auto symbol = utf8 (written.symbol());
            if (s.spelledBefore && s.spelledBefore->symbol() != s.roman.symbol())
                symbol << utf8 (" = ") << utf8 (s.roman.symbol());
            g.drawFittedText (symbol, inner.removeFromTop (28), juce::Justification::centred, 1, 0.6f);

            g.setFont (juce::FontOptions (13.5f));
            if (s.alsoIn)
            {
                g.setColour (colours::textDim);
                g.drawText (utf8 (s.alsoIn->numeral()), inner.removeFromTop (18), juce::Justification::centred, true);
                g.setColour (techniqueColour (plan->technique));
                g.drawText (utf8 ("= ") + utf8 (s.roman.numeral()), inner.removeFromTop (18), juce::Justification::centred, true);
            }
            else
            {
                g.setColour (fc);
                g.drawText (utf8 (s.roman.numeral()), inner.removeFromTop (18), juce::Justification::centred, true);
            }
            if (split)
            {
                g.setColour (colours::secondary);
                g.setFont (juce::FontOptions (10.5f));
                g.drawText (utf8 ("2 accords"), inner.removeFromBottom (14), juce::Justification::centred, true);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (std::size_t i = 0; i < chipBounds.size(); ++i)
            if (chipBounds[i].contains (e.getPosition()) && onStepClicked)
                onStepClicked (static_cast<int> (i));
    }

private:
    const theory::ModulationPlan* plan = nullptr;
    const std::vector<theory::VoicedStep>* voiced = nullptr;
    std::vector<juce::Rectangle<int>> chipBounds;
    int lit = -1;
};

// ---------------------------------------------------------------------------
ModulationDialog::ModulationDialog (AppState& s, std::optional<theory::Key> target, ChordTextPlacement initialPlacement, int initialRhythm)
    : state (s), list (std::make_unique<PlanList>()), view (std::make_unique<PlanView>())
{
    const auto label = [this] (juce::Label& l, const char* text)
    {
        l.setText (utf8 (text), juce::dontSendNotification);
        l.setFont (juce::FontOptions (13.0f));
        l.setColour (juce::Label::textColourId, colours::textDim);
        l.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);
    };
    label (fromLabel, "De");
    label (toLabel, "vers");

    placementBox.addItem (utf8 ("À la fin de la progression"), 1);
    placementBox.addItem (utf8 ("Après l'accord sélectionné"), 2);
    placementBox.addItem (utf8 ("À la place de la progression"), 3);
    placementBox.setItemEnabled (2, state.getSelectedChord() != nullptr);
    auto id = initialPlacement == ChordTextPlacement::replace ? 3 : initialPlacement == ChordTextPlacement::afterSelected ? 2 : 1;
    if (state.getSelectedChord() != nullptr && state.getSelectedChordIndex() + 1 < static_cast<int> (state.getProgression().size())
        && initialPlacement == ChordTextPlacement::append)
        id = 2; // a chord in the middle is selected: modulate from there
    if (id == 2 && state.getSelectedChord() == nullptr)
        id = 1;
    placementBox.setSelectedId (id, juce::dontSendNotification);
    placementBox.onChange = [this]
    {
        selectKey (fromBox, keyAtInsertionPoint (state, placement()));
        fillTargetBox();
        updatePlans();
    };
    addAndMakeVisible (placementBox);

    rhythmBox.addItem (utf8 ("Un accord par mesure"), 1);
    rhythmBox.addItem (utf8 ("Deux accords par mesure"), 2);
    rhythmBox.setSelectedId (initialRhythm == 2 ? 2 : 1, juce::dontSendNotification);
    addAndMakeVisible (rhythmBox);

    fillKeyBoxes();
    selectKey (fromBox, keyAtInsertionPoint (state, placement()));
    fillTargetBox();
    if (target && ! (*target == *chosenKey (fromBox)))
        selectKey (toBox, *target);
    fromBox.onChange = [this] { const auto keep = chosenKey (toBox); fillTargetBox(); if (keep) selectKey (toBox, *keep); updatePlans(); };
    toBox.onChange = [this] { updatePlans(); };
    addAndMakeVisible (fromBox);
    addAndMakeVisible (toBox);

    list->onSelect = [this] (int i) { selectPlan (i); };
    addAndMakeVisible (*list);
    view->onStepClicked = [this] (int i) { playStep (i); };
    addAndMakeVisible (*view);

    explanation.setFont (juce::FontOptions (14.0f));
    explanation.setColour (juce::Label::textColourId, colours::text);
    explanation.setJustificationType (juce::Justification::topLeft);
    explanation.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (explanation);

    tuningNote.setFont (juce::FontOptions (13.0f));
    tuningNote.setColour (juce::Label::textColourId, colours::secondary);
    tuningNote.setJustificationType (juce::Justification::topLeft);
    tuningNote.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (tuningNote);

    playButton.setTooltip (utf8 ("Joue le plan de modulation (un clic sur un accord le joue seul)"));
    playButton.onClick = [this] { play(); };
    addAndMakeVisible (playButton);
    insertButton.setColour (juce::TextButton::buttonColourId, colours::accent.withAlpha (0.35f));
    insertButton.setTooltip (utf8 ("Écrit les accords du plan dans la composition"));
    insertButton.onClick = [this] { insert(); };
    addAndMakeVisible (insertButton);
    closeButton.onClick = [this] { close(); };
    addAndMakeVisible (closeButton);

    placementBox.setTooltip (utf8 ("Où écrire la modulation ; la tonalité de départ est celle qu'on entend à cet endroit"));
    rhythmBox.setTooltip (utf8 ("Durée de chaque accord du plan"));

    setSize (900, 560);
    updatePlans();
    state.addListener (this);
}

ModulationDialog::~ModulationDialog()
{
    state.removeListener (this);
}

void ModulationDialog::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0)
        selectPlan (selected); // voiced again in the new tuning
    if ((changes & AppState::selectionChanged) != 0)
        placementBox.setItemEnabled (2, state.getSelectedChord() != nullptr);
}

void ModulationDialog::fillKeyBoxes()
{
    fromBox.clear (juce::dontSendNotification);
    const auto keys = allKeys();
    for (std::size_t i = 0; i < keys.size(); ++i)
        fromBox.addItem (keyDisplayName (keys[i]), static_cast<int> (i) + 1);
}

void ModulationDialog::fillTargetBox()
{
    toBox.clear (juce::dontSendNotification);
    const auto from = chosenKey (fromBox).value_or (theory::Key { theory::PitchClass (0), theory::Mode::Major });
    toBox.addSectionHeading (utf8 ("Tonalités voisines"));
    for (const auto& r : theory::relatedKeys (from))
        toBox.addItem (keyDisplayName (r.key) + "  (" + utf8 (r.description) + ")", kRelatedBase + 1 + keyIndex (r.key));
    toBox.addSeparator();
    toBox.addSectionHeading (utf8 ("Toutes les tonalités"));
    const auto keys = allKeys();
    for (std::size_t i = 0; i < keys.size(); ++i)
        toBox.addItem (keyDisplayName (keys[i]), static_cast<int> (i) + 1);
    toBox.setItemEnabled (keyIndex (from) + 1, false);

    // Default: the dominant (or the relative major of a minor key).
    const auto related = theory::relatedKeys (from);
    selectKey (toBox, related[from.mode == theory::Mode::Major ? 2 : 1].key);
}

std::optional<theory::Key> ModulationDialog::chosenKey (const juce::ComboBox& box) const
{
    const int id = box.getSelectedId();
    if (id <= 0)
        return std::nullopt;
    const auto keys = allKeys();
    const int index = (id - 1) % kRelatedBase;
    return index < static_cast<int> (keys.size()) ? std::optional (keys[static_cast<std::size_t> (index)]) : std::nullopt;
}

void ModulationDialog::selectKey (juce::ComboBox& box, const theory::Key& key)
{
    const int index = keyIndex (key);
    // Prefer the "related keys" entry when there is one.
    if (box.indexOfItemId (kRelatedBase + 1 + index) >= 0)
        box.setSelectedId (kRelatedBase + 1 + index, juce::dontSendNotification);
    else
        box.setSelectedId (index + 1, juce::dontSendNotification);
}

ChordTextPlacement ModulationDialog::placement() const
{
    switch (placementBox.getSelectedId())
    {
        case 2:  return ChordTextPlacement::afterSelected;
        case 3:  return ChordTextPlacement::replace;
        default: return ChordTextPlacement::append;
    }
}

int ModulationDialog::ticksPerChord() const
{
    return rhythmBox.getSelectedId() == 2 ? juce::jmax (ProgressionChord::kMinTicks, state.getTimeSignature().barTicks() / 2) : 0;
}

void ModulationDialog::updatePlans()
{
    const auto from = chosenKey (fromBox), to = chosenKey (toBox);
    plans = from && to ? theory::modulationPlans (*from, *to, 8) : std::vector<theory::ModulationPlan> {};
    list->setPlans (&plans, -1);
    selectPlan (plans.empty() ? -1 : 0);
}

void ModulationDialog::selectPlan (int index)
{
    selected = index;
    list->setSelected (index);
    if (index < 0 || index >= static_cast<int> (plans.size()))
    {
        voiced.clear();
        view->setPlan (nullptr, nullptr);
        explanation.setText ({}, juce::dontSendNotification);
        tuningNote.setText ({}, juce::dontSendNotification);
        insertButton.setEnabled (false);
        playButton.setEnabled (false);
        return;
    }

    const auto& plan = plans[static_cast<std::size_t> (index)];
    const int n = state.getDivisions();
    voiced = theory::voicePlan (plan, n);
    view->setPlan (&plan, &voiced);
    explanation.setText (utf8 (plan.explanation), juce::dontSendNotification);

    // What the tuning does to the plan.
    juce::String note;
    const bool enharmonic = std::any_of (plan.steps.begin(), plan.steps.end(), [] (const theory::ModulationStep& s) { return s.spelledBefore.has_value(); });
    for (std::size_t i = 0; i < voiced.size(); ++i)
        if (voiced[i].respelled)
        {
            const auto& a = voiced[i].notes;
            const auto& b = *voiced[i].respelled;
            int moved = 0, by = 0;
            for (std::size_t k = 0; k < a.size() && k < b.size(); ++k)
                if (a[k] != b[k])
                {
                    ++moved;
                    by = b[k] - a[k];
                }
            note << "En " << n << "-TET, les deux orthographes ne sont plus les m" << utf8 ("ê") << "mes notes : "
                 << utf8 (plan.steps[i].spelledBefore->symbol()) << " (" << utf8 (plan.steps[i].spelledBefore->numeral()) << ") et "
                 << utf8 (plan.steps[i].roman.symbol()) << " (" << utf8 (plan.steps[i].roman.numeral()) << ") diff" << utf8 ("è") << "rent de "
                 << moved << (moved > 1 ? " notes" : " note") << " (" << utf8 (voiced[i].slide) << ")" << utf8 (". L'accord pivot est donc écrit deux fois : ")
                 << (moved > 1 ? "les voix glissent" : "la voix glisse") << " d'" << (std::abs (by) > 1 ? juce::String (std::abs (by)) + " pas" : juce::String ("un pas"))
                 << (by > 0 ? " vers le haut" : " vers le bas") << utf8 (" (un diésis) : l'enharmonie, exacte en 12-TET, devient un mouvement audible.");
            break;
        }
    if (note.isEmpty() && n != theory::kDefaultDivisions)
        note << utf8 ("Accords réalisés en ") << n << utf8 ("-TET, chaque note placée selon son nom (sol♯ et la♭ sur la chaîne de quintes)")
             << (enharmonic ? utf8 (" : ici les deux lectures de l'accord pivot tombent sur les mêmes notes.") : juce::String ("."));
    tuningNote.setText (note, juce::dontSendNotification);

    insertButton.setEnabled (true);
    playButton.setEnabled (true);
    resized();
}

void ModulationDialog::playStep (int step)
{
    if (step < 0 || step >= static_cast<int> (voiced.size()))
        return;
    if (soundSource == nullptr)
        return;
    stopAllNotes (*soundSource);
    const auto& v = voiced[static_cast<std::size_t> (step)];
    playNotes (*soundSource, state, v.notes, std::nullopt, 0.75f, 0.0, v.respelled ? 0.7 : 1.4);
    if (v.respelled)
        playNotes (*soundSource, state, *v.respelled, std::nullopt, 0.75f, 0.75, 1.0);
    view->flash (step);
}

void ModulationDialog::play()
{
    if (voiced.empty() || soundSource == nullptr)
        return;
    if (beforeInsert)
        beforeInsert();
    stopAllNotes (*soundSource);
    const double beat = 0.95;
    double t = 0.0;
    for (const auto& v : voiced)
    {
        if (v.respelled)
        {
            playNotes (*soundSource, state, v.notes, std::nullopt, 0.75f, t, beat * 0.5);
            playNotes (*soundSource, state, *v.respelled, std::nullopt, 0.75f, t + beat * 0.5, beat * 0.5);
        }
        else
            playNotes (*soundSource, state, v.notes, std::nullopt, 0.75f, t, beat * 0.95);
        t += beat;
    }
}

void ModulationDialog::insert()
{
    if (selected < 0 || selected >= static_cast<int> (plans.size()))
        return;
    if (beforeInsert)
        beforeInsert();

    const auto& plan = plans[static_cast<std::size_t> (selected)];
    const auto where = placement();
    const int count = insertModulationPlan (state, plan, where, ticksPerChord());
    juce::String summary;
    summary << utf8 ("Modulation vers ") << keyDisplayName (plan.to) << " (" << utf8 (theory::techniqueName (plan.technique)) << ") : "
            << count << (count > 1 ? utf8 (" accords insérés") : utf8 (" accord inséré"));
    if (onInserted)
        onInserted (plan.to, where, rhythmBox.getSelectedId(), summary);
    close();
}

void ModulationDialog::close()
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState (0);
}

void ModulationDialog::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);
}

void ModulationDialog::resized()
{
    auto area = getLocalBounds().reduced (12);

    auto top = area.removeFromTop (28);
    fromLabel.setBounds (top.removeFromLeft (28));
    top.removeFromLeft (4);
    fromBox.setBounds (top.removeFromLeft (130).reduced (0, 1));
    toLabel.setBounds (top.removeFromLeft (40));
    top.removeFromLeft (4);
    toBox.setBounds (top.removeFromLeft (250).reduced (0, 1));
    rhythmBox.setBounds (top.removeFromRight (180).reduced (0, 1));
    top.removeFromRight (8);
    placementBox.setBounds (top.removeFromRight (220).reduced (0, 1));
    area.removeFromTop (10);

    auto buttons = area.removeFromBottom (28);
    closeButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    insertButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (8);
    playButton.setBounds (buttons.removeFromRight (100));
    area.removeFromBottom (10);

    auto left = area.removeFromLeft (juce::jlimit (240, 340, area.getWidth() / 3));
    list->setBounds (left);
    area.removeFromLeft (10);

    view->setBounds (area.removeFromTop (juce::jmin (190, area.getHeight() / 2)));
    area.removeFromTop (10);
    const int textHeight = juce::jmax (70, area.getHeight() - (tuningNote.getText().isEmpty() ? 0 : 74));
    explanation.setBounds (area.removeFromTop (juce::jmin (textHeight, 96)));
    area.removeFromTop (6);
    tuningNote.setBounds (area.removeFromTop (juce::jmin (area.getHeight(), 74)));
}

juce::Component::SafePointer<juce::DialogWindow> ModulationDialog::launch (juce::Component& parent, std::unique_ptr<ModulationDialog> dialog)
{
    dialog->soundSource = &parent;
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (dialog.release());
    options.dialogTitle = utf8 ("Planifier une modulation");
    options.dialogBackgroundColour = colours::panel;
    options.componentToCentreAround = &parent;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    juce::Component::SafePointer<juce::DialogWindow> window (options.launchAsync());
    if (window != nullptr)
        window->setResizeLimits (760, 460, 1500, 900);
    return window;
}

} // namespace mbox::composition
