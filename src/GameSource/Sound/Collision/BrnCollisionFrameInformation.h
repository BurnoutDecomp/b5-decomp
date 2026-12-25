#ifndef BRN_SOUND_LOGIC_BRN_COLLISION_FRAME_INFORMATION_H
#define BRN_SOUND_LOGIC_BRN_COLLISION_FRAME_INFORMATION_H

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"
#include "GameSource/AttribSys/Enums/eImpactTime.h"

// =============================================================================
// BrnSound::Logic::FrameInformation
//   GameSource/Sound/Collision/BrnCollisionFrameInformation.h (DWARF home) +
//   GameSource/Sound/Collision/BrnCollisionFrameInformation.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. FrameInformation is the per-frame
// sound-logic snapshot the collision/passby sound logic reads: the player
// transform, the crash "fatality" state machine, the impact-time / super-slo-mo
// flags, the paused-source bit set, replay state and the hard-stop flag.
//
// DecFIGS supplies the shared declaration; ARTIST adds convoy state at59/5C:
//   struct BrnSound::Logic::FrameInformation {
//       Matrix44Affine                         mPlayerTransform;     // :73
//       DataPoint<EFatalityFlag>               meFatality;           // :74
//       DataPoint<eImpactTime>                 meImpactTime;         // :75
//       BitArray<3u>                           maPaused;             // :76
//       bool                                   mbInReplay;           // :77
//       u32                                    mu32FatalStartCount;  // :78
//       DataPoint<bool>                        mIsHardStop;          // :79
//   };
// This is the OWNING home (no committed home existed); the layout is modelled BY
// NAME, reusing the committed Matrix44Affine, CgsContainers::BitArray<3> and the
// (additively-grown) CgsSound::Utils::DataPoint<T> generic.
//
// This TU's recon'd function set is exactly TWO entries (the rest of the DWARF
// surface -- the ctor, IsCrashing/IsImpactTime/IsSuperSloMo/StopFatality -- is
// DEFERRED to its own TU(s)):
//   IsPaused           @ 0x826958E8
//   UpdateFatalityFlag @ 0x826ADD18
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): the X360 asm accesses members by
// absolute byte offset (meFatality @ +64 = result[16], mu32FatalStartCount @ +96 =
// result[24], maPaused @ +80). Those offsets assume a 64-byte Matrix44Affine and
// 4-byte words; members are pinned BY NAME and SEQUENCE only and absolute offsets
// are NOT static_asserted across the (host-width-dependent) layout.
// =============================================================================

namespace BrnSound
{
namespace Logic
{

// BrnCollisionFrameInformation.h:24 (DWARF). Frames the fatality state machine
// must survive in E_FATAL_START before it commits to E_FATAL_ON.
const u32 KU32_FATAL_START_FRAME_COUNT = 5;

// BrnCollisionFrameInformation.h:26 (DWARF). Crash "fatality" (big-crash) state.
enum EFatalityFlag
{
    E_FATAL_OFF   = 0,
    E_FATAL_ON    = 1,
    E_FATAL_START = 2,
};

// BrnCollisionFrameInformation.h:44 (DWARF). Per-frame sound-logic snapshot.
struct FrameInformation
{
    // Native827E3E64..7C initializes only the two enum histories, paused bits
    // and hard-stop history. Replay/convoy/counter words remain untouched.
    FrameInformation()
        : meFatality(E_FATAL_OFF)
        , meImpactTime(AttribSys::Enums::eImpactTime::False)
        , mIsHardStop(false)
    {
        maPaused.Prepare();
    }

    // BrnCollisionFrameInformation.h:55 (DWARF). Drive the fatality state machine
    // from the per-frame crash-input flag. @ 0x826ADD18.
    void UpdateFatalityFlag(bool lbCrashInput);

    // BrnCollisionFrameInformation.h:58 / :61 (DWARF, header-inline; no ARTIST copy).
    // MixerControl::UpdateParams 0x826BAFA8 tests the impact time against False (=1) and
    // turns the bool into the mixer value; the fatality flag is tested against off.
    bool IsCrashing() const { return meFatality.GetCurrent() != E_FATAL_OFF; }
    bool IsImpactTime() const
    {
        return meImpactTime.GetCurrent() != AttribSys::Enums::eImpactTime::False;
    }

    // BrnCollisionFrameInformation.h:67 (DWARF). True iff the frame is paused (any
    // pause source active). @ 0x826958E8.
    bool IsPaused() const { return !maPaused.IsZero(); }   // DWARF h:155; ARTIST copy 0x826958E8

    // DWARF h:70, header-inline (assert line 164): the start of the crash has been voiced, so the flag drops to ON
    // (CollisionStateManager::ProcessCollision 0x826BEB3C..0x826BEB80).
    void StopFatality()
    {
        CGS_ASSERT_AT(meFatality == E_FATAL_START, "meFatality == E_FATAL_START",
                      "..\\..\\..\\GameSource\\Sound/Collision/BrnCollisionFrameInformation.h", 164);
        meFatality = E_FATAL_ON;
    }

    // ORDER mirrors the DWARF / X360 access sequence:
    //   +0   -> mPlayerTransform   (Matrix44Affine, 64 bytes)
    //   +64  -> meFatality         (result[16]/result[17] = cur/prev)
    //   +72  -> meImpactTime
    //   +80  -> maPaused           (IsPaused walks the bit-field storage here)
    //   ...  -> mbInReplay
    //   +96  -> mu32FatalStartCount (result[24])
    //   ...  -> mIsHardStop
    Matrix44Affine                           mPlayerTransform;     // :73
    CgsSound::Utils::DataPoint<EFatalityFlag> meFatality;          // :74
    CgsSound::Utils::DataPoint<AttribSys::Enums::eImpactTime::eImpactTime>
                                                meImpactTime;       // :75
    CgsContainers::BitArray<3>               maPaused;             // :76
    bool                                     mbInReplay;           // :77
    // ARTIST826EC804/814: convoy-action flag and its car-in-front index.
    // These X360 additions are absent from the DecFIGS declaration.
    bool                                     mbInConvoy;
    s32                                      miCarInFrontIndex;
    u32                                      mu32FatalStartCount;  // :78
    CgsSound::Utils::DataPoint<bool>         mIsHardStop;          // :79
};

// @ 0x826ADD18. The crash "fatality" state machine. Header-inline: UpdateFrameInformation keeps its frame information in a saved
// register over the call (0x826B0274), as it does over a function the compiler has not seen the code of yet.
inline void FrameInformation::UpdateFatalityFlag(bool lbCrashInput)
{
    // ARTIST 0x826ADD18: a switch over the current state (cmplwi 1 / blt / beq / cmplwi 3 / bgelr: the out-of-range
    // states fall out of it), each arm an inlined DataPoint::Update.
    switch (meFatality.GetCurrent())
    {
    case E_FATAL_OFF:
        // Currently OFF: a crash input arms the start window.
        if (lbCrashInput)
        {
            meFatality.Update(E_FATAL_START);
            mu32FatalStartCount = KU32_FATAL_START_FRAME_COUNT;
        }
        break;
    case E_FATAL_ON:
        // Still crashing -> stay ON; the input dropped -> off.
        if (!lbCrashInput)
        {
            meFatality.Update(E_FATAL_OFF);
        }
        break;
    case E_FATAL_START:
        if (lbCrashInput)
        {
            if (--mu32FatalStartCount == 0u)
            {
                meFatality.Update(E_FATAL_ON); // start window elapsed -> commit ON
            }
        }
        else
        {
            meFatality.Update(E_FATAL_OFF);
        }
        break;
    }
}

} // namespace Logic
} // namespace BrnSound

#endif // BRN_SOUND_LOGIC_BRN_COLLISION_FRAME_INFORMATION_H
