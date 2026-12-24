#pragma once
#include "GameSource/World/AI/PID/BrnPIDController.h"

namespace BrnAI
{
    // ARTIST AIDebugComponent::Construct 0x82767188..0x82767198.
    struct AutoTunedPIDDebugData
    {
        // DWARF BrnAutoTunedPID.h:54, defined in the class: inlined by AIDebugComponent::Construct
        // (DWARF lists AutoTunedPIDDebugData::Clear there; ARTIST 0x82767188..0x82767198).
        void Clear()
        {
            meCoefficientToBeTuned = E_COEFFICIENT_COUNT;
            mfPCoefficient = 0.0f;
            mfICoefficient = 0.0f;
            mfDCoefficient = 0.0f;
        }

        EPIDCoefficient meCoefficientToBeTuned;
        f32 mfPCoefficient;
        f32 mfICoefficient;
        f32 mfDCoefficient;
    };

    // DWARF BrnAutoTunedPID.h:69: a PID controller that nudges its own coefficients. ARTIST compiles it (its constants
    // stand at 0x820C480C / 0x820C4810) and links none of it, so the bodies follow the PS3 build.
    struct AutoTunedPID
    {
    public:
        void Prepare(const f32* lafCoefficientValues, const f32* lafDeltaCoefficientValues);   // :77
        void Release();                                                                        // :80
        void SetCoefficients(const f32* lafCoefficientValues);                                 // :84
        void Record(f32 lfError, f32 lfTimeStep);                                              // :89
        void Clear();                                                                          // :92
        void ThisIsAnInvalidTuningFrame();                                                     // :97
        f32  GetOutput();                                                                      // :100
        void DumpState();                                                                      // :103
        void GetDebugData(AutoTunedPIDDebugData* lpOutputData);                                // :107
        void SetEnableTuning(bool lbEnableTuning);                                             // :112

    private:
        void CheckTuneCurrentCoefficient();                                                    // :117
        void CheckSwapCoefficientToBeTuned();                                                  // :120

        PIDController   mPIDController;                                  // :122
        s32             mnUpdateCount;                                   // :124
        bool            mbEnableTuning;                                  // :125
        EPIDCoefficient meCoefficientToBeTuned;                          // :126
        bool            mbLastValuesValid;                               // :127
        f32             mfLastCoefficientValue;                          // :128
        f32             mfLastErrorValue;                                // :129
        f32             mafMinCoefficientValues[E_COEFFICIENT_COUNT];    // :131
        f32             mafMaxCoefficientValues[E_COEFFICIENT_COUNT];    // :132
        s32             mAutoTunedPIDCounter;                            // :135
    };
}
