#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace oscillo {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717959647692;
constexpr float kPiF = 3.14159265358979323846f;
constexpr float kTwoPiF = 6.28318530717959647692f;

inline float clampf(float v, float lo, float hi) noexcept {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline double clampd(double v, double lo, double hi) noexcept {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float dbToGain(float db) noexcept {
    return (db <= -59.9f) ? 0.0f : std::pow(10.0f, db * 0.05f);
}

inline float gainToDb(float gain) noexcept {
    return 20.0f * std::log10(std::max(gain, 1.0e-6f));
}

inline float flushDenormal(float x) noexcept {
    return (std::fabs(x) < 1.0e-20f) ? 0.0f : x;
}

inline float sanitizeSample(float x) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    return flushDenormal(x);
}

inline float softClipTanh(float x) noexcept {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// 4-point cubic Hermite interpolation
inline float hermiteInterp(float ym1, float y0, float y1, float y2, float t) noexcept {
    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

// Fast deterministic PRNG (xorshift32) - audio thread safe
struct FastRng {
    uint32_t state = 0x12345678u;
    void seed(uint32_t s) noexcept { state = (s == 0u) ? 0x12345678u : s; }
    inline uint32_t nextU32() noexcept {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }
    inline float nextFloat01() noexcept {
        return static_cast<float>(nextU32() & 0x00FFFFFFu) * (1.0f / 16777216.0f);
    }
    inline float nextFloatBipolar() noexcept {
        return nextFloat01() * 2.0f - 1.0f;
    }
};

// One-pole exponential parameter smoother
struct OnePoleSmoother {
    float current = 0.0f;
    float target = 0.0f;
    float coeff = 0.01f;

    void prepare(double sampleRate, float smoothTimeMs) noexcept {
        const double samples = std::max(1.0, sampleRate * (smoothTimeMs * 0.001));
        coeff = static_cast<float>(1.0 - std::exp(-1.0 / samples));
    }
    void reset(float v) noexcept { current = target = v; }
    void setTarget(float v) noexcept { target = v; }
    inline float next() noexcept {
        current += coeff * (target - current);
        current = flushDenormal(current);
        return current;
    }
};

// First-order DC blocker (~10 Hz)
struct DCBlocker {
    float x1 = 0.0f, y1 = 0.0f;
    float r = 0.995f;
    void prepare(double sampleRate) noexcept {
        r = static_cast<float>(1.0 - (kTwoPi * 10.0 / std::max(sampleRate, 8000.0)));
        r = clampf(r, 0.9f, 0.9999f);
    }
    void reset() noexcept { x1 = y1 = 0.0f; }
    inline float process(float x) noexcept {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = flushDenormal(y);
        return y1;
    }
};

// Simple 1-pole lowpass / highpass filter
struct OnePoleFilter {
    float z = 0.0f;
    float a = 0.1f;
    void setCutoff(double sampleRate, float freqHz) noexcept {
        const double fc = clampd(freqHz, 5.0, sampleRate * 0.45);
        a = static_cast<float>(1.0 - std::exp(-kTwoPi * fc / std::max(sampleRate, 8000.0)));
    }
    void reset() noexcept { z = 0.0f; }
    inline float processLP(float x) noexcept {
        z += a * (x - z);
        z = flushDenormal(z);
        return z;
    }
    inline float processHP(float x) noexcept {
        return x - processLP(x);
    }
};

// RBJ Biquad Filter (Direct Form II Transposed)
struct BiquadRBJ {
    enum class Type { Bypass, LowPass, HighPass, BandPass, LowShelf, HighShelf, Peak };

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double s1 = 0.0, s2 = 0.0;

    void reset() noexcept { s1 = s2 = 0.0; }

    void setCoeffs(Type type, double sampleRate, double freqHz, double q, double gainDb = 0.0) noexcept {
        if (type == Type::Bypass || sampleRate < 1000.0) {
            b0 = 1.0; b1 = 0.0; b2 = 0.0; a1 = 0.0; a2 = 0.0;
            return;
        }
        const double fc = clampd(freqHz, 15.0, sampleRate * 0.47);
        const double Q = clampd(q, 0.25, 12.0);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW = std::cos(w0);
        const double sinW = std::sin(w0);
        const double alpha = sinW / (2.0 * Q);
        const double A = std::pow(10.0, gainDb / 40.0);

        double nb0 = 1.0, nb1 = 0.0, nb2 = 0.0, na0 = 1.0, na1 = 0.0, na2 = 0.0;
        switch (type) {
            case Type::LowPass:
                nb0 = (1.0 - cosW) * 0.5;
                nb1 = 1.0 - cosW;
                nb2 = (1.0 - cosW) * 0.5;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosW;
                na2 = 1.0 - alpha;
                break;
            case Type::HighPass:
                nb0 = (1.0 + cosW) * 0.5;
                nb1 = -(1.0 + cosW);
                nb2 = (1.0 + cosW) * 0.5;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosW;
                na2 = 1.0 - alpha;
                break;
            case Type::BandPass:
                nb0 = alpha;
                nb1 = 0.0;
                nb2 = -alpha;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosW;
                na2 = 1.0 - alpha;
                break;
            case Type::Peak:
                nb0 = 1.0 + alpha * A;
                nb1 = -2.0 * cosW;
                nb2 = 1.0 - alpha * A;
                na0 = 1.0 + alpha / A;
                na1 = -2.0 * cosW;
                na2 = 1.0 - alpha / A;
                break;
            case Type::LowShelf: {
                const double sqrtA2Alpha = 2.0 * std::sqrt(A) * sinW * 0.5 * std::sqrt(2.0);
                nb0 = A * ((A + 1.0) - (A - 1.0) * cosW + sqrtA2Alpha);
                nb1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosW);
                nb2 = A * ((A + 1.0) - (A - 1.0) * cosW - sqrtA2Alpha);
                na0 = (A + 1.0) + (A - 1.0) * cosW + sqrtA2Alpha;
                na1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosW);
                na2 = (A + 1.0) + (A - 1.0) * cosW - sqrtA2Alpha;
                break;
            }
            case Type::HighShelf: {
                const double sqrtA2Alpha = 2.0 * std::sqrt(A) * sinW * 0.5 * std::sqrt(2.0);
                nb0 = A * ((A + 1.0) + (A - 1.0) * cosW + sqrtA2Alpha);
                nb1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW);
                nb2 = A * ((A + 1.0) + (A - 1.0) * cosW - sqrtA2Alpha);
                na0 = (A + 1.0) - (A - 1.0) * cosW + sqrtA2Alpha;
                na1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosW);
                na2 = (A + 1.0) - (A - 1.0) * cosW - sqrtA2Alpha;
                break;
            }
            default: break;
        }
        const double invA0 = 1.0 / na0;
        b0 = nb0 * invA0;
        b1 = nb1 * invA0;
        b2 = nb2 * invA0;
        a1 = na1 * invA0;
        a2 = na2 * invA0;
    }

    inline float process(float x) noexcept {
        const double in = static_cast<double>(x);
        const double out = b0 * in + s1;
        s1 = b1 * in - a1 * out + s2;
        s2 = b2 * in - a2 * out;
        if (std::fabs(s1) < 1.0e-22) s1 = 0.0;
        if (std::fabs(s2) < 1.0e-22) s2 = 0.0;
        return static_cast<float>(out);
    }

    double magnitudeAtFreq(double freqHz, double sampleRate) const noexcept {
        const double w = kTwoPi * freqHz / std::max(sampleRate, 8000.0);
        const double cw = std::cos(w);
        const double sw = std::sin(w);
        const double c2w = std::cos(2.0 * w);
        const double s2w = std::sin(2.0 * w);
        const double numRe = b0 + b1 * cw + b2 * c2w;
        const double numIm = -b1 * sw - b2 * s2w;
        const double denRe = 1.0 + a1 * cw + a2 * c2w;
        const double denIm = -a1 * sw - a2 * s2w;
        const double numMag = numRe * numRe + numIm * numIm;
        const double denMag = std::max(denRe * denRe + denIm * denIm, 1.0e-18);
        return std::sqrt(numMag / denMag);
    }
};

// Lock-free single-producer single-consumer ring buffer for 60 FPS oscilloscope & FFT
template <size_t Capacity>
struct LockFreeScopeBuffer {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be power of two");
    std::array<float, Capacity> dryBuf{};
    std::array<float, Capacity> wetBuf{};
    std::atomic<uint32_t> writeIdx{0};

    void clear() noexcept {
        dryBuf.fill(0.0f);
        wetBuf.fill(0.0f);
        writeIdx.store(0u, std::memory_order_relaxed);
    }

    inline void push(float drySample, float wetSample) noexcept {
        const uint32_t idx = writeIdx.load(std::memory_order_relaxed);
        const size_t pos = idx & (Capacity - 1);
        dryBuf[pos] = drySample;
        wetBuf[pos] = wetSample;
        writeIdx.store(idx + 1u, std::memory_order_release);
    }

    void copyLatest(float* outDry, float* outWet, size_t count) const noexcept {
        const uint32_t end = writeIdx.load(std::memory_order_acquire);
        const size_t n = std::min(count, Capacity);
        const uint32_t start = end - static_cast<uint32_t>(n);
        for (size_t i = 0; i < n; ++i) {
            const size_t pos = (start + static_cast<uint32_t>(i)) & (Capacity - 1);
            if (outDry) outDry[i] = dryBuf[pos];
            if (outWet) outWet[i] = wetBuf[pos];
        }
    }
};

} // namespace oscillo
