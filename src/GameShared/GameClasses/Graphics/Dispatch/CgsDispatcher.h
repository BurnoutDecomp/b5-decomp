#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstddef>   // offsetof
#include "GameShared/Jobs/RadixSort/RadixSort.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// =============================================================================
// CgsDispatcher.h  (GameShared/GameClasses/Graphics/Dispatch)
//
// Owning home for the CgsGraphics render-dispatch bin/bucket family. Layout is
// reconstructed from the BURNOUT_X360_ARTIST.XEX disassembly (authoritative for
// member offsets) cross-checked against the PS3 DWARF dump and the LegacySrc
// reference header for CgsDispatcher.h.
//
// X360-verified DispatchBin layout (word offsets from `this`, all 4 bytes):
//   0x00  mpMemoryCallback              void (*)(void*)
//   0x04  mpMemoryContext               void*
//   0x08  m_pBin                        DispatchCommand*   (a1[2])
//   0x0C  m_pNextWord                   DispatchCommand*   (a1[3])
//   0x10  m_pPacketStart                DispatchPacket*    (a1[4])
//   0x14  m_pLastCommandInPacket        DispatchCommand*   (a1[5])
//   0x18  m_uSize                       uint32_t           (a1[6], in quad-words)
//   0x1C  m_pActiveAllocateMemoryBlock  void*              (a1[7])
//   0x20  m_uSizeUsedLastTime           uint32_t           (a1[8])
//
// Note: the X360 build folds the reference's separate `m_uLastAllocationSize` idea
// onto the single m_uSizeUsedLastTime slot at 0x20 (AllocateCommand stashes the
// extra-qword count there, then GetPreviousTotalUsedBytes reads it back). The
// PS3-reference `bool m_bIsDuringAllocateMemory` field is NOT present in the X360
// layout (the X360 uses m_pActiveAllocateMemoryBlock != NULL as the in-progress
// flag), so it is intentionally omitted here to keep offsets exact.
// =============================================================================

namespace rw
{
    // Forward decl only — the real RenderWare resource allocator interface is
    // homed under b5-decomp/vendor/renderware/include/rw/rwcore_structs.h.
    // MUST stay `struct` to match that definition's class-key: MSVC bakes the
    // key into the mangling (V vs U), so a `class` forward decl here silently
    // forks every signature that takes rw::IResourceAllocator* (DispatchFrame::
    // Construct / BufferedDispatchFrame::Construct) into an unresolvable twin.
    struct IResourceAllocator;
}

struct ObjectToMeshJob;

namespace CgsGraphics
{

// A dispatch command is one 16-byte (quad-word) entry in a DispatchBin. The
// pointer arithmetic in DispatchBin (m_pNextWord - m_pBin, >> 4) proves
// sizeof(DispatchCommand) == 16. word0 packs the command type and length:
//   bits  [0 .. 23]  packet length in quad-words   (kSizeBits   = 24)
//   bits [24 .. 30]  command id                    (kCommandBits = 7)
// (CgsDispatcherCommands.h:63 DWARF; the command interpreters in
// CgsDispatcherCommands.cpp read GetCommandID/GetPacketLength off word0.)
struct DispatchCommand
{
    // Command-id values recovered from the asm/asserts (CgsDispatcherCommands.cpp):
    //   CALLBACKFN(0)              -- CallbackFn::Interpret asserts id == 0
    //   DRAWRENDERABLE(1)          -- SetupBuiltinInterpreters slot 1
    //   DRAWRENDERABLEMESH(2)      -- InterpretOcclusionQuery accepts id 2 or 3
    //   DRAWRENDERABLEMESHZONLY(3) -- ZOnly::AddToBin stamps word0 == 0x03000000
    enum E_CommandID
    {
        E_CALLBACKFN              = 0,
        E_DRAWRENDERABLE          = 1,
        E_DRAWRENDERABLEMESH      = 2,
        E_DRAWRENDERABLEMESHZONLY = 3
    };

    static const u32 KU_SIZE_BITS    = 24;   // DWARF kSizeBits
    static const u32 KU_COMMAND_BITS = 7;    // DWARF kCommandBits

    u32 muWords[4];

    // word0 >> 24 & 0x7F  (PPC: lbz word0; clrlwi r,r,25)
    u32 GetCommandID() const { return (muWords[0] >> KU_SIZE_BITS) & 0x7Fu; }
    // word0 & 0x00FFFFFF  (PPC: lwz; clrlwi r,r,8)
    u32 GetPacketLength() const { return muWords[0] & 0x00FFFFFFu; }

    // The three words behind the command word (DWARF CgsDispatcherCommands.h:82 / :85; the PS3 build adds 4 bytes).
    u32* GetCustomSection() { return &muWords[1]; }
    const u32* GetCustomSection() const { return &muWords[1]; }

protected:
    void SetupCommandWord(u32 luCommand, u32 luNumQwords)
    {
        muWords[0] = (luCommand << KU_SIZE_BITS) | luNumQwords;
    }
};

// A packet is just the leading command of a sequence; aliased in the engine.
typedef DispatchCommand DispatchPacket;

class DispatchFrame;
class DispatchBin;
struct DispatchPacketInterpreter;
struct DispatchObjectContext;

// DispatchList — the per-list sort-key/key-block bucket. A list accumulates 64-bit
// sort-key records (one per Submit) into a linked chain of fixed-capacity KeyBlocks;
// the sort/merge pass later walks those records to order the bin's packets.
//
// X360-verified member offsets (word offsets from `this`, 4-byte pointers), attested
// by ReserveKey @ 0x822A0788, Submit @ 0x822A0808, AllocateKeyBlock @ 0x827FA730,
// PrepareSortJobInfo @ 0x827FA7D0, DispatchFrame::Construct @ 0x827F7790 and the
// DispatchAll* walkers (0x827F7660 / 0x827F2718 / 0x827FD7D0):
//   0x00  muWord00           u32               -- zeroed by Construct; not read by any
//                                                recovered function (role unknown, honest pad)
//   0x04  mpDispatchBin      DispatchBin*      -- the frame's embedded bin (assert
//                                                "mpDispatchBin != NULL" @0x827FA730)
//   0x08  m_pBinBase         DispatchCommand*  (a1[2]) -- base for packet-local offset
//   0x0C  muCount            u32               (a1[3]) -- total records submitted
//   0x10  mpBlockListHead    SortKeyBlock*         (a1[4]) -- first key block (walkers start here)
//   0x14  mpBlockListTail    SortKeyBlock*         (a1[5]) -- current (last) key block
//   0x18  mpaSortedKeyArray       SortKey*          (a1[6]) -- flat sorted record array
//                                                (PrepareSortJobInfo fills; walkers read)
//   0x01C mapChainBlockArray[64] -- saved chains from shared-bin blocks
//   0x11C muChainBlockCount     -- consumed by ReconnectChainBlocks
// ARTIST827EE868/827E9438 and the CgsDispatcher.h DWARF pin the shared-bin tail.
class CGS_ALIGN(128) DispatchList
{
public:
    static const u32 KU_KEYBLOCK_CAPACITY = 64u;
    static const u32 KU_MAX_BLOCKS_PER_CHAIN = 64u;

    // ---- Functions bodied by this TU (CgsGraphicsDispatchList.cpp) -----------
    void ReserveKey();                                       // @ 0x822A0788
    void Construct(DispatchBin* lpDispatchBin);
    void Reset();
    void Submit(u64 lu64SortKey, DispatchCommand* lpPacket);           // @ 0x822A0808
    // @ 0x827FA730 -- append a fresh 64-record SortKeyBlock (carved from the list's bin)
    // to the chain and make it the tail.
    void AllocateKeyBlock();
    // @ 0x827FA7D0 -- flatten every key block into one 128-aligned array carved from
    // the list's bin, collapse the chain onto it, publish it as mpaSortedKeyArray, and
    // fill lrJobInfo for the RadixSort job.
    void PrepareSortJobInfo(SortJobInputOutput& lrJobInfo);
    // @0x82AD2020) between PrepareSortJobInfo and the dispatch walk. The PC
    // bring-up has no job scheduler yet, so this member runs the same
    // prepare-then-sort synchronously. Despite the job name, ARTIST
    // RadixSortJob::Execute @0x82AD28B0 calls std::_Sort over unsigned u64s.
    void SortForDispatch();

    // WorldEntityModule::RenderInstance @0x822D5AB0 reads the submitted-packet count
    // (muCount @0x0C) for its every-128th "send all shader constants" cadence.
    u32 GetCount() const { return muCount; }
    DispatchCommand* GetCommandFromIndex_Sorted(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muCount,
            "luIndex < muTotalKeyCount",
                "..\\..\\..\\GameShared\\GameClasses\\Graphics\\Dispatch\\CgsDispatcher.h", 622);
        return m_pBinBase + (static_cast<u32>(mpaSortedKeyArray[luIndex].mu64Whole & SortKey::KU_MASK_OFFSET));
    }

    SortKeyBlock* GetFirstKeyBlock() const { return mpBlockListHead; }
    void SetSingleKeyBlock(SortKeyBlock* lpBlock)
    {
        mpBlockListHead = lpBlock;
        mpBlockListTail = lpBlock;
        muCount = lpBlock->muKeyCount;
    }
    void SetDispatchBinMasterStart(DispatchCommand* lpBase) { m_pBinBase = lpBase; }

    // @ 0x827FD7D0 -- walk the (unsorted) key-block chain and expand every
    // DRAWRENDERABLE object command into per-mesh commands in lpDispatchFrame.
    void DispatchAllObjectToMesh(const DispatchPacketInterpreter* pInterpreter,
                                 DispatchFrame* lpDispatchFrame, void* lpContext,
                                 s32 liStartIndex, s32 liNumToDispatch);
    // @ 0x827F2718 -- walk the sorted records and issue the GPU draws for every
    // DRAWRENDERABLEMESH command. Returns the next record index (-1 when done) so
    // the occlusion-query variant can resume in 64-command bursts.
    s32 DispatchAllMeshes(const DispatchPacketInterpreter* lpInterpreter,
                          void* lpContext, s32 liFirst, s32 liCount);
    // @ 0x827EE9D8 -- query each DRAWRENDERABLEMESH packet in the requested
    // sorted-key range; returns the next index when another range remains, or -1.
    s32 DispatchAllMeshOcclusionQueries(const DispatchPacketInterpreter* lpInterpreter,
                                        s32 liFirst, s32 liCount);
    // @ 0x827F7660 -- walk the sorted records and interpret every Z-only command.
    void DispatchAllMeshesZOnly(const DispatchPacketInterpreter* lpInterpreter,
                                void* lpContext);

    // ---- Declared-only surface (homed by other TUs) -------------------------
    // @ 0x827EE868 -- rebase this list's command/key pointers for main memory.
    void RelocateForMainMemory(uintptr_t luBinBase, uintptr_t luBinOutput,
                               uintptr_t luBinMaster);
    // @ 0x827E9438 -- re-link the chains saved as each shared block was flushed.
    void ReconnectChainBlocks();
    // @ 0x827E9590 -- transfer the other list's chain and empty the source.
    void Append(DispatchList* lpOther);

private:
    friend class DispatchFrame;   // Construct/Reset initialise the per-list fields (@0x827F7790/@0x827FA8E0)

    // FLAG: 0x00 word zeroed by DispatchFrame::Construct but read by no recovered fn.
    u32              muWord00;             // 0x00
    DispatchBin*     mpDispatchBin;        // 0x04 (a1[1]) -- the owning frame's bin
    DispatchCommand* m_pBinBase;           // 0x08 (a1[2])
    u32              muCount;              // 0x0C (a1[3])
    SortKeyBlock*        mpBlockListHead;      // 0x10 (a1[4])
    SortKeyBlock*        mpBlockListTail;      // 0x14 (a1[5])
    SortKey*         mpaSortedKeyArray;         // 0x18 (a1[6]) -- flat sorted record array
    SortKeyBlock*        mapChainBlockArray[KU_MAX_BLOCKS_PER_CHAIN]; // X360 +0x1C
    u32              muChainBlockCount;                        // X360 +0x11C

    // Compile-time native member gates; this helper emits no runtime code.
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(DispatchList, mpDispatchBin) == 0x4), "ARTIST list bin");
        CGS_STATIC_ASSERT((offsetof(DispatchList, mpBlockListHead) == 0x10), "ARTIST list head");
        CGS_STATIC_ASSERT((offsetof(DispatchList, mapChainBlockArray) == 0x1C), "ARTIST list chains");
        CGS_STATIC_ASSERT((offsetof(DispatchList, muChainBlockCount) == 0x11C), "ARTIST list chain count");
    }
};

class CGS_ALIGN(128) DispatchBin
{
public:
    // CgsDispatcher.h:66 / :71 — block sizing constants (PS3 DWARF).
    static const u32 KU_BLOCK_SIZE_IN_QUAD_WORDS = 1024u;
    static const u32 KU_BLOCK_SIZE_IN_BYTES      = 16384u;

    // ---- Functions owned/bodied by this TU ----------------------------------
    DispatchCommand* AllocateCommand(u32 luNumExtraQwords);   // @ 0x827F9168
    void*            AllocateMemoryFast(u32 luQwords);        // @ 0x822A0620
    void             Align(u32 luAlignment);                 // @ 0x827FA698
    void*            BeginAllocateMemory(u32 luMaxQwords);    // @ 0x827F9260
    void             Reserve(u32 luNumQwords);                // DWARF :96, body :426; ARTIST expands it (0x827FD328, 0x827FD684)
    void             BeginPacket();                           // @ 0x822A06C0
    // @ 0x827F7310 -- size the bin (luSizeBytes >> 4 qwords), zero the cursors and
    // shared-memory bookkeeping, then carve the command block from the rw resource
    // allocator (lane 0: align128(size)+128 bytes @ 128 alignment).
    void             Construct(u32 luSizeBytes, rw::IResourceAllocator* lpAllocator);
    void             ConstructWithSharedBinMemory(uintptr_t luSharedMemoryStartAddress,
                                                  u32* lpSharedMemoryBlockNextFreeAtomic,
                                                  u32 luSharedMemoryBlockMax);
    void             SetDispatchFrame(DispatchFrame* lpDispatchFrame);
    void             Reset();
    void             Release();

    // DispatchAllMeshes/DrawRenderable::Interpret headroom check + the walkers'
    // packet decode (m_pBinBase + qword offset) need these reads.
    DispatchCommand* GetBase()
    {
        CGS_STATIC_ASSERT((offsetof(DispatchBin, m_pBin) == 0x8), "ARTIST bin base");
        CGS_STATIC_ASSERT((offsetof(DispatchBin, mpDispatchFrame) == 0x34), "ARTIST bin frame owner");
        return m_pBin;
    }
    u32              GetSizeQwords() const { return m_uSize; }
    u32              GetUsedQwords() const
    {
        if (!m_pBin) return 0;
        return static_cast<u32>(m_pNextWord - m_pBin);
    }
    DispatchCommand* GetBinCurrent() const { return m_pNextWord; }
    void SetBinCurrent(DispatchCommand* lpCurrent);   // out of line: BrnRendererModule calls it (0x823F5C58, a folded copy)
    void SetBinRange(DispatchCommand* lpBegin, DispatchCommand* lpEnd)
    {
        m_pBin = lpBegin;
        m_pNextWord = lpBegin;
        m_uSize = static_cast<u32>(lpEnd - lpBegin);
    }
    void SetMemoryCallback(void (*lpCallback)(void*), void* lpContext)
    { mpMemoryCallback = lpCallback; mpMemoryContext = lpContext; }

    // WorldEntityModule::GenerateDispatchLists @0x822D5AB0 inline: take the packet
    // chain built since BeginPacket (read + clear m_pPacketStart/m_pLastCommandInPacket,
    // the X360 frame+0x90/+0x94 pokes) for DispatchList::Submit.
    DispatchCommand* EndPacket()
    {
        DispatchCommand* lpPacket = reinterpret_cast<DispatchCommand*>(m_pPacketStart);
        m_pPacketStart = 0;
        m_pLastCommandInPacket = 0;
        return lpPacket;
    }
    void             EndAllocateMemory(u32 luActualQwords);   // @ 0x827E6660

    // Inline accessor preserved verbatim from the LegacySrc reference (ground truth).
    u32 GetPreviousTotalUsedBytes() const
    {
        return m_uSizeUsedLastTime * static_cast<u32>(sizeof(DispatchCommand));
    }

    // ---- Declared-only surface (homed elsewhere / other TUs) ----------------
    void             HandleMemoryOverflow(u32 luRequestedQuadWords);

private:
    friend class DispatchFrame;   // Reset @0x827FA8E0 rewinds the cursors directly

    void           (*mpMemoryCallback)(void*);          // 0x00
    void*            mpMemoryContext;                   // 0x04
    DispatchCommand* m_pBin;                            // 0x08
    DispatchCommand* m_pNextWord;                       // 0x0C
    DispatchPacket*  m_pPacketStart;                    // 0x10
    DispatchCommand* m_pLastCommandInPacket;            // 0x14
    u32              m_uSize;                            // 0x18 (quad-words)
    void*            m_pActiveAllocateMemoryBlock;      // 0x1C
    u32              m_uSizeUsedLastTime;               // 0x20
    // Trailing bookkeeping attested by Construct @0x827F7310 (zeroed), Reset
    // @0x827FA8E0 (+0x24 <- used-qword snapshot) and ConstructWithSharedBinMemory
    // @0x827EE7C8 (+0x28/+0x2C/+0x30 = the SPU shared-memory block parameters).
    u32              m_uUsedQwordsSnapshot;             // 0x24
    DispatchCommand* mpSharedBinStart;                  // 0x28
    u32              m_uSharedMemoryBlockMax;           // 0x2C
    u32*             m_pSharedNextFreeAtomic;           // 0x30
    DispatchFrame*   mpDispatchFrame;                   // 0x34
};

// DispatchFrame owns an array of DispatchLists plus an embedded bin:
//   0x000  m_paLists           DispatchList*   (a1[0])
//   0x100  muNumDispatchLists  uint32_t        (a1[64])
// The X360 GetList stride for the list array is 384 bytes (== sizeof every
// DispatchList; PPC: a2*3 << 7). Shared block/master addresses follow the count
// at console offsets0x104/0x108 and widen with native pointers.
class DispatchFrame
{
public:
    // @ 0x827F7790 — allocate the list array (luNumLists * sizeof(DispatchList))
    // and Construct the embedded bin + per-list state.
    void          Construct(u32 luNumLists, u32 luBinSizeBytes, rw::IResourceAllocator* lpAllocator);
    // @ 0x827FA8E0 — start-of-frame rewind: reset the bin cursors (snapshotting the
    // used-qword count) and clear every list back to one fresh key block.
    void          Reset();
    // @ 0x827E96A8 — free the list array and reset the embedded bin bookkeeping.
    void          Release();
    DispatchList* GetList(u32 luListId);                // @ 0x822A0530

    // The embedded per-frame dispatch bin (m_Bin, @ 0x80). BufferedDispatchFrame::
    // GetDispatchBinForWrite hands this out (X360: frame + 0x80).
    DispatchBin& GetBin()
    {
        CGS_STATIC_ASSERT((offsetof(DispatchFrame, m_Bin) == 0x80), "ARTIST frame bin");
        CGS_STATIC_ASSERT((offsetof(DispatchFrame, muNumDispatchLists) == 0x100), "ARTIST frame count");
        CGS_STATIC_ASSERT((offsetof(DispatchFrame, mpDispatchBinOutputAddress) == 0x104), "ARTIST frame output");
        CGS_STATIC_ASSERT((offsetof(DispatchFrame, mpDispatchBinMasterAddress) == 0x108), "ARTIST frame master");
        return m_Bin;
    }

    // ---- Shared-memory output path (bodied in CgsDispatcherCommands.cpp) ------
    // @ 0x827EE7C8 -- build the embedded bin + every output list against shared mem.
    void ConstructWithSharedBinMemory(DispatchList* lpaDispatchListArray,
        u32 luDispatchListCount, uintptr_t luDispatchBinMasterAddress,
        uintptr_t luSharedMemoryStartAddress, u32* lpSharedMemoryBlockNextFreeAtomic,
        u32 luSharedMemoryBlockMax);
    // @ 0x827EE970 -- relocate every list in the frame for main-memory addressing.
    void RelocateForMainMemory(uintptr_t luBinBase, uintptr_t luBinOutput,
                               uintptr_t luBinMaster);
    // @ 0x827F72A8 -- flush the produced bin block into its active shared block.
    void FlushBlockToSharedMemory();
    void SetActiveBlockInSharedMemory(uintptr_t luAddress) { mpDispatchBinOutputAddress = luAddress; }
    uintptr_t GetActiveBlockInSharedMemory() const { return mpDispatchBinOutputAddress; }
    uintptr_t GetDispatchBinMasterAddress() const { return mpDispatchBinMasterAddress; }
    u32 GetNumDispatchLists() const { return muNumDispatchLists; }

private:
    friend struct ::ObjectToMeshJob;

    DispatchList* m_paLists;                            // 0x000
    DispatchBin   m_Bin;                                // 0x080 (embedded bin)
    u32           muNumDispatchLists;                   // 0x100
    uintptr_t     mpDispatchBinOutputAddress;           // X360 0x104
    uintptr_t     mpDispatchBinMasterAddress;           // X360 0x108
};

// Native type alignment supplies the observed gaps and array extents. ARTIST
// Frame::Construct uses bin+80/count+100 and list stride180; Buffered::Construct
// allocates180-byte frames, while Renderer embeds one at its next128 boundary.
CGS_STATIC_ASSERT((sizeof(DispatchBin) == 0x80), "ARTIST dispatch bin extent");
CGS_STATIC_ASSERT((__alignof(DispatchBin) == 0x80), "ARTIST dispatch bin alignment");
CGS_STATIC_ASSERT((sizeof(DispatchList) == 0x180), "ARTIST dispatch list stride");
CGS_STATIC_ASSERT((__alignof(DispatchList) == 0x80), "ARTIST dispatch list alignment");
CGS_STATIC_ASSERT((sizeof(DispatchFrame) == 0x180), "ARTIST dispatch frame extent");
CGS_STATIC_ASSERT((__alignof(DispatchFrame) == 0x80), "ARTIST dispatch frame alignment");

} // namespace CgsGraphics

#ifndef CGS_ARTIST_CGSDISPATCHER_H_FILE
#define CGS_ARTIST_CGSDISPATCHER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics\\Dispatch\\CgsDispatcher.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGraphics {
// @ 0x827F9168
// Reserve (luNumExtraQwords + 1) quad-words for a command at the current write
// head, returning the command and recording it as the packet's last command.
inline DispatchCommand* DispatchBin::AllocateCommand(u32 luNumExtraQwords)
{
    CGS_ASSERT_AT(m_pPacketStart != NULL,
        "m_pPacketStart != NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 476);
    CGS_ASSERT_AT(m_pActiveAllocateMemoryBlock == NULL,
        "m_pActiveAllocateMemoryBlock == NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 477);

    const u32 luNumQwords = luNumExtraQwords + 1;
    if (static_cast<u32>(m_pNextWord - m_pBin) + luNumQwords >= m_uSize)
    {
        HandleMemoryOverflow(luNumQwords);
    }

    CGS_ASSERT_AT(m_pLastCommandInPacket == NULL
                   || m_pLastCommandInPacket->GetPacketLength() == m_uSizeUsedLastTime,
        "m_pLastCommandInPacket->GetPacketLength() == m_uLastAllocationSize",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 489);

    DispatchCommand* lpCommand = m_pNextWord;
    m_uSizeUsedLastTime = luNumExtraQwords;
    m_pLastCommandInPacket = lpCommand;
    m_pNextWord = lpCommand + (luNumExtraQwords + 1);
    return lpCommand;
}

// @ 0x822A0620
// Fast path used outside packet building: bump the write head by luQwords
// quad-words and return the old head. Must not be called mid-packet.
inline void* DispatchBin::AllocateMemoryFast(u32 luQwords)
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

// Make room for luNumQwords more quad-words.
inline void DispatchBin::Reserve(u32 luNumQwords)
{
    if (static_cast<u32>(m_pNextWord - m_pBin) + luNumQwords >= m_uSize)
    {
        HandleMemoryOverflow(luNumQwords);
    }
}

// @ 0x827F9260
// Begin a variable-size memory allocation: reserve up to luMaxQwords quad-words
// and mark the active block at the current write head.
inline void* DispatchBin::BeginAllocateMemory(u32 luMaxQwords)
{
    if (static_cast<u32>(m_pNextWord - m_pBin) + luMaxQwords >= m_uSize)
    {
        HandleMemoryOverflow(luMaxQwords);
    }

    CGS_ASSERT_AT(m_pActiveAllocateMemoryBlock == NULL,
        "m_pActiveAllocateMemoryBlock == NULL",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 522 /* ARTIST 0x827F92B8 */);

    CGS_ASSERT_AT(reinterpret_cast<void*>(m_pPacketStart) == reinterpret_cast<void*>(m_pNextWord),
        "m_pPacketStart == m_pNextWord",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 525 /* ARTIST 0x827F92E4 */);


    m_pActiveAllocateMemoryBlock = m_pNextWord;
    return m_pActiveAllocateMemoryBlock;
}

// @ 0x822A06C0
// Open a packet: stamp the packet start at the current write head.
inline void DispatchBin::BeginPacket()
{
    CGS_ASSERT_AT(m_pNextWord != NULL,
        "m_pNextWord != NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 455 /* ARTIST 0x822A06F4 */);
    CGS_ASSERT_AT(m_pPacketStart == NULL,
        "m_pPacketStart == NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 456 /* ARTIST 0x822A071C */);
    CGS_ASSERT_AT(static_cast<u32>(m_pNextWord - m_pBin) < m_uSize,
        "uint32_t( m_pNextWord - m_pBin ) < m_uSize",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 457 /* ARTIST 0x822A0754 */);


    m_pPacketStart = m_pNextWord;
}

// @ 0x827E6660
// Close a variable-size allocation: commit luActualQwords quad-words by
// advancing both the packet start and the write head past the block.
inline void DispatchBin::EndAllocateMemory(u32 luActualQwords)
{
    CGS_ASSERT_AT(m_pActiveAllocateMemoryBlock != NULL,
        "m_pActiveAllocateMemoryBlock != NULL",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 535 /* ARTIST 0x827E6690 */);

    CGS_ASSERT_AT(reinterpret_cast<void*>(m_pPacketStart) == reinterpret_cast<void*>(m_pNextWord),
        "m_pPacketStart == m_pNextWord",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 540 /* ARTIST 0x827E66BC */);

    CGS_ASSERT_AT(reinterpret_cast<void*>(m_pPacketStart) == m_pActiveAllocateMemoryBlock,
        "m_pPacketStart == m_pActiveAllocateMemoryBlock",
            CGS_ARTIST_CGSDISPATCHER_H_FILE, 541 /* ARTIST 0x827E66E8 */);


    DispatchPacket* lpEnd = m_pPacketStart + luActualQwords;
    m_pActiveAllocateMemoryBlock = NULL;
    m_pPacketStart = lpEnd;
    m_pNextWord    = lpEnd;
}

// ARTIST 822A0530: index the native dispatch list array.
// The bounds diagnostic streams the invalid list ID.
inline DispatchList* DispatchFrame::GetList(u32 luListId)
{
    CGS_ASSERT_AT(m_paLists != NULL, "m_paLists != NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 412);
    CGS_ASSERT_STREAM_AT(luListId < muNumDispatchLists, "Invalid List ID = " << luListId,
                         CGS_ARTIST_CGSDISPATCHER_H_FILE, 413);
    return &m_paLists[luListId];
}
}


namespace CgsGraphics {
// @ 0x822A0788
// Ensure the tail key block can hold one more record: allocate a fresh block when
// the tail is missing or full, then assert the tail exists.
inline void DispatchList::ReserveKey()
{
    if (mpBlockListTail == NULL || mpBlockListTail->muKeyCount >= mpBlockListTail->muKeyCapacity)
    {
        AllocateKeyBlock();
    }

    CGS_ASSERT_AT(mpBlockListTail != NULL, "mpBlockListTail != NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 559);
}

// @ 0x822A0808
// Submit a packet under a sort key: pack (sortKey << 20 | packetLocalOffset) into
// the tail block's next slot, then advance the block and list counts.
inline void DispatchList::Submit(u64 lu64SortKey, DispatchCommand* lpPacket)
{
    CGS_ASSERT_AT(lpPacket != NULL, "lpPacket != NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 567);

    ReserveKey();

    CGS_ASSERT_AT(mpBlockListTail != NULL, "mpBlockListTail != NULL", CGS_ARTIST_CGSDISPATCHER_H_FILE, 571);

    // Packet offset within the bin, in quad-words (DispatchCommand pointer diff
    // already scales by sizeof(DispatchCommand) == 16 == the PPC `>> 4`).
    const s32 liPacketLocalOffset = lpPacket - m_pBinBase;

    const u64 luKey =
        (lu64SortKey << SortKey::KU_SHIFT_KEY)
        | (static_cast<u64>(liPacketLocalOffset) & SortKey::KU_MASK_OFFSET);

    // Store the record first, then range-check the offset (matches the asm order).
    SortKeyBlock* lpTail = mpBlockListTail;
    lpTail->mpKeyArray[lpTail->muKeyCount].mu64Whole = luKey;

    CGS_ASSERT_AT(static_cast<u32>(liPacketLocalOffset) <= SortKey::KU_MASK_OFFSET,
                  "uint32_t(liPacketLocalOffset) <= SortKey::KU_MASK_OFFSET",
                  CGS_ARTIST_CGSDISPATCHER_H_FILE, 588);

    ++mpBlockListTail->muKeyCount;
    ++muCount;
}
}
