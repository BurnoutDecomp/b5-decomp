#include "SDKs/Realmc/RealmcIfaceGameCallbackProcessor.h"
#include "SDKs/Realmc/RealmcIfaceOpaqueMessages.h"
#include "SDKs/Realmc/RealmcIfaceMessageSetActiveCardDone.h"
#include "SDKs/Realmc/RealmcIfaceMessageCardRemoved.h"
#include "SDKs/Realmc/RealmcIfaceMessageCheckLoadedData.h"
#include "SDKs/Realmc/RealmcIfaceMessageSetAutosaveDone.h"
#include "SDKs/Realmc/RealmcIfaceMessageLoadDone.h"
#include "SDKs/Realmc/RealmcIfaceMessageSaveDone.h"
#include "SDKs/Realmc/RealmcIfaceMessages.h"
#include "SDKs/Realmc/RealmcMessage.h"
#include "SDKs/Realmc/RealmcCoreMessageClear.h"
#include "SDKs/Realmc/RealmcTrc.h"

#include <new>

// ===========================================================================
// RealmcIface::GameCallbackProcessor -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// No reference source / no DWARF: both SHAPE and BODY come from the X360 pseudocode +
// asm. See RealmcIfaceGameCallbackProcessor.h for the layout, the base
// (RealmcCore::IMessageProcessor), and the FLAG notes.
//
// Bodied here:
//   GameCallbackProcessor::GameCallbackProcessor @0x82B54968
//   GameCallbackProcessor::ProcessMessage        @0x82B54388
//   GameCallbackProcessor::~GameCallbackProcessor@0x82B54340
//   GameCallbackProcessor::`vector deleting destructor` @0x82B549B8
//     (compiler-generated from the virtual dtor + the class operator delete)
//   the 20 message handlers in vtable off_821486B8 (0x82B543F0..0x82B54B60)
// ===========================================================================

namespace RealmcIface
{

// ---------------------------------------------------------------------------
// GameCallbackProcessor::GameCallbackProcessor @ 0x82B54968
//
//   stw  r4, 4(this)                     -> mpGameInterface = pGameInterface
//   stw  off_821486B8, 0(this)           -> final GameCallbackProcessor vtable
//   stw  r5, 8(this)                     -> mpQueue = pQueue
//   bl   RealmcCore::MessagePtr::EMPTY_MESSAGE
//   addi r3, this, 0xC ; bl sub_82C457F8 -> construct maMessage(EMPTY_MESSAGE())
//
// The vtable store at +0 is MSVC's derived-ctor prologue; the MessagePtr subobject
// at +0xC is constructed bound to the shared empty message, AddRefing it -- exactly
// RealmcCore::MessagePtr's own ctor (the same idiom RealmcCore::MessageFilter uses).
// ---------------------------------------------------------------------------
GameCallbackProcessor::GameCallbackProcessor(IGameInterface* pGameInterface,
                                             RealmcCore::MessageQueue* pQueue)
    : mpGameInterface(pGameInterface),
      mpQueue(pQueue),
      maMessage(RealmcCore::MessagePtr::EMPTY_MESSAGE())   // binds + AddRefs the empty message
{
}

// ---------------------------------------------------------------------------
// GameCallbackProcessor::ProcessMessage @ 0x82B54388
//
//   addi r3, sp, resp ; addi r30, this, 0xC
//   bl   RealmcCore::ResponsePtr::ResponsePtr   -> ResponsePtr lResponse(pResponse)
//   mr   r5, r3 ; mr r4, r30 ; lwz r3, 8(this)
//   bl   RealmcCore::MessageQueue::PostResponse -> mpQueue->PostResponse(maMessage, lResponse)
//   addi r3, sp, resp
//   bl   RealmcCore::ResponsePtr::~ResponsePtr  -> ~lResponse (Release)
//   bl   RealmcCore::MessagePtr::EMPTY_MESSAGE
//   mr   r4, r3 ; mr r3, r30
//   bl   RealmcCore::MessagePtr::operator=      -> maMessage = MessagePtr(EMPTY_MESSAGE())
//
// The stack ResponsePtr is scoped so its destructor (Release) runs BEFORE the held
// message is reset, matching the X360's explicit ~ResponsePtr ahead of the rebind.
// The rebind is modelled exactly as RealmcCore::MessageFilter::FilterMessage does:
// build a temporary MessagePtr over the empty message and assign it (operator=
// releases the old held message and AddRefs the empty one). Nothing reads the
// handler's result.
// ---------------------------------------------------------------------------
void GameCallbackProcessor::ProcessMessage(RealmcCore::Response* pResponse)
{
    // Post the (held message, response) pair onto the cross-thread queue. ARTIST 0x82B543A8..0x82B543C0 passes the
    // ResponsePtr constructor's returned address straight to PostResponse and releases it afterwards: the response
    // wrapper is a temporary of the call expression (no DWARF for Realmc).
    mpQueue->PostResponse(maMessage, RealmcCore::ResponsePtr(pResponse));

    // Reset the held message back to the shared empty message.
    maMessage = RealmcCore::MessagePtr::EMPTY_MESSAGE();
}

// ARTIST slot +0x04, handler @0x82B54740.
void GameCallbackProcessor::ProcessMessage(MessageSetActiveCardDone* pMessage)
{
    mpGameInterface->SetActiveCardDone(pMessage->GetField08(), pMessage->GetField0C());
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x08 points at the shared no-op body 0x82AD5078.
void GameCallbackProcessor::ProcessMessage(MessageSlot08Payload*)
{
}

// ARTIST slot +0x0C, handler @0x82B54950. This callback returns directly and
// ARTIST does not post a queue response on this path.
void GameCallbackProcessor::ProcessMessage(MessageCardRemoved*)
{
    mpGameInterface->CardRemoved();
}

// ARTIST slot +0x10, handler @0x82B547B8.
void GameCallbackProcessor::ProcessMessage(MessageCheckLoadedData* pMessage)
{
    const bool lbLoadedDataIsValid = mpGameInterface->CheckLoadedData(
        pMessage->GetCount(), pMessage->GetEntries());

    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
    RealmcCore::Response* const lpResponse = lpMemory
        ? new (lpMemory) RealmcCore::Response(lbLoadedDataIsValid)
        : 0;
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, RealmcCore::ResponsePtr(lpResponse));
}

// ARTIST slot +0x14, handler @0x82B548E0.
void GameCallbackProcessor::ProcessMessage(MessageClearEntriesPayload* pMessage)
{
    mpGameInterface->ClearEntries();
    RealmcCore::MessagePtr lMessage(&pMessage->mHeader);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x18, handler @0x82B54860.
void GameCallbackProcessor::ProcessMessage(MessageSetAutosaveDone* pMessage)
{
    mpGameInterface->SetAutosaveDone(
        static_cast<s32>(pMessage->GetField08()),
        static_cast<s32>(pMessage->GetField0C()),
        static_cast<s32>(pMessage->GetField10()));
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x1C points at the shared no-op body 0x82AD5078.
void GameCallbackProcessor::ProcessMessage(MessageSlot1CPayload*)
{
}

// ARTIST slot +0x20, handler @0x82B546C0.
void GameCallbackProcessor::ProcessMessage(MessageCallback3CPayload* pMessage)
{
    mpGameInterface->Callback3C(pMessage->maArguments[0],
                                pMessage->maArguments[1],
                                pMessage->maArguments + 2);
    RealmcCore::MessagePtr lMessage(&pMessage->mHeader);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x24, handler @0x82B54648. It forwards the address of +0x08,
// rather than loading a pointer from that word.
void GameCallbackProcessor::ProcessMessage(MessageFoundEntryPayload* pMessage)
{
    mpGameInterface->FoundEntry(pMessage->maPayload08);
    RealmcCore::MessagePtr lMessage(&pMessage->mHeader);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x28, handler @0x82B545D0.
void GameCallbackProcessor::ProcessMessage(MessageFindEntriesDonePayload* pMessage)
{
    mpGameInterface->FindEntriesDone(pMessage->muField08, pMessage->muField0C);
    RealmcCore::MessagePtr lMessage(&pMessage->mHeader);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x2C points at the shared no-op body 0x82AD5078.
void GameCallbackProcessor::ProcessMessage(MessageSlot2CPayload*)
{
}

// ARTIST slot +0x30, handler @0x82B54550.
void GameCallbackProcessor::ProcessMessage(MessageLoadDone* pMessage)
{
    mpGameInterface->LoadDone(pMessage->GetId(), pMessage->GetField24(),
                              pMessage->GetField1C(), pMessage->GetField20());
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x34, handler @0x82B54B60.
void GameCallbackProcessor::ProcessMessage(MessageSaveDone* pMessage)
{
    mpGameInterface->SaveDone(pMessage->GetId(), pMessage->GetField1C(),
                              pMessage->GetText());
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x38, handler @0x82B54AC0.
void GameCallbackProcessor::ProcessMessage(MessageSaveCheckDonePayload* pMessage)
{
    // ARTIST 0x82B54AE0..0x82B54B00: a null pointer for an empty range, the count computed either way.
    mpGameInterface->SaveCheckDone(
        pMessage->muField08, pMessage->muField0C, pMessage->muField20, pMessage->muField24,
        pMessage->mpValuesBegin != pMessage->mpValuesEnd ? pMessage->mpValuesBegin : 0,
        static_cast<s32>(pMessage->mpValuesEnd - pMessage->mpValuesBegin));
    RealmcCore::MessagePtr lMessage(&pMessage->mHeader);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x3C, handler @0x82B544D8.
void GameCallbackProcessor::ProcessMessage(MessageBootupDone* pMessage)
{
    mpGameInterface->BootupCheckDone(pMessage->GetResult());
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x40, handler @0x82B54460.
void GameCallbackProcessor::ProcessMessage(MessageShowAutosaveIcon* pMessage)
{
    mpGameInterface->ShowAutosaveIcon(pMessage->IsVisible());
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x44, handler @0x82B543F0.
void GameCallbackProcessor::ProcessMessage(RealmcCore::MessageClear* pMessage)
{
    mpGameInterface->ClearMessage();
    RealmcCore::MessagePtr lMessage(pMessage);
    mpQueue->PostResponse(lMessage, const_cast<RealmcCore::ResponsePtr&>(RealmcCore::ResponsePtr::EMPTY_RESPONSE()));
}

// ARTIST slot +0x48, handler @0x82B54A08. Keep the prompt alive while the game
// UI owns it; a zero-option prompt answers through the native empty Response.
void GameCallbackProcessor::ProcessMessage(RealmcCore::MessageTrc* pMessage)
{
    maMessage = RealmcCore::MessagePtr(pMessage);

    // ARTIST 0x82B54A40..0x82B54A6C loads the four option texts one by one and reads the count again after the call.
    const char* laOptions[4];
    laOptions[0] = reinterpret_cast<const char*>(pMessage->GetTrc().GetOptionText(0));
    laOptions[1] = reinterpret_cast<const char*>(pMessage->GetTrc().GetOptionText(1));
    laOptions[2] = reinterpret_cast<const char*>(pMessage->GetTrc().GetOptionText(2));
    laOptions[3] = reinterpret_cast<const char*>(pMessage->GetTrc().GetOptionText(3));

    mpGameInterface->ShowMessage(reinterpret_cast<const char*>(pMessage->GetTrc().GetMessageText()),
                                 static_cast<u32>(pMessage->GetTrc().GetNumOptions()), laOptions);
    if (static_cast<u32>(pMessage->GetTrc().GetNumOptions()) == 0)
        RealmcCore::ResponsePtr::EMPTY_RESPONSE().Apply(this);
}

// ARTIST slot +0x4C points at the shared no-op body 0x82AD5078.
void GameCallbackProcessor::ProcessMessage(RealmcCore::MessageString*)
{
}

// ARTIST slot +0x54 points at the shared no-op body 0x82AD5078.
void GameCallbackProcessor::ProcessMessage(RealmcCore::Message*)
{
}

// ---------------------------------------------------------------------------
// GameCallbackProcessor::~GameCallbackProcessor @ 0x82B54340
//
//   stw  off_821486B8, 0(this)           -> (re)install the final vtable
//   addi r3, this, 0xC
//   bl   RealmcCore::MessagePtr::~MessagePtr  -> tear down maMessage (Release + null)
//   stw  off_82148660, 0(this)           -> restore the abstract-base vtable
//
// The embedded MessagePtr subobject's destructor (Release the held message) is the
// only real work; the two vtable stores frame the base-class teardown the compiler
// emits. The member is destroyed automatically -- the X360's inlined
// MessagePtr::~MessagePtr on this+0xC.
// ---------------------------------------------------------------------------
GameCallbackProcessor::~GameCallbackProcessor()
{
}

} // namespace RealmcIface
