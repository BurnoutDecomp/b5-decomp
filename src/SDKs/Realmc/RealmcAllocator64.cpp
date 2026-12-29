#include "SDKs/Realmc/RealmcAllocator64.h"
#include "SDKs/Realmc/RealmcCoreAllocator.h"   // g_pRealmcAllocator

#include "SDKs/Realmc/RealmcCore.h"  // RealmcCore::allocator (tagged alloc) / g_pRealmcAllocator
#include "SDKs/EATech/include/EASTL/algorithm.h"  // eastl::max_alt

#include <cstring>  // std::memcpy / std::memmove (DoReallocPt slot copies)

// ===========================================================================
// RealmcCore::allocator<,64> -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// No DWARF: SHAPE and BODIES both come from the X360 asm. See RealmcAllocator64.h for the
// per-offset layout map. Every page / page-array allocation routes through the shared Realmc
// backend (g_pRealmcAllocator), stamped with the "RealmcCore::allocator" tag, matching the
// stateless adaptor allocator in RealmcCore.cpp.
//
// PAGE-ARRAY POINTER ARITHMETIC NOTE. The X360 computes the centring offset and
// the per-page run length in BYTES over a 4-byte-pointer page array (v10 / 4*v4
// are byte spans of dword slots). On the 64-bit host the array elements are 8
// bytes, so the same logical slot counts are reproduced by dividing those X360
// byte spans by the X360 pointer width (4) to recover the slot index, then
// indexing the char*[] array by NAME. This keeps the front/back slots, page
// count and cursor placement semantically identical without asserting the X360
// pointer width on the host.
// ===========================================================================

namespace RealmcCore
{

// ---------------------------------------------------------------------------
// allocator<,64>::allocator @ 0x82C45B48  (export-truncated symbol `Rea`;
// ledger home class:<global>) -- the deque constructor.
//
// MEASURED, raw asm @ 0x82C45B48:
//   mr   r31, r3 ; li r11, 0
//   stw  r11, 0/4/8/0xC/0x10/0x14/0x18/0x1C/0x20/0x24(r31)   ; zero all 10 members
//   bl   RealmcCore::allocator<,64>::DoInit                   ; r3 = this, r4 = a2
//   mr   r3, r31 ; blr                                        ; return this
//
// PARAMETER COUNT: the X360 call site passes a third argument (r5 = the address
// of a 1-byte never-written stack temporary -- an empty/stateless allocator
// object by reference); neither this function nor DoInit reads it, so it is
// dropped on the host. The full measurement is in RealmcAllocator64.h on the
// declaration -- do NOT re-derive it as "the ctor takes one parameter".
//
// INFERENCE: the ten zero-stores are the member init-list; DoInit immediately
// rewrites all ten fields, so the zeroing is the compiler's belt-and-braces.
// Reproduced as an init-list in declaration order (== the X360 store order).
// ---------------------------------------------------------------------------
Allocator64::Allocator64(unsigned int nByteCapacity, const allocator&)
    : mppPageArray(0), mnPageSlots(0),
      mItBegin(), mItEnd()
{
    DoInit(nByteCapacity);
}

// ---------------------------------------------------------------------------
// allocator<,64>::~allocator @ 0x82C45A10  (export-truncated symbol `Re`;
// ledger home class:<global>) -- the deque destructor.
//
// MEASURED, raw asm @ 0x82C45A10:
//   r11 = [this+0x00] (mppPageArray) ; beq -> exit          ; nothing to tear down
//   r11 = [this+0x24] (mItEnd.mpCurrentArrayPtr)  ; r4 = [this+0x14] (mItBegin.mpCurrentArrayPtr)
//   r5  = r11 + 4                                           ; ONE console slot
//   bl  RealmcCore::allocator<,64>::DoFreeSubar             ; (r3 = this, unused)
//   r4  = [this+0x00] ; beq -> exit                         ; redundant re-check
//   r3  = *off_832BE204 (g_pRealmcAllocator) ; r11 = [r3] ; r11 = [r11+0xC]
//   r10 = [this+0x04] (mnPageSlots) ; slwi r5, r10, 2 ; bctrl
//     == g_pRealmcAllocator->Free(mppPageArray, 4 * mnPageSlots)   [vtable +12]
//
// HOST-WIDTH, AND PAIRED WITH DoInit'S ALLOCATION. The `+ 4` on the back slot is
// ONE page-array slot -> `+ 1` in host `char**` arithmetic; the `slwi ..,2` size
// is `4 * mnPageSlots` only because a console slot is 4 bytes. Both console
// literals stay in comments. The sized free below MUST keep the same element
// width as `allocate(sizeof(char*) * luSlots, 0)` in DoInit -- host `char*` is 8
// bytes, so a console-width literal on either side alone is a live heap
// mismatch (MemcardState's capacity-0 deque floors at 8 slots: 32 bytes
// allocated vs 64 freed). They were landed together and must be changed together.
//
// INFERENCE: the second `if (mppPageArray)` is the inner guard of the original
// source's two-step teardown -- nothing between the two loads can write the
// field (DoFreeSubar @ 0x82C453C8 only reads the range and calls Free), so the
// two guards fold into one with identical behaviour.
// ---------------------------------------------------------------------------
Allocator64::~Allocator64()
{
    if (mppPageArray)
    {
        DoFreeSubar(mItBegin.mpCurrentArrayPtr, mItEnd.mpCurrentArrayPtr + 1);   // X360: end = mItEnd.mpCurrentArrayPtr + 4 bytes
        DoFreePtrArray(mppPageArray, mnPageSlots);
    }
}

// ---------------------------------------------------------------------------
// allocator<,64>::DoInit @ 0x82C455C0
//
//   srwi r11, a2, 6 ; addi r30, r11, 1          -> v4 = (a2 >> 6) + 1   (pages)
//   addi r11, r30, 2 ; ... max(., 8)            -> v6 = max((a2>>6)+3, 8) (slots)
//   stw  v6, 4(this)                            -> mnPageSlots = v6
//   backend->Alloc(4*v6, "RealmcCore::allocator", 0) ; stw r3, 0(this)
//                                               -> mppPageArray = array of v6 ptrs
//   r10 = v6 - v4 ; extlwi -> v10 = (2*(v6-v4)) & ~3   (centring byte offset)
//   v11 = mppPageArray + v10 ; v12 = v11 + 4*v4 (front..back slot run, bytes)
//   for (slot = v11; slot < v12; slot += 4)     -> fill each slot with a 256B page
//        *slot = backend->Alloc(0x100, tag, 0)
//   stw  v11, 0x14(this)                        -> mItBegin.mpCurrentArrayPtr = v11
//   mItBegin.mpBegin (+0xC) = *v11 ; mItBegin.mpEnd (+0x10) = *v11 + 0x100 ;
//   mItBegin.mpCurrent (+0x8) = *v11                    -- the X360 store order exactly
//   stw  v12-4, 0x24(this)                      -> mItEnd.mpCurrentArrayPtr = v12 - 4
//   mItEnd.mpBegin = *(v12-4) ; mItEnd.mpEnd = *(v12-4) + 0x100
//   mItEnd.mpCurrent = ((a2 & 0x3F) << 2) + *(v12-4)
//
// The byte spans v10 (centring) and 4*v4 (page run) are dword-slot spans on the
// X360; here they are converted to slot counts (/4) and applied to the char*[]
// array by name.
// ---------------------------------------------------------------------------
void Allocator64::DoInit(unsigned int nByteCapacity)
{
    const unsigned int luPages = (nByteCapacity >> KU_ElementLog) + 1u;
    mnPageSlots = eastl::max_alt(8u, luPages + 2u);   // at least 8 slots (0x82C455D0)

    // HOST WIDTH: a slot is a pointer. PAIRED: ~Allocator64 frees this exact block with `sizeof(char*) * mnPageSlots`.
    mppPageArray = static_cast<char**>(
        mAllocator.allocate(sizeof(char*) * mnPageSlots, 0));

    char** const lppFront = mppPageArray + (mnPageSlots - luPages) / 2u;
    char** const lppEnd   = lppFront + luPages;

    for (char** lppSlot = lppFront; lppSlot < lppEnd; ++lppSlot)
        *lppSlot = static_cast<char*>(mAllocator.allocate(KU_PageBytes, 0));

    mItBegin.SetSubarray(lppFront);
    mItBegin.mpCurrent   = mItBegin.mpBegin;                                // +0x08 read cursor

    mItEnd.SetSubarray(lppEnd - 1);
    mItEnd.mpCurrent   = mItEnd.mpBegin + (nByteCapacity & 0x3Fu) * sizeof(Element);  // element index within the page
}

// ---------------------------------------------------------------------------
// allocator<,64>::DoPopFront @ 0x82C45350
//
//   v2 = mItBegin.mpBegin (0xC) ; if (v2) backend->Free(v2, 0x100)   -> free front page
//   v3 = mItBegin.mpCurrentArrayPtr (0x14) + 4 ; mItBegin.mpCurrentArrayPtr = v3           -> advance one slot
//   v4 = *v3 ; mItBegin.mpBegin = v4 ; mItBegin.mpEnd = v4 + 0x100 ; mItBegin.mpCurrent = v4
//
// CORRECTED (wave L): the comment here previously claimed the freed pointer was
// "not the page begin". It IS the page begin -- +0x0C is the deque iterator's
// `first` and +0x08 the moving read cursor (see the layout map + proof in
// RealmcAllocator64.h; the code was always offset-faithful, only the two member
// NAMES and the comments were inverted). Freeing +0x0C is what the X360 does and
// what is correct: you release a page, never a cursor.
// ---------------------------------------------------------------------------
void Allocator64::DoPopFront()
{
    if (mItBegin.mpBegin)
        g_pRealmcAllocator->Free(mItBegin.mpBegin, KU_PageBytes);

    ++mItBegin.mpCurrentArrayPtr;                 // mItBegin.mpCurrentArrayPtr += 1 slot (X360: +4 bytes)
    mItBegin.mpBegin = *mItBegin.mpCurrentArrayPtr;                       // +0x0C page begin
    mItBegin.mpEnd   = mItBegin.mpBegin + KU_PageBytes;         // +0x10 page end
    mItBegin.mpCurrent   = mItBegin.mpBegin;                        // +0x08 read cursor
}

// ---------------------------------------------------------------------------
// allocator<,64>::DoPushBack @ 0x82C45A80
//
//   v3 = *a2                                                    -> the dword to push
//   if (((mItEnd.mpCurrentArrayPtr - mppPageArray) >> 2) + 1 >= mnPageSlots) -> slots exhausted?
//        DoReallocPt(1, 1)                                       -> grow the array
//   page = backend->Alloc(0x100, tag, 0)
//   *(mItEnd.mpCurrentArrayPtr + 4) = page                                   -> stage page in next slot
//   if (mItEnd.mpCurrent) *mItEnd.mpCurrent = v3                               -> write value at cursor
//   mItEnd.mpCurrentArrayPtr += 4 ; v7 = *mItEnd.mpCurrentArrayPtr                         -> advance onto the page
//   mItEnd.mpBegin = v7 ; mItEnd.mpEnd = v7 + 0x100 ; mItEnd.mpCurrent = v7
//
// The capacity test ((mItEnd.mpCurrentArrayPtr - mppPageArray)/4 + 1 >= mnPageSlots) is a slot-
// index compare; on the host char*[] pointer subtraction already yields slots, so
// no /4 is needed.
// ---------------------------------------------------------------------------
void Allocator64::DoPushBack(const Element* pValue)
{
    Element const lpValue = *pValue;                       // v3 = *a2

    if ((mItEnd.mpCurrentArrayPtr - mppPageArray) + 1 >= static_cast<std::ptrdiff_t>(mnPageSlots))
        DoReallocPt(1, 1);

    void* lpPageRaw = g_pRealmcAllocator->Alloc(KU_PageBytes, "RealmcCore::allocator", 0);
    char* lpPage = static_cast<char*>(lpPageRaw);

    mItEnd.mpCurrentArrayPtr[1] = lpPage;                            // *(mItEnd.mpCurrentArrayPtr + 4) = page

    if (mItEnd.mpCurrent)
        *reinterpret_cast<Element*>(mItEnd.mpCurrent) = lpValue;   // write at the back cursor

    ++mItEnd.mpCurrentArrayPtr;                                      // mItEnd.mpCurrentArrayPtr += 1 slot
    mItEnd.mpBegin = *mItEnd.mpCurrentArrayPtr;                         // v7 = *mItEnd.mpCurrentArrayPtr
    mItEnd.mpEnd   = mItEnd.mpBegin + KU_PageBytes;
    mItEnd.mpCurrent   = mItEnd.mpBegin;
}

// ---------------------------------------------------------------------------
// allocator<,64>::DoReallocPt -- grow or re-centre the page-pointer array so that
// nAdditionalSlots more slots are free on one side (nSide == 0: the front, else
// the back). DoPushBack calls it as (1, 1).
//
//   nUsed = (mItEnd.mpCurrentArrayPtr - mItBegin.mpCurrentArrayPtr) + 1             -> live slots
//   if (mnPageSlots > 2 * (nUsed + nAdditionalSlots))    -> unsigned compare
//       re-centre in place: newFront = array + (mnPageSlots - (nUsed + add)) / 2
//       (+ add when growing the front); copy the live slots there (forward copy
//       when moving down, overlap-safe move otherwise)
//   else
//       newSlots = mnPageSlots + max(mnPageSlots, add) + 2  -> unsigned max
//       allocate the new array through the tagged adaptor allocator, place the
//       live slots at their old index (+ add when growing the front), copy them
//       and free the old array (both only when it exists)
//   reseat the front node/begin/end on newFront and the back node/begin/end on
//   newFront + nUsed - 1; the two read/write cursors are left untouched.
//
// Host width: the array element is a char*, so byte spans are sizeof(char*) per
// slot (the console's 4); the allocation and the free stay paired with DoInit and
// ~Allocator64.
// ---------------------------------------------------------------------------
void Allocator64::DoReallocPt(unsigned int nAdditionalSlots, int nSide)
{
    const unsigned int luUsedSlots = static_cast<unsigned int>(mItEnd.mpCurrentArrayPtr - mItBegin.mpCurrentArrayPtr) + 1u;
    const unsigned int luNewUsed   = luUsedSlots + nAdditionalSlots;
    char** lppNewFront;

    // The copies are EASTL's copy and copy_backward for pointers, one level deep: both arms share the byte count
    // (0x82C45548 addi r5, r9, 4), which the iterator dispatch of the later EASTL keeps apart.
    if (mnPageSlots <= 2u * luNewUsed)
    {
        // ARTIST takes the larger by address (0x82C45470 addi r10, r1, 0xbc against r25 = &mnPageSlots).
        const unsigned int luNewSlots = mnPageSlots + eastl::max_alt(mnPageSlots, nAdditionalSlots) + 2u;
        char** const lppNewArray = static_cast<char**>(mAllocator.allocate(luNewSlots * sizeof(char*), 0));

        lppNewFront = lppNewArray + (mItBegin.mpCurrentArrayPtr - mppPageArray) + ((nSide == 0) ? nAdditionalSlots : 0u);

        if (mppPageArray)
            std::memcpy(lppNewFront, mItBegin.mpCurrentArrayPtr, reinterpret_cast<char*>(mItEnd.mpCurrentArrayPtr + 1) - reinterpret_cast<char*>(mItBegin.mpCurrentArrayPtr));

        DoFreePtrArray(mppPageArray, mnPageSlots);

        mppPageArray = lppNewArray;
        mnPageSlots  = luNewSlots;
    }
    else
    {
        lppNewFront = mppPageArray + ((mnPageSlots - luNewUsed) / 2u) + ((nSide == 0) ? nAdditionalSlots : 0u);

        if (lppNewFront < mItBegin.mpCurrentArrayPtr)
            std::memcpy(lppNewFront, mItBegin.mpCurrentArrayPtr, reinterpret_cast<char*>(mItEnd.mpCurrentArrayPtr + 1) - reinterpret_cast<char*>(mItBegin.mpCurrentArrayPtr));
        else
            std::memmove(lppNewFront + luUsedSlots - ((mItEnd.mpCurrentArrayPtr + 1) - mItBegin.mpCurrentArrayPtr), mItBegin.mpCurrentArrayPtr, reinterpret_cast<char*>(mItEnd.mpCurrentArrayPtr + 1) - reinterpret_cast<char*>(mItBegin.mpCurrentArrayPtr));
    }

    mItBegin.SetSubarray(lppNewFront);
    mItEnd.SetSubarray(lppNewFront + luUsedSlots - 1);
}

// ---------------------------------------------------------------------------
// allocator<,64>::DoFreeSubar @ 0x82C453C8
//
//   for (i = a2; i < a3; ++i)                                   -> i is a char**
//        if (*i) backend->Free(*i, 0x100)                       -> free each page
//
// Frees every live page pointer in the half-open slot range [ppBegin, ppEnd).
// ---------------------------------------------------------------------------
void Allocator64::DoFreeSubar(char** ppBegin, char** ppEnd)
{
    for (; ppBegin < ppEnd; ++ppBegin)
    {
        if (*ppBegin)
            g_pRealmcAllocator->Free(*ppBegin, KU_PageBytes);
    }
}

} // namespace RealmcCore
