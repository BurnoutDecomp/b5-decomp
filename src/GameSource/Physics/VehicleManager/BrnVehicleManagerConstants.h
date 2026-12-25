#pragma once

// The scalar file-scope constants of ARTIST's BrnVehicleManager.cpp. DWARF lists them at BrnVehicleManager.cpp:85..:247, at
// global scope and in this order; ARTIST holds the ones its code names as one run at 0x8208F9E8..0x8208FAC0. The x360 tree
// splits that source file over several members, so the run stands here for all of them. The values are ARTIST's words.

#include "types.hpp"

const f32 KF_SLAM_DECAY_RATE                          = 0.13f;    // :85  0x8208F9E8
const f32 KF_CULL_CONTACT_PADDING                     = 0.2f;     // :88  0x8208F9EC
const s8  KI_IMPACT_PRIORITIES[9]                     = { 0, 1, 1, 2, 3, 2, 3, 0, 0 };   // :112 0x8208F9F0, by EImpactType
const f32 KF_PLAYER_GRIND_SECONDS_TO_TRIGGER_TAKEDOWN = 1.0f;     // :128 0x8208F9FC
const f32 KF_AI_GRIND_SECONDS_TO_TRIGGER_TAKEDOWN     = 2.0f;     // :129 0x8208FA00
const f32 KF_GRIND_SECONDS_TO_MESSAGE                 = 1.0f;     // :130 0x8208FA04
const f32 KF_GRIND_TAKEDOWN_NORMAL_STRESS             = 0.01f;    // :131 0x8208FA08
const f32 KF_MIN_GRIND_SPEED                          = 4.0f;     // :132 0x8208FA0C
const f32 KF_RUBBING_SECONDS_TO_MESSAGE               = 0.8f;     // :133 0x8208FA10
const f32 KF_TRAFFIC_CHECK_TAKEDOWN_NORMAL_STRESS     = 0.01f;    // :135 0x8208FA14
const f32 KF_PLAYER_RECENT_STEERING_DAMPING_FACTOR    = 0.5f;     // :137 0x8208FA18
const f32 KF_STEERING_UPDATE_STEP                     = 0.02f;    // :138 0x8208FA1C
const f32 KF_CRASH_DEBOUNCE_TIME                      = 0.1f;     // :139 0x8208FA20
const f32 KF_MIN_NUDGE_SPEED                          = 8.0f;     // :179 0x8208FA24
const f32 KF_MIN_SHUNT_SPEED                          = 12.0f;    // :180 0x8208FA28
const f32 KF_FATAL_SHUNT_SPEED                        = 140.0f;   // :181 0x8208FA2C
const f32 KF_MAX_SHUNT_ANGLE                          = 25.0f;    // :182 0x8208FA30
const f32 KF_MIN_TRADING_PAINT_SPEED                  = 0.8f;     // :184 0x8208FA34
const f32 KF_FATAL_SLAM_SPEED                         = 140.0f;   // :185 0x8208FA38
const f32 KF_SLAM_EFFECT_MIN_MAGNITUDE                = 0.4f;     // :186 0x8208FA3C
const f32 KF_SLAM_EFFECT_MAX_MAGNITUDE                = 2.0f;     // :187 0x8208FA40
const f32 KF_MIN_SHUNT_MAGNITUDE                      = 0.2f;     // :188 0x8208FA44
const f32 KF_MAX_SHUNT_MAGNITUDE                      = 0.4f;     // :189 0x8208FA48
const f32 KF_MIN_SHUNT_BACKWARDS_MAGNITUDE            = 0.3f;     // :190 0x8208FA4C
const f32 KF_MAX_SHUNT_BACKWARDS_MAGNITUDE            = 0.75f;    // :191 0x8208FA50
const f32 KF_MAX_SLAM_CLOSING_SPEED                   = 16.0f;    // :192 0x8208FA54
const f32 KF_NETWORK_SLAM_DURATION_FROM_SHUNT         = 0.2f;     // :195 0x8208FA58
const f32 KF_NETWORK_SLAM_RECOVERY_TIME_FROM_SHUNT    = 1.0f;     // :196 0x8208FA5C
const f32 KF_ONLINE_SLAM_EFFECT_MIN_MAGNITUDE         = 0.4f;     // :199 0x8208FA60
const f32 KF_ONLINE_SLAM_EFFECT_MAX_MAGNITUDE         = 2.0f;     // :200 0x8208FA64
const f32 KF_ONLINE_MIN_SHUNT_MAGNITUDE               = 0.4f;     // :201 0x8208FA68
const f32 KF_ONLINE_MAX_SHUNT_MAGNITUDE               = 0.6f;     // :202 0x8208FA6C
const f32 KF_ONLINE_MAX_SLAM_CLOSING_SPEED            = 16.0f;    // :205 0x8208FA70
const f32 KF_FATAL_HIT_CRASHING_CAR_SPEED             = 50.0f;    // :211 0x8208FA74
const f32 KF_MAX_HEAD_TO_HEAD_ANGLE                   = 45.0f;    // :213 0x8208FA78
const f32 KF_MIN_HEAD_TO_HEAD_SPEED                   = 40.0f;    // :214 0x8208FA7C
const f32 KF_MIN_HEAD_TO_HEAD_INDIVIDUAL_SPEED        = 40.0f;    // :215 0x8208FA80
const f32 KF_TBONE_TAKEDOWN_MAX_ANGLE                 = 35.0f;    // :217 0x8208FA84
const f32 KF_TBONE_TAKEDOWN_SPEED                     = 30.0f;    // :218 0x8208FA88
const f32 KF_WHEEL_ANGLE_IN_CAR_SELECT_SCALE          = 1.3f;     // :223 0x8208FA8C
const f32 KF_CARSTAT_STRENGTH_SLAMMAX                 = 2.0f;     // :226 0x8208FA90
const f32 KF_CARRSTAT_STRENGTH_SLAMMIN                = 0.5f;     // :227 0x8208FA94
const f32 KF_CARSTAT_STRENGTH_SHUNTMAX                = 2.0f;     // :228 0x8208FA98
const f32 KF_CARRSTAT_STRENGTH_SHUNTMIN               = 0.05f;    // :229 0x8208FA9C
const f32 KF_CARSTAT_STRENGTH_BEINGSLAMMEDMAX         = 2.0f;     // :231 0x8208FAA0
const f32 KF_CARSTAT_STRENGTHB_EINGSLAMMEDMIN         = 0.5f;     // :232 0x8208FAA4
const f32 KF_CARSTAT_STRENGTHB_EINGSHUNTEDMAX         = 2.0f;     // :233 0x8208FAA8
const f32 KF_CARRSTAT_STRENGTH_BEINGSHUNTEDMIN        = 0.05f;    // :234 0x8208FAAC
const f32 KF_STUCK_LINETEST_LINEARCUTOFF              = 1.0f;     // :237 0x8208FAB0
const f32 KF_STUCK_LINETEST_ANGULARCUTOFF             = 0.17f;    // :238 0x8208FAB4
const f32 KF_MAX_TRAFFIC_CHECK_TO_TAKEDOWN_TIME       = 1.0f;     // :241 0x8208FAB8
const f32 KI_REMOTE_CONTROL_DAMPENING                 = 0.5f;     // :247 0x8208FABC
