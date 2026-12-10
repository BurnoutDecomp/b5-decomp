#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
// BrnReplays::QuantisedQuatPos -- packs/unpacks a quaternion-orientation + position pair into a
// compact 12-byte replay record.
//
// Reconstructed from the shipped image (QuantisedQuatPos TU):
//   Pack
//   UnPack
//   ValidateQuatPos
//   PrintQuatPos
// No type information recovered; the surface is taken from the image and the
// TrafficEntitySerialiser / PropSerialiserFrame call sites.
//
// Working-buffer layout (8 floats): [0..3] quaternion (x,y,z,w), [4..6] position (x,y,z), [7] pad.
// Packed 12-byte record (MSB-first via CgsNetwork::BitStream):
//   pos.x 23 bits [-10000,10000], pos.y 19 bits [-1000,1000], pos.z 24 bits [-10000,10000],
//   quat.x/y/z 10 bits each [-1,1]; quat.w dropped, rederived on unpack as
//   +sqrt(1 - x^2 - y^2 - z^2) after Pack folds the w-sign so w is non-negative. 96 bits = 12 bytes.

#include "GameSource/Replays/BrnReplayQuantisedQuatPos.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsBitStream.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsFloatQuantiser.h"

#include <cmath>

namespace BrnReplays
{
namespace QuantisedQuatPos
{
    //
    // Debug dump of a quat+pos working buffer to the engine log, gated by the message
    // filter. lpQuatPos is the 8-float buffer (quat[0..3], pos[4..6]). The image streams
    // the position and quaternion through the StrStreamBase vector operator<< overloads
    // (VMX lvx128 of a padded 4-lane copy); reconstructed here as the equivalent per-
    // component stream chain (mirrors BrnBehaviourRenderMetrics). liUnused is dead.
    void PrintQuatPos(void* /*lpContext*/, const float* lpQuatPos, int /*liUnused*/)
    {
        const float lfPosX = lpQuatPos[4];
        const float lfPosY = lpQuatPos[5];
        const float lfPosZ = lpQuatPos[6];

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            CgsDev::StrStreamBase& lrPrint = *CgsDev::Log::gpDebugPrint;
            lrPrint << "Pos: ";
            lrPrint << lfPosX;
            lrPrint << lfPosY;
            lrPrint << lfPosZ;
            lrPrint << " Quaternion: ";
            lrPrint << lpQuatPos[0];
            lrPrint << lpQuatPos[1];
            lrPrint << lpQuatPos[2];
            lrPrint << lpQuatPos[3];
            lrPrint << "\n";
        }
    }

    //
    // Quantise the source quaternion+position (8-float working buffer: quat[0..3],
    // pos[4..6]) into the 12-byte record lpDest12. The quaternion is normalised; the
    // w-sign is folded (w forced non-negative so w can be dropped and rederived on
    // unpack), then each field is bit-quantised into its packed range: pos.x/z 23/24
    // bits over +/-10000, pos.y 19 bits over +/-1000, quat.x/y/z 10 bits over +/-1.
    void Pack(void* lpDest12, const float* lpSource)
    {
        // ARTIST 0x82657C70..0x82657CBC reads the quaternion lanes straight from the source record (no local copies):
        // Magnitude, then IsSimilar's `Abs(a - b) < epsilon` as a materialised bool (0x82657CA8..0x82657CC0), with the
        // header's own assert text (BrnReplayQuantisedQuatPos.h:157 names `lQuatPos.GetQuaternion()`). The w lanes are
        // reloaded for the sign fold at 0x82657CE8.. instead of being kept from the assert.
        // OPEN (state r51): ARTIST reloads the +/-10000 position literals through two GPR anchors (lis r29 / lis r30,
        // 0x82657D34..) where this body hoists their values into FPRs (73.3).
        CGS_ASSERT_AT(rw::math::fpu::IsSimilar(std::sqrt((lpSource[0] * lpSource[0]) + (lpSource[1] * lpSource[1])
                                                         + (lpSource[2] * lpSource[2]) + (lpSource[3] * lpSource[3])),
                                               1.0f, 0.0001f),
                   "RwMathFPU::IsSimilar( RwMathFPU::Magnitude( lQuatPos.GetQuaternion() ), 1.0f, 0.0001f )", CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H, 157);

        // Fold the w-sign: if w < 0, negate the imaginary lanes so w is non-negative
        // and can be reconstructed as +sqrt(1 - x^2 - y^2 - z^2) on unpack.
        float lfPackQx = lpSource[0];
        float lfPackQy = lpSource[1];
        float lfPackQz = lpSource[2];
        if (lpSource[3] < 0.0f)
        {
            lfPackQx = -lfPackQx;
            lfPackQy = -lfPackQy;
            lfPackQz = -lfPackQz;
        }

        CgsNetwork::BitStream lStream;
        lStream.Prepare(static_cast<u8*>(lpDest12), 0, 0, 96);

        ValidateQuatPos(lpDest12, lpSource);

        u32 luPacked;
        CgsNetwork::FloatQuantiser::Pack(lpSource[4], -10000.0f, 10000.0f, 23, &luPacked);
        lStream.AddBits(luPacked, 23);
        CgsNetwork::FloatQuantiser::Pack(lpSource[5], -1000.0f, 1000.0f, 19, &luPacked);
        lStream.AddBits(luPacked, 19);
        CgsNetwork::FloatQuantiser::Pack(lpSource[6], -10000.0f, 10000.0f, 24, &luPacked);
        lStream.AddBits(luPacked, 24);
        CgsNetwork::FloatQuantiser::Pack(lfPackQx, -1.0f, 1.0f, 10, &luPacked);
        lStream.AddBits(luPacked, 10);
        CgsNetwork::FloatQuantiser::Pack(lfPackQy, -1.0f, 1.0f, 10, &luPacked);
        lStream.AddBits(luPacked, 10);
        CgsNetwork::FloatQuantiser::Pack(lfPackQz, -1.0f, 1.0f, 10, &luPacked);
        lStream.AddBits(luPacked, 10);
    }

    //
    // Expand the 12-byte quantised record lpSource12 into the 8-float working buffer
    // lpDest32 (quat[0..3], pos[4..6]). The dropped quaternion w is rederived as
    // +sqrt(1 - x^2 - y^2 - z^2) (Pack forced w non-negative). Returns lpDest32.
    float* UnPack(void* lpDest32, const void* lpSource12)
    {
        float* lpfDest = static_cast<float*>(lpDest32);

        CgsNetwork::BitStream lStream;
        lStream.Prepare(static_cast<u8*>(const_cast<void*>(lpSource12)), 0, 96, 96);

        float lfPosX;
        float lfPosY;
        float lfPosZ;
        float lfQx;
        float lfQy;
        float lfQz;

        u32 luBits;
        luBits = static_cast<u32>(lStream.GetBits(23));
        CgsNetwork::FloatQuantiser::UnPack(&lfPosX, -10000.0f, 10000.0f, 23, luBits);
        luBits = static_cast<u32>(lStream.GetBits(19));
        CgsNetwork::FloatQuantiser::UnPack(&lfPosY, -1000.0f, 1000.0f, 19, luBits);
        luBits = static_cast<u32>(lStream.GetBits(24));
        CgsNetwork::FloatQuantiser::UnPack(&lfPosZ, -10000.0f, 10000.0f, 24, luBits);
        luBits = static_cast<u32>(lStream.GetBits(10));
        CgsNetwork::FloatQuantiser::UnPack(&lfQx, -1.0f, 1.0f, 10, luBits);
        luBits = static_cast<u32>(lStream.GetBits(10));
        CgsNetwork::FloatQuantiser::UnPack(&lfQy, -1.0f, 1.0f, 10, luBits);
        luBits = static_cast<u32>(lStream.GetBits(10));
        CgsNetwork::FloatQuantiser::UnPack(&lfQz, -1.0f, 1.0f, 10, luBits);

        lpfDest[1] = lfQy;
        lpfDest[2] = lfQz;
        lpfDest[0] = lfQx;
        lpfDest[3] = std::sqrt(1.0f - ((lfQx * lfQx) + (lfQy * lfQy) + (lfQz * lfQz)));
        lpfDest[4] = lfPosX;
        lpfDest[5] = lfPosY;
        lpfDest[6] = lfPosZ;

        ValidateQuatPos(const_cast<void*>(lpSource12), lpfDest);
        return lpfDest;
    }
    s32 Read(void* lpSerialiser, float* lpWorkingSet8)
    {
        BaseSerialiser* lpStream = static_cast<BaseSerialiser*>(lpSerialiser);
        s32 liBytes = 0;
        for (int i = 4; i < 7; ++i) liBytes += lpStream->Read(lpWorkingSet8[i]);
        for (int i = 0; i < 4; ++i) liBytes += lpStream->Read(lpWorkingSet8[i]);
        return liBytes;
    }

    s32 Write(void* lpSerialiser, const float* lpWorkingSet8)
    {
        BaseSerialiser* lpStream = static_cast<BaseSerialiser*>(lpSerialiser);
        s32 liBytes = 0;
        for (int i = 4; i < 7; ++i) liBytes += lpStream->Write(lpWorkingSet8[i]);
        for (int i = 0; i < 4; ++i) liBytes += lpStream->Write(lpWorkingSet8[i]);
        return liBytes;
    }

}
}

