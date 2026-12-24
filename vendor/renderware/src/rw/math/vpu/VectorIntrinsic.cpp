#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"

namespace rw { namespace math { namespace vpu { namespace detail {

    // DecFIGS vector_intrinsic.h:30 gSqrt2s: ARTIST 0x821814F0 holds sqrt(2) in all four lanes (0x3FB504F3), immediately before the unit
    // registers, so it is defined first; Matrix44FromScaleQuaternionTranslation and Matrix33FromQuaternion read it (0x827EE300 ToMatrix).
    const VectorIntrinsic gSqrt2s = { 1.41421356f, 1.41421356f, 1.41421356f, 1.41421356f };

    // ARTIST 0x82181500 through 0x8218153F holds the four unit registers.
    const VectorIntrinsic gIVector = { 1.0f, 0.0f, 0.0f, 0.0f };
    const VectorIntrinsic gJVector = { 0.0f, 1.0f, 0.0f, 0.0f };
    const VectorIntrinsic gKVector = { 0.0f, 0.0f, 1.0f, 0.0f };
    const VectorIntrinsic gLVector = { 0.0f, 0.0f, 0.0f, 1.0f };

    namespace
    {
        template <unsigned Dest, unsigned Source>
        VectorIntrinsic CreateStoreMask()
        {
            // Each word supplies four successive bytes to vperm. Bytes 0
            // through 15 name the first register and 16 through 31 the second.
            const unsigned replacement = 0x10111213u + Source * 0x04040404u;
            const VectorIntrinsicUnion mask = {{
                Dest == 0 ? replacement : 0x00010203u,
                Dest == 1 ? replacement : 0x04050607u,
                Dest == 2 ? replacement : 0x08090A0Bu,
                Dest == 3 ? replacement : 0x0C0D0E0Fu
            }};
            return mask.vector;
        }
    }

    namespace
    {
        // One word replicated into the four lanes: the splat both gather controls store (a stack vector
        // loaded and stored: lis / ori / four stw / lvx128 / stvx128 in ARTIST 0x82C740C0 and 0x82C740F0).
        VectorIntrinsic CreateGatherMask(unsigned word)
        {
            const VectorIntrinsicUnion mask = {{ word, word, word, word }};
            return mask.vector;
        }
    }

    // The unit's first start-up constants (ARTIST 0x82C74000, 0x82C74030, 0x82C74060).
    namespace
    {
        VectorIntrinsic CreateIntegerMask(unsigned x, unsigned y, unsigned z, unsigned w)
        {
            const VectorIntrinsicUnion mask = {{ x, y, z, w }};
            return mask.vector;
        }
    }
    const VectorIntrinsic gQuatFromMat_xSigns = CreateIntegerMask(0u, 0u, 0x80000000u, 0x80000000u);
    const VectorIntrinsic gQuatFromMat_ySigns = CreateIntegerMask(0u, 0x80000000u, 0u, 0x80000000u);
    const VectorIntrinsic gQuatFromMat_zSigns = CreateIntegerMask(0u, 0x80000000u, 0x80000000u, 0u);

    // DecFIGS vector_intrinsic.h:21 gXYZMask: dynamic initialiser 0x82C74090 stores (-1, -1, -1, 0) through the stack into 0x8327F130,
    // ahead of the two gather controls, so it is defined before them.
    namespace
    {
        VectorIntrinsic CreateXYZMask()
        {
            const VectorIntrinsicUnion mask = {{ 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0u }};
            return mask.vector;
        }
    }
    const VectorIntrinsic gXYZMask = CreateXYZMask();

    // ARTIST's dynamic initialisers run V4 (0x82C740C0, table 0x8327F110) before V3 (0x82C740F0, table
    // 0x8327F0E0), so the definitions sit in that order.
    const VectorIntrinsic gGatherMostSignificantBytesV4 = CreateGatherMask(0x0004080Cu);
    const VectorIntrinsic gGatherMostSignificantBytesV3 = CreateGatherMask(0x00040808u);

    // ARTIST 0x82C74120 fills the table at 0x8327F140 in destination-major
    // order. The runtime setters index it as 4 * destination + source.
    const VectorIntrinsic gSwizzleStoreConstants[16] = {
        CreateStoreMask<0, 0>(), CreateStoreMask<0, 1>(), CreateStoreMask<0, 2>(), CreateStoreMask<0, 3>(),
        CreateStoreMask<1, 0>(), CreateStoreMask<1, 1>(), CreateStoreMask<1, 2>(), CreateStoreMask<1, 3>(),
        CreateStoreMask<2, 0>(), CreateStoreMask<2, 1>(), CreateStoreMask<2, 2>(), CreateStoreMask<2, 3>(),
        CreateStoreMask<3, 0>(), CreateStoreMask<3, 1>(), CreateStoreMask<3, 2>(), CreateStoreMask<3, 3>()
    };

    // ARTIST 0x82C74368 fills 0x8327F240, right after the table above.
    const VectorIntrinsic gBooleanConstants[2] = {
        CreateIntegerMask(0u, 0u, 0u, 0u), CreateIntegerMask(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu)
    };

}}}}
