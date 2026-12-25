#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <functional>

namespace mbox
{

/**
    Projects as files (.mbox2: the state of the plugin, as readable XML):
    the file being worked on, whether it is up to date, and the recent files.
    It asks nothing of the user: the dialogs are the editor's. Message thread only.

    What a DAW or the standalone application restores by itself does not go
    through here; the standalone also remembers which file it was working on
    (addSession / restoreSession).
*/
class ProjectFiles
{
public:
    struct Access
    {
        std::function<juce::ValueTree()> write;             // everything a file holds
        std::function<void (const juce::ValueTree&)> read;  // checked: see isProject
        std::function<void()> clear;                        // an empty project
        std::function<juce::ValueTree()> content;           // what makes the project "modified" when it changes
    };

    explicit ProjectFiles (Access);

    static constexpr const char* kExtension = ".mbox2";

    /** The file of the project, File() if it was never saved. */
    const juce::File& getFile() const noexcept { return file; }

    /** True if the project differs from its file (from an empty project, if it has none). */
    bool isModified() const;

    juce::Result save (const juce::File&);
    /** The project is left as it was when the file can't be read. */
    juce::Result open (const juce::File&);
    void startNew();

    /** The most recent first; files that no longer exist are left out. */
    juce::Array<juce::File> getRecentFiles() const;

    /** Folder where a file dialog opens. */
    juce::File getFolder() const;

    /** The session holds the file and whether it is up to date. Call restoreSession once the project is restored. */
    void addSession (juce::ValueTree& state) const;
    void restoreSession (const juce::ValueTree& state);

    /** Where the recent files are remembered, for the tests: not the list of the user. */
    void setSettingsFile (const juce::File& f) { settingsFile = f; }

    static juce::File withExtension (const juce::File&);
    static bool isProject (const juce::ValueTree&);

private:
    juce::String fingerprint() const;
    void addRecentFile (const juce::File&);
    static juce::PropertiesFile::Options settingsOptions();

    Access access;
    juce::File file;
    juce::File settingsFile { settingsOptions().getDefaultFile() };
    juce::String savedFingerprint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProjectFiles)
};

} // namespace mbox
