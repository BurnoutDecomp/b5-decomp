#pragma once

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"

// BrnGui::BootPreload - the boot preload GUI state (BF_PRELOAD, the FIRST HUD-flow
// state). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   OnEnter @0x82473A10  OnLeave @0x82473A60  Update @0x82477F28
//   GetResourcesToLoad @0x82508070
//
// The state waits for the GUI cache's preload resources, plays the AS FRAMEWORK movie
// "main" at display level 0 (the asm string xref at 0x82478110 pins the name), raises
// the loading screen, and posts the phase-complete command 70 (channel 40) plus the
// preload-done command 72 (channels 42 + 40) once the preload set is resident.
namespace BrnGui
{
    class GuiCache;   // GameSource/Gui/BrnGuiCache.h (held by pointer only)

    struct BootPreload : public CgsGui::State
    {
        // DWARF BrnBootPreload.h:70 `enum PreloadStage` (this+60; OnEnter seeds APT_MAIN == 2). The values
        // are the ones ARTIST's jump table covers: Update 0x82477F28 dispatches 2..7 and stores 4, 5, 6, 7, 8.
        enum PreloadStage
        {
            E_PRELOADSTAGE_START                = 0,
            E_PRELOADSTAGE_WAIT                 = 1,
            E_PRELOADSTAGE_APT_MAIN             = 2,   // wait for the cache, the "main" movie and the fonts; play "main"
            E_PRELOADSTAGE_MISC                 = 3,
            E_PRELOADSTAGE_FLAPT                = 4,   // wait for FLAPTHUD; raise the loading screen
            E_PRELOADSTAGE_COMPONENTS           = 5,   // one-frame settle
            E_PRELOADSTAGE_FIRST_SCREENS        = 6,   // wait for the second-phase set; post 70 and 72
            E_PRELOADSTAGE_CLEAR_LOADING_SCREEN = 7,   // one-frame drain
            E_PRELOADSTAGE_DONE                 = 8,
            E_PRELOADSTAGE_COUNT                = 9,
        };

        virtual void OnEnter();
        virtual void OnLeave();
        virtual void Update();

        // @ 0x82508070 - hands the preload screen's second-phase resource list out.
        virtual void GetResourcesToLoad(const CgsGui::sResourceTuple** lppResourceTuples,
                                        u32* lpuNumberOfResources) const
        {
            *lppResourceTuples    = maSecondPhaseResourcesToLoad;
            *lpuNumberOfResources = muSecondPhaseNumResourcesToLoad;
        }

    private:
        static const s32 maiEventToObserve[];                                // @ .rdata (== { 64 })
        static const s32 miNumEventsObserved;                                // == 1
        // DWARF BrnBootPreload.h:100 / :101 and BrnBootPreload.cpp:40..174 print every table and count
        // `extern` and non-const; ARTIST reads each count from .data (Update 0x82477F28 `lwz r5, 0x5f44(..)`).
        static CgsGui::sResourceTuple maSecondPhaseResourcesToLoad[];
        static u32                    muSecondPhaseNumResourcesToLoad;
        static CgsGui::sResourceTuple maFlaptResourcesToLoad[];
        static u32                    muFlaptNumResourcesToLoad;
        static CgsGui::sResourceTuple maFirstPhaseResourcesToLoad[];
        static u32                    muFirstPhaseNumResourcesToLoad;
        static CgsGui::sResourceTuple maEuropeanFontResourcesToLoad[];
        static u32                    muEuropeanFontNumResourcesToLoad;
        static CgsGui::sResourceTuple maJapaneseFontResourcesToLoad[];
        static u32                    muJapaneseFontNumResourcesToLoad;

        GuiCache*    mpGuiCache;     // this+56 (filled from the per-frame cache event 64)
        PreloadStage mePreloadStage; // this+60 (OnEnter seeds E_PRELOADSTAGE_APT_MAIN)
    };
}
