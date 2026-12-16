#include "AnalogBank.h"

#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <map>
#include <mutex>

namespace aptum
{

namespace
{
    constexpr int drawOrder = 14;
    constexpr int drawSize  = 1 << drawOrder;   // 16384-point drawing (4x the table)
    constexpr int tableOrder = 12;
    constexpr double pi = juce::MathConstants<double>::pi;

    double bandHz (int b) { return AnalogBank::baseHz * std::pow (2.0, b * 0.5); }

    /** Saw flyback length as a fraction of the cycle - grows with pitch. */
    double resetFraction (const ShapeModel& m, double hz)
    {
        return juce::jlimit (0.0, 0.45, (double) m.resetUs * 1.0e-6 * hz);
    }

    /** Saw ramp core: rises -1 -> +1, flyback at the start of the cycle (phase 0). */
    double drawSaw (const ShapeModel& m, double hz, double t, bool linearCore)
    {
        if (linearCore)
            return 2.0 * t - 1.0;

        const double r = resetFraction (m, hz);

        if (t < r)   // capacitor discharge: smooth fall from +1 to -1
            return std::cos (pi * t / r);

        const double u = (t - r) / (1.0 - r);

        // Exponential charge (leakage): curvature grows with the period for VCOs, constant for DCOs
        const double c = juce::jlimit (0.0, 4.0, (double) m.rampCurve * std::pow (modelRefHz / hz, (double) m.curveTrack));
        double v = c < 1.0e-4 ? 2.0 * u - 1.0
                              : -1.0 + 2.0 * (1.0 - std::exp (-c * u)) / (1.0 - std::exp (-c));

        if (m.spike > 0.0f)
        {
            const double w = juce::jmax ((double) m.spikeUs * 1.0e-6 * hz, 1.0 / drawSize);
            v -= m.spike * std::exp (-(t - r) / w);
        }

        return v;
    }

    /**
        Triangle into buf: -1 at phase 0.75, +1 at 0.25 (ideal). Character:
          - skew (static rise/fall asymmetry)
          - reset notch at the peak: saw-core chips fold the saw into a triangle, so the
            flyback leaves a dip whose width is the reset time -> wider at high notes
          - static tanh peak rounding
          - shaper slew: a moving average over triSlewUs -> rounding grows with pitch
    */
    void drawTri (const ShapeModel& m, double hz, std::vector<double>& buf)
    {
        const double d = 0.5 + m.triSkew;
        const double k = m.triRound * 3.0;
        const double r = resetFraction (m, hz);
        const double peak = d - 0.25;   // phase of the +1 peak

        for (int i = 0; i < drawSize; ++i)
        {
            const double t = (double) i / drawSize;
            const double u = std::fmod (t + 0.25, 1.0);   // 0 at the trough
            double v = u < d ? -1.0 + 2.0 * u / d
                             :  1.0 - 2.0 * (u - d) / (1.0 - d);

            if (m.triNotch > 0.0f && r > 0.0)
            {
                double x = t - peak;
                x -= std::round (x);   // circular distance to the peak
                if (std::abs (x) < 0.5 * r)
                    v -= m.triNotch * std::cos (pi * x / r);   // half-cosine dip, full depth at the peak
            }

            if (k > 1.0e-3)
                v = std::tanh (k * v) / std::tanh (k);

            buf[(size_t) i] = v;
        }

        // Slew: circular moving average, window = slew time in cycles
        const int w = juce::roundToInt (juce::jlimit (0.0, 0.2, (double) m.triSlewUs * 1.0e-6 * hz) * drawSize);
        if (w > 1)
        {
            std::vector<double> prefix ((size_t) drawSize + 1, 0.0);
            for (int i = 0; i < drawSize; ++i)
                prefix[(size_t) i + 1] = prefix[(size_t) i] + buf[(size_t) i];

            const double total = prefix[(size_t) drawSize];
            auto sumTo = [&] (int j)   // sum of buf[0 .. j), j may wrap either way
            {
                const int wraps = j >= 0 ? j / drawSize : -((-j + drawSize - 1) / drawSize);
                return wraps * total + prefix[(size_t) (j - wraps * drawSize)];
            };

            std::vector<double> out ((size_t) drawSize);
            const int half = w / 2;
            for (int i = 0; i < drawSize; ++i)
                out[(size_t) i] = (sumTo (i - half + w) - sumTo (i - half)) / w;

            buf.swap (out);
        }
    }

    /** Sine shaped from the model's (processed) triangle, so it inherits notch and slew. */
    void drawSine (const ShapeModel& m, double hz, std::vector<double>& buf)
    {
        drawTri (m, hz, buf);
        for (auto& v : buf)
        {
            const double ideal = std::sin (pi * 0.5 * v);
            const double diffPair = std::tanh (1.8 * v) / std::tanh (1.8);
            v = (1.0 - m.sineShape) * ideal + m.sineShape * diffPair;
        }
    }

    struct Builder
    {
        juce::dsp::FFT forward { drawOrder };
        juce::dsp::FFT inverse { tableOrder };
        std::vector<float> drawBuf = std::vector<float> ((size_t) drawSize * 2);
        std::vector<float> tableBuf = std::vector<float> ((size_t) AnalogBank::size * 2);
        std::vector<double> shapeBuf = std::vector<double> ((size_t) drawSize);
        float calibration = 1.0f;

        Builder()
        {
            // Calibrate forward+inverse scale/sign with a unit sine (must read +1 at a quarter cycle)
            for (int i = 0; i < drawSize; ++i)
                drawBuf[(size_t) i] = (float) std::sin (2.0 * pi * i / drawSize);

            std::vector<float> out;
            transfer (nullptr, 0.0, 1, out);
            calibration = 1.0f / out[(size_t) AnalogBank::size / 4];
        }

        /** drawBuf (time domain) -> spectrum -> filters -> truncate -> table (size + 1, guard sample). */
        void transfer (const ShapeModel* m, double hz, int numHarmonics, std::vector<float>& out)
        {
            std::fill (drawBuf.begin() + drawSize, drawBuf.end(), 0.0f);
            forward.performRealOnlyForwardTransform (drawBuf.data(), true);

            std::fill (tableBuf.begin(), tableBuf.end(), 0.0f);

            for (int n = 1; n <= numHarmonics; ++n)
            {
                std::complex<double> x (drawBuf[(size_t) (2 * n)], drawBuf[(size_t) (2 * n + 1)]);

                if (m != nullptr)
                {
                    const double f = n * hz;
                    if (m->couplingHz > 0.0f)
                    {
                        const std::complex<double> jw (0.0, f / m->couplingHz);
                        x *= jw / (1.0 + jw);   // one-pole high-pass (AC coupling)
                    }
                    if (m->bufferLpHz > 0.0f)
                        x *= 1.0 / (1.0 + std::complex<double> (0.0, f / m->bufferLpHz));   // one-pole low-pass
                }

                tableBuf[(size_t) (2 * n)]     = (float) x.real();
                tableBuf[(size_t) (2 * n + 1)] = (float) x.imag();
            }

            inverse.performRealOnlyInverseTransform (tableBuf.data());

            out.resize ((size_t) AnalogBank::size + 1);
            for (int i = 0; i < AnalogBank::size; ++i)
                out[(size_t) i] = tableBuf[(size_t) i] * calibration;
            out[(size_t) AnalogBank::size] = out[0];
        }

        void render (const ShapeModel& m, AnalogBank::Shape shape, double hz, int numHarmonics, std::vector<float>& out)
        {
            using Shape = AnalogBank::Shape;
            const bool saturate = m.drive > 0.0f && shape != Shape::PulseSaw;
            const double k = 1.0 + 2.0 * m.drive;

            shapeBuf.resize ((size_t) drawSize);

            switch (shape)
            {
                case Shape::Saw:
                case Shape::PulseSaw:
                    for (int i = 0; i < drawSize; ++i)
                        shapeBuf[(size_t) i] = drawSaw (m, hz, (double) i / drawSize, shape == Shape::PulseSaw);
                    break;
                case Shape::Tri:   drawTri (m, hz, shapeBuf);  break;
                case Shape::Sine:  drawSine (m, hz, shapeBuf); break;
                case Shape::Count: break;
            }

            for (int i = 0; i < drawSize; ++i)
            {
                double v = shapeBuf[(size_t) i];

                if (saturate)
                    v = std::tanh (k * v) / std::tanh (k);

                drawBuf[(size_t) i] = (float) v;
            }

            transfer (&m, hz, numHarmonics, out);
        }
    };

    double rms (const float* t)
    {
        double sum = 0.0;
        for (int i = 0; i < AnalogBank::size; ++i)
            sum += (double) t[i] * t[i];
        return std::sqrt (sum / AnalogBank::size);
    }
}

std::shared_ptr<const AnalogBank> AnalogBank::forSampleRate (double sampleRate)
{
    static std::mutex mutex;
    static std::map<int, std::shared_ptr<const AnalogBank>> cache;

    const std::lock_guard<std::mutex> lock (mutex);
    const int key = juce::roundToInt (sampleRate);

    auto& entry = cache[key];
    if (entry == nullptr)
        entry = std::make_shared<const AnalogBank> ((double) key);

    return entry;
}

AnalogBank::AnalogBank (double sr) : sampleRate (sr)
{
    tables.resize ((size_t) NumModels * (size_t) Shape::Count * (size_t) numBands * (size_t) (size + 1));

    Builder builder;
    std::vector<float> table;

    // Reference band (contains modelRefHz) used to level-match models against Ideal
    const int refBand = bandFor (modelRefHz).index;

    for (int model = 0; model < NumModels; ++model)
    {
        const auto& m = shapeModels[(size_t) model];

        for (int s = 0; s < (int) Shape::Count; ++s)
        {
            const auto shape = (Shape) s;

            for (int b = 0; b < numBands; ++b)
            {
                const double hz = bandHz (b);

                // Top harmonic must stay below Nyquist up to the next band (where this table fades out)
                const double topHz = b + 1 < numBands ? bandHz (b + 1) : sampleRate * 0.5;
                const int harmonics = juce::jlimit (1, WavetableBank::maxHarmonics, (int) (0.5 * sampleRate / topHz));

                builder.render (m, shape, hz, harmonics, table);
                std::copy (table.begin(), table.end(), tables.begin() + (std::ptrdiff_t) (index (model, shape, b) * (size_t) (size + 1)));
            }

            // Loudness match to the ideal shape (Ideal itself is left as is)
            if (model != ModelIdeal)
            {
                const double gain = rms (get (ModelIdeal, shape, refBand)) / juce::jmax (1.0e-9, rms (get (model, shape, refBand)));
                for (int b = 0; b < numBands; ++b)
                {
                    auto* t = tables.data() + index (model, shape, b) * (size_t) (size + 1);
                    for (int i = 0; i <= size; ++i)
                        t[i] = (float) (t[i] * gain);
                }
            }
        }
    }
}

} // namespace aptum
