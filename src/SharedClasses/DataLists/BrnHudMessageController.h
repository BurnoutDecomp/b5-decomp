#pragma once

// BrnHudMessageController.h
// BrnResource::HudMessageEvent + BrnResource::HudMessageController -- the loaded
// HUD-message table (a GuiHudMessageResource bundle) and the wire event the
// controller formats out of it for the HUD-message director.
//
// Shapes / member names / method sets verbatim from the DecFIGS DWARF
// (SharedClasses/DataLists/BrnHudMessageController.h:56/:88); gated on the X360
// ledger.

#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "types.hpp"                                                 // s32/u32/f32
#include "BrnCommonTypes.h"                                          // CgsID (u64)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // CgsResource::ResourcePtr<T>
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiHudMessage.h" // CgsGui::HudMessageParameter / HudMessageParamTypes / HudMessageGroups / GuiHudMessageResource

namespace BrnGui { struct GuiHudMessage; }                           // GameSource/Gui/BrnGuiEventTypeDefs.h
namespace CgsResource { namespace Events { struct AcquireResourceResponse; } } // CgsResourceIOEvents.h

namespace BrnResource
{
    // BrnHudMessageController.h:56 -- the formatted HUD-message wire event the
    // controller builds from a GuiHudMessage + the loaded message table.
    struct HudMessageEvent
    {
        static const s32 KI_FLASH_FRAME_LABEL_LENGTH = 32;   // :59
        static const s32 KI_STRING_ID_LENGTH         = 64;   // :60
        static const s32 KI_MAX_PARAMS_PER_STRING    = 4;    // :61
        static const s32 KI_MAX_NUM_STRINGS          = 3;    // :62

        CgsID mHudMessageId;                                                // :64
        s32   miPriority;                                                   // :65
        s32   miForceRemoveThreshold;                                       // :66
        s32   miGroup;                                                      // :67
        f32   mfDuration;                                                   // :68
        char  maacString[KI_MAX_NUM_STRINGS][KI_STRING_ID_LENGTH];          // :70
        CgsGui::HudMessageParameter
              maacStringParam[KI_MAX_NUM_STRINGS][KI_MAX_PARAMS_PER_STRING];// :71
        s32   maiStringParamCount[KI_MAX_NUM_STRINGS];                      // :73
        char  macMessageStyle[KI_FLASH_FRAME_LABEL_LENGTH];                 // :75
        char  macIcon[KI_FLASH_FRAME_LABEL_LENGTH];                         // :76
    };

    // BrnHudMessageController.h:88 -- wraps the loaded HUD-message resource bundle.
    struct HudMessageController
    {
        static const u32 KU_MAX_NUMBER_OF_MESSAGES = 300;   // :91

        void   Construct();                                                            // :95
        bool   GetMessage(const BrnGui::GuiHudMessage* lpInMessage,
                          HudMessageEvent* lpOutMessage) const;                        // :101
        void   AddMessages(const CgsResource::Events::AcquireResourceResponse* lpResource); // :105
        s32    GetIndexFromMessageHash(CgsID lId) const;                               // :110 (@0x8267D4C8, this TU)
        f32    GetMessageTimeToWaitFromIndex(s32 liIndex) const;                       // :114
        u32    GetMessageAvailabilityBitset(s32 liIndex) const;                        // :118
        bool   IsMessageAHigherPriority(CgsID lAToTest, CgsID lBCurrent) const;        // :122
        CgsID  GetMessageHashFromIndex(s32 liIndex) const;                             // :131
        s32    GetMessageParamCount(s32 liMessageIndex, s32 liString) const;           // :137
        CgsGui::HudMessageParamTypes
               GetMessageParamType(s32 liMessageIndex, s32 liString, s32 liParam) const; // :144
        s32    GetMessageLoadedCount() const;                                          // :148
        // (the DWARF spells the group param type `CgsGui::HudMessageGroup`; the
        //  committed enum home CgsGuiHudMessage.h names it HudMessageGroups)
        s32    GetNextMessageIdInGroup(s32 liCurrentId, CgsGui::HudMessageGroups leGroup) const;     // :152
        s32    GetPreviousMessageIdInGroup(s32 liCurrentId, CgsGui::HudMessageGroups leGroup) const; // :156

    private:
        bool mbMessagesUsed;                                                // :161 @+0
        CgsResource::ResourcePtr<CgsGui::GuiHudMessageResource> mMessagesPtr; // :163 @+4 (X360)
    };

    // DecFIGS BrnGuiUnity places these accessors in this header. ARTIST retains
    // calls from 0x82511640 and 0x82517CE8, with the original header assert sites.
#define BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE "..\\..\\..\\SharedClasses\\DataLists/BrnHudMessageController.h"

    inline f32 HudMessageController::GetMessageTimeToWaitFromIndex(s32 liIndex) const
    {
        CGS_ASSERT_AT(mbMessagesUsed,
                      "mbMessagesUsed", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 324);
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < mMessagesPtr->miHudMessageCount,
                             "Invalid message index", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 325);

        return mMessagesPtr->mppHudMessageData[liIndex]->mfTimeToWait;
    }

    inline u32 HudMessageController::GetMessageAvailabilityBitset(s32 liIndex) const
    {
        CGS_ASSERT_AT(mbMessagesUsed,
                      "mbMessagesUsed", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 341);
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < mMessagesPtr->miHudMessageCount,
                             "Invalid message index", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 342);

        return mMessagesPtr->mppHudMessageData[liIndex]->muAvailabilityBitSet;
    }

    inline CgsID HudMessageController::GetMessageHashFromIndex(s32 liIndex) const
    {
        CGS_ASSERT_AT(mbMessagesUsed,
                      "mbMessagesUsed", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 203);
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < mMessagesPtr->miHudMessageCount,
                             "Invalid message index", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 204);

        return mMessagesPtr->mppHudMessageData[liIndex]->mMessageIdHash;
    }

    inline s32 HudMessageController::GetMessageParamCount(s32 liMessageIndex, s32 liString) const
    {
        CGS_ASSERT_AT(mbMessagesUsed,
                      "mbMessagesUsed", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 220);
        CGS_ASSERT_AT(liString < CgsGui::GuiHudMessageData::KI_MAX_NUM_STRINGS,
                      "liString < CgsGui::GuiHudMessageData::KI_MAX_NUM_STRINGS",
                      BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 221);
        CGS_ASSERT_STREAM_AT(liMessageIndex >= 0 && liMessageIndex < mMessagesPtr->miHudMessageCount,
                             "Invalid message index", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 222);

        return mMessagesPtr->mppHudMessageData[liMessageIndex]->maiParamCount[liString];
    }

    inline CgsGui::HudMessageParamTypes HudMessageController::GetMessageParamType(
        s32 liMessageIndex, s32 liString, s32 liParam) const
    {
        CGS_ASSERT_AT(mbMessagesUsed,
                      "mbMessagesUsed", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 241);
        CGS_ASSERT_AT(liString < CgsGui::GuiHudMessageData::KI_MAX_NUM_STRINGS,
                      "liString < CgsGui::GuiHudMessageData::KI_MAX_NUM_STRINGS",
                      BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 242);
        CGS_ASSERT_STREAM_AT(liMessageIndex >= 0 && liMessageIndex < mMessagesPtr->miHudMessageCount,
                             "Invalid message index", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 243);
        CGS_ASSERT_STREAM_AT(liParam >= 0 && liParam < CgsGui::GuiHudMessageData::KI_MAX_PARAMS_PER_STRING,
                             "Invalid message index", BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE, 244);

        return mMessagesPtr->mppHudMessageData[liMessageIndex]->maaeParams[liString][liParam];
    }

#undef BRN_HUD_MESSAGE_CONTROLLER_ASSERT_FILE

    // ARTIST calls these header-defined searches from 0x824FD540 and 0x824FD5F8.
    inline s32 HudMessageController::GetNextMessageIdInGroup(
        s32 liCurrentIndex, CgsGui::HudMessageGroups leGroup) const
    {
        s32 liNextIndex;
        for (liNextIndex = liCurrentIndex + 1; liNextIndex < mMessagesPtr->miHudMessageCount; ++liNextIndex)
        {
            if (mMessagesPtr->mppHudMessageData[liNextIndex]->meMessageGroup == leGroup ||
                leGroup == CgsGui::E_HUDMESSAGEGROUP_ALL)
                return liNextIndex;
        }
        for (liNextIndex = 0; liNextIndex < liCurrentIndex; ++liNextIndex)
        {
            if (mMessagesPtr->mppHudMessageData[liNextIndex]->meMessageGroup == leGroup ||
                leGroup == CgsGui::E_HUDMESSAGEGROUP_ALL)
                return liNextIndex;
        }
        return liCurrentIndex;
    }

    inline s32 HudMessageController::GetPreviousMessageIdInGroup(
        s32 liCurrentIndex, CgsGui::HudMessageGroups leGroup) const
    {
        s32 liPreviousIndex;
        for (liPreviousIndex = liCurrentIndex - 1; liPreviousIndex >= 0; --liPreviousIndex)
        {
            if (mMessagesPtr->mppHudMessageData[liPreviousIndex]->meMessageGroup == leGroup ||
                leGroup == CgsGui::E_HUDMESSAGEGROUP_ALL)
                return liPreviousIndex;
        }
        for (liPreviousIndex = mMessagesPtr->miHudMessageCount - 1;
             liPreviousIndex > liCurrentIndex; --liPreviousIndex)
        {
            if (mMessagesPtr->mppHudMessageData[liPreviousIndex]->meMessageGroup == leGroup ||
                leGroup == CgsGui::E_HUDMESSAGEGROUP_ALL)
                return liPreviousIndex;
        }
        return liCurrentIndex;
    }

}
