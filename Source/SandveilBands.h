#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace sandveil
{
// A 4th-order Linkwitz-Riley crossover built from two identical Butterworth
// biquad sections. A binary tree of these crossovers splits the signal into
// 16 phase-aligned-to-the-tree bands whose magnitudes sum to unity.
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept { z1 = z2 = 0.0; }

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setButterworth (double sampleRate, double cutoff, bool highPass) noexcept
    {
        constexpr double q = 0.70710678118654752440;
        const double pi = 3.14159265358979323846;
        const double fc = std::clamp (cutoff, 8.0, 0.49 * sampleRate);
        const double w0 = 2.0 * pi * fc / sampleRate;
        const double cs = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        if (! highPass)
        {
            b0 = ((1.0 - cs) * 0.5) / a0;
            b1 = (1.0 - cs) / a0;
            b2 = b0;
        }
        else
        {
            b0 = ((1.0 + cs) * 0.5) / a0;
            b1 = -(1.0 + cs) / a0;
            b2 = b0;
        }
        a1 = (-2.0 * cs) / a0;
        a2 = (1.0 - alpha) / a0;
        reset();
    }
};

class LinkwitzBank
{
public:
    static constexpr int kLeafCount = 16;
    static constexpr int kNodeCount = 15;

    void prepare (double sampleRate, const std::array<double, kLeafCount + 1>& edges)
    {
        sr_ = sampleRate;
        configureNode (1, 0, kLeafCount, edges);
    }

    void reset() noexcept
    {
        for (auto& n : nodes_)
        {
            n.lowA.reset();
            n.lowB.reset();
            n.highA.reset();
            n.highB.reset();
        }
    }

    // Produces bands [band * count + sample]. scratchA/B must each hold
    // kLeafCount * count floats. Their previous contents are not significant.
    void process (const float* input, int count, float* scratchA, float* scratchB, float* bands) noexcept
    {
        const float* current = input;

        for (int depth = 0; depth < 4; ++depth)
        {
            const int nodeCount = 1 << depth;
            float* destination = depth == 3 ? bands : ((depth & 1) == 0 ? scratchA : scratchB);

            for (int n = 0; n < nodeCount; ++n)
            {
                auto& node = nodes_[nodeCount + n - 1];
                const float* source = current + n * count;
                float* low = destination + (2 * n) * count;
                float* high = destination + (2 * n + 1) * count;

                for (int i = 0; i < count; ++i)
                {
                    const double x = static_cast<double> (source[i]);
                    low[i] = static_cast<float> (node.lowA.process (node.lowB.process (x)));
                    high[i] = static_cast<float> (node.highA.process (node.highB.process (x)));
                }
            }
            current = destination;
        }
    }

private:
    struct Node
    {
        Biquad lowA, lowB, highA, highB;
    };

    void configureNode (int heapIndex, int firstBand, int bandCount, const std::array<double, kLeafCount + 1>& edges)
    {
        if (bandCount <= 1)
            return;
        const int half = bandCount / 2;
        const double cutoff = edges[firstBand + half];
        auto& node = nodes_[heapIndex - 1];
        node.lowA.setButterworth (sr_, cutoff, false);
        node.lowB = node.lowA;
        node.highA.setButterworth (sr_, cutoff, true);
        node.highB = node.highA;
        configureNode (heapIndex * 2, firstBand, half, edges);
        configureNode (heapIndex * 2 + 1, firstBand + half, half, edges);
    }

    double sr_ = 48000.0;
    std::array<Node, kNodeCount> nodes_ {};
};
} // namespace sandveil
