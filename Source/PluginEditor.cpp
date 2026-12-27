#include "PluginEditor.h"
#include "SandveilParameters.h"

#include <cmath>

namespace
{
constexpr int kUiWidth = 1740;
constexpr int kUiHeight = 800;
constexpr float kDefaultUiScale = 0.75f;
constexpr float kMinUiScale = 0.60f;
constexpr float kMaxUiScale = 1.0f;
constexpr int kDefaultWindowWidth = static_cast<int> (kUiWidth * kDefaultUiScale);
constexpr int kDefaultWindowHeight = static_cast<int> (kUiHeight * kDefaultUiScale);
constexpr int kPanelsY = 344;
constexpr int kPanelsH = 366;

namespace pal
{
const juce::Colour backgroundTop    { 0xff0a0c10 };
const juce::Colour backgroundBottom { 0xff141210 };
const juce::Colour panelTop         { 0xff191b20 };
const juce::Colour panelBottom      { 0xff101216 };
const juce::Colour border           { 0xff30323a };
const juce::Colour ivory            { 0xfff3ebdd };
const juce::Colour dim              { 0xff9e988d };
const juce::Colour faint            { 0xff646671 };
const juce::Colour gold             { 0xffe8b86d };
const juce::Colour amber            { 0xfff1c77f };
const juce::Colour sand             { 0xffffdfa6 };
const juce::Colour copper           { 0xffd89762 };
const juce::Colour cyan             { 0xff71d4cf };
const juce::Colour slate            { 0xff7599bb };
const juce::Colour ice              { 0xffb2e9ff };
const juce::Colour azure            { 0xff55b9ff };
const juce::Colour violet           { 0xff9b8cff };
const juce::Colour ink              { 0xff111317 };
}

juce::Font uiFont (const char* face, float height, int style = juce::Font::plain, float kerning = 0.0f)
{
    return juce::Font (juce::FontOptions (face, height, style).withKerningFactor (kerning));
}

uint64_t mix64 (uint64_t x) noexcept
{
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

float hashUnit (uint64_t x) noexcept
{
    return static_cast<float> (mix64 (x) >> 40) * (1.0f / 16777216.0f);
}

float paramUnit (const juce::AudioProcessorValueTreeState& state, const char* id)
{
    if (const auto* v = state.getRawParameterValue (id))
        return v->load();
    return 0.0f;
}

template <typename T>
float mapRange (T value, T a, T b, float c, float d) noexcept
{
    const float t = std::clamp ((value - a) / (b - a), static_cast<T> (0.0), static_cast<T> (1.0));
    return c + (d - c) * static_cast<float> (t);
}

juce::String lfString (const char* utf8)
{
    return juce::String::fromUTF8 (utf8);
}
} // namespace

//==============================================================================
SandveilLookAndFeel::SandveilLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff17191f));
    setColour (juce::PopupMenu::textColourId, pal::ivory);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pal::gold.withAlpha (0.88f));
    setColour (juce::PopupMenu::highlightedTextColourId, pal::ink);
    setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, pal::ivory);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, pal::gold);
    setColour (juce::Slider::textBoxTextColourId, pal::ivory);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, pal::gold.withAlpha (0.6f));
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1c1e25));
    setColour (juce::TooltipWindow::textColourId, pal::ivory);
    setColour (juce::TooltipWindow::outlineColourId, pal::gold.withAlpha (0.35f));
}

void SandveilLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                            float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    if (width <= 0 || height <= 0)
        return;
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float diameter = static_cast<float> (std::min (width, height));
    const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const float cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const float radius = std::max (12.0f, diameter * 0.5f - 7.0f);
    const float thickness = std::clamp (diameter * 0.052f, 3.2f, 5.2f);
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Fine radial ticks around the orbit.
    for (int i = 0; i <= 28; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * static_cast<float> (i) / 28.0f;
        const float inner = radius + thickness * 0.5f + 3.8f;
        const float outer = inner + ((i % 7 == 0) ? 3.7f : 1.9f);
        const float sx = std::sin (a), sy = -std::cos (a);
        g.setColour (pal::ivory.withAlpha ((i % 7 == 0) ? 0.25f : 0.10f));
        g.drawLine (cx + sx * inner, cy + sy * inner, cx + sx * outer, cy + sy * outer, 1.0f);
    }

    juce::Path track;
    track.addCentredArc (cx, cy, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff050608).withAlpha (0.7f));
    g.strokePath (track, juce::PathStrokeType (thickness + 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff2b2d35));
    g.strokePath (track, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.0005f)
    {
        juce::Path value;
        value.addCentredArc (cx, cy, radius, radius, 0.0f, startAngle, angle, true);
        g.setColour (accent.withAlpha (0.075f));
        g.strokePath (value, juce::PathStrokeType (thickness + 8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.withAlpha (0.13f));
        g.strokePath (value, juce::PathStrokeType (thickness + 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float s = std::sin (startAngle), c = -std::cos (startAngle);
        const float e = std::sin (angle), f = -std::cos (angle);
        const juce::ColourGradient arcGradient (accent.darker (0.14f), cx + s * radius, cy + c * radius,
                                                accent.interpolatedWith (pal::ivory, 0.42f), cx + e * radius, cy + f * radius, false);
        g.setGradientFill (arcGradient);
        g.strokePath (value, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float tx = cx + e * radius, ty = cy + f * radius;
        g.setColour (accent.withAlpha (0.19f));
        g.fillEllipse (tx - thickness * 1.55f, ty - thickness * 1.55f, thickness * 3.1f, thickness * 3.1f);
        g.setColour (accent.interpolatedWith (pal::ivory, 0.46f));
        g.fillEllipse (tx - thickness * 0.82f, ty - thickness * 0.82f, thickness * 1.64f, thickness * 1.64f);
        g.setColour (pal::ivory.withAlpha (0.9f));
        g.fillEllipse (tx - thickness * 0.28f, ty - thickness * 0.28f, thickness * 0.56f, thickness * 0.56f);
    }

    const float discRadius = std::max (8.0f, radius - thickness * 0.5f - 5.5f);
    juce::ColourGradient glass (juce::Colour (0xff252933), cx - discRadius * 0.30f, cy - discRadius * 0.42f,
                                juce::Colour (0xff090b0f), cx + discRadius * 0.26f, cy + discRadius * 0.54f, true);
    glass.addColour (0.48, juce::Colour (0xff15171d));
    g.setGradientFill (glass);
    g.fillEllipse (cx - discRadius, cy - discRadius, discRadius * 2.0f, discRadius * 2.0f);

    g.setColour (accent.withAlpha (0.18f));
    g.drawEllipse (cx - discRadius + 0.7f, cy - discRadius + 0.7f, discRadius * 2.0f - 1.4f, discRadius * 2.0f - 1.4f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.055f));
    juce::Path highlight;
    highlight.addCentredArc (cx, cy, discRadius * 0.7f, discRadius * 0.7f, 0.0f, 3.75f, 5.55f, true);
    g.strokePath (highlight, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // A very small engraved index dot at the current angle.
    const float ix = cx + std::sin (angle) * discRadius * 0.54f;
    const float iy = cy - std::cos (angle) * discRadius * 0.54f;
    g.setColour (accent.withAlpha (pos > 0.005f ? 0.55f : 0.22f));
    g.fillEllipse (ix - 1.55f, iy - 1.55f, 3.1f, 3.1f);
}

void SandveilLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                        int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.7f);
    juce::ColourGradient fill (juce::Colour (0xff1b1e25), 0.0f, 0.0f, juce::Colour (0xff101217), 0.0f, bounds.getBottom(), false);
    if (isButtonDown)
        fill = juce::ColourGradient (juce::Colour (0xff242831), 0.0f, 0.0f, juce::Colour (0xff14171d), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (box.hasKeyboardFocus (true) ? pal::gold.withAlpha (0.7f) : pal::gold.withAlpha (0.28f));
    g.drawRoundedRectangle (bounds, 10.0f, 1.05f);
    g.setColour (pal::ivory.withAlpha (0.045f));
    g.drawHorizontalLine (1, 12, width - 12);

    const float ax = static_cast<float> (width) - 21.0f;
    const float ay = static_cast<float> (height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath (ax - 4.2f, ay - 2.0f);
    chevron.lineTo (ax, ay + 2.3f);
    chevron.lineTo (ax + 4.2f, ay - 2.0f);
    g.setColour (pal::gold);
    g.strokePath (chevron, juce::PathStrokeType (1.65f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void SandveilLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                            bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.7f);
    const bool on = button.getToggleState();
    juce::Colour base = on ? pal::gold : juce::Colour (0xff15171d);
    if (down)
        base = base.darker (0.12f);
    else if (highlighted)
        base = on ? base.brighter (0.08f) : juce::Colour (0xff1d2028);
    g.setColour (base);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (on ? pal::ivory.withAlpha (0.34f) : pal::gold.withAlpha (0.30f));
    g.drawRoundedRectangle (bounds, 10.0f, 1.0f);
    g.setFont (uiFont ("Segoe UI", 9.8f, juce::Font::bold, 0.14f));
    g.setColour (on ? pal::ink : pal::ivory.withAlpha (0.78f));
    g.drawText (button.getButtonText().toUpperCase(), bounds, juce::Justification::centred, false);
}

void SandveilLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (juce::Colours::transparentBlack);
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (1.0f);
    g.setColour (juce::Colour (0xff17191f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (pal::gold.withAlpha (0.32f));
    g.drawRoundedRectangle (r, 9.0f, 1.0f);
}

juce::Font SandveilLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return uiFont ("Segoe UI", 12.0f, juce::Font::bold, 0.11f);
}

juce::Font SandveilLookAndFeel::getPopupMenuFont()
{
    return uiFont ("Segoe UI", 12.0f, juce::Font::plain, 0.035f);
}

juce::Font SandveilLookAndFeel::getLabelFont (juce::Label&)
{
    return uiFont ("Segoe UI", 11.4f, juce::Font::plain, 0.015f);
}

//==============================================================================
SandveilAudioProcessorEditor::SandveilAudioProcessorEditor (SandveilAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processor_ (p), tooltip_ (this, 850)
{
    setLookAndFeel (&lookAndFeel_);

    presetBox_.setTooltip ("Factory atmosphere");
    int id = 1;
    for (const auto& program : sandveil::factoryPrograms())
        presetBox_.addItem (program.name, id++);
    presetBox_.setSelectedId (1, juce::dontSendNotification);
    presetBox_.setWantsKeyboardFocus (false);
    presetBox_.onChange = [this]
    {
        const int index = presetBox_.getSelectedId() - 1;
        if (index >= 0)
        {
            if (detailOpen_)
                setDetailOpen (false);
            processor_.setCurrentProgram (index);
        }
    };
    addAndMakeVisible (presetBox_);

    bypassButton_.setButtonText ("BYPASS");
    bypassButton_.setTooltip ("Bypass the processed pathway; latency remains compensated by the host");
    bypassButton_.setClickingTogglesState (true);
    bypassButton_.setWantsKeyboardFocus (false);
    addAndMakeVisible (bypassButton_);
    bypassAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor_.getAPVTS(), sandveil::pidBypass, bypassButton_);

    detailButton_.setButtonText ("PER-BAND");
    detailButton_.setTooltip ("Open the 16-band periodic grain designer. Default is one uniform setting for all bands.");
    detailButton_.setClickingTogglesState (false);
    detailButton_.setWantsKeyboardFocus (false);
    detailButton_.onClick = [this] { setDetailOpen (! detailOpen_); };
    addAndMakeVisible (detailButton_);
    unifyButton_.setButtonText ("UNIFY ALL");
    unifyButton_.setTooltip ("Copy Band 01's periodic settings to every band and return to the uniform macro.");
    unifyButton_.setClickingTogglesState (false);
    unifyButton_.setWantsKeyboardFocus (false);
    unifyButton_.onClick = [this] { unifyPulseBands(); };
    addChildComponent (unifyButton_);

    const std::array<const char*, 18> tips {
        "Master dry / wet balance of the veil.",
        "Level of H: the original phase-coherent, harmonic-like partials.",
        "Level of N2: stochastic air with the residual's spectrum and band loudness.",
        "Phase-confidence gate for H. Higher values send more of the spectrum into regenerated air.",
        "SHEEN: original high-frequency tilt of the regenerated air only (rolled in from 600 Hz). Positive values sound finer, sandy, brighter.",
        "Stereo width of regenerated N2. Does not alter the harmonic core's imaging.",
        "Depth of the side high-frequency mosaic. Zero bypasses the block layer exactly.",
        "Nominal time length of each mosaic cell, in milliseconds.",
        "Percentage of mosaic cells that remain open. Lower values leave more dark gaps.",
        "Frequency where the side mosaic starts. Gate rows snap to the 16-band filter bank.",
        "Final output trim after reconstruction and protection.",
        "Fast Env Depth: how strongly N's fast 16-band loudness envelope sculpts N2. 100% is the original tracking; 0% uses only spectral shaping; 200% exaggerates fast grain.",
        "Synth Grain: adds a fast amplitude envelope generated from scratch per band, for smooth passages that lack natural grain. 0% is off.",
        "Grain Rate: average speed of the synthetic grain envelope in Hz. Lower values give larger, slower grains; higher values give finer, faster sand.",
        "HARM EQ: a simple one-knob tilt EQ on the harmonic core H only. 0 dB is flat. Positive = brighter (boost above 1 kHz, ease lows); negative = warmer (fuller lows, softer highs). Up to +/-12 dB at the extremes.",
        "AIR EQ: a simple one-knob tilt EQ on the regenerated breath N2 only. 0 dB is flat. Positive = brighter glass air; negative = darker, weightier air. Independent from SHEEN and from HARM EQ.",
        "PERIODIC FREQ: frequency of the regular synthetic fast-envelope pulses, 1-1000 Hz. Each pulse is a smooth, narrow grain bell. Lower = slower bigger gusts, higher = fine flutter. Independent of RATE (the random scatter).",
        "PERIODIC DEPTH: how deeply the periodic grain envelope gates N2, 0-100%. 0% is exact bypass. Works alone at GRAIN=0 or layered with random GRAIN. Use PER-BAND for a different frequency/depth in each of 16 bands."
    };

    auto& apvts = processor_.getAPVTS();
    for (int i = 0; i < 18; ++i)
    {
        auto slider = std::make_unique<juce::Slider>();
        slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 22);
        slider->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider->setColour (juce::Slider::rotarySliderFillColourId, accentFor (i));
        slider->setColour (juce::Slider::rotarySliderOutlineColourId, pal::border);
        slider->setColour (juce::Slider::textBoxTextColourId, pal::ivory);
        slider->setColour (juce::Slider::thumbColourId, pal::ivory);
        slider->setTooltip (tips[static_cast<size_t> (i)]);
        slider->setWantsKeyboardFocus (false);
        if (auto* parameter = apvts.getParameter (sandveil::factoryIds()[static_cast<size_t> (i)]))
        {
            const float plainDefault = parameter->convertFrom0to1 (parameter->getDefaultValue());
            slider->setDoubleClickReturnValue (true, plainDefault);
        }
        addAndMakeVisible (*slider);
        attachments_[static_cast<size_t> (i)] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, sandveil::factoryIds()[static_cast<size_t> (i)], *slider);
        sliders_[static_cast<size_t> (i)] = std::move (slider);
    }

    // Detailed per-band periodic designer: 16 rate + 16 depth rotary controls.
    // Hidden until PER-BAND is opened; all are real automatable host parameters.
    for (int k = 0; k < 16; ++k)
    {
        auto makeDetail = [&] (bool rate) -> std::unique_ptr<juce::Slider>
        {
            auto slider = std::make_unique<juce::Slider>();
            slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
            slider->setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
            slider->setColour (juce::Slider::rotarySliderFillColourId, rate ? pal::copper.interpolatedWith (pal::gold, 0.30f) : pal::ice.interpolatedWith (pal::copper, 0.28f));
            slider->setColour (juce::Slider::rotarySliderOutlineColourId, pal::border);
            slider->setColour (juce::Slider::textBoxTextColourId, pal::ivory);
            slider->setColour (juce::Slider::thumbColourId, pal::ivory);
            slider->setTooltip (rate ? "Band " + juce::String (k + 1) + " periodic grain frequency, 1-1000 Hz."
                                     : "Band " + juce::String (k + 1) + " periodic grain depth, 0-100%.");
            slider->setDoubleClickReturnValue (true, rate ? 12.0 : 0.0);
            slider->setWantsKeyboardFocus (false);
            addChildComponent (*slider);
            return slider;
        };
        detailRate_[static_cast<size_t> (k)] = makeDetail (true);
        detailDepth_[static_cast<size_t> (k)] = makeDetail (false);
        detailRateAttachment_[static_cast<size_t> (k)] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, sandveil::pulseBandId (true, k), *detailRate_[static_cast<size_t> (k)]);
        detailDepthAttachment_[static_cast<size_t> (k)] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts, sandveil::pulseBandId (false, k), *detailDepth_[static_cast<size_t> (k)]);
    }

    // The artwork is laid out on a fixed 1740 x 800 canvas. The editor presents
    // that canvas at 75% by default and can be resized by the host from 60% to
    // 100%, keeping the aspect ratio, so the whole effect fits smaller screens.
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (kUiWidth * kMinUiScale),
                     juce::roundToInt (kUiHeight * kMinUiScale),
                     juce::roundToInt (kUiWidth * kMaxUiScale),
                     juce::roundToInt (kUiHeight * kMaxUiScale));
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio (static_cast<double> (kUiWidth) / static_cast<double> (kUiHeight));
    setSize (kDefaultWindowWidth, kDefaultWindowHeight);
    startTimerHz (30);
}

SandveilAudioProcessorEditor::~SandveilAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::String SandveilAudioProcessorEditor::titleFor (int i) const
{
    static const char* names[18] {
        "MIX", "CORE", "AIR", "COHERENCE", "SHEEN", "WIDTH",
        "MOSAIC", "BLOCK", "DENSITY", "FROM", "OUTPUT",
        "ENV DEPTH", "GRAIN", "RATE", "HARM EQ", "AIR EQ", "P.FREQ", "P.DEPTH"
    };
    return names[static_cast<size_t> (juce::jlimit (0, 17, i))];
}

juce::Colour SandveilAudioProcessorEditor::accentFor (int i) const
{
    if (i == 1 || i == 3)
        return i == 1 ? pal::amber : pal::gold;
    if (i == 2 || i == 4 || i == 5)
        return i == 4 ? pal::sand : pal::ivory.interpolatedWith (pal::gold, 0.26f);
    if (i == 6 || i == 7 || i == 8 || i == 9)
        return i == 9 ? pal::cyan.interpolatedWith (pal::ivory, 0.16f) : pal::cyan;
    if (i == 11 || i == 12 || i == 13)
        return i == 12 ? pal::copper : (i == 11 ? pal::copper.interpolatedWith (pal::ivory, 0.24f)
                                                 : pal::copper.interpolatedWith (pal::gold, 0.42f));
    if (i == 14)
        return pal::amber.interpolatedWith (pal::ivory, 0.24f);
    if (i == 15)
        return pal::ice.interpolatedWith (pal::sand, 0.22f);
    if (i == 16)
        return pal::copper.interpolatedWith (pal::gold, 0.35f);
    if (i == 17)
        return pal::ice.interpolatedWith (pal::copper, 0.32f);
    return i == 0 ? pal::gold : pal::ivory.interpolatedWith (pal::sand, 0.35f);
}

void SandveilAudioProcessorEditor::resized()
{
    // Controls keep their design-space bounds. Their affine transform maps
    // both painting and mouse input into the smaller host-facing window.
    uiScaleX_ = static_cast<float> (getWidth()) / static_cast<float> (kUiWidth);
    uiScaleY_ = static_cast<float> (getHeight()) / static_cast<float> (kUiHeight);
    const auto uiTransform = juce::AffineTransform::scale (uiScaleX_, uiScaleY_);
    presetBox_.setTransform (uiTransform);
    bypassButton_.setTransform (uiTransform);
    detailButton_.setTransform (uiTransform);
    unifyButton_.setTransform (uiTransform);
    for (auto& slider : sliders_)
        slider->setTransform (uiTransform);
    for (auto& slider : detailRate_)
        slider->setTransform (uiTransform);
    for (auto& slider : detailDepth_)
        slider->setTransform (uiTransform);

    presetBox_.setBounds (1312, 46, 300, 38);
    bypassButton_.setBounds (1624, 47, 82, 36);

    // 01 HARMONIC CORE
    sliders_[1]->setBounds (34 + 16, kPanelsY + 86, 84, 124);
    sliders_[3]->setBounds (34 + 108, kPanelsY + 86, 84, 124);
    sliders_[14]->setBounds (34 + 200, kPanelsY + 86, 84, 124);
    // 02 RECONSTRUCTED AIR
    sliders_[2]->setBounds (346 + 14, kPanelsY + 86, 78, 124);
    sliders_[4]->setBounds (346 + 98, kPanelsY + 86, 78, 124);
    sliders_[5]->setBounds (346 + 182, kPanelsY + 86, 78, 124);
    sliders_[15]->setBounds (346 + 266, kPanelsY + 86, 78, 124);
    // 03 GRAIN SCULPT / full-band synthetic fast envelopes
    sliders_[11]->setBounds (718 + 20, kPanelsY + 86, 80, 124);
    sliders_[12]->setBounds (718 + 110, kPanelsY + 86, 80, 124);
    sliders_[13]->setBounds (718 + 200, kPanelsY + 86, 80, 124);
    sliders_[16]->setBounds (718 + 290, kPanelsY + 86, 80, 124);
    sliders_[17]->setBounds (718 + 380, kPanelsY + 86, 80, 124);
    // 04 SIDE MOSAIC
    sliders_[6]->setBounds (1210 + 18, kPanelsY + 82, 120, 102);
    sliders_[7]->setBounds (1210 + 182, kPanelsY + 82, 120, 102);
    sliders_[8]->setBounds (1210 + 18, kPanelsY + 210, 120, 102);
    sliders_[9]->setBounds (1210 + 182, kPanelsY + 210, 120, 102);
    // MASTER
    sliders_[0]->setBounds (1542 + 25, kPanelsY + 82, 114, 120);
    sliders_[10]->setBounds (1542 + 25, kPanelsY + 228, 114, 122);

    if (detailOpen_)
    {
        detailButton_.setBounds (kUiWidth - 34 - 88, kPanelsY + 18, 88, 28);
        unifyButton_.setBounds (kUiWidth - 34 - 88 - 12 - 120, kPanelsY + 18, 120, 28);
    }
    else
    {
        detailButton_.setBounds (718 + 480 - 20 - 100, kPanelsY + 13, 100, 26);
        unifyButton_.setVisible (false);
    }
    const float cardLeft = 58.0f;
    const float cardWidth = static_cast<float> (kUiWidth - 116) / 16.0f;
    for (int k = 0; k < 16; ++k)
    {
        const int cx = static_cast<int> (std::lround (cardLeft + static_cast<float> (k) * cardWidth + (cardWidth - 80.0f) * 0.5f));
        detailRate_[static_cast<size_t> (k)]->setBounds (cx, kPanelsY + 116, 80, 94);
        detailDepth_[static_cast<size_t> (k)]->setBounds (cx, kPanelsY + 230, 80, 94);
    }
}

void SandveilAudioProcessorEditor::setDetailOpen (bool open)
{
    auto& state = processor_.getAPVTS();
    auto setPlain = [&state] (const char* id, float plain)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    };

    if (open && ! detailOpen_ && paramUnit (state, sandveil::pidPulseLink) > 0.5f)
    {
        // Seed every band from the current uniform macro before unlinking, so
        // opening the detail view never jumps the sound.
        const float rate = paramUnit (state, sandveil::pidPulseRate);
        const float depth = paramUnit (state, sandveil::pidPulseDepth);
        for (int k = 0; k < 16; ++k)
        {
            setPlain (sandveil::pulseBandId (true, k), rate);
            setPlain (sandveil::pulseBandId (false, k), depth);
        }
        if (auto* link = state.getParameter (sandveil::pidPulseLink))
            link->setValueNotifyingHost (0.0f);
    }

    detailOpen_ = open;
    const bool linked = paramUnit (state, sandveil::pidPulseLink) > 0.5f;
    for (int i = 0; i < 18; ++i)
    {
        sliders_[static_cast<size_t> (i)]->setVisible (! open);
        sliders_[static_cast<size_t> (i)]->setEnabled (! open && (linked || (i != 16 && i != 17)));
    }
    for (int k = 0; k < 16; ++k)
    {
        detailRate_[static_cast<size_t> (k)]->setVisible (open);
        detailDepth_[static_cast<size_t> (k)]->setVisible (open);
    }
    unifyButton_.setVisible (open);
    detailButton_.setButtonText (open ? "BACK" : (linked ? "PER-BAND" : "BAND EDIT"));
    detailButton_.setToggleState (open || ! linked, juce::dontSendNotification);
    resized();
    repaint();
}

void SandveilAudioProcessorEditor::unifyPulseBands()
{
    auto& state = processor_.getAPVTS();
    auto setPlain = [&state] (const char* id, float plain)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    };
    // Band 01 is the reference when collapsing a detailed design back to one
    // macro. This makes the collapse explicit and easy to predict.
    const float rate = paramUnit (state, sandveil::pulseBandId (true, 0));
    const float depth = paramUnit (state, sandveil::pulseBandId (false, 0));
    setPlain (sandveil::pidPulseRate, rate);
    setPlain (sandveil::pidPulseDepth, depth);
    for (int k = 0; k < 16; ++k)
    {
        setPlain (sandveil::pulseBandId (true, k), rate);
        setPlain (sandveil::pulseBandId (false, k), depth);
    }
    if (auto* link = state.getParameter (sandveil::pidPulseLink))
        link->setValueNotifyingHost (1.0f);
    detailOpen_ = true; // force setDetailOpen to run its visibility path as a close
    setDetailOpen (false);
}

void SandveilAudioProcessorEditor::timerCallback()
{
    ++phaseTick_;
    temperature_ += 0.04f;
    const int wanted = processor_.getCurrentProgram() + 1;
    if (presetBox_.getSelectedId() != wanted)
        presetBox_.setSelectedId (wanted, juce::dontSendNotification);
    if (! detailOpen_)
    {
        const bool linked = paramUnit (processor_.getAPVTS(), sandveil::pidPulseLink) > 0.5f;
        detailButton_.setButtonText (linked ? "PER-BAND" : "BAND EDIT");
        detailButton_.setToggleState (! linked, juce::dontSendNotification);
        sliders_[16]->setEnabled (linked);
        sliders_[17]->setEnabled (linked);
    }
    repaint();
}

void SandveilAudioProcessorEditor::paintBackground (juce::Graphics& g)
{
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (kUiWidth), static_cast<float> (kUiHeight));
    g.setGradientFill (juce::ColourGradient (pal::backgroundTop, 0.0f, 0.0f, pal::backgroundBottom, 0.0f, b.getBottom(), false));
    g.fillRect (b);

    g.setGradientFill (juce::ColourGradient (pal::gold.withAlpha (0.055f), 90.0f, 80.0f,
                                             juce::Colours::transparentBlack, 650.0f, 80.0f, true));
    g.fillRect (0.0f, 0.0f, 760.0f, 360.0f);
    g.setGradientFill (juce::ColourGradient (pal::cyan.withAlpha (0.045f), 1180.0f, 510.0f,
                                             juce::Colours::transparentBlack, 1700.0f, 510.0f, true));
    g.fillRect (620.0f, 240.0f, 940.0f, 560.0f);
    g.setGradientFill (juce::ColourGradient (pal::copper.withAlpha (0.038f), 730.0f, 500.0f,
                                             juce::Colours::transparentBlack, 1030.0f, 500.0f, true));
    g.fillRect (560.0f, 320.0f, 500.0f, 420.0f);

    // A barely visible field of dust gives the dark ground a paper-like tooth.
    for (int i = 0; i < 150; ++i)
    {
        const uint64_t seed = static_cast<uint64_t> (i + 1) * 0x9e3779b97f4a7c15ULL;
        const float x = hashUnit (seed) * static_cast<float> (kUiWidth);
        const float y = hashUnit (seed ^ 0xabcdef1234567890ULL) * static_cast<float> (kUiHeight);
        const float a = 0.018f + 0.032f * hashUnit (seed ^ 0x1234abcd5678ef90ULL);
        g.setColour ((i % 3 == 0 ? pal::gold : pal::ivory).withAlpha (a));
        g.fillEllipse (x, y, 1.15f, 1.15f);
    }
}

void SandveilAudioProcessorEditor::paintHeader (juce::Graphics& g)
{
    g.setColour (pal::ivory);
    g.setFont (uiFont ("Bahnschrift", 46.0f, juce::Font::bold, 0.12f));
    g.drawText ("SANDVEIL", 39, 19, 400, 58, juce::Justification::centredLeft, false);

    g.setFont (uiFont ("Microsoft YaHei UI", 14.0f, juce::Font::bold, 0.06f));
    g.setColour (pal::gold.withAlpha (0.94f));
    g.drawText (lfString (u8"谱相气声重建器"), 41, 75, 118, 21, juce::Justification::centredLeft, false);
    g.setColour (pal::dim.withAlpha (0.82f));
    g.setFont (uiFont ("Segoe UI", 9.4f, juce::Font::bold, 0.16f));
    g.drawText ("SPECTRAL AIR RECONSTRUCTOR", 158, 78, 260, 16, juce::Justification::centredLeft, false);

    g.setColour (pal::gold.withAlpha (0.035f));
    g.fillRoundedRectangle (38.0f, 100.0f, static_cast<float> (kUiWidth - 72), 1.0f, 0.5f);
    g.setColour (pal::gold.withAlpha (0.52f));
    g.fillRoundedRectangle (40.0f, 100.0f, 98.0f, 1.2f, 0.6f);

    g.setColour (pal::ivory.withAlpha (0.45f));
    g.setFont (uiFont ("Georgia", 15.2f, juce::Font::italic, 0.015f));
    g.drawText ("breath, re-imagined.", 478, 49, 250, 28, juce::Justification::centred, false);

    g.setColour (pal::dim.withAlpha (0.85f));
    g.setFont (uiFont ("Segoe UI", 8.7f, juce::Font::bold, 0.17f));
    g.drawText ("FACTORY ATMOSPHERE", 1315, 26, 292, 14, juce::Justification::centredLeft, false);
    g.drawText ("VST3  /  v1.2.0", 1624, 24, 82, 14, juce::Justification::centred, false);
}

void SandveilAudioProcessorEditor::paintHero (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto rf = area.toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff151b28), rf.getX(), rf.getY(),
                                             juce::Colour (0xff070910), rf.getBottomRight().x, rf.getBottom(), false));
    g.fillRoundedRectangle (rf, 18.0f);

    g.setGradientFill (juce::ColourGradient (pal::azure.withAlpha (0.085f), 430.0f, 222.0f,
                                             juce::Colours::transparentBlack, 790.0f, 222.0f, true));
    g.fillRoundedRectangle (rf.reduced (1.5f), 17.0f);
    g.setGradientFill (juce::ColourGradient (pal::gold.withAlpha (0.07f), 650.0f, 235.0f,
                                             juce::Colours::transparentBlack, 990.0f, 235.0f, true));
    g.fillRoundedRectangle (rf.reduced (1.5f), 17.0f);
    g.setGradientFill (juce::ColourGradient (pal::cyan.withAlpha (0.09f), 1180.0f, 238.0f,
                                             juce::Colours::transparentBlack, 1550.0f, 238.0f, true));
    g.fillRoundedRectangle (rf.reduced (1.5f), 17.0f);
    // No clip on the spectrum layers: loud input is deliberately allowed to
    // break through the hero roof and wash over the header above it.
    g.saveState();

    // Heading and legend.
    g.setColour (pal::ivory.withAlpha (0.94f));
    g.setFont (uiFont ("Segoe UI", 9.8f, juce::Font::bold, 0.16f));
    g.drawText ("SPECTRAL FIELD", 59, 131, 150, 16, juce::Justification::centredLeft, false);
    g.setColour (pal::ice.withAlpha (0.68f));
    g.drawText ("/  INPUT SPECTRUM  >  H + N  >  N2  >  FULL-BAND GRAIN OUT", 186, 131, 400, 16, juce::Justification::centredLeft, false);

    struct Legend { const char* label; juce::Colour colour; };
    const std::array<Legend, 4> legend {{
        { "INPUT  X", pal::azure }, { "H  CORE", pal::amber },
        { "N2  NOISE / GRAIN", pal::sand }, { "SIDE MOSAIC", pal::cyan }
    }};
    g.setFont (uiFont ("Segoe UI", 8.3f, juce::Font::bold, 0.105f));
    float legendX = static_cast<float> (area.getRight()) - 20.0f;
    for (int i = 3; i >= 0; --i)
    {
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), legend[static_cast<size_t> (i)].label);
        legendX -= tw;
        g.setColour (pal::ivory.withAlpha (0.78f));
        g.drawSingleLineText (legend[static_cast<size_t> (i)].label, static_cast<int> (std::lround (legendX)), 144);
        legendX -= 11.0f;
        g.setColour (legend[static_cast<size_t> (i)].colour.withAlpha (0.95f));
        g.fillEllipse (legendX - 2.5f, 138.0f, 5.0f, 5.0f);
        legendX -= 24.0f;
    }

    const auto& engine = processor_.getEngine();
    const auto& state = processor_.getAPVTS();
    const float sr = static_cast<float> (engine.getSampleRate());
    const float highF = std::min (20000.0f, sr * 0.46f);
    constexpr float lowF = 45.0f;
    const float x0 = 105.0f, x1 = static_cast<float> (area.getRight()) - 23.0f;
    const float yTop = 160.0f, yBase = 232.0f, yBottom = 294.0f;
    const float plotW = x1 - x0;
    const auto fx = [&] (float hz)
    {
        const float t = std::log (std::clamp (hz, lowF, highF) / lowF) / std::log (highF / lowF);
        return x0 + plotW * t;
    };
    const float tick = static_cast<float> (std::fmod (juce::Time::getMillisecondCounterHiRes() * 0.001, 7200.0));

    // Subtle frequency guides.
    const float guides[] { 100.0f, 300.0f, 1000.0f, 3000.0f, 10000.0f };
    for (const float f : guides)
    {
        const float x = fx (f);
        g.setColour (pal::ivory.withAlpha (0.032f));
        g.drawVerticalLine (static_cast<int> (std::lround (x)), yTop, yBottom + 2.0f);
        g.setColour (pal::dim.withAlpha (0.56f));
        g.setFont (uiFont ("Segoe UI", 8.4f, juce::Font::plain, 0.045f));
        const juce::String label = f >= 1000.0f ? juce::String (static_cast<int> (f / 1000.0f)) + " kHz" : juce::String (static_cast<int> (f)) + " Hz";
        g.drawText (label, static_cast<int> (x) - 34, 301, 68, 14, juce::Justification::centred, false);
    }
    for (int i = 0; i <= 4; ++i)
    {
        const float y = yTop + (yBottom - yTop) * static_cast<float> (i) / 4.0f;
        g.setColour (pal::ivory.withAlpha (i == 4 ? 0.0f : 0.026f));
        g.drawHorizontalLine (static_cast<int> (std::lround (y)), x0, x1);
    }

    // 1. The untouched input spectrum X: a glacial-blue aurora with live peak
    // halos and spectrum ribs. This comes directly from |STFT(input)|^2.
    std::array<float, 48> inputMeter {};
    for (int j = 0; j < 48; ++j)
        inputMeter[static_cast<size_t> (j)] = std::clamp (engine.getInputMeter (j), 0.0f, 1.0f);

    const float bandW = plotW / 48.0f;
    const auto rawHeight = [] (float value) noexcept
    {
        // Deliberately NO ceiling: a quiet band stays low, ordinary music
        // fills the stage, and loud peaks grow straight through the hero roof
        // and over the header. The curve is monotonic all the way to full scale.
        return std::pow (std::clamp (value, 0.0f, 1.0f), 0.52f) * 200.0f;
    };
    for (int j = 1; j < 47; ++j)
    {
        const float v = inputMeter[static_cast<size_t> (j)];
        if (v < 0.32f || v < inputMeter[static_cast<size_t> (j - 1)] || v < inputMeter[static_cast<size_t> (j + 1)])
            continue;
        const float px = x0 + (static_cast<float> (j) + 0.5f) * bandW;
        const float py = yBase - rawHeight (v);
        const float radius = 20.0f + 46.0f * v;
        juce::ColourGradient halo (pal::azure.withAlpha (0.17f * v + 0.035f), px, py,
                                   pal::violet.withAlpha (0.0f), px + radius, py, true);
        halo.addColour (0.36f, pal::ice.withAlpha (0.065f * v));
        g.setGradientFill (halo);
        g.fillEllipse (px - radius, py - radius * 0.74f, radius * 2.0f, radius * 1.48f);
    }

    // Fine spectrum ribs sit inside the glow like frozen light rays.
    for (int j = 0; j < 48; ++j)
    {
        const float v = inputMeter[static_cast<size_t> (j)];
        const float h = rawHeight (v);
        if (h < 1.4f)
            continue;
        const float x = x0 + (static_cast<float> (j) + 0.5f) * bandW;
        g.setGradientFill (juce::ColourGradient (pal::ice.withAlpha (0.13f * v + 0.025f), x, yBase - h,
                                                 pal::azure.withAlpha (0.0f), x, yBase, false));
        g.fillRoundedRectangle (x - bandW * 0.24f, yBase - h + 1.0f, bandW * 0.48f, h - 1.0f, 0.8f);
    }

    juce::Path inputContour, inputFilled;
    constexpr int spectrumPoints = 240;
    for (int i = 0; i <= spectrumPoints; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (spectrumPoints);
        const float p = t * 47.0f;
        const int j0 = juce::jlimit (0, 47, static_cast<int> (std::floor (p)));
        const int j1 = std::min (47, j0 + 1);
        const float v = inputMeter[static_cast<size_t> (j0)]
                      + (inputMeter[static_cast<size_t> (j1)] - inputMeter[static_cast<size_t> (j0)]) * (p - static_cast<float> (j0));
        const float x = x0 + t * plotW;
        const float y = yBase - rawHeight (v);
        if (i == 0)
        {
            inputContour.startNewSubPath (x, y);
            inputFilled.startNewSubPath (x, yBase);
            inputFilled.lineTo (x, y);
        }
        else
        {
            inputContour.lineTo (x, y);
            inputFilled.lineTo (x, y);
        }
    }
    inputFilled.lineTo (x1, yBase);
    inputFilled.closeSubPath();

    juce::ColourGradient inputFill (pal::ice.withAlpha (0.64f), 0.0f, yBase - 192.0f,
                                    pal::azure.withAlpha (0.045f), 0.0f, yBase + 1.0f, false);
    inputFill.addColour (0.24f, pal::ice.interpolatedWith (pal::azure, 0.34f).withAlpha (0.46f));
    inputFill.addColour (0.48f, pal::azure.withAlpha (0.32f));
    inputFill.addColour (0.72f, pal::azure.interpolatedWith (pal::violet, 0.38f).withAlpha (0.165f));
    inputFill.addColour (0.88f, pal::violet.withAlpha (0.085f));
    g.setGradientFill (inputFill);
    g.fillPath (inputFilled);
    g.setColour (pal::azure.withAlpha (0.085f));
    g.strokePath (inputContour, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (pal::azure.withAlpha (0.19f));
    g.strokePath (inputContour, juce::PathStrokeType (4.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (pal::ivory.interpolatedWith (pal::ice, 0.72f).withAlpha (0.94f));
    g.strokePath (inputContour, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 2. Residual N drawn as a cool, quiet dotted envelope below the baseline.
    for (int j = 0; j < 48; ++j)
    {
        const float val = engine.getResidualMeter (j);
        if (val <= 0.004f)
            continue;
        const float x = x0 + (static_cast<float> (j) + 0.5f) * bandW;
        const float height = 2.0f + std::pow (std::clamp (val, 0.0f, 1.0f), 1.35f) * 24.0f;
        g.setColour (pal::slate.interpolatedWith (pal::violet, 0.36f).withAlpha (0.22f + 0.40f * val));
        g.drawLine (x, yBase + 2.0f, x, yBase + 2.0f + height, 1.8f);
        g.setColour (pal::ice.withAlpha (0.24f + 0.42f * val));
        g.fillEllipse (x - 1.35f, yBase + 2.0f + height - 1.35f, 2.7f, 2.7f);
    }

    // 2. Side mosaic preview rows: deterministic cells in the high-side region.
    const float mosaicStrength = std::clamp (paramUnit (state, sandveil::pidMosaic) * 0.01f, 0.0f, 1.0f);
    const float blockMs = std::max (35.0f, paramUnit (state, sandveil::pidBlockMs));
    const float density = std::clamp (paramUnit (state, sandveil::pidDensity) * 0.01f, 0.25f, 1.0f);
    const float sideFrom = paramUnit (state, sandveil::pidSideFrom);
    const auto edges = engine.getBandEdgesHz();
    std::array<int, 16> gatedBands {};
    int gatedCount = 0;
    for (int k = 0; k < 16; ++k)
    {
        const double lower = std::max (20.0, edges[static_cast<size_t> (k)]);
        const double centre = std::sqrt (lower * edges[static_cast<size_t> (k + 1)]);
        if (centre >= static_cast<double> (sideFrom) && centre <= static_cast<double> (highF) * 1.45)
            gatedBands[static_cast<size_t> (gatedCount++)] = k;
    }

    if (mosaicStrength > 0.008f && gatedCount > 0)
    {
        const float msX = std::clamp (fx (sideFrom * 0.92f), x0 + 22.0f, x1 - 36.0f);
        const float cellW = std::clamp (blockMs * 0.31f, 13.0f, 36.0f);
        const int cols = std::max (1, static_cast<int> (std::ceil ((x1 - msX) / cellW)));
        const float actualW = (x1 - msX) / static_cast<float> (cols);
        const float rowH = (yBottom - yTop - 1.0f) / static_cast<float> (gatedCount);
        const int blocksPerHop = std::clamp (static_cast<int> (std::lround ((blockMs * 0.001f * sr) / static_cast<float> (engine.getHopSize()))), 1, 64);
        const uint64_t nowBlock = static_cast<uint64_t> (juce::Time::getMillisecondCounterHiRes() / std::max (1.0, static_cast<double> (blockMs)));
        for (int row = 0; row < gatedCount; ++row)
        {
            const int k = gatedBands[static_cast<size_t> (row)];
            const int rowKey = (k >= 12 && k <= 15) ? 12 + (k - 12) / 2 : k;
            const float y = yBottom - static_cast<float> (row + 1) * rowH;
            for (int col = 0; col < cols; ++col)
            {
                const uint64_t tBlock = nowBlock + static_cast<uint64_t> (1000 - cols + col);
                const uint64_t cell = (tBlock + 1000ULL) * 0x9e3779b97f4a7c15ULL
                                    ^ static_cast<uint64_t> (rowKey + 17) * 0xbf58476d1ce4e5b9ULL
                                    ^ static_cast<uint64_t> (blocksPerHop) * 0x94d049bb133111ebULL
                                    ^ 0x53414e445645494cULL;
                const float selector = hashUnit (cell ^ 0x1111222233334444ULL);
                const float nuance = hashUnit (cell ^ 0x5555666677778888ULL);
                const bool open = selector < density;
                const float rawGate = open ? (0.74f + 0.26f * nuance) : (0.06f + 0.16f * nuance);
                const float focus = mosaicStrength * rawGate;
                const juce::Rectangle<float> cellBounds (msX + static_cast<float> (col) * actualW + 1.15f, y + 1.25f,
                                                         actualW - 2.3f, rowH - 2.5f);
                if (cellBounds.getWidth() <= 1.0f || cellBounds.getHeight() <= 1.0f)
                    continue;
                const float pulse = 0.86f + 0.14f * std::sin (tick * (1.7f + 0.09f * static_cast<float> (row)) + static_cast<float> (col) * 0.71f);
                if (open)
                {
                    g.setColour (pal::cyan.withAlpha (0.036f * focus * pulse));
                    g.fillRoundedRectangle (cellBounds.expanded (2.2f, 2.0f), 4.2f);
                }
                g.setColour (pal::cyan.withAlpha ((0.024f + 0.105f * focus) * pulse));
                g.fillRoundedRectangle (cellBounds, 2.2f);
                g.setColour (pal::ice.interpolatedWith (pal::cyan, 0.54f).withAlpha ((0.06f + 0.38f * focus) * pulse));
                g.drawRoundedRectangle (cellBounds, 2.2f, open ? 1.05f : 0.8f);
            }
        }
    }

    // 3. Regenerated air N2 as a fast-diffusing sand fountain. Each particle is
    // re-emitted from its band's centre every ~0.45-1.25 s, fans out sideways
    // across (and slightly beyond) its band, and is thrown down and outward
    // toward the viewer. This is ~6x faster than the old gentle wobble.
    struct GrainSample { juce::Point<float> p; float age; };
    auto grainPosition = [&] (int k, float xa, float bw, float amp, float u1, float u2, float u3, float at) -> GrainSample
    {
        const float cycleRate = 0.80f + 1.42f * u3; // cycles per second -> 0.45..1.25 s per grain
        const float phase = at * cycleRate + u2 * 7.31f + u1 * 3.77f + static_cast<float> (k) * 0.173f;
        const float age = phase - std::floor (phase);
        const float centreX = xa + bw * 0.5f;
        const float spread = 0.34f + 0.94f * age;
        const float curl = std::sin (at * (5.1f + 4.2f * u2) + u1 * 6.283f + static_cast<float> (k)) * (0.65f + 2.6f * amp) * age;
        const float x = std::clamp (centreX + (u1 - 0.5f) * bw * spread + curl, x0 + 1.0f, x1 - 1.0f);
        const float throwDistance = std::pow (age, 0.72f) * (0.46f + 0.54f * amp) * (24.0f + 55.0f * u2);
        const float turbulence = std::sin (at * (4.3f + 3.6f * u1) + u2 * 5.7f + static_cast<float> (k) * 1.31f) * (0.55f + 2.1f * u3) * age;
        const float y = yBase + 3.5f + throwDistance + turbulence;
        return { { x, y }, age };
    };

    for (int k = 0; k < 16; ++k)
    {
        const float ampRaw = engine.getAirMeter (k);
        // The meter spans 72 dB; compress it for the stage so quiet high bands
        // still populate the sand lane. Zero air remains exactly empty.
        const float amp = std::pow (std::clamp (ampRaw / 0.37f, 0.0f, 1.0f), 0.72f);
        if (amp < 0.018f)
            continue;
        const float lowEdge = static_cast<float> (std::max (45.0, edges[static_cast<size_t> (k)]));
        const float highEdgeBand = static_cast<float> (std::min (static_cast<double> (highF), edges[static_cast<size_t> (k + 1)]));
        if (highEdgeBand <= lowEdge)
            continue;
        const float xa = fx (lowEdge), xb = fx (highEdgeBand);
        const float bw = std::max (0.8f, xb - xa);
        const float centre = std::sqrt (std::max (45.0, edges[static_cast<size_t> (k)]) * edges[static_cast<size_t> (k + 1)]);
        const float coolness = std::clamp ((centre - sideFrom) / 4500.0f, 0.0f, 1.0f);
        const int count = 15 + static_cast<int> (amp * 62.0f);
        for (int j = 0; j < count; ++j)
        {
            const uint64_t seed = static_cast<uint64_t> (k + 1) * 0x9e3779b97f4a7c15ULL
                                ^ static_cast<uint64_t> (j + 59) * 0xbf58476d1ce4e5b9ULL
                                ^ 0x53414e445645494cULL;
            const float u1 = hashUnit (seed ^ 0x1111222233334444ULL);
            const float u2 = hashUnit (seed ^ 0x5555666677778888ULL);
            const float u3 = hashUnit (seed ^ 0x9999aaaabbbbccccULL);
            const auto sample = grainPosition (k, xa, bw, amp, u1, u2, u3, tick);
            const auto& here = sample.p;
            if (here.y > yBottom + 1.0f || here.y < yBase + 2.5f)
                continue;
            const float radius = (0.63f + 1.48f * u3 * u3 + 0.38f * u3) * (0.70f + 0.64f * amp);
            const float twinkle = 0.78f + 0.22f * std::sin (tick * (4.6f + 4.0f * u1) + u1 * 12.0f + static_cast<float> (j));
            const float heat = std::clamp (coolness * (0.2f + 0.95f * u2) + 0.16f * static_cast<float> (k) / 15.0f, 0.0f, 1.0f);
            const juce::Colour grain = pal::sand.interpolatedWith (pal::gold, u1 * 0.52f)
                                          .interpolatedWith (pal::copper, 0.22f * heat)
                                          .interpolatedWith (pal::cyan, heat);
            const auto earlier = grainPosition (k, xa, bw, amp, u1, u2, u3, tick - 0.050f - 0.030f * u1);
            const float emerge = std::clamp ((here.y - (yBase + 2.5f)) / 10.0f, 0.0f, 1.0f);
            const float life = std::clamp ((yBottom + 4.0f - here.y) / 24.0f, 0.0f, 1.0f);
            const float coreAlpha = std::min (0.97f, (0.37f + 0.84f * u3 * amp) * twinkle * (0.50f + 0.50f * life) * (0.18f + 0.82f * emerge));
            if (radius > 1.12f)
            {
                g.setColour (grain.withAlpha (0.065f * coreAlpha));
                g.fillEllipse (here.x - radius * 2.8f, here.y - radius * 2.8f, radius * 5.6f, radius * 5.6f);
            }
            if (earlier.age < sample.age)
            {
                g.setColour (grain.withAlpha (coreAlpha * 0.37f));
                g.drawLine (earlier.p.x, earlier.p.y, here.x, here.y, std::max (0.75f, radius * 0.68f));
            }
            g.setColour (grain.withAlpha (coreAlpha));
            g.fillEllipse (here.x - radius, here.y - radius, radius * 2.0f, radius * 2.0f);
            if (u3 > 0.78f)
            {
                g.setColour (pal::ivory.withAlpha (coreAlpha * 0.78f));
                g.fillEllipse (here.x - radius * 0.35f, here.y - radius * 0.38f, radius * 0.7f, radius * 0.7f);
            }
        }
    }

    // 4. Harmonic core H: liquid gold riding inside the blue input spectrum.
    std::array<float, 48> hMeter {};
    for (int j = 0; j < 48; ++j)
        hMeter[static_cast<size_t> (j)] = std::clamp (engine.getHarmonicMeter (j), 0.0f, 1.0f);

    juce::Path contour, filled;
    constexpr int contourPoints = 144;
    for (int i = 0; i <= contourPoints; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (contourPoints);
        const float p = t * 47.0f;
        const int j0 = juce::jlimit (0, 47, static_cast<int> (std::floor (p)));
        const int j1 = std::min (47, j0 + 1);
        const float v = hMeter[static_cast<size_t> (j0)] + (hMeter[static_cast<size_t> (j1)] - hMeter[static_cast<size_t> (j0)]) * (p - static_cast<float> (j0));
        const float x = x0 + t * plotW;
        const float y = yBase - std::pow (v, 0.55f) * 180.0f;
        if (i == 0)
        {
            contour.startNewSubPath (x, y);
            filled.startNewSubPath (x, yBase);
            filled.lineTo (x, y);
        }
        else
        {
            contour.lineTo (x, y);
            filled.lineTo (x, y);
        }
    }
    filled.lineTo (x1, yBase);
    filled.closeSubPath();

    juce::ColourGradient harmonicFill (pal::gold.withAlpha (0.30f), 0.0f, yBase - 165.0f,
                                       pal::copper.withAlpha (0.008f), 0.0f, yBase + 1.0f, false);
    harmonicFill.addColour (0.40f, pal::gold.withAlpha (0.195f));
    harmonicFill.addColour (0.64f, pal::gold.withAlpha (0.09f));
    g.setGradientFill (harmonicFill);
    g.fillPath (filled);

    g.setColour (pal::gold.withAlpha (0.095f));
    g.strokePath (contour, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (pal::gold.withAlpha (0.24f));
    g.strokePath (contour, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (pal::amber.interpolatedWith (pal::ivory, 0.42f).withAlpha (0.98f));
    g.strokePath (contour, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 5. Full-band outward grains. The generator is NOT a high-frequency
    // effect: every one of the 48 log-spaced spectrum positions launches its
    // own rectangular grain. Lows glow ember/copper, mids molten gold, highs
    // ice/cyan. Grains rise through the blue input field or tumble forward
    // toward the viewer, grow, and dissolve. Flight is clipped to the hero so
    // it never blocks the controls below. Only the little held matrix on the
    // right belongs to the separate side-HF MOSAIC layer.
    {
        g.saveState();
        juce::Path flightClip;
        flightClip.addRoundedRectangle (rf.reduced (0.5f), 17.5f);
        g.reduceClipRegion (flightClip);
        auto smoothRamp = [] (float edge0, float edge1, float x) noexcept
        {
            const float t = std::clamp ((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };
        float liveAir = 0.0f;
        for (int k = 0; k < 16; ++k)
            liveAir = std::max (liveAir, engine.getAirMeter (k));
        const float grainPresence = std::pow (std::clamp (liveAir / 0.075f, 0.0f, 1.0f), 0.72f);
        constexpr int flyingCount = 48;
        for (int pass = 0; pass < 2; ++pass) // trails first, crisp pieces second
        {
            for (int id = 0; id < flyingCount; ++id)
            {
                if (grainPresence <= 0.002f)
                    continue;
                const uint64_t seed = static_cast<uint64_t> (id + 101) * 0x9e3779b97f4a7c15ULL ^ 0x5348415244533031ULL;
                const float ua = hashUnit (seed ^ 0x1111222233334444ULL);
                const float ub = hashUnit (seed ^ 0x5555666677778888ULL);
                const float uc = hashUnit (seed ^ 0x9999aaaabbbbccccULL);
                const float ud = hashUnit (seed ^ 0xddddeeeeffff0001ULL);
                const float ue = hashUnit (seed ^ 0x123456789abcdef0ULL);
                // Much faster flights: each shard lives ~1.05-2.1 s instead
                // of several seconds, sweeps farther, and grows faster.
                const float cycle = 1.25f + 1.25f * ua;
                const float rawPhase = std::fmod (tick / cycle + ub * 3.7f + 0.115f * static_cast<float> (id), 1.0f);
                constexpr float activePortion = 0.84f;
                if (rawPhase >= activePortion)
                    continue;
                const float q = rawPhase / activePortion;

                // One grain per log band-position, so the whole width is alive:
                // sub, bass, low-mid, mid, presence, brilliance (never HF only).
                const int meterBand = id % 48;
                const float spectralT = (static_cast<float> (meterBand) + 0.5f) / 48.0f;
                const float spawnX = x0 + (static_cast<float> (meterBand) + 0.5f) * bandW;
                const float donor = inputMeter[static_cast<size_t> (meterBand)];
                const float local = std::clamp (donor / 0.24f, 0.0f, 1.0f);
                const float outlineY = yBase - rawHeight (donor);
                const bool rising = ud < 0.34f;
                const float spawnY = rising ? yBase - (1.0f + 8.0f * ue) : outlineY + 1.0f;
                const float rise = 56.0f + 76.0f * ue;
                const float fall = 54.0f + 118.0f * ue;
                const float travelY = rising ? -rise : fall;
                const float sideways = (uc - 0.5f) * (rising ? 155.0f : 265.0f) * (0.55f + 0.45f * local);
                const float ease = std::pow (q, 1.26f);
                const float cx = spawnX + sideways * ease + std::sin (q * 6.4f + ua * 6.3f) * 11.0f * q;
                const float cy = spawnY + travelY * ease + std::sin (q * 5.2f + ub * 6.0f) * (rising ? 9.0f : 14.0f) * q;
                const float big = (id % 11 == 0) ? 1.34f : 1.0f;
                const float baseW = (11.0f + 25.0f * uc * (0.68f + 0.32f * local)) * big;
                const float baseH = (7.0f + 18.0f * ue * (0.72f + 0.28f * local)) * big;
                const float scale = 0.36f + 1.20f * q + 0.10f * std::sin (q * 4.1f + ue * 6.3f);
                const float w = baseW * scale;
                const float h = baseH * scale;
                if (w < 2.0f || h < 2.0f)
                    continue;
                const float rotation = (uc - 0.5f) * (rising ? 1.48f : 1.10f) * q + (ud - 0.5f) * 0.34f * std::sin (q * 5.4f + ue * 6.3f);
                const float fade = smoothRamp (0.0f, 0.10f, q) * (1.0f - smoothRamp (0.58f, 1.0f, q));
                const float launch = std::exp (-q * 3.1f);
                const float alpha = fade * grainPresence * (0.74f + 0.26f * local);
                juce::Colour base;
                if (spectralT < 0.34f)
                    base = pal::copper.darker (0.10f + 0.16f * ue).interpolatedWith (pal::gold, spectralT / 0.34f * 0.72f + 0.12f * uc);
                else if (spectralT < 0.64f)
                    base = pal::gold.interpolatedWith (pal::sand, (spectralT - 0.34f) / 0.30f * 0.72f).interpolatedWith (pal::ivory, 0.16f * ue);
                else
                    base = pal::azure.interpolatedWith (pal::cyan, 0.30f + 0.45f * ue)
                               .interpolatedWith (pal::ice, (spectralT - 0.64f) / 0.36f * 0.46f);
                const juce::Colour hot = pal::ivory.interpolatedWith (base, 0.34f);

                if (pass == 0)
                {
                    for (int ghost = 4; ghost >= 1; --ghost)
                    {
                        const float gq = std::max (0.0f, q - 0.052f * static_cast<float> (ghost) * (0.65f + 0.45f * ue));
                        const float ge = std::pow (gq, 1.26f);
                        const float gx = spawnX + sideways * ge + std::sin (gq * 6.4f + ua * 6.3f) * 11.0f * gq;
                        const float gy = spawnY + travelY * ge + std::sin (gq * 5.2f + ub * 6.0f) * (rising ? 9.0f : 14.0f) * gq;
                        const float gs = (0.36f + 1.20f * gq + 0.10f * std::sin (gq * 4.1f + ue * 6.3f)) / scale;
                        const auto ghostBounds = juce::Rectangle<float> (-w * gs * 0.5f, -h * gs * 0.5f, w * gs, h * gs);
                        const float ghostFade = smoothRamp (0.0f, 0.10f, gq) * (1.0f - smoothRamp (0.58f, 1.0f, gq));
                        const float ghostAlpha = grainPresence * (0.74f + 0.26f * local)
                                               * ghostFade * (0.125f - 0.023f * static_cast<float> (ghost));
                        if (ghostAlpha <= 0.001f)
                            continue;
                        g.saveState();
                        g.addTransform (juce::AffineTransform::rotation (rotation).translated (gx, gy));
                        g.setColour (base.withAlpha (ghostAlpha * 0.86f));
                        g.fillRoundedRectangle (ghostBounds, std::min (5.0f, gs * 2.5f));
                        g.setColour (hot.withAlpha (ghostAlpha * 1.15f));
                        g.drawRoundedRectangle (ghostBounds, std::min (5.0f, gs * 2.5f), 0.8f);
                        g.restoreState();
                    }
                    continue;
                }

                g.saveState();
                g.addTransform (juce::AffineTransform::rotation (rotation).translated (cx, cy));
                const float radius = std::clamp (std::min (w, h) * 0.17f, 1.3f, 5.2f);
                const auto body = juce::Rectangle<float> (-w * 0.5f, -h * 0.5f, w, h);
                // Outer light bloom and translucent glass body.
                g.setColour (base.withAlpha (alpha * (0.10f + 0.18f * launch)));
                g.fillRoundedRectangle (body.expanded (3.6f + 3.0f * launch), radius + 2.5f);
                g.setColour (base.withAlpha (alpha * 0.30f));
                g.fillRoundedRectangle (body, radius);
                juce::ColourGradient glass (hot.withAlpha (alpha * (0.40f + 0.25f * launch)), -w * 0.5f, -h * 0.5f,
                                            base.withAlpha (alpha * 0.10f), w * 0.5f, h * 0.5f, false);
                g.setGradientFill (glass);
                g.fillRoundedRectangle (body.reduced (std::min (1.8f, w * 0.10f)), std::max (0.8f, radius - 1.0f));
                g.setColour (hot.withAlpha (std::min (0.98f, alpha * (0.86f + 0.20f * launch))));
                g.drawRoundedRectangle (body, radius, 1.12f + 0.30f * launch);
                g.setColour (pal::ivory.withAlpha (alpha * 0.50f));
                g.drawLine (-w * 0.34f, -h * 0.38f, w * (0.02f + 0.26f * uc), -h * 0.38f, 0.78f);
                if (w > 12.0f && h > 11.0f)
                {
                    g.setColour (base.withAlpha (alpha * 0.26f));
                    g.drawRoundedRectangle (body.reduced (3.2f), std::max (0.8f, radius - 1.4f), 0.72f);
                }
                // A short wake of glowing sparks peels from the trailing edge.
                g.setColour (hot.withAlpha (alpha * 0.40f));
                g.fillEllipse (w * 0.34f, -h * 0.18f, 2.2f, 2.2f);
                g.setColour (base.withAlpha (alpha * 0.32f));
                g.fillEllipse (w * 0.46f, -h * 0.02f, 1.5f, 1.5f);
                g.restoreState();
            }
        }
        g.restoreState();
    }

    // Baseline and lane labels.
    g.setColour (pal::ivory.withAlpha (0.12f));
    g.drawHorizontalLine (static_cast<int> (yBase), x0, x1);

    const auto laneLabel = [&] (const juce::String& text, const juce::Colour& colour, float y)
    {
        g.setColour (colour.withAlpha (0.95f));
        g.fillEllipse (60.0f, y + 6.0f, 4.8f, 4.8f);
        g.setFont (uiFont ("Segoe UI", 10.3f, juce::Font::bold, 0.04f));
        g.setColour (colour.interpolatedWith (pal::ivory, 0.22f).withAlpha (0.9f));
        g.drawText (text, 70.0f, y, 28.0f, 18.0f, juce::Justification::centredLeft, false);
    };
    laneLabel ("H", pal::amber, yBase - 67.0f);
    laneLabel ("X", pal::ice, yBase - 85.0f);
    laneLabel ("N", pal::slate, yBase + 5.0f);
    laneLabel (lfString (u8"N₂"), pal::sand, yBase + 31.0f);

    // Frame and inner highlight.
    g.setColour (pal::ivory.withAlpha (0.115f));
    g.drawRoundedRectangle (rf.reduced (0.55f), 18.0f, 1.1f);
    g.setColour (pal::gold.withAlpha (0.46f));
    g.fillRoundedRectangle (rf.getX() + 26.0f, rf.getY() + 0.8f, 88.0f, 1.2f, 0.6f);
    g.restoreState();
}

void SandveilAudioProcessorEditor::paintModule (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour accent,
                                                const juce::String& index, const juce::String& title,
                                                const juce::String& subtitle, const juce::String& description)
{
    const auto r = area.toFloat();
    g.setGradientFill (juce::ColourGradient (pal::panelTop, r.getX(), r.getY(),
                                             pal::panelBottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 15.0f);
    g.setColour (pal::ivory.withAlpha (0.10f));
    g.drawRoundedRectangle (r.reduced (0.5f), 15.0f, 1.05f);
    g.setColour (accent.withAlpha (0.9f));
    g.fillRoundedRectangle (r.getX() + 18.0f, r.getY() + 1.0f, 34.0f, 1.9f, 0.9f);
    g.setColour (pal::ivory.withAlpha (0.035f));
    g.drawHorizontalLine (static_cast<int> (r.getY()) + 57, static_cast<int> (r.getX()) + 18,
                          static_cast<int> (r.getRight()) - 18);

    g.setColour (accent.withAlpha (0.9f));
    g.setFont (uiFont ("Segoe UI", 9.3f, juce::Font::bold, 0.08f));
    g.drawText (index, area.getX() + 18, area.getY() + 17, 26, 16, juce::Justification::centredLeft, false);
    g.setColour (pal::ivory.withAlpha (0.96f));
    g.setFont (uiFont ("Segoe UI", 12.0f, juce::Font::bold, 0.095f));
    g.drawText (title, area.getX() + 45, area.getY() + 15, area.getWidth() - 58, 19, juce::Justification::centredLeft, false);
    g.setColour (pal::dim.withAlpha (0.79f));
    g.setFont (uiFont ("Segoe UI", 8.2f, juce::Font::bold, 0.125f));
    g.drawText (subtitle, area.getX() + 19, area.getY() + 36, area.getWidth() - 36, 14, juce::Justification::centredLeft, false);

    if (description.isNotEmpty())
    {
        g.setColour (pal::dim.withAlpha (0.88f));
        if (index == "04")
        {
            g.setFont (uiFont ("Segoe UI", 9.7f, juce::Font::plain, 0.008f));
            g.drawFittedText (description, area.getX() + 17, area.getY() + 318, area.getWidth() - 34, 36,
                              juce::Justification::topLeft, 2, 0.9f);
        }
        else
        {
            g.setFont (uiFont ("Segoe UI", 10.25f, juce::Font::plain, 0.012f));
            g.drawFittedText (description, area.getX() + 17, area.getY() + 231, area.getWidth() - 34, 114,
                              juce::Justification::topLeft, 5, 0.96f);
        }
    }
}

void SandveilAudioProcessorEditor::paintFooter (juce::Graphics& g)
{
    const float y = 725.0f;
    juce::ColourGradient rule (pal::gold.withAlpha (0.0f), 34.0f, y, pal::gold.withAlpha (0.36f), 590.0f, y, false);
    rule.addColour (1.0, pal::gold.withAlpha (0.0f));
    g.setGradientFill (rule);
    g.fillRect (34.0f, y, static_cast<float> (kUiWidth - 68), 1.0f);

    g.setFont (uiFont ("Segoe UI", 8.6f, juce::Font::bold, 0.13f));
    g.setColour (pal::dim.withAlpha (0.74f));
    g.drawText ("SANDVEIL 1.2.0   /   WINDOWS x64 VST3   /   STEREO EFFECT", 36, 742, 480, 18,
                juce::Justification::centredLeft, false);

    const auto& engine = processor_.getEngine();
    const float rateKhz = static_cast<float> (engine.getSampleRate() / 1000.0);
    const float latencyMs = 1000.0f * static_cast<float> (engine.getLatencySamples()) / static_cast<float> (engine.getSampleRate());
    const juce::String telemetry = juce::String (rateKhz, 1) + " kHz   /   PDC " + juce::String (latencyMs, 1) + " ms   /   16 BANDS";
    g.setColour (pal::gold.withAlpha (0.62f));
    g.setFont (uiFont ("Segoe UI", 8.6f, juce::Font::bold, 0.11f));
    g.drawText (telemetry, 670, 742, 400, 18, juce::Justification::centred, false);

    g.setColour (pal::dim.withAlpha (0.74f));
    g.setFont (uiFont ("Segoe UI", 8.6f, juce::Font::bold, 0.115f));
    g.drawText ("TRADITIONAL DSP ONLY   /   NO NEURAL NETWORK   /   NO MODEL   /   NO SAMPLES", 1356, 742, 350, 18,
                juce::Justification::centredRight, false);
}

void SandveilAudioProcessorEditor::paintBandDetail (juce::Graphics& g)
{
    const int x = 34, y = kPanelsY, w = kUiWidth - 68, h = kPanelsH;
    const auto panel = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y), static_cast<float> (w), static_cast<float> (h));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1a20), panel.getX(), panel.getY(),
                                             juce::Colour (0xff0e1016), panel.getX(), panel.getBottom(), false));
    g.fillRoundedRectangle (panel, 15.0f);
    g.setColour (pal::copper.withAlpha (0.35f));
    g.drawRoundedRectangle (panel.reduced (0.6f), 15.0f, 1.1f);
    g.setColour (pal::copper);
    g.fillRoundedRectangle (panel.getX() + 20.0f, panel.getY() + 1.0f, 48.0f, 2.0f, 1.0f);

    g.setFont (uiFont ("Segoe UI", 12.5f, juce::Font::bold, 0.11f));
    g.setColour (pal::ivory.withAlpha (0.97f));
    g.drawText ("PERIODIC GRAIN  /  BAND DETAIL", x + 22, y + 14, 520, 20, juce::Justification::centredLeft, false);
    g.setFont (uiFont ("Segoe UI", 9.0f, juce::Font::plain, 0.035f));
    g.setColour (pal::dim.withAlpha (0.9f));
    g.drawText ("16 independent fast-envelope oscillators  /  Mid + Side share each band  /  frequency 1-1000 Hz, depth 0-100%", x + 23, y + 36, 900, 16, juce::Justification::centredLeft, false);

    const auto& engine = processor_.getEngine();
    const auto edges = engine.getBandEdgesHz();
    const float cardLeft = 58.0f;
    const float cardWidth = static_cast<float> (kUiWidth - 116) / 16.0f;
    for (int k = 0; k < 16; ++k)
    {
        const float cx = cardLeft + static_cast<float> (k) * cardWidth;
        const auto card = juce::Rectangle<float> (cx + 4.0f, static_cast<float> (y + 58), cardWidth - 8.0f, 294.0f);
        const float spectralT = static_cast<float> (k) / 15.0f;
        const juce::Colour accent = pal::copper.interpolatedWith (pal::gold, std::clamp (spectralT * 1.35f, 0.0f, 1.0f))
                                       .interpolatedWith (pal::ice, std::clamp ((spectralT - 0.62f) * 2.1f, 0.0f, 1.0f));
        if ((k & 1) == 0)
        {
            g.setColour (pal::ivory.withAlpha (0.027f));
            g.fillRoundedRectangle (card, 8.0f);
        }
        g.setColour (accent.withAlpha (0.20f));
        g.drawRoundedRectangle (card, 8.0f, 0.9f);
        g.setColour (accent.withAlpha (0.86f));
        g.fillRoundedRectangle (card.getX(), card.getY(), card.getWidth(), 1.6f, 0.8f);
        g.setFont (uiFont ("Segoe UI", 10.0f, juce::Font::bold, 0.11f));
        g.setColour (accent.interpolatedWith (pal::ivory, 0.30f));
        g.drawText ("BAND " + juce::String (k + 1).paddedLeft ('0', 2), static_cast<int> (card.getX()), y + 68, static_cast<int> (card.getWidth()), 16, juce::Justification::centred, false);
        const double lower = std::max (20.0, edges[static_cast<size_t> (k)]);
        const double centre = std::sqrt (lower * edges[static_cast<size_t> (k + 1)]);
        const juce::String centreText = centre >= 1000.0 ? juce::String (centre / 1000.0, 2) + " kHz" : juce::String (static_cast<int> (std::lround (centre))) + " Hz";
        g.setFont (uiFont ("Segoe UI", 8.1f, juce::Font::bold, 0.08f));
        g.setColour (pal::dim.withAlpha (0.84f));
        g.drawText (centreText, static_cast<int> (card.getX()), y + 84, static_cast<int> (card.getWidth()), 14, juce::Justification::centred, false);
        const auto rateBounds = detailRate_[static_cast<size_t> (k)]->getBounds();
        const auto depthBounds = detailDepth_[static_cast<size_t> (k)]->getBounds();
        g.setFont (uiFont ("Segoe UI", 8.0f, juce::Font::bold, 0.14f));
        g.setColour (pal::copper.interpolatedWith (pal::ivory, 0.30f).withAlpha (0.92f));
        g.drawText ("FREQ", rateBounds.getX() - 4, rateBounds.getY() - 15, rateBounds.getWidth() + 8, 13, juce::Justification::centred, false);
        g.setColour (pal::ice.interpolatedWith (pal::ivory, 0.30f).withAlpha (0.92f));
        g.drawText ("DEPTH", depthBounds.getX() - 4, depthBounds.getY() - 15, depthBounds.getWidth() + 8, 13, juce::Justification::centred, false);
    }
}

void SandveilAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale (uiScaleX_, uiScaleY_));
    paintBackground (g);
    paintHeader (g);
    paintHero (g, { 34, 118, kUiWidth - 68, 212 });

    if (detailOpen_)
    {
        paintBandDetail (g);
        paintFooter (g);
        return;
    }

    paintModule (g, { 34, kPanelsY, 300, kPanelsH }, pal::amber, "01", "HARMONIC CORE", "H  /  COHERENT PARTIALS  /  TILT EQ",
                 "Keeps the phase-coherent core H. Higher COHERENCE hands more breath to N2. HARM EQ is a one-knob tilt on H alone: positive bright, negative warm.");
    paintModule (g, { 346, kPanelsY, 360, kPanelsH }, pal::ivory.interpolatedWith (pal::gold, 0.26f), "02", "RECONSTRUCTED AIR", "N\xc2\xb2  /  SHEEN + TILT EQ",
                 "White noise takes the breath's spectral outline. AIR sets its level. SHEEN tilts only the highest air; AIR EQ is a wider one-knob tilt on N2 (bright or warm). WIDTH opens the stereo air.");
    paintModule (g, { 718, kPanelsY, 480, kPanelsH }, pal::copper, "03", "GRAIN SCULPT", "FAST ENVELOPE  /  RANDOM SCATTER + PERIODIC PULSES",
                 "ENV DEPTH carves N2 with N's own fast loudness. GRAIN adds random full-band scatter at RATE. P.FREQ / P.DEPTH add a regular periodic fast envelope, usable alone or together with random grain. PER-BAND opens 16 independent frequency/depth pairs.");
    paintModule (g, { 1210, kPanelsY, 320, kPanelsH }, pal::cyan, "04", "SIDE MOSAIC", "SIDE-HF  /  BLOCK HELD",
                 "Holds high side-air in soft-edged cells. Raise MOSAIC for visible, audible grain.");
    paintModule (g, { 1542, kPanelsY, 164, kPanelsH }, pal::sand, "05", "MASTER", "FINAL VEIL", {});

    // Parameter names sit just above each knob; value readouts are child labels.
    for (int i = 0; i < 18; ++i)
    {
        const auto bounds = sliders_[static_cast<size_t> (i)]->getBounds();
        g.setColour (accentFor (i).interpolatedWith (pal::ivory, 0.23f).withAlpha (0.88f));
        g.setFont (uiFont ("Segoe UI", 8.3f, juce::Font::bold, 0.135f));
        g.drawText (titleFor (i), bounds.getX() - 8, bounds.getY() - 20, bounds.getWidth() + 16, 16,
                    juce::Justification::centred, false);
    }

    paintFooter (g);
}
