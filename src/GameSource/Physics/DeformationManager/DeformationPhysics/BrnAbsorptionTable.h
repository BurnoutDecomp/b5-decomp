#pragma once

#include "BrnCommonTypes.h"   // VecFloat, Vector4
#include "types.hpp"          // s32, u8, f32
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnSharedDeformationEnums.h"   // ENextSensorDirection

// BrnPhysics::Deformation absorption-set enum + AbsorptionTable lookup curve.
//
// EAbsorptionSets (DWARF-authoritative) names the five deformation-absorption profiles a vehicle
// can be in (normal, AI-crashing, player-extreme-crash, shutdown, invincible). It is the type of
// ImpulseParams::meAbsorptionSet (BrnCollidableBody.h) and DeformableObject::meAbsorptionSet.
//
// AbsorptionTable is the static energy-absorption lookup curve that scales deformation impulses.
// DWARF (BrnAbsorptionTable.h:49) gives it three private static tables, saaAbsorptionSets
// (Vector4[5][10], the X360 &unk_82FB9780, stride 160 == 10*16 per set), saDirectionSpeedModifier
// (VecFloat[6], &unk_82FB9C50) and savfCompressionLimitFactor (VecFloat[5], &unk_82FB9560), and
// accessors defined in the header: ARTIST's asserts name this header and lines 56/57, 67/68 and
// 77/78, two past each accessor's declaration line (54 / 65 / 75).
// Each accessor returns ONE component of a table row broadcast across a VecFloat (the row is
// loaded whole with lvx128, then vspltw):
//   GetAbsorption          -> word0 (x) splatted
//   GetProportionToSpeed   -> word2 (z) splatted
//   GetSpeedForMaxAbsorbtion -> word1 (y) splatted, then multiplied lane-wise (vmulfp128) by the
//                              direction's saDirectionSpeedModifier row.
// X360 addrs: GetAbsorption 0x825C0E70, GetSpeedForMaxAbsorbtion 0x825C0F08,
//             GetProportionToSpeed 0x825C0FB8.
//   GetCompressionLimitFactor -> the set's savfCompressionLimitFactor row, inlined by ARTIST in
//                              DeformationSensor::RecievePassedOnImpulse 0x825E11F8 and ApplyLocalImpulse 0x825E1320.

namespace BrnPhysics
{
namespace Deformation
{
    // DWARF BrnAbsorptionTable.h:37. Selects which row of absorption tuning a deformation impulse
    // is scaled against.
    enum EAbsorptionSets
    {
        E_ABSORPTIONSET_NORMAL              = 0,
        E_ABSORPTIONSET_AI_CRASHING         = 1,
        E_ABSORPTIONSET_PLAYER_EXTREME_CRASH = 2,
        E_ABSORPTIONSET_SHUTDOWN            = 3,
        E_ABSORPTIONSET_INVINCIBLE          = 4,
        E_ABSORPTIONSETS_NUM                = 5
    };

    // Number of value steps per absorption set (DWARF BrnAbsorptionTable.h:31, `const uint32_t`; the
    // 0xAu bound the asm checks luValue against, and the 16*value stride within a 160-byte set row).
    const u32 KU_NUM_ABSORPTION_VALUES = 10;

    // The static energy-absorption lookup curve. All-static accessors (the X360 takes no `this`).
    struct AbsorptionTable
    {
    private:
        // DWARF BrnAbsorptionTable.h:88 / :89 / :90.
        static VecFloat savfCompressionLimitFactor[E_ABSORPTIONSETS_NUM];
        static Vector4 saaAbsorptionSets[E_ABSORPTIONSETS_NUM][KU_NUM_ABSORPTION_VALUES];
        static VecFloat saDirectionSpeedModifier[E_NSD_NUM];

    public:
        // DWARF BrnAbsorptionTable.h:54. table[leSet][luValue].x broadcast across a VecFloat.
        static VecFloat GetAbsorption(EAbsorptionSets leSet, u8 luValue)
        {
            CGS_ASSERT_AT(leSet < E_ABSORPTIONSETS_NUM, "leSet < E_ABSORPTIONSETS_NUM",
                          "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h", 56);
            CGS_ASSERT_AT(luValue < KU_NUM_ABSORPTION_VALUES, "luValue < KU_NUM_ABSORPTION_VALUES",
                          "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h", 57);
            return saaAbsorptionSets[leSet][luValue].GetX();
        }

        // DWARF BrnAbsorptionTable.h:65. (table[leSet][luValue].y broadcast) * saDirectionSpeedModifier[leDirection],
        // multiplied lane-by-lane (vmulfp128).
        static VecFloat GetSpeedForMaxAbsorbtion(EAbsorptionSets leSet, u8 luValue, ENextSensorDirection leDirection)
        {
            CGS_ASSERT_AT(leSet < E_ABSORPTIONSETS_NUM, "leSet < E_ABSORPTIONSETS_NUM",
                          "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h", 67);
            CGS_ASSERT_AT(luValue < KU_NUM_ABSORPTION_VALUES, "luValue < KU_NUM_ABSORPTION_VALUES",
                          "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h", 68);
            return saaAbsorptionSets[leSet][luValue].GetY() * saDirectionSpeedModifier[leDirection];
        }

        // DWARF BrnAbsorptionTable.h:75. table[leSet][luValue].z broadcast across a VecFloat.
        static VecFloat GetProportionToSpeed(EAbsorptionSets leSet, u8 luValue)
        {
            CGS_ASSERT_AT(leSet < E_ABSORPTIONSETS_NUM, "leSet < E_ABSORPTIONSETS_NUM",
                          "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h", 77);
            CGS_ASSERT_AT(luValue < KU_NUM_ABSORPTION_VALUES, "luValue < KU_NUM_ABSORPTION_VALUES",
                          "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.h", 78);
            return saaAbsorptionSets[leSet][luValue].GetZ();
        }

        // DWARF BrnAbsorptionTable.h:83.
        static VecFloat GetCompressionLimitFactor(EAbsorptionSets leSet)
        {
            return savfCompressionLimitFactor[leSet];
        }
    };
}
}
