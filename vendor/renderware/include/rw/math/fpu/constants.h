#pragma once
// rwmath scalar (FPU) constants. DWARF SDKs/EATech/include/rw/math/fpu/constants.h:22..:137 declares every one as a
// namespace-scope `const` with no `extern` (internal linkage), so each translation unit that parses the header and
// mentions a constant from a non-template body carries its own copy, in this declaration order. ARTIST's objects hold
// the same 13 words (SMALL_FLOAT .. EPSILON) at the start of .rdata, plus MIN_FLOAT / MAX_FLOAT / TOLERANCE / SQRT_HALF
// where a body of that unit reads them: 0x820DE388 (CgsFont unit, 13 words), 0x82020AF8 (GameStateScoringAndModes unit,
// MIN + MAX + 13), 0x820E8A48 (CgsNetwork unit, MAX + 13), 0x82001738 (Director unit, MIN + MAX + 13). Every word below
// cites its address in the Director unit's run (0x82001738 .. 0x82001770, read with x360rd.py); ARTIST holds no word for
// E, QUARTER_PI, SQRT_PI, INV_PI, SQRT_HALF (two units only), SQRT_3, ONE_MINUS_EPSILON and TOLERANCE (three units
// only): no non-template rwmath body reads them. The values are rwmath 1.02.00's. DWARF types the integers int32_t /
// int64_t / uint32_t; they are spelled with the builtins here so the header stays self-contained.
namespace rw
{
namespace math
{
namespace fpu
{
    const int      TOP_BIT32                      = 0x80000000;                       // constants.h:22
    const int      NOT_TOP_BIT32                  = ~TOP_BIT32;                       // constants.h:25
    const __int64  TOP_BIT64                      = (__int64(1) << 63);               // constants.h:28
    const __int64  NOT_TOP_BIT64                  = ~TOP_BIT64;                       // constants.h:31
    const int      MAX_INT32                      = (1u << 31) - 1;                   // constants.h:34
    const int      MIN_INT32                      = -MAX_INT32 - 1;                   // constants.h:37
    const float    MIN_FLOAT                      = 1.17549435e-38f;                  // constants.h:40; 0x82001738 = 0x00800000
    // PLACEHOLDER, not original code. ARTIST keeps this constant at 0x82001738 (and 0x8200D958, 0x82014428, 0x82020AF8,
    // 0x82029B6C, 0x82034E18, 0x8203B6C8, 0x8204B5F8, 0x82054BC8, 0x820589D0, 0x8205A698, 0x8205DAB8, 0x82063908, 0x82065298,
    // 0x8206B5F8, 0x8206F118, 0x8207A8F8, 0x8207C218, 0x82085398, 0x82086F68, 0x8208C228, 0x8208F5E8, 0x8209D7A8, 0x8209FAEC,
    // 0x820A3668, 0x820AA0D8, 0x820BA238, 0x820C0B88, 0x820C3B38, 0x820C8C58, 0x820CA14C, 0x820CD798, 0x820D16C8, 0x820D87A8,
    // 0x820DA7C0, 0x820DB560, 0x820DBFB0, 0x820DF498, 0x820E0668, 0x820E5888, 0x820F1038, 0x820F1E64, 0x820F2598, 0x820F6FDC,
    // 0x820FF468, 0x821007C8, 0x82101180, 0x8210122C, 0x821012B0, 0x82101688, 0x821489F4, 0x82148A44, 0x82148A94) although nothing
    // in it reads it; a function of a header must have named it, and no build shows which. This one only keeps the word in place
    // and is never called. The units that hold MAX_FLOAT alone or neither (0x820E8A44..0x820E8A48, 0x820DE384..0x820DE388) show
    // that the reader stood in another header; it is here because the constant is declared here. DWARF declares
    // AxisAlignedBox::SetInvalid (CgsAxisAlignedBox.h:65), a likely reader in part of the units; no build has a compiled copy, so
    // it has no body.
    inline float PlaceholderReader_MIN_FLOAT() { return MIN_FLOAT; }
    const float    MAX_FLOAT                      = 3.402823466e+38f;                 // constants.h:43; 0x8200173C = 0x7F7FFFFF
    const float    SMALL_FLOAT                    = (1.0f / 65536.0f);                // constants.h:53; 0x82001740 = 0x37800000
    const float    DEGREES_TO_RADIANS             = 0.01745329252f;                   // constants.h:56; 0x82001744 = 0x3C8EFA35
    const float    RADIANS_TO_DEGREES             = 57.29577951f;                     // constants.h:59; 0x82001748 = 0x42652EE1
    const float    E                              = 2.7182818284590452354f;           // constants.h:62
    const float    PI                             = 3.14159265358979323846f;          // constants.h:65; 0x8200174C = 0x40490FDB
    const float    TWO_PI                         = 2.0f * 3.14159265358979323846f;   // constants.h:68; 0x82001750 = 0x40C90FDB
    const float    HALF_PI                        = 1.57079632679489661923f;          // constants.h:71; 0x82001754 = 0x3FC90FDB
    const float    QUARTER_PI                     = 0.78539816339744830962f;          // constants.h:74
    const float    SQRT_PI                        = 1.77245385090551602792981f;       // constants.h:77
    const float    INV_PI                         = 0.31830988618379067154f;          // constants.h:80
    const float    SQRT_2                         = 1.41421356237309504880f;          // constants.h:83; 0x82001758 = 0x3FB504F3
    const float    SQRT_HALF                      = 0.70710678118654752440f;          // constants.h:86
    const float    SQRT_3                         = 1.73205080756887719000f;          // constants.h:89
    const float    ZERO_FLOAT                     = 0.0f;                             // constants.h:92; 0x8200175C = 0
    const unsigned FLOAT_ONE_AS_UINT32            = 0x3800000;                        // constants.h:95
    const float    VECTOR_MIN_SLERP_ANGLE         = ((5.0f * 3.14159265358979323846f) / 180.0f); // constants.h:104; 0x82001760 = 0x3DB2B8C3
    const float    MATRIX_MIN_SLERP_ANGLE         = 2.0f * 0.01745329252f;            // constants.h:113; 0x82001764 = 0x3D0EFA35
    const float    QUATERNION_SLERP_DOT_TOLERANCE = 0.999f;                           // constants.h:116; 0x82001768 = 0x3F7FBE77
    const float    MINIMUM_RECIPROCAL             = 1.0f / 3.402823466e+38f;          // constants.h:128; 0x8200176C = 0x00200000
    const float    EPSILON                        = 1.192092896e-07f;                 // constants.h:131; 0x82001770 = 0x34000000
    const float    ONE_MINUS_EPSILON              = 1.0f - 1.192092896e-07f;          // constants.h:134
    const float    TOLERANCE                      = 0.001f;                           // constants.h:137
}
}
}
