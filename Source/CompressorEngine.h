#pragma once
// Framework-independent compressor core: detector, gain computer, ballistics, lookahead.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace pswn
{
enum class Style { Clean, Classic, Opto, Vocal, Mastering, Bus, Punch, Pumping, Count };
enum class ChannelMode { Stereo, Mid, Side };

struct Settings
{
    float inputDb = 0, thresholdDb = -18, ratio = 4, kneeDb = 6, rangeDb = 60;
    float attackMs = 10, releaseMs = 150, holdMs = 0;
    float makeupDb = 0, outputDb = 0, mix = 1, link = 1;
    float scHighPassHz = 20, scLowPassHz = 20000;
    bool autoRelease = false, autoGain = false, scListen = false, bypass = false;
    Style style = Style::Clean;
    ChannelMode mode = ChannelMode::Stereo;
};

/** How each style differs from the plain "Clean" behaviour. */
struct Character
{
    float rmsMs;        // 0 = peak detection
    float extraKneeDb;
    float attackScale;
    float releaseScale;
    float slowAmount;   // weight of the programme-dependent release stage
    float opto;         // how much release slows as gain reduction approaches zero
    float slopeScale;   // >1 over-compresses
};

inline Character characterFor (Style s)
{
    switch (s)
    {
        case Style::Classic:   return { 0.0f,  3.0f, 1.3f, 1.0f, 0.60f, 0.0f, 1.0f };
        case Style::Opto:      return { 10.0f, 12.0f, 1.5f, 1.2f, 0.35f, 3.0f, 1.0f };
        case Style::Vocal:     return { 5.0f,  18.0f, 0.8f, 0.8f, 0.50f, 0.5f, 1.0f };
        case Style::Mastering: return { 20.0f, 6.0f, 2.0f, 1.5f, 0.45f, 0.0f, 1.0f };
        case Style::Bus:       return { 3.0f,  6.0f, 1.0f, 1.0f, 0.75f, 0.0f, 1.0f };
        case Style::Punch:     return { 0.0f,  3.0f, 2.5f, 0.6f, 0.0f,  0.0f, 1.0f };
        case Style::Pumping:   return { 0.0f,  0.0f, 0.7f, 1.6f, 0.0f,  0.0f, 1.3f };
        case Style::Clean:
        case Style::Count:
        default:               return { 0.0f,  0.0f, 1.0f, 1.0f, 0.0f,  0.0f, 1.0f };
    }
}

inline float dbToGain (float db)  { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)   { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }

/** Static curve: positive dB of gain reduction for a detector level. */
inline float gainReductionDb (float levelDb, float thresholdDb, float ratio, float kneeDb,
                              float rangeDb, float slopeScale = 1.0f)
{
    const float slope = ratio >= 99.5f ? 1.0f : 1.0f - 1.0f / std::max (ratio, 1.0f);
    const float over = levelDb - thresholdDb;
    float gr = 0.0f;

    if (kneeDb > 0.0f && std::abs (over) <= kneeDb * 0.5f)
    {
        const float x = over + kneeDb * 0.5f;
        gr = slope * x * x / (2.0f * kneeDb);
    }
    else if (over > 0.0f)
        gr = slope * over;

    return std::min (gr * slopeScale, rangeDb);
}

/** 12 dB/oct state variable filter (topology-preserving transform). */
struct Filter
{
    float g = 0, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;

    void set (float hz, double sampleRate)
    {
        hz = std::min (hz, float (sampleRate * 0.45));
        g = std::tan (3.14159265f * hz / float (sampleRate));
        a1 = 1.0f / (1.0f + g * (g + 1.41421356f));
        a2 = g * a1;
        a3 = g * a2;
    }

    float process (float x, bool highPass)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return highPass ? x - 1.41421356f * v1 - v2 : v2;
    }

    void reset() { ic1 = ic2 = 0; }
};

class CompressorEngine
{
public:
    static constexpr int delaySize = 1 << 16;

    CompressorEngine() { for (auto& d : delay) d.assign (delaySize, 0.0f); }

    /** Never allocates, so it is safe to call from the audio thread. */
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& c : channels) c = {};
        writePos = 0;
        primed = false;
    }

    void setLookaheadSamples (int n) { lookahead = std::clamp (n, 0, delaySize - 1); }

    void setSettings (const Settings& newSettings)
    {
        s = newSettings;
        ch = characterFor (s.style);

        for (auto& c : channels)
        {
            c.highPass.set (s.scHighPassHz, sampleRate);
            c.lowPass.set (s.scLowPassHz, sampleRate);
        }

        const float attackMs = std::max (s.attackMs * ch.attackScale, 0.005f);
        const float releaseMs = s.autoRelease ? 80.0f : s.releaseMs * ch.releaseScale;
        attackCoeff = coeff (attackMs);
        releaseCoeff = coeff (releaseMs);
        releaseSamples = releaseMs * 0.001f * float (sampleRate);
        slowAttackCoeff = coeff (std::max (300.0f, attackMs));
        slowReleaseCoeff = coeff (std::max (1200.0f, releaseMs * 4.0f));
        rmsCoeff = ch.rmsMs > 0 ? coeff (ch.rmsMs) : 0.0f;
        smoothCoeff = coeff (20.0f);
        // Holding for the lookahead time keeps the reduction in place until the peak has passed.
        holdSamples = int (s.holdMs * 0.001 * sampleRate) + lookahead;

        const float autoMakeup = s.autoGain
            ? 0.5f * gainReductionDb (0.0f, s.thresholdDb, s.ratio, s.kneeDb + ch.extraKneeDb,
                                      s.rangeDb, ch.slopeScale)
            : 0.0f;

        target = { dbToGain (s.inputDb), dbToGain (s.makeupDb + autoMakeup), dbToGain (s.outputDb),
                   s.mix, s.thresholdDb, s.bypass ? 1.0f : 0.0f };

        if (! primed) { current = target; primed = true; }
    }

    /** Processes one frame in place. sc holds the detector input. Returns gain reduction in dB. */
    float processFrame (float* io, const float* sc, int numChannels, bool externalSidechain)
    {
        for (size_t i = 0; i < current.size(); ++i)
            current[i] = target[i] + (current[i] - target[i]) * smoothCoeff;

        const float inGain = current[0], makeup = current[1], outGain = current[2],
                    mix = current[3], threshold = current[4], bypass = current[5];

        float raw[2] = {}, main[2] = {}, det[2] = {};
        const int readPos = (writePos - lookahead + delaySize) % delaySize;

        for (int c = 0; c < numChannels; ++c)
        {
            delay[size_t (c)][size_t (writePos)] = io[c];
            raw[c] = delay[size_t (c)][size_t (readPos)];
            main[c] = raw[c] * inGain;
            det[c] = externalSidechain ? sc[c] : sc[c] * inGain;
        }
        writePos = (writePos + 1) % delaySize;

        const bool midSide = numChannels == 2 && s.mode != ChannelMode::Stereo;
        if (midSide) { encode (main); encode (det); }

        float wanted[2] = {};
        for (int c = 0; c < numChannels; ++c)
        {
            auto& st = channels[size_t (c)];
            if (s.scHighPassHz > 20.5f)    det[c] = st.highPass.process (det[c], true);
            if (s.scLowPassHz < 19999.0f)  det[c] = st.lowPass.process (det[c], false);

            float power = det[c] * det[c];
            if (rmsCoeff > 0)
                power = st.meanSquare = power + (st.meanSquare - power) * rmsCoeff;

            wanted[c] = gainReductionDb (10.0f * std::log10 (std::max (power, 1.0e-12f)), threshold,
                                         s.ratio, s.kneeDb + ch.extraKneeDb, s.rangeDb, ch.slopeScale);
        }

        if (numChannels == 2 && ! midSide)
        {
            const float loudest = std::max (wanted[0], wanted[1]);
            for (float& w : wanted) w += (loudest - w) * s.link;
        }

        float reported = 0;
        for (int c = 0; c < numChannels; ++c)
        {
            float gr = follow (channels[size_t (c)], wanted[c]);

            const bool active = ! midSide || (s.mode == ChannelMode::Mid ? c == 0 : c == 1);
            if (! active) gr = 0;
            reported = std::max (reported, gr);

            const float wet = main[c] * dbToGain (-gr) * (active ? makeup : 1.0f);
            main[c] += (wet - main[c]) * mix;
        }

        if (midSide) decode (main);

        for (int c = 0; c < numChannels; ++c)
        {
            float out = main[c] * outGain;
            if (s.scListen) out = midSide ? det[s.mode == ChannelMode::Mid ? 0 : 1] : det[c];
            io[c] = out + (raw[c] - out) * bypass;
        }
        return reported * (1.0f - bypass);
    }

private:
    struct ChannelState
    {
        Filter highPass, lowPass;
        float meanSquare = 0, fast = 0, slow = 0;
        int hold = 0;
    };

    float coeff (float ms) const { return std::exp (-1.0f / (ms * 0.001f * float (sampleRate))); }

    float follow (ChannelState& st, float wanted) const
    {
        if (wanted >= st.fast)
        {
            st.fast = wanted + (st.fast - wanted) * attackCoeff;
            st.hold = holdSamples;
        }
        else if (st.hold > 0)
            --st.hold;
        else
        {
            float c = releaseCoeff;
            if (ch.opto > 0)
                c = std::exp (-1.0f / (releaseSamples * (1.0f + ch.opto * std::exp (-st.fast / 3.0f))));
            st.fast = wanted + (st.fast - wanted) * c;
        }

        const float slowCoeff = st.fast > st.slow ? slowAttackCoeff : slowReleaseCoeff;
        st.slow = st.fast + (st.slow - st.fast) * slowCoeff;

        const float amount = s.autoRelease ? 1.0f : ch.slowAmount;
        return std::max (st.fast, st.slow * amount);
    }

    static void encode (float* x)
    {
        const float m = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]);
        x[0] = m; x[1] = side;
    }

    static void decode (float* x)
    {
        const float l = x[0] + x[1], r = x[0] - x[1];
        x[0] = l; x[1] = r;
    }

    Settings s;
    Character ch = characterFor (Style::Clean);
    double sampleRate = 44100.0;
    std::array<std::vector<float>, 2> delay;
    std::array<ChannelState, 2> channels;
    std::array<float, 6> current {}, target {};
    int writePos = 0, lookahead = 0, holdSamples = 0;
    bool primed = false;
    float attackCoeff = 0, releaseCoeff = 0, releaseSamples = 1, slowAttackCoeff = 0,
          slowReleaseCoeff = 0, rmsCoeff = 0, smoothCoeff = 0;
};
} // namespace pswn
