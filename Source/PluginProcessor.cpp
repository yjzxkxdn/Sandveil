#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SandveilParameters.h"

SandveilAudioProcessor::SandveilAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_ (std::make_unique<juce::AudioProcessorValueTreeState> (*this, nullptr, "SandveilState", sandveil::createParameterLayout()))
{
    engine_.setParameters (sandveil::readParameters (*apvts_));
}

SandveilAudioProcessor::~SandveilAudioProcessor() = default;

void SandveilAudioProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    sampleRate_ = sampleRate;
    engine_.setParameters (sandveil::readParameters (*apvts_));
    engine_.prepare (sampleRate, maximumExpectedSamplesPerBlock);
    engine_.setParameters (sandveil::readParameters (*apvts_));
    setLatencySamples (engine_.getLatencySamples());
}

void SandveilAudioProcessor::releaseResources()
{
    engine_.reset();
}

bool SandveilAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == juce::AudioChannelSet::stereo()
        && output == juce::AudioChannelSet::stereo();
}

void SandveilAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    engine_.setParameters (sandveil::readParameters (*apvts_));

    if (buffer.getNumChannels() < 2)
    {
        buffer.clear();
        return;
    }

    engine_.process (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
    for (int channel = 2; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, numSamples);
}

juce::AudioProcessorEditor* SandveilAudioProcessor::createEditor()
{
    return new SandveilAudioProcessorEditor (*this);
}

double SandveilAudioProcessor::getTailLengthSeconds() const
{
    return static_cast<double> (engine_.getLatencySamples()) / std::max (1.0, sampleRate_) + 0.18;
}

void SandveilAudioProcessor::setCurrentProgram (int index)
{
    currentProgram_ = juce::jlimit (0, sandveil::kProgramCount - 1, index);
    sandveil::applyFactoryProgram (*apvts_, currentProgram_);
    engine_.setParameters (sandveil::readParameters (*apvts_));
}

const juce::String SandveilAudioProcessor::getProgramName (int index)
{
    return sandveil::factoryPrograms()[static_cast<size_t> (juce::jlimit (0, sandveil::kProgramCount - 1, index))].name;
}

void SandveilAudioProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/)
{
    // Factory programs are immutable; user state is saved by the host.
}

juce::AudioProcessorParameter* SandveilAudioProcessor::getBypassParameter() const noexcept
{
    return apvts_->getParameter (sandveil::pidBypass);
}

void SandveilAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts_->copyState(); state.isValid())
    {
        state.setProperty ("factoryProgram", currentProgram_, nullptr);
        if (const auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
    }
}

void SandveilAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;
    if (const auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts_->state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            if (tree.isValid())
            {
                apvts_->replaceState (tree);
                const int restoredProgram = static_cast<int> (tree.getProperty ("factoryProgram", currentProgram_));
                if (getNumPrograms() > 0)
                    currentProgram_ = juce::jlimit (0, sandveil::kProgramCount - 1, restoredProgram);
                engine_.setParameters (sandveil::readParameters (*apvts_));
                // setLatencySamples is host-facing setup state, not a parameter.
                // Keep it explicit in case the host queries after state restore.
                setLatencySamples (engine_.getLatencySamples());
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SandveilAudioProcessor();
}
