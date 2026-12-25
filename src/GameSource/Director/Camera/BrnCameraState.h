#ifndef GAMESOURCE_DIRECTOR_CAMERA_BRN_CAMERA_STATE_H
#define GAMESOURCE_DIRECTOR_CAMERA_BRN_CAMERA_STATE_H

#include "types.hpp"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // CgsContainers::BitArray<30>
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT (the index-bound guards)
#include "GameSource/Director/Camera/BrnCameraValidityAccount.h"   // ValidityAccount (the first member)

// ============================================================================
// GameSource/Director/Camera/BrnCameraState.h
//
// BrnDirector::Camera::CameraState -- the director camera's dirty-flag double buffer.
// It carries TWO fixed-capacity bit sets of 30 bits each: the CURRENT per-flag state
// and the PREVIOUS-frame state. SetFlag/ClearFlag mutate the current set; HasChanged
// compares one flag's current bit against its previous bit (returns true iff they differ).
//
// HOME for the CameraState slice this TU owns: SetFlag @0x82204368,
// ClearFlag @0x822044B0, HasChanged @0x8227D380.
//
// ----------------------------------------------------------------------------
// Layout pinned by the X360 asm (NUMBITS = 30 == 0x1E, the index-bound the asserts compare):
//   - The current bit set is the 64-bit field at +0x08 (SetFlag/ClearFlag base is
//     `addi r,this,8`; the std/ldx target). HasChanged's first operand reads the qword at
//     `this + ((index>>6)+1)*8` == +0x08 for index<30.
//   - The previous bit set is the 64-bit field at +0x10. HasChanged's second operand reads
//     `this + ((index>>6)+2)*8` == +0x10 for index<30.
// Each BitArray<30> rounds up to one 64-bit field, so each member is exactly 8 bytes.
// The 8 bytes at +0x00 precede the bit sets (CameraState head not modelled by this slice).
//
// The X360 index-bound asserts cite CgsBitArray.h (lines 203/222/241) because the bound checks
// are emitted at these inlined call sites (the callers own the CgsDev::Assert API); the bit
// math itself matches CgsContainers::BitArray's inlined SetBit/UnSetBit/IsBitSet.
// ----------------------------------------------------------------------------

namespace CgsSound { namespace Utils { template <typename T> struct DataPoint; } }   // GameShared/GameClasses/Sound/CgsSoundUtils.h

namespace BrnDirector
{
namespace Camera
{

class CameraState
{
public:
    // The bit sets are 30-bit (the X360 bound the asserts compare: luIndex < 30).
    static const u32 KU_NUM_FLAGS = 30;

    // The flag-index enum (DecFIGS DWARF BrnCameraState.h:56 -- the declaration shape;
    // E_FLAG_COUNT == 30 is exactly the KU_NUM_FLAGS bound the X360 asserts compare
    // against). Corroborated in the ARTIST asm at the three indices its readers inline:
    // EffectsModule::Update @0x8229EC28 tests `(*(camera+81) & 8)` == index 3
    // (RACING_GAMEPLAY_CAMERA), `& 0x10` == index 4 (BUMPER_CAM) and `& 0x400000` ==
    // index 22 (IN_JY_CAMERA). Added 2026-09-02 so consumers stop passing bare integers.
    enum EFlag
    {
        E_FLAG_WIDESCREEN                 = 0,
        E_FLAG_VALID                      = 1,
        E_FLAG_HIDE_PLAYER                = 2,
        E_FLAG_RACING_GAMEPLAY_CAMERA     = 3,
        E_FLAG_BUMPER_CAM                 = 4,
        E_FLAG_SUPER_WIDE                 = 5,
        E_FLAG_NEW_THIS_FRAME             = 6,
        E_FLAG_JUMP_CAMERA                = 7,
        E_FLAG_HARD_STOP_CAMERA           = 8,
        E_FLAG_TUMBLING_PLAYER_FOCUSED    = 9,
        E_FLAG_CRASH_CAMERA               = 10,
        E_FLAG_TAKEDOWN_CAMERA            = 11,
        E_FLAG_INTERNAL_CAR_CAMERA        = 12,
        E_FLAG_DONT_UPDATE_SCENESPACE     = 13,
        E_FLAG_IS_PICTURE_PARADISE        = 14,
        E_FLAG_CRASH_STUNT                = 15,
        E_FLAG_SMALL_NEAR_CLIP            = 16,
        E_FLAG_RECORD_METRICS             = 17,
        E_FLAG_SEND_METRICS               = 18,
        E_FLAG_APPLYING_RACE_END_EFFECT   = 19,
        E_FLAG_JUMP_PHOTO                 = 20,
        E_FLAG_JY_FLASH                   = 21,
        E_FLAG_IN_JY_CAMERA               = 22,
        E_FLAG_JY_NEW_CAR_INTRO           = 23,
        E_FLAG_ONLINE_RACE_INTRO_START    = 24,
        E_FLAG_ONLINE_RACE_INTRO_RIVAL    = 25,
        E_FLAG_ONLINE_RACE_INTRO_FINISHED = 26,
        E_FLAG_ROAD_FOLLOWING_CAM         = 27,
        E_FLAG_SHOWING_ONLINE_INTRO       = 28,
        CONSISTENCY_TEST                  = 29,
        E_FLAG_COUNT                      = 30
    };

    // Zero-initialise the state (clears the head book-keeping word and both bit sets).
    // The director Camera::Construct asm @0x82255E68 calls this out-of-line on the
    // state sub-object at camera +0x138 (`bl BrnDirector__Camera__CameraState__Construct`).
    // DECLARATION-ONLY here -- the per-TU `cl /c` gate does not link; the body lands with
    // CameraState's own ledger TU (BrnCameraState.cpp).
    void Construct();

    // Reset the state (X360 @0x82220950, called by Camera::Clear @0x8223CE70 and by
    // Construct's tail): zero both frame bit sets, mask the head set by the
    // ValidityAccount fail-flag mask (asserting the mask was set up), then raise
    // bit 0 (the CONSISTENCY_TEST flag) on both frame sets. Body in BrnCameraState.cpp.
    void Clear();

    // DWARF BrnCameraState.h:47 / :100, body in BrnCameraState.cpp (ARTIST 0x822209E0): the flag as the sound code reads it, this
    // frame's bit and the previous one's.
    typedef CgsSound::Utils::DataPoint<bool> BoolDataPoint;
    const BoolDataPoint GetFlagAsDataPoint(EFlag leFlag) const;

    // DWARF BrnCameraState.h:114: lbValue != 0 -> SetBit on the current set, lbValue == 0 -> UnSetBit
    // (BitArray::SetBitToBool). Body in BrnCameraState.cpp (@0x82204368).
    void SetFlag(EFlag leFlag, bool lbValue)
    {
        mFlags.SetBitToBool(static_cast<u32>(leFlag), lbValue);
    }

    // Clear flag luIndex (UnSetBit on the current set). DWARF BrnCameraState.h:118, header-inline:
    // Behaviour::Fail 0x82206428 and CollisionPolicy::Fail clear the bit in place; ARTIST keeps
    // the out-of-line copy @0x822044B0 for BehaviourGameplayExternal::Update.
    void ClearFlag(EFlag leFlag)
    {
        mFlags.UnSetBit(static_cast<u32>(leFlag));
    }

    // DWARF BrnCameraState.h:122: true iff flag luIndex's current bit differs from its previous-frame
    // bit. Header-inline: CameraControl::UpdateParams expands it (0x826F69F0..0x826F6A28); the out-of-line copy is 0x8227D380.
    bool HasChanged(EFlag leFlag) const 
    {
        return mFlags.IsBitSet(static_cast<u32>(leFlag)) != mPreviousFlags.IsBitSet(static_cast<u32>(leFlag));
    }

    // DWARF: the previous frame's bit (CameraControl::UpdateParams 0x826F6990..0x826F69B0).
    bool WasFlagSet(EFlag leFlag) const { return mPreviousFlags.IsBitSet(static_cast<u32>(leFlag)); }

    // @0x82220BC0 (DWARF BrnCameraState.cpp:121 -- the assert line). Merge two states for a
    // camera blend. NOT a numeric interpolation: the flag sets are combined with AND, so a
    // flag survives only while BOTH endpoints hold it -- EXCEPT five bits that are OR-ed, so
    // they propagate if EITHER endpoint has them. See the .cpp for which and why.
    static CameraState Interpolate(const CameraState& lLhs, const CameraState& lRhs, f32 lfT);

    // ADDITIVE GROW (BrnDirector::InertiaController::Update @0x8221ECD0): read one
    // current flag. The X360 inlines it as the 64-bit field load + mask test (the
    // same bit math as BitArray::IsBitSet); exposed by name so consumers stay off the
    // raw field.
    bool IsFlagSet(EFlag leFlag) const { return mFlags.IsBitSet(static_cast<u32>(leFlag)); }

    // X360 0x821F8440; static by the r3-only ABI (there is no this pointer).
    // The 30-entry KAAC_FLAG_NAMES table and body are in BrnCameraState.cpp.
    static const char* GetDebugFlagName(EFlag leFlag);

    // DWARF BrnCameraState.h:126, header-inline: SoundLogicModule::ProcessCameraFlags expands it four times
    // (0x826ED350..0x826ED3B0).
    bool HasChangedToSet(EFlag leFlag) const
    {
        return IsFlagSet(leFlag) && HasChanged(leFlag);
    }

    // @0x82694478 -- "this flag was set last frame and is clear now". A real X360 function
    // (`!IsFlagSet(flag) && HasChanged(flag)`, two calls and a fold) that progress/identity
    // .json does not carry, so a name search for it comes back empty; IDA has the symbol.
    // Its one caller is HUDEffect::UpdateRoadRage, which waits on E_FLAG_TAKEDOWN_CAMERA
    // going unset before playing the "time added" sting -- i.e. as the replay cuts back.
    bool HasChangedToUnset(EFlag leFlag) const
    {
        return !IsFlagSet(leFlag) && HasChanged(leFlag);
    }

    // DWARF BrnCameraState.h:144 `void CopyFlagsToPrevious(const CameraState &)`. The frame roll
    // behind every HasChanged above: this state's PREVIOUS set becomes lrOther's CURRENT set. It
    // has no out-of-line body in any export -- its one X360 site is inlined in
    // MainDirector::Update @0x82274070 as a single qword move (BitArray<30> is one 64-bit field):
    //   0x82275088  ldx r11, r30, r10    ; r10 = 0x33050 == mLastCamera(+0x32F10).mState.mFlags
    //   0x8227508C  std r11, var_3C8     ; lCamera(var_510 == sp+0xC0).mState.mPreviousFlags
    // The head (validity) set and this state's own current set are untouched.
    void CopyFlagsToPrevious(const CameraState& lrOther)
    {
        mPreviousFlags = lrOther.mFlags;
    }

    // DWARF BrnCameraState.h:147 / :150: the validity account is CameraState's first member (+0x00).
    // Behaviour::Fail / SetCantSwitchFromMeNow, the moments' no-cut reasons and the director's debug
    // reads all reach it here; ARTIST forms `camera + 0x138` for each (Behaviour::Fail 0x822063E8,
    // BehaviourHelper::Update 0x82220688).
    const ValidityAccount& GetValidityAccount() const { return mValidityAccount; }
    ValidityAccount&       GetValidityAccount()       { return mValidityAccount; }

private:
    static const char* KAAC_FLAG_NAMES[E_FLAG_COUNT];

    // DWARF BrnCameraState.h:162..:164, in DWARF's order and with its names (the ARTIST offsets
    // are +0x00 / +0x08 / +0x10: SetFlag / ClearFlag use `addi r,this,8`, HasChanged reads the
    // qwords at +0x08 and +0x10).
    ValidityAccount mValidityAccount;                         // +0x00 (h:162)
    CgsContainers::BitArray<KU_NUM_FLAGS> mFlags;             // +0x08 (h:163)
    CgsContainers::BitArray<KU_NUM_FLAGS> mPreviousFlags;     // +0x10 (h:164)
};

} // namespace Camera
} // namespace BrnDirector

#endif // GAMESOURCE_DIRECTOR_CAMERA_BRN_CAMERA_STATE_H
