#include "MinBlep.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace aptum
{

namespace
{
    using Complex = std::complex<double>;
    constexpr double pi = 3.14159265358979323846;

    /** In-place radix-2 FFT (size must be a power of two); inverse is scaled by 1/n. */
    void fft (std::vector<Complex>& a, bool inverse)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap (a[i], a[j]);
        }

        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double angle = 2.0 * pi / (double) len * (inverse ? 1.0 : -1.0);
            for (size_t i = 0; i < n; i += len)
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const Complex w (std::cos (angle * (double) k), std::sin (angle * (double) k));
                    const Complex u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                }
        }

        if (inverse)
            for (auto& x : a)
                x /= (double) n;
    }
}

const MinBlep& MinBlep::instance()
{
    static const MinBlep blep;
    return blep;
}

MinBlep::MinBlep()
{
    constexpr int zeros = 8;                     // sinc zero crossings each side
    constexpr int n = 2 * zeros * phases;        // prototype span, in table points
    constexpr size_t m = (size_t) 1 << 15;       // cepstrum FFT size (zero padded: little cepstral aliasing)

    // Windowed sinc at `phases` x the render rate, cutoff at the render rate's Nyquist
    std::vector<Complex> a (m, 0.0);
    for (int k = 0; k <= n; ++k)
    {
        const double x = (double) (k - n / 2) / phases;
        const double sinc = x == 0.0 ? 1.0 : std::sin (pi * x) / (pi * x);
        const double r = 2.0 * pi * k / n;
        const double window = 0.35875 - 0.48829 * std::cos (r) + 0.14128 * std::cos (2.0 * r) - 0.01168 * std::cos (3.0 * r);
        a[(size_t) k] = sinc * window;
    }

    // Minimum phase via the real cepstrum: fold the anti-causal part onto the causal one
    fft (a, false);
    for (auto& x : a)
        x = std::log (std::max (std::abs (x), 1.0e-12));
    fft (a, true);
    for (size_t k = 1; k < m / 2; ++k)
        a[k] *= 2.0;
    for (size_t k = m / 2 + 1; k < m; ++k)
        a[k] = 0.0;
    fft (a, false);
    for (auto& x : a)
        x = std::exp (x);
    fft (a, true);

    // Integrate to a step, normalise its final value to 1, keep the residual
    double total = 0.0;
    for (const auto& x : a)
        total += x.real();

    const int points = length * phases;
    table.assign ((size_t) points + 1, 0.0f);
    double step = 0.0;
    for (int k = 0; k < points; ++k)
    {
        step += a[(size_t) k].real();
        double residual = step / total - 1.0;

        // Taper the last two samples so the truncated residual ends at exactly 0
        const int taper = 2 * phases;
        if (k > points - taper)
            residual *= 0.5 + 0.5 * std::cos (pi * (double) (k - (points - taper)) / taper);

        table[(size_t) k] = (float) residual;
    }
}

} // namespace aptum
