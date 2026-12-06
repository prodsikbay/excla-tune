#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kW = 1200.0f, kH = 800.0f;

    void divider (juce::Graphics& g, float x0, float x1, float y)
    {
        g.setColour (juce::Colour (0xffc9ced4)); g.fillRect (x0, y, x1 - x0, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x0, y + 1.0f, x1 - x0, 1.0f);
    }
    void vdivider (juce::Graphics& g, float x, float y0, float y1)
    {
        g.setColour (juce::Colour (0xffc9ced4)); g.fillRect (x, y0, 1.0f, y1 - y0);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x + 1.0f, y0, 1.0f, y1 - y0);
    }
    void centredLabel (juce::Graphics& g, const juce::String& t, float cx, float baseline, const juce::Font& f)
    {
        draw::textAt (g, t, cx - draw::textWidth (f, t) * 0.5f, baseline, f, col::ink);
    }

    void paintHighpassIcon (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path p; p.startNewSubPath (c.x - 28, c.y + 9); p.lineTo (c.x - 6, c.y - 8); p.lineTo (c.x + 28, c.y - 8);
        g.setColour (col::ink); g.strokePath (p, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    void paintBandpassIcon (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path p; p.startNewSubPath (c.x - 28, c.y + 9); p.lineTo (c.x - 12, c.y + 9); p.lineTo (c.x - 4, c.y - 8);
        p.lineTo (c.x + 4, c.y - 8); p.lineTo (c.x + 12, c.y + 9); p.lineTo (c.x + 28, c.y + 9);
        g.setColour (col::ink); g.strokePath (p, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
}

//==============================================================================
void EsserCanvas::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! cache.isValid() || std::abs (scale - cacheScale) > 0.01f)
    {
        cacheScale = scale;
        cache = juce::Image (juce::Image::ARGB, juce::roundToInt (kW * scale), juce::roundToInt (kH * scale), true);
        juce::Graphics cg (cache);
        cg.addTransform (juce::AffineTransform::scale (scale));
        paintStatic (cg);
    }
    g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / cacheScale));
}

void EsserCanvas::paintStatic (juce::Graphics& g)
{
    using namespace ui::draw;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f2), 0, 0, juce::Colour (0xffd9dce0), 0, kH, false));
    g.fillRect (0.0f, 0.0f, kW, kH);

    // ---- header with the EXCLA AUDIO / ESSER lockup (the same in every EXCLA plugin)
    panel (g, { 6, 6, 1188, 99 }, 22.0f);
    brandLockup (g, 56.0f, 55.5f, "ESSER");

    // ---- panels
    panel (g, { 20, 134, 275, 618 }, 22.0f);
    panel (g, { 305, 133, 657, 625 }, 22.0f);
    panel (g, { 973, 133, 208, 622 }, 22.0f);

    // ---- left column
    const auto fLabel = Fonts::inter (19.0f, 700, 0.02f);
    textAt (g, "AUDIO", 48, 184, fLabel, col::ink);
    divider (g, 47, 270, 283);
    textAt (g, "FREQUENCY", 48, 327, fLabel, col::ink);
    divider (g, 47, 270, 435);
    textAt (g, "SIDECHAIN", 48, 481, fLabel, col::ink);
    divider (g, 47, 270, 578);
    textAt (g, "MONITOR", 48, 624, fLabel, col::ink);

    // ---- centre: knob labels and dividers
    centredLabel (g, "THRESHOLD", 415, 372, fLabel);
    centredLabel (g, "ATTEN", 634, 372, fLabel);
    centredLabel (g, "OUTPUT", 856, 372, fLabel);
    vdivider (g, 525, 359, 582);
    vdivider (g, 745, 359, 582);
    divider (g, 332, 934, 630);

    // ---- meters: labels and the 0 to -30 dB scale
    centredLabel (g, "IN", 1022, 184, fLabel);
    centredLabel (g, "OUT", 1131, 184, fLabel);
    const auto fScale = Fonts::inter (18.5f, 600);
    const float marks[] = { 0, -3, -6, -12, -18, -24, -30 };
    g.setColour (juce::Colour (0xff6b7178));
    for (int i = 0; i < 7; ++i)
    {
        const float y = meterScale::yFor (marks[i]);
        centredLabel (g, juce::String ((int) marks[i]), 1078, y + 6.0f, fScale);
        g.setColour (juce::Colour (0xff6b7178));
        g.fillRect (1046.0f, y - 0.75f, 12.0f, 1.5f);
        g.fillRect (1099.0f, y - 0.75f, 12.0f, 1.5f);
        if (i < 6)
            for (int k = 1; k < 3; ++k)
            {
                const float ym = juce::jmap ((float) k / 3.0f, y, meterScale::yFor (marks[i + 1]));
                g.setColour (juce::Colour (0xffa3a9b0));
                g.fillRect (1050.0f, ym - 0.5f, 6.0f, 1.0f);
                g.fillRect (1101.0f, ym - 0.5f, 6.0f, 1.0f);
            }
    }
}

//==============================================================================
ExclaEsserEditor::ExclaEsserEditor (ExclaEsserProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const float startScale = proc.uiScale; // resized() overwrites uiScale while the size limits are applied
    setLookAndFeel (&laf);
    addAndMakeVisible (canvas);
    canvas.setOpaque (true);
    auto& vts = proc.apvts;

    // header
    presetBar.names = ExclaEsserProcessor::presetNames();
    presetBar.currentIndex = [this] { return proc.getPresetIndex(); };
    presetBar.onChoose = [this] (int i) { proc.applyPreset (i); presetBar.repaint(); };
    canvas.addAndMakeVisible (presetBar);
    canvas.addAndMakeVisible (power);
    bypassAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (EsserIDs::bypass),
        [this] (float v) { power.setToggleState (v < 0.5f, juce::dontSendNotification); });
    power.onClick = [this] { bypassAtt->setValueAsCompleteGesture (power.getToggleState() ? 0.0f : 1.0f); };
    bypassAtt->sendInitialUpdate();
    canvas.addAndMakeVisible (gear);
    gear.onClick = [this] { showSettingsMenu(); };

    // left column
    bindChoice (audioSeg, EsserIDs::mode, modeAtt);
    audioSeg.setTooltip ("Split: dip only the ess band, only while an ess is sounding. Broadband: turn the whole signal down during the ess.");
    freqAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (EsserIDs::frequency),
        [this] (float v) { freqStepper.setValue (v); });
    freqStepper.onGestureStart = [this] { freqAtt->beginGesture(); };
    freqStepper.onChange = [this] (float v) { setFrequency (v); };
    freqStepper.onGestureEnd = [this] { freqAtt->endGesture(); };
    freqAtt->sendInitialUpdate();
    canvas.addAndMakeVisible (freqStepper);
    sidechainSeg.setIcons ({ paintHighpassIcon, paintBandpassIcon });
    sidechainSeg.setTooltip ("Sidechain filter: highpass (everything above the frequency) or bandpass (a band around it). The menu sets the slope.");
    sidechainSeg.onMenu = [this] { showSidechainMenu(); };
    bindChoice (sidechainSeg, EsserIDs::filter, filterAtt);
    slopeAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (EsserIDs::slope), [] (float) {});
    bindChoice (monitorSeg, EsserIDs::monitor, monitorAtt);
    monitorSeg.setTooltip ("S-Chain: hear what the sidechain hears");

    // centre
    canvas.addAndMakeVisible (analyzer);
    canvas.addAndMakeVisible (filterDisplay);
    analyzer.setSampleRate (proc.getSampleRate());
    for (auto* f : { &analyzer.onGestureStart, &filterDisplay.onGestureStart }) *f = [this] { freqAtt->beginGesture(); };
    for (auto* f : { &analyzer.onGestureEnd, &filterDisplay.onGestureEnd }) *f = [this] { freqAtt->endGesture(); };
    analyzer.onFrequency = [this] (float v) { setFrequency (v); };
    filterDisplay.onFrequency = [this] (float v) { setFrequency (v); };

    auto addKnob = [&] (Knob& k, const char* id, double resetValue, const char* tip)
    {
        canvas.addAndMakeVisible (k);
        sliderAtts.push_back (std::make_unique<SliderAtt> (vts, id, k));
        k.setDoubleClickReturnValue (true, resetValue);
        k.setTooltip (tip);
    };
    addKnob (thrKnob, EsserIDs::threshold, -30.0, "Threshold: how loud an ess must be before it is cut. Only esses that stand out from the voice are touched; vowels and air are left alone. Shift-drag for fine control, double-click to reset.");
    addKnob (attenKnob, EsserIDs::atten, 12.0, "Atten: the most the esses can be turned down.");
    addKnob (outKnob, EsserIDs::output, 0.0, "Output level after de-essing.");
    thrPill = std::make_unique<ValuePill> (thrKnob, [] (double v) { return std::pair<juce::String, juce::String> { juce::String (v, 1), "dB" }; }, 18.0f, 15.0f, 18.0f);
    attenPill = std::make_unique<ValuePill> (attenKnob, [] (double v) { return std::pair<juce::String, juce::String> { (v > 0.04 ? "-" : "") + juce::String (v, 1), "dB" }; }, 18.0f, 15.0f, 18.0f);
    attenPill->parse = [] (const juce::String& t) { return std::abs (t.getDoubleValue()); };
    outPill = std::make_unique<ValuePill> (outKnob, [] (double v) { return std::pair<juce::String, juce::String> { (v > 0.04 ? "+" : "") + juce::String (v, 1), "dB" }; }, 18.0f, 15.0f, 18.0f);
    for (auto* pill : { thrPill.get(), attenPill.get(), outPill.get() }) canvas.addAndMakeVisible (pill);

    // meters
    canvas.addAndMakeVisible (inMeter);
    canvas.addAndMakeVisible (outMeter);
    canvas.addChildComponent (guide);

    layout();
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (kW / kH);
    setResizeLimits (720, 480, 1800, 1200);
    setSize (juce::roundToInt (kW * startScale), juce::roundToInt (kH * startScale));
    startTimerHz (30);
}

ExclaEsserEditor::~ExclaEsserEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ExclaEsserEditor::bindChoice (SegmentedControl& seg, const char* paramId, std::unique_ptr<juce::ParameterAttachment>& att)
{
    canvas.addAndMakeVisible (seg);
    auto* segPtr = &seg;
    att = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (paramId),
        [segPtr] (float v) { segPtr->setSelected (juce::roundToInt (v)); });
    auto* attPtr = att.get();
    seg.onSelect = [attPtr] (int i) { attPtr->setValueAsCompleteGesture ((float) i); };
    att->sendInitialUpdate();
}

void ExclaEsserEditor::showSidechainMenu()
{
    const int filter = juce::roundToInt (proc.apvts.getRawParameterValue (EsserIDs::filter)->load());
    const int slope = juce::roundToInt (proc.apvts.getRawParameterValue (EsserIDs::slope)->load());
    juce::PopupMenu m;
    m.addSectionHeader ("Sidechain filter");
    m.addItem ("Highpass", true, filter == 0, [this] { filterAtt->setValueAsCompleteGesture (0.0f); });
    m.addItem ("Bandpass", true, filter == 1, [this] { filterAtt->setValueAsCompleteGesture (1.0f); });
    m.addSectionHeader ("Slope");
    m.addItem ("12 dB/oct (gentle)", true, slope == 0, [this] { slopeAtt->setValueAsCompleteGesture (0.0f); });
    m.addItem ("24 dB/oct (sharp)", true, slope == 1, [this] { slopeAtt->setValueAsCompleteGesture (1.0f); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sidechainSeg));
}

void ExclaEsserEditor::showSettingsMenu()
{
    juce::PopupMenu size, menu;
    for (int pct : { 70, 85, 100, 125 })
        size.addItem (juce::String (pct) + "%", true, std::abs (proc.uiScale * 100.0f - (float) pct) < 1.0f,
                      [this, pct] { setSize (juce::roundToInt (kW * (float) pct / 100.0f), juce::roundToInt (kH * (float) pct / 100.0f)); });
    menu.addSectionHeader ("EXCLA ESSER");
    menu.addItem ("Quick guide", [this] { guide.setVisible (true); guide.toFront (false); });
    menu.addSubMenu ("Interface size", size);
    menu.addSeparator();
    menu.addItem ("Reset to default", [this] { proc.applyPreset (0); presetBar.repaint(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gear));
}

void ExclaEsserEditor::layout()
{
    presetBar.setBounds (639, 30, 367, 51);
    power.setBounds (1045, 30, 58, 51);
    gear.setBounds (1120, 30, 52, 51);

    audioSeg.setBounds (45, 205, 227, 53);
    freqStepper.setBounds (45, 346, 227, 62);
    sidechainSeg.setBounds (45, 498, 227, 52);
    monitorSeg.setBounds (45, 642, 227, 53);

    analyzer.setBounds (324, 159, 617, 162);
    thrKnob.setBounds (332, 382, 166, 166);
    attenKnob.setBounds (551, 382, 166, 166);
    outKnob.setBounds (773, 382, 166, 166);
    thrPill->setBounds (358, 559, 114, 36);
    attenPill->setBounds (577, 559, 114, 36);
    outPill->setBounds (799, 559, 114, 36);
    filterDisplay.setBounds (332, 640, 602, 100);

    inMeter.setBounds (1008, 197, 28, 484);
    outMeter.setBounds (1117, 197, 28, 484);
    guide.setBounds (0, 0, (int) kW, (int) kH);
}

void ExclaEsserEditor::resized()
{
    const float s = (float) getWidth() / kW;
    canvas.setBounds (0, 0, (int) kW, (int) kH);
    canvas.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}

void ExclaEsserEditor::timerCallback()
{
    inMeter.setLevel (proc.inPeak.exchange (0.0f));
    outMeter.setLevel (proc.outPeak.exchange (0.0f));
    const float gr = proc.grPeak.exchange (0.0f);
    grShown = gr > grShown ? gr : juce::jmax (gr, grShown - 0.8f);

    auto& vts = proc.apvts;
    const float freq = vts.getRawParameterValue (EsserIDs::frequency)->load();
    const bool bp = vts.getRawParameterValue (EsserIDs::filter)->load() > 0.5f;
    const bool steep = vts.getRawParameterValue (EsserIDs::slope)->load() > 0.5f;
    const bool active = vts.getRawParameterValue (EsserIDs::bypass)->load() < 0.5f;

    const int n = proc.readAnalyzer (scratch.data(), (int) scratch.size());
    analyzer.push (scratch.data(), n);
    analyzer.setSampleRate (proc.getSampleRate());
    analyzer.setState (freq, bp, steep, active ? grShown : 0.0f, active);
    analyzer.update();
    filterDisplay.setState (freq, bp, steep);
    if (const int idx = proc.getPresetIndex(); idx != lastPreset) { lastPreset = idx; presetBar.repaint(); }
}
