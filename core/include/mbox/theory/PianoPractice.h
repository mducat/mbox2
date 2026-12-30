#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace mbox::theory::practice
{

/**
    Practising a piece on the piano: which hand plays each note, and what was
    played compared with what was expected.

    Times are in seconds of the piece at its own tempo. Practising slower only
    changes how fast that time goes by, so nothing here depends on it but the
    tolerance (toleranceSeconds).
*/

enum class Hand  { left, right };
enum class Hands { both, right, left };

/** Where a note comes from, which tells the hand that plays it. */
enum class Part { melody, chords, bass };

struct Note
{
    int key = 60;       // of a 12-key keyboard (MIDI note)
    int pitch = 60;     // in the tuning of the piece: what is heard
    double start = 0.0;
    double end = 0.0;
    Part part = Part::chords;
    Hand hand = Hand::right;    // set by prepare()
    double rollDelay = 0.0;     // in a rolled chord, how long after its start this note comes
    float velocity = 0.8f;
    double cents = 0.0;         // adaptive intonation
};

/** Notes closer than this are struck together. */
inline constexpr double kTogether = 1.0e-3;

/**
    Notes ready to be practised, sorted by time then key: a key doubled by two
    parts is struck once, a key is released before it is struck again, and
    each note is given a hand. The melody is for the right hand and the bass for
    the left one; the chords go to the left hand as far as it reaches from the
    bass, or to the right one when it is free and the chord is high.
*/
std::vector<Note> prepare (std::vector<Note> notes);

bool plays (Hands hands, Hand hand) noexcept;

/** How far from its time a note still counts, in seconds of the piece: a little more real time when it is played slower. */
double toleranceSeconds (double speed) noexcept;

enum class Verdict
{
    notAsked, // for the other hand, or outside the passage
    pending,
    hit,
    missed
};

struct Result
{
    Verdict verdict = Verdict::notAsked;
    double offset = 0.0;  // hit: seconds of the piece after the right time (negative: early)
    double quality = 0.0; // hit: 1 in time, down to 0.5 at the limit of the tolerance
    bool clean = true;    // waiting: no wrong key before it
};

/** One go at a passage. */
class Run
{
public:
    struct Settings
    {
        Hands hands = Hands::both;
        bool waits = false;      // the piece waits for the right keys, instead of going on in tempo
        bool exactOctave = true; // false: the right note in any octave will do
        double from = 0.0, to = 1.0e9;
        double tolerance = 0.15; // see toleranceSeconds
    };

    Run (std::vector<Note> preparedNotes, Settings);

    enum class Answer
    {
        right,
        wrong,
        ignored // before the start, or a key already right
    };

    struct Strike
    {
        Answer answer = Answer::ignored;
        int note = -1; // right: index of the note
    };

    /** A key struck at `time`. */
    Strike strike (int key, double time);

    /** In tempo: the notes whose time is over by `time` are missed. */
    void advance (double time);

    /** After a change of speed. */
    void setTolerance (double seconds) noexcept { settings.tolerance = seconds; }

    /** Waiting: the time the piece can't go past before the right keys are struck; nullopt at the end, and in tempo. */
    std::optional<double> waitsAt() const noexcept;

    /** Notes the piece waits for. */
    std::vector<int> expected() const;

    const std::vector<Note>& notes() const noexcept { return all; }
    const Settings& getSettings() const noexcept { return settings; }
    const Result& result (int note) const { return results[static_cast<std::size_t> (note)]; }

    int total() const noexcept { return asked; }
    int count (Verdict) const noexcept;
    int cleanCount() const noexcept; // hit without a wrong key before
    int wrongKeys() const noexcept { return wrong; }
    bool finished() const noexcept { return count (Verdict::pending) == 0; }
    bool anythingPlayed() const noexcept { return played; }

    /** Mean of the offsets of the notes hit, in seconds of the piece. */
    double meanOffset() const noexcept;

    /**
        Accuracy from 0 to 100: every note is worth 1 in time and down to 0.5 when
        early or late, 0 when missed; a wrong key counts as one more missed note.
    */
    double score() const noexcept;

private:
    bool matches (const Note&, int key) const noexcept;
    void findStep();

    std::vector<Note> all;
    std::vector<Result> results;
    Settings settings;
    int asked = 0, wrong = 0;
    bool played = false;
    std::size_t stepBegin = 0, stepEnd = 0; // waiting: the notes struck together that come next
};

} // namespace mbox::theory::practice
