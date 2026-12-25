// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPotentialContactAverager.cpp
//
// Wave T3 round 2, owner B -- the per-frame potential-contact accumulator that sits between
// DoCrashPrediction and every Handle*PotentialContact handler.
//
//   PotentialContactAverager::FindSlotForContact       @0x825B4FD0 ( 50)
//   PotentialContactAverager::AddContactPair           @0x825C3218 (108)
//   PotentialContactAverager::GetAveragedContactPoint  @0x825C34D0 (135)
//
// Console home is BrnVehicleManager.cpp (its asserts cite :422/:493/:494/:503); homed in its own
// TU here so the crash-prediction slice can include the type without dragging that file in.
// The DecFIGS DWARF only forward-declares the type, so the header's layout is asm-recovered --
// see the header banner.
//
// FindSlotForContact was an .ida-exports HOLE; dumped headless from a COPY of the ARTIST .i64
// for this round (scratchpad .../wave3r2/B/findslot.txt).
// =================================================================================================

#include "GameSource/Physics/VehicleManager/BrnPotentialContactAverager.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (the streamed asserts)
#include "rw/math/vpu/vector3_operation.h"   // GetVector3_YAxis

#include <cmath>   // sqrtf (the vrsqrtefp + 2 Newton steps the console inlines)
#define CGS_ARTIST_BRNPOTENTIALCONTACTAVERAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"
namespace BrnPhysics
{
namespace Vehicle
{
    // ---------------------------------------------------------------------------------------
    // FindSlotForContact  @0x825B4FD0
    //
    // The console compares only the two VolumeInstanceIds' embedded ENTITY words (the HIGH
    // dword: `ld r10,-8(r11) ; srdi r10,r10,32 ; clrlwi`), never the volume index -- so every
    // volume overlap between the same two entities folds into one slot. Both orders match; the
    // swapped order sets the out flag so AddContactPair can mirror the incoming contact.
    // ---------------------------------------------------------------------------------------
    s32 PotentialContactAverager::FindSlotForContact(
        CgsSceneManager::SceneManagerIO::PotentialContact lContact,
        bool* lpbOutSwapped) const
    {
        for (u32 luSlotIndex = 0; luSlotIndex < muContactPairCount; ++luSlotIndex)   // DWARF BrnVehicleManager.cpp:453
        {
            const CgsSceneManager::SceneManagerIO::PotentialContact* lpContactPair = &maContactPairs[luSlotIndex];   // :454

            if (lpContactPair->muVolumeInstanceIdA.GetEntityId() == lContact.muVolumeInstanceIdA.GetEntityId() &&
                lpContactPair->muVolumeInstanceIdB.GetEntityId() == lContact.muVolumeInstanceIdB.GetEntityId())
            {
                *lpbOutSwapped = false;
                return static_cast<s32>(luSlotIndex);
            }
            if (lpContactPair->muVolumeInstanceIdA.GetEntityId() == lContact.muVolumeInstanceIdB.GetEntityId() &&
                lpContactPair->muVolumeInstanceIdB.GetEntityId() == lContact.muVolumeInstanceIdA.GetEntityId())
            {
                *lpbOutSwapped = true;
                return static_cast<s32>(luSlotIndex);
            }
        }
        return -1;
    }

    // ---------------------------------------------------------------------------------------
    // AddContactPair  @0x825C3218
    //
    // New pair -> claim slot muContactPairCount (80-byte copy, weight 1.0) unless all 20 are
    // taken (the ONLY false return). Existing pair -> accumulate points and normal, MIRRORED
    // when the stored slot holds the pair the other way round (0x825C32BC..0x825C32D8: the
    // incoming mPointOnA lands on the slot's mPointOnB and the normal is sign-flipped), then
    // weight += 1.0.
    // ---------------------------------------------------------------------------------------
    bool PotentialContactAverager::AddContactPair(
        CgsSceneManager::SceneManagerIO::PotentialContact lPotentialContact)
    {
        s32 liSlotIndex;      // :404
        bool lbNeedToSwap;    // :405

        liSlotIndex = FindSlotForContact(lPotentialContact, &lbNeedToSwap);
        if (liSlotIndex != -1)
        {
            if (lbNeedToSwap)
            {
                lPotentialContact.SwapEntityOrder();
            }

            maContactPairs[liSlotIndex].mPointOnA += lPotentialContact.mPointOnA;
            maContactPairs[liSlotIndex].mPointOnB += lPotentialContact.mPointOnB;
            maContactPairs[liSlotIndex].mNormal += lPotentialContact.mNormal;

            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(maContactPairs[liSlotIndex].mNormal),
                                 "Invalid contact added to averager: " << maContactPairs[liSlotIndex].mNormal,
                                 CGS_ARTIST_BRNPOTENTIALCONTACTAVERAGER_FILE, 422);

            mafContactPairsCounts[liSlotIndex] += 1.0f;
            return true;
        }
        else if (muContactPairCount < KU_MAX_CONTACT_PAIRS)
        {
            maContactPairs[muContactPairCount] = lPotentialContact;
            mafContactPairsCounts[muContactPairCount] = 1.0f;
            ++muContactPairCount;
            return true;
        }

        return false;
    }

    // ---------------------------------------------------------------------------------------
    // GetAveragedContactPoint  @0x825C34D0
    //
    // f30 = 1 / weight (`fdivs f30, 1.0, mafContactPairsCounts[i]` @0x825C35A0), the slot is
    // copied out whole (the ten `ld`/`std` pairs == 80 bytes), then: normal *= f30 and is
    // renormalised, the unit test fires BrnVehicleManager.cpp:503 and -- if it STILL fails --
    // the normal is replaced by unk_82181510 == {0,1,0,0}; finally both contact points are
    // scaled by f30.
    // ---------------------------------------------------------------------------------------
    void PotentialContactAverager::GetAveragedContactPoint(
        u32 luIndex,
        CgsSceneManager::SceneManagerIO::PotentialContact& lAveragedContact) const
    {
        CGS_ASSERT_AT(luIndex < muContactPairCount, "luIndex < muContactPairCount", CGS_ARTIST_BRNPOTENTIALCONTACTAVERAGER_FILE, 493);
        CGS_ASSERT_AT(!rw::math::fpu::IsZero(mafContactPairsCounts[luIndex]),
                      "!RwMathFPU::IsZero(mafContactPairsCounts[luIndex])", CGS_ARTIST_BRNPOTENTIALCONTACTAVERAGER_FILE, 494);

        f32 lfScale = 1.0f / mafContactPairsCounts[luIndex];   // :495

        lAveragedContact = maContactPairs[luIndex];

        lAveragedContact.mNormal *= lfScale;
        lAveragedContact.mNormal = rw::math::vpu::Normalize(lAveragedContact.mNormal);

        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsSimilar(rw::math::vpu::Magnitude(lAveragedContact.mNormal), rw::math::vpu::GetVecFloat_One(), 0.01f),   // 0x82002138
                             "Bad normal in GetAveragedContactPoint: " << lAveragedContact.mNormal,
                             CGS_ARTIST_BRNPOTENTIALCONTACTAVERAGER_FILE, 503);
        if (!rw::math::vpu::IsSimilar(rw::math::vpu::Magnitude(lAveragedContact.mNormal), rw::math::vpu::GetVecFloat_One(), 0.01f))
        {
            lAveragedContact.mNormal = rw::math::vpu::GetVector3_YAxis();
        }

        lAveragedContact.mPointOnA *= lfScale;
        lAveragedContact.mPointOnB *= lfScale;
    }
}
}
