#ifndef CGS_SOUND_LOGIC_CGSVOICEWRAPPER_H
#define CGS_SOUND_LOGIC_CGSVOICEWRAPPER_H

#include "types.hpp"
#include "GameShared/GameClasses/Sound/Logic/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Logic/CgsContent.h"
#include "GameShared/GameClasses/Sound/CgsMemBase.h"

namespace CgsSound
{
namespace Logic
{

// DecFIGS fixes this declaration shape; ARTIST CgsVoice.cpp fixes the state
// machine. The console object is 0x50 bytes behind 32-bit pointers.
// DWARF CgsVoice.h:264: struct VoiceWrapper : public CgsSound::MemBase. ARTIST ~VoiceWrapper
// 0x826C7E80 ends by restoring MemBase's vtable (0x820AA820), and its deleting destructor
// 0x826E0B88 frees through MemBase's allocator (0x82FFB954, DoFree).
class VoiceWrapper : public CgsSound::MemBase
{
public:
    enum E_UPDATE_STAGE
    {
        E_UPDATE_STAGE_IDLE = 0,
        E_UPDATE_STAGE_CREATE = 1,
        E_UPDATE_STAGE_CREATE_WAIT = 2,
        E_UPDATE_STAGE_CONNECT = 3,
        E_UPDATE_STAGE_WAIT = 4,
        E_UPDATE_STAGE_START = 5,
        E_UPDATE_STAGE_PLAYING = 6,
        E_UPDATE_STAGE_FINISHED = 7
    };

    struct AbstractFunctionPointer
    {
        virtual void Call(VoiceWrapper& arVoice) = 0;
    };

    // CgsVoice.h:296/798. The original helper retains a member-function pointer
    // and its target object, then invokes that pair when voice creation reaches
    // the post-initialisation stage.
    template <typename T>
    struct FunctorPointer : public AbstractFunctionPointer
    {
        typedef void (T::*Function)(VoiceWrapper&);

        // DWARF CgsVoice.h:296 lists FunctorPointer() with no source line (compiler-generated): it stores only
        // the vtable; ARTIST's TrafficHorn / TrafficSkid / InAirEffect constructors write one word (+0x88), and
        // Construct (h:798) fills the two members.
        void Construct(T* apObject, Function apFunction)
        {
            // ARTIST's SkidEffect (0x826C8D24 / 0x826C8D28) and BoostEffect (0x826CE698 / 0x826CE69C) constructors store
            // the object word before the member-function pointer: the statement order the inlined Construct keeps.
            mpObject = apObject;
            mpFunctionPointer = apFunction;
        }
        virtual void Call(VoiceWrapper& arVoice)
        {
            if (mpObject && mpFunctionPointer)
                (mpObject->*mpFunctionPointer)(arVoice);
        }

        Function mpFunctionPointer;
        T* mpObject;
    };

    struct CreateParams
    {
        CreateParams() { Clear(); }
        void Clear()
        {
            mpLogicModule = 0;
            mpOnPostInit = 0;
            mFactoryName = 0;
            mVoiceSpecName = 0;
            mpContent = 0;
            mContentSpecName = 0;
            mSlotName = 0;
            mSendName = 0;
            mSubMixVoiceID = 0;
            mReverbSendName = 0;
            mReverbSubMixVoiceID = 0;
            miSendIndex = -1;
        }

        Module* mpLogicModule;
        AbstractFunctionPointer* mpOnPostInit;
        Command::QueueElement mFactoryName;
        Command::QueueElement mVoiceSpecName;
        const Content* mpContent;
        Command::QueueElement mContentSpecName;
        Command::QueueElement mSlotName;
        Command::QueueElement mSendName;
        Command::QueueElement mSubMixVoiceID;
        Command::QueueElement mReverbSendName;
        Command::QueueElement mReverbSubMixVoiceID;
        s32 miSendIndex;
    };

    // DWARF CgsVoice.h:724: the call list is Voice::Voice, Handle<Voice>::Handle, CreateParams::CreateParams,
    // Prepare (header-inline, h:741), CreateParams::Construct, Handle<Content>::Handle. ARTIST's out-of-line copy
    // 0x826ADA10 initialises mCreateParams / mVoice / mContent as members and then runs Prepare's store set
    // (+0x4C, +0x44, +0x48, then the CreateParams words), the same set VoicePoolBase::Prepare emits per slot.
    VoiceWrapper() : mCreateParams(), mVoice(), mContent()
    {
        Prepare();
    }
    virtual ~VoiceWrapper();

    void Create(const CreateParams& arCreateParams);
    void Play(u32 au32OptionalPlayParam);
    void Stop();
    void Update();
    void Release();

    // DWARF CgsVoice.h:859 / :871: header-inline members of VoiceWrapper (ARTIST has no out-of-line copy of either; every
    // caller, e.g. SpeechEffect::UpdateVoiceParams 0x826BCBD4 / 0x826BCC04, tests the voice object and calls Voice::SetParameter /
    // SetGain itself).
    void SetGain(u32 au32SendIndex, f32 af32Gain, const u32* apSendName)
    {
        if (mVoice.IsCreated())
            mVoice.SetGain(au32SendIndex, af32Gain, apSendName);
    }
    f32 GetGain(const s32* apSendName) const;
    void SetParameter(s32 as32ParamIndex, f32 af32Value, const u32* apParamName)
    {
        if (mVoice.IsCreated())
            mVoice.SetParameter(static_cast<u32>(as32ParamIndex), af32Value, apParamName);
    }

    // DWARF's signatures take the name by reference (`Partial::Name &`, CgsVoice.h:374 / :380) and Voice's take it by value: the
    // by-value copy is made inside the inlined body, after the voice test (ARTIST 0x826BCBD4..0x826BCC00: test, then load the
    // name word into the stack slot, then the call), which a caller passing `&localCopy` cannot reproduce.
    void SetGain(u32 au32SendIndex, f32 af32Gain, const CgsSound::Playback::Name& arSendName)
    {
        if (mVoice.IsCreated())
        {
            const u32 luSendName = arSendName.GetValue();
            mVoice.SetGain(au32SendIndex, af32Gain, &luSendName);
        }
    }
    void SetParameter(s32 as32ParamIndex, f32 af32Value, const CgsSound::Playback::Name& arParamName)
    {
        if (mVoice.IsCreated())
        {
            const u32 luParamName = arParamName.GetValue();
            mVoice.SetParameter(static_cast<u32>(as32ParamIndex), af32Value, &luParamName);
        }
    }

    Voice& GetVoice() { return mVoice; }
    const Voice& GetVoice() const { return mVoice; }
    bool HasLiveVoice() const { return mVoice.GetVoiceObject() != 0; }
    E_UPDATE_STAGE GetUpdateStage() const { return meUpdateStage; }
    s32 GetState() const { return static_cast<s32>(meUpdateStage); }
    void SetState(s32 as32Stage)
    {
        meUpdateStage = static_cast<E_UPDATE_STAGE>(as32Stage);
    }
    // ⛔ CORRECTED 2026-09-16. This used to read `meUpdateStage != E_UPDATE_STAGE_IDLE`,
    // which reports a FINISHED wrapper as ALIVE. The console inlines IsAlive() at
    // 0x826F79FC (inside PresentationEffect::Play, guarding the assert whose string is
    // .rdata 0x820B7840 == "!lpVoice->mVoice.IsAlive()" -- so the source itself names
    // the function being inlined):
    //     826F79FC  lwz  r11, 0x48(r27)     ; meUpdateStage
    //     826F7A00  cmpwi r11, 7            ; E_UPDATE_STAGE_FINISHED
    //     826F7A04  beq  -> result = 0
    //     826F7A08  cmpwi r11, 0            ; E_UPDATE_STAGE_IDLE
    //     826F7A0C  li   r11, 1
    //     826F7A10  bne  -> result = 1
    //     826F7A14  mr   r11, r30 (== 0)
    // i.e. BOTH terminal stages are dead, not just IDLE.
    bool IsAlive() const
    {
        return meUpdateStage != E_UPDATE_STAGE_FINISHED &&
               meUpdateStage != E_UPDATE_STAGE_IDLE;
    }
    bool IsPlaying() const { return meUpdateStage == E_UPDATE_STAGE_PLAYING; }
    const CreateParams& GetCreateParams() const { return mCreateParams; }
    u32 GetOptionalParam() const { return mu32OptionalPlayParam; }

    // DWARF CgsVoice.h:741 (header-inline; ARTIST has no function of this name). Resets the deferred state
    // without releasing handles: the store set VoicePoolBase::Prepare emits per slot (0x826B65CC..0x826B6604).
    bool Prepare()
    {
        mbPlay = false;
        mu32OptionalPlayParam = 0;
        meUpdateStage = E_UPDATE_STAGE_IDLE;
        mCreateParams.Clear();
        return true;
    }

private:
    CreateParams mCreateParams;             // X360 +0x04
    Voice mVoice;                           // X360 +0x34
    Content::ContentHandle mContent;        // X360 +0x40 (one Playback::Content pointer)
    u32 mu32OptionalPlayParam;              // X360 +0x44
    E_UPDATE_STAGE meUpdateStage;           // X360 +0x48
    bool mbPlay;                            // X360 +0x4c
};

} // namespace Logic
} // namespace CgsSound

#endif
