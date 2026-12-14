#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
    // Order of the cached raw parameter pointers
    enum { pInput, pOutput, pMakeup, pProgram, pThreshold, pRatio, pKnee, pAttack, pRelease, pComp, pHpf, pMeter, pBypass };
    const char* const ids[] = { ParamIDs::input, ParamIDs::output, ParamIDs::makeup, ParamIDs::program, ParamIDs::threshold,
                                ParamIDs::ratio, ParamIDs::knee, ParamIDs::attack, ParamIDs::release, ParamIDs::compOn,
                                ParamIDs::hpf, ParamIDs::meter, ParamIDs::bypass };

    String dbText (float v, int)
    {
        if (std::abs (v) < 0.05f) return "0.0 dB";
        return (v > 0.0f ? "+" : "") + String (v, 1) + " dB";
    }
}

AudioProcessorValueTreeState::ParameterLayout BassManProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto gain = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText));
    };
    auto choice = [] (const char* id, const char* name, StringArray items, int def)
    {
        return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def);
    };

    StringArray programNames;
    for (const auto& p : BassEngine::getPrograms())
        programNames.add (p.name);
    programNames.add ("Manual");

    NormalisableRange<float> ratioRange (1.5f, 30.0f, 0.1f);
    ratioRange.setSkewForCentre (5.0f);

    layout.add (gain   (ParamIDs::input,     "Input Gain",    -12.0f, 24.0f, 0.0f));
    layout.add (gain   (ParamIDs::output,    "Output Gain",   -24.0f, 15.0f, 0.0f));
    layout.add (gain   (ParamIDs::makeup,    "Gain Make-Up",    0.0f, 20.0f, 0.0f));
    layout.add (choice (ParamIDs::program,   "Program", programNames, 1));
    layout.add (gain   (ParamIDs::threshold, "Threshold",     -40.0f, -5.0f, -20.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::ratio, 1 }, "Ratio", ratioRange, 4.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "1:" + String (v, 1); })));
    layout.add (choice (ParamIDs::knee,      "Knee",    { "Hard", "Soft" }, 1));
    layout.add (choice (ParamIDs::attack,    "Attack",  { "Slow", "Fast" }, 0));
    layout.add (choice (ParamIDs::release,   "Release", { "Slow", "Fast" }, 1));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::compOn, 1 }, "Comp On", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::hpf, 1 },    "HPF On",  false));
    layout.add (choice (ParamIDs::meter,     "Meter",   { "Output", "Gain Reduction" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Bypass",  false));

    return layout;
}

BassManProcessor::BassManProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BASSMAN", createParameterLayout())
{
    for (size_t i = 0; i < raw.size(); ++i)
        raw[i] = apvts.getRawParameterValue (ids[i]);
    bypassParam = apvts.getParameter (ParamIDs::bypass);
}

bool BassManProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = AudioChannelSet::mono(), stereo = AudioChannelSet::stereo();
    // mono -> mono, mono -> stereo (DI bass on a stereo track), stereo -> stereo
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

BassEngine::Settings BassManProcessor::readSettings() const
{
    auto v = [this] (int i) { return raw[(size_t) i]->load(); };
    BassEngine::Settings s;
    s.inputDb     = v (pInput);
    s.outputDb    = v (pOutput);
    s.makeupDb    = v (pMakeup);
    s.program     = roundToInt (v (pProgram));
    s.thresholdDb = v (pThreshold);
    s.ratio       = v (pRatio);
    s.softKnee    = v (pKnee) > 0.5f;
    s.fastAttack  = v (pAttack) > 0.5f;
    s.fastRelease = v (pRelease) > 0.5f;
    s.compOn      = v (pComp) > 0.5f;
    s.hpfOn       = v (pHpf) > 0.5f;
    s.bypass      = v (pBypass) > 0.5f;
    return s;
}

void BassManProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, jmax (1, getTotalNumInputChannels()));
    setLatencySamples (0);
}

void BassManProcessor::reset()
{
    engine.reset();
}

void BassManProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int numIn = jmax (1, getTotalNumInputChannels()), numOut = getTotalNumOutputChannels();

    engine.setSettings (readSettings());
    engine.process (buffer, 0, buffer.getNumSamples(), numIn);

    // Mono bass into a stereo track: same signal on both sides
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, buffer.getNumSamples());
}

void BassManProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BassManProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* BassManProcessor::createEditor()
{
    return new BassManEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BassManProcessor();
}
