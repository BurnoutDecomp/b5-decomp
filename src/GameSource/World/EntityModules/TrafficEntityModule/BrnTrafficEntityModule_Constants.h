#pragma once

// The namespace-scope constants of BrnTrafficEntityModule.cpp, for the files this tree splits it into.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRenderStreamReader.h"

// ----------------------------------------------------------------------------------------------------------------
// DWARF BrnTrafficEntityModule.cpp:85..:414 -- the file's namespace-scope constants whose initialisers ARTIST runs at
// start-up, in DWARF (== source) order: ARTIST's _cinit table keeps definition order inside a file, so slots
// 0x82CD23A4..0x82CD2450 are these, in this order. Values are read from each initialiser's body (address in each
// comment), .bss destination in brackets. Names, types and order are DWARF's; no value is tuned.
// (Anonymous namespace, like the rest of this file's constants: the already-registered initialisers keep their names.)
// ----------------------------------------------------------------------------------------------------------------
namespace BrnTraffic
{
namespace
{
    // 0x8300CD00 (.bss, X360 only: Construct 0x82741488, UpdateVehicles 0x82744FC8, Destruct 0x82714A38). FLAG: name inferred.
    CgsDev::DebugRenderStreamReader gUpdateVehiclesDebugStream;

    // :107 .. :109 -- the text 0x820BA7A8, its colour 0x82F2FE80 and its size 0x820BA7C0.
    const char     KAC_HULL_SYNC_ERROR_TEXT[21] = "Hull Sync Divergence";
    const rw::RGBA KU_HULL_SYNC_ERROR_TEXT_COLOUR(255, 0, 0, 255);
    const f32 KF_HULL_SYNC_ERROR_TEXT_SIZE  = 28.0f;   // :109, 0x820BA7C0

    // :110 / :111 -- .data 0x82F2FE84 / 0x82F2FE88 (398.0 / 122.0); :112 -- slot 0x82CD23A4, initialiser 0x82C66700 [0x8300CBF0].
    // .data holds a const initialised from another const: 398 = 580 - 20 * 28 * 0.325 (the text's length and size above) and
    // 122 = 150 - 28, the sum BrnGameStateInviteManager.cpp's two texts follow to the bit.
    const f32 KF_HULL_SYNC_ERROR_TEXT_POS_X = 580.0f - 20.0f * KF_HULL_SYNC_ERROR_TEXT_SIZE * 0.325f;
    const f32 KF_HULL_SYNC_ERROR_TEXT_POS_Y = 150.0f - KF_HULL_SYNC_ERROR_TEXT_SIZE;
    const Vector2 K_HULL_SYNC_ERROR_TEXT_POS(KF_HULL_SYNC_ERROR_TEXT_POS_X, KF_HULL_SYNC_ERROR_TEXT_POS_Y);

    const f32 KF_RESET_ON_TRACK_KILL_RADIUS            = 75.0f;   // :119, 0x820BA7C4
    const f32 KF_RESET_ON_TRACK_KILL_HALFHEIGHT        = 10.0f;   // :120, 0x820BA7C8
    const f32 KF_RESET_ON_TRACK_KILL_RADIUS_ONLINE     = 12.0f;   // :122, 0x820BA7CC
    const f32 KF_START_GAME_MODE_KILL_RADIUS           = 30.0f;   // :125, 0x820BA7D0
    const f32 KF_START_GAME_MODE_KILL_RADIUS_WHOLESALE = 200.0f;   // :126, 0x820BA7D4
    const f32 KF_TRAFFIC_LIGHT_DELAY                   = 5.0f;   // :127, 0x820BA7D8

    // :129 / :130 -- K_MIN is constant-initialised (.data 0x82F2FE8C == 0x7ACE); K_MAX is slot 0x82CD23A8, initialiser
    // 0x82C66740 (`lwz 0x82F2FE8C ; addi +0x23 ; stw`) [0x8300CB54]: MIN + 35. The drain's range test reads both ends.
    const CgsSceneManager::SceneQueryId K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID = 31438u;
    const CgsSceneManager::SceneQueryId K_MAX_AI_TRAFFIC_VOLUME_QUERY_ID = K_MIN_AI_TRAFFIC_VOLUME_QUERY_ID + 35u;

    const f32 KF_MIN_VEHICLES_PER_MINUTE                  = 1.0e-15f;   // :132, 0x820BA7DC
    const f32 KF_SHOWTIME_SHOW_SCORE_RADIUS               = 45.0f;   // :135, 0x820BA7E0
    const f32 KF_TRAFFIC_STOMP_DISTANCE                   = 20.0f;   // :136, 0x820BA7E4
    const f32 KF_SCORE_HEIGHT_TWEAK_BY_VEHICLE_CLASS[4]   = { 1.6f, 3.2f, 4.0f, 4.5f };   // :137, 0x820BA7E8
    const f32 KF_NEARY_TRAFFIC_MAX_DISTANCE               = 100.0f;   // :155, 0x820BA7F8
    const f32 KF_TRAFFIC_DETECTINON_ASPECT_RATIO          = 6.0f;   // :156, 0x820BA7FC
    const f32 KF_NEARBY_TRAFFIC_FOV                       = 0.5f;   // :157, 0x820BA800
    const f32 KF_PULL_FRUSTUM_BACK_FROM_CAR               = 30.0f;   // :158, 0x820BA804
    const f32 KF_TRAFFIC_DETECTION_NEAR_CLIP              = -4.0f;   // :159, 0x820BA808
    const f32 KF_VEHICLE_MIN_DIST_FOR_SHOWTIME_CLEANUP_SQ = 225.0f;   // :160, 0x820BA80C
    const f32 KF_BUS_MIN_DIST_FOR_SHOWTIME_CLEANUP_SQ     = 1600.0f;   // :161, 0x820BA810

    // :163 -- slot 0x82CD23AC, initialiser 0x82C66758: lfs 0x820BA8E0 (8.0) ; lvewx ; vspltw [0x8300D000].
    const VecFloat KVF_SELFILLUMINATION_MULTIPLER(8.0f);

    const f32 KF_RACE_END_RAMP_DOWN_DIST                                = 1505.0f;   // :166, 0x820BA814
    const f32 KF_RACE_END_RAMP_DOWN_SCALE                               = 0.5f;   // :167, 0x820BA818
    const u16 KAU16_WORST_CASE_HULLS[15] =   // :170, 0x820BA81C
    {
        98, 99, 100, 101, 102,
        119, 120, 121, 122, 123,
        140, 141, 142, 143, 144
    };
    const f32 KF_MIN_PLAYER_SPEED_FOR_NEAR_MISS                         = 30.0f;   // :196, 0x820BA83C
    const f32 KF_MIN_PLAYER_DISTANCE_FOR_NEAR_MISS                      = 5.0f;   // :197, 0x820BA840
    const f32 KF_MIN_PLAYER_DISTANCE_AGAINST_OTHER_PLAYER_FOR_NEAR_MISS = 10.0f;   // :198, 0x820BA844

    // :201 .. :204 -- slots 0x82CD23B0 (zero vector, 0x82C66780 [0x8300CCB0]), 0x82CD23B4 (100.0 from 0x820BA5C8
    // [0x8300CCC0]), 0x82CD23B8 (0.5 from 0x820BA62C [0x8300C990]), 0x82CD23BC (40000.0 [0x8300CA10]).
    const Vector3  K_HACK_NETWORK_CAR_INVALID_SPAWN_POINT = rw::math::vpu::GetVector3_Zero();
    const VecFloat KF_HACK_NETWORK_XZ_INVALID_SPAWN_DIST_SQ(100.0f);
    const VecFloat KF_HACK_NETWORK_XZ_INVALID_SPAWN_DIST_MIN_Y(0.5f);
    const VecFloat KF_HACK_NETWORK_XZ_INVALID_SPAWN_DIST_Y_DIST_SQ(40000.0f);

    // :207 -- slot 0x82CD23C0, initialiser 0x82C66810 (eight Vector4 built on the stack, copied to [0x8300CA40]); the
    // 32 lanes are the stfs stores at 0x82C66828..0x82C66914 in stack order.
    Vector4 KAV_GLASS_FRACTURE_UV_OFFSETS[8] =
    {
        Vector4(-0.0f,  0.5f,  0.9f,  0.1f),
        Vector4(-0.2f, -0.7f,  0.3f,  0.8f),
        Vector4(-0.5f,  0.8f,  0.6f,  0.9f),
        Vector4(-0.1f,  0.7f,  0.5f,  0.7f),
        Vector4(-0.9f, -0.9f,  0.8f,  0.4f),
        Vector4(-0.5f,  0.3f,  0.6f,  0.6f),
        Vector4(-0.8f,  0.5f,  0.5f,  0.1f),
        Vector4(-0.3f, -0.3f,  0.9f,  0.4f)
    };

    const f32 KF_AVOID_OFFCOURSE_SCORE_FACTOR   = 10.0f;   // :220, 0x820BA848
    // .data 0x82F2FE90 (50.0): a const initialised from other consts, the top score of all five feelers.
    const f32 KF_AVOID_MAX_OVERALL_RISK         = KF_AVOID_OFFCOURSE_SCORE_FACTOR * static_cast<f32>(KI_TRAFFIC_AVOIDANCE_FEELERS);   // DWARF, after :220
    const f32 KF_AVOID_CONE_DEPTH_lhs           = 15.0f;   // :227, 0x820BA84C
    const f32 KF_AVOID_CONE_HALF_ANGLE_lhs      = 10.0f;   // :228, 0x820BA850
    const f32 KF_AVOID_CONE_SQUISHING_SCALE_lhs = 4.0f;   // :229, 0x820BA854

    // :231 -- slot 0x82CD23C4, initialiser 0x82C66990: lfs 0x820BA4D0 (0.7) [0x8300CEE0].
    const VecFloat KF_AVOIDANCE_OVERALLRISK_BRAKE(0.7f);

    const f32 KF_SHOWTIME_CRASHMAGNET_DISTANCESQ = 2500.0f;   // :234, 0x820BA858
    const f32 KF_SHOWTIME_MISBOUNCE_MIN_HEIGHT   = 4.0f;   // :235, 0x820BA85C

    // :238 / :239 / :240 -- slots 0x82CD23C8 (0.75 [0x8300CCF0]), 0x82CD23CC (0.9 [0x8300CA00]), 0x82CD23D0 (0.75 [0x8300CC10]).
    // ProcessContactPoint reads :238 (both front/back tests, 0x82720E40) and :240 (the sideways test, 0x82720E10); :239 has no reader.
    const VecFloat KF_CONTACT_FRONT_BACK(0.75f);
    const VecFloat KF_CONTACT_SIDE(0.9f);
    const VecFloat KF_CONTACT_DISCARD_SIDE(0.75f);

    const f32 KF_CONTACT_SIDE_DEBOUNCE_TIMER      = 1.0f;   // :241, 0x820BA860
    const f32 KF_VEHICLE_MIN_STUCK_TIME           = 0.05f;   // :247, 0x820BA864
    const f32 KF_MIN_TIME_FOR_STUCK               = 3.2f;   // :248, 0x820BA868
    const f32 KF_VEHICLE_STUCK_TIME_RAMP_UP       = 2.0f;   // :249, 0x820BA86C
    const f32 KF_VEHICLE_STUCK_TIME_RAMP_UP_THRES = 0.1f;   // :250, 0x820BA870
    // (:251 KF_VEHICLE_IS_STUCK_TIME: ARTIST holds no word for it between 0x820BA870 and 0x820BA874, so no X360 code names it.)
    const f32 KF_VEHICLE_STUCK_REVERSE_CHANCE     = 0.4f;   // :252, 0x820BA874

    // :255 -- slot 0x82CD23D4, initialiser 0x82C66A30: lfs 0x82F31928 (KF_MPH_TO_MPS) * lfs 0x820BA86C (2.0), splat [0x8300CB90].
    const VecFloat KF_MIN_SPEED_TO_RECOVER(CgsCore::KF_MPH_TO_MPS * 2.0f);

    const f32 KF_SYMPATHETIC_TIMEOUT                      = 6.0f;   // :256, 0x820BA878
    const f32 KF_VEHICLE_HANDBRAKE_TILL_CRASH_TIME        = 0.1f;   // :257, 0x820BA87C
    const f32 KF_VEHICLE_STUCK_TIME_MIN                   = 0.05f;   // :258, 0x820BA880
    const f32 KF_VEHICLE_HANDBRAKE_TILL_CRASH_TIME_LOCKUP = 1.1f;   // :259, 0x820BA884
    const f32 KF_SYMP_RAND_ACCEL_MIN                      = 30.0f;   // :260, 0x820BA888
    const f32 KF_SYMP_RAND_ACCEL_MAX                      = 65.0f;   // :261, 0x820BA88C
    const f32 KF_CRASHSLIDER_SYMPATHETIC_THRESHOLD        = 0.4f;   // :264, 0x820BA890
    const f32 KF_NEARBY_TRAFFIC_SPHERE_VOLUME_RADIUS      = 70.0f;   // :267, 0x820BA894
    const f32 KF_NUKER_MIN_SPEED_FOR_QUEUEING             = 5.0f;   // :269, 0x820BA898
    const f32 KF_NUKER_MIN_DIST_FOR_KILLING               = 40.0f;   // :272, 0x820BA89C
    const f32 KF_DENSITY_MIN_ACTIVE_HULLS                 = 9.0f;   // :274, 0x820BA8A0
    const f32 KF_DENSITY_MAX_ACTIVE_HULLS                 = 72.0f;   // :275, 0x820BA8A4
    const f32 KF_MIN_SCALED_DENSITY                       = 1.0f;   // :279, 0x820BA8A8
    const f32 KF_PARAM_MIN_SPAWN_TIME                     = 2.0f;   // :281, 0x820BA8AC
    const f32 KF_SHOWTIME_TRAFFIC_DENSITY                 = 20.0f;   // :283, 0x820BA8B0

    // :284 .. :288 -- slots 0x82CD23D8 (50 [0x8300CBA0]), 23DC (130 [0x8300C9E0]), 23E0 (110 [0x8300CAE0]), 23E4 (0.9397 [0x8300CED0]),
    // 23E8 (0.6428 [0x8300CAF0]); each lfs + lvewx + vspltw.
    const VecFloat KF_SHOWTIME_SPAWN_MIN_CAMERA_DISTANCE(50.0f);
    const VecFloat KF_SHOWTIME_SPAWN_MAX_CAMERA_DISTANCE(130.0f);
    const VecFloat KF_SHOWTIME_SPAWN_MIN_CAMERA_DIST_AHEAD(110.0f);
    const VecFloat KF_SHOWTIME_SPAWN_MAX_COS_ANGLE(0.9397f);
    const VecFloat KF_SHOWTIME_SPAWN_MIN_COS_ANGLE(0.6428f);

    const f32 KF_SHOWTIME_SPAWN_CHECK_FREQUENCY = 2.0f;   // :289, 0x820BA8B4
    const f32 KF_SHOWTIME_RANDOM_JITTER_AMOUNT  = 0.1f;   // :290, 0x820BA8B8
    const f32 KF_FILL_RANDOM_JITTER_AMOUNT      = 0.3f;   // :293, 0x820BA8BC
    const u32 KU_MIN_FREE_PHYSICS_FOR_SYMP_CRASH  = 4;   // :295
    const u32 KU_MIN_FREE_PHYSICS_FOR_AVOID_CRASH = 4;   // :296
    const f32 KF_CALCACCEL_MIN_MULT_SPEED_DIST  = -50.0f;   // :298, 0x820BA8C0
    const f32 KF_CALCACCEL_MAX_MULT_SPEED_DIST  = 10.0f;   // :299, 0x820BA8C4
    const f32 KF_CALCACCEL_MIN_MULT             = 0.2f;   // :300, 0x820BA8C8
    const f32 KF_CALCACCEL_MAX_MULT             = 2.5f;   // :301, 0x820BA8CC

    // :302 -- slot 0x82CD23EC, initialiser 0x82C66B30: lfs 0x82F31928 * lfs 0x820BA60C (90.0) [0x8300CB50].
    const f32 KF_CALCACCEL_MAX_SCALED_SPEED = CgsCore::KF_MPH_TO_MPS * 90.0f;

    // :305 .. :308 -- slots 0x82CD23F0 (0.3 [0x8300CCA0]), 23F4 (1.8 [0x8300CB20]), 23F8 (0.025 [0x8300CB40]), 23FC (0.2 [0x8300CA30]).
    const VecFloat KF_CALCACCEL_SHOWTIME_MIN_SPEED_SCALE(0.3f);
    const VecFloat KF_CALCACCEL_SHOWTIME_MAX_SPEED_SCALE(1.8f);
    const VecFloat KF_CALCACCEL_SHOWTIME_DIST_TO_SLOW_RECIP(0.025f);
    const VecFloat KF_CALCACCEL_SHOWTIME_MIN_NEAR_SPEED_SCALE(0.2f);

    // :310 / :311 -- slots 0x82CD2400 / 0x82CD2404, initialisers 0x82C66BF0 / 0x82C66C10: lfs 0x830180B0 (KF_MPS_TO_MPH) * 80.0 (0x820BA4E0) /
    // * 2.0 (0x820BA86C) [0x8300C958 / 0x8300C95C]. The CRT runs both 527 slots before KF_MPS_TO_MPH's own initialiser (0x82C6D0C0), so
    // both products are taken against its image 0.0 on the console (UpdateParams_CalcAcceleration's slowing-for-crash arm). That needs
    // BrnTrafficUnity linked ahead of CgsCoreConstants, as in ARTIST.
    const f32 KF_CALCACCEL_MAX_SYMP_CRASH_SPEED = CgsCore::KF_MPS_TO_MPH * 80.0f;
    const f32 KF_CALCACCEL_MAX_SYMP_CRASH_ACCEL = CgsCore::KF_MPS_TO_MPH * 2.0f;

    const f32 KF_NEED_TO_SLOW_IMPATIENCE_MODIFIER     = 2.5f;   // :313, 0x820BA8D0
    const f32 KF_NEED_TO_SLOW_DRIVE_AROUND_STICKINESS = 0.15f;   // :314, 0x820BA8D4
    const f32 KF_PRECALC_MIN_DIST_FOR_STOP            = 5.0f;   // :316, 0x820BA8D8
    const f32 KF_PRECALC_MIN_DRIVE_AROUND_SPEED       = 4.0f;   // :318, 0x820BA8DC
    const f32 KF_PRECALC_MAX_DRIVE_AROUND_SPEED       = 8.0f;   // :319, 0x820BA8E0
    const f32 KF_PRECALC_DIST_TO_CHANGE_SPEED         = 2.0f;   // :320, 0x820BA8E4
    const f32 KF_D2T_GIVE_UP_ON_SLAM_PROB             = 0.05f;   // :327, 0x820BA8E8
    // :328 -- slot 0x82CD2408, initialiser 0x82C66C30: lfs 0x82F31928 (KF_MPH_TO_MPS) * lfs 10.0f [0x8300C950].
    const f32 KF_D2T_GIVE_UP_MIN_SPEED                = CgsCore::KF_MPH_TO_MPS * 10.0f;
    const f32 KF_D2T_DIST_BEHIND_TO_INITIATE_TURN     = 15.0f;   // :329, 0x820BA8EC
    const f32 KF_SHOWTIME_SYMP_CRASH_PROB             = 0.8f;   // :331, 0x820BA8F0

    // :332 / :335 / :336 / :339 -- slots 0x82CD240C (1600 [0x8300C9F0]), 2410 (3.33333 [0x8300C9A0]), 2414 (0.2 [0x8300CF60]),
    // 2418 (0.001 [0x8300C980]; not const in DWARF).
    const VecFloat KF_SHOWTIME_MAX_DIST_FOR_SWERVE_SQ(1600.0f);
    const VecFloat KVF_APPROX_WHEEL_RADIUS_RECIP(3.3333333f);
    const VecFloat KAF_FRONT_WHEEL_ROTATION_OFFSET(0.2f);
    VecFloat KF_IS_SIMILAR_TOLLERANCE(0.001f);

    const f32 KF_UNGIVEUP_TIME = 4.0f;   // :342, 0x820BA8F4

    // :345 .. :347 / :351 -- slots 0x82CD241C (5 [0x8300CC50], 0x82C66CF0), 2420 (30 [0x8300CEC0]), 2424 (20 [0x8300C9D0]), 2428 (14400 [0x8300CB00]).
    // (:349 KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME is a plain float, in the function-side block.)
    const VecFloat KF_JUNCTION_FUP_PHYSICAL_SCORE(5.0f);
    const VecFloat KF_JUNCTION_FUP_FATAL_SCORE(30.0f);
    const VecFloat KF_JUNCTION_FUP_NOT_DRIVING_SCORE(20.0f);
    const VecFloat KF_JUNCTION_FUP_FAR_FROM_BEHAVIOUR_CENTRE_SQ(14400.0f);

    const f32 KF_JUNCTION_FUP_VEHICLE_NOT_DRIVING_TIME            = 6.0f;   // :349, 0x820BA8F8
    const f32 KF_JUNCTION_FUP_TIME_TILL_NEXT_PHYSICAL_KILL        = 1.0f;   // :353, 0x820BA8FC
    const f32 KF_JUNCTION_FUP_TIME_TILL_NEXT_ONLINE_PHYSICAL_KILL = 0.5f;   // :354, 0x820BA900
    const f32 KF_AVOID_CRASH_CONE_DEPTH_lhs                       = 30.0f;   // :356, 0x820BA904
    const f32 KF_AVOID_CRASH_CONE_HALF_ANGLE_lhs                  = 10.0f;   // :357, 0x820BA908
    const f32 KF_AVOID_CRASH_CONE_SQUISHING_SCALE_lhs             = 4.0f;   // :358, 0x820BA90C

    // :361 .. :363 -- slots 0x82CD242C (0.1 [0x8300CC70]), 2430 (100 [0x8300CC20]), 2434 (2 [0x8300CB60]).
    const VecFloat KF_GASBRAKE_MIN_SPEED(0.1f);
    const VecFloat KF_GASBRAKE_TIME_FOR_TINY_SPEED(100.0f);
    const VecFloat KF_GASBRAKE_TIME_TO_SLOW(2.0f);

    const f32 KF_CALCACCEL_MIN_DIST_FOR_NO_SCALE        = -20.0f;   // :365, 0x820BA910
    const f32 KF_EXTREME_SWERVE_DONT_USE_AVOIDANCE_TIME = 3.0f;   // :367, 0x820BA914

    // :378 .. :414 -- slots 0x82CD2438 .. 0x82CD2450 (initialisers 0x82C66E08 .. 0x82C66FA0), .bss 0x8300C9C0, CBE0, CF70, CC40, CF10, CBC0, CAC0.
    const Vector4 kfManoeuvreStuckReverse_MaxTime_Phase0Dot_Phase1Speed_W(3.0f, 0.866f, 2.0f, 0.0f);
    const Vector4 kfAvoidanceCalcSteering_MinOverall_MinDist_LerpDirDot_OverallBiggerSteering(0.2f, 1.0f, 0.94f, 0.6f);
    const Vector4 kfRestartTrafficMisc_SkipIfMinDistSq_SkipStaticIfMinDistSq_ZW(6400.0f, 900.0f, 0.0f, 0.0f);
    const Vector4 kfSympCrash_MaxDistFromCameraSq_MaxDistFromCameraShowTimeSq_ZW(1600.0f, 10000.0f, 0.0f, 0.0f);
    const Vector4 kfSimAndDrawDistance_DefaultSim_CarSelectSim_DefaultRenderSq_CarSelectRenderSq(195.0f, 395.0f, 62500.0f, 160000.0f);
    const Vector4 kfShowTime_HornMaxDistSq_HornMaxHeight_ZW(6400.0f, 4.0f, 0.0f, 0.0f);
    const Vector4 kfParamInsideFront_DistSqParam_DistSqVehicle_OnlineDistSqParam_W(36.0f, 4.0f, 4.0f, 0.0f);
}
}
