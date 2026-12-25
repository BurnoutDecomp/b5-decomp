#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // GetMovieNameByLevel
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiFontCollection.h"
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"
#include "GameShared/GameClasses/Graphics/CgsCamera.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"

namespace CgsGraphics { class Im3dRenderBuffer; }
namespace BrnGui { struct GuiDebugComponent; }

// ============================================================================
// b5-decomp/src/GameShared/GameClasses/Gui/View/CgsGuiViewModule.h
//
// Canonical home for CgsGui::ViewModule -- the shared (engine-side) GUI *view*
// subsystem module. The X360 asserts cite this exact header path
// ("..\\..\\..\\GameShared\\GameClasses\\Gui/View/CgsGuiViewModule.h"), so this is
// the DWARF-attested home. BrnGui::ViewModule (GameSource/Gui/View/BrnViewModule.cpp)
// derives from this class.
//
// The member order below is the DecFIGS CgsGuiViewModule.h declaration, gated by
// the ARTIST Construct/Prepare/Update/RenderInternal bodies. PC pointer widening
// changes byte offsets, so runtime code addresses these members by name.
//
// Only the four ledger functions in scope are declared:
//   ViewModule()              X360 0x827E2728  (ctor; EXECUTED in the boot trace)
//   GetMovieNameByLevel()     X360 0x824EBCA8
//   SetClearScreenAlpha()     X360 0x82847500
//   SetCustomRendererManager()X360 0x824EBBF8

#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsCustomRenderer.h"  // CgsGui::CustomRendererManager (the real base; used by value through the wiring calls)

// Pointer-only parameter types for the module lifecycle/IO virtuals below. These are
// forward-declared (incomplete-type use is sufficient for the declarations, and pulling
// their real homes in would force a large transitive header cascade into this skeleton
// header). Their concrete homes live with the IO/memory/RenderWare TUs that own them.
struct RGBA;                          // GUI clear/tint colour (passed by const ptr to Construct)
namespace CgsModule { struct Event; struct IOBufferStack; } // base module event record (ProcessIncomingLoadNotification arg)
namespace CgsMemory { class HeapMalloc; class LinearMalloc; }
namespace rw { class IResourceAllocator; }
namespace CgsGui
{
namespace ViewIO
{
    typedef CgsModule::IOBufferStack IOBufferStack; // original shared stack owner
    struct InputBuffer;     // the module's input buffer (Update / Render / RenderInternal)
    struct OutputBuffer;    // the module's output buffer (Update)
}
}

namespace CgsGui
{
    // KI_NUM_MOVIE_LEVELS -- the assert "liLevel>=0 && liLevel < KI_NUM_MOVIE_LEVELS"
    // fires for liLevel > 8 (X360 `cmpwi r31,9; blt` -> valid range [0,8]), so the
    // count is 9. (Grounded: the asm range check, not a fabricated constant.)
    static const int KI_NUM_MOVIE_LEVELS = 9;

    class ViewModule : public CgsModule::ModuleSingleBuffered
    {
    public:
        // DecFIGS CgsGuiViewModule.cpp:30..31; native Update82860708.
        // The original GuiPerfmons producer publishes the registered handles.
        static s32 miAptAuxUpdatePM;
        static s32 miViewProcessIncomingEventsPM;

        enum EPrepareStage
        {
            E_PREPARESTAGE_START = 0,
            E_PREPARESTAGE_MANAGER = 1,
            E_PREPARESTAGE_LANGUAGE = 2,
            E_PREPARESTAGE_MOVIE = 3,
            E_PREPARESTAGE_APT = 4,
            E_PREPARESTAGE_DONE = 5,
        };

        enum EReleaseStage
        {
            E_RELEASESTAGE_START = 0,
            E_RELEASESTAGE_APT = 1,
            E_RELEASESTAGE_MOVIE = 2,
            E_RELEASESTAGE_LANGUAGE = 3,
            E_RELEASESTAGE_MANAGER = 4,
            E_RELEASESTAGE_DONE = 5,
        };

        // ARTIST vtable 0x820D0B68 starts the ViewModule-specific slots with Construct.

        // ----------------------------------------------------------------------------
        // Module lifecycle / IO virtuals (vtable order from the DecFIGS DWARF for
        // CgsGui::ViewModule, gated on the X360 ledger -- every one is an attested X360
        // function and is the override target for BrnGui::ViewModule). The base bodies
        // live in CgsGuiViewModule.cpp (their own ledger TUs); they are declared (not
        // pure) so derived classes can override and so the per-TU `cl /c` gate resolves
        // the override signatures without needing the base bodies at compile time.
        // ----------------------------------------------------------------------------
        virtual void Construct(const char* lpcName, int liArg2, f32 lfArg3,
                               const RGBA* lpColour, int liArg5);
        virtual bool Prepare(CgsMemory::HeapMalloc* lpHeap, rw::IResourceAllocator* lpResAlloc,
                             CgsMemory::HeapMalloc* lpHeap2, CgsMemory::LinearMalloc* lpLinear);
        virtual bool Release();
        virtual void Destruct();
        virtual void Update(ViewIO::IOBufferStack* lpInStack, ViewIO::IOBufferStack* lpOutStack,
                            const ViewIO::InputBuffer* lpInput, ViewIO::OutputBuffer* lpOutput);

        // X360 0x8285FCE8 -- the per-frame view-event dispatch Update runs under the
        // input read lock: iterate the input buffer's view-state queue and route each
        // event by id (language 10-12, load notification 14 via the virtual, unload 15,
        // apt 17-20, clear-screen 25, time-step 26, ...). Body in CgsGuiViewModule.cpp.
        void ProcessIncomingViewEvents(const GuiEventQueueBase<65536, 16>* lpEvents,
                                       ViewIO::OutputBuffer* lpOutput);

        // X360 0x8285EAE8 -- the apt view events: 17 asserts (view-side apt message is
        // invalid), 18 = play movie on a level (record the name in
        // macCurrentlyPlayingMovies + AptAux::LoadFlashAnimation), 19/20 = post the
        // bool show/hide event (type 33) onto the output queue.
        void ProcessIncomingAptEvent(const void* lpEvent, s32 liSize, s32 liEventId);

        // X360 0x8285ED00 -- NOT YET RECONSTRUCTED (ledger dossier holds the reviewed
        // body): the language view events (10-12). Land with the language-ownership
        // slice.
        void ProcessIncomingLanguageEvent(const void* lpEvent, s32 liSize, s32 liEventId,
                                          ViewIO::OutputBuffer* lpOutput);

        // X360 0x828586E8 -- NOT YET RECONSTRUCTED (ledger dossier holds the reviewed
        // body): the unload-request notification (15). Land with the load-ownership
        // slice.
        void ProcessIncomingUnloadRequestNotification(const void* lpEvent);

        // X360 0x824EBCA8. Returns the name of the movie playing on a level. The guest
        // arithmetic `return 32*(liLevel+1783) + this` is &macCurrentlyPlayingMovies
        // [liLevel] (the array base sits at [c:+57056] == 32*1783, stride 32); the
        // level is asserted in [0, KI_NUM_MOVIE_LEVELS). DWARF return: const char*.
        const char* GetMovieNameByLevel(int liLevel) const
        {
            CGS_ASSERT_AT(liLevel >= 0 && liLevel < KI_NUM_MOVIE_LEVELS,
                "liLevel>=0 && liLevel < KI_NUM_MOVIE_LEVELS",
                    "..\\..\\..\\GameShared\\GameClasses\\Gui/View/CgsGuiViewModule.h", 498 /* ARTIST 0x824EBCDC */);

            return macCurrentlyPlayingMovies[liLevel];
        }

        // X360 0x82847500. Sets the per-frame clear-screen alpha (asserted in [0,1]).
        void SetClearScreenAlpha(f32 lfAlpha);

        // X360 0x824EBBF8. Installs the custom-renderer manager and wires the module's
        // sub-systems into it (the early sub-object block at +0x3E0, this module's
        // LanguageManager at +0x7C0C, and the supplied lpArg). Stores the manager pointer
        // into mpCustomRendererManager (+0xE008) and mirrors it at +0xE4E4.
        // NOTE: liArg3 (guest r5) is declared but never read by the X360 body -- the
        // asm passes r6 (liArg4) to the third manager call and ignores r5. Kept for
        // call-signature fidelity (Hex-Rays four-arg form == the four guest argregs).
        void SetCustomRendererManager(CustomRendererManager* lpCustomRendererManager,
                                      int liArg3, void* lpReplaySerialiser);

        // X360 0x82858988 -- clear the frame to the configured clear-screen colour/alpha
        // before the derived view renders (non-virtual; called first by the BrnGui
        // RenderInternal override). Draws an alpha-modulated black unit quad through
        // the Im2d command buffer under the unit-to-screen transform.
        void RenderBlackScreen();

        // X360 0x82858810 -- the public per-frame render entry (CgsGui::GuiModule::
        // Render @0x8285AF38 drives it): under the input read lock, copy the input
        // buffer's renderer set into mImRenderers, advance the render-side time
        // bookkeeping (mfRenderTimeDelta = mfCurrentTime - mfLastRenderTime), dispatch
        // the RenderInternal virtual, then re-null the copied renderer slots (slot 1
        // excepted -- the X360 leaves +0x254 untouched).
        void Render(const ViewIO::InputBuffer* lpViewInput);

        // ADDITIVE GROW (GuiModule::BridgeFromInputToView @0x8285B088): build the view
        // state for one frame from an inbound GUI-event queue + the view input buffer.
        // The X360 emits it as a member template parameterised on the source queue
        // (??$AddViewState@$0IAAA@$0BA@@ViewModule@CgsGui@@QAAXPBV?$GuiEventQueueBase@...
        // == AddViewState<32768,16>(const GuiEventQueueBase<32768,16>*,
        // ViewIO::InputBuffer*), returning void). DECLARATION-ONLY (the instantiation
        // body is its own ledger function).
        template <s32 BUFSIZE, s32 ALIGN>
        void AddViewState(const GuiEventQueueBase<BUFSIZE, ALIGN>* lpGuiEvents,
                          ViewIO::InputBuffer* lpInput);

        ImRendererSet* GetImRendererSet()
        { return &mImRenderers; }
        CgsGraphics::TextRenderer* GetTextRenderer()
        { return &mTextRenderer; }
        CgsLanguage::LanguageManager* GetLanguageManager()
        { return &mLanguageManager; }
        const FontCollection* GetFontCollection() const
        { return &mFonts; }
        FontCollection* GetFontCollection()
        { return &mFonts; }
        AptAux* GetAptAux()
        { return &mAptAux; }
        const AptAux* GetAptAux() const
        { return &mAptAux; }
        f32 GetUpdateTimeStep() const
        { return mfUpdateTimeDelta; }

    protected:
        // X360 0x82858AF8 (vtable slot after Update; see DWARF). Renders the shared view
        // content for one frame. Overridden by BrnGui::ViewModule (which chains to this).
        virtual void RenderInternal(const ViewIO::InputBuffer* lpInput);

        // X360 0x8285BD30 (vtable slot after RenderInternal; DWARF). Handles a resource-load
        // notification routed to this module: APT data registers with the Apt data handler,
        // the localised-text bundle loads the string table, a font is collected into the
        // font collection. Overridden by BrnGui::ViewModule (which intercepts FLAPT loads).
        virtual void ProcessIncomingLoadNotification(const CgsModule::Event* lpEvent);

        // Collect a loaded font handle into mFonts. X360-attested call site in
        // ProcessIncomingLoadNotification; the body itself is un-exported -- reconstructed
        // as the observable forward into FontCollection::AddFont @0x82853030.
        void AddFont(CgsResource::SafeResourceHandle<CgsResource::Font>& lrTypeface);

    protected:
        // ARTIST8252A630..64C registers this actual shared-view bool by address.
        friend struct BrnGui::GuiDebugComponent;
        bool mbUpdateFlash;
        f32 mfHack_LastValidTimeStep;
        f32 mfCurrentTime;
        f32 mfLastUpdateTime;
        f32 mfLastRenderTime;
        f32 mfUpdateTimeDelta;
        f32 mfRenderTimeDelta;
        ImRendererSet mImRenderers;
        CgsGraphics::TextRenderer mTextRenderer;
        FontCollection mFonts;
        CgsLanguage::LanguageManager mLanguageManager;
        GuiEventQueueBase<256, 16> mOutputEventQueue;

    public:
        // The module's OWN out-event queue (X360 ViewModule +56768): ProcessIncomingAptEvent
        // @0x8285EAE8 posts 33 GuiEventLoadingScreenState into it, and GuiModule::
        // BridgeFromViewToOutput @0x8285DE10 appends it onto the module output every frame.
        const GuiEventQueueBase<256, 16>& GetOutputEventQueue() const { return mOutputEventQueue; }
        // DecFIGS h:394; ARTIST8285DE58..E60 inlines this original accessor.
        CustomRendererManager* GetCustomRendererManager() { return mpCustomRendererManager; }


    private:
        EPrepareStage mePrepareStage;
        EReleaseStage meReleaseStage;
        const char* mpcLoadingMovieName;
        s32 miLoadingScreenLevel;
        char macCurrentlyPlayingMovies[KI_NUM_MOVIE_LEVELS][32];
        bool mbClearScreenEnabled;
        f32 mfClearScreenAlpha;
        CustomRendererManager* mpCustomRendererManager;
        AptAux mAptAux;
    };

    // ARTIST 0x828474A0: post-increment of the release stage with the overrun dev assert, the header's line 340.
    ViewModule::EReleaseStage operator++(ViewModule::EReleaseStage& lreStage, int);
}

#ifndef CGS_ARTIST_CGSGUIVIEWMODULE_H_FILE
#define CGS_ARTIST_CGSGUIVIEWMODULE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/CgsGuiViewModule.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGui {
    inline void ViewModule::SetClearScreenAlpha(f32 lfAlpha)
    {
        CGS_ASSERT_AT(lfAlpha >= 0.0f && lfAlpha <= 1.0f,
            "lfAlpha>=0.0f && lfAlpha <= 1.0f",
                CGS_ARTIST_CGSGUIVIEWMODULE_H_FILE, 482 /* ARTIST 0x82847544 */);
        mfClearScreenAlpha = lfAlpha;
    }

    // SetCustomRendererManager @0x824EBBF8. Install the manager, wire the module
    // sub-systems into it (three vtable dispatches, the manager pointer re-read from
    // the member slot before each call, matching the asm `lwz r3,0(r31)`), then mirror
    // the pointer into the render handler's slot (guest +58596 == mRenderHandler+0xB4).
    inline void ViewModule::SetCustomRendererManager(CustomRendererManager* lpCustomRendererManager,
                                              int liArg3, void* lpReplaySerialiser)
    {
        (void)liArg3;   // guest r5: never read by the X360 body (GuiModule passes 10)

        // ARTIST 0x824EBC10..0x824EBC38: the failed assert falls through to the stores (the epilogue is
        // shared; there is no early return after EndAssert 0x824EBC34).
        CGS_ASSERT_AT(lpCustomRendererManager != 0, "lpCustomRendererManager", CGS_ARTIST_CGSGUIVIEWMODULE_H_FILE, 376);

        mpCustomRendererManager = lpCustomRendererManager;

        // Guest re-reads the member slot before each call (`lwz r3, 0(r31)`), so the three
        // dispatches all go through mpCustomRendererManager, not the argument.
        mpCustomRendererManager->SetTextRenderer(&mTextRenderer);           // +0x38
        mpCustomRendererManager->SetLanguageManager(&mLanguageManager);     // +0x3C
        mpCustomRendererManager->SetReplaySerialiser(lpReplaySerialiser);   // +0x40

        // Mirror into the render handler (guest +58596 == mRenderHandler+0xB4). ⭐ THIS is
        // the store AptCallbackCustom::ControlRender reads on every custom-control draw.
        mAptAux.mRenderHandler.SetCustomRendererManager(mpCustomRendererManager);
    }
}
