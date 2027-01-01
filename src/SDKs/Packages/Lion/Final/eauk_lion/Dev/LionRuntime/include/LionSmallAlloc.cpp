// LionSmallAlloc -- small-block allocator implementation.
//
// Vendor code (eauk_lion), reconstructed from the X360 asm/pseudocode at
//   0x82908AE0 LionSmallAlloc::DeInit
//   0x82912D18 LionSmallAlloc::PageCreate
//   0x8290EFD0 LionSmallAlloc::sLSAPage::Init
//   0x8290AEF0 LionSmallAlloc::sLSAMerge::BinsBuild
//   0x8290AE70 LionSmallAlloc::sLSAPage::BinItemLink
// against the DWARF layouts in LionSmallAlloc.h. Store-for-store faithful; members by name.
// These five functions are this TU's full recon ledger.

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSmallAlloc.h"

namespace LionSmallAlloc
{

// Module statics (LionSmallAlloc.cpp:114/115/117/118). Page list head, backing tagged
// allocator, and the two page sizes Init binds. See the header for which size is which.
sLSAPage*                        mpPages     = 0;
EA::Allocator::ITaggedAllocator* mpAllocator = 0;
u32                              mMainSize   = 0;
u32                              mGrowthSize = 0;

namespace
{
const char* const KPC_SMALLALLOC_FILE =
    "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\include/LionSmallAlloc.cpp";
const char* const KPC_SMALLALLOC_PAGE = "LionSmallAlloc::PageCreate::";

// The largest free block carved per pass and the per-page bin index it lands in.
const u32 KU_MAX_BLOCK   = 0xFE;   // 254 bytes
const u32 KU_SPLIT_LIMIT = 0x106;  // 262: above this, carve another full 254-byte block
}  // namespace

// ----------------------------------------------------------------------------
// LionSmallAlloc::Init  (DWARF LionSmallAlloc.cpp:143)
//
// NO STANDALONE X360 BODY -- inlined into cLionFX::Init @0x82914A98. Recovered from that
// body, instruction for instruction:
//     82914AC4  stw r11(0),   0x1D88(r31)   mpPages     = 0
//     82914AD8  stw r30,      0x1D90(r11)   mpAllocator = apAllocator
//     82914AE0  stw r11(1<<16),0x1D8C(r10)  mMainSize   = aMainSize   (0x10000)
//     82914AEC  stw r11(0x1000),0x1D84(r10) mGrowthSize = aGrowthSize (0x1000)
//     82914AF0  bl  PageCreate               with r3 == 0x10000, i.e. mMainSize
//     82914AF4  lwz r11, 0x1D88(r31)         re-READS mpPages (not PageCreate's return)
//     82914B04  stw r10(1), 0x408(r11)       mpPages->mMainFlag = 1
// The re-read of mpPages rather than the returned pointer is the console's own shape and is
// equivalent only because PageCreate appends to a list that is empty at this point.
// ----------------------------------------------------------------------------
void Init(EA::Allocator::ITaggedAllocator* apAllocator, u32 aMainSize, u32 aGrowthSize)
{
    mpPages     = 0;
    mpAllocator = apAllocator;
    mMainSize   = aMainSize;
    mGrowthSize = aGrowthSize;

    PageCreate(mMainSize);

    // The first page is the "main" page and is never released by the growth path.
    if (mpPages)
    {
        mpPages->mMainFlag = 1;
    }
}

void DeInit()
{
    sLSAPage* lpPage = mpPages;
    while (lpPage)
    {
        sLSAPage* lpNext = lpPage->mpNext;
        mpAllocator->Free(lpPage, 0);
        lpPage = lpNext;
    }
}

sLSAPage* PageCreate(u32 aPageSize)
{
    sLSAPage* lpPage = static_cast<sLSAPage*>(
        mpAllocator->Alloc(aPageSize,
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_SMALLALLOC_PAGE)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_SMALLALLOC_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, static_cast<s32>(417))));
    if (lpPage != 0)
    {
        lpPage->Init(aPageSize);

        sLSAPage** lppSlot = &mpPages;
        sLSAPage* lpCur = *lppSlot;
        while (lpCur != 0)
        {
            lppSlot = &lpCur->mpNext;
            lpCur = *lppSlot;
        }
        *lppSlot = lpPage;
    }

    return lpPage;
}

// DWARF LionSmallAlloc.cpp:714 .. :722 (PS3 0xD1DAF4, inlined at every ARTIST caller). The odd-size
// trap is a null store: PS3 :716 `stw r9,0(r9)` with r9 = 0, ARTIST 0x8290AE90 `stw r9,0(0)` (the XDK drops a\r\n// plain null store, so it is written through a volatile pointer: the verified baseline of BinItemLink's\r\n// exact body before the helper moved here; the store itself is the evidence).
void sLSABinItem::MarkZone(u32 aSize)
{
    u8* lpMem;    // DWARF :712
    lpMem = reinterpret_cast<u8*>(this);
    if ((aSize & 1) != 0)
    {
        *reinterpret_cast<volatile int*>(0) = 0;
    }
    SetSize(static_cast<u8>(aSize));
    // Cast: the trailing size byte lies at block[aSize - 1] (PS3 0xD1DB10 .. 0xD1DB20 `stb r10,0(this+aSize-1)`)
    // and sLSABinItem holds only the 6-byte tag (DWARF :74 .. :77), so the byte is reached through lpMem.
    lpMem[aSize - 1] = static_cast<u8>(aSize);
}

// DWARF LionSmallAlloc.cpp:433 .. :480; statement order from the PS3 line table (0xD2B6B8):
// :440 loop, :442 .. :445 the four counters, :448 mpData, :452 mPageSize, :459 / :465 the two
// guard zones, :475 .. :479 the merge. Locals: i, lSize, lpBin, lMerge (D20).
void sLSAPage::Init(u32 aSize)
{
    u32 i;
    s32 lSize;

    for (i = 0; i < 255; ++i)
    {
        mpFreeBins[i] = 0;
    }

    mMainFlag   = 0;
    mAllocCount = 0;
    mAllocBytes = 0;
    mpNext      = 0;

    // The sub-allocatable region follows the 0x414-byte header (sizeof(sLSAPage), ARTIST 0x8290F018).
    mpData    = reinterpret_cast<u8*>(this) + sizeof(sLSAPage);
    mPageSize = static_cast<s32>(aSize) - static_cast<s32>(sizeof(sLSAPage));

    // Front guard: an 8-byte in-use sentinel at the start of the region.
    // Cast: DWARF :456 types lpBin as sLSAPage::sLSABinItem* and mpData as U8* (:92); ARTIST 0x8290F028 stores the tag at mpData.
    sLSABinItem* lpBin = reinterpret_cast<sLSABinItem*>(mpData);
    lpBin->MarkZone(8);
    lpBin->SetAllocFlag(1);
    lpBin->SetPrevOff(0);
    lpBin->SetNextOff(0);

    // Back guard: an 8-byte in-use sentinel at the end of the region.
    // Cast: same DWARF types (lpBin :456, mpData :92); the back tag is at mpData + mPageSize - 8 (ARTIST 0x8290F050 stb -8(r10)).
    lpBin = reinterpret_cast<sLSABinItem*>(&mpData[mPageSize - 8]);
    lpBin->MarkZone(8);
    lpBin->SetAllocFlag(1);
    lpBin->SetPrevOff(0);
    lpBin->SetNextOff(0);

    // Carve everything between the two guards into free bins.
    sLSAMerge lMerge;
    lSize = mPageSize - 16;
    // Cast: sLSAMerge::Init takes sLSAPage::sLSABinItem* (DWARF :99), mpData is U8* (:92); ARTIST 0x8290F074 addi r10,r10,8.
    lMerge.Init(reinterpret_cast<sLSABinItem*>(mpData + 8), this);
    lMerge.mSize = lSize;
    lMerge.BinsBuild();
}

// DWARF LionSmallAlloc.cpp:84 / :489 .. :512 (PS3 0xD2AA00): locals lpNext only; MarkZone, SetAllocFlag,
// SetPrevOff and SetNextOff are the DWARF members (the call list names the last three; MarkZone is
// expanded in ARTIST). The null-store trap for an odd size is MarkZone's.
void sLSAPage::BinItemLink(sLSABinItem* apBin, const u32 aSize)
{
    sLSABinItem* lpNext;

    if (apBin != 0 && aSize <= KU_MAX_BLOCK)
    {
        apBin->MarkZone(aSize);
        apBin->SetAllocFlag(0);

        lpNext = mpFreeBins[aSize];
        apBin->SetPrevOff(0);
        if (lpNext != 0)
        {
            // Casts: the offsets are byte distances from mpData (U8*, DWARF :92) stored as U16 (SetPrevOff / SetNextOff, :58 / :68);
            // ARTIST 0x8290AEC8 / 0x8290AED4 subf from the 0x40c word.
            lpNext->SetPrevOff(static_cast<u16>(reinterpret_cast<u8*>(apBin) - mpData));
            apBin->SetNextOff(static_cast<u16>(reinterpret_cast<u8*>(lpNext) - mpData));
        }
        else
        {
            apBin->SetNextOff(0);
        }
        mpFreeBins[aSize] = apBin;
    }
}

// DWARF LionSmallAlloc.cpp:668 .. :701 (PS3 0xD2AAC8): locals lpMem, lSize0, lSize1 (D20).
void sLSAMerge::BinsBuild()
{
    u8* lpMem = reinterpret_cast<u8*>(mpBin);

    // Carve full 254-byte free blocks while more than KU_SPLIT_LIMIT bytes remain.
    while (mSize > KU_SPLIT_LIMIT)
    {
        // Cast: lpMem is U8* (DWARF :670) and BinItemLink takes sLSABinItem* (:84); ARTIST 0x8290AF28 stores through the same pointer.
        mpPage->BinItemLink(reinterpret_cast<sLSABinItem*>(lpMem), KU_MAX_BLOCK);
        mSize -= KU_MAX_BLOCK;
        lpMem += KU_MAX_BLOCK;
    }

    if (mSize > KU_MAX_BLOCK)
    {
        u32 lSize0 = mSize >> 1;
        u32 lSize1 = lSize0;
        if ((lSize0 & 1) != 0)
        {
            ++lSize0;
            --lSize1;
        }
        // Casts: as above (lpMem U8*, BinItemLink sLSABinItem*), the second block at lpMem + lSize0 (ARTIST 0x8290AFC4 add r4,r8,r4).
        mpPage->BinItemLink(reinterpret_cast<sLSABinItem*>(lpMem), lSize0);
        mpPage->BinItemLink(reinterpret_cast<sLSABinItem*>(lpMem + lSize0), lSize1);
    }
    else
    {
        // Cast: lpMem is U8* (DWARF :670), BinItemLink takes sLSABinItem* (:84); the one-block arm joins the call at ARTIST 0x8290AFC8.
        mpPage->BinItemLink(reinterpret_cast<sLSABinItem*>(lpMem), mSize);
    }
}

}  // namespace LionSmallAlloc
