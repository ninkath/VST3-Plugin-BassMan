#include "BassEngine.h"

#include <cmath>

using namespace juce;

const std::array<BassEngine::Program, BassEngine::numPrograms>& BassEngine::getPrograms()
{
    // Tuned for a DI bass around -18 dBFS RMS. INPUT GAIN sets how hard each program works.
    //                                            thresh  ratio  knee  attack  release  makeup
    static const std::array<Program, numPrograms> programs { {
        { "Clean DI",  -16.0f,  2.0f, 10.0f, 15.0f, 200.0f,  0.0f },   // light levelling, keeps the dynamics
        { "Finger",    -20.0f,  3.0f, 10.0f, 10.0f, 150.0f,  1.0f },   // round and even fingerstyle
        { "Pick",      -22.0f,  4.0f,  6.0f,  3.0f, 120.0f,  2.0f },   // catches the pick attack
        { "Slap",      -26.0f,  8.0f,  0.0f,  0.5f,  80.0f,  6.0f },   // fast and firm on pops and thumbs
        { "Fretless",  -26.0f,  2.5f, 10.0f, 25.0f, 400.0f,  4.0f },   // slow and smooth, lets notes bloom
        { "Vintage",   -24.0f,  6.0f,  8.0f,  8.0f, 250.0f,  4.0f },   // thick, levelled old-school sound
        { "Rock",      -22.0f, 10.0f,  2.0f,  2.0f, 100.0f,  2.5f },   // tight and upfront
        { "Sustain",   -32.0f, 20.0f, 10.0f,  5.0f, 600.0f, 12.5f },   // heavy squash, long notes
    } };
    return programs;
}

void BassEngine::prepare (double sampleRate, int numChannels)
{
    fs = sampleRate;
    channels = jlimit (1, 2, numChannels);

    // Sub protection around the valve: shelf the lowest octave down before, back up after.
    // The two shelves are exact inverses, so the clean signal passes unchanged.
    const auto pre  = dsp::IIR::Coefficients<float>::makeLowShelf (fs, 90.0f, 0.6f, Decibels::decibelsToGain (-6.0f));
    const auto post = dsp::IIR::Coefficients<float>::makeLowShelf (fs, 90.0f, 0.6f, Decibels::decibelsToGain ( 6.0f));
    const auto hpf  = dsp::IIR::Coefficients<float>::makeHighPass (fs, hpfHz, 0.707f);

    for (auto& ch : chans)
    {
        ch.preShelf.coefficients  = new dsp::IIR::Coefficients<float> (*pre);
        ch.postShelf.coefficients = new dsp::IIR::Coefficients<float> (*post);
        ch.hpf.coefficients       = new dsp::IIR::Coefficients<float> (*hpf);
    }

    triode.set (std::pow (10.0, 3.0 / 20.0), 0.18);   // fixed valve curve; INPUT GAIN sets how hard it is hit

    dcCoeff    = (float) std::exp (-MathConstants<double>::twoPi * 8.0 / fs);
    rmsCoeff   = (float) std::exp (-1.0 / (0.005 * fs));   // 5 ms RMS detector
    meterCoeff = (float) std::exp (-1.0 / (0.010 * fs));

    for (auto* s : { &inGain, &makeup, &outGain })
        s->reset (fs, 0.03);
    for (auto* s : { &compMix, &hpfMix, &active })
        s->reset (fs, 0.02);

    setSettings (settings);
    reset();
}

void BassEngine::reset()
{
    for (auto& ch : chans)
    {
        ch.hpf.reset(); ch.preShelf.reset(); ch.postShelf.reset(); ch.valve.reset();
        ch.dcIn = ch.dcOut = 0.0f;
    }
    meanSquare = grDb = meterState = 0.0f;

    for (auto* s : { &inGain, &makeup, &outGain })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto* s : { &compMix, &hpfMix, &active })
        s->setCurrentAndTargetValue (s->getTargetValue());

    outLevel = 0.0f;
    grLevel = 0.0f;
}

void BassEngine::setSettings (const Settings& s)
{
    settings = s;
    settings.program = jlimit (0, manualProgram, s.program);

    inGain.setTargetValue  (Decibels::decibelsToGain (s.inputDb));
    const bool usesProgram = settings.program != manualProgram && s.compOn;
    const float programMakeup = usesProgram ? getPrograms()[(size_t) settings.program].makeupDb : 0.0f;
    makeup.setTargetValue  (Decibels::decibelsToGain (s.makeupDb + programMakeup));
    outGain.setTargetValue (Decibels::decibelsToGain (s.outputDb));
    compMix.setTargetValue (s.compOn ? 1.0f : 0.0f);
    hpfMix.setTargetValue  (s.hpfOn ? 1.0f : 0.0f);
    active.setTargetValue  (s.bypass ? 0.0f : 1.0f);

    updateCompressor();
}

void BassEngine::updateCompressor()
{
    float thr, ratio, kneeDb, att, rel;

    if (settings.program == manualProgram)
    {
        thr = settings.thresholdDb;
        ratio = settings.ratio;
        kneeDb = settings.softKnee ? softKneeDb : 0.0f;
        att = settings.fastAttack ? fastAttackMs : slowAttackMs;
        rel = settings.fastRelease ? fastReleaseMs : slowReleaseMs;
    }
    else
    {
        const auto& p = getPrograms()[(size_t) settings.program];
        thr = p.thresholdDb; ratio = p.ratio; kneeDb = p.kneeDb; att = p.attackMs; rel = p.releaseMs;
    }

    threshold = thr;
    slope = 1.0f / jmax (1.0f, ratio) - 1.0f;
    knee = kneeDb;
    attackCoeff  = (float) std::exp (-1.0 / (att * 0.001 * fs));
    releaseCoeff = (float) std::exp (-1.0 / (rel * 0.001 * fs));
}

void BassEngine::process (AudioBuffer<float>& buffer, int startSample, int numSamples, int numChannelsIn)
{
    const int numCh = jmin (numChannelsIn, channels, buffer.getNumChannels(), 2);
    if (numSamples <= 0 || numCh <= 0)
        return;

    float* data[2] = { buffer.getWritePointer (0, startSample),
                       buffer.getWritePointer (numCh > 1 ? 1 : 0, startSample) };
    const float chScale = 1.0f / (float) numCh;

    for (int i = 0; i < numSamples; ++i)
    {
        const float gIn = inGain.getNextValue();
        const float cm  = compMix.getNextValue();
        const float hm  = hpfMix.getNextValue();
        const float mk  = makeup.getNextValue();
        const float gOut = outGain.getNextValue();
        const float on  = active.getNextValue();

        float raw[2], v[2], sq = 0.0f;

        for (int c = 0; c < numCh; ++c)
        {
            auto& ch = chans[(size_t) c];
            raw[c] = data[c][i];
            float x = raw[c] * gIn;

            // Rumble filter (crossfaded when switched)
            const float hp = ch.hpf.processSample (x);
            x += hm * (hp - x);

            // Valve: only the distortion residual is shaped, through the sub-protecting shelves
            const float shaped = ch.preShelf.processSample (x);
            float r = (float) ch.valve.process (triode, shaped);
            r = ch.postShelf.processSample (r);
            const float rDc = r - ch.dcIn + dcCoeff * ch.dcOut;   // remove DC from the asymmetry
            ch.dcIn = r; ch.dcOut = rDc;

            v[c] = x + rDc;
            sq += v[c] * v[c];
        }

        // Linked compressor with an RMS-style detector
        meanSquare = rmsCoeff * meanSquare + (1.0f - rmsCoeff) * sq * chScale;
        const float levelDb = meanSquare > 1.0e-12f ? 10.0f * std::log10 (meanSquare) + 3.01f : -120.0f;   // +3 dB: sine RMS -> peak

        const float over = levelDb - threshold;
        float target = 0.0f;
        if (knee <= 0.0f)
            target = over > 0.0f ? slope * over : 0.0f;
        else if (2.0f * over > knee)
            target = slope * over;
        else if (2.0f * over > -knee)
            target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

        const float coeff = target < grDb ? attackCoeff : releaseCoeff;
        grDb = coeff * grDb + (1.0f - coeff) * target;
        if (grDb > -1.0e-6f) grDb = 0.0f;

        const float gComp = 1.0f + cm * (std::pow (10.0f, grDb * 0.05f) - 1.0f);
        const float g = gComp * mk * gOut;

        float level = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            float out = v[c] * g;
            out = on >= 1.0f ? out : raw[c] + on * (out - raw[c]);   // POWER off = bypass
            data[c][i] = out;
            level += std::abs (out);
        }
        meterState = meterCoeff * meterState + (1.0f - meterCoeff) * level * chScale;
    }

    if (meanSquare < 1.0e-15f) meanSquare = 0.0f;
    if (meterState < 1.0e-9f)  meterState = 0.0f;
    outLevel.store (meterState, std::memory_order_relaxed);
    grLevel.store ((settings.compOn && ! settings.bypass) ? -grDb : 0.0f, std::memory_order_relaxed);
}
