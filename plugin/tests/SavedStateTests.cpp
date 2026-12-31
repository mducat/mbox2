// The projects saved by older versions stay readable: see state/StateFormat.h.
#include "PluginProcessor.h"
#include "state/Localisation.h"
#include "state/StateFormat.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace mbox;

namespace
{

/** A plugin and a folder of its own: the recent files of the user are left alone. */
struct Session
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::TemporaryFile folder;
    std::unique_ptr<MusicBox2Processor> plugin;

    Session()
    {
        folder.getFile().createDirectory();
        restart();
    }

    ~Session()
    {
        plugin.reset();
        folder.getFile().deleteRecursively();
    }

    void restart()
    {
        plugin.reset();
        plugin = std::make_unique<MusicBox2Processor>();
        files().setSettingsFile (path ("recent.settings"));
    }

    juce::File path (const char* name) const { return folder.getFile().getChildFile (name); }
    ProjectFiles& files() { return plugin->getProjectFiles(); }
    AppState& state() { return plugin->getAppState(); }

    /** As a DAW does. */
    void restore (const juce::ValueTree& saved)
    {
        juce::MemoryBlock data;
        juce::AudioProcessor::copyXmlToBinary (*saved.createXml(), data);
        plugin->setStateInformation (data.getData(), static_cast<int> (data.getSize()));
    }

    juce::ValueTree saved()
    {
        juce::MemoryBlock data;
        plugin->getStateInformation (data);
        return juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (data.getData(), static_cast<int> (data.getSize())));
    }
};

juce::File save (const char* name)
{
    const auto file = juce::File (juce::String::fromUTF8 (MBOX_SAVES_DIR)).getChildFile (name);
    REQUIRE (file.existsAsFile());
    return file;
}

juce::ValueTree read (const juce::File& file) { return juce::ValueTree::fromXml (*juce::parseXML (file)); }

struct Expected
{
    const char* file;
    int version; // 1: chords, written lines, tension; 2: + meter, form, rhythm; 3: + DAW, intonation, blocks, video; 4: + sections
};

// Written by these versions themselves, on the same piece as far as each could hold it.
const Expected saves[] {
    { "2026-12-07-before-time-signatures.mbox2", 1 },
    { "2026-12-13-before-daw-sync.mbox2", 2 },
    { "2026-12-25-before-sections.mbox2", 3 },
    { "2026-12-25-format-1.mbox2", 4 },
};

void checkPiece (Session& session, int version)
{
    const auto& s = session.state();
    CHECK (s.getNoteNaming() == theory::NoteNaming::Solfege);
    CHECK (s.getTuning().concertA() == Catch::Approx (442.0));
    CHECK (s.getKey().tonic().value() == 9);
    CHECK (s.getKey().type().name == "Harmonic Minor");

    const auto& chords = s.getProgression();
    REQUIRE (chords.size() == 4);
    const int roots[] { 9, 2, 4, 9 };
    const int bar = version >= 2 ? 3 : 4; // the first and last chords last a bar, 3/4 from the version 2 on
    const int quarters[] { bar, 2, 2, bar };
    const char* const qualities[] { "Minor", "Minor seventh", "Dominant seventh", "Minor-major seventh" };
    for (std::size_t i = 0; i < 4; ++i)
    {
        CHECK (chords[i].chord.root().value() == roots[i]);
        CHECK (chords[i].chord.quality().name == qualities[i]);
        CHECK (chords[i].ticks == quarters[i] * theory::kTicksPerQuarter);
        CHECK (chords[i].notes.size() >= 3);
    }

    CHECK (s.getBassLine().enabled);
    CHECK (s.getBassLine().rhythm == theory::LineRhythm::quarters);
    CHECK (s.getBassLine().variant == 1);
    CHECK (s.getCounterLine().written);
    const auto& written = s.getWrittenLine (WrittenVoice::melody);
    REQUIRE (written.size() == 2);
    CHECK (written[0] == WrittenNote { 76, 0, 0, 18 });
    CHECK (written[1] == WrittenNote { 74, 1, 6, 12 });

    if (version < 4) // these belong to the space they were written in
    {
        CHECK (s.getSelectedChordIndex() == 2);
        REQUIRE (s.getMelody().size() == 2);
        CHECK (s.getMelody()[1].beats == Catch::Approx (1.5));
        CHECK (s.getTensionCurve().values.size() == 2);
        CHECK (s.getTensionSensoryWeight() == Catch::Approx (0.25));
    }
    CHECK (static_cast<int> (session.plugin->getSoundChoice().getValue()) == 2);
    CHECK (session.plugin->getSpectrumEngine().getSynth().settings().numPartials.load() == 20);

    if (version >= 2)
    {
        CHECK (s.getTimeSignature() == theory::TimeSignature { 3, 4 });
        CHECK (s.getAccompaniment() == theory::AccompanimentStyle::arpeggioUp);
        CHECK (s.getPhraseBars() == 8);
        REQUIRE (s.getSections().size() == 2);
        CHECK (s.getSections()[0] == theory::FormSection { "Couplet", 0, version >= 4 ? 1 : 2 });
        CHECK (s.getSections()[1] == theory::FormSection { "Refrain", 2, 1 });
        REQUIRE (s.getRhythm().voices.size() == 1);
        CHECK (s.getRhythm().voices[0].name == "Cloche");
        CHECK (s.getRhythm().voices[0].pattern == rhythm::parsePattern ("x..x..x."));
        CHECK (s.getRhythm().withComposition);
        CHECK (session.plugin->getManualNoteOutput().getSettings().channel == 5);
    }
    else
    {
        CHECK (s.getTimeSignature() == theory::TimeSignature {});
        CHECK (s.getSections().empty());
    }

    if (version >= 3)
    {
        CHECK (s.getHostSync().source == HostSync::Source::composition);
        CHECK (s.getHostSync().origin == Catch::Approx (8.0));
        CHECK (s.getIntonation().enabled);
        CHECK (s.getIntonation().primeLimit == 7);
        REQUIRE (s.getPatterns().size() == 1);
        CHECK (s.getPatterns()[0].name == "Bloc 1");
        CHECK (s.getPatterns()[0].notes.size() == 2);
        CHECK (s.getTimbreSettings().scaleNotes == 9);
        CHECK (session.plugin->getVideoStudio().settings.framesPerSecond == 60);
    }

    // Before the sections, a project is a single passage.
    const auto& project = s.getProject();
    if (version >= 4)
    {
        CHECK (project.name == "\xc3\x89tude");
        REQUIRE (project.sections.size() == 2);
        CHECK (project.sections[0].name == "Couplet");
        REQUIRE (! project.plan.empty());
        CHECK (project.plan[0].name == "Exposition");
    }
    else
    {
        CHECK (project.name.empty());
        CHECK (project.sections.empty());
        REQUIRE (project.plan.size() == 1);
        CHECK (project.plan[0].chords == 4);
    }
}

} // namespace

TEST_CASE ("The projects of older versions open as files", "[saves]")
{
    for (const auto& expected : saves)
    {
        INFO (expected.file);
        Session session;
        REQUIRE (session.files().open (save (expected.file)).wasOk());
        checkPiece (session, expected.version);
        CHECK_FALSE (session.files().isModified());

        // Saved again, it is in the current format and holds the same thing.
        REQUIRE (session.files().save (session.path ("again.mbox2")).wasOk());
        CHECK (stateformat::formatOf (read (session.path ("again.mbox2"))) == stateformat::kCurrent);
        session.restart();
        REQUIRE (session.files().open (session.path ("again.mbox2")).wasOk());
        checkPiece (session, expected.version);
        REQUIRE (session.files().save (session.path ("third.mbox2")).wasOk());
        CHECK (session.path ("third.mbox2").loadFileAsString() == session.path ("again.mbox2").loadFileAsString());
    }
}

TEST_CASE ("The projects of older versions open in a DAW", "[saves]")
{
    for (const auto& expected : saves)
    {
        INFO (expected.file);
        Session session;
        session.restore (read (save (expected.file)));
        checkPiece (session, expected.version);
        const auto again = session.saved();
        CHECK (stateformat::formatOf (again) == stateformat::kCurrent);
        session.restart();
        session.restore (again);
        checkPiece (session, expected.version);
        CHECK (session.saved().isEquivalentTo (again));
    }
}

TEST_CASE ("The projects are the same in every language of the interface", "[saves][i18n]")
{
    const auto& expected = saves[std::size (saves) - 1];
    const auto savedIn = [&] (i18n::Language language, const juce::File& from)
    {
        const i18n::ScopedLanguage scope (language);
        Session session;
        REQUIRE (session.files().open (from).wasOk());
        checkPiece (session, expected.version);
        REQUIRE (session.files().save (session.path ("again.mbox2")).wasOk());
        return session.path ("again.mbox2").loadFileAsString();
    };

    const auto french = savedIn (i18n::Language::french, save (expected.file));
    for (const auto language : i18n::kLanguages)
    {
        INFO (i18n::code (language));
        const auto text = savedIn (language, save (expected.file));
        CHECK (text == french);
        const juce::TemporaryFile file (".mbox2");
        REQUIRE (file.getFile().replaceWithText (text));
        CHECK (savedIn (i18n::Language::french, file.getFile()) == french);
    }
}

TEST_CASE ("What is missing from a save takes its usual value", "[saves]")
{
    Session session;
    REQUIRE (session.files().open (save ("2026-12-25-format-1.mbox2")).wasOk());
    juce::ValueTree bare ("MusicBox2State");
    bare.appendChild (juce::ValueTree ("AppState"), nullptr);
    REQUIRE (bare.createXml()->writeTo (session.path ("bare.mbox2")));
    REQUIRE (session.files().open (session.path ("bare.mbox2")).wasOk());
    CHECK (session.state().getProgression().empty());
    CHECK (session.state().getProject().sections.empty());
    CHECK (session.state().getTimeSignature() == theory::TimeSignature {});
    CHECK (session.state().getHostSync().source == HostSync::Source::off);
}

TEST_CASE ("A project of a later format", "[saves]")
{
    Session session;
    REQUIRE (session.files().open (save ("2026-12-25-before-sections.mbox2")).wasOk());
    auto later = read (save ("2026-12-25-format-1.mbox2"));
    later.setProperty ("format", stateformat::kCurrent + 1, nullptr);

    // As a file: refused, since saving it would lose what is not understood. The open project stays.
    REQUIRE (later.createXml()->writeTo (session.path ("later.mbox2")));
    CHECK (session.files().open (session.path ("later.mbox2")).failed());
    CHECK (session.files().getFile() == save ("2026-12-25-before-sections.mbox2"));
    checkPiece (session, 3);

    // In a DAW, which can't be answered no: what is understood.
    session.restore (later);
    checkPiece (session, 4);
}

TEST_CASE ("Upgrading leaves the original tree as it is", "[saves]")
{
    const auto old = read (save ("2026-12-07-before-time-signatures.mbox2"));
    const auto copy = old.createCopy();
    const auto upgraded = stateformat::upgraded (old);
    CHECK (old.isEquivalentTo (copy));
    CHECK (stateformat::formatOf (old) == 0);
    CHECK (stateformat::formatOf (upgraded) == stateformat::kCurrent);
    CHECK (stateformat::upgraded (upgraded).isEquivalentTo (upgraded));
}

TEST_CASE ("The rhythm of the chords of a piece", "[saves]")
{
    // Saved by the version that added it: the Gymnopédie no 1 of the library, opened in a section.
    Session session;
    REQUIRE (session.files().open (save ("2026-12-29-chord-strokes.mbox2")).wasOk());
    REQUIRE (session.state().getProject().sections.size() == 1);
    const auto content = *session.state().getSpaceContent (session.state().getProject().sections.front().id);
    CHECK (content.accompaniment == theory::AccompanimentStyle::written);
    REQUIRE (content.progression.size() == 16);
    CHECK (content.progression.front().notes == std::vector<int> { 59, 62, 66 });
    CHECK (content.progression.front().strokes == std::vector<theory::ChordStroke> { { 12, 24, 0b111 } });

    // The chords saved before it have none.
    REQUIRE (session.files().open (save ("2026-12-25-format-1.mbox2")).wasOk());
    for (const auto& chord : session.state().getProgression())
        CHECK (chord.strokes == std::nullopt);
}

TEST_CASE ("The tempos of the project and of its sections", "[saves]")
{
    // Saved by the version that added them: a project at 100, a section at 60 placed before one that follows it.
    Session session;
    auto& s = session.state();
    REQUIRE (session.files().open (save ("2026-12-30-section-tempos.mbox2")).wasOk());
    CHECK (s.getProject().tempo == Catch::Approx (100.0));
    CHECK (s.chordTempos() == std::vector<double> { 60.0, 100.0 });

    // Before that the tempo was not saved: the box showed 90 beats of the time signature.
    for (const auto& older : saves)
    {
        INFO (older.file);
        REQUIRE (session.files().open (save (older.file)).wasOk());
        CHECK (s.getTempo() == Catch::Approx (90.0));
        for (const double tempo : s.chordTempos())
            CHECK (tempo == Catch::Approx (90.0));
    }
    auto compound = read (save ("2026-12-29-chord-strokes.mbox2"));
    compound.getChildWithName ("AppState").setProperty ("meter", "6/8", nullptr);
    session.restore (compound);
    CHECK (s.getTempo() == Catch::Approx (135.0)); // 90 dotted quarters
}

TEST_CASE ("Rolled chords and tremolos", "[saves]")
{
    // Saved by the version that added them: C rolled, F in a tremolo, G as the accompaniment; Clair de lune in a section.
    Session session;
    REQUIRE (session.files().open (save ("2026-12-30-chord-gestures.mbox2")).wasOk());
    const auto piece = *session.state().getSpaceContent (Project::kPiece);
    REQUIRE (piece.progression.size() == 3);
    CHECK (piece.progression[0].gesture == theory::ChordGesture::rolled);
    CHECK (piece.progression[1].gesture == theory::ChordGesture::tremolo);
    CHECK (piece.progression[2].gesture == theory::ChordGesture::together);

    REQUIRE (session.state().getProject().sections.size() == 1);
    const auto section = *session.state().getSpaceContent (session.state().getProject().sections.front().id);
    CHECK (std::any_of (section.progression.begin(), section.progression.end(), [] (const auto& c)
                        { return c.strokes && ! c.strokes->empty() && c.strokes->front().gesture == theory::ChordGesture::rolled; }));
}

TEST_CASE ("The tabs in their own windows", "[saves]")
{
    Session session;
    const std::vector<DetachedTab> tabs { { "tonal-map", "20 40 900 600" }, { "tonnetz", "fs 5 6 800 500" } };
    session.plugin->setDetachedTabs (tabs);
    juce::MemoryBlock saved;
    session.plugin->getStateInformation (saved);

    session.restart();
    CHECK (session.plugin->getDetachedTabs().empty());
    juce::MemoryBlock before;
    session.plugin->getStateInformation (before);
    session.plugin->setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    CHECK (session.plugin->getDetachedTabs() == tabs);

    // A project without any, such as those of the versions that did not have them.
    session.plugin->setStateInformation (before.getData(), static_cast<int> (before.getSize()));
    CHECK (session.plugin->getDetachedTabs().empty());
}
