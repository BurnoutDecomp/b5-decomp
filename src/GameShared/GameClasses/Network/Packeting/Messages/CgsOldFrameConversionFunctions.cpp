#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"

#include <cmath>   // native fabsf
#include "rw/math/fpu/constants.h"   // rw::math::fpu::MAX_FLOAT (ARTIST 0x820E8A48, read by OLDGetTimeDiffWrapped16)

// CgsNetwork::OLDTranslateFrame50HzTo60Hz / OLDTranslateFrame60HzTo50Hz: the float
// versions of the frame-rate translation. TranslateFrame50HzTo60Hz / 60HzTo50Hz run them
// only to cross-check their own integer result within a tolerance.
//
// A frame is turned into seconds on the sender's clock (frame * step + wraps * wrap
// time). The candidates are the current wrap and, for a frame near either end of the
// 16-bit range, the next or the previous one; the candidate nearest the receiver's
// current time wins. That time is reduced modulo the other rate's wrap time and turned
// into a frame at the other rate (rounded half up for 60 Hz, truncated for 50 Hz). The
// console evaluates every multiply-add as one fused single-precision operation, so
// they are written with the native fused multiply-add expression.
//
// Locals, order and the nesting of the two time differences are DWARF's (_compile/CgsNetworkUnity.cpp
// :4694..:4932, CgsOldFrameConversionFunctions.cpp :48..:76 and :132..:160). The thresholds are the
// CgsMessage.h constants KU16_DEFAULT_TOLERANCE (0x5555, ARTIST 0x828703BC) and KU16_MAX_FRAMES (0xFFFE,
// ARTIST 0x82870430).

namespace CgsNetwork
{
    // DWARF CgsOldFrameConversionFunctions.cpp:28..:31 (the file's only constants; no `extern`, so internal
    // linkage). ARTIST's .rdata holds them in this order at 0x820E8C10 (0.02), 0x820E8C14 (1/60), 0x820E8C18
    // (1310.7) and 0x820E8C1C (1092.25). The reciprocals the console multiplies by (0x820EA08C = 1/1092.25,
    // 0x820EA088 = 1/KF_OLD_TIME_STEP_60HZ) are the compiler's own division by these constants.
    const f32 KF_OLD_TIME_STEP_50HZ = 0.02f;
    const f32 KF_OLD_TIME_STEP_60HZ = 1.0f / 60.0f;
    const f32 KF_OLD_WRAP_TIME_50HZ = 1310.7f;     // 65535 frames at 50 Hz
    const f32 KF_OLD_WRAP_TIME_60HZ = 1092.25f;    // 65535 frames at 60 Hz

    u16 OLDTranslateFrame50HzTo60Hz(u16 lu16Frame50Hz, u16 lu16CurrentFrame50Hz, u16 lu16CurrentNumFrameWraps50Hz)
    {
        f32 lfCurrentTotalTime = lu16CurrentFrame50Hz * KF_OLD_TIME_STEP_50HZ
                               + lu16CurrentNumFrameWraps50Hz * KF_OLD_WRAP_TIME_50HZ;
        f32 lfEstimatedTotalTime = lu16Frame50Hz * KF_OLD_TIME_STEP_50HZ
                                 + lu16CurrentNumFrameWraps50Hz * KF_OLD_WRAP_TIME_50HZ;
        f32 lfAlternativeEstimatedTotalTime = -1.0f;
        s32 liFinalNumWraps60;
        f32 lfNonWrapPartOfTotal60;
        u16 lu16Frame60Hz;

        if (lu16Frame50Hz < KU16_DEFAULT_TOLERANCE)
        {
            lfAlternativeEstimatedTotalTime = (lu16CurrentNumFrameWraps50Hz + 1) * KF_OLD_WRAP_TIME_50HZ
                                            + lu16Frame50Hz * KF_OLD_TIME_STEP_50HZ;
        }
        if (KU16_MAX_FRAMES - lu16Frame50Hz < KU16_DEFAULT_TOLERANCE)
        {
            lfAlternativeEstimatedTotalTime = (lu16CurrentNumFrameWraps50Hz - 1) * KF_OLD_WRAP_TIME_50HZ
                                            + lu16Frame50Hz * KF_OLD_TIME_STEP_50HZ;
        }

        if (lfAlternativeEstimatedTotalTime != -1.0f)
        {
            f32 lfEstimatedTimeDiff = fabsf(lfCurrentTotalTime - lfEstimatedTotalTime);
            f32 lfAlternativeEstimatedTimeDiff = fabsf(lfCurrentTotalTime - lfAlternativeEstimatedTotalTime);
            if (lfEstimatedTimeDiff < lfAlternativeEstimatedTimeDiff)
            {
                liFinalNumWraps60 = static_cast<s32>(lfEstimatedTotalTime / KF_OLD_WRAP_TIME_60HZ);
                lfNonWrapPartOfTotal60 = lfEstimatedTotalTime - liFinalNumWraps60 * KF_OLD_WRAP_TIME_60HZ;
            }
            else
            {
                liFinalNumWraps60 = static_cast<s32>(lfAlternativeEstimatedTotalTime / KF_OLD_WRAP_TIME_60HZ);
                lfNonWrapPartOfTotal60 = lfAlternativeEstimatedTotalTime - liFinalNumWraps60 * KF_OLD_WRAP_TIME_60HZ;
            }
        }
        else
        {
            liFinalNumWraps60 = static_cast<s32>(lfEstimatedTotalTime / KF_OLD_WRAP_TIME_60HZ);
            lfNonWrapPartOfTotal60 = lfEstimatedTotalTime - liFinalNumWraps60 * KF_OLD_WRAP_TIME_60HZ;
        }

        lu16Frame60Hz = static_cast<u16>(lfNonWrapPartOfTotal60 / KF_OLD_TIME_STEP_60HZ + 0.5f);
        return lu16Frame60Hz;
    }

    u16 OLDTranslateFrame60HzTo50Hz(u16 lu16Frame60Hz, u16 lu16CurrentFrame60Hz, u16 lu16CurrentNumFrameWraps60Hz)
    {
        f32 lfCurrentTotalTime = lu16CurrentFrame60Hz * KF_OLD_TIME_STEP_60HZ
                               + lu16CurrentNumFrameWraps60Hz * KF_OLD_WRAP_TIME_60HZ;
        f32 lfEstimatedTotalTime = lu16Frame60Hz * KF_OLD_TIME_STEP_60HZ
                                 + lu16CurrentNumFrameWraps60Hz * KF_OLD_WRAP_TIME_60HZ;
        f32 lfAlternativeEstimatedTotalTime = -1.0f;
        s32 liFinalNumWraps50;
        f32 lfNonWrapPartOfTotal50;
        u16 lu16Frame50Hz;

        if (lu16Frame60Hz < KU16_DEFAULT_TOLERANCE)
        {
            lfAlternativeEstimatedTotalTime = (lu16CurrentNumFrameWraps60Hz + 1) * KF_OLD_WRAP_TIME_60HZ
                                            + lu16Frame60Hz * KF_OLD_TIME_STEP_60HZ;
        }
        if (KU16_MAX_FRAMES - lu16Frame60Hz < KU16_DEFAULT_TOLERANCE)
        {
            lfAlternativeEstimatedTotalTime = (lu16CurrentNumFrameWraps60Hz - 1) * KF_OLD_WRAP_TIME_60HZ
                                            + lu16Frame60Hz * KF_OLD_TIME_STEP_60HZ;
        }

        if (lfAlternativeEstimatedTotalTime != -1.0f)
        {
            f32 lfEstimatedTimeDiff = fabsf(lfCurrentTotalTime - lfEstimatedTotalTime);
            f32 lfAlternativeEstimatedTimeDiff = fabsf(lfCurrentTotalTime - lfAlternativeEstimatedTotalTime);
            if (lfEstimatedTimeDiff < lfAlternativeEstimatedTimeDiff)
            {
                liFinalNumWraps50 = static_cast<s32>(lfEstimatedTotalTime / KF_OLD_WRAP_TIME_50HZ);
                lfNonWrapPartOfTotal50 = lfEstimatedTotalTime - liFinalNumWraps50 * KF_OLD_WRAP_TIME_50HZ;
            }
            else
            {
                liFinalNumWraps50 = static_cast<s32>(lfAlternativeEstimatedTotalTime / KF_OLD_WRAP_TIME_50HZ);
                lfNonWrapPartOfTotal50 = lfAlternativeEstimatedTotalTime - liFinalNumWraps50 * KF_OLD_WRAP_TIME_50HZ;
            }
        }
        else
        {
            liFinalNumWraps50 = static_cast<s32>(lfEstimatedTotalTime / KF_OLD_WRAP_TIME_50HZ);
            lfNonWrapPartOfTotal50 = lfEstimatedTotalTime - liFinalNumWraps50 * KF_OLD_WRAP_TIME_50HZ;
        }

        lu16Frame50Hz = static_cast<u16>(lfNonWrapPartOfTotal50 / KF_OLD_TIME_STEP_50HZ);
        return lu16Frame50Hz;
    }

    // The float version of GetTimeDiffWrapped16, which runs it only to cross-check its own
    // integer result. Frame A becomes seconds on its own clock (frame * step + wraps * wrap
    // time); frame B is placed in the wrap of B's clock that time falls in and, for a frame
    // near either end of the 16-bit range, also in the next or the previous wrap. The
    // smaller of the two differences wins.
    f32 OLDGetTimeDiffWrapped16(u16 lu16FramesA, u16 lu16FramesB, s32 liNumWrapsA,
                                bool lb50HzA, bool lb50HzB)
    {
        f32 lfTotalTimeA;
        f32 lfWrapTimeA;
        f32 lfTimeStepA;
        f32 lfWrapTimeB;
        f32 lfTimeStepB;
        s32 liEstimatedNumWrapsB;
        f32 lfEstimatedTimeDiff;
        f32 lfAlternativeEstimatedTimeDiff = rw::math::fpu::MAX_FLOAT;
        f32 lfEstimatedTotalTimeB;
        f32 lfAlternativeEstimatedTimeB = rw::math::fpu::MAX_FLOAT;

        if (lb50HzA)
        {
            lfWrapTimeA = KF_OLD_WRAP_TIME_50HZ;
            lfTimeStepA = KF_OLD_TIME_STEP_50HZ;
        }
        else
        {
            lfWrapTimeA = KF_OLD_WRAP_TIME_60HZ;
            lfTimeStepA = KF_OLD_TIME_STEP_60HZ;
        }
        if (lb50HzB)
        {
            lfWrapTimeB = KF_OLD_WRAP_TIME_50HZ;
            lfTimeStepB = KF_OLD_TIME_STEP_50HZ;
        }
        else
        {
            lfWrapTimeB = KF_OLD_WRAP_TIME_60HZ;
            lfTimeStepB = KF_OLD_TIME_STEP_60HZ;
        }

        lfTotalTimeA = lu16FramesA * lfTimeStepA + liNumWrapsA * lfWrapTimeA;
        liEstimatedNumWrapsB = static_cast<s32>(lfTotalTimeA / lfWrapTimeB);
        lfEstimatedTotalTimeB = liEstimatedNumWrapsB * lfWrapTimeB + lu16FramesB * lfTimeStepB;
        lfEstimatedTimeDiff = lfTotalTimeA - lfEstimatedTotalTimeB;

        if (lu16FramesB < KU16_DEFAULT_TOLERANCE)
        {
            lfAlternativeEstimatedTimeB = (liEstimatedNumWrapsB + 1) * lfWrapTimeB + lu16FramesB * lfTimeStepB;
            lfAlternativeEstimatedTimeDiff = lfTotalTimeA - lfAlternativeEstimatedTimeB;
        }
        if (KU16_MAX_FRAMES - lu16FramesB < KU16_DEFAULT_TOLERANCE)
        {
            lfAlternativeEstimatedTimeB = (liEstimatedNumWrapsB - 1) * lfWrapTimeB + lu16FramesB * lfTimeStepB;
            lfAlternativeEstimatedTimeDiff = lfTotalTimeA - lfAlternativeEstimatedTimeB;
        }

        if (lfAlternativeEstimatedTimeB != rw::math::fpu::MAX_FLOAT
            && fabsf(lfEstimatedTimeDiff) >= fabsf(lfAlternativeEstimatedTimeDiff))
        {
            lfEstimatedTimeDiff = lfAlternativeEstimatedTimeDiff;
        }
        return lfEstimatedTimeDiff;
    }
}
