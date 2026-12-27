#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SandveilParameters.h"

class SandveilAudioProcessor final : public juce::AudioProcessor
{
public:
    SandveilAudioProcessor();
    ~SandveilAudioProcessor() override;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    using AudioProcessor::processBlock;
    bool supportsDoublePrecisionProcessing() const override { return false; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Sandveil"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return sandveil::kProgramCount; }
    int getCurrentProgram() override { return currentProgram_; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return *apvts_; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const noexcept { return *apvts_; }
    juce::AudioProcessorParameter* getBypassParameter() const noexcept override;
    sandveil::SandveilEngine& getEngine() noexcept { return engine_; }
    const sandveil::SandveilEngine& getEngine() const noexcept { return engine_; }

private:
    sandveil::SandveilEngine engine_;
    std::unique_ptr<juce::AudioProcessorValueTreeState> apvts_;
    int currentProgram_ = 0;
    double sampleRate_ = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SandveilAudioProcessor)
};
