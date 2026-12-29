// Stereo Equalizer by lolfireball: a three band stepped equalizer modelled on the schematic of a 1981 program
// equalizer. Controls are coupled for both channels; each channel has its own IN button.
#include <cstdio>
#include <string>
#include <utility>
#include "mpc_plugin.h"
#include "Circuit.h"
#include "Oversampler.h"
#include "Analog.h"

namespace {

enum { pLowFreq, pLowGain, pMidFreq, pMidGain, pMidQ, pHighFreq, pHighGain, pInL, pInR };

const char* const kShelfText[11] = { "-15", "-9", "-6", "-4", "-2", "0", "+2", "+4", "+6", "+9", "+15" };
const char* const kMidText[11]   = { "-10", "-8", "-6", "-4", "-2", "0", "+2", "+4", "+6", "+8", "+10" };

// One stage of the circuit. After a switch moves, the old and the new network run side by side for 10 ms.
struct Stage
{
    struct State { double s[eq::kCaps] = {}, prev[eq::kCaps] = {}; };
    eq::Model model[2], euler;
    State st[2][2];              // [old/new][channel]
    int cur = 0, key = -1, fadeLeft = 0, fadeLen = 1;
    bool first[2] = { false, false };

    static double tick(const eq::Model& m, State& z, double u)
    {
        double y = m.D * u, next[eq::kCaps];
        for (int i = 0; i < m.n; ++i)
        {
            y += m.C[i] * z.s[i];
            double v = m.B[i] * u;
            for (int j = 0; j < m.n; ++j) v += m.A[i][j] * z.s[j];
            next[i] = v;
        }
        for (int i = 0; i < m.n; ++i) { z.prev[i] = z.s[i]; z.s[i] = next[i]; }
        return y;
    }

    // First sample after a switch: backward Euler from the capacitor voltages, so that nothing rings.
    static double start(const eq::Model& t, const eq::Model& e, const double* gOld, State& z, double u)
    {
        double v[eq::kCaps], se[eq::kCaps], y = e.D * u;
        for (int i = 0; i < e.n; ++i)
        {
            v[i] = (z.s[i] + z.prev[i]) / (2.0 * gOld[i]);
            se[i] = e.g[i] * v[i];
            y += e.C[i] * se[i];
        }
        for (int i = 0; i < e.n; ++i)
        {
            double vc = e.vd[i] * u;
            for (int j = 0; j < e.n; ++j) vc += e.vf[i][j] * se[j];
            const double current = e.g[i] * (vc - v[i]);
            z.prev[i] = z.s[i];
            z.s[i] = t.g[i] * vc + current;
        }
        return y;
    }

    double run(int ch, double u)
    {
        const bool fresh = first[ch];
        first[ch] = false;
        double y = fresh ? start(model[cur], euler, model[cur ^ 1].g, st[cur][ch], u)
                         : tick(model[cur], st[cur][ch], u);
        if (fadeLeft > 0)
        {
            const double a = (double)fadeLeft / (double)fadeLen;
            y += a * (tick(model[cur ^ 1], st[cur ^ 1][ch], u) - y);
        }
        return y;
    }
    void advance() { if (fadeLeft > 0) --fadeLeft; }

    void clear() { for (auto& a : st) for (auto& z : a) z = State(); key = -1; fadeLeft = 0; first[0] = first[1] = false; }

    template <typename Build> void set(int newKey, double fs, int length, Build build)
    {
        if (newKey == key || fadeLeft > 0) return;
        eq::Net net;
        build(net);
        if (key < 0) eq::solve(net, fs, 2.0, model[cur]);
        else
        {
            cur ^= 1;
            eq::solve(net, fs, 2.0, model[cur]);
            eq::solve(net, fs, 1.0, euler);
            for (int c = 0; c < 2; ++c) { st[cur][c] = st[cur ^ 1][c]; first[c] = true; }
            fadeLen = fadeLeft = length;
        }
        key = newKey;
    }
};

mpc::PluginInfo makeInfo()
{
    mpc::PluginInfo i;
    i.name = "Stereo Equalizer";
    i.vendor = "lolfireball";
    i.uniqueId = MPC_FOURCC('L', 'H', 'E', '5');
    i.version = 1300;
    return i;
}

class StereoEqualizer : public mpc::Plugin
{
public:
    StereoEqualizer() : mpc::Plugin(makeInfo())
    {
        using mpc::choiceParam;
        const std::vector<std::string> shelf(kShelfText, kShelfText + 11), mid(kMidText, kMidText + 11);
        // Parameter 0 is nudged by the MPC on every load: a stepped switch ignores that.
        addParam(choiceParam("low_freq", "Low Freq", {"40 Hz", "60 Hz", "100 Hz"}, 1));
        addParam(choiceParam("low_gain", "Low Gain", shelf, 5));
        addParam(choiceParam("mid_freq", "Mid Freq", {"175 Hz", "250 Hz", "350 Hz", "500 Hz", "700 Hz", "1 kHz",
                                                      "1.4 kHz", "2 kHz", "2.8 kHz", "4 kHz", "5.6 kHz"}, 5));
        addParam(choiceParam("mid_gain", "Mid Gain", mid, 5));
        addParam(choiceParam("mid_q", "Mid Q", {"Broad", "Middle", "Narrow"}, 1));
        addParam(choiceParam("high_freq", "High Freq", {"7 kHz", "10 kHz", "14 kHz"}, 1));
        addParam(choiceParam("high_gain", "High Gain", shelf, 5));
        addParam(choiceParam("in_l", "In L", {"Off", "On"}, 1));
        addParam(choiceParam("in_r", "In R", {"Off", "On"}, 1));
    }

    void prepare(double sampleRate, int) override
    {
        rate_ = sampleRate > 1000.0 ? sampleRate : 44100.0;
        const double fs = rate_ * (rate_ < 64000.0 ? 2 : 1);
        for (int c = 0; c < 2; ++c) { inTrafo_[c].prepare(fs); outTrafo_[c].prepare(fs); }
        reset();
    }

    // The MPC draws the knobs from its own copy of the values, so report every value after a state load.
    // (The one byte of extra state only makes sure that loadExtraState() is called.)
    void saveExtraState(std::vector<uint8_t>& out) override { out.push_back(1); }
    void loadExtraState(const uint8_t*, size_t) override { loaded_ = true; notifyAll(); }
    void notifyAll() { for (int i = 0; i < numParams(); ++i) notifyHostParameterChanged(i); }

    void reset() override
    {
        if (loaded_.exchange(false)) notifyAll();   // again, in case the host was not listening during the load
        low_.clear(); mid_.clear(); high_.clear();
        for (int c = 0; c < 2; ++c) { up_[c] = down_[c] = eq::HalfBand(); wet_[c] = -1.0; dcIn_[c] = dcOut_[c] = 0.0; }
        const double fs = rate_ * (rate_ < 64000.0 ? 2 : 1);
        for (int c = 0; c < 2; ++c)
        {
            inTrafo_[c].clear(); outTrafo_[c].clear();
            for (int n = 0; n < 2; ++n) noise_[c][n].prepare(fs, 0x9E3779B9u * (uint32_t)(2 * c + n + 1));
        }
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        if (index != pLowGain && index != pMidGain && index != pHighGain) return false;
        out = param(index).display(plain) + " dB";
        return true;
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int factor = rate_ < 64000.0 ? 2 : 1;
        const double fs = rate_ * factor;
        const int len = (int)(0.01 * fs) + 1;
        const int lf = getInt(pLowFreq), lg = getInt(pLowGain) - 5, mf = getInt(pMidFreq), mg = getInt(pMidGain) - 5,
                  q = getInt(pMidQ), hf = getInt(pHighFreq), hg = getInt(pHighGain) - 5;
        low_.set(lf * 16 + lg + 5, fs, len, [&](eq::Net& n) { eq::lowNet(n, lf, lg); });
        high_.set(hf * 16 + hg + 5, fs, len, [&](eq::Net& n) { eq::highNet(n, hf, hg, fs); });
        mid_.set(mf * 64 + q * 16 + mg + 5, fs, len, [&](eq::Net& n) { eq::midNet(n, mf, q, mg, fs); });

        const double target[2] = { getBool(pInL) ? 1.0 : 0.0, getBool(pInR) ? 1.0 : 0.0 };
        const double step = 1.0 / (0.005 * fs);
        const double dcR = std::exp(-2.0 * 3.14159265358979323846 * 0.3 / fs);
        for (int c = 0; c < 2; ++c) if (wet_[c] < 0.0) wet_[c] = target[c];

        for (int i = 0; i < ctx.numFrames; ++i)
        {
            double block[2][2];
            for (int c = 0; c < 2; ++c)
            {
                double x = ctx.inputs[c][i];
                if (!(std::fabs(x) < 1.0e4)) x = 0.0;      // NaN, infinity or a broken sample
                if (factor == 2) up_[c].up(x, block[c]);
                else block[c][0] = x;
            }
            for (int k = 0; k < factor; ++k)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double dry = inTrafo_[c].run(block[c][k]);
                    const double v = mid_.run(c, high_.run(c, low_.run(c, dry + noise_[c][0].next())));
                    // the unit's output coupling capacitors: removes any offset a switch leaves behind (0.3 Hz)
                    const double y = v - dcIn_[c] + dcR * dcOut_[c];
                    dcIn_[c] = v; dcOut_[c] = y;
                    if (wet_[c] < target[c]) wet_[c] = wet_[c] + step > 1.0 ? 1.0 : wet_[c] + step;
                    if (wet_[c] > target[c]) wet_[c] = wet_[c] - step < 0.0 ? 0.0 : wet_[c] - step;
                    // IN off takes out the filters only: as in the unit (S8), transformers and output stage stay.
                    const double mix = dry + wet_[c] * (y - dry);
                    block[c][k] = outTrafo_[c].run(eq::outputStage(mix + noise_[c][1].next()));
                }
                low_.advance(); high_.advance(); mid_.advance();
            }
            for (int c = 0; c < 2; ++c)
                ctx.outputs[c][i] = (float)(factor == 2 ? down_[c].down(block[c]) : block[c][0]);
        }
    }

private:
    Stage low_, high_, mid_;
    eq::HalfBand up_[2], down_[2];
    eq::Transformer inTrafo_[2], outTrafo_[2];
    eq::Noise noise_[2][2];
    double wet_[2] = { -1.0, -1.0 };
    double dcIn_[2] = {}, dcOut_[2] = {};
    double rate_ = 44100.0;
    std::atomic<bool> loaded_{false};
};

} // namespace

MPC_PLUGIN_ENTRY(StereoEqualizer)
