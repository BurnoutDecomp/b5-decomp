#include "SDKs/Realmc/RealmcIfaceXenonMessageFilter.h"

#include <new>   // placement new -- the console constructs each Response in place

// ===========================================================================
// RealmcIface::XenonMessageFilter -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Both SHAPE and BODY come from the console
// pseudocode + asm. See RealmcIfaceXenonMessageFilter.h for the layout, the
// vtable and the FLAG notes.
// ===========================================================================

namespace RealmcIface
{

namespace
{

// The hidden-message bits the MessageClear handler tests.
const uint32_t KU_HIDDEN_MESSAGE_BIT_0200 = 0x200;
const uint32_t KU_HIDDEN_MESSAGE_BIT_2000 = 0x2000;

} // namespace

// ---------------------------------------------------------------------------
// XenonMessageFilter::XenonMessageFilter
//
// MessageFilter(pMemcardState); store the XenonMessageFilter vtable; clear the
// state byte at +0x10.
// ---------------------------------------------------------------------------
XenonMessageFilter::XenonMessageFilter(RealmcCore::MemcardState* pMemcardState)
    : RealmcCore::MessageFilter(pMemcardState),
      mbState(false)
{
}

// ---------------------------------------------------------------------------
// XenonMessageFilter::ProcessMessage(MessageClear*) -- processor slot +0x44
//
//   if (state->GetMainTask() == 2) {
//     if (state->GetCurrentTask() == 16)                   answer 1
//     else if (state->GetCurrentTask() == 2 && !mbState)   answer 1
//   }
//   if (state->GetMainTask() == 8  && (state->GetHiddenMessages() & 0x200))   answer 1
//   if (state->GetMainTask() == 16 && (state->GetHiddenMessages() & 0x2000))  answer 1
//
// The message itself is not read. Every query goes back to the MemcardState
// (each takes its lock), in the console's order.
// ---------------------------------------------------------------------------
void XenonMessageFilter::ProcessMessage(RealmcCore::MessageClear* /*pMessage*/)
{
    if (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetMainTask() == 2)
    {
        if (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetCurrentTask() == 16)
        {
            void* const lpMem = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
            RealmcCore::ResponsePtr lAnswer(lpMem ? new (lpMem) RealmcCore::Response(1) : 0);
            maResponse = lAnswer;
        }
        else if (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetCurrentTask() == 2 && !mbState)
        {
            void* const lpMem = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
            RealmcCore::ResponsePtr lAnswer(lpMem ? new (lpMem) RealmcCore::Response(1) : 0);
            maResponse = lAnswer;
        }
    }

    if (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetMainTask() == 8 &&
        (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetHiddenMessages() & KU_HIDDEN_MESSAGE_BIT_0200) != 0)
    {
        void* const lpMem = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
        RealmcCore::ResponsePtr lAnswer(lpMem ? new (lpMem) RealmcCore::Response(1) : 0);
        maResponse = lAnswer;
    }

    if (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetMainTask() == 16 &&
        (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetHiddenMessages() & KU_HIDDEN_MESSAGE_BIT_2000) != 0)
    {
        void* const lpMem = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
        RealmcCore::ResponsePtr lAnswer(lpMem ? new (lpMem) RealmcCore::Response(1) : 0);
        maResponse = lAnswer;
    }
}

// ---------------------------------------------------------------------------
// XenonMessageFilter::ProcessMessage(MessageTrc*) -- processor slot +0x48
//
//   if (state->GetAutosaveState() == 1) {           (the returned byte compared to 1)
//     n = message's Trc option count                 (the word at message +0x1C)
//     if (n == 1)      answer 1
//     else if (n == 2) answer 2
//   }
// ---------------------------------------------------------------------------
void XenonMessageFilter::ProcessMessage(RealmcCore::MessageTrc* pMessage)
{
    if (static_cast<RealmcCore::MemcardState*>(mpHandler)->GetAutosaveState() == true)   // 0x82B54C5C compares with 1
    {
        const u32 luNumOptions = static_cast<u32>(pMessage->GetTrc().GetNumOptions());
        if (luNumOptions == 1)
        {
            void* const lpMem = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
            RealmcCore::ResponsePtr lAnswer(lpMem ? new (lpMem) RealmcCore::Response(1) : 0);
            maResponse = lAnswer;
        }
        else if (luNumOptions == 2)
        {
            void* const lpMem = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
            RealmcCore::ResponsePtr lAnswer(lpMem ? new (lpMem) RealmcCore::Response(2) : 0);
            maResponse = lAnswer;
        }
    }
}

// ---------------------------------------------------------------------------
// XenonMessageFilter::Reset -- MessageFilter slot +0x5C
//
// Store 0 to the state byte at +0x10.
// ---------------------------------------------------------------------------
void XenonMessageFilter::Reset()
{
    mbState = false;
}

// ---------------------------------------------------------------------------
// XenonMessageFilter::~XenonMessageFilter
//
// Reinstall the XenonMessageFilter vtable and run ~MessageFilter; the vector
// deleting destructor then frees 20 bytes through FreeMemSize when its delete
// flag is set. The body is empty: the base dtor does the teardown.
// ---------------------------------------------------------------------------
XenonMessageFilter::~XenonMessageFilter()
{
}

} // namespace RealmcIface
