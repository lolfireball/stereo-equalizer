// Oversampler.h - 2x polyphase half-band (two all-pass chains). Flat to 20 kHz, about -129 dB stop band.
#ifndef EQ_OVERSAMPLER_H
#define EQ_OVERSAMPLER_H
namespace eq {

constexpr double kHb[10] = {
    0.02483945069376025, 0.094804808496692594, 0.19800309700390975, 0.31942256283946141, 0.44531038489669372,
    0.56593635650208529, 0.67636970149569797, 0.77592261786267536, 0.86715370653236024, 0.95508803049322344 };

struct Chain
{
    double x[5] = {}, y[5] = {};
    double run(double v, int first)
    {
        for (int i = 0; i < 5; ++i)
        {
            const double o = kHb[first + 2 * i] * (v - y[i]) + x[i];
            x[i] = v; y[i] = o; v = o;
        }
        return v;
    }
};

struct HalfBand
{
    Chain a, b;
    void up(double in, double* out) { out[0] = a.run(in, 0); out[1] = b.run(in, 1); }
    double down(const double* in) { return 0.5 * (a.run(in[1], 0) + b.run(in[0], 1)); }
};

} // namespace eq
#endif
