#pragma once

// BrnReplays::QuantisedQuatPos -- packs/unpacks a quaternion-orientation + position
// pair into a compact 12-byte replay record. No type information recovered;
// the surface below is taken from the call sites in TrafficEntitySerialiser:
//
//   WriteAsQuatPos : builds an 8-float scratch (quat lanes + position +
//       a derived term) then `QuantisedQuatPos::Pack(out12, scratchFloats)` and writes
//       the 12-byte result with BaseSerialiser::Write(this, out12, 12).
//   ReadAsQuatPos : reads 12 bytes with BaseSerialiser::Read(this, in12, 12),
//       then `QuantisedQuatPos::UnPack(out32, in12)` reconstructs the quat+pos and the
//       caller VMX-expands it into the destination transform. UnPack returns its out ptr.
//
// The exact float layout of the scratch / unpacked buffers is produced by VMX code in
// the caller and is not separately attested as named fields; Pack/UnPack are therefore
// declared with byte/float buffer parameters and their bodies live in the QuantisedQuatPos TU
// (BrnReplayQuantisedQuatPos.cpp).

#include "types.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Clamp<float> (the console's two fsel steps)

// The header's own assert path, as ARTIST's FireAssert calls load it (0x8209EA38: ValidateQuatPos 0x82657B8C /
// 0x82657C30). Pack's assert (BrnReplayQuantisedQuatPos.cpp) names the same string.
#ifndef CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H
#define CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H "..\\..\\..\\GameSource\\Replays/BrnReplayQuantisedQuatPos.h"
#endif

namespace BrnReplays
{
    namespace QuantisedQuatPos
    {
        // Quantise the source quat+pos floats into the 12-byte record lpDest.
        void Pack(void* lpDest12, const float* lpSource);

        // Expand the 12-byte record lpSource into the 32-byte (8-float)
        // working buffer lpDest; returns lpDest.
        float* UnPack(void* lpDest32, const void* lpSource12);

        // Log the quat+pos working buffer, gated by the message filter.
        // liUnused is a dead pass-through argument in the shipped build. TU-internal.
        void PrintQuatPos(void* lpContext, const float* lpQuatPos, int liUnused = 0);

        // Assert every field of the working buffer is in its packed range (debug-only). lpContext is
        // forwarded to the debug dump. Header-inline: ARTIST's two asserts name this header (lines 111 and 118,
        // path 0x8209EA38, ValidateQuatPos 0x82657B84 / 0x82657C2C), and the callers Pack 0x82657D30 and
        // 0x82657FC8 keep their own calls to the unity's out-of-line copy 0x82657AB0.
        // A field in range equals its clamp: position x / z +/-10000 (0x8209DB70 / 0x8209DB74), y +/-1000
        // (0x8209DB68 / 0x8209DB6C), then the four quaternion lanes +/-1 (0x820037C8 / 0x82001C98).
        inline void ValidateQuatPos(void* lpContext, const float* lpQuatPos)
        {
            const float lfPosX = lpQuatPos[4];
            const float lfPosY = lpQuatPos[5];
            const float lfPosZ = lpQuatPos[6];

            // Limits: -10000.0f 0x8209DB70, 10000.0f 0x8209DB74, -1000.0f 0x8209DB68, 1000.0f 0x8209DB6C.
            if (lfPosX != rw::math::fpu::Clamp(lfPosX, -10000.0f, 10000.0f) ||
                lfPosY != rw::math::fpu::Clamp(lfPosY, -1000.0f, 1000.0f) ||
                lfPosZ != rw::math::fpu::Clamp(lfPosZ, -10000.0f, 10000.0f))
            {
                PrintQuatPos(lpContext, lpQuatPos);
                CGS_FAIL_AT("Bad QuatPos\n", CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H, 111);
            }

            const float lfQx = lpQuatPos[0];
            const float lfQy = lpQuatPos[1];
            const float lfQz = lpQuatPos[2];
            const float lfQw = lpQuatPos[3];

            if (lfQx != rw::math::fpu::Clamp(lfQx, -1.0f, 1.0f) ||
                lfQy != rw::math::fpu::Clamp(lfQy, -1.0f, 1.0f) ||
                lfQz != rw::math::fpu::Clamp(lfQz, -1.0f, 1.0f) ||
                lfQw != rw::math::fpu::Clamp(lfQw, -1.0f, 1.0f))
            {
                PrintQuatPos(lpContext, lpQuatPos);
                CGS_FAIL_AT("Bad QuatPos\n", CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H, 118);
            }
        }

        // ARTIST 82652640 / 826525A0: stream seven aligned native floats in
        // position-then-quaternion order (indices 4,5,6,0,1,2,3).
        s32 Read(void* lpSerialiser, float* lpWorkingSet8);
        s32 Write(void* lpSerialiser, const float* lpWorkingSet8);
    }
}
