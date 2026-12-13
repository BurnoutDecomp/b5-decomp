#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHandler.h"    // CgsGui::AptDataHandler (mAptDataHandler @ +12)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // CgsGui::AptRenderHandler (mRenderHandler)
#include "rw/rwcore_structs.h"                                                 // rw::RGBA (Construct alt-colour table)

// Apt SDK opaque/value types the host callback families' signatures reference (so the
// declarations below match the gAptFuncs slot prototypes in Apt.h exactly). Apt.h forward-
// declares AptValue / AptSavedInputRecord / AptSysClock and aliases AptGetBytesEnum / the
// movie-clip handle, which is all these callback signatures need (none deref them here).
#include "SDKs/EATech/include/Apt/Apt.h"
#include "SDKs/EATech/include/Apt/AptTarget.h"
#include <eathread/eathread_mutex.h>

// Forward declarations for AptAux::Construct's collaborators (passed straight through to
// AptRenderHandler::Construct; only pointers are held here).
namespace CgsGraphics    { struct TextRenderer; }
namespace CgsLanguage    { class LanguageManager; }
namespace CgsGui         { struct FontCollection; }

// =============================================================================
// CgsGui::AptAux / CgsGui::AptAuxPointer
//
// AptAux is the GUI's per-process Apt (Adobe-Flash-player) host adaptor: it owns
// the render handler the Apt engine's render callbacks draw through, installs the
// host callback table (ConstructApt @0x5BA0F8 -> gAptFuncs), and is reached from
// the render callbacks as a SINGLETON through CgsGui::AptAuxPointer::mpAptAuxInst.
//
// The 16 CgsGui::AptCallbackRender host callbacks (CgsAptCallbackRender.cpp) are the
// free functions the Apt user-function table points at; EVERY one of them dereferences
// CgsGui::AptAuxPointer::mpAptAuxInst->mRenderHandler -- so AptAux's only field in
// scope for the callback family is mRenderHandler, at the guest byte offset 0x420 the
// callbacks address it through (e.g. DrawRenderingUnit @0x5CBA30:
// `r9 = mpAptAuxInst; addi r9, r9, 0x420` == &mRenderHandler).
//
// Recovered from the PS3 External ELF (the callbacks + ConstructApt @0x5BA0F8) and
// AptAux::Construct @0x5C4B6C. LAYOUT NOTE: the real AptAux is large (mRenderHandler
// alone is ~108 KB and sits at guest +0x420 behind the apt-engine bookkeeping AptAux::
// Construct sets up). This slice models ONLY mRenderHandler -- the one member the
// render-callback family touches -- by name; the preceding apt-engine fields are
// out of scope (homed when AptAux::Construct is reconstructed). The gate compiles for a
// 64-bit host, so the guest's +0x420 offset is NOT load-bearing; the member reproduces
// the same observable state the callbacks read/write. FLAG: partial slice -- AptAux's
// apt-engine fields ahead of mRenderHandler are intentionally omitted.
// =============================================================================

namespace CgsGui
{
    class AptCommunicator;   // the AS communicator extension (CgsAptCommunicator.h)

    class AptAux
    {
    public:
        static s32 miAptAuxRenderTargetPM;
        static s32 miAptAuxUpdateTargetPM;
        static s32 miAptAuxUpdateComponentsPM;
        static s32 miAptAuxUpdateFlashComponentReservedPM;
        static s32 miAptAuxUpdateFlashComponentNonReservedPM;

        // PS3 0x5C4B6C (CgsGui::AptAux::Construct). The singleton bring-up the GUI's view
        // module calls (ViewModule::Construct @0x5C4C84 is its only xref): seed the two
        // leading state words, construct the embedded AptDataHandler (+12), construct the
        // embedded render handler (+0x420) -- which is where the render-state seeds land
        // (mpImRenderers / mpTextRenderer / mpFontCollection / the stage resolution from the
        // aspect ratio / the alt-colour AptString pool) -- publish this as the AptAux
        // singleton (AptAuxPointer::mpAptAuxInst), init the data-handler mutex, and install
        // the host callback table (ConstructApt). The render-state field seeding the
        // wave-3 slice deferred is performed by AptRenderHandler::Construct (see below); this
        // forwards its arguments straight through.
        //
        // Arguments mirror the guest prototype exactly:
        //   lpImRenderers         the active ImRendererSet (the 2D/3D renderer set)
        //   lpTextRenderer        the glyph batcher the text path drives
        //   lpLanguageManager     the language manager (held by the render handler)
        //   lpFonts               the font collection AllocateString lays text out against
        //   lfAspectRatio         the display aspect ratio folded into the stage resolution
        //   lpAlternateTextColours the alt-text-colour table the AptString pool is built with
        //   liNumAlternateColours  its entry count
        void Construct(ImRendererSet* lpImRenderers,
                       CgsGraphics::TextRenderer* lpTextRenderer,
                       CgsLanguage::LanguageManager* lpLanguageManager,
                       const FontCollection* lpFonts,
                       f32 lfAspectRatio,
                       const ::RGBA* lpAlternateTextColours,
                       s32 liNumAlternateColours);

        // X360/PS3 0x5BA0F8 (CgsGui::AptAux::ConstructApt) -- install the Apt host
        // user-function table (gAptFuncs): point every memory / debug / file / variable /
        // render / deprecated callback slot at the matching CgsGui::AptCallback* free
        // function. Reconstructed in CgsAptAux.cpp from the 40-store ConstructApt body; the
        // render-slot installs reference the CgsAptCallbackRender.cpp family this TU defines.
        void ConstructApt();

        // X360 0x82853B20 (CgsGui::AptAux::Update) -- the per-frame Apt drive: assert
        // Prepare finished, flush the component key/value store (UpdateComponents),
        // then run the engine frame pacer under the Apt mutex
        // (AptUpdateTarget(mpAptTargetInstance, liDeltaMs, -1, 16)). The X360
        // returns true (PS3 0xBAEF60 `li r3,1`, cpp:504); no caller consumes it. DWARF: Update(uint32_t lnDelta).
        // Body in CgsAptAux.cpp.
        bool Update(u32 lnDelta);

        // X360 0x82848FB8 (CgsGui::AptAux::Render) -- the per-frame Apt render drive
        // ViewModule::RenderInternal @0x82858AF8 runs: assert Prepare finished, then
        // walk the target's render tree (AptRenderTarget(mpAptTargetInstance,
        // liDeltaMs, -1) -- the elapsed ms feed the consumed render-tick bank; every
        // layer). Bracketed by the dword_82F33130 perf monitor; no mutex (the render
        // walk only READS the tree the update side committed). The X360 hard-returns
        // 1; no caller consumes it. Body in CgsAptAux.cpp.
        bool Render(u32 lnDelta);

        // X360 0x82849080 (CgsGui::AptAux::LoadFlashAnimation) -- load a movie onto a
        // GUI level: assert the name/level, format the "_level%d" target path, and hand
        // it to the engine's AptLoadAnimation. Called by
        // ViewModule::ProcessIncomingAptEvent (the play-movie view event). Body in
        // CgsAptAux.cpp; DWARF: LoadFlashAnimation(const char*, int32_t).
        void LoadFlashAnimation(const char* lpacFileName, s32 liTargetLevel);

        // X360 0x82848E50 (CgsGui::AptAux::InitializeApt) -- the keystone Apt runtime
        // bring-up AptAux::Prepare runs after AptAux::Construct: build the AptUpdate /
        // AptCreateTarget param blocks, then in order AptAllocatorInitialize ->
        // AptUpdateInitialize -> AptRenderInitialize -> AptCreateTargetInstance ->
        // AptChangeTargetInstance -> the ext-object phase (build + register the
        // AptCommunicator extension into mpAptCommunicator). Body in CgsAptAux.cpp.
        void InitializeApt();

        // X360 0x82848F70 (CgsGui::AptAux::UnInitializeApt, DWARF CgsAptAux.cpp:465) -- the shutdown mirror of
        // InitializeApt, run by Release's stage 1. Body in CgsAptAux.cpp.
        void UnInitializeApt();

        // X360 0x828503E0 / 0x828504B0. AptDataHandler and Apt engine lifecycle.
        bool Prepare(CgsMemory::HeapMalloc* lpAllocator);
        bool Release();

        // DWARF CgsAptAux.h:309, body CgsAptAux.cpp:397. Expanded in ViewModule::Destruct (no ARTIST copy).
        void Destruct();

        // X360 0x82850570 (CgsGui::AptAux::UpdateComponents) -- the per-frame component
        // flush AptAux::Update @0x82853B20 runs FIRST each frame (perfmon "AptAux - Upd
        // Comps"), BEFORE AptUpdateTarget ticks the movies (XB1 sub_1400C7090 preserves
        // the same order): assert the communicator ext object exists, then
        // AptCommunicator::UpdateAllComponents (the "UpdateAll" push to the movie AS).
        void UpdateComponents();

        // DecFIGS CgsAptAux.h:366 `AptDataHandler * GetDataHandler()`, header-inline (no .cpp body in the dumps; ARTIST's
        // AptCallbackMemory::Alloc / Free add 0xC to the instance pointer inline).
        AptDataHandler* GetDataHandler() { return &mAptDataHandler; }

        // DecFIGS CgsAptAux.h:370 `AptRenderHandler * GetRenderHandler()`, header-inline (no .cpp body in the dumps). Like
        // GetDataHandler it adds the member's offset (0x420) to the instance with no test of the instance: ARTIST's
        // render callbacks (SetBackgroundColour 0x8284AF78, GetStageWidth 0x82851E50, GetStageHeight 0x82854388) load
        // mpAptAuxInst, add 0x420 and then assert the result.
        AptRenderHandler* GetRenderHandler() { return &mRenderHandler; }

        // DecFIGS CgsAptAux.h:126 / :129 (the PS3 line table puts both bodies in the header: CgsAptAux.h:543 and :557),
        // each one a call to the render handler's own member. ARTIST keeps no out-of-line copy of either: it inlines them
        // into ViewModule's view-event 61 / 62 arms (0x8285FEF0..0x8285FF3C).
        void DebugRotateToNextFontEffect() { mRenderHandler.DebugRotateToNextFontEffect(); }
        void DebugChangeFontSpacing(f32 lfSpacing) { mRenderHandler.DebugChangeFontSpacing(lfSpacing); }

        // DecFIGS CgsAptAux.h:426; ARTIST824F8484 inlines this existing
        // communicator pointer through the actual view/AptAux owner chain.
        AptCommunicator* GetAptCommunicatorInstance() { return mpAptCommunicator; }

        // X360 0x82853C28 (CgsGui::AptAux::UpdateFlashComponent) -- mirror one component
        // (key, value) pair into the communicator's key/value store. The X360 call sites
        // (GuiComponent::FillAptViewMessage @0x828583A8 and ViewModule::
        // ProcessIncomingLanguageEvent @0x8285ED00) pass the AptAux* explicitly as the
        // first argument, so it is modelled static. Body grounded on the @0x82853C28
        // export (park retired 2026-08-07): assert the name/key/value and the
        // communicator ext object (console CgsAptAux.cpp:629/630/631/633), then
        // lbReserved selects the communicator entry -- TRUE routes through
        // AptCommunicator::UpdateComponentReserved (the reserved-variable table) under
        // the "AptAux - Upd Flsh Res" monitor (dword_82F33140); FALSE through
        // UpdateComponent (the plain key/value store) under "AptAux - Upd Flsh NRes"
        // (dword_82F3313C). So the Res/NRes perfmon split IS the reserved/non-reserved
        // component-update split, not a timer-format path. Body in CgsAptAux.cpp.
        static void UpdateFlashComponent(AptAux* lpAptAux, const char* lpacAptName,
                                         const char* lpacViewState, const char* lpacParam,
                                         bool lbReserved);

        // ---- AptAux head (guest offsets recovered from AptAux::Construct @0x5C4B6C) -------
        // The two leading state words AptAux::Construct seeds (`*a1 = 0; *(a1+4) = 3`). Their
        // meaning is owned by the apt-engine bookkeeping; only that they are set is in scope.
        s32 miState0;   // [guest +0x00] set to 0
        s32 miState4;   // [guest +0x04] set to 3
        AptTarget* mpAptTargetInstance; // [guest +0x08]

        // The embedded APT data registry/allocator front-end (Construct builds it). [guest +12]
        AptDataHandler mAptDataHandler;

        // The Apt render bridge the callback family reaches through mpAptAuxInst->mRenderHandler.
        // (Guest byte offset +0x420 == +1056; AptAux::Construct constructs it at a1+1056. The
        // x64 host offset differs because mAptDataHandler widens; the member is addressed by
        // name, so the guest offset is not load-bearing.) [guest +0x420]
        AptRenderHandler mRenderHandler;

        // The AS communicator extension object InitializeApt builds + registers
        // (AptExtObject(6) + the AptCommunicator vtable off_820E0A20 +
        // AptRegisterExtension). The guest caches it at aptaux+109664 (0x1AC60), far
        // behind the ~108KB render handler; addressed by name here. UpdateComponents
        // asserts it, UpdateFlashComponent stores through it. [guest +0x1AC60]
        AptCommunicator* mpAptCommunicator;
        EA::Thread::Mutex mAptMutex;
    };

    // The AptAux singleton handle the render callbacks resolve through. The guest holds a
    // single static AptAux* (the symbol _ZN6CgsGui13AptAuxPointer12mpAptAuxInstE); the
    // callbacks load it then add 0x420 to reach mRenderHandler. Modelled as a class with a
    // static pointer member so the call sites read exactly
    // `CgsGui::AptAuxPointer::mpAptAuxInst->mRenderHandler`.
    class AptAuxPointer
    {
    public:
        static AptAux* mpAptAuxInst;
    };

    // =========================================================================
    // The Apt host callback FAMILIES (free functions in per-family namespaces).
    //
    // These are the host functions CgsGui::AptAux::ConstructApt @0x5BA0F8 installs into
    // the gAptFuncs user-function table (Apt.h) so the Apt engine can reach the host. The
    // render + render-flag families live in CgsAptCallbackRender.h; declared here are the
    // NON-render families this TU homes (and the one trivial real callback,
    // AptCallbackMemory::Free, which forwards to the singleton's data-handler allocator).
    //
    // Signatures mirror the matching gAptFuncs slot prototypes (Apt.h) exactly, so the
    // ConstructApt install of these slots is type-correct. Declaration shape (namespace +
    // names) is from the DecFIGS DWARF (CgsAptAux.h:48..203). Each body is grounded against
    // the X360 ARTIST binary in CgsAptAux.cpp.
    //
    // NOTE on the "not implemented" callbacks: the X360 build attests these as guarded
    // not-yet-implemented entry points -- each fires an assert ("... has not been
    // implemented but is being used, please implement before utilising.") and returns a
    // null/zero result. That assert-and-return IS the faithful body (it is what the binary
    // does); it is NOT a reconstruction stub.
    // =========================================================================

    namespace AptCallbackMemory
    {
        // X360 0x828491C8. Allocate an Apt block through the singleton AptAux's embedded
        // data-handler allocator: assert the singleton is live, forward to
        // AptDataHandler::AptAlloc, then assert the result ("lpMemory != NULL").
        // (matches gAptFuncs pfnMemAlloc(size_t).)
        void* Alloc(size_t lnSize);

        // X360 0x828492A8. Free an Apt allocation through the singleton AptAux's embedded
        // data-handler allocator: assert the singleton is live, then forward to
        // AptDataHandler::AptFree(&mpAptAuxInst->mAptDataHandler, lpBlock). (matches gAptFuncs
        // pfnMemFree(void*).)
        void Free(void* lpBlock);

        // X360 0x82849358 (the pfnMemFreeSize host): tail-calls Free, dropping the size.
        void FreeSize(void* lpBlock, size_t lnSize);
    }

    namespace AptCallbackDebug
    {
        // X360 0x82849470 (gAptFuncs pfnDebugPrint). vsnprintf the varargs into a 2048-byte
        // buffer (the inlined CgsStringUtils.h:96 overflow assert), then stream it through
        // CgsDev::Log::gpDebugPrint when the debug message filter (gxMessageFilterFlags & 1) is on.
        void Print(const char* lpacFormat, ...);

        // X360 0x82849360 (gAptFuncs pfnAssertFail, +0x0C; PS3 0xB81290, DWARF names lpcExpression / lpcFile /
        // lnLine): the Apt engine's assert hook, streamed "<expression> in file <file> on line <line>".
        void AssertFail(const char* lpcExpression, const char* lpcFile, u32 lnLine);

        // X360 0x82849528 / 0x82849568. Guarded not-yet-implemented debug callbacks.
        void AddSavedInput(AptSavedInputRecord* lpRecord, s32 liCount);
        void SetScreenGrabPending(const char* lpacName);
    }

    namespace AptCallbackFile
    {
        // X360 0x828495A8 (gAptFuncs pfnFreeAnimation). Mark a loaded AptDataHeader as
        // loaded/free again: the binary stores 1 to the header state word at +0x14.
        void FreeAnimation(void* lpDataBlock);

        // ARTIST 0x8284CB38: the host retains the constant table.
        void FreeConstantTable(void* lpConstTable);

        // X360 0x828540E0 (gAptFuncs pfnOnUnload). Assert the AptAux singleton exists,
        // then ask AptCommunicator to remove the expired component registration.
        void OnUnload(AptValue* lpValue);

        // X360 0x828495B8 (gAptFuncs pfnLoadAnimationCompleted). The binary ignores
        // both name arguments, raises the partial-GC flag, then flushes queued input.
        void LoadAnimationCompleted(const char* lpacBaseName, const char* lpacTargetName);

        // X360 0x828495E0 / 0x82849620. Guarded not-yet-implemented file-progress callbacks;
        // each fires the not-implemented assert and returns 0. (gAptFuncs pfnGetBytesTotal /
        // pfnGetBytesLoaded(const char*, AptGetBytesEnum).)
        s32 GetBytesTotal(const char* lpacFileName, AptGetBytesEnum leWhich);
        s32 GetBytesLoaded(const char* lpacFileName, AptGetBytesEnum leWhich);

        // X360 0x82853E68 (gAptFuncs pfnLoadAnimation). Load a registered .apt movie: validate
        // the data handler, FindAptData(name), assert its state, then drive the faithful async
        // completion (AptCompleteAnimationAsyncLoad -> AptLoader::CompleteLoad -> Resolve ->
        // Fixup) with the header's mpAptData/mpConstData and the AptDataHeader (a5). The handle
        // is an owning by-value parameter; the native ABI passes its address in r4.
        void LoadAnimation(const char* lpcBaseName, AptFilePtr lpAsyncLoadContext);
    }


    namespace AptCallbackVariable
    {
        // X360 0x82849660 / 0x828496A0. Guarded not-yet-implemented extern-variable callbacks.
        void      SetExternVariable(const char* lpacName, const char* lpacValue);
        AptValue* GetExternVariable(const char* lpacName);
    }

    namespace AptCallbackDeprecated
    {
        // X360 0x828496E0 / 0x82849720 / 0x828497A0 / 0x828497E0 / 0x82849820. Guarded
        // not-yet-implemented deprecated callbacks (each fires the not-implemented assert and
        // returns a null/zero result). Signatures mirror their gAptFuncs slots.
        void      SendVariables(const char* lpacUrl, const char* lpacTarget,
                                const char* lpacVariables, const char* lpacMethod, s32 liFlags);
        void      FsCommand(const char* lpacCommand, const char* lpacArgs);
        AptValue* LoadVariables(const char* lpacUrl);
        AptValue* LoadVariablesNULL();
        s32       PointHitTest(f32 lfX, f32 lfY, AptAssetMoiveClip leClip);
        void      GetRealTimeClock(AptSysClock* lpSysClock, bool lbUseUtc);

        // PS3 0xB733A4 (gAptFuncs pfnUninitializedVarAccess, +0x9C): an empty body; ARTIST folds it into the
        // shared bare `blr` at 0x8284CB38, the address ConstructApt installs.
        void      UninitializedVarAccess(const char* lpacVarName);
    }
}
