// ============================================================================
// SDKs/EATech/include/snd/CEAXABLKDecf.cpp
//
// The EA-XA block decoder of the SND library: the raw block, the ADPCM block loop and the class's Decode. The function,
// parameter, type and table names are the X360 audio PDB's; the tables are read from ARTIST's image.
// ============================================================================

#include "SDKs/EATech/include/snd/CEAXABLKDecf.h"
#include <cstddef>

namespace Snd
{
    // The predictors: the first row weights the previous output, the second the one before it.
    float xafilterf[2][4] =
    {
        { 0.0f, 0.9375f, 1.796875f, 1.53125f },
        { 0.0f, 0.0f, -0.8125f, -0.859375f },
    };

    // The scaled residuals: one row per shift, one entry per signed four-bit code.
    float xatablef[16][16] =
    {
        { 0.0f, 4096.0f, 8192.0f, 12288.0f, 16384.0f, 20480.0f, 24576.0f, 28672.0f,
          -32768.0f, -28672.0f, -24576.0f, -20480.0f, -16384.0f, -12288.0f, -8192.0f, -4096.0f },
        { 0.0f, 2048.0f, 4096.0f, 6144.0f, 8192.0f, 10240.0f, 12288.0f, 14336.0f,
          -16384.0f, -14336.0f, -12288.0f, -10240.0f, -8192.0f, -6144.0f, -4096.0f, -2048.0f },
        { 0.0f, 1024.0f, 2048.0f, 3072.0f, 4096.0f, 5120.0f, 6144.0f, 7168.0f,
          -8192.0f, -7168.0f, -6144.0f, -5120.0f, -4096.0f, -3072.0f, -2048.0f, -1024.0f },
        { 0.0f, 512.0f, 1024.0f, 1536.0f, 2048.0f, 2560.0f, 3072.0f, 3584.0f,
          -4096.0f, -3584.0f, -3072.0f, -2560.0f, -2048.0f, -1536.0f, -1024.0f, -512.0f },
        { 0.0f, 256.0f, 512.0f, 768.0f, 1024.0f, 1280.0f, 1536.0f, 1792.0f,
          -2048.0f, -1792.0f, -1536.0f, -1280.0f, -1024.0f, -768.0f, -512.0f, -256.0f },
        { 0.0f, 128.0f, 256.0f, 384.0f, 512.0f, 640.0f, 768.0f, 896.0f,
          -1024.0f, -896.0f, -768.0f, -640.0f, -512.0f, -384.0f, -256.0f, -128.0f },
        { 0.0f, 64.0f, 128.0f, 192.0f, 256.0f, 320.0f, 384.0f, 448.0f,
          -512.0f, -448.0f, -384.0f, -320.0f, -256.0f, -192.0f, -128.0f, -64.0f },
        { 0.0f, 32.0f, 64.0f, 96.0f, 128.0f, 160.0f, 192.0f, 224.0f,
          -256.0f, -224.0f, -192.0f, -160.0f, -128.0f, -96.0f, -64.0f, -32.0f },
        { 0.0f, 16.0f, 32.0f, 48.0f, 64.0f, 80.0f, 96.0f, 112.0f,
          -128.0f, -112.0f, -96.0f, -80.0f, -64.0f, -48.0f, -32.0f, -16.0f },
        { 0.0f, 8.0f, 16.0f, 24.0f, 32.0f, 40.0f, 48.0f, 56.0f,
          -64.0f, -56.0f, -48.0f, -40.0f, -32.0f, -24.0f, -16.0f, -8.0f },
        { 0.0f, 4.0f, 8.0f, 12.0f, 16.0f, 20.0f, 24.0f, 28.0f,
          -32.0f, -28.0f, -24.0f, -20.0f, -16.0f, -12.0f, -8.0f, -4.0f },
        { 0.0f, 2.0f, 4.0f, 6.0f, 8.0f, 10.0f, 12.0f, 14.0f,
          -16.0f, -14.0f, -12.0f, -10.0f, -8.0f, -6.0f, -4.0f, -2.0f },
        { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f,
          -8.0f, -7.0f, -6.0f, -5.0f, -4.0f, -3.0f, -2.0f, -1.0f },
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
          0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
          0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
          0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    };

    // ARTIST 0x82B80758. The PDB's local `temp` takes each big-endian short byte by byte (0x82B80784..0x82B80790).
    void process_raw_block(MXAPACKETF* pxap)
    {
        short temp;
        if (*pxap->psrc == 0xEE)
        {
            ++pxap->psrc;

            {
                const unsigned char* psrc = pxap->psrc;
                reinterpret_cast<unsigned char*>(&temp)[0] = psrc[0];
                reinterpret_cast<unsigned char*>(&temp)[1] = psrc[1];
                pxap->psrc += 2;
                pxap->sample1 = static_cast<float>(temp);
            }

            {
                const unsigned char* psrc = pxap->psrc;
                reinterpret_cast<unsigned char*>(&temp)[0] = psrc[0];
                reinterpret_cast<unsigned char*>(&temp)[1] = psrc[1];
                pxap->psrc += 2;
                pxap->sample2 = static_cast<float>(temp);
            }

            for (int i = 0; i < 28; ++i)
            {
                const unsigned char* psrc = pxap->psrc;
                reinterpret_cast<unsigned char*>(&temp)[0] = psrc[0];
                reinterpret_cast<unsigned char*>(&temp)[1] = psrc[1];
                *pxap->pdst = static_cast<float>(temp);
                pxap->psrc += 2;
                ++pxap->pdst;
            }
        }
    }

    // ARTIST 0x82B80828.
    void decodexac(MXAPACKETF* xap)
    {
        unsigned char* psrc = xap->psrc;
        xap->pdst[-2] = xap->sample2;
        xap->pdst[-1] = xap->sample1;
        while (xap->numframes > 0)
        {
            if (*psrc == 0xEE)
            {
                process_raw_block(xap);
                xap->numframes -= 28;
            }
            else
            {
                // One index for both nibbles of the header byte (the name is ours): ARTIST gives them one register rank,
                // 0x82B808A4 .. 0x82B808C0.
                int index = *xap->psrc >> 4;
                xap->numframes -= 28;
                const float c1 = xafilterf[0][index];
                const float c2 = xafilterf[1][index];
                index = *xap->psrc++ & 0xF;
                for (int i = 0; i < 14; ++i)
                {
                    const int hi = xap->psrc[i] >> 4;
                    const int lo = xap->psrc[i] & 0xF;
                    xap->pdst[0] = xap->pdst[-2] * c2 + xatablef[index][hi] + xap->pdst[-1] * c1;
                    xap->pdst[1] = xap->pdst[-1] * c2 + xatablef[index][lo] + xap->pdst[0] * c1;
                    xap->pdst += 2;
                }
                xap->psrc += 14;

                xap->sample2 = xap->pdst[-2];
                xap->sample1 = xap->pdst[-1];
            }
            psrc = xap->psrc;
        }
    }

    CGS_STATIC_ASSERT((sizeof(EAXAVARSF) == 0x90), "PDB EAXAVARSF");
    CGS_STATIC_ASSERT((offsetof(EAXAVARSF, xablock) == 0x18), "PDB EAXAVARSF::xablock");
    CGS_STATIC_ASSERT((sizeof(MXAPACKETF) == 0x14), "PDB MXAPACKETF");
    CGS_STATIC_ASSERT((sizeof(CEAXABLKDecf) == 0xA8), "PDB CEAXABLKDecf");

    // ARTIST 0x82B80978. First the samples left of the last block, then whole blocks straight into the destination, then
    // a last partial block through xav.xablock, whose rest stays for the next call.
    int CEAXABLKDecf::Decode(float* pDstBuf[], int numSamples)
    {
        int total = 0;
        xap.pdst = *pDstBuf;
        if (xav.numsamples == 0)
            return 0;

        int frames = numSamples < xav.numsamples ? numSamples : xav.numsamples;
        if (xav.residual)
        {
            int count = xav.residual;
            if (count > frames)
                count = frames;
            for (int i = 0; i < count; ++i)
            {
                *xap.pdst = *xav.presidue;
                ++xap.pdst;
                ++xav.presidue;
            }
            frames -= count;
            total = count;
            xav.numsamples -= count;
            xav.residual -= count;
        }

        const int whole = frames / 28 * 28;
        const int rest = frames - whole;
        xap.numframes = whole;
        if (whole > 0)
        {
            decodexac(&xap);
            xav.numsamples -= whole;
            total += whole;
        }

        if (rest > 0)
        {
            float* pdst = xap.pdst;
            xap.pdst = &xav.xablock[2];
            xap.numframes = rest;
            decodexac(&xap);
            xav.numsamples -= rest;
            xav.residual = -xap.numframes;
            xav.presidue = &xap.pdst[xap.numframes];
            xap.pdst -= 28;
            for (int i = 0; i < rest; ++i)
                pdst[i] = xap.pdst[i];
            total += rest;
        }

        if (xav.numsamples <= 0)
            xav.residual = 0;
        return total;
    }
} // namespace Snd
