#include "GameSource/World/AI/PID/BrnAutoTunedPID.h"

#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"        // gpDebugPrint
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"               // rw::math::vpu::IsZero / IsSimilar / Abs / Min / Max

// ARTIST links no function of this file; its two constants prove that the unit compiles it. The bodies, names and lines
// are the PS3 build's (0x9B63CC..0x9B6540, 0x9D5D8C..0x9D6048, 0x9D93F8).

namespace BrnAI
{
// DWARF BrnAutoTunedPID.cpp:40..:46.
const s32 KI_FRAME_GAP_TO_TUNE_COEFFICIENT = 10;
const f32 KF_COEFFICIENT_TUNING_FACTOR     = 0.003f;   // 0x820C480C
const f32 KF_MIN_CHANGE_IN_COEFFICIENT     = 0.001f;   // 0x820C4810

s32 giInstanceCounter = 0;   // :58

f32 Sign(f32 lfValue)   // :63
{
    return (lfValue < 0.0f) ? -1.0f : 1.0f;
}

void AutoTunedPID::Prepare(const f32* lafCoefficientValues, const f32* lafDeltaCoefficientValues)   // :86
{
    mPIDController.Prepare(lafCoefficientValues);

    mnUpdateCount = 0;
    mbEnableTuning = true;
    meCoefficientToBeTuned = E_COEFFICIENT_P;
    mbLastValuesValid = false;
    mfLastCoefficientValue = 0.0f;
    mfLastErrorValue = 0.0f;

    for (s32 liCoeffIndex = 0; liCoeffIndex < E_COEFFICIENT_COUNT; ++liCoeffIndex)
    {
        mafMinCoefficientValues[liCoeffIndex] = lafCoefficientValues[liCoeffIndex] - lafDeltaCoefficientValues[liCoeffIndex];
        mafMaxCoefficientValues[liCoeffIndex] = lafCoefficientValues[liCoeffIndex] + lafDeltaCoefficientValues[liCoeffIndex];
    }

    mAutoTunedPIDCounter = giInstanceCounter++;
}

void AutoTunedPID::Release()   // :121
{
}

void AutoTunedPID::SetCoefficients(const f32* lafCoefficientValues)   // :137
{
    mPIDController.SetCoefficients(lafCoefficientValues);
    meCoefficientToBeTuned = E_COEFFICIENT_P;
    mbLastValuesValid = false;
    mfLastCoefficientValue = 0.0f;
    mfLastErrorValue = 0.0f;
}

void AutoTunedPID::Clear()   // :158
{
    mPIDController.Clear();
    meCoefficientToBeTuned = E_COEFFICIENT_P;
    mbLastValuesValid = false;
    mfLastCoefficientValue = 0.0f;
    mfLastErrorValue = 0.0f;
}

void AutoTunedPID::Record(f32 lfError, f32 lfTimeStep)   // :196
{
    mPIDController.Record(lfError, lfTimeStep);

    if (mbEnableTuning)
    {
        CheckTuneCurrentCoefficient();
    }

    ++mnUpdateCount;
}

f32 AutoTunedPID::GetOutput()   // :220
{
    const f32 lfOutput = mPIDController.GetOutput();
    return lfOutput;
}

void AutoTunedPID::DumpState()   // :236
{
    mPIDController.DumpState();

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> mnUpdateCount:          " << mnUpdateCount << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> meCoefficientToBeTuned: " << static_cast<s32>(meCoefficientToBeTuned) << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> mbLastValuesValid:      " << mbLastValuesValid << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> mfLastCoefficientValue: " << mfLastCoefficientValue << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>> mfLastErrorValue: \t\t" << mfLastErrorValue << "\n";
    }
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << ">>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>\n";
    }
}

void AutoTunedPID::CheckTuneCurrentCoefficient()   // :259
{
    if (mnUpdateCount % KI_FRAME_GAP_TO_TUNE_COEFFICIENT != 0)
    {
        return;
    }

    const f32 lfCurrentError = mPIDController.GetError();                                   // :267
    const f32 lfCurrentCoefficient = mPIDController.GetCoefficient(meCoefficientToBeTuned); // :268

    if (mbLastValuesValid)
    {
        const f32 lfChangeInError = lfCurrentError - mfLastErrorValue;                      // :277
        const f32 lfChangeInCoefficient = lfCurrentCoefficient - mfLastCoefficientValue;    // :278
        f32 lfChangeToApplyToCoefficient;                                                   // :279

        if (rw::math::vpu::Abs(lfChangeInCoefficient) < KF_MIN_CHANGE_IN_COEFFICIENT)
        {
            // Too small a change to divide by: step a fixed amount, away from a limit it stands on.
            f32 lfSignCalculation;                                                          // :305

            if (rw::math::vpu::IsZero(rw::math::vpu::VecFloat(lfChangeInCoefficient)))
            {
                if (rw::math::vpu::IsSimilar(rw::math::vpu::VecFloat(mafMinCoefficientValues[meCoefficientToBeTuned]), rw::math::vpu::VecFloat(lfCurrentCoefficient)))
                {
                    lfSignCalculation = 1.0f;
                }
                else if (rw::math::vpu::IsSimilar(rw::math::vpu::VecFloat(mafMaxCoefficientValues[meCoefficientToBeTuned]), rw::math::vpu::VecFloat(lfCurrentCoefficient)))
                {
                    lfSignCalculation = -1.0f;
                }
                else
                {
                    lfSignCalculation = 1.0f;
                }
            }
            else
            {
                lfSignCalculation = -Sign(lfCurrentError) * Sign(lfChangeInError) * Sign(lfChangeInCoefficient);
            }

            // The PS3 build folds both products (0.0012, 0x9D5DF4).
            if (lfSignCalculation > 0.0f)
            {
                lfChangeToApplyToCoefficient = KF_COEFFICIENT_TUNING_FACTOR * 0.4f;
            }
            else
            {
                lfChangeToApplyToCoefficient = -KF_COEFFICIENT_TUNING_FACTOR * 0.4f;
            }
        }
        else
        {
            const f32 lfChangeInErrorWithCoefficient = lfChangeInError / lfChangeInCoefficient;   // :266
            lfChangeToApplyToCoefficient = lfChangeInErrorWithCoefficient * (lfCurrentError * -KF_COEFFICIENT_TUNING_FACTOR);
        }

        f32 lfCoefficientToSet = lfCurrentCoefficient + lfChangeToApplyToCoefficient;       // :350
        lfCoefficientToSet = rw::math::vpu::Max<f32>(lfCoefficientToSet, mafMinCoefficientValues[meCoefficientToBeTuned]);
        lfCoefficientToSet = rw::math::vpu::Min<f32>(lfCoefficientToSet, mafMaxCoefficientValues[meCoefficientToBeTuned]);
        mPIDController.SetCoefficient(meCoefficientToBeTuned, lfCoefficientToSet);
    }

    mfLastCoefficientValue = lfCurrentCoefficient;
    mfLastErrorValue = lfCurrentError;
    mbLastValuesValid = true;
}

void AutoTunedPID::CheckSwapCoefficientToBeTuned()   // :375
{
}

void AutoTunedPID::ThisIsAnInvalidTuningFrame()   // :405
{
    mbLastValuesValid = false;
}

void AutoTunedPID::GetDebugData(AutoTunedPIDDebugData* lpOutputData)   // :421
{
    lpOutputData->meCoefficientToBeTuned = meCoefficientToBeTuned;
    lpOutputData->mfPCoefficient = mPIDController.GetCoefficient(E_COEFFICIENT_P);
    lpOutputData->mfICoefficient = mPIDController.GetCoefficient(E_COEFFICIENT_I);
    lpOutputData->mfDCoefficient = mPIDController.GetCoefficient(E_COEFFICIENT_D);
}

void AutoTunedPID::SetEnableTuning(bool lbEnableTuning)   // :439
{
    mbEnableTuning = lbEnableTuning;
}
}
