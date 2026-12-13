#include "WidgetRegistry.h"

#include "AudioAnalysisWidget.h"
#include "CircleOfFifthsWidget.h"
#include "CompositionWidget.h"
#include "CounterpointWidget.h"
#include "EarTrainingWidget.h"
#include "HarmonicSpectrumWidget.h"
#include "HarmonizationWidget.h"
#include "InstrumentWidget.h"
#include "RhythmWidget.h"
#include "ScaleExplorerWidget.h"
#include "SetTheoryWidget.h"
#include "StatisticsWidget.h"
#include "TemperamentWidget.h"
#include "TonalMapWidget.h"
#include "ToneRowWidget.h"
#include "TonnetzWidget.h"
#include "TriadSpaceWidget.h"
// One #include per widget, keep alphabetical to ease merges.

namespace mbox
{

namespace
{
    template <typename W>
    WidgetInfo make (const char* id, const char* title)
    {
        return { id, juce::String::fromUTF8 (title), [] (AppState& s) { return std::make_unique<W> (s); } };
    }
} // namespace

const std::vector<WidgetInfo>& allWidgets()
{
    // One line per widget, in tab order.
    static const std::vector<WidgetInfo> list {
        make<CircleOfFifthsWidget> ("circle-of-fifths", "Cercle des quintes"),
        make<ScaleExplorerWidget>  ("scale-explorer",   "Modes et gammes"),
        make<TonalMapWidget>       ("tonal-map",        "Carte tonale"),
        make<CompositionWidget>    ("composition", "Composition"),
        make<HarmonizationWidget>  ("harmonization",    "Harmonisation"),
        make<CounterpointWidget>   ("counterpoint",     "Contrepoint"),
        make<RhythmWidget>         ("rhythm",           "Rythmes"),
        make<StatisticsWidget>     ("statistics",       "Statistiques"),
        make<InstrumentWidget> ("instruments", "Piano / guitare"),
        make<TonnetzWidget>        ("tonnetz",          "Tonnetz"),
        make<TriadSpaceWidget>     ("triad-space",      "Espace des accords 3D"),
        make<ToneRowWidget>        ("tone-row",         "Matrice sérielle"),
        make<SetTheoryWidget>      ("set-theory",       "Ensembles (Forte)"),
        make<EarTrainingWidget>    ("ear-training",     "Oreille"),
        make<TemperamentWidget>    ("temperaments",     "Tempéraments"),
        make<HarmonicSpectrumWidget> ("harmonic-spectrum", "Spectre harmonique"),
        make<AudioAnalysisWidget>  ("audio-analysis",   "Analyse audio"),
    };
    return list;
}

} // namespace mbox
