// =====================================================================================
// CLocalHuffmanEncoder -- per-table variable-length-code *encoder* for the RTCMV/WMV video
// path. CAltTablesEncoder owns an array of eleven of these (one per code table); each wraps
// a CLocalHuffman code table and adds the encoder-side scratch buffers.
//
// It derives from CLocalHuffman: the X360 asm destroys one by calling
// CLocalHuffman::~CLocalHuffman on it (0x82A7EE68) and CAltTablesEncoder::clear rebuilds
// its codes with CLocalHuffman::setCodes (0x82A7EA0C) -- both non-virtual base methods
// invoked on the derived pointer, which is what proves the inheritance. The X360 object is
// 0x4C (76) bytes.
//
// This header is reconstructed ONLY as far as its single consumer (class:CAltTablesEncoder,
// BURNOUT_X360_ARTIST.XEX) attests: the constructor / method BODIES and every un-observed
// member are separate, not-yet-reconstructed TUs and are left as declarations / documented
// padding. The X360 addresses members by byte offset (this[N] == byte offset N*4); on this
// PC/x64 target the pointer members widen, so the offsets noted below are documentary only
// and all access is by name.
// =====================================================================================
#pragma once

#include "types.hpp"

#include "SDKs/EATech/rwmovie/CLocalHuffman.h"

class CAltTablesEncoder;   // forward: the ctor takes an owning back-pointer (breaks the cycle)

class CLocalHuffmanEncoder : public CLocalHuffman
{
public:
    // ARTIST 0x82A7DDD0. Allocate the encoder-side code and count arrays.
    CLocalHuffmanEncoder(int liTableIndex, CAltTablesEncoder* lpParent, int* lpiError);

    // Expanded by CAltTablesEncoder's destructor (82A7EAxx); no copy of its own in ARTIST.
    ~CLocalHuffmanEncoder()
    {
        if (mpaiCodeData != 0)
        {
            delete[] mpaiCodeData;
            mpaiCodeData = 0;
        }
        if (mpaiCodeBuffer != 0)
        {
            delete[] mpaiCodeBuffer;
            mpaiCodeBuffer = 0;
        }
    }

    // --- methods invoked by CAltTablesEncoder (bodies in CLocalHuffmanEncoder.cpp) --------
    int  checkFrame();                     // measure this table's frame; pick the best code set
    int  checkInMV(void* lpContext);       // buffer one non-RTC motion-vector symbol record
    int  checkInRTCMV(void* lpContext);    // buffer one RTCMV motion-vector symbol record
    int  encodeSymbol(void* lpStream);     // emit the current symbol via the VLC table
    void WriteSymbol(void* lpStream);      // emit a literal/escape symbol record

    // --- data the X360 reaches into directly from CAltTablesEncoder (hence public) --------
    s32                        miNeedHeader;    // +0x24  set by checkFrame; encodeSymbol emits header then clears
    s32                        miCurrentCode;   // +0x28  selected code set; snapshotted into miHistoryCode
    s32                        miReferenceCode; // +0x2C  = miHistoryCode reference for this frame (0 when dirty)
    s32*                       mpaiCodeBuffer;  // +0x30  per-symbol occurrence counts; cleared in clear, freed in dtor
    u32                        muDirtyFlag;     // +0x34  symbols checked-in this frame; zeroed in clear
    s32*                       mpaiCodeData;    // +0x38  per-symbol code lengths; freed in dtor
    s32*                       mpaiCodes;       // +0x3C  per-symbol code words (generateHuffman_balanced output)
    s32                        miHistoryCode;   // +0x40  = miCurrentCode when the table is dirty
    s32                        miEmittedCode;   // +0x44  miCurrentCode as emitted by encodeHeader
    CAltTablesEncoder*          mpState;         // +0x48  owning CAltTablesEncoder

private:
    // Frame header written ahead of the first symbol; called only by encodeSymbol.
    void encodeHeader(void* lpStream);
};
