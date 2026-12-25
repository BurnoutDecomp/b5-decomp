#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCallbackRender.h"  // the render + render-flag callback family
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"       // CgsGui::AptDataHeader (LoadAnimation's FindAptData result)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"     // CgsGui::AptCommunicator (the ext-object phase + the flush)
#include "SDKs/EATech/include/Apt/Apt.h"                                         // AptUserFunctions gAptFuncs (the host table)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                              // CGS_ASSERT (the host-callback asserts)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"        // CgsDev::PerfMonCpu (the Update phase brackets)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                         // CgsCore::SPrintf (the "_level%d" target path)
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"                          // BrnFlapt::TextFieldRef (its GetLanguageManager is bridged here)
#include "GameSource/Gui/BrnGuiPerfmons.h"                                      // BrnGui::GuiPerfmons (the AptAux perfmon tree handles, Initialise @0x824EF050)
// ---- AptCallbackCustom::ControlRender @0x8285BFA0 dependencies ----------------------
#include "GameSource/Gui/BrnCustomRendererManager.h"                             // CgsGui::CustomRendererManager (the vtable +0x1C dispatch)
#include "GameShared/GameClasses/Core/CgsID.h"                                   // CgsIDCompress (szType -> component CgsID)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiGeometryObjects.h"    // CgsResource::GuiGeometryFile / GuiGeometryMesh
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h" // the 20-byte UV vertex
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptAux.cpp"
#define CGS_ARTIST_FILE_BRNFLAPTTEXTFIELDREF_CPP "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptTextFieldRef.cpp"
#include "SDKs/EATech/Apt/AptInit.h"                                            // Apt bring-up entry points (InitializeApt callees)
#include "SDKs/EATech/include/Apt/AptTarget.h"                                  // AptCreateTargetInstance / AptChangeTargetInstance
#include "SDKs/EATech/include/Apt/AptRenderWalk.h"                              // AptRenderTarget (the AptAux::Render walk entry)
#include "SDKs/EATech/include/Apt/AptLoader.h"                                  // AptCompleteAnimationAsyncLoad (LoadAnimation forwards to it)
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"                               // AptSharedPtrIncRef/DecRef/Delete (LoadAnimation refcount)
#include "SDKs/EATech/include/Apt/AptConstFile.h"                               // AptConstFile (the resolved const-file pointer type)
#include "SDKs/EATech/include/Apt/AptGC.h"                                      // AptPartialGarbageCollection / AptFlushInputQueue

#include <cstring>   // memset (zero-install the gAptFuncs slots), strstr (ControlRender)
#include <cstdlib>   // atoi (ControlRender's "_index=" parse)
#include "types.hpp"   // uintptr_t / uint64_t (x64 header-field resolution)
#include <cstdarg>   // va_list (AptCallbackDebug::Print)
#include <cstdio>    // vsnprintf (AptCallbackDebug::Print)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // CgsDev::Log::gpDebugPrint (Print)
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"   // gxMessageFilterFlags (the Print gate)

// AptLoadAnimation @0x82B07AC8 -- the engine "load a movie onto a target path" public
// entry (LoadFlashAnimation @0x82849080 calls it with the "_level%d" path). Faithful
// body at its SDK home, SDKs/EATech/Apt/Apt.cpp; declared by Apt.h (included above).

// =============================================================================
// CgsGui::AptAux / CgsGui::AptAuxPointer + the Apt host user-function table.
//
// AptAuxPointer::mpAptAuxInst is the singleton handle EVERY render callback resolves through.
// AptAux::Construct @0x5C4B6C is the bring-up the GUI's view module calls; it constructs the
// embedded data + render handlers (the render-state seeds land in AptRenderHandler::Construct),
// publishes the singleton, and installs the host callback table via ConstructApt @0x5BA0F8.
//
// ConstructApt installs the gAptFuncs slots: it points each memory / debug / file / variable /
// render / deprecated slot at the matching host free function. This TU installs the RENDER +
// RENDER-FLAG slots (the family this goal reconstructs) into the REAL gAptFuncs table (the
// EATech Apt user-function table, Apt.h) -- so the Apt engine's render dispatch reaches the
// committed CgsGui::AptCallbackRender free functions (DrawRenderingUnit / SetVertexMatrix / ...).
// The remaining families (Memory / Debug / File / Variable / Custom / Deprecated) are installed
// by the same ConstructApt body; most hosts are homed below -- the leftover un-reconstructed
// slots are listed (and FLAG'd) at the install site.
// =============================================================================

// -----------------------------------------------------------------------------
// gAptFuncs - the single global Apt host user-function table (X360 dword_8324E818). Homed here
// (the Apt host-install TU). The ctor zero-installs every slot; ConstructApt then overrides the
// render family. Sibling Apt TUs (AptRenderingContext, the AptHook boundary) reference this same
// underlying table by name.
// -----------------------------------------------------------------------------
AptUserFunctions gAptFuncs;

// Apt.h:859 - AptUserFunctions(). The guest ctor null-installs every slot before the host
// overrides each family. Modelled as a value-init of the whole table.
AptUserFunctions::AptUserFunctions()
{
    // Every pfn slot starts null until the host install overrides it. The table is a flat run of
    // function pointers (a POD dispatch table), so a single zero-fill is the faithful "null every
    // slot" the guest ctor performs.
    std::memset(this, 0, sizeof(*this));
}

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptAux.cpp".

namespace CgsGui
{
    s32 AptAux::miAptAuxRenderTargetPM;
    s32 AptAux::miAptAuxUpdateTargetPM;
    s32 AptAux::miAptAuxUpdateComponentsPM;
    s32 AptAux::miAptAuxUpdateFlashComponentReservedPM;
    s32 AptAux::miAptAuxUpdateFlashComponentNonReservedPM;

    // The singleton AptAux* the render callbacks load (guest _ZN6CgsGui13AptAuxPointer12mpAptAuxInstE).
    // AptAux::Construct @0x5C4B6C publishes the constructed instance here. Starts null.
    AptAux* AptAuxPointer::mpAptAuxInst = 0;

    // -------------------------------------------------------------------------
    // AptAux::Construct - PS3 0x5C4B6C. Bring up the AptAux singleton.
    //
    // Faithful to the guest body:
    //   *(a1+4) = 3; *a1 = 0;                                  -- the two leading state words
    //   AptDataHandler::Construct(a1+12);                      -- the embedded data registry
    //   AptRenderHandler::Construct(a1+0x420, a2..a8);         -- the render-state seeds
    //   AptAuxPointer::mpAptAuxInst = a1;                      -- publish the singleton
    //   EA::Thread::Mutex::Init(a1+109672, ...);              -- the data-handler mutex
    //   AptAux::ConstructApt(a1);                              -- install the host callback table
    // -------------------------------------------------------------------------
    void AptAux::Construct(ImRendererSet* lpImRenderers,
                           CgsGraphics::TextRenderer* lpTextRenderer,
                           CgsLanguage::LanguageManager* lpLanguageManager,
                           const FontCollection* lpFonts,
                           f32 lfAspectRatio,
                           const ::RGBA* lpAlternateTextColours,
                           s32 liNumAlternateColours)
    {
        // Statement order and lines are the PS3 line table's (DecFIGS lineinfo ._ZN6CgsGui6AptAux9Construct...
        // 0xB87908): the two state words (cpp:83 / :84), the inlined data-handler construct (:86), the two
        // parameter asserts (:88 / :101), the render handler (:109), the singleton assert + publish (:113 /
        // :114), the mutex parameters and Init (:117..:120), then ConstructApt (:122). ARTIST 0x8285FFE0.
        miState0 = 0;
        miState4 = 3;

        // ARTIST @ 0x82860020-28 initializes the allocator and loaded count.
        mAptDataHandler.Construct();

        CGS_ASSERT_STREAM_AT(lpTextRenderer != 0, "Invalid text renderer passed into AptAux::Construct", CGS_ARTIST_FILE, 88);
        CGS_ASSERT_STREAM_AT(lpImRenderers != 0, "Invalid 2d renderer passed into AptAux::Construct", CGS_ARTIST_FILE, 101);

        mRenderHandler.Construct(lpImRenderers, lpTextRenderer, lpLanguageManager, lpFonts,
                                 lfAspectRatio, lpAlternateTextColours, liNumAlternateColours);

        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst == 0, "Multiple instances of AptAux are not allowed", CGS_ARTIST_FILE, 113);
        AptAuxPointer::mpAptAuxInst = this;

        // DWARF cpp:117 MutexParameters lAptMutexParams; ARTIST calls the X360 MutexParameters constructor
        // (0x82B42710, r4 = 1, r5 = 0) and then stores both fields (0x828601B0 / 0x828601BC) before
        // EA::Thread::Mutex::Init (0x82B42770).
        EA::Thread::MutexParameters lAptMutexParams;
        lAptMutexParams.mbIntraProcess = true;
        lAptMutexParams.mName[0] = 0;
        mAptMutex.Init(&lAptMutexParams);

        ConstructApt();
    }

    // -------------------------------------------------------------------------
    // AptAux::ConstructApt - PS3/X360 0x5BA0F8. Install the host callback table (gAptFuncs).
    //
    // The render + render-flag family (the slots this goal reconstructs) are pointed at the
    // committed CgsGui::AptCallbackRender / AptCallbackRenderFlags free functions, so the Apt
    // engine's render dispatch reaches AptRenderHandler::Render through them.
    // -------------------------------------------------------------------------
    void AptAux::ConstructApt()
    {
        // The slots are installed in the order of the PS3 line table (DecFIGS lineinfo
        // ._ZN6CgsGui6AptAux12ConstructAptEv 0xB72B60: cpp:139 .. :195, one statement per line; the gaps are
        // comments). ARTIST 0x8285EE68 stores them in the same order, with the host addresses held in saved
        // registers (r14..r31, r3..r9). Host bodies ARTIST folds into a shared `blr` (0x8284CB38: FreeConstantTable,
        // FreeTexture, FreeRenderingUnit, Push, Pop, UninitializedVarAccess) or a shared `li r3,1 ; blr`
        // (0x82C296C8: ControlUpdate) are installed all the same.
        gAptFuncs.pfnMemAlloc              = &AptCallbackMemory::Alloc;               // :139
        gAptFuncs.pfnMemFree               = &AptCallbackMemory::Free;                // :140
        gAptFuncs.pfnMemFreeSize           = &AptCallbackMemory::FreeSize;            // :141

        gAptFuncs.pfnAssertFail            = &AptCallbackDebug::AssertFail;           // :143
        gAptFuncs.pfnDebugPrint            = &AptCallbackDebug::Print;                // :144
        gAptFuncs.pfnDebugAddSavedInput    = &AptCallbackDebug::AddSavedInput;        // :145
        gAptFuncs.pfnDebugSetScreenGrabPending = &AptCallbackDebug::SetScreenGrabPending;   // :146

        gAptFuncs.pfnLoadAnimation          = &AptCallbackFile::LoadAnimation;        // :148
        gAptFuncs.pfnFreeAnimation          = &AptCallbackFile::FreeAnimation;        // :149
        gAptFuncs.pfnFreeConstantTable      = &AptCallbackFile::FreeConstantTable;    // :150
        gAptFuncs.pfnLoadAnimationCompleted = &AptCallbackFile::LoadAnimationCompleted;   // :151
        gAptFuncs.pfnGetBytesTotal          = &AptCallbackFile::GetBytesTotal;        // :152
        gAptFuncs.pfnGetBytesLoaded         = &AptCallbackFile::GetBytesLoaded;       // :153
        gAptFuncs.pfnOnUnload               = &AptCallbackFile::OnUnload;             // :154

        gAptFuncs.pfnSetExternVariable      = &AptCallbackVariable::SetExternVariable;   // :156
        gAptFuncs.pfnGetExternVariable      = &AptCallbackVariable::GetExternVariable;   // :157

        gAptFuncs.pfnSetBackgroundColour = &AptCallbackRender::SetBackgroundColour;   // :159
        gAptFuncs.pfnAllocateString      = &AptCallbackRender::AllocateString;        // :160
        gAptFuncs.pfnDeallocateString    = &AptCallbackRender::DeallocateString;      // :161
        gAptFuncs.pfnDrawString          = &AptCallbackRender::DrawString;            // :162
        gAptFuncs.pfnLoadTexture         = &AptCallbackRender::LoadTexture;           // :163
        gAptFuncs.pfnFreeTexture         = &AptCallbackRender::FreeTexture;           // :164
        gAptFuncs.pfnBindTexture         = &AptCallbackRender::BindTexture;           // :165
        gAptFuncs.pfnLoadRenderingUnit   = &AptCallbackRender::LoadRenderingUnit;     // :166
        gAptFuncs.pfnFreeRenderingUnit   = &AptCallbackRender::FreeRenderingUnit;     // :167
        gAptFuncs.pfnSetVertexMatrix     = &AptCallbackRender::SetVertexMatrix;       // :168
        gAptFuncs.pfnSetColourTransform  = &AptCallbackRender::SetColourTransform;    // :169
        gAptFuncs.pfnDrawRenderingUnit   = &AptCallbackRender::DrawRenderingUnit;     // :170
        gAptFuncs.pfnGetStageHeight      = &AptCallbackRender::GetStageHeight;        // :171
        gAptFuncs.pfnGetStageWidth       = &AptCallbackRender::GetStageWidth;         // :172

        // The custom-control slots. Without ControlRender the GUI custom-renderer layer is unreachable:
        // the Apt engine calls gAptFuncs.pfnCustomControlRender and nothing else reads
        // AptRenderHandler::mpCustomRendererManager.
        gAptFuncs.pfnCustomControlRender = &AptCallbackCustom::ControlRender;         // :174
        gAptFuncs.pfnCustomControlUpdate = &AptCallbackCustom::ControlUpdate;         // :175

        gAptFuncs.pfnPushRenderFlags     = &AptCallbackRenderFlags::Push;             // :185
        gAptFuncs.pfnPopRenderFlags      = &AptCallbackRenderFlags::Pop;              // :186

        gAptFuncs.pfnCommand                = &AptCallbackDeprecated::FsCommand;           // :189
        gAptFuncs.pfnLoadVariables          = &AptCallbackDeprecated::LoadVariables;       // :190
        gAptFuncs.pfnLoadVariablesNULL      = &AptCallbackDeprecated::LoadVariablesNULL;   // :191
        gAptFuncs.pfnSendVariables          = &AptCallbackDeprecated::SendVariables;       // :192
        gAptFuncs.pfnPointHitTest           = &AptCallbackDeprecated::PointHitTest;        // :193
        gAptFuncs.pfnGetRealTimeClock       = &AptCallbackDeprecated::GetRealTimeClock;    // :194
        gAptFuncs.pfnUninitializedVarAccess = &AptCallbackDeprecated::UninitializedVarAccess;   // :195

        // The table's other slots (pfnCreateCustomControlZid / pfnDestroyCustomControlZid /
        // pfnCustomControlRenderWithZid, pfnCustomSavedInputHandler, pfnPlaySavedInputsDone,
        // pfnHandleZombieState) are not installed: ARTIST stores none of them here (the table's
        // constructor leaves them null).
    }

    // DWARF CgsAptAux.cpp:397 (PS3 0xB72D04, lines 399 / 400): clear the singleton pointer, then destruct the
    // data handler. ARTIST has no out-of-line copy: ViewModule::Destruct 0x82858688 expands it
    // (0x828586C4 `stw r11,-0x5938(r10)` the singleton, 0x828586C8 `stwx r11,r31,r9` the handler's allocator).
    void AptAux::Destruct()
    {
        AptAuxPointer::mpAptAuxInst = 0;
        mAptDataHandler.Destruct();
    }

    // -------------------------------------------------------------------------
    // AptAux::InitializeApt - X360 0x82848E50. The keystone Apt runtime bring-up
    // AptAux::Prepare @0x828503E0 runs (after AptDataHandler::Prepare + AptAux::Construct).
    //
    // Faithful to the X360 body: fill DWARF's two locals, AptInitParmsT lAptInitParms (cpp:414,
    // sp+0x70) and AptTargetInitParams lAptTargetInitParms (cpp:426, sp+0x50), then in ORDER:
    //   1. AptAllocatorInitialize(0x10000, 0x4000, 0x10000, 0x4000)
    //   2. updated = AptUpdateInitialize(&lAptInitParms, 0)
    //   3. AptRenderInitialize()
    //   4. *(this+8) = AptCreateTargetInstance(&lAptTargetInitParms)   [the AptAux target cache]
    //   5. AptChangeTargetInstance(that target)
    //   6. ext-object phase: AptExtObject::operator new(16); ctor(6); *p = off_820E0A20;
    //      *(this+109664) = p; AptRegisterExtension(p)      [FLAG'd -- see below]
    //
    // The field values are the @0x82848E50 asm store set (0x82848E5C..0x82848EFC).
    // -------------------------------------------------------------------------
    void AptAux::InitializeApt()
    {
        // DWARF lines cpp:414..:426 hold the local and nine assignments: the constructor (Apt.h:962)
        // supplies every field this body leaves alone (input set 512, action pool 256, stack 384,
        // string pool 1024, register / lookup arrays 128, zombie vector 8, four bools false).
        // The statement order is the PS3 line table's (DecFIGS lineinfo, ._ZN6CgsGui6AptAux13InitializeAptEv
        // 0xB72D1C: the stores at cpp:416 bUseNewClassInitOrder, :417 iButtonSetSize, :418 iMaxButtonInstances,
        // :419 iCallStackDepth, :420 iListenerSetSize, :421 iMaxIntervalFunctions, :422 iMaxQueuedInputs,
        // :423 iMaxNewMovieClipsPerFrame, :424 iDeferedVectorSize; the target block :429..:434).
        AptInitParmsT lAptInitParms;
        lAptInitParms.bUseNewClassInitOrder = true;
        lAptInitParms.iButtonSetSize = 0;
        lAptInitParms.iMaxButtonInstances = 0;
        lAptInitParms.iCallStackDepth = 8;
        lAptInitParms.iListenerSetSize = 8;
        lAptInitParms.iMaxIntervalFunctions = 0;
        lAptInitParms.iMaxQueuedInputs = 1;
        lAptInitParms.iMaxNewMovieClipsPerFrame = 656;
        lAptInitParms.iDeferedVectorSize = 624;

        AptTargetInitParams lAptTargetInitParms;
        lAptTargetInitParms.iButtonSetSize = 0;
        lAptTargetInitParms.iInputSetSize = 8;
        lAptTargetInitParms.iListenerSetSize = 8;
        lAptTargetInitParms.iMaxIntervalFunctions = 0;
        lAptTargetInitParms.iMaxQueuedInputs = 1;
        lAptTargetInitParms.iActionPoolSize = 512;

        // 1. AptAllocatorInitialize(0x10000, 0x4000, 0x10000, 0x4000).
        AptAllocatorInitialize(0x10000, 0x4000, 0x10000, 0x4000);

        // 2. updated = AptUpdateInitialize(&lAptInitParms, 0).
        AptUpdateInitialize(&lAptInitParms, 0);

        AptRenderInitialize();

        // 4. *(this+8) = AptCreateTargetInstance(&lAptTargetInitParms); 5. AptChangeTargetInstance(target).
        mpAptTargetInstance = AptCreateTargetInstance(&lAptTargetInitParms);
        AptChangeTargetInstance(mpAptTargetInstance);

        // 6. The ext-object phase (UN-DEFERRED 2026-07-05): build the AS communicator
        //    extension and register it with the AS VM. The console does
        //      p = AptExtObject::operator new(16); AptExtObject(p, 6); *p = off_820E0A20;
        //      *(this+109664) = p;  AptRegisterExtension(p);
        //    off_820E0A20 is CgsGui::AptCommunicator's vtable and 6 == its native-method
        //    count, i.e. the object IS an AptCommunicator (its ctor is exactly the base
        //    ctor + vtable install -- CgsAptCommunicator.h). AptRegisterExtension
        //    @0x82AF7330 (now homed, AptExtObject.cpp) GetName()s it ("CAptCommunicator"),
        //    virtual-calls Initialize() @0x8285F0D8 (which SetFunction's the 6 sMethod_*
        //    natives + Constructs the out queue), and Sets it into the _global extension
        //    object's native hash -- whose singleton AptValueInitialize built in step 2's
        //    AptUpdateInitialize, so the registration lands on a live hash.
        mpAptCommunicator = new AptCommunicator();   // pooled AptExtObject::operator new
        AptRegisterExtension(mpAptCommunicator);
    }

    bool AptAux::Prepare(CgsMemory::HeapMalloc* lpAllocator)
    {
        // ARTIST 0x828503E0: the stage idiom (each arm stores its own stage and falls through; the jump table's
        // arms are 0x82850430 / 0x82850434 / 0x82850450 / 0x82850460).
        switch (miState0)
        {
        case 0:
            miState0 = 0;
            // fall through
        case 1:
            miState0 = 1;
            if (!mAptDataHandler.Prepare(lpAllocator))
                return false;
            // fall through
        case 2:
            miState0 = 2;
            InitializeApt();
            // fall through
        case 3:
            miState0 = 3;
            miState4 = 0;
            return true;
        default:
            CGS_FAIL_AT("CgsGUI::AptAux::Prepare() Invalid State!", CGS_ARTIST_FILE, 247);
            return false;
        }
    }

    // -------------------------------------------------------------------------
    // AptAux::UnInitializeApt - X360 0x82848F70 (DWARF cpp:465), the mirror of InitializeApt: shut the update
    // side down (quiet flag 0), destroy the target instance and clear the cache, then the render side and the
    // allocator.
    // -------------------------------------------------------------------------
    void AptAux::UnInitializeApt()
    {
        AptUpdateShutdown(0);
        AptDestroyTargetInstance(mpAptTargetInstance);
        mpAptTargetInstance = 0;
        AptRenderShutdown();
        AptAllocatorShutdown();
    }

    // ARTIST 0x828504B0: the stage idiom (each arm stores its own stage and falls through; the jump table's
    // arms are 0x82850500 / 0x82850504 / 0x82850514 / 0x8285051C).
    bool AptAux::Release()
    {
        switch (miState4)
        {
        case 0:
            miState4 = 0;
            // fall through
        case 1:
            miState4 = 1;
            UnInitializeApt();
            // fall through
        case 2:
            miState4 = 2;
            // fall through
        case 3:
            miState4 = 3;
            miState0 = 0;
            return true;
        default:
            CGS_FAIL_AT("CgsGUI::AptAux::Release() Invalid State!", CGS_ARTIST_FILE, 302);
            return false;
        }
    }

    // The per-frame CPU monitors AptAux::Update/Render/UpdateFlashComponent bracket
    // their phases with are the GUI perfmon tree handles GuiPerfmons::Initialise
    // @0x824EF050 (BrnGuiPerfmons.cpp) registers. The console's dword_82F33138
    // ("AptAux - Upd Comps") / dword_82F33134 ("AptAux - Upd Tgt") / dword_82F33130
    // ("AptAux - Rndr Tgt") / dword_82F33140 ("AptAux - Upd Flsh Res") /
    // dword_82F3313C ("AptAux - Upd Flsh NRes") are alias copies of those handles;
    // read here by name through BrnGuiPerfmons.h (zero until Initialise runs -- the
    // console's zero-init alias state; boot registers the tree before the GUI ticks).

    // -------------------------------------------------------------------------
    // AptAux::LoadFlashAnimation - X360 0x82849080. Load a movie onto a GUI level:
    // assert the name (the console streams it -- the StrStream text collapses to the
    // plain string per project convention) and the level (< 100), format the
    // "_level%d" target path, and hand it to the engine's AptLoadAnimation.
    // -------------------------------------------------------------------------
    void AptAux::LoadFlashAnimation(const char* lpacFileName, s32 liTargetLevel)
    {
        // PS3 line table (0xB80888): the two streamed asserts (cpp:602 / :604), the template array copied
        // to the stack (:607), the target path formatted into DWARF's 16-character buffer (:610), the load (:612).
        CGS_ASSERT_STREAM_AT(lpacFileName != 0, "Invalid Flash file to load in AptDataHandler::LoadFlashAnimation", CGS_ARTIST_FILE, 602);
        CGS_ASSERT_STREAM_AT(liTargetLevel < 100, "Invalid level in AptAux::LoadFlashAnimation", CGS_ARTIST_FILE, 604);

        const s32 KI_NUM_LEVEL_CHARS = 16;                    // DWARF cpp:606
        const char lpacLevelTemplate[9] = "_level%d";          // DWARF cpp:607
        char lpacTargetLevel[KI_NUM_LEVEL_CHARS];             // DWARF cpp:608
        CgsCore::SPrintf(lpacTargetLevel, KI_NUM_LEVEL_CHARS, lpacLevelTemplate, liTargetLevel);
        AptLoadAnimation(lpacFileName, lpacTargetLevel);
    }

    // -------------------------------------------------------------------------
    // AptAux::Update - X360 0x82853B20. The per-frame Apt drive: assert Prepare
    // finished (miState0 == 3), flush the component key/value store to the movie
    // AS (UpdateComponents), then -- under the Apt mutex -- run the engine's
    // per-target frame pacer (AptUpdateTarget(mpAptTargetInstance, ms, -1, 16):
    // every depth layer, at most 16 banked frames). The X360 hard-returns 1.
    // -------------------------------------------------------------------------
    bool AptAux::Update(u32 lnDelta)
    {
        // PS3 line table (0xBAEF60): the streamed assert (cpp:487), the component flush bracketed by its
        // monitor (:489..:493), the mutex-guarded target update (:495..:501), `return true` (:504).
        CGS_ASSERT_STREAM_AT(miState0 == 3, "Update being called before Prepare is finished.", CGS_ARTIST_FILE, 487);

        CgsDev::PerfMonCpu::StartMonitor(AptAux::miAptAuxUpdateComponentsPM);
        UpdateComponents();
        CgsDev::PerfMonCpu::StopMonitor(AptAux::miAptAuxUpdateComponentsPM);

        CgsDev::PerfMonCpu::StartMonitor(AptAux::miAptAuxUpdateTargetPM);
        mAptMutex.Lock();
        AptUpdateTarget(mpAptTargetInstance, lnDelta, -1, 16);
        mAptMutex.Unlock();
        CgsDev::PerfMonCpu::StopMonitor(AptAux::miAptAuxUpdateTargetPM);
        return true;
    }

    // -------------------------------------------------------------------------
    // AptAux::Render - X360 0x82848FB8. The per-frame Apt render drive
    // ViewModule::RenderInternal @0x82858AF8 runs: assert Prepare finished
    // (miState0 == 3; the console streams "Render being called before Prepare is
    // finished." -- the StrStream text collapses to the plain string per project
    // convention), then walk the target's render tree: AptRenderTarget(
    // mpAptTargetInstance, liDeltaMs, -1) -- the elapsed milliseconds feed the
    // consumed render-tick bank, every layer drawn. No mutex (the walk only READS
    // the tree the update side committed). The X360 hard-returns 1.
    // -------------------------------------------------------------------------
    bool AptAux::Render(u32 lnDelta)
    {
        // PS3 line table (0xBAF748): the streamed assert (cpp:543, ARTIST line 544), the monitored render
        // walk (:546..:551), `return true`.
        CGS_ASSERT_STREAM_AT(miState0 == 3, "Render being called before Prepare is finished.", CGS_ARTIST_FILE, 544);

        CgsDev::PerfMonCpu::StartMonitor(AptAux::miAptAuxRenderTargetPM);
        AptRenderTarget(mpAptTargetInstance, lnDelta, -1);
        CgsDev::PerfMonCpu::StopMonitor(AptAux::miAptAuxRenderTargetPM);
        return true;
    }

    // -------------------------------------------------------------------------
    // AptAux::UpdateComponents - X360 0x82850570. The per-frame component flush
    // AptAux::Update @0x82853B20 runs FIRST (perfmon "AptAux - Upd Comps"), BEFORE
    // AptUpdateTarget ticks the movies; XB1 sub_1400C7090 preserves the same order.
    // Assert the communicator ext object (the console fires "Invalid pointer to apt
    // communicator" at CgsAptAux.cpp:660), then flush via UpdateAllComponents.
    // -------------------------------------------------------------------------
    void AptAux::UpdateComponents()
    {
        // PS3 line table (0xB80A60): the streamed assert (cpp:660), then the flush with no null guard.
        CGS_ASSERT_STREAM_AT(mpAptCommunicator != 0, "Invalid pointer to apt communicator in AptAux::UpdateComponents", CGS_ARTIST_FILE, 660);
        mpAptCommunicator->UpdateAllComponents();
    }

    // -------------------------------------------------------------------------
    // AptAux::UpdateFlashComponent - X360 0x82853C28 (callers: GuiComponent::
    // FillAptViewMessage @0x828583A8, ViewModule::ProcessIncomingLanguageEvent
    // @0x8285ED00). Mirror one (key, value) pair onto the named component's
    // key/value store: assert the name / key / value and the communicator ext
    // object (the console fires them at CgsAptAux.cpp:629/630/631/633), then
    // lbReserved selects the communicator entry --
    //   TRUE  => AptCommunicator::UpdateComponentReserved @0x82851408 under the
    //            "AptAux - Upd Flsh Res" monitor (dword_82F33140),
    //   FALSE => AptCommunicator::UpdateComponent @0x82850958 under the
    //            "AptAux - Upd Flsh NRes" monitor (dword_82F3313C).
    // The console does not null-guard the AptAux* itself (it derefs +0x1AC60
    // unconditionally); the communicator null-guard mirrors the UpdateComponents
    // assert-then-guard house pattern above.
    // -------------------------------------------------------------------------
    void AptAux::UpdateFlashComponent(AptAux* lpAptAux, const char* lpacAptName,
                                      const char* lpacViewState, const char* lpacParam,
                                      bool lbReserved)
    {
        // DWARF cpp:627 (lpacName / lpacKey / lpacValue / lbIsReservedVar; `this` is the first argument here).
        // PS3 line table (0xBB0088): the four streamed asserts (cpp:629 / :630 / :631 / :633), then the
        // non-reserved update first (:637..:639) and the reserved one in the else arm (:643..:645).
        CGS_ASSERT_STREAM_AT(lpacAptName != 0, "Invalid Name sent to AptAux::UpdateFlashComponent", CGS_ARTIST_FILE, 629);
        CGS_ASSERT_STREAM_AT(lpacViewState != 0, "Invalid key sent to AptAux::UpdateFlashComponent", CGS_ARTIST_FILE, 630);
        CGS_ASSERT_STREAM_AT(lpacParam != 0, "Invalid value sent to AptAux::UpdateFlashComponent", CGS_ARTIST_FILE, 631);
        CGS_ASSERT_STREAM_AT(lpAptAux->mpAptCommunicator != 0, "Invalid pointer to apt communicator in AptAux::UpdateFlashComponent", CGS_ARTIST_FILE, 633);

        if (!lbReserved)
        {
            CgsDev::PerfMonCpu::StartMonitor(AptAux::miAptAuxUpdateFlashComponentNonReservedPM);
            lpAptAux->mpAptCommunicator->UpdateComponent(lpacAptName, lpacViewState, lpacParam);
            CgsDev::PerfMonCpu::StopMonitor(AptAux::miAptAuxUpdateFlashComponentNonReservedPM);
        }
        else
        {
            CgsDev::PerfMonCpu::StartMonitor(AptAux::miAptAuxUpdateFlashComponentReservedPM);
            lpAptAux->mpAptCommunicator->UpdateComponentReserved(lpacAptName, lpacViewState, lpacParam);
            CgsDev::PerfMonCpu::StopMonitor(AptAux::miAptAuxUpdateFlashComponentReservedPM);
        }
    }

    // =========================================================================
    // The non-render Apt host callback families.
    //
    // AptCallbackMemory::Free is the one trivial REAL callback (forwards a free through the
    // singleton's embedded data-handler allocator). The remaining Debug / File / Variable /
    // Deprecated callbacks are the build's guarded not-yet-implemented entry points: each
    // fires the not-implemented assert and returns a null/zero result -- that assert-and-
    // return is the faithful body the X360 binary executes (NOT a reconstruction stub).
    // =========================================================================

    // ---- Memory -------------------------------------------------------------
    // X360 0x828492A8 (CgsGui::AptCallbackMemory::Free). Free an Apt allocation through the
    // singleton AptAux's embedded data-handler allocator. The guest loads off_8305A6C8
    // (mpAptAuxInst), adds 12 to reach &mAptDataHandler, asserts the singleton is live, then
    // calls AptDataHandler::AptFree(&mAptDataHandler, a1).
    void AptCallbackMemory::Free(void* lpBlock)
    {
        // DWARF CgsAptAux.cpp:725: AptAux::GetDataHandler (header-inline, this + 0xC) is read before the test, so the
        // assert tests the handler, not the instance; ARTIST's message text is the image's (0x8284933C), typo included.
        AptDataHandler* lpDataHandler = AptAuxPointer::mpAptAuxInst->GetDataHandler();
        CGS_ASSERT_STREAM_AT(lpDataHandler != 0, "Invalid AptDataHandler in ptMemory::Free", CGS_ARTIST_FILE, 728);
        lpDataHandler->AptFree(lpBlock);
    }

    // X360 0x828491C8 (CgsGui::AptCallbackMemory::Alloc). Allocate an Apt block through the
    // singleton AptAux's embedded data-handler allocator (the guest loads off_8305A6C8 + 12 ==
    // &mAptDataHandler, asserting the singleton, console CgsAptAux.cpp:708), then asserts the
    // returned block ("lpMemory != NULL", console cpp:712).
    void* AptCallbackMemory::Alloc(size_t lnSize)
    {
        // DWARF CgsAptAux.cpp:707 lpDataHandler (= AptAux::GetDataHandler, this + 0xC: ARTIST 0x828491DC..0x828491E0 adds
        // 0xC to the instance pointer before any test), :708 lStrStream (the streamed assert), :710 lpMemory.
        AptDataHandler* lpDataHandler = AptAuxPointer::mpAptAuxInst->GetDataHandler();
        CGS_ASSERT_STREAM_AT(lpDataHandler != 0, "Invalid AptDataHandler in AptCallbackMemory::Alloc", CGS_ARTIST_FILE, 708);
        void* lpMemory = lpDataHandler->AptAlloc(lnSize);
        CGS_ASSERT_AT(lpMemory != 0, "lpMemory != NULL", CGS_ARTIST_FILE, 712);
        return lpMemory;
    }

    // X360 0x82849358 (the pfnMemFreeSize host). The whole body is a tail-call to Free: the
    // size argument is dropped and the block freed through the same data-handler path.
    void AptCallbackMemory::FreeSize(void* lpBlock, size_t /*lnSize*/)
    {
        Free(lpBlock);
    }

    // ---- Debug --------------------------------------------------------------
    // X360 0x82849528 (CgsGui::AptCallbackDebug::AddSavedInput). Guarded not-yet-implemented.
    void AptCallbackDebug::AddSavedInput(AptSavedInputRecord* /*lpRecord*/, s32 /*liCount*/)
    {
        CGS_FAIL_AT(
            "AptCallbackDebug::AddSavedInput() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 799 /* ARTIST 0x8284953C */);

    }

    // X360 0x82849568 (CgsGui::AptCallbackDebug::SetScreenGrabPending). Guarded not-yet-implemented.
    void AptCallbackDebug::SetScreenGrabPending(const char* /*lpacName*/)
    {
        CGS_FAIL_AT(
            "AptCallbackDebug::SetScreenGrabPending() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 812 /* ARTIST 0x8284957C */);

    }

    // X360 0x82849360 (CgsGui::AptCallbackDebug::AssertFail, gAptFuncs pfnAssertFail; PS3 0xB81290, DWARF
    // names lpcExpression / lpcFile / lnLine; cpp:759, the streamed assert on :761). ARTIST streams
    // the two strings through the inline operator<<(const char*) (a null pointer prints the stream's
    // placeholder text) and the line through operator<<(u32).
    void AptCallbackDebug::AssertFail(const char* lpcExpression, const char* lpcFile, u32 lnLine)
    {
        CGS_FAIL_STREAM_AT(lpcExpression << " in file " << lpcFile << " on line " << lnLine, CGS_ARTIST_FILE, 761);
    }

    // X360 0x82849470 (CgsGui::AptCallbackDebug::Print, gAptFuncs pfnDebugPrint). Format the
    // varargs into a 2048-byte buffer (a >= 2048 result fires the inlined CgsStringUtils.h:96
    // overflow assert), then stream the text through gpDebugPrint when the debug message
    // filter (gxMessageFilterFlags & 1) is on.
    void AptCallbackDebug::Print(const char* lpacFormat, ...)
    {
        char lacBuffer[2048];
        va_list lArgs;
        va_start(lArgs, lpacFormat);
        const int liCopied = vsnprintf(lacBuffer, sizeof(lacBuffer), lpacFormat, lArgs);
        va_end(lArgs);
        CGS_ASSERT_AT(liCopied < static_cast<int>(sizeof(lacBuffer)),
            "lNumBytesCopied<(int32_t)luBytes",
                "..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h", 96);
        lacBuffer[sizeof(lacBuffer) - 1] = '\0';

        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << lacBuffer;
        }
    }

    // ---- File ---------------------------------------------------------------
    // X360 0x828495E0 (CgsGui::AptCallbackFile::GetBytesTotal). Guarded not-yet-implemented.
    s32 AptCallbackFile::GetBytesTotal(const char* /*lpacFileName*/, AptGetBytesEnum /*leWhich*/)
    {
        CGS_FAIL_AT(
            "AptCallbackFile::GetBytesTotal() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 921 /* ARTIST 0x828495F4 */);

        return 0;
    }

    // X360 0x82849620 (CgsGui::AptCallbackFile::GetBytesLoaded). Guarded not-yet-implemented.
    s32 AptCallbackFile::GetBytesLoaded(const char* /*lpacFileName*/, AptGetBytesEnum /*leWhich*/)
    {
        CGS_FAIL_AT(
            "AptCallbackFile::GetBytesLoaded() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 936 /* ARTIST 0x82849634 */);

        return 0;
    }

    // X360 0x828495A8 (CgsGui::AptCallbackFile::FreeAnimation). The whole body is
    // `li r11, 1; stw r11, 0x14(r3); blr`: mark the AptDataHeader state as loaded/free.
    void AptCallbackFile::FreeAnimation(void* lpDataBlock)
    {
        static_cast<AptDataHeader*>(lpDataBlock)->meCurrentState =
            AptDataHeader::E_APTDATASTATE_LOADED;
    }

    // ARTIST ConstructApt installs 0x8284CB38, a single blr.
    void AptCallbackFile::FreeConstantTable(void* /*lpConstTable*/)
    {
    }

    // X360 0x828540E0 (CgsGui::AptCallbackFile::OnUnload). Assert the AptAux singleton
    // exists, then remove the unloading movieclip from the communicator component table.
    void AptCallbackFile::OnUnload(AptValue* lpValue)
    {
        CGS_ASSERT_AT(AptAuxPointer::mpAptAuxInst != 0,
            "AptAuxPointer::mpAptAuxInst",
                CGS_ARTIST_FILE, 906 /* ARTIST 0x8285410C */);

        AptCommunicator::RemoveExpiredAptComponent(lpValue);
    }

    // X360 0x828495B8 (CgsGui::AptCallbackFile::LoadAnimationCompleted). The
    // whole body is two calls: AptPartialGarbageCollection(); AptFlushInputQueue().
    void AptCallbackFile::LoadAnimationCompleted(const char* /*lpacBaseName*/,
                                                 const char* /*lpacTargetName*/)
    {
        AptPartialGarbageCollection();
        AptFlushInputQueue();
    }

    // The AptData resource span (base + size) LoadAnimation derives from the registered
    // header before driving the completion, so the native-8 AptMovie::resolve64 relocation
    // walk can bounds-check every serialised offset slot (see the header note). Zero => the
    // walk treats every non-zero slot as a live offset (the pre-bounds behaviour). base ==
    // the load base == the AptData resource base (the header sits at the resource start).

    // =========================================================================
    // AptCallbackFile::LoadAnimation @0x82853E68 -- the host "load this .apt now" callback.
    // DECOMPILED FAITHFULLY from BURNOUT_X360_ARTIST.XEX (the asserts name this file at
    // lines 830/833/838). The X360 body (a1 = name, a2 = &handle):
    //   assert(mpAptAuxInst valid);                                    // "Invalid AptDataHandler..."
    //   AptData = FindAptData(&mAptDataHandler, a1); assert(AptData);  // "Could not locate AptDataHeader..."
    //   assert(AptData[5] == 1 || AptData[5] == 2);                    // "File not in a state..."
    //   v24 = *a2; if (v24) IncRef(v24);                              // pin the handle
    //   AptCompleteAnimationAsyncLoad(&v24, AptData[1], AptData[2], AptData);
    //   AptData[5] = 2;                                               // state -> ACTIVE
    //   r = *a2; *a2 = 0; if (r && --r.count == 0) AptSharedPtrDelete(r);   // drop the original
    //
    // AptData[1]/AptData[2] are the header's mpAptData / mpConstData; AptData (the header)
    // is threaded as a5 all the way to Fixup (LoadRenderingUnit reads AptData+12 = geometry).
    //
    void AptCallbackFile::LoadAnimation(const char* lpcBaseName, AptFilePtr lpAsyncLoadContext)
    {
        // DWARF CgsAptAux.cpp:829 lpDataHandler (AptAux::GetDataHandler, header-inline: no test of the instance, as ARTIST's
        // 0x82853E90 `addi r25,r11,0xc` shows), :832 lpAptDataHeader. The three asserts are streamed (lines 830 / 833 / 838:
        // ARTIST 0x82853EC4 / 0x82853F70 / 0x8285401C) and print the base name, or <NULLSTRING> when it is null.
        AptDataHandler* lpDataHandler = AptAuxPointer::mpAptAuxInst->GetDataHandler();
        CGS_ASSERT_STREAM_AT(lpDataHandler != 0, "Invalid AptDataHandler in AptCallbackFile::LoadAnimation \"" << lpcBaseName << "\"", CGS_ARTIST_FILE, 830);

        AptDataHeader* lpAptDataHeader = lpDataHandler->FindAptData(lpcBaseName);
        CGS_ASSERT_STREAM_AT(lpAptDataHeader != 0, "Could not locate AptDataHeader in AptCallbackFile::LoadAnimation \"" << lpcBaseName << "\" Check file has been loaded", CGS_ARTIST_FILE, 833);

        CGS_ASSERT_STREAM_AT(lpAptDataHeader->meCurrentState == AptDataHeader::E_APTDATASTATE_LOADED ||
                   lpAptDataHeader->meCurrentState == AptDataHeader::E_APTDATASTATE_ACTIVE,
                   "File not in a state that can be used by Apt in AptCallbackFile::LoadAnimation \"" << lpcBaseName << "\"", CGS_ARTIST_FILE, 838);

        // ARTIST passes the header's data and const chunk words (header +4 / +8, 0x82854090 / 0x82854098) straight to the
        // loader; AptDataHeader stores them as 32-bit words, so the pointer casts only reinterpret the stored addresses.
        AptCompleteAnimationAsyncLoad(lpAsyncLoadContext, reinterpret_cast<void*>(lpAptDataHeader->mpAptData),
            reinterpret_cast<AptConstFile*>(lpAptDataHeader->mpConstData), lpAptDataHeader);
        lpAptDataHeader->meCurrentState = AptDataHeader::E_APTDATASTATE_ACTIVE;
    }

    // ---- Variable -----------------------------------------------------------
    // X360 0x82849660 (CgsGui::AptCallbackVariable::SetExternVariable). Guarded not-yet-implemented.
    void AptCallbackVariable::SetExternVariable(const char* /*lpacName*/, const char* /*lpacValue*/)
    {
        CGS_FAIL_AT(
            "AptCallbackVariable::SetExternVariable() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 951 /* ARTIST 0x82849674 */);

    }

    // X360 0x828496A0 (CgsGui::AptCallbackVariable::GetExternVariable). Guarded not-yet-implemented.
    AptValue* AptCallbackVariable::GetExternVariable(const char* /*lpacName*/)
    {
        CGS_FAIL_AT(
            "AptCallbackVariable::GetExternVariable() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 964 /* ARTIST 0x828496B4 */);

        return 0;
    }

    // ---- Deprecated ---------------------------------------------------------
    // X360 0x828496E0 (CgsGui::AptCallbackDeprecated::SendVariables). Guarded not-yet-implemented.
    void AptCallbackDeprecated::SendVariables(const char* /*lpacUrl*/, const char* /*lpacTarget*/,
                                              const char* /*lpacVariables*/, const char* /*lpacMethod*/,
                                              s32 /*liFlags*/)
    {
        CGS_FAIL_AT(
            "SendVariables() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 1114 /* ARTIST 0x828496F4 */);

    }

    // X360 0x82849720 (CgsGui::AptCallbackDeprecated::FsCommand). Guarded not-yet-implemented.
    void AptCallbackDeprecated::FsCommand(const char* /*lpacCommand*/, const char* /*lpacArgs*/)
    {
        CGS_FAIL_AT(
            "Command() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 1128 /* ARTIST 0x82849734 */);

    }

    // CgsGui::AptCallbackDeprecated::LoadVariables (gAptFuncs pfnLoadVariables). Guarded not-yet-implemented.
    AptValue* AptCallbackDeprecated::LoadVariables(const char* /*lpacUrl*/)
    {
        CGS_FAIL_AT(
            "LoadVariables() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 1141 /* ARTIST 0x82849774 */);
        return 0;
    }

    // X360 0x828497A0 (CgsGui::AptCallbackDeprecated::LoadVariablesNULL). Guarded not-yet-implemented.
    AptValue* AptCallbackDeprecated::LoadVariablesNULL()
    {
        CGS_FAIL_AT(
            "LoadVariablesNULL() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 1154 /* ARTIST 0x828497B4 */);

        return 0;
    }

    // X360 0x828497E0 (CgsGui::AptCallbackDeprecated::PointHitTest). Guarded not-yet-implemented.
    s32 AptCallbackDeprecated::PointHitTest(f32 /*lfX*/, f32 /*lfY*/, AptAssetMoiveClip /*leClip*/)
    {
        CGS_FAIL_AT(
            "PointHitTest() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 1204 /* ARTIST 0x828497F4 */);

        return 0;
    }

    // X360 0x82849820 (CgsGui::AptCallbackDeprecated::GetRealTimeClock). Guarded not-yet-implemented.
    void AptCallbackDeprecated::GetRealTimeClock(AptSysClock* /*lpSysClock*/, bool /*lbUseUtc*/)
    {
        CGS_FAIL_AT(
            "GetRealTimeClock() has not been implemented but is being used, please implement before utilising.", CGS_ARTIST_FILE, 1224 /* ARTIST 0x82849834 */);

    }

    // PS3 0xB733A4 (CgsAptAux.cpp:1190), gAptFuncs pfnUninitializedVarAccess: an empty body that ARTIST folds
    // into the shared `blr` at 0x8284CB38.
    void AptCallbackDeprecated::UninitializedVarAccess(const char* /*lpacVarName*/)
    {
    }

    // The language-manager accessor CgsAptString::Prepare (CgsAptString.cpp) reaches the manager
    // through. The console Prepare loads the AptAux singleton (off_8305A6C8 == AptAuxPointer::
    // mpAptAuxInst), adds 0x420 to reach the embedded render handler, and reads mpLanguageManager
    // at +99776. This TU owns the full AptAux / AptRenderHandler layout, so it can return the
    // manager by name; the real-CgsAptString TU cannot include those types (the opaque pool
    // CgsAptString stand-in clashes), hence this out-of-line bridge. Asserts mirror the console's.
    CgsLanguage::LanguageManager* GetAptRenderHandlerLanguageManager()
    {
        AptAux* lpAptAux = AptAuxPointer::mpAptAuxInst;
        CGS_ASSERT(lpAptAux != 0, "Invalid Apt Aux instance in AptCallbackRender::AllocateString");
        AptRenderHandler* lpRenderHandler = &lpAptAux->mRenderHandler;
        CGS_ASSERT(lpRenderHandler != 0, "Invalid render handler instance in AptCallbackRender::AllocateString");
        CgsLanguage::LanguageManager* lpLanguage = lpRenderHandler->mpLanguageManager;
        CGS_ASSERT(lpLanguage != 0, "Invalid language manager in CgsAptString::Prepare");
        return lpLanguage;
    }

    // =====================================================================================
    // AptCallbackCustom::ControlRender -- X360 0x8285BFA0
    //
    // ⭐ THE ONE READER of AptRenderHandler::mpCustomRendererManager. Installed into
    // gAptFuncs.pfnCustomControlRender by ConstructApt below; called by the Apt engine
    // (AptRenderItemCustomControl::Render @0x82AEF8F8, `dword_8324E88C(...)`) whenever a
    // movie draws a custom control.
    //
    // Faithful body (asserts are the console's own strings + line numbers):
    //   v5  = off_8305A6C8;              ; AptAuxPointer::mpAptAuxInst
    //   v12 = v5 + 1056;                 ; &AptAux->mRenderHandler (AptAux + 0x420)
    //   assert(*(v12 + 45));             ; dword 45 == byte +0xB4 == mpCustomRendererManager
    //   v17 = CgsIDCompress(a1);         ; a1 == szType, e.g. "PlayerImage"
    //   v18 = strstr(a4, "_index");      ; a4 == the property string
    //   if (v18) v9 = atoi(v18 + 7);     ; "_index=" is 7 chars
    //   result = (*(**(v12+45) + 28))(*(v12+45), v17, v9, v34, *(v12 + 27147));
    //                                    ; manager vtable +0x1C == GetComponentTexture,
    //                                    ; v34 is the s32 shader-program OUT slot,
    //                                    ; dword 27147 == byte +108588 == mpImRenderers
    //   if (result) {
    //       for each mesh: *(mesh + 12) = result;          ; bind the substituted texture
    //       for each mesh: assert(vertexCount == 6); write the quad UVs
    //       AptRenderHandler::Render(v12, a3, v34[0]);     ; draw with the chosen shader
    //   }
    //
    // ⚠️ x64 LAYOUT NOTE: the console writes the texture at mesh+12 and the UVs at
    // vertex+12/+16. On the native-8 .apt blob this build consumes, the SAME fields are
    // GuiGeometryMesh::mpTexture (+0x10) and Basic2dColouredTexturedVertex::mv2Tex0UV
    // (+0x0C/+0x10 within the 20-byte vertex). They are written BY NAME here; the console
    // byte offsets are recorded only to show the correspondence.
    //
    // ⚠️ The vertex TABLE is read the way every other committed consumer of this data reads
    // it (AptRenderHandler::Render, AptCallbackRender::DrawRenderingUnit): entry [0] of the
    // 8-byte-strided mppVerticies table is the contiguous vertex run. The console walked
    // six 4-byte table entries instead; that is the same six vertices under the console's
    // 4-byte pointer table, and using the host reading here keeps this callback consistent
    // with the path that actually draws the result.
    // =====================================================================================
    void AptCallbackCustom::ControlRender(char* lpcType, char* lpcTarget,
                                          AptAssetRenderingUnit lpRenderingUnit,
                                          const char* lpcCustomProperties,
                                          AptMaskRenderOperation leMaskOperation,
                                          int liLevel)
    {
        // DWARF CgsAptAux.cpp:985..1039 (the _compile/CgsGuiUnity.cpp entry): liShaderProgram and liTextureIndex
        // start at 0 (ARTIST 0x8285BFE0 stw 0x50(r1), 0x8285BFE4 mr r19,r31 with r31 = 0), and no asserted
        // pointer ends the function early: the four streamed asserts (lines 990 / 992 / 995 / 1030) and the
        // two plain ones (1002 / 1039) all fall through, as ARTIST's blocks do.
        int32_t liShaderProgram = 0;
        int32_t liTextureIndex = 0;
        const char* lpcTextureIndex;
        CgsID lControlID;

        CGS_ASSERT_STREAM_AT(AptAuxPointer::mpAptAuxInst != 0, "Invalid pointer to AptAux in AptCallbackCustom::ControlRender", CGS_ARTIST_FILE, 990);
        AptRenderHandler* lpRenderHandler = &AptAuxPointer::mpAptAuxInst->mRenderHandler;
        CGS_ASSERT_STREAM_AT(lpRenderHandler != 0, "Invalid render handler in AptCallbackCustom::ControlRender", CGS_ARTIST_FILE, 992);

        // DWARF CgsAptAux.cpp:994 lpGuiGeometry is a GuiGeometryFile*; the apt engine hands the callback the
        // geometry file as its opaque AptAssetRenderingUnit (ARTIST 0x8285BFD8 keeps the argument in r30 and uses
        // it as the file: +4 mesh count, +8 mesh table), so the one conversion is this cast.
        CgsResource::GuiGeometryFile* lpGuiGeometry = reinterpret_cast<CgsResource::GuiGeometryFile*>(lpRenderingUnit);
        CGS_ASSERT_STREAM_AT(lpGuiGeometry != 0, "Invalid geometry in AptCallbackCustom::ControlRender", CGS_ARTIST_FILE, 995);

        // ARTIST 0x8285C11C reads the manager slot (+0xB4) for the assert (an unsigned cmplwi of the field, which
        // DWARF CgsAptRender.h:259 declares in the public part of the struct) and again at 0x8285C178 for the call.
        CGS_ASSERT_AT(lpRenderHandler->mpCustomRendererManager != 0, "Rendering a custom component when no custom render manager set up", CGS_ARTIST_FILE, 1002);

        // The control's authored `_type` string IS the component's CgsID.
        // (Control: CgsIDCompress("PlayerImage") == 0xA6864CCE2CE23B68, and
        // BrnGui::NetworkPlayerImageRenderer::GetID @0x82445CA8 returns that same constant.)
        lControlID = CgsIDCompress(lpcType);

        // `_index=<n>` inside the property string selects which of the component's textures to display;
        // absent => 0 ("_index" is 6 chars; ARTIST skips 7, past the '='). No null test of the property
        // string: ARTIST passes r20 straight to strstr (0x8285C158).
        lpcTextureIndex = std::strstr(lpcCustomProperties, "_index");
        if (lpcTextureIndex != 0)
            liTextureIndex = static_cast<s32>(std::atoi(lpcTextureIndex + 7));

        AptRenderHandler::ImRendererSetType* lpRendererSet = lpRenderHandler->GetImRendererSet();
        renderengine::Texture* lpTexture = lpRenderHandler->mpCustomRendererManager->GetComponentTexture(
            lControlID, liTextureIndex, &liShaderProgram, lpRendererSet);

        // No component, or the component is not renderable -> draw nothing at all (ARTIST 0x8285C1A8 beq).
        if (lpTexture != 0)
        {
            // DWARF CgsAptAux.cpp:1025: one luMeshIndex for the two passes.
            u32 luMeshIndex;
            // Pass 1: bind the substituted texture into every mesh (ARTIST 0x8285C22C stw r18,0xC(r19)).
            for (luMeshIndex = 0; luMeshIndex < lpGuiGeometry->muNumberOfMeshes; ++luMeshIndex)
            {
                CgsResource::GuiGeometryMesh* lpGuiMesh = lpGuiGeometry->mppGeometryMeshes[luMeshIndex];
                CGS_ASSERT_STREAM_AT(lpGuiMesh != 0, "Invalid gui Mesh in AptCallbackCustom::ControlRender", CGS_ARTIST_FILE, 1030);
                lpGuiMesh->mMeshHeader.mpTexture = lpTexture;
            }

            // Pass 2: stamp the standard full-quad UVs, six Vector2 Set calls on the mesh's vertex table, each
            // reloading the mesh through the geometry (ARTIST 0x8285C26C..0x8285C330; 0.0f is 0x82001CC0 and
            // 1.0f is 0x82001C98). The vertex count is asserted to be exactly 6 first (plain, line 1039).
            for (luMeshIndex = 0; luMeshIndex < lpGuiGeometry->muNumberOfMeshes; ++luMeshIndex)
            {
                CGS_ASSERT_AT(lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->muNumberOfVerticies == 6, "Flash custom component geometry without exactly 6 vertices", CGS_ARTIST_FILE, 1039);
                lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->mppVerticies[0]->mv2Tex0UV.Set(0.0f, 1.0f);
                lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->mppVerticies[1]->mv2Tex0UV.Set(0.0f, 0.0f);
                lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->mppVerticies[2]->mv2Tex0UV.Set(1.0f, 0.0f);
                lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->mppVerticies[3]->mv2Tex0UV.Set(1.0f, 0.0f);
                lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->mppVerticies[4]->mv2Tex0UV.Set(1.0f, 1.0f);
                lpGuiGeometry->mppGeometryMeshes[luMeshIndex]->mppVerticies[5]->mv2Tex0UV.Set(0.0f, 1.0f);
            }

            // Draw the control through the ordinary shape path with the component's shader.
            lpRenderHandler->Render(lpGuiGeometry, liShaderProgram);
        }
    }

    // PS3 0xB73218 (CgsAptAux.cpp:1073), gAptFuncs pfnCustomControlUpdate: `return true`, folded by ARTIST
    // into the shared `li r3,1 ; blr` at 0x82C296C8.
    bool AptCallbackCustom::ControlUpdate(AptAssetRenderingUnit /*lpRenderingUnit*/)
    {
        return true;
    }
}

// BrnFlapt::TextFieldRef::GetLanguageManager @ 0x8246CB40 -- the same
// singleton -> render-handler -> language-manager walk with the Ref's own baked
// asserts (BrnFlaptTextFieldRef.cpp:47/48; `this` is never touched). DWARF home is
// BrnFlaptTextFieldRef.cpp, but that TU must see the REAL CgsAptString (through the
// text-field instance it drives) which clashes with the render handler's opaque
// pool stand-in -- so the body lives here with the rest of the AptAux layout users
// (same rationale as the GetAptRenderHandlerLanguageManager bridge above).
namespace BrnFlapt
{
    CgsLanguage::LanguageManager* TextFieldRef::GetLanguageManager()
    {
        CgsGui::AptRenderHandler* lpRenderHandler =
            &CgsGui::AptAuxPointer::mpAptAuxInst->mRenderHandler;
        CGS_ASSERT_AT(lpRenderHandler != 0, "lpRenderHandler", CGS_ARTIST_FILE_BRNFLAPTTEXTFIELDREF_CPP, 47);
        CGS_ASSERT_AT(lpRenderHandler->mpLanguageManager != 0, "lpRenderHandler->mpLanguageManager", CGS_ARTIST_FILE_BRNFLAPTTEXTFIELDREF_CPP, 48);
        return lpRenderHandler->mpLanguageManager;
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNFLAPTTEXTFIELDREF_CPP
