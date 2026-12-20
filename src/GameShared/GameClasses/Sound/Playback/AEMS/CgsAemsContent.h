#ifndef CGS_SOUND_PLAYBACK_AEMS_CGSAEMSCONTENT_H
#define CGS_SOUND_PLAYBACK_AEMS_CGSAEMSCONTENT_H

#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"             // CgsSound::Playback::Content / Factory / ContentSpec
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"               // Slot / PlayerVoice / ISlotImplementation
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsPlayerVoice.h" // concrete AEMS player voice
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacContent.h" // ContentLoader<T> + CgsResource::BinaryFileResource
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/Csis/CsisSystem.h"
#include "SDKs/EATech/include/snd/sndaems.h"

// The original path of this header as ARTIST's assert strings spell it (the in-class bodies below).
#define CGS_ARTIST_CGSAEMSCONTENT_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/AEMS/CgsAemsContent.h"

// =============================================================================
// CgsSound::Playback::AemsContentSlot
//   GameShared/GameClasses/Sound/Playback/aems/CgsAemsContent.h (DWARF home) +
//   GameShared/GameClasses/Sound/Playback/aems/CgsAemsContent.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. AemsContentSlot is the AEMS bank's
// ISlotImplementation: it routes a Slot's play/stop/update through the bank's
// AemsPlayerVoice. This home models the slot's polymorphic surface (its three
// virtual overrides) and the un-homed collaborator types BY NAME so the three
// boot-trace functions in this TU body cleanly:
//   AemsContentSlot::DoPlay          @ 0x826DAFF0
//   AemsContentSlot::DoStop          @ 0x826DB008
//   AemsContentSlot::DoUpdatePlaying @ 0x826DAFE8
//
// FLAG (collaborators are MINIMAL, un-homed elsewhere): Slot, PlayerVoice,
// Content, System and ISlotImplementation are large engine types with their own
// DWARF homes (CgsVoice.h, CgsPlayerVoice.h, CgsContent.h, CgsSystem.h). Here only
// the polymorphic-base shape and the collaborator references the overrides touch
// are modelled; the full surfaces are reconstructed in their own TUs.
//
// FLAG (AemsPlayerVoice forwarders are CROSS-TU): the overrides downcast the
// PlayerVoice& to AemsPlayerVoice& and tail-call AemsPlayerVoice::Play(u32) /
// Stop() / Update(f32). Those member bodies live in their own (not-yet-done)
// AemsPlayerVoice TUs; here they are DECLARED (extern) and resolved at link/
// consolidation time -- NOT defined here.
//
// FLAG (the +0x80 playback flag, layout DEFERRED): DoPlay sets bit-1 of a byte at
// AemsPlayerVoice+0x80 (X360: `lbz r11,0x80(r5); ori r11,r11,2; stb`). Bit value 2
// is E_PLAYBACK_STATE_PLAYING (CgsVoice.h EPlaybackState). The exact named member
// at +0x80 sits inside the deep, un-homed Voice -> GenericRwacVoice ->
// AemsPlayerVoice layout. To keep member access BY NAME (no raw-offset cast), this
// home models that byte as a named playback-flags member on a MINIMAL
// AemsPlayerVoice and exposes a named mutator; its true layout slot is DEFERRED to
// the AemsPlayerVoice keystone TU and is intentionally NOT offset-asserted.
// =============================================================================

namespace CgsSound
{
namespace Playback
{

// CgsAemsContent.h (DecFIGS): CSIS class/interface descriptor content. ARTIST
// DoOnPostLoad/DoOnPreUnload subscribe the loaded MOIR image with Csis::System.
struct CsisContent : public Content
{
    // DWARF CgsAemsContent.cpp:39 / :42 -- the CSIS content class and type names (ARTIST 0x82C657B8 / 0x82C657E8 ->
    // .bss 0x830082A0 / 0x830082A4); GenericAemsFactory::DoCreateContent compares the type.
    static const Name SK_CONTENT_CLASS;
    static const Name SK_CONTENT_TYPE;

    // DWARF CgsAemsContent.h:46, in-class (ARTIST inlines it into FactoryNew<CsisContent>
    // 0x826DD888 and keeps no copy).
    CsisContent(Factory& arFactory, const ContentSpec& akrSpec, u32 au32Ident)
        : Content(arFactory, akrSpec, au32Ident),
          mLoader(),
          mpCsisData(0)
    {
    }
    virtual ~CsisContent();

protected:
    // The overrides are in-class bodies of the original header: DWARF homes DoLoad .. DoGetData at
    // CgsAemsContent.h:56..59 and DoOnPostLoad / DoOnPreUnload at :64 / :81, and ARTIST's asserts
    // in the last two name this header (lines 68/70/76 and 83/88; 0x826D9CF0, 0x826D9C58).
    virtual bool  DoLoad() { return mLoader.Load(*this, GetContentSpec()); }       // :56
    virtual bool  DoUnload() { return mLoader.Unload(*this, GetContentSpec()); }   // :57
    virtual void  DoUpdate(f32 /*af32Dt*/) { mLoader.Update(*this, GetContentSpec()); } // :58
    virtual void* DoGetData() { return mLoader.GetData(); }                        // :59

    // :64. GetData is called first and the member tested before it is overwritten (0x826D9D04..0x826D9D40).
    virtual bool  DoOnPostLoad()
    {
        void* lpData = Content::GetData(E_CONTENT_STATE_LOADING);
        CGS_ASSERT_AT(0 == mpCsisData, "0 == mpCsisData", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 68);
        mpCsisData = lpData;
        CGS_ASSERT_STREAM_AT(mpCsisData != 0, "Ran out of memory trying to load some CSIS data.",
                             CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 70);
        const s32 lResult = Csis::System::Subscribe(static_cast<Csis::SystemContent*>(mpCsisData));
        CGS_ASSERT_AT(Csis::RESULT_OK == lResult, "Csis::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 76);
        return true;
    }

    // :81
    virtual bool  DoOnPreUnload()
    {
        CGS_ASSERT_AT(mpCsisData != 0, "mpCsisData", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 83);
        const s32 lResult = Csis::System::Unsubscribe(static_cast<Csis::SystemContent*>(mpCsisData));
        CGS_ASSERT_AT(Csis::RESULT_OK == lResult, "Csis::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 88);
        mpCsisData = 0;
        return true;
    }

private:
    ContentLoader<CgsResource::BinaryFileResource> mLoader;
    void* mpCsisData;
};

// =============================================================================
// CgsSound::Playback::AemsContent  (CgsAemsContent.h:115 DWARF home)
//
// The AEMS bank's concrete Content. `: public Content` (CgsContent.h) carrying a
// single ContentLoader<CgsResource::BinaryFileResource> mLoader at object +0x20
// (DWARF CgsAemsContent.h:189) -- the SAME Content+ContentLoader layout as the two
// generic-RWAC contents in CgsGenericRwacContent.h. The remaining members
// (miAemsBankHandle, mbRemoveBegun, mpAemsData -- CgsAemsContent.h:190..192) are
// trivially destructible and do not appear in the dtor asm.
//
// The TU here is the compiler-synthesized vector-deleting destructor @ 0x826DA150:
//   *this = vtable;                                  // off_820B54DC
//   v4 = *(this+44); if (v4) *(v4+16) = *(this+48);  // unlink mLoader.mpResource
//   v5 = *(this+48); if (v5) *(v5+12) = *(this+44);  //   BaseResourcePtr alias ring
//   *(this+44) = this+32; *(this+48) = this+32;      // re-self-link the ring
//   CgsSound::Playback::Content::~Content(this);     // base dtor
//   if (a2 & 1) operator delete(this);               // (vector-)deleting tail
// this+32(0x20) == mLoader.mpResource; the alias links at +0x0C/+0x10 of its
// BaseResourcePtr == object +44/+48. The unlink + re-self-link IS
// CgsResource::BaseResourcePtr::~BaseResourcePtr() (@0x821F1E18), run when the
// compiler destroys mLoader.mpResource. Defining the class destructor out-of-line
// (CgsAemsContentDtor.cpp) emits that exact sequence; the body is empty because the
// member/base destructors do all the work.
//
// FLAG (method family is CROSS-TU): AemsContent's ctor, DoLoad/DoUnload/DoUpdate/
// DoGetData/DoOnPostLoad/DoOnPreUnload and AddAemsBankCallback (CgsAemsContent.h:
// 123..183) live in their own (not-yet-done) AemsContent TUs; they are DECLARED here
// (where they affect the vtable shape) and resolved at consolidation -- NOT defined.
// =============================================================================
struct AemsContent : public Content
{
    // DWARF CgsAemsContent.cpp:45 / :48 (ARTIST 0x82C65818 / 0x82C65848 -> .bss 0x8300860C / 0x83005F28).
    static const Name SK_CONTENT_CLASS;
    static const Name SK_CONTENT_TYPE;

    // DWARF CgsAemsContent.h:123, in-class: ARTIST's inlined copy in FactoryNew<AemsContent>
    // (0x826DD950) stores only mpAemsData (+0x50) after the loader; miAemsBankHandle and
    // mbRemoveBegun are left as allocated.
    AemsContent(Factory& aFactory, const ContentSpec& aSpec, u32 au32Ident)
        : Content(aFactory, aSpec, au32Ident),
          mLoader(),
          mpAemsData(0)
    {
    }
    virtual ~AemsContent();                                                     // :129

protected:
    // In-class bodies of the original header (DWARF decl lines :133..:183; ARTIST's asserts name this
    // header at 145/147/150, 161 and 174: 0x826D9FC0, 0x826D9EF0).
    virtual bool  DoLoad() { return mLoader.Load(*this, GetContentSpec()); }       // :133
    virtual bool  DoUnload() { return mLoader.Unload(*this, GetContentSpec()); }   // :134
    virtual void  DoUpdate(f32 /*af32Dt*/) { mLoader.Update(*this, GetContentSpec()); } // :135
    virtual void* DoGetData() { return mLoader.GetData(); }                        // :136

    // :141. As CsisContent::DoOnPostLoad, with no early return on a failed bank add (the assert at
    // :150 is the only handling: ARTIST goes straight to `mbRemoveBegun = false; return true`).
    virtual bool  DoOnPostLoad()
    {
        void* lpData = Content::GetData(E_CONTENT_STATE_LOADING);
        CGS_ASSERT_AT(0 == mpAemsData, "0 == mpAemsData", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 145);
        mpAemsData = lpData;
        CGS_ASSERT_STREAM_AT(mpAemsData != 0, "Ran out of memory trying to load some AEMS data.",
                             CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 147);
        miAemsBankHandle = SNDAEMS_addmodulebank(mpAemsData, 0, 0, &AemsContent::AddAemsBankCallback);
        CGS_ASSERT_AT(miAemsBankHandle > 0, "miAemsBankHandle > 0", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 150);
        mbRemoveBegun = false;
        return true;
    }

    // :155. One if/else: a begun removal waits for IsModuleBankRemoved, otherwise it is started; every
    // other path returns false (0x826D9F04..0x826D9FB8).
    virtual bool  DoOnPreUnload()
    {
        if (mbRemoveBegun)
        {
            if (Snd9::Aems::IsModuleBankRemoved(miAemsBankHandle))
            {
                CGS_ASSERT_AT(mpAemsData != 0, "mpAemsData", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 161);
                mpAemsData = 0;
                return true;
            }
        }
        else
        {
            const s32 lResult = Snd9::Aems::BeginRemoveModuleBank(miAemsBankHandle);
            CGS_ASSERT_AT(0 == lResult, "Snd9::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSCONTENT_H_FILE, 174);
            mbRemoveBegun = true;
        }
        return false;
    }

    // The callback is passed to SNDAEMS_addmodulebank as a raw three-argument
    // function pointer.  DecFIGS' mangled symbol has no hidden `this` argument and
    // its body is the one-instruction `return pBank`, so it is static.
    static void* AddAemsBankCallback(void* apData, int /*aiArg1*/, int /*aiArg2*/) { return apData; } // :183

private:
    ContentLoader<CgsResource::BinaryFileResource> mLoader; // :189  (object +0x20)
    int   miAemsBankHandle;                                 // :190
    bool  mbRemoveBegun;                                    // :191
    void* mpAemsData;                                       // :192
};

// CgsAemsContent.h:200 (DWARF): AemsContentSlot : public ISlotImplementation.
struct AemsContentSlot : public ISlotImplementation
{
    // DWARF CgsAemsContent.cpp:54 (ARTIST 0x82C65878 -> .bss 0x83005FB0).
    static const Name SK_SLOT_CLASSNAME;

    // that TU @ 0x826DAFF0.
    virtual bool DoPlay(const Slot& aSlot, PlayerVoice& aVoice, Content& aContent, u32 au32Param);
    // that TU @ 0x826DB008.
    virtual bool DoStop(const Slot& aSlot, PlayerVoice& aVoice, Content& aContent);
    // that TU @ 0x826DAFE8.
    virtual bool DoUpdatePlaying(System* apSystem, const Slot& aSlot, PlayerVoice& aVoice,
                                 Content& aContent, f32 af32Dt);
};

} // namespace Playback
} // namespace CgsSound

#endif // CGS_SOUND_PLAYBACK_AEMS_CGSAEMSCONTENT_H
