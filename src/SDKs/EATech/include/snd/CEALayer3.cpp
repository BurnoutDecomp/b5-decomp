// Snd::CEALayer3: the bitstream half of the SND API's EALayer3 decoder (granule side information, scale factors,
// Huffman decoding) and the granule decoder over it.

#include "CEALayer3.h"
#include "EALayer3Reorder.h"
#include "sndmix.h" // CODANew

#include <cstring>

namespace Snd
{

#include "CMpegHuffmanTables.inl"

// The big-values trees by table number (0x8214D548).
const HuffTable CMpegLayer3Base::sHuffTables[32] =
{
    { 0 }, { gHuffTable1 }, { gHuffTable2 }, { gHuffTable3 },
    { 0 }, { gHuffTable5 }, { gHuffTable6 }, { gHuffTable7 },
    { gHuffTable8 }, { gHuffTable9 }, { gHuffTable10 }, { gHuffTable11 },
    { gHuffTable12 }, { gHuffTable13 }, { 0 }, { gHuffTable15 },
    { gHuffTable16 }, { gHuffTable16 }, { gHuffTable16 }, { gHuffTable16 },
    { gHuffTable16 }, { gHuffTable16 }, { gHuffTable16 }, { gHuffTable16 },
    { gHuffTable24 }, { gHuffTable24 }, { gHuffTable24 }, { gHuffTable24 },
    { gHuffTable24 }, { gHuffTable24 }, { gHuffTable24 }, { gHuffTable24 },
};

// The escape bits by table number (0x8214D5C8).
const u8 CMpegLayer3Base::sHuffTableLinearBits[32] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 2, 3, 4, 6, 8, 10, 13, 4, 5, 6, 7, 8, 9, 11, 13,
};

// The count1 tables (0x8214D688).
const HuffCountTable CMpegLayer3Base::sHuffCountTables[2] =
{
    { gHuffTableCount0, 6, 26 },
    { gHuffTableCount1, 4, 28 },
};

// The scale-factor bit lengths (0x8214D698) and the LSF scale-factor counts (0x8214D6B8).
const char CEALayer3::slen[2][16] =
{
    { 0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4 },
    { 0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3 },
};

const u8 CEALayer3::sNumSfbBlock[6][3][4] =
{
    { { 6, 5, 5, 5 }, { 9, 9, 9, 9 }, { 6, 9, 9, 9 } },
    { { 6, 5, 7, 3 }, { 9, 9, 12, 6 }, { 6, 9, 12, 6 } },
    { { 11, 10, 0, 0 }, { 18, 18, 0, 0 }, { 15, 18, 0, 0 } },
    { { 7, 7, 7, 0 }, { 12, 12, 12, 0 }, { 6, 15, 12, 0 } },
    { { 6, 6, 6, 3 }, { 12, 9, 9, 6 }, { 6, 12, 9, 6 } },
    { { 8, 8, 5, 0 }, { 15, 12, 9, 0 }, { 6, 18, 9, 0 } },
};

// The dequantisation gains (0x8214D718),
// 2^((45 - i) / 4), i = 0..255. Dequantize reads them through spTwoToNegativeQuarterPower2, two entries per
// scale-factor step.
const f32 CMpegLayer3Base::sTwoToNegativeQuarterPower[256] =
{
    2435.496f, 2048.0f, 1722.1559f, 1448.1547f, 1217.748f, 1024.0f, 861.07794f, 724.07733f,
    608.874f, 512.0f, 430.53897f, 362.03867f, 304.437f, 256.0f, 215.26949f, 181.01933f,
    152.2185f, 128.0f, 107.63474f, 90.50967f, 76.10925f, 64.0f, 53.81737f, 45.254833f,
    38.054626f, 32.0f, 26.908686f, 22.627417f, 19.027313f, 16.0f, 13.454343f, 11.313708f,
    9.513657f, 8.0f, 6.7271714f, 5.656854f, 4.7568283f, 4.0f, 3.3635857f, 2.828427f,
    2.3784142f, 2.0f, 1.6817929f, 1.4142135f, 1.1892071f, 1.0f, 0.8408964f, 0.70710677f,
    0.59460354f, 0.5f, 0.4204482f, 0.35355338f, 0.29730177f, 0.25f, 0.2102241f, 0.17677669f,
    0.14865088f, 0.125f, 0.10511205f, 0.088388346f, 0.07432544f, 0.0625f, 0.052556027f, 0.044194173f,
    0.03716272f, 0.03125f, 0.026278013f, 0.022097087f, 0.01858136f, 0.015625f, 0.013139007f, 0.011048543f,
    0.00929068f, 0.0078125f, 0.0065695033f, 0.0055242716f, 0.00464534f, 0.00390625f, 0.0032847517f, 0.0027621358f,
    0.00232267f, 0.001953125f, 0.0016423758f, 0.0013810679f, 0.001161335f, 0.0009765625f, 0.0008211879f, 0.00069053395f,
    0.0005806675f, 0.00048828125f, 0.00041059396f, 0.00034526698f, 0.00029033376f, 0.00024414062f, 0.00020529698f, 0.00017263349f,
    0.00014516688f, 0.00012207031f, 0.00010264849f, 8.6316744e-05f, 7.258344e-05f, 6.1035156e-05f, 5.1324245e-05f, 4.3158372e-05f,
    3.629172e-05f, 3.0517578e-05f, 2.5662122e-05f, 2.1579186e-05f, 1.814586e-05f, 1.5258789e-05f, 1.2831061e-05f, 1.0789593e-05f,
    9.07293e-06f, 7.6293945e-06f, 6.4155306e-06f, 5.3947965e-06f, 4.536465e-06f, 3.8146973e-06f, 3.2077653e-06f, 2.6973983e-06f,
    2.2682325e-06f, 1.9073486e-06f, 1.6038827e-06f, 1.3486991e-06f, 1.1341162e-06f, 9.536743e-07f, 8.019413e-07f, 6.7434956e-07f,
    5.670581e-07f, 4.7683716e-07f, 4.0097066e-07f, 3.3717478e-07f, 2.8352906e-07f, 2.3841858e-07f, 2.0048533e-07f, 1.6858739e-07f,
    1.4176453e-07f, 1.1920929e-07f, 1.00242666e-07f, 8.4293696e-08f, 7.0882265e-08f, 5.9604645e-08f, 5.0121333e-08f, 4.2146848e-08f,
    3.5441133e-08f, 2.9802322e-08f, 2.5060666e-08f, 2.1073424e-08f, 1.7720566e-08f, 1.4901161e-08f, 1.2530333e-08f, 1.0536712e-08f,
    8.860283e-09f, 7.450581e-09f, 6.2651666e-09f, 5.268356e-09f, 4.4301416e-09f, 3.7252903e-09f, 3.1325833e-09f, 2.634178e-09f,
    2.2150708e-09f, 1.8626451e-09f, 1.5662917e-09f, 1.317089e-09f, 1.1075354e-09f, 9.313226e-10f, 7.831458e-10f, 6.585445e-10f,
    5.537677e-10f, 4.656613e-10f, 3.915729e-10f, 3.2927225e-10f, 2.7688385e-10f, 2.3283064e-10f, 1.9578646e-10f, 1.6463612e-10f,
    1.3844192e-10f, 1.1641532e-10f, 9.789323e-11f, 8.231806e-11f, 6.922096e-11f, 5.820766e-11f, 4.8946614e-11f, 4.115903e-11f,
    3.461048e-11f, 2.910383e-11f, 2.4473307e-11f, 2.0579516e-11f, 1.730524e-11f, 1.4551915e-11f, 1.22366535e-11f, 1.0289758e-11f,
    8.65262e-12f, 7.275958e-12f, 6.1183268e-12f, 5.144879e-12f, 4.32631e-12f, 3.637979e-12f, 3.0591634e-12f, 2.5724394e-12f,
    2.163155e-12f, 1.8189894e-12f, 1.5295817e-12f, 1.2862197e-12f, 1.0815775e-12f, 9.094947e-13f, 7.6479085e-13f, 6.4310986e-13f,
    5.4078877e-13f, 4.5474735e-13f, 3.8239542e-13f, 3.2155493e-13f, 2.7039438e-13f, 2.2737368e-13f, 1.9119771e-13f, 1.6077747e-13f,
    1.3519719e-13f, 1.1368684e-13f, 9.5598856e-14f, 8.038873e-14f, 6.7598596e-14f, 5.684342e-14f, 4.7799428e-14f, 4.0194366e-14f,
    3.3799298e-14f, 2.842171e-14f, 2.3899714e-14f, 2.0097183e-14f, 1.6899649e-14f, 1.4210855e-14f, 1.1949857e-14f, 1.00485916e-14f,
    8.4498245e-15f, 7.1054274e-15f, 5.9749285e-15f, 5.0242958e-15f, 4.2249122e-15f, 3.5527137e-15f, 2.9874642e-15f, 2.5121479e-15f,
    2.1124561e-15f, 1.7763568e-15f, 1.4937321e-15f, 1.2560739e-15f, 1.0562281e-15f, 8.881784e-16f, 7.4686606e-16f, 6.2803697e-16f,
    5.2811403e-16f, 4.440892e-16f, 3.7343303e-16f, 3.1401849e-16f, 2.6405702e-16f, 2.220446e-16f, 1.8671652e-16f, 1.5700924e-16f,
};

#include "CMpegToPowerOf4over3.inl"

// ARTIST 0x82B74D40
bool CEALayer3::GetSideInfo(u32 gr)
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
            pGranuleInfo->scaleFacCompress = (muBitBuffer >> 11) & 15;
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

// ARTIST 0x82B75230
void CEALayer3::GetScaleFactors(s32 ch, s32 gr)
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

// ARTIST 0x82B75B18
void CEALayer3::GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf)
{
    u32 new_slen[4];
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

// ARTIST 0x82B75DA8
void CEALayer3::GetLsfScaleFactors(s32 ch, s32 gr)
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

// ARTIST 0x82B75F28
void CEALayer3::DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start)
{
    s32 region1Start;
    s32 region2Start;

    const GranuleInfo *pGranuleInfo = &mGranuleInfo[ch][gr];
    const s32 part2_3_end = part2_start + pGranuleInfo->part2And3Length;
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

    s32 i;
    for (i = 0; i < bigValues; i += 2)
    {
        s32 tableIndex;
        if (i < region1Start)
            tableIndex = mGranuleInfo[ch][gr].tableSelect[0];
        else if (i < region2Start)
            tableIndex = mGranuleInfo[ch][gr].tableSelect[1];
        else
            tableIndex = mGranuleInfo[ch][gr].tableSelect[2];

        const HuffTable *pHuffTable = &sHuffTables[tableIndex];
        const s32 linearBits = sHuffTableLinearBits[tableIndex];

        if (pHuffTable->pEntries)
        {
            LoadBitRegister();

            const s16 *pEntry = pHuffTable->pEntries;
            s32 y;
            while ((y = *pEntry) < 0)
            {
                ++pEntry;
                if (static_cast<s32>(muBitBuffer) < 0)
                    pEntry -= y;
                muBitBuffer <<= 1;
                --miBitsAvailable;
            }

            s32 x = y >> 4;
            y &= 15;

            if (x == 15 && linearBits)
                x += GetBits(linearBits);

            if (x)
            {
                if (static_cast<s32>(muBitBuffer) < 0)
                    output[i] = sToPowerOf4over3[x] * negativeGlobalGain;
                else
                    output[i] = sToPowerOf4over3[x] * globalGain;

                --miBitsAvailable;
                muBitBuffer <<= 1;
            }
            else
            {
                output[i] = 0.0f;
            }

            if (y == 15 && linearBits)
                y += GetBits(linearBits);

            if (y)
            {
                if (static_cast<s32>(muBitBuffer) < 0)
                    output[i + 1] = sToPowerOf4over3[y] * negativeGlobalGain;
                else
                    output[i + 1] = sToPowerOf4over3[y] * globalGain;

                --miBitsAvailable;
                muBitBuffer <<= 1;
            }
            else
            {
                output[i + 1] = 0.0f;
            }

        }
        else
        {
            output[i] = 0.0f;
            output[i + 1] = 0.0f;
        }
    }

    const HuffCountTable *pCountTable = &sHuffCountTables[mGranuleInfo[ch][gr].count1TableSelect];
    s32 bitPos = GetBitPos();
    while (bitPos < part2_3_end && i < 576)
    {
        LoadBitRegister();

        const HuffEntry *pEntry = &pCountTable->pEntries[muBitBuffer >> pCountTable->maxCodeShifter];
        miBitsAvailable -= pEntry->length;
        muBitBuffer <<= pEntry->length;

        if (pEntry->value & 8)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[i] = negativeGlobalGain;
            else
                output[i] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[i] = 0.0f;
        }

        if (pEntry->value & 4)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[i + 1] = negativeGlobalGain;
            else
                output[i + 1] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[i + 1] = 0.0f;
        }

        if (pEntry->value & 2)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[i + 2] = negativeGlobalGain;
            else
                output[i + 2] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[i + 2] = 0.0f;
        }

        if (pEntry->value & 1)
        {
            if (static_cast<s32>(muBitBuffer) < 0)
                output[i + 3] = negativeGlobalGain;
            else
                output[i + 3] = globalGain;
            muBitBuffer <<= 1;
            --miBitsAvailable;
        }
        else
        {
            output[i + 3] = 0.0f;
        }

        i += 4;
        bitPos = GetBitPos();
    }

    if (bitPos > part2_3_end)
    {
        RewindBits(bitPos - part2_3_end);
        i -= 4;
    }

    bitPos = GetBitPos();
    if (bitPos < part2_3_end)
        GetBits(part2_3_end - bitPos);

    if (i < 576)
        std::memset(&output[i], 0, (576 - i) * sizeof(f32));
}

// ARTIST 0x82B76458
s32 CEALayer3::ProcessHeader(u32 hdr)
{
    const u32 version = (hdr >> 6) & 3;
    const u32 sampleRateIndex = (hdr >> 4) & 3;

    mucModeExtension = hdr & 3;
    mucMode = (hdr >> 2) & 3;
    mucLayerValue = 3;
    mucVersionLowBit = version & 1;
    mucIsMpeg25 = version == 0;
    mucIsLsf = version != 3;
    if (mucIsMpeg25)
    {
        mucSampleRateIndex = sfreq = sampleRateIndex + 6;
    }
    else
    {
        mucSampleRateIndex = sampleRateIndex + mucIsLsf * 3;
        sfreq = sampleRateIndex + (mucIsLsf ? 3 : 0);
    }
    mucChannelCount = mucMode == 3 ? 1 : 2;
    muSampleRate = muSampleRateCopy = sSampleRateTable[mucSampleRateIndex];

    return 0;
}

// ARTIST 0x82B76520
s32 CEALayer3::Open(void *mybuf, s32)
{
    if (mucIsOpen)
        Close();

    mpBitPointer = static_cast<u8 *>(mybuf);
    mpStreamStart = static_cast<u8 *>(mybuf);
    mucIsOpen = 1;

    if (ProcessHeader(mpBitPointer[0]) == -1)
        return -1;
    OpenSynth();

    if (!mpDecodedFrame)
    {
        miDecodeSize = mucChannelCount * 2304;
        mpDecodedFrame = static_cast<f32 *>(CODANew(miDecodeSize));
    }

    mBandOffset[0] = 1;
    mBandOffset[1] = 1;
    mpFrameStart = mpBitPointer;
    muBitBuffer = 0;
    miBitsAvailable = 0;
    return 0;
}

// ARTIST 0x82B7E7A8
s32 CEALayer3::DecodeMono(f32 *pOutputSamples)
{
    struct TempMemory
    {
        s32 temp2304Bytes[2][576];
    };

    Layer3Temp layer3Temp;
    TempMemory tempMemory;
    f32 *pTemp0 = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[0]);
    f32 *pTemp1 = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[1]);

    mpTemp = &layer3Temp;

    const s32 gr = GetBits(1);
    GetSideInfo(gr);

    const s32 part2_start = GetBitPos();
    if (mucVersionLowBit == 1)
        GetScaleFactors(0, gr);
    else
        GetLsfScaleFactors(0, gr);

    DecodeHuffman(0, gr, pTemp0, part2_start);
    Dequantize(0, gr, pTemp0);

    const GranuleInfo *pGranuleInfo = &mGranuleInfo[0][gr];
    if (pGranuleInfo->windowSwitchingFlag && pGranuleInfo->blockType == 2)
    {
        Reorder(0, gr, pTemp0, pTemp1);
        pTemp0 = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[1]);
        pTemp1 = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[0]);
    }

    AntiAlias(0, gr, pTemp0);
    ReorderForVectoring(pTemp0, reinterpret_cast<f32 (*)[18][4]>(pTemp1));
    Hybrid(0, gr, reinterpret_cast<f32 (*)[18][4]>(pTemp1));
    FrequencyInversionX4(reinterpret_cast<f32 (*)[18][4]>(pTemp1));

    if (!MPEGuse_MMX)
    {
        ReorderForFPolySynth(reinterpret_cast<f32 (*)[18][4]>(pTemp1), reinterpret_cast<f32 (*)[32]>(pTemp0));
        f32 *pBand = pTemp0;
        for (s32 i = 0; i < 18; ++i)
        {
            PolySynth(0, pOutputSamples, pBand);
            pOutputSamples += 32;
            pBand += 32;
        }
    }

    const s32 bits = GetBitPos() & 7;
    if (bits)
        GetBits(8 - bits);
    miFrameSize = GetBitPos() / 8;
    return 0;
}

// ARTIST 0x82B7E958
s32 CEALayer3::DecodeStereo(f32 *pOutputSamples)
{
    struct TempMemory
    {
        s32 temp2304Bytes[3][576];
    };

    Layer3Temp layer3Temp;
    TempMemory tempMemory;
    f32 *p2304Bytes[3];

    p2304Bytes[0] = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[0]);
    p2304Bytes[1] = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[1]);
    p2304Bytes[2] = reinterpret_cast<f32 *>(tempMemory.temp2304Bytes[2]);

    mpTemp = &layer3Temp;

    const s32 gr = GetBits(1);
    GetSideInfo(gr);

    for (u32 ch = 0; ch < mucChannelCount; ++ch)
    {
        const s32 part2_start = GetBitPos();
        if (mucVersionLowBit == 1)
            GetScaleFactors(ch, gr);
        else
            GetLsfScaleFactors(ch, gr);

        DecodeHuffman(ch, gr, p2304Bytes[ch], part2_start);
        Dequantize(ch, gr, p2304Bytes[ch]);
    }

    Stereo(gr, reinterpret_cast<f32 (*)[32][18]>(tempMemory.temp2304Bytes[0]));

    for (u32 ch = 0; ch < mucChannelCount; ++ch)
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
        Hybrid(ch, gr, reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]));
        FrequencyInversionX4(reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]));

        if (!MPEGuse_MMX)
        {
            ReorderForFPolySynth(reinterpret_cast<f32 (*)[18][4]>(p2304Bytes[ch]), reinterpret_cast<f32 (*)[32]>(p2304Bytes[2]));
            f32 *pBand = p2304Bytes[2];
            for (s32 i = 0; i < 18; ++i)
            {
                PolySynth(ch, pOutputSamples, pBand);
                pOutputSamples += 32;
                pBand += 32;
            }
        }
    }

    const s32 bits = GetBitPos() & 7;
    if (bits)
        GetBits(8 - bits);
    miFrameSize = GetBitPos() / 8;
    return 0;
}

// ARTIST 0x82B7EB98
s32 CEALayer3::Decode()
{
    mpStreamStart = mpBitPointer;
    ProcessHeader(GetBits(8));

    if (mucChannelCount == 1)
        return DecodeMono(mpDecodedFrame);
    else
        return DecodeStereo(mpDecodedFrame);
}

// ARTIST 0x82B80AF8
CEALayer3::~CEALayer3()
{
    if (mpDecodedFrame)
        CODADelete(mpDecodedFrame);
}

} // namespace Snd
