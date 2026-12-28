// =====================================================================================
// rw::audio::core::EaXmaDec bodies (partial).
//
// EARenderWare "rwaudio" XMA (Xbox 360 hardware-format) stream decoder plug-in.
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// offset, width and side-effect. No DecFIGS DWARF exists for this TU.
//
// This file homes the shared hardware-context POOL side of the codec plus the leaf
// helpers; the instance-lifecycle / decode-pump bodies live in the EaXmaDec_wG_*.cpp
// part files of this TU:
//   GetSize          @0x82B93C78   (this file)
//   FeedEvent        @0x82B96140   (this file)
//   LeftShiftInBits  @0x82B8FB20   (this file)
//   ParseToNextFrame @0x82B8FB88   (this file)
//   XMAmemcpy        @0x82B8FA18   (this file)
//   GetDecoderDesc   @0x82B93B88   (this file)
//   AllocateResources    @0x82B8F580  (this file)
//   DeallocateResources  @0x82B93BB0  (this file; no ledger identity -- exporter gap)
//   CreateInstanceEvent / ReleaseEvent / ~EaXmaDec   -> EaXmaDec_wG_02.cpp
//   DecodeEvent / CopySamplesOut / EnterRecoveryMode -> EaXmaDec_wG_03.cpp
//   Service / StartPair / Reset                      -> EaXmaDec_wG_04.cpp
// The pool statics (X360 byte_8327A2FE / off_8327A304..dword_8327A320 and the .data
// tunables dword_82F89388/90) are static members of EaXmaDec (EaXmaDec.h) DEFINED here,
// so every part file reaches the same storage. Recovered values:
// scratchpad/waveG/eaxma_dump.txt.
//
// The `_savegprlr_* / _restgprlr_*` calls in the pseudocode are the compiler's register
// save/restore prologue/epilogue helpers -- not source-level calls -- so they are dropped.
//
// LEDGER NOTE (exporter gap). DeallocateResources @0x82B93BB0 has NO ledger identity: the
// IDA export carries no per-function JSON for it, so it appears in neither `work show` nor
// the postmortem dossier for this TU (same gap recorded in scratchpad/waveE/AudioSystem.spec.md
// for the System teardown path). It is nonetheless a real function in the image -- declared
// in EaXmaDec.h and called by the committed rw::audio::core::System::Release (System.cpp),
// whose unresolved external this body closes. Its disassembly was recovered directly from the
// database and lives in scratchpad/waveG/eaxma_dump.txt; the reconstruction below is against
// that listing. The conductor should reconcile the ledger accordingly.
// =====================================================================================

#include "rw/audio/core/EaXmaDec.h"
#include "SDKs/EATech/include/snd/snd_endian.h"
#include <ppcintrinsics.h>
#include <vectorintrinsics.h>
#include "rw/audio/core/ibase.h"
#include "rw/audio/core/DecoderRegistry.h" // complete DecoderDesc (the descriptor is DEFINED in this TU)

#include "rw/audio/core/PlugIn.h"                 // rw::audio::core::System (Alloc/PhysicalAlloc/Free)
#include <eathread/eathread_mutex.h> // vendor EA::Thread::Mutex (see the System.cpp vendor-mutex note)
#include "SDKs/XAudio/XmaHardware.h"              // XMACreateContext / XMADisableContext / XMAReleaseContext

#include "types.hpp" // uintptr_t
#include <cstdio>  // printf
#include <cstring> // memcpy
#include <new>     // placement new

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// The shared hardware-context pool statics (see EaXmaDec.h for the X360 addresses).
// suNumContexts/suRecoveryTimeoutMs are initialised .data words in the image (0x100 / 4,
// scratchpad/waveG/eaxma_dump.txt); the rest are zero-initialised.
// -------------------------------------------------------------------------------------
bool EaXmaDec::sbResourcesAllocated = false;              // byte_8327A2FE
u32 EaXmaDec::suNumContexts = 256;                        // dword_82F89388 = 0x100
u32 EaXmaDec::suRecoveryTimeoutMs = 4;                    // dword_82F89390 = 4
EaXmaDec::ContextRecord *EaXmaDec::spRecords = 0;         // off_8327A304
u8 *EaXmaDec::spInputMemory = 0;                          // dword_8327A308
u8 *EaXmaDec::spOutputMemory = 0;                         // dword_8327A30C
EA::Thread::Mutex *EaXmaDec::spPoolMutex = 0;             // dword_8327A310
ListDStack EaXmaDec::mXmaContextAllocatedList;            // 0x8327A314
ListDQueue EaXmaDec::mXmaContextFreeList;                 // 0x8327A318

// This codec's static registration descriptor (off_82F89394, .data). DEFINED here
// (2026-08-25, faithful-audio-engine phase A2 -- the mounted build links it). XEX
// recovery (big-endian .data @0x82F89394):
//   +0x00 0x82B93C78 EaXmaDec::GetSize            +0x04 0x82B93C98 CreateInstanceEvent
//   +0x08 0x82B8F7C0 ReleaseEvent                 +0x0C 0x82B96380 DecodeEvent
//   +0x10 mpNext = 0                              +0x14 muId = 0x45586D30 'EXm0'
DecoderDesc EaXmaDec::sDecoderDesc = {   // ARTIST 0x82F89394 (IDA off_82F89394)
    &EaXmaDec::GetSize,
    &EaXmaDec::CreateInstanceEvent,
    &EaXmaDec::ReleaseEvent,
    &EaXmaDec::DecodeEvent,
    0,
    0x45586D30u, // 'EXm0'
    0
};

// -------------------------------------------------------------------------------------
// The shared XMA hardware buffer geometry, in bytes. Unlike a C++ record stride these are
// HARDWARE / data-stream sizes carved out of two raw physical allocations, so the console
// immediates ARE the values and are reproduced literally:
//   0x800  one XMA packet == one hardware input buffer (two per context, fed alternately)
//   0x200  per-context decoder overlap/scratch area
//   0x1800 per-context decoded-s16 PCM output ring
//   0x1200 = 2 * 0x800 + 0x200 -- the per-context footprint of the input allocation
// -------------------------------------------------------------------------------------
static const u32 KU_XMA_PACKET_BYTES = 2048;
static const u32 KU_XMA_OVERLAP_BYTES = 512;
static const u32 KU_XMA_OUTPUT_RING_BYTES = 6144;
static const u32 KU_XMA_INPUT_BYTES_PER_CONTEXT =
    2 * KU_XMA_PACKET_BYTES + KU_XMA_OVERLAP_BYTES;

// Round a carved-block base up to 8, exactly as the X360 does with its `addi rN, rN, 7 /
// clrrwi rN, rN, 3` pairs -- but on the host's own pointer width (the identical helper in
// System.cpp:104 carves that allocation the same way). This is arithmetic on the raw
// allocation the pool objects are placed into, not offset access into a typed object.
static u8 *AlignUp8(u8 *pAddress)
{
    return reinterpret_cast<u8 *>(
        (reinterpret_cast<uintptr_t>(pAddress) + 7) & ~static_cast<uintptr_t>(7));
}

// ARTIST 0x82B8F540. Reports a stall when the System's fifth debug feature is on (+0x10FF); the text is at 0x8215A758.
void DefaultStallEventHandler(EaXmaDec *pThis, int context, int time, int tries, HardwareStallEventType type)
{
    if (System::GetInstance()->maucDebugFeatures[4])
        printf("rw::audio::core::DefaultStallEventHandler(): pThis: 0x%X, context: %d, stalltime: %d, retries: %d, type: %d\n",
               pThis, context, time, tries, type);
}

// -------------------------------------------------------------------------------------
// AllocateResources @0x82B8F580
// One-shot construction of the shared XMA hardware-context pool, guarded by
// sbResourcesAllocated (set BEFORE any allocation, exactly as the asm orders the stores).
//
// Two physical ranges are taken through the System's physical hooks: the encoded-input
// range (0x1200 bytes per context = two 2048-byte packet buffers plus a 512-byte overlap
// area, all the overlap areas packed after all the packet buffers) and the decoded-output
// range (one 6144-byte s16 PCM ring per context). Both are 2048-aligned; the input range is
// additionally mapped write-combined (X360 XPhysicalAlloc protect word 0x404 =
// PAGE_READWRITE | PAGE_WRITECOMBINE) while the output range is plain PAGE_READWRITE (4).
//
// A third, ordinary allocation holds the pool mutex followed by the record table. The X360
// asked for `28 * n + 48` bytes and put the records at block + 48 -- 0x1C is the CONSOLE
// sizeof(ContextRecord) and 0x30 the CONSOLE sizeof(EA::Thread::Mutex). Both widen on the
// x64 host (five pointers per record, and the host mutex object), so the size and the carve
// are expressed with host sizeofs; using the console literals would under-allocate and the
// record table would run off the end of the block.
//
// Faithful oddities preserved: spInputMemory is nulled and then immediately overwritten by
// its own allocation; Mutex::Init runs unconditionally, even when the block allocation
// failed and spPoolMutex is therefore null; and the per-record loop runs to completion
// regardless of whether either physical range was obtained.
// -------------------------------------------------------------------------------------
void EaXmaDec::AllocateResources()
{
    if (sbResourcesAllocated)
        return;

    sbResourcesAllocated = true;
    System *lpSystem = System::GetInstance();
    const u32 inputSize = suNumContexts * KU_XMA_INPUT_BYTES_PER_CONTEXT;
    const u32 outputSize = suNumContexts * KU_XMA_OUTPUT_RING_BYTES;

    spInputMemory = 0;
    spInputMemory = static_cast<u8 *>(
        System::PhysicalAlloc(lpSystem, inputSize, 2048, 0x404,
                              "XMA input buffers"));
    spOutputMemory = static_cast<u8 *>(
        System::PhysicalAlloc(lpSystem, outputSize, 2048, 4,
                              "XMA output buffers"));

    const u32 blockSize = suNumContexts * sizeof(ContextRecord) + sizeof(EA::Thread::Mutex);
    // The pool mutex, then the context records.
    u8 *lpBlock = static_cast<u8 *>(
        lpSystem->Alloc(blockSize, "Snd Xma Resources", 16, 0));
    spPoolMutex = new (lpBlock) EA::Thread::Mutex(0, true);
    EA::Thread::MutexParameters lMutexParams(true, 0);
    spPoolMutex->Init(&lMutexParams);

    spRecords = reinterpret_cast<ContextRecord *>(lpBlock + sizeof(EA::Thread::Mutex));
    mXmaContextFreeList.Reset();
    mXmaContextAllocatedList.Reset();

    for (u32 luIndex = 0; luIndex < suNumContexts; ++luIndex)
    {
        spRecords[luIndex].mpContext = 0;
        XMACreateContext(&spRecords[luIndex].mpContext);

        // Both packet buffers of every context come first, then every work buffer.
        spRecords[luIndex].mpInputBuffer0 = spInputMemory + luIndex * (2 * KU_XMA_PACKET_BYTES);
        spRecords[luIndex].mpInputBuffer1 = spInputMemory + luIndex * (2 * KU_XMA_PACKET_BYTES) + KU_XMA_PACKET_BYTES;
        spRecords[luIndex].mpOverlapBuffer = spInputMemory + (suNumContexts * 8 + luIndex) * KU_XMA_OVERLAP_BYTES;
        spRecords[luIndex].mpOutputBuffer = spOutputMemory + luIndex * KU_XMA_OUTPUT_RING_BYTES;

        XMADisableContext(spRecords[luIndex].mpContext, 1);
        mXmaContextFreeList.PushTail(&spRecords[luIndex].mNode);
    }
}

// -------------------------------------------------------------------------------------
// DeallocateResources @0x82B93BB0
// Tear the shared pool down again, guarded by (and clearing) the same one-shot flag: hand
// every hardware context back, destroy + free the mutex/record-table block, then release
// both physical ranges. Called by System::Release during audio-system teardown.
//
// Faithful details: the record loop walks spRecords by index with no null check; the mutex
// destructor and System::Free run on the (unchecked) spPoolMutex pointer; and the free/in-use
// list heads and suFreeCount are deliberately NOT cleared -- the binary leaves them dangling.
// The X360 call at 0x82B93C18 lands on the shared empty thunk because the console's
// ~EA::Thread::Mutex was trivial there; the host mutex has a real destructor, so the explicit
// destructor call is what reproduces the source (Delay.cpp precedent).
//
// (Reconstructed from the raw disassembly in scratchpad/waveG/eaxma_dump.txt -- this function
// has no ledger identity; see the exporter-gap note in the file header.)
// -------------------------------------------------------------------------------------
void EaXmaDec::DeallocateResources()
{
    if (!sbResourcesAllocated)
        return;

    sbResourcesAllocated = false;

    for (u32 luIndex = 0; luIndex < suNumContexts; ++luIndex)
        XMAReleaseContext(spRecords[luIndex].mpContext);

    spPoolMutex->~Mutex();

    System *lpSystem = System::GetInstance();
    lpSystem->Free(spPoolMutex, 0);
    spRecords = 0;
    spPoolMutex = 0;

    System::PhysicalFree(lpSystem, spInputMemory);
    System::PhysicalFree(lpSystem, spOutputMemory);
    spInputMemory = 0;
    spOutputMemory = 0;
}

// -------------------------------------------------------------------------------------
// GetDecoderDesc @0x82B93B88
// Hand back the address of this codec's static registration descriptor, building the shared
// hardware-context pool first (AllocateResources is one-shot, so every later call is just the
// flag test). The sole caller is DecoderRegistry::RegisterStandardRunTimeDecoders.
// -------------------------------------------------------------------------------------
DecoderDesc *EaXmaDec::GetDecoderDesc()
{
    AllocateResources();
    return &sDecoderDesc;
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B93C78
// Report the codec's per-instance allocation footprint: one pair record per stereo pair
// -- ceil(channels/2) of them -- laid at the first 8-aligned address past the fixed
// header (that is where CreateInstanceEvent puts the pair table). The required alignment
// (16) is written through the out-param. The descriptor framework passes the channel
// count in the first register.
//
// X360: `28 * ((ch + 1) >> 1) + 88` -- 0x58 fixed header + 0x1C per pair record. Those
// are CONSOLE layout words: on the x64 host the header and the pointer-bearing DecPair
// records widen, so the footprint is expressed in host sizeof form (the console literals
// would under-allocate and CreateInstanceEvent's tail carve would corrupt memory).
// -------------------------------------------------------------------------------------
u32 EaXmaDec::GetSize(u32 uNumChannels, u32 *puAlignment)
{
    *puAlignment = 16;
    return static_cast<u32>(((sizeof(EaXmaDec) + 7) & ~static_cast<usize>(7)) +
                            sizeof(DecPair) * ((uNumChannels + 1) >> 1));
}

// -------------------------------------------------------------------------------------
// FeedEvent @0x82B96140
// "Feed more input" callback (vtable slot 0; overrides the Decoder base no-op): a straight
// tail-call onto the internal Service pump (the asm is a bare `b Service`, so `this`
// passes straight through). void to match the base slot (see Decoder.h): the tail-call
// leaves Service's r3 in place only incidentally, and no reconstructed caller reads it.
// -------------------------------------------------------------------------------------
void EaXmaDec::FeedEvent(RequestHandle)
{
    Service();
}

// -------------------------------------------------------------------------------------
// LeftShiftInBits @0x82B8FB20
// Extract `iNumBits` big-endian bits beginning at bit position `iBitPos` from the packed
// byte stream `pStream`, and shift them into the low end of the 32-bit accumulator, after
// shifting the accumulator's prior contents up by `iNumBits`. `pStream` is external packed
// XMA data, so it is walked as a raw byte buffer. No-op when iNumBits <= 0.
//
// A 24-bit big-endian window (three bytes starting at iBitPos/8) is assembled into the top
// of a 32-bit word, shifted left by the intra-byte bit offset (iBitPos % 8), then shifted
// down by (32 - iNumBits) so the requested field lands in the low bits.
// -------------------------------------------------------------------------------------
void EaXmaDec::LeftShiftInBits(u32 *puAccum, const u8 *pStream, s32 iBitPos, s32 iNumBits)
{
    if (iNumBits > 0)
    {
        const u32 uPrior = *puAccum;
        const s32 iByte = iBitPos / 8;
        const s32 iLeft = iBitPos % 8;
        const s32 iRight = 32 - iNumBits;

        u32 uWindow = pStream[iByte];
        uWindow = (uWindow << 8) | pStream[iByte + 1];
        uWindow = (uWindow << 8) | pStream[iByte + 2];
        uWindow <<= 8;

        *puAccum = ((uWindow << iLeft) >> iRight) | (uPrior << iNumBits);
    }
}

// -------------------------------------------------------------------------------------
// ParseToNextFrame @0x82B8FB88
// Advance a (byte-cursor, bit-offset) pair across one XMA frame. The frame-length field is
// decoded out of the bitstream with two LeftShiftInBits reads (split around the packet's
// 15-bit header budget when the offset is near the packet tail, `iBitPos > 0x3FD1`), then
// added to the running bit offset. When the offset crosses the 0x3FE0-bit packet boundary,
// the byte cursor wraps onto the next 2048-byte (0x800) XMA packet and the offset rolls back
// by one packet's worth of bits (0x3FE0).
//
// -------------------------------------------------------------------------------------
void EaXmaDec::ParseToNextFrame(const u8 **ppCursor, s32 *piBitOffset)
{
    // The bit offset is read through the pointer at each use (ARTIST adds it as the first
    // operand, 0x82B8FBD0 / 0x82B8FBE8, and re-reads it after the cursor store, 0x82B8FBFC).
    s32 iTailBits = 0;
    if (*piBitOffset > 0x3FD1)
        iTailBits = *piBitOffset - 0x3FD1;

    const s32 iFirstBits = 15 - iTailBits;
    const u8 *pStream = *ppCursor;
    u32 uFrameLen = 0;
    LeftShiftInBits(&uFrameLen, pStream, *piBitOffset + 32, iFirstBits);
    LeftShiftInBits(&uFrameLen, pStream, *piBitOffset + iFirstBits + 64, iTailBits);

    u32 uNext = *piBitOffset + uFrameLen;
    if (uNext >= 0x3FE0u)
    {
        *ppCursor = pStream + 2048;
        uNext = *piBitOffset + uFrameLen - 0x3FE0;
    }
    *piBitOffset = uNext;
}

// -------------------------------------------------------------------------------------
// XMAmemcpy @0x82B8FA18
// Copy `iSize` bytes from `pSrc` to `pDst` (topping up the XMA hardware input buffers). The
// XMA input buffers come from the 2048-byte-aligned pool at 0x82B8F580.
// ARTIST uses indexed VMX loads for the possibly unaligned source and
// aligned stores to the packet buffer. The remaining bytes use memcpy.
// -------------------------------------------------------------------------------------
void EaXmaDec::XMAmemcpy(void * __restrict pDst, const void * __restrict pSrc, s32 iSize)
{
    u8 *pWrite = static_cast<u8 *>(pDst);
    const u8 *pRead = static_cast<const u8 *>(pSrc);

    __dcbt(0, pRead);
    __dcbt(128, pRead);

    if (iSize >= 128)
    {
        u32 uBlocks = static_cast<u32>(iSize) / 128;
        iSize -= uBlocks * 128;
        do
        {
            const __vector4 vLeft0 = __lvlx(pRead, 0);
            const __vector4 vRight0 = __lvrx(pRead, 16);
            const __vector4 vLeft1 = __lvlx(pRead, 16);
            const __vector4 vRight1 = __lvrx(pRead, 32);
            const __vector4 vLeft2 = __lvlx(pRead, 32);
            const __vector4 vRight2 = __lvrx(pRead, 48);
            const __vector4 vLeft3 = __lvlx(pRead, 48);
            const __vector4 vRight3 = __lvrx(pRead, 64);
            const __vector4 vLeft4 = __lvlx(pRead, 64);
            const __vector4 vRight4 = __lvrx(pRead, 80);
            const __vector4 vLeft5 = __lvlx(pRead, 80);
            const __vector4 vRight5 = __lvrx(pRead, 96);
            const __vector4 vLeft6 = __lvlx(pRead, 96);
            const __vector4 vRight6 = __lvrx(pRead, 112);
            const __vector4 vLeft7 = __lvlx(pRead, 112);
            const __vector4 vRight7 = __lvrx(pRead, 128);
            pRead += 128;
            __dcbt(128, pRead);
            const __vector4 vBlock0 = __vor(vLeft0, vRight0);
            const __vector4 vBlock1 = __vor(vLeft1, vRight1);
            const __vector4 vBlock2 = __vor(vLeft2, vRight2);
            const __vector4 vBlock3 = __vor(vLeft3, vRight3);
            const __vector4 vBlock4 = __vor(vLeft4, vRight4);
            const __vector4 vBlock5 = __vor(vLeft5, vRight5);
            const __vector4 vBlock6 = __vor(vLeft6, vRight6);
            const __vector4 vBlock7 = __vor(vLeft7, vRight7);
            __stvx(vBlock0, pWrite, 0);
            __stvx(vBlock1, pWrite, 16);
            __stvx(vBlock2, pWrite, 32);
            __stvx(vBlock3, pWrite, 48);
            __stvx(vBlock4, pWrite, 64);
            __stvx(vBlock5, pWrite, 80);
            __stvx(vBlock6, pWrite, 96);
            __stvx(vBlock7, pWrite, 112);
            pWrite += 128;
        } while (--uBlocks);
    }

    if (iSize != 0)
        std::memcpy(pWrite, pRead, iSize);
}

} // namespace core
} // namespace audio
} // namespace rw

// FOLDED FROM EaXmaDec_wG_02.cpp
// =====================================================================================
// rw::audio::core::EaXmaDec bodies -- part 2 of the TU: the INSTANCE LIFECYCLE.
//
// EARenderWare "rwaudio" XMA (Xbox 360 hardware-format) stream decoder plug-in.
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// offset, width and side-effect. No DecFIGS DWARF exists for this TU. The class, its nested pool
// types and the shared pool statics live in EaXmaDec.h; the statics are DEFINED in EaXmaDec.cpp,
// which also carries the full function roster.
//
//   CreateInstanceEvent   @0x82B93C98   (DecoderDesc slot +0x04)
//   ReleaseEvent          @0x82B8F7C0   (DecoderDesc slot +0x08)
//   ~EaXmaDec             @0x82B93ED0   (vtable slot [1], the deleting-destructor thunk)
//
// These three are the two ends of a pool record's life: CreateInstanceEvent claims one
// shared hardware-context record per stereo pair off the free list, ReleaseEvent hands
// every one of them back. Both walk the same intrusive doubly-linked free/in-use lists
// under the shared pool mutex (EaXmaDec::spPoolMutex).
//
// MUTEX. The asm passes `&dword_8215A740` as EA::Thread::Mutex::Lock's second argument;
// that word is 0xFFFFFFFF (scratchpad/waveG/eaxma_dump.txt) = EA::Thread::kTimeoutNone,
// i.e. Lock's default argument -- so the source form is a plain `Lock()` (the same
// reading waveE established for the identical unk_8214B050 site).
//
// LIST LINKAGE. The lists thread the PoolNode embedded in each ContextRecord: the asm
// stores the record address + 0x14 into the head/tail globals, and recovers the owning
// record with `node - 0x14`. Those are CONSOLE layout words -- on the x64 host the
// record's four pointers widen, so the node sits at offsetof(ContextRecord, mNode) = 40,
// not 0x14. Every conversion below therefore goes through &record->mNode / offsetof,
// never a literal displacement.
//
// The `_savegprlr_19` / `_restgprlr_19` calls in the pseudocode are the compiler's
// register save/restore prologue/epilogue helpers -- not source-level calls -- so they
// are dropped.
// =====================================================================================

#include "rw/audio/core/EaXmaDec.h"

#include <eathread/eathread_mutex.h> // vendor EA::Thread::Mutex (see the System.cpp vendor-mutex note)

#include <cstddef> // offsetof
#include <cstring> // memset
#include <new>     // placement new (the vptr install over the raw allocation)

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// CreateInstanceEvent @0x82B93C98
// DecoderDesc "create instance" callback (+0x04 slot), run over the raw GetSize()
// allocation after the framework has seeded the Decoder base fields (notably
// mucChannelCount). It installs the EaXmaDec identity, lays the per-pair table into the
// instance's aligned tail, and claims one shared hardware-context record per stereo pair.
//
// Order matters and follows the asm exactly:
//  * the channel budget is read from mucChannelCount (+0x2E) BEFORE the vptr store
//    (`lbz r27, 0x2E(r31)` @0x82B93CBC precedes `stw r11, 0(r31)` @0x82B93CC4) -- the
//    placement-new below is that single vptr store (`off_8215A928`), so caching first is
//    what keeps the read faithful;
//  * the tail carve is `(this + 0x5F) & ~7` on the console = align8(this + 0x58), i.e.
//    the first 8-aligned address past the FIXED header. 0x58/0x1C/28 are CONSOLE layout
//    words: the host header and the pointer-bearing DecPair records are wider, so the
//    carve and the memset are written in host sizeof form (this must agree with GetSize,
//    which sizes the allocation the same way -- console literals here would put the pair
//    table inside the object and corrupt memory);
//  * the claim loop keeps running after a failure (it does not break) and the channel
//    budget is only consumed by a successful claim -- both faithful.
// Returns true when every pair got a record; on any failure every record claimed by this
// instance is returned to the free list and false is returned.
// -------------------------------------------------------------------------------------
bool EaXmaDec::CreateInstanceEvent(Decoder *pDecoder)
{
    EaXmaDec *pSelf = static_cast<EaXmaDec *>(pDecoder);
    u32 uChannels = pSelf->mucChannelCount;
    new (pDecoder) EaXmaDec;

    const u32 uPairCount = (uChannels + 1) >> 1;

    bool bFailed = false;
    // The pair table follows the object.
    u32 uMemBlock = reinterpret_cast<u32>(pSelf) + sizeof(EaXmaDec);
    LinearAlloc(pSelf->mpPairs, uMemBlock, sizeof(DecPair) * uPairCount, 8);
    pSelf->miSamplesRemaining = 0;
    pSelf->miPendingInputBytes = 0;
    pSelf->miOutputSampleBias = 0;
    pSelf->mbFirstDecode = true;
    pSelf->mbRecoveryMode = false;
    pSelf->muPairCount = uPairCount;
    std::memset(pSelf->mpPairs, 0, sizeof(DecPair) * uPairCount);

    // Claim a hardware context for each pair.
    for (u32 i = 0; i < uPairCount; ++i)
    {
        spPoolMutex->Lock();
        ListDNode *lpNode = mXmaContextFreeList.Pop();
        if (!lpNode)
        {
            spPoolMutex->Unlock();
            bFailed = true;
        }
        else
        {
            mXmaContextAllocatedList.Push(lpNode);
            spPoolMutex->Unlock();

            pSelf->mpPairs[i].mpRecord = reinterpret_cast<ContextRecord *>(
                reinterpret_cast<u8 *>(lpNode) - offsetof(ContextRecord, mNode));
            if (uChannels > 1)
            {
                pSelf->mpPairs[i].mucChannels = 2;
                uChannels -= 2;
            }
            else
            {
                pSelf->mpPairs[i].mucChannels = 1;
            }
        }
    }

    // Give every claimed context back when one is missing.
    if (bFailed)
    {
        for (u32 i = 0; i < uPairCount; ++i)
        {
            if (pSelf->mpPairs[i].mpRecord)
            {
                spPoolMutex->Lock();
                mXmaContextAllocatedList.Remove(&pSelf->mpPairs[i].mpRecord->mNode);
                mXmaContextFreeList.PushTail(&pSelf->mpPairs[i].mpRecord->mNode);
                spPoolMutex->Unlock();
            }
        }
        return false;
    }

    return true;
}

// -------------------------------------------------------------------------------------
// ReleaseEvent @0x82B8F7C0
// DecoderDesc "release instance" callback (+0x08 slot): return every pair's shared
// hardware-context record to the pool. Unlike CreateInstanceEvent's unwind path this
// takes the pool mutex ONCE, around the whole loop, and dereferences each pair's record
// WITHOUT a null check -- both are what the binary does, and both are reproduced here.
// The pair's mpRecord is not cleared afterwards (the instance is being torn down).
// -------------------------------------------------------------------------------------
void EaXmaDec::ReleaseEvent(Decoder *pDecoder)
{
    EaXmaDec *pSelf = static_cast<EaXmaDec *>(pDecoder);
    spPoolMutex->Lock();
    for (u32 i = 0; i < pSelf->muPairCount; ++i)
    {
        mXmaContextAllocatedList.Remove(&pSelf->mpPairs[i].mpRecord->mNode);
        mXmaContextFreeList.PushTail(&pSelf->mpPairs[i].mpRecord->mNode);
    }
    spPoolMutex->Unlock();
}

} // namespace core
} // namespace audio
} // namespace rw

// FOLDED FROM EaXmaDec_wG_03.cpp
// =====================================================================================
// rw::audio::core::EaXmaDec bodies (part 3 of the TU): the decode pump.
//
//   DecodeEvent       @0x82B96380
//   CopySamplesOut    @0x82B8FC18
//   EnterRecoveryMode @0x82B96148
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// offset, width, branch and side-effect. No DecFIGS DWARF exists for this TU. The pool side of the
// codec, the leaf bit-stream helpers and the static member definitions live in EaXmaDec.cpp; the
// instance lifecycle in EaXmaDec_wG_02.cpp; the input pump (Service / StartPair / Reset) in
// EaXmaDec_wG_04.cpp.
//
// CROSS-CUTTING NOTES (they recur below and are not repeated at every site):
//  * `_savegprlr_17` / `_restgprlr_17` in the listing are the compiler's register
//    save/restore helpers, not source-level calls, so they are dropped.
//  * `twllei rX, 0` immediately after a `divwu` is the PPC compiler's divide-by-zero trap
//    guard emitted for the plain C division; the divisions are written normally.
//  * `dcbt` / `dcbz` are cache-management hints with no architectural data effect here
//    (`dcbz` only primes lines the code then fully overwrites); they are not reproduced.
//  * The per-pair table is indexed with the console stride 0x1C in the asm (`addi r,r,0x1C`
//    walking in lockstep with the pair index). That literal is the CONSOLE sizeof(DecPair);
//    on the x64 host the record's pointers widen, so every access here is `mpPairs[index]`
//    -- reproducing the byte stride would walk off the table and corrupt memory.
//  * The decoded PCM sitting in a hardware output ring is produced by the XMA hardware
//    decoder, so it is read as NATIVE s16 (no byte swap). Only the encoded XMA stream words
//    that Service/StartPair pull out of request data are serialized big-endian.
// =====================================================================================

#include "rw/audio/core/EaXmaDec.h"

#include "SDKs/XAudio/XmaHardware.h" // XmaContext + the XMA* hardware HAL

#include <cstring> // memset

// Platform tick source (XDK / Win32); declared in the established platform-API style, cf.
// SDKs/XCam/XCamPacketizer.h and SDKs/XCam/XCamQOSController.h.


namespace rw
{
namespace audio
{
namespace core
{

// s16 -> f32 scale, the rodata word flt_820ADBE8 (= 1/32768) the VMX path expresses as
// `vcfsx v,v,15` and the scalar tails multiply in explicitly. Same constant and name as
// the committed Pcm16BigDec.cpp.
static const f32 KF_PCM16_SCALE = 1.0f / 32768.0f;

// Decoded-PCM ring size, bytes (one hardware output buffer; 0x1800 in the asm, and the
// 0x18 = 6144/256 block count Reset programs into XmaContextInit).
static const s32 KI_OUTPUT_RING_BYTES = 6144;

// XMA frame length in samples; the request start/end sample arithmetic is quantised to it.
static const s32 KI_XMA_FRAME_SAMPLES = 512;

// Sample bias applied to a request that does not carry the "already aligned" flag
// (muReserved10): three quarters of a frame of decoder priming.
static const s32 KI_XMA_PRIME_SAMPLES = 384;

// -------------------------------------------------------------------------------------
// CopySamplesOut @0x82B8FC18
//
// Convert decoded s16 PCM out of one hardware output ring into planar f32, de-interleaving
// a stereo pair into pOutLeft/pOutRight (mono writes pOutLeft only and never touches
// pOutRight). The ring wrap is handled by two segments: `iFramesFirst` frames read from
// pRing + (iRingByteOffset & ~1), then `iFramesSecond` frames read from the ring base.
//
// The X360 audio PDB gives the parameters (the three pointers are __restrict) and the locals pDest, pDest_l, pDest_r,
// permute, samps1 and samps2. The samples of a stereo frame are read inside the two stores: read ahead of them, the
// register copies at 0x82B90108 and 0x82B90118 go.
// Both parts are converted 16 (mono) or 32 (stereo) frames at a time, then one by one. The destination is cleared
// ahead with dcbz only when it is 128-byte aligned. `this` is not used.
// -------------------------------------------------------------------------------------
void EaXmaDec::CopySamplesOut(f32 *__restrict pDst0, f32 *__restrict pDst1, void *__restrict pSrc, int offset,
                              int numChannels, int samples1, int samples2)
{
    int i;
    __dcbt(0, pSrc);
    __dcbt(0, pDst0);

    const int firstSample = offset >> 1;
    if (numChannels == 1)
    {
        int remaining1 = samples1;
        const s16 *pSource = static_cast<const s16 *>(pSrc) + firstSample;
        f32 *pDest = pDst0;
        for (i = 0; i < samples1; i += 64)
            __dcbt(i * 2, pSource);
        for (i = 0; i < samples2; i += 64)
            __dcbt(i * 2, pSrc);
        if ((reinterpret_cast<uintptr_t>(pDst0) & 127) == 0)
        {
            int total = samples1 + samples2;
            for (i = 0; total >= 32; total -= 32, ++i)
                __dcbz(i * 128, pDst0);
        }

        // The first part starts anywhere in the ring.
        while (remaining1 >= 16)
        {
            __dcbt(0, pDest);
            const __vector4 left0 = __lvlx(pSource, 0);
            const __vector4 right0 = __lvrx(pSource, 16);
            const __vector4 left1 = __lvlx(pSource, 16);
            const __vector4 right1 = __lvrx(pSource, 32);
            pSource += 16;
            __dcbt(0, pSource);
            __dcbt(128, pSource);
            const __vector4 packed0 = __vor(left0, right0);
            const __vector4 packed1 = __vor(left1, right1);
            const __vector4 converted0 = __vcfsx(__vupkhsh(packed0), 15);
            const __vector4 converted1 = __vcfsx(__vupklsh(packed0), 15);
            const __vector4 converted2 = __vcfsx(__vupkhsh(packed1), 15);
            const __vector4 converted3 = __vcfsx(__vupklsh(packed1), 15);
            __stvlx(converted0, pDest, 0);
            __stvrx(converted0, pDest, 16);
            __stvlx(converted1, pDest, 16);
            __stvrx(converted1, pDest, 32);
            __stvlx(converted2, pDest, 32);
            __stvrx(converted2, pDest, 48);
            __stvlx(converted3, pDest, 48);
            __stvrx(converted3, pDest, 64);
            pDest += 16;
            remaining1 -= 16;
        }
        while (remaining1)
        {
            const int samps1 = *pSource++;
            *pDest++ = static_cast<f32>(samps1) * KF_PCM16_SCALE;
            --remaining1;
        }

        // The second part starts at the ring base, which is aligned.
        pSource = static_cast<const s16 *>(pSrc);
        while (samples2 >= 16)
        {
            __dcbt(0, pDest);
            const __vector4 packed0 = __lvx(pSource, 0);
            const __vector4 packed1 = __lvx(pSource, 16);
            pSource += 16;
            const __vector4 converted0 = __vcfsx(__vupkhsh(packed0), 15);
            const __vector4 converted1 = __vcfsx(__vupklsh(packed0), 15);
            const __vector4 converted2 = __vcfsx(__vupkhsh(packed1), 15);
            const __vector4 converted3 = __vcfsx(__vupklsh(packed1), 15);
            __stvlx(converted0, pDest, 0);
            __stvrx(converted0, pDest, 16);
            __stvlx(converted1, pDest, 16);
            __stvrx(converted1, pDest, 32);
            __stvlx(converted2, pDest, 32);
            __stvrx(converted2, pDest, 48);
            __stvlx(converted3, pDest, 48);
            __stvrx(converted3, pDest, 64);
            pDest += 16;
            samples2 -= 16;
        }
        while (samples2)
        {
            const int samps1 = *pSource++;
            *pDest++ = static_cast<f32>(samps1) * KF_PCM16_SCALE;
            --samples2;
        }
    }
    else
    {
        const s16 *pSource = static_cast<const s16 *>(pSrc) + firstSample;
        f32 *pDest_l = pDst0;
        f32 *pDest_r = pDst1;
        int remaining1 = samples1;
        int remaining2 = samples2;
        for (i = 0; i < samples1; i += 32)
            __dcbt(i * 4, pSource);
        for (i = 0; i < samples2; i += 32)
            __dcbt(i * 4, pSrc);
        if ((reinterpret_cast<uintptr_t>(pDst0) & 127) == 0)
        {
            int total = samples1 + samples2;
            for (i = 0; total >= 16; total -= 16, ++i)
                __dcbz(i * 128, pDst0);
        }

        // The left samples of four frames in the first half, the right ones in the second.
        const __vector4 permute = XMVectorSetInt(0x00010405, 0x08090C0D, 0x02030607, 0x0A0B0E0F);
        while (remaining1 >= 32)
        {
            const __vector4 left0 = __lvlx(pSource, 0);
            const __vector4 right0 = __lvrx(pSource, 16);
            const __vector4 left1 = __lvlx(pSource, 16);
            const __vector4 right1 = __lvrx(pSource, 32);
            const __vector4 left2 = __lvlx(pSource, 32);
            const __vector4 right2 = __lvrx(pSource, 48);
            const __vector4 left3 = __lvlx(pSource, 48);
            const __vector4 right3 = __lvrx(pSource, 64);
            const __vector4 left4 = __lvlx(pSource, 64);
            const __vector4 right4 = __lvrx(pSource, 80);
            const __vector4 left5 = __lvlx(pSource, 80);
            const __vector4 right5 = __lvrx(pSource, 96);
            const __vector4 left6 = __lvlx(pSource, 96);
            const __vector4 right6 = __lvrx(pSource, 112);
            const __vector4 left7 = __lvlx(pSource, 112);
            const __vector4 right7 = __lvrx(pSource, 128);
            pSource += 64;
            __dcbt(0, pSource);
            __dcbt(128, pSource);
            const __vector4 packed0 = __vor(left0, right0);
            const __vector4 packed1 = __vor(left1, right1);
            const __vector4 packed2 = __vor(left2, right2);
            const __vector4 packed3 = __vor(left3, right3);
            const __vector4 packed4 = __vor(left4, right4);
            const __vector4 packed5 = __vor(left5, right5);
            const __vector4 packed6 = __vor(left6, right6);
            const __vector4 packed7 = __vor(left7, right7);
            const __vector4 split0 = __vperm(packed0, packed0, permute);
            const __vector4 split1 = __vperm(packed1, packed1, permute);
            const __vector4 split2 = __vperm(packed2, packed2, permute);
            const __vector4 split3 = __vperm(packed3, packed3, permute);
            const __vector4 split4 = __vperm(packed4, packed4, permute);
            const __vector4 split5 = __vperm(packed5, packed5, permute);
            const __vector4 split6 = __vperm(packed6, packed6, permute);
            const __vector4 split7 = __vperm(packed7, packed7, permute);
            const __vector4 outLeft0 = __vcfsx(__vupkhsh(split0), 15);
            const __vector4 outLeft1 = __vcfsx(__vupkhsh(split1), 15);
            const __vector4 outLeft2 = __vcfsx(__vupkhsh(split2), 15);
            const __vector4 outLeft3 = __vcfsx(__vupkhsh(split3), 15);
            const __vector4 outLeft4 = __vcfsx(__vupkhsh(split4), 15);
            const __vector4 outLeft5 = __vcfsx(__vupkhsh(split5), 15);
            const __vector4 outLeft6 = __vcfsx(__vupkhsh(split6), 15);
            const __vector4 outLeft7 = __vcfsx(__vupkhsh(split7), 15);
            const __vector4 outRight0 = __vcfsx(__vupklsh(split0), 15);
            const __vector4 outRight1 = __vcfsx(__vupklsh(split1), 15);
            const __vector4 outRight2 = __vcfsx(__vupklsh(split2), 15);
            const __vector4 outRight3 = __vcfsx(__vupklsh(split3), 15);
            const __vector4 outRight4 = __vcfsx(__vupklsh(split4), 15);
            const __vector4 outRight5 = __vcfsx(__vupklsh(split5), 15);
            const __vector4 outRight6 = __vcfsx(__vupklsh(split6), 15);
            const __vector4 outRight7 = __vcfsx(__vupklsh(split7), 15);
            __stvlx(outLeft0, pDest_l, 0);
            __stvrx(outLeft0, pDest_l, 16);
            __stvlx(outLeft1, pDest_l, 16);
            __stvrx(outLeft1, pDest_l, 32);
            __stvlx(outLeft2, pDest_l, 32);
            __stvrx(outLeft2, pDest_l, 48);
            __stvlx(outLeft3, pDest_l, 48);
            __stvrx(outLeft3, pDest_l, 64);
            __stvlx(outLeft4, pDest_l, 64);
            __stvrx(outLeft4, pDest_l, 80);
            __stvlx(outLeft5, pDest_l, 80);
            __stvrx(outLeft5, pDest_l, 96);
            __stvlx(outLeft6, pDest_l, 96);
            __stvrx(outLeft6, pDest_l, 112);
            __stvlx(outLeft7, pDest_l, 112);
            __stvrx(outLeft7, pDest_l, 128);
            __stvlx(outRight0, pDest_r, 0);
            __stvrx(outRight0, pDest_r, 16);
            __stvlx(outRight1, pDest_r, 16);
            __stvrx(outRight1, pDest_r, 32);
            __stvlx(outRight2, pDest_r, 32);
            __stvrx(outRight2, pDest_r, 48);
            __stvlx(outRight3, pDest_r, 48);
            __stvrx(outRight3, pDest_r, 64);
            __stvlx(outRight4, pDest_r, 64);
            __stvrx(outRight4, pDest_r, 80);
            __stvlx(outRight5, pDest_r, 80);
            __stvrx(outRight5, pDest_r, 96);
            __stvlx(outRight6, pDest_r, 96);
            __stvrx(outRight6, pDest_r, 112);
            __stvlx(outRight7, pDest_r, 112);
            __stvrx(outRight7, pDest_r, 128);
            pDest_l += 32;
            pDest_r += 32;
            remaining1 -= 32;
        }
        while (remaining1)
        {
            int samps1, samps2;
            *pDest_l++ = (samps1 = *pSource++) * KF_PCM16_SCALE;
            *pDest_r++ = (samps2 = *pSource++) * KF_PCM16_SCALE;
            --remaining1;
        }

        pSource = static_cast<const s16 *>(pSrc);
        while (remaining2 >= 32)
        {
            const __vector4 packed0 = __lvx(pSource, 0);
            const __vector4 packed1 = __lvx(pSource, 16);
            const __vector4 packed2 = __lvx(pSource, 32);
            const __vector4 packed3 = __lvx(pSource, 48);
            const __vector4 packed4 = __lvx(pSource, 64);
            const __vector4 packed5 = __lvx(pSource, 80);
            const __vector4 packed6 = __lvx(pSource, 96);
            const __vector4 packed7 = __lvx(pSource, 112);
            pSource += 64;
            const __vector4 split0 = __vperm(packed0, packed0, permute);
            const __vector4 split1 = __vperm(packed1, packed1, permute);
            const __vector4 split2 = __vperm(packed2, packed2, permute);
            const __vector4 split3 = __vperm(packed3, packed3, permute);
            const __vector4 split4 = __vperm(packed4, packed4, permute);
            const __vector4 split5 = __vperm(packed5, packed5, permute);
            const __vector4 split6 = __vperm(packed6, packed6, permute);
            const __vector4 split7 = __vperm(packed7, packed7, permute);
            const __vector4 outLeft0 = __vcfsx(__vupkhsh(split0), 15);
            const __vector4 outLeft1 = __vcfsx(__vupkhsh(split1), 15);
            const __vector4 outLeft2 = __vcfsx(__vupkhsh(split2), 15);
            const __vector4 outLeft3 = __vcfsx(__vupkhsh(split3), 15);
            const __vector4 outLeft4 = __vcfsx(__vupkhsh(split4), 15);
            const __vector4 outLeft5 = __vcfsx(__vupkhsh(split5), 15);
            const __vector4 outLeft6 = __vcfsx(__vupkhsh(split6), 15);
            const __vector4 outLeft7 = __vcfsx(__vupkhsh(split7), 15);
            const __vector4 outRight0 = __vcfsx(__vupklsh(split0), 15);
            const __vector4 outRight1 = __vcfsx(__vupklsh(split1), 15);
            const __vector4 outRight2 = __vcfsx(__vupklsh(split2), 15);
            const __vector4 outRight3 = __vcfsx(__vupklsh(split3), 15);
            const __vector4 outRight4 = __vcfsx(__vupklsh(split4), 15);
            const __vector4 outRight5 = __vcfsx(__vupklsh(split5), 15);
            const __vector4 outRight6 = __vcfsx(__vupklsh(split6), 15);
            const __vector4 outRight7 = __vcfsx(__vupklsh(split7), 15);
            __stvlx(outLeft0, pDest_l, 0);
            __stvrx(outLeft0, pDest_l, 16);
            __stvlx(outLeft1, pDest_l, 16);
            __stvrx(outLeft1, pDest_l, 32);
            __stvlx(outLeft2, pDest_l, 32);
            __stvrx(outLeft2, pDest_l, 48);
            __stvlx(outLeft3, pDest_l, 48);
            __stvrx(outLeft3, pDest_l, 64);
            __stvlx(outLeft4, pDest_l, 64);
            __stvrx(outLeft4, pDest_l, 80);
            __stvlx(outLeft5, pDest_l, 80);
            __stvrx(outLeft5, pDest_l, 96);
            __stvlx(outLeft6, pDest_l, 96);
            __stvrx(outLeft6, pDest_l, 112);
            __stvlx(outLeft7, pDest_l, 112);
            __stvrx(outLeft7, pDest_l, 128);
            __stvlx(outRight0, pDest_r, 0);
            __stvrx(outRight0, pDest_r, 16);
            __stvlx(outRight1, pDest_r, 16);
            __stvrx(outRight1, pDest_r, 32);
            __stvlx(outRight2, pDest_r, 32);
            __stvrx(outRight2, pDest_r, 48);
            __stvlx(outRight3, pDest_r, 48);
            __stvrx(outRight3, pDest_r, 64);
            __stvlx(outRight4, pDest_r, 64);
            __stvrx(outRight4, pDest_r, 80);
            __stvlx(outRight5, pDest_r, 80);
            __stvrx(outRight5, pDest_r, 96);
            __stvlx(outRight6, pDest_r, 96);
            __stvrx(outRight6, pDest_r, 112);
            __stvlx(outRight7, pDest_r, 112);
            __stvrx(outRight7, pDest_r, 128);
            pDest_l += 32;
            pDest_r += 32;
            remaining2 -= 32;
        }
        while (remaining2)
        {
            int samps1, samps2;
            *pDest_l++ = (samps1 = *pSource++) * KF_PCM16_SCALE;
            *pDest_r++ = (samps2 = *pSource++) * KF_PCM16_SCALE;
            --remaining2;
        }
    }
}

// -------------------------------------------------------------------------------------
// EnterRecoveryMode @0x82B96148
//
// The hardware has stalled (DecodeEvent's wedge probe or its stall timeout fired). Latch
// recovery mode -- DecodeEvent then zero-fills its output instead of decoding -- re-arm
// every hardware context with the current stream mode, drop all per-pair streaming state,
// step the request read cursor one slot past the decode cursor, and re-prime the input
// pump.
// -------------------------------------------------------------------------------------
void EaXmaDec::EnterRecoveryMode()
{
    mbRecoveryMode = true;
    Reset(muStreamMode);

    for (DecPair *pPair = mpPairs; pPair < mpPairs + muPairCount; ++pPair)
    {
        pPair->miInputBytesRemaining = 0;
        pPair->muRingReadOffset = 0;
        pPair->mbNextInputIsBuffer1 = false;
        pPair->muSamplesQueued = 0;
        pPair->mpInputCursor = 0;
    }

    mucRequestReadIndex = mucRequestDecodeIndex;
    AdvanceSlot(&mucRequestReadIndex);

    miPendingInputBytes = 0;
    Service();
}

// -------------------------------------------------------------------------------------
// DecodeEvent @0x82B96380
//
// The decode pump, and the codec's DecoderDesc decode callback (desc slot +0x0C). Produces
// up to iNumSamples planar f32 samples per channel into pOutput, one request-chunk at a
// time: pull the next request when the current one is exhausted, drain each pair's hardware
// output ring through CopySamplesOut, keep the hardware read offset re-synced to the
// software cursor, pump Service when a ring is short, and fall into recovery mode (zero
// fill) when the hardware wedges or stalls past suRecoveryTimeoutMs. Returns the sample
// count produced.
//
// iCounted (r29) and iRecoveryReason (r18) are initialised ONCE at function entry, not per
// chunk: r29 carries the last chunk's produced-sample count into the next iteration's
// `iProduced += iCounted` when a chunk copies nothing, and r18 latches the recovery reason
// across chunks. Both are function-scope here to match.
// -------------------------------------------------------------------------------------
s32 EaXmaDec::DecodeEvent(Decoder *pDecoder, DecoderBuffer *pOutput, s32 iNumSamples)
{
    EaXmaDec *pSelf = static_cast<EaXmaDec *>(pDecoder);
    s32 iProduced = 0;
    s32 iDecoded = 0;
    s32 iRecoveryReason = 0; // 1: no output within the time limit, 2: the hardware reported an error

    s32 iSamplesLeft = iNumSamples;

    if (iNumSamples == 0)
        return 0;

    do
    {
        if (pSelf->miSamplesRemaining == 0)
        {
            // Start the next request: skip up to its first sample inside the frame.
            DecoderRequest *pRequest = pSelf->GetRequestDesc(pSelf->mucRequestDecodeIndex);
            if (pRequest->miEndSample == 0)
                pRequest = 0;

            s32 iPrime = 0;
            if (!pRequest->mucContinue)
                iPrime = 384;
            s32 iSkip = pRequest->miStartSample - (pRequest->miStartSample + iPrime) / 512 * 512 + iPrime + pSelf->miOutputSampleBias;
            for (u32 i = 0; i < pSelf->muPairCount; ++i)
                pSelf->mpPairs[i].muSamplesQueued += iSkip;

            pSelf->miOutputSampleBias = 0;
            pSelf->miSamplesRemaining = pRequest->miEndSample - pRequest->miStartSample;
            pSelf->mpCurrentRequest = pRequest;
            pSelf->mbRecoveryMode = false;
        }

        const s32 iChunk = iSamplesLeft > pSelf->miSamplesRemaining ? pSelf->miSamplesRemaining : iSamplesLeft;
        u32 uPairIndex = 0;
        u32 uRetry = 0;

        if (!pSelf->mbRecoveryMode)
        {
            while (uPairIndex < pSelf->muPairCount || uRetry != 0)
            {
                DecPair *pPair = &pSelf->mpPairs[uPairIndex];

                // The decoded bytes waiting in the output ring.
                s32 iAvailableBytes = XMAGetOutputBufferWriteOffset(pPair->mpRecord->mpContext) << 8;
                iAvailableBytes -= pPair->muRingReadOffset;
                const s32 iHardwareReadOffset = XMAGetOutputBufferReadOffset(pPair->mpRecord->mpContext);
                if (iAvailableBytes <= 0 && !pSelf->mbFirstDecode)
                {
                    if (iAvailableBytes != 0 || !XMAIsOutputBufferValid(pPair->mpRecord->mpContext))
                        iAvailableBytes += KI_OUTPUT_RING_BYTES;
                }

                if (pPair->muSamplesQueued != 0 && iAvailableBytes != 0)
                {
                    u32 uSkipBytes = iAvailableBytes;
                    if (uSkipBytes > pPair->mucChannels * pPair->muSamplesQueued * 2)
                        uSkipBytes = pPair->mucChannels * pPair->muSamplesQueued * 2;

                    pPair->muRingReadOffset = uSkipBytes + pPair->muRingReadOffset;
                    if (pPair->muRingReadOffset >= KI_OUTPUT_RING_BYTES)
                        pPair->muRingReadOffset -= KI_OUTPUT_RING_BYTES;
                    iAvailableBytes -= uSkipBytes;
                    pPair->muSamplesQueued -= uSkipBytes / (pPair->mucChannels * 2);
                }

                if (iAvailableBytes >= pPair->mucChannels * iChunk * 2 && iChunk != 0)
                {
                    // Copy in two parts when the ring wraps.
                    uRetry = 0;
                    const s32 iFramesToWrap =
                        (KI_OUTPUT_RING_BYTES - pPair->muRingReadOffset) / static_cast<u32>(pPair->mucChannels * 2);
                    s32 iFramesSecond = 0;
                    s32 iFramesFirst = iChunk;
                    if (iChunk > iFramesToWrap)
                    {
                        iFramesSecond = iChunk - iFramesToWrap;
                        iFramesFirst = iFramesToWrap;
                    }

                    f32 *apDecodedSample[2];
                    for (u32 i = 0; i < pPair->mucChannels; ++i)
                        apDecodedSample[i] = pOutput->mpData + (uPairIndex * 2 + i) * pOutput->muStride;

                    pSelf->CopySamplesOut(apDecodedSample[0], apDecodedSample[1],
                                          pPair->mpRecord->mpOutputBuffer,
                                          pPair->muRingReadOffset, pPair->mucChannels, iFramesFirst, iFramesSecond);

                    if (iFramesSecond != 0)
                        pPair->muRingReadOffset = pPair->mucChannels * iFramesSecond * 2;
                    else
                        pPair->muRingReadOffset += pPair->mucChannels * iFramesFirst * 2;
                    iDecoded = iChunk;
                }
                else
                {
                    uRetry = 1;
                    pSelf->Service();
                }

                // Tell the hardware how much of the ring is free again.
                s32 iNewReadOffset;
                if (pPair->muRingReadOffset == KI_OUTPUT_RING_BYTES)
                {
                    iNewReadOffset = 0;
                    pPair->muRingReadOffset = 0;
                }
                else
                {
                    iNewReadOffset = pPair->muRingReadOffset / (pPair->mucChannels * 1024) * pPair->mucChannels * 4;
                }
                if (iHardwareReadOffset != iNewReadOffset)
                {
                    XMADisableContext(pPair->mpRecord->mpContext, 1);
                    XMASetOutputBufferReadOffset(pPair->mpRecord->mpContext, iNewReadOffset);
                    XMASetOutputBufferValid(pPair->mpRecord->mpContext);
                    XMAEnableContext(pPair->mpRecord->mpContext);
                }

                if (uRetry == 0)
                {
                    ++uPairIndex;
                }
                else
                {
                    // ARTIST subtracts the retry flag itself, not a start time (0x82B966F8).
                    const u32 uElapsedMs = GetTickCount() - uRetry;
                    XMAEnableContext(pPair->mpRecord->mpContext);

                    const XmaContext *pContext = pPair->mpRecord->mpContext;
                    const bool bError = !pContext || (pContext->mucStatus08 & 0x80) || (pContext->mucStatus0C & 0x80);
                    if (bError)
                        iRecoveryReason = 2;
                    else if (uElapsedMs >= suRecoveryTimeoutMs)
                        iRecoveryReason = 1;

                    if (iRecoveryReason != 0)
                    {
                        pSelf->EnterRecoveryMode();
                        break;
                    }
                }
            }
        }

        if (pSelf->mbRecoveryMode)
        {
            iDecoded = iChunk;
            for (u32 i = 0; i < pSelf->mucChannelCount; ++i)
                std::memset(pOutput->mpData + (pOutput->muStride * i + iProduced), 0, iChunk * sizeof(f32));
        }

        iProduced += iDecoded;
        iSamplesLeft -= iChunk;
        pSelf->miSamplesRemaining -= iChunk;
        if (pSelf->miSamplesRemaining == 0 && iChunk != 0)
        {
            // The request is done: the rest of its last frame is skipped by the next one.
            s32 iEndSample = pSelf->mpCurrentRequest->miEndSample;
            if (!pSelf->mpCurrentRequest->mucContinue)
                iEndSample += 384;
            if ((iEndSample & 511) != 0)
                pSelf->miOutputSampleBias = 512 - (iEndSample & 511);
            if (pSelf->mbRecoveryMode)
                pSelf->miOutputSampleBias = 0;
        }

        pSelf->Service();
    } while (iSamplesLeft != 0);

    return iProduced;
}

} // namespace core
} // namespace audio
} // namespace rw

// FOLDED FROM EaXmaDec_wG_04.cpp
// =====================================================================================
// rw::audio::core::EaXmaDec -- input-streaming bodies (part 4 of the TU).
//
//   Service   @0x82B95EB8   (this file)
//   StartPair @0x82B95A70   (this file)
//   Reset     @0x82B8F8D0   (this file)
//
// The pool side of the codec plus the leaf helpers live in EaXmaDec.cpp; the instance
// lifecycle lives in EaXmaDec_wG_02.cpp and the decode pump in EaXmaDec_wG_03.cpp. The
// class, its nested records and the shared pool statics are declared/defined there --
// see rw/audio/core/EaXmaDec.h.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// offset, width, branch and side-effect. No DecFIGS DWARF exists for this TU. The `_savegprlr_* /
// _restgprlr_*` calls in the pseudocode are the compiler's register save/restore helpers, not
// source-level calls, so they are dropped.
//
// THESE THREE BODIES TOGETHER ARE THE INPUT SIDE of the codec: Service tops up the two
// 2048-byte hardware input buffers of every stereo pair and, when all queued input has
// been handed over, pulls the next Decoder request and re-seeds every pair from it via
// StartPair; Reset (re)programs the XMA hardware contexts from the pool records.
//
// ENDIANNESS. Everything Service/StartPair read out of the request payload -- the leading
// slice-size word, the XMA packet headers and the seek-table entries -- is SERIALIZED
// big-endian resource data, so it is assembled byte-wise through ReadU32BE below (the
// console's plain `lwz` was already big-endian; StartPair's own asm spells the packet
// header out as four `lbz`/`stb` pairs). Nothing here reads decoded PCM.
//
// HOST-vs-CONSOLE SIZES. The pair table is indexed as mpPairs[i] and the hardware init
// record is zeroed with sizeof(): the console's 0x1C pair stride and 0x38 init-record
// size are 32-bit layout words that do not survive the x64 widening; they are kept only
// in the comments. Every constant that DOES survive is a stream/hardware format value
// (the 2048-byte XMA packet, the 512-sample XMA frame, the 0x3FE0-bit packet payload,
// the 4-byte serialized words), noted at each site.
// =====================================================================================

#include "rw/audio/core/EaXmaDec.h"

#include "rw/audio/core/Unpack0.h"  // Unpack0::UnpackUInt32 (packed seek-table varints)
#include "SDKs/XAudio/XmaHardware.h" // XmaContext / XmaContextInit + the XMA* HAL

#include <cstring> // memset (the console's stack-record zero fill)

namespace rw
{
namespace audio
{
namespace core
{

namespace
{

// -------------------------------------------------------------------------------------
// Read one 32-bit big-endian word out of a serialized XMA byte stream (request payload,
// packet header or seek table). On the X360 these were plain word loads (and, for the
// packet header, four byte loads reassembled in address order -- see StartPair's asm at
// 0x82B95AB4..0x82B95AD8); on the little-endian host the bytes must be combined
// explicitly. Same convention as the committed EaXmaDec::LeftShiftInBits.
// -------------------------------------------------------------------------------------
inline u32 ReadU32BE(const u8 *pBytes)
{
    return (static_cast<u32>(pBytes[0]) << 24) | (static_cast<u32>(pBytes[1]) << 16) |
           (static_cast<u32>(pBytes[2]) << 8) | static_cast<u32>(pBytes[3]);
}

} // namespace

// -------------------------------------------------------------------------------------
// Service @0x82B95EB8
// The codec's input pump (also the body behind the FeedEvent vtable slot).
//
// Each turn of the outer loop first makes a feed pass over every stereo pair: if BOTH of
// a pair's hardware input buffers still hold undecoded packets there is no room, so the
// context is merely (re-)enabled; otherwise the pair's remaining encoded bytes are handed
// over <=2048 bytes at a time, alternating between input buffer 0 and 1, until either the
// pair runs dry or the buffer that is next in line is still marked valid. A first-frame
// bit offset left behind by StartPair is programmed into the hardware with the feed that
// carries its packet.
//
// When the feed pass has drained everything that was queued (miPendingInputBytes == 0)
// the pump takes the next request off the Decoder ring, resets the hardware from the
// stream's mode bits on the very first request, and re-seeds every pair from the request
// payload via StartPair -- then loops back to feed the freshly queued bytes. It returns
// when input is still pending or the request ring is empty.
// -------------------------------------------------------------------------------------
void EaXmaDec::Service()
{
    for (;;)
    {
        // Keep both input buffers of every pair full.
        for (u32 i = 0; i < muPairCount; ++i)
        {
            DecPair *pPair = &mpPairs[i];
            if (XMAIsInputBuffer0Valid(pPair->mpRecord->mpContext) && XMAIsInputBuffer1Valid(pPair->mpRecord->mpContext))
            {
                XMAEnableContext(pPair->mpRecord->mpContext);
            }
            else
            {
                // The X360 audio PDB puts the call and its test on two lines (520 and 521), so the answer is a local; the loop
                // tests it before the byte count (ARTIST 0x82B95FD0). The name is ours.
                int bufferValid = 0;
                while (!bufferValid && pPair->miInputBytesRemaining != 0)
                {
                    if (!pPair->mbNextInputIsBuffer1)
                    {
                        bufferValid = XMAIsInputBuffer0Valid(pPair->mpRecord->mpContext);
                        if (!bufferValid)
                        {
                            u32 uChunk = pPair->miInputBytesRemaining;
                            if (uChunk >= 2048)
                                uChunk = 2048;

                            XMAmemcpy(pPair->mpRecord->mpInputBuffer0, pPair->mpInputCursor, uChunk);
                            XMADisableContext(pPair->mpRecord->mpContext, 1);
                            XMASetInputBuffer0Valid(pPair->mpRecord->mpContext);
                            if (pPair->miPendingBitOffset > 0)
                            {
                                XMASetInputBufferReadOffset(pPair->mpRecord->mpContext, pPair->miPendingBitOffset + 32);
                                pPair->miPendingBitOffset = 0;
                            }
                            XMAEnableContext(pPair->mpRecord->mpContext);

                            pPair->miInputBytesRemaining -= uChunk;
                            miPendingInputBytes -= uChunk;
                            pPair->mbNextInputIsBuffer1 = true;
                            pPair->mpInputCursor += uChunk;
                        }
                    }
                    else
                    {
                        bufferValid = XMAIsInputBuffer1Valid(pPair->mpRecord->mpContext);
                        if (!bufferValid)
                        {
                            u32 uChunk = pPair->miInputBytesRemaining;
                            if (uChunk >= 2048)
                                uChunk = 2048;

                            XMAmemcpy(pPair->mpRecord->mpInputBuffer1, pPair->mpInputCursor, uChunk);
                            XMADisableContext(pPair->mpRecord->mpContext, 1);
                            XMASetInputBuffer1Valid(pPair->mpRecord->mpContext);
                            if (pPair->miPendingBitOffset > 0)
                            {
                                XMASetInputBufferReadOffset(pPair->mpRecord->mpContext, pPair->miPendingBitOffset + 32);
                                pPair->miPendingBitOffset = 0;
                            }
                            XMAEnableContext(pPair->mpRecord->mpContext);

                            pPair->miInputBytesRemaining -= uChunk;
                            miPendingInputBytes -= uChunk;
                            pPair->mbNextInputIsBuffer1 = false;
                            pPair->mpInputCursor += uChunk;
                        }
                    }
                }
            }
        }

        if (miPendingInputBytes != 0)
            return;

        // Everything queued is fed: start the next request on every pair.
        DecoderRequest *pRequest = GetCurrentRequestDesc();
        if (!pRequest)
            return;

        const u8 *pData = static_cast<const u8 *>(pRequest->mpFedData);
        if (mbFirstDecode)
        {
            Reset(*reinterpret_cast<const u32 *>(pData) & 3);
            mbFirstDecode = false;
        }
        for (u32 i = 0; i < muPairCount; ++i)
        {
            pData += StartPair(&mpPairs[i], i, pRequest, pData);
            miPendingInputBytes += mpPairs[i].miInputBytesRemaining;
        }
    }
}

// -------------------------------------------------------------------------------------
// StartPair @0x82B95A70
// Position one stereo pair at a request's start sample inside that pair's slice of the
// encoded payload, and report the slice's byte size.
//
// The slice begins with a serialized word whose top 30 bits are its byte size; the packed
// XMA data follows. The start sample is converted to an XMA frame index (512 samples per
// frame; requests that do not carry the "continuation" flag are padded by 384 samples of
// decoder priming). If the request supplies a seek table, this pair's entry is a packed
// run of per-packet frame counts (Unpack0::UnpackUInt32 varints) which is walked whole
// 2048-byte packets at a time until the target frame lies inside the current packet; the
// remainder is then walked frame by frame with ParseToNextFrame.
//
// The result is written back as the pair's input cursor, its first-frame bit offset (to
// be programmed by Service with the feed that carries this packet) and the number of
// encoded bytes still to feed -- the slice size less whatever the seek/parse walk skipped.
// -------------------------------------------------------------------------------------
// The bit offset of the first frame in a packet, or -1 when the packet starts none.
inline s32 EaXmaDec::ParseFirstFrameOffset(const u8 *pXmaPacket)
{
    s32 iHeader;
    ENDIAN::PutUB(iHeader, *reinterpret_cast<const s32 *>(pXmaPacket));

    s32 iFrameOffset = (iHeader >> 11) & 0x7FFF;
    if (iFrameOffset >= 0x3FE0)
        iFrameOffset = -1;
    return iFrameOffset;
}

s32 EaXmaDec::StartPair(DecPair *pPair, u32 uPairIndex, const DecoderRequest *pRequest, const u8 *pPairData)
{
    // The slice starts with its size, whose low two bits select the decoder table.
    const s32 iSliceBytes = *reinterpret_cast<const u32 *>(pPairData) >> 2;
    s32 iTargetFrame = pRequest->miStartSample / 512;
    if (!pRequest->mucContinue)
        iTargetFrame = (pRequest->miStartSample + 384) / 512;

    // ARTIST keeps this address in a register of its own (82B95AAC, 82B95BB8); the name is ours.
    const u8 *pFirstPacket = pPairData + 4;
    const u8 *pXmaPacket = pFirstPacket;
    s32 iFrameOffset = ParseFirstFrameOffset(pXmaPacket);

    const u8 *pSeekTable = pRequest->mpSeekData;
    if (pSeekTable)
    {
        // The seek table lists the frame count of each packet.
        u8 *pFrameCounts = const_cast<u8 *>(pSeekTable) + reinterpret_cast<const u32 *>(pSeekTable)[uPairIndex];
        s32 iFrameBase = 0;
        for (;;)
        {
            u32 uFrames;
            pFrameCounts += Unpack0::UnpackUInt32(pFrameCounts, &uFrames);
            if (iTargetFrame < static_cast<s32>(uFrames) + iFrameBase)
                break;
            iFrameBase += uFrames;
            pXmaPacket += 2048;
        }
        iTargetFrame -= iFrameBase;
        iFrameOffset = ParseFirstFrameOffset(pXmaPacket);
    }

    for (s32 i = 0; i < iTargetFrame; ++i)
        ParseToNextFrame(&pXmaPacket, &iFrameOffset);

    pPair->mpInputCursor = pXmaPacket;
    pPair->miInputBytesRemaining = (pFirstPacket - pXmaPacket) + iSliceBytes - 4;
    pPair->miPendingBitOffset = iFrameOffset;
    return iSliceBytes;
}

// -------------------------------------------------------------------------------------
// Reset @0x82B8F8D0
// (Re)initialise every pair's XMA hardware context from its pool record: build the init
// record on the stack, stop the context, initialise it, arm the output ring and both
// encoded-input packet buffers, and start it again. The stream mode is remembered in
// muStreamMode so EnterRecoveryMode can replay this without the stream header.
//
// The console zeroes 0x38 stack bytes (seven doubleword stores) before filling the record
// in; on the host the record's pointer fields widen, so the fill is sizeof()-driven.
// -------------------------------------------------------------------------------------
void EaXmaDec::Reset(u32 uStreamMode)
{
    muStreamMode = uStreamMode;

    for (u32 i = 0; i < muPairCount; ++i)
    {
        XmaContextInit contextInit;
        std::memset(&contextInit, 0, sizeof(contextInit));
        contextInit.muStreamMode = uStreamMode;
        contextInit.muUnknown20 = 4;
        contextInit.muUnknown10 = 0x20;
        contextInit.muChannelsMinusOne = mpPairs[i].mucChannels - 1;
        contextInit.mpOutputBuffer = mpPairs[i].mpRecord->mpOutputBuffer;
        contextInit.muOutputBufferBlocks = 0x18;
        contextInit.mpOverlapBuffer = mpPairs[i].mpRecord->mpOverlapBuffer;
        contextInit.muInputBuffer0Packets = 1;
        contextInit.muInputBuffer1Packets = 1;
        contextInit.mpInputBuffer0 = mpPairs[i].mpRecord->mpInputBuffer0;
        contextInit.mpInputBuffer1 = mpPairs[i].mpRecord->mpInputBuffer1;

        XMADisableContext(mpPairs[i].mpRecord->mpContext, 1);
        XMAInitializeContext(mpPairs[i].mpRecord->mpContext, &contextInit);
        XMASetOutputBufferValid(mpPairs[i].mpRecord->mpContext);
        XMASetInputBuffer0(mpPairs[i].mpRecord->mpContext, mpPairs[i].mpRecord->mpInputBuffer0, 1);
        XMASetInputBuffer1(mpPairs[i].mpRecord->mpContext, mpPairs[i].mpRecord->mpInputBuffer1, 1);
        XMAEnableContext(mpPairs[i].mpRecord->mpContext);
    }
}

} // namespace core
} // namespace audio
} // namespace rw
