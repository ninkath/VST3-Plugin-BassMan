#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "Adaa.h"

/*  BASS MAN signal path. Zero latency (no oversampling, no lookahead), so it can be
    used while recording bass through it.

    input gain -> rumble filter (optional) -> valve stage -> compressor -> make-up -> output

    Valve: asymmetric triode curve with ADAA. The lowest octave is shelved down before the
    valve and back up after it, so the sub stays solid while the low-mids get the grit.

    Compressor: stereo-linked, RMS-style detector, soft or hard knee. Settings come from a
    bass program, or from the THRESHOLD/RATIO/KNEE/ATTACK/RELEASE controls in MANUAL.
*/
class BassEngine
{
public:
    struct Program
    {
        const char* name;
        float thresholdDb, ratio, kneeDb, attackMs, releaseMs;
        float makeupDb;   // built-in make-up, so programs sit at about the same level
    };

    static constexpr int numPrograms = 8;          // plus MANUAL as the last position
    static constexpr int manualProgram = numPrograms;
    static const std::array<Program, numPrograms>& getPrograms();

    struct Settings
    {
        float inputDb = 0.0f, makeupDb = 0.0f, outputDb = 0.0f;
        int   program = 1;                         // 0..7 programs, 8 = manual
        float thresholdDb = -20.0f, ratio = 4.0f;  // manual
        bool  softKnee = true, fastAttack = false, fastRelease = true;
        bool  compOn = true, hpfOn = false, bypass = false;
    };

    // Manual switch values
    static constexpr float fastAttackMs = 2.0f,   slowAttackMs = 20.0f;
    static constexpr float fastReleaseMs = 100.0f, slowReleaseMs = 600.0f;
    static constexpr float softKneeDb = 10.0f,    hpfHz = 35.0f;

    void prepare (double sampleRate, int numChannels);
    void reset();
    void setSettings (const Settings&);
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, int numChannels);

    /** Rectified average of the output (linear, channel average) and gain reduction in dB. */
    float getOutputLevel() const noexcept       { return outLevel.load (std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept   { return grLevel.load (std::memory_order_relaxed); }

private:
    struct Channel
    {
        juce::dsp::IIR::Filter<float> hpf, preShelf, postShelf;
        adaa::ResidualADAA<adaa::Triode> valve;
        float dcIn = 0.0f, dcOut = 0.0f;
    };

    void updateCompressor();

    double fs = 44100.0;
    int channels = 2;
    std::array<Channel, 2> chans;
    Settings settings;
    adaa::Triode triode;

    // Compressor state
    float threshold = -20.0f, slope = -0.75f, knee = 10.0f;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, rmsCoeff = 0.0f;
    float meanSquare = 0.0f, grDb = 0.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, makeup { 1.0f }, outGain { 1.0f };
    juce::SmoothedValue<float> compMix { 1.0f }, hpfMix { 0.0f }, active { 1.0f };

    float dcCoeff = 0.0f, meterCoeff = 0.0f, meterState = 0.0f;
    std::atomic<float> outLevel { 0.0f }, grLevel { 0.0f };
};
