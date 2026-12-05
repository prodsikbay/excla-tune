#include "PluginEditor.h"

using namespace ui;

namespace
{
    juce::String minus() { return juce::String::fromUTF8 ("\xe2\x88\x92"); }
    juce::String withMinus (const juce::String& t) { return t.startsWithChar ('-') ? minus() + t.substring (1) : t; }

    kit::KnobLook sideLook()
    {
        kit::KnobLook l; l.discScale = 0.72f; l.ringScale = 0.86f; l.arcWidth = 7.0f; l.pointerWidth = 5.0f; l.pointerFrom = 0.42f; l.pointerTo = 0.86f;
        return l;
    }
    kit::KnobLook bigLook()
    {
        kit::KnobLook l; l.discScale = 0.81f; l.ringScale = 0.91f; l.arcWidth = 13.0f; l.pointerWidth = 10.0f; l.pointerFrom = 0.42f; l.pointerTo = 0.86f;
        return l;
    }
    kit::KnobLook smallLook()
    {
        kit::KnobLook l; l.discScale = 0.75f; l.ringScale = 0.88f; l.arcWidth = 6.5f; l.pointerWidth = 4.5f; l.pointerFrom = 0.42f; l.pointerTo = 0.86f;
        return l;
    }

    enum Kind { Side, Big, Small };
    struct Spec { const char* id; float cx, cy; Kind kind; juce::String (*text) (float); const char* tip; };
    const Spec kSpecs[] = {
        { VerbIDs::mix,       128.0f, 232.0f, Side,  verbfmt::pct,  "MIX: the balance of dry and reverb (100 % = reverb only, for a send)" },
        { VerbIDs::predelay,  128.0f, 452.0f, Side,  verbfmt::ms,   "PREDELAY: a gap before the reverb starts (0 to 500 ms)" },
        { VerbIDs::decay,     401.0f, 350.0f, Big,   verbfmt::sec,  "DECAY: the reverb time (RT60, 0.2 to 70 s)" },
        { VerbIDs::highFreq,  669.0f, 265.0f, Small, verbfmt::hz,   "HighFreq: where the high shelf in the feedback starts" },
        { VerbIDs::highShelf, 845.0f, 265.0f, Small, verbfmt::db,   "HighShelf: how much the highs are cut on every pass (0 to -24 dB): the lower, the darker the tail" },
        { VerbIDs::bassFreq,  669.0f, 455.0f, Small, verbfmt::hz,   "BassFreq: the crossover for BassMult" },
        { VerbIDs::bassMult,  845.0f, 455.0f, Small, verbfmt::mult, "BassMult: the decay time below BassFreq, as a multiple of DECAY (0.25 to 4 X)" },
        { VerbIDs::size,      1050.0f, 265.0f, Small, verbfmt::pct, "Size: the size of the space (the delay lengths)" },
        { VerbIDs::attack,    1050.0f, 455.0f, Small, verbfmt::pct, "Attack: how slowly the reverb builds up (Ambience: reflections against tail; Nonlin: gated to reverse)" },
        { VerbIDs::early,     1245.0f, 265.0f, Small, verbfmt::pct, "Early diffusion: how quickly the echoes smear into a wash at the start" },
        { VerbIDs::late,      1245.0f, 455.0f, Small, verbfmt::pct, "Late diffusion: the density of the tail" },
        { VerbIDs::modRate,   1443.0f, 265.0f, Small, verbfmt::rate, "Mod rate: the speed of the modulation in the tail" },
        { VerbIDs::modDepth,  1443.0f, 455.0f, Small, verbfmt::pct, "Mod depth: the amount of modulation (chorus, random or chaotic, by mode)" },
        { VerbIDs::highCut,   1645.0f, 265.0f, Small, verbfmt::hz,  "HighCut: a low-pass on the reverb" },
        { VerbIDs::lowCut,    1645.0f, 455.0f, Small, verbfmt::hz,  "LowCut: a high-pass on the reverb" },
    };
}

//==============================================================================
ExclaVerbEditor::Control::Control (juce::RangedAudioParameter& p, kit::KnobLook look, std::function<juce::String (float)> text, float pillPx)
    : knob (look), att (p, knob), pill (p, pillPx, kit::ParamPill::Style::Raised, 16.0f)
{
    knob.setPopupDisplayEnabled (false, false, nullptr);
    knob.setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()));
    pill.textFor = std::move (text);
}

//==============================================================================
ExclaVerbEditor::ModeMenu::ModeMenu (juce::RangedAudioParameter& p)
    : param (p), att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); })
{
    att.sendInitialUpdate();
    setTooltip ("MODE: the reverb algorithm (22 of them)");
}

void ExclaVerbEditor::ModeMenu::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.42f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 9, { 0, 3 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe9ebee), 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    draw::text (g, excla::verb::kModes[juce::jlimit (0, excla::verb::kNumModes - 1, current)].name, r.withTrimmedRight (60.0f).withTrimmedLeft (20.0f),
                Fonts::inter (25.0f, 600), col::ink);
    const float cx = r.getRight() - 40.0f, cy = r.getCentreY();
    juce::Path v; v.startNewSubPath (cx - 10.0f, cy - 5.0f); v.lineTo (cx, cy + 5.0f); v.lineTo (cx + 10.0f, cy - 5.0f);
    g.setColour (col::ink); g.strokePath (v, { 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
}

void ExclaVerbEditor::ModeMenu::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m;
    for (int i = 0; i < excla::verb::kNumModes; ++i)
        m.addItem (excla::verb::kModes[i].name, true, i == current, [this, i] { att.setValueAsCompleteGesture ((float) i); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()).withMaximumNumColumns (2));
}

//==============================================================================
void ExclaVerbEditor::Description::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    draw::inset (g, r, 22.0f);
    const auto bold = Fonts::inter (25.0f, 700), reg = Fonts::inter (25.0f, 500);
    auto line = [&] (const juce::String& head, const juce::String& body, float baseline)
    {
        const juce::String h = head + ":";
        draw::textAt (g, h, 22.0f, baseline, bold, col::ink);
        draw::textAt (g, body, 22.0f + draw::textWidth (bold, h) + 8.0f, baseline, reg, col::ink);
    };
    const auto& md = excla::verb::kModes[juce::jlimit (0, excla::verb::kNumModes - 1, m)];
    const auto& co = excla::verb::kColors[juce::jlimit (0, excla::verb::kNumColors - 1, c)];
    line (md.name, md.desc, 42.0f);
    line (co.name, co.desc, 81.0f);
}

//==============================================================================
ExclaVerbEditor::ExclaVerbEditor (ExclaVerbProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      modeMenu (P (VerbIDs::mode)),
      colorSeg (P (VerbIDs::color), { "1970s", "1980s", "NOW" }, 24.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (const auto& s : kSpecs)
    {
        const auto look = s.kind == Big ? bigLook() : (s.kind == Side ? sideLook() : smallLook());
        auto fn = s.text;
        controls.push_back (std::make_unique<Control> (P (s.id), look, [fn] (float v) { return withMinus (fn (v)); }, 23.0f));
        auto& c = *controls.back();
        canvas.addAndMakeVisible (c.knob);
        canvas.addAndMakeVisible (c.pill);
        c.knob.setTooltip (s.tip);
    }
    canvas.addAndMakeVisible (modeMenu);
    colorSeg.radius = 18.0f;
    colorSeg.setTooltip ("COLOR: 1970s (10 kHz bandwidth, dark, noisy modulation), 1980s (full bandwidth, bright, noisy modulation) or NOW (clean)");
    canvas.addAndMakeVisible (colorSeg);
    canvas.addAndMakeVisible (description);

    attachHeader (proc.apvts, VerbIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); presets2.repaint(); });
    presetBar.fontPx = 26.0f;
    presets2.names = proc.presetNames();
    presets2.currentIndex = [this] { return proc.getPresetIndex(); };
    presets2.onChoose = [this] (int i) { proc.applyPreset (i); presets2.repaint(); presetBar.repaint(); };
    presets2.dividers = false; presets2.arrow = false; presets2.fontPx = 25.0f;
    canvas.addAndMakeVisible (presets2);

    guide.title = "EXCLA VERB";
    guide.subtitle = "VINTAGE ALGORITHMIC REVERB";
    guide.cardW = 1500.0f; guide.cardH = 760.0f; guide.headW = 200.0f;
    guide.lines = {
        "MODE  22 reverb algorithms: halls, plates, rooms, chambers, spaces, dirty and chaotic ones, Nonlin. The box at the bottom describes the one you pick.",
        "COLOR  1970s (10 kHz bandwidth, dark, noisy modulation), 1980s (full bandwidth, bright, noisy modulation) or NOW (clean).",
        "MIX  Dry against reverb; 100 % for a send. PREDELAY holds the reverb back (0 to 500 ms). DECAY is the reverb time (0.2 to 70 s).",
        "DAMPING  HighShelf cuts the highs above HighFreq on every pass (a darker tail); BassMult stretches or shortens the decay below BassFreq.",
        "SHAPE  Size sets the space; Attack the build-up (in Ambience the balance of reflections and tail, in Nonlin gated to reverse).",
        "DIFF / MOD / EQ  Early and late echo density; the modulation's rate and depth; HighCut and LowCut on the reverb only.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaVerbEditor::~ExclaVerbEditor() { stopTimer(); }

void ExclaVerbEditor::layout()
{
    presetBar.setBounds (1103, 16, 385, 72);
    power.setBounds (1553, 14, 80, 74);
    gear.setBounds (1665, 14, 80, 74);
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const auto& s = kSpecs[i];
        auto& c = *controls[i];
        const float box = s.kind == Big ? 290.0f : (s.kind == Side ? 116.0f : 104.0f);
        c.knob.setBounds (juce::Rectangle<float> (s.cx - box * 0.5f, s.cy - box * 0.5f, box, box).toNearestInt());
        if (s.kind == Big) c.pill.setBounds (333, 508, 138, 39);
        else if (s.kind == Side) c.pill.setBounds (juce::roundToInt (s.cx) - 67, s.cy < 300.0f ? 295 : 515, 135, 38);
        else c.pill.setBounds (juce::roundToInt (s.cx) - 67, s.cy < 300.0f ? 318 : 509, 135, 38);
    }
    modeMenu.setBounds (185, 605, 325, 62);
    colorSeg.setBounds (712, 605, 346, 62);
    presets2.setBounds (1262, 605, 455, 62);
    description.setBounds (52, 686, 1668, 112);
}

void ExclaVerbEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // the lime rails along the bottom
    g.setColour (col::glow.withAlpha (0.32f));
    g.fillRoundedRectangle (18.0f, 822.0f, 700.0f, 30.0f, 15.0f); g.fillRoundedRectangle (1056.0f, 822.0f, 700.0f, 30.0f, 15.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (22.0f, 826.0f, 692.0f, 22.0f, 11.0f); g.fillRoundedRectangle (1060.0f, 826.0f, 692.0f, 22.0f, 11.0f);

    kit::card (g, { 12.0f, 8.0f, 1750.0f, 92.0f }, 34.0f);
    kit::lockup (g, 67.0f, 50.0f, 171.0f, "EXCLA VERB");
    g.setColour (col::divider); g.fillRect (1522.0f, 28.0f, 1.5f, 48.0f);
    kit::card (g, { 12.0f, 106.0f, 1750.0f, 470.0f }, 34.0f);
    kit::card (g, { 12.0f, 586.0f, 1750.0f, 224.0f }, 34.0f);

    // the tab under the bottom card with the slashes
    {
        juce::Path tab;
        tab.startNewSubPath (676.0f, 800.0f);
        tab.lineTo (712.0f, 862.0f); tab.quadraticTo (722.0f, 878.0f, 744.0f, 878.0f);
        tab.lineTo (1030.0f, 878.0f); tab.quadraticTo (1052.0f, 878.0f, 1062.0f, 862.0f);
        tab.lineTo (1098.0f, 800.0f); tab.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 12, { 0, 5 }).drawForPath (g, tab);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeceef1), 0, 800.0f, juce::Colour (0xffe2e5e9), 0, 878.0f, false));
        g.fillPath (tab);
        g.setColour (juce::Colours::white); g.strokePath (tab, juce::PathStrokeType (1.0f));
        g.setColour (juce::Colour (0xffeceef1)); g.fillRect (677.0f, 796.0f, 420.0f, 14.0f);
    }
    kit::slashes (g, 824.0f, 823.0f, 34.0f, 32.0f, 12.0f, 3);

    // the group boxes
    struct Box { const char* title; float x, w; };
    const Box boxes[] = { { "DAMPING", 570.0f, 376.0f }, { "SHAPE", 958.0f, 184.0f }, { "DIFF", 1153.0f, 184.0f }, { "MOD", 1349.0f, 188.0f }, { "EQ", 1549.0f, 194.0f } };
    const auto tf = Fonts::inter (26.0f, 800);
    for (const auto& b : boxes)
    {
        kit::card (g, { b.x, 126.0f, b.w, 440.0f }, 26.0f);
        kit::centred (g, b.title, b.x + b.w * 0.5f, 166.0f, tf);
        kit::hDivider (g, b.x + 16.0f, b.x + b.w - 16.0f, 177.0f);
    }
    kit::centred (g, "MIX", 128.0f, 166.0f, tf);
    kit::centred (g, "PREDELAY", 128.0f, 379.0f, tf);
    kit::centred (g, "DECAY", 401.0f, 194.0f, tf);
    kit::vDivider (g, 233.0f, 148.0f, 542.0f);

    const auto lf = Fonts::inter (22.0f, 700);
    struct Label { const char* t; float cx; bool top; };
    const Label labels[] = { { "HighFreq", 669.0f, true }, { "HighShelf", 845.0f, true }, { "BassFreq", 669.0f, false }, { "BassMult", 845.0f, false },
                             { "Size", 1050.0f, true }, { "Attack", 1050.0f, false }, { "Early", 1245.0f, true }, { "Late", 1245.0f, false },
                             { "Rate", 1443.0f, true }, { "Depth", 1443.0f, false }, { "HighCut", 1645.0f, true }, { "LowCut", 1645.0f, false } };
    for (const auto& l : labels) kit::centred (g, l.t, l.cx, l.top ? 208.0f : 397.0f, lf);

    // the bottom strip
    kit::centred (g, "MODE", 112.0f, 645.0f, tf);
    kit::centred (g, "COLOR", 645.0f, 645.0f, tf);
    kit::centred (g, "PRESETS", 1178.0f, 645.0f, tf);
    kit::vDivider (g, 550.0f, 612.0f, 660.0f);
    kit::vDivider (g, 1072.0f, 612.0f, 660.0f);
}

void ExclaVerbEditor::timerCallback()
{
    description.set (juce::roundToInt (P (VerbIDs::mode).convertFrom0to1 (P (VerbIDs::mode).getValue())),
                     juce::roundToInt (P (VerbIDs::color).convertFrom0to1 (P (VerbIDs::color).getValue())));
    const int idx = proc.getPresetIndex();
    if (idx != lastPreset) presets2.repaint();
    refreshPresetName (idx);
}
