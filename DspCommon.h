// Ryvenway Synth — utilitaires DSP communs (sans dépendance JUCE)
#pragma once
#include <cmath>
#include <vector>
#include <complex>
#include <cstdint>
#include <algorithm>
#include <array>
#include <memory>
#include <atomic>

namespace rsynth
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf  (float a, float b, float t)   { return a + (b - a) * t; }
inline float midiToHz (float note)                 { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }
inline float wrap01 (float p)                      { return p - std::floor (p); }
inline float dbToGain (float db)                   { return std::pow (10.0f, db / 20.0f); }

// Générateur pseudo-aléatoire rapide (xorshift32)
struct Rng
{
    uint32_t s = 0x12345678u;
    explicit Rng (uint32_t seed = 0x12345678u) : s (seed ? seed : 1u) {}
    inline uint32_t nextU()  { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float next01()    { return (nextU() >> 8) * (1.0f / 16777216.0f); }
    inline float nextBi()    { return next01() * 2.0f - 1.0f; }
};

// FFT complexe radix-2 en place (taille puissance de 2)
class FFT
{
public:
    explicit FFT (int sizeIn) : n (sizeIn)
    {
        int bits = 0; while ((1 << bits) < n) ++bits;
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            tw[(size_t) i] = std::polar (1.0f, -kTwoPi * (float) i / (float) n);
    }

    void perform (std::complex<float>* a, bool inverse) const
    {
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (a[i], a[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    auto u = a[i + j], v = a[i + j + half] * w;
                    a[i + j] = u + v; a[i + j + half] = u - v;
                }
        }
    }
    int size() const { return n; }

private:
    int n;
    std::vector<int> rev;
    std::vector<std::complex<float>> tw;
};

// Petit lissage de paramètre (one-pole)
struct Smoother
{
    float v = 0.0f, coef = 0.999f;
    void setTime (float seconds, float sr) { coef = std::exp (-1.0f / std::max (1.0f, seconds * sr)); }
    inline float next (float target) { v = target + (v - target) * coef; return v; }
};
} // namespace rsynth
