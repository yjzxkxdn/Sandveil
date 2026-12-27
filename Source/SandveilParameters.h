#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SandveilEngine.h"

#include <algorithm>
#include <array>

namespace sandveil
{
inline constexpr const char* pidMix = "mix";
inline constexpr const char* pidCore = "core";
inline constexpr const char* pidAir = "air";
inline constexpr const char* pidCoherence = "coherence";
inline constexpr const char* pidAirTone = "air_tone";
inline constexpr const char* pidWidth = "width";
inline constexpr const char* pidMosaic = "mosaic";
inline constexpr const char* pidBlockMs = "block_ms";
inline constexpr const char* pidDensity = "density";
inline constexpr const char* pidSideFrom = "side_from";
inline constexpr const char* pidOutputDb = "output_db";
inline constexpr const char* pidEnvDepth = "env_depth";
inline constexpr const char* pidGrain = "grain";
inline constexpr const char* pidGrainRate = "grain_rate";
inline constexpr const char* pidCoreEq = "core_eq";
inline constexpr const char* pidAirEq = "air_eq";
inline constexpr const char* pidPulseRate = "pulse_rate";
inline constexpr const char* pidPulseDepth = "pulse_depth";
inline constexpr const char* pidPulseLink = "pulse_link";
inline constexpr const char* pidBypass = "bypass";

inline constexpr int kProgramCount = 7;
inline constexpr int kPulseBands = 16;

inline const char* pulseBandId (bool rate, int band)
{
    static const std::array<const char*, kPulseBands> rateIds {
        "pulse_rate_1", "pulse_rate_2", "pulse_rate_3", "pulse_rate_4",
        "pulse_rate_5", "pulse_rate_6", "pulse_rate_7", "pulse_rate_8",
        "pulse_rate_9", "pulse_rate_10", "pulse_rate_11", "pulse_rate_12",
        "pulse_rate_13", "pulse_rate_14", "pulse_rate_15", "pulse_rate_16"
    };
    static const std::array<const char*, kPulseBands> depthIds {
        "pulse_depth_1", "pulse_depth_2", "pulse_depth_3", "pulse_depth_4",
        "pulse_depth_5", "pulse_depth_6", "pulse_depth_7", "pulse_depth_8",
        "pulse_depth_9", "pulse_depth_10", "pulse_depth_11", "pulse_depth_12",
        "pulse_depth_13", "pulse_depth_14", "pulse_depth_15", "pulse_depth_16"
    };
    const int safe = std::clamp (band, 0, kPulseBands - 1);
    return rate ? rateIds[static_cast<size_t> (safe)] : depthIds[static_cast<size_t> (safe)];
}

// Values are in the same order as factoryIds(): plain UI units (% for gains,
// milliseconds, Hz, dB, and the 0..1 coherence gate).
struct FactoryProgram
{
    const char* name;
    std::array<float, 18> value;
};

inline const std::array<const char*, 18>& factoryIds()
{
    static const std::array<const char*, 18> ids {
        pidMix, pidCore, pidAir, pidCoherence, pidAirTone, pidWidth,
        pidMosaic, pidBlockMs, pidDensity, pidSideFrom, pidOutputDb,
        pidEnvDepth, pidGrain, pidGrainRate, pidCoreEq, pidAirEq, pidPulseRate, pidPulseDepth
    };
    return ids;
}

inline const std::array<FactoryProgram, kProgramCount>& factoryPrograms()
{
    static const std::array<FactoryProgram, kProgramCount> programs {{
        { "STARDUST",      { 100.0f, 100.0f, 140.0f, 0.46f,  4.0f, 112.0f, 72.0f,  68.0f, 68.0f, 5200.0f, -0.8f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } },
        { "PRISM AIR",     { 100.0f,  94.0f, 145.0f, 0.52f,  6.5f, 142.0f, 84.0f,  52.0f, 64.0f, 4300.0f, -2.0f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } },
        { "VELVET GLASS",  { 100.0f, 104.0f, 103.0f, 0.38f, -1.8f,  94.0f, 26.0f, 100.0f, 80.0f, 6500.0f,  0.0f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } },
        { "HYPERREAL",     { 100.0f,  96.0f, 155.0f, 0.56f,  7.5f, 162.0f, 93.0f,  44.0f, 56.0f, 3600.0f, -2.5f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } },
        { "MONO AURA",     { 100.0f, 100.0f, 125.0f, 0.46f,  3.5f, 150.0f, 78.0f,  76.0f, 70.0f, 4800.0f, -0.5f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } },
        { "AIR ETCH",      { 100.0f, 100.0f,  92.0f, 0.39f,  1.5f, 100.0f, 24.0f, 104.0f, 82.0f, 6200.0f,  0.0f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } },
        { "LIQUID CHROME", { 100.0f, 100.0f, 138.0f, 0.54f,  2.2f, 138.0f, 90.0f, 124.0f, 58.0f, 4000.0f, -1.0f, 100.0f, 0.0f, 45.0f, 0.0f, 0.0f, 12.0f, 0.0f } }
    }};
    return programs;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
SandveilEngine::Parameters readParameters (const juce::AudioProcessorValueTreeState& state) noexcept;
void applyFactoryProgram (juce::AudioProcessorValueTreeState& state, int index);
} // namespace sandveil
