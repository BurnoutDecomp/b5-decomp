// ============================================================================
// SDKs/EATech/include/snd/CMTBLKDecf.cpp
//
// The MicroTalk (MT) block decoder of the SND library: the bit reader, the excitation decoder, the frame decoder and
// the class that streams frames out. The function, parameter, type and table names are the X360 audio PDB's; every table
// below is read from ARTIST's image.
// ============================================================================

#include "SDKs/EATech/include/snd/CMTBLKDecf.h"

namespace Snd
{
    // ARTIST 0x82F88800: bitmask[n] = (1 << n) - 1.
    static unsigned int bitmask[9] =
    {
        0, 1, 3, 7, 15, 31, 63, 127, 255,
    };

    // ARTIST 0x82F88828: the reflection coefficients. The four six-bit codes index all 64 entries, the eight five-bit
    // codes the 32 entries from 16 on.
    static float coeff_table[64] =
    {
        0.0f, -0.996776f, -0.990327f, -0.983879f, -0.977431f, -0.970982f, -0.964534f, -0.958085f,
        -0.951637f, -0.930754f, -0.90496f, -0.879167f, -0.853373f, -0.827579f, -0.801786f, -0.775992f,
        -0.750198f, -0.724405f, -0.698611f, -0.670635f, -0.619048f, -0.56746f, -0.515873f, -0.464286f,
        -0.412698f, -0.361111f, -0.309524f, -0.257937f, -0.206349f, -0.154762f, -0.103175f, -0.051587f,
        0.0f, 0.051587f, 0.103175f, 0.154762f, 0.206349f, 0.257937f, 0.309524f, 0.361111f,
        0.412698f, 0.464286f, 0.515873f, 0.56746f, 0.619048f, 0.670635f, 0.698611f, 0.724405f,
        0.750198f, 0.775992f, 0.801786f, 0.827579f, 0.853373f, 0.879167f, 0.90496f, 0.930754f,
        0.951637f, 0.958085f, 0.964534f, 0.970982f, 0.977431f, 0.983879f, 0.990327f, 0.996776f,
    };

    // ARTIST 0x82F88928: the code index for the low eight bits of the accumulator, one row per decoder state.
    static unsigned char index_table[2][256] =
    {
        {
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 21,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 25,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 22,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 0,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 21,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 26,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 17,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 22,
            4, 6, 5, 9, 4, 6, 5, 13, 4, 6, 5, 10, 4, 6, 5, 18,
            4, 6, 5, 9, 4, 6, 5, 14, 4, 6, 5, 10, 4, 6, 5, 2,
        },
        {
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 27,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 1,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 28,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 3,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 27,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 1,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 23,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 28,
            4, 11, 7, 15, 4, 12, 8, 19, 4, 11, 7, 16, 4, 12, 8, 24,
            4, 11, 7, 15, 4, 12, 8, 20, 4, 11, 7, 16, 4, 12, 8, 3,
        },
    };

    struct DECODETABLETYPE
    {
        int state;
        int bits;
        float sample;
    };

    // ARTIST 0x82F88B28: the next state, the code length and the sample of each code. Codes 0 and 1 are the long
    // magnitudes, 2 and 3 the runs of zeros.
    static DECODETABLETYPE decode_table[29] =
    {
        { 1, 8, 0.0f },
        { 1, 7, 0.0f },
        { 0, 8, 0.0f },
        { 0, 7, 0.0f },
        { 0, 2, 0.0f },
        { 0, 2, -1.0f },
        { 0, 2, 1.0f },
        { 0, 3, -1.0f },
        { 0, 3, 1.0f },
        { 1, 4, -2.0f },
        { 1, 4, 2.0f },
        { 1, 3, -2.0f },
        { 1, 3, 2.0f },
        { 1, 5, -3.0f },
        { 1, 5, 3.0f },
        { 1, 4, -3.0f },
        { 1, 4, 3.0f },
        { 1, 6, -4.0f },
        { 1, 6, 4.0f },
        { 1, 5, -4.0f },
        { 1, 5, 4.0f },
        { 1, 7, -5.0f },
        { 1, 7, 5.0f },
        { 1, 6, -5.0f },
        { 1, 6, 5.0f },
        { 1, 8, -6.0f },
        { 1, 8, 6.0f },
        { 1, 7, -6.0f },
        { 1, 7, 6.0f },
    };

    // ARTIST 0x82B795A0.
    unsigned int getbits(UTALKSTATE_CODA* state, int count)
    {
        const unsigned int value = state->shiftreg & bitmask[count];
        state->bitcount -= count;
        state->shiftreg >>= count;
        if (state->bitcount < 8)
        {
            state->shiftreg |= *state->dataptr++ << state->bitcount;
            state->bitcount += 8;
        }
        return value;
    }

    // ARTIST 0x82B79600.
    void discardbits(UTALKSTATE_CODA* state, int count)
    {
        state->shiftreg >>= count;
        state->bitcount -= count;
        if (state->bitcount < 8)
        {
            state->shiftreg |= *state->dataptr++ << state->bitcount;
            state->bitcount += 8;
        }
    }

    // ARTIST 0x82B79648. Voiced: walk the variable-length code; codes above 3 hold a sample, 2 and 3 a run of
    // getbits(6) + 7 zeros (cut at the end of the subframe), 0 and 1 a magnitude of 7 plus the number of one bits that
    // follow, then a sign bit. Unvoiced: 01 is -2, 11 is +2 (two bits each), a clear low bit is 0 (one bit).
    void readsamples(UTALKSTATE_CODA* state, int voiced, float* sample, int step)
    {
        int i;
        if (voiced)
        {
            i = 0;
            int nextstate = 0;
            do
            {
                const int code = index_table[nextstate][state->shiftreg & 0xFF];
                nextstate = decode_table[code].state;
                discardbits(state, decode_table[code].bits);
                if (code > 3)
                {
                    sample[i] = decode_table[code].sample;
                    i += step;
                }
                else if (code > 1)
                {
                    int count = getbits(state, 6) + 7;
                    if (i + count * step > 108)
                        count = (108 - i) / step;
                    for (int j = 0; j < count; ++j)
                    {
                        sample[i] = 0.0f; // 0x82001CC0
                        i += step;
                    }
                }
                else
                {
                    int value = 7;
                    while (getbits(state, 1) == 1)
                        ++value;
                    if (getbits(state, 1) == 1)
                        sample[i] = static_cast<float>(value);
                    else
                        sample[i] = static_cast<float>(-value);
                    i += step;
                }
            } while (i < 108);
        }
        else
        {
            i = 0;
            do
            {
                const int value = state->shiftreg & 3;
                if (value == 1)
                {
                    sample[i] = -2.0f; // 0x82006D70
                    discardbits(state, 2);
                }
                else if (value == 3)
                {
                    sample[i] = 2.0f; // 0x82001D9C
                    discardbits(state, 2);
                }
                else
                {
                    sample[i] = 0.0f;
                    discardbits(state, 1);
                }
                i += step;
            } while (i < 108);
        }
    }

    // The PDB's interpolate: rebuild the 54 samples between the decoded ones with a six-tap half-band filter. ARTIST
    // expands it in decodemut (0x82B7A1D8..0x82B7A24C).
    static inline void interpolate(float* sample)
    {
        for (int i = 0; i < 54; ++i)
        {
            sample[i * 2] = (sample[i * 2 - 5] + sample[i * 2 + 5]) * 0.018032679f   // 0x82156540
                          - (sample[i * 2 - 3] + sample[i * 2 + 3]) * 0.11459156f    // 0x82156544
                          + (sample[i * 2 - 1] + sample[i * 2 + 1]) * 0.59738594f;   // 0x82156548
        }
    }

    // Convert the live reflection coefficients to a direct-form predictor and
    // run count blocks of 12 samples of state->data (from index) through the
    // all-pole synthesis filter, in place.
    //
    // The predictor is derived from the lattice itself: the lattice state is
    // seeded with k0..k10 and a unit value in its feedback slot, run for twelve
    // steps (each step's output feeds back into the slot), and the predictor is
    // the deconvolution of that response. The filter history is a 12-entry ring
    // in state->output; sample k of each block is written to slot 11 - k and is
    // predicted from every slot with the coefficient rotated by k, i.e.
    //   y[n] = x[n] + sum_{j=0..11} c[j] * y[n-1-j].
    // ARTIST 0x82B79820.
    void filter(UTALKSTATE_CODA* state, int index, int count)
    {
        const f32* lpRefl = state->coeff;

        // lafLattice[0] is the feedback slot, lafLattice[1 + i] the state of stage i.
        f32 lafLattice[12];
        for (s32 li = 10; li >= 0; --li)
            lafLattice[1 + li] = lpRefl[li];

        const f32 lfLastRefl = lpRefl[11];
        lafLattice[0] = 1.0f;

        f32 lafResponse[12];
        f32 lafCoef[12];
        for (s32 liStep = 0; liStep < 12; ++liStep)
        {
            f32 lfValue = -(lfLastRefl * lafLattice[11]);
            for (s32 liStage = 10; liStage >= 0; --liStage)
            {
                const f32 lfK    = lpRefl[liStage];
                const f32 lfPrev = lafLattice[liStage];
                lfValue = lfValue - lfPrev * lfK;
                lafLattice[liStage + 1] = lfK * lfValue + lfPrev;
            }
            lafLattice[0] = lfValue;
            lafResponse[liStep] = lfValue;

            for (s32 li = 0; li < liStep; ++li)
                lfValue = lfValue - lafCoef[li] * lafResponse[liStep - 1 - li];
            lafCoef[liStep] = lfValue;
        }

        f32* lpHistory = state->output;
        f32* lpOut = &state->data[index];
        for (s32 liBlock = 0; liBlock < count; ++liBlock)
        {
            for (s32 liSample = 0; liSample < 12; ++liSample)
            {
                f32 lfAcc = lpHistory[0] * lafCoef[liSample];
                for (s32 li = 1; li < 12; ++li)
                    lfAcc = lfAcc + lpHistory[li] * lafCoef[(li + liSample) % 12];
                lfAcc = lfAcc + lpOut[liSample];

                lpHistory[(11) - liSample] = lfAcc;
                lpOut[liSample] = lfAcc;
            }
            lpOut += 12;
        }
    }

    // ARTIST 0x82B79FE8.
    // 1. Twelve reflection coefficients; delta is a quarter of the step from the current one. The first six-bit code also
    //    selects the excitation code (below voicing_threshold: the variable-length one).
    // 2. Four subframes of 108 samples: the lag into the excitation history, its gain, the excitation's gain, then the
    //    excitation, at full rate or decimated by two (a phase bit and a zero-fill bit). The missing phase is zero or
    //    interpolated (then the gain is halved).
    // 3. The last 324 samples become the history, and the coefficients move to their targets in four steps, each
    //    followed by the synthesis filter over 12, 12, 12 and 396 samples.
    void decodemut(UTALKSTATE_CODA* state)
    {
        float delta[12];
        float sample[118]; // five guard samples on each side for interpolate

        int code = getbits(state, 6);
        const int voiced = code < state->voicing_threshold;
        delta[0] = (coeff_table[code] - state->coeff[0]) * 0.25f; // 0x82003F40
        int i;
        for (i = 1; i < 4; ++i)
            delta[i] = (coeff_table[getbits(state, 6)] - state->coeff[i]) * 0.25f;
        for (; i < 12; ++i)
            delta[i] = (coeff_table[getbits(state, 5) + 16] - state->coeff[i]) * 0.25f;

        float* pdata = state->data;
        for (int base = 216; base < 648; base += 108)
        {
            const int lag = base - getbits(state, 8);
            const float historygain = static_cast<float>(getbits(state, 4)) * 0.06666667f; // 0x8200D4E0
            float gain = state->stepval[getbits(state, 6)];

            if (state->mode == 0)
            {
                readsamples(state, voiced, &sample[5], 1);
            }
            else
            {
                const int offset = getbits(state, 1);
                const int zerofill = getbits(state, 1);
                readsamples(state, voiced, &sample[5] + offset, 2);
                if (zerofill)
                {
                    for (i = 0; i < 54; ++i)
                        sample[6 - offset + i * 2] = 0.0f;
                }
                else
                {
                    for (i = 0; i < 5; ++i)
                        sample[i] = 0.0f;
                    for (i = 0; i < 5; ++i)
                        sample[113 + i] = 0.0f;
                    interpolate(&sample[6 - offset]);
                    gain *= 0.5f; // 0x82001DA0
                }
            }

            for (i = 0; i < 108; ++i)
                *pdata++ = state->history[lag + i] * historygain + sample[5 + i] * gain;
        }

        Coda::gpMemCpy(state->history, &state->data[108], sizeof(state->history));

        for (i = 0; i < 12; ++i)
            state->coeff[i] += delta[i];
        filter(state, 0, 1);
        for (i = 0; i < 12; ++i)
            state->coeff[i] += delta[i];
        filter(state, 12, 1);
        for (i = 0; i < 12; ++i)
            state->coeff[i] += delta[i];
        filter(state, 24, 1);
        for (i = 0; i < 12; ++i)
            state->coeff[i] += delta[i];
        filter(state, 36, 33);
    }

    // Prime the bit reader from src, then (when doWholeInit != 0) build the
    // per-block scale table and zero the filter state.
    //
    // Store-for-store with the console:
    //   dataptr = src+1; bitcount = 8; shiftreg = *src.
    //   if doWholeInit:
    //     mode = getbits(1); voicing_threshold = 32 - getbits(4);
    //     stepval[0] = (getbits(4) + 1) * 8.0f;
    //     ratio = getbits(6) * 0.001f + 1.04f;
    //     for i in 1..63: stepval[i] = stepval[i-1] * ratio;   (63 iterations)
    //     zero coeff[12] and output[12]; zero history[324].
    void CMTBLKDecf::initmut(unsigned char* src, UTALKSTATE_CODA* state, int doWholeInit)
    {
        state->dataptr   = src + 1;
        state->bitcount = 8;
        state->shiftreg    = src[0];

        if (doWholeInit != 0)
        {
            state->mode = getbits(state, 1);
            state->voicing_threshold = 32 - getbits(state, 4);

            const u32 luScale = getbits(state, 4) + 1;
            state->stepval[0] = static_cast<f32>(luScale) * 8.0f;

            const u32 luRatioBits = getbits(state, 6);
            const f32 lfRatio = static_cast<f32>(luRatioBits) * 0.001f + 1.04f;
            for (s32 li = 1; li < 64; ++li)
                state->stepval[li] = state->stepval[li - 1] * lfRatio;

            for (s32 li = 0; li < 12; ++li)
            {
                state->coeff[li] = 0.0f;
                state->output[li] = 0.0f;
            }

            for (s32 li = 0; li < 324; ++li)
                state->history[li] = 0.0f;
        }
    }

    // ARTIST 0x82B7A3B8.
    int CMTBLKDecf::Feed(void* pSampleData, int sampleDataSize, int numSamples)
    {
        if (!pSampleData)
            return -1;
        if (mRemainingSamples != 0)
            return -1;

        unsigned char* src = static_cast<unsigned char*>(pSampleData);
        mRemainingSamples = numSamples;
        mSampleDataSize = sampleDataSize;
        mbufframes = 0;
        mpSrc = src;
        if (mCodecVersion == 1)
        {
            // A block that starts with 0xEE has uncompressed samples behind its first frame.
            if (*src == 0xEE)
                mHasPCMData = 1;
            else
                mHasPCMData = 0;
            ++src;
        }
        initmut(src, &mutstate, mdoWholeInit);
        return 0;
    }

    // ARTIST 0x82B84F28.
    int CMTBLKDecf::Decode(float* pDstBuf[], int numSamples)
    {
        short temp;
        int count = mbufframes;
        if (mRemainingSamples == 0)
            return 0;

        mpDst = *pDstBuf;
        const int frames = numSamples < mRemainingSamples ? numSamples : mRemainingSamples;
        int remaining = frames;
        while (remaining > 0)
        {
            if (remaining < count)
                count = remaining;

            Coda::gpMemCpy(mpDst, &mutstate.data[432 - mbufframes], count * sizeof(float));
            mpDst += count;
            mbufframes -= count;
            remaining -= count;
            if (remaining > 0)
            {
                decodemut(&mutstate);
                mbufframes = 432;
                count = 432;
                if (mCodecVersion == 1)
                {
                    mpSrc = mutstate.dataptr - 1;
                    if (mHasPCMData)
                    {
                        // Two big-endian shorts, then the samples. ARTIST copies each one byte by byte into its
                        // variable (0x82B84FE0..0x82B8505C, 0x82B85070..0x82B8508C).
                        unsigned char* src = mpSrc;
                        reinterpret_cast<unsigned char*>(&mOffset)[0] = src[0];
                        reinterpret_cast<unsigned char*>(&mOffset)[1] = src[1];
                        src += 2;
                        reinterpret_cast<unsigned char*>(&mRawframes)[0] = src[0];
                        reinterpret_cast<unsigned char*>(&mRawframes)[1] = src[1];
                        src += 2;
                        mpSrc = mutstate.dataptr = mpSrc + (mRawframes + 2) * 2;
                        ++mutstate.dataptr;
                        for (short i = 0; i < mRawframes; ++i)
                        {
                            reinterpret_cast<unsigned char*>(&temp)[0] = src[0];
                            reinterpret_cast<unsigned char*>(&temp)[1] = src[1];
                            src += 2;
                            mutstate.data[mOffset + i] = static_cast<float>(temp);
                        }
                        mHasPCMData = 0;
                    }
                    if (*mpSrc == 0xEE)
                        mHasPCMData = 1;
                    mutstate.bitcount = 8;
                    mutstate.shiftreg = *mutstate.dataptr++;
                }
            }
        }
        mRemainingSamples -= frames;
        return frames;
    }
} // namespace Snd
