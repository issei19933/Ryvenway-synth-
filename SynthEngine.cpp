// Ryvenway Synth — implémentation du moteur
#include "SynthEngine.h"

namespace rsynth
{
namespace
{
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

inline float bendPhase (float p, float d)
{
    return p < d ? 0.5f * p / d : 0.5f + 0.5f * (p - d) / (1.0f - d);
}

inline float shapeMod (float s, float k)   // sinus -> carré adouci
{
    if (k <= 0.001f) return s;
    const float sq = std::tanh (s * 8.0f);
    return s + (sq - s) * k;
}

inline const float* sineTable() { return FactoryTables::get().table (tblSinus).table (0, 0); }
} // namespace

// =====================================================================  VOICE
void Voice::prepare (float sr)
{
    sampleRate = sr;
    ampEnv.prepare (sr); env2.prepare (sr); env3.prepare (sr);
    for (auto& ch : filt) for (auto& f : ch) f.prepare (sr);
}

void Voice::initOscState (int i, const OscParams& op, SynthEngine& e)
{
    auto& st = osc[i];
    const int U = std::max (1, std::min (kMaxUnison, op.unison));
    for (int u = 0; u < kMaxUnison; ++u)
    {
        st.phase[u] = (U > 1) ? rng.next01() : 0.0f;
        st.modPhase[u] = 0.0f; st.fbPrev[u] = 0.0f; st.drift[u] = rng.nextBi() * 0.3f;
        st.holdVal[u] = 0.0f; st.holdCnt[u] = 0; st.sampleDone[u] = false;
    }
    for (auto& g : st.grains) g.active = false;
    st.grainCountdown = 0.0f;

    if (const SampleData* sd = e.sampleFor (i))
    {
        const double len = (double) sd->length();
        const double start = (double) clampf (op.k[0], 0.0f, 1.0f) * std::max (0.0, len - 2.0);
        st.loopStart = start;
        st.loopLen = op.k[1] > 0.01f ? std::max (64.0, (double) op.k[1] * (len - start - 2.0)) : 0.0;
        const bool rev = op.k[2] > 0.5f;
        const double p0 = rev ? (st.loopLen > 0.0 ? start + st.loopLen : len - 2.0) : start;
        for (int u = 0; u < kMaxUnison; ++u) st.spos[u] = p0;
    }
}

void Voice::start (int n, float vel, float fromNote, bool stolen, const SynthParams& p, SynthEngine& e)
{
    const bool wasIdle = ! isActive();
    note = n; velocity = vel; held = true; sustained = false;
    targetNote = (float) n;
    curNote = (p.glide > 0.0005f && fromNote >= 0.0f) ? fromNote : (float) n;
    rng = Rng (e.nextSeed());
    randomVal = rng.nextBi();

    ampEnv.setParams (p.env[0].a, p.env[0].d, p.env[0].s, p.env[0].r);
    env2.setParams (p.env[1].a, p.env[1].d, p.env[1].s, p.env[1].r);
    env3.setParams (p.env[2].a, p.env[2].d, p.env[2].s, p.env[2].r);
    ampEnv.noteOn (! stolen); env2.noteOn (! stolen); env3.noteOn (! stolen);

    for (int l = 0; l < kNumLfos; ++l)
    {
        lfos[l].reset (p.lfo[l].retrig ? 0.0f : e.freeLfoPhase[l], e.nextSeed());
        lfoVal[l] = lfos[l].valueAt (p.lfo[l].shape, lfos[l].getPhase());
    }
    for (int i = 0; i < kNumOscs; ++i) initOscState (i, p.osc[i], e);
    subPhase = 0.0f;
    if (wasIdle) { for (auto& ch : filt) for (auto& f : ch) f.reset(); noiseLp[0] = noiseLp[1] = 0.0f; }
}

void Voice::legatoTo (int n, float vel)
{
    note = n; targetNote = (float) n; held = true; sustained = false;
    velocity = std::max (velocity * 0.5f, vel);
}

void Voice::release() { ampEnv.noteOff(); env2.noteOff(); env3.noteOff(); held = false; }
void Voice::kill()    { ampEnv.kill(); env2.kill(); env3.kill(); held = false; sustained = false; note = -1; }

void Voice::render (float* L, float* R, int n, const SynthParams& p, SynthEngine& e)
{
    if (! isActive()) return;
    const float dt = (float) n / sampleRate;

    // ---- glissando
    if (p.glide > 0.0005f)
    {
        const float c = std::exp (-dt / (p.glide * 0.3f));
        curNote = targetNote + (curNote - targetNote) * c;
    }
    else curNote = targetNote;

    // ---- sources de modulation (valeurs en début de bloc)
    float src[kNumModSources] {};
    src[srcEnv2] = env2.getLevel(); src[srcEnv3] = env3.getLevel();
    src[srcLfo1] = lfoVal[0]; src[srcLfo2] = lfoVal[1];
    src[srcVelocity] = velocity; src[srcNote] = ((float) note - 60.0f) / 60.0f;
    src[srcModWheel] = e.modWheel; src[srcAftertouch] = e.aftertouch;
    for (int m = 0; m < kNumMacros; ++m) src[srcMacro1 + m] = p.macro[m];
    src[srcRandom] = randomVal; src[srcPitchBend] = e.pitchBend;

    float mod[kNumModDests] {};
    for (const auto& s : p.mod)
        if (s.src > 0 && s.src < kNumModSources && s.dst > 0 && s.dst < kNumModDests)
            mod[s.dst] += src[s.src] * s.amt;

    // ---- LFO
    for (int l = 0; l < kNumLfos; ++l)
    {
        float hz = p.lfo[l].sync ? (e.bpm / 60.0f) / syncDivBeats (p.lfo[l].div) : p.lfo[l].rate;
        hz *= std::exp2 (mod[dstLfo1Rate + l] * 4.0f);
        lfoVal[l] = lfos[l].advance (p.lfo[l].shape, hz, dt);
    }

    const float baseNote = curNote + e.pitchBend * (float) p.bendRange + mod[dstPitch] * 24.0f;

    // ---- bus : F1, F2, direct
    float f1L[kControlBlock] {}, f1R[kControlBlock] {}, f2L[kControlBlock] {}, f2R[kControlBlock] {}, dL[kControlBlock] {}, dR[kControlBlock] {};
    float* buses[6] = { f1L, f1R, f2L, f2R, dL, dR };
    auto routeBus = [&] (int route, float*& oL, float*& oR, float*& oL2, float*& oR2)
    {
        oL2 = oR2 = nullptr;
        switch (route)
        {
            case rFilter2: oL = f2L; oR = f2R; break;
            case rBoth:    oL = f1L; oR = f1R; if (! p.filterSerial) { oL2 = f2L; oR2 = f2R; } break;
            case rDirect:  oL = dL;  oR = dR;  break;
            case rFilter1: default: oL = f1L; oR = f1R; break;
        }
    };

    for (int i = 0; i < kNumOscs; ++i)
    {
        const auto& op = p.osc[i];
        if (! op.on) continue;
        float *oL, *oR, *oL2, *oR2;
        routeBus (op.route, oL, oR, oL2, oR2);
        if (oL2 == nullptr)
        {
            float* b[2] = { oL, oR };
            renderOsc (i, op, baseNote, mod, b, n, e);
        }
        else
        {
            float tL[kControlBlock] {}, tR[kControlBlock] {};
            float* b[2] = { tL, tR };
            renderOsc (i, op, baseNote, mod, b, n, e);
            for (int s = 0; s < n; ++s) { oL[s] += tL[s]; oR[s] += tR[s]; oL2[s] += tL[s]; oR2[s] += tR[s]; }
        }
    }
    (void) buses;

    // ---- bruit
    if (p.noise.on)
    {
        const float lvl = clampf (p.noise.level + mod[dstNoiseLevel], 0.0f, 1.5f);
        if (lvl > 0.0f)
        {
            float *oL, *oR, *oL2, *oR2; routeBus (p.noise.route, oL, oR, oL2, oR2);
            const float c = p.noise.color;
            for (int s = 0; s < n; ++s)
            {
                float w[2]; w[0] = rng.nextBi(); w[1] = p.noise.stereo ? rng.nextBi() : w[0];
                float y[2];
                for (int ch = 0; ch < 2; ++ch)
                {
                    if (c < 0.5f)
                    {
                        const float coef = 0.01f + 0.99f * (c * 2.0f) * (c * 2.0f);
                        noiseLp[ch] += coef * (w[ch] - noiseLp[ch]);
                        y[ch] = noiseLp[ch] * 0.35f * std::sqrt (2.0f / coef);
                    }
                    else
                    {
                        const float coef = 0.02f + 0.5f * (1.0f - (c - 0.5f) * 2.0f);
                        noiseLp[ch] += coef * (w[ch] - noiseLp[ch]);
                        y[ch] = (w[ch] - noiseLp[ch]) * 0.55f;
                    }
                }
                oL[s] += y[0] * lvl * 0.5f; oR[s] += y[1] * lvl * 0.5f;
                if (oL2) { oL2[s] += y[0] * lvl * 0.5f; oR2[s] += y[1] * lvl * 0.5f; }
            }
        }
    }

    // ---- sub
    if (p.sub.on)
    {
        const float lvl = clampf (p.sub.level + mod[dstSubLevel], 0.0f, 1.5f);
        if (lvl > 0.0f)
        {
            float *oL, *oR, *oL2, *oR2; routeBus (p.sub.route, oL, oR, oL2, oR2);
            const float hz = midiToHz (baseNote - 12.0f * (float) std::max (1, std::min (2, p.sub.octave)));
            const float inc = hz / sampleRate;
            for (int s = 0; s < n; ++s)
            {
                const float t = subPhase;
                float v;
                if (p.sub.wave == 0) v = readTable (sineTable(), t);
                else if (p.sub.wave == 1) v = 1.0f - 4.0f * std::abs (t - 0.5f);
                else { v = (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, inc) - polyBlep (wrap01 (t + 0.5f), inc); v *= 0.7f; }
                subPhase += inc; if (subPhase >= 1.0f) subPhase -= 1.0f;
                v *= lvl * 0.6f;
                oL[s] += v; oR[s] += v;
                if (oL2) { oL2[s] += v; oR2[s] += v; }
            }
        }
    }

    // ---- filtres
    const float env2Level = env2.getLevel();
    const float octRange = 9.9658f; // log2(1000)
    for (int f = 0; f < 2; ++f)
    {
        const auto& fp = p.filter[f];
        if (! fp.on) continue;
        float norm = std::log2 (std::max (20.0f, fp.cutoff) / 20.0f) / octRange;
        norm += fp.envAmt * env2Level;
        norm += fp.keytrack * (baseNote - 60.0f) / 12.0f / octRange;
        norm += mod[f == 0 ? dstF1Cutoff : dstF2Cutoff];
        const float fc = 20.0f * std::exp2 (clampf (norm, -0.1f, 1.05f) * octRange);
        const float reso = clampf (fp.reso + mod[f == 0 ? dstF1Reso : dstF2Reso], 0.0f, 1.0f);
        const float drv  = clampf (fp.drive + mod[f == 0 ? dstF1Drive : dstF2Drive], 0.0f, 1.0f);
        filt[f][0].set (fp.type, fc, reso, drv);
        filt[f][1].set (fp.type, fc, reso, drv);
    }

    const bool f1on = p.filter[0].on, f2on = p.filter[1].on;
    const float velGain = 1.0f - p.velSens + p.velSens * velocity;
    const float ampMod = clampf (1.0f + mod[dstAmp], 0.0f, 2.0f);

    for (int s = 0; s < n; ++s)
    {
        float aL = f1L[s], aR = f1R[s];
        if (f1on) { aL = filt[0][0].process (aL); aR = filt[0][1].process (aR); }
        float bL = f2L[s], bR = f2R[s];
        if (p.filterSerial) { bL += aL; bR += aR; aL = aR = 0.0f; }
        if (f2on) { bL = filt[1][0].process (bL); bR = filt[1][1].process (bR); }
        const float env = ampEnv.next();
        env2.next(); env3.next();
        const float g = env * velGain * ampMod * 0.6f;
        L[s] += (aL + bL + dL[s]) * g;
        R[s] += (aR + bR + dR[s]) * g;
    }
    if (! ampEnv.isActive()) { note = -1; held = false; sustained = false; }
}

void Voice::renderOsc (int i, const OscParams& op, float noteBase, const float* mod, float** out, int n, SynthEngine& e)
{
    auto& st = osc[i];
    const int base = oscDest (i, 0);
    const float level = clampf (op.level + mod[base + 0], 0.0f, 1.5f);
    if (level <= 0.0001f) return;
    const float pitchNote = noteBase + (float) (op.octave * 12 + op.semi) + op.fine * 0.01f + mod[base + 1] * 24.0f;
    const float pan = clampf (op.pan + mod[base + 2], -1.0f, 1.0f);
    float k[4];
    for (int j = 0; j < 4; ++j) k[j] = clampf (op.k[j] + mod[base + 3 + j], 0.0f, 1.0f);
    const float detune = clampf (op.detune + mod[base + 7], 0.0f, 1.0f);
    const int U = std::max (1, std::min (kMaxUnison, op.unison));
    const float freq = midiToHz (pitchNote);
    const float sr = sampleRate;
    float* oL = out[0]; float* oR = out[1];

    float ratio[kMaxUnison], gL[kMaxUnison], gR[kMaxUnison];
    const float uniGain = level / std::sqrt ((float) U);
    const bool analogDrift = op.mode == mAnalog && k[2] > 0.001f;
    for (int u = 0; u < U; ++u)
    {
        const float pos = U == 1 ? 0.0f : 2.0f * (float) u / (float) (U - 1) - 1.0f;
        float cents = pos * detune * 50.0f;
        if (analogDrift)
        {
            st.drift[u] = clampf (st.drift[u] * 0.985f + rng.nextBi() * 0.08f, -1.0f, 1.0f);
            cents += st.drift[u] * k[2] * 22.0f;
        }
        ratio[u] = std::exp2 (cents / 1200.0f);
        const float pu = clampf (pan + pos * op.width, -1.0f, 1.0f);
        gL[u] = std::cos ((pu + 1.0f) * 0.25f * kPi) * uniGain * 1.4142f;
        gR[u] = std::sin ((pu + 1.0f) * 0.25f * kPi) * uniGain * 1.4142f;
    }
    const float maxRatio = std::exp2 (detune * 50.0f / 1200.0f);

    switch (op.mode)
    {
        case mAnalog:
        {
            const float pw = 0.5f - k[1] * 0.45f;
            const float shape = k[0] * 2.0f;
            const float sat = 1.0f + k[3] * 6.0f, satNorm = 1.0f / std::tanh (sat);
            for (int u = 0; u < U; ++u)
            {
                const float dtp = std::min (0.45f, freq * ratio[u] / sr);
                float ph = st.phase[u];
                for (int s = 0; s < n; ++s)
                {
                    const float t = ph;
                    const float saw = 2.0f * t - 1.0f - polyBlep (t, dtp);
                    float sq = (t < pw ? 1.0f : -1.0f) + polyBlep (t, dtp) - polyBlep (wrap01 (t + 1.0f - pw), dtp);
                    const float tri = 1.0f - 4.0f * std::abs (t - 0.5f);
                    float v = shape < 1.0f ? saw + (sq - saw) * shape : sq + (tri - sq) * (shape - 1.0f);
                    if (k[3] > 0.001f) v = std::tanh (v * sat) * satNorm;
                    v *= 0.8f;
                    oL[s] += v * gL[u]; oR[s] += v * gR[u];
                    ph += dtp; if (ph >= 1.0f) ph -= 1.0f;
                }
                st.phase[u] = ph;
            }
            break;
        }
        case mWavetable:
        case mAdditive:
        case mSpectral:
        {
            const WavetableSet& ws = op.mode == mWavetable ? FactoryTables::get().table (op.table) : e.dynamicTable (i);
            const float syncR = op.mode == mWavetable ? 1.0f + k[2] * 7.0f : 1.0f;
            const float bend = op.mode == mWavetable ? k[1] : 0.0f;
            const float d = clampf (0.5f - 0.48f * bend, 0.02f, 0.98f);
            const bool doBend = std::abs (bend) > 0.01f, doSync = syncR > 1.001f;
            const float q = (op.mode == mWavetable && k[3] > 0.001f) ? std::pow (2.0f, 1.0f + (1.0f - k[3]) * 11.0f) : 0.0f;
            const int mip = mipForFrequency (freq * maxRatio * syncR * (doBend ? 1.5f : 1.0f), sr);
            const float pos = k[0];
            for (int u = 0; u < U; ++u)
            {
                const float inc = freq * ratio[u] / sr;
                float ph = st.phase[u];
                for (int s = 0; s < n; ++s)
                {
                    float rp = doSync ? wrap01 (ph * syncR) : ph;
                    if (doBend) rp = bendPhase (rp, d);
                    float v = readWavetable (ws, mip, pos, rp);
                    if (q > 0.0f) v = std::round (v * q) / q;
                    oL[s] += v * gL[u] * 0.8f; oR[s] += v * gR[u] * 0.8f;
                    ph += inc; if (ph >= 1.0f) ph -= 1.0f;
                }
                st.phase[u] = ph;
            }
            break;
        }
        case mFM:
        case mAM:
        case mRing:
        {
            const WavetableSet& ws = FactoryTables::get().table (op.table);
            const float* sine = sineTable();
            const float pos = k[0];
            const int mip = mipForFrequency (freq * maxRatio, sr);
            float mr; float idx = 0.0f, fb = 0.0f;
            if (op.mode == mFM)       { mr = fmRatio (k[2]); idx = k[1] * k[1] * 8.0f / kTwoPi; fb = k[3] * 0.35f; }
            else if (op.mode == mAM)  { mr = fmRatio (k[2]); }
            else                      { mr = 0.25f * std::pow (64.0f, k[2]); }
            for (int u = 0; u < U; ++u)
            {
                const float inc = freq * ratio[u] / sr, minc = inc * mr;
                float ph = st.phase[u], mp = st.modPhase[u], prev = st.fbPrev[u];
                for (int s = 0; s < n; ++s)
                {
                    float v;
                    if (op.mode == mFM)
                    {
                        const float m = readTable (sine, wrap01 (mp + fb * prev));
                        prev = m;
                        v = readWavetable (ws, mip, pos, wrap01 (ph + idx * m));
                    }
                    else
                    {
                        const float c = readWavetable (ws, mip, pos, ph);
                        const float m = shapeMod (readTable (sine, mp), k[3]);
                        if (op.mode == mAM) v = c * (1.0f - k[1] * 0.5f + k[1] * 0.5f * m);
                        else                v = c + (c * m - c) * k[1];
                    }
                    oL[s] += v * gL[u] * 0.8f; oR[s] += v * gR[u] * 0.8f;
                    ph += inc; if (ph >= 1.0f) ph -= 1.0f;
                    mp += minc; if (mp >= 1.0f) mp -= std::floor (mp);
                }
                st.phase[u] = ph; st.modPhase[u] = mp; st.fbPrev[u] = prev;
            }
            break;
        }
        case mGranular:
        {
            const SampleData* sd = e.sampleFor (i);
            if (sd == nullptr || sd->length() < 64) break;
            const double len = (double) sd->length();
            const float sizeSec = 0.01f + k[1] * k[1] * 0.49f;
            const int grainLen = std::max (16, (int) (sizeSec * sr));
            const float density = 2.0f + k[2] * k[2] * 148.0f;
            const float spray = k[3];
            const double pitchRatio = (double) (freq / midiToHz (sd->rootNote)) * sd->sampleRate / (double) sr;
            const float overlap = std::max (1.0f, density * sizeSec);
            const float g = level / std::sqrt (overlap) * 1.3f;
            const float* sine = sineTable();
            for (int s = 0; s < n; ++s)
            {
                st.grainCountdown -= 1.0f;
                if (st.grainCountdown <= 0.0f)
                {
                    st.grainCountdown += sr / density * (0.75f + 0.5f * rng.next01());
                    for (auto& gr : st.grains)
                    {
                        if (gr.active) continue;
                        const int u = U > 1 ? (int) (rng.next01() * (float) U) % U : 0;
                        double p0 = ((double) k[0] + (double) (spray * rng.nextBi() * 0.25f)) * (len - 2.0);
                        gr.pos = std::max (0.0, std::min (len - 2.0, p0));
                        gr.inc = pitchRatio * (double) ratio[u];
                        gr.len = grainLen; gr.age = 0; gr.active = true;
                        const float pu = clampf (pan + rng.nextBi() * op.width, -1.0f, 1.0f);
                        gr.gl = std::cos ((pu + 1.0f) * 0.25f * kPi) * 1.4142f;
                        gr.gr = std::sin ((pu + 1.0f) * 0.25f * kPi) * 1.4142f;
                        break;
                    }
                }
                float accL = 0.0f, accR = 0.0f;
                for (auto& gr : st.grains)
                {
                    if (! gr.active) continue;
                    const float w0 = readTable (sine, 0.5f * (float) gr.age / (float) gr.len);
                    const float v = sd->read (gr.pos) * w0 * w0;
                    accL += v * gr.gl; accR += v * gr.gr;
                    gr.pos += gr.inc;
                    if (++gr.age >= gr.len || gr.pos >= len - 2.0) gr.active = false;
                }
                oL[s] += accL * g; oR[s] += accR * g;
            }
            break;
        }
        case mSample:
        {
            const SampleData* sd = e.sampleFor (i);
            if (sd == nullptr || sd->length() < 64) break;
            const double len = (double) sd->length();
            const double baseInc = (double) (freq / midiToHz (sd->rootNote)) * sd->sampleRate / (double) sr;
            const bool rev = k[2] > 0.5f;
            const bool loop = st.loopLen > 0.0;
            const float lofi = k[3];
            const int holdN = 1 + (int) (lofi * lofi * 31.0f);
            const float q = lofi > 0.001f ? std::pow (2.0f, 16.0f - lofi * 12.0f) : 0.0f;
            for (int u = 0; u < U; ++u)
            {
                if (st.sampleDone[u]) continue;
                const double inc = baseInc * (double) ratio[u] * (rev ? -1.0 : 1.0);
                double pos = st.spos[u];
                for (int s = 0; s < n; ++s)
                {
                    float v = sd->read (pos);
                    if (q > 0.0f)
                    {
                        if (++st.holdCnt[u] >= holdN) { st.holdCnt[u] = 0; st.holdVal[u] = std::round (v * q) / q; }
                        v = st.holdVal[u];
                    }
                    oL[s] += v * gL[u]; oR[s] += v * gR[u];
                    pos += inc;
                    if (loop)
                    {
                        if (! rev && pos >= st.loopStart + st.loopLen) pos -= st.loopLen;
                        if (rev && pos < st.loopStart) pos += st.loopLen;
                    }
                    else if (pos >= len - 2.0 || pos < 0.0) { st.sampleDone[u] = true; break; }
                }
                st.spos[u] = pos;
            }
            break;
        }
        default: break;
    }
}

// =====================================================================  ENGINE
SynthEngine::SynthEngine()
{
    (void) FactoryTables::get();
    auto piano = SampleData::defaultPiano();
    for (int i = 0; i < kNumOscs; ++i) activeSample[(size_t) i] = piano;
    monoStack.reserve (128);
}

void SynthEngine::prepare (double sr, int)
{
    sampleRate = (float) sr;
    for (auto& v : voices) { v.prepare (sampleRate); v.kill(); }
    fx.prepare (sampleRate);
    monoStack.clear();
    updateDynamicTables (true);
}

void SynthEngine::updateDynamicTables (bool synchronous)
{
    for (int i = 0; i < kNumOscs; ++i)
    {
        const auto& op = params.osc[i];
        if (op.mode == mAdditive)      dyn[(size_t) i].update (0, 0, op.k[1], op.k[2], op.k[3], synchronous);
        else if (op.mode == mSpectral) dyn[(size_t) i].update (1, FactoryTables::clampIndex (op.table), op.k[1], op.k[2], op.k[3], synchronous);
    }
}

Voice* SynthEngine::findVoiceFor (int note)
{
    const int poly = std::max (1, std::min (kMaxVoices, params.polyphony));
    // même note déjà en relâchement : on la réutilise
    for (int i = 0; i < poly; ++i) if (voices[(size_t) i].isActive() && voices[(size_t) i].note == note && ! voices[(size_t) i].held) return &voices[(size_t) i];
    for (int i = 0; i < poly; ++i) if (! voices[(size_t) i].isActive()) return &voices[(size_t) i];
    // vol de voix : la plus ancienne en relâchement, sinon la plus ancienne
    Voice* best = nullptr;
    for (int i = 0; i < poly; ++i) { auto& v = voices[(size_t) i]; if (v.isReleasing() && (best == nullptr || v.age < best->age)) best = &v; }
    if (best) return best;
    for (int i = 0; i < poly; ++i) { auto& v = voices[(size_t) i]; if (best == nullptr || v.age < best->age) best = &v; }
    return best;
}

void SynthEngine::noteOn (int note, float velocity)
{
    const int poly = std::max (1, std::min (kMaxVoices, params.polyphony));
    if (poly == 1)
    {
        monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
        monoStack.push_back (note);
        auto& v = voices[0];
        if (params.legato && v.isActive() && (v.held || v.sustained) && ! v.isReleasing())
            v.legatoTo (note, velocity);
        else
        {
            const bool stolen = v.isActive();
            v.start (note, velocity, lastNote, stolen, params, *this);
        }
        v.age = ++ageCounter;
    }
    else
    {
        Voice* v = findVoiceFor (note);
        if (v == nullptr) return;
        const bool stolen = v->isActive();
        v->start (note, velocity, lastNote, stolen, params, *this);
        v->age = ++ageCounter;
    }
    lastNote = (float) note;
}

void SynthEngine::noteOff (int note)
{
    const int poly = std::max (1, std::min (kMaxVoices, params.polyphony));
    if (poly == 1)
    {
        monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
        auto& v = voices[0];
        if (v.note != note) return;
        if (! monoStack.empty())
        {
            const int prev = monoStack.back();
            if (params.legato) v.legatoTo (prev, v.velocity);
            else { v.start (prev, v.velocity, (float) note, true, params, *this); }
            lastNote = (float) prev;
        }
        else if (sustainDown) { v.held = false; v.sustained = true; }
        else v.release();
        return;
    }
    for (auto& v : voices)
        if (v.isActive() && v.note == note && v.held)
        {
            if (sustainDown) { v.held = false; v.sustained = true; }
            else v.release();
        }
}

void SynthEngine::setSustain (bool down)
{
    sustainDown = down;
    if (! down)
        for (auto& v : voices)
            if (v.sustained) { v.sustained = false; v.release(); }
}

void SynthEngine::allNotesOff()
{
    for (auto& v : voices) v.kill();
    monoStack.clear();
    fx.reset();
}

int SynthEngine::activeVoiceCount() const
{
    int c = 0; for (auto& v : voices) if (v.isActive()) ++c; return c;
}

void SynthEngine::setSample (int osc, std::shared_ptr<SampleData> s)
{
    if (osc < 0 || osc >= kNumOscs) return;
    std::lock_guard<std::mutex> lock (sampleMutex);
    retiredSample[(size_t) osc].reset();
    pendingSample[(size_t) osc] = std::move (s);
    hasPending[(size_t) osc] = true;
}

std::shared_ptr<SampleData> SynthEngine::getSample (int osc) const
{
    std::lock_guard<std::mutex> lock (sampleMutex);
    if (hasPending[(size_t) osc]) return pendingSample[(size_t) osc];
    return activeSample[(size_t) osc];
}

void SynthEngine::render (float* L, float* R, int n)
{
    // bascule d'échantillons sans blocage
    if (sampleMutex.try_lock())
    {
        for (int i = 0; i < kNumOscs; ++i)
            if (hasPending[(size_t) i])
            {
                retiredSample[(size_t) i] = std::move (activeSample[(size_t) i]);
                activeSample[(size_t) i] = std::move (pendingSample[(size_t) i]);
                hasPending[(size_t) i] = false;
            }
        sampleMutex.unlock();
    }
    updateDynamicTables (false);

    std::fill (L, L + n, 0.0f);
    std::fill (R, R + n, 0.0f);

    for (int off = 0; off < n; off += kControlBlock)
    {
        const int len = std::min (kControlBlock, n - off);
        for (auto& v : voices) if (v.isActive()) v.render (L + off, R + off, len, params, *this);
    }
    for (int l = 0; l < kNumLfos; ++l)
    {
        const float hz = params.lfo[l].sync ? (bpm / 60.0f) / syncDivBeats (params.lfo[l].div) : params.lfo[l].rate;
        freeLfoPhase[l] = wrap01 (freeLfoPhase[l] + hz * (float) n / sampleRate);
    }

    fx.process (L, R, n, params.fx, bpm);

    const float g = dbToGain (params.masterDb);
    int sp = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        float l = L[i] * g, r = R[i] * g;
        auto soft = [] (float x)
        {
            const float a = std::abs (x);
            if (a <= 0.9f) return x;
            const float y = 0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f);
            return x < 0.0f ? -y : y;
        };
        l = soft (l); r = soft (r);
        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        L[i] = l; R[i] = r;
        scope[(size_t) sp] = 0.5f * (l + r);
        sp = (sp + 1) & (kScopeSize - 1);
    }
    scopePos.store (sp, std::memory_order_relaxed);
}

void SynthEngine::copyScope (float* out, int n) const
{
    const int sp = scopePos.load (std::memory_order_relaxed);
    // recherche d'un passage par zéro montant pour une image stable
    int start = (sp - n - 512 + kScopeSize * 4) & (kScopeSize - 1);
    for (int j = 0; j < 512; ++j)
    {
        const int a = (start + j) & (kScopeSize - 1), b = (a + 1) & (kScopeSize - 1);
        if (scope[(size_t) a] <= 0.0f && scope[(size_t) b] > 0.0f) { start = b; break; }
    }
    for (int i = 0; i < n; ++i) out[i] = scope[(size_t) ((start + i) & (kScopeSize - 1))];
}

bool SynthEngine::renderOscPreview (const SynthParams& p, int i, float* out, int n) const
{
    const auto& op = p.osc[i];
    const float* k = op.k;
    if (modeUsesSample (op.mode))
    {
        auto sd = getSample (i);
        if (! sd || sd->length() < n) { std::fill (out, out + n, 0.0f); return true; }
        const int chunk = sd->length() / n;
        for (int j = 0; j < n; ++j)
        {
            float m = 0.0f;
            for (int s = 0; s < chunk; s += 4) m = std::max (m, std::abs (sd->data[(size_t) (j * chunk + s)]));
            out[j] = m;
        }
        return true;
    }
    const float* sine = sineTable();
    for (int j = 0; j < n; ++j)
    {
        const float ph = (float) j / (float) n;
        float v = 0.0f;
        switch (op.mode)
        {
            case mAnalog:
            {
                const float pw = 0.5f - k[1] * 0.45f, shape = k[0] * 2.0f;
                const float saw = 2.0f * ph - 1.0f, sq = ph < pw ? 1.0f : -1.0f, tri = 1.0f - 4.0f * std::abs (ph - 0.5f);
                v = shape < 1.0f ? saw + (sq - saw) * shape : sq + (tri - sq) * (shape - 1.0f);
                if (k[3] > 0.001f) { const float s = 1.0f + k[3] * 6.0f; v = std::tanh (v * s) / std::tanh (s); }
                break;
            }
            case mWavetable:
            {
                const float syncR = 1.0f + k[2] * 7.0f, bend = k[1];
                float rp = syncR > 1.001f ? wrap01 (ph * syncR) : ph;
                if (std::abs (bend) > 0.01f) rp = bendPhase (rp, clampf (0.5f - 0.48f * bend, 0.02f, 0.98f));
                v = readWavetable (FactoryTables::get().table (op.table), 0, k[0], rp);
                if (k[3] > 0.001f) { const float q = std::pow (2.0f, 1.0f + (1.0f - k[3]) * 11.0f); v = std::round (v * q) / q; }
                break;
            }
            case mAdditive: case mSpectral: v = readWavetable (dyn[(size_t) i].front(), 2, k[0], ph); break;
            case mFM:
            {
                const float m = readTable (sine, wrap01 (ph * fmRatio (k[2])));
                v = readWavetable (FactoryTables::get().table (op.table), 2, k[0], wrap01 (ph + k[1] * k[1] * 8.0f / kTwoPi * m));
                break;
            }
            case mAM:
            {
                const float c = readWavetable (FactoryTables::get().table (op.table), 2, k[0], ph);
                const float m = shapeMod (readTable (sine, wrap01 (ph * fmRatio (k[2]))), k[3]);
                v = c * (1.0f - k[1] * 0.5f + k[1] * 0.5f * m);
                break;
            }
            case mRing:
            {
                const float c = readWavetable (FactoryTables::get().table (op.table), 2, k[0], ph);
                const float m = shapeMod (readTable (sine, wrap01 (ph * 0.25f * std::pow (64.0f, k[2]))), k[3]);
                v = c + (c * m - c) * k[1];
                break;
            }
            default: break;
        }
        out[j] = v;
    }
    return false;
}
} // namespace rsynth
