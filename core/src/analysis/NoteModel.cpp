#include "NoteModel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <future>
#include <thread>

namespace mbox::analysis::detail
{

namespace
{
#include "BasicPitchWeights.inc"

    constexpr int kHop = 256;                       // samples per output frame
    constexpr int kWindow = 43844;                  // samples per model window (2 s - one hop)
    constexpr int kWindowFrames = 172;
    constexpr int kOverlapFrames = 30;              // windows overlap; half is dropped on each side
    constexpr int kWindowHop = kWindow - kOverlapFrames * kHop;
    constexpr int kOctaves = 9;
    constexpr int kBinsPerOctave = 36;              // 3 bins per semitone
    constexpr int kKernel = 256;
    constexpr int kCqtBins = 309;                   // kept from the 9 x 36 constant-Q bins
    constexpr int kHarmonicBins = 264;              // 88 keys x 3
    constexpr int kKeys = 88;
    constexpr std::array<int, 8> kHarmonicShifts { -36, 0, 36, 57, 72, 84, 93, 101 }; // 0.5, 1, 2 ... 7 x f0, in bins

    // Channel-major 3-D tensor.
    struct Tensor
    {
        int c = 0, h = 0, w = 0;
        std::vector<float> v;
        Tensor (int channels, int height, int width) : c (channels), h (height), w (width), v (static_cast<std::size_t> (channels * height * width), 0.0f) {}
        float* at (int ch, int y) { return v.data() + (static_cast<std::size_t> (ch) * static_cast<std::size_t> (h) + static_cast<std::size_t> (y)) * static_cast<std::size_t> (w); }
        const float* at (int ch, int y) const { return v.data() + (static_cast<std::size_t> (ch) * static_cast<std::size_t> (h) + static_cast<std::size_t> (y)) * static_cast<std::size_t> (w); }
    };

    // 2-D convolution (cross-correlation), zero padding, stride 1 in time.
    Tensor conv2d (const Tensor& in, const float* weight, const float* bias, int outChannels, int kh, int kw,
                   int strideW, int padTop, int padLeft, int outWidth)
    {
        Tensor out (outChannels, in.h, outWidth);
        for (int o = 0; o < outChannels; ++o)
        {
            for (int y = 0; y < out.h; ++y)
                std::fill (out.at (o, y), out.at (o, y) + outWidth, bias[o]);
            for (int ch = 0; ch < in.c; ++ch)
                for (int i = 0; i < kh; ++i)
                    for (int j = 0; j < kw; ++j)
                    {
                        const float wv = weight[((o * in.c + ch) * kh + i) * kw + j];
                        // output x reads input column x * strideW + j - padLeft
                        const int x0 = std::max (0, (padLeft - j + strideW - 1) / strideW);
                        const int x1 = std::min (outWidth, (in.w - 1 - j + padLeft) / strideW + 1);
                        for (int y = 0; y < out.h; ++y)
                        {
                            const int yy = y + i - padTop;
                            if (yy < 0 || yy >= in.h)
                                continue;
                            const float* src = in.at (ch, yy) + (j - padLeft);
                            float* dst = out.at (o, y);
                            if (strideW == 1)
                                for (int x = x0; x < x1; ++x)
                                    dst[x] += wv * src[x];
                            else
                                for (int x = x0; x < x1; ++x)
                                    dst[x] += wv * src[x * strideW];
                        }
                    }
        }
        return out;
    }

    float sigmoid (float x) { return 1.0f / (1.0f + std::exp (-x)); }

    std::vector<float> reflectPad (const std::vector<float>& x, int pad)
    {
        const int n = static_cast<int> (x.size());
        std::vector<float> out (x.size() + 2 * static_cast<std::size_t> (pad));
        for (int i = 0; i < static_cast<int> (out.size()); ++i)
        {
            int k = i - pad;
            if (k < 0) k = -k;
            if (k >= n) k = 2 * (n - 1) - k;
            out[static_cast<std::size_t> (i)] = x[static_cast<std::size_t> (std::clamp (k, 0, n - 1))];
        }
        return out;
    }

    // Note posteriorgram of one window: kWindowFrames x kKeys.
    std::vector<std::array<float, kKeys>> runWindow (std::vector<float> x)
    {
        // Constant-Q magnitudes, octave by octave from the top: the signal is
        // low-passed and halved between octaves, the kernels stay the same.
        std::vector<float> cqt (static_cast<std::size_t> (kWindowFrames * kOctaves * kBinsPerOctave));
        int stride = kHop;
        for (int octave = 0; octave < kOctaves; ++octave, stride /= 2)
        {
            const auto padded = reflectPad (x, kKernel / 2);
            const int column = (kOctaves - 1 - octave) * kBinsPerOctave; // lowest octave first
            for (int t = 0; t < kWindowFrames; ++t)
            {
                const float* s = padded.data() + static_cast<std::size_t> (t * stride);
                for (int k = 0; k < kBinsPerOctave; ++k)
                {
                    const float* a = kCqtA + k * kKernel;
                    const float* b = kCqtB + k * kKernel;
                    double re = 0.0, im = 0.0;
                    for (int i = 0; i < kKernel; ++i)
                    {
                        re += a[i] * s[i];
                        im += b[i] * s[i];
                    }
                    cqt[static_cast<std::size_t> (t * kOctaves * kBinsPerOctave + column + k)] = static_cast<float> (std::sqrt (re * re + im * im));
                }
            }
            if (octave + 1 < kOctaves)
            {
                // anti-aliasing low-pass, zero padding, every other sample
                const int n = static_cast<int> (x.size());
                const int pad = kKernel / 2 - 1;
                std::vector<float> down (static_cast<std::size_t> ((n + 2 * pad - kKernel) / 2 + 1));
                for (int t = 0; t < static_cast<int> (down.size()); ++t)
                {
                    double acc = 0.0;
                    for (int i = 0; i < kKernel; ++i)
                    {
                        const int k = 2 * t + i - pad;
                        if (k >= 0 && k < n)
                            acc += kLowPass[i] * x[static_cast<std::size_t> (k)];
                    }
                    down[static_cast<std::size_t> (t)] = static_cast<float> (acc);
                }
                x = std::move (down);
            }
        }

        // Log power, normalised to 0..1 over the window, then the input batch norm.
        const int skip = kOctaves * kBinsPerOctave - kCqtBins;
        std::vector<float> db (static_cast<std::size_t> (kWindowFrames * kCqtBins));
        float lo = 1.0e30f, hi = -1.0e30f;
        for (int t = 0; t < kWindowFrames; ++t)
            for (int k = 0; k < kCqtBins; ++k)
            {
                const double m = static_cast<double> (cqt[static_cast<std::size_t> (t * kOctaves * kBinsPerOctave + skip + k)]) * kCqtScale[k];
                const auto v = static_cast<float> (10.0 * std::log10 (m * m + 1.0e-10));
                db[static_cast<std::size_t> (t * kCqtBins + k)] = v;
                lo = std::min (lo, v);
                hi = std::max (hi, v);
            }
        const float range = hi - lo;

        // Harmonic stack: channel h holds the bins of harmonic kHarmonicShifts[h].
        Tensor stack (8, kWindowFrames, kHarmonicBins);
        for (int h = 0; h < 8; ++h)
            for (int t = 0; t < kWindowFrames; ++t)
            {
                float* dst = stack.at (h, t);
                for (int k = 0; k < kHarmonicBins; ++k)
                {
                    const int src = k + kHarmonicShifts[static_cast<std::size_t> (h)];
                    float v = 0.0f; // bins shifted in from outside stay 0 (after the batch norm)
                    if (src >= 0 && src < kCqtBins)
                    {
                        const float d = db[static_cast<std::size_t> (t * kCqtBins + src)] - lo;
                        v = (range != 0.0f ? d / range : 0.0f) * 2.480741024017334f - 0.8769183158874512f;
                    }
                    dst[k] = v;
                }
            }

        // Contour head, then note head.
        auto contour = conv2d (stack, kContour1W, kContour1B, 8, 3, 39, 1, 1, 19, kHarmonicBins);
        for (auto& v : contour.v) v = std::max (0.0f, v);
        contour = conv2d (contour, kContour2W, kContour2B, 1, 5, 5, 1, 2, 2, kHarmonicBins);
        for (auto& v : contour.v) v = sigmoid (v);
        auto note = conv2d (contour, kNote1W, kNote1B, 32, 7, 7, 3, 3, 2, kKeys);
        for (auto& v : note.v) v = std::max (0.0f, v);
        note = conv2d (note, kNote2W, kNote2B, 1, 7, 3, 1, 3, 1, kKeys);

        std::vector<std::array<float, kKeys>> out (kWindowFrames);
        for (int t = 0; t < kWindowFrames; ++t)
            for (int k = 0; k < kKeys; ++k)
                out[static_cast<std::size_t> (t)][static_cast<std::size_t> (k)] = sigmoid (note.at (0, t)[k]);
        return out;
    }
} // namespace

NotePosteriorgram transcribeNotes (std::span<const float> audio, const std::function<bool (double)>& progress)
{
    NotePosteriorgram result;
    if (audio.empty())
        return result;

    // Zeros before the audio so that the first kept frame is at time 0.
    const auto lead = static_cast<std::size_t> (kOverlapFrames * kHop / 2);
    std::vector<float> padded (lead + audio.size(), 0.0f);
    std::copy (audio.begin(), audio.end(), padded.begin() + static_cast<std::ptrdiff_t> (lead));

    const int keep = kWindowFrames - kOverlapFrames;
    const auto total = static_cast<std::size_t> (std::floor (static_cast<double> (audio.size()) * (22050 / kHop) / NotePosteriorgram::sampleRate));
    const std::size_t numWindows = (padded.size() + kWindowHop - 1) / kWindowHop;
    // Windows are independent: run them on every core, a batch at a time.
    const std::size_t batch = std::max (1u, std::thread::hardware_concurrency());
    for (std::size_t first = 0; first < numWindows && result.frames.size() < total; first += batch)
    {
        if (progress && ! progress (static_cast<double> (first) / static_cast<double> (numWindows)))
            return {};
        std::vector<std::future<std::vector<std::array<float, kKeys>>>> jobs;
        for (std::size_t w = first; w < std::min (numWindows, first + batch); ++w)
        {
            std::vector<float> window (kWindow, 0.0f);
            const std::size_t start = w * kWindowHop;
            for (std::size_t i = 0; i < static_cast<std::size_t> (kWindow) && start + i < padded.size(); ++i)
                window[i] = padded[start + i];
            jobs.push_back (std::async (std::launch::async, runWindow, std::move (window)));
        }
        for (std::size_t k = 0; k < jobs.size(); ++k)
        {
            const auto frames = jobs[k].get();
            const std::size_t start = (first + k) * kWindowHop;
            for (int f = 0; f < keep && result.frames.size() < total; ++f)
            {
                result.frames.push_back (frames[static_cast<std::size_t> (kOverlapFrames / 2 + f)]);
                // frame f of a window is centred on its sample (f + 15) hops, in the padded signal
                result.times.push_back ((static_cast<double> (start) + (f + kOverlapFrames / 2) * kHop - static_cast<double> (lead)) / NotePosteriorgram::sampleRate);
            }
        }
    }
    return result;
}

} // namespace mbox::analysis::detail
