// Circuit.h - the equalizer circuit (W 495 B schematic, 30.3.81), solved as a linear network.
// When a switch moves, the network is reduced to a small state-space model (trapezoidal rule, one state per
// capacitor). No allocation: safe on the audio thread. Op amps are ideal. Transformers are not modelled.
#ifndef EQ_CIRCUIT_H
#define EQ_CIRCUIT_H
#include <cmath>
#include <utility>

namespace eq {

constexpr int kNodes = 24, kCaps = 8, kSize = 28;
constexpr int GND = -1, IN = -2;

struct Net
{
    struct El { int a, b; double v; };
    El r[40], c[kCaps];
    int op[4][3], sh[4][2];
    int nr = 0, nc = 0, no = 0, ns = 0, nodes = 0, out = 0;
    double sign = 1.0;
    void R(int a, int b, double v) { r[nr++] = {a, b, v}; }
    void C(int a, int b, double v) { c[nc++] = {a, b, v}; }
    void Op(int p, int m, int o) { op[no][0] = p; op[no][1] = m; op[no][2] = o; ++no; }
    void Short(int a, int b) { sh[ns][0] = a; sh[ns][1] = b; ++ns; }
};

// s' = A s + B u, y = C s + D u. vd/vf give the capacitor voltages of this step: vc = vd u + vf s
struct Model
{
    int n = 0;
    double g[kCaps] = {};
    double A[kCaps][kCaps] = {}, B[kCaps] = {}, C[kCaps] = {}, D = 1.0;
    double vd[kCaps] = {}, vf[kCaps][kCaps] = {};
};

// k = 2 builds the trapezoidal model, k = 1 the backward Euler one (used for the first sample after a switch moves)
inline void solve(const Net& net, double fs, double k, Model& m)
{
    int id[kNodes];
    for (int i = 0; i < kNodes; ++i) id[i] = i;
    auto root = [&id](int a) { if (a < 0) return a; while (id[a] != a) a = id[a]; return a; };
    for (int i = 0; i < net.ns; ++i)
    {
        int a = root(net.sh[i][0]), b = root(net.sh[i][1]);
        if (a != b) id[a] = b;
    }
    int col[kNodes], nv = 0;
    for (int i = 0; i < net.nodes; ++i) col[i] = root(i) == i ? nv++ : -1;
    auto at = [&](int a) { a = root(a); return a < 0 ? a : col[a]; };

    const int size = nv + net.no, rhs = 1 + net.nc;
    double M[kSize][kSize + 1 + kCaps] = {};
    auto stamp = [&](int a, int b, double y)
    {
        const int p[2] = { at(a), at(b) };
        for (int s = 0; s < 2; ++s)
        {
            const int i = p[s], j = p[1 - s];
            if (i < 0) continue;
            M[i][i] += y;
            if (j >= 0) M[i][j] -= y;
            else if (j == IN) M[i][size] += y;
        }
    };
    for (int i = 0; i < net.nr; ++i) stamp(net.r[i].a, net.r[i].b, 1.0 / net.r[i].v);
    for (int i = 0; i < net.nc; ++i)
    {
        m.g[i] = k * fs * net.c[i].v;
        stamp(net.c[i].a, net.c[i].b, m.g[i]);
        const int a = at(net.c[i].a), b = at(net.c[i].b);
        if (a >= 0) M[a][size + 1 + i] += 1.0;
        if (b >= 0) M[b][size + 1 + i] -= 1.0;
    }
    for (int i = 0; i < net.no; ++i)
    {
        const int row = nv + i, o = at(net.op[i][2]);
        M[o][row] += 1.0;
        for (int s = 0; s < 2; ++s)
        {
            const int x = at(net.op[i][s]);
            const double sg = s == 0 ? 1.0 : -1.0;
            if (x >= 0) M[row][x] += sg;
            else if (x == IN) M[row][size] -= sg;
        }
    }
    // Gauss-Jordan with partial pivoting
    for (int c = 0; c < size; ++c)
    {
        int p = c;
        for (int i = c + 1; i < size; ++i) if (std::fabs(M[i][c]) > std::fabs(M[p][c])) p = i;
        if (p != c) for (int j = c; j < size + rhs; ++j) std::swap(M[c][j], M[p][j]);
        const double inv = 1.0 / M[c][c];
        for (int j = c; j < size + rhs; ++j) M[c][j] *= inv;
        for (int i = 0; i < size; ++i)
        {
            const double f = M[i][c];
            if (i == c || f == 0.0) continue;
            for (int j = c; j < size + rhs; ++j) M[i][j] -= f * M[c][j];
        }
    }
    auto volt = [&](int node, int j) -> double
    {
        const int x = at(node);
        if (x >= 0) return M[x][size + j];
        return (x == IN && j == 0) ? 1.0 : 0.0;
    };
    m.n = net.nc;
    m.D = net.sign * volt(net.out, 0);
    for (int j = 0; j < net.nc; ++j) m.C[j] = net.sign * volt(net.out, 1 + j);
    for (int i = 0; i < net.nc; ++i)
    {
        m.vd[i] = volt(net.c[i].a, 0) - volt(net.c[i].b, 0);
        m.B[i] = 2.0 * m.g[i] * m.vd[i];
        for (int j = 0; j < net.nc; ++j)
        {
            m.vf[i][j] = volt(net.c[i].a, 1 + j) - volt(net.c[i].b, 1 + j);
            m.A[i][j] = 2.0 * m.g[i] * m.vf[i][j] - (i == j ? 1.0 : 0.0);
        }
    }
}

// The trapezoidal rule squeezes frequencies near the top. Scaling a capacitor by this puts f back in place.
inline double warp(double f, double fs)
{
    const double x = 3.14159265358979323846 * f / fs;
    return x / std::tan(x);
}

// ---- the three stages. Switch positions: frequency index from the left, gain step -5..+5 -------------------
constexpr double kShelfR[6] = { 0.0, 68.1e3, 37.4e3, 24.3e3, 14.7e3, 6.49e3 };
constexpr double kMidR[6]   = { 0.0, 17.8e3, 7.5e3, 4.64e3, 3.01e3, 2.21e3 };
constexpr double kMidF[11]  = { 100e3, 68.1e3, 47.5e3, 32.4e3, 23.2e3, 16.2e3, 11.5e3, 8.06e3, 5.62e3, 3.83e3, 2.87e3 };
constexpr double kMidQR[3]  = { 0.0, 2.2e3, 820.0 };   // broad (open), middle, narrow

inline void lowNet(Net& n, int freq, int step)
{
    enum { A, n3, n5, n6, o, mi, g, f3, f5, f6, COUNT };
    n.nodes = COUNT; n.out = o;
    n.R(IN, A, 82.5e3);
    n.C(IN, n3, 47e-9); n.C(IN, n5, 78e-9); n.C(IN, n6, 117e-9);
    n.R(n3, n5, 1e6); n.R(n5, n6, 1e6);
    n.R(A, GND, 1e6);
    // Boost side only: the schematic prints C7 2.2 uF and C9/C11/C12 47/78/117 nF, which gives up to 4 dB
    // more than the datasheet curves. These values are fitted to those curves (September 1985, 60 Hz plot).
    n.C(mi, g, 0.82e-6); n.R(g, GND, 1e6);
    n.R(o, mi, 82.5e3);
    n.C(o, f3, 35e-9); n.C(o, f5, 58e-9); n.C(o, f6, 87e-9);
    n.R(f3, f5, 1e6); n.R(f5, f6, 1e6);
    const int sel = freq == 0 ? 2 : (freq == 1 ? 1 : 0);   // 40, 60, 100 Hz
    n.Short(n3 + sel, A);
    n.Short(f3 + sel, mi);
    if (step > 0) n.R(g, GND, kShelfR[step]);
    if (step < 0) n.R(A, GND, kShelfR[-step]);
    n.Op(A, mi, o);
}

inline void highNet(Net& n, int freq, int step, double fs)
{
    enum { t1, t2, t3, t4, M, b1, b2, b3, b4, o, COUNT };
    n.nodes = COUNT; n.out = o;
    const int top[6] = { IN, t1, t2, t3, t4, M }, bot[6] = { M, b1, b2, b3, b4, o };
    const double rt[5] = { 560, 470, 360, 430, 750 }, rb[5] = { 750, 430, 360, 470, 560 };
    for (int i = 0; i < 5; ++i) { n.R(top[i], top[i + 1], rt[i]); n.R(bot[i], bot[i + 1], rb[i]); }
    const int w1 = step >= 0 ? IN : top[-step];
    const int w2 = step <= 0 ? (int)o : bot[5 - step];
    const double cl[3] = { 47e-9, 33e-9, 23.5e-9 }, cr[3] = { 4.7e-9, 3.3e-9, 2.35e-9 };   // 7, 10, 14 kHz
    const double w = warp(13800.0, fs);
    n.C(M, GND, w * cl[freq]);
    n.C(o, w2, w * cr[freq]);
    n.Op(w1, w2, o);
}

inline void midNet(Net& n, int freq, int width, int step, double fs)
{
    enum { bc, cc, Q, z, W, P, V1, V3, m2, a, n6, n9, b, base, e, vo, COUNT };
    n.nodes = COUNT; n.out = vo; n.sign = -1.0;
    n.C(IN, bc, 2.2e-6); n.R(bc, GND, 1e6);
    n.C(vo, cc, 2.2e-6); n.R(cc, GND, 1e6);
    n.C(Q, z, 4.7e-6); n.R(z, GND, 1e6);
    if (step == 0) n.Short(W, z);
    else n.R(step > 0 ? bc : cc, W, kMidR[step > 0 ? step : -step]);
    n.R(W, GND, 1e6);
    if (width > 0) n.R(W, GND, kMidQR[width]);
    n.C(W, P, 4.7e-6); n.R(P, Q, 4.75e3);
    n.R(V1, m2, 3.32e3); n.R(V3, m2, 3.32e3); n.Op(P, m2, V1);
    const double rf = 1.0 / (1.0 / kMidF[freq] + 1e-6);
    const double ci = 10e-9 * warp(1.0 / (2.0 * 3.14159265358979323846 * rf * 10e-9), fs);   // exact centre frequency
    n.C(V1, a, 1e-6); n.R(a, n6, rf); n.C(n6, Q, ci); n.Op(GND, n6, Q);
    n.C(Q, b, 1e-6); n.R(b, n9, rf); n.C(n9, V3, ci); n.Op(GND, n9, V3);
    n.R(Q, base, 1.5e3); n.R(base, GND, 1.82e3); n.R(base, GND, 13e3);
    n.R(IN, e, 1e3); n.R(vo, e, 1e3); n.Op(base, e, vo);
}

} // namespace eq
#endif
