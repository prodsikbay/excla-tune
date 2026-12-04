#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kW = 1200.0f, kH = 800.0f;

    std::pair<juce::String, juce::String> fmtMs (double v) { return { juce::String (v, 1), "ms" }; }
    std::pair<juce::String, juce::String> fmtPct (double v) { return { juce::String (juce::roundToInt (v)), "%" }; }
    std::pair<juce::String, juce::String> fmtOffCents (double v) { return v < 0.5 ? std::pair<juce::String, juce::String> { "Off", "" } : std::pair<juce::String, juce::String> { juce::String (juce::roundToInt (v)), "c" }; }
    std::pair<juce::String, juce::String> fmtOffMs (double v) { return v < 0.5 ? std::pair<juce::String, juce::String> { "Off", "" } : std::pair<juce::String, juce::String> { juce::String (juce::roundToInt (v)), "ms" }; }
}

//==============================================================================
void TuneCanvas::paint (juce::Graphics& g)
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

void TuneCanvas::paintStatic (juce::Graphics& g)
{
    using namespace ui::draw;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff1f2f4), 0, 0, juce::Colour (0xffdadde1), 0, kH, false));
    g.fillRect (0.0f, 0.0f, kW, kH);

    // ---- header
    juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 8, { 0, 2 }).drawForRectangle (g, { 0, 0, 1200, 88 });
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfbfc), 0, 0, juce::Colour (0xffe3e6e9), 0, 88, false));
    g.fillRect (0.0f, 0.0f, kW, 88.0f);
    g.setColour (juce::Colour (0xffc9ced4)); g.fillRect (0.0f, 87.0f, kW, 1.0f);

    g.setColour (col::limeLo);
    const juce::PathStrokeType slash (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path s1, s2; s1.startNewSubPath (40, 33); s1.lineTo (32, 55); s2.startNewSubPath (52, 33); s2.lineTo (44, 55);
    g.strokePath (s1, slash); g.strokePath (s2, slash);
    text (g, "EXCLA AUDIO", { 68, 33, 240, 24 }, Fonts::mont (15.0f, 500, 0.28f), col::ink, juce::Justification::centredLeft);

    const auto fBold = Fonts::mont (44.0f, 800), fReg = Fonts::mont (44.0f, 400);
    const float w1 = juce::GlyphArrangement::getStringWidth (fBold, "EXCLA"), w2 = juce::GlyphArrangement::getStringWidth (fReg, " TUNE");
    const float tx = 600.0f - (w1 + w2) * 0.5f;
    text (g, "EXCLA", { tx, 8, w1 + 4, 54 }, fBold, col::ink, juce::Justification::centredLeft);
    text (g, " TUNE", { tx + w1, 8, w2 + 4, 54 }, fReg, col::ink, juce::Justification::centredLeft);
    const auto fSub = Fonts::inter (10.5f, 600, 0.34f);
    const float ws = juce::GlyphArrangement::getStringWidth (fSub, "REAL-TIME PITCH CORRECTION");
    text (g, "REAL-TIME PITCH CORRECTION", { 600 - ws * 0.5f - 4, 61, ws + 8, 16 }, fSub, col::inkSoft);
    g.setColour (juce::Colour (0xff8a9097));
    g.fillRect (600 - ws * 0.5f - 54, 69.0f, 40.0f, 1.0f);
    g.fillRect (600 + ws * 0.5f + 14, 69.0f, 40.0f, 1.0f);

    // ---- panels
    panel (g, { 20, 100, 340, 300 });
    panel (g, { 370, 100, 460, 300 });
    panel (g, { 840, 100, 340, 300 });
    panel (g, { 20, 410, 1160, 134 });
    panel (g, { 20, 552, 1160, 62 });
    panel (g, { 20, 624, 470, 156 });
    panel (g, { 500, 624, 420, 156 });
    panel (g, { 930, 624, 250, 156 });

    // ---- left panel labels
    label (g, "SPEED", 36, 110, 154);
    label (g, "NOTE TRANSITION", 190, 110, 154);
    {
        const auto f = Fonts::inter (13.0f, 700);
        const float w = juce::GlyphArrangement::getStringWidth (f, "TOLERANCE");
        text (g, "TOLERANCE", { 190 - w * 0.5f - 2, 265, w + 4, 18 }, f, col::ink);
        g.setColour (juce::Colour (0xffb9bfc6));
        g.fillRect (36.0f, 274.0f, 190 - w * 0.5f - 46, 1.0f);
        g.fillRect (190 + w * 0.5f + 10, 274.0f, 344 - (190 + w * 0.5f + 10), 1.0f);
    }
    label (g, "CENTS", 36, 287, 154, 10.5f);
    label (g, "TIME", 190, 287, 154, 10.5f);

    // ---- centre panel labels and meter scales
    const char* marks[7] = { "-0", "-6", "-12", "-18", "-24", "-30", "-40" };
    for (auto [x, name] : { std::pair<float, const char*> { 386, "IN" }, { 772, "OUT" } })
    {
        text (g, name, { x, 110, 50, 20 }, Fonts::inter (13.0f, 700), col::ink, juce::Justification::centredLeft);
        for (int i = 0; i < 7; ++i)
            text (g, marks[i], { x + 22, 136.0f + (float) i * (224.0f / 6.0f), 30, 12 }, Fonts::inter (10.0f, 600), col::inkSoft, juce::Justification::centredLeft);
    }

    // ---- right panel labels
    text (g, "CORRECTION AMOUNT", { 858, 110, 300, 22 }, Fonts::inter (14.0f, 700), col::ink, juce::Justification::centredLeft);
    g.setColour (col::divider);
    g.fillRect (858.0f, 245.0f, 304.0f, 1.0f);
    g.fillRect (858.0f, 307.0f, 304.0f, 1.0f);
    text (g, "VIBRATO", { 858, 250, 100, 18 }, Fonts::inter (13.0f, 700), col::ink, juce::Justification::centredLeft);
    text (g, "0%", { 932, 280, 40, 14 }, Fonts::inter (10.5f, 600), col::ink, juce::Justification::centredLeft);
    text (g, "200%", { 1046, 280, 40, 14 }, Fonts::inter (10.5f, 600), col::ink, juce::Justification::centredRight);
    text (g, "FORMANT PRESERVE", { 858, 314, 170, 18 }, Fonts::inter (13.0f, 700), col::ink, juce::Justification::centredLeft);

    // ---- voice row / scale / midi
    text (g, "RANGE / VOICE TYPE", { 38, 573, 180, 20 }, Fonts::inter (13.0f, 700), col::ink, juce::Justification::centredLeft);
    text (g, "SCALE", { 36, 636, 100, 20 }, Fonts::inter (13.0f, 700), col::ink, juce::Justification::centredLeft);

    {   // MIDI header with a small keyboard icon
        g.setColour (col::ink);
        g.drawRoundedRectangle (517, 641, 28, 16, 2, 1.6f);
        for (int i = 1; i < 6; ++i) g.fillRect (517.0f + (float) i * 4.7f, 641.0f, 1.0f, 16.0f);
        for (float bx : { 520.0f, 525.0f, 534.0f, 539.0f }) g.fillRect (bx, 641.0f, 3.0f, 9.0f);
        text (g, "MIDI INPUT / KEYBOARD", { 556, 639, 300, 20 }, Fonts::inter (13.0f, 700), col::ink, juce::Justification::centredLeft);
        g.setColour (col::divider);
        g.fillRect (516.0f, 670.0f, 388.0f, 1.0f);
        g.fillRect (624.0f, 680.0f, 1.0f, 84.0f);
        g.fillRect (732.0f, 680.0f, 1.0f, 84.0f);
        label (g, "REFERENCE TONE", 516, 678, 108, 10.5f);
        label (g, "TARGET PITCH", 624, 678, 108, 10.5f);
        label (g, "REFERENCE (Hz)", 732, 678, 172, 10.5f);
    }
}

//==============================================================================
void ExclaTuneEditor::Led::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (on) { g.setColour (col::lime.withAlpha (0.35f)); g.fillEllipse (r.expanded (0.5f)); }
    g.setColour (on ? col::lime : juce::Colour (0xffc7cbbf)); g.fillEllipse (r.reduced (1.5f));
    g.setColour (on ? juce::Colour (0xff7fa300) : juce::Colour (0xff9ea39a)); g.drawEllipse (r.reduced (1.5f), 1.0f);
}

ExclaTuneEditor::ExclaTuneEditor (ExclaTuneProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const float startScale = proc.uiScale; // resized() overwrites uiScale while the size limits are applied
    setLookAndFeel (&laf);
    addAndMakeVisible (canvas);
    canvas.setOpaque (true);

    auto& vts = proc.apvts;
    auto addKnob = [&] (Knob& k, const char* id, double resetValue)
    {
        canvas.addAndMakeVisible (k);
        sliderAtts.push_back (std::make_unique<SliderAtt> (vts, id, k));
        k.setDoubleClickReturnValue (true, resetValue);
    };
    addKnob (speedKnob, ParamIDs::speed, 15.0);
    addKnob (transitionKnob, ParamIDs::transition, 120.0);
    addKnob (tolCentsKnob, ParamIDs::tolCents, 0.0);
    addKnob (tolTimeKnob, ParamIDs::tolTime, 0.0);
    addKnob (correctionKnob, ParamIDs::correction, 100.0);
    addKnob (formantKnob, ParamIDs::formantAmount, 100.0);
    speedKnob.setTooltip ("Speed: how fast notes are pulled into tune. Shift-drag for fine control, double-click to reset.");
    transitionKnob.setTooltip ("Note transition: how fast the correction moves between notes.");
    tolCentsKnob.setTooltip ("Tolerance (cents): notes already this close are left alone.");
    tolTimeKnob.setTooltip ("Tolerance (time): notes shorter than this are left alone.");
    correctionKnob.setTooltip ("Correction amount: how far notes are pulled toward the target.");
    formantKnob.setTooltip ("Formant amount: how much of the voice's natural tone is kept when the pitch moves.");

    vibratoSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    vibratoSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    vibratoSlider.setDoubleClickReturnValue (true, 100.0);
    vibratoSlider.setTooltip ("Vibrato depth when Vibrato is on (0-200%).");
    canvas.addAndMakeVisible (vibratoSlider);
    sliderAtts.push_back (std::make_unique<SliderAtt> (vts, ParamIDs::vibratoDepth, vibratoSlider));

    speedPill      = std::make_unique<ValuePill> (speedKnob, fmtMs, 17.0f, 11.0f, 14.0f);
    transitionPill = std::make_unique<ValuePill> (transitionKnob, fmtMs, 17.0f, 11.0f, 14.0f);
    tolCentsPill   = std::make_unique<ValuePill> (tolCentsKnob, fmtOffCents, 13.0f, 10.0f, 8.0f);
    tolTimePill    = std::make_unique<ValuePill> (tolTimeKnob, fmtOffMs, 13.0f, 10.0f, 8.0f);
    correctionPill = std::make_unique<ValuePill> (correctionKnob, fmtPct, 24.0f, 13.0f, 10.0f);
    vibratoPill    = std::make_unique<ValuePill> (vibratoSlider, fmtPct, 16.0f, 11.0f, 9.0f);
    formantPill    = std::make_unique<ValuePill> (formantKnob, fmtPct, 16.0f, 11.0f, 9.0f);
    for (auto* pill : { speedPill.get(), transitionPill.get(), tolCentsPill.get(), tolTimePill.get(), correctionPill.get(), vibratoPill.get(), formantPill.get() })
        canvas.addAndMakeVisible (pill);

    for (auto [sw, id] : { std::pair<juce::Button*, const char*> { &vibratoSwitch, ParamIDs::vibrato }, { &formantSwitch, ParamIDs::formant },
                           { &groupButton, ParamIDs::groupOctaves }, { &receiveButton, ParamIDs::receive },
                           { &refToneButton, ParamIDs::refTone }, { &targetPitchButton, ParamIDs::targetPitch } })
    {
        sw->setClickingTogglesState (true);
        canvas.addAndMakeVisible (sw);
        buttonAtts.push_back (std::make_unique<ButtonAtt> (vts, id, *sw));
    }
    vibratoSwitch.setTooltip ("Vibrato: keep and scale the singer's own vibrato");
    formantSwitch.setTooltip ("Formant preserve: keep the voice's natural tone when the pitch moves");
    groupButton.setTooltip ("When on, clicking a key changes that note in every octave");
    receiveButton.setTooltip ("Follow scales sent from another EXCLA TUNE with Send to All");

    canvas.addAndMakeVisible (dial);
    canvas.addAndMakeVisible (inMeter);
    canvas.addAndMakeVisible (outMeter);

    keyboard.statusOf = [this] (int n) { return proc.getNoteStatus (n); };
    keyboard.onEdit = [this] (int n, bool bypass) { proc.editNote (n, bypass); keyboard.repaint(); };
    canvas.addAndMakeVisible (keyboard);
    canvas.addAndMakeVisible (octDown);
    canvas.addAndMakeVisible (octUp);
    octDown.onClick = [this] { keyboard.setStartOctave (keyboard.getStartOctave() - 1); };
    octUp.onClick = [this] { keyboard.setStartOctave (keyboard.getStartOctave() + 1); };

    addChoiceButtons (voiceButtons, ScaleInfo::voiceNames(), ParamIDs::voice, voiceAtt, 14.0f);
    addChoiceButtons (rootButtons, ScaleInfo::letterNames(), ParamIDs::rootLetter, rootAtt, 19.0f);

    // flat / sharp: toggles that return to natural when clicked again
    for (auto* t : { "flat", "sharp" })
    {
        auto* b = accidentalButtons.add (new ChromeButton (juce::String (juce::CharPointer_UTF8 (juce::String (t) == "flat" ? "\xe2\x99\xad" : "\xe2\x99\xaf")), 26.0f, 600));
        canvas.addAndMakeVisible (b);
    }
    accidentalAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (ParamIDs::rootAccidental), [this] (float v)
    {
        const int idx = juce::roundToInt (v);
        accidentalButtons[0]->setToggleState (idx == 0, juce::dontSendNotification);
        accidentalButtons[1]->setToggleState (idx == 2, juce::dontSendNotification);
    });
    accidentalButtons[0]->setTooltip ("Flat key root");
    accidentalButtons[1]->setTooltip ("Sharp key root");
    accidentalButtons[0]->onClick = [this] { accidentalAtt->setValueAsCompleteGesture (accidentalButtons[0]->getToggleState() ? 1.0f : 0.0f); };
    accidentalButtons[1]->onClick = [this] { accidentalAtt->setValueAsCompleteGesture (accidentalButtons[1]->getToggleState() ? 1.0f : 2.0f); };
    accidentalAtt->sendInitialUpdate();

    scaleBox.addItemList (ScaleInfo::names(), 1);
    scaleBox.setTooltip ("Scale. Editing keys switches this to User.");
    canvas.addAndMakeVisible (scaleBox);
    scaleAtt = std::make_unique<ComboAtt> (vts, ParamIDs::scale, scaleBox);

    canvas.addAndMakeVisible (refToneButton);
    canvas.addAndMakeVisible (targetPitchButton);
    canvas.addAndMakeVisible (hzStepper);
    hzAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (ParamIDs::refHz), [this] (float v) { hzStepper.setValue (v); });
    hzStepper.onGestureStart = [this] { hzAtt->beginGesture(); };
    hzStepper.onChange = [this] (float v) { hzAtt->setValueAsPartOfGesture (v); };
    hzStepper.onGestureEnd = [this] { hzAtt->endGesture(); };
    hzAtt->sendInitialUpdate();
    canvas.addAndMakeVisible (led);

    canvas.addAndMakeVisible (resetScaleButton);
    canvas.addAndMakeVisible (sendButton);
    resetScaleButton.setTooltip ("Reset the keyboard to the selected key and scale");
    sendButton.setTooltip ("Copy this key and scale to every EXCLA TUNE that has Receive on");
    resetScaleButton.onClick = [this] { proc.resetScale(); keyboard.repaint(); };
    sendButton.onClick = [this] { proc.sendScaleToAll(); };

    canvas.addAndMakeVisible (infoButton);
    canvas.addAndMakeVisible (menuButton);
    infoButton.onClick = [this] { info.setVisible (true); info.toFront (false); };
    menuButton.onClick = [this] { showMenu(); };
    canvas.addChildComponent (info);

    layout();

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (kW / kH);
    setResizeLimits (720, 480, 1800, 1200);
    setSize (juce::roundToInt (kW * startScale), juce::roundToInt (kH * startScale));
    startTimerHz (30);
}

ExclaTuneEditor::~ExclaTuneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ExclaTuneEditor::addChoiceButtons (juce::OwnedArray<ChromeButton>& buttons, const juce::StringArray& names, const char* paramId,
                                        std::unique_ptr<juce::ParameterAttachment>& attachment, float px)
{
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new ChromeButton (names[i], px, px < 16.0f ? 600 : 700));
        canvas.addAndMakeVisible (b);
    }
    auto* bp = &buttons;
    attachment = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (paramId), [bp] (float v)
    {
        for (int i = 0; i < bp->size(); ++i) (*bp)[i]->setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
    });
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->onClick = [&attachment, i] { attachment->setValueAsCompleteGesture ((float) i); };
    attachment->sendInitialUpdate();
}

void ExclaTuneEditor::layout()
{
    infoButton.setBounds (1082, 24, 40, 40);
    menuButton.setBounds (1132, 24, 40, 40);

    speedKnob.setBounds (67, 166, 92, 92);
    transitionKnob.setBounds (221, 166, 92, 92);
    speedPill->setBounds (65, 134, 96, 28);
    transitionPill->setBounds (219, 134, 96, 28);
    tolCentsKnob.setBounds (89, 305, 48, 48);
    tolTimeKnob.setBounds (243, 305, 48, 48);
    tolCentsPill->setBounds (77, 357, 72, 24);
    tolTimePill->setBounds (231, 357, 72, 24);

    dial.setBounds (462, 112, 276, 276);
    inMeter.setBounds (386, 136, 16, 236);
    outMeter.setBounds (772, 136, 16, 236);

    correctionKnob.setBounds (886, 138, 96, 96);
    correctionPill->setBounds (1038, 166, 96, 40);
    vibratoSwitch.setBounds (858, 271, 62, 26);
    vibratoSlider.setBounds (932, 256, 154, 24);
    vibratoPill->setBounds (1098, 257, 64, 34);
    formantSwitch.setBounds (858, 341, 62, 26);
    formantKnob.setBounds (1030, 315, 58, 58);
    formantPill->setBounds (1098, 327, 64, 34);

    octDown.setBounds (43, 425, 42, 104);
    keyboard.setBounds (93, 422, 1015, 110);
    octUp.setBounds (1115, 425, 42, 104);

    for (int i = 0; i < voiceButtons.size(); ++i) voiceButtons[i]->setBounds (228 + i * 134, 562, 122, 42);

    scaleBox.setBounds (36, 664, 314, 44);
    accidentalButtons[0]->setBounds (358, 664, 54, 44);
    accidentalButtons[1]->setBounds (420, 664, 54, 44);
    const float rw = (438.0f - 48.0f) / 7.0f;
    for (int i = 0; i < rootButtons.size(); ++i) rootButtons[i]->setBounds (juce::roundToInt (36.0f + (float) i * (rw + 8.0f)), 718, juce::roundToInt (rw), 44);

    refToneButton.setBounds (542, 697, 56, 56);
    targetPitchButton.setBounds (650, 697, 56, 56);
    hzStepper.setBounds (743, 703, 150, 46);
    led.setBounds (885, 642, 16, 16);

    resetScaleButton.setBounds (942, 636, 108, 61);
    sendButton.setBounds (1060, 636, 108, 61);
    groupButton.setBounds (942, 707, 108, 61);
    receiveButton.setBounds (1060, 707, 108, 61);

    info.setBounds (0, 0, (int) kW, (int) kH);
}

void ExclaTuneEditor::resized()
{
    const float s = (float) getWidth() / kW;
    canvas.setBounds (0, 0, (int) kW, (int) kH);
    canvas.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}

void ExclaTuneEditor::timerCallback()
{
    auto& m = proc.meters;
    inMeter.setLevel (m.inLevel.exchange (0.0f));
    outMeter.setLevel (m.outLevel.exchange (0.0f));
    const bool voiced = m.voiced.load();
    const int target = m.target.load();
    dial.setState (voiced && target >= 0, ScaleInfo::noteName (target), m.inCents.load(), m.outCents.load(), m.bypassed.load());
    keyboard.setLive (voiced ? target : -1, m.heldNote.load());

    // repaint the keyboard when the scale changes (edits, scale menu, key, received scales)
    uint64_t sig = 1469598103934665603ull;
    for (int i = 0; i < 128; ++i) sig = (sig ^ (uint64_t) proc.getNoteStatus (i)) * 1099511628211ull;
    if (sig != lastNotesSig) { lastNotesSig = sig; keyboard.repaint(); }

    const int mc = m.midiCounter.load();
    if (mc != lastMidiCounter) { lastMidiCounter = mc; ledFrames = 6; }
    const bool on = ledFrames > 0 || m.heldNote.load() >= 0;
    if (ledFrames > 0) --ledFrames;
    if (on != led.on) { led.on = on; led.repaint(); }
}

void ExclaTuneEditor::showMenu()
{
    juce::PopupMenu presets, size, menu;
    for (int i = 0; i < ExclaTuneProcessor::presetNames().size(); ++i)
        presets.addItem (ExclaTuneProcessor::presetNames()[i], [this, i] { proc.applyPreset (i); });
    for (int pct : { 70, 85, 100, 125 })
        size.addItem (juce::String (pct) + "%", true, std::abs (proc.uiScale * 100.0f - (float) pct) < 1.0f,
                      [this, pct] { setSize (juce::roundToInt (kW * (float) pct / 100.0f), juce::roundToInt (kH * (float) pct / 100.0f)); });
    menu.addSectionHeader ("EXCLA TUNE");
    menu.addSubMenu ("Presets", presets);
    menu.addSubMenu ("Interface size", size);
    menu.addSeparator();
    menu.addItem ("Reset scale to key", [this] { proc.resetScale(); keyboard.repaint(); });
    menu.addItem ("About and quick guide", [this] { info.setVisible (true); info.toFront (false); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
}
