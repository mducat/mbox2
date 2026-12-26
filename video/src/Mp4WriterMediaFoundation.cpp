#ifdef _WIN32

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <codecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include "mbox/video/Mp4Writer.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace mbox::video
{

namespace
{
    using Microsoft::WRL::ComPtr;

    constexpr LONGLONG kSecond = 10'000'000; // Media Foundation counts in 100 ns

    /** COM and Media Foundation, for the life of a writer. Both must be left on the thread that entered them. */
    struct Session
    {
        bool start()
        {
            // The DLLs are delay-loaded: calling them when they are missing would crash.
            if (::LoadLibraryW (L"mfplat.dll") == nullptr || ::LoadLibraryW (L"mfreadwrite.dll") == nullptr)
                return false;
            const HRESULT com = ::CoInitializeEx (nullptr, COINIT_MULTITHREADED);
            comStarted = SUCCEEDED (com); // RPC_E_CHANGED_MODE: already initialised another way, which will do
            mfStarted = SUCCEEDED (::MFStartup (MF_VERSION, MFSTARTUP_LITE));
            return mfStarted;
        }

        ~Session()
        {
            if (mfStarted)
                ::MFShutdown();
            if (comStarted)
                ::CoUninitialize();
        }

        bool comStarted = false, mfStarted = false;
    };

    class MediaFoundationWriter final : public Mp4Writer
    {
    public:
        bool start (const std::filesystem::path& file, const VideoFormat& f, const Soundtrack& s)
        {
            format = f;
            sound = s;
            if (! session.start())
            {
                error = tr ("Media Foundation est absent de ce Windows (édition N ?) : installe le « Media Feature Pack »");
                return false;
            }

            ComPtr<IMFAttributes> attributes;
            if (! check (::MFCreateAttributes (&attributes, 2), "attributs")
                || ! check (attributes->SetGUID (MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4), "conteneur")
                || ! check (::MFCreateSinkWriterFromURL (file.c_str(), nullptr, attributes.Get(), &sink), "fichier"))
                return false;

            return addVideo() && (sound.empty() || addSound()) && check (sink->BeginWriting(), "démarrage");
        }

        bool write (std::span<const std::uint8_t> frame) override
        {
            if (sink == nullptr || frame.size() != format.frameBytes())
                return false;
            // The sound goes a little ahead of the picture: the writer interleaves
            // them, and would block if one of the streams was left behind.
            const LONGLONG start = timeOf (numWritten), end = timeOf (numWritten + 1);
            if (! writeSoundUntil (end + kSecond / 2))
                return false;
            ++numWritten;
            return writeSample (videoStream, frame.data(), frame.size(), start, end - start);
        }

        bool finish() override
        {
            if (sink == nullptr || ! writeSoundUntil (timeOf (numWritten)))
                return false;
            const bool ok = check (sink->Finalize(), "finalisation");
            sink.Reset();
            return ok;
        }

    private:
        bool check (HRESULT result, const char* step)
        {
            if (SUCCEEDED (result))
                return true;
            char code[16];
            std::snprintf (code, sizeof (code), "0x%08lx", static_cast<unsigned long> (result));
            error = trf ("Encodeur vidéo de Windows : échec ({0}, {1})", tr (step), code);
            return false;
        }

        LONGLONG timeOf (LONGLONG frame) const { return frame * kSecond / format.framesPerSecond; }

        bool addVideo()
        {
            const auto width = static_cast<UINT32> (format.width), height = static_cast<UINT32> (format.height), rate = static_cast<UINT32> (format.framesPerSecond);
            auto common = [&] (IMFMediaType* type, const GUID& subtype)
            {
                return check (type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video), "type vidéo")
                    && check (type->SetGUID (MF_MT_SUBTYPE, subtype), "type vidéo")
                    && check (type->SetUINT32 (MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive), "type vidéo")
                    && check (::MFSetAttributeSize (type, MF_MT_FRAME_SIZE, width, height), "type vidéo")
                    && check (::MFSetAttributeRatio (type, MF_MT_FRAME_RATE, rate, 1), "type vidéo")
                    && check (::MFSetAttributeRatio (type, MF_MT_PIXEL_ASPECT_RATIO, 1, 1), "type vidéo")
                    && check (type->SetUINT32 (MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709), "type vidéo")
                    && check (type->SetUINT32 (MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709), "type vidéo")
                    && check (type->SetUINT32 (MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709), "type vidéo")
                    && check (type->SetUINT32 (MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235), "type vidéo");
            };
            ComPtr<IMFMediaType> out, in;
            return check (::MFCreateMediaType (&out), "type vidéo") && common (out.Get(), MFVideoFormat_H264)
                && check (out->SetUINT32 (MF_MT_AVG_BITRATE, static_cast<UINT32> (format.bitRate())), "débit")
                && check (out->SetUINT32 (MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High), "profil")
                && check (sink->AddStream (out.Get(), &videoStream), "encodeur H.264")
                && check (::MFCreateMediaType (&in), "type vidéo") && common (in.Get(), MFVideoFormat_NV12)
                && check (in->SetUINT32 (MF_MT_DEFAULT_STRIDE, width), "type vidéo")
                && check (sink->SetInputMediaType (videoStream, in.Get(), nullptr), "format des images");
        }

        bool addSound()
        {
            const auto channels = static_cast<UINT32> (sound.channels), rate = static_cast<UINT32> (sound.sampleRate);
            auto common = [&] (IMFMediaType* type, const GUID& subtype)
            {
                return check (type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio), "type audio")
                    && check (type->SetGUID (MF_MT_SUBTYPE, subtype), "type audio")
                    && check (type->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16), "type audio")
                    && check (type->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, rate), "type audio")
                    && check (type->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, channels), "type audio");
            };
            ComPtr<IMFMediaType> out, in;
            return check (::MFCreateMediaType (&out), "type audio") && common (out.Get(), MFAudioFormat_AAC)
                && check (out->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000), "type audio") // 192 kbit/s
                && check (sink->AddStream (out.Get(), &soundStream), "encodeur AAC")
                && check (::MFCreateMediaType (&in), "type audio") && common (in.Get(), MFAudioFormat_PCM)
                && check (in->SetUINT32 (MF_MT_AUDIO_BLOCK_ALIGNMENT, channels * 2), "type audio")
                && check (in->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, channels * 2 * rate), "type audio")
                && check (sink->SetInputMediaType (soundStream, in.Get(), nullptr), "format du son");
        }

        bool writeSoundUntil (LONGLONG time)
        {
            const auto total = static_cast<LONGLONG> (sound.numFrames());
            const LONGLONG end = std::min (total, time * sound.sampleRate / kSecond);
            while (soundWritten < end)
            {
                const LONGLONG count = std::min<LONGLONG> (end - soundWritten, sound.sampleRate / 4);
                const LONGLONG start = soundWritten * kSecond / sound.sampleRate;
                const LONGLONG stop = (soundWritten + count) * kSecond / sound.sampleRate;
                const auto* data = sound.samples.data() + static_cast<std::size_t> (soundWritten) * static_cast<std::size_t> (sound.channels);
                if (! writeSample (soundStream, data, static_cast<std::size_t> (count) * static_cast<std::size_t> (sound.channels) * 2, start, stop - start))
                    return false;
                soundWritten += count;
            }
            return true;
        }

        bool writeSample (DWORD stream, const void* data, std::size_t size, LONGLONG start, LONGLONG length)
        {
            ComPtr<IMFMediaBuffer> buffer;
            ComPtr<IMFSample> sample;
            BYTE* target = nullptr;
            if (! check (::MFCreateMemoryBuffer (static_cast<DWORD> (size), &buffer), "mémoire") || ! check (buffer->Lock (&target, nullptr, nullptr), "mémoire"))
                return false;
            std::memcpy (target, data, size);
            buffer->Unlock();
            return check (buffer->SetCurrentLength (static_cast<DWORD> (size)), "mémoire")
                && check (::MFCreateSample (&sample), "mémoire")
                && check (sample->AddBuffer (buffer.Get()), "mémoire")
                && check (sample->SetSampleTime (start), "temps")
                && check (sample->SetSampleDuration (length), "temps")
                && check (sink->WriteSample (stream, sample.Get()), "encodage");
        }

        Session session; // first: released last
        ComPtr<IMFSinkWriter> sink;
        VideoFormat format;
        Soundtrack sound;
        DWORD videoStream = 0, soundStream = 0;
        LONGLONG numWritten = 0, soundWritten = 0;
    };
} // namespace

std::unique_ptr<Mp4Writer> Mp4Writer::open (const std::filesystem::path& file, const VideoFormat& format, const Soundtrack& sound, std::string& error)
{
    auto writer = std::make_unique<MediaFoundationWriter>();
    if (writer->start (file, format, sound))
        return writer;
    error = writer->getError();
    return nullptr;
}

} // namespace mbox::video

#endif
