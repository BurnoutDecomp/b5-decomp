// =====================================================================================
// CWMVideoPerceptionModel -- perceptual analysis model for the WMV video-object encoder.
// See CWMVideoPerceptionModel.h for the layout map.
//
// CVideoAnalyst and CVideoFrameAnalyst are compiled here too: ARTIST interleaves the three classes in 0x82A47238..0x82A49A40,
// and CVideoFrameAnalyst's vector deleting destructor (0x82A490C8) expands ~CVideoFrameAnalyst, whose own copy is 0x82A487E8.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative. No
// reference source and no debug-info declaration exists for this TU.
//
// The frame analysts hold their analysis buffers as 32-bit pointer values (see
// CVideoFrameAnalyst.h): mpTextureMap is the per-8x8 texture map (bytes), mpBlockActivity the
// per-8x8 activity map (u32), mpBlockAverages the per-MB block averages (bytes). Each MB owns a
// 2x2 group of 8x8 samples: row stride 2 * muWidthInBlocks, two samples per MB column.
// =====================================================================================
#include "types.hpp"
#include <cstdlib>
#include <cstring>

#include "types.hpp"

#include "CWMVideoPerceptionModel.h"
#include "CVideoAnalyst.h"
#include "CVideoFrameAnalyst.h"
#include "CWMVideoObjectEncoder.h"
#include "CWMVFARoutines.h"

// ---- raw Xbox 360 XDK heap API (platform externs, as the sibling rwmovie TUs) --------
#include "WmvMemory.h"   // operator new / delete over the XDK heap


// ctor defaults.
static const s32 KI_PERCEPTIONMODEL_FLAGS_DEFAULT = 1;

// Texture-activity threshold range (decideApplyDquan clamps the probed band to it) and the
// split between the low and middle delta tables.
static const u32 KU_TEXTURE_THRESHOLD_MIN = 14;
static const u32 KU_TEXTURE_THRESHOLD_MID = 20;
static const u32 KU_TEXTURE_THRESHOLD_MAX = 30;

// An 8x8 activity sample counts as texture when it lies in [MIN, LIMIT).
static const u32 KU_TEXTURE_ACTIVITY_MIN   = 30;
static const u32 KU_TEXTURE_ACTIVITY_LIMIT = 60;
// IsMBDominatedByTexture: texture samples needed for a texture-dominated MB.
static const s32 KI_TEXTURE_SAMPLES_FOR_MB = 3;

// decideApplyIDquanBlocks: an activity sample at or below this is flat.
static const u32 KU_FLAT_ACTIVITY_MAX = 7;
// decideApplyIDquanBlocks results.
static const int KI_IDQUAN_NONE         = 0;
static const int KI_IDQUAN_LOW_ACTIVITY = 4;
static const int KI_IDQUAN_FLAT         = 8;
// Weight of the temporal block-average variation limit (10 per reference pair, halved).
static const u32 KU_IDQUAN_SAD_WEIGHT = 10;

// decideApplyDquan: the picture quantiser range the decision runs for, [MIN, LIMIT).
static const s32 KI_DQUAN_PQUANT_MIN   = 3;
static const s32 KI_DQUAN_PQUANT_LIMIT = 22;
// IDquant map byte: bit0 = apply, bit7 = the MB is flat.
static const u8 KU_IDQUAN_MAP_APPLY = 0x01;
static const u8 KU_IDQUAN_MAP_FLAT  = 0x80;
// Applied-MB share (percent of all MBs) the map must stay within, and the non-flat
// share above which the low-threshold case switches to the middle table.
static const u32 KU_DQUAN_APPLIED_MIN_PERCENT  = 3;
static const u32 KU_DQUAN_APPLIED_MAX_PERCENT  = 90;
static const u32 KU_DQUAN_NONFLAT_MID_PERCENT  = 30;

// ShiftPixels: luma overlap margin, widened when the encoder's +0x7B34 mode is >= 4.
static const s32 KI_SHIFT_PIXELS_DEFAULT = 2;
static const s32 KI_SHIFT_PIXELS_WIDE    = 4;
static const s32 KI_SHIFT_PIXELS_WIDE_MODE = 4;

// Differential-quantiser target per picture quantiser (indexed by miPQuant, 3..21 used).
// Dumped from the image: three consecutive 32-byte rows.
static const u8 KAU_DQUAN_TARGET_LOW[32] = {
    1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4,
    4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6,
};
static const u8 KAU_DQUAN_TARGET_MID[32] = {
    1, 1, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6,
};
static const u8 KAU_DQUAN_TARGET_HIGH[32] = {
    1, 1, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 5, 5,
    5, 5, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8, 8, 9, 10, 11,
};

// The shared analysis-routine instance (declared in CWMVFARoutines.h).
CWMVFARoutines* gpWMVFARoutines = 0;

// The frame analysts store their buffers as 32-bit pointer values; convert on the boundary.

// CVideoAnalyst::getCurFrameAnalyst @0x82A47238.
CVideoFrameAnalyst* CVideoAnalyst::getCurFrameAnalyst()
{
    if (miCurIndex < 0)
        return 0;

    s32 liIndex = miSetIndex;
    if (liIndex < 0)
    {
        liIndex = miCurIndex - muMaxRefFrames + 1;
        if (liIndex < 0)
        {
            liIndex += muNumAnalysts;
            if (liIndex < 0)
                return 0;
        }
    }
    return &mpFrameAnalysts[liIndex];
}

// CVideoAnalyst::setCurFrameAnalyst @0x82A47290.
CVideoFrameAnalyst* CVideoAnalyst::setCurFrameAnalyst(u8* pSourceId)
{
    for (u32 luIndex = 0; luIndex < muNumAnalysts; ++luIndex)
    {
        if (mpFrameAnalysts[luIndex].muSourceId == reinterpret_cast<u32>(pSourceId))
        {
            miSetIndex = luIndex;
            return &mpFrameAnalysts[luIndex];
        }
    }
    return 0;
}

// CVideoAnalyst::setTemporal @0x82A472E0.
void CVideoAnalyst::setTemporal(u32 uIndex, s32 iValue)
{
    if (uIndex == 0)
        muTemporalCount = uIndex;   // ARTIST stores the index register (0x82A472E8)

    muTemporalCount = (uIndex + 1 > muTemporalCount) ? uIndex + 1 : muTemporalCount;
    mpTemporal[uIndex] = iValue;
}

// CVideoFrameAnalyst::detectHighTextureBand @0x82A47318.
// Slides a weighted, width-10 window across maActivityHistogram (bins 1..3071, weight ==
// bin index) and finds the window with the greatest weighted activity. Reports the band
// position via *pOutBand and returns 1 when that band is both far enough into the histogram
// (> 30) and dominant (10 * best > running total); otherwise returns 0. All sums are 64-bit,
// each term a 32-bit product zero-extended -- exactly as the asm (mullw + clrldi + cmpld).
int CVideoFrameAnalyst::detectHighTextureBand(s32* pOutBand)
{
    // The window starts on bins 1..9 (weights 1..9), summed into it first (0x82A47364..0x82A473C4); the total and the
    // best window start as copies of it.
    u64 luWindow = 0;
    int liPos;
    for (liPos = 1; liPos < 10; ++liPos)
        luWindow += liPos * static_cast<u32>(maActivityHistogram[liPos]);

    u64 luBest    = luWindow;
    u64 luTotal   = luWindow;
    int liBestPos = 10;

    // The count runs on from the first loop. The constant-first bound keeps the loop rolled, as in ARTIST.
    for (; 3072 > liPos; ++liPos)
    {
        luTotal  += liPos * static_cast<u32>(maActivityHistogram[liPos]);
        luWindow += static_cast<u64>(liPos * static_cast<u32>(maActivityHistogram[liPos]))
                  - static_cast<u64>((liPos - 10) * static_cast<u32>(maActivityHistogram[liPos - 10]));
        if (luWindow > luBest)
        {
            luBest    = luWindow;
            liBestPos = liPos;
        }
    }

    const u32 luBand = liBestPos - 10;
    if (luBand > 30 && luBest * 10 > luTotal)
    {
        *pOutBand = luBand;
        return 1;
    }
    return 0;
}

// ARTIST 0x82A47450: per-macroblock Y, U and V means.
void CVideoFrameAnalyst::computeBlockAvg(u8* pY, u8* pU, u8* pV)
{
    const int liRows         = (muField4024 + 15) >> 4;
    const int liCols         = (muField4020 + 15) >> 4;
    const int liChromaStride = (muField4020 + 1) >> 1;

    if (mpBlockAverages)
    {
        delete[] mpBlockAverages;
        mpBlockAverages = 0;
    }
    mpBlockAverages = new u8[3 * (miArea >> 2)];

    u8* lpMeanY = mpBlockAverages;
    u8* lpMeanU = mpBlockAverages + (miArea >> 2);
    u8* lpMeanV = mpBlockAverages + (miArea >> 1);

    for (int liRow = 0; liRow < liRows; ++liRow)
    {
        for (int liCol = 0; liCol < liCols; ++liCol)
        {
            const int liWidth  = (liCol == liCols - 1) ? muField4020 - 16 * liCols + 16 : 16;
            const int liHeight = (liRow == liRows - 1) ? muField4024 - 16 * liRows + 16 : 16;

            if (liWidth == 16 && liHeight == 16)
            {
                gpWMVFARoutines->calcMean16x16B(lpMeanY, reinterpret_cast<int>(pY), 0, muField4020);
                gpWMVFARoutines->calcMean8x8B(lpMeanU, reinterpret_cast<int>(pU), 0, liChromaStride);
                gpWMVFARoutines->calcMean8x8B(lpMeanV, reinterpret_cast<int>(pV), 0, liChromaStride);
            }
            else
            {
                *lpMeanY = *pY;
                *lpMeanU = *pU;
                *lpMeanV = *pV;
            }

            pY += liWidth;
            pU += liWidth >> 1;
            pV += liWidth >> 1;
            ++lpMeanY;
            ++lpMeanU;
            ++lpMeanV;
        }
        pY += 15 * muField4020;
        pU += 7 * liChromaStride;
        pV += 7 * liChromaStride;
    }
}

// The scalar border and tail paths use the neighbors that stay inside the plane.
static u32 lPixelGradient(const u8* pixel, s32 stride, s32 x, s32 y, s32 height)
{
    u32 sum = 0;
    if (x > 0)
        sum += std::abs(pixel[0] - pixel[-1]);
    if (x < stride - 1)
        sum += std::abs(pixel[0] - pixel[1]);
    if (y > 0)
        sum += std::abs(pixel[0] - pixel[-stride]);
    if (y < height - 1)
        sum += std::abs(pixel[0] - pixel[stride]);
    return sum;
}

// ARTIST 0x82A47640
void CVideoFrameAnalyst::computeFrameTextureMap(u8* pSource, u8* /*pU*/, u8* /*pV*/)
{
    const s32 width = static_cast<s32>((muField4020 + 1) >> 1);
    const s32 height = static_cast<s32>((muField4024 + 1) >> 1);
    const u32 planeSize = width * height;
    u8* planes = static_cast<u8*>(std::malloc(3 * planeSize));
    if (!planes)
        return;

    // ARTIST advances past the final pair only for an even source width.
    u8* luma = planes;
    for (s32 row = 0; row < height; ++row)
    {
        for (s32 col = 0; col < width - 1; ++col)
        {
            const u8* nextRow = pSource + muField4020;
            *luma++ = static_cast<u8>((pSource[0] + pSource[1] + nextRow[0] + nextRow[1]) >> 2);
            pSource += 2;
        }
        const u8* nextRow = pSource + muField4020;
        *luma = static_cast<u8>((pSource[0] + pSource[1] + nextRow[0] + nextRow[1]) >> 2);
        if (2 * static_cast<u32>(width) == muField4020)
        {
            ++luma;
            pSource += 2;
        }
        pSource += muField4020;
    }
    std::memcpy(luma, pSource, planeSize);
    std::memcpy(luma + planeSize, pSource + planeSize, planeSize);

    u32* activity = static_cast<u32*>(std::malloc(planeSize * sizeof(u32)));
    if (!activity)
    {
        std::free(planes);
        return;
    }

    const s32 gradientCols = width >> 3;
    const s32 gradientCount = gradientCols * (height >> 3);
    u32* gradientDifference = mpGradientDifference;
    std::memset(gradientDifference, 0, gradientCount * sizeof(u32));

    const u8* cb = planes + planeSize;
    const u8* cr = cb + planeSize;
    const s32 gradientRun = (width - 2) & ~7;
    // ARTIST's virtual kernel overwrites word 0 and leaves words 1–7 as
    // prior stack contents. Only gradientDifference depends on those words.
    u32 lumaScratch[8];
    const volatile u32* lumaTerms = lumaScratch;
    for (s32 y = 0; y < height; ++y)
    {
        const s32 rowStart = y * width;
        const s32 gradientRow = (y >> 3) * gradientCols;
        s32 x = 0;
        while (x < width)
        {
            if (y > 0 && y < height - 1 && x == 1)
            {
                for (s32 run = 0; run < gradientRun; run += 8)
                {
                    const s32 pixel = rowStart + x;
                    gpWMVFARoutines->calcGradient8x1B(
                        lumaScratch, activity + pixel,
                        reinterpret_cast<int>(planes + pixel),
                        reinterpret_cast<int>(cb + pixel),
                        reinterpret_cast<int>(cr + pixel), 0, width);
                    u32& difference = gradientDifference[gradientRow + (run >> 3)];
                    for (s32 lane = 0; lane < 8; ++lane)
                        difference -= 2 * lumaTerms[lane];
                    for (s32 lane = 0; lane < 8; ++lane)
                        difference += activity[pixel + lane];
                    x += 8;
                }
            }

            const s32 pixel = rowStart + x;
            const u32 yGradient = lPixelGradient(planes + pixel, width, x, y, height);
            const u32 chromaGradient = lPixelGradient(cb + pixel, width, x, y, height)
                                     + lPixelGradient(cr + pixel, width, x, y, height);
            activity[pixel] = yGradient + chromaGradient;
            // The bottom-left sample uses the byte count passed to memset as its offset.
            const s32 gradientIndex = y == height - 1 && x == 0
                ? gradientCount : gradientRow + (x >> 3);
            gradientDifference[gradientIndex] -= yGradient;
            gradientDifference[gradientIndex] += chromaGradient;
            ++x;
        }
    }

    const s32 blockCols = (width + 3) >> 2;
    const s32 blockRows = (height + 3) >> 2;
    const s32 groupedCols = (blockCols - 1) & ~3;
    u32* blockActivity = mpBlockActivity;
    u32* mean = blockActivity;
    for (s32 y = 0; y < blockRows; ++y)
    {
        s32 x = 0;
        const s32 rowStart = 4 * y * width;
        if (y < blockRows - 1)
        {
            for (; x < groupedCols; x += 4, mean += 4)
            {
                gpWMVFARoutines->calcMean4x4x4(
                    mean, reinterpret_cast<int>(activity), rowStart + 4 * x, width);
            }
        }
        for (; x < blockCols; ++x, ++mean)
        {
            const s32 pixel = rowStart + 4 * x;
            if (4 * y + 3 < height && 4 * x + 3 < width)
                gpWMVFARoutines->calcMean4x4(mean, reinterpret_cast<int>(activity), pixel, width);
            else
                *mean = activity[pixel];
        }
    }

    std::memset(maActivityHistogram, 0, sizeof(maActivityHistogram));
    const s32 blocks = blockCols * blockRows;
    for (s32 block = 0; block < blocks; ++block)
        ++maActivityHistogram[blockActivity[block]];

    u8* textureMap = mpTextureMap;
    for (s32 block = 0; block < blocks; ++block)
    {
        const u32 value = blockActivity[block];
        textureMap[block] = value <= 60 ? static_cast<u8>(value < 14) : 2;
    }

    std::free(activity);
    std::free(planes);
}

// CVideoFrameAnalyst::Init @0x82A486E0.
// Frees any prior buffers, records the frame geometry, and (re)allocates the three analysis
// buffers sized off the macro-block area. Returns the last allocation (vestigial r3).
void CVideoFrameAnalyst::Init(u32 uWidth, u32 uHeight)
{
    if (mpTextureMap)
    {
        delete[] mpTextureMap;
        mpTextureMap = 0;
    }
    if (mpBlockActivity)
    {
        delete[] mpBlockActivity;
        mpBlockActivity = 0;
    }
    if (mpGradientDifference)
    {
        delete[] mpGradientDifference;
        mpGradientDifference = 0;
    }

    muField4020 = uWidth;                       // frame width
    muField4024 = uHeight;                      // frame height
    muSourceId  = 0xFFFFFFFFu;                  // no source frame recorded yet

    // Four 8x8 blocks per macro-block, both sides rounded up to 16 pixels.
    miArea          = 4 * ((uWidth + 15) >> 4) * ((uHeight + 15) >> 4);
    muWidthInBlocks = uWidth >> 4;
    miAreaHalf      = miArea >> 1;

    mpTextureMap         = new u8[miArea];
    mpBlockActivity      = new u32[miArea];
    mpGradientDifference = new u32[miArea];
}

// CVideoFrameAnalyst::~CVideoFrameAnalyst @0x82A487E8.
// Frees the four analysis buffers (order 0, 1, 3, 2 as the asm) and clears each pointer.
CVideoFrameAnalyst::~CVideoFrameAnalyst()
{
    if (mpTextureMap)
    {
        delete[] mpTextureMap;
        mpTextureMap = 0;
    }
    if (mpBlockActivity)
    {
        delete[] mpBlockActivity;
        mpBlockActivity = 0;
    }
    if (mpGradientDifference)
    {
        delete[] mpGradientDifference;
        mpGradientDifference = 0;
    }
    if (mpBlockAverages)
    {
        delete[] mpBlockAverages;
        mpBlockAverages = 0;
    }
}

int CWMVideoPerceptionModel::IsTextureBlock(int iMBRow, int iMBCol, int iSubBlock)
{
    CVideoFrameAnalyst* lpAnalyst = getCurFrameAnalyst();
    if (!lpAnalyst)
    {
        return 0;
    }

    const u8* lpTextureMap = (lpAnalyst->mpTextureMap);
    const u32 luStride     = mpVideoInfo->muMBWidth;
    const int liSubRow     = iSubBlock >> 1;
    const int liSubCol     = iSubBlock & 1;

    if (!mpVideoInfo->miField7B38 || !mpVideoInfo->miField6D54)
    {
        return lpTextureMap[2 * ((2 * iMBRow + liSubRow) * luStride + iMBCol) + liSubCol];
    }

    // Field pair: the MB row covers two picture rows; take the larger of the two fields.
    int liRow = 2 * iMBRow;
    const int liRowCount = static_cast<int>(static_cast<u32>(miHeight) >> 4);
    if (liRow >= liRowCount)
    {
        liRow = liRowCount - 1;
    }

    const int liFirstRow  = 2 * liRow + liSubRow;
    const int liSecondRow = liFirstRow + 2;
    const u8 luFirst  = lpTextureMap[2 * (luStride * liFirstRow + iMBCol) + liSubCol];
    const u8 luSecond = lpTextureMap[2 * (luStride * liSecondRow + iMBCol) + liSubCol];
    const int liPickedRow = (luFirst > luSecond) ? liFirstRow : liSecondRow;
    return lpTextureMap[2 * (luStride * liPickedRow + iMBCol) + liSubCol];
}

int CWMVideoPerceptionModel::IsMBDominatedByTexture(int iMBRow, int iMBCol, int* piOutLowActivityCount,
                                                    int* piOutTextureCount)
{
    s32 liLowActivity = 0;
    s32 liTexture     = 0;

    CVideoFrameAnalyst* lpAnalyst = getCurFrameAnalyst();
    if (!lpAnalyst)
    {
        return 0;
    }

    int liPasses = 1;
    if (mpVideoInfo->miField7B38 && mpVideoInfo->miField6D54)
    {
        iMBRow *= 2;
        liPasses = 2;
        const int liRowCount = static_cast<int>(static_cast<u32>(miHeight) >> 4);
        if (iMBRow >= liRowCount)
        {
            iMBRow = liRowCount - 1;
        }
    }

    const u32  luStride     = mpVideoInfo->muMBWidth;
    const u32* lpActivity   = (lpAnalyst->mpBlockActivity);
    const u32  luRowOffset  = 2 * static_cast<u32>(muWidthInBlocks);
    const u32  luThreshold  = static_cast<u32>(muTextureThreshold);

    for (int liPass = 0; liPass < liPasses; ++liPass)
    {
        // The console accumulates the pass index into the row.
        iMBRow += liPass;

        const u32 luTop    = 2 * (2 * luStride * iMBRow + iMBCol);
        const u32 luBottom = luTop + luRowOffset;
        const u32 luSamples[4] = { lpActivity[luTop], lpActivity[luTop + 1],
                                   lpActivity[luBottom], lpActivity[luBottom + 1] };

        for (int liSample = 0; liSample < 4; ++liSample)
        {
            if (luSamples[liSample] >= KU_TEXTURE_ACTIVITY_MIN && luSamples[liSample] < KU_TEXTURE_ACTIVITY_LIMIT)
            {
                ++liTexture;
            }
        }

        if (piOutLowActivityCount)
        {
            for (int liSample = 0; liSample < 4; ++liSample)
            {
                liLowActivity += (luThreshold >= luSamples[liSample]) ? 1 : 0;
            }
        }
    }

    if (piOutLowActivityCount)
    {
        if (liPasses == 1)
        {
            *piOutLowActivityCount = liLowActivity;
        }
        else
        {
            liTexture >>= 1;
            *piOutLowActivityCount = liLowActivity >> 1;
        }
    }
    if (piOutTextureCount)
    {
        *piOutTextureCount = liTexture;
    }
    return (liTexture >= KI_TEXTURE_SAMPLES_FOR_MB) ? 1 : 0;
}

void CWMVideoPerceptionModel::ShiftPixels(u8* pY, u8* pU, u8* pV)
{
    if (!pY || !pU || !pV)
    {
        return;
    }

    const int liWidth        = miWidth;
    const int liHeight       = miHeight;
    const int liChromaWidth  = static_cast<u32>(liWidth) >> 1;
    const int liChromaHeight = static_cast<u32>(liHeight) >> 1;

    int liShift = KI_SHIFT_PIXELS_DEFAULT;
    if (mpVideoInfo && mpVideoInfo->miField7B34 >= KI_SHIFT_PIXELS_WIDE_MODE)
    {
        liShift = KI_SHIFT_PIXELS_WIDE;
    }

    // Each plane moves down and right by the shift, from the bottom row up; the columns this uncovers take the row's
    // first moved sample, and the rows it uncovers a copy of the first moved row. ARTIST has the three planes in line
    // (0x82A48F08, 0x82A48F9C, 0x82A49044) and no helper.
    u8*       lpDest;
    const u8* lpSource;
    int       liRow;

    lpDest   = pY + (liHeight - 1) * liWidth + liShift;
    lpSource = pY + (liHeight - liShift - 1) * liWidth;
    for (liRow = 0; liRow < liHeight - liShift; ++liRow)
    {
        std::memcpy(lpDest, lpSource, liWidth - liShift);
        std::memset(lpDest - liShift, *lpDest, liShift);
        lpDest   -= liWidth;
        lpSource -= liWidth;
    }
    lpDest   = pY;
    lpSource = pY + liShift * liWidth;
    for (liRow = 0; liRow < liShift; ++liRow)
    {
        std::memcpy(lpDest, lpSource, liWidth);
        lpDest += liWidth;
    }

    liShift >>= 1;

    lpDest   = pU + (liChromaHeight - 1) * liChromaWidth + liShift;
    lpSource = pU + (liChromaHeight - liShift - 1) * liChromaWidth;
    for (liRow = 0; liRow < liChromaHeight - liShift; ++liRow)
    {
        std::memcpy(lpDest, lpSource, liChromaWidth - liShift);
        std::memset(lpDest - liShift, *lpDest, liShift);
        lpDest   -= liChromaWidth;
        lpSource -= liChromaWidth;
    }
    lpDest   = pU;
    lpSource = pU + liShift * liChromaWidth;
    for (liRow = 0; liRow < liShift; ++liRow)
    {
        std::memcpy(lpDest, lpSource, liChromaWidth);
        lpDest += liChromaWidth;
    }

    lpDest   = pV + (liChromaHeight - 1) * liChromaWidth + liShift;
    lpSource = pV + (liChromaHeight - liShift - 1) * liChromaWidth;
    for (liRow = 0; liRow < liChromaHeight - liShift; ++liRow)
    {
        std::memcpy(lpDest, lpSource, liChromaWidth - liShift);
        std::memset(lpDest - liShift, *lpDest, liShift);
        lpDest   -= liChromaWidth;
        lpSource -= liChromaWidth;
    }
    lpDest   = pV;
    lpSource = pV + liShift * liChromaWidth;
    for (liRow = 0; liRow < liShift; ++liRow)
    {
        std::memcpy(lpDest, lpSource, liChromaWidth);
        lpDest += liChromaWidth;
    }
}

// CVideoAnalyst::Clean @0x82A491D8.
void CVideoAnalyst::Clean()
{
    if (mpFrameAnalysts)
    {
        delete[] mpFrameAnalysts;
        mpFrameAnalysts = 0;
    }
    if (mpTemporal)
    {
        delete[] mpTemporal;
        mpTemporal = 0;
    }

    mpFrameAnalysts = 0;
    muNumAnalysts   = 0;
    muTemporalCount = 0;
    muMaxRefFrames  = 0;
    miFreeCount     = 0;
    miCurIndex      = -1;
    miSetIndex      = -1;
}

// CVideoAnalyst::Init @0x82A49260.
void CVideoAnalyst::Init(s32 iWidth, s32 iHeight, u32 uNumAnalysts, u32 uMaxRef)
{
    Clean();

    if (iWidth > 0)
    {
        miWidth  = iWidth;
        miHeight = iHeight;
        // Four 8x8 blocks per macro-block, both sides rounded up to 16 pixels.
        miMacroBlockArea     = 4 * (static_cast<u32>(miWidth + 15) >> 4) * (static_cast<u32>(miHeight + 15) >> 4);
        muWidthInBlocks      = static_cast<u32>(miWidth) >> 4;   // the members just stored, not the arguments
        miMacroBlockAreaHalf = miMacroBlockArea >> 1;
    }

    mpFrameAnalysts = new CVideoFrameAnalyst[uNumAnalysts];
    muNumAnalysts   = uNumAnalysts;

    muMaxRefFrames  = (uMaxRef && uMaxRef < uNumAnalysts) ? uMaxRef : uNumAnalysts;
    mpTemporal = new s32[muMaxRefFrames];

    for (u32 luIndex = 0; luIndex < muNumAnalysts; ++luIndex)
        mpFrameAnalysts[luIndex].Init(miWidth, miHeight);
}

// CVideoAnalyst::setFreeAnalyst @0x82A493E8.
void CVideoAnalyst::setFreeAnalyst(u8* pSourceId)
{
    for (u32 luIndex = 0; luIndex < muNumAnalysts; ++luIndex)
    {
        if (mpFrameAnalysts[luIndex].muSourceId == reinterpret_cast<u32>(pSourceId))
        {
            CVideoFrameAnalyst* lpFrame = &mpFrameAnalysts[luIndex];
            if (lpFrame)
            {
                lpFrame->miAvailable = 1;
                ++miFreeCount;
            }
            return;
        }
    }
}

// CVideoAnalyst::analysisFrame @0x82A49450.
CVideoFrameAnalyst* CVideoAnalyst::analysisFrame(u8* pY, u8* pU, u8* pV, u8* pSourceId)
{
    if (!mpFrameAnalysts)
        return 0;

    if (miFreeCount > 0)
    {
        u32 luIndex;
        for (luIndex = 0; luIndex < muNumAnalysts; ++luIndex)
        {
            if (mpFrameAnalysts[luIndex].miAvailable > 0)
            {
                miCurIndex = luIndex;
                --miFreeCount;
                mpFrameAnalysts[luIndex].miAvailable = 0;
                break;
            }
        }
        if (luIndex == muNumAnalysts)
            return 0;
    }
    else
    {
        miCurIndex = (miCurIndex + 1) % muNumAnalysts;
    }

    mpFrameAnalysts[miCurIndex].computeFrameTextureMap(pY, pU, pV);

    if (!pSourceId)
        pSourceId = pY;
    mpFrameAnalysts[miCurIndex].muSourceId = reinterpret_cast<u32>(pSourceId);

    if (muNumAnalysts >= 1)
    {
        if (!pU || !pV)
        {
            // The chroma planes follow the luma plane.
            pU = pY + miHeight * miWidth;
            pV = pU + (static_cast<u32>(miHeight * miWidth) >> 2);
        }
        mpFrameAnalysts[miCurIndex].computeBlockAvg(pY, pU, pV);
    }
    return &mpFrameAnalysts[miCurIndex];
}

int CWMVideoPerceptionModel::decideApplyDquan(int* piOutDeltaQP)
{
    u32 luApplied = 0;
    u32 luFlat    = 0;

    CWMVideoObjectEncoder* lpVideoInfo = mpVideoInfo;
    if (lpVideoInfo->miPQuant < KI_DQUAN_PQUANT_MIN || lpVideoInfo->miPQuant >= KI_DQUAN_PQUANT_LIMIT)
    {
        return 0;
    }

    if (!mpIDquanMap)
    {
        miIDquanStride = (lpVideoInfo->muMBWidth + 7) >> 3;
        u32 luRows = lpVideoInfo->muMBHeight;
        if (lpVideoInfo->miField7B38)
        {
            luRows <<= 1;
        }
        mpIDquanMap = new u8[miIDquanStride * luRows];
        if (!mpIDquanMap)
        {
            return 0;
        }
    }
    std::memset(mpIDquanMap, 0, mpVideoInfo->muMBHeight * miIDquanStride);

    // Texture threshold: the default, or half the frame's high-texture band clamped.
    muTextureThreshold = KU_TEXTURE_THRESHOLD_MIN;
    if (muField44 & 1)
    {
        CVideoFrameAnalyst* lpAnalyst = getCurFrameAnalyst();
        s32 liBand;
        if (lpAnalyst && lpAnalyst->detectHighTextureBand(&liBand))
        {
            // A min of a max, both spelled out as the macros expand: ARTIST tests the lower bound twice (0x82A4969C,
            // 0x82A496B4).
            muTextureThreshold = ((static_cast<u32>(liBand) / 2 > KU_TEXTURE_THRESHOLD_MIN) ? static_cast<u32>(liBand) / 2
                                                                                            : KU_TEXTURE_THRESHOLD_MIN)
                                         > KU_TEXTURE_THRESHOLD_MAX
                                     ? KU_TEXTURE_THRESHOLD_MAX
                                     : ((static_cast<u32>(liBand) / 2 > KU_TEXTURE_THRESHOLD_MIN) ? static_cast<u32>(liBand) / 2
                                                                                                  : KU_TEXTURE_THRESHOLD_MIN);
        }
    }

    for (u32 luRow = 0; luRow < mpVideoInfo->muMBHeight; ++luRow)
    {
        for (u32 luCol = 0; luCol < mpVideoInfo->muMBWidth; ++luCol)
        {
            const u32 luDecision = decideApplyIDquanBlocks(static_cast<int>(luRow), static_cast<int>(luCol), 1);
            if (luDecision != KI_IDQUAN_NONE)
            {
                ++luApplied;
                luFlat += (luDecision == KI_IDQUAN_FLAT);
                mpIDquanMap[miIDquanStride * luRow + luCol] = KU_IDQUAN_MAP_APPLY;
                if (luDecision == KI_IDQUAN_FLAT)
                    mpIDquanMap[miIDquanStride * luRow + luCol] |= KU_IDQUAN_MAP_FLAT;
            }
        }
    }

    // Drop isolated decisions (no applied 4-neighbour) away from the picture border.
    for (u32 luRow = 1; luRow < mpVideoInfo->muMBHeight - 1; ++luRow)
    {
        for (u32 luCol = 1; luCol < mpVideoInfo->muMBWidth - 1; ++luCol)
        {
            u8* lpCell = &mpIDquanMap[miIDquanStride * luRow + luCol];
            if (*lpCell && !lpCell[-1] && !lpCell[1]
                && !mpIDquanMap[miIDquanStride * (luRow - 1) + luCol]
                && !mpIDquanMap[miIDquanStride * (luRow + 1) + luCol])
            {
                --luApplied;
                *lpCell = 0;
            }
        }
    }

    const u32 luArea = mpVideoInfo->muMBHeight * mpVideoInfo->muMBWidth;
    if (100 * luApplied < KU_DQUAN_APPLIED_MIN_PERCENT * luArea
        || 100 * luApplied > KU_DQUAN_APPLIED_MAX_PERCENT * luArea)
    {
        return 0;
    }

    if (muTextureThreshold > KU_TEXTURE_THRESHOLD_MIN)
    {
        if (muTextureThreshold > KU_TEXTURE_THRESHOLD_MID)
            *piOutDeltaQP = KAU_DQUAN_TARGET_HIGH[mpVideoInfo->miPQuant];
        else
            *piOutDeltaQP = KAU_DQUAN_TARGET_MID[mpVideoInfo->miPQuant];
    }
    else if (100 * (luApplied - luFlat) > KU_DQUAN_NONFLAT_MID_PERCENT * luArea)
    {
        *piOutDeltaQP = KAU_DQUAN_TARGET_MID[mpVideoInfo->miPQuant];
    }
    else
    {
        *piOutDeltaQP = KAU_DQUAN_TARGET_LOW[mpVideoInfo->miPQuant];
    }

    *piOutDeltaQP -= mpVideoInfo->miPQuant;
    return 1;
}

// CVideoAnalyst::~CVideoAnalyst @0x82A49908.
CVideoAnalyst::~CVideoAnalyst()
{
    if (mpFrameAnalysts)
    {
        delete[] mpFrameAnalysts;
        mpFrameAnalysts = 0;
    }
    if (mpTemporal)
    {
        delete[] mpTemporal;
        mpTemporal = 0;
    }
}

CWMVideoPerceptionModel::CWMVideoPerceptionModel(CWMVideoObjectEncoder* pVideoInfo)
{
    muField44          = KI_PERCEPTIONMODEL_FLAGS_DEFAULT;
    mpVideoInfo        = pVideoInfo;
    mpIDquanMap        = 0;
    miField4C          = 0;
    muTextureThreshold = KU_TEXTURE_THRESHOLD_MIN;

    if (!gpWMVFARoutines)
    {
        gpWMVFARoutines = new CWMVFARoutines();
    }
}

CWMVideoPerceptionModel::~CWMVideoPerceptionModel()
{
    if (mpIDquanMap)
    {
        delete[] mpIDquanMap;
        mpIDquanMap = 0;
    }
    if (gpWMVFARoutines)
    {
        delete gpWMVFARoutines;
        gpWMVFARoutines = 0;
    }
}

// The console build emits a single tail-call that passes `this` and all four plane arguments
// straight through to the inherited analyser.
CVideoFrameAnalyst* CWMVideoPerceptionModel::analysisFrame(u8* pY, u8* pU, u8* pV, u8* pSourceId)
{
    return CVideoAnalyst::analysisFrame(pY, pU, pV, pSourceId);
}

int CWMVideoPerceptionModel::decideApplyIDquanBlocks(int iMBRow, int iMBCol, int bCountFlat)
{
    u32 luLowActivity = 0;
    u32 luFlat        = 0;

    // The reference frames: the temporal list when it is populated (it holds analyst
    // pointers as 32-bit values, from index 0); otherwise muMaxRefFrames entries of the
    // pointer list rooted at &mpFrameAnalysts, starting at the current-frame index
    // (computed as getCurFrameAnalyst does, without its final range check). The console
    // reads that second list exactly so; only its entry 0 is an analyst pointer.
    const bool lbTemporal = (muTemporalCount != 0);
    u32 luNumRef;
    s32 liStart;
    if (lbTemporal)
    {
        luNumRef = muTemporalCount;
        liStart  = 0;
    }
    else
    {
        luNumRef = static_cast<u32>(muMaxRefFrames);
        if (miCurIndex < 0)
        {
            liStart = -1;
        }
        else
        {
            liStart = miSetIndex;
            if (liStart < 0)
            {
                liStart = miCurIndex - muMaxRefFrames + 1;
                if (liStart < 0)
                {
                    liStart += muNumAnalysts;
                }
            }
        }
    }
    const u32 luSadLimit = (KU_IDQUAN_SAD_WEIGHT * luNumRef * (luNumRef - 1)) / 2;

    int liPasses = 1;
    if (mpVideoInfo->miField7B38 && mpVideoInfo->miField6D54)
    {
        iMBRow *= 2;
        liPasses = 2;
        const int liRowCount = static_cast<int>(static_cast<u32>(miHeight) >> 4);
        if (iMBRow >= liRowCount)
        {
            iMBRow = liRowCount - 1;
        }
    }

    const u32 luStride   = mpVideoInfo->muMBWidth;
    const u32 luAvgIndex = luStride * iMBRow + iMBCol;

    for (u32 luRef = 0; luRef < luNumRef; ++luRef)
    {
        s32 liIndex = liStart + static_cast<s32>(luRef);
        if (static_cast<u32>(liIndex) >= static_cast<u32>(muNumAnalysts))
        {
            liIndex -= muNumAnalysts;
        }

        const u32* lpActivity  = ((lbTemporal ? reinterpret_cast<CVideoFrameAnalyst*>(static_cast<uintptr_t>(static_cast<u32>(mpTemporal[liIndex]))) : (&mpFrameAnalysts)[liIndex])->mpBlockActivity);
        const u32  luRowOffset = 2 * static_cast<u32>(muWidthInBlocks);
        const u32  luThreshold = static_cast<u32>(muTextureThreshold);

        for (int liPass = 0; liPass < liPasses; ++liPass)
        {
            // The console accumulates the pass index into the row (across references too).
            iMBRow += liPass;

            const u32 luTop    = 2 * (2 * luStride * iMBRow + iMBCol);
            const u32 luBottom = luTop + luRowOffset;
            const u32 luSamples[4] = { lpActivity[luTop], lpActivity[luTop + 1],
                                       lpActivity[luBottom], lpActivity[luBottom + 1] };

            for (int liSample = 0; liSample < 4; ++liSample)
            {
                luLowActivity += (luThreshold >= luSamples[liSample]) ? 1 : 0;
            }
            if (bCountFlat)
            {
                for (int liSample = 0; liSample < 4; ++liSample)
                {
                    luFlat += (luSamples[liSample] <= KU_FLAT_ACTIVITY_MAX) ? 1 : 0;
                }
            }
        }
    }

    if (liPasses == 2)
    {
        luLowActivity >>= 1;
        luFlat >>= 1;
    }

    const int liDecision = (luFlat >= 4 * luNumRef) ? KI_IDQUAN_FLAT : KI_IDQUAN_LOW_ACTIVITY;
    if (luLowActivity < 4 * luNumRef)
    {
        return KI_IDQUAN_NONE;
    }
    if (luNumRef <= 1)
    {
        return liDecision;
    }

    // The block average must be temporally stable: weighted variation between successive
    // references (older pairs weigh less).
    u32 luSad   = 0;
    s32 liIndex = liStart;
    for (u32 luPair = 0; luPair < luNumRef - 1; ++luPair)
    {
        s32 liNext = liIndex + 1;
        if (liNext >= muNumAnalysts)
        {
            liNext -= muNumAnalysts;
        }

        const u8* lpAverages     = ((lbTemporal ? reinterpret_cast<CVideoFrameAnalyst*>(static_cast<uintptr_t>(static_cast<u32>(mpTemporal[liIndex]))) : (&mpFrameAnalysts)[liIndex])->mpBlockAverages);
        const u8* lpNextAverages = ((lbTemporal ? reinterpret_cast<CVideoFrameAnalyst*>(static_cast<uintptr_t>(static_cast<u32>(mpTemporal[liNext]))) : (&mpFrameAnalysts)[liNext])->mpBlockAverages);
        const int liDelta = static_cast<int>(lpNextAverages[luAvgIndex]) - static_cast<int>(lpAverages[luAvgIndex]);
        luSad += static_cast<u32>(std::abs(liDelta)) * (luNumRef - luPair - 1);
        liIndex = liNext;
    }

    return (luSad < luSadLimit) ? liDecision : KI_IDQUAN_NONE;
}

// return mpIDquanMap[miIDquanStride * iRow + iCol], read as an unsigned byte.
int CWMVideoPerceptionModel::isApplyIDquanBlocks(int iRow, int iCol)
{
    return mpIDquanMap[miIDquanStride * iRow + iCol];
}
