#pragma once

// BrnTraffic::TweakValues -- the runtime-tunable "mega-tweek" block: 21 float behaviour
// constants the traffic fuzzy logic reads (and the debug tools can reload from file).
// Declaration shape + member names from the DecFIGS DWARF
// (GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h:328),
// gated on the X360 ARTIST ledger (GetExtremeSwerveStickiness is attested; the 21-float
// layout is confirmed by FuzzyBehaviourLogic::SetConstantValue writing indices 0..20 to
// offsets 0x00..0x50 and ResetToDefaults reading mfExtremeSwerveStickiness at +0x2C).
//
// The file-scope constant pool comes first, as DWARF declares it (BrnTrafficTweakConstants.h:46..:303,
// values from the DecFIGS DWARF, _compile/BrnTrafficUnity2.cpp): a header constant every traffic TU reads
// lands at the head of that TU's .rdata in this order when referenced (ARTIST BrnTrafficUnity2
// 0x820C0DF4..0x820C0E40: COLLIDABILITY_RADIUS .. KILL_NEAR_PLAYER_HEIGHT). The _SQ products and
// CONE_LENGTH sit in ARTIST .data (0x82CDA7F4..0x82CDA804), so they are written as the expressions
// that fold there. The header's VecFloat objects have internal linkage. Each including unity
// initializes its own storage from its CRT registrations.

#include "types.hpp"   // u32/f32
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"
#include "rw/math/vpu/types.h"
#include "rw/math/fpu/constants.h"   // MAX_FLOAT
#include "rw/math/fpu/trig.h"        // Cos, DegToRad

namespace BrnTraffic
{
    static const u32 KU_HACK_BASE_VOLUME_ID = 36u;   // :46
    // DWARF BrnTrafficTweakConstants.h:48. The UpdateVehicles job-split width;
    // TrafficEntityModule::maJobs[4] (DWARF BrnTrafficEntityModule.h:619).
    static const u32 KU_MAX_JOBS = 4;
    static const f32 KF_DENSITY_BASE_SCALE = 1.0f;   // :50
    static const s32 KI_BIG_VEHICLE_BASE_AMOUNT = 100;   // :51
    static const f32 KF_VEHICLE_BBOX_FATNESS = 0.44f;   // :53
    static const f32 KF_VEHICLE_COLLIDABILITY_RADIUS = 20.0f;   // :55
    static const f32 KF_VEHICLE_PARTIAL_UPDATE_DISTANCE = 150.0f;   // :57
    static const f32 KF_GENERATOR_PHASE_SHIFT = 0.7f;   // :59
    static const f32 KF_MIN_GENERATION_FACTOR = 0.8f;   // :60
    static const f32 KF_MAX_GENERATION_FACTOR = 1.2f;   // :61
    // DWARF :63-64. ARTIST 0x82C660E8 and 0x82C66110 splat the two radii.
    const rw::math::vpu::VecFloat KF_MIN_SPAWNING_DISTANCE(100.0f);         // 0x820BA5C8
    const rw::math::vpu::VecFloat KF_MIN_STATIC_SPAWNING_DISTANCE(40.0f);   // 0x820BA590
    static const f32 KF_MAX_DIST_ACROSS_LANE_lhs = 0.7f;   // :66
    static const f32 KF_PARAM_END_OF_SECTION_APPROACH_DIST = 80.0f;   // :68
    static const f32 KF_PARAM_AVOIDANCE_BIAS = 3.0f;   // :70
    static const f32 KF_PARAM_SPACE_FACTOR = 3.0f;   // :71
    static const f32 KF_PARAM_NEXT_PARAM_TIME_THRESHOLD = 2.0f;   // :72
    static const f32 KF_PARAM_MIN_NEXT_PARAM_DIST_THRESHOLD = 25.0f;   // :73
    static const f32 KF_PARAM_MAX_ACCEL_FORCE = 0.24f;   // :74
    static const f32 KF_PARAM_MIN_MERGE_DISTANCE = 14.0f;   // :75
    static const f32 KF_PARAM_MIN_SPAWN_DISTANCE = 20.0f;   // :76
    static const f32 KF_PARAM_MIN_SPEED_FOR_STOPPED_AT_LIGHTS = 5.0f;   // :77
    static const f32 KF_PARAM_MIN_DIST_AHEAD_FOR_LANE_CHANGE = 15.0f;   // :78
    static const f32 KF_PARAM_MIN_DIST_BEHIND_FOR_LANE_CHANGE = 20.0f;   // :79
    static const f32 KF_PARAM_IMPATIENCE_PROB = 0.3f;   // :80
    static const f32 KF_PARAM_MIN_SWERVE_FOR_ANNOYANCE = 0.5f;   // :81
    static const f32 KF_PARAM_FLASH_LIGHTS_PROB = 0.6f;   // :82
    static const f32 KF_PARAM_BEEP_HORN_PROB = 0.8f;   // :83
    static const f32 KF_PARAM_BEEP_HORN_PROB_PANICKING = 0.7f;   // :84
    static const f32 KF_SPONTANEOUS_CONE_DEPTH_lhs = 30.0f;   // :86
    static const f32 KF_SPONTANEOUS_CONE_HALF_ANGLE_lhs = 10.0f;   // :87
    static const f32 KF_SPONTANEOUS_CONE_SQUISHING_SCALE_lhs = 4.0f;   // :88
    static const f32 KF_SPONTANEOUS_CONE_SHOWTIME_DEPTH_lhs = 50.0f;   // :90
    static const f32 KF_SPONTANEOUS_CONE_SHOWTIME_HALF_ANGLE_lhs = 20.0f;   // :91
    static const f32 KF_SPONTANEOUS_CONE_SHOWTIME_SQUISHING_SCALE_lhs = 4.0f;   // :92
    static const f32 KF_SPONTANEOUS_CONE_IDLEPLAYER_DEPTH_lhs = 50.0f;   // :94
    static const f32 KF_SPONTANEOUS_CONE_IDLEPLAYER_HALF_ANGLE_lhs = 2.5f;   // :95
    static const f32 KF_SPONTANEOUS_CONE_IDLEPLAYER_SQUISHING_SCALE_lhs = 4.0f;   // :96
    static const f32 KF_VEHICLE_BRAKING_FACTOR = 2.0f;   // :98
    static const f32 KF_VEHICLE_OPTIMAL_DISTANCE_FROM_TARGET_lhs = 2.0f;   // :99
    static const f32 KF_VEHICLE_SPEED_BALANCE_FACTOR_lhs = 2.0f;   // :100
    static const f32 KF_VEHICLE_START_DISTANCE_FROM_TARGET = 3.0f;   // :101
    static const f32 KF_VEHICLE_SLOW_FOR_PARAM_SPEED_FACTOR_lhs = 4.0f;   // :102
    static const f32 KF_VEHICLE_MAX_STEERING_DELTA_lhs = 0.025f;   // :103
    static const f32 KF_VEHICLE_MAX_STEERING_ANGLE_lhs = 25.0f;   // :104
    static const f32 KF_VEHICLE_MIN_SWERVE_COS_ANGLE = 0.5f;   // :105
    static const f32 KF_VEHICLE_DIRECTION_DAMPING_FACTOR_lhs = 2.5f;   // :106
    static const f32 KF_VEHICLE_MAX_SWERVE_DISTANCE = 60.0f;   // :107
    static const f32 KF_VEHICLE_MIN_SPONTANEOUS_CRASH_SPEED = 10.0f;   // :108
    static const f32 KF_VEHICLE_MAX_SIDEWAYS_SWERVE_DISTANCE = 6.0f;   // :109
    static const f32 KF_VEHICLE_MIN_SWERVE_SPEED = 20.0f * CgsCore::KF_MPH_TO_MPS;   // :110 (ARTIST 0x82C4C7F8; LegacySrc)
    static const f32 KF_VEHICLE_SAME_WAY_SWERVE_FACTOR = 0.25f;   // :111
    static const f32 KF_VEHICLE_MIN_INDICATOR_FLASH_TIME = 0.2f;   // :112
    static const f32 KF_VEHICLE_MAX_INDICATOR_FLASH_TIME = 0.4f;   // :113
    static const f32 KF_VEHICLE_MIN_HEADLIGHT_FLASH_TIME = 0.15f;   // :114
    static const f32 KF_VEHICLE_MAX_HEADLIGHT_FLASH_TIME = 0.4f;   // :115
    static const s32 KI_VEHICLE_MAX_BRAKELIGHT_DEBOUNCE = 6;   // :116
    static const s32 KI_VEHICLE_MIN_BRAKELIGHT_DEBOUNCE = -6;   // :117
    static const f32 KF_VEHICLE_REACT_TO_PLAYER_CONE_BACK_BIAS = 6.0f;   // :118
    static const f32 KF_VEHICLE_REACT_TO_PLAYER_CONE_LENGTH = KF_VEHICLE_REACT_TO_PLAYER_CONE_BACK_BIAS + 70.0f;   // :119 (ARTIST .data: folded from an expression)
    static const f32 KF_VEHICLE_REACT_TO_PLAYER_CONE_COS_ANGLE = rw::math::fpu::Cos(rw::math::fpu::DegToRad(10.0f));   // :120 (ARTIST 0x82C4C818: cos of 0x8200D500; LegacySrc)
    static const f32 KF_VEHICLE_MIN_REACT_TO_PLAYER_SPEED = 4.0f;   // :121
    // DWARF :123-126. ARTIST 0x82C66190 and 0x82C661C8 read the shared mph
    // conversion at 0x82F31928. At 0x82C66220 the vector difference is
    // reduced to a scalar for the reciprocal, then splatted again.
    const rw::math::vpu::VecFloat KVF_VEHICLE_MIN_ROAD_NOISE_SPEED(CgsCore::KF_MPH_TO_MPS * 30.0f);  // 0x820BA5E8
    const rw::math::vpu::VecFloat KVF_VEHICLE_MAX_ROAD_NOISE_SPEED(CgsCore::KF_MPH_TO_MPS * 100.0f); // 0x820BA5C8
    const rw::math::vpu::VecFloat KVF_VEHICLE_ROAD_NOISE_RANGE_RECIP(
        1.0f / (KVF_VEHICLE_MAX_ROAD_NOISE_SPEED - KVF_VEHICLE_MIN_ROAD_NOISE_SPEED).GetFloat());
    const rw::math::vpu::VecFloat KVF_VEHICLE_ROAD_NOISE_AMPLITUDE_SCALE(0.223f); // 0x8200D508
    static const f32 KF_VEHICLE_MIN_DISTANCE_TO_MOVE_lhs = 0.4f;   // :128
    static const f32 KF_VEHICLE_STOPLINE_SIDE_SPACE_lhs = 0.9f;   // :129
    static const f32 KF_VEHICLE_STOPLINE_SIDE_VARIATION_lhs = 0.25f;   // :130
    static const f32 KF_VEHICLE_SYMP_MIN_DIST_FOR_FLIPOUT = 15.0f;   // :131
    static const f32 KF_VEHICLE_SYMP_MIN_DIST_FOR_FLIPOUT_SHOWTIME = 40.0f;   // :132
    static const f32 KF_VEHICLE_NORMAL_FLIPOUT_AIRRAM_SCALE = 0.07f;   // :133
    static const f32 KF_VEHICLE_NORMAL_FLIPOUT_AIRRAM_DECAY = 0.7f;   // :134
    static const f32 KF_VEHICLE_PHYSICAL_STEERING_SCALE = 1.0f;   // :136
    static const f32 KF_VEHICLE_PHYSICAL_STEERING_IF_RISK = 1.3f;   // :138
    static const f32 KF_VEHICLE_MIN_DIST_FOR_SLAM_RECOVERY = 1.5f;   // :140
    static const f32 KF_VEHICLE_MIN_COS_ANGLE_FOR_SLAM_RECOVERY = 0.98f;   // :141
    static const f32 KF_VEHICLE_MAX_DIST_TO_RECOVER_FROM_SLAM = 30.0f;   // :142
    static const f32 KF_VEHICLE_FLIPOUT_AND_SPINOUT_AIRRAMMAG_SCALE = 0.6f;   // :143
    static const f32 KF_VEHICLE_TIME_TO_STEER_FROM_SLAM = 2.5f;   // :144
    static const f32 KF_VEHICLE_MIN_TIME_FOR_RECOVERY = 5.0f;   // :145
    static const f32 KF_VEHICLE_MIN_DIST_FOR_CLEANUP = 150.0f;   // :146
    static const f32 KF_VEHICLE_MIN_TIME_FOR_REINSERTION = 15.0f;   // :147
    static const f32 KF_VEHICLE_MIN_DIST_FOR_REINSERTION = 10.0f;   // :148
    static const f32 KF_VEHICLE_ROLL_FACTOR_lhs = -0.1f;   // :150
    static const f32 KF_VEHICLE_RECIP_ROLL_SPEED_MIN_lhs = 1.0f / (10.0f * CgsCore::KF_MPH_TO_MPS);   // :151 (ARTIST 0x82C4C940; LegacySrc)
    static const f32 KF_VEHICLE_ROLL_FILTER_lhs = 360.0f;   // :152
    static const f32 KF_VEHICLE_PITCH_RECIP_MAX_DECEL_lhs = 0.2f;   // :154
    static const f32 KF_VEHICLE_PITCH_SCALE_lhs = 0.05f;   // :155
    static const f32 KF_VEHICLE_PITCH_DAMPING_FACTOR_lhs = 0.95f;   // :156
    static const f32 KF_APPROX_LANE_WIDTH_lhs = 4.5f;   // :158
    static const f32 KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE_lhs = 1.3f;   // :159
    static const f32 KF_RIVAL_MAX_DIST_TO_LANE = 15.0f;   // :161
    static const f32 KF_RIVAL_MIN_COS_ANGLE_TO_LANE_DIR = 0.8f;   // :162
    static const f32 KF_VEHICLE_TIME_FOR_NEW_SWERVE = 0.5f;   // :165
    static const f32 KF_VEHICLE_MIN_CHANGE_SWERVE_DIRECTION_TIME = 0.1f;   // :166
    static const f32 KF_VEHICLE_MAX_CHANGE_SWERVE_DIRECTION_TIME = 1.0f;   // :167
    static const f32 KF_BULB_WARMTH_DELTA_PER_SECOND = 5000.0f;   // :169
    static const f32 KF_STOP_LINE_REACTION_DISTANCE = 40.0f;   // :171
    static const f32 KF_LANE_CHANGE_DICE_ROLL_SCALE = 5.0f;   // :173
    static const f32 KF_RENDER_CULL_DISTANCE = 250.0f;   // :176
    static const f32 KF_RENDER_CULL_CORONA_DISTANCE = 500.0f;   // :177
    static const u32 KU_MAX_VEHICLES_TO_RENDER = 64u;   // :178
    static const u32 KU_MAX_VEHICLES_TO_RENDER_NORMAL_PLAY = 32u;   // :179
    static const f32 KF_CORONA_SCALE_DIST_AT_ONE = 8.0f;   // :187 (no DWARF value; ARTIST BrnTrafficUnity2 .rdata 0x820C0E2C, between :177 and :188)
    static const f32 KF_CORONA_SCALE_DIST_AT_TWO = 150.0f;   // :188
    extern f32 KF_VEHICLE_POST_CHECK_ANGULAR_DAMPING;   // :223, BrnTrafficTweakConstants.cpp:55
    static const f32 KF_VEHICLE_MAX_SWERVE_DISTANCE_SQ = KF_VEHICLE_MAX_SWERVE_DISTANCE * KF_VEHICLE_MAX_SWERVE_DISTANCE;   // :230 (ARTIST .data: folded from an expression)
    static const f32 KF_RENDER_CULL_DISTANCE_SQ = KF_RENDER_CULL_DISTANCE * KF_RENDER_CULL_DISTANCE;   // :231 (ARTIST .data: folded from an expression)
    static const f32 KF_RENDER_CULL_CORONA_DISTANCE_SQ = KF_RENDER_CULL_CORONA_DISTANCE * KF_RENDER_CULL_CORONA_DISTANCE;   // :232 (ARTIST .data: folded from an expression)
    static const f32 KF_VEHICLE_PARTIAL_UPDATE_DISTANCE_SQ = KF_VEHICLE_PARTIAL_UPDATE_DISTANCE * KF_VEHICLE_PARTIAL_UPDATE_DISTANCE;   // :233 (ARTIST .data: folded from an expression)
    // DWARF :234-236. ARTIST 0x82C662B0 and 0x82C662D0 square the stored
    // vectors with vmulfp. The cleanup threshold at 0x82C662F0 splats the
    // folded f32 square of :146 (0x8200D50C == 22500.0f).
    const rw::math::vpu::VecFloat KF_MIN_SPAWNING_DISTANCE_SQ =
        KF_MIN_SPAWNING_DISTANCE * KF_MIN_SPAWNING_DISTANCE;
    const rw::math::vpu::VecFloat KF_MIN_STATIC_SPAWNING_DISTANCE_SQ =
        KF_MIN_STATIC_SPAWNING_DISTANCE * KF_MIN_STATIC_SPAWNING_DISTANCE;
    const rw::math::vpu::VecFloat KF_VEHICLE_MIN_DIST_FOR_CLEANUP_SQ(
        KF_VEHICLE_MIN_DIST_FOR_CLEANUP * KF_VEHICLE_MIN_DIST_FOR_CLEANUP); // 0x8200D50C
    static const f32 KF_VEHICLE_AVOIDABILITY_RADIUS = 50.0f;   // :238
    // DWARF :240 / :245. ARTIST 0x82C66318 fills 0x8300CEF0 (UpdateCollidableVehicles 0x827302C8) and 0x82C66360 fills
    // 0x8300CBB0 (UpdateParams_HandleLaneChanges 0x82725880).
    const rw::math::vpu::Vector4 kfVehicle_AvoidRadiusSq_CollideRadiusSq_MaxFloat_W(
        KF_VEHICLE_AVOIDABILITY_RADIUS * KF_VEHICLE_AVOIDABILITY_RADIUS,
        KF_VEHICLE_COLLIDABILITY_RADIUS * KF_VEHICLE_COLLIDABILITY_RADIUS, rw::math::fpu::MAX_FLOAT, 0.0f);   // 0x820BA858, 0x8200889C, 0x820BA23C, 0x82001CC0
    const rw::math::vpu::Vector4 kfParam_MinLaneChangeDist_MinCosOncomingAngle_Z_W(
        50.0f, 0.7071f, 0.0f, 0.0f);                        // 0x820BA5C0, 0x8200D514, 0x82001CC0
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_DECAY_DEFAULT = 0.5f;   // :252
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_DECAY_THRESHOLD = 1.0f;   // :253
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FACTOR_DEFAULT = 0.8f;   // :255
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_DECAY_EVENTS = 0.2f;   // :257
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FACTOR_EVENTS = 1.5f;   // :258
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FOR_TRAFFIC = 50.0f;   // :260
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FOR_RACECAR = 50.0f;   // :261
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FOR_PLAYER = 100.0f;   // :262
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_RANGE_MIN = 10.0f;   // :264
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_RANGE_MAX = 100.0f;   // :265
    static const f32 KF_CRASHSLIDER_HOLLYWOOD_ACTION_THRESHOLD = 0.01f;   // :267
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_DECAY_SHOWTIME = 0.1f;   // :270
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FACTOR_SHOWTIME = 1.5f;   // :271
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_DECAY_SHOWTIME_SPIKE = 0.0f;   // :273
    static const f32 KF_CRASHSLIDER_CRASH_SCORE_FACTOR_SHOWTIME_SPIKE = 10.0f;   // :274
    static const f32 KF_CRASHSLIDER_SHOWTIME_NEXT_SPIKE_MIN = 30.0f;   // :275
    static const f32 KF_CRASHSLIDER_SHOWTIME_NEXT_SPIKE_MAX = 45.0f;   // :276
    static const f32 KF_CRASHSLIDER_SHOWTIME_TIME_AFTER_SPIKE_RELEVEL = 5.0f;   // :277
    static const f32 KF_CRASHSLIDER_SHOWTIME_SPIKE_AFTER_MISBOUNCE_TIME = 3.0f;   // :278
    // DWARF :281. ARTIST 0x82C663A0 fills 0x8300CBD0 (ProcessContactPoint 0x82720C68).
    const rw::math::vpu::Vector3 K_SIDE_STUCK_BOUNDING_BOX_ADD(0.2f, 0.05f, 0.0f);   // 0x82004744, 0x820047C8, 0x82001CC0
    // DWARF :284-285. The two thresholds have separate storage at
    // 0x8300CF80 and 0x8300CB10 in the ARTIST traffic module.
    const rw::math::vpu::VecFloat KF_MAX_DEFORMATION_FOR_FATAL_WIDTH_PERC(0.1f);  // 0x82004014
    const rw::math::vpu::VecFloat KF_MAX_DEFORMATION_FOR_FATAL_LENGTH_PERC(0.1f); // 0x82004014
    static const f32 KF_VEHICLE_NOT_DRIVING_SO_SHOULD_GET_CLEARED_TIME = 10.0f;   // :286
    const rw::math::vpu::VecFloat KF_PLAYER_IDLE_MIN_SPEED(2.0f * CgsCore::KF_MPH_TO_MPS);   // :289 (ARTIST 0x82C4CAF8)
    static const f32 KF_PLAYER_IDLE_MIN_THRESHOLD_TO_WHACK = 1.0f;   // :290
    static const f32 KF_PLAYER_IDLE_WHACK_HIM_CHANCE = 5.0f;   // :291
    static const f32 KF_PLAYER_IDLE_WHACK_HIM_TIMER = 5.0f;   // :292
    static const f32 KF_PLAYER_IDLE_CLEAR_TRAFFIC_TIME = 30.0f;   // :293
    static const f32 KF_VEHICLE_KILL_NEAR_PLAYER_RADIUS = 150.0f;   // :295
    static const f32 KF_VEHICLE_KILL_NEAR_PLAYER_HEIGHT = 1000.0f;   // :296
    static const f32 KF_VEHICLE_KILL_NEAR_PLAYER_RADIUS_IN_DRIVE_THRU = 250.0f;   // :298
    static const f32 KF_VEHICLE_KILL_NEAR_PLAYER_EXIT_PP = 90.0f;   // :299
    static const f32 KF_VEHICLE_KILL_NEAR_PLAYER_EXIT_PP_MIN_DISTSQ = 10000.0f;   // :300
    // :303 CgsDev::PerfMonCpuPage KE_TRAFFIC_PERFMON_PAGE: defined where it is used (not a literal constant)

    namespace Fuzzy { class FuzzyBehaviourLogic; }

    class TweakValues
    {
    public:
        f32 GetStoplineVariation()       const { return mfStoplineVariation; }
        f32 GetRaceCarStopDist()         const { return mfRaceCarStopDist; }
        f32 GetGapClosingFactor()        const { return mfGapClosingFactor; }
        f32 GetMinNormalAcceleration()   const { return mfMinNormalAcceleration; }
        f32 GetMaxNormalAcceleration()   const { return mfMaxNormalAcceleration; }
        f32 GetMinAcceleration()         const { return mfMinAcceleration; }
        f32 GetMaxAcceleration()         const { return mfMaxAcceleration; }
        f32 GetMinSpeedForCutoff()       const { return mfMinSpeedForCutoff; }
        f32 GetMinStopDist()             const { return mfMinStopDist; }
        f32 GetSwerveScoreScale()        const { return mfSwerveScoreScale; }
        f32 GetExtremeSwerveScoreScale() const { return mfExtremeSwerveScoreScale; }
        f32 GetExtremeSwerveStickiness() const { return mfExtremeSwerveStickiness; }
        f32 GetExtremeSwerveMinTime()    const { return mfExtremeSwerveMinTime; }
        f32 GetSpinAirRamMagMin()        const { return mfSpinAirRamMagMin; }
        f32 GetSpinAirRamMagMax()        const { return mfSpinAirRamMagMax; }
        f32 GetSpinAirRamDecay()         const { return mfSpinAirRamDecay; }
        f32 GetSpinAirRamZDist()         const { return mfSpinAirRamZDist; }
        f32 GetRollAirRamMagMin()        const { return mfRollAirRamMagMin; }
        f32 GetRollAirRamMagMax()        const { return mfRollAirRamMagMax; }
        f32 GetRollAirRamDecay()         const { return mfRollAirRamDecay; }
        f32 GetRollAirRamSideDist()      const { return mfRollAirRamSideDist; }

    private:
        // Inferred friendship: DWARF keeps the 21 floats private (BrnTrafficTweakConstants.h:328..:356) and lists no
        // setter, and ARTIST's FuzzyBehaviourLogic::SetConstantValue stores them directly (0x827511F8..0x82751394).
        friend class ::BrnTraffic::Fuzzy::FuzzyBehaviourLogic;

        // The 21 "mega-tweek" floats, in the order indexed by the behaviour file loader
        // (KAPC_MEGATWEEK_CONSTANT_NAMES[index] -> member at offset index*4).
        f32 mfStoplineVariation;        // index 0   (0x00)
        f32 mfRaceCarStopDist;          // index 1   (0x04)
        f32 mfGapClosingFactor;         // index 2   (0x08)
        f32 mfMinNormalAcceleration;    // index 3   (0x0C)
        f32 mfMaxNormalAcceleration;    // index 4   (0x10)
        f32 mfMinAcceleration;          // index 5   (0x14)
        f32 mfMaxAcceleration;          // index 6   (0x18)
        f32 mfMinSpeedForCutoff;        // index 7   (0x1C)
        f32 mfMinStopDist;              // index 8   (0x20)
        f32 mfSwerveScoreScale;         // index 9   (0x24)
        f32 mfExtremeSwerveScoreScale;  // index 10  (0x28)
        f32 mfExtremeSwerveStickiness;  // index 11  (0x2C)
        f32 mfExtremeSwerveMinTime;     // index 12  (0x30)
        f32 mfSpinAirRamMagMin;         // index 13  (0x34)
        f32 mfSpinAirRamMagMax;         // index 14  (0x38)
        f32 mfSpinAirRamDecay;          // index 15  (0x3C)
        f32 mfSpinAirRamZDist;          // index 16  (0x40)
        f32 mfRollAirRamMagMin;         // index 17  (0x44)
        f32 mfRollAirRamMagMax;         // index 18  (0x48)
        f32 mfRollAirRamDecay;          // index 19  (0x4C)
        f32 mfRollAirRamSideDist;       // index 20  (0x50)

    };
}
