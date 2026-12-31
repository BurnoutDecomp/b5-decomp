#ifndef GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYEFFECTSSERIALISER_H
#define GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYEFFECTSSERIALISER_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "BrnCommonTypes.h"   // Matrix44Affine
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"   // BrnReplays::BaseSerialiser (the real base; EMode)

// ============================================================================
// GameSource/Replays/Serialisers/BrnReplayEffectsSerialiser.h
//
// BrnReplays::EffectsSerialiser -- the replay serialiser channel for the effects
// system, and BrnReplays::EffectsSerialiserStaticLayout -- the structured view of
// its per-frame static buffer. The effects state machines (boost / jump) write the
// per-car effect locators into the static layout while RECORDING and read them back
// while PLAYING, so the replay reproduces the same particle anchors.
//
// SOURCE-OF-TRUTH: the GetBoostLocators / SetBoostLocators bodies are attested in
// the ARTIST asm (0x822789D0 / 0x82278B08); their signatures + the per-car bounds
// (race-car index < 8, boost-locator count < 16) come straight from those bodies.
// GetStaticLayout (0x82278698) returns the serialiser's static buffer reinterpreted
// as the layout. The full EffectsSerialiser body (Construct / Read / Write) lives in
// BrnReplayEffectsSerialiser.cpp against THIS declaration (the .cpp's former
// file-local shape is gone -- see the class note below). GROW additively; do NOT
// fork the type.
// ============================================================================

namespace BrnReplays
{
    // The structured static-buffer view holding each active race car's recorded
    // boost-locator set (count + 4 world transforms per car). Accessed BY NAME via
    // the Get/SetBoostLocators accessors (the raw buffer offsets are an internal
    // serialised layout, owned by these accessors -- not exposed as members here).
    class EffectsSerialiserStaticLayout
    {
    public:
        // ARTIST Clear 0x82278738 and the glass, boost and contact accessors
        // attest these serialized arrays and their order. Offsets are PPC32.
        s32 mGameMode;
        bool mbEventIntroActive;
        bool mbInJunkyardCamera;
        bool mbWasInJunkyard;
        bool mbShowtimeBouncePending;
        Vector3 mShowtimeBouncePosition;
        Vector3 mShowtimeBounceAngle;
        u32 mNumGlassEvents;
        s32 mNumCarContacts;
        u32 maGlassEventIds[8];
        Matrix44Affine maGlassEventTransforms[8];
        Vector3 maGlassEventVectors[8];
        rw::math::vpu::Vector3Plus maGlassEventData[8][4];   // corner; the first three carry the normal in the fourth lane
        u8 maBoostActive[8];
        s32 maBoostType[8];
        f32 maBoostValue[8];
        u8 maBoostLocatorCounts[8];
        Matrix44Affine maBoostLocators[8][4];
        u32 maContactEntityA[32];
        u32 maContactEntityB[32];
        u32 maContactTagB[32];
        Vector4 maContactNormals[32];
        rw::math::vpu::Vector3Plus maContactPoints[32];   // fourth lane: one when the contact is car B's

        // ---- Buffer geometry (X360-attested) -------------------------------
        // The static layout is an opaque 4784-byte (0x12B0) serialised buffer addressed by
        // these X360-attested byte offsets; no field names are invented (no DWARF for this TU).
        static const s32 KI_STATIC_LAYOUT_SIZE = 4784;        // 0x12B0 (Construct static size)

        static const s32 KI_OFF_NUM_GLASS_EVENTS = 0x30;      // glass-event count
        static const s32 KI_OFF_NUM_CONTACTS     = 0x34;      // car-contact count

        static const s32 KI_OFF_GLASS_EVENTS     = 0x60;      // 8 * 0x40
        static const s32 KI_OFF_GLASS_EVENT_VECS = 0x260;     // 8 * 0x10

        static const s32 KI_OFF_BOOST_ACTIVE   = 0x4E0;       // u8[8]
        static const s32 KI_OFF_BOOST_COUNTS   = 0x528;       // u8[8] (locator counts)

        static const s32 KI_OFF_BOOST_LOCATORS   = 0x530;     // 8 cars * 0x100
        static const s32 KI_BOOST_LOCATOR_STRIDE = 0x100;     // 4 * Matrix44Affine

        static const s32 KI_OFF_CONTACT_FIELD1 = 0xD30;       // u32[32]
        static const s32 KI_OFF_CONTACT_FIELD2 = 0xDB0;       // u32[32]
        static const s32 KI_OFF_CONTACT_FIELD3 = 0xE30;       // u16[2][32] (stride 4)
        static const s32 KI_OFF_CONTACT_VEC_A  = 0xEB0;       // Vector4[32]
        static const s32 KI_OFF_CONTACT_VEC_B  = 0x10B0;      // Vector4[32]

        // ---- Accessors (all X360-attested) ---------------------------------

        // X360 0x82278738. Reset the whole static layout to cleared state.
        void Clear();

        // The record head EffectsModule::Update @0x8229EC28 round-trips (asm 0x8229F20C-
        // 0x8229F21C reads, 0x8229F284-0x8229F29C writes; +0x00 the game mode word, +0x04
        // the event-intro byte, +0x05 the junkyard-camera byte, +0x06 the was-in-junkyard
        // byte, +0x07 the showtime-bounce-pending byte). Additive accessors (2026-09-02).
        static const s32 KI_OFF_GAME_MODE            = 0x00;
        static const s32 KI_OFF_EVENT_INTRO_ACTIVE   = 0x04;
        static const s32 KI_OFF_IN_JUNKYARD_CAMERA   = 0x05;
        static const s32 KI_OFF_WAS_IN_JUNKYARD      = 0x06;
        static const s32 KI_OFF_SHOWTIME_BOUNCE      = 0x07;
        s32  GetGameMode() const          { return mGameMode; }
        void SetGameMode(s32 liMode)      { mGameMode = liMode; }
        bool GetEventIntroActive() const  { return mbEventIntroActive; }
        void SetEventIntroActive(bool lb) { mbEventIntroActive = lb; }
        bool GetInJunkyardCamera() const  { return mbInJunkyardCamera; }
        void SetInJunkyardCamera(bool lb) { mbInJunkyardCamera = lb; }
        bool GetWasInJunkyard() const     { return mbWasInJunkyard; }
        void SetWasInJunkyard(bool lb)    { mbWasInJunkyard = lb; }
        bool GetShowtimeBouncePending() const { return mbShowtimeBouncePending; }

        // X360 0x82278918. Read a race car's boost data (index < 8): active byte,
        // value float, and boost type (asserted in [-1,3)).
        void GetBoostData(s32 liRaceCarIndex, u8& lruActive, f32& lrfValue, s32& lriBoostType);

        // X360 0x822789D0. Read the recorded boost locators for a race car: writes the
        // live locator count into lruCount (asserts < 16) and copies the 4 boost-locator
        // world transforms into lpLocators[0..3]. luRaceCarIndex asserted < 8.
        void GetBoostLocators(s32 liRaceCarIndex, u8& lruCount, Matrix44Affine* lpLocators);

        // X360 0x82278B08. Record the boost locators for a race car: stores luActiveMask
        // (the live-locator bit count, asserted < 16) and copies the 4 boost-locator world
        // transforms from lpLocators[0..3] back into the buffer. luRaceCarIndex asserted < 8.
        void SetBoostLocators(s32 liRaceCarIndex, u8 luActiveMask, const Matrix44Affine* lpLocators);

        // X360 0x82278868. Record a race car's boost data into the static buffer:
        // active flag (+0x4E0+index), boost type (+0x4E8+4*index), value (+0x508+4*index).
        // luRaceCarIndex asserted < 8, liBoostType asserted in [-1,3). Read back by GetBoostData.
        void WriteBoostData(s32 liRaceCarIndex, u8 lu8ActiveFlag, f32 lfBoostValue, s32 liBoostType);   // void: ARTIST leaves r3 unset

        // X360 0x8227EEE0. Read a race-car contact record (index < contact count): two field
        // words, two u16s, two contact vectors (single quadwords, hence Vector4 not
        // Matrix44Affine), and the active flag (vecB.w == 1.0f).
        void GetCarContact(s32 liContactIndex, bool* lpbActive, u32* lpuField1, u32* lpuField2,
                           u16* lpaField3, Vector4* lpVecA, Vector4* lpVecB);

        // PROVISIONAL NAME (no DWARF; ARTIST expands its one use and holds no copy, 0x82297F4C..0x82297FC4): append a contact unless the
        // 32 records are full, reading the count again for every store.
        void AddCarContact(u32 luEntityIdA, u32 luEntityIdB, u32 luCollisionTagB, const Vector3 lNormal, const Vector3 lPoint)
        {
            if (mNumCarContacts != 32)
            {
                maContactEntityA[mNumCarContacts] = luEntityIdA;
                maContactEntityB[mNumCarContacts] = luEntityIdB;
                maContactTagB[mNumCarContacts] = luCollisionTagB;
                maContactNormals[mNumCarContacts].mV = lNormal.mV;
                maContactPoints[mNumCarContacts].SetVector3(lPoint);
                ++mNumCarContacts;
            }
        }

        // X360 0x822785F0. Replace the newest contact's point (v1) and set its car B flag.
        void UpdateCarContact(rw::math::vpu::Vector3::InParam lContactPoint);

        // X360 0x82287A48. Read a glass-smash event record (index < glass-event count).
        void GetGlassEventData(u8 luEventIndex, u32* lpuVehicleEntityId, Matrix44Affine* lpTransform,
                               rw::math::vpu::Vector3* lpCorner0, rw::math::vpu::Vector3* lpCorner1,
                               rw::math::vpu::Vector3* lpCorner2, rw::math::vpu::Vector3* lpCorner3,
                               rw::math::vpu::Vector3* lpNormal, rw::math::vpu::Vector3* lpLinearVelocity);

        // X360 0x8227ED88. Append a glass-smash event; the six vectors arrive in v1..v6. No-op once eight are held.
        // The car is an EntityId by value: ARTIST gives the six vectors homes on the stack at the only call (0x822976B0..
        // 0x82297774), which the compiler does only when another argument of the call is a class by value.
        void SetGlassEventData(CgsSceneManager::EntityId lVehicleEntityId, const Matrix44Affine& lTransform,
                               rw::math::vpu::Vector3::InParam lCorner0, rw::math::vpu::Vector3::InParam lCorner1,
                               rw::math::vpu::Vector3::InParam lCorner2, rw::math::vpu::Vector3::InParam lCorner3,
                               rw::math::vpu::Vector3::InParam lNormal, rw::math::vpu::Vector3::InParam lLinearVelocity);
    };

    // The effects replay-serialiser channel (DWARF BrnReplayEffectsSerialiser.h; a
    // BaseSerialiser leaf). 2026-09-02 (tyre-mark wave): this used to be a 4-byte
    // `{ EMode meMode; }` SLICE while the .cpp kept a SECOND, private 3-member
    // BaseSerialiser + EffectsSerialiser pair for its own bodies -- an ODR fork
    // that put mpStaticBuffer at +0x04 in one definition and +0x18 in the other.
    // EffectsModule embeds the real object BY VALUE (X360 +0x2F550, 0x58 bytes,
    // EffectsModule::Construct @0x8228FE98 calls EffectsSerialiser::Construct on it
    // and Update @0x8229EC28 early-outs on a null GetStaticLayout()), so the type is
    // now the real derivation and the .cpp's bodies run on it. EMode / GetMode come
    // from BaseSerialiser (the same enum, the same leading word).
    class EffectsSerialiser : public BaseSerialiser
    {
    public:
        // X360 0x8264C9D8: BaseSerialiser::Construct(8, 0, 4816, 4784, "Effects", 0).
        void Construct();

        // X360 0x82278698. The serialiser's per-frame static buffer, viewed as the
        // structured boost-locator layout (asserts the buffer is large enough).
        EffectsSerialiserStaticLayout* GetStaticLayout();

        // PROVISIONAL NAMES (the PS3 build has no effects replay, so no DWARF): the layout's own calls, forwarded in the header.
        // ARTIST's ProcessRaceCarContacts copies all arguments to temporaries before it calls GetStaticLayout (0x82297E0C..0x82297E28),
        // as it does for an inline member that takes them and then gets the layout. Forced: ARTIST expands them and holds no copy.
        __forceinline void GetCarContact(s32 liContactIndex, bool* lpbActive, u32* lpuField1, u32* lpuField2, u16* lpaField3,
                                         Vector4* lpVecA, Vector4* lpVecB)
        {
            GetStaticLayout()->GetCarContact(liContactIndex, lpbActive, lpuField1, lpuField2, lpaField3, lpVecA, lpVecB);
        }
        // UpdateActiveRaceCars likewise (0x8229E160..0x8229E188, 0x8229E1BC..0x8229E1E0).
        __forceinline void GetBoostData(s32 liRaceCarIndex, bool& lrbActive, f32& lrfValue, s32& lriBoostType)
        {
            GetStaticLayout()->GetBoostData(liRaceCarIndex, reinterpret_cast<u8&>(lrbActive), lrfValue, lriBoostType);
        }
        __forceinline void WriteBoostData(s32 liRaceCarIndex, bool lbActive, f32 lfBoostValue, s32 liBoostType)
        {
            GetStaticLayout()->WriteBoostData(liRaceCarIndex, lbActive, lfBoostValue, liBoostType);
        }
        // BoostStateMachine::OnTick likewise has the car and the transforms ready before the call (0x82298C9C..0x82298CA4).
        __forceinline void GetBoostLocators(s32 liRaceCarIndex, u8& lruActiveMask, Matrix44Affine* lpLocators)
        {
            GetStaticLayout()->GetBoostLocators(liRaceCarIndex, lruActiveMask, lpLocators);
        }
        __forceinline void SetBoostLocators(s32 liRaceCarIndex, u8 luActiveMask, const Matrix44Affine* lpLocators)
        {
            GetStaticLayout()->SetBoostLocators(liRaceCarIndex, luActiveMask, lpLocators);
        }

        // X360 0x82650508 / 0x82650600 -- the per-update transfer of the static layout
        // (write it out while RECORDING, read it in while PLAYING).
        bool Read();
        bool Write();
    };
}

#ifndef CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE
#define CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayEffectsSerialiser.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnReplays {
    // @ 0x82278918 -- read a race car's boost data (index < 8).
    inline void EffectsSerialiserStaticLayout::GetBoostData(s32 liRaceCarIndex, u8& lruActive,
                                                     f32& lrfValue, s32& lriBoostType)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,   // signed range test (ARTIST 0x8227893C / WriteBoostData)
                   "Invalid Race Car Index in EffectsSerialiser (GetBoostData)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 485);

        lruActive    = maBoostActive[liRaceCarIndex];
        lriBoostType = maBoostType[liRaceCarIndex];
        lrfValue     = maBoostValue[liRaceCarIndex];

        CGS_ASSERT_AT(lriBoostType >= -1 && lriBoostType < 3,
                   "Invalid Boost Type in EffectsSerialiser (GetBoostData)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 492);
    }

    // @ 0x822789D0 -- read the recorded boost locators for a race car.
    inline void EffectsSerialiserStaticLayout::GetBoostLocators(s32 liRaceCarIndex, u8& lruCount, Matrix44Affine* lpLocators)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,
                   "Invalid Race Car Index in EffectsSerialiser (GetBoostLocators)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 503);

        lruCount = maBoostLocatorCounts[liRaceCarIndex];
        CGS_ASSERT_AT(lruCount < 16,
                   "Too many Boost Locators in EffectsSerialiser (GetBoostLocators)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 508);

        for (s32 liLocator = 0; liLocator < 4; ++liLocator)
        {
            lpLocators[liLocator] = maBoostLocators[liRaceCarIndex][liLocator];
        }
    }

    // @ 0x82278868 -- record a race car's boost data into the static buffer (index < 8).
    inline void EffectsSerialiserStaticLayout::WriteBoostData(s32 liRaceCarIndex, u8 lu8ActiveFlag,
                                                      f32 lfBoostValue, s32 liBoostType)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,   // signed range test (ARTIST 0x8227893C / WriteBoostData)
                   "Invalid Race Car Index in EffectsSerialiser (SetBoostData)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 469);
        CGS_ASSERT_AT(liBoostType >= -1 && liBoostType < 3,
                   "Invalid Boost Type in EffectsSerialiser (SetBoostData)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 470);

        maBoostActive[liRaceCarIndex] = lu8ActiveFlag;
        maBoostType[liRaceCarIndex] = liBoostType;
        maBoostValue[liRaceCarIndex] = lfBoostValue;
    }

    // @ 0x82278B08 -- record the boost locators for a race car.
    inline void EffectsSerialiserStaticLayout::SetBoostLocators(s32 liRaceCarIndex, u8 luActiveMask,
                                                         const Matrix44Affine* lpLocators)
    {
        CGS_ASSERT_AT(liRaceCarIndex >= 0 && liRaceCarIndex < 8,
                   "Invalid Race Car Index in EffectsSerialiser (SetBoostLocators)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 525);
        CGS_ASSERT_AT(luActiveMask < 16,
                   "Too many Boost Locators in EffectsSerialiser (SetBoostLocators)", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 526);

        maBoostLocatorCounts[liRaceCarIndex] = luActiveMask;
        for (s32 liLocator = 0; liLocator < 4; ++liLocator)
        {
            maBoostLocators[liRaceCarIndex][liLocator] = lpLocators[liLocator];
        }
    }

    // @ 0x822785F0 -- replace the newest contact's point and mark that contact as one of car B: the flag travels in the
    // point's fourth lane (GetCarContact compares it with one).
    inline void EffectsSerialiserStaticLayout::UpdateCarContact(rw::math::vpu::Vector3::InParam lContactPoint)
    {
        CGS_ASSERT_AT(mNumCarContacts > 0,
                   "Trying to Update a non-existant RaceCar Contact in the EffectsSerialiser", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 331);

        maContactPoints[mNumCarContacts - 1].SetVector3(lContactPoint);
        maContactPoints[mNumCarContacts - 1].SetPlus(rw::math::vpu::GetVecFloat_One());
    }

    // @ 0x8227EEE0 -- read a race-car contact record (index < contact count).
    inline void EffectsSerialiserStaticLayout::GetCarContact(s32 liContactIndex, bool* lpbActive,
                                                      u32* lpuField1, u32* lpuField2, u16* lpaField3,
                                                      Vector4* lpVecA, Vector4* lpVecB)
    {
        CGS_ASSERT_AT(liContactIndex < mNumCarContacts,
                   "Requested Contact Number is out of range", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 284);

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

    // Clear 0x82278738 and SetGlassEventData 0x8227ED88 stand among the effects unit's functions in ARTIST, as this class's other
    // inline members do. HandleGlassSmashEventsForAllCars 0x82297420 shows that its unit had the second one's body: it keeps the
    // event's members in registers over later calls (r29, v122, v125, v127), so the compiler knew that the call holds no pointer to them.
    // @ 0x82278738 -- reset the whole static layout to cleared state, in ARTIST's store order.
    inline void EffectsSerialiserStaticLayout::Clear()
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
    inline void EffectsSerialiserStaticLayout::SetGlassEventData(CgsSceneManager::EntityId lVehicleEntityId, const Matrix44Affine& lTransform,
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

    // @ 0x82287A48 -- read a glass-smash event record (index < glass-event count).
    inline void EffectsSerialiserStaticLayout::GetGlassEventData(u8 luEventIndex, u32* lpuVehicleEntityId, Matrix44Affine* lpTransform,
                                                          rw::math::vpu::Vector3* lpCorner0, rw::math::vpu::Vector3* lpCorner1,
                                                          rw::math::vpu::Vector3* lpCorner2, rw::math::vpu::Vector3* lpCorner3,
                                                          rw::math::vpu::Vector3* lpNormal, rw::math::vpu::Vector3* lpLinearVelocity)
    {
        CGS_ASSERT_AT(luEventIndex < mNumGlassEvents,
                   "Invalid Event Number in EffectsSerialiser", CGS_ARTIST_BRNREPLAYEFFECTSSERIALISER_H_FILE, 199);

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

namespace BrnReplays {
    inline EffectsSerialiserStaticLayout* EffectsSerialiser::GetStaticLayout()
    {
        CGS_ASSERT_STREAM_AT(miStaticBufferSize >= EffectsSerialiserStaticLayout::KI_STATIC_LAYOUT_SIZE, "Static buffer size is too small\n", "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayEffectsSerialiser.h", 418);

        return reinterpret_cast<EffectsSerialiserStaticLayout*>(mpStaticBuffer);
    }
}

#endif // GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYEFFECTSSERIALISER_H
