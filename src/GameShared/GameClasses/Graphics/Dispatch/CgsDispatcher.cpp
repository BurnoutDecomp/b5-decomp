#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/rwcore_structs.h"   // rw::Resource / rw::ResourceDescriptor / rw::IResourceAllocator
#include <new>                   // ::operator new (the PC RW-heap thunk target)

// includes folded in from the CgsDispatchBin_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <xtl.h>      // native _InterlockedIncrement declaration

#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h"
#include "rw/core/stdc/util.h"

// =============================================================================
// CgsDispatcher.cpp
//
// Bodies for the CgsGraphics render-dispatch bin/bucket family reconstructed in
// this TU. Store-for-store from the BURNOUT_X360_ARTIST.XEX disassembly:
//
//   CgsGraphics::DispatchBin::AllocateCommand        @ 0x827F9168
//   CgsGraphics::DispatchBin::AllocateMemoryFast     @ 0x822A0620
//   CgsGraphics::DispatchBin::BeginAllocateMemory    @ 0x827F9260
//   CgsGraphics::DispatchBin::BeginPacket            @ 0x822A06C0
//   CgsGraphics::DispatchBin::EndAllocateMemory      @ 0x827E6660
//   CgsGraphics::DispatchFrame::GetList              @ 0x822A0530  (header-TU func)
//
// All bin sizes/offsets are in DispatchCommand quad-word units; pointer
// subtraction `m_pNextWord - m_pBin` already yields a quad-word count because
// sizeof(DispatchCommand) == 16 (the PPC `>> 4` is the compiler's pointer-diff
// scaling, folded into the language-level subtraction here).
// =============================================================================

#define CGS_ARTIST_CGSDISPATCHER_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics\\Dispatch\\CgsDispatcher.h"

#define CGS_ARTIST_CGSDISPATCHER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsDispatcher.cpp"

namespace CgsGraphics
{

// @ 0x827F9168
// Reserve (luNumExtraQwords + 1) quad-words for a command at the current write
// head, returning the command and recording it as the packet's last command.
DispatchCommand* DispatchBin::AllocateCommand(u32 luNumExtraQwords)
{
    CGS_ASSERT_AT(m_pPacketStart != NULL,
        "m_pPacketStart != NULL", CGS_ARTIST_CGSDISPATCHER_FILE, 476);
    CGS_ASSERT_AT(m_pActiveAllocateMemoryBlock == NULL,
        "m_pActiveAllocateMemoryBlock == NULL", CGS_ARTIST_CGSDISPATCHER_FILE, 477);

    const u32 luNumQwords = luNumExtraQwords + 1;
    if (static_cast<u32>(m_pNextWord - m_pBin) + luNumQwords >= m_uSize)
    {
        HandleMemoryOverflow(luNumQwords);
    }

    CGS_ASSERT_AT(m_pLastCommandInPacket == NULL
                   || m_pLastCommandInPacket->GetPacketLength() == m_uSizeUsedLastTime,
        "m_pLastCommandInPacket->GetPacketLength() == m_uLastAllocationSize",
            CGS_ARTIST_CGSDISPATCHER_FILE, 489);

    DispatchCommand* lpCommand = m_pNextWord;
    m_uSizeUsedLastTime = luNumExtraQwords;
    m_pLastCommandInPacket = lpCommand;
    m_pNextWord = lpCommand + (luNumExtraQwords + 1);
    return lpCommand;
}

// @ 0x822A0620
// Fast path used outside packet building: bump the write head by luQwords
// quad-words and return the old head. Must not be called mid-packet.
void* DispatchBin::AllocateMemoryFast(u32 luQwords)
{
    CGS_ASSERT_AT(m_pPacketStart == NULL,
        "m_pPacketStart == NULL",
            "..\\..\\..\\GameShared\\GameClasses\\Graphics\\Dispatch\\CgsDispatcher.h", 437 /* ARTIST 0x822A0650 */);


    if (static_cast<u32>(m_pNextWord - m_pBin) + luQwords >= m_uSize)
    {
        HandleMemoryOverflow(luQwords);
    }

    DispatchCommand* lpResult = m_pNextWord;
    m_pNextWord = lpResult + luQwords;
    return lpResult;
}

// ARTIST827FA698..714: align the current address, allocating only the padding.
void DispatchBin::Align(u32 luAlignmentSize)   // DWARF cpp:114: locals lCurrent, lCurrentAligned, luBytesToAlign
{
    uintptr_t lCurrent = reinterpret_cast<uintptr_t>(GetBinCurrent());
    uintptr_t lCurrentAligned = (lCurrent + luAlignmentSize - 1u) & ~uintptr_t(luAlignmentSize - 1u);
    u32 luBytesToAlign = static_cast<u32>(lCurrentAligned - lCurrent);   // ARTIST tests it: cmplwi @0x827FA6CC
    if (luBytesToAlign)
    {
        AllocateMemoryFast(luBytesToAlign / sizeof(DispatchCommand));
        CGS_ASSERT_AT(reinterpret_cast<uintptr_t>(GetBinCurrent()) % luAlignmentSize == 0, "uintptr_t(GetBinCurrent()) % luAlignmentSize == 0", CGS_ARTIST_CGSDISPATCHER_CPP, 125);
    }
}

// @ 0x827F9260
// Begin a variable-size memory allocation: reserve up to luMaxQwords quad-words
// and mark the active block at the current write head.
void* DispatchBin::BeginAllocateMemory(u32 luMaxQwords)
{
    if (static_cast<u32>(m_pNextWord - m_pBin) + luMaxQwords >= m_uSize)
    {
        HandleMemoryOverflow(luMaxQwords);
    }

    CGS_ASSERT_AT(m_pActiveAllocateMemoryBlock == NULL,
        "m_pActiveAllocateMemoryBlock == NULL",
            CGS_ARTIST_CGSDISPATCHER_FILE, 522 /* ARTIST 0x827F92B8 */);

    CGS_ASSERT_AT(reinterpret_cast<void*>(m_pPacketStart) == reinterpret_cast<void*>(m_pNextWord),
        "m_pPacketStart == m_pNextWord",
            CGS_ARTIST_CGSDISPATCHER_FILE, 525 /* ARTIST 0x827F92E4 */);


    m_pActiveAllocateMemoryBlock = m_pNextWord;
    return m_pActiveAllocateMemoryBlock;
}

// @ 0x822A06C0
// Open a packet: stamp the packet start at the current write head.
void DispatchBin::BeginPacket()
{
    CGS_ASSERT_AT(m_pNextWord != NULL,
        "m_pNextWord != NULL", CGS_ARTIST_CGSDISPATCHER_FILE, 455 /* ARTIST 0x822A06F4 */);
    CGS_ASSERT_AT(m_pPacketStart == NULL,
        "m_pPacketStart == NULL", CGS_ARTIST_CGSDISPATCHER_FILE, 456 /* ARTIST 0x822A071C */);
    CGS_ASSERT_AT(static_cast<u32>(m_pNextWord - m_pBin) < m_uSize,
        "uint32_t( m_pNextWord - m_pBin ) < m_uSize",
            CGS_ARTIST_CGSDISPATCHER_FILE, 457 /* ARTIST 0x822A0754 */);


    m_pPacketStart = m_pNextWord;
}

// @ 0x827E6660
// Close a variable-size allocation: commit luActualQwords quad-words by
// advancing both the packet start and the write head past the block.
void DispatchBin::EndAllocateMemory(u32 luActualQwords)
{
    CGS_ASSERT_AT(m_pActiveAllocateMemoryBlock != NULL,
        "m_pActiveAllocateMemoryBlock != NULL",
            CGS_ARTIST_CGSDISPATCHER_FILE, 535 /* ARTIST 0x827E6690 */);

    CGS_ASSERT_AT(reinterpret_cast<void*>(m_pPacketStart) == reinterpret_cast<void*>(m_pNextWord),
        "m_pPacketStart == m_pNextWord",
            CGS_ARTIST_CGSDISPATCHER_FILE, 540 /* ARTIST 0x827E66BC */);

    CGS_ASSERT_AT(reinterpret_cast<void*>(m_pPacketStart) == m_pActiveAllocateMemoryBlock,
        "m_pPacketStart == m_pActiveAllocateMemoryBlock",
            CGS_ARTIST_CGSDISPATCHER_FILE, 541 /* ARTIST 0x827E66E8 */);


    DispatchPacket* lpEnd = m_pPacketStart + luActualQwords;
    m_pActiveAllocateMemoryBlock = NULL;
    m_pPacketStart = lpEnd;
    m_pNextWord    = lpEnd;
}

// ARTIST 822A0530: index the native dispatch list array.
// The bounds diagnostic streams the invalid list ID.
DispatchList* DispatchFrame::GetList(u32 luListId)
{
    CGS_ASSERT_AT(m_paLists != NULL, "m_paLists != NULL", CGS_ARTIST_CGSDISPATCHER_FILE, 412);
    CGS_ASSERT_STREAM_AT(luListId < muNumDispatchLists, "Invalid List ID = " << luListId,
                         CGS_ARTIST_CGSDISPATCHER_FILE, 413);
    return &m_paLists[luListId];
}

// @ 0x827F7310
// Construct the bin: record the size in quad-words, zero the cursors + packet
// state and used snapshot, then carve the command block from the resource
// allocator. Context/shared fields and the frame owner survive this call.
// The X360 descriptor asks lane 0 for align128(size)+128
// bytes at 128-byte alignment and takes the lane-0 pointer as the block.
void DispatchBin::Construct(u32 luCapacityBytes, rw::IResourceAllocator* lpAllocator)
{
    m_pBin = NULL;
    m_pNextWord = NULL;
    mpMemoryCallback = NULL;
    m_pPacketStart = NULL;
    m_pLastCommandInPacket = NULL;
    m_uSize = luCapacityBytes >> 4;
    // ARTIST 0x827F7380-0x827F7388 clears the used size before the active block.
    m_uSizeUsedLastTime = 0;
    m_pActiveAllocateMemoryBlock = NULL;
    m_uUsedQwordsSnapshot = 0;

    u32 lu32SizeAligned128 = (luCapacityBytes + 127u) & ~127u;
    rw::ResourceDescriptor ListResDesc(lu32SizeAligned128 + 128u, 128);
    rw::Resource ListRes = lpAllocator->Allocate(ListResDesc, 0);
    // ARTIST 0x827F73B8-0x827F73C0 takes the lane-0 address as both cursors.
    m_pBin = reinterpret_cast<DispatchCommand*>(ListRes.m_baseResources[0]);
    m_pNextWord = m_pBin;
}

// DecFIGS CgsDispatcher.cpp:383. ARTIST inlines the bin setup at 0x827EE7DC-0x827EE800.
void DispatchBin::ConstructWithSharedBinMemory(uintptr_t luSharedMemoryStartAddress,
                                               u32* lpSharedMemoryBlockNextFreeAtomic,
                                               u32 luSharedMemoryBlockMax)
{
    mpSharedBinStart = reinterpret_cast<DispatchCommand*>(luSharedMemoryStartAddress);
    m_pSharedNextFreeAtomic = lpSharedMemoryBlockNextFreeAtomic;
    m_uSharedMemoryBlockMax = luSharedMemoryBlockMax;
    m_pBin = 0;
    m_pNextWord = 0;
    m_uSize = 0;
    m_pPacketStart = 0;
    m_pLastCommandInPacket = 0;
    m_uSizeUsedLastTime = 0;
    m_uUsedQwordsSnapshot = 0;
}

// DecFIGS CgsDispatcher.cpp:374. ARTIST sets the owner just after the bin setup at 0x827EE804.
void DispatchBin::SetDispatchFrame(DispatchFrame* lpDispatchFrame)
{
    mpDispatchFrame = lpDispatchFrame;
}

// DecFIGS CgsDispatcher.cpp:132. ARTIST inlines this initialization at 0x827EE830-0x827EE850.
void DispatchList::Construct(DispatchBin* lpDispatchBin)
{
    muCount = 0;
    mpDispatchBin = lpDispatchBin;
    muChainBlockCount = 0;
    muWord00 = 0;
    m_pBinBase = mpDispatchBin->GetBase();
    mpBlockListHead = 0;
    mpBlockListTail = 0;
    mpaSortedKeyArray = 0;
}

// @ 0x827F7790
// Allocate the per-frame list array and initialise the embedded bin + every list.
void DispatchFrame::Construct(u32 luNumLists, u32 luBinSizeBytes, rw::IResourceAllocator* lpAllocator)
{
    muNumDispatchLists = luNumLists;

    // Native new[] emits the original384-byte stride and overflow clamp.
    m_paLists = new DispatchList[luNumLists];
    CGS_ASSERT_AT(m_paLists != NULL,
        "m_paLists != NULL", CGS_ARTIST_CGSDISPATCHER_CPP, 713);

    m_Bin.SetDispatchFrame(this);
    m_Bin.Construct(luBinSizeBytes, lpAllocator);

    for (u32 uList = 0; uList < muNumDispatchLists; ++uList)
        m_paLists[uList].Construct(&m_Bin);
}

// DecFIGS CgsDispatcher.cpp:102. ARTIST 0x827FA924?0x827FA930
// inlines the bin's used-qword snapshot and rewind into DispatchFrame::Reset.
void DispatchBin::Reset()
{
    m_uUsedQwordsSnapshot = static_cast<u32>(m_pNextWord - m_pBin);
    m_pNextWord = m_pBin;
}

// DecFIGS CgsDispatcher.cpp:331. ARTIST 0x827FA950?0x827FA964
// inlines the empty-list state and calls the original block allocator.
void DispatchList::Reset()
{
    mpBlockListHead = NULL;
    mpBlockListTail = NULL;
    muCount = 0;
    muChainBlockCount = 0;
    mpaSortedKeyArray = NULL;
    AllocateKeyBlock();
}

// ARTIST 0x827FA8E0.
void DispatchFrame::Reset()
{
    CGS_ASSERT_AT(m_paLists != NULL,
        "m_paLists != NULL", CGS_ARTIST_CGSDISPATCHER_CPP, 743);

    m_Bin.Reset();
    for (u32 luListId = 0; luListId < muNumDispatchLists; ++luListId)
    {
        m_paLists[luListId].Reset();
    }
}

// DecFIGS CgsDispatcher.cpp:84. ARTIST 0x827E96F0?0x827E9730.
void DispatchBin::Release()
{
    CGS_ASSERT_AT(m_pPacketStart == NULL,
        "m_pPacketStart == NULL", CGS_ARTIST_CGSDISPATCHER_CPP, 86);

    if (m_pBin != NULL)
    {
        m_pBin = NULL;
    }
    m_pNextWord = NULL;
}

// ARTIST 0x827E96A8.
void DispatchFrame::Release()
{
    CGS_ASSERT_AT(m_paLists != NULL,
        "m_paLists != NULL", CGS_ARTIST_CGSDISPATCHER_CPP, 727);

    delete[] m_paLists;
    m_Bin.Release();
    muNumDispatchLists = 0;
}

} // namespace CgsGraphics

// ============================================================================
// FOLDED FROM CgsDispatchBin_wG_Overflow.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =============================================================================
// CgsDispatchBin_wG_Overflow.cpp  (GameShared/GameClasses/Graphics/Dispatch)
//
// CgsGraphics::DispatchBin::HandleMemoryOverflow -- the bin's out-of-room handler.
//
// Every caller checks `used + request >= size`, calls this, and then CARRIES ON
// WRITING at m_pNextWord, so the handler has exactly two outcomes: rebind the bin
// onto a fresh 16KB shared-memory block (the bin is REBASED, it
// never grows), or a fatal formatted assert. No allocator fallback.
//
// ConstructWithSharedBinMemory enables the shared branch for the original
// object-to-mesh jobs. The bin/frame back-pointers and block addresses are native
// pointers, with the original 16 KiB atomic block claim and callback contract.
// =============================================================================

namespace CgsGraphics
{

namespace
{
    // The console claims a block with an interrupt-masked load-linked /
    // store-conditional increment and uses the NEW counter value; the claimed
    // block index is that value minus one. _InterlockedIncrement has the same
    // increment-and-return-new contract.
    inline u32 ClaimNextSharedBlock(u32* lpCounter)
    {
        return static_cast<u32>(
            _InterlockedIncrement(reinterpret_cast<long volatile*>(lpCounter)));
    }

}

void DispatchBin::HandleMemoryOverflow(u32 luRequestedQuadWords)
{
    bool lbHandled              = false;
    bool lbSharedMemoryExhausted = false;

    if (mpSharedBinStart != 0)
    {
        CGS_ASSERT_AT(m_pSharedNextFreeAtomic != NULL,
                   "mpSharedBinBlockNextFree_Atomic != NULL", CGS_ARTIST_CGSDISPATCHER_CPP, 421);

        // Claim the next block; the index is (new counter value - 1).
        const u32 luBlockIndex = ClaimNextSharedBlock(m_pSharedNextFreeAtomic) - 1u;

        if (luBlockIndex >= m_uSharedMemoryBlockMax)
        {
            lbSharedMemoryExhausted = true;
        }
        else
        {
            // Push the block the bin has been filling out to shared memory before
            // rebinding onto the new one.
            mpDispatchFrame->FlushBlockToSharedMemory();
            DispatchCommand* lpBlock = mpSharedBinStart
                + static_cast<size_t>(luBlockIndex) * KU_BLOCK_SIZE_IN_QUAD_WORDS;

            // The rewind happens UNCONDITIONALLY here -- the console stores all
            // eight words BEFORE the request-size test below, so an over-large
            // request still leaves the bin rebound on the fresh block (and then
            // asserts).
            m_pPacketStart               = 0;
            m_pActiveAllocateMemoryBlock = 0;
            m_pLastCommandInPacket       = 0;
            m_uSizeUsedLastTime          = 0;
            m_uUsedQwordsSnapshot        = 0;
            m_pBin                       = lpBlock;
            m_uSize                      = KU_BLOCK_SIZE_IN_QUAD_WORDS;   // 1024
            m_pNextWord                  = lpBlock;

            // One block is the ceiling: a request bigger than a whole block can
            // never be satisfied by rebasing, so it falls through to the assert.
            if (luRequestedQuadWords <= KU_BLOCK_SIZE_IN_QUAD_WORDS)
            {
                mpDispatchFrame->SetActiveBlockInSharedMemory(reinterpret_cast<uintptr_t>(lpBlock));
                mpMemoryCallback(mpMemoryContext);
                lbHandled = true;
            }
        }
    }

    if (!lbHandled)
    {
        // The console builds ONE message in the shared assert buffer through a
        // stack StrStream and fires it in CgsDispatcher.cpp. Built on the
        // stack here, the same shape CgsBox.h / CgsID.cpp already use (the +1 is
        // the documented one-past-the-end guard byte StrStream::Append needs).
        char lacMessageBuffer[CgsDev::Assert::KI_MESSAGEBUFFERSIZE + 1];
        CgsDev::StrStream lStrStream(lacMessageBuffer,
                                     CgsDev::Assert::KI_MESSAGEBUFFERSIZE);

        lStrStream << "CgsGraphics::DispatchBin::HandleMemoryOverflow() failed";
        lStrStream << (lbSharedMemoryExhausted ? "; shared memory exhausted.\n" : ".\n");
        lStrStream << "this=";
        lStrStream << static_cast<void*>(this);
        lStrStream << " bin=";
        lStrStream << static_cast<void*>(m_pBin);
        lStrStream << " capacity=";
        lStrStream << m_uSize;
        lStrStream << " request=";
        lStrStream << luRequestedQuadWords;
        lStrStream << " available=";
        lStrStream << (m_uSize - GetUsedQwords());

        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(lacMessageBuffer, __FILE__, __LINE__);
        CgsDev::Assert::EndAssert();
    }
}

} // namespace CgsGraphics

#undef CGS_ARTIST_CGSDISPATCHER_FILE
#undef CGS_ARTIST_CGSDISPATCHER_CPP

// ARTIST 0x827FD7D0 and DecFIGS CgsDispatcher.cpp:544-596.
void CgsGraphics::DispatchList::DispatchAllObjectToMesh(const DispatchPacketInterpreter* pInterpreter,
                                                       DispatchFrame* lpDispatchFrame,
                                                       void* lpContext,
                                                       s32 liStartIndex, s32 liNumToDispatch)
{
    // The full count participates in the signed range check at ARTIST 0x827FD804.
    s32 liEndIndex = static_cast<s32>(muCount);
    if (liNumToDispatch >= 0)
        liEndIndex = rw::core::stdc::Min(liEndIndex, liStartIndex + liNumToDispatch);

    if (liStartIndex < liEndIndex)
    {
        CGS_ASSERT_AT(mpBlockListHead != NULL, "mpBlockListHead != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsDispatcher.cpp", 563);

        u32 luCurrentBlockBase = 0;
        SortKeyBlock* lpCurrentBlock = mpBlockListHead;
        while (lpCurrentBlock)
        {
            s32 liStartIndexInBlock = liStartIndex - luCurrentBlockBase;
            s32 liEndIndexInBlock = liEndIndex - luCurrentBlockBase;
            if (liEndIndexInBlock <= 0)
                break;

            const s32 liKeysInThisBlock = lpCurrentBlock->muKeyCount;
            if (liStartIndexInBlock < liKeysInThisBlock)
            {
                liStartIndexInBlock = rw::core::stdc::Max(liStartIndexInBlock, 0);
                liEndIndexInBlock = rw::core::stdc::Min(liEndIndexInBlock, liKeysInThisBlock);
                for (s32 liLocalIndex = liStartIndexInBlock; liLocalIndex < liEndIndexInBlock; ++liLocalIndex)
                {
                    SortKey luKey = lpCurrentBlock->mpKeyArray[liLocalIndex];
                    u64 luOffset = luKey.mu64Whole & SortKey::KU_MASK_OFFSET;
                    DispatchCommand* lpCommand = m_pBinBase + luOffset;
                    pInterpreter->InterpretObjectToMesh(lpCommand, lpDispatchFrame, lpContext);
                }
            }

            luCurrentBlockBase += lpCurrentBlock->muKeyCount;
            lpCurrentBlock = lpCurrentBlock->mpNextBlock;
        }
    }
}
