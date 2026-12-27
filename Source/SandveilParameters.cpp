#include "SandveilParameters.h"
#include <string>

namespace sandveil
{
namespace
{
juce::String display (float value, int, const char* suffix, int decimals)
{
    const juce::String number = decimals <= 0
        ? juce::String (static_cast<int> (std::lround (value)))
        : juce::String (value, decimals);
    return suffix != nullptr && *suffix != 0 ? number + " " + juce::String::fromUTF8 (suffix) : number;
}

std::unique_ptr<juce::RangedAudioParameter> makeFloat (const char* id, const char* name, const char* label,
                                                         juce::NormalisableRange<float> range, float defaultValue,
                                                         std::function<juce::String (float, int)> formatter)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, range, defaultValue,
        juce::AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (std::move (formatter)));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (makeFloat (pidMix, "Mix", "%", { 0.0f, 100.0f, 0.1f }, 100.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidCore, "Harmonic Core", "%", { 0.0f, 150.0f, 0.1f }, 100.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidAir, "Air Amount", "%", { 0.0f, 200.0f, 0.1f }, 140.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidCoherence, "Coherence Gate", "", { 0.30f, 0.72f, 0.001f }, 0.46f,
                           [] (float v, int n) { return display (v, n, "", 2); }));
    layout.add (makeFloat (pidAirTone, "Air Tone", "dB", { -12.0f, 12.0f, 0.1f }, 4.0f,
                           [] (float v, int n) { return display (v, n, "dB", 1); }));
    layout.add (makeFloat (pidWidth, "Air Width", "%", { 0.0f, 200.0f, 0.1f }, 112.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidMosaic, "Side Mosaic", "%", { 0.0f, 100.0f, 0.1f }, 72.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidBlockMs, "Block Length", "ms", { 35.0f, 180.0f, 0.1f }, 68.0f,
                           [] (float v, int n) { return display (v, n, "ms", 0); }));
    layout.add (makeFloat (pidDensity, "Mosaic Density", "%", { 25.0f, 100.0f, 0.1f }, 68.0f,
                           [] (float v, int n) { return display (v, n, "%", 0); }));
    layout.add (makeFloat (pidSideFrom, "Mosaic Start", "Hz", { 2500.0f, 12000.0f, 10.0f }, 5200.0f,
                           [] (float v, int n) { return display (v, n, "Hz", 0); }));
    layout.add (makeFloat (pidOutputDb, "Output", "dB", { -24.0f, 12.0f, 0.1f }, -0.8f,
                           [] (float v, int n) { return display (v, n, "dB", 1); }));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { pidBypass, 1 }, "Bypass", false));
    layout.add (makeFloat (pidEnvDepth, "Fast Env Depth", "%", { 0.0f, 200.0f, 0.1f }, 100.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidGrain, "Synth Grain", "%", { 0.0f, 100.0f, 0.1f }, 0.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (makeFloat (pidGrainRate, "Grain Rate", "Hz", { 12.0f, 160.0f, 0.1f }, 45.0f,
                           [] (float v, int n) { return display (v, n, "Hz", 0); }));
    layout.add (makeFloat (pidCoreEq, "Harmonic EQ", "dB", { -12.0f, 12.0f, 0.1f }, 0.0f,
                           [] (float v, int n) { return display (v, n, "dB", 1); }));
    layout.add (makeFloat (pidAirEq, "Air EQ", "dB", { -12.0f, 12.0f, 0.1f }, 0.0f,
                           [] (float v, int n) { return display (v, n, "dB", 1); }));
    layout.add (makeFloat (pidPulseRate, "Periodic Rate", "Hz", { 1.0f, 1000.0f, 0.1f }, 12.0f,
                           [] (float v, int n) { return display (v, n, "Hz", 1); }));
    layout.add (makeFloat (pidPulseDepth, "Periodic Depth", "%", { 0.0f, 100.0f, 0.1f }, 0.0f,
                           [] (float v, int n) { return display (v, n, "%", 1); }));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { pidPulseLink, 1 }, "Uniform Pulse Bands", true));
    for (int k = 0; k < kPulseBands; ++k)
    {
        const std::string suffix = k < 9 ? "0" + std::to_string (k + 1) : std::to_string (k + 1);
        layout.add (makeFloat (pulseBandId (true, k), ("Periodic Rate B" + suffix).c_str(), "Hz", { 1.0f, 1000.0f, 0.1f }, 12.0f,
                               [] (float v, int n) { return display (v, n, "Hz", 1); }));
        layout.add (makeFloat (pulseBandId (false, k), ("Periodic Depth B" + suffix).c_str(), "%", { 0.0f, 100.0f, 0.1f }, 0.0f,
                               [] (float v, int n) { return display (v, n, "%", 1); }));
    }
    return layout;
}

SandveilEngine::Parameters readParameters (const juce::AudioProcessorValueTreeState& state) noexcept
{
    auto get = [&state] (const char* id)
    {
        if (const auto* v = state.getRawParameterValue (id))
            return v->load (std::memory_order_relaxed);
        return 0.0f;
    };

    SandveilEngine::Parameters p;
    p.mix = get (pidMix) * 0.01f;
    p.core = get (pidCore) * 0.01f;
    p.air = get (pidAir) * 0.01f;
    p.coherence = get (pidCoherence);
    p.airToneDb = get (pidAirTone);
    p.width = get (pidWidth) * 0.01f;
    p.mosaic = get (pidMosaic) * 0.01f;
    p.blockMs = get (pidBlockMs);
    p.density = get (pidDensity) * 0.01f;
    p.sideFromHz = get (pidSideFrom);
    p.outputDb = get (pidOutputDb);
    p.envDepth = get (pidEnvDepth) * 0.01f;
    p.grain = get (pidGrain) * 0.01f;
    p.grainRateHz = get (pidGrainRate);
    p.coreEqDb = get (pidCoreEq);
    p.airEqDb = get (pidAirEq);
    const float pulseRate = std::clamp (get (pidPulseRate), 1.0f, 1000.0f);
    const float pulseDepth = std::clamp (get (pidPulseDepth) * 0.01f, 0.0f, 1.0f);
    p.pulseRateHz.fill (pulseRate);
    p.pulseDepth.fill (pulseDepth);
    if (get (pidPulseLink) <= 0.5f)
    {
        for (int k = 0; k < kPulseBands; ++k)
        {
            p.pulseRateHz[static_cast<size_t> (k)] = std::clamp (get (pulseBandId (true, k)), 1.0f, 1000.0f);
            p.pulseDepth[static_cast<size_t> (k)] = std::clamp (get (pulseBandId (false, k)) * 0.01f, 0.0f, 1.0f);
        }
    }
    p.bypass = get (pidBypass) > 0.5f;
    return p;
}

void applyFactoryProgram (juce::AudioProcessorValueTreeState& state, int index)
{
    const int safeIndex = juce::jlimit (0, kProgramCount - 1, index);
    const auto& program = factoryPrograms()[static_cast<size_t> (safeIndex)];
    const auto& ids = factoryIds();
    for (size_t i = 0; i < ids.size(); ++i)
    {
        auto* parameter = state.getParameter (ids[i]);
        if (parameter == nullptr)
            continue;
        const float normalised = parameter->convertTo0to1 (program.value[i]);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (normalised);
        parameter->endChangeGesture();
    }
    if (auto* bypass = state.getParameter (pidBypass))
    {
        if (bypass->getValue() > 0.5f)
        {
            bypass->beginChangeGesture();
            bypass->setValueNotifyingHost (0.0f);
            bypass->endChangeGesture();
        }
    }
    // Factory atmospheres always start with uniform periodic bands. The
    // per-band detail values are preserved for later editing and only take
    // effect when the host/UI unlinks the bands.
    if (auto* link = state.getParameter (pidPulseLink))
    {
        if (link->getValue() <= 0.5f)
        {
            link->beginChangeGesture();
            link->setValueNotifyingHost (1.0f);
            link->endChangeGesture();
        }
    }
}
} // namespace sandveil
