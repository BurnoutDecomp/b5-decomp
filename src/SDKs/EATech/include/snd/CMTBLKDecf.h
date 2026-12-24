#ifndef SDKS_EATECH_SND_CMTBLKDECF_H
#define SDKS_EATECH_SND_CMTBLKDECF_H

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndmix.h"
#include <cstring>

// ============================================================================
// SDKs/EATech/include/snd/CMTBLKDecf.h
//
// EATech "Snd" MicroTalk (MT) block decoder. This header homes the LSB-first bit
// reader the MT decoder walks its coded block with, the free helpers that consume
// bits from it, the per-frame decode path and the CMTBLKDecf decoder object:
//
//   - Snd::discardbits          drop bits from the reader
//   - Snd::getbits              pull bits from the reader
//   - Snd::readsamples          entropy-decode one 108-sample excitation subframe
//   - Snd::decodemut            decode one 432-sample frame into the window
//   - Snd::CMTBLKDecf::Feed / Decode / initmut
//
// All of them are defined in CMTBLKDecf.cpp. The codebook, dequantiser and
// reflection-coefficient tables those bodies index are dumped from the image
// into that file.
//
// The types, member names and signatures are the X360 audio PDB's (UTALKSTATE_CODA, MTFSTATE, CMTBLKDecf); ARTIST's
// displacements in Feed / Decode / initmut / decodemut agree with every offset below. The class has no vtable.
// ============================================================================

namespace Snd
{
    // The decoder's state. The bit reader is LSB first: dataptr is the next input byte, shiftreg the accumulator and
    // bitcount the number of valid bits in it.
    struct UTALKSTATE_CODA
    {
        unsigned char* dataptr;      // 0x000
        unsigned int shiftreg;       // 0x004
        int bitcount;                // 0x008
        int mode;                    // 0x00C  getbits(1): decimated (two-phase) excitation
        int voicing_threshold;       // 0x010  32 - getbits(4)
        float stepval[64];           // 0x014  geometric excitation gain table
        float coeff[12];             // 0x114  current reflection coefficients
        float output[12];            // 0x144  synthesis filter history (a ring)
        float history[324];          // 0x174  excitation history; data follows it, and the predictor reads across both
        float data[432];             // 0x684  the decoded frame
    };

    // What a filter saves and restores between two packets of a stream.
    struct MTFSTATE
    {
        unsigned int shiftreg;
        unsigned int bufframes;
        int doWholeInit;
    };

    // Drop count bits from the accumulator, pulling one more byte in when fewer than eight are left.
    void discardbits(UTALKSTATE_CODA* state, int count);

    // Take count (0..8) bits out of the low end of the accumulator.
    unsigned int getbits(UTALKSTATE_CODA* state, int count);

    // Decode one 108-sample excitation subframe into every step-th sample.
    void readsamples(UTALKSTATE_CODA* state, int voiced, float* sample, int step);

    // Decode the next 432-sample frame into state->data.
    void decodemut(UTALKSTATE_CODA* state);

    // The MicroTalk coded-block decoder: Feed() hands it a coded block, Decode() copies decoded samples out of the
    // state's frame and decodes the next frame whenever it is used up.
    class CMTBLKDecf
    {
    public:
        // The decoders come from the library's allocator hooks (ARTIST 0x83277830 / 0x83277834).
        static void* operator new(size_t size) { return CODANew(size); }
        static void operator delete(void* pObject) { CODADelete(pObject); }

        CMTBLKDecf()
        {
            mbufframes = 0;
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mRawframes = 0;
            mOffset = 0;
            mdoWholeInit = 0;
            mHasPCMData = 0;
            mCodecVersion = 1;
        }

        // ARTIST 0x82B7A3B8.
        int Feed(void* pSampleData, int sampleDataSize, int numSamples);
        // ARTIST 0x82B84F28.
        int Decode(float* pDstBuf[], int numSamples);

        MTFSTATE GetState()
        {
            MTFSTATE state;
            state.shiftreg = mutstate.shiftreg;
            state.doWholeInit = mdoWholeInit;
            state.bufframes = mbufframes;
            return state;
        }

        // The PDB's second parameter is unused.
        void SetState(MTFSTATE* pstate, int ignoresamples)
        {
            (void)ignoresamples;
            mutstate.shiftreg = pstate->shiftreg;
            mdoWholeInit = pstate->doWholeInit;
            mbufframes = pstate->bufframes;
        }

        // Every caller's version becomes 1 (the PDB build's body stores the constant; so does ARTIST 0x82B8585C).
        void SetCodecVersion(int codecversion)
        {
            (void)codecversion;
            mCodecVersion = 1;
        }

    private:
        void initmut(unsigned char* src, UTALKSTATE_CODA* state, int doWholeInit);

        UTALKSTATE_CODA mutstate;    // 0x000
        unsigned int mbufframes;     // 0xD44  samples of the frame still to emit
        unsigned char* mpSrc;        // 0xD48
        float* mpDst;                // 0xD4C
        short mRawframes;            // 0xD50  uncompressed samples behind the frame (codec version 1)
        short mOffset;               // 0xD52  where they go in the frame
        int mRemainingSamples;       // 0xD54
        int mSampleDataSize;         // 0xD58
        int mdoWholeInit;            // 0xD5C
        int mHasPCMData;             // 0xD60
        int mCodecVersion;           // 0xD64
    };
} // namespace Snd

#endif // SDKS_EATECH_SND_CMTBLKDECF_H
