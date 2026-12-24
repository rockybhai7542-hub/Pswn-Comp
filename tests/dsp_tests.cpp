#include "../Source/CompressorEngine.h"
#include <cstdio>

using namespace pswn;
static int failures = 0;

static void check (bool ok, const char* what, float value)
{
    std::printf ("%s  %-46s %.3f\n", ok ? "PASS" : "FAIL", what, value);
    if (! ok) ++failures;
}

struct Result { float out[2]; float gr; };

static Result run (CompressorEngine& e, float l, float r, int n)
{
    Result res {};
    for (int i = 0; i < n; ++i)
    {
        float io[2] = { l, r };
        const float sc[2] = { l, r };
        res.gr = e.processFrame (io, sc, 2, false);
        res.out[0] = io[0]; res.out[1] = io[1];
    }
    return res;
}

static Result steady (const Settings& s, float l, float r)
{
    CompressorEngine e;
    e.prepare (48000);
    e.setSettings (s);
    return run (e, l, r, 48000 * 8);
}

int main()
{
    Settings s;
    s.thresholdDb = -20; s.ratio = 4; s.kneeDb = 0;

    auto r = steady (s, 1.0f, 1.0f);
    check (std::abs (r.gr - 15.0f) < 0.1f, "4:1, 20 dB over gives 15 dB reduction", r.gr);
    check (std::abs (gainToDb (r.out[0]) + 15.0f) < 0.1f, "output level follows the curve (dB)", gainToDb (r.out[0]));

    r = steady (s, 0.01f, 0.01f);
    check (r.gr < 0.001f && std::abs (r.out[0] - 0.01f) < 1.0e-5f, "below threshold is untouched", r.gr);

    auto x = s; x.rangeDb = 6;
    r = steady (x, 1.0f, 1.0f);
    check (std::abs (r.gr - 6.0f) < 0.1f, "range caps reduction", r.gr);

    x = s; x.mix = 0;
    r = steady (x, 1.0f, 1.0f);
    check (std::abs (r.out[0] - 1.0f) < 1.0e-4f, "0 % mix is dry", r.out[0]);

    x = s; x.bypass = true; x.inputDb = 12;
    r = steady (x, 0.5f, 0.5f);
    check (std::abs (r.out[0] - 0.5f) < 1.0e-5f, "bypass passes the input", r.out[0]);

    x = s; x.link = 0;
    r = steady (x, 1.0f, 0.01f);
    check (std::abs (r.out[1] - 0.01f) < 1.0e-5f, "unlinked quiet channel is untouched", r.out[1]);
    x.link = 1;
    r = steady (x, 1.0f, 0.01f);
    check (r.out[1] < 0.003f, "linked quiet channel follows the loud one", r.out[1]);

    x = s; x.mode = ChannelMode::Side;
    r = steady (x, 0.8f, 0.8f);
    check (std::abs (r.out[0] - 0.8f) < 1.0e-4f, "side mode leaves mono content alone", r.out[0]);

    x = s; x.scHighPassHz = 500;
    r = steady (x, 1.0f, 1.0f); // DC is removed from the detector
    check (r.gr < 0.01f, "sidechain high-pass removes low frequencies", r.gr);

    {
        CompressorEngine e;
        e.prepare (48000);
        e.setLookaheadSamples (96);
        x = s; x.thresholdDb = 0;
        e.setSettings (x);
        int first = -1;
        for (int i = 0; i < 200 && first < 0; ++i)
        {
            float io[2] = { i == 0 ? 0.5f : 0.0f, 0 };
            const float sc[2] = { io[0], 0 };
            e.processFrame (io, sc, 2, false);
            if (std::abs (io[0]) > 0.1f) first = i;
        }
        check (first == 96, "lookahead delays audio by the reported samples", float (first));
    }

    for (int i = 0; i < int (Style::Count); ++i)
    {
        x = s; x.style = Style (i); x.autoRelease = i % 2 == 0; x.attackMs = 0.005f; x.ratio = 100;
        CompressorEngine e;
        e.prepare (192000);
        e.setSettings (x);
        const float loud = run (e, 1.0f, 1.0f, 192000).gr;
        const float after = run (e, 0.0f, 0.0f, 192000 * 20).gr;
        check (std::isfinite (loud) && loud > 10.0f && loud <= 60.0f && after < 0.1f,
               "style compresses and then recovers (GR dB)", loud);
    }

    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
