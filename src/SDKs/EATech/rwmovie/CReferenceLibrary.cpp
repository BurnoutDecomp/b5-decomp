// ===========================================================================
// SDKs/EATech/rwmovie/CReferenceLibrary.cpp
//
// CReferenceLibrary -- reference-frame pool for the RTCMV/WMV video-object encoder.
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative.
//
//   CReferenceLibrary::AddFrame              0x82A03F28
//   CReferenceLibrary::RemoveFrame           0x82A03ED8
//   CReferenceLibrary::CloseReferenceLibrary 0x82A04068
//   CReferenceLibrary::SetupReferenceLibrary 0x82A04198
//   CReferenceLibrary::~CReferenceLibrary    0x82A04190
//
// The frames live in a CQueue; each queue element is a raw-allocated PictureCYUV420. The X360
// inlines CQueue::AddElement(frame, 0) into AddFrame and CQueue::RemoveElement(&frame, 0) into
// the CloseReferenceLibrary drain loop; both are de-inlined here to the real CQueue methods
// (store-for-store equivalent). XMemAlloc/XMemFree (declared in CQueue.h) are the raw XDK heap
// API, called with no `this` argument and attributes 0x248C8000 -- the same convention as every
// sibling rwmovie TU.
// ===========================================================================

#include "SDKs/EATech/rwmovie/CReferenceLibrary.h"


#include "SDKs/EATech/rwmovie/CQueue.h"
#include "SDKs/EATech/rwmovie/PictureCYUV420.h"

// CQueue shares this file: ARTIST keeps its functions between the library's (0x82A03C58..0x82A04190) and expands
// AddElement and RemoveElement in AddFrame and CloseReferenceLibrary.

// CQueue::DestroyQueue @0x82A03C58: every node of the free list, then of the active list.
void CQueue::DestroyQueue()
{
    Node* lpNode = mpFreeHead;
    while (lpNode != 0)
    {
        Node* lpNext = lpNode->mpNext;
        delete lpNode;
        lpNode = lpNext;
    }

    lpNode = mpHead;
    while (lpNode != 0)
    {
        Node* lpNext = lpNode->mpNext;
        delete lpNode;
        lpNode = lpNext;
    }
}

// CQueue::AddElement @0x82A03CC0
s32 CQueue::AddElement(void* lpElement, s32 liIndex)
{
    if (lpElement == 0 || liIndex > miCount)
        return 0;

    Node* lpNode = mpFreeHead;
    mpFreeHead = lpNode->mpNext;
    if (mpFreeHead == 0)
        mpFreeTail = 0;
    lpNode->mpElement = lpElement;

    if (liIndex == 0)
    {
        lpNode->mpNext = mpHead;
        mpHead = lpNode;
        if (mpTail == 0)
            mpTail = lpNode;
    }
    else if (liIndex == -1)
    {
        lpNode->mpNext = 0;
        mpTail = lpNode;
        if (mpHead == 0)
            mpHead = lpNode;
    }
    else
    {
        Node* lpPrevious = mpHead;
        for (s32 liStep = 0; liStep < liIndex - 1; ++liStep)
            lpPrevious = lpPrevious->mpNext;
        lpNode->mpNext = lpPrevious->mpNext;
        lpPrevious->mpNext = lpNode;
        if (lpNode->mpNext == 0)
            mpTail = lpNode;
    }

    ++miCount;
    return 1;
}

// CQueue::RemoveElement @0x82A03DA0
s32 CQueue::RemoveElement(void** lppElement, s32 liIndex)
{
    *lppElement = 0;
    if (liIndex < miCount)
    {
        Node* lpNode;
        if (liIndex == 0)
        {
            lpNode = mpHead;
            mpHead = lpNode->mpNext;
            if (mpHead == 0)
                mpTail = 0;
        }
        else if (liIndex == -1 && miCount == 1)
        {
            lpNode = mpTail;
            mpHead = 0;   // ARTIST leaves mpTail alone here (0x82A03DEC..0x82A03DF4)
        }
        else
        {
            s32 liSteps = liIndex;
            if (liIndex == -1)
                liSteps = miCount - 1;
            Node* lpPrevious = mpHead;
            for (s32 liStep = 0; liStep < liSteps - 1; ++liStep)
                lpPrevious = lpPrevious->mpNext;
            lpNode = lpPrevious->mpNext;
            lpPrevious->mpNext = lpNode->mpNext;
            if (liIndex == -1)
                mpTail = lpPrevious;
        }

        *lppElement = lpNode->mpElement;
        lpNode->mpNext = mpFreeHead;
        mpFreeHead = lpNode;
        if (mpFreeTail == 0)
            mpFreeTail = lpNode;
        --miCount;
        return 1;
    }
    return 0;
}

// CQueue::GetElement @0x82A03E80
s32 CQueue::GetElement(void** lppElement, s32 liIndex)
{
    if (lppElement == 0 || liIndex >= miCount)
        return 0;

    if (liIndex == -1)
        liIndex = miCount - 1;
    Node* lpNode = mpHead;
    for (s32 liStep = 0; liStep < liIndex; ++liStep)
        lpNode = lpNode->mpNext;
    *lppElement = lpNode->mpElement;
    return 1;
}

// ---------------------------------------------------------------------------
// CReferenceLibrary::RemoveFrame  @ 0x82A03ED8
//
// Removes the frame at liIndex (-1 = tail) via CQueue::RemoveElement, adjusting the cursor. The
// out-of-range guard (count != 0 && liIndex <= count-1) is stricter than RemoveElement's own so
// that a -1 (tail) request on an empty queue is rejected here, nulling *lppFrame and returning.
// ---------------------------------------------------------------------------
void CReferenceLibrary::RemoveFrame(PictureCYUV420** lppFrame, s32 liIndex)
{
    const s32 liCount = mpQueue->GetCount();
    if (liCount != 0 && liIndex <= liCount - 1)
    {
        if (liIndex >= 0 || miCurrentIndex == liCount)
            --miCurrentIndex;

        // The X360 tail-calls RemoveElement with the caller's out pointer directly; the queue
        // stores elements as void*, so the frame-pointer slot is passed through untouched.
        mpQueue->RemoveElement(reinterpret_cast<void**>(lppFrame), liIndex);
        return;
    }

    *lppFrame = 0;
}

// ---------------------------------------------------------------------------
// CReferenceLibrary::AddFrame  @ 0x82A03F28
//
// De-inlined CQueue::AddElement(lpFrame, 0): the X360 open-codes the head insert whose guard
// (frame != null && queue count >= 0) is exactly AddElement's success condition, then bumps the
// frame cursor. Returns 0 on success, -100 when the insert could not be performed.
// ---------------------------------------------------------------------------
s32 CReferenceLibrary::AddFrame(PictureCYUV420* lpFrame)
{
    if (!mpQueue->AddElement(lpFrame, 0))
        return -100;

    ++miCurrentIndex;
    return 0;
}

// CQueue::CQueue @0x82A03FA8. With no capacity the free list ends in a node on the stack, as in ARTIST (addi r11,r1,0x50).
CQueue::CQueue(s32* lpiResult, s32 liCapacity)
{
    Node** lppLink = &mpFreeHead;
    Node   lEmpty;
    Node*  lpNode = &lEmpty;

    mpHead     = 0;
    mpTail     = 0;
    mpFreeHead = 0;
    mpFreeTail = 0;
    *lpiResult = 0;
    miCapacity = liCapacity;
    miCount    = 0;

    for (s32 liNode = 0; liNode < liCapacity; ++liNode)
    {
        lpNode = new Node;
        if (!lpNode)
        {
            DestroyQueue();
            *lpiResult = -100;
            return;
        }
        lpNode->mpElement = 0;
        *lppLink = lpNode;
        lppLink  = &lpNode->mpNext;
    }

    mpFreeTail     = lpNode;
    lpNode->mpNext = 0;
    mpTail         = 0;
    mpHead         = 0;
}

// CQueue::~CQueue @0x82A04060 (a branch to DestroyQueue)
CQueue::~CQueue()
{
    DestroyQueue();
}

// ---------------------------------------------------------------------------
// CReferenceLibrary::CloseReferenceLibrary  @ 0x82A04068
//
// Drains the queue -- for every active frame: pop it from the front (inlined
// CQueue::RemoveElement(&frame, 0)), Clean() it, and free it -- then destroys and frees the
// queue itself and nulls the pointer. Reproduces the two-phase teardown of the asm exactly.
// ---------------------------------------------------------------------------
void CReferenceLibrary::CloseReferenceLibrary()
{
    if (mpQueue)
    {
        void* lpFrame;
        mpQueue->RemoveElement(&lpFrame, 0);
        while (lpFrame)
        {
            PictureCYUV420_Clean(static_cast<PictureCYUV420*>(lpFrame));
            if (lpFrame)   // a test of its own (0x82A040F0)
                delete static_cast<PictureCYUV420*>(lpFrame);
            mpQueue->RemoveElement(&lpFrame, 0);
        }

        if (mpQueue)
        {
            delete mpQueue;
            mpQueue = 0;
        }
    }
}

// ---------------------------------------------------------------------------
// CReferenceLibrary::~CReferenceLibrary  @ 0x82A04190 -- non-virtual; tail-calls Close.
// ---------------------------------------------------------------------------
CReferenceLibrary::~CReferenceLibrary()
{
    CloseReferenceLibrary();
}

// ---------------------------------------------------------------------------
// CReferenceLibrary::SetupReferenceLibrary  @ 0x82A04198
//
// Builds the frame pool: allocate + construct the CQueue (liNumFrames capacity), then allocate,
// default-construct and PictureCYUV420_init liNumFrames frames, enqueuing each at the front. All
// error codes flow through *lpiResult; any failure tears the library back down through
// CloseReferenceLibrary. The parameters after liNumFrames are forwarded verbatim to the frame
// init (liNumFrames itself is only the queue capacity / loop count and is not passed on).
// ---------------------------------------------------------------------------
void CReferenceLibrary::SetupReferenceLibrary(s32* lpiResult, const CRct* lpLumaRect, const CRct* lpChromaRect,
                                             s32 liNumFrames, s32 liParam5, s32 liParam6,
                                             s32 liParam7)
{
    miCurrentIndex = 0;
    miReserved08   = 0;

    mpQueue = new CQueue(lpiResult, liNumFrames);
    if (!mpQueue)
    {
        *lpiResult = -3;
        return;
    }

    if (*lpiResult == 0)
    {
        for (s32 liFrame = 0; liFrame < liNumFrames; ++liFrame)
        {
            PictureCYUV420* lpFrame = new PictureCYUV420;
            if (!lpFrame)
            {
                *lpiResult = -3;
                CloseReferenceLibrary();
                return;
            }

            PictureCYUV420_init(lpFrame, lpiResult, lpLumaRect, lpChromaRect, liParam5, liParam6, liParam7);
            if (*lpiResult != 0)
            {
                PictureCYUV420_Clean(lpFrame);
                delete lpFrame;
                CloseReferenceLibrary();
                return;
            }
            mpQueue->AddElement(lpFrame, 0);
        }
        *lpiResult = 0;
    }
    else
    {
        CloseReferenceLibrary();
    }
}
