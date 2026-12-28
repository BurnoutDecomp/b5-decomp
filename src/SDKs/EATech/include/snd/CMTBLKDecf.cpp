// ============================================================================
// SDKs/EATech/include/snd/CMTBLKDecf.cpp
//
// The MicroTalk (MT) block decoder of the SND library: the bit reader, the excitation decoder, the frame decoder and
// the class that streams frames out. The function, parameter, type and table names are the X360 audio PDB's; every table
// below is read from ARTIST's image.
// ============================================================================

#include "SDKs/EATech/include/snd/CMTBLKDecf.h"
#include "SDKs/EATech/include/snd/snd_endian.h"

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

    // The PDB's reftolpc, with its locals u and y: the twelve reflection coefficients become the predictor of the synthesis
    // filter. The lattice u starts from the coefficients and a unit value in its feedback slot and runs for twelve steps; the
    // predictor is the deconvolution of its response y. ARTIST expands it in filter (0x82B79834..0x82B7991C).
    static inline void reftolpc(float* ref, float* lpc)
    {
        float y[12];
        float u[12];
        for (int i = 10; i >= 0; i--)
            u[i + 1] = ref[i];
        u[0] = 1.0f;

        for (int i = 0; i < 12; i++)
        {
            float x = -(ref[11] * u[11]);
            for (int j = 10; j >= 0; j--)
            {
                x -= u[j] * ref[j];
                u[j + 1] = ref[j] * x + u[j];
            }
            u[0] = x;
            y[i] = x;

            for (int j = 0; j < i; j++)
                x -= lpc[j] * y[i - 1 - j];
            lpc[i] = x;
        }
    }

    // ARTIST 0x82B79820: count blocks of twelve samples through the all-pole filter, in place. The history is a ring of twelve in
    // state->output, sample k goes to slot 11 - k, and every slot is weighted by the predictor turned by k. ARTIST has the twelve
    // samples written out one after the other (0x82B7995C..0x82B79E9C).
    void filter(UTALKSTATE_CODA* state, int index, int count)
    {
        float lpc[12];
        float* data = &state->data[index];
        reftolpc(state->coeff, lpc);

        for (int i = 0; i < count; i++)
        {
            data[0] = state->output[11] = state->output[0] * lpc[0] + state->output[1] * lpc[1] + state->output[2] * lpc[2]
                + state->output[3] * lpc[3] + state->output[4] * lpc[4] + state->output[5] * lpc[5]
                + state->output[6] * lpc[6] + state->output[7] * lpc[7] + state->output[8] * lpc[8]
                + state->output[9] * lpc[9] + state->output[10] * lpc[10] + state->output[11] * lpc[11] + data[0];
            data[1] = state->output[10] = state->output[0] * lpc[1] + state->output[1] * lpc[2] + state->output[2] * lpc[3]
                + state->output[3] * lpc[4] + state->output[4] * lpc[5] + state->output[5] * lpc[6]
                + state->output[6] * lpc[7] + state->output[7] * lpc[8] + state->output[8] * lpc[9]
                + state->output[9] * lpc[10] + state->output[10] * lpc[11] + state->output[11] * lpc[0] + data[1];
            data[2] = state->output[9] = state->output[0] * lpc[2] + state->output[1] * lpc[3] + state->output[2] * lpc[4]
                + state->output[3] * lpc[5] + state->output[4] * lpc[6] + state->output[5] * lpc[7]
                + state->output[6] * lpc[8] + state->output[7] * lpc[9] + state->output[8] * lpc[10]
                + state->output[9] * lpc[11] + state->output[10] * lpc[0] + state->output[11] * lpc[1] + data[2];
            data[3] = state->output[8] = state->output[0] * lpc[3] + state->output[1] * lpc[4] + state->output[2] * lpc[5]
                + state->output[3] * lpc[6] + state->output[4] * lpc[7] + state->output[5] * lpc[8]
                + state->output[6] * lpc[9] + state->output[7] * lpc[10] + state->output[8] * lpc[11]
                + state->output[9] * lpc[0] + state->output[10] * lpc[1] + state->output[11] * lpc[2] + data[3];
            data[4] = state->output[7] = state->output[0] * lpc[4] + state->output[1] * lpc[5] + state->output[2] * lpc[6]
                + state->output[3] * lpc[7] + state->output[4] * lpc[8] + state->output[5] * lpc[9]
                + state->output[6] * lpc[10] + state->output[7] * lpc[11] + state->output[8] * lpc[0]
                + state->output[9] * lpc[1] + state->output[10] * lpc[2] + state->output[11] * lpc[3] + data[4];
            data[5] = state->output[6] = state->output[0] * lpc[5] + state->output[1] * lpc[6] + state->output[2] * lpc[7]
                + state->output[3] * lpc[8] + state->output[4] * lpc[9] + state->output[5] * lpc[10]
                + state->output[6] * lpc[11] + state->output[7] * lpc[0] + state->output[8] * lpc[1]
                + state->output[9] * lpc[2] + state->output[10] * lpc[3] + state->output[11] * lpc[4] + data[5];
            data[6] = state->output[5] = state->output[0] * lpc[6] + state->output[1] * lpc[7] + state->output[2] * lpc[8]
                + state->output[3] * lpc[9] + state->output[4] * lpc[10] + state->output[5] * lpc[11]
                + state->output[6] * lpc[0] + state->output[7] * lpc[1] + state->output[8] * lpc[2]
                + state->output[9] * lpc[3] + state->output[10] * lpc[4] + state->output[11] * lpc[5] + data[6];
            data[7] = state->output[4] = state->output[0] * lpc[7] + state->output[1] * lpc[8] + state->output[2] * lpc[9]
                + state->output[3] * lpc[10] + state->output[4] * lpc[11] + state->output[5] * lpc[0]
                + state->output[6] * lpc[1] + state->output[7] * lpc[2] + state->output[8] * lpc[3]
                + state->output[9] * lpc[4] + state->output[10] * lpc[5] + state->output[11] * lpc[6] + data[7];
            data[8] = state->output[3] = state->output[0] * lpc[8] + state->output[1] * lpc[9] + state->output[2] * lpc[10]
                + state->output[3] * lpc[11] + state->output[4] * lpc[0] + state->output[5] * lpc[1]
                + state->output[6] * lpc[2] + state->output[7] * lpc[3] + state->output[8] * lpc[4]
                + state->output[9] * lpc[5] + state->output[10] * lpc[6] + state->output[11] * lpc[7] + data[8];
            data[9] = state->output[2] = state->output[0] * lpc[9] + state->output[1] * lpc[10] + state->output[2] * lpc[11]
                + state->output[3] * lpc[0] + state->output[4] * lpc[1] + state->output[5] * lpc[2]
                + state->output[6] * lpc[3] + state->output[7] * lpc[4] + state->output[8] * lpc[5]
                + state->output[9] * lpc[6] + state->output[10] * lpc[7] + state->output[11] * lpc[8] + data[9];
            data[10] = state->output[1] = state->output[0] * lpc[10] + state->output[1] * lpc[11] + state->output[2] * lpc[0]
                + state->output[3] * lpc[1] + state->output[4] * lpc[2] + state->output[5] * lpc[3]
                + state->output[6] * lpc[4] + state->output[7] * lpc[5] + state->output[8] * lpc[6]
                + state->output[9] * lpc[7] + state->output[10] * lpc[8] + state->output[11] * lpc[9] + data[10];
            data[11] = state->output[0] = state->output[0] * lpc[11] + state->output[1] * lpc[0] + state->output[2] * lpc[1]
                + state->output[3] * lpc[2] + state->output[4] * lpc[3] + state->output[5] * lpc[4]
                + state->output[6] * lpc[5] + state->output[7] * lpc[6] + state->output[8] * lpc[7]
                + state->output[9] * lpc[8] + state->output[10] * lpc[9] + state->output[11] * lpc[10] + data[11];
            data += 12;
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
                state->data[base - 216 + i] = (state->history[lag + i] * historygain) + (sample[5 + i] * gain);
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

            Coda::gpMemCpy(mpDst, &mutstate.data[432 - mbufframes], count << 2);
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
                        short* src = reinterpret_cast<short*>(mpSrc);
                        ENDIAN::Copy(mOffset, *src);
                        ++src;
                        ENDIAN::Copy(mRawframes, *src);
                        ++src;
                        mpSrc = mutstate.dataptr = mpSrc + (mRawframes + 2) * 2;
                        ++mutstate.dataptr;
                        float* dst = &mutstate.data[mOffset];
                        for (short i = 0; i < mRawframes; ++i)
                        {
                            ENDIAN::Copy(temp, *src);
                            ++src;
                            *dst++ = static_cast<float>(temp);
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
