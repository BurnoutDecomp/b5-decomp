#ifndef GAMESOURCE_DIRECTOR_UTILS_BRN_DIRECTOR_EFFECT_TRIGGER_H
#define GAMESOURCE_DIRECTOR_UTILS_BRN_DIRECTOR_EFFECT_TRIGGER_H
#ifndef CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE
#define CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorEffectTrigger.h"
#endif
#include "types.hpp"
#include <cstring>                                        // strcmp / strlen
#include "GameShared/GameClasses/Containers/CgsArray.h"   // Array<T,N> (the 100-slot hook table)
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT (the current-effect tripwires)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Gui/PFX/BrnGuiPFXHooks.h"            // BrnGui::KI_MAX_PFX_ID_LENGTH (Set's tripwire)

// ============================================================================
// GameSource/Director/Utils/BrnDirectorEffectTrigger.h
//
// The director's camera-PFX-hook trigger vocabulary: the HookNameStringWrapper value type,
// the EffectInterface enumeration of live hooks, and the BrnDirector::Camera namespace free
// functions the arbitrator states call to request / stop a camera post-FX hook on a camera.
//
// Reconstructed from the original declarations plus the attested behaviour of the free
// functions BrnDirector::Camera::EnsureEffectIsPlaying, BrnDirector::Camera::StopCurrentEffect
// and BrnDirector::HookNameStringWrapper::Set.
// DECLARATION-ONLY: the per-TU `cl /c` gate does not link, so the bodies (which live with the
// EffectTrigger / Camera TUs) are not needed here. ArbStateRoaming #includes this to request
// its per-event hooks (Smash / Billboard / Checkpoint / Wrecked / Race_Day / Damage_Crit).
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    // BrnGui::KI_MAX_PFX_ID_LENGTH (the console asserts strlen <= 0x20), so a hook name is at
    // most 33 bytes incl. the NUL (the original types it `typedef char[33] HookNameString`).
    struct HookNameStringWrapper
    {
        char mHookNameString[33];   // +0x00

        // BODIED 2026-08-01 (was declaration-only; it was one of the camera wave's unresolved
        // externals, pulled in by Camera::EnsureEffectIsPlaying).
        // HEADER INLINE by rule: the function's own two tripwires name THIS HEADER as their
        // home, so it is defined here rather than emitted out of line. Attested behaviour,
        // in order:
        //   assert lpcName != NULL
        //   assert strlen(lpcName) <= 0x20
        //   StrCpy with size 32 (_compile/BrnDirectorUnity.cpp:94, ARTIST 0x821F1738).
        void Set(const char* lpcName)
        {
            CGS_ASSERT_AT(lpcName != NULL, "lpcName != NULL", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 54);                              // 1st
            CGS_ASSERT_AT(strlen(lpcName) <= BrnGui::KI_MAX_PFX_ID_LENGTH,
                       "strlen(lpcName) <= BrnGui::KI_MAX_PFX_ID_LENGTH", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 55);               // 2nd
            CgsCore::StrCpy(mHookNameString, BrnGui::KI_MAX_PFX_ID_LENGTH, lpcName);
        }

        // User-defined copy-assign routed through Set (GROWN by the
        // Array<HookNameStringWrapper,100> instantiation TU: its Append assigns the new
        // slot through the Set symbol -- the string sits at offset 0, so the strcpy-shaped
        // operator= and Set(const char*) fold into one function in the original build).
        HookNameStringWrapper& operator=(const HookNameStringWrapper& lrRhs)
        {
            Set(lrRhs.mHookNameString);
            return *this;
        }

        // All four are declared (and so defined) IN THIS HEADER by the original.
        // BODIED 2026-08-01: they were declaration-only, and the pair taking `const char*` is
        // already used by BrnDirectorEffectTrigger.cpp's RegisterStopping*EffectWithName and
        // (inlined) by Camera::EnsureEffectIsPlaying / EffectInterface::HookExists. Every
        // console site performs the same open-coded byte compare that `strcmp(a,b) == 0`
        // compiles to (e.g. inside EnsureEffectIsPlaying).
        bool operator==(const HookNameStringWrapper& lrRhs) const
        {
            return strcmp(mHookNameString, lrRhs.mHookNameString) == 0;
        }
        bool operator==(const char* lpcName) const
        {
            return strcmp(mHookNameString, lpcName) == 0;
        }
        bool operator!=(const HookNameStringWrapper& lrRhs) const { return !(*this == lrRhs); }
        bool operator!=(const char* lpcName) const               { return !(*this == lpcName); }
    };

    // The set of camera-PFX hooks currently live this frame (the SharedInfo's
    // mpEffectInterface). Formerly a minimal accessor slice; upgraded to the real class
    // shape from the original declarations when its own TU landed the hook-registration
    // Update. Console layout (documented; access BY NAME):
    // maHookNames data +0x000..+0xCE3 with the Array count word at +0xCE4 (3300 ==
    // 100*33 -- the trailing-count CgsArray shape), muRequestedPostFxId +0xCE8, the two
    // blends +0xCEC/+0xCF0, the two current names +0xCF4/+0xD15, then the four flag
    // bytes mbGotHooks +0xD36 / mbHasCurrentEffectName +0xD37 (the ArbStateRankUp gate
    // byte) / mbHasCurrentBackgroundEffectName +0xD38 / mbHasCurrentEffectId +0xD39.
    struct EffectInterface
    {
        // Its own ledger function (declaration-only here).
        void Construct();

        // In the EffectTrigger TU -- register this frame's hook-name
        // enumeration: clear the table, wrap+append each name (asserting non-NULL), and
        // latch mbGotHooks; the out-flag asks the caller to (re)enumerate when the
        // hooks are still missing.
        void Update(s32 liNumHooks, const char* const* lapHookNames,
                    bool* lpbRequestEnumerationOut);

        // Its own ledger function (declaration-only here).
        void Update(bool* lpbRequestEnumerationOut);

        // Their own ledger functions (declaration-only).
        s32 GetNumHooks() const;
        const char* GetHookName(s32 liIndex) const;

        // BODIED 2026-08-01 in BrnDirectorEffectTrigger.cpp (the walk is in that banner).
        bool HookExists(const char* lpcName) const;

        // True when an effect hook is currently requested (the byte at +0xD37).
        bool HasCurrentEffectName() const { return mbHasCurrentEffectName; }

        // DWARF h:112. Its users compare through HookNameStringWrapper's == / != (the same strcmp).
        const HookNameStringWrapper& GetCurrentEffectName() const
        {
            CGS_ASSERT_AT(mbHasCurrentEffectName, "HasCurrentEffectName()", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 112);   // non-gating
            return mCurrentEffectName;
        }

        // Their own ledger functions (declaration-only here).
        f32 GetCurrentEffectBlendAmount() const;
        bool HasCurrentBackgroundEffectName() const;
        const HookNameStringWrapper& GetCurrentBackgroundEffectName() const;
        f32 GetCurrentBackgroundEffectBlendAmount() const;
        void RegisterStartingEffectWithName(const HookNameStringWrapper& lrName, f32 lfBlend);
        void RegisterStoppingEffectWithName(const HookNameStringWrapper& lrName);
        void RegisterStoppingBackgroundEffectWithName(const HookNameStringWrapper& lrName);
        // DWARF :119. NO standalone console symbol: its one site is INLINED in MainDirector::Update's
        // post-FX id bookkeeping as three stores on the director's interface (this + 0x33C90) --
        //   0x822750DC  stb r28(=0), 0xD37   mbHasCurrentEffectName = false
        //   0x822750E0  stb r27(=1), 0xD39   mbHasCurrentEffectId   = true
        //   0x822750E4  stw r10,     0xCE8   muRequestedPostFxId    = the id
        // -- the id-form mirror of RegisterStartingEffectWithName (which drops the id form and
        // raises the name form). BODIED 2026-09-24 (crash parity FX-DIRECTOR) with that site.
        void RegisterStartingEffectWithId(u32 luEffectId)
        {
            mbHasCurrentEffectName = false;
            mbHasCurrentEffectId   = true;
            muRequestedPostFxId    = luEffectId;
        }

        // BODIED 2026-08-01 in BrnDirectorEffectTrigger.cpp -- the console INLINES it at its
        // only caller, BackgroundEffectRequest::RegisterAndUpdateRequest, and that is where
        // the three stores were read from.
        void RegisterStartingBackgroundEffectWithName(const HookNameStringWrapper& lrName, f32 lfBlend);

        // ---- the effect-ID trio (header inlines) ----------------------------------------
        // BODIED 2026-08-01. All three are inlined by the console; the one function that reads
        // all three in one place is Camera::StopCurrentEffect, which:
        //     reads the flag byte at +0xD39 -> mbHasCurrentEffectId
        //     reads the word at +0xCE8      -> the current effect id (muRequestedPostFxId)
        //     materialises the constant 0x7BEC6 == 507078, the value it BOTH compares against
        //                                     and writes back as "no effect"
        // i.e. the null-effect id is a literal, not a member. (Note the original's member name
        // for +0xCE8 is muRequestedPostFxId -- the interface stores the requested id and the
        // getter's original name is GetCurrentEffectId; same word.)
        bool HasCurrentEffectId() const { return mbHasCurrentEffectId; }
        // The +0xD36 byte, read inline by MainDirector::PostGuiUpdate @0x82236F88's else-arm
        // (`*(this + 218166) = *(this + 215494) == 0` -- keep asking for an enumeration
        // until the hooks have arrived).
        bool HasGotHooks() const { return mbGotHooks; }
        u32  GetCurrentEffectId() const { return muRequestedPostFxId; }
        u32  GetNullEffectId() const    { return 507590u; }   // 0x7BEC6

    private:
        CgsContainers::Array<HookNameStringWrapper, 100> maHookNames;             // +0x000 (count at +0xCE4)
        u32                   muRequestedPostFxId;                  // +0xCE8
        f32                   mfCurrentEffectBlendAmount;           // +0xCEC
        f32                   mfCurrentBackgroundEffectBlendAmount; // +0xCF0
        HookNameStringWrapper mCurrentEffectName;                   // +0xCF4
        HookNameStringWrapper mCurrentBackgroundHookName;           // +0xD15
        bool                  mbGotHooks;                           // +0xD36
        bool                  mbHasCurrentEffectName;               // +0xD37
        bool                  mbHasCurrentBackgroundEffectName;     // +0xD38
        bool                  mbHasCurrentEffectId;                 // +0xD39
    };

    // ------------------------------------------------------------------------
    // BackgroundEffectRequest (ADDITIVE GROW: its class TU) -- a pending
    // background camera-PFX request (the hook name + blend a director state
    // stages, applied against the live EffectInterface each frame). Both of its
    // assert tripwires name this header as its home. Console layout:
    // the leading HookNameStringWrapper (the request IS passable as the name),
    // mfBlendAmount @+0x24, mbStartRequested @+0x28, mbStopRequest @+0x29
    // (FLAG: the two flag names are inferred from HasBackgroundStartRequest()).
    // ------------------------------------------------------------------------
    struct BackgroundEffectRequest
    {
        // DWARF BrnDirectorEffectTrigger.h:216 (a header member; CameraEffects::Clear, BrnCameraEffects.cpp:118,
        // lists it among its calls). ARTIST keeps no out-of-line copy: Camera::Construct 0x82255E68 expands its two
        // stores (0x82255EE0 `stb 0, 0x78`, 0x82255EE4 `stb 0, 0x50`), the start flag and the hook name's first byte.
        void Construct()
        {
            mbStartRequested = false;
            mHookName.mHookNameString[0] = 0;
        }

        // The first tripwire's asserted condition -- a start request that is not a stop.
        bool HasBackgroundStartRequest() const { return mbStartRequested && !mbStopRequest; }
        // DWARF h:247: a request that is a stop.
        bool HasBackgroundStopRequest() const { return mbStartRequested && mbStopRequest; }

        // DWARF h:241 / :250, `char (&)[33]`: ARTIST 0x823A7950 (assert line 246) and 0x823A7A40 (line 255).
        const char (&GetBackgroundStartRequestHookName() const)[33]
        {
            CGS_ASSERT_AT(HasBackgroundStartRequest(), "HasBackgroundStartRequest()", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 246);
            return mHookName.mHookNameString;
        }
        const char (&GetBackgroundStopRequestHookName() const)[33]
        {
            CGS_ASSERT_AT(HasBackgroundStopRequest(), "HasBackgroundStopRequest()", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 255);
            return mHookName.mHookNameString;
        }

        // Body in BrnDirectorEffectTrigger.cpp -- the staged blend, guarded by that
        // same tripwire.
        f32 GetBackgroundStartRequestBlendAmount() const;

        // Body in BrnDirectorEffectTrigger.cpp -- apply
        // the pending request against the live interface.
        void RegisterAndUpdateRequest(EffectInterface* lpEffectInterface);

        HookNameStringWrapper mHookName;         // +0x00 (the request's hook name)
        f32                   mfBlendAmount;     // +0x24
        bool                  mbStartRequested;  // +0x28
        bool                  mbStopRequest;     // +0x29
    };

    namespace Camera
    {
        struct Camera;

        // BODIED 2026-08-01 in BrnDirectorEffectTrigger.cpp (see the walk in the banner
        // there). Drop this frame's start/stop-hook request and the requested
        // post-FX id on lrCamera, then re-request the named camera-PFX hook at the given
        // blend UNLESS it is already the EffectInterface's live hook at exactly that blend.
        // Used for the Car_Reset / Race_Day / Damage_Crit / Smash_Effect / Wrecked hooks and
        // by ArbStateCarSelect for the junkyard fade-outs.
        // SIGNATURE RECOVERED FROM THE ATTESTED CALLS: Camera&, const EffectInterface&,
        // const char*, f32 -- matching the committed order below.
        void EnsureEffectIsPlaying(Camera& lrCamera, const EffectInterface& lrSource,
                                   const char* lpcHook, f32 lfBlend);

        // Stop whatever camera-PFX effect is currently requested on lrCamera (the
        // default each frame unless an event re-requests one). Consults the EffectInterface to
        // decide whether a stop-hook or a background-effect clear is needed.
        void StopCurrentEffect(Camera& lrCamera, const EffectInterface& lrSource);

        // BODIED 2026-09-12 in BrnDirectorEffectTrigger.cpp (see the walk in the
        // banner there). Ensure NO camera-PFX hook by the given name is left playing on
        // lrCamera: drop a pending start-hook request for that name, then -- unless a request is
        // still standing -- ask for the hook to be stopped by name when it is the interface's
        // live effect. The complement of EnsureEffectIsPlaying. The online-race-intro arbitrator
        // state (BrnArbStateOnlineRaceIntro::Update epilogue) calls it with "BlackFadeIn_Quick"
        // while the game says the intro may use the result bars.
        void EnsureEffectIsStopped(Camera& lrCamera, const EffectInterface& lrSource,
                                   const char* lpcHook);

        // The console inlines this RESET-then-request into ArbStateOnlineCarSelect::Update's
        // SELECTING_LIVERY arm and ArbStateOnlineRaceIntro::Update's epilogue: it first clears
        // the prior request state (the start-hook latch, the stop-hook latch and the requested
        // post-FX id), then sets the new start-hook name + blend and re-latches "has start
        // hook". This is the RequestStartEffectHook variant that re-arms the start hook from a
        // clean state (used for the "BlackFadeIn_Quick" fade). De-inlined here to a named call;
        // BODIED 2026-09-12 in BrnDirectorEffectTrigger.cpp.
        void RequestStartEffectHookReset(Camera& lrCamera, const char* lpcHook, f32 lfBlend);
    }
}

namespace BrnDirector {
    // Non-gating guard, then the staged blend.
    inline f32 BackgroundEffectRequest::GetBackgroundStartRequestBlendAmount() const
    {
        CGS_ASSERT_AT(HasBackgroundStartRequest(), "HasBackgroundStartRequest()", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 249);   // non-gating
        return mfBlendAmount;
    }

    // Apply the pending request against the live interface: a stop request stops the
    // named background hook; a start request registers it (the console inlines
    // RegisterStartingBackgroundEffectWithName's three stores).
    // NOTE (attested): the pending flag clears ONLY when the hook does NOT exist yet --
    // an applied request stays pending and re-applies each frame.
    inline void BackgroundEffectRequest::RegisterAndUpdateRequest(EffectInterface* lpEffectInterface)
    {
        CGS_ASSERT_AT(lpEffectInterface != 0,
            "lpEffectInterface != NULL", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 361 /* ARTIST 0x82232EB8 */);


        if (mbStartRequested)
        {
            if (mbStopRequest)
            {
                if (lpEffectInterface->HookExists(mHookName.mHookNameString))
                {
                    lpEffectInterface->RegisterStoppingBackgroundEffectWithName(mHookName);
                    return;
                }
            }
            else
            {
                if (lpEffectInterface->HookExists(mHookName.mHookNameString))
                {
                    lpEffectInterface->RegisterStartingBackgroundEffectWithName(mHookName, mfBlendAmount);
                    return;
                }
            }
            mbStartRequested = false;
        }
    }

// The tripwire (non-gating), then the blend.
inline f32 EffectInterface::GetCurrentEffectBlendAmount() const
{
    CGS_ASSERT_AT(mbHasCurrentEffectName,
        "HasCurrentEffectName()", CGS_ARTIST_BRNDIRECTOREFFECTTRIGGER_FILE, 115 /* ARTIST 0x821F1840 */);   // non-gating
    return mfCurrentEffectBlendAmount;
}
}

#endif // GAMESOURCE_DIRECTOR_UTILS_BRN_DIRECTOR_EFFECT_TRIGGER_H
