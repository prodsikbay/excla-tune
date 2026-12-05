// EXCLA AUDIO processor base: parameter tree, plugin presets, saved state, bus layouts, bypass and meter feeds,
// shared by the newer EXCLA plugins.
#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace excla
{
//==============================================================================
// value <-> text helpers for parameters
namespace fmt
{
    inline juce::String db (float v, int = 0) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; }
    inline float dbIn (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getFloatValue(); }
    inline juce::String hz (float f, int = 0)
    {
        if (f < 1000.0f) return juce::String (juce::roundToInt (f)) + " Hz";
        if (f < 10000.0f) return juce::String (f / 1000.0f, 2) + " kHz";
        return juce::String (f / 1000.0f, 1) + " kHz";
    }
    inline float hzIn (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        const float v = s.retainCharacters ("0123456789.").getFloatValue();
        return s.containsChar ('k') ? v * 1000.0f : v;
    }
    inline juce::String ms (float v, int = 0)
    {
        if (v < 100.0f) return juce::String (v, 1) + " ms";
        if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " ms";
        return juce::String (v / 1000.0f, 2) + " s";
    }
    inline float msIn (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        const float v = s.retainCharacters ("0123456789.").getFloatValue();
        return s.endsWith ("s") && ! s.endsWith ("ms") ? v * 1000.0f : v;
    }
    inline juce::String pct (float v, int = 0) { return juce::String (juce::roundToInt (v)) + " %"; }
    inline float pctIn (const juce::String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); }
    inline juce::String num (float v, int decimals) { return juce::String (v, decimals); }

    // logarithmic range; values snap to a grid so saved settings restore exactly
    inline juce::NormalisableRange<float> logRange (float lo, float hi, float grid)
    {
        return { lo, hi,
                 [] (float s, float e, float p) { return s * std::pow (e / s, p); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [grid] (float s, float e, float v) { return juce::jlimit (s, e, std::round (v / grid) * grid); } };
    }

    // piecewise range through (proportion, value) points, interpolated logarithmically or linearly; values may fall
    // as the proportion rises. Values snap to a grid so saved settings restore exactly.
    inline juce::NormalisableRange<float> pieceRange (std::vector<std::pair<float, float>> pts, bool logInterp, float grid)
    {
        float lo = pts.front().second, hi = lo;
        for (auto& p : pts) { lo = juce::jmin (lo, p.second); hi = juce::jmax (hi, p.second); }
        auto shared = std::make_shared<std::vector<std::pair<float, float>>> (std::move (pts));
        auto lerp = [logInterp] (float a, float b, float t)
        {
            return logInterp && a > 0.0f && b > 0.0f ? a * std::pow (b / a, t) : a + (b - a) * t;
        };
        auto unlerp = [logInterp] (float a, float b, float v)
        {
            if (std::abs (b - a) < 1.0e-12f) return 0.0f;
            return logInterp && a > 0.0f && b > 0.0f && v > 0.0f ? std::log (v / a) / std::log (b / a) : (v - a) / (b - a);
        };
        return { lo, hi,
                 [shared, lerp] (float, float, float p)
                 {
                     const auto& q = *shared;
                     p = juce::jlimit (0.0f, 1.0f, p);
                     for (size_t i = 1; i < q.size(); ++i)
                         if (p <= q[i].first || i + 1 == q.size())
                         {
                             const float span = q[i].first - q[i - 1].first;
                             return lerp (q[i - 1].second, q[i].second, span > 0.0f ? (p - q[i - 1].first) / span : 0.0f);
                         }
                     return q.back().second;
                 },
                 [shared, unlerp] (float, float, float v)
                 {
                     const auto& q = *shared;
                     for (size_t i = 1; i < q.size(); ++i)
                     {
                         const float a = q[i - 1].second, b = q[i].second;
                         if ((v >= juce::jmin (a, b) && v <= juce::jmax (a, b)) || i + 1 == q.size())
                             return juce::jlimit (0.0f, 1.0f, q[i - 1].first + (q[i].first - q[i - 1].first) * juce::jlimit (0.0f, 1.0f, unlerp (a, b, v)));
                     }
                     return 0.0f;
                 },
                 [grid] (float s, float e, float v) { return juce::jlimit (s, e, std::round (v / grid) * grid); } };
    }
    // anchors evenly spread over the travel (the numbers printed around a knob)
    inline juce::NormalisableRange<float> anchorRange (const std::vector<float>& anchors, bool logInterp, float grid)
    {
        std::vector<std::pair<float, float>> pts;
        for (size_t i = 0; i < anchors.size(); ++i) pts.push_back ({ (float) i / (float) (anchors.size() - 1), anchors[i] });
        return pieceRange (std::move (pts), logInterp, grid);
    }

    inline juce::AudioParameterFloatAttributes dbAttr()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db).withValueFromStringFunction (dbIn);
    }
    inline juce::AudioParameterFloatAttributes hzAttr()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hz).withValueFromStringFunction (hzIn);
    }
    inline juce::AudioParameterFloatAttributes msAttr()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (ms).withValueFromStringFunction (msIn);
    }
    inline juce::AudioParameterFloatAttributes pctAttr()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pct).withValueFromStringFunction (pctIn);
    }
    inline juce::AudioParameterFloatAttributes numAttr (int decimals)
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([decimals] (float v, int) { return juce::String (v, decimals); })
                                                   .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); });
    }
}

//==============================================================================
// peak hold that the audio thread raises and the editor takes
inline void storeMax (std::atomic<float>& a, float v) noexcept
{
    float cur = a.load (std::memory_order_relaxed);
    while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
}

// feed for an average-responding VU meter (0 VU = -18 dBFS sine)
struct VUFeed
{
    std::atomic<double> sum { 0.0 };
    std::atomic<int> count { 0 };

    void add (double averageRectified) noexcept
    {
        double cur = sum.load (std::memory_order_relaxed);
        while (! sum.compare_exchange_weak (cur, cur + averageRectified, std::memory_order_relaxed)) {}
        count.fetch_add (1, std::memory_order_relaxed);
    }
    // returns false when no audio has arrived since the last call
    bool take (float& vuDb) noexcept
    {
        const double s = sum.exchange (0.0);
        const int n = count.exchange (0);
        if (n <= 0) return false;
        vuDb = (float) (20.0 * std::log10 ((s / n) * 1.11072 / (0.125893 * 0.70711) + 1.0e-12));
        return true;
    }
};

//==============================================================================
class ProcessorBase : public juce::AudioProcessor
{
public:
    struct Options
    {
        const char* stateType = "EXCLA";
        float defaultScale = 0.6f, minScale = 0.4f, maxScale = 1.0f;
        bool stereoOutForMono = false;   // allow mono in -> stereo out (doublers, reverbs, delays)
        const char* bypassId = "bypass";
        bool sidechain = false;          // an optional sidechain input (off until the host routes something to it)
    };

    ProcessorBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, Options o)
        : AudioProcessor (busesFor (o)),
          apvts (*this, nullptr, o.stateType, std::move (layout)),
          options (o)
    {
        uiScale = o.defaultScale;
        bypassParam = apvts.getParameter (o.bypassId);
        pBypass = apvts.getRawParameterValue (o.bypassId);
    }

    //==============================================================================
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
        const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
        const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
        if (! inOk || ! outOk) return false;
        if (layouts.inputBuses.size() > 1)
        {
            const auto sc = layouts.getChannelSet (true, 1);
            if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
        }
        if (in == out) return true;
        return options.stereoOutForMono && in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo();
    }

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // presets live in the plugin's own preset bar, so hosts see no program parameter
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;

    virtual const juce::StringArray& presetNames() const = 0;
    void applyPreset (int index)
    {
        index = juce::jlimit (0, presetNames().size() - 1, index);
        // every parameter except bypass goes back to its default first, then the preset's values are applied
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                if (rp != bypassParam && ! keepOnPreset (rp->getParameterID())) setNorm (*rp, rp->getDefaultValue());
        presetValues (index);
        presetIndex = index;
    }
    int getPresetIndex() const noexcept { return presetIndex.load(); }

    void setParam (const juce::String& id, float plainValue)
    {
        if (auto* p = apvts.getParameter (id)) setNorm (*p, p->convertTo0to1 (plainValue));
    }

    bool isBypassed() const noexcept { return pBypass != nullptr && pBypass->load() > 0.5f; }
    std::atomic<float>* raw (const char* id) const { auto* r = apvts.getRawParameterValue (id); jassert (r != nullptr); return r; }

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override
    {
        auto state = apvts.copyState();
        state.setProperty ("preset", presetIndex.load(), nullptr);
        state.setProperty ("uiScale", uiScale, nullptr);
        saveExtraState (state);
        if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
    }
    void setStateInformation (const void* data, int sizeInBytes) override
    {
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            if (! tree.hasType (apvts.state.getType())) return;
            presetIndex = juce::jlimit (0, presetNames().size() - 1, (int) tree.getProperty ("preset", 0));
            uiScale = juce::jlimit (options.minScale, options.maxScale, (float) (double) tree.getProperty ("uiScale", (double) options.defaultScale));
            loadExtraState (tree);
            apvts.replaceState (tree);
        }
    }

    float uiScale = 0.6f;
    const Options options;

protected:
    virtual void presetValues (int index) = 0;                       // setParam(...) calls for a preset
    virtual bool keepOnPreset (const juce::String&) const { return false; } // parameters a preset leaves alone
    virtual void saveExtraState (juce::ValueTree&) {}
    virtual void loadExtraState (const juce::ValueTree&) {}

    // channel bookkeeping for processBlock: clears unused outputs, returns the channel count to process
    int prepareBuffer (juce::AudioBuffer<float>& buffer) const
    {
        const int n = buffer.getNumSamples();
        const int numIn = getMainBusNumInputChannels(), numOut = getMainBusNumOutputChannels();
        if (numIn == 1 && numOut == 2 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n); // mono in: start both sides from the input
        else for (int c = numIn; c < numOut; ++c) buffer.clear (c, 0, n);
        return juce::jlimit (1, 2, juce::jmax (numIn, numOut));
    }

    static double averageRectified (const juce::AudioBuffer<float>& b, int channels, int n)
    {
        if (n <= 0) return 0.0;
        double s = 0.0;
        for (int c = 0; c < channels; ++c)
        {
            const float* d = b.getReadPointer (c);
            for (int i = 0; i < n; ++i) s += std::abs (d[i]);
        }
        return s / (double) (n * juce::jmax (1, channels));
    }

private:
    static BusesProperties busesFor (const Options& o)
    {
        auto b = BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                  .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
        if (o.sidechain) b = b.withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
        return b;
    }

    static void setNorm (juce::RangedAudioParameter& p, float norm)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (norm);
        p.endChangeGesture();
    }

    juce::AudioProcessorParameter* bypassParam = nullptr;
    std::atomic<float>* pBypass = nullptr;
    std::atomic<int> presetIndex { 0 };
};
} // namespace excla
