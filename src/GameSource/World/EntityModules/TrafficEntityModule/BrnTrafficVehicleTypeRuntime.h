#ifndef BRN_TRAFFIC_VEHICLE_TYPE_RUNTIME_H
#define BRN_TRAFFIC_VEHICLE_TYPE_RUNTIME_H

// ============================================================================
// BrnTraffic::VehicleTypeRuntime -- OWNING HEADER.
//
// One record per traffic vehicle TYPE (96 of them, TrafficEntityModule::
// maVehicleTypeRuntime). Holds what the spawn and render paths need that comes from the
// type's physics/deformation spec rather than the streamed TrafficData: the collision box,
// the four longitudinal pivots, mass, wheel radius, the attribute key, and the paint palette.
// Member list and names: DecFIGS DWARF BrnTrafficVehicleTypeRuntime.h:94..:112.
//
// ARTIST Construct walks 96 records at a 0x80 stride from TrafficEntityModule +0x76380.
// A 128-byte class alignment produces the measured native stride and all observed member
// offsets. The alignment is inferred: 64-byte alignment gives the same observed layout in
// this owner, and the original C++ declaration spelling has not been recovered.
// ============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"
#include "GameSource/Math/BrnMathUtils.h"

#define CGS_ARTIST_ABS_BRNTRAFFICVEHICLETYPERUNTIME_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficVehicleTypeRuntime.h"

namespace BrnPhysics { namespace Deformation { class StreamedDeformationSpec; } }

namespace BrnTraffic
{
    class CGS_ALIGN(128) VehicleTypeRuntime
    {
    public:
        // DWARF BrnTrafficVehicleTypeRuntime.h:110.
        static const u32 KU_NUM_PAINT_COLOURS_PER_VEHICLE = 20;

        // ---- lifecycle -----------------------------------------------------------
        // DWARF :60, ARTIST 0x827521E8 (a call in TrafficEntityModule::Construct): BrnTrafficVehicleTypeRuntime.cpp.
        void Construct();

        // DWARF :66 `void Prepare(const StreamedDeformationSpec *, Attribute::Key)`,
        // X360 @0x82761B10. PARTIAL; the body in BrnTrafficVehicleTypeRuntime_Prepare.cpp
        // names which stores are real and which two legs are gated.
        //
        // The second parameter is retyped u32 -> u64 deliberately. The DWARF spells it
        // `Attribute::Key`, which this tree aliases to u32, but the console value is 64 bits:
        // the DWARF's companion constant is `KU_ATTRIB_KEY_SIZE = 8` (:102); Prepare opens
        // with `mr r4,r5 ; std r4, 0x40(r16)`, a 64-bit store into mAttribKey; and the
        // producer FindVehicleTypeAttribKey_EXPENSIVE @0x8273F0B8 tail-returns
        // CgsAttribSys::AttribSysCollectionKey::GetHashKey, which this tree already models as
        // u64. The u32 alias would truncate the key, so AttribKey is the local spelling and
        // the tree-wide alias is left alone.
        typedef u64 AttribKey;

        void Prepare(const BrnPhysics::Deformation::StreamedDeformationSpec* lpSpec,
                     AttribKey lAttribKey);

        // DWARF :75. ARTIST 0x827049A8, bodied below: its asserts name this header (:134, :135).
        Vector4 PickPaintColourForVehicle(u32 luVehicleIndex, u32 luNumPaintColours, const Vector4* lpaPaintColours) const;

        // ---- accessors -----------------------------------------------------------
        // DWARF :78..:89. None is in the ARTIST ledger; the console inlines each at its call
        // site, so each is attested by the read it produces (TrafficEntityModule::Prepare
        // stage 3 reads mBBoxHalfSize at element+0x10; VehicleAxles::SetFromVehicleTransform
        // @0x82756738 splats lanes 2 and 3 of the pivot vector at element+0x20).
        //
        Vector3 GetBBoxOffset() const { return mBBoxOffset; }
        Vector3 GetBBoxHalfSize() const { return mBBoxHalfSize; }

        VecFloat GetCabPivotDistance() const { return mCabPivot_TrailerPivot_BackAxle_FwdAxle.GetX(); }
        VecFloat GetTrailerPivotDistance() const { return mCabPivot_TrailerPivot_BackAxle_FwdAxle.GetY(); }
        VecFloat GetBackAxleOffset() const { return mCabPivot_TrailerPivot_BackAxle_FwdAxle.GetZ(); }
        VecFloat GetForwardAxleOffset() const { return mCabPivot_TrailerPivot_BackAxle_FwdAxle.GetW(); }
        VecFloat GetMass() const { return VecFloat(__vspltw(mMass_WheelRadius_Z_W.mV, 0)); }
        VecFloat GetWheelRadius() const { return VecFloat(__vspltw(mMass_WheelRadius_Z_W.mV, 1)); }

        Vector4 GetCabPivot_TrailerPivot_BackAxle_FwdAxle() const
        {
            return mCabPivot_TrailerPivot_BackAxle_FwdAxle;
        }

        // DWARF :89 `const Attribute::Key GetAttribKey() const`. Returns the console's real
        // 8-byte key; see the width note on Prepare above.
        AttribKey GetAttribKey() const { return mAttribKey; }

        static void _AssertLayout();   // never called; body in the .cpp

    private:
        Vector3 mBBoxOffset;                              // :94   +0x00
        Vector3 mBBoxHalfSize;                            // :95   +0x10
        Vector4 mCabPivot_TrailerPivot_BackAxle_FwdAxle;  // :97   +0x20
        Vector4 mMass_WheelRadius_Z_W;                    // :99   +0x30
        // :104  +0x40. The console's real EIGHT-byte key (`std r4, 0x40(r16)`, DWARF
        // `KU_ATTRIB_KEY_SIZE = 8` at :102). _AssertLayout pins only the four leading 16-byte
        // members by OFFSET and the rest by ORDER; see the inferred stride note above.
        AttribKey mAttribKey;
        s8 maiPaintColours[KU_NUM_PAINT_COLOURS_PER_VEHICLE];  // :111 +0x48
        s8 miNumPaintColours;                             // :112  +0x5C
    };
    CGS_STATIC_ASSERT((sizeof(VehicleTypeRuntime) == 0x80), "VehicleTypeRuntime stride");

    // ARTIST 0x827049A8, the first body BrnTrafficUnity emits. The branch-free clamp is min(index, count - 1); there is no lower clamp.
    inline Vector4 VehicleTypeRuntime::PickPaintColourForVehicle(u32 luVehicleIndex, u32 luNumPaintColours, const Vector4* lpaPaintColours) const
    {
        CGS_ASSERT_AT(lpaPaintColours != 0, "lpaPaintColours", CGS_ARTIST_ABS_BRNTRAFFICVEHICLETYPERUNTIME_H_FILE, 134);

        CGS_ASSERT_AT(miNumPaintColours != 0, "miNumPaintColours != 0", CGS_ARTIST_ABS_BRNTRAFFICVEHICLETYPERUNTIME_H_FILE, 135);

        s32 liVehicleColour = luVehicleIndex % miNumPaintColours;   // DWARF :134
        s32 liColourIndex = maiPaintColours[liVehicleColour];         // DWARF :135
        liColourIndex = BrnMath::IntMin(liColourIndex, luNumPaintColours - 1);
        return lpaPaintColours[liColourIndex];
    }
}

#endif // BRN_TRAFFIC_VEHICLE_TYPE_RUNTIME_H
