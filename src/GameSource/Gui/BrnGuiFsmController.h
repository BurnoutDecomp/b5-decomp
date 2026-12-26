// BrnGuiFsmController.h
// Home of BrnGui::GuiFsmController -- the GUI flow FSM controller that queues
// flow changes, drives the load/unload state machine, and prepares each flow's
// LuaCode bundle once the resource module reports it loaded.

#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"                         // CgsID
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // load/unload notifications
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"    // GuiFlow, GuiEventRunFsm
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT's StrStream

namespace CgsGui
{
    class ModelModule;
    namespace ModelIO
    {
        struct InputBuffer;
        struct OutputBuffer;
    }
}

namespace CgsMemory { class HeapMalloc; }
namespace InputBuffer { class GuiEventQueue; }

namespace BrnGui
{
    struct BrnBaseFlow;

    class GuiFsmController
    {
    public:
        // BrnGuiFsmController.h:55
        enum PrepareStage
        {
            E_PREPARESTAGE_START       = 0,
            E_PREPARESTAGE_SETPOINTERS = 1,
            E_PREPARESTAGE_DONE        = 2,
        };

        // BrnGuiFsmController.h:63
        enum FlowLoadStage
        {
            E_FLOWLOADSTAGE_TRIGGERLOAD   = 0,
            E_FLOWLOADSTAGE_WFLOAD        = 1,
            E_FLOWLOADSTAGE_RUNNING       = 2,
            E_FLOWLOADSTAGE_FSMSHUTDOWN   = 3,
            E_FLOWLOADSTAGE_TRIGGERUNLOAD = 4,
            E_FLOWLOADSTAGE_WFUNLOAD      = 5,
            E_FLOWLOADSTAGE_UNLOADED      = 6,
        };

        static const u32 KU_NUM_FLOWS = E_GUIFLOW_COUNT;
        static const s32 KI_FSM_NAME_LENGTH = 13;

        void Construct();
        bool Prepare(CgsGui::ModelModule* lpGuiModelModule, CgsMemory::HeapMalloc* lpFSMAllocator);
        void AddFlow(GuiFlow leFlow, BrnBaseFlow* lpFlow);            // h:89, defined inline below (h:172)
        void RunFsm(const GuiEventRunFsm* lpEvent);
        void Update(CgsGui::ModelIO::InputBuffer* lpModelInputBuffer,
                    const CgsGui::ModelIO::OutputBuffer* lpModelOutputBuffer);
        bool HandleHudStateLoadComplete();

        // h:101, defined inline below (h:190 / h:191); ARTIST keeps one out-of-line copy at 0x824ECCF8.
        bool IsTransitionPending(GuiFlow leFlow);

    private:
        // h:140 / h:144 (DWARF). TriggerLoadUnload (cpp:420) is inlined into Update: ARTIST has no standalone copy.
        void TriggerLoadUnload(GuiFlow leCurrentFlow, CgsGui::ResourceRequestLoadUnload lLoadUnload,
                               CgsGui::ModelIO::InputBuffer* lpInput);
        void RunQueuedFsm(GuiFlow leFlowToUse);

        BrnBaseFlow* mapFlows[KU_NUM_FLOWS];                         // h:107
        FlowLoadStage maeFlowLoadState[KU_NUM_FLOWS];                // h:108
        CgsID maHashToLoad[KU_NUM_FLOWS];                            // h:109
        char maacNameToLoad[KU_NUM_FLOWS][KI_FSM_NAME_LENGTH];       // h:110
        CgsID mInitialStateId[KU_NUM_FLOWS];                         // h:111
        const CgsGui::GuiEventLoadNotification* mapLoadNotification[KU_NUM_FLOWS];     // h:112
        const CgsGui::GuiEventUnloadNotification* mapUnloadNotification[KU_NUM_FLOWS]; // h:113
        CgsGui::ModelModule* mpGuiModelModule;                       // h:114
        CgsMemory::HeapMalloc* mpFSMAllocator;                       // h:115
        PrepareStage mePrepareStage;                                 // h:116
        bool mbFsmTransitionPending[KU_NUM_FLOWS];                   // h:117
        bool mbModeManagerWaitingForResponse[KU_NUM_FLOWS];          // h:118
        GuiEventRunFsm mFsmToChangeTo[KU_NUM_FLOWS];                 // h:119
        GuiEventRunFsm mCurrentFsm[KU_NUM_FLOWS];                    // h:120
        char macNameToUnload[KU_NUM_FLOWS][KI_FSM_NAME_LENGTH];      // h:121
        CgsGui::GuiEventUnloadNotification mDummyUnloadNotification;  // h:124
    };

    // The two accessors DWARF declares in the class (h:89 / h:101) but lists no .cpp definition for, so
    // they are the header's own inline bodies. ARTIST: AddFlow is inlined into GuiModule::Construct at
    // 0x825185B4..0x82518700 (the stream assert fires `li r5, 0xac`, h:172, r4 = 0x8207046C); IsTransitionPending
    // is called out of line at 0x824ECCF8 with its two stream asserts at h:190 / h:191.
#define CGS_ARTIST_BRNGUIFSMCONTROLLER_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiFsmController.h"

    // __forceinline: ARTIST expands all three calls of GuiModule::Construct (0x825185B4..0x8251870C) and has no copy.
    __forceinline void GuiFsmController::AddFlow(GuiFlow leFlow, BrnBaseFlow* lpFlow)
    {
        // DWARF h:171 lists a first streamed assert; it folds for the three constant flows of GuiModule::Construct.
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT), "Invalid Flow Id passed",
                             CGS_ARTIST_BRNGUIFSMCONTROLLER_H_FILE, 171);
        CGS_ASSERT_STREAM_AT(mapFlows[leFlow] == 0, "Error, cant set a flow that is already set",
                             CGS_ARTIST_BRNGUIFSMCONTROLLER_H_FILE, 172);
        mapFlows[leFlow] = lpFlow;
    }

    inline bool GuiFsmController::IsTransitionPending(GuiFlow leFlow)
    {
        CGS_ASSERT_STREAM_AT((leFlow >= E_GUIFLOW_FIRST) && (leFlow < E_GUIFLOW_COUNT), "Invalid Flow Id passed",
                             CGS_ARTIST_BRNGUIFSMCONTROLLER_H_FILE, 190);
        CGS_ASSERT_STREAM_AT(mapFlows[leFlow] != 0, "Error, flow not set",
                             CGS_ARTIST_BRNGUIFSMCONTROLLER_H_FILE, 191);
        return mbFsmTransitionPending[leFlow];
    }
}
