#include "GameSource/Replays/Serialisers/BrnReplayTrafficEntitySerialiser.h"
#include "GameSource/Replays/BrnReplayQuantisedVector4.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <cstring>
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/fpu/matrix44affine.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44affine_operation_inline.h"   // operator==, IsSimilar(Matrix44Affine)
#include "SDKs/EATech/include/rw/math/vpu/detail/vector3_operation_inline.h"          // IsSimilar(Vector3)
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_platform_inline.h"  // IsSimilar(VecFloat)

namespace BrnReplays
{
    namespace
    {
        // Native 82C5F3F8 constructs 82FFA5C0 before replay serialisation.
        QuantisedVector4Compression gTrafficPhysicsCompression(
            Vector4(-2.0f, -2.0f, -2.0f, 0.0f), Vector4(2.0f, 2.0f, 2.0f, 1.0f), 9, 9, 9, 5);
        const char* const KPC_TRAFFIC_SOURCE = "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayTrafficEntitySerialiser.cpp";
    }

    // ARTIST 8265B710; liArg4 is passed by ReadFrame but unused in this build.
    void TrafficEntitySerialiser::ReadPhysicsInfo(BrnTraffic::TrafficPhysicsInfo* lpInfo, u8 luIndex, s32)
    {
        const BrnTraffic::TrafficPhysicsInfo* lpPrevious = 0;
        if (!IsKeyFrame())
        {
            if (GetStaticLayout()->mInfoValid.IsBitSet(luIndex))
                lpPrevious = &GetStaticLayout()->maPreviousPhysicsInfo[luIndex];
        }
        u8 luValue;   // the one byte every single-byte field is read through (sp+0x50)
        BaseSerialiser::Read(luValue);
        const u8 luMask = luValue;
        if (luMask != 15 && !lpPrevious)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream stream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            stream << "Unable to find old physics for original id " << static_cast<s32>(luIndex) << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(KPC_TRAFFIC_SOURCE, 866));
            CgsDev::Assert::EndAssert();
        }
        if (luMask & 1)
        {
            BaseSerialiser::Read(lpInfo->mDetachedPartQueue.muNumParts);
            for (u32 i = 0; i < lpInfo->mDetachedPartQueue.muNumParts; ++i)
            {
                BaseSerialiser::Read(lpInfo->mDetachedPartQueue.mau8PartIndex[i]);
                ReadAsQuatPos(&lpInfo->mDetachedPartQueue.maTransforms[i]);
            }
        }
        else
        {
            CGS_ASSERT_AT(!IsKeyFrame(), "!IsKeyFrame()", KPC_TRAFFIC_SOURCE, 881);
            lpInfo->mDetachedPartQueue.muNumParts = lpPrevious->mDetachedPartQueue.muNumParts;
            for (u32 i = 0; i < lpInfo->mDetachedPartQueue.muNumParts; ++i)
            {
                lpInfo->mDetachedPartQueue.mau8PartIndex[i] = lpPrevious->mDetachedPartQueue.mau8PartIndex[i];
                lpInfo->mDetachedPartQueue.maTransforms[i] = lpPrevious->mDetachedPartQueue.maTransforms[i];
            }
        }
        if (luMask & 2)
        {
            for (int i = 0; i < 128; ++i)
            {
                CGS_ALIGN(16) u8 laPacked[16];
                BaseSerialiser::Read(laPacked, (gTrafficPhysicsCompression.maBitCounts[0] + (gTrafficPhysicsCompression.maBitCounts[3] + gTrafficPhysicsCompression.maBitCounts[2] +
                                                gTrafficPhysicsCompression.maBitCounts[1]) + 7) / 8);
                Vector4 lvOffsets;
                lpInfo->maSkinningOffsets_Scratch[i].mV =
                    static_cast<const Vector4*>(QuantisedVector4::UnPack(&lvOffsets, laPacked, &gTrafficPhysicsCompression))->mV;
            }
        }
        else
        {
            CGS_ASSERT_AT(!IsKeyFrame(), "!IsKeyFrame()", KPC_TRAFFIC_SOURCE, 903);
            std::memcpy(lpInfo->maSkinningOffsets_Scratch, lpPrevious->maSkinningOffsets_Scratch, 2048);
        }
        if (luMask & 4)
        {
            BaseSerialiser::Read(luValue);
            lpInfo->miNumLightLocators = static_cast<s8>(luValue);
            for (s32 i = 0; i < lpInfo->miNumLightLocators; ++i)
            {
                rw::math::fpu::Vector3Template<float> lPosition;
                BaseSerialiser::Read(lPosition);
                lpInfo->maLightLocatorPositions[i] = Vector3(lPosition.X(), lPosition.Y(), lPosition.Z());
                BaseSerialiser::Read(luValue);
                lpInfo->maLightTagPointTypes[i] = luValue;
            }
        }
        else
        {
            CGS_ASSERT_AT(!IsKeyFrame(), "!IsKeyFrame()", KPC_TRAFFIC_SOURCE, 922);
            lpInfo->miNumLightLocators = lpPrevious->miNumLightLocators;
            for (s32 i = 0; i < lpInfo->miNumLightLocators; ++i)
            {
                lpInfo->maLightLocatorPositions[i].mV = lpPrevious->maLightLocatorPositions[i].mV;
                lpInfo->maLightTagPointTypes[i] = lpPrevious->maLightTagPointTypes[i];
            }
        }
        if (luMask & 8)
        {
            BaseSerialiser::Read(lpInfo->mabWheelExists, 4);
            BaseSerialiser::Read(&lpInfo->mvRoadTestNormal_HeightAboveRoad, 16);
            for (int i = 0; i < 4; ++i)
            {
                rw::math::fpu::Matrix44Affine lTransform;
                BaseSerialiser::Read(&lTransform, sizeof(lTransform));
                const Vector3 lXAxis(lTransform.xAxis.X(), lTransform.xAxis.Y(), lTransform.xAxis.Z());
                const Vector3 lYAxis(lTransform.yAxis.X(), lTransform.yAxis.Y(), lTransform.yAxis.Z());
                const Vector3 lZAxis(lTransform.zAxis.X(), lTransform.zAxis.Y(), lTransform.zAxis.Z());
                const Vector3 lWAxis(lTransform.wAxis.X(), lTransform.wAxis.Y(), lTransform.wAxis.Z());
                lpInfo->maWheelTransforms[i] = Matrix44Affine(lXAxis, lYAxis, lZAxis, lWAxis);
            }
            BaseSerialiser::Read(luValue);
            lpInfo->mbIsDeforming = luValue != 0;
            BaseSerialiser::Read(luValue);
            lpInfo->mbIsFatallyCrashing = luValue != 0;
            BaseSerialiser::Read(lpInfo->mu8RenderDamageFlags);
            BaseSerialiser::Read(lpInfo->mafGlassPaneFractureAmounts, 32);
        }
        else
        {
            CGS_ASSERT_AT(!IsKeyFrame(), "!IsKeyFrame()", KPC_TRAFFIC_SOURCE, 954);
            std::memcpy(lpInfo->mabWheelExists, lpPrevious->mabWheelExists, 4);
            lpInfo->mvRoadTestNormal_HeightAboveRoad = lpPrevious->mvRoadTestNormal_HeightAboveRoad;
            std::memcpy(lpInfo->maWheelTransforms, lpPrevious->maWheelTransforms, 256);
            lpInfo->mbIsDeforming = lpPrevious->mbIsDeforming;
            lpInfo->mbIsFatallyCrashing = lpPrevious->mbIsFatallyCrashing;
            lpInfo->mu8RenderDamageFlags = lpPrevious->mu8RenderDamageFlags;
            std::memcpy(lpInfo->mafGlassPaneFractureAmounts, lpPrevious->mafGlassPaneFractureAmounts, 32);
        }
        CGS_ASSERT_AT(lpInfo->mDetachedPartQueue.muNumParts <= 20, "lPhysicsInfo.muNumDetachedParts <= 20", KPC_TRAFFIC_SOURCE, 969);
    }

    // ARTIST 8265AE98. The comparisons deliberately follow its VMX CR6 tests,
    // including the equality branch in the position-ID loop and the self-difference
    // tests in the fourth section.
    void TrafficEntitySerialiser::WritePhysicsInfo(const BrnTraffic::TrafficPhysicsInfo* lpInfo, u8 luIndex, s32)
    {
        const BrnTraffic::TrafficPhysicsInfo* lpPrevious = 0;
        CGS_ASSERT_AT(lpInfo->mDetachedPartQueue.muNumParts <= 20, "lPhysicsInfo.muNumDetachedParts <= 20", KPC_TRAFFIC_SOURCE, 632);
        if (!IsKeyFrame())
        {
            if (GetStaticLayout()->mInfoValid.IsBitSet(luIndex))
                lpPrevious = &GetStaticLayout()->maPreviousPhysicsInfo[luIndex];
        }
        u8 luMask = 15;
        if (lpPrevious)
        {
            CGS_ASSERT_AT(!IsKeyFrame(), "!IsKeyFrame()", KPC_TRAFFIC_SOURCE, 660);
            if (lpInfo->mDetachedPartQueue.muNumParts == lpPrevious->mDetachedPartQueue.muNumParts)
            {
                u32 i = 0;
                for (; i < lpInfo->mDetachedPartQueue.muNumParts; ++i)
                {
                    if (lpInfo->mDetachedPartQueue.mau8PartIndex[i] != lpPrevious->mDetachedPartQueue.mau8PartIndex[i]) break;
                    if (!(lpInfo->mDetachedPartQueue.maTransforms[i] == lpPrevious->mDetachedPartQueue.maTransforms[i])) break;
                }
                if (i == lpInfo->mDetachedPartQueue.muNumParts) luMask &= ~1u;
            }
            if (std::memcmp(lpInfo->maSkinningOffsets_Scratch, lpPrevious->maSkinningOffsets_Scratch, 2048) == 0)
                luMask &= ~2u;
            if (lpInfo->miNumLightLocators == lpPrevious->miNumLightLocators)
            {
                s32 i = 0;
                for (; i < lpInfo->miNumLightLocators; ++i)
                {
                    if (lpPrevious->maLightTagPointTypes[i] == lpInfo->maLightTagPointTypes[i]) break;
                    if (IsSimilar(lpInfo->maLightLocatorPositions[i], lpPrevious->maLightLocatorPositions[i], VecFloat(rw::math::fpu::SMALL_FLOAT))) break;
                }
                if (i == lpInfo->miNumLightLocators) luMask &= ~4u;
            }
            if (lpInfo->mabWheelExists[0] == lpPrevious->mabWheelExists[0] && lpInfo->mabWheelExists[1] == lpPrevious->mabWheelExists[1] &&
                lpInfo->mabWheelExists[2] == lpPrevious->mabWheelExists[2] && lpInfo->mabWheelExists[3] == lpPrevious->mabWheelExists[3] &&
                IsSimilar(Vector3(lpInfo->mvRoadTestNormal_HeightAboveRoad.mV), Vector3(lpPrevious->mvRoadTestNormal_HeightAboveRoad.mV),
                          VecFloat(rw::math::fpu::SMALL_FLOAT)) &&
                IsSimilar(VecFloat(lpInfo->mvRoadTestNormal_HeightAboveRoad.GetPlus()),
                          VecFloat(lpPrevious->mvRoadTestNormal_HeightAboveRoad.GetPlus())) &&
                lpInfo->mbIsDeforming == lpPrevious->mbIsDeforming &&
                lpInfo->mbIsFatallyCrashing == lpPrevious->mbIsFatallyCrashing &&
                lpInfo->mu8RenderDamageFlags == lpPrevious->mu8RenderDamageFlags)
            {
                s32 i;
                for (i = 0; i < 8; ++i)
                {
                    if (lpInfo->mafGlassPaneFractureAmounts[i] != lpPrevious->mafGlassPaneFractureAmounts[i]) break;
                }
                // ARTIST 0x8265B39C skips the wheel test when every pane matches, and the wheel test compares each transform
                // with itself (0x8265B3B0..0x8265B3D0: vsubfp vN,vN,vN).
                if (i != 8)
                {
                    for (i = 0; i < 4; ++i)
                    {
                        if (!IsSimilar(lpInfo->maWheelTransforms[i], lpInfo->maWheelTransforms[i])) break;
                    }
                    if (i == 4) luMask &= ~8u;
                }
            }
        }
        BaseSerialiser::Write(luMask);
        if (luMask & 1)
        {
            BaseSerialiser::Write(&lpInfo->mDetachedPartQueue.muNumParts, 1);
            for (u32 i = 0; i < lpInfo->mDetachedPartQueue.muNumParts; ++i)
            {
                BaseSerialiser::Write(&lpInfo->mDetachedPartQueue.mau8PartIndex[i], 1);
                WriteAsQuatPos(&lpInfo->mDetachedPartQueue.maTransforms[i]);
            }
        }
        if (luMask & 2)
        {
            for (int i = 0; i < 128; ++i)
            {
                CGS_ALIGN(16) u8 laPacked[16];
                QuantisedVector4::Pack(laPacked, &gTrafficPhysicsCompression, Vector4(lpInfo->maSkinningOffsets_Scratch[i].mV));
                BaseSerialiser::Write(laPacked, (gTrafficPhysicsCompression.maBitCounts[0] + (gTrafficPhysicsCompression.maBitCounts[3] + gTrafficPhysicsCompression.maBitCounts[2] +
                                                gTrafficPhysicsCompression.maBitCounts[1]) + 7) / 8);
            }
        }
        if (luMask & 4)
        {
            BaseSerialiser::Write(&lpInfo->miNumLightLocators, 1);
            for (s32 i = 0; i < lpInfo->miNumLightLocators; ++i)
            {
                const rw::math::fpu::Vector3Template<float> lPosition(lpInfo->maLightLocatorPositions[i].GetX(), lpInfo->maLightLocatorPositions[i].GetY(),
                                                                  lpInfo->maLightLocatorPositions[i].GetZ());
                BaseSerialiser::Write(lPosition);
                BaseSerialiser::Write(&lpInfo->maLightTagPointTypes[i], 1);
            }
        }
        if (luMask & 8)
        {
            BaseSerialiser::Write(lpInfo->mabWheelExists, 4);
            BaseSerialiser::Write(&lpInfo->mvRoadTestNormal_HeightAboveRoad, 16);
            for (int i = 0; i < 4; ++i)
            {
                rw::math::fpu::Matrix44Affine lTransform;
                lTransform = rw::math::fpu::Matrix44Affine(lpInfo->maWheelTransforms[i]);
                BaseSerialiser::Write(&lTransform, sizeof(lTransform));
            }
            BaseSerialiser::Write(&lpInfo->mbIsDeforming, 1);
            BaseSerialiser::Write(&lpInfo->mbIsFatallyCrashing, 1);
            BaseSerialiser::Write(&lpInfo->mu8RenderDamageFlags, 1);
            BaseSerialiser::Write(lpInfo->mafGlassPaneFractureAmounts, 32);
        }
    }
}
