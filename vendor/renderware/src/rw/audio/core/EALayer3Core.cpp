// rw::audio::core::EALayer3Core: the EALayer3 bitstream half (granule side information, scale factors, frame header).
// The Huffman decoder and the granule decoder are here too; the MPEG Layer III stages it shares are CMpegLayer3Base's (EaLayer3Dec.cpp).

#include "rw/audio/core/EALayer3Core.h"

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82B8AC30
bool EALayer3Core::GetSideInfo(u32 gr)
{
    if (!mucIsLsf)
    {
        if (gr == 1)
        {
            LoadBitRegister();
            for (s32 ch = 0; ch < mucChannelCount; ++ch)
            {
                u8 *pScfsi = mpTemp->sideInfo.ch[ch].scfsi;

                pScfsi[0] = (muBitBuffer >> 31) & 1;
                pScfsi[1] = (muBitBuffer >> 30) & 1;
                pScfsi[2] = (muBitBuffer >> 29) & 1;
                pScfsi[3] = (muBitBuffer >> 28) & 1;
                muBitBuffer <<= 4;
                miBitsAvailable -= 4;
            }
        }

        for (s32 ch = 0; ch < mucChannelCount; ++ch)
        {
            GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];

            pGranuleInfo->part2And3Length = static_cast<u16>(GetBits(12));

            LoadBitRegister();
            pGranuleInfo->bigValues = muBitBuffer >> 23;
            pGranuleInfo->globalGain = muBitBuffer >> 15;
            pGranuleInfo->scaleFacCompress = static_cast<u8>((muBitBuffer >> 11) & 15);
            pGranuleInfo->windowSwitchingFlag = (muBitBuffer >> 10) & 1;
            muBitBuffer <<= 22;
            miBitsAvailable -= 22;

            LoadBitRegister();
            if (pGranuleInfo->windowSwitchingFlag)
            {
                pGranuleInfo->blockType = muBitBuffer >> 30;
                pGranuleInfo->mixedBlockFlag = (muBitBuffer >> 29) & 1;
                pGranuleInfo->tableSelect[0] = (muBitBuffer >> 24) & 31;
                pGranuleInfo->tableSelect[1] = (muBitBuffer >> 19) & 31;
                pGranuleInfo->subBlockGain[0] = (muBitBuffer >> 16) & 7;
                pGranuleInfo->subBlockGain[1] = (muBitBuffer >> 13) & 7;
                pGranuleInfo->subBlockGain[2] = (muBitBuffer >> 10) & 7;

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
                pGranuleInfo->tableSelect[0] = (muBitBuffer >> 27) & 31;
                pGranuleInfo->tableSelect[1] = (muBitBuffer >> 22) & 31;
                pGranuleInfo->tableSelect[2] = (muBitBuffer >> 17) & 31;
                pGranuleInfo->region0Count = (muBitBuffer >> 13) & 15;
                pGranuleInfo->region1Count = (muBitBuffer >> 10) & 7;
                pGranuleInfo->blockType = 0;
            }

            pGranuleInfo->preFlag = (muBitBuffer >> 9) & 1;
            pGranuleInfo->scaleFacScale = (muBitBuffer >> 8) & 1;
            pGranuleInfo->count1TableSelect = (muBitBuffer >> 7) & 1;
            muBitBuffer <<= 25;
            miBitsAvailable -= 25;
        }
    }
    else
    {
        for (s32 ch = 0; ch < mucChannelCount; ++ch)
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
            }

            pGranuleInfo->scaleFacScale = GetBits(1);
            pGranuleInfo->count1TableSelect = GetBits(1);
        }
    }

    return true;
}

// ARTIST 0x82B8B128
void EALayer3Core::GetScaleFactors(s32 ch, s32 gr)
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
                pScaleFac->longBlock[sfb] = GetBitsSafely(slen0);

            for (s32 sfb = 3; sfb < 6; ++sfb)
            {
                for (s32 window = 0; window < 3; ++window)
                    pScaleFac->shortBlock[window][sfb] = GetBitsSafely(slen0);
            }

            for (s32 sfb = 6; sfb < 12; ++sfb)
            {
                for (s32 window = 0; window < 3; ++window)
                    pScaleFac->shortBlock[window][sfb] = GetBitsSafely(slen1);
            }
        }
        else
        {
            pScaleFac->shortBlock[0][0] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[1][0] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[2][0] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[0][1] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[1][1] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[2][1] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[0][2] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[1][2] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[2][2] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[0][3] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[1][3] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[2][3] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[0][4] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[1][4] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[2][4] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[0][5] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[1][5] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[2][5] = GetBitsSafely(slen0);
            pScaleFac->shortBlock[0][6] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[1][6] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[2][6] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[0][7] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[1][7] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[2][7] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[0][8] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[1][8] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[2][8] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[0][9] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[1][9] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[2][9] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[0][10] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[1][10] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[2][10] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[0][11] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[1][11] = GetBitsSafely(slen1);
            pScaleFac->shortBlock[2][11] = GetBitsSafely(slen1);
        }

        pScaleFac->shortBlock[0][12] = 0;
        pScaleFac->shortBlock[1][12] = 0;
        pScaleFac->shortBlock[2][12] = 0;
    }
    else
    {
        const u8 *pScfsi = mpTemp->sideInfo.ch[ch].scfsi;

        if (pScfsi[0] == 0 || gr == 0)
        {
            pScaleFac->longBlock[0] = GetBitsSafely(slen0);
            pScaleFac->longBlock[1] = GetBitsSafely(slen0);
            pScaleFac->longBlock[2] = GetBitsSafely(slen0);
            pScaleFac->longBlock[3] = GetBitsSafely(slen0);
            pScaleFac->longBlock[4] = GetBitsSafely(slen0);
            pScaleFac->longBlock[5] = GetBitsSafely(slen0);
        }
        if (pScfsi[1] == 0 || gr == 0)
        {
            pScaleFac->longBlock[6] = GetBitsSafely(slen0);
            pScaleFac->longBlock[7] = GetBitsSafely(slen0);
            pScaleFac->longBlock[8] = GetBitsSafely(slen0);
            pScaleFac->longBlock[9] = GetBitsSafely(slen0);
            pScaleFac->longBlock[10] = GetBitsSafely(slen0);
        }
        if (pScfsi[2] == 0 || gr == 0)
        {
            pScaleFac->longBlock[11] = GetBitsSafely(slen1);
            pScaleFac->longBlock[12] = GetBitsSafely(slen1);
            pScaleFac->longBlock[13] = GetBitsSafely(slen1);
            pScaleFac->longBlock[14] = GetBitsSafely(slen1);
            pScaleFac->longBlock[15] = GetBitsSafely(slen1);
        }
        if (pScfsi[3] == 0 || gr == 0)
        {
            pScaleFac->longBlock[16] = GetBitsSafely(slen1);
            pScaleFac->longBlock[17] = GetBitsSafely(slen1);
            pScaleFac->longBlock[18] = GetBitsSafely(slen1);
            pScaleFac->longBlock[19] = GetBitsSafely(slen1);
            pScaleFac->longBlock[20] = GetBitsSafely(slen1);
        }

        pScaleFac->longBlock[21] = 0;
        pScaleFac->longBlock[22] = 0;
    }
}

// ARTIST 0x82B8BB00
void EALayer3Core::GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf)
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
            scaleFacBuf[k] = static_cast<u8>(GetBitsSafely(new_slen[i]));
            ++k;
        }
    }
}

// ARTIST 0x82B8BDA8
void EALayer3Core::GetLsfScaleFactors(s32 ch, s32 gr)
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
            pScaleFac->shortBlock[0][12] = 0;
            pScaleFac->shortBlock[1][12] = 0;
            pScaleFac->shortBlock[2][12] = 0;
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

// ARTIST 0x82B8BF28
s32 EALayer3Core::ProcessEALayer3Header(u32 hdr)
{
    const u32 version = (hdr >> 6) & 3;
    const u32 sampleRateIndex = (hdr >> 4) & 3;

    mucModeExtension = hdr & 3;
    mucMode = (hdr >> 2) & 3;
    mucLayerValue = 3;
    mucVersionLowBit = version & 1;
    mucIsLsf = version != 3;
    mucIsMpeg25 = version == 0;
    if (mucIsMpeg25)
    {
        mucSampleRateIndex = sampleRateIndex + 6;
    }
    else
    {
        mucSampleRateIndex = sampleRateIndex + mucIsLsf * 3;
        sfreq = sampleRateIndex + (mucIsLsf ? 0 : 3);
    }
    mucChannelCount = mucMode == 3 ? 1 : 2;
    muSampleRate = muSampleRateCopy = sSampleRateTable[mucSampleRateIndex];

    return 0;
}

// ARTIST 0x82B92E80
void EALayer3Core::DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start)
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

    s16 line = 0;
    const s32 bigValues = pGranuleInfo->bigValues * 2;
    const s32 regionEnd[3] = {
        region1Start < bigValues ? region1Start : bigValues,
        region2Start < bigValues ? region2Start : bigValues,
        bigValues };

    const f32 globalGain = mpLoadedTwoToNegativeQuarterPower[255 - pGranuleInfo->globalGain];
    const f32 negativeGlobalGain = -globalGain;

    for (s32 region = 0; region < 3; ++region)
    {
        const s16 *pEntries = mpLoadedTableSelect[region];
        const s32 linearBits = sHuffTableLinearBits[pGranuleInfo->tableSelect[region]];

        if (pEntries)
        {
            while (line < regionEnd[region])
            {
                const s32 bitPos = GetBitPos();
                while (miBitsAvailable <= 24 && miBitsAvailable + bitPos < part2_3_end)
                {
                    muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
                    miBitsAvailable += 8;
                }

                const s16 entry = pEntries[muBitBuffer >> 24];
                s32 y = entry;
                if (y >= 0)
                {
                    const s16 length = entry >> 8;
                    y &= 255;
                    miBitsAvailable -= length;
                    muBitBuffer <<= length;
                }
                else
                {
                    const s16 *pEntry = pEntries - y;
                    muBitBuffer <<= 8;
                    miBitsAvailable -= 8;
                    while ((y = *pEntry) < 0)
                    {
                        ++pEntry;
                        if (static_cast<s32>(muBitBuffer) < 0)
                            pEntry -= y;
                        muBitBuffer <<= 1;
                        --miBitsAvailable;
                    }
                }

                s32 x = y >> 4;
                y &= 15;

                if (x == 15 && linearBits)
                {
                    miBitsAvailable -= linearBits;
                    x += muBitBuffer >> (32 - linearBits);
                    muBitBuffer <<= linearBits;
                }

                if (x)
                {
                    if (static_cast<s32>(muBitBuffer) < 0)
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
                                output[SToPowerOf4over3Index[j]] *= SToPowerOf4over3Results[j];
                            SToPowerOf4over3Count = 0;
                        }
                    }

                    --miBitsAvailable;
                    muBitBuffer <<= 1;
                }
                else
                {
                    output[line] = 0.0f;
                }

                while (miBitsAvailable <= 24 && miBitsAvailable + bitPos < part2_3_end)
                {
                    muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
                    miBitsAvailable += 8;
                }

                if (y == 15 && linearBits)
                {
                    miBitsAvailable -= linearBits;
                    y += muBitBuffer >> (32 - linearBits);
                    muBitBuffer <<= linearBits;
                }

                if (y)
                {
                    if (static_cast<s32>(muBitBuffer) < 0)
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
                                output[SToPowerOf4over3Index[j]] *= SToPowerOf4over3Results[j];
                            SToPowerOf4over3Count = 0;
                        }
                    }

                    --miBitsAvailable;
                    muBitBuffer <<= 1;
                }
                else
                {
                    output[line + 1] = 0.0f;
                }

                line += 2;
            }
        }
        else
        {
            XMemSet(&output[line], 0, (regionEnd[region] - line) * sizeof(f32));
            line = regionEnd[region];
        }
    }

    SToPowerOf4over3(SToPowerOf4over3Count, SToPowerOf4over3Input, SToPowerOf4over3Results);
    for (s32 j = 0; j < SToPowerOf4over3Count; ++j)
        output[SToPowerOf4over3Index[j]] *= SToPowerOf4over3Results[j];

    const HuffCountTable *pCountTable = &sHuffCountTables[pGranuleInfo->count1TableSelect];
    s32 bitPos = GetBitPos();
    while (bitPos < part2_3_end && line < 576)
    {
        while (miBitsAvailable <= 24 && bitPos + miBitsAvailable < part2_3_end)
        {
            muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
            miBitsAvailable += 8;
        }

        const HuffEntry *pEntry = &pCountTable->pEntries[muBitBuffer >> pCountTable->maxCodeShifter];
        miBitsAvailable -= pEntry->length;
        muBitBuffer <<= pEntry->length;

        if (pEntry->value & 8)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[line] = negativeGlobalGain;
            else
                output[line] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[line] = 0.0f;
        }

        if (pEntry->value & 4)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[line + 1] = negativeGlobalGain;
            else
                output[line + 1] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[line + 1] = 0.0f;
        }

        if (pEntry->value & 2)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[line + 2] = negativeGlobalGain;
            else
                output[line + 2] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[line + 2] = 0.0f;
        }

        if (pEntry->value & 1)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[line + 3] = negativeGlobalGain;
            else
                output[line + 3] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[line + 3] = 0.0f;
        }

        line += 4;
        bitPos = GetBitPos();
    }

    if (bitPos > part2_3_end)
    {
        RewindBits(bitPos - part2_3_end);
        line -= 4;
    }

    bitPos = GetBitPos();
    if (bitPos < part2_3_end)
        GetBits(part2_3_end - bitPos);

    if (line < 576)
        XMemSet(&output[line], 0, (576 - line) * sizeof(f32));
}

// ARTIST 0x82B936A0
s32 EALayer3Core::Open(void *mybuf, s32)
{
    if (mOpened)
        Close();

    mpBitPointer = static_cast<u8 *>(mybuf);
    mpDataStart = static_cast<u8 *>(mybuf);
    mOpened = 1;

    ProcessHeader(mpBitPointer[0]);

    mResetSynthRequired = 1;
    muFrameSamples = 576;
    mucPolySynthPhase[0] = 1;
    mucPolySynthPhase[1] = 1;
    mpFrameStart = mpBitPointer;
    muBitBuffer = 0;
    miBitsAvailable = 0;
    return 0;
}

// ARTIST 0x82B93718
s32 EALayer3Core::Decode(f32 **ppOutputSamples)
{
    // The three granule buffers the stages work in (PDB).
    EALayer3Temp eALayer3Temp;
    Layer3Temp layer3Temp;
    f32 is_rat_io[576];
    f32 k[2][576];
    u32 is_pos[576];
    f32 *pTempGranules[3];
    f32 *pOutputSamplesLocal[2];

    mpDataStart = mpBitPointer;
    ProcessEALayer3Header(GetBits(8));

    mpTemp = &layer3Temp;
    pTempGranules[0] = eALayer3Temp.granule[0];
    pTempGranules[1] = eALayer3Temp.granule[1];
    pTempGranules[2] = eALayer3Temp.granule[2];
    pOutputSamplesLocal[0] = ppOutputSamples[0];
    pOutputSamplesLocal[1] = ppOutputSamples[1];

    const s32 gr = GetBits(1);
    GetSideInfo(gr);

    mpLoadedTwoToNegativeQuarterPower = mpTwoToNegativeQuarterPower;

    for (u32 ch = 0; ch < mucChannelCount; ++ch)
    {
        const s32 part2_start = GetBitPos();
        if (mucVersionLowBit == 1)
            GetScaleFactors(ch, gr);
        else
            GetLsfScaleFactors(ch, gr);

        s32 numTables;
        if (mGranuleInfo[ch][gr].windowSwitchingFlag)
            numTables = 2;
        else
            numTables = 3;
        for (s32 i = 0; i < numTables; ++i)
            mpLoadedTableSelect[i] = mHuffTables[mGranuleInfo[ch][gr].tableSelect[i]].pEntries;

        sHuffCountTables[0].pEntries = gHuffTableCount0;
        sHuffCountTables[0].maxCodeBits = 6;
        sHuffCountTables[0].maxCodeShifter = 26;
        sHuffCountTables[1].pEntries = gHuffTableCount1;
        sHuffCountTables[1].maxCodeBits = 4;
        sHuffCountTables[1].maxCodeShifter = 28;

        DecodeHuffman(ch, gr, pTempGranules[ch], part2_start);
        Dequantize(ch, gr, pTempGranules[ch]);
    }

    if (mucChannelCount > 1)
    {
        mpIs_pos = is_pos;
        mpIs_rat_io = is_rat_io;
        mpK = &k;
        Stereo(gr, reinterpret_cast<f32 (*)[32][18]>(eALayer3Temp.granule[0]));
    }

    for (u32 ch = 0; ch < mucChannelCount; ++ch)
    {
        if (mGranuleInfo[ch][gr].windowSwitchingFlag && mGranuleInfo[ch][gr].blockType == 2)
        {
            Reorder(ch, gr, pTempGranules[ch], pTempGranules[2]);
        }
        else
        {
            f32 *pTemp = pTempGranules[ch];
            pTempGranules[ch] = pTempGranules[2];
            pTempGranules[2] = pTemp;
        }

        AntiAlias(ch, gr, pTempGranules[2]);
        ReorderForVectoring(pTempGranules[2], reinterpret_cast<f32 (*)[18][4]>(pTempGranules[ch]));
        mpLoadedPrevBlockX4 = mpPrevBlockX4;
        Hybrid(ch, gr, reinterpret_cast<f32 (*)[18][4]>(pTempGranules[ch]));

        mpPolySynthWork = mpPolySynthHistory;
        if (mResetSynthRequired)
        {
            ResetSynth();
            mResetSynthRequired = 0;
        }

        FrequencyInversionX4(reinterpret_cast<f32 (*)[18][4]>(pTempGranules[ch]));
        ReorderForFPolySynth(reinterpret_cast<f32 (*)[18][4]>(pTempGranules[ch]), reinterpret_cast<f32 (*)[32]>(pTempGranules[2]));

        f32 *pBand = pTempGranules[2];
        for (s32 i = 0; i < 18; ++i)
        {
            PolySynth(ch, pOutputSamplesLocal[ch], pBand);
            pOutputSamplesLocal[ch] += 32;
            pBand += 32;
        }
    }

    const s32 bits = GetBitPos() & 7;
    if (bits)
        GetBits(8 - bits);
    miFrameSize = GetBitPos() / 8;
    return 0;
}

} // namespace core
} // namespace audio
} // namespace rw
