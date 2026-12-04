/*
    mbox_chord_bench: measures the chord recognition of analyseRecording()
    against reference annotations.

        mbox_chord_bench [options] <dir or file.wav>...

    Every X.wav is analysed and compared with X.lab (MIREX format: one
    "start end label" line per chord, Harte labels such as C:maj, A:min7,
    Bb:7/3, N). The scores are the weighted chord symbol recall (WCSR) of
    MIREX, computed like mir_eval: the fraction of the annotated duration
    where the estimated chord matches the reference under a vocabulary:

        root      same root (N matches N)
        majmin    major / minor triads (reference chords that reduce to
                  neither are left out; sevenths count as their triad)
        thirds    same root and same third
        sevenths  maj, min, 7, maj7, min7 (other references left out)

    Options:
        --csv FILE      per-track scores as CSV
        --labs DIR      write the estimated chords of every track as .lab
        --no-sevenths   analyse with triads only
        --no-note-model chords from the least-squares notes only (no neural note model)
        --stability X   chordStability option of the analysis
        --quiet         totals only
*/

#include "mbox/analysis/Transcription.h"
#include "mbox/theory/Tuning.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using mbox::analysis::Transcription;

namespace
{
// -- WAV reader ---------------------------------------------------------------------

struct Audio
{
    std::vector<float> samples; // mono
    double sampleRate = 0.0;
};

std::optional<Audio> readWav (const fs::path& path, std::string& error)
{
    std::ifstream in (path, std::ios::binary);
    if (! in)
    {
        error = "cannot open";
        return std::nullopt;
    }
    std::vector<char> bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    auto u16 = [&] (std::size_t p) { return static_cast<std::uint32_t> (static_cast<unsigned char> (bytes[p]) | static_cast<unsigned char> (bytes[p + 1]) << 8); };
    auto u32 = [&] (std::size_t p) { return u16 (p) | u16 (p + 2) << 16; };

    if (bytes.size() < 12 || std::memcmp (bytes.data(), "RIFF", 4) != 0 || std::memcmp (bytes.data() + 8, "WAVE", 4) != 0)
    {
        error = "not a RIFF/WAVE file (convert FLAC/MP3 to WAV first)";
        return std::nullopt;
    }

    int format = 0, channels = 0, bits = 0;
    double rate = 0.0;
    std::size_t dataStart = 0, dataSize = 0;
    for (std::size_t p = 12; p + 8 <= bytes.size();)
    {
        const auto size = static_cast<std::size_t> (u32 (p + 4));
        if (std::memcmp (bytes.data() + p, "fmt ", 4) == 0 && p + 24 <= bytes.size())
        {
            format = static_cast<int> (u16 (p + 8));
            channels = static_cast<int> (u16 (p + 10));
            rate = u32 (p + 12);
            bits = static_cast<int> (u16 (p + 22));
            if (format == 0xFFFE && size >= 40)
                format = static_cast<int> (u16 (p + 32)); // WAVE_FORMAT_EXTENSIBLE: sub-format
        }
        else if (std::memcmp (bytes.data() + p, "data", 4) == 0)
        {
            dataStart = p + 8;
            dataSize = std::min (size, bytes.size() - dataStart);
            break;
        }
        p += 8 + size + (size & 1);
    }
    if (dataStart == 0 || channels <= 0 || rate <= 0.0 || ! ((format == 1 && (bits == 16 || bits == 24 || bits == 32)) || (format == 3 && bits == 32)))
    {
        error = "unsupported WAV format (PCM 16/24/32 or float 32 expected)";
        return std::nullopt;
    }

    const auto frameBytes = static_cast<std::size_t> (channels * bits / 8);
    const std::size_t frames = dataSize / frameBytes;
    Audio audio;
    audio.sampleRate = rate;
    audio.samples.resize (frames);
    for (std::size_t f = 0; f < frames; ++f)
    {
        double sum = 0.0;
        for (int c = 0; c < channels; ++c)
        {
            const std::size_t p = dataStart + f * frameBytes + static_cast<std::size_t> (c * bits / 8);
            double v = 0.0;
            if (format == 3)
            {
                const std::uint32_t raw = u32 (p);
                float x;
                std::memcpy (&x, &raw, 4);
                v = x;
            }
            else if (bits == 16)
                v = static_cast<std::int16_t> (u16 (p)) / 32768.0;
            else if (bits == 24)
            {
                const std::uint32_t raw = u16 (p) | static_cast<std::uint32_t> (static_cast<unsigned char> (bytes[p + 2])) << 16;
                v = static_cast<std::int32_t> (raw << 8) / 2147483648.0;
            }
            else
                v = static_cast<std::int32_t> (u32 (p)) / 2147483648.0;
            sum += v;
        }
        audio.samples[f] = static_cast<float> (sum / channels);
    }
    return audio;
}

// -- Chord labels ---------------------------------------------------------------------

/** A chord as a root and a set of semitones above it (bit 0 = root). Root -1 = N, -2 = X (unknown). */
struct Label
{
    int root = -1;
    std::bitset<12> tones;
    int bass = 0; // semitones above the root
};

std::optional<int> parseNoteName (const std::string& s, std::size_t& pos)
{
    static const std::map<char, int> natural { { 'C', 0 }, { 'D', 2 }, { 'E', 4 }, { 'F', 5 }, { 'G', 7 }, { 'A', 9 }, { 'B', 11 } };
    if (pos >= s.size())
        return std::nullopt;
    const auto it = natural.find (static_cast<char> (std::toupper (static_cast<unsigned char> (s[pos]))));
    if (it == natural.end())
        return std::nullopt;
    int pc = it->second;
    ++pos;
    while (pos < s.size() && (s[pos] == '#' || s[pos] == 'b'))
        pc += s[pos++] == '#' ? 1 : -1;
    return (pc % 12 + 12) % 12;
}

/** Harte degree ("b3", "#5", "9") -> semitones. */
std::optional<int> parseDegree (const std::string& d)
{
    static constexpr std::array<int, 14> major { 0, 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21 };
    std::size_t p = 0;
    int shift = 0;
    while (p < d.size() && (d[p] == 'b' || d[p] == '#'))
        shift += d[p++] == '#' ? 1 : -1;
    if (p >= d.size() || ! std::isdigit (static_cast<unsigned char> (d[p])))
        return std::nullopt;
    const int n = std::stoi (d.substr (p));
    if (n < 1 || n > 13)
        return std::nullopt;
    return ((major[static_cast<std::size_t> (n)] + shift) % 12 + 12) % 12;
}

const std::map<std::string, std::vector<int>>& shorthands()
{
    static const std::map<std::string, std::vector<int>> table {
        { "maj", { 0, 4, 7 } }, { "min", { 0, 3, 7 } }, { "dim", { 0, 3, 6 } }, { "aug", { 0, 4, 8 } },
        { "maj7", { 0, 4, 7, 11 } }, { "min7", { 0, 3, 7, 10 } }, { "7", { 0, 4, 7, 10 } },
        { "dim7", { 0, 3, 6, 9 } }, { "hdim7", { 0, 3, 6, 10 } }, { "minmaj7", { 0, 3, 7, 11 } },
        { "maj6", { 0, 4, 7, 9 } }, { "min6", { 0, 3, 7, 9 } }, { "9", { 0, 4, 7, 10, 2 } },
        { "maj9", { 0, 4, 7, 11, 2 } }, { "min9", { 0, 3, 7, 10, 2 } }, { "11", { 0, 4, 7, 10, 2, 5 } },
        { "min11", { 0, 3, 7, 10, 2, 5 } }, { "13", { 0, 4, 7, 10, 2, 9 } }, { "maj13", { 0, 4, 7, 11, 2, 9 } },
        { "min13", { 0, 3, 7, 10, 2, 9 } }, { "sus2", { 0, 2, 7 } }, { "sus4", { 0, 5, 7 } },
        { "1", { 0 } }, { "5", { 0, 7 } }, { "", { 0, 4, 7 } },
        // Common non-Harte spellings ("Am7", "Cmaj7", "Bdim"), accepted too.
        { "m", { 0, 3, 7 } }, { "m7", { 0, 3, 7, 10 } }, { "M7", { 0, 4, 7, 11 } }, { "m7b5", { 0, 3, 6, 10 } },
        { "6", { 0, 4, 7, 9 } }, { "m6", { 0, 3, 7, 9 } }, { "mmaj7", { 0, 3, 7, 11 } }, { "+", { 0, 4, 8 } },
        { "o", { 0, 3, 6 } }, { "o7", { 0, 3, 6, 9 } }, { "M", { 0, 4, 7 } },
    };
    return table;
}

std::optional<Label> parseLabel (std::string s)
{
    Label l;
    if (s == "N" || s == "N.C." || s == "NC")
        return l;
    if (s == "X")
    {
        l.root = -2;
        return l;
    }

    std::size_t pos = 0;
    const auto root = parseNoteName (s, pos);
    if (! root)
        return std::nullopt;
    l.root = *root;

    std::string rest = s.substr (pos), bass;
    if (const auto slash = rest.find ('/'); slash != std::string::npos)
        bass = rest.substr (slash + 1), rest = rest.substr (0, slash);
    if (! rest.empty() && rest[0] == ':')
        rest = rest.substr (1);

    std::string shorthand = rest, list;
    if (const auto paren = rest.find ('('); paren != std::string::npos)
    {
        shorthand = rest.substr (0, paren);
        const auto close = rest.find (')', paren);
        list = rest.substr (paren + 1, close == std::string::npos ? std::string::npos : close - paren - 1);
        if (shorthand.empty())
            shorthand = "1"; // C:(1,3,5): only the listed degrees
    }
    const auto it = shorthands().find (shorthand);
    if (it == shorthands().end())
        return std::nullopt;
    for (const int t : it->second)
        l.tones.set (static_cast<std::size_t> (t));

    std::stringstream ss (list);
    for (std::string d; std::getline (ss, d, ',');)
    {
        d.erase (std::remove (d.begin(), d.end(), ' '), d.end());
        const bool remove = ! d.empty() && d[0] == '*';
        const auto st = parseDegree (remove ? d.substr (1) : d);
        if (! st)
            continue;
        l.tones.set (static_cast<std::size_t> (*st), ! remove);
    }
    if (! bass.empty())
    {
        if (const auto st = parseDegree (bass))
            l.bass = *st;
        else
        {
            std::size_t p = 0;
            if (const auto pc = parseNoteName (bass, p))
                l.bass = (*pc - l.root + 12) % 12;
        }
    }
    return l;
}

struct Segment
{
    double start, end;
    Label label;
};

std::vector<Segment> readLab (const fs::path& path, int& unparsed)
{
    std::vector<Segment> out;
    std::ifstream in (path);
    for (std::string line; std::getline (in, line);)
    {
        std::stringstream ss (line);
        double a = 0.0, b = 0.0;
        std::string label;
        if (! (ss >> a >> b >> label))
            continue;
        if (const auto l = parseLabel (label))
            out.push_back ({ a, b, *l });
        else
        {
            ++unparsed;
            out.push_back ({ a, b, Label { -2, {}, 0 } }); // unknown: left out of the scores
        }
    }
    return out;
}

Label fromTranscription (const mbox::analysis::TranscribedChord& c)
{
    Label l;
    if (! c.chord)
        return l;
    const auto root12 = c.chord->root().convertedTo (12);
    l.root = root12.value();
    for (const int s : c.chord->quality().stepsIn (12))
        l.tones.set (static_cast<std::size_t> ((s % 12 + 12) % 12));
    if (c.bass)
        l.bass = (c.bass->convertedTo (12).value() - l.root + 12) % 12;
    return l;
}

std::string toHarte (const Label& l)
{
    static const char* names[] { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    if (l.root == -1)
        return "N";
    if (l.root < 0)
        return "X";
    for (const auto& [name, tones] : shorthands())
    {
        if (name.empty() || ! std::islower (static_cast<unsigned char> (name[0])) && ! std::isdigit (static_cast<unsigned char> (name[0])))
            continue;
        if (name == "m" || name == "m7" || name == "m6" || name == "m7b5" || name == "mmaj7")
            continue;
        std::bitset<12> b;
        for (const int t : tones)
            b.set (static_cast<std::size_t> (t));
        if (b == l.tones)
            return std::string (names[l.root]) + ":" + name;
    }
    return std::string (names[l.root]) + ":(" + l.tones.to_string() + ")";
}

// -- Comparison (mir_eval semantics) ----------------------------------------------------------

std::bitset<12> bits (std::initializer_list<int> tones)
{
    std::bitset<12> b;
    for (const int t : tones)
        b.set (static_cast<std::size_t> (t));
    return b;
}

/** Triad part of a chord (semitones 0..7): the comparison base of majmin. */
std::bitset<12> lowPart (const std::bitset<12>& t)
{
    std::bitset<12> b;
    for (std::size_t i = 0; i < 8; ++i)
        b[i] = t[i];
    return b;
}

enum Vocabulary { kRoot, kMajMin, kThirds, kSevenths, kNumVocabularies };
const char* kVocabularyNames[] { "root", "majmin", "thirds", "sevenths" };

/** 1 = correct, 0 = wrong, -1 = reference left out of this vocabulary. */
int compare (const Label& ref, const Label& est, Vocabulary v)
{
    if (ref.root == -2)
        return -1;
    const bool refN = ref.root == -1, estN = est.root == -1 || est.root == -2;

    switch (v)
    {
        case kRoot:
            if (refN)
                return estN ? 1 : 0;
            return ! estN && ref.root == est.root ? 1 : 0;

        case kThirds:
        {
            if (refN)
                return estN ? 1 : 0;
            if (estN)
                return 0;
            auto third = [] (const Label& l) { return l.tones[3] ? 3 : l.tones[4] ? 4 : 0; };
            return ref.root == est.root && third (ref) == third (est) ? 1 : 0;
        }

        case kMajMin:
        {
            static const auto maj = bits ({ 0, 4, 7 }), min = bits ({ 0, 3, 7 });
            if (refN)
                return estN ? 1 : 0;
            const auto r = lowPart (ref.tones);
            if (r != maj && r != min)
                return -1;
            if (estN)
                return 0;
            return ref.root == est.root && lowPart (est.tones) == r ? 1 : 0;
        }

        case kSevenths:
        {
            static const std::array allowed { bits ({ 0, 4, 7 }), bits ({ 0, 3, 7 }), bits ({ 0, 4, 7, 11 }),
                                              bits ({ 0, 4, 7, 10 }), bits ({ 0, 3, 7, 10 }) };
            if (refN)
                return estN ? 1 : 0;
            // Reduce to the seventh chord (drop extensions 9, 11, 13).
            auto reduce = [] (const std::bitset<12>& t)
            {
                auto b = lowPart (t);
                b[10] = t[10];
                b[11] = t[11];
                b[2] = b[5] = false;
                b[9] = false;
                return b;
            };
            const auto r = reduce (ref.tones);
            if (std::find (allowed.begin(), allowed.end(), r) == allowed.end())
                return -1;
            if (estN)
                return 0;
            return ref.root == est.root && reduce (est.tones) == r ? 1 : 0;
        }
        default:
            return -1;
    }
}

struct Score
{
    std::array<double, kNumVocabularies> correct {}, total {};
    void add (const Score& o)
    {
        for (int v = 0; v < kNumVocabularies; ++v)
            correct[static_cast<std::size_t> (v)] += o.correct[static_cast<std::size_t> (v)], total[static_cast<std::size_t> (v)] += o.total[static_cast<std::size_t> (v)];
    }
    double ratio (int v) const
    {
        const auto i = static_cast<std::size_t> (v);
        return total[i] > 0.0 ? correct[i] / total[i] : 0.0;
    }
};

Score evaluate (const std::vector<Segment>& reference, const std::vector<Segment>& estimate)
{
    // Exact interval intersection of the two segmentations.
    Score s;
    std::size_t j = 0;
    for (const auto& r : reference)
    {
        double covered = r.start;
        while (j > 0 && estimate[j - 1].end > r.start)
            --j;
        for (std::size_t k = j; k < estimate.size() && estimate[k].start < r.end; ++k)
        {
            const double a = std::max (r.start, estimate[k].start), b = std::min (r.end, estimate[k].end);
            if (b <= a)
                continue;
            for (int v = 0; v < kNumVocabularies; ++v)
            {
                const int c = compare (r.label, estimate[k].label, static_cast<Vocabulary> (v));
                if (c >= 0)
                {
                    s.total[static_cast<std::size_t> (v)] += b - a;
                    s.correct[static_cast<std::size_t> (v)] += c * (b - a);
                }
            }
            covered = std::max (covered, b);
            j = k;
        }
        // Reference time with no estimate at all counts as "N" estimated.
        if (covered < r.end)
            for (int v = 0; v < kNumVocabularies; ++v)
                if (const int c = compare (r.label, Label {}, static_cast<Vocabulary> (v)); c >= 0)
                {
                    s.total[static_cast<std::size_t> (v)] += r.end - covered;
                    s.correct[static_cast<std::size_t> (v)] += c * (r.end - covered);
                }
    }
    return s;
}
} // namespace

int main (int argc, char** argv)
{
    std::vector<fs::path> inputs;
    std::string csvPath, labDir;
    bool quiet = false;
    mbox::analysis::TranscriptionOptions options;
    options.detectMelody = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--csv" && i + 1 < argc)
            csvPath = argv[++i];
        else if (a == "--labs" && i + 1 < argc)
            labDir = argv[++i];
        else if (a == "--no-note-model")
            options.noteModel = false;
        else if (a == "--no-sevenths")
            options.sevenths = false;
        else if (a == "--stability" && i + 1 < argc)
            options.chordStability = std::stod (argv[++i]);
        else if (a == "--quiet")
            quiet = true;
        else if (a == "-h" || a == "--help")
        {
            std::cout << "usage: mbox_chord_bench [--csv FILE] [--labs DIR] [--no-sevenths] [--no-note-model] [--stability X] [--quiet] <dir|file.wav>...\n";
            return 0;
        }
        else
            inputs.emplace_back (a);
    }

    std::vector<fs::path> tracks;
    for (const auto& in : inputs)
    {
        if (fs::is_directory (in))
        {
            for (const auto& e : fs::recursive_directory_iterator (in))
                if (e.is_regular_file() && e.path().extension() == ".wav" && fs::exists (fs::path (e.path()).replace_extension (".lab")))
                    tracks.push_back (e.path());
        }
        else if (fs::exists (in))
            tracks.push_back (in);
    }
    std::sort (tracks.begin(), tracks.end());
    if (tracks.empty())
    {
        std::cerr << "no WAV file with a matching .lab found\n";
        return 1;
    }
    if (! labDir.empty())
        fs::create_directories (labDir);

    std::ofstream csv;
    if (! csvPath.empty())
    {
        csv.open (csvPath);
        csv << "track,seconds";
        for (const auto* n : kVocabularyNames)
            csv << "," << n;
        csv << "\n";
    }

    const auto tuning = mbox::theory::Tuning::equal (12);
    std::map<std::string, Score> perGroup;
    Score all;
    double audioSeconds = 0.0, analysisSeconds = 0.0;

    if (! quiet)
        std::printf ("%-36s %7s %7s %7s %7s %6s\n", "track", "root", "majmin", "thirds", "7ths", "bpm");

    for (const auto& path : tracks)
    {
        std::string error;
        const auto audio = readWav (path, error);
        if (! audio)
        {
            std::cerr << path.string() << ": " << error << "\n";
            continue;
        }
        int unparsed = 0;
        const auto reference = readLab (fs::path (path).replace_extension (".lab"), unparsed);
        if (unparsed > 0)
            std::cerr << path.filename().string() << ": " << unparsed << " reference labels not understood (left out)\n";

        const auto t0 = std::chrono::steady_clock::now();
        const auto result = mbox::analysis::analyseRecording (audio->samples, audio->sampleRate, tuning, options);
        analysisSeconds += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        audioSeconds += result.duration;

        std::vector<Segment> estimate;
        for (const auto& c : result.chords)
            estimate.push_back ({ c.start, c.end, fromTranscription (c) });

        if (! labDir.empty())
        {
            std::ofstream out (fs::path (labDir) / fs::path (path.filename()).replace_extension (".lab"));
            for (const auto& e : estimate)
                out << e.start << "\t" << e.end << "\t" << toHarte (e.label) << "\n";
        }

        const auto score = evaluate (reference, estimate);
        all.add (score);
        const auto name = path.stem().string();
        perGroup[name.substr (0, name.find ('-'))].add (score);

        if (! quiet)
            std::printf ("%-36s %6.1f%% %6.1f%% %6.1f%% %6.1f%% %6.1f\n", name.substr (0, 36).c_str(),
                         100 * score.ratio (kRoot), 100 * score.ratio (kMajMin), 100 * score.ratio (kThirds), 100 * score.ratio (kSevenths), result.tempoBpm);
        if (csv)
        {
            csv << name << "," << result.duration;
            for (int v = 0; v < kNumVocabularies; ++v)
                csv << "," << score.ratio (v);
            csv << "\n";
        }
    }

    std::printf ("\n%-36s %7s %7s %7s %7s\n", "WCSR", "root", "majmin", "thirds", "7ths");
    for (const auto& [group, s] : perGroup)
        std::printf ("%-36s %6.1f%% %6.1f%% %6.1f%% %6.1f%%\n", group.c_str(), 100 * s.ratio (kRoot), 100 * s.ratio (kMajMin), 100 * s.ratio (kThirds), 100 * s.ratio (kSevenths));
    std::printf ("%-36s %6.1f%% %6.1f%% %6.1f%% %6.1f%%\n", "ALL", 100 * all.ratio (kRoot), 100 * all.ratio (kMajMin), 100 * all.ratio (kThirds), 100 * all.ratio (kSevenths));
    std::printf ("\n%zu tracks, %.0f s of audio analysed in %.1f s\n", tracks.size(), audioSeconds, analysisSeconds);
    return 0;
}
