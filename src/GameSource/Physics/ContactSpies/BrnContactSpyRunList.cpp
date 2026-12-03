#include "GameSource/Physics/ContactSpies/BrnContactSpyRunList.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CgsDev::Assert Begin/Fire/End triad
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_BRNCONTACTSPYRUNLIST_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\contactspies\\BrnContactSpyRunList.h"
// BrnPhysics::ContactSpy::ContactSpyRunData::Construct  @ X360 0x8259BA80
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (store-for-store): DWARF BrnContactSpyRunList.h:71 void
// member that stamps a run-data record: entity id + the three accumulated stress/point vectors (by
// value, v1 / v2 / v3) + the [start,length) slice into the owning contact queue. Called by
// ContactSpyQueue<T,N>::SortAndCreateRunList (RaceCar/Traffic/PhysicalCarPart/Prop specialisations)
// through ContactSpyRunList<N>::AddEvent.
namespace BrnPhysics
{
namespace ContactSpy
{
    void ContactSpyRunData::Construct(CgsSceneManager::EntityId lEntityId,
                                      Vector3 lTotalFrictionStress,
                                      Vector3 lAverageStress,
                                      Vector3 lAverageContactPoint,
                                      s32 liStartIndex,
                                      s32 liRunLength)
    {
        CGS_ASSERT_AT(liStartIndex >= 0, "liStartIndex >= 0", CGS_ARTIST_BRNCONTACTSPYRUNLIST_H_FILE, 236);
        CGS_ASSERT_AT(liRunLength > 0, "liRunLength > 0", CGS_ARTIST_BRNCONTACTSPYRUNLIST_H_FILE, 237);

        mEntityId            = lEntityId;             // @0
        mTotalFrictionStress = lTotalFrictionStress;  // @0x10 (v1)
        mAverageStress       = lAverageStress;        // @0x20 (v2)
        mAverageContactPoint = lAverageContactPoint;  // @0x30 (v3)
        miStartIndex         = liStartIndex;          // @0x40
        miRunLength          = liRunLength;           // @0x44
    }
}
}
