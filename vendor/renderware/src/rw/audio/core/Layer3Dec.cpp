// rw::audio::core::Layer3Dec (declayer3.cpp): the MPEG Layer III sample decoder. The bit reservoir is a Bit_Reserve; the spectral
// stages are CMpegLayer3Base's.

#include "rw/audio/core/Layer3Dec.h"
#include "rw/audio/core/MixKernels.h" // ScaleSamples

#include <new>
#include <xtl.h>

namespace rw
{
namespace audio
{
namespace core
{

CGS_STATIC_ASSERT(sizeof(Layer3Dec) == 0x2F30, "PDB Layer3Dec");

// ARTIST 0x82B90350
u32 Layer3Dec::GetSize(u32, u32 *pAlignment)
{
    *pAlignment = 16;
    return sizeof(Layer3Dec);
}

// ARTIST 0x82B904A8
bool Layer3Dec::GetSideInfo()
{
    if (!mucIsLsf)
    {
        mpTemp->sideInfo.mainDataBegin = GetBits(9);
        if (CMpegBase::mucChannelCount == 1)
            GetBits(5);
        else
            GetBits(3);

        for (s32 ch = 0; ch < CMpegBase::mucChannelCount; ++ch)
        {
            mpTemp->sideInfo.ch[ch].scfsi[0] = GetBits(1);
            mpTemp->sideInfo.ch[ch].scfsi[1] = GetBits(1);
            mpTemp->sideInfo.ch[ch].scfsi[2] = GetBits(1);
            mpTemp->sideInfo.ch[ch].scfsi[3] = GetBits(1);
        }

        for (s32 gr = 0; gr < 2; ++gr)
        {
            for (s32 ch = 0; ch < CMpegBase::mucChannelCount; ++ch)
            {
                GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];

                pGranuleInfo->part2And3Length = GetBits(12);
                pGranuleInfo->bigValues = GetBits(9);
                pGranuleInfo->globalGain = GetBits(8);
                pGranuleInfo->scaleFacCompress = GetBits(4);
                pGranuleInfo->windowSwitchingFlag = GetBits(1);
                if (pGranuleInfo->windowSwitchingFlag)
                {
                    pGranuleInfo->blockType = GetBits(2);
                    pGranuleInfo->mixedBlockFlag = GetBits(1);
                    pGranuleInfo->tableSelect[0] = GetBits(5);
                    pGranuleInfo->tableSelect[1] = GetBits(5);
                    pGranuleInfo->subBlockGain[0] = GetBits(3);
                    pGranuleInfo->subBlockGain[1] = GetBits(3);
                    pGranuleInfo->subBlockGain[2] = GetBits(3);

                    if (pGranuleInfo->blockType == 0)
                        return false;

                    if (pGranuleInfo->blockType == 2 && pGranuleInfo->mixedBlockFlag == 0)
                        pGranuleInfo->region0Count = 8;
                    else
                        pGranuleInfo->region0Count = 7;
                    pGranuleInfo->region1Count = 20 - pGranuleInfo->region0Count;
                }
                else
                {
                    pGranuleInfo->tableSelect[0] = GetBits(5);
                    pGranuleInfo->tableSelect[1] = GetBits(5);
                    pGranuleInfo->tableSelect[2] = GetBits(5);
                    pGranuleInfo->region0Count = GetBits(4);
                    pGranuleInfo->region1Count = GetBits(3);
                    pGranuleInfo->blockType = 0;
                    pGranuleInfo->mixedBlockFlag = 0;
                }

                pGranuleInfo->preFlag = GetBits(1);
                pGranuleInfo->scaleFacScale = GetBits(1);
                pGranuleInfo->count1TableSelect = GetBits(1);
            }
        }
    }
    else
    {
        mpTemp->sideInfo.mainDataBegin = GetBits(8);
        if (CMpegBase::mucChannelCount == 1)
            GetBits(1);
        else
            GetBits(2);

        for (s32 ch = 0; ch < CMpegBase::mucChannelCount; ++ch)
        {
            GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][0];

            pGranuleInfo->part2And3Length = GetBits(12);
            pGranuleInfo->bigValues = GetBits(9);
            pGranuleInfo->globalGain = GetBits(8);
            pGranuleInfo->scaleFacCompress = GetBits(9);
            pGranuleInfo->windowSwitchingFlag = GetBits(1);
            if (pGranuleInfo->windowSwitchingFlag)
            {
                pGranuleInfo->blockType = GetBits(2);
                pGranuleInfo->mixedBlockFlag = GetBits(1);
                pGranuleInfo->tableSelect[0] = GetBits(5);
                pGranuleInfo->tableSelect[1] = GetBits(5);
                pGranuleInfo->subBlockGain[0] = GetBits(3);
                pGranuleInfo->subBlockGain[1] = GetBits(3);
                pGranuleInfo->subBlockGain[2] = GetBits(3);

                if (pGranuleInfo->blockType == 0)
                    return false;

                if (pGranuleInfo->blockType == 2 && pGranuleInfo->mixedBlockFlag == 0)
                {
                    pGranuleInfo->region0Count = 8;
                }
                else
                {
                    pGranuleInfo->region0Count = 7;
                    pGranuleInfo->region1Count = 13;
                }
            }
            else
            {
                pGranuleInfo->tableSelect[0] = GetBits(5);
                pGranuleInfo->tableSelect[1] = GetBits(5);
                pGranuleInfo->tableSelect[2] = GetBits(5);
                pGranuleInfo->region0Count = GetBits(4);
                pGranuleInfo->region1Count = GetBits(3);
                pGranuleInfo->blockType = 0;
                pGranuleInfo->mixedBlockFlag = 0;
            }

            pGranuleInfo->scaleFacScale = GetBits(1);
            pGranuleInfo->count1TableSelect = GetBits(1);
        }
    }

    return true;
}

// ARTIST 0x82B909C0
void Layer3Dec::GetScaleFactors(u32 ch, u32 gr)
{
    GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    Layer3ScaleFactors *pScaleFac = &mScaleFactors[ch];
    const s32 slen0 = slen[0][pGranuleInfo->scaleFacCompress];
    const s32 slen1 = slen[1][pGranuleInfo->scaleFacCompress];

    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        if (pGranuleInfo->mixedBlockFlag)
        {
            for (s32 sfb = 0; sfb < 8; ++sfb)
                pScaleFac->longBlock[sfb] = br.hgetbits(slen[0][pGranuleInfo->scaleFacCompress]);

            for (s32 sfb = 3; sfb < 6; ++sfb)
            {
                for (s32 window = 0; window < 3; ++window)
                    pScaleFac->shortBlock[window][sfb] = br.hgetbits(slen[0][pGranuleInfo->scaleFacCompress]);
            }

            for (s32 sfb = 6; sfb < 12; ++sfb)
            {
                for (s32 window = 0; window < 3; ++window)
                    pScaleFac->shortBlock[window][sfb] = br.hgetbits(slen[1][pGranuleInfo->scaleFacCompress]);
            }

            for (s32 window = 0; window < 3; ++window)
                pScaleFac->shortBlock[window][12] = 0;
        }
        else
        {
            pScaleFac->shortBlock[0][0] = br.hgetbits(slen0);
            pScaleFac->shortBlock[1][0] = br.hgetbits(slen0);
            pScaleFac->shortBlock[2][0] = br.hgetbits(slen0);
            pScaleFac->shortBlock[0][1] = br.hgetbits(slen0);
            pScaleFac->shortBlock[1][1] = br.hgetbits(slen0);
            pScaleFac->shortBlock[2][1] = br.hgetbits(slen0);
            pScaleFac->shortBlock[0][2] = br.hgetbits(slen0);
            pScaleFac->shortBlock[1][2] = br.hgetbits(slen0);
            pScaleFac->shortBlock[2][2] = br.hgetbits(slen0);
            pScaleFac->shortBlock[0][3] = br.hgetbits(slen0);
            pScaleFac->shortBlock[1][3] = br.hgetbits(slen0);
            pScaleFac->shortBlock[2][3] = br.hgetbits(slen0);
            pScaleFac->shortBlock[0][4] = br.hgetbits(slen0);
            pScaleFac->shortBlock[1][4] = br.hgetbits(slen0);
            pScaleFac->shortBlock[2][4] = br.hgetbits(slen0);
            pScaleFac->shortBlock[0][5] = br.hgetbits(slen0);
            pScaleFac->shortBlock[1][5] = br.hgetbits(slen0);
            pScaleFac->shortBlock[2][5] = br.hgetbits(slen0);
            pScaleFac->shortBlock[0][6] = br.hgetbits(slen1);
            pScaleFac->shortBlock[1][6] = br.hgetbits(slen1);
            pScaleFac->shortBlock[2][6] = br.hgetbits(slen1);
            pScaleFac->shortBlock[0][7] = br.hgetbits(slen1);
            pScaleFac->shortBlock[1][7] = br.hgetbits(slen1);
            pScaleFac->shortBlock[2][7] = br.hgetbits(slen1);
            pScaleFac->shortBlock[0][8] = br.hgetbits(slen1);
            pScaleFac->shortBlock[1][8] = br.hgetbits(slen1);
            pScaleFac->shortBlock[2][8] = br.hgetbits(slen1);
            pScaleFac->shortBlock[0][9] = br.hgetbits(slen1);
            pScaleFac->shortBlock[1][9] = br.hgetbits(slen1);
            pScaleFac->shortBlock[2][9] = br.hgetbits(slen1);
            pScaleFac->shortBlock[0][10] = br.hgetbits(slen1);
            pScaleFac->shortBlock[1][10] = br.hgetbits(slen1);
            pScaleFac->shortBlock[2][10] = br.hgetbits(slen1);
            pScaleFac->shortBlock[0][11] = br.hgetbits(slen1);
            pScaleFac->shortBlock[1][11] = br.hgetbits(slen1);
            pScaleFac->shortBlock[2][11] = br.hgetbits(slen1);

            pScaleFac->shortBlock[0][12] = 0;
            pScaleFac->shortBlock[1][12] = 0;
            pScaleFac->shortBlock[2][12] = 0;
        }
    }
    else
    {
        if (mpTemp->sideInfo.ch[ch].scfsi[0] == 0 || gr == 0)
        {
            pScaleFac->longBlock[0] = br.hgetbits(slen0);
            pScaleFac->longBlock[1] = br.hgetbits(slen0);
            pScaleFac->longBlock[2] = br.hgetbits(slen0);
            pScaleFac->longBlock[3] = br.hgetbits(slen0);
            pScaleFac->longBlock[4] = br.hgetbits(slen0);
            pScaleFac->longBlock[5] = br.hgetbits(slen0);
        }
        if (mpTemp->sideInfo.ch[ch].scfsi[1] == 0 || gr == 0)
        {
            pScaleFac->longBlock[6] = br.hgetbits(slen0);
            pScaleFac->longBlock[7] = br.hgetbits(slen0);
            pScaleFac->longBlock[8] = br.hgetbits(slen0);
            pScaleFac->longBlock[9] = br.hgetbits(slen0);
            pScaleFac->longBlock[10] = br.hgetbits(slen0);
        }
        if (mpTemp->sideInfo.ch[ch].scfsi[2] == 0 || gr == 0)
        {
            pScaleFac->longBlock[11] = br.hgetbits(slen1);
            pScaleFac->longBlock[12] = br.hgetbits(slen1);
            pScaleFac->longBlock[13] = br.hgetbits(slen1);
            pScaleFac->longBlock[14] = br.hgetbits(slen1);
            pScaleFac->longBlock[15] = br.hgetbits(slen1);
        }
        if (mpTemp->sideInfo.ch[ch].scfsi[3] == 0 || gr == 0)
        {
            pScaleFac->longBlock[16] = br.hgetbits(slen1);
            pScaleFac->longBlock[17] = br.hgetbits(slen1);
            pScaleFac->longBlock[18] = br.hgetbits(slen1);
            pScaleFac->longBlock[19] = br.hgetbits(slen1);
            pScaleFac->longBlock[20] = br.hgetbits(slen1);
        }

        pScaleFac->longBlock[21] = 0;
        pScaleFac->longBlock[22] = 0;
    }
}

// ARTIST 0x82B91018
void Layer3Dec::GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf)
{
    u32 new_slen[4] = { 0 };
    const u32 mode_ext = mucModeExtension;
    u32 blocktypenumber;
    u32 blocknumber = 0;
    GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    u32 scalefac_comp = pGranuleInfo->scaleFacCompress;

    if (pGranuleInfo->blockType == 2)
    {
        if (pGranuleInfo->mixedBlockFlag == 0)
            blocktypenumber = 1;
        else if (pGranuleInfo->mixedBlockFlag == 1)
            blocktypenumber = 2;
        else
            blocktypenumber = 0;
    }
    else
    {
        blocktypenumber = 0;
    }

    if (!((mode_ext == 1 || mode_ext == 3) && ch == 1))
    {
        if (scalefac_comp < 400)
        {
            new_slen[0] = (scalefac_comp >> 4) / 5;
            new_slen[1] = (scalefac_comp >> 4) % 5;
            new_slen[2] = (scalefac_comp & 15) >> 2;
            new_slen[3] = scalefac_comp & 3;
            pGranuleInfo->preFlag = 0;
            blocknumber = 0;
        }
        else if (scalefac_comp < 500)
        {
            new_slen[0] = ((scalefac_comp - 400) >> 2) / 5;
            new_slen[1] = ((scalefac_comp - 400) >> 2) % 5;
            new_slen[2] = (scalefac_comp - 400) & 3;
            new_slen[3] = 0;
            pGranuleInfo->preFlag = 0;
            blocknumber = 1;
        }
        else if (scalefac_comp < 512)
        {
            new_slen[0] = (scalefac_comp - 500) / 3;
            new_slen[1] = (scalefac_comp - 500) % 3;
            new_slen[2] = 0;
            new_slen[3] = 0;
            pGranuleInfo->preFlag = 1;
            blocknumber = 2;
        }
    }

    if ((mode_ext == 1 || mode_ext == 3) && ch == 1)
    {
        const u32 int_scalefac_comp = scalefac_comp >> 1;

        if (int_scalefac_comp < 180)
        {
            new_slen[0] = int_scalefac_comp / 36;
            new_slen[1] = (int_scalefac_comp % 36) / 6;
            new_slen[2] = (int_scalefac_comp % 36) % 6;
            new_slen[3] = 0;
            pGranuleInfo->preFlag = 0;
            blocknumber = 3;
        }
        else if (int_scalefac_comp < 244)
        {
            new_slen[0] = ((int_scalefac_comp - 180) & 63) >> 4;
            new_slen[1] = ((int_scalefac_comp - 180) & 15) >> 2;
            new_slen[2] = (int_scalefac_comp - 180) & 3;
            new_slen[3] = 0;
            pGranuleInfo->preFlag = 0;
            blocknumber = 4;
        }
        else if (int_scalefac_comp < 255)
        {
            new_slen[0] = (int_scalefac_comp - 244) / 3;
            new_slen[1] = (int_scalefac_comp - 244) % 3;
            new_slen[2] = 0;
            new_slen[3] = 0;
            pGranuleInfo->preFlag = 0;
            blocknumber = 5;
        }
    }

    for (u32 x = 0; x < 45; ++x)
        scaleFacBuf[x] = 0;

    u32 k = 0;
    for (u32 i = 0; i < 4; ++i)
    {
        for (u32 j = 0; j < sNumSfbBlock[blocknumber][blocktypenumber][i]; ++j)
        {
            scaleFacBuf[k] = new_slen[i] == 0 ? 0 : br.hgetbits(new_slen[i]);
            ++k;
        }
    }
}

// ARTIST 0x82B912B8
void Layer3Dec::GetLsfScaleFactors(s32 ch, s32 gr)
{
    u8 scaleFacBuf[54];
    GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    Layer3ScaleFactors *pScaleFac = &mScaleFactors[ch];
    u32 m = 0;

    GetLsfScaleData(ch, gr, scaleFacBuf);

    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        if (pGranuleInfo->mixedBlockFlag)
        {
            for (u32 sfb = 0; sfb < 8; ++sfb)
            {
                pScaleFac->longBlock[sfb] = scaleFacBuf[m];
                ++m;
            }
            for (u32 sfb = 3; sfb < 12; ++sfb)
            {
                for (u32 window = 0; window < 3; ++window)
                {
                    pScaleFac->shortBlock[window][sfb] = scaleFacBuf[m];
                    ++m;
                }
            }
            for (u32 window = 0; window < 3; ++window)
                pScaleFac->shortBlock[window][12] = 0;
        }
        else
        {
            for (u32 sfb = 0; sfb < 12; ++sfb)
            {
                for (u32 window = 0; window < 3; ++window)
                {
                    pScaleFac->shortBlock[window][sfb] = scaleFacBuf[m];
                    ++m;
                }
            }
            for (u32 window = 0; window < 3; ++window)
                pScaleFac->shortBlock[window][12] = 0;
        }
    }
    else
    {
        for (u32 sfb = 0; sfb < 21; ++sfb)
        {
            pScaleFac->longBlock[sfb] = scaleFacBuf[m];
            ++m;
        }
        pScaleFac->longBlock[21] = 0;
        pScaleFac->longBlock[22] = 0;
    }
}

// ARTIST 0x82B91440
void Layer3Dec::DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start)
{
    f32 SToPowerOf4over3Results[32];
    s16 SToPowerOf4over3Index[32];
    s16 SToPowerOf4over3Input[32];
    s32 SToPowerOf4over3Count = 0;
    const GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    const s32 part2_3_end = part2_start + pGranuleInfo->part2And3Length;
    s32 region1Start;
    s32 region2Start;

    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        region1Start = 36;
        region2Start = 576;
    }
    else
    {
        region1Start = sfBandIndex[sfreq].l[pGranuleInfo->region0Count + 1];
        region2Start = sfBandIndex[sfreq].l[pGranuleInfo->region0Count + pGranuleInfo->region1Count + 2];
    }

    const f32 globalGain = sTwoToNegativeQuarterPower[255 - mGranuleInfo[ch][gr].globalGain];
    const f32 negativeGlobalGain = -globalGain;
    const s32 bigValues = mGranuleInfo[ch][gr].bigValues * 2;

    s16 line = 0;
    for (s32 i = 0; i < bigValues; i += 2)
    {
        s32 tableIndex;
        if (i < region1Start)
            tableIndex = mGranuleInfo[ch][gr].tableSelect[0];
        else if (i < region2Start)
            tableIndex = mGranuleInfo[ch][gr].tableSelect[1];
        else
            tableIndex = mGranuleInfo[ch][gr].tableSelect[2];

        const s32 linearBits = sHuffTableLinearBits[tableIndex];

        if (mHuffTables[tableIndex].pEntries)
        {
            const s16 *pEntry = mHuffTables[tableIndex].pEntries;
            s32 y;
            while ((y = *pEntry) < 0)
            {
                ++pEntry;
                if (br.hget1bit())
                    pEntry -= y;
            }

            s32 x = y >> 4;
            y &= 15;

            if (x == 15 && linearBits)
                x += br.hgetbits(linearBits);

            if (x)
            {
                if (br.hget1bit())
                    output[line] = negativeGlobalGain;
                else
                    output[line] = globalGain;

                if (x < 32)
                {
                    output[line] *= sToPowerOf4over3Coefficients0To31[x];
                }
                else
                {
                    SToPowerOf4over3Index[SToPowerOf4over3Count] = line;
                    SToPowerOf4over3Input[SToPowerOf4over3Count] = x;
                    ++SToPowerOf4over3Count;
                    if (SToPowerOf4over3Count >= 32)
                    {
                        SToPowerOf4over3(SToPowerOf4over3Count, SToPowerOf4over3Input, SToPowerOf4over3Results);
                        for (s32 j = 0; j < SToPowerOf4over3Count; ++j)
                            output[SToPowerOf4over3Index[j]] = SToPowerOf4over3Results[j] * output[SToPowerOf4over3Index[j]];
                        SToPowerOf4over3Count = 0;
                    }
                }
            }
            else
            {
                output[line] = 0.0f;
            }

            if (y == 15 && linearBits)
                y += br.hgetbits(linearBits);

            if (y)
            {
                if (br.hget1bit())
                    output[line + 1] = negativeGlobalGain;
                else
                    output[line + 1] = globalGain;

                if (y < 32)
                {
                    output[line + 1] *= sToPowerOf4over3Coefficients0To31[y];
                }
                else
                {
                    SToPowerOf4over3Index[SToPowerOf4over3Count] = line + 1;
                    SToPowerOf4over3Input[SToPowerOf4over3Count] = y;
                    ++SToPowerOf4over3Count;
                    if (SToPowerOf4over3Count >= 32)
                    {
                        SToPowerOf4over3(SToPowerOf4over3Count, SToPowerOf4over3Input, SToPowerOf4over3Results);
                        for (s32 j = 0; j < SToPowerOf4over3Count; ++j)
                            output[SToPowerOf4over3Index[j]] = SToPowerOf4over3Results[j] * output[SToPowerOf4over3Index[j]];
                        SToPowerOf4over3Count = 0;
                    }
                }
            }
            else
            {
                output[line + 1] = 0.0f;
            }

        }
        else
        {
            output[line] = 0.0f;
            output[line + 1] = 0.0f;
        }

        line += 2;
    }

    SToPowerOf4over3(SToPowerOf4over3Count, SToPowerOf4over3Input, SToPowerOf4over3Results);
    for (s32 j = 0; j < SToPowerOf4over3Count; ++j)
        output[SToPowerOf4over3Index[j]] = SToPowerOf4over3Results[j] * output[SToPowerOf4over3Index[j]];

    const HuffCountTable *pCountTable = &sHuffCountTables[mGranuleInfo[ch][gr].count1TableSelect];
    s32 bitPos = br.hsstell();
    while (bitPos < part2_3_end && line < 576)
    {
        const HuffEntry *pEntry = &pCountTable->pEntries[br.hgetbits(pCountTable->maxCodeBits)];
        br.rewindNbits(pCountTable->maxCodeBits - pEntry->length);

        if (pEntry->value & 8)
        {
            if (br.hget1bit())
                output[line] = negativeGlobalGain;
            else
                output[line] = globalGain;
        }
        else
        {
            output[line] = 0.0f;
        }

        if (pEntry->value & 4)
        {
            if (br.hget1bit())
                output[line + 1] = negativeGlobalGain;
            else
                output[line + 1] = globalGain;
        }
        else
        {
            output[line + 1] = 0.0f;
        }

        if (pEntry->value & 2)
        {
            if (br.hget1bit())
                output[line + 2] = negativeGlobalGain;
            else
                output[line + 2] = globalGain;
        }
        else
        {
            output[line + 2] = 0.0f;
        }

        if (pEntry->value & 1)
        {
            if (br.hget1bit())
                output[line + 3] = negativeGlobalGain;
            else
                output[line + 3] = globalGain;
        }
        else
        {
            output[line + 3] = 0.0f;
        }

        line += 4;
        bitPos = br.hsstell();
    }

    if (bitPos > part2_3_end)
    {
        br.rewindNbits(bitPos - part2_3_end);
        line -= 4;
    }

    bitPos = br.hsstell();
    if (bitPos < part2_3_end)
        br.hgetbits(part2_3_end - bitPos);

    if (line < 576)
        XMemSet(&output[line], 0, (576 - line) * sizeof(f32));
}

// ARTIST 0x82B919C0
s32 Layer3Dec::Decode(f32 *pOutputSamples)
{
    struct TempMemory
    {
        s32 temp2304Bytes[3][576];
    };

    TempMemory tempMemory;
    Layer3Temp layer3Temp;
    f32 is_rat_io[576];
    f32 k[2][576];
    u32 is_pos[576];
    f32 *pOutSamples[2];
    f32 *p2304Bytes[3];

    mpTemp = &layer3Temp;
    pOutSamples[0] = pOutputSamples;
    pOutSamples[1] = pOutputSamples + 1152;

    if (DecodeHeader() != 0)
        return -1;
    if (!mucProtectionBit)
        GetBits(16);
    GetSideInfo();

    s32 slots;
    if (!mucIsLsf)
        slots = miFrameSize - (mucProtectionBit ? 0 : 2) - (mucMode == 3 ? 17 : 32);
    else
        slots = miFrameSize - (mucProtectionBit ? 0 : 2) - (mucMode == 3 ? 9 : 17);
    for (s32 i = 0; i < slots; ++i)
        br.hputbuf(GetBits(8));

    s32 mainDataEnd = br.hsstell() >> 3;
    const s32 flushBits = br.hsstell() & 7;
    if (flushBits)
    {
        br.hgetbits(8 - flushBits);
        ++mainDataEnd;
    }

    s32 bytesToDiscard = mFrameStart - mpTemp->sideInfo.mainDataBegin - mainDataEnd;
    mFrameStart += slots;
    if (bytesToDiscard < 0)
        return -1;

    if (mainDataEnd > Bit_Reserve::KU_BUFFER_BYTES)
    {
        mFrameStart -= Bit_Reserve::KU_BUFFER_BYTES;
        br.rewindNbytes();
    }

    for (; bytesToDiscard > 0; --bytesToDiscard)
        br.hgetbits(8);

    for (u32 gr = 0; gr < max_gr; ++gr)
    {
        p2304Bytes[0] = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[0]);
        p2304Bytes[1] = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[1]);
        p2304Bytes[2] = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[2]);
        mpLoadedTwoToNegativeQuarterPower = mpTwoToNegativeQuarterPower;

        for (u32 ch = 0; ch < CMpegBase::mucChannelCount; ++ch)
        {
            const s32 part2_start = br.hsstell();
            if (mucVersionLowBit == 1)
                GetScaleFactors(ch, gr);
            else
                GetLsfScaleFactors(ch, gr);

            sHuffCountTables[0].pEntries = gHuffTableCount0;
            sHuffCountTables[0].maxCodeBits = 6;
            sHuffCountTables[0].maxCodeShifter = 26;
            sHuffCountTables[1].pEntries = gHuffTableCount1;
            sHuffCountTables[1].maxCodeBits = 4;
            sHuffCountTables[1].maxCodeShifter = 28;

            DecodeHuffman(ch, gr, p2304Bytes[ch], part2_start);
            Dequantize(ch, gr, p2304Bytes[ch]);
        }

        if (CMpegBase::mucChannelCount == 2)
        {
            mpIs_pos = is_pos;
            mpIs_rat_io = is_rat_io;
            mpK = &k;
            Stereo(gr, reinterpret_cast<f32 (*)[32][18]>(tempMemory.temp2304Bytes[0]));
        }

        for (u32 ch = 0; ch < CMpegBase::mucChannelCount; ++ch)
        {
            if (mGranuleInfo[ch][gr].windowSwitchingFlag && mGranuleInfo[ch][gr].blockType == 2)
            {
                Reorder(ch, gr, p2304Bytes[ch], p2304Bytes[2]);
            }
            else
            {
                f32 *pTemp = p2304Bytes[ch];
                p2304Bytes[ch] = p2304Bytes[2];
                p2304Bytes[2] = pTemp;
            }

            AntiAlias(ch, gr, p2304Bytes[2]);
            ReorderForVectoring(p2304Bytes[2], reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]));
            mpLoadedPrevBlockX4 = mpPrevBlockX4;
            Hybrid(ch, gr, reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]));
            mpPolySynthWork = mpPolySynthHistory;
            FrequencyInversionX4(reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]));
            ReorderForFPolySynth(reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]), reinterpret_cast<f32 (*)[32]>(p2304Bytes[2]));

            f32 *pBand = p2304Bytes[2];
            for (s32 i = 0; i < 18; ++i)
            {
                PolySynth(ch, pOutSamples[ch], pBand);
                pOutSamples[ch] += 32;
                pBand += 32;
            }
        }
    }

    return 0;
}

// ARTIST 0x82B91DE0
s32 Layer3Dec::OpenLayer()
{
    muFrameSamples = 1152;
    if (mucIsLsf)
        muFrameSamples = 576;
    max_gr = mucIsLsf ? 1 : 2;
    mucPolySynthPhase[0] = 1;
    mucPolySynthPhase[1] = 1;
    mFrameStart = 0;
    br.reset();
    return 0;
}

// ARTIST 0x82B93F18
Layer3Dec::Layer3Dec(s32 numChannels)
{
    AllocateSynth(numChannels);
    AllocateHybrid(numChannels);
}

// ARTIST 0x82B93F88
Layer3Dec::~Layer3Dec()
{
}

// ARTIST 0x82B94030
bool Layer3Dec::CreateInstanceEvent(Decoder *pDecoder)
{
    Layer3Dec *self = static_cast<Layer3Dec *>(pDecoder);

    self->mRemainingSamples = 0;
    self->mpEncodedSample = 0;
    new (self) Layer3Dec(self->Decoder::mucChannelCount);
    return true;
}

// ARTIST 0x82B94068
s32 Layer3Dec::Open(void *mybuf, s32)
{
    if (mOpened)
        Close();

    mpBitPointer = static_cast<u8 *>(mybuf);
    mpDataStart = static_cast<u8 *>(mybuf);
    mOpened = 1;

    if (!mybuf)
        return -1;
    if (GetHeader() != 0)
        return -1;

    ResetSynth();
    OpenLayer();

    Reset();
    return 0;
}

// ARTIST 0x82B95070
s32 Layer3Dec::DecodeEvent(Decoder *pDecoder, DecoderBuffer *pSampleBuffer, s32)
{
    Layer3Dec *self = static_cast<Layer3Dec *>(pDecoder);

    if (self->mRemainingSamples <= 0)
    {
        DecoderRequest *pRequest = self->GetCurrentRequestDesc();
        if (pRequest->mucContinue == FEEDTYPE_NEW)
            self->Reset();
        self->mpEncodedSample = static_cast<u8 *>(const_cast<void *>(pRequest->mpFedData));
        self->mRemainingSamples = pRequest->miEndSample;
        self->Open(self->mpEncodedSample, 0);
    }
    else
    {
        self->Seek(self->mpEncodedSample);
    }

    if (self->Decode(self->mFrameBuf) < 0)
        return 0;

    for (u32 ch = 0; ch < self->Decoder::mucChannelCount; ++ch)
    {
        f32 *pDst = pSampleBuffer->mpData + pSampleBuffer->muStride * ch;
        XMemCpy(pDst, &self->mFrameBuf[self->muFrameSamples * ch], self->muFrameSamples * sizeof(f32));
        ScaleSamples(pDst, 1.0f / 32768.0f, self->muFrameSamples); // 0x820ADBE8
    }

    self->mpEncodedSample += self->miFrameSize + 4;
    self->mRemainingSamples -= self->muFrameSamples;
    return self->muFrameSamples;
}

} // namespace core
} // namespace audio
} // namespace rw
