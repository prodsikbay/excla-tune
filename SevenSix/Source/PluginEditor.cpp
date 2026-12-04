#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kW = ExclaSevenSixEditor::kW, kH = ExclaSevenSixEditor::kH;
    constexpr float kLockupX = 135.0f, kLockupY = 54.0f, kLogoWidth = 210.0f; // the lockup sized to the design

    juce::Font labelFont (float px = 25.0f, float tracking = 0.03f) { return Fonts::inter (px, 800, tracking); }

    void centred (juce::Graphics& g, const juce::String& t, float cx, float baseline, const juce::Font& f, juce::Colour c = col::ink)
    {
        draw::textAt (g, t, cx - draw::textWidth (f, t) * 0.5f + f.getHeight() * f.getExtraKerningFactor() * 0.5f, baseline, f, c);
    }
    void vline (juce::Graphics& g, float x, float y0, float y1)
    {
        g.setColour (juce::Colour (0xffb4bac0)); g.fillRect (x, y0, 1.6f, y1 - y0);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x + 1.6f, y0, 1.4f, y1 - y0);
    }
    float lockupScale() { return kLogoWidth / draw::textWidth (Fonts::display (39.0f), "EXCLA"); }
    juce::Rectangle<float> lockupBounds()
    {
        const float k = lockupScale();
        const float w = (draw::textWidth (Fonts::display (39.0f), "EXCLA") + 93.0f + draw::textWidth (Fonts::display (46.5f), "76")) * k;
        return { kLockupX - 10.0f, kLockupY - 30.0f * k, w + 20.0f, 58.0f * k };
    }
    void screw (juce::Graphics& g, float x, float y)
    {
        const float r = 16.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f6), x - r * 0.4f, y - r * 0.6f, juce::Colour (0xff80868d), x + r * 0.6f, y + r, true));
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff6d737a)); g.drawEllipse (x - r, y - r, 2 * r, 2 * r, 1.2f);
        g.setColour (juce::Colour (0xff8d939a));
        g.drawLine (x - r * 0.6f, y + r * 0.2f, x + r * 0.6f, y - r * 0.2f, 2.4f);
    }
}

//==============================================================================
void SevenSixCanvas::paint (juce::Graphics& g)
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

void SevenSixCanvas::paintStatic (juce::Graphics& g)
{
    // ---- chassis: silver bezel, light face, raised lower strip
    const auto all = juce::Rectangle<float> (0, 0, kW, kH);
    g.setColour (juce::Colour (0xffe2e5e8)); g.fillRect (all);
    juce::Path chassis; chassis.addRoundedRectangle (all.reduced (1.0f), 60.0f);
    juce::ColourGradient bez (juce::Colour (0xfffbfbfc), 0, 0, juce::Colour (0xffa9afb5), 0, kH, false);
    bez.addColour (0.5, juce::Colour (0xffdfe2e5));
    g.setGradientFill (bez); g.fillPath (chassis);
    g.setColour (juce::Colour (0xff9aa0a6)); g.strokePath (chassis, juce::PathStrokeType (2.0f));

    const auto faceR = juce::Rectangle<float> (8.0f, 8.0f, kW - 16.0f, 547.0f);
    juce::Path face; face.addRoundedRectangle (faceR, 52.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff8f9fa), 0, faceR.getY(), juce::Colour (0xffe3e6e9), 0, faceR.getBottom(), false));
    g.fillPath (face);
    g.setColour (juce::Colour (0xffc4c9ce)); g.strokePath (face, juce::PathStrokeType (1.5f));
    juce::Path sheen; sheen.addRoundedRectangle (faceR.withHeight (140.0f).reduced (30.0f, 6.0f), 46.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), 0, faceR.getY(), juce::Colours::white.withAlpha (0.0f), 0, faceR.getY() + 140.0f, false));
    g.fillPath (sheen);

    const auto strip = juce::Rectangle<float> (8.0f, 565.0f, kW - 16.0f, 151.0f);
    juce::Path sp; sp.addRoundedRectangle (strip, 46.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.16f), 12, { 0, 3 }).drawForPath (g, sp);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff5f6f7), 0, strip.getY(), juce::Colour (0xffe0e3e6), 0, strip.getBottom(), false));
    g.fillPath (sp);
    g.setColour (juce::Colour (0xffb5bbc1)); g.strokePath (sp, juce::PathStrokeType (1.6f));
    g.setColour (juce::Colours::white); g.strokePath (sp, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0, 1.5f));

    screw (g, 57.0f, 57.0f);
    screw (g, 2115.0f, 57.0f);

    // ---- header: the EXCLA AUDIO / 76 lockup (the same in every EXCLA plugin) and the rule under it
    {
        const float k = lockupScale();
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (k).translated (kLockupX, kLockupY));
        draw::brandLockup (g, 0.0f, 0.0f, "76");
        g.restoreState();
        const auto lb = lockupBounds();
        const float cx = lb.getRight() + 16.0f, cy = kLockupY;
        juce::Path chev; chev.addTriangle (cx - 8.0f, cy - 4.5f, cx + 8.0f, cy - 4.5f, cx, cy + 5.5f);
        g.setColour (col::ink); g.fillPath (chev);
    }
    g.setColour (juce::Colour (0xffc3c8cd)); g.fillRect (75.0f, 99.0f, 2020.0f, 1.6f);
    g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (75.0f, 100.6f, 2020.0f, 1.4f);

    // ---- dividers
    for (float x : { 433.0f, 838.0f, 1110.0f, 1330.0f, 1942.0f }) vline (g, x, 160.0f, 505.0f);
    for (float x : { 433.0f, 987.0f, 1488.0f }) vline (g, x, 592.0f, 690.0f);

    // ---- INPUT / OUTPUT
    const juce::StringArray marks { "0", "6", "12", "18", "24", "30", "36", "42", "48" };
    sevensix::bigScale (g, { 232.0f, 330.0f }, 126.0f, 160.0f, marks, 25.0f);
    sevensix::bigScale (g, { 637.0f, 330.0f }, 126.0f, 160.0f, marks, 25.0f);
    centred (g, "INPUT", 232.0f, 514.0f, labelFont (26.0f));
    centred (g, "OUTPUT", 637.0f, 514.0f, labelFont (26.0f));

    // ---- ATTACK / RELEASE, RATIO, METER
    centred (g, "ATTACK", 968.0f, 143.0f, labelFont());
    centred (g, "RELEASE", 968.0f, 357.0f, labelFont());
    sevensix::dotScale (g, { 968.0f, 232.0f }, 62.0f, 9, "1", "7", 84.0f, 23.0f);
    sevensix::dotScale (g, { 968.0f, 442.0f }, 62.0f, 9, "1", "7", 84.0f, 23.0f);
    centred (g, "RATIO", 1221.0f, 143.0f, labelFont());
    centred (g, "METER", 2041.0f, 169.0f, labelFont());

    // ---- lower strip
    centred (g, "AUTO MAKEUP", 166.0f, 645.0f, labelFont (24.0f, 0.0f));
    centred (g, "ANALOG", 536.0f, 645.0f, labelFont (24.0f, 0.02f));
    centred (g, "REVISION", 1093.0f, 645.0f, labelFont (24.0f, 0.02f));
    centred (g, "MIX", 1560.0f, 645.0f, labelFont (24.0f, 0.02f));
    centred (g, "TRIM", 1882.0f, 645.0f, labelFont (24.0f, 0.02f));
    sevensix::dotScale (g, { 1675.0f, 635.0f }, 58.0f, 9, "0", "100", 82.0f, 22.0f);
    sevensix::dotScale (g, { 2005.0f, 632.0f }, 58.0f, 9, juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + "18", "+18", 84.0f, 22.0f);
}

//==============================================================================
ExclaSevenSixEditor::ExclaSevenSixEditor (ExclaSevenSixProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const float startScale = proc.uiScale; // resized() overwrites uiScale while the size limits are applied
    setLookAndFeel (&laf);
    addAndMakeVisible (canvas);
    canvas.setOpaque (true);
    auto& vts = proc.apvts;

    canvas.addAndMakeVisible (header);
    header.onClick = [this] { showMenu(); };

    auto addKnob = [&] (SevenSixKnob& k, const char* id, double resetValue, const char* tip)
    {
        canvas.addAndMakeVisible (k);
        sliderAtts.push_back (std::make_unique<SliderAtt> (vts, id, k));
        k.setDoubleClickReturnValue (true, resetValue);
        k.setTooltip (tip);
        k.setPopupDisplayEnabled (true, true, this);
    };
    addKnob (inputKnob, SevenSixIDs::input, -30.0, "Input: how hard the compressor is driven. Turn it up for more compression. Shift-drag for fine control.");
    addKnob (outputKnob, SevenSixIDs::output, -18.0, "Output: level after the compression (Input -30 with Output -18 is unity).");
    addKnob (attackKnob, SevenSixIDs::attack, 3.0, "Attack: 1 is slowest (about 1 ms), 7 is fastest (about 40 us).");
    addKnob (releaseKnob, SevenSixIDs::release, 4.0, "Release: 1 is slowest (1 s), 7 is fastest (50 ms).");
    addKnob (mixKnob, SevenSixIDs::mix, 100.0, "Mix: blend of compressed and dry signal (parallel compression).");
    addKnob (trimKnob, SevenSixIDs::trim, 0.0, "Trim: final output level.");

    bindGroup (ratioGroup, SevenSixIDs::ratio, { "20", "12", "8", "4", "ALL" }, { 3, 2, 1, 0, 4 }, 22.0f);
    bindGroup (meterGroup, SevenSixIDs::meter, { "GR", "IN", "OUT" }, { 0, 1, 2 }, 22.0f);
    bindGroup (analogGroup, SevenSixIDs::analog, { "50 Hz", "60 Hz", "OFF" }, { 0, 1, 2 }, 21.0f);
    bindGroup (revisionGroup, SevenSixIDs::revision, { "BLUEY", "BLACKY" }, { 0, 1 }, 21.0f);
    ratioGroup.buttons[4]->setTooltip ("ALL: the all-buttons-in sound. Aggressive, over-compressing and gritty.");
    revisionGroup.buttons[0]->setTooltip ("Bluey: the early blue-stripe revision. More colour and noise.");
    revisionGroup.buttons[1]->setTooltip ("Blacky: the later low-noise black-face revision. Cleaner.");

    canvas.addAndMakeVisible (autoMakeup);
    autoAtt = std::make_unique<ButtonAtt> (vts, SevenSixIDs::autoMakeup, autoMakeup);
    autoMakeup.setTooltip ("Auto Makeup: Output follows Input so the level stays about the same");
    canvas.addAndMakeVisible (lamp);
    canvas.addAndMakeVisible (vu);
    canvas.addChildComponent (guide);

    layout();
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (kW / kH);
    setResizeLimits (760, 253, 1900, 633);
    setSize (juce::roundToInt (kW * startScale), juce::roundToInt (kH * startScale));
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

ExclaSevenSixEditor::~ExclaSevenSixEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ExclaSevenSixEditor::bindGroup (RadioGroup& grp, const char* paramId, juce::StringArray labels, std::vector<int> values, float px)
{
    grp.values = std::move (values);
    for (const auto& l : labels)
    {
        grp.buttons.push_back (std::make_unique<ChromeButton> (l, px, 800, 12.0f));
        canvas.addAndMakeVisible (*grp.buttons.back());
    }
    auto* g = &grp;
    grp.att = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (paramId), [g] (float v)
    {
        const int idx = juce::roundToInt (v);
        for (size_t i = 0; i < g->buttons.size(); ++i) g->buttons[i]->setToggleState (g->values[i] == idx, juce::dontSendNotification);
    });
    for (size_t i = 0; i < grp.buttons.size(); ++i)
        grp.buttons[i]->onClick = [g, i] { g->att->setValueAsCompleteGesture ((float) g->values[i]); };
    grp.att->sendInitialUpdate();
}

void ExclaSevenSixEditor::showMenu()
{
    juce::PopupMenu presets, size, menu;
    const auto names = ExclaSevenSixProcessor::presetNames();
    for (int i = 0; i < names.size(); ++i)
        presets.addItem (names[i], true, i == proc.getPresetIndex(), [this, i] { proc.applyPreset (i); });
    for (int pct : { 40, 52, 65, 80 })
        size.addItem (juce::String (pct) + "%", true, std::abs (proc.uiScale * 100.0f - (float) pct) < 1.0f,
                      [this, pct] { setSize (juce::roundToInt (kW * (float) pct / 100.0f), juce::roundToInt (kH * (float) pct / 100.0f)); });
    auto* comp = proc.apvts.getParameter (SevenSixIDs::comp);
    const bool compOn = comp->getValue() > 0.5f;
    menu.addSectionHeader ("EXCLA 76");
    menu.addSubMenu ("Presets", presets);
    menu.addItem ("Compression on", true, compOn, [comp, compOn]
    {
        comp->beginChangeGesture(); comp->setValueNotifyingHost (compOn ? 0.0f : 1.0f); comp->endChangeGesture();
    });
    menu.addItem ("Quick guide", [this] { guide.setVisible (true); guide.toFront (false); });
    menu.addSubMenu ("Interface size", size);
    menu.addSeparator();
    menu.addItem ("Reset to default", [this] { proc.applyPreset (0); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&header));
}

void ExclaSevenSixEditor::layout()
{
    header.setBounds (lockupBounds().withWidth (lockupBounds().getWidth() + 30.0f).toNearestInt());
    inputKnob.setBounds (111, 209, 242, 242);
    outputKnob.setBounds (516, 209, 242, 242);
    attackKnob.setBounds (917, 181, 102, 102);
    releaseKnob.setBounds (917, 391, 102, 102);
    const int ratioY[] = { 175, 245, 315, 385, 455 };
    for (int i = 0; i < 5; ++i) ratioGroup.buttons[(size_t) i]->setBounds (1163, ratioY[i], 117, 54);
    lamp.setBounds (1617, 121, 42, 42);
    vu.setBounds (1372, 185, 530, 287);
    const int meterY[] = { 206, 299, 387 };
    for (int i = 0; i < 3; ++i) meterGroup.buttons[(size_t) i]->setBounds (1982, meterY[i], 118, 56);

    autoMakeup.setBounds (280, 610, 103, 52);
    analogGroup.buttons[0]->setBounds (617, 610, 105, 54);
    analogGroup.buttons[1]->setBounds (725, 610, 107, 54);
    analogGroup.buttons[2]->setBounds (835, 610, 105, 54);
    revisionGroup.buttons[0]->setBounds (1177, 610, 126, 54);
    revisionGroup.buttons[1]->setBounds (1306, 610, 134, 54);
    mixKnob.setBounds (1628, 588, 94, 94);
    trimKnob.setBounds (1958, 585, 94, 94);
    guide.setBounds (0, 0, (int) kW, (int) kH);
}

void ExclaSevenSixEditor::resized()
{
    const float s = (float) getWidth() / kW;
    canvas.setBounds (0, 0, (int) kW, (int) kH);
    canvas.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}

void ExclaSevenSixEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.001, 0.1, (now - lastTick) * 0.001);
    lastTick = now;

    const float outPk = proc.outPeak.exchange (0.0f);
    proc.inPeak.store (0.0f);
    const bool bypassed = proc.apvts.getRawParameterValue (SevenSixIDs::bypass)->load() > 0.5f;
    lamp.setState (! bypassed, outPk > 0.999f, dt);

    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue (SevenSixIDs::meter)->load());
    vu.setMode (mode == 0 ? VUMeter76::Mode::GR : mode == 1 ? VUMeter76::Mode::Input : VUMeter76::Mode::Output);
    const double inSum = proc.inAvgSum.exchange (0.0), outSum = proc.outAvgSum.exchange (0.0);
    const int count = proc.avgCount.exchange (0);
    if (mode == 0) vuDb = bypassed ? 0.0f : -proc.grNow.load();
    else if (count > 0) vuDb = (float) excla::sevensix::Engine::vuFromAverage ((mode == 1 ? inSum : outSum) / count);
    vu.step (vuDb, dt);
}
