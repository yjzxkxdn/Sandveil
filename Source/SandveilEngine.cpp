#include "SandveilEngine.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace sandveil
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kInvSqrt2 = 0.70710678118654752440f;
constexpr uint64_t kSeedM = 0x53414e445645494cULL;
constexpr uint64_t kSeedS = 0x4d4f534149435641ULL;
constexpr uint64_t kGolden = 0x9e3779b97f4a7c15ULL;
// Synthetic grain envelope: Poisson shot noise. Every shot has a random
// amplitude in [0.5, 1] and decays exponentially. The tail ratio is the mean
// number of shots alive at once (rate * decay time), so the envelope's shape
// is invariant with GRAIN RATE: only its time scale gets faster or slower.
constexpr float kGrainTailRatio = 0.60f;
constexpr float kGrainMeanAmp = 0.75f;
constexpr float kGrainVariance = 14.0f / (27.0f * kGrainTailRatio);
constexpr float kGrainCeiling = 6.0f;
// Periodic grain pulses: P(phase)=exp(kappa*(cos(2*pi*phase)-1)), a smooth
// bell peaked once per cycle. kappa=3 gives narrow, rounded grain bursts.
// Mean and mean-square are the analytic moments for this kappa; they let the
// depth control preserve stationary-noise RMS while carving regular peaks.
constexpr float kPulseKappa = 3.0f;
constexpr float kPulseMean = 0.24300035f;
constexpr float kPulseMeanSquare = 0.16665743f;
constexpr float kPulseOneMinusMeanSquare = 1.0f - 2.0f * kPulseMean + kPulseMeanSquare;
// Wet/dry loudness matching. The power envelopes use a slow, matched time
// constant so both react identically to programme dynamics; only their ratio
// (the gain error introduced by reconstruction) drives the make-up gain.
constexpr double kAutoEnvelopeSeconds = 0.08;
constexpr double kAutoPowerFloor = 1.0e-12;
constexpr double kAutoMinGain = 0.251188643150958;   // -12 dB
constexpr double kAutoMaxGain = 3.98107170553497;    // +12 dB
constexpr float kAutoGateClosedDb = -62.0f;
constexpr float kAutoGateOpenDb = -50.0f;

inline uint64_t mix64 (uint64_t x) noexcept
{
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

inline double hashUnit (uint64_t x) noexcept
{
    return static_cast<double> (mix64 (x) >> 11) * (1.0 / 9007199254740992.0);
}

inline float phaseCurvature (const std::complex<float>& a,
                             const std::complex<float>& b,
                             const std::complex<float>& c) noexcept
{
    // cos((phase(c)-phase(b)) - (phase(b)-phase(a))). Carrier phase and a
    // linear instantaneous-frequency ramp cancel exactly. Averaged noise
    // increments land around zero, while a coherent partial returns one.
    const auto d1 = b * std::conj (a);
    const auto d2 = c * std::conj (b);
    const float den = std::abs (d1) * std::abs (d2);
    if (den < 1.0e-20f)
        return 0.0f;
    return std::clamp ((d2 * std::conj (d1)).real() / den, -1.0f, 1.0f);
}

// One-knob tilt EQ weighting. Zero at 1 kHz, -1 below ~125 Hz and +1 above
// ~8 kHz. Positive dB brightens (boost highs, cut lows), negative warms.
inline float tiltEqWeight (float hz) noexcept
{
    const float octaves = std::log2 (std::max (hz, 1.0f) / 1000.0f) / 3.0f;
    return std::clamp (octaves, -1.0f, 1.0f);
}
} // namespace

void SandveilEngine::Noise::reseed (uint64_t seed) noexcept
{
    state = seed;
    spare = 0.0;
    hasSpare = false;
}

float SandveilEngine::Noise::next() noexcept
{
    if (hasSpare)
    {
        hasSpare = false;
        return static_cast<float> (spare);
    }

    // Box-Muller with splitmix64; deterministic and allocation-free.
    state += 0x9e3779b97f4a7c15ULL;
    const uint64_t u64a = mix64 (state);
    state += 0x9e3779b97f4a7c15ULL;
    const uint64_t u64b = mix64 (state);
    const double u1 = (static_cast<double> (u64a >> 11) + 1.0) * (1.0 / 9007199254740992.0);
    const double u2 = static_cast<double> (u64b >> 11) * (1.0 / 9007199254740992.0);
    const double radius = std::sqrt (-2.0 * std::log (u1));
    const double theta = 2.0 * 3.14159265358979323846 * u2;
    spare = radius * std::sin (theta);
    hasSpare = true;
    return static_cast<float> (radius * std::cos (theta));
}

SandveilEngine::SandveilEngine()
{
    for (auto& m : hMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : rMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : inputMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : airMeter_)
        m.store (0.0f, std::memory_order_relaxed);
}

SandveilEngine::~SandveilEngine() = default;

float SandveilEngine::smoothStep (float edge0, float edge1, float x) noexcept
{
    if (edge1 <= edge0)
        return x >= edge1 ? 1.0f : 0.0f;
    const float t = std::clamp ((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float SandveilEngine::softClip (float x) noexcept
{
    const float magnitude = std::abs (x);
    if (magnitude <= 0.94f)
        return x;
    const float y = 0.94f + 0.059f * std::tanh ((magnitude - 0.94f) / 0.059f);
    return std::copysign (y, x);
}

float SandveilEngine::normalizedDb (float power, float reference) noexcept
{
    const float db = 10.0f * std::log10 (std::max (power, 1.0e-12f) / std::max (reference, 1.0e-12f));
    return std::clamp ((db + 72.0f) / 72.0f, 0.0f, 1.0f);
}

const SandveilEngine::Complex* SandveilEngine::framePtr (const std::vector<Complex>& ring, int frame) const noexcept
{
    return ring.data() + static_cast<size_t> (ringIndex (frame) * bins_);
}

void SandveilEngine::prepare (double sampleRate, int /*maximumBlockSize*/)
{
    sampleRate_ = std::clamp (sampleRate, 16000.0, 384000.0);

    int wanted = 2048;
    while (static_cast<double> (wanted) < sampleRate_ * 0.040)
        wanted <<= 1;
    wanted = std::clamp (wanted, 2048, 16384);

    fftSize_ = wanted;
    hopSize_ = fftSize_ / 4;
    bins_ = fftSize_ / 2 + 1;
    latencySamples_ = fftSize_ + 2 * hopSize_;

    int fftOrder = 1;
    while ((1 << fftOrder) < fftSize_)
        ++fftOrder;
    fft_ = std::make_unique<juce::dsp::FFT> (fftOrder);

    window_.resize (static_cast<size_t> (fftSize_));
    for (int n = 0; n < fftSize_; ++n)
        window_[static_cast<size_t> (n)] = 0.5f - 0.5f * std::cos (2.0f * kPi * static_cast<float> (n) / static_cast<float> (fftSize_));

    twoN_.assign (static_cast<size_t> (2 * fftSize_), 0.0f);
    olaNormalisation_ = 2.0f / 3.0f; // sum of squared Hann windows at 75% overlap = 1.5
    whiteNormalisation_ = 1.0f / std::sqrt (static_cast<float> (fftSize_) * 0.375f);

    inputRingL_.assign (static_cast<size_t> (fftSize_), 0.0f);
    inputRingR_.assign (static_cast<size_t> (fftSize_), 0.0f);
    noiseRingM_.assign (static_cast<size_t> (fftSize_), 0.0f);
    noiseRingS_.assign (static_cast<size_t> (fftSize_), 0.0f);

    const auto frameStorage = static_cast<size_t> (kRingSlots * bins_);
    framesL_.assign (frameStorage, Complex {});
    framesR_.assign (frameStorage, Complex {});
    framesWhiteM_.assign (frameStorage, Complex {});
    framesWhiteS_.assign (frameStorage, Complex {});

    for (auto* p : { &specHL_, &specHR_, &specNM_, &specNS_, &specN2M_, &specN2S_ })
        p->assign (static_cast<size_t> (bins_), Complex {});
    confidence_.assign (static_cast<size_t> (bins_), 0.0f);
    mask_.assign (static_cast<size_t> (bins_), 0.0f);
    specEnvM_.assign (static_cast<size_t> (bins_), 0.0f);
    specEnvS_.assign (static_cast<size_t> (bins_), 0.0f);
    coreEqWeight_.resize (static_cast<size_t> (bins_));

    for (auto* p : { &olaHL_, &olaHR_, &olaNM_, &olaNS_, &olaN2M_, &olaN2S_ })
        p->assign (static_cast<size_t> (fftSize_), 0.0f);
    for (auto* p : { &hopHL_, &hopHR_, &hopNM_, &hopNS_, &hopN2M_, &hopN2S_, &wetHopL_, &wetHopR_ })
        p->assign (static_cast<size_t> (hopSize_), 0.0f);

    for (auto& b : bandOutput_)
        b.assign (static_cast<size_t> (kBandCount * hopSize_), 0.0f);
    scalarScratchA_.assign (static_cast<size_t> (kBandCount * hopSize_), 0.0f);
    scalarScratchB_.assign (static_cast<size_t> (kBandCount * hopSize_), 0.0f);

    // 16 log-spaced bands. The first leaf spans DC..edge[1], the last spans
    // edge[15]..Nyquist, while the internal leaves are bounded by edges 1..16.
    const double lowEdge = 80.0;
    const double highEdge = std::max (lowEdge * 16.0, 0.44 * sampleRate_);
    bandEdgesHz_.fill (0.0);
    for (int j = 1; j <= kBandCount; ++j)
    {
        const double ratio = std::pow (highEdge / lowEdge, static_cast<double> (j) / static_cast<double> (kBandCount));
        bandEdgesHz_[static_cast<size_t> (j)] = lowEdge * ratio;
    }
    bandEdgesHz_.back() = 0.5 * sampleRate_;
    for (int k = 0; k < kBandCount; ++k)
    {
        const double lower = std::max (20.0, bandEdgesHz_[static_cast<size_t> (k)]);
        const double upper = bandEdgesHz_[static_cast<size_t> (k + 1)];
        const float centre = static_cast<float> (std::sqrt (lower * upper));
        bandCentresHz_[static_cast<size_t> (k)] = centre;
        spreadByBand_[static_cast<size_t> (k)] = 0.5f * smoothStep (800.0f, 4000.0f, centre);
        const float logPosition = std::log (std::max (centre, 1.0f) / 600.0f) / std::log (16000.0f / 600.0f);
        tiltWeight_[static_cast<size_t> (k)] = std::clamp (logPosition, 0.0f, 1.0f);
        airEqWeight_[static_cast<size_t> (k)] = tiltEqWeight (centre);
    }
    for (int k = 0; k < bins_; ++k)
        coreEqWeight_[static_cast<size_t> (k)] = tiltEqWeight (static_cast<float> (k * sampleRate_ / static_cast<double> (fftSize_)));

    for (auto& bank : banks_)
        bank.prepare (sampleRate_, bandEdgesHz_);

    fifoCapacity_ = 1;
    while (fifoCapacity_ < 4 * hopSize_)
        fifoCapacity_ <<= 1;
    outputFifoL_.assign (static_cast<size_t> (fifoCapacity_), 0.0f);
    outputFifoR_.assign (static_cast<size_t> (fifoCapacity_), 0.0f);

    dryCapacity_ = 1;
    while (dryCapacity_ < 2 * latencySamples_)
        dryCapacity_ <<= 1;
    dryMask_ = dryCapacity_ - 1;
    dryRingL_.assign (static_cast<size_t> (dryCapacity_), 0.0f);
    dryRingR_.assign (static_cast<size_t> (dryCapacity_), 0.0f);

    const float hopSeconds = static_cast<float> (hopSize_ / sampleRate_);
    hopSmoothing_ = 1.0f - std::exp (-hopSeconds / 0.030f);
    specAttack_ = 1.0f - std::exp (-hopSeconds / 0.008f);
    specRelease_ = 1.0f - std::exp (-hopSeconds / 0.035f);
    envelopeAttack_ = 1.0f - std::exp (-hopSeconds / 0.007f);
    envelopeRelease_ = 1.0f - std::exp (-hopSeconds / 0.045f);
    mixCoefficient_ = 1.0f - std::exp (-1.0f / static_cast<float> (sampleRate_ * 0.012));
    gainCoefficient_ = 1.0f - std::exp (-1.0f / static_cast<float> (sampleRate_ * 0.015));
    autoEnvelopeCoefficient_ = 1.0 - std::exp (-1.0 / (sampleRate_ * kAutoEnvelopeSeconds));

    // ITU-R BS.1770-style K-weighting: a +4 dB high shelf at 1.5 kHz followed
    // by a 38 Hz high-pass. Coefficients are generated for the active rate so
    // 44.1, 48, 96 kHz and other native rates use the same perceptual curve.
    auto makeShelf = [this] (Biquad& filter, double gainDb, double q, double hertz)
    {
        const double a = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * 3.14159265358979323846 * hertz / sampleRate_;
        const double alpha = std::sin (w0) / (2.0 * q);
        const double cosW = std::cos (w0);
        const double rootA = std::sqrt (a);
        const double a0 = (a + 1.0) - (a - 1.0) * cosW + 2.0 * rootA * alpha;
        filter.b0 = a * ((a + 1.0) + (a - 1.0) * cosW + 2.0 * rootA * alpha) / a0;
        filter.b1 = -2.0 * a * ((a - 1.0) + (a + 1.0) * cosW) / a0;
        filter.b2 = a * ((a + 1.0) + (a - 1.0) * cosW - 2.0 * rootA * alpha) / a0;
        filter.a1 = 2.0 * ((a - 1.0) - (a + 1.0) * cosW) / a0;
        filter.a2 = ((a + 1.0) - (a - 1.0) * cosW - 2.0 * rootA * alpha) / a0;
    };
    auto makeHighPass = [this] (Biquad& filter, double q, double hertz)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * hertz / sampleRate_;
        const double alpha = std::sin (w0) / (2.0 * q);
        const double cosW = std::cos (w0);
        const double a0 = 1.0 + alpha;
        filter.b0 = (1.0 + cosW) * 0.5 / a0;
        filter.b1 = -(1.0 + cosW) / a0;
        filter.b2 = (1.0 + cosW) * 0.5 / a0;
        filter.a1 = -2.0 * cosW / a0;
        filter.a2 = (1.0 - alpha) / a0;
    };
    for (auto* channel : { &autoDryL_, &autoDryR_, &autoWetL_, &autoWetR_ })
    {
        makeShelf (channel->shelf, 4.0, 1.0 / std::sqrt (2.0), 1500.0);
        makeHighPass (channel->highPass, 0.5, 38.0);
    }
    gateFadeLength_ = std::clamp (static_cast<int> (std::lround (sampleRate_ * 0.0035)), 8, hopSize_ / 2);

    resetState (true);
}

void SandveilEngine::reset()
{
    resetState (true);
}

void SandveilEngine::resetState (bool reseedNoise) noexcept
{
    if (fft_ == nullptr)
        return;

    std::fill (inputRingL_.begin(), inputRingL_.end(), 0.0f);
    std::fill (inputRingR_.begin(), inputRingR_.end(), 0.0f);
    std::fill (noiseRingM_.begin(), noiseRingM_.end(), 0.0f);
    std::fill (noiseRingS_.begin(), noiseRingS_.end(), 0.0f);
    std::fill (framesL_.begin(), framesL_.end(), Complex {});
    std::fill (framesR_.begin(), framesR_.end(), Complex {});
    std::fill (framesWhiteM_.begin(), framesWhiteM_.end(), Complex {});
    std::fill (framesWhiteS_.begin(), framesWhiteS_.end(), Complex {});
    for (auto* p : { &olaHL_, &olaHR_, &olaNM_, &olaNS_, &olaN2M_, &olaN2S_ })
        std::fill (p->begin(), p->end(), 0.0f);
    for (auto* p : { &hopHL_, &hopHR_, &hopNM_, &hopNS_, &hopN2M_, &hopN2S_, &wetHopL_, &wetHopR_ })
        std::fill (p->begin(), p->end(), 0.0f);
    for (auto& b : bandOutput_)
        std::fill (b.begin(), b.end(), 0.0f);
    std::fill (scalarScratchA_.begin(), scalarScratchA_.end(), 0.0f);
    std::fill (scalarScratchB_.begin(), scalarScratchB_.end(), 0.0f);
    std::fill (specEnvM_.begin(), specEnvM_.end(), 0.0f);
    std::fill (specEnvS_.begin(), specEnvS_.end(), 0.0f);
    for (auto& bank : banks_)
        bank.reset();

    inputRingPos_ = noiseRingPos_ = 0;
    hoppedSamplesSeen_ = 0;
    framesSeen_ = 0;
    olaReadPos_ = 0;
    fifoRead_ = fifoWrite_ = fifoCount_ = 0;
    dryPosition_ = 0;
    std::fill (outputFifoL_.begin(), outputFifoL_.end(), 0.0f);
    std::fill (outputFifoR_.begin(), outputFifoR_.end(), 0.0f);
    std::fill (dryRingL_.begin(), dryRingL_.end(), 0.0f);
    std::fill (dryRingR_.begin(), dryRingR_.end(), 0.0f);

    for (auto& envs : bandEnvelope_)
        envs.fill (0.0f);
    gainPreviousM_.fill (0.0f);
    gainPreviousS_.fill (0.0f);
    gatePrevious_.fill (1.0f);
    gateCurrent_.fill (1.0f);
    for (int k = 0; k < kBandCount; ++k)
    {
        grainRng_[static_cast<size_t> (k)] = mix64 (0x475241494e53414eULL
                                                    ^ (static_cast<uint64_t> (k + 1) * 0xd1b54a32d192ed03ULL));
        grainLevel_[static_cast<size_t> (k)] = 0.0f;
        pulsePhase_[static_cast<size_t> (k)] = 0.0f;
    }
    activeMosaicBlock_ = -1;
    gateFadeRemaining_ = 0;
    autoDryL_.reset();
    autoDryR_.reset();
    autoWetL_.reset();
    autoWetR_.reset();
    autoEnvelopeDry_ = 0.0;
    autoEnvelopeWet_ = 0.0;
    autoStrengthCurrent_ = 0.0f;

    if (reseedNoise)
    {
        noiseM_.reseed (kSeedM);
        noiseS_.reseed (kSeedS);
    }

    target_.mix = std::clamp (target_.mix, 0.0f, 1.0f);
    target_.core = std::clamp (target_.core, 0.0f, 1.5f);
    target_.air = std::clamp (target_.air, 0.0f, 2.0f);
    target_.coherence = std::clamp (target_.coherence, 0.25f, 0.75f);
    target_.airToneDb = std::clamp (target_.airToneDb, -12.0f, 12.0f);
    target_.width = std::clamp (target_.width, 0.0f, 2.0f);
    target_.mosaic = std::clamp (target_.mosaic, 0.0f, 1.0f);
    target_.blockMs = std::clamp (target_.blockMs, 25.0f, 200.0f);
    target_.density = std::clamp (target_.density, 0.25f, 1.0f);
    target_.sideFromHz = std::clamp (target_.sideFromHz, 2500.0f, 12000.0f);
    target_.outputDb = std::clamp (target_.outputDb, -24.0f, 12.0f);
    target_.envDepth = std::clamp (target_.envDepth, 0.0f, 2.0f);
    target_.grain = std::clamp (target_.grain, 0.0f, 1.0f);
    target_.grainRateHz = std::clamp (target_.grainRateHz, 12.0f, 160.0f);
    target_.coreEqDb = std::clamp (target_.coreEqDb, -12.0f, 12.0f);
    target_.airEqDb = std::clamp (target_.airEqDb, -12.0f, 12.0f);
    for (int k = 0; k < kBandCount; ++k)
    {
        target_.pulseRateHz[static_cast<size_t> (k)] = std::clamp (target_.pulseRateHz[static_cast<size_t> (k)], 1.0f, 1000.0f);
        target_.pulseDepth[static_cast<size_t> (k)] = std::clamp (target_.pulseDepth[static_cast<size_t> (k)], 0.0f, 1.0f);
    }

    mixCurrent_ = target_.bypass ? 0.0f : target_.mix;
    gainCurrent_ = target_.bypass ? 1.0f : std::pow (10.0f, target_.outputDb / 20.0f);
    coreCurrent_ = target_.core;
    airCurrent_ = target_.air;
    coherenceCurrent_ = target_.coherence;
    toneCurrent_ = target_.airToneDb;
    widthCurrent_ = target_.width;
    mosaicCurrent_ = target_.mosaic;
    envDepthCurrent_ = target_.envDepth;
    grainCurrent_ = target_.grain;
    grainRateCurrent_ = target_.grainRateHz;
    coreEqCurrent_ = target_.coreEqDb;
    airEqCurrent_ = target_.airEqDb;
    pulseRateCurrent_ = target_.pulseRateHz;
    pulseDepthCurrent_ = target_.pulseDepth;
    primed_ = false;

    hMeterSmooth_.fill (0.0f);
    rMeterSmooth_.fill (0.0f);
    inputMeterSmooth_.fill (0.0f);
    airMeterSmooth_.fill (0.0f);
    for (auto& m : hMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : rMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : inputMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : airMeter_)
        m.store (0.0f, std::memory_order_relaxed);
    mosaicMask_.store (0, std::memory_order_relaxed);
    mosaicBlock_.store (0, std::memory_order_relaxed);
}

void SandveilEngine::process (float* left, float* right, int numSamples) noexcept
{
    if (fft_ == nullptr || left == nullptr || right == nullptr || numSamples <= 0)
        return;

    if (! primed_)
    {
        mixCurrent_ = target_.bypass ? 0.0f : std::clamp (target_.mix, 0.0f, 1.0f);
        gainCurrent_ = target_.bypass ? 1.0f : std::pow (10.0f, std::clamp (target_.outputDb, -24.0f, 12.0f) / 20.0f);
        coreCurrent_ = std::clamp (target_.core, 0.0f, 1.5f);
        airCurrent_ = std::clamp (target_.air, 0.0f, 2.0f);
        coherenceCurrent_ = std::clamp (target_.coherence, 0.25f, 0.75f);
        toneCurrent_ = std::clamp (target_.airToneDb, -12.0f, 12.0f);
        widthCurrent_ = std::clamp (target_.width, 0.0f, 2.0f);
        mosaicCurrent_ = std::clamp (target_.mosaic, 0.0f, 1.0f);
        envDepthCurrent_ = std::clamp (target_.envDepth, 0.0f, 2.0f);
        grainCurrent_ = std::clamp (target_.grain, 0.0f, 1.0f);
        grainRateCurrent_ = std::clamp (target_.grainRateHz, 12.0f, 160.0f);
        coreEqCurrent_ = std::clamp (target_.coreEqDb, -12.0f, 12.0f);
        airEqCurrent_ = std::clamp (target_.airEqDb, -12.0f, 12.0f);
        for (int k = 0; k < kBandCount; ++k)
        {
            pulseRateCurrent_[static_cast<size_t> (k)] = std::clamp (target_.pulseRateHz[static_cast<size_t> (k)], 1.0f, 1000.0f);
            pulseDepthCurrent_[static_cast<size_t> (k)] = std::clamp (target_.pulseDepth[static_cast<size_t> (k)], 0.0f, 1.0f);
        }
        primed_ = true;
    }

    const float targetMix = target_.bypass ? 0.0f : std::clamp (target_.mix, 0.0f, 1.0f);
    const float targetGain = target_.bypass ? 1.0f : std::pow (10.0f, std::clamp (target_.outputDb, -24.0f, 12.0f) / 20.0f);
    // Loudness matching is part of the normal two-layer wet path. Pure-core
    // and pure-air isolation remain raw, as do MIX=0 and BYPASS, so existing
    // diagnostic and transparent modes keep their exact gain semantics.
    const float autoTarget = target_.bypass ? 0.0f
                                           : smoothStep (0.0f, 0.05f, target_.core)
                                                 * smoothStep (0.0f, 0.08f, target_.air)
                                                 * smoothStep (0.0f, 0.05f, target_.mix);

    for (int i = 0; i < numSamples; ++i)
    {
        float wetL = 0.0f, wetR = 0.0f;
        if (fifoCount_ > 0)
        {
            wetL = outputFifoL_[static_cast<size_t> (fifoRead_)];
            wetR = outputFifoR_[static_cast<size_t> (fifoRead_)];
            fifoRead_ = (fifoRead_ + 1) & (fifoCapacity_ - 1);
            --fifoCount_;
        }

        const float inL = left[i];
        const float inR = right[i];

        // Latency-compensated dry path.
        dryRingL_[static_cast<size_t> (dryPosition_)] = inL;
        dryRingR_[static_cast<size_t> (dryPosition_)] = inR;
        const int delayedIndex = (dryPosition_ - latencySamples_ + dryCapacity_) & dryMask_;
        const float dryL = dryRingL_[static_cast<size_t> (delayedIndex)];
        const float dryR = dryRingR_[static_cast<size_t> (delayedIndex)];
        dryPosition_ = (dryPosition_ + 1) & dryMask_;

        // The analyser receives the unmodified stereo signal. The dry path and the delayed wet path are aligned by latencySamples_.
        inputRingL_[static_cast<size_t> (inputRingPos_)] = inL;
        inputRingR_[static_cast<size_t> (inputRingPos_)] = inR;
        ++inputRingPos_;
        if (inputRingPos_ >= fftSize_)
            inputRingPos_ = 0;

        noiseRingM_[static_cast<size_t> (noiseRingPos_)] = noiseM_.next();
        noiseRingS_[static_cast<size_t> (noiseRingPos_)] = noiseS_.next();
        ++noiseRingPos_;
        if (noiseRingPos_ >= fftSize_)
            noiseRingPos_ = 0;

        ++hoppedSamplesSeen_;
        if (hoppedSamplesSeen_ >= hopSize_)
        {
            hoppedSamplesSeen_ = 0;
            processHop();
        }

        mixCurrent_ += mixCoefficient_ * (targetMix - mixCurrent_);
        gainCurrent_ += gainCoefficient_ * (targetGain - gainCurrent_);
        autoStrengthCurrent_ += mixCoefficient_ * (autoTarget - autoStrengthCurrent_);

        const float mixedL = wetL * mixCurrent_ + dryL * (1.0f - mixCurrent_);
        const float mixedR = wetR * mixCurrent_ + dryR * (1.0f - mixCurrent_);
        float autoGain = 1.0f;
        if (autoStrengthCurrent_ > 1.0e-5f)
        {
            const double keyPower = juce::square (autoDryL_.process (dryL))
                                  + juce::square (autoDryR_.process (dryR));
            const double wetPower = juce::square (autoWetL_.process (mixedL))
                                  + juce::square (autoWetR_.process (mixedR));
            autoEnvelopeDry_ += autoEnvelopeCoefficient_ * (keyPower - autoEnvelopeDry_);
            autoEnvelopeWet_ += autoEnvelopeCoefficient_ * (wetPower - autoEnvelopeWet_);
            double levelGain = std::sqrt ((autoEnvelopeDry_ + kAutoPowerFloor)
                                          / (autoEnvelopeWet_ + kAutoPowerFloor));
            levelGain = std::clamp (levelGain, kAutoMinGain, kAutoMaxGain);
            // Do not ride the noise floor or boost digital silence.
            const float keyDb = 10.0f * std::log10 (static_cast<float> (autoEnvelopeDry_) + 1.0e-20f);
            const float gate = smoothStep (kAutoGateClosedDb, kAutoGateOpenDb, keyDb);
            levelGain = 1.0 + (levelGain - 1.0) * static_cast<double> (gate);
            autoGain = static_cast<float> (1.0 + (levelGain - 1.0) * static_cast<double> (autoStrengthCurrent_));
        }

        float outL = mixedL * autoGain;
        float outR = mixedR * autoGain;
        outL *= gainCurrent_;
        outR *= gainCurrent_;
        if (! target_.bypass)
        {
            outL = softClip (outL);
            outR = softClip (outR);
        }
        left[i] = outL;
        right[i] = outR;
    }
}

void SandveilEngine::processHop() noexcept
{
    const int current = framesSeen_;
    const int slot = ringIndex (current);

    auto forwardRing = [this, slot] (const std::vector<float>& ring, int startPos, std::vector<Complex>& destination)
    {
        std::fill (twoN_.begin(), twoN_.end(), 0.0f);
        int p = startPos;
        for (int n = 0; n < fftSize_; ++n)
        {
            twoN_[static_cast<size_t> (n)] = ring[static_cast<size_t> (p)] * window_[static_cast<size_t> (n)];
            if (++p >= fftSize_)
                p = 0;
        }
        fft_->performRealOnlyForwardTransform (twoN_.data(), true);
        for (int k = 0; k < bins_; ++k)
            destination[static_cast<size_t> (slot * bins_ + k)] = Complex (twoN_[static_cast<size_t> (2 * k)], twoN_[static_cast<size_t> (2 * k + 1)]);
    };

    forwardRing (inputRingL_, inputRingPos_, framesL_);
    forwardRing (inputRingR_, inputRingPos_, framesR_);
    forwardRing (noiseRingM_, noiseRingPos_, framesWhiteM_);
    forwardRing (noiseRingS_, noiseRingPos_, framesWhiteS_);

    if (current >= 2)
        processPendingFrame (current - 2, current);

    ++framesSeen_;
}

void SandveilEngine::addToOla (const Complex* spectrum, std::vector<float>& ola, std::vector<float>& destination) noexcept
{
    std::fill (twoN_.begin(), twoN_.end(), 0.0f);
    for (int k = 0; k < bins_; ++k)
    {
        twoN_[static_cast<size_t> (2 * k)] = spectrum[k].real();
        twoN_[static_cast<size_t> (2 * k + 1)] = spectrum[k].imag();
    }
    fft_->performRealOnlyInverseTransform (twoN_.data());

    int p = olaReadPos_;
    for (int n = 0; n < fftSize_; ++n)
    {
        ola[static_cast<size_t> (p)] += twoN_[static_cast<size_t> (n)] * window_[static_cast<size_t> (n)] * olaNormalisation_;
        if (++p >= fftSize_)
            p = 0;
    }

    p = olaReadPos_;
    for (int n = 0; n < hopSize_; ++n)
    {
        destination[static_cast<size_t> (n)] = ola[static_cast<size_t> (p)];
        ola[static_cast<size_t> (p)] = 0.0f;
        if (++p >= fftSize_)
            p = 0;
    }
}

void SandveilEngine::processPendingFrame (int pending, int current) noexcept
{
    const Complex* centerL = framePtr (framesL_, pending);
    const Complex* centerR = framePtr (framesR_, pending);
    const Complex* oneBackL = pending >= 1 ? framePtr (framesL_, pending - 1) : nullptr;
    const Complex* oneForwardL = framePtr (framesL_, pending + 1);
    const Complex* twoBackL = pending >= 2 ? framePtr (framesL_, pending - 2) : nullptr;
    const Complex* twoForwardL = framePtr (framesL_, current);

    const Complex* oneBackR = pending >= 1 ? framePtr (framesR_, pending - 1) : nullptr;
    const Complex* oneForwardR = framePtr (framesR_, pending + 1);
    const Complex* twoBackR = pending >= 2 ? framePtr (framesR_, pending - 2) : nullptr;
    const Complex* twoForwardR = framePtr (framesR_, current);

    const float gateLow = std::clamp (coherenceCurrent_, 0.20f, 0.78f);
    const float gateHigh = std::min (0.98f, gateLow + 0.36f);
    const bool fullVertical = pending >= 2;
    const bool shortVertical = pending >= 1;

    auto extractHarmonic = [&] (const Complex* center,
                                const Complex* oneBack,
                                const Complex* oneForward,
                                const Complex* twoBack,
                                const Complex* twoForward,
                                std::vector<Complex>& harmonic)
    {
        confidence_[0] = 0.0f;
        confidence_[static_cast<size_t> (bins_ - 1)] = 0.0f;
        for (int k = 1; k < bins_ - 1; ++k)
        {
            // Left/right = adjacent frequency bins in this frame.
            const float horizontal = phaseCurvature (center[k - 1], center[k], center[k + 1]);
            float confidence = std::max (horizontal, 0.0f);

            if (shortVertical)
            {
                // Up/down = the two neighbouring frames relative to the centre.
                const float adjacentTime = phaseCurvature (oneBack[k], center[k], oneForward[k]);
                if (fullVertical)
                {
                    // Second time scale spans two hops on either side. It rejects
                    // the correlation that a Hann window leaves in pure noise.
                    const float wideTime = phaseCurvature (twoBack[k], center[k], twoForward[k]);
                    confidence = (confidence > 0.0f && adjacentTime > 0.0f && wideTime > 0.0f)
                                     ? std::cbrt (confidence * adjacentTime * wideTime)
                                     : 0.0f;
                }
                else
                {
                    confidence = (confidence > 0.0f && adjacentTime > 0.0f)
                                     ? std::sqrt (confidence * adjacentTime)
                                     : 0.0f;
                }
            }
            confidence_[static_cast<size_t> (k)] = confidence;
        }
        confidence_[0] = confidence_[1];
        confidence_[static_cast<size_t> (bins_ - 1)] = confidence_[static_cast<size_t> (bins_ - 2)];

        for (int k = 0; k < bins_; ++k)
            mask_[static_cast<size_t> (k)] = smoothStep (gateLow, gateHigh, confidence_[static_cast<size_t> (k)]);

        // Do not blur this mask across bins. On a pure partial the phase
        // curvature alternates between deep nulls and ones across the lobe;
        // a 3-bin blur would smear those nulls over the peak and cost several
        // dB of fundamental. The unsmoothed gate keeps the peak bins intact
        // and leaves the low-energy inter-bin nulls entirely to N2.
        for (int k = 0; k < bins_; ++k)
            harmonic[static_cast<size_t> (k)] = center[k] * mask_[static_cast<size_t> (k)];
    };

    extractHarmonic (centerL, oneBackL, oneForwardL, twoBackL, twoForwardL, specHL_);
    extractHarmonic (centerR, oneBackR, oneForwardR, twoBackR, twoForwardR, specHR_);

    // Express residual as mid/side. N_M and N_S are time-domain band-envelope
    // donors; their phases are discarded for the regenerated air.
    const Complex* whiteM = framePtr (framesWhiteM_, pending);
    const Complex* whiteS = framePtr (framesWhiteS_, pending);
    const float binHz = static_cast<float> (sampleRate_ / static_cast<double> (fftSize_));
    for (int k = 0; k < bins_; ++k)
    {
        const Complex left = centerL[k];
        const Complex right = centerR[k];
        const Complex mid = (left + right) * kInvSqrt2;
        const Complex side = (left - right) * kInvSqrt2;
        const Complex hm = (specHL_[static_cast<size_t> (k)] + specHR_[static_cast<size_t> (k)]) * kInvSqrt2;
        const Complex hs = (specHL_[static_cast<size_t> (k)] - specHR_[static_cast<size_t> (k)]) * kInvSqrt2;
        const Complex nm = mid - hm;
        const Complex ns = side - hs;
        specNM_[static_cast<size_t> (k)] = nm;
        specNS_[static_cast<size_t> (k)] = ns;

        const float magnitudeM = std::abs (nm);
        const float magnitudeS = std::abs (ns);
        float envM = specEnvM_[static_cast<size_t> (k)];
        float envS = specEnvS_[static_cast<size_t> (k)];
        envM += (magnitudeM > envM ? specAttack_ : specRelease_) * (magnitudeM - envM);
        envS += (magnitudeS > envS ? specAttack_ : specRelease_) * (magnitudeS - envS);
        if (envM < 1.0e-10f)
            envM = 0.0f;
        if (envS < 1.0e-10f)
            envS = 0.0f;
        specEnvM_[static_cast<size_t> (k)] = envM;
        specEnvS_[static_cast<size_t> (k)] = envS;

        // White STFT filtering. Each M/S white frame has unit expected power
        // per bin. A small, HF-only synthetic side feed lets centred material
        // still grow luminous air in the stereo field.
        const float hfSpread = 0.5f * smoothStep (800.0f, 4000.0f, static_cast<float> (k) * binHz);
        const float sideEnvelope = widthCurrent_ * std::sqrt (envS * envS + (hfSpread * envM) * (hfSpread * envM));
        specN2M_[static_cast<size_t> (k)] = whiteM[k] * (envM * whiteNormalisation_);
        specN2S_[static_cast<size_t> (k)] = whiteS[k] * (sideEnvelope * whiteNormalisation_);
    }

    // Harmonic-core tilt EQ. N and N2 have already been extracted above, so
    // this only shapes H. Real positive gains preserve H's phase; 0 dB is an
    // exact bypass and leaves the 1.0/1.1 default rendering bit-identical.
    const float coreTilt = std::clamp (coreEqCurrent_, -12.0f, 12.0f);
    if (coreTilt != 0.0f)
    {
        for (int k = 0; k < bins_; ++k)
        {
            const float gain = std::pow (10.0f, 0.05f * coreTilt * coreEqWeight_[static_cast<size_t> (k)]);
            specHL_[static_cast<size_t> (k)] *= gain;
            specHR_[static_cast<size_t> (k)] *= gain;
        }
    }

    publishSpectralMeters (pending);

    addToOla (specHL_.data(), olaHL_, hopHL_);
    addToOla (specHR_.data(), olaHR_, hopHR_);
    addToOla (specNM_.data(), olaNM_, hopNM_);
    addToOla (specNS_.data(), olaNS_, hopNS_);
    addToOla (specN2M_.data(), olaN2M_, hopN2M_);
    addToOla (specN2S_.data(), olaN2S_, hopN2S_);

    olaReadPos_ += hopSize_;
    if (olaReadPos_ >= fftSize_)
        olaReadPos_ -= fftSize_;

    renderWetHop();

    for (int i = 0; i < hopSize_; ++i)
    {
        outputFifoL_[static_cast<size_t> (fifoWrite_)] = wetHopL_[static_cast<size_t> (i)];
        outputFifoR_[static_cast<size_t> (fifoWrite_)] = wetHopR_[static_cast<size_t> (i)];
        fifoWrite_ = (fifoWrite_ + 1) & (fifoCapacity_ - 1);
        ++fifoCount_;
    }

}

void SandveilEngine::renderWetHop() noexcept
{
    const int H = hopSize_;
    const float invH = 1.0f / static_cast<float> (H);

    // Update hop-rate controls. Per-sample ramps below remove zipper noise
    // even when the host is sweeping the large gain controls.
    const float coreStart = coreCurrent_;
    const float airStart = airCurrent_;
    const float coreNow = coreCurrent_ + hopSmoothing_ * (std::clamp (target_.core, 0.0f, 1.5f) - coreCurrent_);
    const float airNow = airCurrent_ + hopSmoothing_ * (std::clamp (target_.air, 0.0f, 2.0f) - airCurrent_);
    const float widthNow = widthCurrent_ + hopSmoothing_ * (std::clamp (target_.width, 0.0f, 2.0f) - widthCurrent_);
    const float toneNow = toneCurrent_ + hopSmoothing_ * (std::clamp (target_.airToneDb, -12.0f, 12.0f) - toneCurrent_);
    const float mosaicNow = mosaicCurrent_ + hopSmoothing_ * (std::clamp (target_.mosaic, 0.0f, 1.0f) - mosaicCurrent_);
    const float envDepthNow = envDepthCurrent_ + hopSmoothing_ * (std::clamp (target_.envDepth, 0.0f, 2.0f) - envDepthCurrent_);
    const float grainNow = grainCurrent_ + hopSmoothing_ * (std::clamp (target_.grain, 0.0f, 1.0f) - grainCurrent_);
    const float grainRateNow = grainRateCurrent_ + hopSmoothing_ * (std::clamp (target_.grainRateHz, 12.0f, 160.0f) - grainRateCurrent_);
    const float coreEqNow = coreEqCurrent_ + hopSmoothing_ * (std::clamp (target_.coreEqDb, -12.0f, 12.0f) - coreEqCurrent_);
    const float airEqNow = airEqCurrent_ + hopSmoothing_ * (std::clamp (target_.airEqDb, -12.0f, 12.0f) - airEqCurrent_);
    coherenceCurrent_ += hopSmoothing_ * (std::clamp (target_.coherence, 0.25f, 0.75f) - coherenceCurrent_);
    coreCurrent_ = coreNow;
    airCurrent_ = airNow;
    widthCurrent_ = widthNow;
    toneCurrent_ = toneNow;
    mosaicCurrent_ = mosaicNow;
    envDepthCurrent_ = envDepthNow;
    grainCurrent_ = grainNow;
    grainRateCurrent_ = grainRateNow;
    coreEqCurrent_ = coreEqNow;
    airEqCurrent_ = airEqNow;

    // GRAIN is an envelope created independently of N. A Poisson stream of
    // random shots per band feeds a fast exponential decay. tau = 0.6/rate
    // makes faster settings finer as well as denser. The per-band impulse
    // scale gives this envelope a long-run mean of one; the constant makeup
    // compensates its variance so GRAIN sculpts dynamics without simply
    // raising the RMS of the air layer.
    const double grainDecay = std::exp (-static_cast<double> (grainRateNow) / (static_cast<double> (kGrainTailRatio) * sampleRate_));
    const uint32_t grainEventThreshold = static_cast<uint32_t> (std::clamp (static_cast<double> (grainRateNow) / sampleRate_ * 4294967296.0, 0.0, 4294967295.0));
    constexpr float grainImpulseScale = 1.0f / (kGrainTailRatio * kGrainMeanAmp);
    const float grainMakeup = 1.0f / std::sqrt (1.0f + grainNow * grainNow * kGrainVariance);
    for (int k = 0; k < kBandCount; ++k)
    {
        const size_t index = static_cast<size_t> (k);
        pulseRateCurrent_[index] += hopSmoothing_ * (std::clamp (target_.pulseRateHz[index], 1.0f, 1000.0f) - pulseRateCurrent_[index]);
        pulseDepthCurrent_[index] += hopSmoothing_ * (std::clamp (target_.pulseDepth[index], 0.0f, 1.0f) - pulseDepthCurrent_[index]);
    }

    // Dense 16-band time-domain filter bank on N_M, N_S, N2raw_M, N2raw_S.
    banks_[0].process (hopNM_.data(), H, scalarScratchA_.data(), scalarScratchB_.data(), bandOutput_[0].data());
    banks_[1].process (hopNS_.data(), H, scalarScratchA_.data(), scalarScratchB_.data(), bandOutput_[1].data());
    banks_[2].process (hopN2M_.data(), H, scalarScratchA_.data(), scalarScratchB_.data(), bandOutput_[2].data());
    banks_[3].process (hopN2S_.data(), H, scalarScratchA_.data(), scalarScratchB_.data(), bandOutput_[3].data());

    // Side high-frequency mosaic. The time grid is quantised to whole STFT hops;
    // each frequency row is one Linkwitz band. A 3.5 ms cosine fade makes the
    // rectangular cells click-free. The grid is EVEN/amplitude-style, not
    // pseudorandom time-domain stutter of the dry signal.
    const int blocksPerHop = std::clamp (static_cast<int> (std::lround ((std::clamp (target_.blockMs, 25.0f, 200.0f) * 0.001 * sampleRate_) / static_cast<double> (hopSize_))), 1, 64);
    const int currentTimeBlock = (framesSeen_ - 2) / blocksPerHop;
    const float density = std::clamp (target_.density, 0.25f, 1.0f);
    if (currentTimeBlock != activeMosaicBlock_)
    {
        gatePrevious_ = gateCurrent_;
        for (int k = 0; k < kBandCount; ++k)
        {
            // Pair adjacent high bands into shared mosaic rows. This is what
            // turns the side layer into broad rectangular bricks in a log
            // spectrogram instead of six thin, independent noise ribbons.
            const int rowKey = (k >= 12 && k <= 15) ? 12 + (k - 12) / 2 : k;
            const uint64_t cell = static_cast<uint64_t> (currentTimeBlock + 1000) * 0x9e3779b97f4a7c15ULL
                                ^ static_cast<uint64_t> (rowKey + 17) * 0xbf58476d1ce4e5b9ULL
                                ^ static_cast<uint64_t> (blocksPerHop) * 0x94d049bb133111ebULL
                                ^ 0x53414e445645494cULL;
            const double selector = hashUnit (cell ^ 0x1111222233334444ULL);
            const double nuance = hashUnit (cell ^ 0x5555666677778888ULL);
            gateCurrent_[static_cast<size_t> (k)] = selector < density
                ? static_cast<float> (0.74 + 0.26 * nuance)
                : static_cast<float> (0.06 + 0.16 * nuance);
        }
        activeMosaicBlock_ = currentTimeBlock;
        gateFadeRemaining_ = gateFadeLength_;
    }

    int liveMask = 0;
    const float strength = std::clamp (mosaicNow, 0.0f, 1.0f);
    for (int k = 0; k < kBandCount; ++k)
    {
        const bool gated = bandCentresHz_[static_cast<size_t> (k)] >= target_.sideFromHz;
        if (gated && strength > 0.1f)
            liveMask |= (1 << k);
    }
    mosaicMask_.store (liveMask & 0xffff, std::memory_order_relaxed);
    mosaicBlock_.store (blocksPerHop * H, std::memory_order_relaxed);

    std::fill (wetHopL_.begin(), wetHopL_.end(), 0.0f);
    std::fill (wetHopR_.begin(), wetHopR_.end(), 0.0f);

    for (int k = 0; k < kBandCount; ++k)
    {
        std::array<float, 4> rms {};
        for (int stream = 0; stream < 4; ++stream)
        {
            const float* band = bandOutput_[stream].data() + static_cast<size_t> (k * H);
            double sum = 0.0;
            for (int i = 0; i < H; ++i)
                sum += static_cast<double> (band[i]) * static_cast<double> (band[i]);
            rms[static_cast<size_t> (stream)] = static_cast<float> (std::sqrt (sum * static_cast<double> (invH) + 1.0e-20));
            float& env = bandEnvelope_[static_cast<size_t> (stream)][static_cast<size_t> (k)];
            env += (rms[static_cast<size_t> (stream)] > env ? envelopeAttack_ : envelopeRelease_) * (rms[static_cast<size_t> (stream)] - env);
            if (env < 1.0e-10f)
                env = 0.0f;
        }

        const float envNM = bandEnvelope_[0][static_cast<size_t> (k)];
        const float envNS = bandEnvelope_[1][static_cast<size_t> (k)];
        const float envAirM = bandEnvelope_[2][static_cast<size_t> (k)];
        const float envAirS = bandEnvelope_[3][static_cast<size_t> (k)];

        // Target envelopes come from N's real band loudness. The side target
        // also contains the controlled HF spread feed used above.
        const float targetM = envNM;
        const float spread = spreadByBand_[static_cast<size_t> (k)] * widthNow * envNM;
        const float sideVoice = widthNow * envNS;
        const float targetS = std::sqrt (sideVoice * sideVoice + spread * spread);
        constexpr float levelFloor = 1.0e-6f;
        // A finite gain ceiling prevents an unlucky near-zero noise-band draw
        // from being amplified into a grain burst. Stage 1 already normalises
        // the white field, so the matched bands normally sit near unity.
        float gainMNew = targetM > levelFloor ? std::clamp (targetM / (envAirM + levelFloor), 0.0f, 1.8f) : 0.0f;
        float gainSNew = targetS > levelFloor ? std::clamp (targetS / (envAirS + levelFloor), 0.0f, 1.8f) : 0.0f;
        // ENV DEPTH shapes the measured N loudness before it is imprinted on
        // N2. The ratio g already contains N2raw's own stochastic fluctuation;
        // raising it to D blends the two envelopes geometrically. D=1 is the
        // original 1.0 release, D=0 leaves pure stage-1 spectral shaping, and
        // D>1 exaggerates the residual's fast loudness contours.
        auto depthShaped = [envDepthNow] (float g) noexcept -> float
        {
            if (g <= 0.0f)
                return 0.0f;
            if (envDepthNow <= 0.0f)
                return 1.0f;
            if (envDepthNow == 1.0f)
                return g;
            return std::pow (g, envDepthNow);
        };
        gainMNew = depthShaped (gainMNew);
        gainSNew = depthShaped (gainSNew);
        const float gainMStart = gainPreviousM_[static_cast<size_t> (k)];
        const float gainSStart = gainPreviousS_[static_cast<size_t> (k)];
        gainPreviousM_[static_cast<size_t> (k)] = gainMNew;
        gainPreviousS_[static_cast<size_t> (k)] = gainSNew;

        // TONE is the original HF-only sheen. AIR EQ is an independent, wider
        // one-knob tilt EQ for the whole N2 layer (coarse 16-band magnitudes).
        const float colour = std::pow (10.0f, 0.05f * (toneNow * tiltWeight_[static_cast<size_t> (k)]
                                                          + airEqNow * airEqWeight_[static_cast<size_t> (k)]));
        const float* bandNM = bandOutput_[0].data() + static_cast<size_t> (k * H);
        const float* bandNS = bandOutput_[1].data() + static_cast<size_t> (k * H);
        const float* bandAirM = bandOutput_[2].data() + static_cast<size_t> (k * H);
        const float* bandAirS = bandOutput_[3].data() + static_cast<size_t> (k * H);
        (void) bandNM;
        (void) bandNS;

        const bool gated = bandCentresHz_[static_cast<size_t> (k)] >= target_.sideFromHz;
        const float previousGate = gatePrevious_[static_cast<size_t> (k)];
        const float currentGate = gateCurrent_[static_cast<size_t> (k)];
        const int fadeLength = gateFadeRemaining_;
        double airPower = 0.0;
        uint64_t grainRng = grainRng_[static_cast<size_t> (k)];
        float grainLevel = grainLevel_[static_cast<size_t> (k)];
        const float pulseRateNow = pulseRateCurrent_[static_cast<size_t> (k)];
        const float pulseDepthNow = pulseDepthCurrent_[static_cast<size_t> (k)];
        float pulsePhase = pulsePhase_[static_cast<size_t> (k)];
        const float pulsePhaseIncrement = pulseRateNow / static_cast<float> (sampleRate_);
        // RMS makeup for m = 1 - d*(1-P). Exact unity at depth 0.
        const float pulseEnergy = 1.0f - 2.0f * pulseDepthNow * (1.0f - kPulseMean)
                                + pulseDepthNow * pulseDepthNow * kPulseOneMinusMeanSquare;
        const float pulseMakeup = 1.0f / std::sqrt (std::max (pulseEnergy, 1.0e-6f));

        for (int i = 0; i < H; ++i)
        {
            const float fraction = (static_cast<float> (i) + 0.5f) * invH;
            const float gainM = gainMStart + (gainMNew - gainMStart) * fraction;
            const float gainS = gainSStart + (gainSNew - gainSStart) * fraction;
            float yM = bandAirM[i] * gainM * colour;
            float gate = 1.0f;
            if (gated && strength > 0.0f)
            {
                float rawGate = currentGate;
                if (i < fadeLength)
                {
                    const float t = (static_cast<float> (i) + 0.5f) / static_cast<float> (std::max (1, fadeLength));
                    rawGate = previousGate + (currentGate - previousGate) * (t * t * (3.0f - 2.0f * t));
                }
                gate = (1.0f - strength) + strength * rawGate;
            }
            float yS = bandAirS[i] * gainS * colour * gate;
            if (grainNow > 0.0f)
            {
                grainRng += kGolden;
                const uint64_t bits = mix64 (grainRng);
                const uint32_t ticket = static_cast<uint32_t> (bits >> 32);
                grainLevel *= static_cast<float> (grainDecay);
                if (ticket < grainEventThreshold)
                {
                    const float unit = static_cast<float> (static_cast<uint32_t> (bits)) * (1.0f / 4294967296.0f);
                    const float amplitude = 0.5f + 0.5f * unit;
                    grainLevel += amplitude * grainImpulseScale;
                }
                const float envelope = std::min (grainLevel, kGrainCeiling);
                const float synth = grainMakeup * (1.0f + grainNow * (envelope - 1.0f));
                yM *= synth;
                yS *= synth;
            }
            // Periodic fast grain envelope: one smooth bell per cycle, per
            // band. Mid and Side share the band envelope. It runs even when
            // GRAIN=0, so periodic grains can be used alone, and multiplies
            // with the random-shot factor when both are active. Depth 0 is
            // exact unity and does not alter the legacy default sound.
            if (pulseDepthNow > 0.0f)
            {
                const float bell = std::exp (kPulseKappa * (std::cos (2.0f * kPi * pulsePhase) - 1.0f));
                const float periodic = pulseMakeup * (1.0f - pulseDepthNow * (1.0f - bell));
                yM *= periodic;
                yS *= periodic;
            }
            pulsePhase += pulsePhaseIncrement;
            if (pulsePhase >= 1.0f)
                pulsePhase -= std::floor (pulsePhase);
            wetHopL_[static_cast<size_t> (i)] += yM;
            wetHopR_[static_cast<size_t> (i)] += yS;
            airPower += static_cast<double> (yM) * yM + static_cast<double> (yS) * yS;
        }
        if (grainNow > 0.0f)
        {
            grainRng_[static_cast<size_t> (k)] = grainRng;
            grainLevel_[static_cast<size_t> (k)] = grainLevel;
        }
        pulsePhase_[static_cast<size_t> (k)] = pulsePhase;

        const float rmsOut = static_cast<float> (std::sqrt (airPower * static_cast<double> (invH) + 1.0e-20));
        const float db = 20.0f * std::log10 (std::max (rmsOut, 1.0e-9f));
        const float targetMeter = std::clamp ((db + 72.0f) / 72.0f, 0.0f, 1.0f);
        airMeterSmooth_[static_cast<size_t> (k)] += 0.22f * (targetMeter - airMeterSmooth_[static_cast<size_t> (k)]);
        airMeter_[static_cast<size_t> (k)].store (airMeterSmooth_[static_cast<size_t> (k)], std::memory_order_relaxed);
    }

    // Sum to L/R and overlay the preserved coherent harmonic core.
    for (int i = 0; i < H; ++i)
    {
        const float fraction = (static_cast<float> (i) + 0.5f) * invH;
        const float core = coreStart + (coreNow - coreStart) * fraction;
        const float air = airStart + (airNow - airStart) * fraction;
        const float shapedM = wetHopL_[static_cast<size_t> (i)];
        const float shapedS = wetHopR_[static_cast<size_t> (i)];
        const float n2L = (shapedM + shapedS) * kInvSqrt2;
        const float n2R = (shapedM - shapedS) * kInvSqrt2;
        wetHopL_[static_cast<size_t> (i)] = core * hopHL_[static_cast<size_t> (i)] + air * n2L;
        wetHopR_[static_cast<size_t> (i)] = core * hopHR_[static_cast<size_t> (i)] + air * n2R;
    }

    gateFadeRemaining_ = std::max (0, gateFadeRemaining_ - H);
}

void SandveilEngine::publishSpectralMeters (int pending) noexcept
{
    const float highHz = std::min (20000.0f, static_cast<float> (0.46 * sampleRate_));
    constexpr float lowHz = 45.0f;
    const float binHz = static_cast<float> (sampleRate_ / static_cast<double> (fftSize_));
    const float reference = static_cast<float> (fftSize_) * static_cast<float> (fftSize_) * 0.125f;
    const Complex* rawL = framePtr (framesL_, pending);
    const Complex* rawR = framePtr (framesR_, pending);

    for (int m = 0; m < kMeterBands; ++m)
    {
        const float f0 = lowHz * std::pow (highHz / lowHz, static_cast<float> (m) / static_cast<float> (kMeterBands));
        const float f1 = lowHz * std::pow (highHz / lowHz, static_cast<float> (m + 1) / static_cast<float> (kMeterBands));
        int k0 = std::max (1, static_cast<int> (std::floor (f0 / binHz)));
        int k1 = std::min (bins_ - 2, static_cast<int> (std::ceil (f1 / binHz)));
        if (k1 < k0)
            k1 = k0;
        double harmonicPower = 0.0;
        double residualPower = 0.0;
        double rawPower = 0.0;
        for (int k = k0; k <= k1; ++k)
        {
            harmonicPower += std::norm (specHL_[static_cast<size_t> (k)]) + std::norm (specHR_[static_cast<size_t> (k)]);
            residualPower += std::norm (specNM_[static_cast<size_t> (k)]) + std::norm (specNS_[static_cast<size_t> (k)]);
            rawPower += std::norm (rawL[k]) + std::norm (rawR[k]);
        }
        const float hTarget = normalizedDb (static_cast<float> (harmonicPower), reference);
        const float rTarget = normalizedDb (static_cast<float> (residualPower), reference);
        // Raw input X = H + N. Before the gate this is simply |X_L|^2 + |X_R|^2,
        // so the UI can draw the untouched source spectrum beside the rebuilt air.
        // Read |X|^2 from the untouched input frames, not from H+N, so the
        // input-spectrum display stays raw even when the harmonic EQ is active.
        const float inputTarget = normalizedDb (static_cast<float> (rawPower), reference);
        hMeterSmooth_[static_cast<size_t> (m)] += 0.24f * (hTarget - hMeterSmooth_[static_cast<size_t> (m)]);
        rMeterSmooth_[static_cast<size_t> (m)] += 0.24f * (rTarget - rMeterSmooth_[static_cast<size_t> (m)]);
        inputMeterSmooth_[static_cast<size_t> (m)] += 0.32f * (inputTarget - inputMeterSmooth_[static_cast<size_t> (m)]);
        hMeter_[static_cast<size_t> (m)].store (hMeterSmooth_[static_cast<size_t> (m)], std::memory_order_relaxed);
        rMeter_[static_cast<size_t> (m)].store (rMeterSmooth_[static_cast<size_t> (m)], std::memory_order_relaxed);
        inputMeter_[static_cast<size_t> (m)].store (inputMeterSmooth_[static_cast<size_t> (m)], std::memory_order_relaxed);
    }
}
} // namespace sandveil
