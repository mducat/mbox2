#ifndef _WIN32

#include "mbox/video/Mp4Writer.h"
#include "mbox/i18n/Translation.h"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

extern char** environ;

namespace mbox::video
{

namespace
{
    void writeWav (const std::filesystem::path& path, const Soundtrack& sound)
    {
        std::ofstream out (path, std::ios::binary);
        auto put = [&] (std::uint32_t v, int bytes)
        {
            for (int i = 0; i < bytes; ++i)
                out.put (static_cast<char> ((v >> (8 * i)) & 0xff));
        };
        const auto bytes = static_cast<std::uint32_t> (sound.samples.size() * 2);
        const auto channels = static_cast<std::uint32_t> (sound.channels), rate = static_cast<std::uint32_t> (sound.sampleRate);
        out << "RIFF";
        put (36 + bytes, 4);
        out << "WAVEfmt ";
        put (16, 4);
        put (1, 2);
        put (channels, 2);
        put (rate, 4);
        put (rate * channels * 2, 4);
        put (channels * 2, 2);
        put (16, 2);
        out << "data";
        put (bytes, 4);
        for (const auto s : sound.samples)
            put (static_cast<std::uint16_t> (s), 2);
    }

    class FfmpegWriter final : public Mp4Writer
    {
    public:
        ~FfmpegWriter() override
        {
            close();
            std::error_code ignored;
            if (! soundFile.empty())
                std::filesystem::remove (soundFile, ignored);
        }

        bool start (const std::filesystem::path& file, const VideoFormat& format, const Soundtrack& sound)
        {
            frameBytes = format.frameBytes();
            std::vector<std::string> args { "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
                                            "-f", "rawvideo", "-pix_fmt", "nv12", "-s", std::to_string (format.width) + "x" + std::to_string (format.height),
                                            "-r", std::to_string (format.framesPerSecond),
                                            "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv", "-i", "pipe:0" };
            if (! sound.empty())
            {
                soundFile = file;
                soundFile += ".wav";
                writeWav (soundFile, sound);
                args.insert (args.end(), { "-i", std::filesystem::absolute (soundFile).string(), "-c:a", "aac", "-b:a", "192k" });
            }
            const auto rate = std::to_string (format.bitRate());
            args.insert (args.end(), { "-c:v", "libx264", "-preset", "veryfast", "-crf", "19", "-maxrate", rate, "-bufsize", std::to_string (2 * format.bitRate()),
                                       "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                                       "-movflags", "+faststart", "-f", "mp4", std::filesystem::absolute (file).string() });

            int ends[2];
            if (::pipe (ends) != 0)
                return false;
            ::fcntl (ends[1], F_SETFD, FD_CLOEXEC);

            posix_spawn_file_actions_t actions;
            posix_spawn_file_actions_init (&actions);
            posix_spawn_file_actions_adddup2 (&actions, ends[0], STDIN_FILENO);
            posix_spawn_file_actions_addclose (&actions, ends[0]);
            std::vector<char*> argv;
            for (auto& a : args)
                argv.push_back (a.data());
            argv.push_back (nullptr);
            const int result = ::posix_spawnp (&process, "ffmpeg", &actions, nullptr, argv.data(), environ);
            posix_spawn_file_actions_destroy (&actions);
            ::close (ends[0]);
            input = ends[1];
            if (result != 0)
            {
                process = -1;
                return false;
            }
            return true;
        }

        bool write (std::span<const std::uint8_t> frame) override
        {
            if (input < 0 || frame.size() != frameBytes)
                return false;

            // ffmpeg may have stopped: a write must then fail, not raise SIGPIPE in the host.
            sigset_t pipeSignal, previous;
            sigemptyset (&pipeSignal);
            sigaddset (&pipeSignal, SIGPIPE);
            pthread_sigmask (SIG_BLOCK, &pipeSignal, &previous);
            bool ok = true;
            while (ok && ! frame.empty())
            {
                const auto n = ::write (input, frame.data(), frame.size());
                if (n > 0)
                    frame = frame.subspan (static_cast<std::size_t> (n));
                else if (n == 0 || errno != EINTR)
                    ok = false;
            }
            if (! ok)
            {
                sigset_t pending;
                sigpending (&pending);
                if (sigismember (&pending, SIGPIPE) == 1)
                {
                    int received = 0;
                    sigwait (&pipeSignal, &received);
                }
                error = tr ("ffmpeg s'est arrêté pendant l'encodage");
            }
            pthread_sigmask (SIG_SETMASK, &previous, nullptr);
            return ok;
        }

        bool finish() override
        {
            if (close())
                return true;
            if (error.empty())
                error = tr ("ffmpeg n'a pas pu écrire la vidéo");
            return false;
        }

    private:
        bool close()
        {
            if (input >= 0)
                ::close (std::exchange (input, -1));
            if (process <= 0)
                return false;
            int status = -1;
            while (::waitpid (process, &status, 0) < 0 && errno == EINTR) {}
            process = -1;
            return WIFEXITED (status) && WEXITSTATUS (status) == 0;
        }

        std::filesystem::path soundFile;
        std::size_t frameBytes = 0;
        int input = -1;
        pid_t process = -1;
    };
} // namespace

std::unique_ptr<Mp4Writer> Mp4Writer::open (const std::filesystem::path& file, const VideoFormat& format, const Soundtrack& sound, std::string& error)
{
    auto writer = std::make_unique<FfmpegWriter>();
    if (writer->start (file, format, sound))
        return writer;
    error = tr ("La commande ffmpeg est introuvable : installe-la pour écrire des vidéos");
    return nullptr;
}

} // namespace mbox::video

#endif
