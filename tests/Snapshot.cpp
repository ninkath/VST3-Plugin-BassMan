// Renders the BASS MAN editor to a PNG. usage: BassMan_Snapshot out.png [program 0..8] [meter 0/1] [power 1/0]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outFile (argc > 1 ? argv[1] : "bassman.png");

    BassManProcessor proc;
    proc.setPlayConfigDetails (1, 2, 48000.0, 512);
    auto set = [&proc] (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("program", argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f);
    set ("meter",   argc > 3 ? juce::String (argv[3]).getFloatValue() : 0.0f);
    set ("bypass",  argc > 4 && juce::String (argv[4]) == "0" ? 1.0f : 0.0f);
    proc.prepareToPlay (48000.0, 512);

    // A sustained A1 note at about -12 dBFS peak
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 150; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const double t = (b * 512 + i) / 48000.0;
            const float v = 0.22f * (float) (std::sin (6.2831853 * 55.0 * t) + 0.4 * std::sin (6.2831853 * 110.0 * t));
            buf.setSample (0, i, v); buf.setSample (1, i, 0.0f);
        }
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (BassPanel::designWidth, BassPanel::designHeight);
    for (int i = 0; i < 90; ++i)
        if (auto* panel = dynamic_cast<BassPanel*> (ed->getChildComponent (0)))
            panel->tick (1.0f / 60.0f);

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    outFile.deleteFile();
    juce::FileOutputStream os (outFile);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s, latency %d, GR %.1f dB, out L=R? %s\n", outFile.getFullPathName().toRawUTF8(), proc.getLatencySamples(),
                 proc.getEngine().getGainReductionDb(), buf.getSample (0, 100) == buf.getSample (1, 100) ? "yes" : "no");
    return 0;
}
