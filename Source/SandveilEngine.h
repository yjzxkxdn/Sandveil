#pragma once

#include <juce_dsp/juce_dsp.h>
#include "SandveilBands.h"

#include <array>
#include <atomic>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

namespace sandveil
{
class SandveilEngine
{
public:
    static constexpr int kBandCount = LinkwitzBank::kLeafCount;
    static constexpr int kMeterBands = 48;

    struct Parameters
    {
        float mix = 1.0f;              // 0..1 wet blend
        float core = 1.00f;           // harmonic H gain, 0..1.5
        float air = 1.40f;            // reconstructed N2 gain, 0..2
        float coherence = 0.46f;      // lower edge of confidence gate
        float airToneDb = 4.0f;       // HF tilt of regenerated air, dB
        float width = 1.12f;          // regenerated-air width, 0..2
        float mosaic = 0.72f;         // side-HF block depth, 0..1
        float blockMs = 68.0f;        // mosaic time block, 35..180 ms
        float density = 0.68f;        // proportion of open mosaic cells, .25..1
        float sideFromHz = 5200.0f;   // mosaic lower bound, 2500..12000 Hz
        float outputDb = 0.0f;        // output trim, -24..+12 dB
        float envDepth = 1.00f;       // exponent on N's fast band envelope, 0..2
        float grain = 0.00f;          // synthetic fast-envelope amount, 0..1
        float grainRateHz = 45.0f;    // synthetic grain traffic rate, 12..160 Hz
        float coreEqDb = 0.0f;        // harmonic-core tilt around 1 kHz, -12..+12 dB
        float airEqDb = 0.0f;         // regenerated-air tilt around 1 kHz, -12..+12 dB
        std::array<float, kBandCount> pulseRateHz {}; // per-band periodic grain Hz, 1..1000
        std::array<float, kBandCount> pulseDepth {};  // per-band periodic depth, 0..1
        bool bypass = false;
    };

    SandveilEngine();
    ~SandveilEngine();

    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void setParameters (const Parameters& p) noexcept { target_ = p; }
    const Parameters& parameters() const noexcept { return target_; }

    // Processes interleaved-free stereo buffers in place. All size changes and
    // allocations happen in prepare(); this function and its callees do not
    // allocate, lock, or perform file/console I/O.
    void process (float* left, float* right, int numSamples) noexcept;

    int getLatencySamples() const noexcept { return latencySamples_; }
    double getSampleRate() const noexcept { return sampleRate_; }
    int getFftSize() const noexcept { return fftSize_; }
    int getHopSize() const noexcept { return hopSize_; }

    float getHarmonicMeter (int band) const noexcept { return hMeter_[static_cast<size_t> (band)].load (std::memory_order_relaxed); }
    float getResidualMeter (int band) const noexcept { return rMeter_[static_cast<size_t> (band)].load (std::memory_order_relaxed); }
    float getInputMeter (int band) const noexcept { return inputMeter_[static_cast<size_t> (band)].load (std::memory_order_relaxed); }
    float getAirMeter (int band) const noexcept { return airMeter_[static_cast<size_t> (band)].load (std::memory_order_relaxed); }
    int getMosaicMask() const noexcept { return mosaicMask_.load (std::memory_order_relaxed); }
    int getMosaicBlock() const noexcept { return mosaicBlock_.load (std::memory_order_relaxed); }
    std::array<double, kBandCount + 1> getBandEdgesHz() const noexcept { return bandEdgesHz_; }

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = z2 = 0.0; }

        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct KWeightChannel
    {
        Biquad shelf, highPass;
        double process (double x) noexcept { return highPass.process (shelf.process (x)); }
        void reset() noexcept { shelf.reset(); highPass.reset(); }
    };

    struct Noise
    {
        uint64_t state = 0x123456789abcdef0ULL;
        double spare = 0.0;
        bool hasSpare = false;
        void reseed (uint64_t seed) noexcept;
        float next() noexcept;
    };

    using Complex = std::complex<float>;
    static constexpr int kRingSlots = 5;

    void resetState (bool reseedNoise) noexcept;
    void processHop() noexcept;
    void processPendingFrame (int pending, int current) noexcept;
    void addToOla (const Complex* spectrum, std::vector<float>& ola, std::vector<float>& destination) noexcept;
    void renderWetHop() noexcept;
    void publishSpectralMeters (int pending) noexcept;
    void reportDiagnostics (int pending) noexcept;
    int ringIndex (int frame) const noexcept { return ((frame % kRingSlots) + kRingSlots) % kRingSlots; }
    const Complex* framePtr (const std::vector<Complex>& ring, int frame) const noexcept;
    inline float smooth (float value, float goal, float coefficient) noexcept { return value + coefficient * (goal - value); }
    static inline float smoothStep (float edge0, float edge1, float x) noexcept;
    static inline float softClip (float x) noexcept;
    static inline float normalizedDb (float power, float reference = 1.0f) noexcept;

    double sampleRate_ = 48000.0;
    int fftSize_ = 2048;
    int hopSize_ = 512;
    int bins_ = 1025;
    int latencySamples_ = 3072;
    int hoppedSamplesSeen_ = 0;
    int framesSeen_ = 0;

    std::unique_ptr<juce::dsp::FFT> fft_;
    std::vector<float> window_;
    std::vector<float> twoN_;
    float olaNormalisation_ = 2.0f / 3.0f;
    float whiteNormalisation_ = 1.0f;

    // Circular analysis buffers.
    std::vector<float> inputRingL_, inputRingR_, noiseRingM_, noiseRingS_;
    int inputRingPos_ = 0;
    int noiseRingPos_ = 0;

    // The last five frames give a centred 3-frame and 5-frame phase stencil.
    std::vector<Complex> framesL_, framesR_, framesWhiteM_, framesWhiteS_;
    std::vector<Complex> specHL_, specHR_, specNM_, specNS_, specN2M_, specN2S_;
    std::vector<float> confidence_, mask_;
    std::vector<float> specEnvM_, specEnvS_;
    float specAttack_ = 0.0f, specRelease_ = 0.0f;

    std::vector<float> olaHL_, olaHR_, olaNM_, olaNS_, olaN2M_, olaN2S_;
    int olaReadPos_ = 0;
    std::vector<float> hopHL_, hopHR_, hopNM_, hopNS_, hopN2M_, hopN2S_;
    std::vector<float> wetHopL_, wetHopR_;

    // 16 frequency bands, processed as mid/side residual and mid/side air.
    std::array<LinkwitzBank, 4> banks_;
    std::vector<float> bandOutput_[4];
    std::vector<float> scalarScratchA_, scalarScratchB_;
    std::array<double, kBandCount + 1> bandEdgesHz_ {};
    std::array<float, kBandCount> bandCentresHz_ {};
    std::array<float, kBandCount> spreadByBand_ {}, tiltWeight_ {};
    std::array<float, kBandCount> airEqWeight_ {};
    std::vector<float> coreEqWeight_;
    std::array<std::array<float, kBandCount>, 4> bandEnvelope_ {};
    std::array<float, kBandCount> gainPreviousM_ {}, gainPreviousS_ {};
    std::array<float, kBandCount> gatePrevious_ {}, gateCurrent_ {};
    // Deterministic shot-noise fast envelope. One generator per band and no
    // input dependence: this is the "from nothing" grain source.
    std::array<uint64_t, kBandCount> grainRng_ {};
    std::array<float, kBandCount> grainLevel_ {};
    // Periodic grain oscillator: independent phase per band so detailed
    // frequencies can polychrome the texture while uniform mode locks them.
    std::array<float, kBandCount> pulsePhase_ {};
    std::array<float, kBandCount> pulseRateCurrent_ {}, pulseDepthCurrent_ {};
    int activeMosaicBlock_ = -1;
    int gateFadeRemaining_ = 0;
    int gateFadeLength_ = 0;
    float envelopeAttack_ = 0.0f, envelopeRelease_ = 0.0f;

    // Output hop FIFO and dry delay line (both aligned to latencySamples_).
    std::vector<float> outputFifoL_, outputFifoR_;
    std::vector<float> dryRingL_, dryRingR_;
    int fifoRead_ = 0, fifoWrite_ = 0, fifoCount_ = 0, fifoCapacity_ = 0;
    int dryPosition_ = 0, dryCapacity_ = 0, dryMask_ = 0;

    // Targets and smoothed control values.
    Parameters target_ {};
    bool primed_ = false;
    float mixCurrent_ = 1.0f, gainCurrent_ = 1.0f;
    float mixCoefficient_ = 0.0f, gainCoefficient_ = 0.0f;
    float coreCurrent_ = 1.00f, airCurrent_ = 1.40f;
    float coherenceCurrent_ = 0.46f, toneCurrent_ = 4.0f, widthCurrent_ = 1.12f, mosaicCurrent_ = 0.72f;
    float envDepthCurrent_ = 1.00f, grainCurrent_ = 0.0f, grainRateCurrent_ = 45.0f;
    float coreEqCurrent_ = 0.0f, airEqCurrent_ = 0.0f;
    float hopSmoothing_ = 0.3f;

    // Automatic loudness matching between the aligned dry input and the wet
    // mix. K-weighting makes the slow gain control follow perceived loudness
    // rather than raw sample peaks.
    KWeightChannel autoDryL_, autoDryR_, autoWetL_, autoWetR_;
    double autoEnvelopeCoefficient_ = 0.0, autoEnvelopeDry_ = 0.0, autoEnvelopeWet_ = 0.0;
    float autoStrengthCurrent_ = 0.0f;

    Noise noiseM_, noiseS_;

    // Lock-free UI telemetry (publication only; never feeds the audio path).
    std::array<std::atomic<float>, kMeterBands> hMeter_, rMeter_, inputMeter_;
    std::array<std::atomic<float>, kBandCount> airMeter_;
    std::array<float, kMeterBands> hMeterSmooth_ {}, rMeterSmooth_ {}, inputMeterSmooth_ {};
    std::array<float, kBandCount> airMeterSmooth_ {};
    std::atomic<int> mosaicMask_ { 0 };
    std::atomic<int> mosaicBlock_ { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SandveilEngine)
};
} // namespace sandveil
