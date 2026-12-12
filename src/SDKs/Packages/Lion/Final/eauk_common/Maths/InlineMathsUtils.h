// Lion scalar helpers fmax2 / fmin2 (DecFIGS eauk_common/Maths/PS3/InlineMathsUtils.h:81 and :95, each printed
// `extern float f(float val1, float val2)` with no body: header-inline in the original). ARTIST expands both as an
// `fsel` of the operands' difference, so a tie resolves to the first operand for fmax2 and to the second for fmin2:
//   fmax2: fsel f1,(out - min), out, min   (ParticleWaveForm.cpp Evaluate 0x82909F5C..0x82909F60)
//   fmin2: fsel f0,(out - max), max, out   (0x82909F54..0x82909F58)
// X360 home of the header is not in DWARF (only the PS3 directory is), so this path is provisional.
#ifndef EAUK_COMMON_MATHS_INLINEMATHSUTILS_H
#define EAUK_COMMON_MATHS_INLINEMATHSUTILS_H

inline float fmax2(const float val1, const float val2)
{
    return (val1 - val2) >= 0.0f ? val1 : val2;
}

inline float fmin2(float val1, float val2)
{
    return (val1 - val2) >= 0.0f ? val2 : val1;
}

#endif
