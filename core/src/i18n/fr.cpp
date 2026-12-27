#include "Catalogues.h"

/** French: the keys that carry a context ("text@@context") and the text they show. One line per text: the French text of the source, then its translation. See Translation.h. */
namespace mbox::i18n::catalogues
{

std::span<const Entry> french() noexcept
{
    static constexpr Entry entries[] {
        // EarTraining.cpp
        { "{0} {1}@@intervalle", "{0} {1}" },
        // MusicXml.cpp
        { "B.@@partition", "B." },
        // TonalJourneyPanel.cpp
        { "Passages@@analyse", "Passages" },
        // StatisticsWidget.cpp
        { "forte@@progression", "forte" },
        { "faible@@progression", "faible" },
        { "neutre@@progression", "neutre" },
        { " fois@@1", " fois" },
    };
    return entries;
}

} // namespace mbox::i18n::catalogues
