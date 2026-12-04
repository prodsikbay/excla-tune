#include "PluginEditor.h"

using namespace ui;
using excla::twoa::Scales;

namespace
{
    constexpr float kW = ExclaTwoAEditor::kW, kH = ExclaTwoAEditor::kH;
    constexpr float kLockupScale = 1.38f, kHeaderY = 60.0f;
    const char* const kSubtitle = "OPTO COMPRESSOR";

    juce::Font labelFont (float px = 23.0f, float tracking = 0.12f) { return Fonts::inter (px, 800, tracking); }

    void centred (juce::Graphics& g, const juce::String& t, float cx, float baseline, const juce::Font& f, juce::Colour c = col::ink)
    {
        draw::textAt (g, t, cx - draw::textWidth (f, t) * 0.5f + f.getHeight() * f.getExtraKerningFactor() * 0.5f, baseline, f, c);
    }
    void vline (juce::Graphics& g, float x, float y0, float y1)
    {
        g.setColour (juce::Colour (0xffaeb4ba)); g.fillRect (x, y0, 1.6f, y1 - y0);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x + 1.6f, y0, 1.4f, y1 - y0);
    }
    void hline (juce::Graphics& g, float x0, float x1, float y)
    {
        g.setColour (juce::Colour (0xffaeb4ba)); g.fillRect (x0, y, x1 - x0, 1.6f);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x0, y + 1.6f, x1 - x0, 1.4f);
    }

    // widths of the header group: lockup (scaled) + divider + subtitle
    struct HeaderMetrics { float lockupW, subtitleW, total; };
    HeaderMetrics headerMetrics()
    {
        const float wLogo = draw::textWidth (Fonts::display (39.0f), "EXCLA");
        const float wName = draw::textWidth (Fonts::display (46.5f), "2A");
        const float lockupW = (wLogo + 93.0f + wName) * kLockupScale;
        const auto fSub = Fonts::inter (21.0f, 600, 0.5f);
        const float subW = draw::textWidth (fSub, kSubtitle) - 0.5f * 21.0f;
        return { lockupW, subW, lockupW + 64.0f + subW + 34.0f };
    }
}

juce::Rectangle<float> ExclaTwoAEditor::lockupBounds()
{
    const auto m = headerMetrics();
    const float x0 = kW * 0.5f - m.total * 0.5f;
    return { x0 - 10.0f, kHeaderY - 42.0f, m.total + 20.0f, 84.0f };
}

//==============================================================================
void TwoACanvas::paint (juce::Graphics& g)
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

void TwoACanvas::paintStatic (juce::Graphics& g)
{
    // ---- chassis: silver bezel, light face, raised lower strip
    const auto all = juce::Rectangle<float> (0, 0, kW, kH);
    g.setColour (juce::Colour (0xffe2e5e8)); g.fillRect (all);
    juce::Path chassis; chassis.addRoundedRectangle (all.reduced (1.0f), 64.0f);
    juce::ColourGradient bez (juce::Colour (0xfffbfbfc), 0, 0, juce::Colour (0xffa9afb5), 0, kH, false);
    bez.addColour (0.5, juce::Colour (0xffdfe2e5));
    g.setGradientFill (bez); g.fillPath (chassis);
    g.setColour (juce::Colour (0xff9aa0a6)); g.strokePath (chassis, juce::PathStrokeType (2.0f));

    const auto faceR = all.reduced (11.0f);
    juce::Path face; face.addRoundedRectangle (faceR, 56.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff8f9fa), 0, faceR.getY(), juce::Colour (0xffe1e4e7), 0, faceR.getBottom(), false));
    g.fillPath (face);
    g.setColour (juce::Colour (0xffc4c9ce)); g.strokePath (face, juce::PathStrokeType (1.5f));
    // soft sheen across the top
    juce::Path sheen; sheen.addRoundedRectangle (faceR.withHeight (150.0f).reduced (30.0f, 6.0f), 50.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), 0, faceR.getY(), juce::Colours::white.withAlpha (0.0f), 0, faceR.getY() + 150.0f, false));
    g.fillPath (sheen);

    const auto strip = juce::Rectangle<float> (22.0f, 588.0f, 2004.0f, 154.0f);
    juce::Path sp; sp.addRoundedRectangle (strip, 40.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.16f), 12, { 0, 3 }).drawForPath (g, sp);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f6), 0, strip.getY(), juce::Colour (0xffe0e3e6), 0, strip.getBottom(), false));
    g.fillPath (sp);
    g.setColour (juce::Colour (0xffb5bbc1)); g.strokePath (sp, juce::PathStrokeType (1.6f));
    g.setColour (juce::Colours::white); g.strokePath (sp, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0, 1.5f));

    // ---- header: the EXCLA AUDIO / 2A lockup (the same in every EXCLA plugin), a divider and the subtitle
    {
        const auto m = headerMetrics();
        const float x0 = kW * 0.5f - m.total * 0.5f;
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (kLockupScale).translated (x0, kHeaderY));
        draw::brandLockup (g, 0.0f, 0.0f, "2A");
        g.restoreState();
        const float dx = x0 + m.lockupW + 32.0f;
        g.setColour (juce::Colour (0xff6b7178)); g.fillRect (dx, kHeaderY - 24.0f, 2.0f, 48.0f);
        draw::textAt (g, kSubtitle, dx + 32.0f, kHeaderY + 7.5f, Fonts::inter (21.0f, 600, 0.5f), col::ink);
        // chevron: the header opens the presets and settings menu
        const float cx = dx + 32.0f + m.subtitleW + 26.0f, cy = kHeaderY;
        juce::Path chev; chev.addTriangle (cx - 7.0f, cy - 4.0f, cx + 7.0f, cy - 4.0f, cx, cy + 5.0f);
        g.setColour (col::ink); g.fillPath (chev);
    }

    // ---- meter columns: panels, labels and the 0 to -30 dB scales
    for (float x : { 25.0f, 1903.0f })
    {
        const auto r = juce::Rectangle<float> (x, 70.0f, 121.0f, 452.0f);
        juce::Path p; p.addRoundedRectangle (r, 28.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeceef0), 0, r.getY(), juce::Colour (0xffe3e6e9), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colour (0xffc3c8cd)); g.strokePath (p, juce::PathStrokeType (1.4f));
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0, 1.5f));
    }
    centred (g, "IN", 93.0f, 112.0f, Fonts::inter (25.0f, 800));
    centred (g, "dB", 93.0f, 135.0f, Fonts::inter (18.0f, 500), juce::Colour (0xff5d636a));
    centred (g, "OUT", 1958.0f, 112.0f, Fonts::inter (25.0f, 800));
    centred (g, "dB", 1958.0f, 135.0f, Fonts::inter (18.0f, 500), juce::Colour (0xff5d636a));
    const auto fScale = Fonts::inter (20.0f, 500);
    for (int db = 0; db >= -30; db -= 3)
    {
        const float y = LedMeter::yFor ((float) db);
        const bool major = db % 6 == 0;
        g.setColour (col::ink);
        if (major)
        {
            g.fillRect (76.0f, y - 1.0f, 11.0f, 2.0f);
            g.fillRect (1963.0f, y - 1.0f, 11.0f, 2.0f);
            const juce::String t = db == 0 ? juce::String ("0") : juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + juce::String (-db);
            draw::textAt (g, t, 68.0f - draw::textWidth (fScale, t), y + 7.0f, fScale, col::ink);
            draw::textAt (g, t, 1981.0f, y + 7.0f, fScale, col::ink);
        }
        else
        {
            g.setColour (juce::Colour (0xff6b7178));
            g.fillRect (80.0f, y - 0.8f, 6.0f, 1.6f);
            g.fillRect (1964.0f, y - 0.8f, 6.0f, 1.6f);
        }
    }

    // ---- left column
    centred (g, "COMPRESS", 262.0f, 191.0f, labelFont (23.0f, 0.02f));
    hline (g, 186.0f, 336.0f, 360.0f);
    centred (g, "AUTO", 262.0f, 413.0f, labelFont (23.0f, 0.02f));
    centred (g, "MAKEUP", 262.0f, 439.0f, labelFont (23.0f, 0.02f));

    // ---- knob scales and labels
    const juce::StringArray tens { "0", "10", "20", "30", "40", "50", "60", "70", "80", "90", "100" };
    twoa::knobScale (g, { 537.0f, 307.0f }, 137.0f, 148.0f, 170.0f, tens, 24.0f);
    twoa::knobScale (g, { 1590.0f, 307.0f }, 137.0f, 148.0f, 170.0f, tens, 24.0f);
    centred (g, "GAIN", 537.0f, 495.0f, labelFont (24.0f, 0.3f));
    centred (g, "PEAK REDUCTION", 1590.0f, 495.0f, labelFont (24.0f, 0.3f));
    centred (g, "METER", 840.0f, 520.0f, labelFont (23.0f, 0.08f));

    // ---- lower strip
    centred (g, "ANALOG", 175.0f, 666.0f, labelFont (23.0f, 0.12f));
    vline (g, 678.0f, 620.0f, 702.0f);
    centred (g, "HI FREQ", 780.0f, 666.0f, labelFont (23.0f, 0.1f));
    vline (g, 1183.0f, 620.0f, 702.0f);
    centred (g, "MIX", 1279.0f, 666.0f, labelFont (23.0f, 0.12f));
    const auto fSmall = Fonts::inter (22.0f, 500);
    centred (g, "0", 1329.0f, 716.0f, fSmall);
    centred (g, "100", 1449.0f, 716.0f, fSmall);
    vline (g, 1523.0f, 620.0f, 702.0f);
    centred (g, "TRIM", 1623.0f, 666.0f, labelFont (23.0f, 0.12f));
    centred (g, juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + "18", 1683.0f, 716.0f, fSmall);
    centred (g, "+18", 1811.0f, 716.0f, fSmall);
}

//==============================================================================
ExclaTwoAEditor::ExclaTwoAEditor (ExclaTwoAProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const float startScale = proc.uiScale; // resized() overwrites uiScale while the size limits are applied
    setLookAndFeel (&laf);
    addAndMakeVisible (canvas);
    canvas.setOpaque (true);
    auto& vts = proc.apvts;

    canvas.addAndMakeVisible (header);
    header.onClick = [this] { showMenu(); };

    bindChoice (compSwitch, TwoAIDs::mode, modeAtt);
    compSwitch.setTooltip ("Compress: about 3:1, gentle. Limit: about 100:1, for peaks.");
    canvas.addAndMakeVisible (autoMakeup);
    autoAtt = std::make_unique<ButtonAtt> (vts, TwoAIDs::autoMakeup, autoMakeup);
    autoMakeup.setTooltip ("Auto Makeup: Gain follows Peak Reduction so the output level stays about the same");
    bindChoice (meterSwitch, TwoAIDs::meter, meterAtt);
    meterSwitch.setTooltip ("What the VU shows: gain reduction, input or output level (0 VU = -18 dBFS)");
    bindChoice (analogSwitch, TwoAIDs::analog, analogAtt);
    analogSwitch.setTooltip ("Analog: the original's power-supply hum and noise at 50 or 60 Hz mains, or off");

    canvas.addAndMakeVisible (vu);
    canvas.addAndMakeVisible (inMeter);
    canvas.addAndMakeVisible (outMeter);

    auto addKnob = [&] (TwoAKnob& k, const char* id, double resetValue, const char* tip)
    {
        canvas.addAndMakeVisible (k);
        sliderAtts.push_back (std::make_unique<SliderAtt> (vts, id, k));
        k.setDoubleClickReturnValue (true, resetValue);
        k.setTooltip (tip);
    };
    addKnob (gainKnob, TwoAIDs::gain, 32.28, "Gain: make-up gain after the compression (32.28 = unity). Shift-drag for fine control, double-click for unity.");
    addKnob (prKnob, TwoAIDs::peakReduction, 0.0, "Peak Reduction: how much it compresses. 30-50 is the usual range. Double-click resets to 0.");
    addKnob (hiFreqKnob, TwoAIDs::hiFreq, 100.0, "HiFreq: makes the compression react more to the highs (100 = flat).");
    addKnob (mixKnob, TwoAIDs::mix, 100.0, "Mix: blend of compressed and dry signal (parallel compression).");
    addKnob (trimKnob, TwoAIDs::trim, 0.0, "Trim: final output level.");

    gainReadout = std::make_unique<DarkReadout> (gainKnob);
    gainReadout->format = [] (double v)
    {
        const double db = Scales::gainDb (v);
        return db <= -120.0 ? juce::String ("-inf dB") : (db > 0.04 ? "+" : "") + juce::String (db, 1) + " dB";
    };
    gainReadout->parse = [] (const juce::String& t)
    {
        if (t.containsIgnoreCase ("inf")) return 0.0;
        return Scales::gainKnobForDb (t.retainCharacters ("0123456789.-+").getDoubleValue());
    };
    prReadout = std::make_unique<DarkReadout> (prKnob);
    prReadout->format = [] (double v) { return juce::String (v, 1); };
    trimReadout = std::make_unique<DarkReadout> (trimKnob);
    trimReadout->format = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " dB"; };
    trimReadout->parse = [] (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getDoubleValue(); };
    hiFreqValue = std::make_unique<BracketValue> (hiFreqKnob);
    for (juce::Component* c : { (juce::Component*) gainReadout.get(), (juce::Component*) prReadout.get(),
                                (juce::Component*) trimReadout.get(), (juce::Component*) hiFreqValue.get() })
        canvas.addAndMakeVisible (c);

    canvas.addChildComponent (guide);

    layout();
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (kW / kH);
    setResizeLimits (720, 270, 1840, 690);
    setSize (juce::roundToInt (kW * startScale), juce::roundToInt (kH * startScale));
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

ExclaTwoAEditor::~ExclaTwoAEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ExclaTwoAEditor::bindChoice (Switch& sw, const char* paramId, std::unique_ptr<juce::ParameterAttachment>& att)
{
    canvas.addAndMakeVisible (sw);
    auto* swPtr = &sw;
    att = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (paramId),
        [swPtr] (float v) { swPtr->setSelected (juce::roundToInt (v)); });
    auto* attPtr = att.get();
    sw.onSelect = [attPtr] (int i) { attPtr->setValueAsCompleteGesture ((float) i); };
    att->sendInitialUpdate();
}

void ExclaTwoAEditor::showMenu()
{
    juce::PopupMenu presets, size, menu;
    const auto names = ExclaTwoAProcessor::presetNames();
    for (int i = 0; i < names.size(); ++i)
        presets.addItem (names[i], true, i == proc.getPresetIndex(), [this, i] { proc.applyPreset (i); });
    for (int pct : { 40, 55, 70, 85 })
        size.addItem (juce::String (pct) + "%", true, std::abs (proc.uiScale * 100.0f - (float) pct) < 1.0f,
                      [this, pct] { setSize (juce::roundToInt (kW * (float) pct / 100.0f), juce::roundToInt (kH * (float) pct / 100.0f)); });
    menu.addSectionHeader ("EXCLA 2A");
    menu.addSubMenu ("Presets", presets);
    menu.addItem ("Quick guide", [this] { guide.setVisible (true); guide.toFront (false); });
    menu.addSubMenu ("Interface size", size);
    menu.addSeparator();
    menu.addItem ("Reset to default", [this] { proc.applyPreset (0); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&header));
}

void ExclaTwoAEditor::layout()
{
    header.setBounds (lockupBounds().toNearestInt());
    inMeter.setBounds (94, 160, 32, 342);
    outMeter.setBounds (1922, 160, 32, 342);
    compSwitch.setBounds (180, 208, 158, 110);
    autoMakeup.setBounds (215, 461, 93, 46);

    gainKnob.setBounds (405, 175, 264, 264);
    gainReadout->setBounds (472, 511, 130, 39);
    vu.setBounds (740, 147, 632, 308);
    meterSwitch.setBounds (905, 486, 423, 52);
    prKnob.setBounds (1458, 175, 264, 264);
    prReadout->setBounds (1531, 511, 118, 39);

    analogSwitch.setBounds (258, 632, 362, 52);
    hiFreqKnob.setBounds (872, 609, 96, 96);
    hiFreqValue->setBounds (1000, 640, 126, 32);
    mixKnob.setBounds (1338, 607, 96, 96);
    trimKnob.setBounds (1698, 607, 96, 96);
    trimReadout->setBounds (1839, 635, 118, 40);
    guide.setBounds (0, 0, (int) kW, (int) kH);
}

void ExclaTwoAEditor::resized()
{
    const float s = (float) getWidth() / kW;
    canvas.setBounds (0, 0, (int) kW, (int) kH);
    canvas.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}

void ExclaTwoAEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.001, 0.1, (now - lastTick) * 0.001);
    lastTick = now;

    inMeter.setLevel (proc.inPeak.exchange (0.0f), dt);
    outMeter.setLevel (proc.outPeak.exchange (0.0f), dt);

    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue (TwoAIDs::meter)->load());
    const bool bypassed = proc.apvts.getRawParameterValue (TwoAIDs::bypass)->load() > 0.5f;
    vu.setMode (mode == 0 ? VUMeter::Mode::GR : mode == 1 ? VUMeter::Mode::Input : VUMeter::Mode::Output);
    const double inSum = proc.inAvgSum.exchange (0.0), outSum = proc.outAvgSum.exchange (0.0);
    const int count = proc.avgCount.exchange (0);
    if (mode == 0) vuDb = bypassed ? 0.0f : -proc.grNow.load();
    else if (count > 0) vuDb = (float) excla::twoa::Engine::vuFromAverage ((mode == 1 ? inSum : outSum) / count);
    vu.step (vuDb, dt);
}
