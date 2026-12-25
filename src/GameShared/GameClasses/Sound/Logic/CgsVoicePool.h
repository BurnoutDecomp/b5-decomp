// =============================================================================
// CgsVoicePool.h -- CgsSound::Logic::VoicePoolBase + PooledVoice + VoicePool<N>.
//   GameShared/GameClasses/Sound/Logic/CgsVoicePool.h  (X360 source path, from the
//   FireAssert 2nd args: "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsVoicePool.h")
//   + GameShared/GameClasses/Sound/Logic/CgsVoicePool.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. VoicePoolBase manages an array of
// PooledVoice slots (VoiceWrapper + secondary-gain + age + in-use bookkeeping). It
// hands out reusable voices (GetFreeVoice), broadcasts gain/param changes (SetGain /
// SetParameter), ages/retires idle slots each frame (Update), and binds/unbinds its
// slot array (Prepare / Release). Used by sound effect leaves (e.g.
// BrnSound::Vehicles::Wheels::InAirEffect). VoicePool<N> is the concrete pool that
// embeds the N-slot array and forwards explicit Prepare/Release to the base.
//
// NOTE: the previously-committed CgsVoicePool.cpp carried an INLINE anonymous
// VoicePoolBase{mPad[8]; mpVoices; muVoiceCount} + IsPlaying only. This header
// promotes that to the coherent class home; the .cpp now includes this header and
// drops its local struct. mpVoices/muVoiceCount here == mpaPooledVoices/
// muPooledVoiceCount (same +0x08 / +0x0C offsets); IsPlaying keeps working unchanged.
//
// -----------------------------------------------------------------------------
// X360 LAYOUT (32-bit guest, from the reconstructed bodies):
//   VoicePoolBase:
//     +0x00  vptr                        (virtual: IsPlaying is virtual)
//     +0x04  mpLogicModule               Module*  (asserted non-null in GetFreeVoice)
//     +0x08  mpaPooledVoices             PooledVoice*  (base of the slot array)
//     +0x0C  muPooledVoiceCount          u32
//     +0x10  muDebugFrameIndex           u32       (++ at end of Update)
//
//   PooledVoice (stride 0x5C == 92 bytes, from the +0x5C loop increment in all six
//   bodies):
//     +0x00  mWrapper                    VoiceWrapper (console 0x50; REAL layout by
//              name in CgsVoiceWrapper.h -- the logic Voice @+0x34, live-handle test
//              @+0x38, state word @+0x48 the bodies use are its named members now)
//     +0x50  mfSecondaryGain             f32   (Prepare sets 1.0; SetGain multiplier)
//     +0x54  muAge                       u32   (bumped by Update, reset on retire)
//     +0x58  mbInUse                     bool
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): pointers widen on the 64-bit host, so
// members are pinned BY NAME + SEQUENCE; the X360 offsets are recorded in comments.
//
// (2026-08-25 wave 4: the former `u8 mVoice[0x50]` opaque byte model + the
// KU_POOLED_VOICE_*_OFFSET raw-reach constants are RETIRED -- VoiceWrapper's real
// 0x50 layout is modelled by name in CgsVoiceWrapper.h and the pool bodies go
// through its named members/accessors.)
// =============================================================================

#ifndef CGS_SOUND_LOGIC_CGSVOICEPOOL_H
#define CGS_SOUND_LOGIC_CGSVOICEPOOL_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"

#include "GameShared/GameClasses/Sound/Logic/CgsVoice.h"          // CgsSound::Logic::Voice
#include "GameShared/GameClasses/Sound/Logic/CgsVoiceWrapper.h"   // CgsSound::Logic::VoiceWrapper

namespace CgsSound
{
namespace Logic
{

// Forward-declared owning module (only ever held as a pointer here).
class Module;

// -----------------------------------------------------------------------------
// PooledVoice -- one slot in the pool: the real VoiceWrapper (console 0x50, modelled
// by name in CgsVoiceWrapper.h) plus the pool bookkeeping scalars. Console stride
// 0x5C == 0x50 + 4 + 4 + 1(+pad3), matching the +0x5C loop increment in all six
// pool bodies.
// -----------------------------------------------------------------------------
struct PooledVoice
{
    VoiceWrapper mWrapper;          // [0x00] the per-slot voice wrapper (0x50 console)
    f32          mfSecondaryGain;   // [0x50] per-voice gain multiplier (Prepare sets 1.0f)
    u32          muAge;             // [0x54] frames since last (re)use; ++ per Update
    u8           mbInUse;           // [0x58] slot currently allocated (pad to the 0x5C stride)

    // DWARF lists both (header-inline accessors of the pool bookkeeping).
    u32  GetAge() const { return muAge; }
    void SetSecondaryGain(f32 lfSecondaryGain) { mfSecondaryGain = lfSecondaryGain; }

    // CgsPooledVoice.h:87 `bool Prepare()` (ARTIST VoicePoolBase::Prepare 0x826B65B4..0x826B660C, inlined).
    bool Prepare()
    {
        mfSecondaryGain = 1.0f;
        mWrapper.Prepare();
        muAge = 0;
        mbInUse = 0;
        return true;
    }
};

// VoiceWrapper state values the pool tests.
static const s32 KI_VOICE_STATE_FREE    = 0;
static const s32 KI_VOICE_STATE_PLAYING = 6;
static const s32 KI_VOICE_STATE_STOPPED = 7;

// -----------------------------------------------------------------------------
// VoicePoolBase -- the base owning the (bind-time supplied) slot array.
// -----------------------------------------------------------------------------
class VoicePoolBase
{
public:
    // No user-declared constructor: DWARF lists VoicePoolBase() on the class line (CgsVoicePool.h:53,
    // implicit), and ARTIST VoicePool<4>::VoicePool<4> 0x826E5328 stores only the vtable before
    // constructing the slots. The members are set by Prepare.

    // Bind + reset a caller-supplied PooledVoice array. @ 0x826B6528.
    bool Prepare(PooledVoice* lpaPooledVoices, u32 luNumVoiceProxies);

    // Release every wrapper and unbind the array. @ 0x826CF9C0.
    bool Release();

    // Per-frame tick: age + retire idle slots, bump the debug frame counter. @ 0x826E5280.
    void Update();

    // DWARF CgsVoicePool.h:336 `PooledVoice& GetFreeVoice()`, header-inline (ARTIST's asserts name this header,
    // lines 345 and 371; out-of-line copy 0x826CFA28). Hand out the first free/stopped slot, or evict the
    // oldest in-use one. Locals per DWARF :338..:343.
    PooledVoice& GetFreeVoice()
    {
        PooledVoice* lpOldestPooledVoice = 0;
        PooledVoice* lpIdlePooledVoice = 0;
        PooledVoice* lpPooledVoice = 0;

        u32 luOldestAge = 0;
        u32 luIndex = 0;

        CGS_ASSERT_AT(mpLogicModule, "mpLogicModule",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsVoicePool.h", 345);

        for (luIndex = 0; luIndex < muPooledVoiceCount; ++luIndex)
        {
            lpPooledVoice = &mpaPooledVoices[luIndex];
            // The wrapper's inline IsAlive() (state not finished, not idle): ARTIST 0x826CFA88..0x826CFAAC materialises it as a bool.
            if (!lpPooledVoice->mWrapper.IsAlive())
            {
                lpIdlePooledVoice = lpPooledVoice;
                break;
            }
            if (lpPooledVoice->GetAge() >= luOldestAge)
            {
                lpOldestPooledVoice = lpPooledVoice;
                luOldestAge = lpPooledVoice->GetAge();
            }
        }

        if (lpIdlePooledVoice)
        {
            return *lpIdlePooledVoice;
        }

        CGS_ASSERT_AT(lpOldestPooledVoice, "lpOldestPooledVoice",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsVoicePool.h", 371);
        lpOldestPooledVoice->mWrapper.Release();
        lpOldestPooledVoice->mbInUse = 0;
        lpOldestPooledVoice->muAge = 0;
        return *lpOldestPooledVoice;
    }

    // Broadcast gain (scaled by each slot's mfSecondaryGain) to PLAYING slots. @ 0x8269A9D0.
    void SetGain(s32 liSendIndex, f32 lfGain, Playback::Name aSendName);

    // Broadcast a parameter to every live slot. @ 0x826B6628.
    void SetParameter(s32 liParameterIndex, f32 lfValue, Playback::Name aParameterName);

    // true iff any slot is currently playing. @ 0x82685A10 (committed in CgsVoicePool.cpp).
    virtual bool IsPlaying() const;

protected:
    Module*      mpLogicModule;       // +0x04  owning logic module (asserted by GetFreeVoice)
    PooledVoice* mpaPooledVoices;     // +0x08  base of the bound slot array
    u32          muPooledVoiceCount;  // +0x0C  slot count
    u32          muDebugFrameIndex;   // +0x10  bumped once per Update()
};

// -----------------------------------------------------------------------------
// VoicePool<N> embeds the slots and binds them on explicit Prepare.
// The X360 emits VoicePool<4>::VoicePool<4> @ 0x826E5328 and
// ~VoicePool<4> @ 0x826E5370 (embedded by BrnSound::Vehicles::Wheels::InAirEffect).
// Both are implicit: DWARF lists them on the class line (CgsVoicePool.h:116) and
// VoicePoolBase declares no destructor, so ~VoicePool<4> stores no vtable (0x826E5370).
// -----------------------------------------------------------------------------
template <u32 N>
class VoicePool : public VoicePoolBase
{
public:

    // InAirEffect::Attach supplies the owning logic module after the effect has
    // been prepared.  The console stores that pointer in VoicePoolBase and then
    // re-prepares the embedded slots in one operation.
    bool Prepare(Module* apLogicModule)
    {
        mpLogicModule = apLogicModule;
        muPooledVoiceCount = 0;
        muDebugFrameIndex = 0;
        return VoicePoolBase::Prepare(maVoices, N);
    }

private:
    // +0x14. The N embedded pool slots (stride 0x5C). Bound into the base by the ctor
    // and released by the dtor.
    PooledVoice maVoices[N];
};

} // namespace Logic
} // namespace CgsSound

#ifndef CGS_ARTIST_CGSVOICEPOOL_H_FILE
#define CGS_ARTIST_CGSVOICEPOOL_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsVoicePool.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsSound { namespace Logic {
inline bool VoicePoolBase::Prepare(PooledVoice* lpaPooledVoices, u32 luNumVoiceProxies)
{
    CGS_ASSERT_AT(luNumVoiceProxies != 0, "luNumVoiceProxies > 0", CGS_ARTIST_CGSVOICEPOOL_H_FILE, 170);
    CGS_ASSERT_AT(lpaPooledVoices, "lapPooledVoices", CGS_ARTIST_CGSVOICEPOOL_H_FILE, 171);

    mpaPooledVoices = lpaPooledVoices;

    for (u32 luIndex = 0; luNumVoiceProxies > luIndex; ++luIndex)
    {
        mpaPooledVoices[luIndex].Prepare();
    }

    muPooledVoiceCount = luNumVoiceProxies;
    return true;
}
}}

#endif // CGS_SOUND_LOGIC_CGSVOICEPOOL_H
