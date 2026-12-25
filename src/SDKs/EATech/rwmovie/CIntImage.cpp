#include "SDKs/EATech/rwmovie/CIntImage.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CIntImage::CIntImage   @0x82AC1718
//   CIntImage::allocate    @0x82AC1620
//   CIntImage::clean       @0x82AC15D8
//   CIntImage::~CIntImage  @0x82AC1788
//
// See CIntImage.h for the layout note. The RTCMV/WMV codec's integer-sample image buffer.

// ARTIST 0x82AC1718 forwards the caller rectangle and flags to allocate.
CIntImage::CIntImage(s32* lpiResult, const CRct& lrRect, s32 iFlags)
    : mpAddress(0)
    , mpRawAllocation(0)
{
    *lpiResult = allocate(lrRect, iFlags);
}

// CIntImage::allocate @0x82AC1620 -- (re)allocate the pixel buffer for the current rect.
//
//   * Copies the caller's rectangle through CRct::operator= (r4).
//   * Frees any previously held buffer.
//   * A degenerate rect (left>=right or top>=bottom) allocates nothing and returns 0.
//   * Byte size = width*height + 64 slack; the buffer is over-allocated to 2x that size
//     (16-bit / two-byte samples) with a 32-bit overflow guard that forces an impossible
//     0xFFFFFFFF (-1) request. The raw pointer is kept in mpRawAllocation and mpAddress
//     holds the same block rounded up to a 64-byte boundary.
s32 CIntImage::allocate(const CRct& lrRect, s32 /*iFlags*/)
{
    mRect = lrRect;

    if (mpAddress)
    {
        delete[] mpAddress;
        mpAddress = 0;
    }

    if (mRect.IsEmpty())
        return 0;

    mpRawAllocation = new u16[mRect.Height() * mRect.Width() + 64];
    if (!mpRawAllocation)
        return -3;

    mpAddress = reinterpret_cast<u16*>((reinterpret_cast<u32>(mpRawAllocation) + 63) & ~63u);
    return mpAddress ? 0 : -3;
}

// CIntImage::clean @0x82AC15D8 -- free the raw pixel allocation (offset +0x14) if present.
// Note the asm frees the *raw* allocation (mpRawAllocation), not the 64-byte-aligned view.
void CIntImage::clean()
{
    if (mpRawAllocation)
    {
        delete[] mpRawAllocation;
        mpRawAllocation = 0;
    }
}

// CIntImage::~CIntImage @0x82AC1788 -- frees the raw allocation (offset +0x14); the body is
// byte-identical to clean(). Non-virtual (no vtable pointer is ever stored on this object).
CIntImage::~CIntImage()
{
    if (mpRawAllocation)
    {
        delete[] mpRawAllocation;
        mpRawAllocation = 0;
    }
}
