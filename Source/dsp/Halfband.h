#pragma once

#include <array>
#include <cstddef>

namespace aptum
{

/** 2x up/down sampler: a 12th-order polyphase IIR halfband (two chains of six first-order
    allpasses, H(z) = (A(z^2) + z^-1 B(z^2)) / 2), run at the low rate in both directions.
    Flat to 0.48 of the base rate (-3 dB at Nyquist), about -105 dB from 0.52 up.
    Minimum-phase-ish: ~2 base-rate samples of group delay per direction at low frequencies. */
class Halfband2x
{
public:
    void reset() noexcept { *this = {}; }

    /** One base-rate sample in, two high-rate samples out. */
    void up (double x, double& out0, double& out1) noexcept
    {
        out0 = upA.run (coeffA, x);
        out1 = upB.run (coeffB, x);
    }

    /** Two high-rate samples in, one base-rate sample out. */
    double down (double in0, double in1) noexcept
    {
        const double out = 0.5 * (downA.run (coeffA, in0) + downOldB);
        downOldB = downB.run (coeffB, in1);
        return out;
    }

private:
    static constexpr int stages = 6;
    static constexpr std::array<double, stages> coeffA { 0.036681502163648017, 0.2746317593794541, 0.56109896978791948,
                                                         0.769741833862266,    0.8922608180038789, 0.962094548378084 };
    static constexpr std::array<double, stages> coeffB { 0.13654762463195771, 0.42313861743656667, 0.6775400499741616,
                                                         0.839889624849638,   0.9315419599631839,  0.9878163707328971 };

    struct Chain
    {
        std::array<double, stages> x1 {}, y1 {};

        double run (const std::array<double, stages>& c, double x) noexcept
        {
            for (int i = 0; i < stages; ++i)
            {
                const double y = c[(std::size_t) i] * (x - y1[(std::size_t) i]) + x1[(std::size_t) i];   // (a + z^-1) / (1 + a z^-1)
                x1[(std::size_t) i] = x;
                y1[(std::size_t) i] = y;
                x = y;
            }
            return x;
        }
    };

    Chain upA, upB, downA, downB;
    double downOldB = 0.0;
};

} // namespace aptum
