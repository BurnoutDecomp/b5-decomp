// =====================================================================================
// CAltTablesEncoder.cpp -- alternate variable-length-code table encoder for the RTCMV/WMV
// video path. Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC asm authoritative).
//
//   CAltTablesEncoder::CAltTablesEncoder   @0x82A7ECD0
//   CAltTablesEncoder::allocateSymbolArray @0x82A7E8E0
//   CAltTablesEncoder::clear               @0x82A7E970
//   CAltTablesEncoder::updateHistory       @0x82A7EA30
//   CAltTablesEncoder::checkInRTCMV        @0x82A7EAE8
//   CAltTablesEncoder::checkFrame          @0x82A7EB48
//   CAltTablesEncoder::encodeSymbol        @0x82A7EBD8
//   CAltTablesEncoder::encodeFrame         @0x82A7EC78
//   CAltTablesEncoder::~CAltTablesEncoder  @0x82A7EDF8
//
// XMemAlloc / XMemFree and KU_HUFFMAN_XMEM_ATTRIBUTES (0x248C8000) come from CLocalHuffman.h
// (via the encoder header) -- the raw XDK heap API, called with no `this`, the same
// convention every sibling rwmovie TU uses. On the X360 the object sizes are literals
// (0x4C per table); here they are sizeof() so the layout widens correctly on PC/x64.
// =====================================================================================

#include "SDKs/EATech/rwmovie/CAltTablesEncoder.h"

#include <cstring>   // memset

#include "SDKs/EATech/rwmovie/CLocalHuffmanEncoder.h"
#include "SDKs/EATech/rwmovie/WmvMemory.h"

// ARTIST dword_8322C3F0 biases the emitted short-code lengths.
int g_iAltTablesShortCodeFlag = 0;

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::CAltTablesEncoder  @0x82A7ECD0
//
// Zero the eleven table slots, then -- when liCapacity >= 0 -- allocate the flat
// 4*capacity-byte symbol buffer (bailing with *lpiError = 1 on failure). Finally, unless an
// error is already flagged, allocate + construct one CLocalHuffmanEncoder per table slot,
// stopping the moment a sub-construction flags *lpiError.
// -------------------------------------------------------------------------------------
CAltTablesEncoder::CAltTablesEncoder(int liCapacity, int* lpiError)
{
    miNumTables = KI_NUM_TABLES;
    miFrameFlag = 0;
    for (int liTable = 0; liTable < miNumTables; ++liTable)
        mpaTables[liTable] = 0;
    mpSymbolBase     = 0;
    miSymbolCapacity = 0;

    if (liCapacity >= 0)
    {
        miSymbolCapacity = liCapacity;
        mpSymbolCursor   = 0;
        mpSymbolBase     = new CHuffmanSymbol[liCapacity];
        mpSymbolCursor   = mpSymbolBase;
        if (mpSymbolBase == 0)
        {
            *lpiError = 1;
            return;
        }
    }

    if (*lpiError == 0)
    {
        for (int liTable = 0; liTable < miNumTables; ++liTable)
        {
            mpaTables[liTable] = new CLocalHuffmanEncoder(liTable, this, lpiError);
            if (*lpiError != 0)
                break;
        }
    }
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::allocateSymbolArray  @0x82A7E8E0
//
// Grow the symbol buffer to hold luCount records when the request exceeds the current
// capacity: free any existing buffer, record the new capacity, and allocate 4*luCount bytes
// (same overflow guard as the ctor). *lpiError = 1 on failure. A request within the current
// capacity is a no-op. (The X360 leaves the allocation pointer in the return register; no
// caller consumes it, so this is void.)
// -------------------------------------------------------------------------------------
void CAltTablesEncoder::allocateSymbolArray(int liCount, int* lpiError)
{
    if (liCount < miSymbolCapacity)
        return;

    if (mpSymbolBase != 0)
    {
        delete[] mpSymbolBase;
        mpSymbolBase = 0;
    }

    miSymbolCapacity = liCount;
    mpSymbolCursor   = 0;
    mpSymbolBase     = new CHuffmanSymbol[liCount];
    mpSymbolCursor   = mpSymbolBase;
    if (mpSymbolBase == 0)
        *lpiError = 1;
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::clear  @0x82A7E970
//
// Prepare for a fresh frame at table mode liMode: publish the short-code global, (re)size the
// buffer to liSymbolCount records, rewind the cursor, reset the two counters and the ready
// flag, then for every table clear its code buffer and select its packed code set.
// -------------------------------------------------------------------------------------
void CAltTablesEncoder::clear(int liMode, int liSymbolCount)
{
    g_iAltTablesShortCodeFlag = (liMode <= 5) ? 1 : 0;

    if (liSymbolCount > 0)
    {
        int liError = 0;
        allocateSymbolArray(liSymbolCount, &liError);
    }

    mpSymbolCursor = mpSymbolBase;
    muCounter18    = 0;
    muCounter14    = 0;
    muReady        = 1;

    for (int liTable = 0; liTable < miNumTables; ++liTable)
    {
        CLocalHuffmanEncoder* lpEnc = mpaTables[liTable];

        u32 luByteSize = 4u * lpEnc->GetNumSymbols();
        lpEnc->muDirtyFlag = 0;
        memset(lpEnc->mpaiCodeBuffer, 0, luByteSize);
        lpEnc->setCodes(liMode);
    }
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::updateHistory  @0x82A7EA30
//
// For every table, snapshot its current code into its history slot when the table is dirty
// -- either its own dirty flag is set, or the object it references (mpState) is dirty at
// +0x08. The mpState dereference is guarded by short-circuit exactly as the asm branches.
// -------------------------------------------------------------------------------------
void CAltTablesEncoder::updateHistory()
{
    for (int liTable = 0; liTable < miNumTables; ++liTable)
    {
        CLocalHuffmanEncoder* lpEnc = mpaTables[liTable];
        if (lpEnc->muDirtyFlag != 0 || lpEnc->mpState->miFrameFlag != 0)
            lpEnc->miHistoryCode = lpEnc->miCurrentCode;
    }
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::checkInRTCMV  @0x82A7EAE8
//
// Clear the record at the cursor, emit one RTCMV symbol through table liTableIndex, then read
// back the record's leading byte and advance the cursor. On the big-endian console the leading
// (low-address) byte is the packed word's most-significant byte, i.e. bits 24..31 here.
// -------------------------------------------------------------------------------------
int CAltTablesEncoder::checkInRTCMV(int liTableIndex, void* lpContext)
{
    *reinterpret_cast<u32*>(mpSymbolCursor) = 0;
    mpaTables[liTableIndex]->checkInRTCMV(lpContext);

    int liResult = mpSymbolCursor->muSymbol;
    ++mpSymbolCursor;
    return liResult;
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::checkFrame  @0x82A7EB48
//
// Measure a frame: set the frame flag from luFrameFlag, sum every table's checkFrame(), then
// record the frame parameter, mark ready, rewind the cursor to the buffer base, and store the
// buffered record count = (cursor - base). Returns the summed table symbol count.
// -------------------------------------------------------------------------------------
int CAltTablesEncoder::checkFrame(int liFrameParam, u32 luFrameFlag)
{
    miFrameFlag = luFrameFlag != 0;

    int liTotal = 0;
    for (int liTable = 0; liTable < miNumTables; ++liTable)
        liTotal += mpaTables[liTable]->checkFrame();

    CHuffmanSymbol* lpBase   = mpSymbolBase;
    CHuffmanSymbol* lpCursor = mpSymbolCursor;

    muFrameParam   = static_cast<u32>(liFrameParam);
    muReady        = 1;
    mpSymbolCursor = lpBase;
    muSymbolCount  = static_cast<u32>(lpCursor - lpBase);
    return liTotal;
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::encodeSymbol  @0x82A7EBD8
//
// Emit the record at the cursor. Its selector field (bits 18..23 of the packed word) picks the
// code table: selectors 8 and 10 are literal/escape records emitted via WriteSymbol; every
// other selector is a VLC record emitted via CLocalHuffmanEncoder::encodeSymbol. The returned
// byte is the record's leading (MS) byte, except for selectors < 4 which return 1. The cursor
// is advanced one record afterwards.
// -------------------------------------------------------------------------------------
int CAltTablesEncoder::encodeSymbol(void* lpStream)
{
    int liResult;
    int liTable = mpSymbolCursor->muExtraBits;

    if (liTable != 8 && liTable != 10)
    {
        if (liTable >= 4)
        {
            liResult = mpSymbolCursor->muSymbol;
            mpaTables[liTable]->encodeSymbol(lpStream);
        }
        else
        {
            liResult = 1;
            mpaTables[liTable]->encodeSymbol(lpStream);
        }
    }
    else
    {
        mpaTables[liTable]->WriteSymbol(lpStream);
        liResult = mpSymbolCursor->muSymbol;
    }

    ++mpSymbolCursor;
    return liResult;
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::encodeFrame  @0x82A7EC78
//
// Rewind the cursor to the buffer base and emit every buffered symbol to lpStream. Returns the
// symbol count.
// -------------------------------------------------------------------------------------
int CAltTablesEncoder::encodeFrame(void* lpStream)
{
    mpSymbolCursor = mpSymbolBase;

    for (int liSymbol = 0; liSymbol < static_cast<int>(muSymbolCount); ++liSymbol)
        encodeSymbol(lpStream);

    return static_cast<int>(muSymbolCount);
}

// -------------------------------------------------------------------------------------
// CAltTablesEncoder::~CAltTablesEncoder  @0x82A7EDF8
//
// For every constructed table: free its two encoder-side scratch buffers, run the base
// CLocalHuffman destructor (which frees the code table), free the encoder object itself, and
// null the slot. Finally free the symbol buffer. The base destructor is invoked explicitly --
// matching the asm, which open-codes the per-table teardown rather than a derived dtor.
// -------------------------------------------------------------------------------------
CAltTablesEncoder::~CAltTablesEncoder()
{
    for (int liTable = 0; liTable < miNumTables; ++liTable)
    {
        if (mpaTables[liTable] != 0)
        {
            delete mpaTables[liTable];
            mpaTables[liTable] = 0;
        }
    }

    if (mpSymbolBase != 0)
    {
        delete[] mpSymbolBase;
        mpSymbolBase = 0;
    }
}
