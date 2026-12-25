#include "ProjectFiles.h"

#include "StateFormat.h"

namespace mbox
{

namespace
{
    const juce::Identifier kFile { "projectFile" };
    const juce::Identifier kModified { "projectModified" };
    constexpr const char* kRecentKey = "recentProjects";
    constexpr int kMaxRecent = 10;
} // namespace

ProjectFiles::ProjectFiles (Access a) : access (std::move (a)), savedFingerprint (fingerprint()) {}

juce::String ProjectFiles::fingerprint() const
{
    const auto text = access.content().toXmlString (juce::XmlElement::TextFormat().singleLine());
    return juce::String (text.length()) + "-" + juce::String::toHexString (text.hashCode64());
}

bool ProjectFiles::isModified() const { return fingerprint() != savedFingerprint; }

bool ProjectFiles::isProject (const juce::ValueTree& t)
{
    return t.hasType ("MusicBox2State") && t.getChildWithName ("AppState").isValid();
}

juce::File ProjectFiles::withExtension (const juce::File& f)
{
    // Not File::withFileExtension, which would cut "Nocturne v1.2".
    return f == juce::File() || f.hasFileExtension (kExtension) ? f : f.getSiblingFile (f.getFileName() + kExtension);
}

juce::Result ProjectFiles::save (const juce::File& target)
{
    const auto xml = access.write().createXml();
    // Written beside it, then swapped: a failure never damages the file already there.
    if (xml == nullptr || ! xml->writeTo (target))
        return juce::Result::fail (juce::String::fromUTF8 ("Impossible d'\xc3\xa9" "crire le fichier :\n") + target.getFullPathName());
    file = target;
    savedFingerprint = fingerprint();
    addRecentFile (target);
    return juce::Result::ok();
}

juce::Result ProjectFiles::open (const juce::File& source)
{
    if (! source.existsAsFile())
        return juce::Result::fail (juce::String::fromUTF8 ("Ce fichier n'existe plus :\n") + source.getFullPathName());
    const auto xml = juce::parseXML (source);
    const auto state = xml != nullptr ? juce::ValueTree::fromXml (*xml) : juce::ValueTree();
    if (! isProject (state))
        return juce::Result::fail (juce::String::fromUTF8 ("Ce fichier n'est pas un projet Music Box 2, ou il est ab\xc3\xaem\xc3\xa9 :\n") + source.getFullPathName());
    if (stateformat::isTooRecent (state)) // saving it again would lose what this version does not know
        return juce::Result::fail (juce::String::fromUTF8 ("Ce projet vient d'une version plus r\xc3\xa9" "cente de Music Box 2.\n"
                                                           "Mets l'application \xc3\xa0 jour pour l'ouvrir :\n") + source.getFullPathName());
    access.read (state);
    file = source;
    savedFingerprint = fingerprint();
    addRecentFile (source);
    return juce::Result::ok();
}

void ProjectFiles::startNew()
{
    access.clear();
    file = juce::File();
    savedFingerprint = fingerprint();
}

void ProjectFiles::addSession (juce::ValueTree& state) const
{
    state.setProperty (kFile, file.getFullPathName(), nullptr);
    state.setProperty (kModified, isModified(), nullptr);
}

void ProjectFiles::restoreSession (const juce::ValueTree& state)
{
    const auto path = state.getProperty (kFile).toString();
    if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile())
    {
        file = juce::File (path);
        // Not the fingerprint itself: another version may write the same project differently.
        savedFingerprint = state.getProperty (kModified, false) ? juce::String() : fingerprint();
    }
}

// ---------------------------------------------------------------------------

juce::PropertiesFile::Options ProjectFiles::settingsOptions()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "Music Box 2 projects";
    options.filenameSuffix = ".settings";
    options.folderName = "Music Box 2";
    options.osxLibrarySubFolder = "Application Support";
    return options;
}

juce::Array<juce::File> ProjectFiles::getRecentFiles() const
{
    // Read each time: several instances share the list.
    juce::Array<juce::File> files;
    for (const auto& path : juce::StringArray::fromLines (juce::PropertiesFile (settingsFile, settingsOptions()).getValue (kRecentKey)))
        if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile())
            files.addIfNotAlreadyThere (juce::File (path));
    return files;
}

void ProjectFiles::addRecentFile (const juce::File& f)
{
    juce::StringArray paths { f.getFullPathName() };
    for (const auto& recent : getRecentFiles())
        if (recent != f && paths.size() < kMaxRecent)
            paths.add (recent.getFullPathName());
    juce::PropertiesFile settings (settingsFile, settingsOptions());
    settings.setValue (kRecentKey, paths.joinIntoString ("\n"));
    settings.saveIfNeeded();
}

juce::File ProjectFiles::getFolder() const
{
    if (file != juce::File())
        return file.getParentDirectory();
    if (const auto recent = getRecentFiles(); ! recent.isEmpty())
        return recent.getReference (0).getParentDirectory();
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
}

} // namespace mbox
