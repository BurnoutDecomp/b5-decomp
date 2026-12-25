#include "SDKs/EATech/rwmovie/CPictureFYUV420.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative.
//   CPictureFYUV420::CPictureFYUV420  @0x82A7DBF8
//   CPictureFYUV420::~CPictureFYUV420 @0x82A7DBF0
//   CPictureFYUV420::Clean            @0x82A7DB30
//   CPictureFYUV420::getPlane         @0x82A7DAF8
//
// See CPictureFYUV420.h for the layout note. Planar YUV 4:2:0 picture for the WMV encoder.
// Allocation goes through the library's operator new and delete (WmvMemory.h).

// CPictureFYUV420::CPictureFYUV420 @0x82A7DBF8 -- build the three YUV 4:2:0 planes.
//
// The luma extent (lrLumaRect) sizes the Y plane; the chroma extent (lrChromaRect) sizes the
// U and V planes. Each CIntImage constructor writes its own status through lpiResult. The planes are built U, then V, then Y (matching the asm's store order to
// +0x3C/+0x40/+0x38). Any allocation failure sets *lpiResult = -3; any plane whose extent
// constructor reported an error (*lpiResult != 0) aborts without overwriting that code. On
// either failure the partially built picture is torn down through Clean() -- which is why the
// plane pointers are zero-initialised before the first allocation (Clean walks all three).
CPictureFYUV420::CPictureFYUV420(s32* lpiResult, const CRct& lrLumaRect, const CRct& lrChromaRect)
    : mpPlaneY(0)
    , mpPlaneU(0)
    , mpPlaneV(0)
{
    mrcLuma   = lrLumaRect;
    mrcChroma = lrChromaRect;

    miLumaArea     = mrcLuma.Width() * mrcLuma.Height();
    miChromaArea   = mrcChroma.Width() * mrcChroma.Height();
    miLumaWidth    = mrcLuma.Width();
    miLumaHeight   = mrcLuma.Height();
    miChromaWidth  = mrcChroma.Width();
    miChromaHeight = mrcChroma.Height();

    mpPlaneU = new CIntImage(lpiResult, lrChromaRect, 0);
    if (!mpPlaneU)
    {
        *lpiResult = -3;
        Clean();
    }
    else if (*lpiResult)
    {
        Clean();
    }
    else
    {
        mpPlaneV = new CIntImage(lpiResult, lrChromaRect, 0);
        if (!mpPlaneV)
        {
            *lpiResult = -3;
            Clean();
        }
        else if (*lpiResult)
        {
            Clean();
        }
        else
        {
            mpPlaneY = new CIntImage(lpiResult, lrLumaRect, 0);
            if (!mpPlaneY)
            {
                *lpiResult = -3;
                Clean();
            }
            else if (*lpiResult)
            {
                Clean();
            }
        }
    }
}

// CPictureFYUV420::~CPictureFYUV420 @0x82A7DBF0 -- non-virtual; tail-calls Clean.
CPictureFYUV420::~CPictureFYUV420()
{
    Clean();
}

// CPictureFYUV420::Clean @0x82A7DB30 -- release every allocated plane.
//
// First clean()s all three planes (frees their pixel buffers), then destroys and frees each
// plane object, zeroing its pointer. The asm performs the two sweeps separately in exactly
// this order (the destructor's own buffer-free is therefore redundant with the preceding
// clean(), but both are reproduced faithfully).
void CPictureFYUV420::Clean()
{
    if (mpPlaneY) { mpPlaneY->clean(); }
    if (mpPlaneU) { mpPlaneU->clean(); }
    if (mpPlaneV) { mpPlaneV->clean(); }

    if (mpPlaneY)
    {
        delete mpPlaneY;
        mpPlaneY = 0;
    }
    if (mpPlaneU)
    {
        delete mpPlaneU;
        mpPlaneU = 0;
    }
    if (mpPlaneV)
    {
        delete mpPlaneV;
        mpPlaneV = 0;
    }
}

// CPictureFYUV420::getPlane @0x82A7DAF8 -- Y/U/V plane by index (0/1/2), else 0.
CIntImage* CPictureFYUV420::getPlane(s32 iPlane)
{
    if (iPlane == 0)
        return mpPlaneY;
    if (iPlane == 1)
        return mpPlaneU;
    if (iPlane == 2)
        return mpPlaneV;
    return 0;
}
