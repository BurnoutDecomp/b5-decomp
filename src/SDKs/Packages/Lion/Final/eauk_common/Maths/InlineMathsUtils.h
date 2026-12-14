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

// imin / imax (DecFIGS eauk_common/Maths/PS3/InlineMathsUtils.h:25 and :30, `extern int f(const int val1,
// const int val2)` with no body: header-inline). ARTIST expands imin as the signed `cmpwi cr6,rX,0xFF ; blt ;
// li rX,0xFF` of cColour8's operators (0x8290C204..0x8290C298); imax is declared with it and has no
// recovered ARTIST site yet.
inline int imin(const int val1, const int val2)
{
    return val1 < val2 ? val1 : val2;
}

inline int imax(const int val1, const int val2)
{
    return val1 > val2 ? val1 : val2;
}


// qfmodf (DecFIGS eauk_common/Maths/PS3/InlineMathsUtils.h:175 `extern float qfmodf(const float aX, const float aY)`, locals
// lRes :176 and lInt :177; header-inline, ARTIST holds no copy): the remainder of aX / aY truncated toward zero, aX itself
// when aY is zero. ARTIST expands it in cParticleRender::EmitterCubeRender: `fcmpu` against 0.0f (0x82913E84), `fdivs`,
// `fctiwz` + the int-to-float conversion (stfiwx / lwz / extsw / std / lfd / fcfid / frsp, 0x82913E8C..0x82913EB0), then
// the `fnmsubs` of the product (0x82913EB4).
inline float qfmodf(const float aX, const float aY)
{
    float lRes;
    int lInt;

    lRes = aX;
    if (aY != 0.0f)
    {
        lInt = static_cast<int>(aX / aY);
        lRes = aX - static_cast<float>(lInt) * aY;
    }
    return lRes;
}
#endif
