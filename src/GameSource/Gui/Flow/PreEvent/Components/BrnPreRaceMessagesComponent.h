#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"    // CgsGui::GuiComponent (base)
#include "GameSource/Gui/Events/BrnGuiEventPreRaceMessages.h"          // GuiEventPreRaceMessages (mPreRaceEvent by value)
#include "GameSource/Gui/BrnGuiTextField.h"                     // BrnGui::TextField

namespace BrnGui
{
    // DWARF BrnPreRaceMessagesComponent.h:49: the title and subtitles shown before a race.
    struct PreRaceMessagesComponent : public CgsGui::GuiComponent
    {
        enum EMessageState   // h:96
        {
            E_MESSAGESTATE_TRANSIN   = 0,
            E_MESSAGESTATE_VISIBLE   = 1,
            E_MESSAGESTATE_TRANSOUT  = 2,
            E_MESSAGESTATE_INVISIBLE = 3,
            E_MESSAGESTATE_COUNT     = 4,
        };
        enum EMessageTextIndices   // h:107
        {
            E_MSG_TEXT_TITLE        = 0,
            E_MSG_TEXT_SUBTITLE_ONE = 1,
            E_MSG_TEXT_SUBTITLE_TWO = 2,
            E_MSG_TEXT_COUNT        = 3,
        };

    private:
        static const s32 KI_NUM_MESSAGE_TYPES = 3;             // h:91
        f32 mfMsgTransInDurations[KI_NUM_MESSAGE_TYPES];       // h:92
        f32 mfMsgTransOutDurations[KI_NUM_MESSAGE_TYPES];      // h:93
        TextField mTitleTextfield;                             // h:117
        TextField mSubtitleTextfield;                          // h:118
        static const char KAC_TITLE_TEXTFIELD[13];             // cpp:29
        static const char KAC_SUBTITLE_TEXTFIELD[16];          // cpp:30
        EMessageState meMessageState;                          // h:123
        s32 miCurrentMessageIndex;                             // h:124
        GuiEventPreRaceMessages mPreRaceEvent;                 // h:127
        f32 mfCurrentEventEndTime;                             // h:129
        f32 mfSwitchSubtitleTime;                              // h:130
        f32 mfTimeElapsedThisMsg;                              // h:131

    public:
        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface, const char* lpacParentName);   // cpp:53
        void Update(f32 lfTimeStep);                                            // cpp:94
        void StoreMessageInformation(const GuiEventPreRaceMessages* lpEvent);   // cpp:141
        void StartMessage(s32 liMessageIndex, f32 lfTime);                      // cpp:173
        void ProcessEndOfTransition();                                          // cpp:314
        bool IsMessageShowing();                                                // h:158
        void InitialiseTextOnLoad(const char* lpacComponentName);               // h:176

    private:
        void EndMessage();                                                      // cpp:276
        void SetMessageText(EMessageTextIndices leTextIndex);                   // cpp:361
    };
}
