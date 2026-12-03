#include "GameSource/Physics/ContactSpies/BrnContactSpyQueue.h"   // BrnPhysics::ContactSpy::ContactSpyQueue<T,N> (generic body inline)
#include "GameSource/Physics/ContactSpies/BrnContactSpyRunList.h" // ContactSpyRunData, ContactSpyRunList<N>::AddEvent
#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"      // StrStreamBase::operator<<(const char*)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"        // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags

#include <algorithm>   // std::sort (ARTIST's std::_Sort<T*,int> family)

// ARTIST's assert strings name this file through the unity directory (0x8208D180).
#define CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/ContactSpies/BrnContactSpyQueue.cpp"

// BrnPhysics::ContactSpy::ContactSpyQueue<T,N>::SortAndCreateRunList<OutMaxLength>
//   @ X360 0x825AEED8 (RaceCarContact,300 / <8>), 0x825AF3E8 (TrafficContact,400 / <64>),
//     0x825AF8F8 (PhysicalCarPartContact,150 / <50>), 0x825AFDF8 (PropContact,100 / <100>).
// DWARF BrnContactSpyQueue.h:77 declares it, BrnContactSpyQueue.cpp defines it (locals lTotalFrictionStress
// :123, lAverageStress :124, lAverageContactPoint :125, lCurrentEntityId :127, liStartIndex :128,
// liRunLength :129, lpContact :130, liI :132, liNumUniqueEntities :238; the two overflow warnings'
// lpacEntityTypeName :175 / :214). One template, instantiated for the four contact kinds below.
//
// Behaviour (X360 asm): sort the live contacts with std::sort (the contacts' own operator<, BaseContact h:73,
// compares mEntityIdA), clear the output list, then walk the sorted contacts collapsing each maximal run of
// equal mEntityIdA into one ContactSpyRunData appended through ContactSpyRunList::AddEvent. The three running
// sums (friction stress, normal stress, contact point on A) are Vector3 locals; the run's averages divide the
// normal stress and the point by the run length (rw::math::vpu::operator/(Vector3, float)).
//   * FAITHFUL QUIRK (X360-exact): on every run boundary the sums are reset to zero and the boundary
//     contact that STARTS the next run does NOT have its stresses added (asm 0x825AF210-28); only the first
//     run is seeded from contact 0 before the loop.
//   * each emit warns "WARNING: queue overflow in <type>..." through gpDebugPrint when appending would fill
//     the list (GetLength() + 1 >= GetMaxLength()), but appends anyway; the in-loop emit asserts
//     liRunLength > 0 (:180), the trailing one is guarded by it.
namespace BrnPhysics
{
namespace ContactSpy
{

template <typename T, s32 N>
template <s32 OutMaxLength>
void ContactSpyQueue<T, N>::SortAndCreateRunList(ContactSpyRunList<OutMaxLength>* lpOutRunList)
{
    CGS_ASSERT_AT(lpOutRunList != 0, "lpOutRunList != NULL", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 110);   // :110

    if (GetLength() == 0)
    {
        return;
    }

    std::sort(&this->maEvents[0], &this->maEvents[GetLength()]);

    lpOutRunList->Clear();

    Vector3 lTotalFrictionStress(0.0f, 0.0f, 0.0f);    // :123
    Vector3 lAverageStress(0.0f, 0.0f, 0.0f);          // :124
    Vector3 lAverageContactPoint(0.0f, 0.0f, 0.0f);    // :125

    const BaseContact* lpContact = GetBaseContact(0);  // :130
    CgsSceneManager::EntityId lCurrentEntityId = lpContact->mEntityIdA;   // :127
    lTotalFrictionStress += lpContact->mFrictionStress;
    lAverageStress += lpContact->mNormalStress;
    lAverageContactPoint += lpContact->mPointOnA;
    s32 liStartIndex = 0;   // :128
    s32 liRunLength = 1;    // :129

    for (s32 liI = 1; liI < GetLength(); ++liI)   // :132
    {
        lpContact = GetBaseContact(liI);
        if (lpContact->mEntityIdA == lCurrentEntityId)
        {
            ++liRunLength;
            lTotalFrictionStress += lpContact->mFrictionStress;
            lAverageStress += lpContact->mNormalStress;
            lAverageContactPoint += lpContact->mPointOnA;
        }
        else
        {
            if (lpOutRunList->GetLength() + 1 >= lpOutRunList->GetMaxLength())
            {
                const char* lpacEntityTypeName = DebugGetEntityTypeName();   // :175
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    CgsDev::StrStreamBase& lrStream = *CgsDev::Log::gpDebugPrint;
                    lrStream << "WARNING: queue overflow in ";
                    lrStream << lpacEntityTypeName;
                    lrStream << " entity contact spy run list - increase the constants in BrnContactSpyInterface.h\n";
                }
            }
            CGS_ASSERT_AT(liRunLength > 0, "liRunLength > 0", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 180);   // :180
            lAverageStress = lAverageStress / static_cast<f32>(liRunLength);
            lAverageContactPoint = lAverageContactPoint / static_cast<f32>(liRunLength);
            lpOutRunList->AddEvent(lCurrentEntityId, lTotalFrictionStress, lAverageStress, lAverageContactPoint,
                                   liStartIndex, liRunLength);

            lCurrentEntityId = lpContact->mEntityIdA;
            liStartIndex = liI;
            liRunLength = 1;
            lTotalFrictionStress.SetZero();
            lAverageStress.SetZero();
            lAverageContactPoint.SetZero();
        }
    }

    if (liRunLength > 0)
    {
        if (lpOutRunList->GetLength() + 1 >= lpOutRunList->GetMaxLength())
        {
            const char* lpacEntityTypeName = DebugGetEntityTypeName();   // :214
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                CgsDev::StrStreamBase& lrStream = *CgsDev::Log::gpDebugPrint;
                lrStream << "WARNING: queue overflow in ";
                lrStream << lpacEntityTypeName;
                lrStream << " entity contact spy run list";
            }
        }
        lAverageStress = lAverageStress / static_cast<f32>(liRunLength);
        lAverageContactPoint = lAverageContactPoint / static_cast<f32>(liRunLength);
        lpOutRunList->AddEvent(lCurrentEntityId, lTotalFrictionStress, lAverageStress, lAverageContactPoint,
                               liStartIndex, liRunLength);
    }

    const s32 liNumUniqueEntities = GetNumUniqueEntities();   // :238
    CGS_ASSERT_AT(lpOutRunList->GetLength() == liNumUniqueEntities,
                  "lpOutRunList->GetLength() == liNumUniqueEntities", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 240);   // :240
}

// The four instantiations ContactSpyData::SortQueuesByEntityId (BrnContactSpyData.h) calls.
template void ContactSpyQueue<RaceCarContact, 300>::SortAndCreateRunList<8>(ContactSpyRunList<8>*);
template void ContactSpyQueue<TrafficContact, 400>::SortAndCreateRunList<64>(ContactSpyRunList<64>*);
template void ContactSpyQueue<PhysicalCarPartContact, 150>::SortAndCreateRunList<50>(ContactSpyRunList<50>*);
template void ContactSpyQueue<PropContact, 100>::SortAndCreateRunList<100>(ContactSpyRunList<100>*);

// ContactSpyQueue<T,N>::DebugGetEntityTypeName (DWARF BrnContactSpyQueue.h:105) @ X360 0x8259E1F0 (RaceCarContact,300),
// 0x8259E308 (TrafficContact,400), 0x8259E428 (PhysicalCarPartContact,150), 0x8259E540 (PropContact,100).
// Maps the queue's meEntityType tag to a human-readable string. The X360 switch tests the raw value as
// unsigned (cmplwi 7; cases 4 and 5 and everything above 7 fall to the default arm), the default arm's assert
// names this file at line 344 (0x8259E2D8 `li r5,0x158`, path 0x8208D180) and the function then returns 0.
template <typename T, s32 N>
const char* ContactSpyQueue<T, N>::DebugGetEntityTypeName()
{
    switch (static_cast<int>(meEntityType))
    {
        case 0: return "world";
        case 1: return "race car";
        case 2: return "traffic vehicle";
        case 3: return "prop";
        case 6: return "race car deformable part";
        case 7: return "traffic deformable part";
        default:
            CGS_FAIL_AT("Invalid entity type", CGS_ARTIST_BRNCONTACTSPYQUEUE_CPP_FILE, 344);   // :344
            return 0;
    }
}

template const char* ContactSpyQueue<RaceCarContact, 300>::DebugGetEntityTypeName();
template const char* ContactSpyQueue<TrafficContact, 400>::DebugGetEntityTypeName();
template const char* ContactSpyQueue<PhysicalCarPartContact, 150>::DebugGetEntityTypeName();
template const char* ContactSpyQueue<PropContact, 100>::DebugGetEntityTypeName();

// BrnPhysics::ContactSpy::ContactSpyQueue<PhysicalCarPartContact, 150>::GetNumUniqueEntities
//   @ X360 0x825A3F08
// Thin explicit instantiation -- the generic GetNumUniqueEntities body is inline in
// BrnContactSpyQueue.h. Counts distinct consecutive-run mEntityIdA values across the live
// contacts (private per DWARF BrnContactSpyQueue.h:176): walks GetLength() elements, reading
// each &maEvents[i] as a BaseContact* and its mEntityIdA.muValue @+0, tallying transitions.
// The 128-byte element stride (loop `slwi ...,7` == *128) matches sizeof(PhysicalCarPartContact)
// == 128 (committed in BrnContactSpyEvents.h). Called by the physical-car-part contact-spy
// SortAndCreateRunList pass.
template int32_t ContactSpyQueue<PhysicalCarPartContact, 150>::GetNumUniqueEntities();

}
}
