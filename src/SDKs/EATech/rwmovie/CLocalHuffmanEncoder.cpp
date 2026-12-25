// =====================================================================================
// CLocalHuffmanEncoder.cpp -- per-table variable-length-code *encoder* for the RTCMV/WMV
// video path. CAltTablesEncoder owns eleven of these; each measures a frame, buffers its
// motion-vector / literal symbol records, and finally emits them through the code table its
// selector names. Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC asm authoritative).
//
//   CLocalHuffmanEncoder::encodeHeader   @0x82A7DEE8
//   CLocalHuffmanEncoder::encodeSymbol   @0x82A7E030
//   CLocalHuffmanEncoder::WriteSymbol    @0x82A7E128
//   CLocalHuffmanEncoder::checkInMV      @0x82A7E410
//   CLocalHuffmanEncoder::checkInRTCMV   @0x82A7E580
//   CLocalHuffmanEncoder::checkFrame     @0x82A7E6D0
//
// Byte-addressed in the asm (this[N] == byte offset N*4); pointer members widen on this
// PC/x64 target, so the documented offsets are documentary and all access is by name. The
// symbol record, the owning-encoder dirty/config words and the walk cursor are reached
// through CLocalHuffmanEncoder::mpState, the owning CAltTablesEncoder.
// =====================================================================================

#include "SDKs/EATech/rwmovie/CLocalHuffmanEncoder.h"

#include <cstdlib>   // abs

#include "SDKs/EATech/rwmovie/CAltTablesEncoder.h"
#include "SDKs/EATech/rwmovie/COutBitStream.h"

// Foreign codec global (X360 dword_8322C3F0): 1 when the active table mode is "short" (<= 5),
// else 0. Owned/written by CAltTablesEncoder::clear; declared extern here (same symbol) so the
// encode path reads the same value. It biases the emitted code length by one extra bit.
extern int g_iAltTablesShortCodeFlag;

// Canonical code builder shared by the codec (ARTIST 0x82AC17D0, CLocalHuffman.cpp): code lengths in, code words out.
extern void generateHuffman_balanced(int* lpaiLengths, int liLengthStride, int liNumSymbols,
                                     int* lpaiCodesOut, int liCodeStride);

// The three tables are writable data (ARTIST 0x82F413BC, 0x82F413D4, 0x82F413E4).
static int kaiMvCodeBits[]   = { 0, 2, 3, 4, 5, 8 };
static int kaiRtcExtraBits[] = { 1, 2, 3, 3 };
static int kaiRtcPrefix[]    = { 1, 1, 1, 0 };

// ARTIST 0x82A7E1A0
static void EncodeMvComponent(int liComponent, int* lpiIndexOut, int* lpiCodeOut, int* lpiShiftOut)
{
    const int liMagnitude = abs(liComponent);
    const int liSign      = (liComponent >> 16) & 1;

    if (liMagnitude == 0)
    {
        *lpiCodeOut  = 0;
        *lpiIndexOut = 0;
    }
    else if (liMagnitude < 3)
    {
        *lpiCodeOut  = (2 * liMagnitude - 2) | liSign;
        *lpiIndexOut = 1;
    }
    else if (liMagnitude < 7)
    {
        *lpiCodeOut  = ((liMagnitude - 3) << 1) | liSign;
        *lpiIndexOut = 2;
    }
    else if (liMagnitude < 15)
    {
        *lpiCodeOut  = ((liMagnitude - 7) << 1) | liSign;
        *lpiIndexOut = 3;
    }
    else if (liMagnitude < 31)
    {
        *lpiCodeOut  = ((liMagnitude - 15) << 1) | liSign;
        *lpiIndexOut = 4;
    }
    else
    {
        *lpiCodeOut  = ((liMagnitude - 31) << 1) | liSign;
        *lpiIndexOut = 5;
    }
    *lpiShiftOut = kaiMvCodeBits[*lpiIndexOut];
}

// ARTIST 0x82A7E258
static void EncodeRtcmvComponent(int liComponent, int* lpiIndexOut, int* lpiCodeOut, int* lpiShiftOut, int liBits)
{
    const int liMagnitude = abs(liComponent);
    const int liSign      = (liComponent >> 16) & 1;
    int       liShift     = 0;
    int       liExtra     = 0;

    if (liMagnitude == 0)
    {
        *lpiCodeOut  = 0;
        *lpiIndexOut = 0;
    }
    else if (liMagnitude < 3)
    {
        *lpiCodeOut  = (2 * liMagnitude - 2) | liSign;
        *lpiIndexOut = 1;
        liShift      = 2;
    }
    else if (liMagnitude < 7)
    {
        const int liGroup = liMagnitude - 3;
        *lpiIndexOut = 2;
        liShift      = 1;
        liExtra      = kaiRtcExtraBits[liGroup];
        *lpiCodeOut  = (kaiRtcPrefix[liGroup] << 1) | liSign;
    }
    else if (liMagnitude < 15)
    {
        const int liGroup = (liMagnitude - 7) >> 1;
        *lpiIndexOut = 3;
        liShift      = 2;
        liExtra      = kaiRtcExtraBits[liGroup];
        *lpiCodeOut  = (kaiRtcPrefix[liGroup] << 2) | (((liMagnitude + 1) & 1) << 1) | liSign;
    }
    else if (liMagnitude < 31)
    {
        const int liGroup = (liMagnitude - 15) >> 2;
        *lpiIndexOut = 4;
        liShift      = 3;
        liExtra      = kaiRtcExtraBits[liGroup];
        *lpiCodeOut  = (kaiRtcPrefix[liGroup] << 3) | (((liMagnitude + 1) & 3) << 1) | liSign;
    }
    else
    {
        *lpiIndexOut = 5;
        if (liBits != 0)
        {
            const int liGroup = (liMagnitude - 31) >> 4;
            liShift      = 5;
            liExtra      = kaiRtcExtraBits[liGroup];
            *lpiCodeOut  = (kaiRtcPrefix[liGroup] << 5) | (((liMagnitude + 1) & 15) << 1) | liSign;
        }
        else
        {
            const int liGroup = (liMagnitude - 31) >> 5;
            liShift      = 6;
            liExtra      = kaiRtcExtraBits[liGroup];
            *lpiCodeOut  = (kaiRtcPrefix[liGroup] << 6) | (((liMagnitude + 1) & 31) << 1) | liSign;
        }
    }
    *lpiShiftOut = liShift + liExtra;
}

CGS_STATIC_ASSERT((sizeof(CLocalHuffmanEncoder) == 0x4C), "ARTIST encoder layout");

// ARTIST 0x82A7DDD0
CLocalHuffmanEncoder::CLocalHuffmanEncoder(int liTableIndex, CAltTablesEncoder* lpParent, int* lpiError)
    : CLocalHuffman(liTableIndex, lpiError)
{
    mpState = lpParent;
    miCurrentCode = 0;
    mpaiCodeBuffer = 0;
    mpaiCodeData = 0;
    miEmittedCode = -1;

    mpaiCodeData = new int[miNumSymbols];
    mpaiCodeBuffer = new int[2 * miNumSymbols];

    if (mpaiCodeData != 0 && mpaiCodeBuffer != 0)
    {
        miNeedHeader = 0;
        miHistoryCode = 0;
        muDirtyFlag = 0;
        mpaiCodes = mpaiCodeBuffer + miNumSymbols;
        return;
    }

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
    *lpiError = 1;
}

// -------------------------------------------------------------------------------------
// CLocalHuffmanEncoder::encodeHeader  @0x82A7DEE8
//
// Emit the per-table frame header ahead of the first symbol, then rebuild the code words for
// the selected code set. When the table has more than one candidate code set and the owning
// encoder is not "dirty", a one-bit "code-set changed" flag is written; if it did change (or
// the encoder is dirty) the selected code index follows in miSecondaryBits bits. Finally the
// selected candidate's packed code-length pairs are unpacked into mpaiCodeData (+1 per nibble)
// and handed to generateHuffman_balanced, whose result (r3) the caller discards.
// -------------------------------------------------------------------------------------
void CLocalHuffmanEncoder::encodeHeader(void* lpStream)
{
    COutBitStream* lpBitStream = static_cast<COutBitStream*>(lpStream);

    if (miSecondaryTableSize > 1)
    {
        if (mpState->miFrameFlag == 0 && miCurrentCode == miReferenceCode)
        {
            lpBitStream->putBits(0, 1);       // "unchanged": no code index follows
        }
        else
        {
            if (mpState->miFrameFlag == 0)
                lpBitStream->putBits(1, 1);   // "changed": the code index follows
            lpBitStream->putBits(miCurrentCode, miSecondaryBits);
        }
    }

    // Two symbols per packed byte, each nibble holding the code length minus one.
    int       liSym  = 0;
    const u8* lpPack = mpNextByte + ((miNumSymbols + 1) >> 1) * miCurrentCode;
    miEmittedCode = miCurrentCode;

    while (liSym < miNumSymbols - 1)
    {
        const int liPack = *lpPack++;
        mpaiCodeData[liSym++] = (liPack & 0xF) + 1;
        mpaiCodeData[liSym++] = (liPack >> 4) + 1;
    }
    if (liSym < miNumSymbols)
        mpaiCodeData[liSym] = (*lpPack & 0xF) + 1;

    generateHuffman_balanced(mpaiCodeData, 1, miNumSymbols, mpaiCodes, 1);
}

// -------------------------------------------------------------------------------------
// CLocalHuffmanEncoder::encodeSymbol  @0x82A7E030
//
// Emit the current buffered symbol through the VLC table (writing the header first the once).
// The record's leading byte is the symbol index; its bits 1..17 carry an extra literal field.
// miBits selects the packing: for < 4 the code word is shifted up by (mpaCodeLengths[sym] +
// short-code-flag + 1) and OR'd with the extra field; for > 4 the same without the +1; for
// exactly 4 the raw code word is emitted with no extra field.
// -------------------------------------------------------------------------------------
int CLocalHuffmanEncoder::encodeSymbol(void* lpStream)
{
    COutBitStream* lpBitStream = static_cast<COutBitStream*>(lpStream);

    if (miNeedHeader)
    {
        encodeHeader(lpStream);
        miNeedHeader = 0;
    }

    const CHuffmanSymbol* lpSymbol = mpState->mpSymbolCursor;
    const int             liSymbol = lpSymbol->muSymbol;
    const int             liExtra  = lpSymbol->muExtra;
    const int             liCode   = mpaiCodes[liSymbol];
    int                   liValue;
    int                   liNumBits;

    if (miBits < 4)
    {
        liNumBits = mpaiCodeData[liSymbol] + mpaCodeLengths[liSymbol] + g_iAltTablesShortCodeFlag + 1;
        liValue   = (liCode << (mpaCodeLengths[liSymbol] + g_iAltTablesShortCodeFlag + 1)) | liExtra;
    }
    else if (miBits == 4)
    {
        liNumBits = mpaiCodeData[liSymbol];
        liValue   = liCode;
    }
    else
    {
        liNumBits = mpaiCodeData[liSymbol] + mpaCodeLengths[liSymbol] + g_iAltTablesShortCodeFlag;
        liValue   = (liCode << (mpaCodeLengths[liSymbol] + g_iAltTablesShortCodeFlag)) | liExtra;
    }

    lpBitStream->putBits(liValue, liNumBits);
    return 0;
}

// -------------------------------------------------------------------------------------
// CLocalHuffmanEncoder::WriteSymbol  @0x82A7E128
//
// Emit a literal/escape symbol record. Unless miBits == 10 (which emits nothing), the record's
// code word / length pair is written; when miBits == 8 the record's bits 1..17 are additionally
// emitted in mpaCodeLengths[sym] bits.
// -------------------------------------------------------------------------------------
void CLocalHuffmanEncoder::WriteSymbol(void* lpStream)
{
    COutBitStream* lpBitStream = static_cast<COutBitStream*>(lpStream);

    const CHuffmanSymbol* lpSymbol = mpState->mpSymbolCursor;
    const int             liSymbol = lpSymbol->muSymbol;

    if (miBits != 10)
    {
        lpBitStream->putBits(mpaiCodes[liSymbol], mpaiCodeData[liSymbol]);
        if (miBits == 8)
            lpBitStream->putBits(lpSymbol->muExtra, mpaCodeLengths[liSymbol]);
    }
}

// -------------------------------------------------------------------------------------
// CLocalHuffmanEncoder::checkInMV  @0x82A7E410
//
// Buffer one non-RTC motion-vector symbol record. If the context marks an escape (bit 2) the
// symbol is 36; if either MV component is out of the +/-((128>>searchBits)+30) range it is 35;
// otherwise the two components are VLC-coded and packed into the record (index/code/shift). For
// miBits == 8 the symbol index is biased (+37 when bit 3 is set) and decremented. The record's
// leading byte is finally set to the symbol index, that symbol's occurrence count is bumped,
// and the table's checked-in count advances.
// -------------------------------------------------------------------------------------
int CLocalHuffmanEncoder::checkInMV(void* lpContext)
{
    const CMotionSymbol* lpMotion = static_cast<const CMotionSymbol*>(lpContext);
    CHuffmanSymbol*      lpSymbol = mpState->mpSymbolCursor;
    int                  liSymbol;

    if (lpMotion->muEscape)
    {
        liSymbol = 36;
        lpSymbol->muExtra = 0;
    }
    else
    {
        const int liRange = (128 >> mpState->miMvSearchBits) + 30;

        if (lpMotion->miX > liRange || lpMotion->miX < -liRange || lpMotion->miY > liRange || lpMotion->miY < -liRange)
        {
            liSymbol = 35;
            lpSymbol->muExtra = 0;
        }
        else
        {
            int liIndexX, liCodeX, liShiftX;
            int liIndexY, liCodeY, liShiftY;
            EncodeMvComponent(lpMotion->miX, &liIndexX, &liCodeX, &liShiftX);
            EncodeMvComponent(lpMotion->miY, &liIndexY, &liCodeY, &liShiftY);

            liSymbol = 6 * liIndexY + liIndexX;
            if (mpState->miMvSearchBits)
                liShiftY -= (liIndexY == 5);

            lpSymbol->muExtraBits = liShiftY + liShiftX;
            liCodeX = (liCodeX << liShiftY) | liCodeY;   // merged first, then placed (0x82A7E4FC, 0x82A7E640)
            lpSymbol->muExtra     = liCodeX;
        }
    }

    if (miBits == 8)
    {
        if (lpMotion->muRtc)
            liSymbol += 37;
        --liSymbol;
    }

    lpSymbol->muSymbol = liSymbol;
    ++mpaiCodeBuffer[liSymbol];
    ++muDirtyFlag;
    return 0;
}

// -------------------------------------------------------------------------------------
// CLocalHuffmanEncoder::checkInRTCMV  @0x82A7E580
//
// Buffer one RTCMV motion-vector symbol record. Escape (bit 2) -> symbol 37; out-of-range
// (valid is -range <= comp < range) -> symbol 36; otherwise both components are VLC-coded with
// the search-range bit count and packed. Bit 3 biases the symbol by +38. The record's leading
// byte is set to (symbol - 1), that symbol's occurrence count is bumped, and the checked-in
// count advances.
// -------------------------------------------------------------------------------------
int CLocalHuffmanEncoder::checkInRTCMV(void* lpContext)
{
    const CMotionSymbol* lpMotion = static_cast<const CMotionSymbol*>(lpContext);
    CHuffmanSymbol*      lpSymbol = mpState->mpSymbolCursor;
    int                  liSymbol;

    if (lpMotion->muEscape)
    {
        liSymbol = 37;
        lpSymbol->muExtra = 0;
    }
    else
    {
        const int liBits  = mpState->miMvSearchBits;
        const int liRange = (128 >> liBits) + 30;

        if (lpMotion->miX >= liRange || lpMotion->miX < -liRange || lpMotion->miY >= liRange || lpMotion->miY < -liRange)
        {
            liSymbol = 36;
            lpSymbol->muExtra = 0;
        }
        else
        {
            int liIndexX, liCodeX, liShiftX;
            int liIndexY, liCodeY, liShiftY;
            EncodeRtcmvComponent(lpMotion->miX, &liIndexX, &liCodeX, &liShiftX, liBits);
            EncodeRtcmvComponent(lpMotion->miY, &liIndexY, &liCodeY, &liShiftY, liBits);

            lpSymbol->muExtraBits = liShiftY + liShiftX;
            liCodeX = (liCodeX << liShiftY) | liCodeY;   // merged first, then placed (0x82A7E4FC, 0x82A7E640)
            lpSymbol->muExtra     = liCodeX;
            liSymbol = 6 * liIndexY + liIndexX;
        }
    }

    if (lpMotion->muRtc)
        liSymbol += 38;

    lpSymbol->muSymbol = liSymbol - 1;
    ++mpaiCodeBuffer[liSymbol - 1];
    ++muDirtyFlag;
    return 0;
}

// -------------------------------------------------------------------------------------
// CLocalHuffmanEncoder::checkFrame  @0x82A7E6D0
//
// Measure the frame this table contributed to and pick the cheapest code set. Nothing was
// checked in (muDirtyFlag == 0) -> cost 0. Otherwise every candidate code set is priced by
// summing, over all symbols, (codeLength + packedExtra + inc) * occurrenceCount, using each
// candidate's slice of the packed length table. The reference (history) candidate is always
// fully priced. The cheapest candidate becomes miCurrentCode, unless the reference beats it by
// the miSecondaryBits (default 4) margin, in which case the reference code is kept. For the
// 8-bit table with the MV flag set, mpaCodeLengths advances one symbol block. Returns the best
// cost.
// -------------------------------------------------------------------------------------
int CLocalHuffmanEncoder::checkFrame()
{
    miReferenceCode = miHistoryCode;
    if (mpState->miFrameFlag)
    {
        miCurrentCode   = 0;
        miReferenceCode = 0;
    }

    if (muDirtyFlag == 0)
        return 0;

    miNeedHeader = 1;

    int       liReferenceCost = 0;
    const int liBaseBits      = (miBits > 4) ? 1 : 2;
    int       liBestCost      = 0x7FFFFFFF;

    for (int liCandidate = 0; liCandidate < miSecondaryTableSize; ++liCandidate)
    {
        int liExtraBits = liBaseBits;
        if (miBits == 8 && (liCandidate == 35 || liCandidate == 36 || liCandidate == 72))
            liExtraBits = 1;

        const u8* lpPack   = mpNextByte + liCandidate * ((miNumSymbols + 1) >> 1);
        int       liCost   = 0;
        int       liSymbol = 0;
        while ((liCost < liBestCost || liCandidate == miReferenceCode) && liSymbol < miNumSymbols - 1)
        {
            const int liPack = lpPack[liSymbol >> 1];
            liCost += (mpaCodeLengths[liSymbol] + (liPack & 0xF) + liExtraBits) * mpaiCodeBuffer[liSymbol];
            ++liSymbol;
            liCost += (mpaCodeLengths[liSymbol] + (liPack >> 4) + liExtraBits) * mpaiCodeBuffer[liSymbol];
            ++liSymbol;
        }

        if (liCost < liBestCost || liCandidate == miReferenceCode)
        {
            if (liSymbol < miNumSymbols)
            {
                liCost += ((lpPack[liSymbol >> 1] & 0xF) + mpaCodeLengths[liSymbol] + liExtraBits) * mpaiCodeBuffer[liSymbol];
                ++liSymbol;
            }
            if (liCandidate == miReferenceCode)
                liReferenceCost = liCost;
        }

        if (liSymbol >= miNumSymbols && liCost < liBestCost)
        {
            liBestCost    = liCost;
            miCurrentCode = liCandidate;
        }
    }

    // Keep the previous table unless the best one saves more than its own index costs.
    if (liReferenceCost - (miSecondaryBits ? miSecondaryBits : 4) - liBestCost <= 0)
        miCurrentCode = miReferenceCode;

    if (miBits == 8 && mpState->miMvSearchBits)
        mpaCodeLengths += miNumSymbols;

    return liBestCost;
}
