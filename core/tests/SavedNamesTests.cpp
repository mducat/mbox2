#include <mbox/analysis/TimbreScale.h>
#include <mbox/theory/Accompaniment.h>
#include <mbox/theory/Chord.h>
#include <mbox/theory/Scale.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string_view>

// These names are written in the projects of the users: each one must still be
// found, or the chord, the scale or the setting is lost when a project opens.
// Add the new ones here. To rename one, also translate it in the saved projects
// (a step in plugin/Source/state/StateFormat.cpp).

using namespace mbox;

TEST_CASE ("The chord qualities of the saved projects are known", "[saves]")
{
    for (const std::string_view name : {
        "Major", "Minor", "Diminished", "Augmented", "Suspended fourth", "Suspended second",
        "Dominant seventh", "Major seventh", "Minor seventh", "Half-diminished", "Diminished seventh", "Minor-major seventh", "Augmented seventh", "Major sixth", "Minor sixth", "Power chord" })
    {
        INFO (name);
        const auto all = theory::chords::all();
        CHECK (std::any_of (all.begin(), all.end(), [name] (const auto* q) { return q->name == name; }));
    }
}

TEST_CASE ("The scales of the saved projects are known", "[saves]")
{
    for (const std::string_view name : {
        "Major", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Natural Minor", "Locrian", "Melodic Minor",
        "Dorian b2", "Lydian Augmented", "Lydian Dominant", "Mixolydian b6", "Locrian #2", "Altered",
        "Harmonic Minor", "Locrian n6", "Ionian #5", "Dorian #4", "Phrygian Dominant", "Lydian #2",
        "Super Locrian bb7", "Harmonic Major", "Double Harmonic", "Hungarian Minor", "Neapolitan Minor",
        "Neapolitan Major", "Major Pentatonic", "Minor Pentatonic", "Suspended Pentatonic", "Hirajoshi",
        "In Sen", "Blues", "Major Blues", "Whole Tone", "Diminished (half-whole)", "Diminished (whole-half)",
        "Augmented", "Chromatic", "Rast", "Bayati", "Saba", "Sikah", "Meantone 12 (19-TET)",
        "Kleismic (19-TET)", "Sensi (19-TET)", "Negri (19-TET)", "Semaphore (19-TET)", "Magic (19-TET)",
        "Godzilla (19-TET)", "Mohajira (31-TET)", "Orwell (31-TET)", "Miracle (31-TET)",
        "Harmonic 8-15 (31-TET)", "Septimal Minor (31-TET)",
        // modes without a name of their own
        "Harmonic Major mode 2", "Harmonic Major mode 3", "Harmonic Major mode 4", "Harmonic Major mode 5",
        "Harmonic Major mode 6", "Harmonic Major mode 7", "Double Harmonic mode 2", "Double Harmonic mode 3",
        "Double Harmonic mode 5", "Double Harmonic mode 6", "Double Harmonic mode 7",
        "Neapolitan Minor mode 2", "Neapolitan Minor mode 3", "Neapolitan Minor mode 4",
        "Neapolitan Minor mode 5", "Neapolitan Minor mode 6", "Neapolitan Minor mode 7",
        "Neapolitan Major mode 2", "Neapolitan Major mode 3", "Neapolitan Major mode 4",
        "Neapolitan Major mode 5", "Neapolitan Major mode 6", "Neapolitan Major mode 7",
        "Major Pentatonic mode 3", "Major Pentatonic mode 4", "Hirajoshi mode 2", "Hirajoshi mode 3",
        "Hirajoshi mode 4", "Hirajoshi mode 5", "In Sen mode 2", "In Sen mode 3", "In Sen mode 4",
        "In Sen mode 5", "Blues mode 3", "Blues mode 4", "Blues mode 5", "Blues mode 6", "Augmented mode 2",
        "Rast mode 2", "Rast mode 3", "Rast mode 4", "Rast mode 5", "Rast mode 6", "Rast mode 7",
        "Bayati mode 2", "Bayati mode 3", "Bayati mode 4", "Bayati mode 5", "Bayati mode 6", "Bayati mode 7",
        "Saba mode 2", "Saba mode 3", "Saba mode 4", "Saba mode 5", "Saba mode 6", "Saba mode 7",
        "Sikah mode 2", "Sikah mode 3", "Sikah mode 4", "Sikah mode 5", "Sikah mode 6", "Sikah mode 7",
        "Meantone 12 (19-TET) mode 2", "Meantone 12 (19-TET) mode 3", "Meantone 12 (19-TET) mode 4",
        "Meantone 12 (19-TET) mode 5", "Meantone 12 (19-TET) mode 6", "Meantone 12 (19-TET) mode 7",
        "Meantone 12 (19-TET) mode 8", "Meantone 12 (19-TET) mode 9", "Meantone 12 (19-TET) mode 10",
        "Meantone 12 (19-TET) mode 11", "Meantone 12 (19-TET) mode 12", "Kleismic (19-TET) mode 2",
        "Kleismic (19-TET) mode 3", "Kleismic (19-TET) mode 4", "Kleismic (19-TET) mode 5",
        "Kleismic (19-TET) mode 6", "Kleismic (19-TET) mode 7", "Sensi (19-TET) mode 2",
        "Sensi (19-TET) mode 3", "Sensi (19-TET) mode 4", "Sensi (19-TET) mode 5", "Sensi (19-TET) mode 6",
        "Sensi (19-TET) mode 7", "Sensi (19-TET) mode 8", "Negri (19-TET) mode 2", "Negri (19-TET) mode 3",
        "Negri (19-TET) mode 4", "Negri (19-TET) mode 5", "Negri (19-TET) mode 6", "Negri (19-TET) mode 7",
        "Negri (19-TET) mode 8", "Negri (19-TET) mode 9", "Semaphore (19-TET) mode 2",
        "Semaphore (19-TET) mode 3", "Semaphore (19-TET) mode 4", "Semaphore (19-TET) mode 5",
        "Semaphore (19-TET) mode 6", "Semaphore (19-TET) mode 7", "Semaphore (19-TET) mode 8",
        "Semaphore (19-TET) mode 9", "Magic (19-TET) mode 2", "Magic (19-TET) mode 3",
        "Magic (19-TET) mode 4", "Magic (19-TET) mode 5", "Magic (19-TET) mode 6", "Magic (19-TET) mode 7",
        "Magic (19-TET) mode 8", "Magic (19-TET) mode 9", "Magic (19-TET) mode 10",
        "Godzilla (19-TET) mode 2", "Godzilla (19-TET) mode 3", "Godzilla (19-TET) mode 4",
        "Godzilla (19-TET) mode 5", "Mohajira (31-TET) mode 2", "Mohajira (31-TET) mode 3",
        "Mohajira (31-TET) mode 4", "Mohajira (31-TET) mode 5", "Mohajira (31-TET) mode 6",
        "Mohajira (31-TET) mode 7", "Orwell (31-TET) mode 2", "Orwell (31-TET) mode 3",
        "Orwell (31-TET) mode 4", "Orwell (31-TET) mode 5", "Orwell (31-TET) mode 6",
        "Orwell (31-TET) mode 7", "Orwell (31-TET) mode 8", "Orwell (31-TET) mode 9",
        "Miracle (31-TET) mode 2", "Miracle (31-TET) mode 3", "Miracle (31-TET) mode 4",
        "Miracle (31-TET) mode 5", "Miracle (31-TET) mode 6", "Miracle (31-TET) mode 7",
        "Miracle (31-TET) mode 8", "Miracle (31-TET) mode 9", "Miracle (31-TET) mode 10",
        "Harmonic 8-15 (31-TET) mode 2", "Harmonic 8-15 (31-TET) mode 3", "Harmonic 8-15 (31-TET) mode 4",
        "Harmonic 8-15 (31-TET) mode 5", "Harmonic 8-15 (31-TET) mode 6", "Harmonic 8-15 (31-TET) mode 7",
        "Harmonic 8-15 (31-TET) mode 8", "Septimal Minor (31-TET) mode 2", "Septimal Minor (31-TET) mode 3",
        "Septimal Minor (31-TET) mode 4", "Septimal Minor (31-TET) mode 5", "Septimal Minor (31-TET) mode 6",
        "Septimal Minor (31-TET) mode 7" })
    {
        INFO (name);
        CHECK (theory::scales::findByName (name) != nullptr);
    }
}

TEST_CASE ("The accompaniments and timbres of the saved projects are known", "[saves]")
{
    for (const std::string_view id : { "block", "repeated", "arpeggioUp", "arpeggioUpDown", "alberti", "bassChord", "comping", "strumming" })
    {
        INFO (id);
        CHECK (theory::accompanimentId (theory::accompanimentFromId (id)) == id);
    }
    for (const std::string_view id : {
        "harmonic", "piano", "guitar", "clarinet", "bell", "bar", "renat", "bonang" })
    {
        INFO (id);
        const auto all = analysis::spectrumPresets();
        CHECK (std::any_of (all.begin(), all.end(), [id] (const auto& p) { return id == p.id; }));
    }
}
