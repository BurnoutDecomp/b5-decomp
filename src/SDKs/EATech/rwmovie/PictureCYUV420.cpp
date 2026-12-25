#include "SDKs/EATech/rwmovie/PictureCYUV420.h"

// ARTIST 0x82AA0340. The raw allocation is freed, while the plane is aligned
// after the requested number of border rows. Both outputs are native pointers.
static s32 Plane_allocate(u8** plane, void** allocation, CRct* rect,
                   const CRct* source, s32 borderRows)
{
    *rect = *source;
    if (*allocation)
    {
        delete[] static_cast<u8*>(*allocation);
        *allocation = 0;
    }
    if (rect->IsEmpty())
        return -100;

    const s32 border = rect->Width() * borderRows;
    *allocation = new u8[rect->Height() * rect->Width() + 2 * (border + 16)];
    if (!*allocation) return -3;
    const uintptr_t aligned = (reinterpret_cast<uintptr_t>(*allocation) + border + 31u) & ~uintptr_t(31u);
    *plane = reinterpret_cast<u8*>(aligned);
    return *plane ? 0 : -3;
}

// ARTIST 0x82AA02B0: do not clear the trailing plane map or rectangle metadata.
void PictureCYUV420_Clean(PictureCYUV420* picture)
{
    if (!picture) return;
    if (picture->mpLumaAllocation)
    {
        delete[] static_cast<u8*>(picture->mpLumaAllocation);
        picture->mpLumaAllocation = 0;
    }
    if (picture->mpChromaUAllocation)
    {
        delete[] static_cast<u8*>(picture->mpChromaUAllocation);
        picture->mpChromaUAllocation = 0;
    }
    if (picture->mpChromaVAllocation)
    {
        delete[] static_cast<u8*>(picture->mpChromaVAllocation);
        picture->mpChromaVAllocation = 0;
    }
    picture->mpLuma = 0;
    picture->mpLumaAllocation = 0;
    picture->mpChromaU = 0;
    picture->mpChromaUAllocation = 0;
    picture->mpChromaV = 0;
    picture->mpChromaVAllocation = 0;
}

// ARTIST 0x82AA0420: r5 and r6 carry pointers to the luma and chroma rectangles.
void PictureCYUV420_init(PictureCYUV420* picture, s32* result, const CRct* lumaRect,
                         const CRct* chromaRect, s32 borderRows, s32 displayWidth, s32 displayHeight)
{
    picture->mpLuma = 0; picture->mpLumaAllocation = 0;
    picture->mpChromaU = 0; picture->mpChromaUAllocation = 0;
    picture->mpChromaV = 0; picture->mpChromaVAllocation = 0;
    picture->mrcRegion0 = *lumaRect;
    picture->mrcRegion1 = *chromaRect;

    picture->miLumaArea     = picture->mrcRegion0.Width() * picture->mrcRegion0.Height();
    picture->miChromaArea   = picture->mrcRegion1.Width() * picture->mrcRegion1.Height();
    picture->miLumaWidth    = picture->mrcRegion0.Width();
    picture->miLumaHeight   = picture->mrcRegion0.Height();
    picture->miChromaWidth  = picture->mrcRegion1.Width();
    picture->miChromaHeight = picture->mrcRegion1.Height();
    if (displayWidth)
    {
        picture->miDisplayWidth  = displayWidth;
        picture->miDisplayHeight = displayHeight;
    }
    else
    {
        picture->miDisplayWidth  = picture->miLumaWidth - 64;
        picture->miDisplayHeight = picture->miLumaHeight - 64;
    }

    *result = Plane_allocate(&picture->mpChromaU, &picture->mpChromaUAllocation,
                             &picture->mrcRegion3, chromaRect, borderRows >> 1);
    if (*result)
    {
        PictureCYUV420_Clean(picture);
        return;
    }
    if (picture->mpChromaU && picture->mpChromaUAllocation)
    {
        *result = Plane_allocate(&picture->mpChromaV, &picture->mpChromaVAllocation,
                                 &picture->mrcRegion4, chromaRect, borderRows >> 1);
        if (*result)
        {
            PictureCYUV420_Clean(picture);
            return;
        }
        if (picture->mpChromaV && picture->mpChromaVAllocation)
        {
            *result = Plane_allocate(&picture->mpLuma, &picture->mpLumaAllocation,
                                     &picture->mrcRegion2, lumaRect, borderRows);
            if (*result)
            {
                PictureCYUV420_Clean(picture);
                return;
            }
            if (picture->mpLuma && picture->mpLumaAllocation)
            {
                picture->mapPlanes[0] = picture->mpLuma;
                picture->mapPlanes[1] = picture->mpChromaU;
                picture->mapPlanes[2] = picture->mpChromaV;
                return;
            }
        }
    }

    *result = -3;
    PictureCYUV420_Clean(picture);
}
