#include "Localisation.h"

#include <juce_data_structures/juce_data_structures.h>

namespace mbox::i18n
{

namespace
{
    constexpr const char* kLanguageKey = "language";

    /** Settings of the application, shared by every project and every instance. */
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Music Box 2 interface";
        options.filenameSuffix = ".settings";
        options.folderName = "Music Box 2";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    /** The menu of JUCE's own text fields. */
    void translateTextFields()
    {
        juce::String mappings;
        for (const auto& [english, french] : { std::pair { "Cut", "Couper" }, std::pair { "Copy", "Copier" },
                                               std::pair { "Paste", "Coller" }, std::pair { "Delete", "Supprimer" },
                                               std::pair { "Select All", "Tout s\xc3\xa9lectionner" }, std::pair { "Undo", "Annuler" },
                                               std::pair { "Redo", "R\xc3\xa9tablir" } })
            mappings << '"' << english << "\" = \"" << loc (french) << "\"\n";
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (mappings, false));
    }
} // namespace

std::optional<Language> chosenLanguage()
{
    return fromCode (juce::PropertiesFile (settingsOptions()).getValue (kLanguageKey).toStdString());
}

Language preferredLanguage()
{
    if (const auto chosen = chosenLanguage())
        return *chosen;
    return fromCode (juce::SystemStats::getDisplayLanguage().toStdString()).value_or (Language::english);
}

void chooseLanguage (std::optional<Language> language)
{
    juce::PropertiesFile settings (settingsOptions());
    if (language)
        settings.setValue (kLanguageKey, juce::String (code (*language)));
    else
        settings.removeValue (kLanguageKey);
    settings.saveIfNeeded();
    applyPreferredLanguage();
}

void applyPreferredLanguage()
{
    setLanguage (preferredLanguage());
    translateTextFields();
}

} // namespace mbox::i18n
