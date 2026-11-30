// Ryvenway Synth — données d'échantillon (mode Sample et Granulaire)
#pragma once
#include "DspCommon.h"
#include <string>

namespace rsynth
{
struct SampleData
{
    std::string name;
    std::vector<float> data;   // mono
    double sampleRate = 48000.0;
    float rootNote = 60.0f;

    int length() const { return (int) data.size(); }

    inline float read (double pos) const
    {
        const int n = (int) data.size();
        if (n < 2 || pos < 0.0) return 0.0f;
        const int i = (int) pos;
        if (i >= n - 1) return 0.0f;
        const float fr = (float) (pos - (double) i);
        return data[(size_t) i] + fr * (data[(size_t) i + 1] - data[(size_t) i]);
    }

    static std::shared_ptr<SampleData> defaultPiano() { static auto p = makeFeltPiano (48000.0); return p; }

    // Échantillon par défaut : piano feutré synthétisé (partiels inharmoniques amortis),
    // construit sans aucun enregistrement externe.
    static std::shared_ptr<SampleData> makeFeltPiano (double sr = 48000.0)
    {
        auto s = std::make_shared<SampleData>();
        s->name = "Piano feutre (interne)";
        s->sampleRate = sr;
        s->rootNote = 60.0f;
        const int len = (int) (sr * 3.0);
        s->data.assign ((size_t) len, 0.0f);
        const double f0 = 261.6256;
        const double B = 0.00035; // inharmonicité de corde
        Rng rng (2026u);
        for (int k = 1; k <= 24; ++k)
        {
            const double fk = f0 * k * std::sqrt (1.0 + B * k * k);
            if (fk > sr * 0.45) break;
            const double amp = (1.0 / std::pow ((double) k, 1.15)) * (k == 1 ? 1.0 : 0.8) * (1.0 - 0.35 * std::sin (k * 0.9));
            const double decay = 1.1 + 0.55 * k;           // les aigus s'éteignent plus vite
            const double ph = rng.next01() * 6.2831853;
            const double detune = 1.0 + (k > 1 ? 0.0006 : 0.0);
            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / sr;
                const double env = std::exp (-decay * t) * (0.75 + 0.25 * std::exp (-0.35 * t));
                s->data[(size_t) i] += (float) (amp * env * 0.5 * (std::sin (6.2831853 * fk * t + ph) + std::sin (6.2831853 * fk * detune * t + ph * 1.3)));
            }
        }
        // marteau feutré : petit bruit filtré en attaque
        float lp = 0.0f;
        const int hammer = (int) (sr * 0.012);
        for (int i = 0; i < hammer; ++i)
        {
            lp += 0.15f * (rng.nextBi() - lp);
            const float env = 1.0f - (float) i / (float) hammer;
            s->data[(size_t) i] += lp * env * env * 0.35f;
        }
        // attaque douce + normalisation
        const int att = (int) (sr * 0.003);
        for (int i = 0; i < att; ++i) s->data[(size_t) i] *= (float) i / (float) att;
        float peak = 0.0f;
        for (auto v : s->data) peak = std::max (peak, std::abs (v));
        if (peak > 0.0f) for (auto& v : s->data) v *= 0.9f / peak;
        return s;
    }
};
} // namespace rsynth
