#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
// BrnReplays::QuantisedQuatPos -- packs/unpacks a quaternion-orientation + position pair into a
// compact 12-byte replay record.
//
// Reconstructed from the shipped image (QuantisedQuatPos TU):
//   Pack
//   UnPack
//   ValidateQuatPos
//   PrintQuatPos
//
// The pair is an rw::math::fpu::QuatPos: [0..3] quaternion (x,y,z,w), [4..6] position (x,y,z).
// Packed 12-byte record (MSB-first via CgsNetwork::BitStream):
//   pos.x 23 bits [-10000,10000], pos.y 19 bits [-1000,1000], pos.z 24 bits [-10000,10000],
//   quat.x/y/z 10 bits each [-1,1]; quat.w dropped, rederived on unpack as
//   +sqrt(1 - x^2 - y^2 - z^2) after Pack folds the w-sign so w is non-negative. 96 bits = 12 bytes.

#include "GameSource/Replays/BrnReplayQuantisedQuatPos.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsBitStream.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsFloatQuantiser.h"

namespace BrnReplays
{
namespace QuantisedQuatPos
{
    //
    // Debug dump of the pair to the engine log, gated by the message filter. ARTIST streams the position and the
    // quaternion through the StrStreamBase vector overloads at 0x826530C0 and 0x826530EC.
    void PrintQuatPos(const void* /*lpPacked*/, const rw::math::fpu::QuatPos& lQuatPos)
    {
        const rw::math::vpu::Vector3 lPosition(lQuatPos.pos.X(), lQuatPos.pos.Y(), lQuatPos.pos.Z());
        const rw::math::vpu::Vector4 lQuaternion(lQuatPos.quat.x, lQuatPos.quat.y, lQuatPos.quat.z, lQuatPos.quat.w);

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Pos: " << lPosition << " Quaternion: " << lQuaternion << "\n";
        }
    }

    //
    // Quantise the pair into the 12-byte record. The w sign is folded (w forced non-negative so it can be dropped and
    // rederived on unpack), then each field is bit-quantised into its packed range: pos.x/z 23/24 bits over +/-10000,
    // pos.y 19 bits over +/-1000, quat.x/y/z 10 bits over +/-1.
    void Pack(void* lpDest12, const rw::math::fpu::QuatPos& lQuatPos)
    {
        CGS_ASSERT_AT(rw::math::fpu::IsSimilar(rw::math::fpu::Magnitude(lQuatPos.GetQuaternion()), 1.0f, 0.0001f),
                   "RwMathFPU::IsSimilar( RwMathFPU::Magnitude( lQuatPos.GetQuaternion() ), 1.0f, 0.0001f )", CGS_ARTIST_FILE_BRNREPLAYQUANTISEDQUATPOS_H, 157);

        rw::math::fpu::Quaternion lQuat = lQuatPos.GetQuaternion();
        if (lQuat.w < 0.0f)
        {
            lQuat.x = -lQuat.x;
            lQuat.y = -lQuat.y;
            lQuat.z = -lQuat.z;
        }

        CgsNetwork::BitStream lStream;
        lStream.Prepare(static_cast<u8*>(lpDest12), 0, 0, 96);

        ValidateQuatPos(lpDest12, lQuatPos);

        // OPEN: ARTIST reloads the position limits (-10000 0x8209DB70, 10000 0x8209DB74) through two address registers around the
        // calls; they are named constants there (the run 0x8209DB60..0x8209DB77), whose names no build gives.
        u32 luPacked;
        CgsNetwork::FloatQuantiser::Pack(lQuatPos.pos.X(), -10000.0f, 10000.0f, 23, &luPacked);
        lStream.AddBits(luPacked, 23);
        CgsNetwork::FloatQuantiser::Pack(lQuatPos.pos.Y(), -1000.0f, 1000.0f, 19, &luPacked);
        lStream.AddBits(luPacked, 19);
        CgsNetwork::FloatQuantiser::Pack(lQuatPos.pos.Z(), -10000.0f, 10000.0f, 24, &luPacked);
        lStream.AddBits(luPacked, 24);
        CgsNetwork::FloatQuantiser::Pack(lQuat.x, -1.0f, 1.0f, 10, &luPacked);
        lStream.AddBits(luPacked, 10);
        CgsNetwork::FloatQuantiser::Pack(lQuat.y, -1.0f, 1.0f, 10, &luPacked);
        lStream.AddBits(luPacked, 10);
        CgsNetwork::FloatQuantiser::Pack(lQuat.z, -1.0f, 1.0f, 10, &luPacked);
        lStream.AddBits(luPacked, 10);
    }

    //
    // Expand the 12-byte record. The dropped quaternion w is rederived as +sqrt(1 - x^2 - y^2 - z^2) (Pack forced it
    // non-negative).
    rw::math::fpu::QuatPos UnPack(const void* lpSource12)
    {
        CgsNetwork::BitStream lStream;
        lStream.Prepare(static_cast<u8*>(const_cast<void*>(lpSource12)), 0, 96, 96);

        float lfQx;
        float lfQy;
        float lfQz;
        float lfPosX;
        float lfPosY;
        float lfPosZ;

        CgsNetwork::FloatQuantiser::UnPack(&lfPosX, -10000.0f, 10000.0f, 23, static_cast<u32>(lStream.GetBits(23)));
        CgsNetwork::FloatQuantiser::UnPack(&lfPosY, -1000.0f, 1000.0f, 19, static_cast<u32>(lStream.GetBits(19)));
        CgsNetwork::FloatQuantiser::UnPack(&lfPosZ, -10000.0f, 10000.0f, 24, static_cast<u32>(lStream.GetBits(24)));
        CgsNetwork::FloatQuantiser::UnPack(&lfQx, -1.0f, 1.0f, 10, static_cast<u32>(lStream.GetBits(10)));
        CgsNetwork::FloatQuantiser::UnPack(&lfQy, -1.0f, 1.0f, 10, static_cast<u32>(lStream.GetBits(10)));
        CgsNetwork::FloatQuantiser::UnPack(&lfQz, -1.0f, 1.0f, 10, static_cast<u32>(lStream.GetBits(10)));

        rw::math::fpu::QuatPos lQuatPos;
        lQuatPos.quat.x = lfQx;
        lQuatPos.quat.y = lfQy;
        lQuatPos.quat.z = lfQz;
        lQuatPos.quat.w = rw::math::fpu::Sqrt(1.0f - (lfQy * lfQy + lfQz * lfQz + lfQx * lfQx));
        lQuatPos.pos.X() = lfPosX;
        lQuatPos.pos.Y() = lfPosY;
        lQuatPos.pos.Z() = lfPosZ;
        ValidateQuatPos(lpSource12, lQuatPos);
        return lQuatPos;
    }
}
}

