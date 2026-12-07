// BrnTraffic::Fuzzy::FuzzyBehaviourLogic -- traffic AI fuzzy-inference engine.
//
// Reconstructed from the X360 ARTIST build (pseudocode + PPC/VMX assembly) as the
// authority for behaviour & calling convention, with declaration shape from the DecFIGS
// DWARF. Member offsets verified against Construct()'s zero-fill (0x10..0x2B0),
// SetupEnvelope()'s category->offset switch, and SetConstantValue()'s 21-case jump table.
//
// The envelope membership scoring (FuzzyEnvelopeSet4::CalcScores) and the fuzzy
// combinators (FuzzyAND/OR/NOT) are folded inline by the X360 compiler; they are
// un-inlined here back into the method/free-function calls the original source wrote.

#define CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficFuzzyLogicBehaviours.cpp"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficFuzzyLogicBehaviours.h"

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h" // TweakValues
#include "SharedClasses/Traffic/BrnTrafficFuzzyLogic.h"   // FuzzyAND / FuzzyOR / FuzzyNOT
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT
#include "rw/math/vpu/vector4_operation.h"                // Vector4 +/-/*, Min/Max/Clamp/Select/And

namespace BrnTraffic
{
namespace Fuzzy
{
    using rw::math::vpu::Vector4;
    using rw::math::vpu::MaskScalar;


    // ---------------------------------------------------------------------------------
    // Construct: zero every envelope set + the cached normal/swerve score vector, latch
    // the tweak-values pointer, run ResetToDefaults to seed the default envelopes, then
    // cache (NormalScore=0.2, ExtremeSwerveStickiness, 0, 0) into mNormalScore.
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::Construct(TweakValues* lpTweakValues)
    {
        mbDEBUGRenderParamScores = false;
        mDEBUGLastCameraPos.SetZero();   // (folded into the same zero-fill in the asm)
        mDEBUGCurrentParamPos.SetZero();

        mDistanceEnvelopes.Construct();
        mHeightEnvelopes.Construct();
        mClosingSpeedEnvelopes.Construct();
        mLanePosEnvelopes.Construct();
        mAbsoluteSpeedEnvelopes.Construct();
        mTrafficLightEnvelopes.Construct();
        mNextParamDistEnvelopes.Construct();
        mTimeQueueingEnvelopes.Construct();
        mSwerveDistanceEnvelopes.Construct();
        mSwerveAngleEnvelopes.Construct();

        CGS_ASSERT_AT(lpTweakValues != 0, "lpTweakValues", CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 252);
        mpTweakValues = lpTweakValues;

        ResetToDefaults();

        // mNormalScore lanes: x = base "normal" score (0.2), y = the extreme-swerve
        // stickiness pulled from the tweak block, z = w = 0 (the asm reads +0x2C of
        // mpTweakValues == mfExtremeSwerveStickiness into lane y).
        {
            const Vector4 lAggregateValue(0.2f, mpTweakValues->GetExtremeSwerveStickiness(), 0.0f, 0.0f);
            mNormalScore_ExtremeSwerveStickiness_Z_W = lAggregateValue;
        }
    }

    // ---------------------------------------------------------------------------------
    // SetupEnvelope: route (liCategory 0..9) to the matching FuzzyEnvelopeSet4 member and
    // forward the four corner values. Category index follows declaration order; categories
    // 8/9 are the swerve sets (mNormalScore at 0x230 is skipped, hence the +0x10 gap).
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::SetupEnvelope(s32 liCategory, s32 liEnvelope,
                                            f32 lfAttackStart, f32 lfAttackStop,
                                            f32 lfDecayStart, f32 lfDecayStop)
    {
        FuzzyEnvelopeSet4* lpSet = 0;
        switch (liCategory)
        {
            case 0: lpSet = &mDistanceEnvelopes;      break;   // this+0x30
            case 1: lpSet = &mHeightEnvelopes;        break;   // this+0x70
            case 2: lpSet = &mClosingSpeedEnvelopes;  break;   // this+0xB0
            case 3: lpSet = &mLanePosEnvelopes;       break;   // this+0xF0
            case 4: lpSet = &mAbsoluteSpeedEnvelopes; break;   // this+0x130
            case 5: lpSet = &mTrafficLightEnvelopes;  break;   // this+0x170
            case 6: lpSet = &mNextParamDistEnvelopes; break;   // this+0x1B0
            case 7: lpSet = &mTimeQueueingEnvelopes;  break;   // this+0x1F0
            case 8: lpSet = &mSwerveDistanceEnvelopes;break;   // this+0x240
            case 9: lpSet = &mSwerveAngleEnvelopes;   break;   // this+0x280
            default:
                CGS_FAIL_AT("Unknown category", CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 690);
                return;
        }
        // The corners are scalar floats here but the envelope set works in broadcast
        // VecFloat lanes (the asm vspltw's each scalar before the SetEnvelope call).
        lpSet->SetEnvelope(liEnvelope, VecFloat(lfAttackStart), VecFloat(lfAttackStop),
                           VecFloat(lfDecayStart), VecFloat(lfDecayStop));
    }

    // ---------------------------------------------------------------------------------
    // SetConstantValue: write one of the 21 "mega-tweek" constants. The X360 jump table
    // stores to mpTweakValues +0x00..+0x50 (index*4); modelled as the index-addressed
    // write on TweakValues, with the same out-of-range assert as the default case.
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::SetConstantValue(s32 liValueIndex, f32 lfValue)
    {
        CGS_ASSERT_AT(mpTweakValues != 0, "mpTweakValues", CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 706);
        if (!mpTweakValues->SetByIndex(liValueIndex, lfValue))
        {
            CGS_FAIL_AT("Unknown mega-tweek value", CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 839);
        }
    }

    // ---------------------------------------------------------------------------------
    // ResetToDefaults: seed every envelope + every mega-tweek constant with the hard-coded
    // defaults baked into the build. Envelope corner values and constant values are read
    // verbatim from the ARTIST data (resolved float literals).
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::ResetToDefaults()
    {
        // -- Distance envelopes (category 0, via direct FuzzyEnvelopeSet4::SetEnvelope) --
        // SetEnvelope(envelope, attackStart, attackStop, decayStart, decayStop); the corners
        // are broadcast into VecFloat lanes (asm vspltw's each scalar before the call).
        mDistanceEnvelopes.SetEnvelope(0, VecFloat(-3.5f), VecFloat(-1.5f), VecFloat(7.0f),  VecFloat(11.0f));
        mDistanceEnvelopes.SetEnvelope(1, VecFloat( 6.0f), VecFloat(12.0f), VecFloat(14.0f), VecFloat(16.0f));
        mDistanceEnvelopes.SetEnvelope(2, VecFloat(15.0f), VecFloat(18.0f), VecFloat(20.0f), VecFloat(30.0f));

        // -- Height envelopes (category 1) --
        mHeightEnvelopes.SetEnvelope(0, VecFloat(-2.0f), VecFloat(-1.0f), VecFloat(3.0f), VecFloat(5.0f));

        // -- ClosingSpeed envelopes (category 2) --
        mClosingSpeedEnvelopes.SetEnvelope(0, VecFloat(-1000.1f), VecFloat(-1000.0f), VecFloat(-4.0f),   VecFloat(-3.0f));
        mClosingSpeedEnvelopes.SetEnvelope(1, VecFloat(-3.5f),    VecFloat(-2.0f),    VecFloat(-0.5f),   VecFloat(0.5f));
        mClosingSpeedEnvelopes.SetEnvelope(2, VecFloat(0.0f),     VecFloat(3.0f),     VecFloat(1000.0f), VecFloat(1000.1f));
        mClosingSpeedEnvelopes.SetEnvelope(3, VecFloat(10.0f),    VecFloat(20.0f),    VecFloat(75.0f),   VecFloat(95.0f));

        // -- The remaining categories go through SetupEnvelope(category, envelope, ...) --
        SetupEnvelope(3, 0, -2.5f, -1.5f, 1.5f, 2.5f);          // LanePos
        SetupEnvelope(3, 1, -8.5f, -7.0f, 7.0f, 8.5f);
        SetupEnvelope(3, 2, -3.5f, -2.0f, 2.0f, 3.5f);

        SetupEnvelope(4, 0, -0.5f, 1.0f, 1000.0f, 1000.1f);     // AbsoluteSpeed
        SetupEnvelope(4, 1, -1000.1f, -1000.0f, -0.5f, 0.5f);

        SetupEnvelope(5, 0, -0.1f, 0.0099999998f, 3.0f, 30.0f); // TrafficLight

        SetupEnvelope(6, 0, -0.1f, 0.0f, 15.0f, 35.0f);         // NextParamDist

        SetupEnvelope(8, 0, -25.0f, -15.0f, 80.0f, 110.0f);     // SwerveDistance
        SetupEnvelope(8, 1, -3.0f, 0.0f, 50.0f, 65.0f);

        SetupEnvelope(9, 0, -10.0f, -1.0f, -0.96499997f, -0.90600002f); // SwerveAngle

        SetupEnvelope(7, 0, 2.0f, 8.0f, 1000.0f, 1000.1f);      // TimeQueueing

        // -- Mega-tweek constants (indices 0..20). The asm seeds index 0 and 1 via a direct
        // mpTweakValues store (mfStoplineVariation=1.0, mfRaceCarStopDist=10.0); the rest
        // through SetConstantValue. Reproduce all 21 via the same path for clarity. --
        CGS_ASSERT(mpTweakValues != 0, "mpTweakValues");
        mpTweakValues->SetByIndex(0, 1.0f);     // mfStoplineVariation
        mpTweakValues->SetByIndex(1, 10.0f);    // mfRaceCarStopDist
        SetConstantValue(2,  0.64999998f);      // mfGapClosingFactor
        SetConstantValue(3, -8.0f);             // mfMinNormalAcceleration
        SetConstantValue(4,  8.0f);             // mfMaxNormalAcceleration
        SetConstantValue(5, -20.0f);            // mfMinAcceleration
        SetConstantValue(6,  8.0f);             // mfMaxAcceleration
        SetConstantValue(7,  0.050000001f);     // mfMinSpeedForCutoff
        SetConstantValue(8,  0.050000001f);     // mfMinStopDist
        SetConstantValue(9,  4.0f);             // mfSwerveScoreScale
        SetConstantValue(10, 1.0f);             // mfExtremeSwerveScoreScale
        SetConstantValue(11, 0.30000001f);      // mfExtremeSwerveStickiness
        SetConstantValue(12, 1.0f);             // mfExtremeSwerveMinTime
        SetConstantValue(13, 0.0049999999f);    // mfSpinAirRamMagMin
        SetConstantValue(14, 0.02f);            // mfSpinAirRamMagMax
        SetConstantValue(15, 0.15000001f);      // mfSpinAirRamDecay
        SetConstantValue(16, 10.0f);            // mfSpinAirRamZDist
        SetConstantValue(17, 0.025f);           // mfRollAirRamMagMin
        SetConstantValue(18, 0.039999999f);     // mfRollAirRamMagMax
        SetConstantValue(19, 0.1f);             // mfRollAirRamDecay
        SetConstantValue(20, 4.0f);             // mfRollAirRamSideDist
    }

    // ---------------------------------------------------------------------------------
    // ProcessParamRules: evaluate the fuzzy rule base for one traffic car.
    //
    // Each input scalar is scored against its category's envelope set (CalcScores returns
    // the four per-envelope membership values, one per SIMD lane), then specific lanes are
    // combined with fuzzy AND (vminfp) / OR (vmaxfp) / NOT (1-x, vsubfp) into the behaviour
    // outputs and a final Select. The X360 body is fully VMX-vectorised and lane-shuffled;
    // the per-category CalcScores evaluations, the lane picks (vperm/vspltw), and the
    // combine-with-Fuzzy{AND,OR,NOT}/Select tree below are re-derived directly from the RAW
    // The two debug position caches. Console-inlined at every call site (the caller stores
    // the quadword itself), which is why neither has its own X360 symbol.
    void FuzzyBehaviourLogic::DEBUGSetLastCameraPos(Vector3 lCameraPos) const
    {
        mDEBUGLastCameraPos = lCameraPos;
    }

    void FuzzyBehaviourLogic::DEBUGSetCurrentParamPos(Vector3 lParamPos) const
    {
        mDEBUGCurrentParamPos = lParamPos;
    }

    // PPC/VMX assembly at 0x82750C28..0x82751080. The six VecFloat outputs are written to
    // lpafOutputs[0..5] (stores at r30 offsets 0x00/0x10/0x20/0x30/0x40/0x50).
    //
    // Envelope sets are loaded by member offset (verified against the class layout): Distance
    // @0x30, Height @0x70, ClosingSpeed @0xB0, LanePos @0xF0, TrafficLight @0x170,
    // NextParamDist @0x1B0, TimeQueueing @0x1F0, mNormalScore @0x230. mAbsoluteSpeedEnvelopes
    // (@0x130) is NOT referenced by this function. mClosingSpeedEnvelopes is evaluated TWICE:
    // once on lRC.z (RC closing speed) and once on lTLNP.z (next-param / NP closing speed).
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::ProcessParamRules(
            VecFloat* lpafOutputs,
            Vector4 lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos,
            Vector4 lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane,
            Vector4 lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W) const
    {
        CGS_ASSERT_AT(lpafOutputs != 0, "lpafOutputs", CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 362);

        const Vector4& lRC   = lf_RCDistance_RCHeight_RCClosingSpeed_RCLanePos;
        const Vector4& lTLNP = lf_TLDistance_NPDistance_NPClosingSpeed_RCSpeedInOurLane;
        const Vector4& lTQ   = lf_TimeQueueing_Obstructedness_DriveAroundStickiness_W;

        // --- per-category membership scores (each broadcast input lane fed to its envelope
        //     set; Splat is the asm's vspltw/vperm broadcasting one input lane). Each
        //     CalcScores returns the four per-envelope memberships in lanes x/y/z/w.
        const Vector4 lafRCDistanceScores     = mDistanceEnvelopes.CalcScores(VecFloat(lRC.GetX()));      // @0x30, lRC.x
        const Vector4 lafRCHeightScores       = mHeightEnvelopes.CalcScores(VecFloat(lRC.GetY()));        // @0x70, lRC.y
        const Vector4 lafRCClosingSpeedScores = mClosingSpeedEnvelopes.CalcScores(VecFloat(lRC.GetZ()));  // @0xB0, lRC.z
        const Vector4 lafRCLanePosScores      = mLanePosEnvelopes.CalcScores(VecFloat(lRC.GetW()));       // @0xF0, lRC.w
        const Vector4 lafTrafLightDistScores  = mTrafficLightEnvelopes.CalcScores(VecFloat(lTLNP.GetX()));// @0x170, lTLNP.x
        const Vector4 lafNPDistScores         = mNextParamDistEnvelopes.CalcScores(VecFloat(lTLNP.GetY()));//@0x1B0, lTLNP.y
        const Vector4 lafNPClosingSpeedScores = mClosingSpeedEnvelopes.CalcScores(VecFloat(lTLNP.GetZ()));// @0xB0 (2nd), lTLNP.z
        const Vector4 lafTimeQueueingScores   = mTimeQueueingEnvelopes.CalcScores(VecFloat(lTQ.GetX()));  // @0x1F0, lTQ.x

        // --- behaviour rules (fuzzy combination of specific category-score lanes) ---------
        // The exact lane picks (.x/.y/.z) below are the vperm lane selections in the asm.

        // Output 1 (r30+0x10, follow score):
        //   MIN( Height[x], MIN( LanePos[x],
        //        MAX( MIN(Dist[y], RCClosingSpeed[z]),
        //             MIN(Dist[x], 1 - RCClosingSpeed[x]) ) ) )
        const VecFloat lfFollowPlayerScore =
            FuzzyAND(VecFloat(lafRCHeightScores.GetX()),
                     FuzzyAND(VecFloat(lafRCLanePosScores.GetX()),
                              FuzzyOR(FuzzyAND(VecFloat(lafRCDistanceScores.GetY()),
                                               VecFloat(lafRCClosingSpeedScores.GetZ())),
                                      FuzzyAND(VecFloat(lafRCDistanceScores.GetX()),
                                               FuzzyNOT(VecFloat(lafRCClosingSpeedScores.GetX()))))));

        // Output 2 (r30+0x20, drive-around-obstruction score):
        //   MIN( Height[x],
        //        MIN( MAX(Dist[y], Dist[z]),
        //             MIN(LanePos[x], 1 - RCClosingSpeed[z]) ) )
        const VecFloat lfDriveAroundObstructionScore =
            FuzzyAND(VecFloat(lafRCHeightScores.GetX()),
                     FuzzyAND(FuzzyOR(VecFloat(lafRCDistanceScores.GetY()),
                                      VecFloat(lafRCDistanceScores.GetZ())),
                              FuzzyAND(VecFloat(lafRCLanePosScores.GetX()),
                                       FuzzyNOT(VecFloat(lafRCClosingSpeedScores.GetZ())))));

        // Output 3 (r30+0x30): a single TrafficLight envelope membership, no combinator
        //   (asm stores the clamped TrafficLight(lTLNP.x) lane0 broadcast directly).
        const VecFloat lfQueueingScore = VecFloat(lafTrafLightDistScores.GetX());

        // Output 4 (r30+0x40): MIN( NextParamDist[x], 1 - NPClosingSpeed[x] ).
        const VecFloat lfNextParamScore =
            FuzzyAND(VecFloat(lafNPDistScores.GetX()),
                     FuzzyNOT(VecFloat(lafNPClosingSpeedScores.GetX())));

        // Output 5 (r30+0x50): the cached normal-score vector, lane0 (0.2) broadcast.
        const VecFloat lfNormalScore = VecFloat(mNormalScore_ExtremeSwerveStickiness_Z_W.GetX());

        // --- Output 0 (r30+0x00): the Select at the tail -------------------------------
        // The asm computes maxOutputs = MAX(out1, out2), gates a "stickiness" fallback by
        // a mask, and selects between 1.0 (when the mask fires) and that fallback:
        //   false branch = MIN( MAX(Obstructedness(lTQ.y), maxOutputs), TimeQueueing[x] )
        //                  + DriveAroundStickiness(lTQ.z)
        //   mask         = (maxOutputs > 0) AND (DriveAroundStickiness(lTQ.z) > 0)
        //   output0      = mask ? 1.0 : false branch
        // (vcmpgtfp v6,maxOutputs,0; vcmpgtfp v13,lTQ.z,0; vand; vsel(false,1.0,mask).)
        const VecFloat lfMaxOutputs = FuzzyOR(lfFollowPlayerScore, lfDriveAroundObstructionScore);
        const VecFloat lfDriveAroundStickiness = VecFloat(lTQ.GetZ());

        const VecFloat lfStickyBase =
            FuzzyAND(FuzzyOR(VecFloat(lTQ.GetY()), lfMaxOutputs),
                     VecFloat(lafTimeQueueingScores.GetX()));
        const VecFloat lfStickyFallback(__vaddfp(lfStickyBase.GetVector(),
                                                  lfDriveAroundStickiness.GetVector()));

        const rw::math::vpu::VectorIntrinsic lZero = __vspltisw(0);
        const rw::math::vpu::VectorIntrinsic lMaskCombined = __vand(
            __vcmpgtfp(lfMaxOutputs.GetVector(), lZero),
            __vcmpgtfp(lfDriveAroundStickiness.GetVector(), lZero));
        const VecFloat lfSelectedScore(__vsel(lfStickyFallback.GetVector(),
                                             VecFloat(1.0f).GetVector(), lMaskCombined));

        // --- store the six behaviour scores -------------------------------------------
        lpafOutputs[0] = lfSelectedScore;                 // r30 + 0x00
        lpafOutputs[1] = lfFollowPlayerScore;             // r30 + 0x10
        lpafOutputs[2] = lfDriveAroundObstructionScore;   // r30 + 0x20
        lpafOutputs[3] = lfQueueingScore;                 // r30 + 0x30
        lpafOutputs[4] = lfNextParamScore;                // r30 + 0x40
        lpafOutputs[5] = lfNormalScore;                   // r30 + 0x50
    }
}
}

// FOLDED FROM BrnTrafficFuzzyLogicBehaviours_wBT_01.cpp
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficFuzzyLogicBehaviours.h"

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h" // TweakValues
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"            // gxMessageFilterFlags / gpDebugPrint
#include "GameShared/GameClasses/Development/CgsStrStream.h"          // CgsDev::StrStreamBase

#include <cstdio>    // fopen / fgets / sscanf / fclose
#include <cstring>   // strlen
#include <string.h>  // _stricmp / _strnicmp

// BrnTrafficFuzzyLogicBehaviours partfile (blocked-TU wave): the debug reload of the tunable
// behaviour file and the name tables it parses against, beside their home BrnTrafficFuzzyLogicBehaviours.cpp. Table contents are the
// console's own data.

namespace BrnTraffic
{
namespace Fuzzy
{
    const char* KPAC_BEHAVIOUR_FILE = "d:\\TrafficBehaviour.txt";

    const char* KAPC_DISTANCE_CATEGORY_NAMES[3]      = { "VERY_NEAR", "NEAR", "MIDDLE" };
    const char* KAPC_HEIGHT_CATEGORY_NAMES[1]        = { "NEAR" };
    const char* KAPC_CLOSINGSPEED_CATEGORY_NAMES[4]  = { "AWAY", "SLOW", "TOWARDS", "FAST_TOWARDS" };
    const char* KAPC_LANEPOSITION_CATEGORY_NAMES[3]  = { "IN_LANE", "IN_SWERVE_RANGE", "EXTREME_SWERVE" };
    const char* KAPC_ABSOLUTESPEED_CATEGORY_NAMES[2] = { "AWAY", "TOWARDS" };
    const char* KAPC_TRAFFICLIGHT_CATEGORY_NAMES[1]  = { "IN_RANGE" };
    const char* KAPC_NEXTPARAMDIST_CATEGORY_NAMES[1] = { "IN_RANGE" };
    const char* KAPC_SWERVEDIST_CATEGORY_NAMES[2]    = { "IN_RANGE", "EXTREME_RANGE" };
    const char* KAPC_SWERVEANGLE_CATEGORY_NAMES[1]   = { "ONCOMING" };
    const char* KAPC_TIMEQUEUEING_CATEGORY_NAMES[1]  = { "TOO_LONG" };

    // In SetupEnvelope's category order.
    const char* KAPC_CATEGORY_NAMES[10] =
    {
        "DISTANCE", "HEIGHT", "CLOSING_SPEED", "LANEPOS", "ABSOLUTE_SPEED",
        "TRAF_LIGHT_DIST", "NEXT_PARAM_DIST", "TIME_QUEUEING", "SWERVE_DIST", "SWERVE_ANGLE",
    };

    const char** KAPAPC_CATEGORY_NAME_LISTS[10] =
    {
        KAPC_DISTANCE_CATEGORY_NAMES,      KAPC_HEIGHT_CATEGORY_NAMES,
        KAPC_CLOSINGSPEED_CATEGORY_NAMES,  KAPC_LANEPOSITION_CATEGORY_NAMES,
        KAPC_ABSOLUTESPEED_CATEGORY_NAMES, KAPC_TRAFFICLIGHT_CATEGORY_NAMES,
        KAPC_NEXTPARAMDIST_CATEGORY_NAMES, KAPC_TIMEQUEUEING_CATEGORY_NAMES,
        KAPC_SWERVEDIST_CATEGORY_NAMES,    KAPC_SWERVEANGLE_CATEGORY_NAMES,
    };

    s32 KAI_CATEGORY_NAME_LIST_LENGTHS[10] = { 3, 1, 4, 3, 2, 1, 1, 1, 2, 1 };

    // In TweakValues member order (SetConstantValue's index).
    const char* KAPC_MEGATWEEK_CONSTANT_NAMES[21] =
    {
        "STOPLINE_VARIATION",   "RACE_CAR_STOP_DIST",      "GAP_CLOSING_FACTOR",
        "MIN_NORMAL_ACCELERATION", "MAX_NORMAL_ACCELERATION", "MIN_ACCELERATION",
        "MAX_ACCELERATION",     "MIN_SPEED_FOR_CUTOFF",    "MIN_STOP_DIST",
        "SWERVE_SCALE",         "EXTREME_SWERVE_SCALE",    "EXTREME_SWERVE_STICKINESS",
        "EXTREME_SWERVE_MIN_TIME", "SPIN_AIRRAM_MAG_MIN",  "SPIN_AIRRAM_MAG_MAX",
        "SPIN_AIRRAM_DECAY",    "SPIN_AIRRAM_ZDIST",       "ROLL_AIRRAM_MAG_MIN",
        "ROLL_AIRRAM_MAG_MAX",  "ROLL_AIRRAM_DECAY",       "ROLL_AIRRAM_SIDE_DIST",
    };

    // . Case-insensitive index of lpcString in the list, or -1.
    s32 _FindStringInList(const char* lpcString, const char** lpacStringList, s32 liNumStrings)
    {
        CGS_ASSERT(lpcString != 0, "lpcString");
        CGS_ASSERT(lpacStringList != 0, "lpacStringList");

        for (s32 liIndex = 0; liIndex < liNumStrings; ++liIndex)
        {
            if (_stricmp(lpcString, lpacStringList[liIndex]) == 0)
                return liIndex;
        }
        return -1;
    }

    // Debug tool (BrnTraffic::DebugComponent::ReloadBehaviourData). Parse the behaviour file line
    // by line: '#' lines and lines shorter than five characters are skipped;
    //   FUZZY <category> <envelope> <attack start> <attack stop> <decay start> <decay stop>
    // re-seats one envelope of one category, and
    //   SET <constant> <value>
    // writes one mega-tweek constant. Everything is echoed under message filter bit 0 (the FUZZY
    // echo prints the attack stop ahead of the attack start, as the console does). Afterwards the
    // cached score vector picks up the (possibly re-tuned) extreme-swerve stickiness.
    void FuzzyBehaviourLogic::ReloadBehaviours()
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Reloading traffic behaviour data from '"
                                       << (KPAC_BEHAVIOUR_FILE != 0 ? KPAC_BEHAVIOUR_FILE : "<NULLSTRING>")
                                       << "'\n";
        }

        FILE* lpFile = std::fopen(KPAC_BEHAVIOUR_FILE, "r");
        if (lpFile == 0)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "Unable to open traffic behaviour file '" << KPAC_BEHAVIOUR_FILE << "'\n";
            return;
        }

        char lacLine[1024];
        while (std::fgets(lacLine, 1023, lpFile) != 0)
        {
            if (lacLine[0] == '#' || std::strlen(lacLine) < 5)
                continue;

            const bool lbLog = (CgsDev::Message::gxMessageFilterFlags & 1) != 0;

            if (_strnicmp(lacLine, "FUZZY", 5) == 0)
            {
                char lacCategory[128];
                char lacEnvelope[128];
                f32  lfAttackStart = 0.0f;
                f32  lfAttackStop  = 0.0f;
                f32  lfDecayStart  = 0.0f;
                f32  lfDecayStop   = 0.0f;
                if (std::sscanf(lacLine + 6, "%s %s %f %f %f %f", lacCategory, lacEnvelope,
                                &lfAttackStart, &lfAttackStop, &lfDecayStart, &lfDecayStop) != 6)
                {
                    if (lbLog)
                        *CgsDev::Log::gpDebugPrint << "Warning: Invalid FUZZY command in traffic behaviour file: '" << lacLine << "'\n";
                    continue;
                }

                if (lbLog)
                {
                    *CgsDev::Log::gpDebugPrint << "GOT: 'FUZZY' '" << lacCategory << "' '" << lacEnvelope << "' : "
                                               << lfAttackStop << ", " << lfAttackStart << ", "
                                               << lfDecayStart << ", " << lfDecayStop << "\n";
                }

                const s32 liCategory = _FindStringInList(lacCategory, KAPC_CATEGORY_NAMES, 10);
                if (liCategory < 0)
                {
                    if (lbLog)
                        *CgsDev::Log::gpDebugPrint << "Unknown category '" << lacCategory << "'\n";
                    continue;
                }

                const s32 liEnvelope = _FindStringInList(lacEnvelope, KAPAPC_CATEGORY_NAME_LISTS[liCategory],
                                                         KAI_CATEGORY_NAME_LIST_LENGTHS[liCategory]);
                if (liEnvelope >= 0)
                {
                    SetupEnvelope(liCategory, liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);
                }
                else if (lbLog)
                {
                    *CgsDev::Log::gpDebugPrint << "Unknown envelope '" << lacEnvelope << "' for category '"
                                               << lacCategory << "'\n";
                }
            }
            else if (_strnicmp(lacLine, "SET", 3) == 0)
            {
                char lacConstant[128];
                f32  lfValue = 0.0f;
                if (std::sscanf(lacLine + 4, "%s %f", lacConstant, &lfValue) != 2)
                {
                    if (lbLog)
                        *CgsDev::Log::gpDebugPrint << "Warning: Invalid SET command in traffic behaviour file: '" << lacLine << "'\n";
                    continue;
                }

                if (lbLog)
                    *CgsDev::Log::gpDebugPrint << "GOT: 'SET' '" << lacConstant << "' : " << lfValue << "\n";

                const s32 liValueIndex = _FindStringInList(lacConstant, KAPC_MEGATWEEK_CONSTANT_NAMES, 21);
                if (liValueIndex >= 0)
                {
                    SetConstantValue(liValueIndex, lfValue);
                }
                else if (lbLog)
                {
                    *CgsDev::Log::gpDebugPrint << "Unknown value '" << lacConstant << "'\n";
                }
            }
            else if (lbLog)
            {
                *CgsDev::Log::gpDebugPrint << "Warning: Unknown command in traffic behaviour file: '" << lacLine << "'\n";
            }
        }

        std::fclose(lpFile);

        Vector4 lNormalScore = mNormalScore_ExtremeSwerveStickiness_Z_W;
        lNormalScore.SetY(mpTweakValues->GetExtremeSwerveStickiness());
        mNormalScore_ExtremeSwerveStickiness_Z_W = lNormalScore;
    }
}
}
