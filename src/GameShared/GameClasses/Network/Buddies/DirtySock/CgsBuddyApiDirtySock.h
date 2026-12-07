#pragma once

#include "types.hpp"
#include "hlbudapi.h"   // HLBApiRefT, HLBBudT and the HLB* C API

// =============================================================================
// DirtySock HighLevelBuddy (HLB) API as the CGS buddy manager names it.
//
// The handle / record types and the HLB* entry points are the DirtySDK C API
// (hlbudapi.h, global scope, C linkage). The buddy manager spells them through
// CgsNetwork::DirtySock, so they are re-exported here by using-declarations:
// one type and one function per name, whichever spelling a caller uses.
//
// The console's message / invite entry points (HLBApiRegisterNewMsgCallback,
// HLBListSendChatMsg, HLBListMarkBuddyInvitedMe, HLBListCancelGameInvite,
// HLBListAnswerGameInvite) all answer HLB_ERROR_UNSUPPORTED; ARTIST links them as
// one body (0x82B27DF0) but each caller keeps its own entry point's argument list.
// =============================================================================

namespace CgsNetwork
{
namespace DirtySock
{
    using ::HLBApiRefT;
    using ::HLBBudT;

    // Inbound chat / invite message (DWARF buddyapi.h:219-226).
    struct BuddyApiMsgT
    {
        s32         iType;        // +0x00
        s32         iKind;        // +0x04
        s32         iCode;        // +0x08
        u32         uTimeStamp;   // +0x0C
        u32         uUserFlags;   // +0x10
        const char* pData;        // +0x14
    };

    // hlbudapi.h:61 -- buddy presence state. The wrappers only test it against 0
    // (offline) vs non-zero (online), so the concrete enumerators are not needed
    // by this TU; declared as a typedef of the enum tag for the callback signature.
    enum HLBStatE
    {
        E_HLBSTAT_OFFLINE = 0
    };

    // Invite kinds passed as the 3rd arg (eInviteAction) of HLBListAnswerGameInvite. The values
    // are the immediates stored at the X360 call sites (li r5,...):
    //   InviteRevoked stores 1, InviteAccepted / InviteDeclined store 2.
    // DirtySock's HLB_OP_SEND_MSG operation code is 7 (asserted in
    // _MessageSendingCallback: "lnOperation == DirtySock::HLB_OP_SEND_MSG").
    const s32 HLB_MSG_INVITE_REVOKE = 1;
    const s32 HLB_MSG_INVITE_REPLY  = 2;
    const s32 HLB_OP_SEND_MSG       = 7;

    // ---- API lifecycle -------------------------------------------------------
    using ::HLBApiCreate;
    using ::HLBApiDestroy;
    using ::HLBApiDisconnect;
    using ::HLBApiUpdate;
    using ::HLBApiSetUserIndex;

    // ---- Callback registration / sort comparator -----------------------------
    using ::HLBApiRegisterBuddyChangeCallback;
    using ::HLBApiRegisterBuddyPresenceCallback;
    using ::HLBApiSetSortFunction;

    // ---- List queries --------------------------------------------------------
    using ::HLBListGetBuddyCount;
    using ::HLBListGetBuddyByIndex;
    using ::HLBListGetBuddyByName;
    using ::HLBListSort;
    using ::HLBApiRegisterNewMsgCallback;
    using ::HLBListCancelGameInvite;
    using ::HLBListMarkBuddyInvitedMe;
    using ::HLBListAnswerGameInvite;
    using ::HLBListSendChatMsg;

    // ---- Per-buddy queries ---------------------------------------------------
    using ::HLBBudIsRealBuddy;
    using ::HLBBudIsJoinable;
    using ::HLBBudGetState;
    using ::HLBBudGetPresence;
    using ::HLBBudGetName;
    using ::HLBBudIsBlocked;
    using ::HLBBudGetXenonXUID;
}
}
