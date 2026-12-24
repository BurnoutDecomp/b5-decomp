#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h"       // CgsGui::State (base)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::sResourceTuple (maResourcesToLoad)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"   // CgsGui::GuiComponent (mImpactTimePageChanger drives its AddOutputAptViewState)
#include "GameSource/Gui/Flow/Shared/Components/BrnButtonIcon.h"      // BrnGui::ButtonIconComponent (mImpactTimeButton)

#include "GameSource/Gui/Flow/HUD/Components/BrnInGameMessagesComponent.h"
#include "GameSource/Gui/Flow/HUD/Components/BrnRoadRuleShotComponent.h"
#include "GameSource/Gui/Flow/Shared/Components/BrnAnimationComponent.h"
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptHelpItem.h"
#include "GameSource/Gui/BrnGuiCache.h"                                 // GuiCache (ClearExpectedComponent)

// Member order follows DecFIGS, with native host component types.
namespace BrnGui
{
    class GuiCache;
    class GuiMugshotControlEvent;   // BrnGuiMugshotControlEvent.h
    struct CrashedHudState : public CgsGui::State
    {
        // The internal update state machine (DWARF BrnCrashedHudState.h:80).
        enum CrashInternalState
        {
            E_CRASHINTERNALSTATE_GETCACHE   = 0,
            E_CRASHINTERNALSTATE_LOADING    = 1,
            E_CRASHINTERNALSTATE_WF_INIT    = 2,
            E_CRASHINTERNALSTATE_SETUPSTATE = 3,
            E_CRASHINTERNALSTATE_RUNNING    = 4,
            E_CRASHINTERNALSTATE_IDLE       = 5,
            E_CRASHINTERNALSTATE_COUNT      = 6,
        };

        // Max expected apt-init components (DWARF KU_MAX_INIT_COMPONENTS_NUM = 8).
        static const u32 KU_MAX_INIT_COMPONENTS_NUM = 8;

        // ---- X360 vtable overrides (CgsGui::State virtuals) -------------------------
        virtual void OnEnter();   // @0x82475DD0
        virtual void OnLeave();   // @0x8247D308
        virtual void Update();    // @0x82481B88

        // @ 0x825084F0 -- hands the crashed HUD state's static resource list to the loader
        // (X360: *r4 = &maResourcesToLoad; *r5 = muNumResourcesToLoad -- seven instructions,
        // the exact shape of the CrashedStuntHudState twin at 0x82508510).
        //
        // ⭐ WHY THIS MATTERS BEFORE OnEnter DOES. Without this override the flow's loader is
        // never told CRASHED needs anything, so B5CrashedHud is never requested -- and
        // OnEnter's FindChildMovieClip("CrashHUD_mc") would then resolve against a FLAPT file
        // that does not contain the clip, leaving mpMovieClipInst null right before the
        // console's unconditional ResetTimeline. The declaration has to precede the body.
        virtual void GetResourcesToLoad(const CgsGui::sResourceTuple** lppResourceTuples,
                                        u32* lpuNumberOfResources) const
        {
            *lppResourceTuples    = maResourcesToLoad;
            *lpuNumberOfResources = muNumResourcesToLoad;
        }

        // ---- Drain the state in-queue (UpdatePermenant @ 0x824812A0). ----
        // Non-virtual on X360 too; Update calls it every frame in every phase. PARTIAL:
        // online mugshot and challenge handling remain deferred.
        void UpdatePermenant();

        // ---- Store an expected apt-component id (SetExpectedComponent @ 0x82473780). ----
        void SetExpectedComponent(const char* lpacComponentName);

        // ---- Enter the "impact time" apt page (EnterImpactTimeScreen @ 0x824738C0). ----
        void EnterImpactTimeScreen();

        // ---- Enter the "steer wreck" apt page (EnterSteerWreckScreen @ 0x82473868). ----
        void EnterSteerWreckScreen();

        // DWARF BrnCrashedHudState.h:345, header-inline: UpdateSetupState carries it (0x8247D110..0x8247D130).
        void EnterImpactInvisible()
        {
            mImpactTimePageChanger.Run("Invisible");
            mImpactTimeButton.SetButton(ButtonIconComponent::E_PADBUTTON_INVISIBLE, ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);
        }

        void UpdateGetCache();
        bool UpdateLoading();
        bool UpdateWFInit();
        bool UpdateSetupState();
        bool UpdateRunning();   // DWARF cpp:590 `bool`; ARTIST 0x824767D8 ends `li r3,0` (lbReturnValue, cpp:596)

        // DWARF BrnCrashedHudState.cpp:1027 / :1053 / :1109 (ARTIST 0x82476218 / 0x824754F8 / 0x824756A0).
        void HandleMugshotEvent(const GuiMugshotControlEvent* lpEvent);
        void DoMugshot(const GuiMugshotControlEvent* lpEvent);
        void DoRoadRuleShot(const GuiMugshotControlEvent* lpEvent);
        void SetExpectedAptComponentList();

        // DWARF BrnCrashedHudState.h:291 (local luIter h:293), header-inline: no ARTIST copy,
        // SetExpectedAptComponentList 0x82475444 inlines the cache clear and the 8-word loop.
        void ClearExpectedComponent()
        {
            mpCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
            for (u32 luIter = 0; luIter < KU_MAX_INIT_COMPONENTS_NUM; ++luIter)
            {
                mauExpectedComponentIds[luIter] = 0;
            }
            muNumExpectedComponents = 0;
        }

        // Post the running free-burn challenge to the ticker. UpdatePermenant's
        // 573/574/576/581 arms call it.
        void StartFreeburnChallengeTicker();

        // The 21 GUI event ids OnEnter registers. The table is .rdata @0x8205B070; the IDA
        // export set carries no data symbols, so the address was decoded from OnEnter's own
        // `lis r11, ...@ha` / `addi r4, r11, ...@l` pair at 0x82475E6C/0x82475E78 and the 21
        // words were read out of the image. (The `li r5, 0x15` between them is the count.)
        // Statics: no effect on sizeof or on any guest offset below.
        static const s32 maiEventToObserve[21];
        static const s32 miNumEventsObserved;

        // The four FLAPT bundles CRASHED loads. Table @0x82F263A0, count @0x82F263C0 -- both
        // addresses decoded from GetResourcesToLoad's own instruction bytes, not guessed:
        //   0x825084F0  3D6082F2  lis  r11, 0x82F2
        //   0x825084F4  396B63A0  addi r11, r11, 0x63A0   -> 0x82F263A0
        //   0x82508500  816B63C0  lwz  r11, 0x63C0(r11)   -> 0x82F263C0
        // and the extent is self-confirming exactly as the CrashedStunt twin's is: four 8-byte
        // tuples end at 0x82F263C0, which is where the count word (reading 4) begins.
        static CgsGui::sResourceTuple       maResourcesToLoad[];   // @ 0x82F263A0 (.rdata)
        static u32                          muNumResourcesToLoad;  // @ 0x82F263C0 (.rdata)

        // The component names and mugshot tables DWARF declares as class statics (BrnCrashedHudState.h's dump
        // gives each its defining .cpp line). KPC_ROAD_RULE_SHOT_COMPONENT_NAME is a pointer variable ARTIST
        // loads from memory (0x82F263C4, OnEnter 0x8247615C); the two string-id tables sit at 0x82F26458 /
        // 0x82F26470 and the frame-label table at 0x82F263C8.
        static const char  macHudMessagesName[20];                   // cpp:59
        static const char  macImpactTimePageChangerName[16];         // cpp:60
        static const char  macImpactTimeButtonName[16];              // cpp:61
        static const char  macShowTimeButton1Name[19];               // cpp:62
        static const char  macShowTimeButton2Name[19];               // cpp:63
        static const char  macShowTimeAnimatorName[16];              // cpp:64
        static const char  macMudAnimatorName[16];                   // cpp:65
        static const char  macMugShotComponentName[16];              // cpp:69
        static const char  KAC_MUGSHOT_COMPONENT_GAMERTAG_NAME[12];  // cpp:72
        static const char* KAAPC_MUGSHOT_FRAME_LABELS[6][6];         // cpp:74
        static const char* KAPC_MUGSHOT_STRING_IDS_CAPTURING[6];     // cpp:137
        static const char* KAPC_MUGSHOT_STRING_IDS_TAKE[6];          // cpp:147
        static const char* KPC_ROAD_RULE_SHOT_COMPONENT_NAME;        // cpp:160
        static const char  KAC_SKIP_PROMPT_ANIM_NAME[13];            // cpp:163
        static const char  KAC_SKIP_PROMPT_HELP_NAME[11];            // cpp:164

        // --- members (DWARF order; base CgsGui::State occupies guest +0x00..+0x38) ---

        // guest +0x38 : the expected apt-component id array.
        u32 mauExpectedComponentIds[KU_MAX_INIT_COMPONENTS_NUM];
        // guest +0x58 : number of ids currently stored in mauExpectedComponentIds.
        u32 muNumExpectedComponents;

        CrashInternalState meInternalState;
        bool mbInImpactTime;
        GuiCache* mpCache;
        bool mbHudMessages;
        bool mbBoostBar;
        InGameMessagesComponent mHudMessageComponent;
        AnimationComponent mImpactTimePageChanger;
        ButtonIconComponent mImpactTimeButton;
        bool mbImpactTimer;
        ButtonIconComponent mShowTimeButton1;
        ButtonIconComponent mShowTimeButton2;
        AnimationComponent mShowTimeAnimator;
        bool mbShowTime;
        AnimationComponent mMudAnimator;
        FlaptIconComponent mMugShotComponent;
        BrnFlapt::TextFieldRef mMugshotOpponentGamertag;
        RoadRuleShotComponent mRoadRuleShotComponent;
        bool mbSkipPrompt;
        FlaptAnimatorComponent mSkipPromptAnimator;
        FlaptHelpItem mSkipPromptButton;
        bool mbCrashIsSkippable;   // +0x900 (ARTIST UpdateSetupState / UpdatePermenant / OnEnter stb/lbz 0x900)
        // ARTIST's object has 20 bytes here (+0x904..+0x917) that the DecFIGS build lacks:
        // PS3 places mCrashHudAnimator straight after the bool (OnLeave 0x458D78 addi 0x8FC
        // after mbCrashIsSkippable at 0x8F8), ARTIST at +0x918 (OnEnter / OnLeave
        // 0x8247D308.. lwz 0x918 / 0x91C). No CrashedHudState function touches them, so their
        // type and name are unknown; they are kept as bytes for the X360 layout only.
        u8 maPad904[0x14];
        BrnFlapt::MovieClipRef mCrashHudAnimator;   // +0x918
    };
}
