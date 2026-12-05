// Loads the built EXCLA TUNE VST3 like a DAW would and stress-tests it:
// buses, sample rates, block sizes, automation, MIDI, state save/restore, editor creation.
#include <JuceHeader.h>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::cout << "usage: HostCheck path/to/plugin.vst3 [input.wav]" << std::endl; return 2; }
    const juce::File pluginFile { juce::String (argv[1]) };

    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> types;
    fmt.findAllTypesForFile (types, pluginFile.getFullPathName());
    check (! types.isEmpty(), "plugin found in " + pluginFile.getFileName());
    if (types.isEmpty()) return 1;
    const auto& d = *types[0];
    std::cout << "  name=" << d.name << " vendor=" << d.manufacturerName << " category=" << d.category
              << " version=" << d.version << " isInstrument=" << (int) d.isInstrument << std::endl;

    // test audio: optional file, else a synthetic voice-like tone
    juce::AudioBuffer<float> source;
    if (argc > 2)
    {
        juce::AudioFormatManager afm; afm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (afm.createReaderFor (juce::File (juce::String (argv[2]))));
        if (r != nullptr)
        {
            const int len = (int) juce::jmin<juce::int64> (r->lengthInSamples, 48000 * 12);
            source.setSize (1, len); r->read (&source, 0, len, 0, true, false);
        }
    }
    if (source.getNumSamples() == 0)
    {
        source.setSize (1, 48000 * 6);
        double ph = 0;
        for (int i = 0; i < source.getNumSamples(); ++i)
        {
            const double f = 220.0 * std::pow (2.0, (0.3 * std::sin (i * 2e-4)) / 12.0);
            ph += juce::MathConstants<double>::twoPi * f / 48000.0;
            float s = 0; for (int k = 1; k < 20; ++k) s += (float) (std::sin (k * ph) / std::pow (k, 1.2));
            source.setSample (0, i, 0.25f * s);
        }
    }

    juce::Random rng (42);
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        juce::String err;
        auto inst = fmt.createInstanceFromDescription (d, sr, 512, err);
        check (inst != nullptr, "instance at " + juce::String (sr) + " Hz " + err);
        if (inst == nullptr) continue;

        for (auto set : { juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
        {
            juce::AudioProcessor::BusesLayout layout;
            layout.inputBuses.add (set); layout.outputBuses.add (set);
            // extra buses (a sidechain) stay off, as a host leaves them until something is routed there
            while (layout.inputBuses.size() < inst->getBusCount (true)) layout.inputBuses.add (juce::AudioChannelSet::disabled());
            while (layout.outputBuses.size() < inst->getBusCount (false)) layout.outputBuses.add (juce::AudioChannelSet::disabled());
            inst->releaseResources();
            const bool ok = inst->setBusesLayout (layout);
            check (ok, "layout " + set.getDescription() + " supported");
            if (! ok) continue;

            for (int block : { 32, 333, 512, 2048 })
            {
                inst->releaseResources();
                inst->setRateAndBufferSizeDetails (sr, block);
                inst->prepareToPlay (sr, block);
                const int ch = set.size();
                juce::AudioBuffer<float> buf (ch, block);
                juce::MidiBuffer midi;
                bool finite = true; float peak = 0.0f;
                const bool automate = block == 333;
                auto& params = inst->getParameters();
                for (int pos = 0; pos + block <= source.getNumSamples(); pos += block)
                {
                    for (int c = 0; c < ch; ++c) buf.copyFrom (c, 0, source, 0, pos, block);
                    midi.clear();
                    if (pos == block * 10) midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
                    if (pos == block * 200) midi.addEvent (juce::MidiMessage::noteOff (1, 64), 0);
                    if (automate)
                        for (auto* p : params)
                            if (! p->getName (64).startsWith ("MIDI CC") && rng.nextInt (8) == 0) p->setValue (rng.nextFloat());
                    inst->processBlock (buf, midi);
                    for (int c = 0; c < ch; ++c)
                    {
                        const float* r = buf.getReadPointer (c);
                        for (int i = 0; i < block; ++i) { finite &= std::isfinite (r[i]); peak = juce::jmax (peak, std::abs (r[i])); }
                    }
                }
                // the ceiling only catches blow-ups: random automation can legitimately ask for lots of gain (an EQ with every
                // band boosted), so after it the parameters go back to their defaults and the plugin must come back to normal
                juce::String note;
                bool recovered = false;
                if (automate)
                {
                    for (auto* p : params) if (! p->getName (64).startsWith ("MIDI CC")) p->setValue (p->getDefaultValue());
                    float after = 0.0f; bool afterFinite = true;
                    const int n = source.getNumSamples();
                    for (int pos = 0; pos + block <= n; pos += block)
                    {
                        for (int c = 0; c < ch; ++c) buf.copyFrom (c, 0, source, 0, pos, block);
                        midi.clear();
                        inst->processBlock (buf, midi);
                        for (int c = 0; c < ch; ++c)
                        {
                            const float* r = buf.getReadPointer (c);
                            for (int i = 0; i < block; ++i)
                            {
                                afterFinite &= std::isfinite (r[i]);
                                if (pos > n / 2) after = juce::jmax (after, std::abs (r[i]));
                            }
                        }
                    }
                    recovered = afterFinite && after < 64.0f;
                    if (peak >= 64.0f) note = ", back to " + juce::String (after, 3) + " at the defaults";
                }
                check (finite && (peak < 64.0f || recovered), juce::String (sr) + " Hz " + set.getDescription() + " block " + juce::String (block)
                                                  + (automate ? " +automation" : "") + " finite, peak " + juce::String (peak, 3) + note);
            }
        }

        // a sidechain, when there is one: switched on and fed
        if (inst->getBusCount (true) > 1)
        {
            juce::AudioProcessor::BusesLayout layout;
            layout.inputBuses.add (juce::AudioChannelSet::stereo()); layout.inputBuses.add (juce::AudioChannelSet::stereo());
            layout.outputBuses.add (juce::AudioChannelSet::stereo());
            inst->releaseResources();
            const bool ok = inst->setBusesLayout (layout);
            check (ok, "sidechain (stereo) accepted");
            if (ok)
            {
                inst->setRateAndBufferSizeDetails (sr, 512);
                inst->prepareToPlay (sr, 512);
                juce::AudioBuffer<float> buf (4, 512);
                juce::MidiBuffer midi;
                bool finite = true; float peak = 0.0f;
                for (int pos = 0; pos + 512 <= source.getNumSamples(); pos += 512)
                {
                    for (int c = 0; c < 4; ++c) buf.copyFrom (c, 0, source, 0, pos, 512);
                    inst->processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c)
                    {
                        const float* r = buf.getReadPointer (c);
                        for (int i = 0; i < 512; ++i) { finite &= std::isfinite (r[i]); peak = juce::jmax (peak, std::abs (r[i])); }
                    }
                }
                check (finite && peak < 64.0f, juce::String (sr) + " Hz with the sidechain on: finite, peak " + juce::String (peak, 3));
            }
            juce::AudioProcessor::BusesLayout plain;
            plain.inputBuses.add (juce::AudioChannelSet::stereo()); plain.inputBuses.add (juce::AudioChannelSet::disabled());
            plain.outputBuses.add (juce::AudioChannelSet::stereo());
            inst->releaseResources();
            inst->setBusesLayout (plain);
        }

        // state round trip: save, scramble, restore, save again and compare
        auto& params = inst->getParameters();
        int ours = 0;
        for (auto* p : params) if (! p->getName (64).startsWith ("MIDI CC")) { p->setValue (rng.nextFloat()); ++ours; }
        juce::MemoryBlock state; inst->getStateInformation (state);
        juce::StringArray before; for (auto* p : params) if (! p->getName (64).startsWith ("MIDI CC")) before.add (p->getName (64) + "=" + p->getCurrentValueAsText());
        for (auto* p : params) if (! p->getName (64).startsWith ("MIDI CC")) p->setValue (rng.nextFloat());
        inst->setStateInformation (state.getData(), (int) state.getSize());
        juce::StringArray after; for (auto* p : params) if (! p->getName (64).startsWith ("MIDI CC")) after.add (p->getName (64) + "=" + p->getCurrentValueAsText());
        juce::MemoryBlock state2; inst->getStateInformation (state2);
        check (before == after && state == state2, "state save/restore round trip (" + juce::String (ours) + " parameters, " + juce::String ((int) state.getSize()) + " bytes)");
        if (before != after) for (int i = 0; i < before.size(); ++i) if (before[i] != after[i]) std::cout << "     " << before[i] << " -> " << after[i] << std::endl;
        check (inst->getLatencySamples() >= 0, "latency reported: " + juce::String (inst->getLatencySamples()) + " samples");
        std::cout << "  info  accepts MIDI: " << (inst->acceptsMidi() ? "yes" : "no") << std::endl;

        if (sr == 48000.0)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorAndMakeActive());
            check (ed != nullptr && ed->getWidth() > 300, "editor opens (" + (ed ? juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) : juce::String ("none")) + ")");
            std::cout << "  ...closing editor" << std::endl;
            ed.reset();
        }
        std::cout << "  ...releasing instance" << std::endl;
        inst.reset();
        std::cout << "  PASS  instance released" << std::endl;
    }
    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : juce::String (failures) + " CHECK(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
