#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x8267A4D4 uses the relative header path.
#include "SharedClasses/DataLists/BrnHudMessageController.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"  // [gateui r3] AcquireResourceResponse (AddMessages)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"    // [gateui r3] ResourceHandle (the bind)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                          // [gateui r3] BrnGui::GuiHudMessage (GetMessage's input)
#include "GameShared/GameClasses/Core/CgsID.h"                           // [gateui r3] CgsIDCompress / CgsIDUnCompress / CgsIDConvertToString
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                  // [gateui r3] CgsCore::SPrintf
#include "GameShared/GameClasses/Development/Log/CgsLog.h"               // [gateui r3] gpDebugPrint / gxMessageFilterFlags

// BrnResource::HudMessageController -- reconstructed from BURNOUT_X360_ARTIST.XEX
// (DWARF primary file SharedClasses/DataLists/BrnHudMessageController.cpp).
//
// ARTIST entry points (the header defines the accessors at 0x824FC108-0x824FC770):
//   HudMessageController::Construct                      @ 0x82676600   (ICF-folded, see below)
//   HudMessageController::AddMessages                    @ 0x8267D580   (cpp:230/234)
//   HudMessageController::GetIndexFromMessageHash        @ 0x8267D4C8   (cpp:144)
//   HudMessageController::GetMessageTimeToWaitFromIndex  @ 0x824FC678
//   HudMessageController::GetMessageAvailabilityBitset   @ 0x824FC770
//   HudMessageController::GetMessageHashFromIndex        @ 0x824FC108
//   HudMessageController::GetMessageParamCount           @ 0x824FC200
//   HudMessageController::GetMessageParamType            @ 0x824FC328
//   HudMessageController::GetNextMessageIdInGroup        @ 0x824FC4C0
//   HudMessageController::GetPreviousMessageIdInGroup    @ 0x824FC5A0
//
// The loaded record fields are named per the full DWARF GuiHudMessageData/Resource layout
// (mppHudMessageData / miHudMessageCount / mMessageIdHash / muAvailabilityBitSet / mfTimeToWait
// / meMessageGroup / maiParamCount / maaeParams). The X360 re-derefs the resource pointer
// (ResourcePtr<GuiHudMessageResource>::operator->) on every count check + record fetch.

namespace BrnResource
{

#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/DataLists/BrnHudMessageController.cpp"

// [gateui r3] @ 0x82676600 -- the whole body is `*(u8*)this = 0`, i.e. mbMessagesUsed = false.
// There is no distinct `HudMessageController::Construct` symbol in the ARTIST image: the
// compiler ICF-FOLDED it onto CgsResource::ResourceIO::FileSystemStatusInterface::Construct
// (same three instructions, `li r11,0 / stb r11,0(r3) / blr`). The identification is not a
// guess -- BrnResource::GameDataModule::Construct @0x82671B90 calls that folded symbol at
// 0x82671D20 on `this + 0x65950`, and 0x65950 is EXACTLY the object
// GameDataModule::PrepareHudMessages @0x8266CB1C hands to AddMessages
// (`addis r3, r30, 6 / addi r3, r3, 0x5950`). The ResourcePtr half is zeroed one level up by
// the module ctor @0x827E32E4 (`stw r31, 0(this+0x65954)` / `stw r31, 4(...)` == the X360
// 2-word BaseResourcePtr identity); on this host the ResourcePtr's own default ctor owns
// that, so the body below is the console's store list, no more and no less.
void HudMessageController::Construct()
{
    mbMessagesUsed = false;
}

// @ 0x8267D580 -- adopt an acquired GuiHudMessageResource. The console reads the response's
// resource HANDLE pair (`CreateFromHandle(this + 4, response + 24)` -- +0x18/+0x1C on the
// 32-bit target == {mpResourceMemory, mpSourceEntry}), so the bind is spelled by NAME here
// and rides the public ResourcePtr assign-from-handle (which is the same CreateFromHandle).
// Both asserts are the console's own, non-gating, in the console's order: the "already
// loaded" tripwire fires BEFORE the bind (the X360 falls straight through it), and the
// 300-message cap is checked AFTER, by re-dereferencing the freshly bound pointer.
void HudMessageController::AddMessages(const CgsResource::Events::AcquireResourceResponse* lpResource)
{
    CGS_ASSERT_STREAM_AT(!mbMessagesUsed,
                         "Trying to add a message resource when one is already loaded",
                         CGS_ARTIST_FILE, 230);

    mMessagesPtr = lpResource->GetHandle();

    // ARTIST 0x8267D638 compares the signed count with the unsigned cap as a
    // signed word. The streamed diagnostic rereads the count at 0x8267D694.
    CGS_ASSERT_STREAM_AT(mMessagesPtr->miHudMessageCount <= static_cast<s32>(KU_MAX_NUMBER_OF_MESSAGES),
                         "Too many hud messages loaded : " << mMessagesPtr->miHudMessageCount,
                         CGS_ARTIST_FILE, 234);

    mbMessagesUsed = true;
}

// [gateui r3] @ 0x8267E528 -- FORMAT one queued GuiHudMessage against the loaded table into
// the HudMessageEvent the HUD component actually renders. (Not in the JSON export set --
// recovered from a private copy of the ARTIST .i64 with headless idat.) This was the last
// unresolved external in the HUD-message publication path: InGameMessagesComponent::AddMessage
// @0x8243DC68 calls it, so without it BrnInGameMessagesComponent.cpp cannot be mounted and
// BrnFBurnMainHudState::UpdateRunning case 154 cannot link.
//
// Field map (X360 store-for-store; the source record is CgsGui::GuiHudMessageData, the
// destination BrnResource::HudMessageEvent):
//   out.mHudMessageId          <- data +0x110 mMessageIdHash          (a3+0    <- v15+272)
//   out.macMessageStyle[32]    <- data +0x0C0 macMessageStyle  (SPrintf "%s")  (a3+1044)
//   out.macIcon[32]            <- data +0x0E0 macDefaultIcon   (SPrintf "%s")  (a3+1076)
//   out.miPriority             <- data +0x124 miPriority              (a3+8    <- v15+292)
//   out.miForceRemoveThreshold <- data +0x128 miForceRemoveThreshold  (a3+12   <- v15+296)
//   out.mfDuration             <- data +0x11C mfDuration              (a3+20   <- v15+284)
//   per string i in 0..2:
//     out.maiStringParamCount[i] <- lpInMessage->GetParamCount(i)     (a3+1032+4i)
//     out.maacString[i][64]      <- data maacStringId[i] (SPrintf "%s")(a3+24+64i <- v15+64i)
//     per param p < that count:  lpInMessage->GetParam(&out.maacStringParam[i][p], i, p)
//
// FAITHFUL ODDITY: out.miGroup (+0x10) is NEVER written -- the console leaves whatever the
// caller's stack held. Reproduced (InGameMessagesComponent never reads it).
//
// The two per-string asserts are the console's own diagnostics and are non-gating: a
// parameter-count mismatch between the queued message and the table is logged, not fixed.
bool HudMessageController::GetMessage(const BrnGui::GuiHudMessage* lpInMessage,
                                      HudMessageEvent* lpOutMessage) const
{
    if (!mbMessagesUsed)
    {
        CGS_FAIL_AT("Message bundle not loaded", CGS_ARTIST_FILE, 60);   // cpp:60
        return false;
    }

    CGS_ASSERT_STREAM_AT(lpInMessage != 0, "Invalid in message", CGS_ARTIST_FILE, 64);
    CGS_ASSERT_STREAM_AT(lpOutMessage != 0, "Invalid out message", CGS_ARTIST_FILE, 65);

    s32 liIndex = GetIndexFromMessageHash(lpInMessage->mMessageIdHash);
    if (liIndex == -1)
    {
        // Unknown id: log it by name and fall back to the table's "TestDefault" entry.
        char lacCurrentHash[13];
        CgsIDUnCompress(lpInMessage->mMessageIdHash, lacCurrentHash);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Hud Message not found with hash \""
                                       << lacCurrentHash << "\"\n";
        }

        liIndex = GetIndexFromMessageHash(CgsIDCompress("TestDefault"));
        if (liIndex == -1)
        {
            CGS_FAIL_AT("Can't find default hud message to display", CGS_ARTIST_FILE, 80);   // cpp:80
            return false;
        }
    }

    const CgsGui::GuiHudMessageData* lpMessageDetails = mMessagesPtr->mppHudMessageData[liIndex];

    lpOutMessage->mHudMessageId = lpMessageDetails->mMessageIdHash;

    // The console stringises the INCOMING id (not the resolved record's) purely so the two
    // per-string asserts below can name the message.
    char lacCurrentMessageHash[13];
    CgsIDConvertToString(lpInMessage->mMessageIdHash, lacCurrentMessageHash);

    CgsCore::SPrintf(lpOutMessage->macMessageStyle,
                     HudMessageEvent::KI_FLASH_FRAME_LABEL_LENGTH, "%s", lpMessageDetails->macMessageStyle);
    CgsCore::SPrintf(lpOutMessage->macIcon,
                     HudMessageEvent::KI_FLASH_FRAME_LABEL_LENGTH, "%s", lpMessageDetails->macDefaultIcon);

    lpOutMessage->miPriority             = lpMessageDetails->miPriority;
    lpOutMessage->miForceRemoveThreshold = lpMessageDetails->miForceRemoveThreshold;
    lpOutMessage->mfDuration             = lpMessageDetails->mfDuration;

    s32 liIter;
    s32 liIter2;
    for (liIter = 0; liIter < HudMessageEvent::KI_MAX_NUM_STRINGS; ++liIter)
    {
        lpOutMessage->maiStringParamCount[liIter] = lpInMessage->GetParamCount(liIter);

        CgsCore::SPrintf(lpOutMessage->maacString[liIter],
                         HudMessageEvent::KI_STRING_ID_LENGTH, "%s",
                         lpMessageDetails->maacStringId[liIter]);

        // Non-gating: `> 8` is the console's own (deliberately loose) sanity bound, twice the
        // real KI_MAX_PARAMS_PER_STRING.
        CGS_ASSERT_STREAM_AT(lpOutMessage->maiStringParamCount[liIter] <= 8,
                             "Invalid parameter count. Was the Gui Message constructed ("
                                 << lacCurrentMessageHash << ")?",
                             CGS_ARTIST_FILE, 113);
        CGS_ASSERT_STREAM_AT(lpInMessage->GetParamCount(liIter) == lpMessageDetails->maiParamCount[liIter],
                             "Wrong number of parameters (" << lpInMessage->GetParamCount(liIter)
                                 << " of " << lpMessageDetails->maiParamCount[liIter]
                                 << ") passed in for message named " << lacCurrentMessageHash << "\n",
                             CGS_ARTIST_FILE, 114);

        for (liIter2 = 0; liIter2 < lpOutMessage->maiStringParamCount[liIter]; ++liIter2)
        {
            lpInMessage->GetParam(&lpOutMessage->maacStringParam[liIter][liIter2],
                                  liIter, liIter2);

            if (lpOutMessage->maacStringParam[liIter][liIter2].meParamType !=
                    lpMessageDetails->maaeParams[liIter][liIter2] &&
                (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "Incorrect parameter passed to a hud message (" << lacCurrentMessageHash
                    << "). Got ("
                    << static_cast<s32>(lpOutMessage->maacStringParam[liIter][liIter2].meParamType)
                    << ") Expected ("
                    << static_cast<s32>(lpMessageDetails->maaeParams[liIter][liIter2]) << ")\n";
            }
        }
    }
    return true;
}

// @ 0x8267D4C8 -- linear-scan the loaded message table for the record whose 64-bit
// message-id hash matches; -1 when the bundle is not loaded (non-gating assert,
// cpp:148) or the hash is absent.
s32 HudMessageController::GetIndexFromMessageHash(CgsID lId) const
{
    if (!mbMessagesUsed)
    {
        CGS_FAIL_AT("Message bundle not loaded", CGS_ARTIST_FILE, 148);
        return -1;
    }

    for (s32 liIndex = 0; liIndex < mMessagesPtr->miHudMessageCount; ++liIndex)
    {
        if (mMessagesPtr->mppHudMessageData[liIndex]->mMessageIdHash == lId)
            return liIndex;
    }
    return -1;
}

// [gateui r3] DWARF h:148. No standalone X360 symbol: the ARTIST build inlines this accessor
// at every site as the bare `lwz r11, 8(resource)` that GetIndexFromMessageHash @0x8267D4C8
// (0x8267D50C) and AddMessages @0x8267D580 (`result[2] > 300`) both open-code -- i.e. it is
// exactly miHudMessageCount off the bound resource. Bodied here because the header declares
// it (so it is an LNK2019 the day any consumer names it) and because PrepareHudMessages'
// `[UI-gate] hud controller bound msgs=` rung needs the count by name rather than by reaching
// through the private ResourcePtr. Loaded-guard is non-gating, like every sibling above.
s32 HudMessageController::GetMessageLoadedCount() const
{
    CGS_ASSERT(mbMessagesUsed, "mbMessagesUsed");

    return mMessagesPtr->miHudMessageCount;
}

#undef CGS_ARTIST_FILE

}
