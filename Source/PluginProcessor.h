#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/BassEngine.h"

namespace ParamIDs
{
    inline constexpr const char* input     = "input";
    inline constexpr const char* output    = "output";
    inline constexpr const char* makeup    = "makeup";
    inline constexpr const char* program   = "program";
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* ratio     = "ratio";
    inline constexpr const char* knee      = "knee";      // 0 = hard, 1 = soft
    inline constexpr const char* attack    = "attack";    // 0 = slow, 1 = fast
    inline constexpr const char* release   = "release";   // 0 = slow, 1 = fast
    inline constexpr const char* compOn    = "comp";
    inline constexpr const char* hpf       = "hpf";
    inline constexpr const char* meter     = "meter";     // 0 = output, 1 = gain reduction
    inline constexpr const char* bypass    = "bypass";
}

class BassManProcessor final : public juce::AudioProcessor
{
public:
    BassManProcessor();
    ~BassManProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    // POWER switch = plugin bypass, kept in sync with the host's bypass button
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BASS MAN"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    const BassEngine& getEngine() const noexcept { return engine; }

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorEditor* createEditor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    BassEngine::Settings readSettings() const;

    BassEngine engine;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    std::array<std::atomic<float>*, 13> raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassManProcessor)
};
