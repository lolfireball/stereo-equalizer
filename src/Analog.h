// Analog.h - what the W 495 B has around the filters: input transformer (09 426), output stage and output
// transformer (09 463), and noise. No allocation: safe on the audio thread.
// Calibration: 0 dBFS = +22 dBu (0.775 V = 0 dBu), matching the unit's stated maximum level.
// Transformer profile reference: Lundahl LL1565, a documented high-impedance line transformer.
// Its published data gives +22 dBu at 40 Hz, <0.2% THD at 50 Hz up to +22 dBu, and
// 4 Hz-100 kHz within +/-0.5 dB. The W 495 B's own September 1985 limits are 0.3% THD
// at +22 dBu and -99 dB unweighted noise. Values below are fitted estimates, not LL1565
// measurements or a claim that the W 495 B contains an LL1565.
#ifndef EQ_ANALOG_H
#define EQ_ANALOG_H
#include <cmath>
#include <cstdint>

namespace eq {

constexpr double kTwoPi = 6.283185307179586;
constexpr double kLfCorner = 0.5;     // fitted LF scale; keeps the two-stage loss within LL1565's +/-0.5 dB band
constexpr double kFluxRef = 40.0;     // 0 dBFS (+22 dBu) at 40 Hz is the reference flux
constexpr double kSat = 0.045;        // fitted to keep 40 Hz full-scale THD near the W 495 B's 0.3% limit
constexpr int kHyst = 4;              // hysteresis: four "friction" elements (Prandtl-Ishlinskii model)
constexpr double kHystR[kHyst] = { 0.02, 0.08, 0.25, 0.7 }; // fitted minor-loop thresholds
constexpr double kHystW[kHyst] = { 0.2 * 0.025, 0.5 * 0.025, 1.0 * 0.025, 2.0 * 0.025 }; // fitted weights
constexpr double kClipKnee = 1.0;     // +22 dB: clean up to the rated maximum
constexpr double kClipTop = 1.122;    // +23 dB: estimate of where the output stage runs out

// A transformer as a circuit: the source resistance feeds the primary inductance, whose core is nonlinear
// and has hysteresis. Flux is the integral of the output voltage, and the current the core draws takes
// voltage away from the output. So the bass rolloff, the losses and the odd harmonics come from one model,
// they are strongest at low frequencies and high levels, and they depend on what the signal did before.
struct Transformer
{
    double g = 0.0, k = 0.0, flux = 0.0, y1 = 0.0, p[kHyst] = {};
    void prepare(double fs) { g = 0.5 * kTwoPi * kFluxRef / fs; k = kLfCorner / kFluxRef; clear(); }
    void clear() { flux = y1 = 0.0; for (double& v : p) v = 0.0; }
    static double limit(double v, double m) { return v > m ? m : (v < -m ? -m : v); }
    // magnetising current for flux f, and where each friction element then stands
    double current(double f, double* next) const
    {
        double h = f * (1.0 + kSat * f * f);
        for (int i = 0; i < kHyst; ++i)
        {
            next[i] = f - limit(f - p[i], kHystR[i]);
            h += kHystW[i] * (f - next[i]);
        }
        return h;
    }
    double run(double x)
    {
        double next[kHyst];
        // trapezoidal integration, solved in two passes (the loop gain per sample is far below 0.001)
        double y = x - k * current(limit(flux + 2.0 * g * y1, 3.0), next);
        const double f = limit(flux + g * (y + y1), 3.0);
        y = x - k * current(f, next);
        flux = f; y1 = y;
        for (int i = 0; i < kHyst; ++i) p[i] = next[i];
        return y;
    }
};

// The push-pull output stage on 24 V: untouched up to the knee, then a rounded limit.
inline double outputStage(double x)
{
    const double a = std::fabs(x);
    if (a <= kClipKnee) return x;
    const double room = kClipTop - kClipKnee;
    return std::copysign(kClipKnee + room * std::tanh((a - kClipKnee) / room), x);
}

// White noise. Two equal sources (before the filters and at the output stage) add up to -99 dB,
// that is -121 dBFS, between 0 and 20 kHz.
struct Noise
{
    uint32_t s = 1;
    double amp = 0.0;
    void prepare(double fs, uint32_t seed)
    {
        s = seed;
        const double rms = std::pow(10.0, -124.0 / 20.0) * std::sqrt(fs / 40000.0);
        amp = rms * std::sqrt(3.0) / 2147483648.0;
    }
    double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return amp * (double)(int32_t)s; }
};

} // namespace eq
#endif
