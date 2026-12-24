#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace mbox::video
{

struct VideoFormat
{
    int width = 1920, height = 1080; // even
    int framesPerSecond = 30;

    /** Bits per second that keep thin bright lines on black clean. */
    int bitRate() const noexcept;
    std::size_t frameBytes() const noexcept { return static_cast<std::size_t> (width) * static_cast<std::size_t> (height) * 3 / 2; } // NV12
};

/** Interleaved 16-bit sound, 1 or 2 channels, at 44100 or 48000 Hz (what the AAC encoder of Windows takes). */
struct Soundtrack
{
    std::vector<std::int16_t> samples;
    int channels = 0;
    int sampleRate = 0;

    bool empty() const noexcept { return samples.empty(); }
    std::size_t numFrames() const noexcept { return channels > 0 ? samples.size() / static_cast<std::size_t> (channels) : 0; }

    /** Converts float channels (1 or 2, same length) at any rate. */
    static Soundtrack fromFloat (const std::vector<std::vector<float>>& channels, double sampleRate);
};

/**
    Writes an MP4 file: H.264 video, AAC sound.

    On Windows with the encoders of the system (Media Foundation); elsewhere by
    piping the frames to the `ffmpeg` command, which must be installed.
    Use from one thread, from open() to finish().
*/
class Mp4Writer
{
public:
    virtual ~Mp4Writer() = default;

    /** nullptr, with the reason in `error` (UTF-8, French), when the file cannot be written. The sound is copied. */
    static std::unique_ptr<Mp4Writer> open (const std::filesystem::path& file, const VideoFormat&, const Soundtrack&, std::string& error);

    /** The next frame, in NV12 (Canvas::toNv12). False on failure: see getError(). */
    virtual bool write (std::span<const std::uint8_t> nv12) = 0;

    /** Completes the file. Without it the file is not playable: delete it. */
    virtual bool finish() = 0;

    const std::string& getError() const noexcept { return error; }

protected:
    std::string error;
};

} // namespace mbox::video
