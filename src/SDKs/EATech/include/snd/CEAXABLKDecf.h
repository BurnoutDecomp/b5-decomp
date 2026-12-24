#ifndef SDKS_EATECH_SND_CEAXABLKDECF_H
#define SDKS_EATECH_SND_CEAXABLKDECF_H

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndmix.h"

// ============================================================================
// SDKs/EATech/include/snd/CEAXABLKDecf.h
//
// The EA-XA block decoder of the SND library. The types, member names and signatures are the X360 audio PDB's
// (MXAPACKETF, EAXAVARSF, CEAXABLKDecf); ARTIST's displacements agree with every offset below.
// ============================================================================

namespace Snd
{
    // The block decoder's cursor: samples still to decode, the two previous outputs, input and output.
    struct MXAPACKETF
    {
        int numframes;
        float sample1;
        float sample2;
        unsigned char* psrc;
        float* pdst;
    };

    // The stream's state: samples left over from the last block, samples still to emit, and the block they come from.
    struct EAXAVARSF
    {
        int residual;
        int numsamples;
        int sampledatasize;
        float* presidue;
        float xablockprev[2];   // the two outputs before the block, which decodexac writes at pdst[-2] and pdst[-1]
        float xablock[30];
    };

    class CEAXABLKDecf
    {
    public:
        // The decoders come from the library's allocator hooks (ARTIST 0x83277830 / 0x83277834).
        static void* operator new(size_t size) { return CODANew(size); }
        static void operator delete(void* pObject) { CODADelete(pObject); }

        CEAXABLKDecf()
        {
            xav.sampledatasize = 0;
            xav.numsamples = 0;
            xav.residual = 0;
            xap.sample1 = 0.0f;
            xap.sample2 = 0.0f;
        }

        int Feed(void* pSampleData, int sampleDataSize, int numSamples)
        {
            if (!pSampleData)
                return -1;
            if (xav.numsamples != 0)
                return -1;
            xav.numsamples = numSamples;
            xav.sampledatasize = sampleDataSize;
            xap.psrc = static_cast<unsigned char*>(pSampleData);
            return 0;
        }

        // ARTIST 0x82B80978.
        int Decode(float* pDstBuf[], int numSamples);

    private:
        void (*decodexa)(MXAPACKETF* xap);   // 0x00
        EAXAVARSF xav;                       // 0x04
        MXAPACKETF xap;                      // 0x94
    };

    // Decode an uncompressed block (0xEE, two history samples, 28 samples, all big-endian shorts).
    void process_raw_block(MXAPACKETF* pxap);

    // Decode blocks of 28 samples until numframes is used up: raw blocks (above) or 15-byte ADPCM blocks, a header byte
    // (high nibble the predictor, low nibble the shift) and 14 bytes of two residuals each.
    void decodexac(MXAPACKETF* xap);
} // namespace Snd

#endif // SDKS_EATECH_SND_CEAXABLKDECF_H
