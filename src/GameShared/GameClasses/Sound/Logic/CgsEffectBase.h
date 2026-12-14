#ifndef CGS_SOUND_LOGIC_CGSEFFECTBASE_H
#define CGS_SOUND_LOGIC_CGSEFFECTBASE_H

#include "types.hpp"
#include "GameShared/GameClasses/Sound/CgsMemBase.h"
#include "GameShared/GameClasses/Sound/Logic/CgsClassTypeInfo.h"  // ClassTypeInfo<T> (canonical)
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp" // Nicotine::DMixIO (mpDynamicMixIo)

// =============================================================================
// CgsSound::Logic effect-base family
//   GameShared/GameClasses/Sound/Logic/CgsEffectBase.h (DWARF home) +
//   GameShared/GameClasses/Sound/Logic/CgsEffectBase.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. This is the CANONICAL engine home
// for the sound-logic effect hierarchy:
//   EffectBase   : public CgsSound::MemBase   (DWARF CgsEffectBase.h:379)
//   EffectControl: public EffectBase          (DWARF CgsEffectBase.h:763)
//   EffectObject : public EffectBase          (DWARF CgsEffectBase.h:772)
// plus the per-class RTTI descriptor ClassTypeInfo<T> (DWARF CgsEffectBase.h:313).
//
// The minimal BrnSound EffectBase/EffectControl shapes in
// GameSource/Sound/Module/LogicModule/BrnEffectControl.h (and BrnEffectObject.h /
// BrnState.h) deliberately DEFERRED to this home; per their ODR notes those minimal
// shapes are never included in the SAME TU as this header, so there is no
// redefinition clash.
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): the X360 ASM accesses members by
// absolute byte offset. The member SEQUENCE below mirrors the DWARF declaration
// order and the X360 access pattern, but because the leading CgsSound::MemBase
// sub-object carries a vptr (4 bytes on X360, 8 on a 64-bit host) and there are
// pointer members, absolute member offsets are NOT static_asserted across the
// 32/64 boundary. Members are pinned BY NAME + SEQUENCE only.
//
// X360 offset map proven by this TU's functions (over the 32-bit layout):
//   +0x08 -> mpState         (Prepare: stw r4, 8(this))
//   +0x0E -> mu16AttachCount  (Attach: lhz/sth 0xE(this))
//   +0x24 -> meDetachState   (Attach: stw 0, 0x24(this) -> E_DETACH_STATE_NONE)
//   +0x28 -> mpLogicModule   (Prepare: stw r10, 0x28(this))
// =============================================================================

namespace CgsSound
{
namespace Io { class MessageHeader; }
namespace Logic
{

// Forward declarations of the logic types the RTTI descriptors are templated on.
struct State;
struct StateManager;
struct EffectControl;
struct EffectObject;
struct Module;

const s32 KI_MAX_IO_CONNECTIONS = 16; // CgsEffectBase.h:57 (DWARF)

// CgsEffectBase.h:313 (DWARF). Per-class RTTI descriptor -- CANONICAL definition
// folded into CgsClassTypeInfo.h (2026-08-25; the per-header copies were an ODR
// violation). Included ABOVE the family surface it describes.

// CgsEffectBase.h:379 (DWARF): CgsSound::Logic::EffectBase : public CgsSound::MemBase.
// Engine effect base: owns the attach/detach state machine, the per-effect timing,
// and the back-link to its owning logic module. Member ORDER mirrors the DWARF.
struct EffectBase : public CgsSound::MemBase
{
    static const s32 KI_MAX_SFX_CTLS = 32; // CgsEffectBase.h:398 (DWARF)

    enum EAttachState // CgsEffectBase.h:382 (DWARF)
    {
        E_ATTACH_STATE_NONE             = 0,
        E_ATTACH_STATE_WAITING_FOR_DATA = 1,
        E_ATTACH_STATE_PREPARING        = 2,
        E_ATTACH_STATE_FINISHED         = 3,
    };

    enum EDetachState // CgsEffectBase.h:390 (DWARF)
    {
        E_DETACH_STATE_NONE     = 0,
        E_DETACH_STATE_BEGIN    = 1,
        E_DETACH_STATE_UPDATING = 2,
        E_DETACH_STATE_FINISHED = 3,
    };

    // DWARF CgsEffectBase.cpp:57. The PS3 body (._ZN8CgsSound5Logic10EffectBaseC1Ev 0x83F924)
    // and every ARTIST copy inlined into a derived constructor (WheelControl::WheelControl
    // 0x826CFC80, MixerControl::CreateObject 0x826D2328, BrnEffectObject::CreateObject
    // 0x826AF5A8) clear exactly these members: mbEnabled starts false; mu16AllocatorIndex,
    // miObjectId, mpLogicModule and mbHasLoadedData are left to Prepare and the allocator.
    // The statements follow ARTIST's store order (the XDK compiler keeps the order of these
    // independent stores; all ARTIST copies agree).
    EffectBase()
    {
        mfDeltaTime = 0.0f;
        mfRunningTime = 0.0f;
        mu16RefCount = 0;
        mpState = 0;
        mpDynamicMixIo = 0;
        mpNextEffectBase = 0;
        mbEnabled = false;
        meDetachState = E_DETACH_STATE_NONE;
        meAttachState = E_ATTACH_STATE_NONE;
        mu16AttachCount = 0;
    }

    // DWARF CgsEffectBase.cpp:80: defined out of line in CgsEffectBase.cpp.
    virtual ~EffectBase();

    virtual s32 GetController(s32 /*aiIndex*/) { return -1; }
    virtual void AttachController(EffectBase* /*apController*/) {}

    // @ 0x8268CEC8. Latch the controlling State and pull the
    // owning logic module from it. The X360 reads State+0x24 (the state's owner
    // back-link) and then +0x2C off that to recover the Module*; reconstructed by
    // name via the State accessor below.
    virtual bool Prepare(State* apState);

    virtual void SetupLoadData()
    {
        meAttachState = E_ATTACH_STATE_PREPARING;
    }

    // @ 0x826A1138. Reset the detach state and bump the attach count.
    virtual bool Attach();
    virtual void UpdateParams(f32 /*af32DeltaTime*/) {}
    virtual void ProcessUpdate() {}
    virtual bool Detach()
    {
        mbHasLoadedData = false;
        meDetachState = E_DETACH_STATE_FINISHED;
        meAttachState = E_ATTACH_STATE_NONE;
        return true;
    }
    virtual void Notify(const CgsSound::Io::MessageHeader* /*apkMessage*/) {}
    virtual void Destroy() {} // ARTIST default 0x8284CB38

    // DWARF CgsEffectBase.h:939, header-inline (no ARTIST copy). Effect ids are packed by
    // StateManager::CreateEffectFromRegistry as state-manager id : 8, instance : 5, effect : 7,
    // object/control : 4; ARTIST's inlined reads load the halfword at EffectBase+0x14 and keep
    // its low byte (e.g. HybridExhaustControl::GetController 0x82684A04, PhysicsControl::
    // SetupLoadData 0x826E3628): bits 16..23, the owning state-manager id.
    s32 GetStateId() const { return (miObjectId >> 16) & 0xFF; }
    s32 GetInstanceId() const;
    s32 GetEffectID() const { return (miObjectId >> 4) & 0x7F; }
    s32 GetId() const { return miObjectId; }
    void SetId(s32 aiId) { miObjectId = aiId; }
    // CgsEffectBase.h:1036 (DWARF lfCurrentTime, lfTimeStep). The time step is stored first:
    // every inlined copy in ARTIST (State::AttachEffect 0x8268D718, State::UpdateParams
    // 0x826C49C8 ...) and in the PS3 build writes +0x1C before +0x18.
    void UpdateTime(f32 lfCurrentTime, f32 lfTimeStep)
    {
        mfDeltaTime = lfTimeStep;
        mfRunningTime = lfCurrentTime;
    }


    // DWARF CgsEffectBase.h:571 / :575 / :579, header-inline (no ARTIST copy). Derived
    // effects reach the private mbEnabled through these, e.g. WhineEffect::UpdateParams
    // 0x826E4B00 (lbz +0x2C of the EffectBase view; PS3 0x8A2078 reads the same byte).
    bool         IsEnabled() { return mbEnabled; }
    void         Enable() { mbEnabled = true; }
    void         Disable() { mbEnabled = false; }

    EAttachState GetAttachState() const { return meAttachState; }
    void         SetAttachState(EAttachState aeState) { meAttachState = aeState; }
    // CgsEffectBase.h:490 (DWARF), inlined at lines 492-493: ARTIST State::AttachEffect
    // 0x8268D6A0..0x8268D6AC stores the attach state, then clears the loaded-data latch.
    void         OnAttach()
    {
        meAttachState = E_ATTACH_STATE_WAITING_FOR_DATA;
        mbHasLoadedData = false;
    }
    State*       GetStateBase() const { return mpState; }
    void         SetStateBase(State* apState) { mpState = apState; }
    Module*      GetLogicModule() const { return mpLogicModule; }
    u16          GetAttachCount() const { return mu16AttachCount; }

    // FLAG (additive grow, by-name): the latched dynamic-mix I/O handle (+0x30).
    // Derived effect controls (Cgs3dEffectControl) read it directly on X360 (`lwz
    // r?, 0x30(this)`) to null-check the connection and push values into the mixer
    // input slots. Exposes the private mpDynamicMixIo BY NAME so dependents don't
    // reach past the access boundary; matches the raw load, no layout/behaviour change.
    Nicotine::DMixIO* GetDMixIOPtr() const { return mpDynamicMixIo; }

    // DWARF CgsEffectBase.h:832 `int32_t GetMixerInputValue(int32_t) const`, no ARTIST copy:
    // the slot read through the latched DMixIO, 0 when none is latched (PS3 0x8AFBC0 inlines
    // it; ARTIST Cgs3dEffectControl::UpdateParams 0x826FA908..0x826FA930, 0x826FA980..0x826FA998).
    s32 GetMixerInputValue(s32 liIndex) const
    {
        if (mpDynamicMixIo)
            return mpDynamicMixIo->GetDMixInput(liIndex);
        return 0;
    }

    // DWARF CgsEffectBase.cpp:192 / :208 (PS3 bodies: a null-guarded DMixIO call). ARTIST
    // keeps no out-of-line copy of either and inlines both into State::UpdateParams
    // (0x826C4960 TurnOnMixOutput, 0x826C4A64 TurnOffMixOutput), another unit, so the
    // bodies are given here where that unit can see them.
    void TurnOffMixer()
    {
        if (mpDynamicMixIo)
            mpDynamicMixIo->TurnOffMixOutput();
    }
    void TurnOnMixer()
    {
        if (mpDynamicMixIo)
            mpDynamicMixIo->TurnOnMixOutput();
    }

    // --- members (DWARF order; offsets are X360 32-bit, not asserted on host) ---
    EffectBase*  mpNextEffectBase;   // CgsEffectBase.h:681
protected:
    State*       mpState;            // CgsEffectBase.h:735  (+0x08 X360)
    u16          mu16RefCount;       // CgsEffectBase.h:736
    u16          mu16AttachCount;    // CgsEffectBase.h:737  (+0x0E X360)
    u16          mu16AllocatorIndex; // CgsEffectBase.h:738
    s32          miObjectId;         // CgsEffectBase.h:739
    f32          mfRunningTime;      // CgsEffectBase.h:741
    f32          mfDeltaTime;        // CgsEffectBase.h:742
    EAttachState meAttachState;      // CgsEffectBase.h:746
    EDetachState meDetachState;      // CgsEffectBase.h:747  (+0x24 X360)
protected:
    Module*      mpLogicModule;      // CgsEffectBase.h:752  (+0x28 X360)
    bool         mbEnabled;          // CgsEffectBase.h:753
    bool         mbHasLoadedData;    // CgsEffectBase.h:754
    Nicotine::DMixIO* mpDynamicMixIo; // CgsEffectBase.h:757  (+0x30 X360)

public:
    // @ 0x826808D8. Latch the dynamic-mix I/O handle (asserts the supplied handle
    // is non-null, "lpDmixIO", CgsEffectBase.h:916). Stored at +0x30 by name.
    void SetDMixIOPtr(Nicotine::DMixIO* apDmixIO);

    // DWARF CgsEffectBase.h:852 / :874, const, defined in this header below the classes
    // (ARTIST COMDAT copies 0x82680720 / 0x82680778).
    f32 GetMixerOutputValue(s32 lSlotIndex, Nicotine::DMixIO::DMX_PRESET_TYPE leType) const;
    f32 GetRWACMixerOutputValue(s32 lSlotIndex, Nicotine::DMixIO::DMX_PRESET_TYPE leType) const;

    // @ 0x82680610. Clamp a game-side mixer input to the Q15 range and write it
    // through the effect's connected DMixIO handle. A not-yet-connected effect
    // performs no write, matching the shipped null branch.
    void SetMixerInputValue(int aiSlot, int aiValue);
};

// State: the controlling sound-logic state. (2026-08-25, audio-faithfulness wave 4:
// the former TU-local rival `struct State` -- and its WHOLLY INVENTED nested `Owner`
// type standing in for the real chain -- is RETIRED. The X360 Prepare @0x8268CEC8
// walk `State+0x24 -> +0x2C` is `State::mpStateManager -> StateManager::mpLogicModule`,
// both real DWARF members; CgsEffectBase.cpp includes the real CgsState.h /
// CgsStateManager.h homes and goes by name. This header keeps only the fwd-decl
// above -- including CgsState.h here would drag its embedded Brn state family + a
// GameSource physics header into every EffectBase consumer.)

// CgsEffectBase.h:763 (DWARF): EffectControl : public EffectBase.
struct EffectControl : public EffectBase
{
    EffectControl() {}

    // No user-declared destructor: DWARF lists ~EffectControl without a declaration line and
    // places its body on the class line (CgsEffectBase.h:763); ARTIST's scalar deleting
    // destructor 0x826963D8 is ~EffectBase's reset with no EffectControl vftable store.

    virtual ClassTypeInfo<EffectControl>* GetTypeInfo() const { return &sTypeInfo; }
    virtual const char* GetTypeName() const;
    static ClassTypeInfo<EffectControl>* GetStaticTypeInfo();
    static ClassTypeInfo<EffectControl> sTypeInfo;   // ARTIST 0x82F2FA70

    static const u16 KU_SIZEOF_CLASS_ARRAY = 64; // CgsEffectBase.h:765 (DWARF)

    // DWARF CgsEffectBase.cpp:47 xtern ClassTypeInfo<EffectControl> *[64] ClassTypeInfoArray (static member): the registry
    // StateManager::CreateEffectControl walks to its first empty slot (ARTIST 0x82FFBB10..).
    static ClassTypeInfo<EffectControl>* ClassTypeInfoArray[KU_SIZEOF_CLASS_ARRAY];
};

// CgsEffectBase.h:772 (DWARF): EffectObject : public EffectBase.
struct EffectObject : public EffectBase
{
    EffectObject() {}

    // No user-declared destructor: DWARF places ~EffectObject's body on the class line
    // (CgsEffectBase.h:772); ARTIST 0x826965D0 is ~EffectBase's reset.

    virtual ClassTypeInfo<EffectObject>* GetTypeInfo() const { return &sTypeInfo; }
    virtual const char* GetTypeName() const;
    static ClassTypeInfo<EffectObject>* GetStaticTypeInfo();
    static ClassTypeInfo<EffectObject> sTypeInfo;   // ARTIST 0x82F2FA60

    static const u16 KU_SIZEOF_CLASS_ARRAY = 64; // CgsEffectBase.h:774 (DWARF)

    // DWARF CgsEffectBase.cpp:45 xtern ClassTypeInfo<EffectObject> *[64] ClassTypeInfoArray (static member): the registry
    // StateManager::CreateEffectObject walks to its first empty slot (ARTIST 0x82FFBA10..).
    static ClassTypeInfo<EffectObject>* ClassTypeInfoArray[KU_SIZEOF_CLASS_ARRAY];
};

} // namespace Logic
} // namespace CgsSound

#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT_AT (SetMixerInputValue, header-inline)
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"  // CgsNumeric::Min / Max (SetMixerInputValue)

namespace CgsSound
{
namespace Logic
{

// DWARF CgsEffectBase.h:852. A dynamic-mixer output read through the latched DMixIO handle,
// 0.0f when none is connected; the signed result converts to f32 (extsw -> fcfid -> frsp).
inline f32 EffectBase::GetMixerOutputValue(s32 lSlotIndex, Nicotine::DMixIO::DMX_PRESET_TYPE leType) const
{
    if (mpDynamicMixIo)
        return static_cast<f32>(mpDynamicMixIo->GetDMixOutput(lSlotIndex, leType));

    return 0.0f;
}

// DWARF CgsEffectBase.h:874. A dynamic-mixer output converted to the units a RenderWare Audio
// Core voice expects (Q15 gain/depth, Q12 pitch, Hz, degrees); ARTIST 0x82680778.
inline f32 EffectBase::GetRWACMixerOutputValue(s32 lSlotIndex, Nicotine::DMixIO::DMX_PRESET_TYPE leType) const
{
    if (mpDynamicMixIo)
    {
        const s32 liOutput = mpDynamicMixIo->GetDMixOutput(lSlotIndex, leType);
        switch (leType)
        {
        case Nicotine::DMixIO::DMX_VOL:
        case Nicotine::DMixIO::DMX_DEPTH:
            return static_cast<f32>(liOutput) * 0.000030518509f;
        case Nicotine::DMixIO::DMX_PITCH:
            return static_cast<f32>(liOutput) * 0.00024414062f;
        case Nicotine::DMixIO::DMX_FREQ:
            if (liOutput > 24900)
                return 96000.0f;
            return static_cast<f32>(liOutput);
        case Nicotine::DMixIO::DMX_AZIM:
            return static_cast<f32>(liOutput) * 0.0054932479f;
        }
    }
    return 0.0f;
}

// DWARF CgsEffectBase.h:810 (assert at :812, ARTIST 0x82680650): the clamped write of a game-side mixer input
// through the latched DMixIO. Header-inline: ARTIST expands it at most callers and keeps one out-of-line copy
// (0x82680610) for the rest, so each caller makes its own inline-or-call choice.
#ifndef CGS_ARTIST_CGSEFFECTBASE_H_FILE
#define CGS_ARTIST_CGSEFFECTBASE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsEffectBase.h"
#endif
inline void EffectBase::SetMixerInputValue(int aiSlot, int aiValue)
{
    CGS_ASSERT_AT(aiSlot >= 0 && aiSlot < KI_MAX_SFX_CTLS,
        "lSlotIndex >= 0 && lSlotIndex < 32",
            CGS_ARTIST_CGSEFFECTBASE_H_FILE, 812);
    if (mpDynamicMixIo)
    {
        const s32 liClamped = CgsNumeric::Min(CgsNumeric::Max(aiValue, 0), 0x7fff);
        mpDynamicMixIo->SetDMixInput(aiSlot, liClamped);
    }
}

// DWARF CgsEffectBase.h:953, defined in the header below the classes. ARTIST reads the
// state's instance number directly, with no null test (WheelControl::UpdateDriftingRPM
// 0x826B7524: lwz 0xC(this); lwz 4).
inline s32 EffectBase::GetInstanceId() const
{
    return mpState->GetInstanceID();
}

} // namespace Logic
} // namespace CgsSound

#endif // CGS_SOUND_LOGIC_CGSEFFECTBASE_H
