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
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // gxMessageFilterFlags / gpDebugPrint
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStreamBase
#include "rw/math/vpu/vector4_operation.h"                // Vector4 +/-/*, Min/Max/Clamp/Select/And

#include <cstdio>    // fopen / fgets / sscanf / fclose
#include <cstring>   // strlen
#include <string.h>  // _stricmp / _strnicmp

namespace BrnTraffic
{
namespace Fuzzy
{
    using rw::math::vpu::Vector4;
    using rw::math::vpu::MaskScalar;

    // The behaviour file and the name tables it is parsed against (DWARF :82..:191).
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

    // ---------------------------------------------------------------------------------
    // ProcessParamRules: evaluate the fuzzy rule base for one traffic car.
    //
    // Each input scalar is scored against its category's envelope set (CalcScores returns
    // the four per-envelope membership values, one per SIMD lane), then specific lanes are
    // combined with fuzzy AND (vminfp) / OR (vmaxfp) / NOT (1-x, vsubfp) into the behaviour
    // outputs and a final Select. The X360 body is fully VMX-vectorised and lane-shuffled;
    // the per-category CalcScores evaluations, the lane picks (vperm/vspltw), and the
    // combine-with-Fuzzy{AND,OR,NOT}/Select tree below are re-derived directly from the RAW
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

    // Case-insensitive index of lpcString in the list, or -1.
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
            *CgsDev::Log::gpDebugPrint << "Reloading traffic behaviour data from '" << KPAC_BEHAVIOUR_FILE << "'\n";

        FILE* lpFile = std::fopen(KPAC_BEHAVIOUR_FILE, "r");
        if (lpFile == 0)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "Unable to open traffic behaviour file '" << KPAC_BEHAVIOUR_FILE << "'\n";
            return;
        }

        char lacLineBuf[1024];
        while (std::fgets(lacLineBuf, 1023, lpFile) != 0)
        {
            if (lacLineBuf[0] == '#' || std::strlen(lacLineBuf) < 5)
                continue;

            if (_strnicmp(lacLineBuf, "FUZZY", 5) == 0)
            {
                char lacEnvelopeName[128];
                char lacCategoryName[128];
                f32  lfAttackStart;
                f32  lfAttackStop;
                f32  lfDecayStart;
                f32  lfDecayStop;
                if (std::sscanf(lacLineBuf + 6, "%s %s %f %f %f %f", lacCategoryName, lacEnvelopeName,
                                &lfAttackStart, &lfAttackStop, &lfDecayStart, &lfDecayStop) != 6)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        *CgsDev::Log::gpDebugPrint << "Warning: Invalid FUZZY command in traffic behaviour file: '" << lacLineBuf << "'\n";
                    continue;
                }

                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "GOT: 'FUZZY' '" << lacCategoryName << "' '" << lacEnvelopeName << "' : "
                                               << lfAttackStop << ", " << lfAttackStart << ", "
                                               << lfDecayStart << ", " << lfDecayStop << "\n";

                s32 liCategory = _FindStringInList(lacCategoryName, KAPC_CATEGORY_NAMES, 10);
                if (liCategory < 0)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        *CgsDev::Log::gpDebugPrint << "Unknown category '" << lacCategoryName << "'\n";
                    continue;
                }

                s32 liEnvelope = _FindStringInList(lacEnvelopeName, KAPAPC_CATEGORY_NAME_LISTS[liCategory],
                                                   KAI_CATEGORY_NAME_LIST_LENGTHS[liCategory]);
                if (liEnvelope < 0)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        *CgsDev::Log::gpDebugPrint << "Unknown envelope '" << lacEnvelopeName << "' for category '"
                                                   << lacCategoryName << "'\n";
                    continue;
                }

                SetupEnvelope(liCategory, liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);
            }
            else if (_strnicmp(lacLineBuf, "SET", 3) == 0)
            {
                char lacConstantName[128];
                f32  lfValue;
                if (std::sscanf(lacLineBuf + 4, "%s %f", lacConstantName, &lfValue) != 2)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        *CgsDev::Log::gpDebugPrint << "Warning: Invalid SET command in traffic behaviour file: '" << lacLineBuf << "'\n";
                    continue;
                }

                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "GOT: 'SET' '" << lacConstantName << "' : " << lfValue << "\n";

                s32 liValueIndex = _FindStringInList(lacConstantName, KAPC_MEGATWEEK_CONSTANT_NAMES, 21);
                if (liValueIndex < 0)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        *CgsDev::Log::gpDebugPrint << "Unknown value '" << lacConstantName << "'\n";
                    continue;
                }

                SetConstantValue(liValueIndex, lfValue);
            }
            else
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Warning: Unknown command in traffic behaviour file: '" << lacLineBuf << "'\n";
            }
        }

        std::fclose(lpFile);

        mNormalScore_ExtremeSwerveStickiness_Z_W.SetY(mpTweakValues->GetExtremeSwerveStickiness());
    }

    // ---------------------------------------------------------------------------------
    // ResetToDefaults: seed every envelope + every mega-tweek constant with the hard-coded
    // defaults baked into the build. Envelope corner values and constant values are read
    // verbatim from the ARTIST data (resolved float literals).
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::ResetToDefaults()
    {
        // -- Distance envelopes (category 0) --
        SetupEnvelope(0, 0, -3.5f, -1.5f, 7.0f, 11.0f);
        SetupEnvelope(0, 1, 6.0f, 12.0f, 14.0f, 16.0f);
        SetupEnvelope(0, 2, 15.0f, 18.0f, 20.0f, 30.0f);

        // -- Height envelopes (category 1) --
        SetupEnvelope(1, 0, -2.0f, -1.0f, 3.0f, 5.0f);

        // -- ClosingSpeed envelopes (category 2) --
        SetupEnvelope(2, 0, -1000.1f, -1000.0f, -4.0f, -3.0f);
        SetupEnvelope(2, 1, -3.5f, -2.0f, -0.5f, 0.5f);
        SetupEnvelope(2, 2, 0.0f, 3.0f, 1000.0f, 1000.1f);
        SetupEnvelope(2, 3, 10.0f, 20.0f, 75.0f, 95.0f);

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

        // -- Mega-tweek constants (indices 0..20; PS3 :588..:608) --
        SetConstantValue(0,  1.0f);             // mfStoplineVariation
        SetConstantValue(1,  10.0f);            // mfRaceCarStopDist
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
    // SetupEnvelope: forward the four corner values to the FuzzyEnvelopeSet4 member of liCategory. Category index follows declaration order; categories
    // 8/9 are the swerve sets (mNormalScore at 0x230 is skipped, hence the +0x10 gap).
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::SetupEnvelope(s32 liCategory, s32 liEnvelope,
                                            f32 lfAttackStart, f32 lfAttackStop,
                                            f32 lfDecayStart, f32 lfDecayStop)
    {
        // Jump table 0x82755C0C: each case converts the four corners and calls SetEnvelope itself
        // (PS3 :631, :637, ... :685, one complete call per case).
        switch (liCategory)
        {
            case 0:
            {
                mDistanceEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x30
                break;
            }
            case 1:
            {
                mHeightEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x70
                break;
            }
            case 2:
            {
                mClosingSpeedEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0xB0
                break;
            }
            case 3:
            {
                mLanePosEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0xF0
                break;
            }
            case 4:
            {
                mAbsoluteSpeedEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x130
                break;
            }
            case 5:
            {
                mTrafficLightEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x170
                break;
            }
            case 6:
            {
                mNextParamDistEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x1B0
                break;
            }
            case 7:
            {
                mTimeQueueingEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x1F0
                break;
            }
            case 8:
            {
                mSwerveDistanceEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x240
                break;
            }
            case 9:
            {
                mSwerveAngleEnvelopes.SetEnvelope(liEnvelope, lfAttackStart, lfAttackStop, lfDecayStart, lfDecayStop);   // this+0x280
                break;
            }
            default:
            {
                CGS_FAIL_STREAM_AT("Unknown category " << liCategory, CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 690);   // 0x820C1F2C
            }
        }
    }

    // ---------------------------------------------------------------------------------
    // SetConstantValue: write one of the 21 "mega-tweek" constants (mpTweakValues +0x00..+0x50).
    // ---------------------------------------------------------------------------------
    void FuzzyBehaviourLogic::SetConstantValue(s32 liValueIndex, f32 lfValue)
    {
        CGS_ASSERT_AT(mpTweakValues != 0, "mpTweakValues", CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 706);
        // Jump table 0x827511A4 (PS3 :712, :718, ... :832, one store per case).
        switch (liValueIndex)
        {
            case 0:
            {
                mpTweakValues->mfStoplineVariation = lfValue;
                break;
            }
            case 1:
            {
                mpTweakValues->mfRaceCarStopDist = lfValue;
                break;
            }
            case 2:
            {
                mpTweakValues->mfGapClosingFactor = lfValue;
                break;
            }
            case 3:
            {
                mpTweakValues->mfMinNormalAcceleration = lfValue;
                break;
            }
            case 4:
            {
                mpTweakValues->mfMaxNormalAcceleration = lfValue;
                break;
            }
            case 5:
            {
                mpTweakValues->mfMinAcceleration = lfValue;
                break;
            }
            case 6:
            {
                mpTweakValues->mfMaxAcceleration = lfValue;
                break;
            }
            case 7:
            {
                mpTweakValues->mfMinSpeedForCutoff = lfValue;
                break;
            }
            case 8:
            {
                mpTweakValues->mfMinStopDist = lfValue;
                break;
            }
            case 9:
            {
                mpTweakValues->mfSwerveScoreScale = lfValue;
                break;
            }
            case 10:
            {
                mpTweakValues->mfExtremeSwerveScoreScale = lfValue;
                break;
            }
            case 11:
            {
                mpTweakValues->mfExtremeSwerveStickiness = lfValue;
                break;
            }
            case 12:
            {
                mpTweakValues->mfExtremeSwerveMinTime = lfValue;
                break;
            }
            case 13:
            {
                mpTweakValues->mfSpinAirRamMagMin = lfValue;
                break;
            }
            case 14:
            {
                mpTweakValues->mfSpinAirRamMagMax = lfValue;
                break;
            }
            case 15:
            {
                mpTweakValues->mfSpinAirRamDecay = lfValue;
                break;
            }
            case 16:
            {
                mpTweakValues->mfSpinAirRamZDist = lfValue;
                break;
            }
            case 17:
            {
                mpTweakValues->mfRollAirRamMagMin = lfValue;
                break;
            }
            case 18:
            {
                mpTweakValues->mfRollAirRamMagMax = lfValue;
                break;
            }
            case 19:
            {
                mpTweakValues->mfRollAirRamDecay = lfValue;
                break;
            }
            case 20:
            {
                mpTweakValues->mfRollAirRamSideDist = lfValue;
                break;
            }
            default:
            {
                CGS_FAIL_STREAM_AT("Unknown mega-tweek value " << liValueIndex, CGS_ARTIST_UNITY_BRNTRAFFICFUZZYLOGICBEHAVIOURS_CPP_FILE, 839);   // 0x820C1634
            }
        }
    }
}
}
