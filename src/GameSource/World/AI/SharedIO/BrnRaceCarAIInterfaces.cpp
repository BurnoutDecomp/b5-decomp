#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::IsValid (SetPlayerActiveRaceCarData)

// Out-of-line bodies of BrnAI::AIModuleIO::RaceCarAIInterface's 17-function TU: the
// management-queue producers (Activate/Deactivate/DetachAIControl/SetUpOutOfRange),
// the player-data setter, and the per-active-car snapshot getters. All index math
// and bit-array reads are X360-verified store-for-store against the grown layout in
// BrnRaceCarAIInterfaces.h. Bounds asserts are non-gating tripwires per the asm.

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\SharedIO/BrnRaceCarAIInterfaces.h"

namespace BrnAI
{
namespace AIModuleIO
{
    // @0x822FD610  Queue an "activate this car under AI control" management event.
    void RaceCarAIInterface::ActivateRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                             EActiveRaceCarIndex leActiveRaceCarIndex)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 436 /* ARTIST 0x822FD640 */);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 437 /* ARTIST 0x822FD664 */);
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 438 /* ARTIST 0x822FD688 */);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 439 /* ARTIST 0x822FD6AC */);

        ActivateRaceCarEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        lEvent.meActiveRaceCarIndex = leActiveRaceCarIndex;
        mManagementQueue.AddEvent<ActivateRaceCarEvent>(lEvent, E_EVENT_ACTIVATE_RACE_CAR);
    }

    // @0x822FD6E0  Queue a "deactivate this car" management event.
    void RaceCarAIInterface::DeactivateRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex, bool lbIsInAMode)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 459 /* ARTIST 0x822FD710 */);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 460 /* ARTIST 0x822FD734 */);

        DeactivateRaceCarEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        lEvent.mbIsInAMode = lbIsInAMode;
        mManagementQueue.AddEvent<DeactivateRaceCarEvent>(lEvent, E_EVENT_DEACTIVATE_RACE_CAR);
    }

    // @0x822FD768  Queue a "detach AI control" management event.
    void RaceCarAIInterface::DetachAIControl(EGlobalRaceCarIndex leGlobalRaceCarIndex)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 479 /* ARTIST 0x822FD794 */);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 480 /* ARTIST 0x822FD7B8 */);

        DetachAIControlEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        mManagementQueue.AddEvent<DetachAIControlEvent>(lEvent, E_EVENT_DETACH_AI_CONTROL);
    }

    // @0x822B22D0  Latch the player active-car snapshot (once per frame).
    void RaceCarAIInterface::SetPlayerActiveRaceCarData(Vector3 lPosition,
                                                        Vector3 lDirection,
                                                        EActiveRaceCarIndex leActiveRaceCarIndex)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "RwMath::IsValid( lPosition )", CGS_ARTIST_FILE, 561);
        CGS_ASSERT_AT(!mbPlayerDataSet, "!mbPlayerDataSet", CGS_ARTIST_FILE, 562);

        mbPlayerDataSet = true;
        mPlayerCarPosition = lPosition;
        mPlayerCarDirection = lDirection;
        mePlayerActiveRaceCarIndex = leActiveRaceCarIndex;
    }

    // @0x822FD7E8  Queue a "set up this out-of-range car" management event.
    void RaceCarAIInterface::SetUpOutOfRangeRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                                    Vector3 lPosition,
                                                    Vector3 lAt,
                                                    u16 luSection,
                                                    BrnWorld::EDistrict leDistrict,
                                                    u8 luNumberOfMedalsToUnlock)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 &&
                       leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 && leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE, 851 /* ARTIST 0x822FD838 */);


        SetUpOutOfRangeRaceCarEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        lEvent.mPosition = lPosition;
        lEvent.mAt = lAt;
        lEvent.muSection = luSection;
        lEvent.meDistrict = leDistrict;
        lEvent.muNumberOfMedalsToUnlock = luNumberOfMedalsToUnlock;
        mManagementQueue.AddEvent<SetUpOutOfRangeRaceCarEvent>(lEvent, E_EVENT_SET_UP_OUT_OF_RANGE_RACE_CAR);
    }

    // @0x82764F80  The latched player-car world position.
    Vector3 RaceCarAIInterface::GetPlayerCarPosition() const
    {
        CGS_ASSERT_AT(mbPlayerDataSet,
            "mbPlayerDataSet", CGS_ARTIST_FILE, 693 /* ARTIST 0x82764FB0 */);
        return mPlayerCarPosition;
    }

    // @0x82764FF0  The latched player-car facing.
    Vector3 RaceCarAIInterface::GetPlayerCarDirection() const
    {
        CGS_ASSERT_AT(mbPlayerDataSet,
            "mbPlayerDataSet", CGS_ARTIST_FILE, 701 /* ARTIST 0x82765020 */);
        return mPlayerCarDirection;
    }

    // @0x82765060  The latched player active-race-car index.
    EActiveRaceCarIndex RaceCarAIInterface::GetPlayerActiveRaceCarIndex() const
    {
        CGS_ASSERT_AT(mbPlayerDataSet,
            "mbPlayerDataSet", CGS_ARTIST_FILE, 709 /* ARTIST 0x82765088 */);
        return mePlayerActiveRaceCarIndex;
    }

    // @0x8276BA80  The active car's world matrix (DWARF :173; the header's asserts :717 / :718 / :719,
    // ARTIST 0x8276BAB8 / 0x8276BADC / 0x8276BBE8).
    const Matrix44Affine& RaceCarAIInterface::GetActiveRaceCarMatrix(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 717);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 718);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 719);

        return maMatrices[leActiveRaceCarIndex];
    }

    // @0x8276BC00  The active car's world velocity (DWARF :174; asserts :727 / :728 / :729,
    // ARTIST 0x8276BC3C / 0x8276BC60 / 0x8276BD6C; the Vector3 comes back through the hidden result
    // pointer, one lvx128 / stvx128 of maVelocities[i] at +0x200).
    Vector3 RaceCarAIInterface::GetActiveRaceCarVelocity(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 727);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 728);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 729);

        return maVelocities[leActiveRaceCarIndex];
    }

    // @0x8276BD90  The active car's speed (DWARF :175; asserts :737 / :738 / :739,
    // ARTIST 0x8276BDC8 / 0x8276BDEC / 0x8276BEF8; mafSpeeds[i] at +0x280).
    f32 RaceCarAIInterface::GetActiveRaceCarSpeed(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 737);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 738);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 739);

        return mafSpeeds[leActiveRaceCarIndex];
    }

    // @0x8276BF18  The active car's AI section index.
    u16 RaceCarAIInterface::GetActiveRaceCarSection(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 747);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 748);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 749);

        return mauSectionIndices[leActiveRaceCarIndex];
    }

    // @0x8276C0A0  Is the active car airborne?
    bool RaceCarAIInterface::IsActiveRaceCarInAir(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 757);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 758);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 759);

        return mInAirBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C2D0  Is the active car crashing?
    bool RaceCarAIInterface::IsActiveRaceCarCrashing(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 767);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 768);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 769);

        return mCrashingBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C500  Is the active car in showtime?
    bool RaceCarAIInterface::IsActiveRaceCarInShowtime(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 777);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 778);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 779);

        return mShowtimeBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C730  Is the active car on the start line?
    bool RaceCarAIInterface::IsActiveRaceCarOnStartLine(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 787);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 788);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 789);

        return mOnStartLineBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C960  Is the active car drifting?
    bool RaceCarAIInterface::IsActiveRaceCarDrifting(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 798);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 799);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 800);

        return mDriftingBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276CB90  Is the active car touching another car?
    bool RaceCarAIInterface::IsActiveRaceCarTouchingAnother(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 808);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 809);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 810);

        return mRaceCarContactBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276CDC0  Is the active car touching the player?
    bool RaceCarAIInterface::IsActiveRaceCarTouchingPlayer(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 818);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 819);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE, 820);

        return mPlayerContactBits.IsBitSet(leActiveRaceCarIndex);
    }

    // IsActiveRaceCarDataValid @0x8276CFF0, DWARF BrnRaceCarAIInterfaces.h:189.
    bool RaceCarAIInterface::IsActiveRaceCarDataValid(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 874);

        return mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex);
    }

    // File-scope helper: the console emits each of the eight state bits as its own
    // `flag ? SetBit(index) : UnSetBit(index)` pair behind the same CgsBitArray.h:203
    // tripwire. Written once here rather than eight times.
    static inline void SetOrClearBit(RaceCarAIInterface::ActiveRaceCarBitArray& lrBits,
                                     u32 luIndex, bool lbValue)
    {
        if (lbValue)
        {
            lrBits.SetBit(luIndex);
        }
        else
        {
            lrBits.UnSetBit(luIndex);
        }
    }

    // =============================================================================================
    // @0x822B23E8  UpdateActiveRaceCarData -- the per-frame active-car snapshot.
    //
    // Console order (r15 == this, r31 == leActiveRaceCarIndex):
    //   0x822B2434  assert(index >= E_ACTIVE_RACE_CAR_INDEX_0)               (:592)
    //   0x822B2458  assert(index <  E_ACTIVE_RACE_CAR_INDEX_COUNT)           (:593)
    //   0x822B252C  assert(!mSetActiveRaceCars.IsBitSet(index))              (:594)
    //               "Active Race Car AI data getting set twice"
    //   0x822B265C  mSetActiveRaceCars.SetBit(index)          (stdx at this+0x2E8)
    //   0x822B2664  maMatrices[index]        (index << 6,  four stvx128 at +0/+0x10/+0x20/+0x30)
    //   0x822B2690  maVelocities[index]      ((index + 0x20) << 4  == 0x200 + index*16)
    //   0x822B2694  mafSpeeds[index]         ((index + 0xA0) << 2  == 0x280 + index*4)
    //   0x822B269C  mauSectionIndices[index] ((index + 0x150) << 1 == 0x2A0 + index*2)
    //   then the EIGHT bit arms, each `flag ? SetBit : UnSetBit` behind the same
    //   CgsBitArray.h:203 index tripwire, at the seats listed in the header's banner.
    //
    // Reproduced by NAME. The index arithmetic above is quoted only as the proof of WHICH
    // member each console displacement names; nothing here is written by offset.
    // =============================================================================================
    void RaceCarAIInterface::UpdateActiveRaceCarData(EActiveRaceCarIndex leActiveRaceCarIndex,
                                                     Matrix44Affine::InParam lTransform,
                                                     Vector3 lVelocity,
                                                     f32 lfSpeed,
                                                     u16 luSectionIndex,
                                                     bool lbIsInAir,
                                                     bool lbIsCrashing,
                                                     bool lbIsInShowtime,
                                                     bool lbIsOnStartLine,
                                                     bool lbIsDrifting,
                                                     bool lbIsFrontRayOccluded,
                                                     bool lbIsTouchingAnotherRaceCar,
                                                     bool lbIsTouchingPlayer)
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 592);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 593);
        CGS_ASSERT_AT(!mSetActiveRaceCars.IsBitSet(static_cast<u32>(leActiveRaceCarIndex)),
                   "Active Race Car AI data getting set twice", CGS_ARTIST_FILE, 594);

        if (static_cast<u32>(leActiveRaceCarIndex) >= E_ACTIVE_RACE_CAR_INDEX_COUNT)
        {
        }

        const u32 luIndex = static_cast<u32>(leActiveRaceCarIndex);

        mSetActiveRaceCars.SetBit(luIndex);

        maMatrices[luIndex]         = lTransform;
        maVelocities[luIndex]       = lVelocity;
        mafSpeeds[luIndex]          = lfSpeed;
        mauSectionIndices[luIndex]  = luSectionIndex;

        SetOrClearBit(mInAirBits,          luIndex, lbIsInAir);                   // 0x2B0
        SetOrClearBit(mCrashingBits,       luIndex, lbIsCrashing);                // 0x2B8
        SetOrClearBit(mShowtimeBits,       luIndex, lbIsInShowtime);              // 0x2C0
        SetOrClearBit(mOnStartLineBits,    luIndex, lbIsOnStartLine);             // 0x2C8
        SetOrClearBit(mDriftingBits,       luIndex, lbIsDrifting);                // 0x2D0
        SetOrClearBit(mFrontRayOccluded,   luIndex, lbIsFrontRayOccluded);        // 0x2F0
        SetOrClearBit(mRaceCarContactBits, luIndex, lbIsTouchingAnotherRaceCar);  // 0x2D8
        SetOrClearBit(mPlayerContactBits,  luIndex, lbIsTouchingPlayer);          // 0x2E0
    }
}
}

#undef CGS_ARTIST_FILE
