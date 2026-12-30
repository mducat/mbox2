include(FetchContent)

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.9.1
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(Catch2)

add_executable(mbox_theory_tests
    PitchClassTests.cpp
    NoteNamingTests.cpp
    ScaleTests.cpp
    ChordTests.cpp
    ChordNamingTests.cpp
    ChordSymbolTests.cpp
    TuningTests.cpp
    JustIntonationTests.cpp
    AdaptiveIntonationTests.cpp
    MeterTests.cpp
    StaffRhythmTests.cpp
    ScalaTests.cpp
    MicrotonalTests.cpp
    HarmonicsTests.cpp
    TimbreScaleTests.cpp
    WaveformTests.cpp
    InterferenceTests.cpp
    TranscriptionTests.cpp
    MidiImportTests.cpp
    MicrotonalOutputTests.cpp
    HarmonyTests.cpp
    ProgressionTests.cpp
    FamousProgressionTests.cpp
    PieceLibraryTests.cpp
    ModulationTests.cpp
    FunctionalAnalysisTests.cpp
    JourneyTests.cpp
    FormTests.cpp
    ProjectPlanTests.cpp
    SavedNamesTests.cpp
    NextChordTests.cpp
    TensionTests.cpp
    ExtensionTests.cpp
    ReharmonizationTests.cpp
    StyleProgressionTests.cpp
    SubstitutionTests.cpp
    NegativeHarmonyTests.cpp
    SpellingTests.cpp
    VoicingTests.cpp
    ChordToneTests.cpp
    LineWriterTests.cpp
    MelodyGeneratorTests.cpp
    AccompanimentTests.cpp
    MotifVariationTests.cpp
    MelodyPatternTests.cpp
    VoiceLeadingCheckTests.cpp
    FourPartWritingTests.cpp
    SpeciesCounterpointTests.cpp
    SchenkerTests.cpp
    PieceStatisticsTests.cpp
    ToneRowTests.cpp
    SetTheoryTests.cpp
    EarTrainingTests.cpp
    SightReadingTests.cpp
    PianoPracticeTests.cpp
    ChordScaleTests.cpp
    UpperStructureTests.cpp
    InstrumentTests.cpp
    NeoRiemannianTests.cpp
    TrichordSpaceTests.cpp
    SoundTests.cpp
    TransportFollowerTests.cpp
    RhythmTests.cpp
    MusicXmlTests.cpp
    ChordFrettingTests.cpp
    ChordSheetTests.cpp
    ShapeChordTests.cpp
    TabReaderTests.cpp
    OfflineRenderTests.cpp
    TranslationTests.cpp
)
target_link_libraries(mbox_theory_tests PRIVATE mbox::theory Catch2::Catch2WithMain)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(mbox_theory_tests)
