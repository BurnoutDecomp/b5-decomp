
#include "GameSource/World/AI/PID/BrnPIDController.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT

// ARTIST builds this file inside the BrnWorldAIUnity unit and bakes its path into every assert
// (0x820C57C0).
#define CGS_ARTIST_UNITY_BRNPIDCONTROLLER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/PID/BrnPIDController.cpp"

// PIDController::Prepare [X360 0x82775AE8]
// Initialise the controller: store the {P,I,D} coefficients, clear the integral and the
// error/time-step history, and reset the ring-buffer indices to "empty" (-1 / 0).
void PIDController::Prepare(const f32* lafCoefficientValues)
{
    SetCoefficients(lafCoefficientValues);   // PS3 :53
    Clear();
}

// PIDController::SetCoefficients (DWARF BrnPIDController.cpp:196; no ARTIST copy, inlined in Prepare 0x82775AE8).
void PIDController::SetCoefficients(const f32* lafCoefficientValues)
{
    mfPCoefficient = lafCoefficientValues[E_COEFFICIENT_P];
    mfICoefficient = lafCoefficientValues[E_COEFFICIENT_I];
    mfDCoefficient = lafCoefficientValues[E_COEFFICIENT_D];
}

// PIDController::Clear (DWARF BrnPIDController.cpp:212; no ARTIST copy, inlined in Prepare 0x82775AE8).
void PIDController::Clear()
{
    mn8CurrentIndex       = -1;
    mn8PreviousIndex      = -1;
    mfCurrentIntegral     = 0.0f;
    mn8NumErrorsRecorded  = 0;

    for (s32 i = 0; i < KI_PIDCONTROLLER_NUM_SLOTS; ++i)
    {
        mafError[i]    = 0.0f;
        mafTimeStep[i] = 0.0f;
    }
}

// PIDController::Record [X360 0x82775B48]
// Push one (error, timeStep) sample into the ring buffer and maintain the running integral.
// When the buffer is already full the oldest sample's contribution is removed (the slot about
// to be overwritten) before the newest error*timeStep contribution is added -- a sliding-window
// rectangular integral. Indices advance modulo KI_PIDCONTROLLER_NUM_SLOTS.
void PIDController::Record(f32 lfError, f32 lfTimeStep)
{
    mn8PreviousIndex = mn8CurrentIndex;
    const bool lbBufferFull = (mn8NumErrorsRecorded == KI_PIDCONTROLLER_NUM_SLOTS);
    mn8CurrentIndex = static_cast<s8>((mn8PreviousIndex + 1) % KI_PIDCONTROLLER_NUM_SLOTS);

    if (lbBufferFull)
    {
        // Remove the sample that is about to be overwritten from the running integral.
        mfCurrentIntegral -= mafError[mn8CurrentIndex] * mafTimeStep[mn8CurrentIndex];
    }

    mafError[mn8CurrentIndex]    = lfError;
    mafTimeStep[mn8CurrentIndex] = lfTimeStep;

    mfCurrentIntegral += lfError * lfTimeStep;

    s32 ln32NumRecorded = mn8NumErrorsRecorded + 1;
    if (ln32NumRecorded >= KI_PIDCONTROLLER_NUM_SLOTS)
        ln32NumRecorded = KI_PIDCONTROLLER_NUM_SLOTS;
    mn8NumErrorsRecorded = static_cast<s8>(ln32NumRecorded);
}

// =============================================================================
// PIDController -- out-of-line bodies (global namespace in DWARF, BrnPIDController.h:58).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   PIDController::GetError           @ 0x827683A0
//   PIDController::GetErrorDerivative @ 0x82768440
//   PIDController::GetOutput          @ 0x82768550
//   PIDController::Prepare            @ 0x82775AE8
//   PIDController::Record             @ 0x82775B48
// =============================================================================

// PIDController::GetError [X360 0x827683A0]
// Latest recorded error, or 0 if nothing recorded yet.
f32 PIDController::GetError()
{
    if (mn8NumErrorsRecorded >= 1)
    {
        CGS_ASSERT_AT((mn8CurrentIndex >= 0) && (mn8CurrentIndex < KI_PIDCONTROLLER_NUM_SLOTS),
                      "(mn8CurrentIndex >= 0) && (mn8CurrentIndex < KI_PIDCONTROLLER_NUM_SLOTS)",
                      CGS_ARTIST_UNITY_BRNPIDCONTROLLER_CPP_FILE, 284);

        return mafError[mn8CurrentIndex];
    }

    return 0.0f;
}

// PIDController::GetErrorDerivative [X360 0x82768440]
// (currentError - previousError) / currentTimeStep. Guards a tiny/zero time step by
// returning a large sentinel derivative (999999.0f).
f32 PIDController::GetErrorDerivative()
{
    if (mn8NumErrorsRecorded >= 2)
    {
        CGS_ASSERT_AT((mn8CurrentIndex >= 0) && (mn8CurrentIndex < KI_PIDCONTROLLER_NUM_SLOTS),
                      "(mn8CurrentIndex >= 0) && (mn8CurrentIndex < KI_PIDCONTROLLER_NUM_SLOTS)",
                      CGS_ARTIST_UNITY_BRNPIDCONTROLLER_CPP_FILE, 333);
        CGS_ASSERT_AT((mn8PreviousIndex >= 0) && (mn8PreviousIndex < KI_PIDCONTROLLER_NUM_SLOTS),
                      "(mn8PreviousIndex >= 0) && (mn8PreviousIndex < KI_PIDCONTROLLER_NUM_SLOTS)",
                      CGS_ARTIST_UNITY_BRNPIDCONTROLLER_CPP_FILE, 334);

        const s32 lnCurrentIndex = mn8CurrentIndex;
        const f32 lfTimeInterval = mafTimeStep[lnCurrentIndex];
        // 0x827684F4 `fcmpu dt, 0.001 (flt_82013F90)` ; 0x827684F8 `ble` -> the 999999.0 sentinel
        // (flt_820C5864). ble is bc 4,gt: taken on <= AND on unordered, so only an ordered
        // dt > 0.001 divides (crash parity FX-AINAN2; `dt <= 0.001f` divided a NaN step).
        if (lfTimeInterval > 0.001f)
        {
            const f32 lfDifference = mafError[lnCurrentIndex] - mafError[mn8PreviousIndex];
            return lfDifference / lfTimeInterval;
        }

        return 999999.0f;
    }

    return 0.0f;
}

// PIDController::GetOutput [X360 0x82768550]
// PID law: P*error + I*integral + D*derivative. The integral term is snapshotted into a
// register before GetErrorDerivative() is evaluated (matches the X360 evaluation order).
f32 PIDController::GetOutput()
{
    const f32 lfIntegral = mfCurrentIntegral;
    const f32 lfDerivativeTerm = GetErrorDerivative() * mfDCoefficient;
    return (GetError() * mfPCoefficient) + (mfICoefficient * lfIntegral) + lfDerivativeTerm;
}

// The rest has no ARTIST copy: AutoTunedPID is its only caller and the linker drops both. PS3 0x9D5A08, 0x9D5BC8,
// 0x9B5F18, 0x9B60A8 and 0x9D6258.
void PIDController::SetCoefficient(EPIDCoefficient leCoefficientToSet, f32 lfCoefficientValue)
{
    switch (leCoefficientToSet)
    {
    case E_COEFFICIENT_P: mfPCoefficient = lfCoefficientValue; break;
    case E_COEFFICIENT_I: mfICoefficient = lfCoefficientValue; break;
    case E_COEFFICIENT_D: mfDCoefficient = lfCoefficientValue; break;
    default:
        CGS_FAIL_STREAM_AT("Invalid coefficient enum " << static_cast<s32>(leCoefficientToSet) << "\n", CGS_ARTIST_UNITY_BRNPIDCONTROLLER_CPP_FILE, 102);
        break;
    }
}

f32 PIDController::GetCoefficient(EPIDCoefficient leCoefficientToGet)
{
    switch (leCoefficientToGet)
    {
    case E_COEFFICIENT_P: return mfPCoefficient;
    case E_COEFFICIENT_I: return mfICoefficient;
    case E_COEFFICIENT_D: return mfDCoefficient;
    default:
        CGS_FAIL_STREAM_AT("Invalid coefficient enum " << static_cast<s32>(leCoefficientToGet) << "\n", CGS_ARTIST_UNITY_BRNPIDCONTROLLER_CPP_FILE, 139);
        return 0.0f;
    }
}

f32 PIDController::GetErrorIntegral()
{
    return mfCurrentIntegral;
}

f32 PIDController::CalculateIntegralDirectly()
{
    f32 lfIntegral = 0.0f;
    for (s32 i = 0; i < mn8NumErrorsRecorded; ++i)
    {
        lfIntegral += mafError[i] * mafTimeStep[i];
    }
    return lfIntegral;
}

void PIDController::DumpState()
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> Num errors recorded: " << static_cast<s32>(mn8NumErrorsRecorded) << ". Current index: " << static_cast<s32>(mn8CurrentIndex) << ". Previous index: " << static_cast<s32>(mn8PreviousIndex) << ".\n";
    }
    for (s32 i = 0; i < KI_PIDCONTROLLER_NUM_SLOTS; ++i)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << ">>> Slot " << i << ": Error: " << mafError[i] << " Timestep: " << mafTimeStep[i] << "\n";
        }
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>>\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> Current P term: Coefficient " << mfPCoefficient << " * Error      " << GetError() << " = " << mfPCoefficient * GetError() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> Current I term: Coefficient " << mfICoefficient << " * Integral   " << GetErrorIntegral() << " = " << mfICoefficient * GetErrorIntegral() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> Current D term: Coefficient " << mfDCoefficient << " * Derivative " << GetErrorDerivative() << " = " << mfDCoefficient * GetErrorDerivative() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>>\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> Final output: " << GetOutput() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> Integral: " << GetErrorIntegral() << ". Calculated directly: " << CalculateIntegralDirectly() << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>\n";
    }
}
