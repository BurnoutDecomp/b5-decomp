// rw::audio::core::HELPER_CEALayer3: the bitstream half of the older EALayer3 decoder (granule side information, scale factors,
// frame header, open). The twins of EALayer3Core's functions (EALayer3Core.cpp) on this class's layout.

#include "rw/audio/core/HELPER_CEALayer3.h"
#include "rw/audio/core/PlugIn.h" // System

namespace rw
{
namespace audio
{
namespace core
{

// ARTIST 0x82B87358
bool HELPER_CEALayer3::GetSideInfo(u32 gr)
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
            HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];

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
            HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][0];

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

// ARTIST 0x82B87850
void HELPER_CEALayer3::GetScaleFactors(s32 ch, s32 gr)
{
    HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    HELPER_Layer3ScaleFactors *pScaleFac = &mScaleFactors[ch];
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

// ARTIST 0x82B88228
void HELPER_CEALayer3::GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf)
{
    u32 new_slen[4] = { 0 };
    const u32 mode_ext = mucModeExtension;
    u32 blocktypenumber;
    u32 blocknumber = 0;
    HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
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

// ARTIST 0x82B884D0
void HELPER_CEALayer3::GetLsfScaleFactors(s32 ch, s32 gr)
{
    u8 scaleFacBuf[54];
    HELPER_GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    HELPER_Layer3ScaleFactors *pScaleFac = &mScaleFactors[ch];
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

// ARTIST 0x82B88650
s32 HELPER_CEALayer3::ProcessHeader(u32 hdr)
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
        mucSampleRateIndex2 = sampleRateIndex + (mucIsLsf ? 0 : 3);
    }
    mucChannelCount = mucMode == 3 ? 1 : 2;
    muSampleRate = muSampleRateCopy = sSampleRateTable[mucSampleRateIndex];

    return 0;
}

// ARTIST 0x82B88718
s32 HELPER_CEALayer3::Open(u8 *mybuf)
{
    if (mucIsOpen)
        Close();

    mpBitPointer = mybuf;
    mpDataStart = mybuf;
    mucIsOpen = 1;

    if (ProcessHeader(mpBitPointer[0]) == -1)
        return -1;
    if (OpenSynth() < 0)
        return -1;

    if (!mpDecodedFrame)
    {
        muFrameSamples = 576;
        mpDecodedFrame = static_cast<f32 *>(
            System::GetInstance()->Alloc(mucChannelCount * 2304, "EaLayer3DecodedFrame", 16, 0));
        if (!mpDecodedFrame)
            return -1;
    }

    mucBandOffset[0] = 1;
    mucBandOffset[1] = 1;
    mpFrameStart = mpBitPointer;
    muBitBuffer = 0;
    miBitsAvailable = 0;
    return 0;
}

} // namespace core
} // namespace audio
} // namespace rw
