#ifndef CGS_SOUND_CGSSOUNDUTILS_H
#define CGS_SOUND_CGSSOUNDUTILS_H

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "rw/math/vpu/vector3_operation.h"                      // rw::math::vpu::GetVector3_Zero (AverageTraitsZero<Vector3>)
#include "rw/math/fpu/scalar_operation.h"                       // rw::math::fpu::Clamp (Slope::GetValue)
#include "GameShared/GameClasses/Numeric/CgsRandom.h"   // CgsNumeric::Random (SelectionHistory mRandom)

#include <cmath>

// CgsSound::Utils - sound-subsystem math/utility helpers. The ONLY function homed
// here is the Slope copy-from-params constructor at 0x826A1F70; the surrounding
// SlopeParams and Slope surface is declared (per the DecFIGS DWARF + DWARF
// CgsSoundUtils.h) so the constructor can be bodied with member-by-name access.
// The remaining Slope methods (Initialize/GetValue/dtor) and the other utility
// classes (Curve, PathLine, InterpolateLine, Graph, ...) live in their own TUs and
// are intentionally not bodied here.
namespace CgsSound
{
namespace Utils
{

// ===== ADDITIVE GROW (BrnSound-B group: FrameInformation + HUDEffect::GameModeData) =====
// CgsSound::Utils::DataPoint<T> (DWARF CgsSoundUtils.h:417 for the bool
// instantiation; the same generic is used throughout the sound-logic state with
// many T). A two-sample value: the current value and the previous (pre-Update)
// value. The X360 `Update(v)` semantics are: mPreviousValue = mCurrentValue;
// mCurrentValue = v -- which the FrameInformation::UpdateFatalityFlag asm shows as
// the paired stores (cur at the value word, the displaced cur written to the
// previous word). All methods are header-inline (the X360 build inlines every
// DataPoint instantiation at its call site); zero-risk additive (no change to the
// existing Slope/SlopeParams surface).

// @0x826895D0 -- the signed clamp the sound code shares: Min(Max(value, low), high),
// built by inlining the branchless CgsNumeric::Max/Min. ⭐ IT WAS DEFINED WITH NO
// DECLARATION: the body has lived in GameShared/GameClasses/Numeric/
// CgsBranchlessOperations.cpp since that TU landed and no header ever published it, so
// every would-be caller outside that file saw an undeclared identifier. Declared here,
// in its own namespace's home, 2026-09-16 (the HUD game-mode audio lane needs it twice).
s32 IntClamp(s32 liValue, s32 liLow, s32 liHigh);

// DWARF CgsSoundUtils.cpp:783 `extern float32_t GetValueFromSpline(float32_t, const Matrix44&)`: the Y lane of the
// point (t^3, t^2, t) transformed by the curve matrix. Defined in CgsSoundUtils.cpp; ARTIST keeps no out-of-line copy
// (the unity inlines it into ShiftControl::UpdateRPM).
f32 GetValueFromSpline(f32 lfTVal, const Matrix44& lCurve);

template <typename T>
struct DataPoint
{
    DataPoint() : mCurrentValue(), mPreviousValue() {}
    explicit DataPoint(const T& lValue) : mCurrentValue(lValue), mPreviousValue(lValue) {}
    DataPoint(const T& lCurrent, const T& lPrevious)
        : mCurrentValue(lCurrent), mPreviousValue(lPrevious) {}
    // DWARF CgsSoundUtils.h:430: a user-declared copy constructor (WheelControl::UpdateParams
    // 0x826D06C0 copies through IsOnGround() and reads the byte after its float store).
    DataPoint(const DataPoint& lDataPoint)
        : mCurrentValue(lDataPoint.mCurrentValue), mPreviousValue(lDataPoint.mPreviousValue) {}

    const T& GetCurrent() const  { return mCurrentValue; }
    const T& GetPrevious() const { return mPreviousValue; }
    // DWARF CgsSoundUtils.h:484: every instantiation converts to its own T (`bool operator bool() const`,
    // `float32_t operator float32_t() const`, `int32_t operator int32_t() const`): the current value.
    operator T() const { return mCurrentValue; }
    // ARTIST compares the previous value against the current one (AmbienceEffect::UpdateParams
    // 0x8269B614 cmplw prev,cur; FxEffect::UpdateParams 0x826BC444).
    bool     HasChanged() const  { return mPreviousValue != mCurrentValue; }

    // DWARF CgsSoundUtils.h:43 / :46. "It changed, and it changed TO this value" --
    // FxEffect::UpdateParams @0x826BC444..0x826BC468 is the attested shape:
    //   cmp prev,cur ; beq -> skip ; cmpwi cur,1 ; bne -> skip
    bool HasChangedTo(const T& lValue) const
    { return mPreviousValue != mCurrentValue && mCurrentValue == lValue; }
    bool HasChangedFrom(const T& lValue) const
    { return mPreviousValue != mCurrentValue && mPreviousValue == lValue; }

    // DWARF CgsSoundUtils.h:926 `T GetDelta() const`: the step the last Update took.
    T GetDelta() const { return mCurrentValue - mPreviousValue; }

    // DecFIGS CgsSoundUtils.h:896 takes the sample by value. A caller can pass
    // GetPrevious(), so the sample must be captured before rotating the history.
    void Update(T lValue)
    {
        mPreviousValue = mCurrentValue;
        mCurrentValue  = lValue;
    }

    void Flush(T lValue)
    {
        mCurrentValue  = lValue;
        mPreviousValue = lValue;
    }

    DataPoint<T>& operator=(const T& lValue) { Update(lValue); return *this; }

    // DWARF CgsSoundUtils.h:501: user-declared member-wise copy assignment (ARTIST's TrafficInAir inlined Clear stores
    // `mfTimeInAir = DataPoint<f32>(0)` as two separate word stores, 0x826B72F0..0x826B7328, where the implicit copy
    // goes through a stack temporary and one doubleword store).
    DataPoint<T>& operator=(const DataPoint<T>& lDataPoint)
    {
        mCurrentValue  = lDataPoint.mCurrentValue;
        mPreviousValue = lDataPoint.mPreviousValue;
        return *this;
    }

    // ORDER mirrors the DWARF (mCurrentValue @ +0, mPreviousValue @ +sizeof(T)).
    T mCurrentValue;   // CgsSoundUtils.h:510
    T mPreviousValue;  // CgsSoundUtils.h:511
};

// CgsSound::Utils::Average<tuNumPoints, T> (DWARF CgsSoundUtils.h:627). A fixed
// ring buffer of tuNumPoints samples plus the cached running average. Layout
// (DWARF CgsSoundUtils.h:643-645): maPoints[tuNumPoints], then muNextPoint (u8),
// then mfAverage. Header-inline (every instantiation is folded at its call site on
// X360). Additive only.
// DWARF CgsSoundUtils.h:607 / :616. The zero an Average window is seeded with, per element type.
template <typename T>
struct AverageTraitsZero;

template <>
struct AverageTraitsZero<f32>
{
    static f32 GetZero() { return 0.0f; }                                           // :609
};

template <>
struct AverageTraitsZero<Vector3>
{
    static Vector3 GetZero() { return rw::math::vpu::GetVector3_Zero(); }           // :618
};

template <u32 tuNumPoints, typename T>
struct Average
{
    // DWARF CgsSoundUtils.h:629. The PS3 body (Average<3,float>::Average, 0x8EBA64) zeroes the points through
    // a u8 counted loop, then muNextPoint, then mfAverage; ARTIST's inlined copies do the same
    // (HybridExhaustControl::HybridExhaustControl 0x826AF9CC..0x826AF9F8, `clrlwi 24` index).
    // The zero comes from the element's AverageTraitsZero (DWARF CgsSoundUtils.h:607/:616; the unity dump
    // lists AverageTraitsZero<Vector3>::GetZero() twice in Average<9u,Vector3>::Average): a Vector3 window
    // is zeroed with GetVector3_Zero() (`vspltisw v0, 0`, AIPhysicsControl::AIPhysicsControl 0x826CE7E4),
    // not with a value-initialised stack temporary.
    Average()
    {
        for (u8 lu8 = 0; lu8 < tuNumPoints; ++lu8)
        {
            maPoints[lu8] = AverageTraitsZero<T>::GetZero();
        }
        muNextPoint = 0;
        mfAverage = AverageTraitsZero<T>::GetZero();
    }

    T GetAverage() const { return mfAverage; }

    // ARTIST's inlined copies (HybridExhaustControl::UpdateDeltaRPM 0x826B35A4..0x826B35C0): the average is
    // stored first, then the points through a u8 counter, then the cursor reset.
    void Flush(T lValue)   // by value (DWARF `Flush(float)`, :640): the sample is not reloaded in the loop
    {
        mfAverage = lValue;
        for (u8 lu8 = 0; lu8 < tuNumPoints; ++lu8)
        {
            maPoints[lu8] = lValue;
        }
        muNextPoint = 0;
    }

    // Record a new sample and refresh the cached window mean. ARTIST-anchored
    // (folded here 2026-08-25 from the retired rival CgsSoundAverage.h home):
    // @0x826A8138 (<3,f32>) / 0x826A8580 (<4>) / 0x826A80A8 (<5>) / 0x826A8348
    // (<9>) / 0x826A8218 (<10>) / 0x826A83D8 (<25>).
    //   - samples[cursor] = sample (stfsx f1, index*4, this);
    //   - cursor = (u8)(cursor + 1) % N (the X360 emits %N as reciprocal-multiply);
    //   - mfAverage seeded 0 then every slot summed INTO it (the asm re-stores the
    //     accumulator to the member each pass -- kept store-for-store);
    //   - mean = sum * (1/N) (the X360 uses per-N rounded literals, e.g.
    //     0.33333334f / 0.039999999f; 1/N here keeps the generic correct while each
    //     instantiation's codegen reproduces its own constant).
    void Record(T aSample)
    {
        maPoints[muNextPoint] = aSample;
        mfAverage = static_cast<T>(0);
        muNextPoint = static_cast<u8>(static_cast<u8>(muNextPoint + 1) % static_cast<s32>(tuNumPoints));

        // The window sum accumulates in the member itself (it is reloaded every pass: lfs 0x10(r3)) through
        // a u8 counter (clrlwi 24; cmplwi), then the mean is that sum times the pooled 1/N literal.
        for (u8 lu8 = 0; lu8 < tuNumPoints; ++lu8)
        {
            mfAverage += maPoints[lu8];
        }
        mfAverage *= (static_cast<T>(1) / static_cast<T>(tuNumPoints));
    }

    // ORDER mirrors the DWARF (maPoints @ +0, muNextPoint @ +tuNumPoints*sizeof(T),
    // mfAverage next).
    T   maPoints[tuNumPoints];  // CgsSoundUtils.h:643
    u8  muNextPoint;            // CgsSoundUtils.h:644
    T   mfAverage;              // CgsSoundUtils.h:645
};

// CgsSound::Utils::Average<9, rw::math::vpu::Vector3>::Record  @ 0x8268F1A0
// (IDA truncates the name to "rw::math::vpu::Vector3>::Record"; it is the
// instantiation AIPhysicsControl::UpdateParams @0x826CEA10 `bl`s for its
// mAverageVelocity window). The generic body above cannot instantiate for a
// vector (no scalar casts / operator*=), so the console's own lane-wise body is
// spelled out: samples[cursor] = v (stvx128 at cursor*16, +0x00); cursor =
// (cursor + 1) % 9 (the 0x38E38E39 mulhw); the accumulator at +0xA0 is zeroed
// then the nine samples are vaddfp'd into it; finally it is scaled by the
// vrefp+2-Newton reciprocal of flt_82004EF8 (== 9.0).
template <>
inline void Average<9u, Vector3>::Record(Vector3 aSample)
{
    maPoints[muNextPoint] = aSample;
    muNextPoint = static_cast<u8>(static_cast<u8>(muNextPoint + 1) % 9u);

    Vector3 lSum;
    lSum.mV = __vspltisw(0);
    mfAverage = lSum;
    for (u32 lu = 0; lu < 9u; ++lu)
    {
        lSum.mV = __vaddfp(lSum.mV, maPoints[lu].mV);
        mfAverage = lSum;   // faithful in-loop member store (stvx128 each pass)
    }
    const __vector4 lvNine = __vcfsx(__vspltisw(9), 0);
    const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
    __vector4 lvReciprocal = __vrefp(lvNine);
    __vector4 lvError = __vnmsubfp(lvReciprocal, lvNine, lvOne);
    lvReciprocal = __vmaddfp(lvReciprocal, lvError, lvReciprocal);
    lvError = __vnmsubfp(lvReciprocal, lvNine, lvOne);
    lvReciprocal = __vmaddfp(lvReciprocal, lvError, lvReciprocal);
    mfAverage.mV = __vmulfp(lvReciprocal, lSum.mV);
}

// ===== ADDITIVE GROW (Wave 5: RoadnoiseEffect::TransitionEnvelope) =====
// CgsSound::Utils::Curve::ECurveType (DWARF CgsSoundUtils.h:83). The interpolation
// curve selector shared by PathLine / InterpolateLine stages. Additive, zero-risk.
struct Curve
{
    enum ECurveType
    {
        E_LINEAR             = 0,
        E_POWER              = 1,
        E_EQ_PWR_SQ          = 2,
        E_ONE_MINUS_EQPWR    = 3,
        E_ONE_MINUS_EQPWR_SQ = 4,
    };

    // Map a [0..1] interpolation fraction through the selected curve shape (DWARF
    // CgsSoundUtils.h:276). Used by PathLine / InterpolateLine stage interpolation.
    static f32 GetOutput(f32 lfFraction, ECurveType leCurve);
};

// CgsSound::Utils::PathLine<tuNumStages> (DWARF CgsSoundUtils.h:120-181,1605). A
// multi-stage interpolation path: up to tuNumStages ramp stages, each with a length,
// start/finish level, linked flag and curve type, plus the running elapsed-time /
// current-stage / current-value cursor. Layout mirrors the DWARF (PathLine<2u>).
// FLAG (MINIMAL home): the stage-machine bodies (ClearStages / AddStage /
// AddLinkedStage / Update / GetValueFloat) live in their own recon slice and are
// DECLARATION-ONLY here; RoadnoiseEffect::TransitionEnvelope::Setup calls them BY NAME
// (the per-TU compile gate needs only the declarations). Members are public so the
// embedding TransitionEnvelope can seed mfCurrentValue as the X360 ctor/Setup do.
template <u32 tuNumStages>
struct PathLine
{
    // DWARF h:120. The PS3 body of PathLine<2>::PathLine (DecFIGS 0x8E9610) is ClearStages() followed by
    // `mbComplete = 1` (offset 52); ARTIST's inlined copies do the same: AISkidEffect 0x826D0800 calls
    // ClearStages (0x8268F278) and stores the completed flag (`stb 0x34`) after the call (0x826D080C).
    PathLine()
    {
        ClearStages();
        mbComplete = true;
    }

    void    ClearStages();
    s32     AddStage(f32 lfStart, f32 lfFinish, f32 lfLength, Curve::ECurveType leCurve);
    s32     AddLinkedStage(f32 lfFinish, f32 lfLength, Curve::ECurveType leCurve);
    // DWARF dwarfdump CgsSoundUtils.h:1645 -- void return. Reset then seed a single stage.
    void    Initialize(f32 lfStart, f32 lfFinish, f32 lfLength, Curve::ECurveType leCurve);
    // DWARF -- void return (the X360 body advances the cursor / stage and updates
    // mfCurrentValue in place; no caller uses a return value).
    void    Update(f32 lfDeltaTime);
    // CgsSoundUtils.h:177.  Before advancing, replace the active stage's finish
    // value; when the path completes, keep the output pinned to that live target.
    // WheelControl uses this while merging its airborne throttle envelope back
    // into the driver's current throttle.
    void    Update(f32 lfDeltaTime, f32 lfFinish);
    // DWARF CgsSoundUtils.h:821 (declared in the class, no .cpp definition: header-inline). The PS3 body is
    // the one load at header line 823; ARTIST reads +0x30 of the object at every caller
    // (AISkidEffect::UpdateParams 0x826B9170 / 0x826B9244 `lfs 0x68(this)`).
    f32     GetValueFloat() const { return mfCurrentValue; }

    // ORDER mirrors the DWARF (PathLine<2u>). Public for the embedding envelope's seed.
    f32               maLength[tuNumStages];      // CgsSoundUtils.h:170
    f32               maStart[tuNumStages];       // CgsSoundUtils.h:171
    f32               maFinish[tuNumStages];      // CgsSoundUtils.h:172
    bool              maIsLinked[tuNumStages];    // CgsSoundUtils.h:173
    Curve::ECurveType maCurveTypes[tuNumStages];  // CgsSoundUtils.h:174
    s32               mnNumStages;                // CgsSoundUtils.h:176
    s32               mnCurrentStage;             // CgsSoundUtils.h:177
    f32               mfElapsedTime;              // CgsSoundUtils.h:178
    f32               mfCurrentValue;             // CgsSoundUtils.h:180
    bool              mbComplete;                 // CgsSoundUtils.h:181
};

// DWARF CgsSoundUtils.h:130 (declared in the class, defined in this header). ARTIST keeps one out-of-line
// instance per size (<2> 0x8268F278, <3> 0x8268EEA0, 88 B each) and inlines it into the constructors that
// loop over arrays (RoadnoiseEffect's envelopes); a header-defined member has no usable register footprint
// at its callers, which is how the SweetenersEffect / AISkidEffect constructors keep their PathLine pointer
// in a saved register across the call.
template <u32 tuNumStages>
void PathLine<tuNumStages>::ClearStages()
{
    mfElapsedTime  = 0.0f;
    mnNumStages    = 0;
    mfCurrentValue = 0.0f;
    mnCurrentStage = 0;

    for (s32 li = 0; li < static_cast<s32>(tuNumStages); ++li)
    {
        maLength[li]     = 0.0f;
        maStart[li]      = 0.0f;
        maFinish[li]     = 0.0f;
        maIsLinked[li]   = false;
        maCurveTypes[li] = Curve::E_LINEAR;
    }

    mbComplete = true;
}

// CgsSound::Utils::InterpolateLine (DWARF CgsSoundUtils.h:243-250,281). A single
// interpolation ramp: start->finish over a length with a curve, plus the running
// elapsed-time / current-value cursor and a completed flag. sizeof = 28 (0x1C) --
// four f32 + the s32 curve enum + f32 current + bool, padded to alignof 4.
// The ramp bodies (Initialize / Reset / Update) are reconstructed
// in CgsSoundUtils.cpp from ARTIST/DecFIGS. Embedding classes (ShiftControl, ...)
// default-construct the member. mbComplete defaults to true (the X360 default
// ctor's `stb 1` @ +0x18).
struct InterpolateLine
{
    // DWARF CgsSoundUtils.h:198. Every ARTIST copy stores the curve type and the completed flag
    // apart from the floats, and the floats as value, elapsed, length, finish, start
    // (EngineControl::EngineControl 0x826B2B38.., WheelControl::WheelControl 0x826CFDB4..);
    // the XDK compiler keeps independent stores in statement order.
    InterpolateLine()
    {
        meCurveTypes = Curve::E_LINEAR;
        mfCurrentValue = 0.0f;
        mbComplete = true;
        mfElapsedTime = 0.0f;
        mfLength = 0.0f;
        mfFinish = 0.0f;
        mfStart = 0.0f;
    }

    // DWARF homes Initialize and Reset in CgsSoundUtils.cpp (:466 / :501); ARTIST has no
    // out-of-line copy because every caller sits in BrnSoundUnity with that file (D1).
    void Initialize(f32 lfStart, f32 lfFinish, f32 lfLength, Curve::ECurveType leCurve);
    void Reset(f32 lfValue);
    // Header-inline: DWARF has no CgsSoundUtils.cpp definition; the reference header defines it
    // inline (CgsSoundUtils.h:543).
    f32  GetValueFloat() const { return mfCurrentValue; }
    s32  GetValueInt() const { return static_cast<s32>(mfCurrentValue); }
    void Update(f32 lfDeltaTime);
    // DWARF homes the two-argument Update at CgsSoundUtils.cpp:489 (parameter lfNewFinish); like Initialize and
    // Reset it has no ARTIST copy of its own, so ShiftControl::UpdateThrottle 0x826CC4F0.. inlines it from the unity.
    void Update(f32 lfDeltaTime, f32 lfNewFinish);
    bool IsFinished() const { return mbComplete; }
    f32  GetElapsedTime() const { return mfElapsedTime; }
    f32  GetTotalDuration() const { return mfLength; }
    f32  GetTimeRemaining() const
    {
        return mbComplete ? 0.0f : (mfLength - mfElapsedTime);
    }

    // ORDER mirrors the DWARF.
    f32               mfElapsedTime;   // CgsSoundUtils.h:243  (+0x00)
    f32               mfLength;        // CgsSoundUtils.h:244  (+0x04)
    f32               mfStart;         // CgsSoundUtils.h:245  (+0x08)
    f32               mfFinish;        // CgsSoundUtils.h:246  (+0x0C)
    Curve::ECurveType meCurveTypes;    // CgsSoundUtils.h:247  (+0x10)
    f32               mfCurrentValue;  // CgsSoundUtils.h:249  (+0x14)
    bool              mbComplete;      // CgsSoundUtils.h:250  (+0x18)
};

// CgsSoundUtils.h:387. Piecewise-linear graph over an authored Vector2 table.
// ARTIST's HybridExhaustControl embeds this exact type with a Vector2[6] table;
// Vector2 is a four-lane RenderWare value, but only x/y participate here.
#ifdef GetYValue
#undef GetYValue // wingdi.h CMYK helper collides with the original sound-utility method
#endif
struct Graph
{
    Graph(Vector2* lpaPoints, u8 luNumOfPoints)
        : maPoints(lpaPoints), muNumOfPoints(luNumOfPoints) {}

    f32 GetYValue(f32 lfX) const;

    Vector2* maPoints;
    u8       muNumOfPoints;
};

// CgsSoundUtils.h:526/557. The original spelling is "SqaureWave". It is a
// random-period boolean oscillator used by the damaged-engine throttle/window
// logic. The embedded Random supplies the exact buffered LCG used by ARTIST.
struct MinMax
{
    MinMax() : mfMin(0.0f), mfMax(0.0f) {}
    MinMax(f32 lfMin, f32 lfMax) : mfMin(lfMin), mfMax(lfMax) {}

    f32 mfMin;
    f32 mfMax;
};

struct SqaureWave
{
    // DWARF h:559. ARTIST's inlined constructor (SweetenersEffect 0x826CF324..0x826CF354, ClutchControl
    // 0x826CD640..0x826CD66C) stores the two windows' zeros, mbValueIsHigh = 1 and mfTime = 0, and never
    // touches mRandom: the generator is only primed by Construct.
    SqaureWave()
        : mUpTimeWindow(), mDownTimeWindow(), mfTime(0.0f), mbValueIsHigh(true)
    {
    }

    // DWARF h:569. ARTIST 0x826AB650 (out of line): mbValueIsHigh = 1, the generator primed from the seed,
    // the two windows stored, then the first level's duration drawn from the UP window (mfTime).
    void Construct(u64 luSeed, MinMax lUpTimeWindow, MinMax lDownTimeWindow)
    {
        mbValueIsHigh = true;
        mRandom.SetSeed(luSeed);
        mUpTimeWindow = lUpTimeWindow;
        mDownTimeWindow = lDownTimeWindow;
        mfTime = mRandom.RandomFloat(mUpTimeWindow.mfMin, mUpTimeWindow.mfMax);
    }

    DataPoint<bool> Update(f32 lfDeltaTime)
    {
        mfTime -= lfDeltaTime;
        if (mfTime < 0.0f)
        {
            if (mbValueIsHigh)
            {
                mbValueIsHigh = false;
                mfTime = mRandom.RandomFloat(mDownTimeWindow.mfMin, mDownTimeWindow.mfMax);
                return DataPoint<bool>(false, true);
            }
            mbValueIsHigh = true;
            mfTime = mRandom.RandomFloat(mUpTimeWindow.mfMin, mUpTimeWindow.mfMax);
            return DataPoint<bool>(true, false);
        }
        return DataPoint<bool>(mbValueIsHigh, mbValueIsHigh);
    }

    MinMax             mUpTimeWindow;
    MinMax             mDownTimeWindow;
    f32                mfTime;
    bool               mbValueIsHigh;
    CgsNumeric::Random mRandom;
};

// Slope input/output range parameters (DWARF CgsSoundUtils.h:258). Four f32:
// the input range [mfMinInput, mfMaxInput] mapped to [mfMinOutput, mfMaxOutput].
struct SlopeParams
{
    SlopeParams()
    {
        Reset();
    }

    SlopeParams(f32 lfMinInput, f32 lfMaxInput, f32 lfMinOutput, f32 lfMaxOutput)
        : mfMinInput(lfMinInput)
        , mfMaxInput(lfMaxInput)
        , mfMinOutput(lfMinOutput)
        , mfMaxOutput(lfMaxOutput)
    {
    }

    void Reset()
    {
        mfMinInput  = 0.0f;
        mfMaxInput  = 0.0f;
        mfMinOutput = 0.0f;
        mfMaxOutput = 0.0f;
    }

    f32 mfMinInput;    // CgsSoundUtils.h:287
    f32 mfMaxInput;    // CgsSoundUtils.h:288
    f32 mfMinOutput;   // CgsSoundUtils.h:289
    f32 mfMaxOutput;   // CgsSoundUtils.h:290
};

// Linear input->output mapper backed by a SlopeParams (DWARF CgsSoundUtils.h:305).
class Slope
{
public:
    Slope();
    // DWARF CgsSoundUtils.h:312, header-inline: ARTIST holds no out-of-line copy and expands it in ClutchControl::
    // GenerateDamagedWindow (0x826CE13C..0x826CE1A0) with the same degenerate-span guard as the SlopeParams constructor
    // (an input span under 1e-6 is widened by 1e-6, so GetValue never divides by zero).
    Slope(f32 lfMinInput, f32 lfMaxInput, f32 lfMinOutput, f32 lfMaxOutput)
    {
        mParams = SlopeParams(lfMinInput, lfMaxInput, lfMinOutput, lfMaxOutput);   // ARTIST copies the temporary word by word
        if (std::fabs(mParams.mfMaxInput - mParams.mfMinInput) < 0.000001f)
        {
            mParams.mfMaxInput += 0.000001f;
        }
    }

    // Copy-from-params constructor. Recovered from the X360 ctor at 0x826A1F70:
    //
    //   result[0..3] = params[0..3];               // copy the 4 range floats
    //   if (fabs(mfMaxInput - mfMinInput) < 1e-6)   // degenerate input span?
    //       mfMaxInput += 1e-6;                     // nudge so GetValue never /0
    //
    // The DWARF declares Slope(const SlopeParams&); the asm zeroes mParams then
    // copies each of the four floats from the source and guards the input span.
    Slope(const SlopeParams& params);

    ~Slope();

    // DWARF CgsSoundUtils.h:325, header-inline: the linear output (ARTIST expands the clamp and the lerp in place).
    f32 GetValue(f32 lfInput) const
    {
        const f32 lfFraction = rw::math::fpu::Clamp(
            (lfInput - mParams.mfMinInput) / (mParams.mfMaxInput - mParams.mfMinInput), 0.0f, 1.0f);
        return (mParams.mfMaxOutput - mParams.mfMinOutput) * lfFraction + mParams.mfMinOutput;
    }
    // DWARF CgsSoundUtils.h:330. The input mapped onto [0, 1] (the fsel clamp), through the curve,
    // onto the output range. @0x826897F0 -- see CgsSoundUtils.cpp.
    f32 GetValue(f32 lfInput, Curve::ECurveType leCurve) const;

    void Initialize(f32 lfMinInput, f32 lfMaxInput, f32 lfMinOutput, f32 lfMaxOutput);
    void Initialize(const SlopeParams& params);

    const SlopeParams& GetParams() const { return mParams; }

private:
    SlopeParams mParams;   // CgsSoundUtils.h:346
};

// ===== ADDITIVE GROW (Wave 49): CgsSound::Utils::SelectionHistory =====
// A recently-used-selection tracker: a monotonic timestamp plus a per-selection Item
// table. Update(i) stamps slot i with the current time; the FindResult+std::sort path
// (collision-manager TU) picks the least-recently-used selection; Randomize reshuffles
// on timestamp wrap. DWARF-attested instantiation SelectionHistory<512u,uint16_t,
// uint16_t,65536ull> (references/DecFIGS/dwarfdump/.../CgsSoundUtils.h:965).
//
// LAYOUT (asm-confirmed, X360 32-bit; DWARF CgsSoundUtils.h:971-977):
//   +0x00  TimeStampType mCurrentTimeStamp   (u16)
//   +0x10  CgsNumeric::Random mRandom        (0x30 bytes)
//   +0x40  Item maHistory[KU_SIZE]           (Item = { u16 mTimeStamp }, stride 2)
//   sizeof == 0x440 for KU_SIZE==512.
//
// Bodies (LessThanTimeStamp / Randomize / ctor / Update) live in CgsSoundUtils.cpp as an
// explicit instantiation. FindOldest / FindRandomOldest are other-TU surface and stay
// declaration-only here. LessThanTimeStamp is a public static predicate (used as the
// std::sort fn-ptr in the collision-manager TU; the X360 leaf @0x82690D40 is 2-arg / no-this).
template <u32 tuSize, typename StoredType, typename TimeStampType, u64 tuModulo>
class SelectionHistory
{
public:
    // DWARF CgsSoundUtils.h:663/967 -- the exposed capacity constant (== 512).
    static const u32 KU_SIZE = tuSize;

    // DWARF CgsSoundUtils.h:769. One history slot: the last-use timestamp of a selection.
    struct Item
    {
        Item() : mTimeStamp(0) {}
        TimeStampType mTimeStamp;   // CgsSoundUtils.h:770
    };

    // DWARF CgsSoundUtils.h:774. Scratch pair used by the oldest-N search + std::sort.
    // The constructor (DWARF h:778) seeds the "never selected" sentinel: the array construction
    // loop inlined in FindRandomOldest stores 0xFFFF / 0x200 (ARTIST 0x82702884..0x827028A0;
    // PS3 GetRandomSampleID<crashbin> 0x8F6760 the same -1 / 512).
    struct FindResult
    {
        FindResult() : mTimeStamp(static_cast<TimeStampType>(-1)), mIndex(KU_SIZE) {}
        TimeStampType mTimeStamp;   // CgsSoundUtils.h:775
        StoredType    mIndex;       // CgsSoundUtils.h:776
    };

    // @ 0x826DC9C8 -- default ctor (clear + default-prime mRandom + Randomize(0xDEADF00D)).
    SelectionHistory();

    // DWARF CgsSoundUtils.h:673 -- other-TU body; declared-only here.
    TimeStampType FindOldest() const;

    // @ 0x826C5900 -- reseed mRandom, rebuild identity permutation, Fisher-Yates shuffle.
    void Randomize(unsigned int luSeed);

    // @ 0x826C6800 -- stamp maHistory[lSelection]; re-randomise on timestamp wrap.
    void Update(TimeStampType lSelection);

    // @ 0x82702840 -- FindRandomOldest<LookupType, tuNOldest>. Build a FindResult scratch
    // table { maHistory[item].mTimeStamp, item } for the luNumOfItems candidate selections,
    // sort ascending by timestamp, then return a random pick's mIndex from the oldest
    // (luNumOfItems/2 + 1) entries. X360-attested member-template instance <unsigned short,32>;
    // used by CollisionStateManager::GetRandomSampleID<Attrib::Gen::*> in the collision TU.
    template <typename LookupType, u32 tuNOldest>
    StoredType FindRandomOldest(const LookupType* lpaItems, u16 luNumOfItems);

    // @ 0x82690D40 -- FindResult timestamp comparator. STATIC: used as the std::sort
    // predicate (fn-ptr) in the collision-manager TU.
    static bool LessThanTimeStamp(const FindResult& lkrLeft, const FindResult& lkrRight);

private:
    // ORDER mirrors the DWARF (CgsSoundUtils.h:971-977).
    TimeStampType      mCurrentTimeStamp;   // +0x00  CgsSoundUtils.h:791
    CgsNumeric::Random mRandom;             // +0x10  CgsSoundUtils.h:792
    Item               maHistory[tuSize];   // +0x40  CgsSoundUtils.h:793
};

}
}

#endif // CGS_SOUND_CGSSOUNDUTILS_H
