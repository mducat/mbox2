add_library(mbox_theory STATIC
    src/i18n/Translation.cpp
    src/i18n/fr.cpp
    src/i18n/en.cpp
    src/i18n/de.cpp
    src/i18n/es.cpp
    src/i18n/it.cpp
    src/i18n/pt.cpp
    src/i18n/pl.cpp
    src/NoteNaming.cpp
    src/PitchClass.cpp
    src/Scale.cpp
    src/Modes.cpp
    src/Chord.cpp
    src/ChordSymbol.cpp
    src/Tuning.cpp
    src/JustIntonation.cpp
    src/AdaptiveIntonation.cpp
    src/Meter.cpp
    src/StaffRhythm.cpp
    src/Scala.cpp
    src/analysis/Harmonics.cpp
    src/analysis/Waveform.cpp
    src/analysis/Interference.cpp
    src/analysis/Dissonance.cpp
    src/analysis/TimbreScale.cpp
    src/analysis/Transcription.cpp
    src/analysis/MidiImport.cpp
    src/analysis/NoteModel.cpp
    src/Harmony.cpp
    src/Progressions.cpp
    src/FamousProgressions.cpp
    src/PieceLibrary.cpp
    src/Modulation.cpp
    src/FunctionalAnalysis.cpp
    src/Journey.cpp
    src/Form.cpp
    src/ProjectPlan.cpp
    src/NextChord.cpp
    src/Tension.cpp
    src/Extensions.cpp
    src/Reharmonization.cpp
    src/StylePiece.cpp
    src/StyleProgression.cpp
    src/Substitutions.cpp
    src/NegativeHarmony.cpp
    src/RetuneSpelling.cpp
    src/Spelling.cpp
    src/Voicing.cpp
    src/ChordTones.cpp
    src/LineWriter.cpp
    src/MelodyGenerator.cpp
    src/Accompaniment.cpp
    src/MotifVariations.cpp
    src/MelodyPattern.cpp
    src/VoiceLeadingCheck.cpp
    src/FourPartWriting.cpp
    src/SpeciesCounterpoint.cpp
    src/Schenker.cpp
    src/PieceStatistics.cpp
    src/ToneRow.cpp
    src/SetTheory.cpp
    src/EarTraining.cpp
    src/SightReading.cpp
    src/PianoPractice.cpp
    src/ChordScale.cpp
    src/UpperStructures.cpp
    src/instrument/Keyboard.cpp
    src/instrument/Fretboard.cpp
    src/instrument/GuitarVoicing.cpp
    src/instrument/ChordFretting.cpp
    src/instrument/ShapeChord.cpp
    src/NeoRiemannian.cpp
    src/TrichordSpace.cpp
    src/sound/Instruments.cpp
    src/sound/Percussion.cpp
    src/sound/OfflineRender.cpp
    src/rhythm/Rhythm.cpp
    src/notation/MusicXml.cpp
    src/notation/ChordSheet.cpp
    src/notation/TabReader.cpp
    src/midi/MicrotonalOutput.cpp
)
add_library(mbox::theory ALIAS mbox_theory)

target_include_directories(mbox_theory PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(mbox_theory PUBLIC cxx_std_20)

# The note model runs its windows on every core (std::async).
find_package(Threads REQUIRED)
target_link_libraries(mbox_theory PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(mbox_theory PRIVATE /W4 /permissive-)
else()
    target_compile_options(mbox_theory PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Needed so the static lib can be linked into the plugin's shared module.
set_target_properties(mbox_theory PROPERTIES POSITION_INDEPENDENT_CODE ON)
