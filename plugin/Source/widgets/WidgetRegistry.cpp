#include "WidgetRegistry.h"

#include "AudioAnalysisWidget.h"
#include "CircleOfFifthsWidget.h"
#include "CompositionWidget.h"
#include "CounterpointWidget.h"
#include "DissonanceWidget.h"
#include "EarTrainingWidget.h"
#include "HarmonicSpectrumWidget.h"
#include "HarmonizationWidget.h"
#include "InstrumentWidget.h"
#include "MelodyPatternWidget.h"
#include "PracticeWidget.h"
#include "ProjectWidget.h"
#include "RhythmWidget.h"
#include "ScaleExplorerWidget.h"
#include "SetTheoryWidget.h"
#include "SightReadingWidget.h"
#include "StatisticsWidget.h"
#include "TemperamentWidget.h"
#include "TonalMapWidget.h"
#include "ToneRowWidget.h"
#include "TonnetzWidget.h"
#include "TriadSpaceWidget.h"
#include "VideoWidget.h"
// One #include per widget, keep alphabetical to ease merges.

namespace mbox
{

namespace
{
    template <typename W>
    WidgetInfo make (const char* id, const char* title, const char* group)
    {
        return { id, juce::String::fromUTF8 (title), group, [] (AppState& s) { return std::make_unique<W> (s); } };
    }
} // namespace

const std::vector<WidgetGroup>& allWidgetGroups()
{
    static const std::vector<WidgetGroup> list {
        { "compose", juce::String::fromUTF8 ("Composer"), Icon::compose,
          juce::String::fromUTF8 ("Écrire le morceau : sections du projet, progression, mélodie et basse en blocs, harmonisation, contrepoint, rythmes") },
        { "harmony", juce::String::fromUTF8 ("Harmonie"), Icon::harmony,
          juce::String::fromUTF8 ("Cartes des accords et des tonalités : carte tonale, cercle des quintes, Tonnetz, espace 3D") },
        { "scales", juce::String::fromUTF8 ("Gammes et tempéraments"), Icon::scales,
          juce::String::fromUTF8 ("Modes et gammes, tempéraments, spectre harmonique, gammes selon le timbre") },
        { "analyse", juce::String::fromUTF8 ("Analyser"), Icon::analyse,
          juce::String::fromUTF8 ("Statistiques du morceau, ensembles de Forte, matrice sérielle, analyse audio, vidéos dessinées par le son") },
        { "practice", juce::String::fromUTF8 ("Pratiquer"), Icon::practice,
          juce::String::fromUTF8 ("Piano et guitare, morceaux à travailler au piano, entraînement de l'oreille, lecture de partitions au clavier MIDI") },
    };
    return list;
}

const std::vector<WidgetInfo>& allWidgets()
{
    // One line per widget, in tab order, group by group.
    static const std::vector<WidgetInfo> list {
        make<ProjectWidget>          ("project",           "Projet",                 "compose"),
        make<CompositionWidget>      ("composition",       "Composition",            "compose"),
        make<MelodyPatternWidget>    ("melody-patterns",   "Blocs mélodiques",       "compose"),
        make<HarmonizationWidget>    ("harmonization",     "Harmonisation",          "compose"),
        make<CounterpointWidget>     ("counterpoint",      "Contrepoint",            "compose"),
        make<RhythmWidget>           ("rhythm",            "Rythmes",                "compose"),

        make<TonalMapWidget>         ("tonal-map",         "Carte tonale",           "harmony"),
        make<CircleOfFifthsWidget>   ("circle-of-fifths",  "Cercle des quintes",     "harmony"),
        make<TonnetzWidget>          ("tonnetz",           "Tonnetz",                "harmony"),
        make<TriadSpaceWidget>       ("triad-space",       "Espace des accords 3D",  "harmony"),

        make<ScaleExplorerWidget>    ("scale-explorer",    "Modes et gammes",        "scales"),
        make<TemperamentWidget>      ("temperaments",      "Tempéraments",           "scales"),
        make<HarmonicSpectrumWidget> ("harmonic-spectrum", "Spectre harmonique",     "scales"),
        make<DissonanceWidget>       ("dissonance",        "Dissonance",             "scales"),

        make<StatisticsWidget>       ("statistics",        "Statistiques",           "analyse"),
        make<SetTheoryWidget>        ("set-theory",        "Ensembles (Forte)",      "analyse"),
        make<ToneRowWidget>          ("tone-row",          "Matrice sérielle",       "analyse"),
        make<AudioAnalysisWidget>    ("audio-analysis",    "Analyse audio",          "analyse"),
        make<VideoWidget>            ("video",             "Vidéo",                  "analyse"),

        make<InstrumentWidget>       ("instruments",       "Piano / guitare",        "practice"),
        make<EarTrainingWidget>      ("ear-training",      "Oreille",                "practice"),
        make<SightReadingWidget>     ("sight-reading",     "Lecture",                "practice"),
        make<PracticeWidget>         ("practice",          "Entraînement",           "practice"),
    };
    return list;
}

int findWidget (const juce::String& id)
{
    const auto& list = allWidgets();
    for (int i = 0; i < static_cast<int> (list.size()); ++i)
        if (list[static_cast<std::size_t> (i)].id == id)
            return i;
    return -1;
}

const juce::StringArray& legacyWidgetOrder()
{
    static const juce::StringArray ids {
        "circle-of-fifths", "scale-explorer", "tonal-map", "composition", "harmonization", "counterpoint",
        "rhythm", "statistics", "instruments", "tonnetz", "triad-space", "tone-row", "set-theory",
        "ear-training", "temperaments", "harmonic-spectrum", "audio-analysis",
    };
    return ids;
}

} // namespace mbox
