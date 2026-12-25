// Command line renderer: a WAV file in, a video (or one picture of it) out.
// Handy to work on a motif without starting the plugin.

#include <mbox/video/VideoRenderer.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace mbox;

namespace
{
    struct Wav
    {
        std::vector<std::vector<float>> channels;
        double sampleRate = 0.0;
    };

    Wav readWav (const std::string& path)
    {
        std::ifstream in (path, std::ios::binary);
        const std::vector<char> data { std::istreambuf_iterator<char> (in), {} };
        auto number = [&] (std::size_t at, std::size_t bytes)
        {
            std::uint32_t v = 0;
            for (std::size_t i = 0; i < bytes; ++i)
                v |= static_cast<std::uint32_t> (static_cast<unsigned char> (data.at (at + i))) << (8 * i);
            return v;
        };
        if (data.size() < 44 || std::memcmp (data.data(), "RIFF", 4) != 0 || std::memcmp (data.data() + 8, "WAVE", 4) != 0)
            throw std::runtime_error (path + ": not a WAV file");

        Wav wav;
        std::uint32_t code = 0, channels = 0, bits = 0;
        for (std::size_t at = 12; at + 8 <= data.size();)
        {
            const std::size_t size = number (at + 4, 4), body = at + 8;
            if (std::memcmp (data.data() + at, "fmt ", 4) == 0)
            {
                code = number (body, 2);
                channels = number (body + 2, 2);
                wav.sampleRate = number (body + 4, 4);
                bits = number (body + 14, 2);
                if (code == 0xfffe)
                    code = number (body + 24, 2);
            }
            else if (std::memcmp (data.data() + at, "data", 4) == 0)
            {
                const std::size_t bytes = bits / 8;
                if (channels == 0 || ! ((code == 1 && (bits == 16 || bits == 24 || bits == 32)) || (code == 3 && bits == 32)))
                    throw std::runtime_error (path + ": unsupported sample format");
                const std::size_t frames = std::min (size, data.size() - body) / (bytes * channels);
                wav.channels.assign (std::min (channels, 2u), std::vector<float> (frames));
                for (std::size_t f = 0; f < frames; ++f)
                    for (std::size_t c = 0; c < wav.channels.size(); ++c)
                    {
                        const std::uint32_t raw = number (body + (f * channels + c) * bytes, bytes);
                        float v = 0.0f;
                        if (code == 3)
                            std::memcpy (&v, &raw, 4);
                        else
                            v = static_cast<float> (static_cast<std::int32_t> (raw << (32 - bits))) / 2147483648.0f;
                        wav.channels[c][f] = v;
                    }
                return wav;
            }
            at = body + size + (size & 1);
        }
        throw std::runtime_error (path + ": no sound in the file");
    }

    int usage()
    {
        std::puts ("mbox_render_video <in.wav> <out.mp4 | out.ppm> [options]\n"
                   "  --motif <id>        see the list below\n"
                   "  --palette <0..4>    notes, ember, ocean, neon, ink\n"
                   "  --size <W>x<H>      default 1920x1080\n"
                   "  --fps <n>           default 30\n"
                   "  --from / --to <s>   part of the recording (seconds)\n"
                   "  --at <s>            instant of a picture (.ppm)\n"
                   "  --reaction / --halo / --speed <0..1>\n"
                   "  --names <0|1>       names of the notes and chords, on the motifs that write them\n"
                   "  --divisions <N>     equal temperament (default 12)\n"
                   "  --preset <n>        effects ready to use (see below)\n"
                   "  --set <id>=<value>  a parameter of the motif (after --motif), or --effect <id>=<value>\n\nMotifs:");
        const auto print = [] (const video::Parameter& p) { std::printf ("      %-13s %g..%g (%g)  %s\n", p.id, p.low, p.high, p.usual, p.name); };
        for (const auto& m : video::allMotifs())
        {
            std::printf ("  %-9s %s : %s\n", m.id, m.name, m.description);
            for (const auto& p : m.parameters)
                print (p);
        }
        std::puts ("\nEffects:");
        for (const auto& p : video::effectParameters())
            print (p);
        std::puts ("\nPresets:");
        for (std::size_t i = 0; i < video::effectPresets().size(); ++i)
            std::printf ("  %zu  %s\n", i, video::effectPresets()[i].name);
        return 1;
    }
}

/** "id=value" into the values of these parameters; false when there is no such id. */
static bool assign (const std::vector<video::Parameter>& parameters, video::Values& values, const std::string& text)
{
    const auto equals = text.find ('=');
    for (std::size_t i = 0; i < parameters.size() && equals != std::string::npos; ++i)
        if (text.substr (0, equals) == parameters[i].id)
        {
            values = video::completed (parameters, values);
            values[i] = std::stof (text.substr (equals + 1));
            return true;
        }
    return false;
}

int main (int argc, char** argv)
try
{
    if (argc < 3 || (argc - 3) % 2 != 0)
        return usage();

    const std::string input = argv[1], output = argv[2];
    video::RenderRequest request;
    request.motif = &video::allMotifs().front();
    double at = 0.0;
    int divisions = 12;
    for (int i = 3; i + 1 < argc; i += 2)
    {
        const std::string option = argv[i], value = argv[i + 1];
        if (option == "--motif") request.motif = video::findMotif (value);
        else if (option == "--palette") request.style.palette = static_cast<video::Palette> (std::clamp (std::stoi (value), 0, static_cast<int> (video::Palette::count) - 1));
        else if (option == "--size") { if (std::sscanf (value.c_str(), "%dx%d", &request.format.width, &request.format.height) != 2) return usage(); }
        else if (option == "--fps") request.format.framesPerSecond = std::stoi (value);
        else if (option == "--from") request.start = std::stod (value);
        else if (option == "--to") request.end = std::stod (value);
        else if (option == "--at") at = std::stod (value);
        else if (option == "--reaction") request.style.reaction = std::stof (value);
        else if (option == "--halo") request.style.halo = std::stof (value);
        else if (option == "--speed") request.style.speed = std::stof (value);
        else if (option == "--names") request.style.names = value != "0";
        else if (option == "--divisions") divisions = std::stoi (value);
        else if (option == "--preset") request.style.effects = video::effectPresets().at (std::stoul (value)).values;
        else if (option == "--effect") { if (! assign (video::effectParameters(), request.style.effects, value)) return usage(); }
        else if (option == "--set") { if (request.motif == nullptr || ! assign (request.motif->parameters, request.style.own, value)) return usage(); }
        else return usage();
    }
    if (request.motif == nullptr)
        return usage();

    using Clock = std::chrono::steady_clock;
    auto since = [] (Clock::time_point t) { return std::chrono::duration<double> (Clock::now() - t).count(); };

    const auto wav = readWav (input);
    std::vector<float> mono (wav.channels.front().size());
    for (const auto& channel : wav.channels)
        for (std::size_t i = 0; i < mono.size(); ++i)
            mono[i] += channel[i] / static_cast<float> (wav.channels.size());

    auto t = Clock::now();
    const auto track = video::FeatureTrack::analyse (mono, wav.sampleRate, theory::Tuning::equal (divisions));
    std::printf ("%.1f s of sound analysed in %.2f s, %zu attacks\n", track.duration(), since (t), track.onsets().size());

    t = Clock::now();
    if (output.ends_with (".ppm"))
    {
        video::Canvas canvas (request.format.width, request.format.height);
        video::drawFrame (canvas, *request.motif, track, at, request.style);
        std::printf ("%s: drawn in %.1f ms\n", request.motif->id, since (t) * 1000.0);
        std::vector<std::uint8_t> bgra (static_cast<std::size_t> (canvas.width()) * static_cast<std::size_t> (canvas.height()) * 4);
        canvas.toBgra (bgra.data(), static_cast<std::size_t> (canvas.width()) * 4);
        std::ofstream out (output, std::ios::binary);
        out << "P6\n" << canvas.width() << ' ' << canvas.height() << "\n255\n";
        for (std::size_t i = 0; i < bgra.size(); i += 4)
        {
            const char rgb[] { static_cast<char> (bgra[i + 2]), static_cast<char> (bgra[i + 1]), static_cast<char> (bgra[i]) };
            out.write (rgb, 3);
        }
        return out ? 0 : 1;
    }

    const auto result = video::renderVideo (request, track, wav.channels, wav.sampleRate, output);
    if (! result.ok)
    {
        std::fprintf (stderr, "%s\n", result.error.c_str());
        return 1;
    }
    const double seconds = since (t);
    std::printf ("%s: %d frames in %.1f s (%.0f per second)\n", output.c_str(), result.frames, seconds, result.frames / seconds);
    return 0;
}
catch (const std::exception& e)
{
    std::fprintf (stderr, "%s\n", e.what());
    return 1;
}
