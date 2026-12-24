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

    // @ 0x82278918 -- read a race car's boost data (index < 8).
    void EffectsSerialiserStaticLayout::GetBoostData(s32 liRaceCarIndex, u8& lruActive,
                                                     f32& lrfValue, s32& lriBoostType)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,   // signed range test (ARTIST 0x8227893C / WriteBoostData)
                   "Invalid Race Car Index in EffectsSerialiser (GetBoostData)", CGS_ARTIST_FILE, 485);

        lruActive    = maBoostActive[liRaceCarIndex];
        lriBoostType = maBoostType[liRaceCarIndex];
        lrfValue     = maBoostValue[liRaceCarIndex];

        CGS_ASSERT_AT(lriBoostType >= -1 && lriBoostType < 3,
                   "Invalid Boost Type in EffectsSerialiser (GetBoostData)", CGS_ARTIST_FILE, 492);
    }

    // @ 0x822789D0 -- read the recorded boost locators for a race car.
    void EffectsSerialiserStaticLayout::GetBoostLocators(s32 liRaceCarIndex, u8& lruCount, Matrix44Affine* lpLocators)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,
                   "Invalid Race Car Index in EffectsSerialiser (GetBoostLocators)", CGS_ARTIST_FILE, 503);

        lruCount = maBoostLocatorCounts[liRaceCarIndex];
        CGS_ASSERT_AT(lruCount < 16,
                   "Too many Boost Locators in EffectsSerialiser (GetBoostLocators)", CGS_ARTIST_FILE, 508);

        for (s32 liLocator = 0; liLocator < 4; ++liLocator)
        {
            lpLocators[liLocator] = maBoostLocators[liRaceCarIndex][liLocator];
        }
    }

    // @ 0x82278868 -- record a race car's boost data into the static buffer (index < 8).
    void EffectsSerialiserStaticLayout::WriteBoostData(s32 liRaceCarIndex, u8 lu8ActiveFlag,
                                                      f32 lfBoostValue, s32 liBoostType)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,   // signed range test (ARTIST 0x8227893C / WriteBoostData)
                   "Invalid Race Car Index in EffectsSerialiser (SetBoostData)", CGS_ARTIST_FILE, 469);
        CGS_ASSERT_AT(liBoostType >= -1 && liBoostType < 3,
                   "Invalid Boost Type in EffectsSerialiser (SetBoostData)", CGS_ARTIST_FILE, 470);

        maBoostActive[liRaceCarIndex] = lu8ActiveFlag;
        maBoostType[liRaceCarIndex] = liBoostType;
        maBoostValue[liRaceCarIndex] = lfBoostValue;
    }

    // @ 0x82278B08 -- record the boost locators for a race car.
    void EffectsSerialiserStaticLayout::SetBoostLocators(s32 liRaceCarIndex, u8 luActiveMask,
                                                         const Matrix44Affine* lpLocators)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,
                   "Invalid Race Car Index in EffectsSerialiser (SetBoostLocators)", CGS_ARTIST_FILE, 525);
        CGS_ASSERT_AT(luActiveMask < 16,
                   "Too many Boost Locators in EffectsSerialiser (SetBoostLocators)", CGS_ARTIST_FILE, 526);

        maBoostLocatorCounts[liRaceCarIndex] = luActiveMask;
        for (s32 liLocator = 0; liLocator < 4; ++liLocator)
        {
            maBoostLocators[liRaceCarIndex][liLocator] = lpLocators[liLocator];
        }
    }

    // @ 0x822785F0 -- replace the newest contact's point and mark that contact as one of car B: the flag travels in the
    // point's fourth lane (GetCarContact compares it with one).
    void EffectsSerialiserStaticLayout::UpdateCarContact(rw::math::vpu::Vector3::InParam lContactPoint)
    {
        CGS_ASSERT_AT(mNumCarContacts > 0,
                   "Trying to Update a non-existant RaceCar Contact in the EffectsSerialiser", CGS_ARTIST_FILE, 331);

        maContactPoints[mNumCarContacts - 1].SetVector3(lContactPoint);
        maContactPoints[mNumCarContacts - 1].SetPlus(rw::math::vpu::GetVecFloat_One());
    }

    // @ 0x8227ED88 -- append one recorded glass-smash event; the buffer holds eight and drops the rest. The pane's normal
    // travels in the fourth lanes of the first three corners (0x8227EE70 / 0x8227EE94 / 0x8227EEB8).
    void EffectsSerialiserStaticLayout::SetGlassEventData(u32 luVehicleEntityId, const Matrix44Affine& lTransform,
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

        maGlassEventIds[mNumGlassEvents] = luVehicleEntityId;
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

    // @ 0x8227EEE0 -- read a race-car contact record (index < contact count).
    void EffectsSerialiserStaticLayout::GetCarContact(s32 liContactIndex, bool* lpbActive,
                                                      u32* lpuField1, u32* lpuField2, u16* lpaField3,
                                                      Vector4* lpVecA, Vector4* lpVecB)
    {
        CGS_ASSERT_AT(liContactIndex < mNumCarContacts,
                   "Requested Contact Number is out of range", CGS_ARTIST_FILE, 284);

        *lpuField1 = maContactEntityA[liContactIndex];
        *lpuField2 = maContactEntityB[liContactIndex];

        // Two halfwords, group tag first (0x8227EF88..0x8227EF94).
        const u16* lpTag = reinterpret_cast<const u16*>(&maContactTagB[liContactIndex]);
        lpaField3[0] = lpTag[0];
        lpaField3[1] = lpTag[1];

        *lpVecA = maContactNormals[liContactIndex];
        lpVecB->SetVector(maContactPoints[liContactIndex].GetVector());
        *lpbActive = maContactPoints[liContactIndex].GetPlus() == rw::math::vpu::GetVecFloat_One();
    }

    // @ 0x82287A48 -- read a glass-smash event record (index < glass-event count).
    void EffectsSerialiserStaticLayout::GetGlassEventData(u8 luEventIndex, u32* lpuVehicleEntityId, Matrix44Affine* lpTransform,
                                                          rw::math::vpu::Vector3* lpCorner0, rw::math::vpu::Vector3* lpCorner1,
                                                          rw::math::vpu::Vector3* lpCorner2, rw::math::vpu::Vector3* lpCorner3,
                                                          rw::math::vpu::Vector3* lpNormal, rw::math::vpu::Vector3* lpLinearVelocity)
    {
        CGS_ASSERT_AT(luEventIndex < mNumGlassEvents,
                   "Invalid Event Number in EffectsSerialiser", CGS_ARTIST_FILE, 199);

        *lpTransform = maGlassEventTransforms[luEventIndex];
        *lpuVehicleEntityId = maGlassEventIds[luEventIndex];
        *lpCorner0 = maGlassEventData[luEventIndex][0].GetVector3();
        *lpCorner1 = maGlassEventData[luEventIndex][1].GetVector3();
        *lpCorner2 = maGlassEventData[luEventIndex][2].GetVector3();
        *lpCorner3 = maGlassEventData[luEventIndex][3].GetVector3();
        *lpLinearVelocity = maGlassEventVectors[luEventIndex];
        *lpNormal = rw::math::vpu::Vector3(maGlassEventData[luEventIndex][0].GetPlus(),
                                           maGlassEventData[luEventIndex][1].GetPlus(),
                                           maGlassEventData[luEventIndex][2].GetPlus());
    }
}

#undef CGS_ARTIST_FILE
