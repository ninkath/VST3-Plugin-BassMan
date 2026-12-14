// Offline measurements of the BASS MAN engine.
#include <juce_dsp/juce_dsp.h>
#include "../Source/DSP/BassEngine.h"
#include <cstdio>
#include <cmath>

using namespace juce;
using Signal = std::vector<float>;

static constexpr double fs = 48000.0;
static constexpr int block = 256;

static Signal sine (double f, float dbfs, double seconds)
{
    Signal s ((size_t) (fs * seconds));
    const float a = Decibels::decibelsToGain (dbfs);
    for (size_t i = 0; i < s.size(); ++i) s[i] = a * (float) std::sin (MathConstants<double>::twoPi * f * (double) i / fs);
    return s;
}

// Plucked bass line (Karplus-Strong): E1, A1, D2, E1 ... one note every 0.5 s, peak normalised.
static Signal bassLine (float peakDb, double seconds)
{
    const double notes[] = { 41.2, 55.0, 73.4, 41.2, 61.7, 55.0 };
    const int n = (int) (fs * seconds), step = (int) (fs * 0.5);
    Signal out ((size_t) n, 0.0f);
    Random rng (11);
    for (int k = 0; k * step < n; ++k)
    {
        const int d = (int) std::round (fs / notes[k % 6]);
        std::vector<float> line ((size_t) d);
        for (auto& v : line) v = rng.nextFloat() * 2 - 1;
        // pluck brightness: lowpass the excitation a bit
        for (int p = 0; p < 3; ++p) for (int j = 1; j < d; ++j) line[(size_t) j] = 0.5f * (line[(size_t) j] + line[(size_t) j - 1]);
        int idx = 0;
        for (int i = k * step; i < jmin (n, (k + 1) * step); ++i)
        {
            const int nx = (idx + 1) % d;
            const float v = line[(size_t) idx];
            line[(size_t) idx] = 0.9985f * 0.5f * (v + line[(size_t) nx]);
            out[(size_t) i] = v;
            idx = nx;
        }
    }
    float pk = 0; for (auto v : out) pk = jmax (pk, std::abs (v));
    for (auto& v : out) v *= Decibels::decibelsToGain (peakDb) / pk;
    return out;
}

static Signal run (const Signal& in, BassEngine::Settings s, double* avgGr = nullptr, double* maxGr = nullptr)
{
    BassEngine e; e.setSettings (s); e.prepare (fs, 2);
    AudioBuffer<float> buf (2, block);
    Signal out; double grSum = 0, grMax = 0; int grN = 0;
    for (size_t pos = 0; pos < in.size(); pos += block)
    {
        const int n = (int) jmin ((size_t) block, in.size() - pos);
        for (int i = 0; i < n; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
        e.setSettings (s); e.process (buf, 0, n, 2);
        for (int i = 0; i < n; ++i) out.push_back (buf.getSample (0, i));
        if (pos > (size_t) fs) { grSum += e.getGainReductionDb(); grMax = jmax (grMax, (double) e.getGainReductionDb()); ++grN; }
    }
    if (avgGr) *avgGr = grN ? grSum / grN : 0.0;
    if (maxGr) *maxGr = grMax;
    return out;
}

static double amp (const Signal& x, size_t from, double f)
{
    double re = 0, im = 0;
    for (size_t i = from; i < x.size(); ++i)
    {
        const double ph = MathConstants<double>::twoPi * f * (double) i / fs;
        re += x[i] * std::cos (ph); im += x[i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) (x.size() - from);
}
static double db (double v) { return Decibels::gainToDecibels (v, -200.0); }
static double rmsDb (const Signal& x, size_t from)
{
    double s = 0; for (size_t i = from; i < x.size(); ++i) s += x[i] * x[i];
    return db (std::sqrt (s / (double) (x.size() - from)));
}

int main()
{
    // 1. Transparency of the switches
    {
        const auto x = sine (100, -40.0f, 1.0);
        BassEngine::Settings s; s.compOn = false;
        auto y = run (x, s);
        double err = 0; for (size_t i = 0; i < x.size(); ++i) err = jmax (err, (double) std::abs (y[i] - x[i]));
        std::printf ("Quiet signal, comp off: max deviation %.1f dB below signal (valve is clean when quiet)\n", db (err / 0.01));
        s.bypass = true; s.compOn = true; s.inputDb = 24;
        y = run (bassLine (-6.0f, 2.0), s);
        const auto ref = bassLine (-6.0f, 2.0);
        err = 0; for (size_t i = 0; i < ref.size(); ++i) err = jmax (err, (double) std::abs (y[i] - ref[i]));
        std::printf ("POWER off (bypass): max difference %g\n\n", err);
    }

    // 2. Valve: harmonics vs level, and sub protection (40 Hz vs 200 Hz at the same level)
    std::printf ("Valve (comp off), H2 / H3 re fundamental:\n");
    for (float inDb : { 0.0f, 6.0f, 12.0f, 18.0f })
    {
        std::printf ("  INPUT %+5.1f dB:", inDb);
        for (double f : { 40.0, 200.0 })
        {
            BassEngine::Settings s; s.compOn = false; s.inputDb = inDb;
            auto y = run (sine (f, -12.0f, 1.0), s);
            const double f1 = amp (y, 24000, f);
            std::printf ("   %3.0f Hz: H2 %6.1f H3 %6.1f", f, db (amp (y, 24000, 2 * f) / f1), db (amp (y, 24000, 3 * f) / f1));
        }
        std::printf ("\n");
    }

    // 3. Programs on a plucked bass line, peaks at -8 dBFS (a typical DI)
    const auto line = bassLine (-8.0f, 4.0);
    std::printf ("\nPrograms on a DI bass line (peak -8 dBFS, RMS %.1f dBFS), INPUT 0 and +6 dB:\n", rmsDb (line, 0));
    for (int p = 0; p < BassEngine::numPrograms; ++p)
    {
        std::printf ("  %-9s", BassEngine::getPrograms()[(size_t) p].name);
        for (float inDb : { 0.0f, 6.0f })
        {
            BassEngine::Settings s; s.program = p; s.inputDb = inDb;
            double avg, mx; auto y = run (line, s, &avg, &mx);
            float pk = 0; for (size_t i = (size_t) fs; i < y.size(); ++i) pk = jmax (pk, std::abs (y[i]));
            std::printf ("   in %+2.0f: GR avg %4.1f max %4.1f dB, out RMS %6.1f peak %6.1f",
                         inDb, avg, mx, rmsDb (y, (size_t) fs), db (pk));
        }
        std::printf ("\n");
    }

    // 4. Manual static curve: 1 kHz sine at -6 dBFS (comp level = sine peak), threshold -20
    std::printf ("\nManual, -6 dBFS sine, threshold -20, hard knee: GR (expected)\n");
    for (float r : { 1.5f, 4.0f, 10.0f, 30.0f })
    {
        BassEngine::Settings s; s.program = BassEngine::manualProgram; s.thresholdDb = -20; s.ratio = r; s.softKnee = false; s.fastAttack = true;
        double avg; run (sine (1000, -6.0f, 2.0), s, &avg);
        std::printf ("  1:%-4.1f %5.2f dB (%5.2f)\n", r, avg, 14.0 * (1.0 - 1.0 / r));
    }

    // 5. Stress and speed
    {
        BassEngine::Settings s; s.inputDb = 24; s.makeupDb = 20; s.outputDb = 15; s.program = 7;
        BassEngine e; e.setSettings (s); e.prepare (fs, 2);
        AudioBuffer<float> buf (2, block); Random r (2); bool finite = true;
        const double t0 = Time::getMillisecondCounterHiRes();
        for (int b = 0; b < (int) (10 * fs / block); ++b)
        {
            if (b % 200 == 0) { s.program = (s.program + 1) % 9; s.hpfOn = ! s.hpfOn; s.compOn = ! s.compOn; }
            for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) buf.setSample (c, i, r.nextFloat() * 2 - 1);
            e.setSettings (s); e.process (buf, 0, block, 2);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) finite &= std::isfinite (buf.getSample (c, i));
        }
        const double ms = Time::getMillisecondCounterHiRes() - t0;
        std::printf ("\nStress: finite=%s. Speed: 10 s stereo in %.0f ms (%.1f%% of one core)\n", finite ? "yes" : "NO", ms, ms / 100.0);
    }
    return 0;
}
