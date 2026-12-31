// =====================================================================================
// rw::audio::core::GinsuPlayer / GinsuSynthData bodies -- the granular engine-sound
// synthesizer ("Gns0"), the heart of Burnout's car-engine audio.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every
// store/branch. Decode report progress/scratch_dossiers/ginsuplayer_decode_codex.md.
// See GinsuPlayer.h for the layout and the per-function console addresses.
//
// HOW IT WORKS, in one paragraph: the bound "Gnsu2" content is an engine recording swept
// across an RPM range, stored as a predictive-coded stream (19 bytes per 32 samples) plus a
// FREQUENCY table (which sample index corresponds to which engine frequency) and a CYCLE
// table (where each waveform cycle starts). Process maps the requested frequency to a
// sample position, streams from there, and every ~10 ms JUMPS to a deterministically-chosen
// nearby cycle so a short recording never audibly loops -- crossfading over 0.5 ms and
// always landing on a cycle boundary so the jump is phase-continuous. Everything is then
// resampled to the mixer's rate with a 16.16 phase accumulator.
// =====================================================================================

#include "GameShared/GameClasses/Sound/Playback/Plugins/Ginsu/GinsuPlayer.h"
#include <cstdlib>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Sound/Playback/Plugins/Ginsu/CgsGinsuSlot.h"

#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"
#include "GameShared/GameClasses/Sound/Playback/CgsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacCommands.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacPlayerVoice.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"

#include "rw/audio/core/Mixer.h" // Mixer (the process context) + SampleBuffer
#include "rw/audio/core/Voice.h" // PlugInConfig (GetSize's config argument)

#include <cstdio>  // std::printf (the console's GetSamples failure diagnostic)
#include <cstring> // std::memcpy / std::memcmp / std::memset
#include <new>

namespace rw
{
namespace audio
{
namespace core
{

// GinsuPlayer.cpp:24 and :26
const float GinsuPlayer::NOJUMP_DURATION = 0.011f;    // 0x820AA7BC
const float GinsuPlayer::OVERLAP_DURATION = 0.0005f;  // 0x820ADBF8

// off_82F2D094 -- the "GinsuPlayer" runtime descriptor, REAL (its 52 bytes were re-read
// from the XEX: 'Gns0', plugInType 0 == SOURCE stage, 1 constructor parameter,
// 5 attributes, 2 events). Metadata FLAG'd null per the descriptor-wave convention.
PlugInDescRunTime GinsuPlayer::sPlugInDescRunTime = {
    "GinsuPlayer",
    reinterpret_cast<void *>(&GinsuPlayer::GetSize),             // @0x826A40B8
    &GinsuPlayer::CreateInstance,   // @0x826C3418
    reinterpret_cast<void *>(&GinsuPlayer::PreProcess),          // @0x8268C1D8
    reinterpret_cast<void *>(&GinsuPlayer::Process),             // @0x8268C1E8
    0, 0, 0, 0,
    0,
    0x476E7330u,       // 'Gns0'
    0, 1, 5, 2, 0, 0,
    0
};

// The two predictor coefficient rows (.data 0x82F2E218 and 0x82F2E228). Each encoded
// record picks one pair by the low nibble of its byte 0.
static f32 gaafPredictorCoefficients[2][4] =
{
    { 0.0f, 0.9375f, 1.796875f, 1.53125f },
    { 0.0f, 0.0f, -0.8125f, -0.859375f },
};

// The residual codebook (.data 0x82F2E238, 256 words): 16 rows, one per shift nibble, of
// the 16 signed residual nibbles scaled by 2^(12 - shift); rows 13 to 15 are zero.
static f32 gafResidualCodebook[256] =
{
    0.0f, 4096.0f, 8192.0f, 12288.0f, 16384.0f, 20480.0f, 24576.0f, 28672.0f,
    -32768.0f, -28672.0f, -24576.0f, -20480.0f, -16384.0f, -12288.0f, -8192.0f, -4096.0f,
    0.0f, 2048.0f, 4096.0f, 6144.0f, 8192.0f, 10240.0f, 12288.0f, 14336.0f,
    -16384.0f, -14336.0f, -12288.0f, -10240.0f, -8192.0f, -6144.0f, -4096.0f, -2048.0f,
    0.0f, 1024.0f, 2048.0f, 3072.0f, 4096.0f, 5120.0f, 6144.0f, 7168.0f,
    -8192.0f, -7168.0f, -6144.0f, -5120.0f, -4096.0f, -3072.0f, -2048.0f, -1024.0f,
    0.0f, 512.0f, 1024.0f, 1536.0f, 2048.0f, 2560.0f, 3072.0f, 3584.0f,
    -4096.0f, -3584.0f, -3072.0f, -2560.0f, -2048.0f, -1536.0f, -1024.0f, -512.0f,
    0.0f, 256.0f, 512.0f, 768.0f, 1024.0f, 1280.0f, 1536.0f, 1792.0f,
    -2048.0f, -1792.0f, -1536.0f, -1280.0f, -1024.0f, -768.0f, -512.0f, -256.0f,
    0.0f, 128.0f, 256.0f, 384.0f, 512.0f, 640.0f, 768.0f, 896.0f,
    -1024.0f, -896.0f, -768.0f, -640.0f, -512.0f, -384.0f, -256.0f, -128.0f,
    0.0f, 64.0f, 128.0f, 192.0f, 256.0f, 320.0f, 384.0f, 448.0f,
    -512.0f, -448.0f, -384.0f, -320.0f, -256.0f, -192.0f, -128.0f, -64.0f,
    0.0f, 32.0f, 64.0f, 96.0f, 128.0f, 160.0f, 192.0f, 224.0f,
    -256.0f, -224.0f, -192.0f, -160.0f, -128.0f, -96.0f, -64.0f, -32.0f,
    0.0f, 16.0f, 32.0f, 48.0f, 64.0f, 80.0f, 96.0f, 112.0f,
    -128.0f, -112.0f, -96.0f, -80.0f, -64.0f, -48.0f, -32.0f, -16.0f,
    0.0f, 8.0f, 16.0f, 24.0f, 32.0f, 40.0f, 48.0f, 56.0f,
    -64.0f, -56.0f, -48.0f, -40.0f, -32.0f, -24.0f, -16.0f, -8.0f,
    0.0f, 4.0f, 8.0f, 12.0f, 16.0f, 20.0f, 24.0f, 28.0f,
    -32.0f, -28.0f, -24.0f, -20.0f, -16.0f, -12.0f, -8.0f, -4.0f,
    0.0f, 2.0f, 4.0f, 6.0f, 8.0f, 10.0f, 12.0f, 14.0f,
    -16.0f, -14.0f, -12.0f, -10.0f, -8.0f, -6.0f, -4.0f, -2.0f,
    0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f,
    -8.0f, -7.0f, -6.0f, -5.0f, -4.0f, -3.0f, -2.0f, -1.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
};

namespace
{
    enum { KI_RNG_XOR = 0x1D872B41, KI_RNG_MODULUS = 0x7FFFFFFF, KI_RNG_SEED = 0x12345678 };

    // The X360 audio PDB names these four helpers and their parameters (IntRound :37, IntCeil :46, IntFloor :62,
    // ginsuRandom :107). ARTIST keeps only IntFloor out of line (0x8268B530).
    inline int IntRound(f32 x)
    {
        int i;
        if (x > 0.0f)
            i = static_cast<int>(x + 0.5f);
        else
            i = static_cast<int>(x - 0.5f);
        return i;
    }

    int IntFloor(f32 afValue)
    {
        if (afValue >= 0.0f)
            return static_cast<int>(afValue);
        const int liTrunc = static_cast<int>(afValue);
        if (static_cast<f32>(liTrunc) == afValue)
            return liTrunc;
        return liTrunc - 1;
    }

    int IntCeil(f32 afValue)
    {
        if (afValue > 0.0f)
        {
            const int liTrunc = static_cast<int>(afValue);
            if (static_cast<f32>(liTrunc) == afValue)
                return liTrunc;
            return liTrunc + 1;
        }
        return static_cast<int>(afValue);
    }

    // Advance the generator and return the value it held before (inlined at 0x8268C3DC..0x8268C420;
    // the member reads after it at 0x8268C444, 0x8268C528 and 0x8268C534 are repeated, so the
    // seed is stored through a pointer).
    inline u32 RandomUint(u32 *apSeed)
    {
        const u32 luOldSeed = *apSeed;
        const u32 luX = luOldSeed ^ static_cast<u32>(KI_RNG_XOR);
        const u32 luY = luX ^ (luX >> 5);
        *apSeed = (luY << 27) ^ luY ^ luX;
        return luOldSeed;
    }

}

// GinsuPlayer.cpp:310 -- the serialized "Gnsu2" header, followed by the two index tables and
// the encoded samples.
struct GinsuDataLayout
{
    char id[4];        // +0x00 "Gnsu"
    char ver[2];       // +0x04 starts with '2'
    s16  flags;        // +0x06 nonzero once the byte order has been adjusted
    f32  minFrequency; // +0x08
    f32  maxFrequency; // +0x0C
    s32  segCount;     // +0x10
    s32  cycleCount;   // +0x14
    s32  sampleCount;  // +0x18
    s32  sampleRate;   // +0x1C
    u8   data[1];      // +0x20
};

// GinsuPlayer.cpp:325
void swapbytes(u8 *data)
{
    const u8 lu0 = data[0], lu1 = data[1], lu2 = data[2], lu3 = data[3];
    data[0] = lu3;
    data[1] = lu2;
    data[2] = lu1;
    data[3] = lu0;
}

// AdjustEndienness @0x8268B1D0 (GinsuPlayer.cpp:336) -- reverse the header's six numeric
// fields and both index tables in place, then set the flag so that it happens once.
void AdjustEndienness(GinsuDataLayout *memdata)
{
    swapbytes(reinterpret_cast<u8 *>(&memdata->minFrequency));
    swapbytes(reinterpret_cast<u8 *>(&memdata->maxFrequency));
    swapbytes(reinterpret_cast<u8 *>(&memdata->segCount));
    swapbytes(reinterpret_cast<u8 *>(&memdata->cycleCount));
    swapbytes(reinterpret_cast<u8 *>(&memdata->sampleCount));
    swapbytes(reinterpret_cast<u8 *>(&memdata->sampleRate));

    u8 *data = memdata->data;
    int count = memdata->cycleCount + memdata->segCount + 2;
    for (int i = 0; i < count; ++i)
    {
        swapbytes(data);
        data += 4;
    }

    memdata->flags = 1;
}

// =====================================================================================
//  GinsuSynthData
// =====================================================================================

// -------------------------------------------------------------------------------------
// GetTotalTableSize @0x8268B308 -- how many bytes of instance tail the two copied index
// tables need. NOTE the side effect: it endian-adjusts the blob if that has not happened.
// -------------------------------------------------------------------------------------
u32 GinsuPlayer::GinsuSynthData::GetTotalTableSize(void *pData)
{
    GinsuDataLayout *memdata = static_cast<GinsuDataLayout *>(pData);
    if (!(memdata->id[0] == 'G' && memdata->id[1] == 'n' && memdata->id[2] == 's' &&
          memdata->id[3] == 'u' && memdata->ver[0] == '2'))   // 0x8268B314..0x8268B34C
        return 0;
    if (memdata->flags == 0)
        AdjustEndienness(memdata);
    unsigned int size = (memdata->cycleCount + memdata->segCount + 2) * sizeof(s32);
    return size;
}

// GinsuPlayer.cpp:359
GinsuPlayer::GinsuSynthData::GinsuSynthData()
{
    mLastInputSample = 0.0f;
    mMinFrequency = 0.0f;
    mCycleCount = 0;
    mMaxFrequency = 0.0f;
    mSegCount = 0;
    mSampleCount = 0;
    mSampleRate = 0;
}

// -------------------------------------------------------------------------------------
// BindToData @0x8268B398 -- adopt a "Gnsu2" blob: copy its two index tables into the
// instance's allocation tail, point mSampleData at the encoded stream, and precompute the
// smallest cycle period (which SampleToCycle's search uses to bound its steps).
// -------------------------------------------------------------------------------------
bool GinsuPlayer::GinsuSynthData::BindToData(void *ptr, uintptr_t pTableStore)
{
    mMinFrequency = 0.0f;
    mMaxFrequency = 0.0f;
    mSegCount = 0;
    mCycleCount = 0;
    mSampleCount = 0;
    mSampleRate = 0;

    GinsuDataLayout *memdata = static_cast<GinsuDataLayout *>(ptr);
    if (!(memdata->id[0] == 'G' && memdata->id[1] == 'n' && memdata->id[2] == 's' &&
          memdata->id[3] == 'u' && memdata->ver[0] == '2'))   // 0x8268B3D4..0x8268B40C
        return false;
    if (memdata->flags == 0)
        AdjustEndienness(memdata);

    mMinFrequency = memdata->minFrequency;
    mMaxFrequency = memdata->maxFrequency;
    mSegCount = memdata->segCount;
    mCycleCount = memdata->cycleCount;
    mSampleCount = memdata->sampleCount;
    mSampleRate = memdata->sampleRate;

    unsigned int sizeOfFreqTable = (mSegCount + 1) * sizeof(s32);
    unsigned int sizeOfCycleTable = (mCycleCount + 1) * sizeof(s32);

    // Both tables are reached through an offset from this object.
    mFreqOffset = pTableStore - reinterpret_cast<uintptr_t>(this);
    int *pFreqTable = reinterpret_cast<int *>(mFreqOffset + reinterpret_cast<uintptr_t>(this));
    std::memcpy(pFreqTable, memdata->data, sizeOfFreqTable);

    mCycleOffset = pTableStore + sizeOfFreqTable - reinterpret_cast<uintptr_t>(this);
    int *pCycleTable = reinterpret_cast<int *>(mCycleOffset + reinterpret_cast<uintptr_t>(this));
    std::memcpy(pCycleTable, &memdata->data[sizeOfFreqTable], sizeOfCycleTable);

    mSampleData = &memdata->data[sizeOfFreqTable + sizeOfCycleTable];
    mCurrentBlock = -1;

    // The smallest adjacent cycle-table delta, seeded with the whole sample count.
    int minperiod = mSampleCount;
    for (int i = 0; i < mCycleCount; ++i)
    {
        int period = pCycleTable[i + 1] - pCycleTable[i];
        if (period < minperiod)
            minperiod = period;
    }
    mMinPeriod = static_cast<f32>(minperiod);
    return true;
}

// -------------------------------------------------------------------------------------
// DecodeBlock @0x8268B588 -- expand one 19-byte record into 32 float samples.
//
// The record: bytes 0..3 carry two signed 12-bit initial samples plus the predictor and shift
// nibbles; bytes 4..18 hold 30 residual nibbles. Each output is a two-tap prediction from
// the previous two samples plus a codebook residual.
// -------------------------------------------------------------------------------------
void GinsuPlayer::GinsuSynthData::DecodeBlock(int aiBlock, bool abUseOldData, System * /*apSystem*/)
{
    mCurrentBlock = aiBlock;

    // The crossfade path decodes out of the look-back cache, which holds eight records
    // starting at mOldDataBlockIndex; everything else decodes from the live stream.
    const u8 *lpRecord;
    if (!abUseOldData)
        lpRecord = mSampleData + KI_GINSU_RECORD_BYTES * aiBlock;
    else
        lpRecord = mOldDataBlock + KI_GINSU_RECORD_BYTES * (aiBlock - mOldDataBlockIndex);

    mSample[0] = static_cast<f32>((lpRecord[0] & 0xF0) + (static_cast<s8>(lpRecord[1]) << 8));
    mSample[1] = static_cast<f32>((lpRecord[2] & 0xF0) + (static_cast<s8>(lpRecord[3]) << 8));

    // The low nibble of byte 0 picks the predictor pair, the low nibble of byte 2 the codebook row.
    const int liPredictor = lpRecord[0] & 0x0F;
    const int liShift = lpRecord[2] & 0x0F;
    const f32 lfCoef0 = gaafPredictorCoefficients[0][liPredictor];
    const f32 lfCoef1 = gaafPredictorCoefficients[1][liPredictor];
    lpRecord += 4;

    f32 *lpSample = &mSample[2];
    for (int liByte = 0; liByte < 15; ++liByte)
    {
        const int liHigh = lpRecord[liByte] >> 4;
        const int liLow = lpRecord[liByte] & 0x0F;
        lpSample[0] = lpSample[-1] * lfCoef0 + lpSample[-2] * lfCoef1
                    + gafResidualCodebook[(liShift << 4) + liHigh];
        lpSample[1] = lpSample[0] * lfCoef0 + lpSample[-1] * lfCoef1
                    + gafResidualCodebook[(liShift << 4) + liLow];
        lpSample += 2;
    }
}

// -------------------------------------------------------------------------------------
// FrequencyToSample @0x8268B7B8 -- map an engine frequency to a sample index through the
// segment table, linearly interpolating between adjacent entries.
// -------------------------------------------------------------------------------------
int GinsuPlayer::GinsuSynthData::FrequencyToSample(f32 afFrequency) const
{
    if (mSegCount < 1)
        return 0;
    const s32 *lpTable = FrequencyTable();
    if (afFrequency <= mMinFrequency)
        return lpTable[0];
    if (afFrequency >= mMaxFrequency)
        return lpTable[mSegCount];

    const f32 lfPosition = (afFrequency - mMinFrequency) * static_cast<f32>(mSegCount)
                         / (mMaxFrequency - mMinFrequency);
    const int liIndex = IntFloor(lfPosition);
    int samp = IntRound((lfPosition - static_cast<f32>(liIndex))
                        * static_cast<f32>(lpTable[liIndex + 1] - lpTable[liIndex])
                        + static_cast<f32>(lpTable[liIndex]));
    return samp;
}

// -------------------------------------------------------------------------------------
// CycleToSample @0x8268B8F8 -- the cycle-table counterpart (no dossier; the decode
// recovered it from the raw XEX at file 0x0068E8F8).
// -------------------------------------------------------------------------------------
int GinsuPlayer::GinsuSynthData::CycleToSample(f32 afCycle) const
{
    if (mCycleCount < 1)
        return 0;
    const s32 *lpTable = CycleTable();
    if (afCycle <= 0.0f)
        return lpTable[0];
    if (afCycle >= static_cast<f32>(mCycleCount))
        return lpTable[mCycleCount];

    const int liIndex = IntFloor(afCycle);
    int samp = IntRound((afCycle - static_cast<f32>(liIndex))
                        * static_cast<f32>(lpTable[liIndex + 1] - lpTable[liIndex])
                        + static_cast<f32>(lpTable[liIndex]));
    return samp;
}

// -------------------------------------------------------------------------------------
// CyclePeriod @0x8268BA20 -- the local waveform period at a (fractional) cycle position.
//
// It interpolates CENTRED periods: at an interior integer cycle i the left endpoint is the
// mean of the periods either side of i and the right endpoint the mean of the periods
// either side of i+1, so the result is smooth across cycle boundaries. The two edges
// degrade to the single outermost period.
//
// ⚠️ The left-edge arm reads T[2], so valid content must carry at least two cycles; the
// console has no defensive case for mCycleCount == 1 and neither does this.
// -------------------------------------------------------------------------------------
f32 GinsuPlayer::GinsuSynthData::CyclePeriod(f32 afCycle) const
{
    if (mCycleCount < 1)
        return 0.0f;

    const s32 *lpTable = CycleTable();
    int liIndex = IntFloor(afCycle);
    f32 lfLeft;
    f32 lfRight;

    if (liIndex < 1)
    {
        if (liIndex < 0)
        {
            afCycle = 0.0f;
            liIndex = 0;
        }
        lfLeft = static_cast<f32>(lpTable[1] - lpTable[0]);
        lfRight = static_cast<f32>(lpTable[2] - lpTable[0]) * 0.5f;
    }
    else if (liIndex >= mCycleCount - 1)
    {
        if (liIndex >= mCycleCount)
        {
            afCycle = static_cast<f32>(mCycleCount);
            liIndex = mCycleCount - 1;
        }
        lfLeft = static_cast<f32>(lpTable[mCycleCount] - lpTable[mCycleCount - 2]) * 0.5f;
        lfRight = static_cast<f32>(lpTable[mCycleCount] - lpTable[mCycleCount - 1]);
    }
    else
    {
        lfLeft = static_cast<f32>(lpTable[liIndex + 1] - lpTable[liIndex - 1]) * 0.5f;
        lfRight = static_cast<f32>(lpTable[liIndex + 2] - lpTable[liIndex]) * 0.5f;
    }

    const f32 lfFraction = afCycle - static_cast<f32>(liIndex);
    return lfLeft + lfFraction * (lfRight - lfLeft);
}

// -------------------------------------------------------------------------------------
// SampleToCycle @0x8268BBF8 -- the monotone inverse of CycleToSample.
//
// An INTERPOLATION search rather than a bisection: it estimates the index from the linear
// position of the sample within the remaining span, then bounds the next interval using
// mMinPeriod (the smallest possible cycle length), which is why BindToData precomputes it.
// -------------------------------------------------------------------------------------
f32 GinsuPlayer::GinsuSynthData::SampleToCycle(int aiSample) const
{
    const int liCount = mCycleCount;
    if (liCount < 1)
        return 0.0f;

    const s32 *lpTable = CycleTable();
    if (aiSample <= lpTable[0])
        return 0.0f;
    if (aiSample >= lpTable[liCount])
        return static_cast<f32>(liCount);

    int liLow = 0;
    int liHigh = liCount;
    int liIndex = 0;
    while (liCount != 0)
    {
        liIndex = IntFloor(static_cast<f32>(aiSample - lpTable[liLow])
                             / static_cast<f32>(lpTable[liHigh] - lpTable[liLow])
                             * static_cast<f32>(liHigh - liLow)) + liLow;

        if (aiSample < lpTable[liIndex])
        {
            const int liBound = liIndex
                - IntCeil(static_cast<f32>(lpTable[liIndex] - aiSample) / mMinPeriod);
            if (liBound > liLow)
                liLow = liBound;
            liHigh = liIndex;
        }
        else if (aiSample >= lpTable[liIndex + 1])
        {
            liLow = liIndex + 1;
            const int liBound =
                IntCeil(static_cast<f32>(aiSample - lpTable[liIndex]) / mMinPeriod) + liIndex + 1;
            if (liBound < liHigh)
                liHigh = liBound;
        }
        else
        {
            break;
        }
    }

    const f32 lfStart = static_cast<f32>(lpTable[liIndex]);
    return (static_cast<f32>(aiSample) - lfStart)
               / (static_cast<f32>(lpTable[liIndex + 1]) - lfStart)
         + static_cast<f32>(liIndex);
}

// -------------------------------------------------------------------------------------
// GetSamples @0x8268BED8 -- decode `numInput` samples starting at `startSample` and deliver
// `numOutput` of them, resampling when the two counts differ.
//
// When no resampling is needed the decoded samples go straight to the output. Otherwise
// they land in the scratch buffer at index 1, with index 0 seeded from mLastInputSample so
// the interpolator has the previous call's final sample as its left neighbour -- that
// prefix is what makes consecutive chunks join without a discontinuity.
// -------------------------------------------------------------------------------------
bool GinsuPlayer::GinsuSynthData::GetSamples(int aiStartSample, int aiNumInputSamples,
                                int aiNumOutputSamples, f32 *apOutput,
                                f32 *apResampleBuffer, bool abUseOldData,
                                System *apSystem)
{
    if (aiStartSample >= 0 && aiStartSample + aiNumInputSamples - 1 < mSampleCount)
    {
        const int liStartBlock = aiStartSample >> 5;   // 32 samples per block
        if (liStartBlock != mCurrentBlock)
            DecodeBlock(liStartBlock, abUseOldData, apSystem);

        f32 *lpDecoded = apOutput;
        if (aiNumInputSamples != aiNumOutputSamples)
        {
            apResampleBuffer[0] = mLastInputSample;   // the continuity prefix
            lpDecoded = apResampleBuffer + 1;
        }

        int liWithinBlock = aiStartSample & 31;
        f32 lfLast = 0.0f;
        for (int liSample = 0; liSample < aiNumInputSamples; ++liSample)
        {
            const f32 lfSample = mSample[liWithinBlock] * (1.0f / 32768.0f) /* 0x820ADBE8 */;
            ++liWithinBlock;
            lpDecoded[liSample] = lfSample;
            lfLast = lfSample;
            if (liWithinBlock == KI_GINSU_BLOCK_SAMPLES)
            {
                DecodeBlock(mCurrentBlock + 1, abUseOldData, apSystem);
                liWithinBlock = 0;
            }
        }

        if (aiNumInputSamples != aiNumOutputSamples)
        {
            // A signed 16.16 step, with the phase starting one step in (index 0 of the scratch
            // is the previous call's tail, so the first output already interpolates forward).
            const int liStep = (aiNumInputSamples << 16) / aiNumOutputSamples;
            u32 luPhase = liStep;
            for (int liOut = 0; liOut < aiNumOutputSamples - 1; ++liOut)
            {
                const f32 lfFraction = (static_cast<f32>(luPhase & 0xFFFFu) / 65536.0f);
                const u32 luIndex = luPhase >> 16;
                apOutput[liOut] = lfFraction * (apResampleBuffer[luIndex + 1]
                                                - apResampleBuffer[luIndex])
                                + apResampleBuffer[luIndex];
                luPhase += liStep;
            }
            // The final output sample is the exact last decoded input, so a chunk always ends
            // on a real sample.
            apOutput[aiNumOutputSamples - 1] = apResampleBuffer[aiNumInputSamples];
        }

        mLastInputSample = lfLast;
        return true;
    }

    std::printf("GinsuSynthData::GetSamples FAILED! Startsample=%d "
                "numInputSamples=%d mSampleCount=%d\n",
                aiStartSample, aiNumInputSamples, mSampleCount);   // 0x820ADB90
    return false;
}

// -------------------------------------------------------------------------------------
// StoreDataForCrossfades (ginsuplayer.h:157) -- inlined at the end of Process
// (0x8268C940..0x8268C960): keep the eight records from the given sample on, for the next
// jump to fade out of.
// -------------------------------------------------------------------------------------
void GinsuPlayer::GinsuSynthData::StoreDataForCrossfades(int playbackPos)
{
    mOldDataBlockIndex = playbackPos >> 5;
    const int liOffset = mOldDataBlockIndex * KI_GINSU_RECORD_BYTES;
    std::memcpy(mOldDataBlock, mSampleData + liOffset, KI_GINSU_OLD_BYTES);
}

// =====================================================================================
//  GinsuPlayer
// =====================================================================================

// -------------------------------------------------------------------------------------
// GetSize @0x826A40B8 -- the instance plus the copied index tables. With no constructor
// params the console reserves a flat 4096-byte tail.
// -------------------------------------------------------------------------------------
u32 GinsuPlayer::GetSize(const PlugInConfig *pPlugInConfig)
{
    unsigned int size = sizeof(GinsuPlayer);
    if (pPlugInConfig->pConstructorParams)
    {
        const PlayParams *pCParams = static_cast<const PlayParams *>(pPlugInConfig->pConstructorParams);
        unsigned int tableSize = GinsuSynthData::GetTotalTableSize(pCParams->pGinFile);
        GinsuLinearAllocAddSize(size, tableSize, 8);
    }
    else
    {
        GinsuLinearAllocAddSize(size, TableSize, 8);
    }
    return size;
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x826C3418 -- clear the bound-content state, publish the attribute table,
// and open at the default 1 kHz / 48 kHz. The constructor params are NOT read here (the
// blob is bound later, by the play event).
// -------------------------------------------------------------------------------------
bool GinsuPlayer::CreateInstance(PlugIn* pPlugIn, void* /*pConstructorParams*/)
{
    GinsuPlayer* pThis = static_cast<GinsuPlayer*>(pPlugIn);
    Initialize<GinsuPlayer>(pThis, offsetof(GinsuPlayer, mAttribute));   // plugin.h:1937

    pThis->mPlaying = false;
    pThis->mSampleRate = 48000.0f /* 0x820AA808 */;
    pThis->mPrevSampleRate = 48000.0f /* 0x820AA808 */;
    pThis->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 1000.0f /* 0x82009E10 */;
    pThis->mAttribute[ATTRIBUTE_SETJUMPSPAN].f32 = 0.0f;
    pThis->mAttribute[ATTRIBUTE_GETSAMPLERATE].f32 = 0.0f;
    pThis->mAttribute[ATTRIBUTE_GETMINFREQUENCY].f32 = 0.0f;
    pThis->mAttribute[ATTRIBUTE_GETMAXFREQUENCY].f32 = 0.0f;
    return true;
}

// -------------------------------------------------------------------------------------
// PreProcess @0x8268C1D8 -- stow the requested count and pull nothing from upstream (this
// is a source stage). NOTE the store is a full WORD here, unlike SndPlayer1's halfword.
// -------------------------------------------------------------------------------------
int GinsuPlayer::PreProcess(GinsuPlayer *self, Mixer * /*ctx*/, bool /*discontinuity*/,
                            int outputSamplesRequested)
{
    self->mOutputSamplesRequested = outputSamplesRequested;   // stw r6 -> +0x54
    return 0;
}

// -------------------------------------------------------------------------------------
// Event @0x826C3498 (vt[1]) -- queue a bind+play, or a stop.
//
// ⚠️ There is deliberately NO `event == 1` comparison: event 0 is play and EVERY other id
// dispatches stop. Reproduced as-is.
// -------------------------------------------------------------------------------------
void GinsuPlayer::EventEvent(int aiEventId, void *apParam)
{
    System *lpSystem = mpSystemUseGetSystemAccessor;

    if (aiEventId == EVENT_PLAY)
    {
        PlayCommand *lpCommand =
            reinterpret_cast<PlayCommand *>(lpSystem->mpDeferredRingBase + lpSystem->muDeferredRingCursor);   // ring slot 0x826C34DC..0x826C34E4
        // RECORD STRIDE (X360-literal trap): console 12, host sizeof -- and PlayHandler
        // returns the same host sizeof, or the ring replay desynchronises.
        lpSystem->muDeferredRingCursor += static_cast<u32>(sizeof(PlayCommand));
        lpCommand->handler = &GinsuPlayer::PlayHandler;
        lpCommand->pObject = this;
        lpCommand->mpGinFile = static_cast<PlayParams *>(apParam)->pGinFile;
    }
    else
    {
        Command *lpCommand =
            reinterpret_cast<Command *>(lpSystem->mpDeferredRingBase + lpSystem->muDeferredRingCursor);   // ring slot 0x826C34A4..0x826C34B8
        lpSystem->muDeferredRingCursor += static_cast<u32>(sizeof(Command));   // console 8
        lpCommand->handler = &GinsuPlayer::StopHandler;
        lpCommand->pObject = this;
    }
}

// -------------------------------------------------------------------------------------
// StopHandler @0x8268B1B8 -- clear the playing flag. The return is the ring-cursor advance.
// -------------------------------------------------------------------------------------
int GinsuPlayer::StopHandler(Command *apCommand)
{
    static_cast<GinsuPlayer *>(apCommand->pObject)->mPlaying = 0;
    return static_cast<int>(sizeof(Command));   // X360: li r3, 8
}

// -------------------------------------------------------------------------------------
// PlayHandler @0x826A4100 -- bind the blob and start.
//
// It marks itself playing FIRST, binds the content into the instance tail, publishes the
// bound rate/range as readback attributes, and seeds the jump scheduler.
// -------------------------------------------------------------------------------------
int GinsuPlayer::PlayHandler(Command *pCommand)
{
    PlayCommand *pCom = static_cast<PlayCommand *>(pCommand);
    GinsuPlayer *pThis = static_cast<GinsuPlayer *>(pCom->pObject);
    PlayCommand *pCParams = pCom;

    pThis->mPlaying = true;
    pThis->mpGinFile = pCParams->mpGinFile;

    unsigned int tableSize = GinsuSynthData::GetTotalTableSize(pCParams->mpGinFile);

    // The index tables follow the instance, 8-byte aligned (0x826A4128 / 0x826A4134).
    uintptr_t pMemBlock = reinterpret_cast<uintptr_t>(pThis) + sizeof(GinsuPlayer);
    uintptr_t pTables;
    GinsuLinearAlloc(pTables, pMemBlock, tableSize, 8);
    pThis->mSynthData.BindToData(pThis->mpGinFile, pTables);

    int sampleRate = pThis->mSynthData.GetSampleRate();
    pThis->mSampleRate = static_cast<f32>(sampleRate);
    pThis->mPrevSampleRate = 48000.0f /* 0x820AA808 */;
    if (sampleRate == 0)
        return 0;   // 0x826A4170: malformed content does not advance the command queue

    int nojumpsize = static_cast<int>(pThis->mSampleRate * NOJUMP_DURATION);
    int overlapsize = static_cast<int>(pThis->mSampleRate * OVERLAP_DURATION);
    pThis->mNoJumpSize = nojumpsize;
    pThis->mOverlapSize = overlapsize;
    pThis->mPlaybackPos = 0;
    pThis->mNextJumpTime = 0.0;
    pThis->mRandomSeed = static_cast<u32>(KI_RNG_SEED);
    pThis->mSynthData.mOldDataBlockIndex = -1;
    pThis->mSynthData.mTempStoreBlockIndex = -1;

    pThis->mAttribute[ATTRIBUTE_GETSAMPLERATE].f32 = pThis->mSampleRate;
    pThis->mAttribute[ATTRIBUTE_GETMINFREQUENCY].f32 = pThis->mSynthData.GetMinFrequency();
    pThis->mAttribute[ATTRIBUTE_GETMAXFREQUENCY].f32 = pThis->mSynthData.GetMaxFrequency();

    std::memset(pThis->mSynthData.mOldDataBlock, 0, KI_GINSU_OLD_BYTES);
    pThis->mSynthData.mpTempStore = 0;
    return static_cast<int>(sizeof(PlayCommand));   // 0x826A41FC: 12
}

// -------------------------------------------------------------------------------------
// Process @0x8268C1E8 -- the granular scheduler and renderer.
//
// Buffer usage inside the destination SampleBuffer: channel 0 is the final output,
// channel 2 is crossfade staging and channel 3 is resampler scratch. (Channel 1 is not
// touched by this body.)
// -------------------------------------------------------------------------------------
BufferStatus GinsuPlayer::Process(PlugIn *pPlugIn, Mixer *ctx, bool /*isLastInput*/)
{
    GinsuPlayer *self = static_cast<GinsuPlayer *>(pPlugIn);
    // Local constants and signature of the X360 audio debug data. Both are floats: ARTIST adds the second widened to a double (0x8268C500).
    static const f32 XFADE_INTERVAL = 0.0005f;    // 0x820ADBF8
    static const f32 NOJUMP_INTERVAL = 0.01f;
    if (!self->mPlaying)
        return BUFFERSTATUS_UNAVAILABLE;

    // Rate-change handshake: spend one frame adopting the new rate, publishing zero samples.
    if (self->mSampleRate != self->mPrevSampleRate)
    {
        ctx->mNumSamples = 0;
        ctx->mbChannelCount = self->mOutputChannels;
        ctx->mfSampleRate = self->mSampleRate;
        self->mPrevSampleRate = self->mSampleRate;
        return BUFFERSTATUS_AVAILABLE;
    }

    // The jump window width, clamped on its upper side only.
    f32 lfJumpSpan = self->mAttribute[ATTRIBUTE_SETJUMPSPAN].f32;
    const f32 lfMaxSpan = static_cast<f32>(self->mSynthData.mCycleCount - 1);
    if (lfJumpSpan > lfMaxSpan)
        lfJumpSpan = lfMaxSpan;

    ctx->mNumSamples = self->mOutputSamplesRequested;
    ctx->mbChannelCount = self->mOutputChannels;
    ctx->mfSampleRate = self->mSampleRate;

    SampleBuffer *lpDst = ctx->mpDstBuffer;
    f32 *lpScratch = lpDst->LockChannel(CHANNEL_FOR_RESAMPLE_BUFFER);

    int xfadeSamples = static_cast<int>(self->mSampleRate * XFADE_INTERVAL);
    int liProduced = 0;

    // ---- the periodic cycle jump ---------------------------------------------------
    if (ctx->mdStreamTime >= self->mNextJumpTime
        && self->mOutputSamplesRequested >= xfadeSamples)
    {
        const f32 lfCurrentCycle = self->mSynthData.SampleToCycle(self->mPlaybackPos);
        const f32 lfTargetCycle = self->mSynthData.SampleToCycle(
            self->mSynthData.FrequencyToSample(self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32));

        // Centre a jumpSpan-wide window on the target cycle and clamp it into the table.
        f32 lfWindowStart = lfTargetCycle - lfJumpSpan * 0.5f;
        if (lfWindowStart < 0.0f)
        {
            lfWindowStart = 0.0f;
        }
        else
        {
            const f32 lfHigh =
                static_cast<f32>(self->mSynthData.mCycleCount) - lfJumpSpan - 2.0f;
            if (lfWindowStart > lfHigh)
                lfWindowStart = lfHigh;
        }

        const f32 lfRandomCycle =
            static_cast<f32>(RandomUint(&self->mRandomSeed) % static_cast<u32>(KI_RNG_MODULUS)) * lfJumpSpan
                * 4.65661287e-10f /* 0x820ADB88 */
            + lfWindowStart;

        const int liCandidate = self->mSynthData.CycleToSample(lfRandomCycle);

        // A jump must land on the same phase of the waveform: it is a whole number of cycles
        // back or forward from the current cycle.
        int liNewPos;
        if (liCandidate < self->mPlaybackPos)
        {
            const f32 lfCyclesBack =
                static_cast<f32>(static_cast<int>(lfCurrentCycle - lfRandomCycle));
            if (lfCyclesBack > 0.0f)
                liNewPos = self->mSynthData.CycleToSample(lfCurrentCycle - lfCyclesBack);
            else
                liNewPos = self->mPlaybackPos;
        }
        else if (liCandidate
                 > static_cast<int>(self->mSynthData.CyclePeriod(lfCurrentCycle))
                       + self->mPlaybackPos)
        {
            const f32 lfCyclesForward =
                static_cast<f32>(static_cast<int>(lfRandomCycle - lfCurrentCycle));
            liNewPos = self->mSynthData.CycleToSample(lfCyclesForward + lfCurrentCycle);
        }
        else
        {
            liNewPos = self->mPlaybackPos;   // too close to be worth jumping
        }

        self->mNextJumpTime = ctx->mdStreamTime + NOJUMP_INTERVAL;   // 0x8268C500..0x8268C510

        if (liNewPos != self->mPlaybackPos)
        {
            // Without a valid look-back cache there is nothing to fade from.
            if (self->mSynthData.mOldDataBlockIndex == -1)
                xfadeSamples = 0;

            // Output samples per source cycle at the requested frequency.
            const f32 lfSamplesPerCycle = (self->mSampleRate * 120.0f /* 0x82004A28 */)
                / self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32;
            f32 *lpCrossfade = lpDst->LockChannel(CHANNEL_FOR_CROSSFADES);
            f32 *lpOutput = lpDst->LockChannel(0);

            // Fade out the old position.
            int inputSamplesToGetThisTime = static_cast<int>(self->mSynthData.CyclePeriod(lfCurrentCycle) * static_cast<f32>(xfadeSamples)
                                 / lfSamplesPerCycle);
            self->mSynthData.GetSamples(self->mPlaybackPos, inputSamplesToGetThisTime,
                xfadeSamples, lpCrossfade, lpScratch, true, self->mpSystemUseGetSystemAccessor);
            f32 *lpFrom = lpCrossfade;
            f32 *lpTo = lpOutput;
            for (int liSample = 0; liSample < xfadeSamples; ++liSample)
            {
                *lpTo++ = (1.0f - static_cast<f32>(liSample) / static_cast<f32>(xfadeSamples))
                    * *lpFrom++;
            }

            // Fade in the new position.
            self->mPlaybackPos = liNewPos;
            inputSamplesToGetThisTime = static_cast<int>(
                self->mSynthData.CyclePeriod(self->mSynthData.SampleToCycle(self->mPlaybackPos))
                * static_cast<f32>(xfadeSamples) / lfSamplesPerCycle);
            self->mSynthData.GetSamples(self->mPlaybackPos, inputSamplesToGetThisTime, xfadeSamples,
                lpCrossfade, lpScratch, false, self->mpSystemUseGetSystemAccessor);
            lpFrom = lpCrossfade;
            lpTo = lpOutput;
            for (int liSample = 0; liSample < xfadeSamples; ++liSample)
            {
                *lpTo++ += static_cast<f32>(liSample) / static_cast<f32>(xfadeSamples) * *lpFrom++;
            }

            liProduced = xfadeSamples;
            self->mOutputSamplesRequested -= xfadeSamples;
            self->mPlaybackPos += inputSamplesToGetThisTime;
        }
    }

    // ---- steady-state rendering ------------------------------------------------------
    while (self->mOutputSamplesRequested > 0)
    {
        int outputSamplesToGetThisTime = self->mOutputSamplesRequested;
        const f32 lfPeriod =
            self->mSynthData.CyclePeriod(self->mSynthData.SampleToCycle(self->mPlaybackPos));
        const f32 lfSamplesPerCycle = (self->mSampleRate * 120.0f /* 0x82004A28 */)
            / self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32;

        int inputSamplesToGetThisTime =
            static_cast<int>(static_cast<f32>(outputSamplesToGetThisTime) / lfSamplesPerCycle * lfPeriod);
        if (inputSamplesToGetThisTime > 64)
        {
            // Cap the source chunk and recompute how much output that yields.
            inputSamplesToGetThisTime = 64;
            outputSamplesToGetThisTime = static_cast<int>(lfSamplesPerCycle / lfPeriod * 64.0f /* 0x82020A7C */);
        }

        self->mSynthData.GetSamples(self->mPlaybackPos, inputSamplesToGetThisTime, outputSamplesToGetThisTime,
                                    lpDst->LockChannel(0) + liProduced, lpScratch, false,
                                    self->mpSystemUseGetSystemAccessor);
        liProduced += outputSamplesToGetThisTime;
        self->mPlaybackPos += inputSamplesToGetThisTime;
        self->mOutputSamplesRequested -= outputSamplesToGetThisTime;
    }

    self->mSynthData.StoreDataForCrossfades(self->mPlaybackPos);

    ctx->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw

namespace CgsSound
{
namespace Playback
{
namespace Plugins
{

const Name GinsuSlot::SK_SLOT_CLASSNAME("~GinsuSlot~");

namespace
{
// DWARF CgsGinsuSlot.cpp (ARTIST 0x82C65B20 -> 0x82F2FA54).
const SlotFactory<GinsuSlot> sGinsuSlotSlotFactory(GinsuSlot::SK_SLOT_CLASSNAME);
}

// DecFIGS GinsuSlot::DoPlay @0x8FF4C4, cross-checked against ARTIST's
// GinsuPlayer event/command ABI.  Force the voice parameters current, then post
// event 0 followed by the loaded .gin data pointer.
bool GinsuSlot::DoPlay(const Slot& arSlot, PlayerVoice& arVoice,
                       Content& arContent, u32 /*au32Param*/)
{
    GenericRwacPlayerVoice& lrVoice =
        static_cast<GenericRwacPlayerVoice&>(arVoice);
    lrVoice.SetFlags(lrVoice.GetFlags() | 2u);

    rw::audio::core::GinsuPlayer::PlayParams lPlayParams;
    lPlayParams.pGinFile = arContent.GetData(E_CONTENT_STATE_LOADED);
    rw::audio::core::PlugIn* lpPlugin =
        lrVoice.GetPlugin(arSlot.GetPluginOffset());
    RwacCommandPluginEvent lEvent(lpPlugin, 0u, RwacCommandPluginEvent::E_HAS_PARAMETERS);
    RwacCommandGinsuAttachDataParameters lParameters(lPlayParams);

    lrVoice.GetRwacFactory().GetCommandQueue() << lEvent << lParameters;
    return true;
}

// ARTIST GinsuSlot::DoStop @0x826C3618: plug-in event 1, no parameter record.
bool GinsuSlot::DoStop(const Slot& arSlot, PlayerVoice& arVoice,
                       Content& /*arContent*/)
{
    GenericRwacPlayerVoice& lrVoice =
        static_cast<GenericRwacPlayerVoice&>(arVoice);
    rw::audio::core::PlugIn* lpPlugin =
        lrVoice.GetPlugin(arSlot.GetPluginOffset());
    RwacCommandPluginEvent lEvent(lpPlugin, 1u, RwacCommandPluginEvent::E_NO_PARAMETERS);
    lrVoice.GetRwacFactory().GetCommandQueue() << lEvent;
    return true;
}

} // namespace Plugins
} // namespace Playback
} // namespace CgsSound
