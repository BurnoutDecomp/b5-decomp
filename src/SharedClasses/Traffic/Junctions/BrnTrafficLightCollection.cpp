// ============================================================================
// BrnTrafficLightCollection.cpp
//
// Bodies for BrnTraffic::TrafficLightCollection -- the read-only, fixed-up view
// over a track's baked traffic-light corona data. Reconstructed store-for-store
// from BURNOUT_X360_ARTIST.XEX:
//   CalcInstanceTransform             @ 0x82753910
//   CalcArbitraryAmberCoronaTransform @ 0x82757478
//   GetCoronaPosition                 @ 0x82753820
//   GetCoronaState                    @ 0x8274F510
//   GetInstanceIndexForInstanceID     @ 0x8274F590
//   GetInstanceType                   @ 0x8274F438
//   GetTrafficLightType               @ 0x8274F4A0
//
// The type + member offsets are homed in BrnTrafficLightCollection.h. Assert
// strings are the X360 rodata literals, verbatim (file/line args dropped).
// ============================================================================

#include "SharedClasses/Traffic/Junctions/BrnTrafficLightCollection.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"   // KF_CORONA_SCALE_DIST_AT_ONE / _TWO

#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream
#include "rw/math/vpu/vector3_operation.h"                    // IsValid
#include "rw/math/vpu/matrix44affine_operation.h"             // TransformPoint

#include <cmath>                                              // std::floor

#define CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\Junctions/BrnTrafficLightCollection.h"  // the original's __FILE__ literal (one per member: the unity holds several)

#define CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/Junctions/BrnTrafficLightCollection.cpp"

namespace BrnTraffic
{
    // -- CalcInstanceTransform @ 0x82753910 ---------------------------------------
    Matrix44Affine TrafficLightCollection::CalcInstanceTransform(u32 luInstance) const
    {
        CGS_ASSERT_AT(luInstance < muNumTrafficLights,
            "luInstance < muNumTrafficLights", CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 248 /* ARTIST 0x82753944 */);

        CGS_ASSERT_AT(mpaPosAndYRotations,
            "mpaPosAndYRotations", CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 249 /* ARTIST 0x8275396C */);

        return ExpandPosPlusYRotToTransform(mpaPosAndYRotations[luInstance]);
    }

    // -- CalcArbitraryAmberCoronaTransform @ 0x82757478 ---------------------------
    // World transform of the given instance's first AMBER corona: the instance's own
    // rotation with the corona's world position in the translation row. Falls back to
    // identity (and asserts, with the instance id streamed into the message) when the
    // instance has no amber corona.
    const Matrix44Affine TrafficLightCollection::CalcArbitraryAmberCoronaTransform(u32 luInstance) const
    {
        CGS_ASSERT_AT(luInstance < muNumTrafficLights, "luInstance < muNumTrafficLights",
            CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_CPP_FILE, 133);

        const Matrix44Affine lInstanceTransform = CalcInstanceTransform(luInstance);
        const TrafficLightType* lpType = GetTrafficLightType(GetInstanceType(luInstance));
        u32 luGlobalCorona = lpType->muCoronaOffset;
        const u32 luGlobalCoronaEnd = luGlobalCorona + lpType->muNumCoronas;

        for (; luGlobalCorona < luGlobalCoronaEnd; ++luGlobalCorona)
        {
            if (GetCoronaState(luGlobalCorona) == E_TRAFFICLIGHTSTATE_AMBER)
            {
                const Vector3 lLocalCoronaPos = GetCoronaPosition(luGlobalCorona);
                // ARTIST 0x827576B8–0x827576CC uses the fused point-first SDK overload.
                const Vector3 lWorldCoronaPos = rw::math::vpu::TransformPoint(lLocalCoronaPos, lInstanceTransform);
                return Matrix44Affine(lInstanceTransform.xAxis, lInstanceTransform.yAxis,
                                      lInstanceTransform.zAxis, lWorldCoronaPos);
            }
        }

        CGS_FAIL_STREAM_AT("No amber light on instance " << luInstance,
            CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_CPP_FILE, 152);
        return rw::math::vpu::GetMatrix44Affine_Identity();
    }

    // -- GetCoronaPosition @ 0x82753820 -------------------------------------------
    Vector3 TrafficLightCollection::GetCoronaPosition(u32 luCorona) const
    {
        CGS_ASSERT_AT(luCorona < muNumCoronas, "luCorona < muNumCoronas", CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 230);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mpaCoronaPositions[luCorona]),
            "RwMath::IsValid( mpaCoronaPositions[luCorona] )", CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 231);

        return mpaCoronaPositions[luCorona];
    }

    // -- GetCoronaState @ 0x8274F510 (32 insns) -----------------------------------
    // NOT a console header inline as this header's own
    // banner assumed: it is a real out-of-line symbol, found via xrefs_from of
    // RenderCoronasForInstance @0x827571B8 and dumped with headless idat on a private
    // .i64 copy (scratchpad/waveQ7/ida_q7t/). It has no .ida-exports JSON and no ledger
    // row -- an exporter-run gap. Its two baked assert lines 0xDE == 222 and 0xDF == 223
    // are already listed in this header's banner, which is what confirms the home.
    //   lhz  r11,4(this) ; cmplw luCorona,r11 ; blt -> assert "luCorona < muNumCoronas"  :222
    //   lwz  r11,0x18(this) ; lbzx r11,r11,luCorona ; cmplwi r11,3 ; blt
    //        -> assert "mpaCoronaTypes[luCorona] < E_TRAFFICLIGHTSTATE_COUNT"            :223
    //   lwz  r11,0x18(this) ; lbzx r3,r11,luCorona ; return
    // The console RE-LOADS mpaCoronaTypes for the return (0x8274F554 and 0x8274F580 are
    // two separate `lwz 0x18`), so the two subscripts are written out rather than cached.
    ETrafficLightState TrafficLightCollection::GetCoronaState(u32 luCorona) const
    {
        CGS_ASSERT_AT(luCorona < muNumCoronas, "luCorona < muNumCoronas",
                      CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 222);
        CGS_ASSERT_AT(mpaCoronaTypes[luCorona] < E_TRAFFICLIGHTSTATE_COUNT,
                      "mpaCoronaTypes[luCorona] < E_TRAFFICLIGHTSTATE_COUNT",
                      CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 223);

        return static_cast<ETrafficLightState>(mpaCoronaTypes[luCorona]);
    }

    // -- GetInstanceIndexForInstanceID @ 0x8274F590 -------------------------------
    // Resolve a persistent instance ID to its dense index via the ID hash table.
    // Returns -1 if the ID is not present. mauInstanceHashOffsets is a u16[129] at
    // member offset 0x20 (u16 index 16), which is why the asm addresses the two
    // bucket offsets as this[luHash+16]/[luHash+17].
    s32 TrafficLightCollection::GetInstanceIndexForInstanceID(u32 luInstanceID) const
    {
        const u32 luHash = luInstanceID & KU_INSTANCE_ID_HASH_MASK;
        CGS_ASSERT_AT((luHash + 1) < KU_INSTANCE_ID_HASH_TABLE_SIZE,
            "(luHash + 1) < KU_INSTANCE_ID_HASH_TABLE_SIZE",
                CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 288 /* ARTIST 0x8274F5C4 */);


        const u32 luBeginIndex = mauInstanceHashOffsets[luHash];
        const u32 luEndIndex   = mauInstanceHashOffsets[luHash + 1];
        CGS_ASSERT_AT(luEndIndex >= luBeginIndex,
            "luEndIndex >= luBeginIndex",
                CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 294 /* ARTIST 0x8274F600 */);

        CGS_ASSERT_AT(luEndIndex <= muNumTrafficLights,
            "luEndIndex <= muNumTrafficLights",
                CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 295 /* ARTIST 0x8274F628 */);


        for (u32 luIndex = luBeginIndex; luIndex < luEndIndex; ++luIndex)
        {
            if (mpauInstanceHashTable[luIndex] == luInstanceID)
            {
                return mpauInstanceHashToIndexLookup[luIndex];
            }
        }

        return -1;
    }

    // -- GetInstanceType @ 0x8274F438 ---------------------------------------------
    u32 TrafficLightCollection::GetInstanceType(u32 luInstance) const
    {
        CGS_ASSERT_AT(luInstance < muNumTrafficLights,
            "luInstance < muNumTrafficLights", CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 208 /* ARTIST 0x8274F468 */);


        return mpauInstanceTypes[luInstance];
    }

    // -- GetTrafficLightType @ 0x8274F4A0 -----------------------------------------
    const TrafficLightType* TrafficLightCollection::GetTrafficLightType(u32 luType) const
    {
        CGS_ASSERT_AT(luType < muNumTrafficLightTypes,
            "luType < muNumTrafficLightTypes", CGS_ARTIST_ABS_BRNTRAFFICLIGHTCOLLECTION_H_FILE, 215 /* ARTIST 0x8274F4D0 */);


        return &mpaTrafficLightTypes[luType];
    }

    // DWARF BrnTrafficLightCollection.cpp:56, ARTIST 0x827571B8: submit the coronas of the instance whose colour is active,
    // unless it faces away from the camera or is too far. The coronas grow with the distance.
    void TrafficLightCollection::RenderCoronasForInstance(
        u32 luInstance,
        u32 luActiveStates,
        BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
        Vector3 lCameraPosition,
        Vector3 lCameraDirection,
        VecFloat lCullDistSq) const
    {
        const BrnCoronaType KAE_STATE_TO_CORONATYPE_MAPPING[E_TRAFFICLIGHTSTATE_COUNT] =
        {
            eCoronaTypeTrafficLightRed,
            eCoronaTypeTrafficLightAmber,
            eCoronaTypeTrafficLightGreen,
        };
        const u8 KAU_TRAFFICLIGHTSTATE_BITS[E_TRAFFICLIGHTSTATE_COUNT] = { 1, 2, 4 };

        CGS_ASSERT_AT(luInstance < muNumTrafficLights, "luInstance < muNumTrafficLights",
                      CGS_ARTIST_TRAFFIC_LIGHT_COLLECTION_CPP_FILE, 72);

        Matrix44Affine lInstanceTransform = CalcInstanceTransform(luInstance);
        Vector3 lDir = lInstanceTransform.Pos() - lCameraPosition;

        if (rw::math::vpu::Dot(lCameraDirection, lDir) <= rw::math::vpu::GetVecFloat_Zero())
        {
            return;
        }

        if (rw::math::vpu::MagnitudeSquared(lDir) > lCullDistSq)
        {
            return;
        }

        static const VecFloat K_CORONA_SCALE_CONSTANT(1.0f / (KF_CORONA_SCALE_DIST_AT_TWO - KF_CORONA_SCALE_DIST_AT_ONE));   // 0x820BE730

        VecFloat lDistFromCamera = rw::math::vpu::Magnitude(lInstanceTransform.Pos() - lCameraPosition);
        VecFloat lClampedDist = rw::math::vpu::Max<VecFloat>(lDistFromCamera - KF_CORONA_SCALE_DIST_AT_ONE, rw::math::vpu::GetVecFloat_Zero());
        VecFloat lSizeParam = lClampedDist * K_CORONA_SCALE_CONSTANT;
        VecFloat lSizeScale = rw::math::vpu::Lerp(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Two(), lSizeParam);
        f32 lfLightScale = lSizeScale;

        const TrafficLightType* lpType = GetTrafficLightType(GetInstanceType(luInstance));
        u32 luGlobalCorona = lpType->muCoronaOffset;
        u32 luGlobalCoronaEnd = luGlobalCorona + lpType->muNumCoronas;

        for (; luGlobalCorona < luGlobalCoronaEnd; luGlobalCorona++)
        {
            if ((KAU_TRAFFICLIGHTSTATE_BITS[GetCoronaState(luGlobalCorona)] & luActiveStates) != 0)
            {
                Vector3 lLocalCoronaPos = GetCoronaPosition(luGlobalCorona);
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint(lLocalCoronaPos, lInstanceTransform);

                lpCoronaSubmissionInterface->AddCorona(lCoronaPosition, lInstanceTransform.At(), lfLightScale, 1.0f,
                                                       KAE_STATE_TO_CORONATYPE_MAPPING[GetCoronaState(luGlobalCorona)]);
            }
        }
    }
}
