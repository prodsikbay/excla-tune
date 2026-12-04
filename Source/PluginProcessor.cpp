#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
const juce::StringArray& ScaleInfo::names()
{
    static const juce::StringArray n { "Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Melodic Minor",
                                       "Major Pentatonic", "Minor Pentatonic", "Blues", "Dorian", "Phrygian",
                                       "Lydian", "Mixolydian", "Locrian", "User" };
    return n;
}

int ScaleInfo::userIndex() { return names().size() - 1; }

uint16_t ScaleInfo::mask (int s)
{
    auto m = [] (std::initializer_list<int> pcs) { uint16_t r = 0; for (int p : pcs) r = (uint16_t) (r | (1u << p)); return r; };
    switch (s)
    {
        case 1:  return m ({ 0, 2, 4, 5, 7, 9, 11 });
        case 2:  return m ({ 0, 2, 3, 5, 7, 8, 10 });
        case 3:  return m ({ 0, 2, 3, 5, 7, 8, 11 });
        case 4:  return m ({ 0, 2, 3, 5, 7, 9, 11 });
        case 5:  return m ({ 0, 2, 4, 7, 9 });
        case 6:  return m ({ 0, 3, 5, 7, 10 });
        case 7:  return m ({ 0, 3, 5, 6, 7, 10 });
        case 8:  return m ({ 0, 2, 3, 5, 7, 9, 10 });
        case 9:  return m ({ 0, 1, 3, 5, 7, 8, 10 });
        case 10: return m ({ 0, 2, 4, 6, 7, 9, 11 });
        case 11: return m ({ 0, 2, 4, 5, 7, 9, 10 });
        case 12: return m ({ 0, 1, 3, 5, 6, 8, 10 });
        default: return 0x0FFF;
    }
}

const juce::StringArray& ScaleInfo::voiceNames()
{
    static const juce::StringArray n { "Bass", "Baritone", "Tenor", "Alto", "Mezzo Soprano", "Soprano", "Generic" };
    return n;
}

std::pair<float, float> ScaleInfo::voiceRange (int v)
{
    switch (v)
    {
        case 0:  return { 60.0f, 400.0f };
        case 1:  return { 75.0f, 500.0f };
        case 2:  return { 95.0f, 650.0f };
        case 3:  return { 130.0f, 900.0f };
        case 4:  return { 150.0f, 1000.0f };
        case 5:  return { 180.0f, 1200.0f };
        default: return { 60.0f, 1100.0f };
    }
}

const juce::StringArray& ScaleInfo::letterNames()
{
    static const juce::StringArray n { "A", "B", "C", "D", "E", "F", "G" };
    return n;
}

int ScaleInfo::letterPitchClass (int l)
{
    static const int pcs[7] = { 9, 11, 0, 2, 4, 5, 7 };
    return pcs[juce::jlimit (0, 6, l)];
}

juce::String ScaleInfo::noteName (int n)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (n < 0 || n > 127) return "-";
    return juce::String (names[n % 12]) + juce::String (n / 12 - 1);
}

//==============================================================================
static juce::NormalisableRange<float> logRange (float lo, float hi, float step)
{
    return { lo, hi,
             [] (float s, float e, float v) { return s * std::pow (e / s, v); },
             [] (float s, float e, float x) { return std::log (x / s) / std::log (e / s); },
             [step] (float s, float e, float x) { return juce::jlimit (s, e, std::round (x / step) * step); } };
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaTuneProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto msText = [] (float v, int) { return v < 10.0f ? String (v, 1) : String (v, 1); };
    auto offOr = [] (const String& unit) { return [unit] (float v, int) { return v < 0.5f ? String ("Off") : String (roundToInt (v)) + " " + unit; }; };
    auto pct = [] (float v, int) { return String (roundToInt (v)) + "%"; };

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::speed, 1 }, "Speed", logRange (0.1f, 800.0f, 0.1f), 15.0f,
                                                        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::transition, 1 }, "Note Transition", logRange (0.1f, 800.0f, 0.1f), 120.0f,
                                                        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tolCents, 1 }, "Tolerance Cents", NormalisableRange<float> (0.0f, 40.0f, 1.0f), 0.0f,
                                                        AudioParameterFloatAttributes().withStringFromValueFunction (offOr ("c"))));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tolTime, 1 }, "Tolerance Time", NormalisableRange<float> (0.0f, 300.0f, 1.0f), 0.0f,
                                                        AudioParameterFloatAttributes().withStringFromValueFunction (offOr ("ms"))));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::correction, 1 }, "Correction Amount", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::vibrato, 1 }, "Vibrato", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::vibratoDepth, 1 }, "Vibrato Depth", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f,
                                                        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::formant, 1 }, "Formant Preserve", true));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::formantAmount, 1 }, "Formant Amount", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                                                        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::voice, 1 }, "Voice Type", ScaleInfo::voiceNames(), 6));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::refHz, 1 }, "Reference", NormalisableRange<float> (415.3f, 466.16f, 0.01f), 440.0f,
                                                        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::rootLetter, 1 }, "Key", ScaleInfo::letterNames(), 2));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::rootAccidental, 1 }, "Key Accidental", StringArray { "Flat", "Natural", "Sharp" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::scale, 1 }, "Scale", ScaleInfo::names(), 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::groupOctaves, 1 }, "Group Octaves", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::targetPitch, 1 }, "MIDI Target Pitch", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::refTone, 1 }, "Reference Tone", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::receive, 1 }, "Receive Scale", false));
    return { p.begin(), p.end() };
}

//==============================================================================
namespace
{
    struct SharedScale
    {
        std::mutex lock;
        uint32_t version = 0;
        std::array<uint8_t, 128> notes {};
        int letter = 2, accidental = 1;
    };
    SharedScale& sharedScale() { static SharedScale s; return s; }
}

ExclaTuneProcessor::ExclaTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EXCLA_TUNE", createLayout())
{
    pSpeed = apvts.getRawParameterValue (ParamIDs::speed);
    pTransition = apvts.getRawParameterValue (ParamIDs::transition);
    pTolCents = apvts.getRawParameterValue (ParamIDs::tolCents);
    pTolTime = apvts.getRawParameterValue (ParamIDs::tolTime);
    pCorrection = apvts.getRawParameterValue (ParamIDs::correction);
    pVibrato = apvts.getRawParameterValue (ParamIDs::vibrato);
    pVibratoDepth = apvts.getRawParameterValue (ParamIDs::vibratoDepth);
    pFormant = apvts.getRawParameterValue (ParamIDs::formant);
    pFormantAmount = apvts.getRawParameterValue (ParamIDs::formantAmount);
    pVoice = apvts.getRawParameterValue (ParamIDs::voice);
    pRefHz = apvts.getRawParameterValue (ParamIDs::refHz);
    pTargetPitch = apvts.getRawParameterValue (ParamIDs::targetPitch);
    pRefTone = apvts.getRawParameterValue (ParamIDs::refTone);
    pReceive = apvts.getRawParameterValue (ParamIDs::receive);

    for (auto* id : { ParamIDs::scale, ParamIDs::rootLetter, ParamIDs::rootAccidental })
        apvts.addParameterListener (id, this);

    for (auto& n : notes) n.store ((uint8_t) excla::NoteStatus::Legal);
    heldNotes.reserve (128);
    lastSeenShareVersion = sharedScale().version;
    startTimerHz (4);
}

ExclaTuneProcessor::~ExclaTuneProcessor()
{
    stopTimer();
    for (auto* id : { ParamIDs::scale, ParamIDs::rootLetter, ParamIDs::rootAccidental })
        apvts.removeParameterListener (id, this);
}

bool ExclaTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void ExclaTuneProcessor::prepareToPlay (double sampleRate, int)
{
    const int ch = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.prepare (sampleRate, ch);
    toneSr = sampleRate;
    tonePhase = toneEnv = 0.0;
    heldNotes.clear();
    setLatencySamples (excla::TuneEngine::reportedLatencySamples());
}

void ExclaTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = juce::jlimit (1, 2, juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels()));
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    // ---- MIDI: held notes for target pitch and reference tone
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), m.getNoteNumber()), heldNotes.end());
            if (heldNotes.size() < 127) heldNotes.push_back (m.getNoteNumber());
            meters.midiCounter.fetch_add (1);
        }
        else if (m.isNoteOff())
            heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), m.getNoteNumber()), heldNotes.end());
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            heldNotes.clear();
    }
    const int held = heldNotes.empty() ? -1 : heldNotes.back();
    meters.heldNote.store (held);

    // ---- settings for this block
    settings.speedMs = pSpeed->load();
    settings.noteTransitionMs = pTransition->load();
    settings.toleranceCents = pTolCents->load();
    settings.toleranceTimeMs = pTolTime->load();
    settings.correction = pCorrection->load() * 0.01f;
    settings.vibratoOn = pVibrato->load() > 0.5f;
    settings.vibratoDepth = pVibratoDepth->load() * 0.01f;
    settings.formantOn = pFormant->load() > 0.5f;
    settings.formantAmount = pFormantAmount->load() * 0.01f;
    settings.referenceHz = pRefHz->load();
    const auto range = ScaleInfo::voiceRange ((int) pVoice->load());
    settings.minHz = range.first;
    settings.maxHz = range.second;
    settings.midiTargetNote = (pTargetPitch->load() > 0.5f && held >= 0) ? held : -1;
    for (size_t i = 0; i < 128; ++i) settings.notes[i] = (excla::NoteStatus) notes[i].load (std::memory_order_relaxed);
    engine.setSettings (settings);

    float inPeak = 0.0f;
    for (int c = 0; c < ch; ++c) inPeak = juce::jmax (inPeak, buffer.getMagnitude (c, 0, n));

    engine.process (buffer.getArrayOfWritePointers(), n);

    // ---- reference tone: a soft sine at the held MIDI note
    const bool toneOn = pRefTone->load() > 0.5f && held >= 0;
    if (toneOn || toneEnv > 1.0e-4)
    {
        const double f = settings.referenceHz * std::pow (2.0, ((held >= 0 ? held : 69) - 69) / 12.0);
        const double inc = juce::MathConstants<double>::twoPi * f / toneSr;
        const double target = toneOn ? 0.18 : 0.0, k = 1.0 - std::exp (-1.0 / (0.008 * toneSr));
        for (int i = 0; i < n; ++i)
        {
            toneEnv += (target - toneEnv) * k;
            const float s = (float) (std::sin (tonePhase) * toneEnv);
            tonePhase += inc;
            if (tonePhase > juce::MathConstants<double>::twoPi) tonePhase -= juce::MathConstants<double>::twoPi;
            for (int c = 0; c < ch; ++c) buffer.addSample (c, i, s);
        }
    }

    float outPeak = 0.0f;
    for (int c = 0; c < ch; ++c) outPeak = juce::jmax (outPeak, buffer.getMagnitude (c, 0, n));

    // ---- meters
    meters.inLevel.store (juce::jmax (meters.inLevel.load(), inPeak));   // the interface reads and clears these
    meters.outLevel.store (juce::jmax (meters.outLevel.load(), outPeak));
    const auto& m = engine.getMeters();
    meters.voiced.store (m.voiced);
    meters.detected.store (m.detectedMidi);
    meters.target.store (m.targetNote);
    meters.bypassed.store (m.bypassed);
    meters.inCents.store (m.inputCents);
    meters.outCents.store (m.outputCents);
}

//==============================================================================
int ExclaTuneProcessor::currentRootPitchClass() const
{
    const int letter = (int) apvts.getRawParameterValue (ParamIDs::rootLetter)->load();
    const int acc = (int) apvts.getRawParameterValue (ParamIDs::rootAccidental)->load() - 1;
    return (ScaleInfo::letterPitchClass (letter) + acc + 12) % 12;
}

void ExclaTuneProcessor::applyScalePattern()
{
    const int s = (int) apvts.getRawParameterValue (ParamIDs::scale)->load();
    if (s == ScaleInfo::userIndex()) return;
    lastBaseScale = s;
    const uint16_t mask = ScaleInfo::mask (s);
    const int root = currentRootPitchClass();
    for (int nn = 0; nn < 128; ++nn)
    {
        const int rel = ((nn % 12) - root + 12) % 12;
        notes[(size_t) nn].store ((uint8_t) ((mask >> rel) & 1 ? excla::NoteStatus::Legal : excla::NoteStatus::Illegal));
    }
}

void ExclaTuneProcessor::parameterChanged (const juce::String&, float)
{
    if (! suppressScaleListener.load()) applyScalePattern();
}

void ExclaTuneProcessor::setParam (const char* id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

void ExclaTuneProcessor::editNote (int note, bool bypassClick)
{
    note = juce::jlimit (0, 127, note);
    const auto cur = (excla::NoteStatus) notes[(size_t) note].load();
    excla::NoteStatus next;
    if (bypassClick) next = cur == excla::NoteStatus::Bypass ? excla::NoteStatus::Legal : excla::NoteStatus::Bypass;
    else next = cur == excla::NoteStatus::Legal ? excla::NoteStatus::Illegal : excla::NoteStatus::Legal;

    const bool group = apvts.getRawParameterValue (ParamIDs::groupOctaves)->load() > 0.5f;
    for (int k = 0; k < 128; ++k)
        if (k == note || (group && k % 12 == note % 12))
            notes[(size_t) k].store ((uint8_t) next);

    suppressScaleListener = true;
    setParam (ParamIDs::scale, (float) ScaleInfo::userIndex());
    suppressScaleListener = false;
}

void ExclaTuneProcessor::resetScale()
{
    const int s = (int) apvts.getRawParameterValue (ParamIDs::scale)->load();
    if (s == ScaleInfo::userIndex()) setParam (ParamIDs::scale, (float) lastBaseScale);
    applyScalePattern();
}

void ExclaTuneProcessor::sendScaleToAll()
{
    auto& sh = sharedScale();
    std::lock_guard<std::mutex> lk (sh.lock);
    for (size_t i = 0; i < 128; ++i) sh.notes[i] = notes[i].load();
    sh.letter = (int) apvts.getRawParameterValue (ParamIDs::rootLetter)->load();
    sh.accidental = (int) apvts.getRawParameterValue (ParamIDs::rootAccidental)->load();
    ++sh.version;
    lastSeenShareVersion = sh.version;
}

void ExclaTuneProcessor::timerCallback()
{
    if (pReceive->load() < 0.5f) return;
    auto& sh = sharedScale();
    std::array<uint8_t, 128> incoming {};
    int letter = 2, acc = 1;
    {
        std::lock_guard<std::mutex> lk (sh.lock);
        if (sh.version == lastSeenShareVersion) return;
        lastSeenShareVersion = sh.version;
        incoming = sh.notes; letter = sh.letter; acc = sh.accidental;
    }
    suppressScaleListener = true;
    setParam (ParamIDs::rootLetter, (float) letter);
    setParam (ParamIDs::rootAccidental, (float) acc);
    setParam (ParamIDs::scale, (float) ScaleInfo::userIndex());
    suppressScaleListener = false;
    for (size_t i = 0; i < 128; ++i) notes[i].store (incoming[i]);
}

const juce::StringArray& ExclaTuneProcessor::presetNames()
{
    static const juce::StringArray n { "Default", "Hard Tune (robotic)", "Tight Modern", "Natural", "Subtle Polish" };
    return n;
}

void ExclaTuneProcessor::applyPreset (int index)
{
    struct P { float speed, trans, tolC, tolT, corr; bool vib; float vibD; };
    static const P presets[] = {
        { 15.0f, 120.0f, 0.0f, 0.0f, 100.0f, false, 100.0f },
        { 0.1f, 0.1f, 0.0f, 0.0f, 100.0f, false, 100.0f },
        { 5.0f, 40.0f, 0.0f, 0.0f, 100.0f, false, 100.0f },
        { 60.0f, 300.0f, 10.0f, 60.0f, 100.0f, true, 100.0f },
        { 120.0f, 400.0f, 15.0f, 120.0f, 70.0f, true, 100.0f },
    };
    const auto& p = presets[juce::jlimit (0, (int) std::size (presets) - 1, index)];
    setParam (ParamIDs::speed, p.speed);
    setParam (ParamIDs::transition, p.trans);
    setParam (ParamIDs::tolCents, p.tolC);
    setParam (ParamIDs::tolTime, p.tolT);
    setParam (ParamIDs::correction, p.corr);
    setParam (ParamIDs::vibrato, p.vib ? 1.0f : 0.0f);
    setParam (ParamIDs::vibratoDepth, p.vibD);
}

//==============================================================================
juce::String ExclaTuneProcessor::notesToString() const
{
    juce::String s;
    s.preallocateBytes (130);
    for (const auto& n : notes) s << juce::String ((int) n.load());
    return s;
}

void ExclaTuneProcessor::notesFromString (const juce::String& s)
{
    if (s.length() != 128) return;
    for (int i = 0; i < 128; ++i)
        notes[(size_t) i].store ((uint8_t) juce::jlimit (0, 2, (int) s[i] - '0'));
}

void ExclaTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("notes", notesToString(), nullptr);
    state.setProperty ("lastBaseScale", lastBaseScale, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ExclaTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! xml->hasTagName (apvts.state.getType())) return;
        auto tree = juce::ValueTree::fromXml (*xml);
        apvts.replaceState (tree);
        lastBaseScale = juce::jlimit (0, ScaleInfo::userIndex() - 1, (int) tree.getProperty ("lastBaseScale", 0));
        uiScale = juce::jlimit (0.6f, 1.5f, (float) (double) tree.getProperty ("uiScale", 0.85));
        applyScalePattern();
        notesFromString (tree.getProperty ("notes").toString());
    }
}

juce::AudioProcessorEditor* ExclaTuneProcessor::createEditor() { return new ExclaTuneEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaTuneProcessor(); }
