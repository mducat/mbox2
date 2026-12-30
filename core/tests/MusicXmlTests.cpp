#include <catch2/catch_test_macros.hpp>

#include "mbox/notation/MusicXml.h"

#include <string>

using namespace mbox::notation;
using namespace mbox::theory;

namespace
{
    bool contains (const std::string& text, const std::string& part) { return text.find (part) != std::string::npos; }

    std::size_t count (const std::string& text, const std::string& part)
    {
        std::size_t n = 0;
        for (auto at = text.find (part); at != std::string::npos; at = text.find (part, at + part.size()))
            ++n;
        return n;
    }

    MusicXmlChord chord (int root, const ChordQuality& q, std::vector<int> notes, int ticks = 48, std::string roman = {})
    {
        return { Chord (PitchClass (root), q), std::move (notes), {}, std::move (roman), ticks };
    }

    // ii7 - V7 - Imaj7 in C major, one bar each.
    MusicXmlScore twoFiveOne()
    {
        MusicXmlScore s;
        s.title = "ii-V-I";
        s.chords = { chord (2, chords::minor7, { 50, 60, 65, 69 }, 48, "ii7"),
                     chord (7, chords::dominant7, { 43, 59, 65, 67 }, 48, "V7"),
                     chord (0, chords::major7, { 48, 59, 64, 67 }, 48, "Imaj7") };
        return s;
    }
} // namespace

TEST_CASE ("MusicXML: a progression on a grand staff, with chord symbols", "[musicxml]")
{
    MusicXmlInfo info;
    const auto xml = writeMusicXml (twoFiveOne(), &info);

    CHECK (info.measures == 3);
    CHECK (info.parts == 1);
    CHECK_FALSE (info.microtonal);
    CHECK (contains (xml, "<score-partwise version=\"4.0\">"));
    CHECK (contains (xml, "<work-title>ii-V-I</work-title>"));
    CHECK (contains (xml, "<divisions>12</divisions>"));
    CHECK (contains (xml, "<key><fifths>0</fifths><mode>major</mode></key>"));
    CHECK (contains (xml, "<time><beats>4</beats><beat-type>4</beat-type></time>"));
    CHECK (contains (xml, "<staves>2</staves>"));
    CHECK (contains (xml, "<per-minute>120</per-minute>"));

    CHECK (contains (xml, "<root><root-step>D</root-step></root>\n        <kind text=\"m7\">minor-seventh</kind>"));
    CHECK (contains (xml, "<kind text=\"7\">dominant</kind>"));
    CHECK (contains (xml, "<kind text=\"maj7\">major-seventh</kind>"));

    // D3 on the bass staff, the upper voices on the treble staff, whole notes.
    CHECK (contains (xml, "<pitch><step>D</step><octave>3</octave></pitch>\n        <duration>48</duration>\n        <voice>5</voice>\n        <type>whole</type>"));
    CHECK (contains (xml, "<pitch><step>A</step><octave>4</octave></pitch>"));
    CHECK (contains (xml, "<text>V7</text>"));
    CHECK (contains (xml, "<bar-style>light-heavy</bar-style>"));
    CHECK (count (xml, "<measure number=") == 3);
}

TEST_CASE ("MusicXML: sounds are cut at bar lines and tied, the last bar is completed", "[musicxml]")
{
    MusicXmlScore s;
    s.chords = { chord (0, chords::major, { 64, 67, 72 }, 72) }; // a bar and a half of 4/4, all on the treble staff
    MusicXmlInfo info;
    const auto xml = writeMusicXml (s, &info);

    CHECK (info.measures == 2);
    CHECK (contains (xml, "<duration>48</duration>\n        <tie type=\"start\"/>"));
    CHECK (contains (xml, "<duration>24</duration>\n        <tie type=\"stop\"/>"));
    CHECK (contains (xml, "<rest/>\n        <duration>24</duration>")); // the rest of bar 2
    CHECK (contains (xml, "<rest measure=\"yes\"/>"));                   // empty bass staff
}

TEST_CASE ("MusicXML: melody and bass parts, ties and triplets", "[musicxml]")
{
    auto s = twoFiveOne();
    // Bar 1: three eighth triplets, then E held over the bar line (tie), then nothing in bar 3.
    s.melody = { { 74, 0, 0, 4 }, { 72, 0, 4, 4 }, { 71, 0, 8, 4 },
                 { 72, 0, 12, 36, true }, { 72, 1, 0, 12 } };
    s.bass = { { 38, 0, 0, 24 }, { 45, 0, 24, 24 }, { 43, 1, 0, 48 }, { 36, 2, 0, 48 } };

    MusicXmlInfo info;
    const auto xml = writeMusicXml (s, &info);
    CHECK (info.parts == 3);
    CHECK (contains (xml, "<part-name>M\xc3\xa9lodie</part-name>"));
    CHECK (contains (xml, "<part-name>Basse</part-name>"));
    CHECK (count (xml, "<time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>") == 3);
    CHECK (count (xml, "<tuplet type=\"start\" bracket=\"yes\"/>") == 1);
    CHECK (count (xml, "<tuplet type=\"stop\"/>") == 1);
    CHECK (contains (xml, "<tied type=\"start\"/>"));
    CHECK (contains (xml, "<clef number=\"1\"><sign>F</sign><line>4</line></clef>"));

    // Chord symbols go on the top part: the melody, placed with <forward>.
    const auto melodyPart = xml.substr (xml.find ("<part id=\"P1\">"), xml.find ("<part id=\"P2\">") - xml.find ("<part id=\"P1\">"));
    CHECK (count (melodyPart, "<harmony") == 3);
    CHECK (count (xml, "<harmony") == 3);
}

TEST_CASE ("MusicXML: spelling follows the chord and the next note", "[musicxml]")
{
    MusicXmlScore s;
    // Db7 in C (tritone substitution): its seventh is Cb, not B.
    s.chords = { chord (1, chords::dominant7, { 49, 59, 65, 68 }, 48) };
    // Melody: C# (passing) up to D, written as C#; Eb (passing) down to D, written as Eb.
    s.melody = { { 73, 0, 0, 12, false, false }, { 74, 0, 12, 12 }, { 75, 0, 24, 12, false, false }, { 74, 0, 36, 12 } };
    const auto xml = writeMusicXml (s);

    CHECK (contains (xml, "<root><root-step>D</root-step><root-alter>-1</root-alter></root>"));
    CHECK (contains (xml, "<pitch><step>C</step><alter>-1</alter><octave>4</octave></pitch>")); // Cb4 (MIDI 59)
    CHECK (contains (xml, "<pitch><step>C</step><alter>1</alter><octave>5</octave></pitch>"));  // C#5
    CHECK (contains (xml, "<pitch><step>E</step><alter>-1</alter><octave>5</octave></pitch>")); // Eb5
}

TEST_CASE ("MusicXML: a symbol typed by hand is kept, slash bass and 6/9 read right", "[musicxml]")
{
    MusicXmlScore s;
    s.chords = { chord (10, chords::sus4, { 44, 58, 63, 65 }), chord (0, chords::major6, { 48, 62, 64, 69 }) };
    s.chords[0].symbol = "Bb7sus4/Ab";
    s.chords[1].symbol = "C6/9";
    const auto xml = writeMusicXml (s);

    CHECK (contains (xml, "<root-step>B</root-step><root-alter>-1</root-alter></root>\n        <kind text=\"7sus4\">other</kind>\n"
                          "        <bass><bass-step>A</bass-step><bass-alter>-1</bass-alter></bass>"));
    CHECK (contains (xml, "<kind text=\"6/9\">other</kind>\n      </harmony>"));
}

TEST_CASE ("MusicXML: extended chords get their MusicXML kind", "[musicxml]")
{
    MusicXmlScore s;
    s.chords = { chord (2, chords::minor7, { 50, 60, 64, 65 }), chord (7, chords::dominant7, { 43, 57, 59, 65 }) };
    s.chords[0].symbol = "Dm9";
    s.chords[1].symbol = "G13";
    const auto xml = writeMusicXml (s);
    CHECK (contains (xml, "<kind text=\"m9\">minor-ninth</kind>"));
    CHECK (contains (xml, "<kind text=\"13\">dominant-13th</kind>"));
}

TEST_CASE ("MusicXML: an inversion gets a slash bass", "[musicxml]")
{
    MusicXmlScore s;
    s.chords = { chord (0, chords::major, { 52, 60, 67 }) }; // C/E
    const auto xml = writeMusicXml (s);
    CHECK (contains (xml, "<bass><bass-step>E</bass-step></bass>"));
}

TEST_CASE ("MusicXML: N-TET notes keep their exact pitch as a decimal alteration", "[musicxml]")
{
    MusicXmlScore s;
    s.tuning = Tuning::equal (24);
    // C major triad of 24-TET (C4 = 120), and a melody note half a semitone above C5.
    s.chords = { { Chord (PitchClass (0, 24), chords::major), { 120, 128, 134 }, {}, {}, 48 } };
    s.melody = { { 145, 0, 0, 48 } };

    MusicXmlInfo info;
    const auto xml = writeMusicXml (s, &info);
    CHECK (info.microtonal);
    CHECK (contains (xml, "<pitch><step>E</step><octave>4</octave></pitch>"));
    CHECK (contains (xml, "<pitch><step>C</step><alter>0.5</alter><octave>5</octave></pitch>"));
    CHECK (contains (xml, "<accidental>quarter-sharp</accidental>"));
    CHECK (contains (xml, "<miscellaneous-field name=\"tuning\">"));
}

TEST_CASE ("MusicXML: 19-TET notes are written as the closest 12-TET notes, with their cents", "[musicxml]")
{
    MusicXmlScore s;
    s.tuning = Tuning::equal (19);
    // E of 19-TET: step 6 = 378.9 cents, written E (400) - 21.1 cents.
    s.chords = { { Chord (PitchClass (0, 19), chords::major), { 95, 101, 106 }, {}, {}, 48 } };
    s.melody = { { 120, 0, 0, 24 }, { 122, 0, 24, 24 } }; // E5 (-21 cents), then F5 (+5.3 cents)

    MusicXmlInfo info;
    auto xml = writeMusicXml (s, &info);
    CHECK (info.microtonal);
    CHECK (contains (xml, "<pitch><step>E</step><octave>4</octave></pitch>"));
    CHECK (contains (xml, "<text>-21</text>"));
    CHECK (contains (xml, "<text>+5</text>"));
    CHECK_FALSE (contains (xml, "<accidental>"));

    // Exact pitches: decimal alterations, no cents under the notes.
    s.exactAlter = true;
    xml = writeMusicXml (s);
    CHECK (contains (xml, "<step>E</step><alter>-0.211</alter><octave>4</octave>"));
    CHECK_FALSE (contains (xml, "<text>-21</text>"));
}

TEST_CASE ("MusicXML: sections give rehearsal marks, double bars and repeat signs", "[musicxml]")
{
    MusicXmlScore s;
    for (int i = 0; i < 4; ++i)
        s.chords.push_back (chord (0, chords::major, { 48, 64, 67 }));
    s.chords.push_back (chord (7, chords::major, { 43, 62, 67 }, 24)); // half a bar: section C starts mid-bar
    s.chords.push_back (chord (0, chords::major, { 48, 64, 67 }, 24));
    s.sections = { { "A", 0, 2 }, { "B", 2, 1 }, { "C", 5, 3 } };

    MusicXmlInfo info;
    const auto xml = writeMusicXml (s, &info);
    CHECK (info.measures == 5);
    CHECK (contains (xml, "<rehearsal>A</rehearsal>"));
    CHECK (contains (xml, "<rehearsal>B</rehearsal>"));
    CHECK (contains (xml, "<rehearsal>C (\xc3\x97" "3)</rehearsal>")); // not on bar lines: no repeat signs
    CHECK (count (xml, "<repeat direction=\"forward\"/>") == 1);
    CHECK (count (xml, "<repeat direction=\"backward\"/>") == 1);
    CHECK_FALSE (contains (xml, "light-light")); // the repeat sign already closes A
}

TEST_CASE ("MusicXML: compound meter, minor key, text escaped", "[musicxml]")
{
    MusicXmlScore s;
    s.title = "Tom & Jerry <6/8>";
    s.meter = TimeSignature { 6, 8 };
    s.key = SpelledKey::fromPitchClass (PitchClass (9), true);
    s.chords = { chord (9, chords::minor, { 45, 60, 64 }, 36) };
    const auto xml = writeMusicXml (s);
    CHECK (contains (xml, "<work-title>Tom &amp; Jerry &lt;6/8&gt;</work-title>"));
    CHECK (contains (xml, "<time><beats>6</beats><beat-type>8</beat-type></time>"));
    CHECK (contains (xml, "<mode>minor</mode>"));
    CHECK (contains (xml, "<type>half</type>\n        <dot/>")); // a whole 6/8 bar: dotted half
    // 120 dotted quarters a minute = 180 quarters.
    CHECK (contains (xml, "<beat-unit>quarter</beat-unit><beat-unit-dot/><per-minute>120</per-minute>"));
    CHECK (contains (xml, "<sound tempo=\"180\"/>"));

    // A new tempo on the second chord, in the second bar.
    s.chords.push_back (chord (9, chords::minor, { 45, 60, 64 }, 36));
    s.tempoChanges = { { 1, 60.0 } };
    const auto changed = writeMusicXml (s);
    const auto second = changed.find ("<measure number=\"2\"");
    REQUIRE (second != std::string::npos);
    CHECK (changed.find ("<sound tempo=\"180\"/>") < second);
    CHECK (changed.find ("<sound tempo=\"90\"/>") > second);
    CHECK (contains (changed, "<per-minute>60</per-minute>"));
}

TEST_CASE ("MusicXML: arpeggio signs and tremolos", "[musicxml]")
{
    MusicXmlScore s;
    s.chords = { chord (0, chords::major, { 48, 64, 67, 72 }, 72), chord (0, chords::major, { 64, 67, 72 }, 24) };
    s.chords[0].gesture = ChordGesture::rolled;
    s.chords[1].gesture = ChordGesture::tremolo;
    const auto xml = writeMusicXml (s);
    CHECK (count (xml, "<arpeggiate/>") == 4); // every note, but not those tied to them in the next bar
    CHECK (count (xml, "<tremolo type=\"single\">3</tremolo>") == 1);
}
