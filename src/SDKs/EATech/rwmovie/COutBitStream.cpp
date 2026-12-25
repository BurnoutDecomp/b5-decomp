// =====================================================================================
// COutBitStream.cpp -- MSB-first bit writer for the RTCMV/WMV video encode path.
//   COutBitStream::COutBitStream    @0x82A8BD38
//   COutBitStream::MassageData      @0x82A8BC60
//   COutBitStream::attach           @0x82A8BCF8
//   COutBitStream::flush            @0x82A8BF68
//   COutBitStream::reset            @0x82A8BD18
//   COutBitStream::putBits          @0x82A8BD78
//   COutBitStream::flushByteAlign   @0x82A8C078
// Reconstructed from BURNOUT_X360_ARTIST.XEX (asm authoritative). See COutBitStream.h
// for the byte-offset layout note.
// =====================================================================================

#include "SDKs/EATech/rwmovie/COutBitStream.h"

// (1 << n) - 1 for n = 0..32, in writable data (ARTIST 0x82F60618).
static u32 kauLowBits[33] =
{
    0x00000000, 0x00000001, 0x00000003, 0x00000007, 0x0000000F, 0x0000001F, 0x0000003F, 0x0000007F,
    0x000000FF, 0x000001FF, 0x000003FF, 0x000007FF, 0x00000FFF, 0x00001FFF, 0x00003FFF, 0x00007FFF,
    0x0000FFFF, 0x0001FFFF, 0x0003FFFF, 0x0007FFFF, 0x000FFFFF, 0x001FFFFF, 0x003FFFFF, 0x007FFFFF,
    0x00FFFFFF, 0x01FFFFFF, 0x03FFFFFF, 0x07FFFFFF, 0x0FFFFFFF, 0x1FFFFFFF, 0x3FFFFFFF, 0x7FFFFFFF,
    0xFFFFFFFF
};

// COutBitStream::COutBitStream @0x82A8BD38 -- construct the bit writer over a buffer.
// mpBufferStart/mpCursor point at the buffer start; the accumulator is empty (32 bits
// free), no bytes emitted, escaping per the caller flag, and the byte limit is the
// signed-max sentinel with overflow cleared.
COutBitStream::COutBitStream(u8* lpBuffer, u32 luSize, s32 liEscapeEnabled)
{
    muBufferSize    = luSize;
    mpBufferStart   = lpBuffer;
    mpCursor        = lpBuffer;
    miEscapeEnabled = liEscapeEnabled;
    muBitsFree      = 32;
    muBitBuffer     = 0;
    muByteCount     = 0;
    muMassageState  = 0;
    muOverflowed    = 0;
    muByteLimit     = 0x7FFFFFFF;
}

// COutBitStream::MassageData @0x82A8BC60 -- WMV start-code emulation-prevention filter.
// Writes lu8Byte through lpDst, then advances a run-length state machine over the count of
// consecutive leading 0x00 bytes. When the state reaches 2 (two prior zero bytes) and the
// incoming byte is one of {0x00,0x01,0x02,0x03}, it rewrites the just-written byte to the
// 0x03 escape byte and emits the original byte through lpExtra. Returns the number of
// bytes written: 1 normally, 2 when the escape byte was inserted.
u32 COutBitStream::MassageData(u8 lu8Byte, u8* lpDst, u8* lpExtra)
{
    u32 luBytesWritten = 1;
    *lpDst = lu8Byte;

    switch (muMassageState)
    {
    case 0:
        if (lu8Byte == 0)
            muMassageState = 1;
        break;

    case 1:
        muMassageState = (lu8Byte == 0) ? 2 : 0;
        break;

    case 2:
        if (lu8Byte == 0 || lu8Byte == 1 || lu8Byte == 2 || lu8Byte == 3)
        {
            *lpDst   = 3;
            *lpExtra = lu8Byte;
            luBytesWritten = 2;
        }
        muMassageState = (lu8Byte == 0);
        break;
    }
    return luBytesWritten;
}

// COutBitStream::attach @0x82A8BCF8 -- re-point the writer at a new buffer between coded
// units. Resets the buffer/cursor/size/escape fields and clears the massage state and
// overflow flag, but deliberately leaves muBitBuffer/muBitsFree/muByteCount as-is.
void COutBitStream::attach(u8* lpBuffer, u32 luSize, s32 liEscapeEnabled)
{
    muBufferSize    = luSize;
    mpBufferStart   = lpBuffer;
    mpCursor        = lpBuffer;
    miEscapeEnabled = liEscapeEnabled;
    muMassageState  = 0;
    muOverflowed    = 0;
}

// COutBitStream::flush @0x82A8BF68 -- flush buffered bits and byte-align.
// If the byte count has run past the limit the stream self-resets (empty accumulator,
// cursor rewound to the buffer start) and marks itself overflowed. When escaping is on a
// trailing 1-bit stop marker is emitted via putBits. Any partial accumulator bytes are
// then drained MSB-first -- through MassageData when escaping, otherwise raw -- and the
// accumulator is finally cleared to 32 free bits.
void COutBitStream::flush()
{
    if (muByteCount > muByteLimit)
    {
        reset();
        muOverflowed = 1;
    }

    if (miEscapeEnabled)
        putBits(1, 1);

    if (muBitsFree != 32)
    {
        for (s32 liBits = 32 - muBitsFree; liBits > 0; liBits -= 8)
        {
            if (miEscapeEnabled)
            {
                u8* lpStart = mpCursor;
                mpCursor += MassageData(static_cast<u8>(muBitBuffer >> 24), mpCursor, mpCursor + 1);
                muByteCount += mpCursor - lpStart;
            }
            else
            {
                *mpCursor = static_cast<u8>(muBitBuffer >> 24);
                ++mpCursor;
                ++muByteCount;
            }
            muBitBuffer <<= 8;
        }
    }

    muBitsFree  = 32;
    muBitBuffer = 0;
}

// COutBitStream::reset @0x82A8BD18 -- rewind the accumulator and cursor without disturbing
// the buffer pointer, size, escape flag, byte limit or overflow state. Cursor returns to the
// buffer start, the accumulator is emptied (32 bits free) and the byte count is cleared.
void COutBitStream::reset()
{
    muBitsFree  = 32;
    muBitBuffer = 0;
    mpCursor    = mpBufferStart;
    muByteCount = 0;
}

// COutBitStream::putBits @0x82A8BD78 -- append the low luNumBits of luValue to the stream,
// MSB-first. Bits accumulate in muBitBuffer until it fills; on a fill the four accumulator
// bytes are drained MSB-first (raw, or through MassageData when escaping) and the leftover
// low bits are reloaded into a fresh accumulator. Self-resets first if the byte count has
// run past the limit, exactly like flush().
void COutBitStream::putBits(s32 liValue, u32 luNumBits)
{
    if (muByteCount > muByteLimit)
    {
        reset();
        muOverflowed = 1;
    }

    const u32 luBitsFree = muBitsFree;
    if (luBitsFree > luNumBits)
    {
        muBitsFree   = luBitsFree - luNumBits;
        muBitBuffer ^= (liValue & kauLowBits[luNumBits]) << muBitsFree;
    }
    else
    {
        luNumBits -= luBitsFree;
        muBitBuffer = muBitBuffer ^ ((liValue >> luNumBits) & ~(-1 << luBitsFree));

        // ARTIST reads the full word back byte by byte (lbz 0xC..0xF, 0x82A8BE34..0x82A8BE9C).
        const u8* lpBytes = reinterpret_cast<const u8*>(&muBitBuffer);
        if (miEscapeEnabled)
        {
            u8* lpStart = mpCursor;
            mpCursor += MassageData(lpBytes[0], mpCursor, mpCursor + 1);
            mpCursor += MassageData(lpBytes[1], mpCursor, mpCursor + 1);
            mpCursor += MassageData(lpBytes[2], mpCursor, mpCursor + 1);
            mpCursor += MassageData(lpBytes[3], mpCursor, mpCursor + 1);
            muByteCount += mpCursor - lpStart;
        }
        else
        {
            *mpCursor = lpBytes[0];
            ++mpCursor;
            *mpCursor = lpBytes[1];
            ++mpCursor;
            *mpCursor = lpBytes[2];
            ++mpCursor;
            *mpCursor = lpBytes[3];
            ++mpCursor;
            muByteCount += 4;
        }

        if (luNumBits > 0)
        {
            muBitsFree  = 32 - luNumBits;
            muBitBuffer = (liValue & kauLowBits[luNumBits]) << muBitsFree;
        }
        else
        {
            muBitBuffer = 0;
            muBitsFree  = 32;
        }
    }
}

// COutBitStream::flushByteAlign @0x82A8C078 -- pad the current partial byte out to a byte
// boundary by writing zero bits. muBitsFree & 7 gives the number of pad bits needed; when
// non-zero they are appended via putBits, otherwise the stream is already aligned.
void COutBitStream::flushByteAlign()
{
    const s32 liBits = muBitsFree & 7;
    if (liBits)
        putBits(0, liBits);
}
