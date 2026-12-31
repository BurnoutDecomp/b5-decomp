// BrnReplays::EffectsSerialiserStaticLayout -- the structured view of the effects replay
// serialiser's per-frame static buffer (4784 bytes, 0x12B0). Reconstructed from BURNOUT_X360_ARTIST.XEX; no DWARF
// for this class.
//
//   Clear            @ 0x82278738
//   GetBoostData     @ 0x82278918
//   GetBoostLocators @ 0x822789D0
//   WriteBoostData   @ 0x82278868
//   SetBoostLocators @ 0x82278B08
//   UpdateCarContact @ 0x822785F0
//   SetGlassEventData@ 0x8227ED88
//   GetCarContact    @ 0x8227EEE0
//   GetGlassEventData@ 0x82287A48
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayEffectsSerialiser.h"
#include "GameSource/Replays/Serialisers/BrnReplayEffectsSerialiser.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"

#include <cstring>

namespace BrnReplays
{
    // @ 0x82278738 -- reset the whole static layout to cleared state, in ARTIST's store order.
    void EffectsSerialiserStaticLayout::Clear()
    {
        mGameMode = -1;
        mbEventIntroActive = false;
        mbInJunkyardCamera = false;
        mbWasInJunkyard = false;
        mbShowtimeBouncePending = false;
        mShowtimeBouncePosition.SetZero();
        mShowtimeBounceAngle.SetZero();

        std::memset(maBoostActive, 0, sizeof(maBoostActive));
        std::memset(maBoostType, -1, sizeof(maBoostType));
        std::memset(maBoostValue, 0, sizeof(maBoostValue));
        std::memset(maBoostLocatorCounts, 0, sizeof(maBoostLocatorCounts));
        std::memset(maBoostLocators, 0, sizeof(maBoostLocators));

        mNumGlassEvents = 0;
        std::memset(maGlassEventIds, 0, sizeof(maGlassEventIds));
        std::memset(maGlassEventData, 0, sizeof(maGlassEventData));
        std::memset(maGlassEventVectors, 0, sizeof(maGlassEventVectors));
        std::memset(maGlassEventTransforms, 0, sizeof(maGlassEventTransforms));

        mNumCarContacts = 0;
        std::memset(maContactEntityA, 0, sizeof(maContactEntityA));
        std::memset(maContactEntityB, 0, sizeof(maContactEntityB));
        std::memset(maContactTagB, 0, sizeof(maContactTagB));
        std::memset(maContactNormals, 0, sizeof(maContactNormals));
        std::memset(maContactPoints, 0, sizeof(maContactPoints));
    }

    // @ 0x8227ED88 -- append one recorded glass-smash event; the buffer holds eight and drops the rest. The pane's normal
    // travels in the fourth lanes of the first three corners (0x8227EE70 / 0x8227EE94 / 0x8227EEB8).
    void EffectsSerialiserStaticLayout::SetGlassEventData(CgsSceneManager::EntityId lVehicleEntityId, const Matrix44Affine& lTransform,
                                                          rw::math::vpu::Vector3::InParam lCorner0,
                                                          rw::math::vpu::Vector3::InParam lCorner1,
                                                          rw::math::vpu::Vector3::InParam lCorner2,
                                                          rw::math::vpu::Vector3::InParam lCorner3,
                                                          rw::math::vpu::Vector3::InParam lNormal,
                                                          rw::math::vpu::Vector3::InParam lLinearVelocity)
    {
        if (mNumGlassEvents == 8)
        {
            return;
        }

        maGlassEventIds[mNumGlassEvents] = lVehicleEntityId;
        maGlassEventTransforms[mNumGlassEvents] = lTransform;
        maGlassEventData[mNumGlassEvents][0].SetVector3(lCorner0);
        maGlassEventData[mNumGlassEvents][1].SetVector3(lCorner1);
        maGlassEventData[mNumGlassEvents][2].SetVector3(lCorner2);
        maGlassEventData[mNumGlassEvents][3].SetVector3(lCorner3);
        maGlassEventData[mNumGlassEvents][0].SetPlus(lNormal.GetX());
        maGlassEventData[mNumGlassEvents][1].SetPlus(lNormal.GetY());
        maGlassEventData[mNumGlassEvents][2].SetPlus(lNormal.GetZ());
        maGlassEventVectors[mNumGlassEvents] = lLinearVelocity;
        ++mNumGlassEvents;
    }

}

#undef CGS_ARTIST_FILE
