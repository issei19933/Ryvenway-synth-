// Ryvenway Synth — tables d'ondes à bande limitée (mipmaps par octave)
#pragma once
#include "DspCommon.h"
#include <string>

namespace rsynth
{
constexpr int kTableSize = 2048;
constexpr int kNumBins   = kTableSize / 2 + 1;
constexpr int kNumMips   = 11;            // mip m : 1024 >> m harmoniques max
constexpr int kMaxFrames = 32;

using Spectrum = std::vector<std::complex<float>>; // kNumBins : amplitude * e^{i*phase} (convention sinus)

struct WavetableSet
{
    std::string name;
    int numFrames = 0;
    std::vector<float> data;      // [frame][mip][kTableSize + 1]
    std::vector<Spectrum> spectra;// spectre source de chaque frame (pour le mode spectral)

    void allocate (int frames)
    {
        numFrames = frames;
        data.assign ((size_t) frames * kNumMips * (kTableSize + 1), 0.0f);
        spectra.assign ((size_t) frames, Spectrum ((size_t) kNumBins));
    }
    inline const float* table (int frame, int mip) const { return data.data() + ((size_t) frame * kNumMips + (size_t) mip) * (kTableSize + 1); }
    inline float*       table (int frame, int mip)       { return data.data() + ((size_t) frame * kNumMips + (size_t) mip) * (kTableSize + 1); }
};

// ---------------------------------------------------------------- lecture
inline int mipForFrequency (float hz, float sampleRate)
{
    // plus petit m tel que (1024 >> m) * hz < 0.48 * sr
    const float maxH = 0.48f * sampleRate / std::max (1.0f, hz);
    int m = 0;
    while (m < kNumMips - 1 && (float) (1024 >> m) > maxH) ++m;
    return m;
}

inline float readTable (const float* t, float phase)
{
    const float idx = phase * (float) kTableSize;
    int i = (int) idx;
    const float fr = idx - (float) i;
    i &= (kTableSize - 1);
    return t[i] + fr * (t[i + 1] - t[i]);
}

inline float readWavetable (const WavetableSet& ws, int mip, float framePos01, float phase)
{
    if (ws.numFrames <= 0) return 0.0f;
    const float fpos = clampf (framePos01, 0.0f, 1.0f) * (float) (ws.numFrames - 1);
    const int f0 = (int) fpos;
    const int f1 = std::min (f0 + 1, ws.numFrames - 1);
    const float ff = fpos - (float) f0;
    const float a = readTable (ws.table (f0, mip), phase);
    if (ff < 1.0e-4f || f0 == f1) return a;
    const float b = readTable (ws.table (f1, mip), phase);
    return a + ff * (b - a);
}

// ---------------------------------------------------------------- construction
class TableBuilder
{
public:
    TableBuilder() : fft (kTableSize), buf ((size_t) kTableSize) {}

    // Construit les 11 mips d'une frame à partir d'un spectre (normalisation crête)
    void buildFrame (const Spectrum& spec, WavetableSet& ws, int frame)
    {
        ws.spectra[(size_t) frame] = spec;
        float gain = 1.0f;
        for (int m = 0; m < kNumMips; ++m)
        {
            const int limit = std::min (1024 >> m, kNumBins - 2);
            std::fill (buf.begin(), buf.end(), std::complex<float> (0.0f, 0.0f));
            for (int k = 1; k <= limit; ++k)
                buf[(size_t) k] = spec[(size_t) k] * std::complex<float> (0.0f, -1.0f); // sin -> partie réelle
            fft.perform (buf.data(), true);
            float* t = ws.table (frame, m);
            for (int i = 0; i < kTableSize; ++i) t[i] = buf[(size_t) i].real();
            if (m == 0)
            {
                float peak = 0.0f;
                for (int i = 0; i < kTableSize; ++i) peak = std::max (peak, std::abs (t[i]));
                gain = peak > 1.0e-9f ? 1.0f / peak : 0.0f;
            }
            for (int i = 0; i < kTableSize; ++i) t[i] *= gain;
            t[kTableSize] = t[0];
        }
    }

    // Spectre d'un cycle temporel arbitraire (kTableSize échantillons)
    Spectrum spectrumFromWave (const float* wave)
    {
        for (int i = 0; i < kTableSize; ++i) buf[(size_t) i] = { wave[i], 0.0f };
        fft.perform (buf.data(), false);
        Spectrum s ((size_t) kNumBins);
        // x[n] = sum a_k sin(..) => X[k] = -i * a_k * e^{i phi} * N/2  -> spec = X * i * 2/N
        for (int k = 1; k < kNumBins - 1; ++k)
            s[(size_t) k] = buf[(size_t) k] * std::complex<float> (0.0f, 1.0f) * (2.0f / (float) kTableSize);
        return s;
    }

private:
    FFT fft;
    std::vector<std::complex<float>> buf;
};

// ---------------------------------------------------------------- banques usine
enum FactoryTable
{
    tblSinus = 0, tblAnalogique, tblVerre, tblVoix, tblHarmonique, tblNumerique, tblPWM, tblFilOrange, tblCristal, tblSombre,
    kNumFactoryTables
};

inline const char* factoryTableName (int i)
{
    static const char* names[] = { "Sinus", "Analogique", "Verre", "Voix", "Harmonique", "Numérique", "PWM", "Fil Orange", "Cristal", "Sombre" };
    return (i >= 0 && i < kNumFactoryTables) ? names[i] : "?";
}

class FactoryTables
{
public:
    static const FactoryTables& get() { static FactoryTables inst; return inst; }
    const WavetableSet& table (int i) const { return sets[(size_t) clampIndex (i)]; }
    static int clampIndex (int i) { return std::max (0, std::min (kNumFactoryTables - 1, i)); }

private:
    std::vector<WavetableSet> sets;

    static Spectrum empty() { return Spectrum ((size_t) kNumBins, { 0.0f, 0.0f }); }
    static void setH (Spectrum& s, int k, float amp, float phase = 0.0f) { if (k > 0 && k < kNumBins - 1) s[(size_t) k] = std::polar (amp, phase); }

    FactoryTables()
    {
        TableBuilder tb;
        sets.resize (kNumFactoryTables);
        const int maxH = 1023;

        // Sinus (1 frame)
        {
            auto& ws = sets[tblSinus]; ws.name = factoryTableName (tblSinus); ws.allocate (1);
            Spectrum s = empty(); setH (s, 1, 1.0f); tb.buildFrame (s, ws, 0);
        }
        // Analogique : sinus -> triangle -> dent de scie -> carré -> impulsion 25% -> impulsion 10%
        {
            auto& ws = sets[tblAnalogique]; ws.name = factoryTableName (tblAnalogique); ws.allocate (6);
            Spectrum s0 = empty(); setH (s0, 1, 1.0f);
            Spectrum tri = empty(); for (int k = 1; k <= maxH; k += 2) setH (tri, k, 1.0f / (float) (k * k), ((k / 2) % 2) ? kPi : 0.0f);
            Spectrum saw = empty(); for (int k = 1; k <= maxH; ++k) setH (saw, k, 1.0f / (float) k, (k % 2) ? 0.0f : kPi);
            Spectrum sq  = empty(); for (int k = 1; k <= maxH; k += 2) setH (sq, k, 1.0f / (float) k);
            auto pulse = [&] (float w)
            {
                std::vector<float> wv ((size_t) kTableSize);
                for (int i = 0; i < kTableSize; ++i) wv[(size_t) i] = ((float) i / kTableSize) < w ? 1.0f : -1.0f;
                return tb.spectrumFromWave (wv.data());
            };
            tb.buildFrame (s0, ws, 0); tb.buildFrame (tri, ws, 1); tb.buildFrame (saw, ws, 2);
            tb.buildFrame (sq, ws, 3); tb.buildFrame (pulse (0.25f), ws, 4); tb.buildFrame (pulse (0.1f), ws, 5);
        }
        // Verre : peigne spectral évolutif, timbre de cloche cristalline
        {
            auto& ws = sets[tblVerre]; ws.name = factoryTableName (tblVerre); const int F = 16; ws.allocate (F);
            for (int f = 0; f < F; ++f)
            {
                const float t = (float) f / (F - 1);
                Spectrum s = empty();
                for (int k = 1; k <= 200; ++k)
                {
                    const float comb = 0.5f + 0.5f * std::cos ((float) k * (0.35f + 2.2f * t));
                    const float a = std::pow ((float) k, -0.85f) * (0.15f + 0.85f * comb) * std::exp (-(float) k / (20.0f + 120.0f * t));
                    setH (s, k, a, (float) (k * k) * 0.37f);
                }
                tb.buildFrame (s, ws, f);
            }
        }
        // Voix : formants A - E - I - O - U (référence 130 Hz)
        {
            auto& ws = sets[tblVoix]; ws.name = factoryTableName (tblVoix); const int F = 16; ws.allocate (F);
            const float formants[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 1700, 2700 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
            const float gains[3] = { 1.0f, 0.5f, 0.25f };
            for (int f = 0; f < F; ++f)
            {
                const float pos = (float) f / (F - 1) * 4.0f;
                const int v0 = std::min (3, (int) pos); const float vf = pos - (float) v0;
                Spectrum s = empty();
                for (int k = 1; k <= 160; ++k)
                {
                    const float hz = 130.0f * (float) k;
                    float env = 0.02f;
                    for (int j = 0; j < 3; ++j)
                    {
                        const float fc = lerpf (formants[v0][j], formants[v0 + 1][j], vf);
                        const float bw = 80.0f + fc * 0.08f;
                        env += gains[j] * std::exp (-0.5f * ((hz - fc) / bw) * ((hz - fc) / bw));
                    }
                    setH (s, k, env / std::sqrt ((float) k), (k % 2) ? 0.0f : kPi);
                }
                tb.buildFrame (s, ws, f);
            }
        }
        // Harmonique : ouverture progressive des harmoniques (1 -> 256)
        {
            auto& ws = sets[tblHarmonique]; ws.name = factoryTableName (tblHarmonique); const int F = 16; ws.allocate (F);
            for (int f = 0; f < F; ++f)
            {
                const float hc = std::pow (256.0f, (float) f / (F - 1));
                Spectrum s = empty();
                for (int k = 1; k <= 256; ++k)
                {
                    const float edge = clampf (hc - (float) k + 1.0f, 0.0f, 1.0f);
                    if (edge > 0.0f) setH (s, k, edge / (float) k, (k % 2) ? 0.0f : kPi);
                }
                tb.buildFrame (s, ws, f);
            }
        }
        // Numérique : spectres pseudo-aléatoires interpolés (déterministes)
        {
            auto& ws = sets[tblNumerique]; ws.name = factoryTableName (tblNumerique); const int F = 16; ws.allocate (F);
            Rng rng (0xC0FFEEu);
            const int keys = 5; std::vector<std::vector<float>> key ((size_t) keys, std::vector<float> (129));
            for (auto& kv : key) for (int k = 1; k <= 128; ++k) kv[(size_t) k] = rng.next01() * rng.next01() / std::pow ((float) k, 0.6f);
            for (int f = 0; f < F; ++f)
            {
                const float pos = (float) f / (F - 1) * (keys - 1);
                const int k0 = std::min (keys - 2, (int) pos); const float kf = pos - (float) k0;
                Spectrum s = empty();
                for (int k = 1; k <= 128; ++k) setH (s, k, lerpf (key[(size_t) k0][(size_t) k], key[(size_t) k0 + 1][(size_t) k], kf), (float) k * 1.3f);
                setH (s, 1, 1.0f);
                tb.buildFrame (s, ws, f);
            }
        }
        // PWM : largeur d'impulsion 50% -> 3%
        {
            auto& ws = sets[tblPWM]; ws.name = factoryTableName (tblPWM); const int F = 16; ws.allocate (F);
            std::vector<float> wv ((size_t) kTableSize);
            for (int f = 0; f < F; ++f)
            {
                const float w = lerpf (0.5f, 0.03f, (float) f / (F - 1));
                for (int i = 0; i < kTableSize; ++i) wv[(size_t) i] = ((float) i / kTableSize) < w ? 1.0f : -1.0f;
                tb.buildFrame (tb.spectrumFromWave (wv.data()), ws, f);
            }
        }
        // Fil Orange : sinus replié (wavefolding) de plus en plus riche
        {
            auto& ws = sets[tblFilOrange]; ws.name = factoryTableName (tblFilOrange); const int F = 16; ws.allocate (F);
            std::vector<float> wv ((size_t) kTableSize);
            for (int f = 0; f < F; ++f)
            {
                const float g = 1.0f + 7.0f * (float) f / (F - 1);
                for (int i = 0; i < kTableSize; ++i)
                {
                    const float x = std::sin (kTwoPi * (float) i / kTableSize) + 0.3f * std::sin (2.0f * kTwoPi * (float) i / kTableSize);
                    wv[(size_t) i] = std::sin (g * x);
                }
                tb.buildFrame (tb.spectrumFromWave (wv.data()), ws, f);
            }
        }
        // Cristal : partiels épars (rapports harmoniques élevés), timbre de célesta / boîte à musique
        {
            auto& ws = sets[tblCristal]; ws.name = factoryTableName (tblCristal); const int F = 16; ws.allocate (F);
            const int partials[] = { 1, 2, 4, 7, 11, 16, 23, 31, 42, 56 };
            for (int f = 0; f < F; ++f)
            {
                const float t = (float) f / (F - 1);
                Spectrum s = empty();
                for (int j = 0; j < 10; ++j)
                    setH (s, partials[j], std::pow (0.62f - 0.25f * (1.0f - t), (float) j) * (j == 0 ? 1.0f : 0.8f), (float) j * 0.9f);
                tb.buildFrame (s, ws, f);
            }
        }
        // Sombre : sinus chaud avec harmoniques graves qui s'ouvrent lentement
        {
            auto& ws = sets[tblSombre]; ws.name = factoryTableName (tblSombre); const int F = 16; ws.allocate (F);
            for (int f = 0; f < F; ++f)
            {
                const float t = (float) f / (F - 1);
                Spectrum s = empty();
                for (int k = 1; k <= 40; ++k)
                    setH (s, k, std::exp (-(float) (k - 1) / (0.6f + 6.0f * t)) / (float) k * ((k % 2) ? 1.0f : 0.6f + 0.4f * t));
                tb.buildFrame (s, ws, f);
            }
        }
    }
};

// ---------------------------------------------------------------- table dynamique (additif / spectral)
// Reconstruction progressive (quelques frames par bloc audio) dans un tampon arrière,
// puis bascule atomique : aucun pic CPU quand on tourne un bouton.
class DynamicTable
{
public:
    static constexpr int kFrames = 16;

    DynamicTable() { sets[0].allocate (kFrames); sets[1].allocate (kFrames); }

    const WavetableSet& front() const { return sets[(size_t) frontIndex.load (std::memory_order_acquire)]; }

    // kind : 0 = additif, 1 = spectral. Retourne true si une reconstruction est en cours.
    void update (int kind, int bank, float p2, float p3, float p4, bool synchronous)
    {
        const uint32_t key = makeKey (kind, bank, p2, p3, p4);
        if (key != targetKey)
        {
            targetKey = key; tKind = kind; tBank = bank; t2 = p2; t3 = p3; t4 = p4;
            nextFrame = 0; building = true;
        }
        if (! building) return;
        const int back = 1 - frontIndex.load (std::memory_order_relaxed);
        const int framesThisCall = synchronous ? kFrames : 2;
        for (int n = 0; n < framesThisCall && nextFrame < kFrames; ++n, ++nextFrame)
            builder.buildFrame (makeSpectrum (nextFrame), sets[(size_t) back], nextFrame);
        if (nextFrame >= kFrames)
        {
            frontIndex.store (back, std::memory_order_release);
            building = false;
        }
    }

private:
    std::array<WavetableSet, 2> sets;
    std::atomic<int> frontIndex { 0 };
    TableBuilder builder;
    uint32_t targetKey = 0xFFFFFFFFu;
    int tKind = 0, tBank = 0, nextFrame = 0; float t2 = 0, t3 = 0, t4 = 0;
    bool building = false;

    static uint32_t makeKey (int kind, int bank, float a, float b, float c)
    {
        auto q = [] (float v) { return (uint32_t) std::lround (clampf (v, 0.0f, 1.0f) * 200.0f); };
        return (uint32_t) kind | ((uint32_t) bank << 1) | (q (a) << 5) | (q (b) << 13) | ((q (c) & 0xFFu) << 21) | ((q (c) >> 8) << 29);
    }

    Spectrum makeSpectrum (int frame) const
    {
        Spectrum s ((size_t) kNumBins, { 0.0f, 0.0f });
        const float pos = (float) frame / (kFrames - 1);
        if (tKind == 0)
        {
            // ADDITIF : nombre d'harmoniques (position), brillance, pair/impair, phase
            const float hc = std::pow (256.0f, pos);
            const float expo = lerpf (2.2f, 0.25f, t2);
            const float wEven = clampf (2.0f * t3, 0.0f, 1.0f), wOdd = clampf (2.0f * (1.0f - t3), 0.0f, 1.0f);
            Rng rng (777u);
            for (int k = 1; k <= 256; ++k)
            {
                const float edge = clampf (hc - (float) k + 1.0f, 0.0f, 1.0f);
                if (edge <= 0.0f) break;
                float w = (k == 1) ? 1.0f : ((k % 2) ? wOdd : wEven);
                const float a = edge * w * std::pow ((float) k, -expo);
                const float ph = t4 * rng.next01() * kTwoPi;
                s[(size_t) k] = std::polar (a, ph);
            }
        }
        else
        {
            // SPECTRAL : source = banque choisie, décalage, peigne, flou
            const auto& src = FactoryTables::get().table (tBank);
            const float fpos = pos * (float) (src.numFrames - 1);
            const int f0 = (int) fpos; const int f1 = std::min (f0 + 1, src.numFrames - 1); const float ff = fpos - (float) f0;
            const auto& A = src.spectra[(size_t) f0]; const auto& B = src.spectra[(size_t) f1];
            const int shift = (int) std::lround (t2 * 48.0f);
            const float combDepth = t3, combPeriod = 2.0f + (1.0f - t3) * 14.0f;
            const int blur = (int) std::lround (t4 * 6.0f);
            Rng rng (4242u);
            std::vector<float> mag ((size_t) kNumBins, 0.0f), ph ((size_t) kNumBins, 0.0f);
            for (int k = 1; k < 600; ++k)
            {
                const auto v = A[(size_t) k] + (B[(size_t) k] - A[(size_t) k]) * ff;
                const int d = k + shift;
                if (d >= kNumBins - 1) break;
                mag[(size_t) d] = std::abs (v);
                ph[(size_t) d]  = std::arg (v);
            }
            for (int k = 1; k < kNumBins - 1; ++k)
            {
                float m = mag[(size_t) k];
                if (blur > 0)
                {
                    float acc = 0.0f, wsum = 0.0f;
                    for (int j = -blur; j <= blur; ++j)
                    {
                        const int i = k + j; if (i < 1 || i >= kNumBins - 1) continue;
                        const float w = 1.0f - std::abs ((float) j) / (float) (blur + 1);
                        acc += mag[(size_t) i] * w; wsum += w;
                    }
                    m = acc / std::max (1.0e-6f, wsum);
                }
                if (combDepth > 0.0f) m *= (1.0f - combDepth) + combDepth * (0.5f + 0.5f * std::cos (kTwoPi * (float) k / combPeriod));
                if (m <= 1.0e-7f) continue;
                const float p = ph[(size_t) k] + t4 * rng.nextBi() * kPi;
                s[(size_t) k] = std::polar (m, p);
            }
        }
        return s;
    }
};
} // namespace rsynth
