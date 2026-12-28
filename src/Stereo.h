// Stereo.h - left and right in one pair of doubles: one NEON instruction on the 64-bit MPCs, SSE2 on a PC,
// and ordinary scalar code on the 32-bit MPCs.
#ifndef EQ_STEREO_H
#define EQ_STEREO_H
namespace eq {
typedef double V2 __attribute__((vector_size(16)));
} // namespace eq
#endif
