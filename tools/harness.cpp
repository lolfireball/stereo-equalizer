// harness.cpp - drives the built library. Usage: harness <lib> response|abuse|cpu
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <ctime>
#include <vector>
#include "mpc_vst2_abi.h"
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*Entry)(audioMasterCallback);
static const int kCount[9] = { 3, 11, 11, 11, 3, 3, 11, 2, 2 };
static AEffect* e;
static void set(int p, int i) { e->setParameter(e, p, (float)i / (kCount[p] - 1)); }
static void restart() { e->dispatcher(e, effMainsChanged, 0, 0, 0, 0); e->dispatcher(e, effMainsChanged, 0, 1, 0, 0); }
static void run(float* l, float* r, int n) { float* io[2] = { l, r }; e->processReplacing(e, io, io, n); }
int main(int, char** argv)
{
    void* h = dlopen(argv[1], RTLD_NOW);
    e = ((Entry)dlsym(h, "VSTPluginMain"))(host);
    e->dispatcher(e, effSetSampleRate, 0, 0, 0, 44100.f);
    e->dispatcher(e, effSetBlockSize, 0, 128, 0, 0);
    restart();
    if (!strcmp(argv[2], "response"))   // stdin: nine positions per line; stdout: binary impulse responses (left)
    {
        const int N = 1 << 16;
        std::vector<float> l(N), r(N);
        int v[9];
        while (scanf("%d %d %d %d %d %d %d %d %d", v, v+1, v+2, v+3, v+4, v+5, v+6, v+7, v+8) == 9)
        {
            for (int p = 0; p < 9; ++p) set(p, v[p]);
            restart();
            std::fill(l.begin(), l.end(), 0.f); std::fill(r.begin(), r.end(), 0.f); l[0] = r[0] = 0.125f;   // small: stays clear of the output stage's limit
            run(l.data(), r.data(), N);
            for (auto& s : l) s *= 8.f;
            fwrite(l.data(), 4, N, stdout);
        }
    }
    else if (!strcmp(argv[2], "abuse"))
    {
        float l[128], r[128], peak = 0; long bad = 0; srand(1);
        for (int b = 0; b < 200000; ++b)
        {
            if (rand() % 3 == 0) { int p = rand() % 9; set(p, rand() % kCount[p]); }
            for (int i = 0; i < 128; ++i) l[i] = r[i] = 0.1f * (2.f * rand() / RAND_MAX - 1.f);
            if (b % 997 == 0) { l[3] = NAN; r[5] = 1e38f; l[9] = INFINITY; }
            if (b % 20000 > 19000) memset(l, 0, sizeof l), memset(r, 0, sizeof r);
            run(l, r, 128);
            for (int i = 0; i < 128; ++i) { if (!std::isfinite(l[i]) || !std::isfinite(r[i])) ++bad; if (b % 997 > 40) peak = fmaxf(peak, fabsf(l[i])); }
        }
        printf("random switching, %d blocks: non-finite samples %ld, peak %.2f\n", 200000, bad, peak);
        // ten minutes after switching with no input: does anything keep ringing?
        set(7, 1); set(6, 10); set(1, 10);
        for (int b = 0; b < 200000; ++b) { memset(l, 0, sizeof l); memset(r, 0, sizeof r); if (b % 500 == 0 && b < 5000) set(3, b / 500 % 11); run(l, r, 128); }
        float m = 0; for (int i = 0; i < 128; ++i) m = fmaxf(m, fabsf(l[i]));
        printf("level after long silence: %g (samples %g %g %g %g)\n", m, l[0], l[1], l[2], l[3]);
        { restart(); float wm = 0; for (int p = 0; p < 7; ++p) set(p, kCount[p] / 2);
          for (int k = 0; k < 20000; ++k) { if (k % 20 == 0) set(3, rand() % 11); memset(l, 0, sizeof l); memset(r, 0, sizeof r); if (k < 10000) for (int i = 0; i < 128; ++i) l[i] = r[i] = 0.5f * (2.f * rand() / RAND_MAX - 1.f); run(l, r, 128); }
          for (int i = 0; i < 128; ++i) wm = fmaxf(wm, fabsf(l[i])); printf("leftover after 500 mid gain changes under noise: %g\n", wm); }
        { restart(); double worst = 0; for (int k = 0; k < 3000; ++k) { for (int p = 0; p < 7; ++p) set(p, rand() % kCount[p]); for (int i = 0; i < 128; ++i) l[i] = r[i] = 0.1f;
              timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); run(l, r, 128); clock_gettime(CLOCK_MONOTONIC, &b);
              if (k % 8 == 0) { double d = (b.tv_sec - a.tv_sec) + 1e-9 * (b.tv_nsec - a.tv_nsec); if (d > worst) worst = d; } }
          printf("worst block while every switch moves: %.1f %% of its time\n", 100 * worst / (128 / 44100.0)); }
        // largest jump in a 100 Hz sine while every switch is stepped
        restart(); double ph = 0; float last = 0, jump = 0, norm = 0;
        for (int p = 0; p < 7; ++p) set(p, kCount[p] / 2);
        for (int b = 0; b < 4000; ++b)
        {
            if (b % 100 == 50) { int p = (b / 100) % 9; set(p, rand() % kCount[p]); }
            for (int i = 0; i < 128; ++i) { l[i] = r[i] = 0.1f * (float)sin(ph); ph += 2 * M_PI * 100 / 44100; }
            run(l, r, 128);
            for (int i = 0; i < 128; ++i) { if (b > 10) { jump = fmaxf(jump, fabsf(l[i] - last)); norm = fmaxf(norm, fabsf(l[i])); } last = l[i]; }
        }
        printf("sine while switching: largest sample step %.4f at peak %.3f\n", jump, norm);
    }
    else
    {
        float l[128], r[128]; const int blocks = 40000;
        for (int p = 0; p < 7; ++p) set(p, kCount[p] - 1);
        restart(); clock_t t = clock();
        for (int b = 0; b < blocks; ++b) { for (int i = 0; i < 128; ++i) l[i] = r[i] = 0.1f * (float)sin(i * .1); run(l, r, 128); }
        printf("CPU on this x86 machine: %.2f %% of real time\n", 100.0 * (clock() - t) / CLOCKS_PER_SEC / (blocks * 128 / 44100.0));
    }
}
