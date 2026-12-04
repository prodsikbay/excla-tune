// Renders the EXCLA TUNE interface to a PNG after feeding it some audio, for visual review.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out { argc > 1 ? juce::String (argv[1]) : juce::String ("ui.png") };
    const float scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;

    ExclaTuneProcessor proc;
    proc.setPlayConfigDetails (1, 1, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    // a slightly sharp E4 so the dial, meters and keyboard show live values
    juce::AudioBuffer<float> buf (1, 512);
    juce::MidiBuffer midi;
    double ph = 0;
    const double f = 329.63 * std::pow (2.0, 0.18 / 12.0);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (juce::roundToInt (1200 * scale), juce::roundToInt (800 * scale));
    for (int b = 0; b < 120; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            ph += juce::MathConstants<double>::twoPi * f / 48000.0;
            float s = 0; for (int k = 1; k < 25; ++k) s += (float) (std::sin (k * ph) / std::pow (k, 1.2));
            buf.setSample (0, i, 0.22f * s);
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
