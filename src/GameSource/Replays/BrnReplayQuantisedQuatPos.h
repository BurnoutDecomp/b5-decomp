#pragma once

// BrnReplays::QuantisedQuatPos: packs a scalar quaternion and position (rw::math::fpu::QuatPos) into a 12-byte replay record.
// X360-only, no DWARF. The parameter type is the one its own assert text names (0x8209EA80,
// "RwMathFPU::IsSimilar( RwMathFPU::Magnitude( lQuatPos.GetQuaternion() ), 1.0f, 0.0001f )"): the quaternion's four floats at
// +0x00 and the position's three at +0x10. UnPack returns it by value (ARTIST 0x82657E50: r3 is the result, r4 the record).

#include "types.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/fpu/quatpos.h"
#include "rw/math/fpu/quaternion_operation.h"

// The header's own assert path, as ARTIST's FireAssert calls load it (0x8209EA38: ValidateQuatPos 0x82657B8C /
// 0x82657C30). Pack's assert (BrnReplayQuantisedQuatPos.cpp) names the same string.
#ifndef CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H
#define CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H "..\\..\\..\\GameSource\\Replays/BrnReplayQuantisedQuatPos.h"
#endif

namespace BrnReplays
{
    namespace QuantisedQuatPos
    {
        // PROVISIONAL NAMES: the range of a packed position. ARTIST keeps them as named constants (0x8209DB68..0x8209DB77) and
        // reads them again after every call (0x82657D48, 0x82657DA0); no build gives their names.
        const f32 KF_POSITION_MIN_Y  = -1000.0f;    // 0x8209DB68
        const f32 KF_POSITION_MAX_Y  = 1000.0f;     // 0x8209DB6C
        const f32 KF_POSITION_MIN_XZ = -10000.0f;   // 0x8209DB70
        const f32 KF_POSITION_MAX_XZ = 10000.0f;    // 0x8209DB74

        // Quantise the pair into the 12-byte record lpDest12.
        void Pack(void* lpDest12, const rw::math::fpu::QuatPos& lQuatPos);

        // Expand the 12-byte record lpSource12.
        rw::math::fpu::QuatPos UnPack(const void* lpSource12);

        // Log the pair, gated by the message filter. TU-internal.
        void PrintQuatPos(const void* lpPacked, const rw::math::fpu::QuatPos& lQuatPos);

        // Assert that the pair is inside its packed range (it equals its clamp); lpPacked is forwarded to the debug dump.
        // Header-inline: ARTIST's two asserts name this header (lines 111 and 118, path 0x8209EA38, ValidateQuatPos
        // 0x82657B84 / 0x82657C2C), and the callers Pack 0x82657D30 and UnPack 0x82657FC8 keep their own calls to the unity's
        // out-of-line copy 0x82657AB0.
        inline void ValidateQuatPos(const void* lpPacked, const rw::math::fpu::QuatPos& lQuatPos)
        {
            // Both halves are loaded up front (0x82657AD0..0x82657B04; the quaternion stays in f28..f31 across the first assert).
            const rw::math::fpu::Vector3Template<float> lPos = lQuatPos.GetPos();
            const rw::math::fpu::Quaternion lQuat = lQuatPos.GetQuaternion();

            // Limits: -10000.0f 0x8209DB70, 10000.0f 0x8209DB74, -1000.0f 0x8209DB68, 1000.0f 0x8209DB6C.
            if (lPos != rw::math::fpu::Clamp(lPos,
                                             rw::math::fpu::Vector3Template<float>(-10000.0f, -1000.0f, -10000.0f),
                                             rw::math::fpu::Vector3Template<float>(10000.0f, 1000.0f, 10000.0f)))
            {
                PrintQuatPos(lpPacked, lQuatPos);
                CGS_FAIL_AT("Bad QuatPos\n", CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H, 111);
            }

            if (lQuat != rw::math::fpu::Clamp(lQuat,
                                              rw::math::fpu::Quaternion(-1.0f, -1.0f, -1.0f, -1.0f),
                                              rw::math::fpu::Quaternion(1.0f, 1.0f, 1.0f, 1.0f)))
            {
                PrintQuatPos(lpPacked, lQuatPos);
                CGS_FAIL_AT("Bad QuatPos\n", CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H, 118);
            }
        }
    }
}
