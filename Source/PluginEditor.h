#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

#include <array>
#include <memory>

class SandveilLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    SandveilLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
};

class SandveilAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SandveilAudioProcessorEditor (SandveilAudioProcessor&);
    ~SandveilAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintBackground (juce::Graphics&);
    void paintHeader (juce::Graphics&);
    void paintHero (juce::Graphics&, juce::Rectangle<int>);
    void paintModule (juce::Graphics&, juce::Rectangle<int>, juce::Colour accent,
                      const juce::String& index, const juce::String& title,
                      const juce::String& subtitle, const juce::String& description);
    void paintFooter (juce::Graphics&);
    void paintBandDetail (juce::Graphics&);
    void setDetailOpen (bool open);
    void unifyPulseBands();
    juce::String titleFor (int sliderIndex) const;
    juce::Colour accentFor (int sliderIndex) const;

    SandveilAudioProcessor& processor_;
    SandveilLookAndFeel lookAndFeel_;
    juce::ComboBox presetBox_;
    juce::ToggleButton bypassButton_;
    juce::ToggleButton detailButton_, unifyButton_;
    std::array<std::unique_ptr<juce::Slider>, 18> sliders_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 18> attachments_;
    std::array<std::unique_ptr<juce::Slider>, 16> detailRate_, detailDepth_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 16> detailRateAttachment_, detailDepthAttachment_;
    bool detailOpen_ = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment_;
    juce::TooltipWindow tooltip_;
    int phaseTick_ = 0;
    float temperature_ = 0.0f;
    float uiScaleX_ = 1.0f;
    float uiScaleY_ = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SandveilAudioProcessorEditor)
};
