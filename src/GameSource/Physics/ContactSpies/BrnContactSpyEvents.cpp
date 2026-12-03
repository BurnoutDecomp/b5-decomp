#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"  // CgsSceneManager::SceneManagerIO::PotentialContact (committed source record)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"     // CgsPhysics::PhysicsSimulationIO::OutContactSpy
#include "GameShared/GameClasses/Core/CgsAssert.h"                            // CgsDev::Assert Begin/Fire/End triad
#define CGS_ARTIST_BRNCONTACTSPYEVENTS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\contactspies\\BrnContactSpyEvents.h"
// BrnPhysics::ContactSpy::BaseContact::Construct  @ X360 0x8259F6F8
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX and DWARF BrnContactSpyEvents.h:68. Stamps a
// resolved BaseContact from (a) the spy's five accumulated stress/geometry rows and (b) the
// scene-manager potential contact that produced it: the entity words are the volume
// instance ids' embedded EntityIds (VolumeInstanceId::GetEntityId), the tag is the potential
// contact's material / group halves when the contact is with the world (owner 0 in
// mEntityIdB) and the invalid tag otherwise. ARTIST's asserts name the header (lines 239 /
// 240), so the body is header-inline (DWARF declares it in the struct); this copy is the out-of-line instance.
namespace BrnPhysics
{
namespace ContactSpy
{
    void BaseContact::Construct(
        const CgsPhysics::PhysicsSimulationIO::OutContactSpy* lpInSpy,
        const CgsSceneManager::SceneManagerIO::PotentialContact* lpInPotentialContact)
    {
        CGS_ASSERT_AT(lpInSpy != 0, "lpInSpy != NULL", CGS_ARTIST_BRNCONTACTSPYEVENTS_H_FILE, 239);
        CGS_ASSERT_AT(lpInPotentialContact != 0, "lpInPotentialContact != NULL", CGS_ARTIST_BRNCONTACTSPYEVENTS_H_FILE, 240);

        mEntityIdA = lpInPotentialContact->muVolumeInstanceIdA.GetEntityId();
        mEntityIdB = lpInPotentialContact->muVolumeInstanceIdB.GetEntityId();
        mFrictionStress = lpInSpy->mFrictionStress;
        mNormalStress   = lpInSpy->mNormalStress;
        mNormal         = lpInSpy->mNormal;
        mPointOnA       = lpInSpy->mPointOnA;
        mPointOnB       = lpInSpy->mPointOnB;

        if (IsContactWithWorld())
        {
            mCollisionTagB.Construct(lpInPotentialContact->GetMaterialTagB(),
                                     lpInPotentialContact->GetGroupTagB());
        }
        else
        {
            mCollisionTagB.Construct();
        }
    }
}
}
