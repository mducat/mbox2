#include "EarTrainingWidget.h"

#include <mbox/theory/Modes.h>
#include <mbox/theory/NoteNaming.h>
#include <mbox/theory/Spelling.h>

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace ear = theory::ear;

namespace
{
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

    juce::FontOptions font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }

    const juce::Colour kRight { 0xff81c784 };
    const juce::Colour kWrong { 0xffe57373 };

    constexpr int kTopBarHeight = 38;
    constexpr int kQuestionHeight = 162;

    enum Tempo
    {
        tempoSlow = 1,
        tempoMedium = 2,
        tempoFast = 3
    };

    enum ChordMode
    {
        chordBlock = 1,
        chordArpeggio = 2
    };

    /** Shortcut key of an answer: 1..9, then 0. */
    juce::String shortcutOf (int index)
    {
        if (index < 9)
            return juce::String (index + 1);
        return index == 9 ? juce::String ("0") : juce::String();
    }
} // namespace

//==============================================================================
EarTrainingWidget::EarTrainingWidget (AppState& s) : Widget (s)
{
    setWantsKeyboardFocus (true);

    for (const auto e : { ear::Exercise::interval, ear::Exercise::chord, ear::Exercise::degree, ear::Exercise::cadence })
        exerciseBox.addItem (utf8 (ear::exerciseName (e)), static_cast<int> (e) + 1);
    exerciseBox.setSelectedId (1, juce::dontSendNotification);
    exerciseBox.setTooltip (u8 ("Ce qu'il faut reconnaître"));
    exerciseBox.onChange = [this]
    {
        rebuildLevelBox();
        updateOptionVisibility();
        newQuestion (false);
    };
    addAndMakeVisible (exerciseBox);

    levelBox.setTooltip (u8 ("Réponses proposées. Chaque niveau contient le précédent ; « Microtonal » ajoute les "
                             "intervalles que le 12-TET n'a pas (tierce neutre, quart de ton...) quand le tempérament les a."));
    levelBox.onChange = [this] { newQuestion (false); };
    addAndMakeVisible (levelBox);

    directionBox.addItem (u8 ("Montant"), static_cast<int> (ear::Direction::ascending) + 1);
    directionBox.addItem (u8 ("Descendant"), static_cast<int> (ear::Direction::descending) + 1);
    directionBox.addItem (u8 ("Harmonique"), static_cast<int> (ear::Direction::harmonic) + 1);
    directionBox.addItem (u8 ("Mélangé"), static_cast<int> (ear::Direction::mixed) + 1);
    directionBox.setSelectedId (static_cast<int> (ear::Direction::ascending) + 1, juce::dontSendNotification);
    directionBox.setTooltip (u8 ("Notes l'une après l'autre (vers l'aigu ou le grave) ou ensemble"));
    directionBox.onChange = [this] { newQuestion (false); };
    addChildComponent (directionBox);

    chordModeBox.addItem (u8 ("Plaqué"), chordBlock);
    chordModeBox.addItem (u8 ("Arpégé"), chordArpeggio);
    chordModeBox.setSelectedId (chordBlock, juce::dontSendNotification);
    chordModeBox.setTooltip (u8 ("Arpégé : les notes une à une, puis ensemble"));
    chordModeBox.onChange = [this] { newQuestion (false); };
    addChildComponent (chordModeBox);

    inversionsToggle.setTooltip (u8 ("La basse n'est pas toujours la fondamentale"));
    inversionsToggle.onClick = [this] { newQuestion (false); };
    addChildComponent (inversionsToggle);

    keyBox.addItem (u8 ("Tonalité de l'appli"), keyOfApp);
    keyBox.addItem (u8 ("Tonalité au hasard"), keyRandom);
    keyBox.setSelectedId (keyOfApp, juce::dontSendNotification);
    keyBox.setTooltip (u8 ("La tonalité de l'en-tête, ou une tonique et un mode (majeur / mineur) au hasard à chaque question"));
    keyBox.onChange = [this] { newQuestion (false); };
    addChildComponent (keyBox);

    tempoBox.addItem (u8 ("Lent"), tempoSlow);
    tempoBox.addItem (u8 ("Modéré"), tempoMedium);
    tempoBox.addItem (u8 ("Rapide"), tempoFast);
    tempoBox.setSelectedId (tempoMedium, juce::dontSendNotification);
    tempoBox.setTooltip (u8 ("Vitesse de lecture"));
    addAndMakeVisible (tempoBox);

    addAndMakeVisible (soundBox);

    listenButton.setTooltip (u8 ("Réécouter la question (Espace)"));
    listenButton.onClick = [this] { playQuestion (false); };
    addAndMakeVisible (listenButton);

    contextButton.setTooltip (u8 ("Réécouter la cadence qui installe la tonalité (T)"));
    contextButton.onClick = [this] { playContext(); };
    addChildComponent (contextButton);

    revealButton.setTooltip (u8 ("Donner la réponse (compte comme une erreur)"));
    revealButton.onClick = [this] { reveal(); };
    addAndMakeVisible (revealButton);

    nextButton.setTooltip (u8 ("Nouvelle question (Entrée)"));
    nextButton.onClick = [this] { newQuestion (true); };
    addAndMakeVisible (nextButton);

    autoNextToggle.setTooltip (u8 ("Passer à la question suivante après une bonne réponse"));
    addAndMakeVisible (autoNextToggle);

    resetButton.setTooltip (u8 ("Efface le score de cet exercice dans ce tempérament"));
    resetButton.onClick = [this]
    {
        currentStats().reset();
        repaint();
    };
    addAndMakeVisible (resetButton);

    rebuildLevelBox();
    updateOptionVisibility();
    newQuestion (false);
}

//==============================================================================
ear::Settings EarTrainingWidget::currentSettings() const
{
    ear::Settings s;
    s.exercise = static_cast<ear::Exercise> (juce::jmax (0, exerciseBox.getSelectedId() - 1));
    s.divisions = state.getDivisions();
    s.level = juce::jmax (1, levelBox.getSelectedId());
    s.direction = static_cast<ear::Direction> (juce::jmax (0, directionBox.getSelectedId() - 1));
    s.arpeggiate = chordModeBox.getSelectedId() == chordArpeggio;
    s.inversions = inversionsToggle.getToggleState();

    const auto& key = state.getKey();
    s.tonic = key.tonic();
    const auto steps = key.steps();
    s.minor = steps.size() >= 3 && steps[2] < state.getTuning().stepsFromSemitones (4);
    s.randomKey = keyBox.getSelectedId() == keyRandom;
    return s;
}

ear::Stats& EarTrainingWidget::currentStats()
{
    return stats[{ exerciseBox.getSelectedId(), state.getDivisions() }];
}

const ear::Stats& EarTrainingWidget::currentStats() const
{
    static const ear::Stats empty;
    const auto it = stats.find ({ exerciseBox.getSelectedId(), state.getDivisions() });
    return it == stats.end() ? empty : it->second;
}

void EarTrainingWidget::rebuildLevelBox()
{
    const auto exercise = static_cast<ear::Exercise> (juce::jmax (0, exerciseBox.getSelectedId() - 1));
    const int n = state.getDivisions();
    const int count = ear::levelCount (exercise, n);
    const int previous = levelBox.getSelectedId();

    levelBox.clear (juce::dontSendNotification);
    for (int level = 1; level <= count; ++level)
    {
        const auto answers = ear::answersFor (exercise, n, level);
        levelBox.addItem (utf8 (ear::levelName (level)) + " (" + juce::String (static_cast<int> (answers.size())) + ")", level);
    }
    levelBox.setSelectedId (juce::jlimit (1, count, previous > 0 ? previous : 1), juce::dontSendNotification);
}

void EarTrainingWidget::updateOptionVisibility()
{
    const auto exercise = static_cast<ear::Exercise> (juce::jmax (0, exerciseBox.getSelectedId() - 1));
    directionBox.setVisible (exercise == ear::Exercise::interval);
    chordModeBox.setVisible (exercise == ear::Exercise::chord);
    inversionsToggle.setVisible (exercise == ear::Exercise::chord);
    keyBox.setVisible (exercise == ear::Exercise::degree || exercise == ear::Exercise::cadence);
    contextButton.setVisible (exercise == ear::Exercise::degree);
    resized();
}

//==============================================================================
void EarTrainingWidget::newQuestion (bool play)
{
    stopTimer();
    const auto previousId = hasQuestion && ! question.choices.empty() ? question.answer().id : std::string();
    question = ear::makeQuestion (currentSettings(), rng, &currentStats(), previousId);
    hasQuestion = ! question.choices.empty();
    answered = revealed = false;
    chosen = compared = -1;
    if (hasQuestion)
        ++questionNumber;
    resized(); // the grid depends on the number of answers
    repaint();
    if (play)
        playQuestion (true);
}

double EarTrainingWidget::secondsPerBeat() const
{
    switch (tempoBox.getSelectedId())
    {
        case tempoSlow: return 0.8;
        case tempoFast: return 0.38;
        default:        return 0.55;
    }
}

void EarTrainingWidget::playSounds (const std::vector<ear::Sound>& sounds, double offsetBeats)
{
    const double spb = secondsPerBeat();
    for (const auto& s : sounds)
        playNotes (*this, state, s.notes, std::nullopt, 0.8f, (offsetBeats + s.start) * spb, s.length * spb);
}

void EarTrainingWidget::playQuestion (bool withContext)
{
    if (! hasQuestion)
        return;
    stopAllNotes (*this);
    if (withContext && ! question.context.empty())
    {
        playSounds (question.context, 0.0);
        playSounds (question.sounds, question.contextBeats());
    }
    else
        playSounds (question.sounds, 0.0);
}

void EarTrainingWidget::playContext()
{
    if (! hasQuestion || question.context.empty())
        return;
    stopAllNotes (*this);
    playSounds (question.context, 0.0);
}

void EarTrainingWidget::answer (int choiceIndex)
{
    if (! hasQuestion || choiceIndex < 0 || choiceIndex >= static_cast<int> (question.choices.size()))
        return;

    if (answered)
    {
        // Comparison: play this answer the way the question was played.
        compared = choiceIndex;
        stopAllNotes (*this);
        playSounds (ear::soundsFor (question, choiceIndex), 0.0);
        repaint();
        return;
    }

    answered = true;
    chosen = choiceIndex;
    currentStats().record (question.answer().id, question.choices[static_cast<std::size_t> (choiceIndex)].id);
    if (choiceIndex == question.correct && autoNextToggle.getToggleState())
        startTimer (1300);
    repaint();
}

void EarTrainingWidget::reveal()
{
    if (! hasQuestion || answered)
        return;
    answered = revealed = true;
    // A revealed answer counts as a miss (answered with itself would be a success): record an empty answer.
    currentStats().record (question.answer().id, std::string());
    compared = question.correct;
    stopAllNotes (*this);
    playSounds (question.sounds, 0.0);
    repaint();
}

void EarTrainingWidget::timerCallback()
{
    stopTimer();
    newQuestion (true);
}

void EarTrainingWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0)
    {
        rebuildLevelBox();
        newQuestion (false);
        return;
    }
    const auto exercise = static_cast<ear::Exercise> (juce::jmax (0, exerciseBox.getSelectedId() - 1));
    if ((changes & AppState::keyChanged) != 0 && keyBox.getSelectedId() == keyOfApp && ! answered
        && (exercise == ear::Exercise::degree || exercise == ear::Exercise::cadence))
    {
        newQuestion (false);
        return;
    }
    if ((changes & AppState::notationChanged) != 0)
        repaint();
}

//==============================================================================
juce::String EarTrainingWidget::noteName (int note) const
{
    const auto& tuning = state.getTuning();
    return utf8 (theory::modes::noteName (tuning.pitchClassOf (note))) + juce::String (tuning.octaveOf (note));
}

std::pair<juce::String, juce::String> EarTrainingWidget::intervalNames (int low, int high, int steps) const
{
    const auto& tuning = state.getTuning();
    if (! tuning.isTwelveTet())
        return { noteName (low), noteName (high) };

    // 12-TET: spell the two notes as the interval is named (Ab - C for a major third, not G# - C).
    const auto label = theory::modes::intervalLabel (steps, 12);
    const auto digit = label.find_first_of ("12345678");
    const int degree = steps == 12 ? 8 : (digit == std::string::npos ? 1 : label[digit] - '0');
    const auto lowPc = theory::PitchClass (low), highPc = theory::PitchClass (high);
    int bestCost = 1000;
    std::pair<juce::String, juce::String> best { noteName (low), noteName (high) };
    for (int letter = 0; letter < 7; ++letter)
    {
        const auto a = theory::SpelledPitchClass::withLetter (static_cast<theory::Letter> (letter), lowPc);
        const auto b = theory::SpelledPitchClass::withLetter (static_cast<theory::Letter> ((letter + degree - 1) % 7), highPc);
        if (std::abs (a.alter) > 1 || std::abs (b.alter) > 2)
            continue;
        const int cost = std::abs (a.alter) + std::abs (b.alter);
        if (cost < bestCost)
        {
            bestCost = cost;
            best = { utf8 (a.name()) + juce::String (theory::SpelledNote::fromMidi (low, a).octave),
                     utf8 (b.name()) + juce::String (theory::SpelledNote::fromMidi (high, b).octave) };
        }
    }
    return best;
}

juce::String EarTrainingWidget::keyName() const
{
    const auto pc = state.getTuning().pitchClassOf (question.root);
    return utf8 (theory::modes::noteName (pc)) + (question.minor ? " mineur" : " majeur");
}

juce::String EarTrainingWidget::prompt() const
{
    switch (question.exercise)
    {
        case ear::Exercise::interval: return u8 ("Quel intervalle entends-tu ?");
        case ear::Exercise::chord:    return u8 ("Quel accord entends-tu ?");
        case ear::Exercise::degree:   return u8 ("Quel degré de la tonalité est la note jouée après la cadence ?");
        case ear::Exercise::cadence:  return u8 ("Quelle cadence termine la progression ?");
    }
    return {};
}

juce::String EarTrainingWidget::explanation() const
{
    if (! hasQuestion)
        return {};
    const auto& a = question.answer();
    const auto& tuning = state.getTuning();
    switch (question.exercise)
    {
        case ear::Exercise::interval:
        {
            const int low = question.root, high = question.root + a.steps[0];
            const double cents = tuning.centsFromMiddleC (high) - tuning.centsFromMiddleC (low);
            const bool down = question.direction == ear::Direction::descending;
            auto [lowName, highName] = intervalNames (low, high, a.steps[0]);
            const auto from = down ? highName : lowName, to = down ? lowName : highName;
            const juce::String how = question.direction == ear::Direction::harmonic ? u8 ("ensemble")
                                   : (down ? u8 ("descendant") : u8 ("montant"));
            return from + (question.direction == ear::Direction::harmonic ? " + " : u8 (" → ")) + to
                 + " (" + how + ") : " + utf8 (ear::intervalName (a.steps[0], question.divisions)) + ", "
                 + juce::String (a.steps[0]) + " pas, " + juce::String (juce::roundToInt (cents)) + u8 (" ¢");
        }
        case ear::Exercise::chord:
        {
            juce::StringArray names;
            if (! question.sounds.empty())
                for (const int n : question.sounds.back().notes)
                    names.add (noteName (n));
            juce::String text = u8 ("Fondamentale ") + noteName (question.root) + " : " + names.joinIntoString (" ")
                              + " (" + utf8 (a.detail) + ")";
            const int inversion = juce::jmin (question.inversion, static_cast<int> (a.steps.size()) - 1);
            if (inversion == 1)
                text << u8 (", 1er renversement");
            else if (inversion > 1)
                text << ", " << inversion << u8 ("e renversement");
            return text;
        }
        case ear::Exercise::degree:
        {
            const int note = question.root + a.steps[0];
            const double cents = tuning.centsFromMiddleC (note) - tuning.centsFromMiddleC (question.root);
            return "En " + keyName() + u8 (", la note était ") + noteName (note) + u8 (" : degré ") + utf8 (a.label) + ", "
                 + juce::String (a.steps[0]) + u8 (" pas au-dessus de la tonique, ") + juce::String (juce::roundToInt (cents)) + u8 (" ¢");
        }
        case ear::Exercise::cadence:
            return "En " + keyName() + " : " + utf8 (ear::cadenceNumerals (a.cadence, question.minor)) + u8 (". ")
                 + utf8 (a.label) + " : " + utf8 (a.detail) + ".";
    }
    return {};
}

//==============================================================================
void EarTrainingWidget::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (kTopBarHeight).reduced (8, 6);

    soundBox.setBounds (top.removeFromRight (130));
    top.removeFromRight (6);
    tempoBox.setBounds (top.removeFromRight (100));
    top.removeFromRight (6);

    exerciseBox.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (6);
    levelBox.setBounds (top.removeFromLeft (160));
    top.removeFromLeft (6);
    directionBox.setBounds (top.withWidth (juce::jmin (140, top.getWidth())));
    chordModeBox.setBounds (top.withWidth (juce::jmin (100, top.getWidth())));
    inversionsToggle.setBounds (top.withTrimmedLeft (106).withWidth (juce::jmax (0, juce::jmin (140, top.getWidth() - 106))));
    keyBox.setBounds (top.withWidth (juce::jmin (170, top.getWidth())));

    area.reduce (8, 0);
    area.removeFromBottom (8);
    statsArea = area.removeFromRight (juce::jlimit (220, 320, area.getWidth() * 3 / 10));
    area.removeFromRight (8);

    questionArea = area.removeFromTop (kQuestionHeight);
    area.removeFromTop (8);
    answersArea = area;

    // Buttons at the bottom of the question panel.
    auto buttons = questionArea.reduced (10, 8).removeFromBottom (28);
    listenButton.setBounds (buttons.removeFromLeft (90));
    buttons.removeFromLeft (6);
    if (contextButton.isVisible())
    {
        contextButton.setBounds (buttons.removeFromLeft (90));
        buttons.removeFromLeft (6);
    }
    revealButton.setBounds (buttons.removeFromLeft (90));
    buttons.removeFromLeft (6);
    nextButton.setBounds (buttons.removeFromLeft (90));
    buttons.removeFromLeft (10);
    autoNextToggle.setBounds (buttons.removeFromLeft (juce::jmin (130, buttons.getWidth())));

    resetButton.setBounds (statsArea.reduced (10).removeFromBottom (26));

    // Grid of answers.
    choiceBoxes.clear();
    const int count = static_cast<int> (question.choices.size());
    if (count > 0)
    {
        const int gap = 6;
        int cols = juce::jlimit (1, count, (answersArea.getWidth() + gap) / (150 + gap));
        // Small window: more, narrower columns rather than answers off screen.
        while (cols < count && ((count + cols - 1) / cols) * (26 + gap) - gap > answersArea.getHeight()
               && (answersArea.getWidth() + gap) / (cols + 1) - gap >= 70)
            ++cols;
        const int rows = (count + cols - 1) / cols;
        const int cellW = (answersArea.getWidth() - gap * (cols - 1)) / cols;
        const int cellH = juce::jlimit (20, 64, (answersArea.getHeight() - gap * (rows - 1)) / juce::jmax (1, rows));
        for (int i = 0; i < count; ++i)
        {
            const int r = i / cols, c = i % cols;
            choiceBoxes.push_back ({ answersArea.getX() + c * (cellW + gap), answersArea.getY() + r * (cellH + gap), cellW, cellH });
        }
    }
}

int EarTrainingWidget::choiceAt (juce::Point<int> p) const
{
    for (int i = 0; i < static_cast<int> (choiceBoxes.size()); ++i)
        if (choiceBoxes[static_cast<std::size_t> (i)].contains (p))
            return i;
    return -1;
}

void EarTrainingWidget::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    answer (choiceAt (e.getPosition()));
}

void EarTrainingWidget::mouseMove (const juce::MouseEvent& e)
{
    const int h = choiceAt (e.getPosition());
    if (h != hovered)
    {
        hovered = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (answersArea);
    }
}

void EarTrainingWidget::mouseExit (const juce::MouseEvent&)
{
    if (hovered >= 0)
    {
        hovered = -1;
        repaint (answersArea);
    }
}

bool EarTrainingWidget::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        playQuestion (false);
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        newQuestion (true);
        return true;
    }
    const auto c = key.getTextCharacter();
    if (c == 't' || c == 'T')
    {
        playContext();
        return true;
    }
    if (c >= '0' && c <= '9')
    {
        answer (c == '0' ? 9 : static_cast<int> (c - '1'));
        return true;
    }
    return false;
}

//==============================================================================
void EarTrainingWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    paintQuestion (g);
    paintAnswers (g);
    paintStats (g);
}

void EarTrainingWidget::paintQuestion (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (questionArea.toFloat(), 6.0f);

    auto area = questionArea.reduced (12, 8);
    area.removeFromBottom (34); // buttons

    const auto settings = currentSettings();
    g.setColour (colours::textDim);
    g.setFont (font (12.5f));
    juce::String header = "Question " + juce::String (questionNumber) + u8 (" · ") + utf8 (ear::exerciseName (settings.exercise))
                        + u8 (" · ") + utf8 (ear::levelName (settings.level)) + u8 (" · ") + utf8 (state.getTuning().name());
    if (question.exercise == ear::Exercise::degree || question.exercise == ear::Exercise::cadence)
        if (keyBox.getSelectedId() == keyOfApp || answered)
            header << u8 (" · ") << keyName();
    g.drawText (header, area.removeFromTop (18), juce::Justification::centredLeft);

    g.setColour (colours::text);
    g.setFont (font (19.0f, true));
    g.drawFittedText (prompt(), area.removeFromTop (28), juce::Justification::centredLeft, 1);
    area.removeFromTop (4);

    if (! hasQuestion)
        return;

    const auto& right = question.answer();
    if (! answered)
    {
        g.setColour (colours::textDim);
        g.setFont (font (13.5f));
        g.drawFittedText (u8 ("Écoute la question (Espace), puis clique sur la réponse ou tape son numéro. Entrée : question suivante")
                              + (question.exercise == ear::Exercise::degree ? u8 (", T : réentendre la tonalité.") : juce::String (".")),
                          area, juce::Justification::topLeft, 3);
        return;
    }

    juce::String headline;
    juce::Colour colour = colours::secondary;
    if (revealed)
        headline = u8 ("Réponse : ") + utf8 (right.label);
    else if (chosen == question.correct)
    {
        headline = u8 ("Juste ! ") + utf8 (right.label);
        colour = kRight;
    }
    else
    {
        headline = u8 ("Non : c'était « ") + utf8 (right.label) + u8 (" », pas « ")
                 + utf8 (question.choices[static_cast<std::size_t> (chosen)].label) + u8 (" ».");
        colour = kWrong;
    }
    g.setColour (colour);
    g.setFont (font (15.5f, true));
    g.drawFittedText (headline, area.removeFromTop (22), juce::Justification::centredLeft, 1);

    g.setColour (colours::text);
    g.setFont (font (13.5f));
    juce::String more = explanation();
    if (compared >= 0 && compared != question.correct)
        more << u8 ("\nÉcouté : ") << utf8 (question.choices[static_cast<std::size_t> (compared)].label) << u8 (". ");
    else
        more << "\n";
    more << u8 ("Clique sur les réponses pour les comparer.");
    g.drawFittedText (more, area, juce::Justification::topLeft, 3);
}

void EarTrainingWidget::paintAnswers (juce::Graphics& g)
{
    for (int i = 0; i < static_cast<int> (choiceBoxes.size()); ++i)
    {
        const auto box = choiceBoxes[static_cast<std::size_t> (i)].toFloat();
        const auto& a = question.choices[static_cast<std::size_t> (i)];

        juce::Colour fill = colours::panel, outline = colours::dim, textColour = colours::text;
        if (answered && i == question.correct)
        {
            fill = kRight.withAlpha (0.22f);
            outline = kRight;
        }
        else if (answered && i == chosen)
        {
            fill = kWrong.withAlpha (0.22f);
            outline = kWrong;
        }
        else if (i == hovered)
            fill = fill.brighter (0.12f);
        if (answered && i == compared)
            outline = colours::accent;

        g.setColour (fill);
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (box.reduced (0.5f), 5.0f, answered && (i == question.correct || i == chosen || i == compared) ? 2.0f : 1.0f);

        auto inner = box.reduced (8.0f, 3.0f);
        const auto shortcut = shortcutOf (i);
        if (shortcut.isNotEmpty())
        {
            g.setColour (colours::textDim);
            g.setFont (font (11.0f));
            g.drawText (shortcut, inner.removeFromRight (12.0f), juce::Justification::topRight);
        }

        const bool twoLines = box.getHeight() >= 40.0f;
        g.setColour (textColour);
        g.setFont (font (14.0f, true));
        g.drawFittedText (utf8 (a.label), (twoLines ? inner.removeFromTop (inner.getHeight() * 0.55f) : inner).toNearestInt(),
                          twoLines ? juce::Justification::bottomLeft : juce::Justification::centredLeft, 1, 0.8f);
        if (twoLines)
        {
            g.setColour (colours::textDim);
            g.setFont (font (11.5f));
            g.drawFittedText (utf8 (a.detail), inner.toNearestInt(), juce::Justification::topLeft, 1, 0.8f);
        }
    }
}

void EarTrainingWidget::paintStats (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (statsArea.toFloat(), 6.0f);

    auto area = statsArea.reduced (12, 10);
    area.removeFromBottom (34); // reset button
    const auto& st = currentStats();

    g.setColour (colours::textDim);
    g.setFont (font (13.0f, true));
    g.drawText (u8 ("Score (premiers essais)"), area.removeFromTop (18), juce::Justification::centredLeft);

    g.setColour (colours::text);
    g.setFont (font (28.0f, true));
    const int percent = st.total() > 0 ? juce::roundToInt (100.0 * st.correct() / st.total()) : 0;
    g.drawText (juce::String (st.correct()) + " / " + juce::String (st.total()), area.removeFromTop (34), juce::Justification::centredLeft);
    g.setFont (font (13.0f));
    g.setColour (colours::textDim);
    g.drawText ((st.total() > 0 ? juce::String (percent) + u8 (" % · ") : juce::String()) + u8 ("série ") + juce::String (st.streak())
                    + u8 (" · record ") + juce::String (st.bestStreak()),
                area.removeFromTop (18), juce::Justification::centredLeft);
    area.removeFromTop (10);

    // Success rate of each answer of the level.
    g.setColour (colours::textDim);
    g.setFont (font (13.0f, true));
    g.drawText (u8 ("Par réponse"), area.removeFromTop (18), juce::Justification::centredLeft);

    const auto confusions = st.confusions (4);
    const int confusionHeight = confusions.empty() ? 0 : 24 + 17 * static_cast<int> (confusions.size());
    auto list = area.withTrimmedBottom (confusionHeight);
    const int rowH = juce::jlimit (12, 18, list.getHeight() / juce::jmax (1, static_cast<int> (question.choices.size())));
    for (const auto& a : question.choices)
    {
        if (list.getHeight() < rowH)
            break;
        auto row = list.removeFromTop (rowH);
        const auto e = st.entry (a.id);
        auto countArea = row.removeFromRight (40);
        auto labelArea = row.removeFromLeft (row.getWidth() / 2);
        g.setFont (font (juce::jmin (12.0f, rowH - 2.0f)));
        g.setColour (colours::text);
        g.drawFittedText (utf8 (a.label), labelArea, juce::Justification::centredLeft, 1, 0.7f);
        auto bar = row.reduced (4, juce::jmax (2, rowH / 4)).toFloat();
        g.setColour (colours::dim);
        g.fillRoundedRectangle (bar, 2.0f);
        if (e.attempts > 0)
        {
            const float ratio = static_cast<float> (e.correct) / static_cast<float> (e.attempts);
            g.setColour (ratio >= 0.8f ? kRight : ratio >= 0.5f ? colours::secondary : kWrong);
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * ratio)), 2.0f);
        }
        g.setColour (colours::textDim);
        g.drawText (e.attempts > 0 ? juce::String (e.correct) + "/" + juce::String (e.attempts) : juce::String ("-"),
                    countArea, juce::Justification::centredRight);
    }

    if (! confusions.empty())
    {
        auto conf = area.removeFromBottom (confusionHeight);
        g.setColour (colours::textDim);
        g.setFont (font (13.0f, true));
        g.drawText (u8 ("Confusions fréquentes"), conf.removeFromTop (22).withTrimmedTop (4), juce::Justification::centredLeft);
        auto labelOf = [this] (const std::string& id) -> juce::String
        {
            if (id.empty())
                return u8 ("(réponse donnée)");
            for (const auto& a : question.choices)
                if (a.id == id)
                    return utf8 (a.label);
            for (int level = 4; level >= 1; --level)
                for (const auto& a : ear::answersFor (question.exercise, question.divisions, level))
                    if (a.id == id)
                        return utf8 (a.label);
            return utf8 (id);
        };
        g.setFont (font (12.0f));
        for (const auto& [pair, count] : confusions)
        {
            g.setColour (colours::text);
            g.drawFittedText (labelOf (pair.first) + u8 (" → ") + labelOf (pair.second) + u8 ("  ×") + juce::String (count),
                              conf.removeFromTop (17), juce::Justification::centredLeft, 1, 0.7f);
        }
    }
}

} // namespace mbox
