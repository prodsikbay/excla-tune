// Renders an EXCLA plugin interface to a PNG after feeding it some audio, for visual review.
// Built once per plugin: UISnapshotTune, UISnapshotEsser (EXCLA_SNAPSHOT_ESSER=1), UISnapshotTwoA (EXCLA_SNAPSHOT_2A=1),
// UISnapshotSevenSix (EXCLA_SNAPSHOT_76=1), UISnapshotMB (EXCLA_SNAPSHOT_MB=1).
#include "PluginProcessor.h"
#include "PluginEditor.h"

#if EXCLA_SNAPSHOT_ESSER
using Processor = ExclaEsserProcessor;
#elif EXCLA_SNAPSHOT_2A
using Processor = ExclaTwoAProcessor;
#elif EXCLA_SNAPSHOT_76
using Processor = ExclaSevenSixProcessor;
#elif EXCLA_SNAPSHOT_MB
using Processor = ExclaMBProcessor;
#else
using Processor = ExclaTuneProcessor;
#endif

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out { argc > 1 ? juce::String (argv[1]) : juce::String ("ui.png") };
    const float scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;

    Processor proc;
    proc.setPlayConfigDetails (1, 1, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buf (1, 512);
    juce::MidiBuffer midi;
    juce::Random rng (11);
    double ph = 0;
   #if EXCLA_SNAPSHOT_ESSER || EXCLA_SNAPSHOT_2A || EXCLA_SNAPSHOT_76 || EXCLA_SNAPSHOT_MB
    const double f = 220.0;      // a sung note (with a loud "s" on top for ESSER), so the meters and gain reduction are live
   #else
    const double f = 329.63 * std::pow (2.0, 0.18 / 12.0); // a slightly sharp E4 for the tuner dial
   #endif
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
   #if EXCLA_SNAPSHOT_2A
    ed->setSize (juce::roundToInt (2048 * 0.55f * scale), juce::roundToInt (768 * 0.55f * scale));
   #elif EXCLA_SNAPSHOT_76
    ed->setSize (juce::roundToInt (2172 * 0.52f * scale), juce::roundToInt (724 * 0.52f * scale));
   #elif EXCLA_SNAPSHOT_MB
    ed->setSize (juce::roundToInt (1536 * 0.62f * scale), juce::roundToInt (1024 * 0.62f * scale));
    if (auto* t = proc.apvts.getParameter ("b3_thresh")) t->setValueNotifyingHost (t->convertTo0to1 (-8.0f)); // as in the design
   #else
    ed->setSize (juce::roundToInt (1200 * scale), juce::roundToInt (800 * scale));
   #endif
    float hp1 = 0, hp2 = 0, prevIn = 0;
    for (int b = 0; b < 120; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            ph += juce::MathConstants<double>::twoPi * f / 48000.0;
            float s = 0; for (int k = 1; k < 25; ++k) s += (float) (std::sin (k * ph) / std::pow (k, 1.2));
            float v = 0.22f * s;
           #if EXCLA_SNAPSHOT_ESSER
            // crude high-passed noise burst for the "s"
            const float n = rng.nextFloat() * 2.0f - 1.0f;
            hp1 = 0.55f * (hp1 + n - prevIn); prevIn = n; hp2 = 0.6f * hp2 + 0.4f * hp1;
            v = 0.12f * s + 0.35f * (hp1 - hp2);
           #elif EXCLA_SNAPSHOT_2A || EXCLA_SNAPSHOT_76 || EXCLA_SNAPSHOT_MB
            juce::ignoreUnused (rng, hp1, hp2, prevIn);
            v = 0.35f * s;
           #else
            juce::ignoreUnused (rng, hp1, hp2, prevIn);
           #endif
            buf.setSample (0, i, v);
        }
        proc.processBlock (buf, midi);
        if (b % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat png;
    const bool ok = png.writeImageToStream (img, os);
    std::cout << (ok ? "wrote " : "failed ") << out.getFullPathName() << " " << img.getWidth() << "x" << img.getHeight() << std::endl;
    ed.reset();
    return ok ? 0 : 1;
}
