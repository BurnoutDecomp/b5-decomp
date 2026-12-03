#include "GameSource/Physics/ContactSpies/BrnContactSpyQueue.h"      // ContactSpyQueue<T,N> (SortAndCreateRunList decl)
#include "GameSource/Physics/ContactSpies/BrnContactSpyRunList.h"    // ContactSpyRunData(+Construct), ContactSpyRunList<N>
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"           // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include <algorithm>   // std::sort (models the X360 std::_Sort<TrafficContact*,int> introsort call)
#define CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/ContactSpies/BrnContactSpyQueue.cpp"
// BrnPhysics::ContactSpy::ContactSpyQueue<TrafficContact, 400>::SortAndCreateRunList<64>
//   @ X360 0x825AF3E8   (home: GameSource/Physics/ContactSpies/BrnContactSpyQueue.cpp, DWARF-attested
//    assert paths d:\...\Physics/ContactSpies/BrnContactSpyQueue.cpp:110/180/240).
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. The generic member-template body is
// emitted out-of-line here (it needs the ContactSpyRunList/ContactSpyRunData + debug-log trees that
// the queue header deliberately does not pull in) and the <TrafficContact,400>::<64> specialisation
// is explicitly instantiated at the bottom -- mirroring the committed
// ContactSpyQueue_PropContact_100_SortAndCreateRunList_100.cpp /
// ContactSpyQueue_PhysicalCarPartContact_150_SortAndCreateRunList_50.cpp /
// ContactSpyQueue_RaceCarContact_300_GetBaseContact.cpp / EventQueue_* / BaseEventQueue_* sibling
// pattern in this directory. Called by BrnPhysics::PhysicsModule::ProcessContactSpies
// (BrnPhysicsModuleBridgeFunctions.cpp).
//
// Behaviour (X360 asm):
//   * assert lpOutRunList != NULL (:110); no-op when the queue is empty (GetLength() == 0);
//   * std::sort the live [maEvents, maEvents+GetLength()) contacts (non-predicated _Sort; the order
//     key is the colliding entity id -- proven by the consecutive-run grouping below, and the class's
//     own SortCompareContacts sibling predicate. Modelled here with that attested key);
//   * Clear() the output run list, then walk the sorted contacts collapsing each maximal run of equal
//     mEntityIdA into ONE ContactSpyRunData: mTotalFrictionStress = sum of the run's mFrictionStress,
//     mAverageStress = run-mean of mNormalStress, mAverageContactPoint = run-mean of mPointOnA;
//   * FAITHFUL QUIRK (X360-exact): on every run boundary the accumulators are reset to ZERO and the
//     boundary contact that STARTS the next run does NOT have its stresses added -- only its entity id
//     and start index seed the new run (asm 0x825AF720-38: vspltisw v0,0 then vmr v12{5,6,7},v0 with
//     no re-accumulate). So each run after the first omits its first element's stress contribution.
//     The very first run is seeded from GetBaseContact(0) before the loop, so it is complete;
//   * per run, if appending would fill the list (GetLength()+1 >= GetMaxLength()) it logs a
//     "queue overflow" warning through gpDebugPrint (gated by gxMessageFilterFlags & 1) but appends
//     anyway (AddEvent is unconditional); the in-loop emit additionally asserts liRunLength > 0 (:180)
//     and its warning names the tuning header, the trailing emit does neither;
//   * assert lpOutRunList->GetLength() == GetNumUniqueEntities() (:240).
//
// The 96-byte contact stride (asm `slwi r10,r11,1; add r11,r11,r10; slwi r11,r11,5` == len*3*32, and
// `addi r26,r26,0x60`) matches sizeof(TrafficContact) == 96 (BrnContactSpyEvents.h); the 80-byte
// run-data stride is committed in BrnContactSpyRunList.h.

namespace BrnPhysics
{
namespace ContactSpy
{
namespace
{
    // De-optimisation of the VMX vaddfp128 (full 16-byte / 4-lane add). The X360 accumulates the
    // whole register including the unused w lane, so all four lanes are summed here for byte-fidelity.
    inline void AccumulateVec4(Vector3& lrAccum, const Vector3& lrValue)
    {
        lrAccum.mV.x += lrValue.mV.x;
        lrAccum.mV.y += lrValue.mV.y;
        lrAccum.mV.z += lrValue.mV.z;
        lrAccum.mV.w += lrValue.mV.w;
    }

    // De-optimisation of the VMX vmulfp128 by the broadcast reciprocal (the asm computes 1/liRunLength
    // via vrefp + two Newton-Raphson refinement steps -> full float precision; expressed here as the
    // equivalent IEEE divide). Full 4-lane multiply, matching the register op.
    inline Vector3 ScaleVec4(const Vector3& lrValue, f32 lfScale)
    {
        Vector3 lResult;
        lResult.mV.x = lrValue.mV.x * lfScale;
        lResult.mV.y = lrValue.mV.y * lfScale;
        lResult.mV.z = lrValue.mV.z * lfScale;
        lResult.mV.w = lrValue.mV.w * lfScale;
        return lResult;
    }

    // The X360 sort key: contacts ordered by colliding entity id so equal-entity contacts land in
    // consecutive runs (the grouping loop then compares adjacent mEntityIdA). The comparison reads
    // the raw 32-bit id word (`cmplw`, unsigned). Mirrors the class's SortCompareContacts predicate.
    template <typename TContact>
    bool ContactLessByEntityId(const TContact& lrLhs, const TContact& lrRhs)
    {
        return static_cast<u32>(lrLhs.mEntityIdA) < static_cast<u32>(lrRhs.mEntityIdA);
    }

    template <typename T, s32 N, s32 OutMaxLength>
    void EmitContactSpyRun(ContactSpyQueue<T, N>* lpQueue,
                           ContactSpyRunList<OutMaxLength>* lpOutRunList,
                           const CgsSceneManager::EntityId& lrCurrentEntityId,
                           const Vector3& lrTotalFrictionStress,
                           const Vector3& lrTotalNormalStress,
                           const Vector3& lrTotalContactPoint,
                           s32 liRunStartIndex,
                           s32 liRunLength,
                           const char* lpcWarnSuffix)
    {
        if (lpOutRunList->GetLength() + 1 >= lpOutRunList->GetMaxLength())
        {
            const char* lpcTypeName = lpQueue->DebugGetEntityTypeName();
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                if (lpcTypeName == 0)
                {
                    lpcTypeName = "<NULLSTRING>";
                }
                *CgsDev::Log::gpDebugPrint << "WARNING: queue overflow in " << lpcTypeName << lpcWarnSuffix;
            }
        }

        const f32 lfInvRunLength = 1.0f / static_cast<f32>(liRunLength);
        Vector3 lAverageStress       = ScaleVec4(lrTotalNormalStress, lfInvRunLength);
        Vector3 lAverageContactPoint = ScaleVec4(lrTotalContactPoint, lfInvRunLength);

        ContactSpyRunData lRunData;
        ContactSpyRunData::Construct(&lRunData,
                                     lrCurrentEntityId,
                                     lrTotalFrictionStress,
                                     lAverageStress,
                                     lAverageContactPoint,
                                     liRunStartIndex,
                                     liRunLength);
        lpOutRunList->AddEvent(lRunData);
    }

}

template <typename T, s32 N>
template <s32 OutMaxLength>
void ContactSpyQueue<T, N>::SortAndCreateRunList(ContactSpyRunList<OutMaxLength>* lpOutRunList)
{
    CGS_ASSERT_AT(lpOutRunList != 0, "lpOutRunList != NULL", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 110);   // BrnContactSpyQueue.cpp:110

    if (this->GetLength() == 0)
    {
        return;
    }

    // Sort the live contacts by colliding entity id (X360 std::_Sort over [begin, end)).
    T* lpBegin = this->maEvents;
    T* lpEnd   = this->maEvents + this->GetLength();
    std::sort(lpBegin, lpEnd, ContactLessByEntityId<T>);

    lpOutRunList->Clear();   // miLength = 0

    // Running per-run accumulators (VMX registers v127/v126/v125 in the asm).
    Vector3 lTotalFrictionStress;
    Vector3 lTotalNormalStress;
    Vector3 lTotalContactPoint;
    lTotalFrictionStress.SetZero();
    lTotalNormalStress.SetZero();
    lTotalContactPoint.SetZero();

    // Seed the first run from contact 0 (this run is complete -- its first element IS accumulated).
    const BaseContact* lpFirst = this->GetBaseContact(0);
    CgsSceneManager::EntityId lCurrentEntityId  = lpFirst->mEntityIdA;
    AccumulateVec4(lTotalFrictionStress, lpFirst->mFrictionStress);
    AccumulateVec4(lTotalNormalStress,   lpFirst->mNormalStress);
    AccumulateVec4(lTotalContactPoint,   lpFirst->mPointOnA);

    s32 liRunStartIndex = 0;
    s32 liRunLength     = 1;

    // Appends one accumulated run at each of the same two X360 emit sites.

    // Single-contact queues skip the loop and emit their one run directly (X360 `goto LABEL_29`),
    // bypassing the post-loop liRunLength > 0 guard.
    bool lbEmitFinalRun = true;

    if (this->GetLength() > 1)
    {
        s32 liIndex = 1;
        do
        {
            const BaseContact* lpContact = this->GetBaseContact(liIndex);
            if (static_cast<u32>(lpContact->mEntityIdA) == static_cast<u32>(lCurrentEntityId))
            {
                ++liRunLength;
                AccumulateVec4(lTotalNormalStress,   lpContact->mNormalStress);
                AccumulateVec4(lTotalContactPoint,   lpContact->mPointOnA);
                AccumulateVec4(lTotalFrictionStress, lpContact->mFrictionStress);
            }
            else
            {
                // Close the current run.
                EmitContactSpyRun(this, lpOutRunList, lCurrentEntityId,
                                    lTotalFrictionStress, lTotalNormalStress, lTotalContactPoint,
                                    liRunStartIndex, liRunLength, " entity contact spy run list - increase the constants in BrnContactSpyInterface.h\n");
                CGS_ASSERT_AT(liRunLength > 0, "liRunLength > 0", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 180);   // BrnContactSpyQueue.cpp:180

                // Start the next run at this boundary contact. FAITHFUL QUIRK: the accumulators are
                // reset to ZERO and this contact's stresses are NOT added (only its id + start index).
                lCurrentEntityId = lpContact->mEntityIdA;
                liRunStartIndex  = liIndex;
                liRunLength      = 1;
                lTotalFrictionStress.SetZero();
                lTotalNormalStress.SetZero();
                lTotalContactPoint.SetZero();
            }
            ++liIndex;
        }
        while (liIndex < this->GetLength());

        lbEmitFinalRun = (liRunLength > 0);
    }

    if (lbEmitFinalRun)
    {
        EmitContactSpyRun(this, lpOutRunList, lCurrentEntityId,
                                    lTotalFrictionStress, lTotalNormalStress, lTotalContactPoint,
                                    liRunStartIndex, liRunLength, " entity contact spy run list");
    }

    CGS_ASSERT_AT(lpOutRunList->GetLength() == this->GetNumUniqueEntities(),
               "lpOutRunList->GetLength() == liNumUniqueEntities", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 240);   // BrnContactSpyQueue.cpp:240
}

// Explicit instantiation -- the traffic-vehicle contact pass:
// ContactSpyQueue<TrafficContact,400>::SortAndCreateRunList<64>(ContactSpyRunList<64>*).
template void
ContactSpyQueue<TrafficContact, 400>::SortAndCreateRunList<64>(ContactSpyRunList<64>*);

}
}
