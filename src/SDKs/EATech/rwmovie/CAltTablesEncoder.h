// =====================================================================================
// CAltTablesEncoder -- the "alternate tables" variable-length-code encoder for the RTCMV/WMV
// video-object encoder (CWMVideoObjectEncoder). It owns eleven per-table CLocalHuffmanEncoder
// objects plus one flat symbol-record buffer. A frame is first measured (checkFrame), then
// every buffered record is emitted through the code table its selector field names
// (encodeFrame -> encodeSymbol); checkInRTCMV is the RTCMV per-record variant.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative. No reference
// source and no DecFIGS DWARF hints exist for this TU.
//
//   CAltTablesEncoder::CAltTablesEncoder   @0x82A7ECD0
//   CAltTablesEncoder::~CAltTablesEncoder  @0x82A7EDF8
//   CAltTablesEncoder::allocateSymbolArray @0x82A7E8E0
//   CAltTablesEncoder::clear               @0x82A7E970
//   CAltTablesEncoder::updateHistory       @0x82A7EA30
//   CAltTablesEncoder::checkInRTCMV        @0x82A7EAE8
//   CAltTablesEncoder::checkFrame          @0x82A7EB48
//   CAltTablesEncoder::encodeSymbol        @0x82A7EBD8
//   CAltTablesEncoder::encodeFrame         @0x82A7EC78
//
// Byte-addressed in the asm (this[N] == byte offset N*4); pointer members widen on this
// PC/x64 target, so the offsets below are documentary and access is by name.
//   +0x00 muReady          set to 1 once the tables are prepared (checkFrame / clear)
//   +0x04 miSymbolCapacity capacity (in records) of the symbol buffer
//   +0x08 miFrameFlag      signed word tested by updateHistory at 0x82A7EA5C
//   +0x0C miNumTables      always 11
//   +0x10 muFrameParam     checkFrame's frame argument
//   +0x14 muCounter14      zeroed by clear
//   +0x18 muCounter18      zeroed by clear
//   +0x28 mpaTables[11]    per-table CLocalHuffmanEncoder*
//   +0x54 mpSymbolBase     owned symbol-record buffer (4 * capacity bytes)
//   +0x58 mpSymbolCursor   walk cursor into the buffer
//   +0x5C muSymbolCount    record count = (cursor - base), set by checkFrame
// =====================================================================================
#pragma once

#include "types.hpp"

#include "SDKs/EATech/rwmovie/CLocalHuffmanEncoder.h"

// One buffered symbol. ARTIST writes the first byte alone (stb 0x82A7E558) and reads the other fields with
// rlwinm 14,26,31 (0x82A7EBF8) and rlwinm 31,15,31 (0x82A7E080).
struct CHuffmanSymbol
{
    u32 muSymbol    : 8;
    u32 muExtraBits : 6;    // number of bits in muExtra; the table index of a finished record
    u32 muExtra     : 17;
    u32 muLast      : 1;
};

// One motion vector handed to checkInMV and checkInRTCMV: srawi 16 and slwi 16 / srawi 20 (0x82A7E450, 0x82A7E46C),
// bits 0x8 and 0x4 (0x82A7E538, 0x82A7E42C).
struct CMotionSymbol
{
    s32 miX      : 16;
    s32 miY      : 12;
    u32 muRtc    : 1;
    u32 muEscape : 1;
    u32 muFlags  : 2;
};

class CAltTablesEncoder
{
public:
    // liCapacity = symbol-buffer capacity in records (a negative value skips the buffer
    // allocation); lpiError receives 1 on any allocation failure.
    CAltTablesEncoder(int liCapacity, int* lpiError);
    ~CAltTablesEncoder();

    // (re)size the symbol buffer to hold at least liCount records; *lpiError = 1 on failure.
    void allocateSymbolArray(int liCount, int* lpiError);

    // Reset for a new frame, clear every code buffer and select the packed tables.
    void clear(int liMode, int liSymbolCount);

    // Measure the frame: sum every table's checkFrame(), record the buffered symbol count,
    // rewind the cursor. Returns the total symbol count contributed by the tables.
    int  checkFrame(int liFrameParam, u32 luFrameFlag);

    // Emit one RTCMV symbol record through table liTableIndex; returns the record's leading
    // byte (advancing the cursor).
    int  checkInRTCMV(int liTableIndex, void* lpContext);

    // Emit every buffered symbol to lpStream; returns the symbol count.
    int  encodeFrame(void* lpStream);

    // Emit the record at the cursor to lpStream via the table its selector field selects;
    // returns the record's leading byte, then advances the cursor.
    int  encodeSymbol(void* lpStream);

    // Snapshot each table's current code into its history slot when the table is dirty.
    void updateHistory();

private:
    friend class CLocalHuffmanEncoder;

    static const int KI_NUM_TABLES = 11;

    u32                   muReady;            // +0x00
    s32                   miSymbolCapacity;   // +0x04
    s32                   miFrameFlag;        // +0x08
    s32                   miNumTables;        // +0x0C  (= 11)
    u32                   muFrameParam;       // +0x10
    u32                   muCounter14;        // +0x14
    u32                   muCounter18;        // +0x18
    u32                   muPad1C;            // +0x1C  (unobserved)
    u32                   muPad20;            // +0x20  (unobserved)
    s32                   miMvSearchBits;     // +0x24  motion-vector search range bits
    CLocalHuffmanEncoder* mpaTables[KI_NUM_TABLES];  // +0x28
    CHuffmanSymbol*       mpSymbolBase;       // +0x54
    CHuffmanSymbol*       mpSymbolCursor;     // +0x58
    u32                   muSymbolCount;      // +0x5C
};
