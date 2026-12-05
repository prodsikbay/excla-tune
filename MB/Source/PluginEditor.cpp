#include "PluginEditor.h"

using namespace ui;
using excla::mb::kBands;

namespace
{
    constexpr float kW = ExclaMBEditor::kW, kH = ExclaMBEditor::kH;
    constexpr float kLockupX = 82.0f, kLogoWidth = 152.0f, kLogoBaseline = 48.0f; // the lockup sized to the design

    // strip centres across the band area (from the design)
    float stripCentre (int b) { static const float c[] = { 305.0f, 499.0f, 689.0f, 877.0f, 1064.0f, 1251.0f }; return c[juce::jlimit (0, kBands - 1, b)]; }

    void divider (juce::Graphics& g, float x0, float x1, float y)
    {
        g.setColour (juce::Colour (0xffc9ced4)); g.fillRect (x0, y, x1 - x0, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x0, y + 1.0f, x1 - x0, 1.0f);
    }
    void vdivider (juce::Graphics& g, float x, float y0, float y1)
    {
        g.setColour (juce::Colour (0xffcfd4d9)); g.fillRect (x, y0, 1.0f, y1 - y0);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x + 1.0f, y0, 1.0f, y1 - y0);
    }
    void centred (juce::Graphics& g, const juce::String& t, float cx, float baseline, const juce::Font& f, juce::Colour c = col::ink)
    {
        draw::textAt (g, t, cx - draw::textWidth (f, t) * 0.5f, baseline, f, c);
    }
}

//==============================================================================
void MBCanvas::paint (juce::Graphics& g)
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

void MBCanvas::paintStatic (juce::Graphics& g)
{
    using namespace ui::draw;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff1f2f4), 0, 0, juce::Colour (0xffdcdfe3), 0, kH, false));
    g.fillRect (0.0f, 0.0f, kW, kH);
    // header sheen
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.75f), 0, 0, juce::Colours::white.withAlpha (0.0f), 0, 100, false));
    g.fillRect (0.0f, 0.0f, kW, 100.0f);
    divider (g, 0, kW, 96.0f);

    // ---- header: the EXCLA AUDIO / EXCLA MB lockup (the same in every EXCLA plugin)
    {
        const float k = kLogoWidth / textWidth (Fonts::display (39.0f), "EXCLA");
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (k).translated (kLockupX, kLogoBaseline - 6.3f * k));
        brandLockup (g, 0.0f, 0.0f, "EXCLA MB");
        g.restoreState();
    }

    // ---- cards
    panel (g, { 14, 104, 182, 884 }, 22.0f);
    panel (g, { 202, 104, 1138, 884 }, 22.0f);
    panel (g, { 1348, 104, 174, 884 }, 22.0f);

    // ---- left column
    const auto fLabel = Fonts::inter (20.0f, 800, 0.02f);
    textAt (g, "MODE", 38, 165, fLabel, col::ink);
    divider (g, 34, 182, 306);
    textAt (g, "DETECT", 38, 348, fLabel, col::ink);
    divider (g, 34, 182, 430);
    textAt (g, "KNEE", 38, 469, fLabel, col::ink);
    divider (g, 34, 182, 553);

    // ---- band area dividers
    for (int b = 0; b < kBands - 1; ++b) vdivider (g, 0.5f * (stripCentre (b) + stripCentre (b + 1)) + 1.0f, 548.0f, 972.0f);

    // ---- output: label and the 0 to -36 dB scale
    centred (g, "OUTPUT", 1435, 160, fLabel);
    const auto fScale = Fonts::inter (17.0f, 700);
    const float marks[] = { 0, -3, -6, -12, -18, -24, -30, -36 };
    for (int i = 0; i < 8; ++i)
    {
        const float y = meterScale::yFor (marks[i]);
        centred (g, juce::String ((int) marks[i]), 1435, y + 6.5f, fScale);
        g.setColour (juce::Colour (0xff6b7178));
        g.fillRect (1406.0f, y - 0.75f, 9.0f, 1.5f);
        g.fillRect (1455.0f, y - 0.75f, 9.0f, 1.5f);
        if (i < 7)
        {
            const float ym = 0.5f * (y + meterScale::yFor (marks[i + 1]));
            g.setColour (juce::Colour (0xffa3a9b0));
            g.fillRect (1409.0f, ym - 0.5f, 5.0f, 1.0f);
            g.fillRect (1456.0f, ym - 0.5f, 5.0f, 1.0f);
        }
    }
    divider (g, 1366, 1504, 683);
    centred (g, "MIX", 1435, 738, fLabel);
}

//==============================================================================
BandStrip::BandStrip (ExclaMBProcessor& p, int bandIndex) : proc (p), band (bandIndex), header (bandIndex)
{
    auto& vts = proc.apvts;
    auto param = [&] (const char* name) { return vts.getParameter (MBIDs::band (band, name)); };
    onParam = param (MBIDs::on);

    addAndMakeVisible (header);
    header.onSelect = [this] { if (onSelect) onSelect (band); };
    header.onPower = [this]
    {
        onParam->beginChangeGesture();
        onParam->setValueNotifyingHost (onParam->getValue() > 0.5f ? 0.0f : 1.0f);
        onParam->endChangeGesture();
        refresh();
    };

    freqPill = std::make_unique<ParamPill> (*param (MBIDs::freq), 16.5f, ParamPill::Style::Inset, 9.0f);
    qPill = std::make_unique<ParamPill> (*param (MBIDs::q), 16.5f, ParamPill::Style::Inset, 9.0f);
    threshPill = std::make_unique<ParamPill> (*param (MBIDs::thresh), 17.5f, ParamPill::Style::Inset, 9.0f);
    rangePill = std::make_unique<ParamPill> (*param (MBIDs::range), 11.5f, ParamPill::Style::Inset, 7.0f);
    attackPill = std::make_unique<ParamPill> (*param (MBIDs::attack), 11.5f, ParamPill::Style::Inset, 7.0f);
    releasePill = std::make_unique<ParamPill> (*param (MBIDs::release), 11.5f, ParamPill::Style::Inset, 7.0f);
    freqPill->dragPixels = 500.0f;
    for (auto* pill : { freqPill.get(), qPill.get(), threshPill.get(), rangePill.get(), attackPill.get(), releasePill.get() }) addAndMakeVisible (pill);
    freqPill->setTooltip ("Band frequency. Drag up or down, scroll, or double-click to type (e.g. 2.5k).");
    qPill->setTooltip ("Q: the band's width. Higher is narrower.");

    addAndMakeVisible (solo);
    addAndMakeVisible (byp);
    solo.setTooltip ("Solo: hear only this band");
    byp.setTooltip ("Bypass this band's processing");
    soloAtt = std::make_unique<juce::ButtonParameterAttachment> (*param (MBIDs::solo), solo);
    bypAtt = std::make_unique<juce::ButtonParameterAttachment> (*param (MBIDs::bypass), byp);

    auto addKnob = [&] (Knob& k, const char* name, const char* tip)
    {
        addAndMakeVisible (k);
        sliderAtts.push_back (std::make_unique<SliderAtt> (vts, MBIDs::band (band, name), k));
        k.setDoubleClickReturnValue (true, param (name)->convertFrom0to1 (param (name)->getDefaultValue()));
        k.setTooltip (tip);
    };
    addKnob (thresh, MBIDs::thresh, "Threshold: the band's own level where it starts to act. Shift-drag for fine control, double-click to reset.");
    addKnob (range, MBIDs::range, "Range: the most the band can move. Negative compresses, positive expands upward.");
    addKnob (attack, MBIDs::attack, "Attack: how fast the band reacts.");
    addKnob (release, MBIDs::release, "Release: how fast the band recovers.");

    // clicking anything in the strip selects the band
    addMouseListener (this, true);
    refresh();
}

BandStrip::~BandStrip() { removeMouseListener (this); }

void BandStrip::setSelected (bool s)
{
    if (s != selected) { selected = s; header.setState (selected, bandOn); repaint(); }
}

void BandStrip::refresh()
{
    const bool on = onParam->getValue() > 0.5f;
    header.setState (selected, on);
    if (on != bandOn)
    {
        bandOn = on;
        for (auto* c : getChildren()) if (c != &header) c->setAlpha (on ? 1.0f : 0.4f);
        repaint();
    }
}

void BandStrip::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent != &header && onSelect) onSelect (band);
}

void BandStrip::paint (juce::Graphics& g)
{
    const juce::Colour ink = bandOn ? col::ink : col::ink.withAlpha (0.4f);
    const auto fLabel = Fonts::inter (14.5f, 700);
    auto centredText = [&] (const juce::String& t, float cx, float baseline, const juce::Font& f)
    {
        draw::textAt (g, t, cx - draw::textWidth (f, t) * 0.5f, baseline, f, ink);
    };
    centredText ("FREQ", 53, 79, fLabel);
    centredText ("Q", 142, 79, fLabel);
    centredText ("THRESH", 94, 304, Fonts::inter (15.0f, 700));
    const auto fSmall = Fonts::inter (11.5f, 700);
    centredText ("RANGE", 34, 379, fSmall);
    centredText ("ATTACK", 93, 379, fSmall);
    centredText ("RELEASE", 151, 379, fSmall);
}

void BandStrip::paintOverChildren (juce::Graphics& g)
{
    if (! selected) return;
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::lime.withAlpha (0.25f)); g.drawRoundedRectangle (r.reduced (1.0f), 17.0f, 4.0f);
    g.setColour (col::lime); g.drawRoundedRectangle (r, 18.0f, 1.6f);
}

void BandStrip::resized()
{
    header.setBounds (6, 4, 174, 42);
    freqPill->setBounds (8, 88, 90, 30);
    qPill->setBounds (108, 88, 68, 30);
    solo.setBounds (38, 144, 43, 28);
    byp.setBounds (92, 144, 60, 28);
    thresh.setBounds (44, 184, 100, 100);
    threshPill->setBounds (46, 314, 96, 30);
    const int cx[] = { 34, 93, 151 };
    Knob* small[] = { &range, &attack, &release };
    ParamPill* pills[] = { rangePill.get(), attackPill.get(), releasePill.get() };
    for (int i = 0; i < 3; ++i)
    {
        small[i]->setBounds (cx[i] - 24, 389, 48, 48);
        pills[i]->setBounds (cx[i] - 26, 443, 52, 25);
    }
}

//==============================================================================
ExclaMBEditor::ExclaMBEditor (ExclaMBProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const float startScale = proc.uiScale; // resized() overwrites uiScale while the size limits are applied
    selected = proc.selectedBand;
    setLookAndFeel (&laf);
    addAndMakeVisible (canvas);
    canvas.setOpaque (true);
    auto& vts = proc.apvts;

    // header
    presetBar.names = ExclaMBProcessor::presetNames();
    presetBar.currentIndex = [this] { return proc.getPresetIndex(); };
    presetBar.onChoose = [this] (int i) { proc.applyPreset (i); presetBar.repaint(); };
    canvas.addAndMakeVisible (presetBar);
    canvas.addAndMakeVisible (power);
    bypassAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (MBIDs::power),
        [this] (float v) { power.setToggleState (v < 0.5f, juce::dontSendNotification); });
    power.onClick = [this] { bypassAtt->setValueAsCompleteGesture (power.getToggleState() ? 0.0f : 1.0f); };
    bypassAtt->sendInitialUpdate();
    canvas.addAndMakeVisible (gear);
    gear.onClick = [this] { showSettingsMenu(); };

    // left column
    for (auto* b : { &multiBtn, &wideBtn }) canvas.addAndMakeVisible (b);
    multiBtn.setTooltip ("Multiband: each band listens to its own region (the C6's Split mode)");
    wideBtn.setTooltip ("Wideband: every band listens to the whole signal (the C6's Wide mode)");
    modeAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (MBIDs::mode), [this] (float v)
    {
        multiBtn.setToggleState (v < 0.5f, juce::dontSendNotification);
        wideBtn.setToggleState (v > 0.5f, juce::dontSendNotification);
    });
    multiBtn.onClick = [this] { modeAtt->setValueAsCompleteGesture (0.0f); };
    wideBtn.onClick = [this] { modeAtt->setValueAsCompleteGesture (1.0f); };
    modeAtt->sendInitialUpdate();

    detectBox = std::make_unique<ChoiceBox> (*vts.getParameter (MBIDs::detect));
    detectBox->setTooltip ("Detector: RMS follows loudness, Peak follows transients");
    canvas.addAndMakeVisible (*detectBox);
    kneePill = std::make_unique<ParamPill> (*vts.getParameter (MBIDs::knee), 21.0f, ParamPill::Style::Raised, 12.0f, true);
    kneePill->fontWeight = 600;
    kneePill->setTooltip ("Knee: 0 is hard, 1 is a soft, gradual start. Drag, scroll or use the arrows.");
    canvas.addAndMakeVisible (*kneePill);

    const MasterButton::Kind kinds[] = { MasterButton::Kind::Threshold, MasterButton::Kind::Gain, MasterButton::Kind::Range,
                                         MasterButton::Kind::Attack, MasterButton::Kind::Release };
    const char* ids[] = { MBIDs::thresh, MBIDs::gain, MBIDs::range, MBIDs::attack, MBIDs::release };
    for (int k = 0; k < 5; ++k)
    {
        std::vector<juce::RangedAudioParameter*> ps;
        for (int b = 0; b < kBands; ++b) ps.push_back (vts.getParameter (MBIDs::band (b, ids[k])));
        masters.push_back (std::make_unique<MasterButton> (kinds[k], ps));
        canvas.addAndMakeVisible (*masters.back());
    }

    // graph
    std::array<BandGraph::BandRefs, kBands> refs;
    for (int b = 0; b < kBands; ++b)
    {
        refs[(size_t) b].freq = vts.getParameter (MBIDs::band (b, MBIDs::freq));
        refs[(size_t) b].q = vts.getParameter (MBIDs::band (b, MBIDs::q));
        refs[(size_t) b].gain = vts.getParameter (MBIDs::band (b, MBIDs::gain));
        refs[(size_t) b].on = vts.getRawParameterValue (MBIDs::band (b, MBIDs::on));
        refs[(size_t) b].bypass = vts.getRawParameterValue (MBIDs::band (b, MBIDs::bypass));
        refs[(size_t) b].range = vts.getRawParameterValue (MBIDs::band (b, MBIDs::range));
    }
    graph = std::make_unique<BandGraph> (refs);
    graph->onSelect = [this] (int b) { select (b); };
    graph->setSampleRate (proc.getSampleRate());
    canvas.addAndMakeVisible (*graph);

    // bands
    for (int b = 0; b < kBands; ++b)
    {
        strips.push_back (std::make_unique<BandStrip> (proc, b));
        strips.back()->onSelect = [this] (int i) { select (i); };
        canvas.addAndMakeVisible (*strips.back());
    }

    // output
    canvas.addAndMakeVisible (meterL);
    canvas.addAndMakeVisible (meterR);
    outPill = std::make_unique<ParamPill> (*vts.getParameter (MBIDs::output), 20.0f, ParamPill::Style::Raised, 12.0f);
    outPill->setTooltip ("Output level. Drag up or down, scroll, or double-click to type.");
    canvas.addAndMakeVisible (*outPill);
    canvas.addAndMakeVisible (mixKnob);
    mixAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (vts, MBIDs::mix, mixKnob);
    mixKnob.setDoubleClickReturnValue (true, 100.0);
    mixKnob.setTooltip ("Mix: blend of processed and dry signal (parallel processing)");
    mixPill = std::make_unique<ParamPill> (*vts.getParameter (MBIDs::mix), 20.0f, ParamPill::Style::Raised, 12.0f);
    canvas.addAndMakeVisible (*mixPill);
    canvas.addChildComponent (guide);

    select (selected);
    layout();
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (kW / kH);
    setResizeLimits (691, 461, 1536, 1024);
    setSize (juce::roundToInt (kW * startScale), juce::roundToInt (kH * startScale));
    startTimerHz (30);
}

ExclaMBEditor::~ExclaMBEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ExclaMBEditor::select (int band)
{
    selected = juce::jlimit (0, kBands - 1, band);
    proc.selectedBand = selected;
    for (int b = 0; b < (int) strips.size(); ++b) strips[(size_t) b]->setSelected (b == selected);
    if (graph != nullptr) graph->setSelected (selected);
}

void ExclaMBEditor::showSettingsMenu()
{
    juce::PopupMenu size, menu;
    for (int pct : { 50, 62, 75, 90 })
        size.addItem (juce::String (pct) + "%", true, std::abs (proc.uiScale * 100.0f - (float) pct) < 1.0f,
                      [this, pct] { setSize (juce::roundToInt (kW * (float) pct / 100.0f), juce::roundToInt (kH * (float) pct / 100.0f)); });
    menu.addSectionHeader ("EXCLA MB");
    menu.addItem ("Quick guide", [this] { guide.setVisible (true); guide.toFront (false); });
    menu.addSubMenu ("Interface size", size);
    menu.addSeparator();
    menu.addItem ("Reset to default", [this] { proc.applyPreset (0); presetBar.repaint(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gear));
}

void ExclaMBEditor::layout()
{
    presetBar.setBounds (903, 18, 415, 56);
    power.setBounds (1356, 18, 64, 56);
    gear.setBounds (1436, 18, 62, 56);

    multiBtn.setBounds (31, 180, 154, 46);
    wideBtn.setBounds (31, 232, 154, 46);
    detectBox->setBounds (31, 362, 154, 47);
    kneePill->setBounds (31, 483, 154, 47);
    const int my[] = { 582, 652, 722, 792, 864 };
    for (int k = 0; k < 5; ++k) masters[(size_t) k]->setBounds (31, my[k], 154, 52);

    graph->setBounds (215, 120, 1108, 355);
    for (int b = 0; b < kBands; ++b)
        strips[(size_t) b]->setBounds (juce::roundToInt (stripCentre (b) - 94.0f), 493, 187, 486);

    meterL.setBounds (1369, 184, 28, 395);
    meterR.setBounds (1473, 184, 28, 395);
    outPill->setBounds (1369, 603, 132, 42);
    mixKnob.setBounds (1374, 746, 122, 122);
    mixPill->setBounds (1385, 876, 100, 37);
    guide.setBounds (0, 0, (int) kW, (int) kH);
}

void ExclaMBEditor::resized()
{
    const float s = (float) getWidth() / kW;
    canvas.setBounds (0, 0, (int) kW, (int) kH);
    canvas.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}

void ExclaMBEditor::timerCallback()
{
    meterL.setLevel (proc.outPeak[0].exchange (0.0f));
    meterR.setLevel (proc.outPeak[1].exchange (0.0f));
    proc.inPeak.store (0.0f);

    const bool active = proc.apvts.getRawParameterValue (MBIDs::power)->load() < 0.5f;
    std::array<float, kBands> ch {};
    for (int b = 0; b < kBands; ++b) ch[(size_t) b] = active ? proc.bandChange[(size_t) b].load() : 0.0f;
    graph->setChanges (ch);
    const int n = proc.readAnalyzer (scratch.data(), (int) scratch.size());
    graph->push (scratch.data(), n);
    graph->setSampleRate (proc.getSampleRate());
    graph->update();
    for (auto& s : strips) s->refresh();
    if (const int idx = proc.getPresetIndex(); idx != lastPreset) { lastPreset = idx; presetBar.repaint(); }
}
