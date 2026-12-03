#include "GameSource/Physics/PhysicsUtilities/BrnPotentialContactOrderer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"               // rw::math::vpu::Dot / operator-
#include "SDKs/EATech/include/rw/math/vpu/detail/constants_operation_inline.h"   // rw::math::vpu::GetVecFloat_Zero (vspltisw 0)

// BrnPhysics::PotentialContactOrderer -- reconstructed from BURNOUT_X360_ARTIST.XEX.

// ARTIST bakes the HEADER path into this tripwire (PotentialContactOrderer.h:186): GetContact is header-inline.
#define CGS_ARTIST_POTENTIALCONTACTORDERER_H_FILE "..\\..\\..\\GameSource\\Physics/PhysicsUtilities/PotentialContactOrderer.h"
namespace BrnPhysics
{

// X360 0x825C0B30: ordered insert of one candidate contact into maContactEntries,
// keeping the array sorted by ascending mfImpactTime (earliest impact first). The
// array holds at most KI_MAX_CONTACTS(5) entries; miNumEntries is only bumped while
// below 5, and on overflow the last entry is dropped by the clamp on the shift's top.
// DWARF PotentialContactOrderer.h:95 / :101: one loop (liLoop) over the entries, a copy
// loop (liCopyLoop) nested in its hit arm, the append after the loop; only mpContact +
// mfImpactTime are written (mbValid is SortContacts').
void PotentialContactOrderer::AddContact(const PotentialContact* lpContact, f32 lfImpactTime)
{
    for (s32 liLoop = 0; liLoop < miNumEntries; ++liLoop)
    {
        if (lfImpactTime < maContactEntries[liLoop].mfImpactTime)
        {
            // The top of the shift is capped at KI_MAX_CONTACTS-1 (=4).
            s32 liTop = miNumEntries;
            if (liTop >= (KI_MAX_CONTACTS - 1))
                liTop = (KI_MAX_CONTACTS - 1);
            for (s32 liCopyLoop = liTop; liCopyLoop > liLoop; --liCopyLoop)
            {
                maContactEntries[liCopyLoop] = maContactEntries[liCopyLoop - 1];
            }

            maContactEntries[liLoop].mfImpactTime = lfImpactTime;
            maContactEntries[liLoop].mpContact    = lpContact;
            if (miNumEntries < KI_MAX_CONTACTS)
                ++miNumEntries;
            return;
        }
    }

    if (miNumEntries < KI_MAX_CONTACTS)
    {
        maContactEntries[miNumEntries].mpContact    = lpContact;
        maContactEntries[miNumEntries].mfImpactTime = lfImpactTime;
        ++miNumEntries;
    }
}

// X360 0x825B37B8 (asm symbol truncated to 'Ge'; DWARF PotentialContactOrderer.h:56
// gives the true shape GetContact(int32_t)->const PotentialContact*). Returns the
// liIndex-th VALID contact (mbValid set), skipping invalidated entries. If no such
// valid entry exists it fires the tripwire and returns null.
const PotentialContact* PotentialContactOrderer::GetContact(s32 liIndex)
{
    s32 liValid = 0;
    for (s32 liEntry = 0; liEntry < miNumEntries; ++liEntry)
    {
        if (maContactEntries[liEntry].mbValid)
        {
            if (liValid == liIndex)
                return maContactEntries[liEntry].mpContact;
            ++liValid;
        }
    }

    CGS_FAIL_AT("Couldn't find contact at specified index\n", CGS_ARTIST_POTENTIALCONTACTORDERER_H_FILE, 186);
    return 0;
}

// X360 0x825B36E8: prune the ordered contact list. Walking from the earliest impact
// outward, an entry is kept only if it is not "behind" any earlier kept entry --
// tested by dot(this.mPointOnB - prior.mPointOnB, prior.mNormal): a negative dot means
// the later contact point sits on the back side of an earlier contact's normal plane,
// so it is discarded (mbValid cleared). Returns the number of entries left valid.
// DWARF PotentialContactOrderer.h:133..:151: liLoop, liNumValidated, lPointOnWorld (loaded
// before the entry's valid flag is set), liTestLoop, lJoin.
s32 PotentialContactOrderer::SortContacts()
{
    s32 liNumValidated = miNumEntries;
    maContactEntries[0].mbValid = true;

    for (s32 liLoop = 1; liLoop < miNumEntries; ++liLoop)
    {
        const Vector3 lPointOnWorld = maContactEntries[liLoop].mpContact->mPointOnB;
        maContactEntries[liLoop].mbValid = true;

        for (s32 liTestLoop = 0; liTestLoop < liLoop; ++liTestLoop)
        {
            if (maContactEntries[liTestLoop].mbValid)
            {
                const Vector3 lJoin = lPointOnWorld - maContactEntries[liTestLoop].mpContact->mPointOnB;
                if (rw::math::vpu::GetVecFloat_Zero() > rw::math::vpu::Dot(lJoin, maContactEntries[liTestLoop].mpContact->mNormal))
                {
                    --liNumValidated;
                    maContactEntries[liLoop].mbValid = false;
                    break;
                }
            }
        }
    }

    return liNumValidated;
}

} // namespace BrnPhysics
