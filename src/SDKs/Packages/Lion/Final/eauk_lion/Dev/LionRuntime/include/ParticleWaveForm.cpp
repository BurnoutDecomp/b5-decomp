// ============================================================================
// ParticleWaveForm.cpp -- cParticleWaveForm / cParticleWaveFormTable bodies.
//
// Bodied store-for-store from the X360 asm. Ledger functions recon'd here:
//   cParticleWaveForm::Evaluate(f32) const          @0x82909DE8
//   cParticleWaveFormTable::Init                     @0x8290E7F0
//   cParticleWaveFormTable::NoiseTableBuild          @0x82909F68
//   cParticleWaveFormTable::SawToothInvTableBuild    @0x82909FC0
//   cParticleWaveFormTable::SinTableBuild            @0x8290A008
//   cParticleWaveFormTable::TriangleTableBuild       @0x8290A0A8
//
// SawToothTableBuild / SquareTableBuild are inlined into Init in the X360 build
// (the 0x800 and 0x2000 fill loops in Init's asm) -- they are reproduced inline
// here exactly as the asm fills them, not as separate calls.
//
// The float magic constants are taken directly from the build-loop arithmetic:
//   1/511 == 0.0019569471f   (flt_820FEDA0)
//   1.0f  (flt_82001C98) / 0.0f (flt_82001CC0) / 0.5f (flt_82001DA0)
//   2*PI  == 6.2831855f      (flt_82001C94)
//   1/256 == 0.00390625f     (flt_820B1B64)
//   noise scale == 0.000015259022f (flt_8207AD48) ; 511.0f (flt_82013F98)
// These are derived from the algorithm itself, not asserted as external rodata.
//
// dep_flags: none new -- reuses committed Lion sibling cParticleRandomSeed.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleWaveForm.h"

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/InlineMathsUtils.h"

#include <cmath>

// DecFIGS ParticleWaveForm.cpp:355. ARTIST 0x8290CA08..0x8290CA24
// inlines the flag and optional-record tests before twiddling the waveform.
void cParticleWaveForm::Delocate(u32 auEndianTwiddleFlag)
{
    if (auEndianTwiddleFlag && this != 0)
        gLionParticleParserWaveTokenTable.EndianTwiddle(this);
}

void cParticleWaveForm::GetSerialiseSize(cLionSerialiser& arSer) const
{
    // DecFIGS ParticleWaveForm.cpp:382. ARTIST 0x8290CCE4..0x8290CCF4
    // reserves one aligned waveform record only when the optional slot is present.
    if (this != 0)
        arSer.DataSizeUpdate(sizeof(cParticleWaveForm));
}

// ParticleWaveForm.h:174 singleton storage definition.
cParticleWaveFormTable cParticleWaveFormTable::mSingleton;


// cParticleWaveFormTable::GetTable @ inline
//
// Maps an mType selector to the lookup table base the Evaluate switch samples:
//   the singleton table block base is mNoiseTable, and the switch indexes
//   off it (case3->Square @0x2000, case4->SawTooth @0x800, case5->SawToothInv
//   @0x1000, case6->Sin @0x1800, case7->Triangle @0x2800). GetTable exposes the
//   same block by logical index for callers that want a raw table pointer.
f32* cParticleWaveFormTable::GetTable(u32 auIndex)
{
    switch (auIndex)
    {
        case E_TABLE_NOISE:        return mNoiseTable;
        case E_TABLE_SAWTOOTH:     return mSawToothTable;
        case E_TABLE_SAWTOOTH_INV: return mSawToothInvTable;
        case E_TABLE_SIN:          return mSinTable;
        case E_TABLE_SQUARE:       return mSquareTable;
        case E_TABLE_TRIANGLE:     return mTriangleTable;
        default:                   return mNoiseTable;
    }
}

// cParticleWaveFormTable::GetCos @ inline
//
// Quarter-phase shift into the sin table (cos(x) == sin(x + pi/2); the sin table
// spans one full period over 512 entries, so +128 entries == +pi/2).
f32 cParticleWaveFormTable::GetCos(s32 aiIndex)
{
    return mSinTable[(aiIndex + (KU_TABLE_SIZE / 4)) & (KU_TABLE_SIZE - 1)];
}

// cParticleWaveForm::Evaluate(f32) const @ 0x82909DE8
//
// X360 sequence reproduced:
//   phase = (mFreq * time + mPhase) * 511.0; idx = (s32)phase (truncate toward 0)
//   switch (mType):
//     1: v = NoiseTable[idx & 0x1FF]                        (4*idx & 0x7FC)
//     2: lerp NoiseTable[idx]..[idx+1] by frac(phase)
//     3: v = SquareTable[idx & 0x1FF]
//     4: v = SawToothTable[idx & 0x1FF]
//     5: v = SawToothInvTable[idx & 0x1FF]
//     6: v = SinTable[idx & 0x1FF]
//     7: v = TriangleTable[idx & 0x1FF]
//     default: v = 1.0
//   out = mAmp * v + mBase
//   out = fsel(out - mClampMax, mClampMax, out)  -> min(out, mClampMax)
//   out = fsel(out - mClampMin, out, mClampMin)  -> max(out, mClampMin)
f32 cParticleWaveForm::Evaluate(f32 afTime) const
{
    // DWARF ParticleWaveForm.cpp:56: locals lVal (:58), lVal0 (:59), lVal1 (:60), lIndex (:61); calls GetPhase,
    // GetClampMax, fmin2, GetClampMin, fmax2 and the table's GetNoise / GetTriangle / GetSin / GetSawToothInv /
    // GetSawTooth / GetSquare (header-inline, ParticleWaveForm.h:126..:131). PS3 0xD31094: lVal = mFreq * aTime +
    // GetPhase() (:64), lVal *= 511 (:65), lIndex = (s32)lVal (:67), the switch on mType (:69), then
    // lVal = mAmp * lVal + mBase (:109/:110) and the two clamps (:111..:116).
    f32 lVal;
    f32 lVal0;
    f32 lVal1;
    s32 lIndex;

    lVal = mFreq * afTime + GetPhase();
    // 511.0f is ARTIST's pooled literal at 0x82013F98 (0x82909E04).
    lVal = lVal * 511.0f;
    lIndex = static_cast<s32>(lVal);
    switch (mType)
    {
        case E_TYPE_NOISE:
            lVal = cParticleWaveFormTable::GetMe()->GetNoise(lIndex);
            break;
        case E_TYPE_NOISE_LERP:
            lVal0 = cParticleWaveFormTable::GetMe()->GetNoise(lIndex);
            lVal1 = cParticleWaveFormTable::GetMe()->GetNoise(lIndex + 1);
            lVal = (lVal1 - lVal0) * (lVal - static_cast<f32>(lIndex)) + lVal0;   // fmadds f12,f12,f13,f0 (0x82909EA4)
            break;
        case E_TYPE_SQUARE:
            lVal = cParticleWaveFormTable::GetMe()->GetSquare(lIndex);
            break;
        case E_TYPE_SAWTOOTH:
            lVal = cParticleWaveFormTable::GetMe()->GetSawTooth(lIndex);
            break;
        case E_TYPE_SAWTOOTH_INV:
            lVal = cParticleWaveFormTable::GetMe()->GetSawToothInv(lIndex);
            break;
        case E_TYPE_SIN:
            lVal = cParticleWaveFormTable::GetMe()->GetSin(lIndex);
            break;
        case E_TYPE_TRIANGLE:
            lVal = cParticleWaveFormTable::GetMe()->GetTriangle(lIndex);
            break;
        default:
            lVal = 1.0f;
            break;
    }

    lVal = mAmp * lVal + mBase;
    lVal = fmin2(lVal, GetClampMax());
    lVal = fmax2(lVal, GetClampMin());
    return lVal;
}

// cParticleWaveFormTable::NoiseTableBuild @ 0x82909F68
//
// 512-entry pseudo-random noise via a 32-bit LCG seeded with 0x12345678,
// recurrence v = 69069*v + 41 (0x10DCD, 0x29). Each entry stores the UNSIGNED
// low 16 bits of the value before each update, scaled by the ARTIST constant
// at 0x8207AD48 (1/65535). The signed sample local from DecFIGS holds values
// 0..65535 after the mask.
void cParticleWaveFormTable::NoiseTableBuild()
{
    u32 luRand = 0x12345678u;
    for (s32 i = 0; i < KU_TABLE_SIZE; ++i)
    {
        const s32 lClip = static_cast<s32>(luRand & 0xFFFFu); // DecFIGS ParticleWaveForm.cpp:179.
        const f32 lfValue = static_cast<f32>(lClip) * (1.0f / 65535.0f);
        mNoiseTable[i] = lfValue;
        luRand = 69069u * luRand + 41u;
    }
}

// cParticleWaveFormTable::SawToothTableBuild (inlined in Init @0x8290E808)
//   mSawToothTable[i] = i / 511.0
void cParticleWaveFormTable::SawToothTableBuild()
{
    for (s32 i = 0; i < KU_TABLE_SIZE; ++i)
        mSawToothTable[i] = static_cast<f32>(i) * 0.0019569471f;   // 1/511: ARTIST's literal at 0x820FEDA0
}

// cParticleWaveFormTable::SawToothInvTableBuild @ 0x82909FC0
//   mSawToothInvTable[i] = -((i / 511.0) - 1.0)  ==  1.0 - i/511
void cParticleWaveFormTable::SawToothInvTableBuild()
{
    s32 liIndex = 0;
    f32* lpDst = mSawToothInvTable;
    do
    {
        *lpDst++ = -(static_cast<f32>(liIndex) * 0.0019569471f - 1.0f);   // fnmsubs; 1/511 is ARTIST's literal at 0x820FEDA0
    } while (++liIndex < KU_TABLE_SIZE);
}

// cParticleWaveFormTable::SinTableBuild @ 0x8290A008
//   mSinTable[i] = sin((i / 511.0) * 2pi) * 0.5 + 0.5
void cParticleWaveFormTable::SinTableBuild()
{
    // DWARF ParticleWaveForm.cpp:247: locals i (:249) and lVal (:250); lVal carries every step (PS3 :254 the index, :255
    // the 1/511 scale, math.h:717 the sine argument, :260 the fmadds). The last two steps are two statements: that is a
    // byte finding, not a PS3 fact (the PS3 line table gives the fused multiply-add one line). Written as one expression
    // `sin(..) * 0.5f + 0.5f` the XDK rewrites it to (x + 1.0f) * 0.5f (two constants, fadds + fmuls; toy compiles
    // msgs/net-r61-toy3.py); separate statements keep ARTIST's single fmadds f0,f0,f31,f31 (0x8290A074).
    // The file's invented named constants (KF_INV_511, KF_TWO_PI: DWARF lists no file-scope constant here) are literals
    // now, so the XDK pools them as ARTIST's words and hoists them into f29..f31 as ARTIST does.
    s32 i;
    f32 lVal;
    for (i = 0; i < KU_TABLE_SIZE; ++i)
    {
        // 1/511 is ARTIST's literal at 0x820FEDA0 and 2pi the pooled literal at 0x82001C94.
        lVal = static_cast<f32>(i) * 0.0019569471f;
        lVal = static_cast<f32>(std::sin(lVal * 6.2831855f));
        lVal = lVal * 0.5f;
        lVal = lVal + 0.5f;
        mSinTable[i] = lVal;
    }
}

// cParticleWaveFormTable::SquareTableBuild (inlined in Init @0x8290E868)
//   mSquareTable[i] = (i < 256) ? 1.0 : 0.0
void cParticleWaveFormTable::SquareTableBuild()
{
    for (s32 i = 0; i < KU_TABLE_SIZE; ++i)
        mSquareTable[i] = (i < KU_HALF_SIZE) ? 1.0f : 0.0f;
}

// cParticleWaveFormTable::TriangleTableBuild @ 0x8290A0A8
//   i <  256: mTriangleTable[i] = i / 256.0
//   i >= 256: mTriangleTable[i] = -(((i-256) / 256.0) - 1.0) == 1 - (i-256)/256
void cParticleWaveFormTable::TriangleTableBuild()
{
    s32 i = 0;
    f32* lpDst = mTriangleTable;
    do
    {
        f32 lfVal;
        if (i < KU_HALF_SIZE)
            lfVal = static_cast<f32>(i) * (1.0f / 256.0f);
        else
            lfVal = -(static_cast<f32>(i - KU_HALF_SIZE) * (1.0f / 256.0f) - 1.0f);
        *lpDst++ = lfVal;
    }
    while (++i < KU_TABLE_SIZE);
}

// cParticleWaveFormTable::Init @ 0x8290E7F0. DecFIGS ParticleWaveForm.cpp:158.
void cParticleWaveFormTable::Init()
{
    NoiseTableBuild();
    SawToothTableBuild();
    SawToothInvTableBuild();
    SinTableBuild();
    SquareTableBuild();
    TriangleTableBuild();
}
