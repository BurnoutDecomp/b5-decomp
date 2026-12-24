#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / Vector3Plus aliases

// BrnPhysics::Deformation::TagPointSpec — the streamed/authored description of one
// deformation-skinned tag point: which two deformation sensors ("bones") it is bound
// to, the local offset from each sensor, the per-bone blend weights, and its rest
// (initial) position. Homed at the mirrored DWARF path
// (SharedClasses/Physics/Deformation/BrnTagPointSpec.h).
//
// Layout reconstructed from the X360 TagPoint::Construct pseudocode (the authority for
// offsets) cross-checked against the DWARF member list. Offsets (bytes), all confirmed
// by the pseudocode's field reads:
//
//   +0  Vector3Plus mOffsetFromAAndWeightA             (offset-from-sensor-A in xyz, weightA in w)
//   +16 Vector3Plus mOffsetFromBAndWeightB             (offset-from-sensor-B in xyz, weightB in w)
//   +32 Vector3Plus mInitialPositionAndDetachThreshold (rest position in xyz)
//   +48 f32         mfWeightA                          (scalar weightA; *(spec+48))
//   +52 f32         mfWeightB                          (scalar weightB; *(spec+52))
//   +56 f32         mfDetachThresholdSquared
//   +60 s16         miDeformationSensorA               (*(spec+60); asserted in [0,20))
//   +62 s16         miDeformationSensorB               (*(spec+62); asserted in [0,20))
//   +64 s8          miJointIndex
//   +65 bool        mbSkinnedPoint
//
// Only the members/accessors the current TU needs are bodied; the rest are declared so
// callers compile (COMPILE-ONLY gate — callee bodies not required). GROW this header as
// further TagPointSpec TUs are reconstructed.

namespace BrnPhysics
{
namespace Deformation
{
    struct TagPointSpec
    {
    private:
        Vector3Plus mOffsetFromAAndWeightA;              // +0
        Vector3Plus mOffsetFromBAndWeightB;              // +16
        Vector3Plus mInitialPositionAndDetachThreshold;  // +32
        f32         mfWeightA;                            // +48
        f32         mfWeightB;                            // +52
        f32         mfDetachThresholdSquared;            // +56
        s16         miDeformationSensorA;                 // +60
        s16         miDeformationSensorB;                 // +62
        s8          miJointIndex;                         // +64
        bool        mbSkinnedPoint;                       // +65

    public:
        // ---- accessors used by TagPoint::Construct (bodied) -----------------------
        s16 GetDeformationSensorA() const { return miDeformationSensorA; }
        s16 GetDeformationSensorB() const { return miDeformationSensorB; }

        const Vector3& GetOffsetFromDeformationSensorA() const
        {
            return mOffsetFromAAndWeightA.GetVector3();
        }
        const Vector3& GetOffsetFromDeformationSensorB() const
        {
            return mOffsetFromBAndWeightB.GetVector3();
        }
        const Vector3& GetInitialPosition() const
        {
            return mInitialPositionAndDetachThreshold.GetVector3();
        }

        s8  GetJointIndex() const { return miJointIndex; }   // (walls leg 4: spec +64)
        VecFloat GetWeightAVec() const { return mOffsetFromAAndWeightA.GetPlus(); }
        VecFloat GetWeightBVec() const { return mOffsetFromBAndWeightB.GetPlus(); }
        f32 GetWeightA() const { return mfWeightA; }
        f32 GetWeightB() const { return mfWeightB; }

        // The whole packed Vector3Plus (xyz offset + w weight) for each bone — the form
        // the SIMD blend actually consumes (it adds the xyz and splats the w weight).
        // DWARF h:122 / h:125: the weights as vectors, the plus lanes of the two offsets.
        VecFloat GetWeightAVec() const { return mOffsetFromAAndWeightA.GetPlus(); }
        VecFloat GetWeightBVec() const { return mOffsetFromBAndWeightB.GetPlus(); }

        const Vector3Plus& GetOffsetAndWeightA() const { return mOffsetFromAAndWeightA; }
        const Vector3Plus& GetOffsetAndWeightB() const { return mOffsetFromBAndWeightB; }
        const Vector3Plus& GetInitialPositionAndDetachThreshold() const
        {
            return mInitialPositionAndDetachThreshold;
        }

        // ⭐ HEADER-INLINE (2026-08-14, walls wave): no X360/PS3 export symbol exists for it (the
        // console kept it inline), and UpdateSkinningOffsets' reference was unresolved in the
        // walls-wave trial link. It is the mbSkinnedPoint read.
        bool IsSkinned() const { return mbSkinnedPoint; }

        // ---- remaining authored API (declared only; bodies elsewhere) -------------
        void Construct(s32, f32, Vector3, s32, f32, Vector3, Vector3, f32, bool);
        // DWARF h:80, header-inline: ARTIST keeps no out-of-line copy (the universe has no function of the name);
        // StreamedDeformationSpec::TransformToNewCOMSpace 0x825E3148 inlines it and the PS3 line table places the body at
        // BrnTagPointSpec.h:220 (a lane insert of the xyz into the packed vector, the w detach threshold kept).
        void SetInitialPosition(const Vector3& lvPosition) { mInitialPositionAndDetachThreshold.SetVector3(lvPosition); }
        void FixUp(void* lpBaseAddress);
        void FixDown(void* lpBaseAdress);
        void SetOffsetFromA(const Vector3&);
        void SetOffsetFromB(const Vector3&);
        void SetWeightA(f32);
        void SetWeightB(f32);
        void SetDetachThreshold(f32);
        s32  GetIKPartJointIndex() const;

        // ⭐ HEADER-INLINE (2026-08-14, deformation-mount wave): no X360/PS3 export symbol exists
        // (console-inline); IKBodyPart::DetachablePart @0x825C13F8 reads it as `*(spec+56)` ==
        // mfDetachThresholdSquared, via TagPoint::GetDetachThresholdSquared's forward.
        f32  GetDetachThresholdSquared() const { return mfDetachThresholdSquared; }
    };

    // ARTIST ResetDeformation at 0x8263A06C advances the TagPointSpec table by 80.
    CGS_STATIC_ASSERT((sizeof(TagPointSpec) == 0x50), "TagPointSpec stride");
}
}
