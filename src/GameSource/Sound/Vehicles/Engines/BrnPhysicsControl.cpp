#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"   // EngineControl::GenerateEngineBundlePath / GenerateEngineRegistryResourceName (SetupLoadData)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/Sound/Vehicles/Brn3dCarPosition.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Passby/BrnPassbyStateManager.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "SDKs/XboxMath/XMVectorACos.h"                     // XboxMath::XMVectorACos (X360 0x821F0980)

#include <cmath>
#include <cstdio>
#include <algorithm>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#define CGS_ARTIST_FILE_BRNSOUNDLOGICMODULE_H "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModule.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnPhysicsControl.cpp"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_PHYSICSCONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnPhysicsControl.cpp"

// The console's global Engine Info flag is registered as a bool-tagged alias by
// ARTIST OnActivate but consumers test the same word as an int.
s32 KI_DEBUG_PRINT_ENGINE_INFO = 0; // X360 dword_82FFB854

// =============================================================================
// BrnSound::Vehicles::Engines::PhysicsControl -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnPhysicsControl.h for the base
// rationale + opaque-span layout FLAG.
//
// Recon'd function set:
//   PhysicsControl::GetEngineComponentName        @ 0x82682CA8
//   PhysicsControl::GetEngineComponentKey         @ 0x82682D10
//   PhysicsControl::GetRawPhysicsData             @ 0x82682DA0
//   PhysicsControl::PhysicsControl                @ 0x826C8890
//   PhysicsControl::`vector deleting destructor'  @ 0x826AF8B0  (-> ~PhysicsControl)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// ARTIST/DecFIGS debug storage shared with Sound DebugComponent::OnActivate.
s32 KI_DEBUG_ROLL_INFO = 0;       // dword_82FFB858
s32 KI_DEBUG_ROLL_INFO_VERBOSE = 0; // dword_82FFB85C
s32 KI_DEBUG_CRASH_STREAMS = 0;   // dword_82FFB860

// DWARF BrnPhysicsControl.cpp:38 / :39 / :45 (external): the drift value moves by at most these steps a frame.
f32 KF_MAX_DELTA_DOWN_ON_DRIFT = 0.01f;      // flt_82F2CC18
f32 KF_MAX_DELTA_UP_ON_DRIFT = 0.04f;        // flt_82F2CC1C
f32 KF_MAX_RPM = 6500.0f;                    // DWARF :41, flt_82F2CC20 (no reader)
s32 KI_MONITOR_MAX_RPM = 0;                  // DWARF :42, dword_82FFB864, registered through bool tag
f32 gfMaxRpmMonitor = 0.0f;                  // DWARF :44, flt_82FFB868, no X360 writer
f32 KF_ENGINE_REVING_RESUME_TIME = 500.0f;   // flt_82F2CC24

// =============================================================================
// THE START-LINE REV SEQUENCE (ARTIST 0x826CC0C0 / 0x82684510 / 0x826C8708)
//
// Before a race starts the player's car does not run its live engine model: it
// PLAYS BACK one of six authored rev performances, picked at random, and hands
// back to the live model when the mode reaches E_GMS_IN_PROGRESS. The three
// pieces below are that sequence; none of them had a body in this tree, so the
// car sat at idle on every start line.
//
// The six performances are STATIC DATA in the console image, not generated: the
// picker indexes a stride-16 table of EngRevDataSet records at unk_82F2F508, and
// each record's mpDataPoints is a relocated pointer into .data. Transcribed here
// verbatim from the image (tools/re/x360rd.py), 25/20/16/39/31/31 points at a
// 0.08 s spacing, RPM 1000..9964, throttle 0..1:
//     82F2F508  { 0x19, 82F2E920, 0, 0 }      82F2F538  { 0x27, 82F2EEC8, 0, 0 }
//     82F2F518  { 0x14, 82F2EA50, 0, 0 }      82F2F548  { 0x1F, 82F2F0A0, 0, 0 }
//     82F2F528  { 0x10, 82F2EB40, 0, 0 }      82F2F558  { 0x1F, 82F2F218, 0, 0 }
// The point arrays sit end to end at the 12-byte EngineRevEntry stride
// (82F2E920 + 25*12 == 82F2EA4C, the next array starting at 82F2EA50, and so on),
// which is the independent check that the counts and the stride are right.
// =============================================================================

namespace {
// DWARF BrnPhysicsControl.cpp:49, ARTIST 0x820AA4EC. The times are tenths scaled by it: only the product gives the image's words
// (0x82F2E98C is 0.71999997, 0.9f * 0.8f, not 0.72f), in all 162 entries.
const f32 KF_PATTERN_MULTIPLIER = 0.8f;

// 82F2E920 -- 25 points
static const PhysicsControl::EngineRevEntry KA_REV_PATTERN5[25] = {
    PhysicsControl::EngineRevEntry(0.0f, 1000.0f, 0.0f),
    PhysicsControl::EngineRevEntry(0.1f * KF_PATTERN_MULTIPLIER, 1631.0f, 0.83f),
    PhysicsControl::EngineRevEntry(0.2f * KF_PATTERN_MULTIPLIER, 2833.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.3f * KF_PATTERN_MULTIPLIER, 4250.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.4f * KF_PATTERN_MULTIPLIER, 5856.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.5f * KF_PATTERN_MULTIPLIER, 6746.0f, 0.7f),
    PhysicsControl::EngineRevEntry(0.6f * KF_PATTERN_MULTIPLIER, 6098.0f, 0.0f),
    PhysicsControl::EngineRevEntry(0.7f * KF_PATTERN_MULTIPLIER, 5970.0f, 0.3f),
    PhysicsControl::EngineRevEntry(0.8f * KF_PATTERN_MULTIPLIER, 7556.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.9f * KF_PATTERN_MULTIPLIER, 9337.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.0f * KF_PATTERN_MULTIPLIER, 9939.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.1f * KF_PATTERN_MULTIPLIER, 9946.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.2f * KF_PATTERN_MULTIPLIER, 9964.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.3f * KF_PATTERN_MULTIPLIER, 9906.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.4f * KF_PATTERN_MULTIPLIER, 9348.0f, 0.16f),
    PhysicsControl::EngineRevEntry(1.5f * KF_PATTERN_MULTIPLIER, 8678.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.6f * KF_PATTERN_MULTIPLIER, 7979.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.7f * KF_PATTERN_MULTIPLIER, 6551.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.8f * KF_PATTERN_MULTIPLIER, 5830.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.9f * KF_PATTERN_MULTIPLIER, 5111.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.0f * KF_PATTERN_MULTIPLIER, 3676.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.1f * KF_PATTERN_MULTIPLIER, 2959.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.2f * KF_PATTERN_MULTIPLIER, 2377.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.3f * KF_PATTERN_MULTIPLIER, 1897.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.4f * KF_PATTERN_MULTIPLIER, 1000.0f, 0.0f),
};

// 82F2EA50 -- 20 points
static const PhysicsControl::EngineRevEntry KA_REV_PATTERN6[20] = {
    PhysicsControl::EngineRevEntry(0.0f, 1000.0f, 0.0f),
    PhysicsControl::EngineRevEntry(0.1f * KF_PATTERN_MULTIPLIER, 1052.0f, 0.1f),
    PhysicsControl::EngineRevEntry(0.2f * KF_PATTERN_MULTIPLIER, 2010.0f, 0.96f),
    PhysicsControl::EngineRevEntry(0.3f * KF_PATTERN_MULTIPLIER, 3285.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.4f * KF_PATTERN_MULTIPLIER, 4770.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.5f * KF_PATTERN_MULTIPLIER, 6427.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.6f * KF_PATTERN_MULTIPLIER, 7965.0f, 0.9f),
    PhysicsControl::EngineRevEntry(0.7f * KF_PATTERN_MULTIPLIER, 7571.0f, 0.3f),
    PhysicsControl::EngineRevEntry(0.8f * KF_PATTERN_MULTIPLIER, 6864.0f, 0.0f),
    PhysicsControl::EngineRevEntry(0.9f * KF_PATTERN_MULTIPLIER, 6219.0f, 0.1f),
    PhysicsControl::EngineRevEntry(1.0f * KF_PATTERN_MULTIPLIER, 7544.0f, 0.96f),
    PhysicsControl::EngineRevEntry(1.1f * KF_PATTERN_MULTIPLIER, 9154.0f, 0.9f),
    PhysicsControl::EngineRevEntry(1.2f * KF_PATTERN_MULTIPLIER, 8831.0f, 0.3f),
    PhysicsControl::EngineRevEntry(1.3f * KF_PATTERN_MULTIPLIER, 8154.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.4f * KF_PATTERN_MULTIPLIER, 6727.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.5f * KF_PATTERN_MULTIPLIER, 6008.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.6f * KF_PATTERN_MULTIPLIER, 5291.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.7f * KF_PATTERN_MULTIPLIER, 3853.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.8f * KF_PATTERN_MULTIPLIER, 3137.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.9f * KF_PATTERN_MULTIPLIER, 2193.0f, 0.0f),
};

// 82F2EB40 -- 16 points
static const PhysicsControl::EngineRevEntry KA_REV_PATTERN7[16] = {
    PhysicsControl::EngineRevEntry(0.0f, 1037.0f, 0.47f),
    PhysicsControl::EngineRevEntry(0.1f * KF_PATTERN_MULTIPLIER, 1192.0f, 0.54f),
    PhysicsControl::EngineRevEntry(0.2f * KF_PATTERN_MULTIPLIER, 1674.0f, 0.72f),
    PhysicsControl::EngineRevEntry(0.3f * KF_PATTERN_MULTIPLIER, 2496.0f, 0.85f),
    PhysicsControl::EngineRevEntry(0.4f * KF_PATTERN_MULTIPLIER, 3506.0f, 0.87f),
    PhysicsControl::EngineRevEntry(0.5f * KF_PATTERN_MULTIPLIER, 4960.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.6f * KF_PATTERN_MULTIPLIER, 6634.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.7f * KF_PATTERN_MULTIPLIER, 8375.0f, 0.97f),
    PhysicsControl::EngineRevEntry(0.8f * KF_PATTERN_MULTIPLIER, 8146.0f, 0.12f),
    PhysicsControl::EngineRevEntry(0.9f * KF_PATTERN_MULTIPLIER, 7455.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.0f * KF_PATTERN_MULTIPLIER, 6022.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.1f * KF_PATTERN_MULTIPLIER, 5304.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.2f * KF_PATTERN_MULTIPLIER, 3872.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.3f * KF_PATTERN_MULTIPLIER, 3272.0f, 0.2f),
    PhysicsControl::EngineRevEntry(1.4f * KF_PATTERN_MULTIPLIER, 2302.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.5f * KF_PATTERN_MULTIPLIER, 1822.0f, 0.0f),
};

// 82F2EEC8 -- 39 points
static const PhysicsControl::EngineRevEntry KA_REV_PATTERN9[39] = {
    PhysicsControl::EngineRevEntry(0.0f, 1588.0f, 0.0f),
    PhysicsControl::EngineRevEntry(0.1f * KF_PATTERN_MULTIPLIER, 1546.0f, 0.49f),
    PhysicsControl::EngineRevEntry(0.2f * KF_PATTERN_MULTIPLIER, 1580.0f, 0.5f),
    PhysicsControl::EngineRevEntry(0.3f * KF_PATTERN_MULTIPLIER, 1701.0f, 0.76f),
    PhysicsControl::EngineRevEntry(0.4f * KF_PATTERN_MULTIPLIER, 1983.0f, 0.94f),
    PhysicsControl::EngineRevEntry(0.5f * KF_PATTERN_MULTIPLIER, 2410.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.6f * KF_PATTERN_MULTIPLIER, 2856.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.7f * KF_PATTERN_MULTIPLIER, 3318.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.8f * KF_PATTERN_MULTIPLIER, 3785.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.9f * KF_PATTERN_MULTIPLIER, 4266.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.0f * KF_PATTERN_MULTIPLIER, 4759.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.1f * KF_PATTERN_MULTIPLIER, 5266.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.2f * KF_PATTERN_MULTIPLIER, 5597.0f, 0.7f),
    PhysicsControl::EngineRevEntry(1.3f * KF_PATTERN_MULTIPLIER, 5379.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.4f * KF_PATTERN_MULTIPLIER, 5193.0f, 0.28f),
    PhysicsControl::EngineRevEntry(1.5f * KF_PATTERN_MULTIPLIER, 5612.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.6f * KF_PATTERN_MULTIPLIER, 6160.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.7f * KF_PATTERN_MULTIPLIER, 6729.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.8f * KF_PATTERN_MULTIPLIER, 7335.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.9f * KF_PATTERN_MULTIPLIER, 7977.0f, 0.94f),
    PhysicsControl::EngineRevEntry(2.0f * KF_PATTERN_MULTIPLIER, 7922.0f, 0.7f),
    PhysicsControl::EngineRevEntry(2.1f * KF_PATTERN_MULTIPLIER, 7648.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.2f * KF_PATTERN_MULTIPLIER, 7363.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.3f * KF_PATTERN_MULTIPLIER, 7294.0f, 0.3f),
    PhysicsControl::EngineRevEntry(2.4f * KF_PATTERN_MULTIPLIER, 7890.0f, 1.0f),
    PhysicsControl::EngineRevEntry(2.5f * KF_PATTERN_MULTIPLIER, 8600.0f, 1.0f),
    PhysicsControl::EngineRevEntry(2.6f * KF_PATTERN_MULTIPLIER, 9347.0f, 1.0f),
    PhysicsControl::EngineRevEntry(2.7f * KF_PATTERN_MULTIPLIER, 9884.0f, 0.9f),
    PhysicsControl::EngineRevEntry(2.8f * KF_PATTERN_MULTIPLIER, 9648.0f, 0.3f),
    PhysicsControl::EngineRevEntry(2.9f * KF_PATTERN_MULTIPLIER, 9380.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.0f * KF_PATTERN_MULTIPLIER, 7550.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.1f * KF_PATTERN_MULTIPLIER, 7170.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.2f * KF_PATTERN_MULTIPLIER, 5827.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.3f * KF_PATTERN_MULTIPLIER, 5105.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.4f * KF_PATTERN_MULTIPLIER, 3339.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.5f * KF_PATTERN_MULTIPLIER, 3644.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.6f * KF_PATTERN_MULTIPLIER, 2799.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.7f * KF_PATTERN_MULTIPLIER, 1847.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.8f * KF_PATTERN_MULTIPLIER, 1004.0f, 0.0f),
};

// 82F2F0A0 -- 31 points
static const PhysicsControl::EngineRevEntry KA_REV_PATTERN10[31] = {
    PhysicsControl::EngineRevEntry(0.0f, 1864.0f, 0.96f),
    PhysicsControl::EngineRevEntry(0.1f * KF_PATTERN_MULTIPLIER, 3111.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.2f * KF_PATTERN_MULTIPLIER, 4570.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.3f * KF_PATTERN_MULTIPLIER, 6211.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.4f * KF_PATTERN_MULTIPLIER, 7707.0f, 0.81f),
    PhysicsControl::EngineRevEntry(0.5f * KF_PATTERN_MULTIPLIER, 8127.0f, 0.47f),
    PhysicsControl::EngineRevEntry(0.6f * KF_PATTERN_MULTIPLIER, 8455.0f, 0.49f),
    PhysicsControl::EngineRevEntry(0.7f * KF_PATTERN_MULTIPLIER, 8571.0f, 0.38f),
    PhysicsControl::EngineRevEntry(0.8f * KF_PATTERN_MULTIPLIER, 8611.0f, 0.38f),
    PhysicsControl::EngineRevEntry(0.9f * KF_PATTERN_MULTIPLIER, 8650.0f, 0.38f),
    PhysicsControl::EngineRevEntry(1.0f * KF_PATTERN_MULTIPLIER, 8689.0f, 0.38f),
    PhysicsControl::EngineRevEntry(1.1f * KF_PATTERN_MULTIPLIER, 8731.0f, 0.38f),
    PhysicsControl::EngineRevEntry(1.2f * KF_PATTERN_MULTIPLIER, 8629.0f, 0.24f),
    PhysicsControl::EngineRevEntry(1.3f * KF_PATTERN_MULTIPLIER, 8023.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.4f * KF_PATTERN_MULTIPLIER, 7315.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.5f * KF_PATTERN_MULTIPLIER, 6590.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.6f * KF_PATTERN_MULTIPLIER, 5879.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.7f * KF_PATTERN_MULTIPLIER, 5290.0f, 0.21f),
    PhysicsControl::EngineRevEntry(1.8f * KF_PATTERN_MULTIPLIER, 6618.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.9f * KF_PATTERN_MULTIPLIER, 6547.0f, 0.16f),
    PhysicsControl::EngineRevEntry(2.0f * KF_PATTERN_MULTIPLIER, 5839.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.1f * KF_PATTERN_MULTIPLIER, 7064.0f, 0.83f),
    PhysicsControl::EngineRevEntry(2.2f * KF_PATTERN_MULTIPLIER, 7489.0f, 0.37f),
    PhysicsControl::EngineRevEntry(2.3f * KF_PATTERN_MULTIPLIER, 6814.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.4f * KF_PATTERN_MULTIPLIER, 6098.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.5f * KF_PATTERN_MULTIPLIER, 5376.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.6f * KF_PATTERN_MULTIPLIER, 3947.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.7f * KF_PATTERN_MULTIPLIER, 3227.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.8f * KF_PATTERN_MULTIPLIER, 2525.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.9f * KF_PATTERN_MULTIPLIER, 2187.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.0f * KF_PATTERN_MULTIPLIER, 1227.0f, 0.0f),
};

// 82F2F218 -- 31 points
static const PhysicsControl::EngineRevEntry KA_REV_PATTERN11[31] = {
    PhysicsControl::EngineRevEntry(0.0f, 1148.0f, 0.3f),
    PhysicsControl::EngineRevEntry(0.1f * KF_PATTERN_MULTIPLIER, 2207.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.2f * KF_PATTERN_MULTIPLIER, 3517.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.3f * KF_PATTERN_MULTIPLIER, 5035.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.4f * KF_PATTERN_MULTIPLIER, 6716.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.5f * KF_PATTERN_MULTIPLIER, 8489.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.6f * KF_PATTERN_MULTIPLIER, 9788.0f, 1.0f),
    PhysicsControl::EngineRevEntry(0.7f * KF_PATTERN_MULTIPLIER, 9508.0f, 0.16f),
    PhysicsControl::EngineRevEntry(0.8f * KF_PATTERN_MULTIPLIER, 8852.0f, 0.0f),
    PhysicsControl::EngineRevEntry(0.9f * KF_PATTERN_MULTIPLIER, 8161.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.0f * KF_PATTERN_MULTIPLIER, 7450.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.1f * KF_PATTERN_MULTIPLIER, 6733.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.2f * KF_PATTERN_MULTIPLIER, 6013.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.3f * KF_PATTERN_MULTIPLIER, 6603.0f, 0.6f),
    PhysicsControl::EngineRevEntry(1.4f * KF_PATTERN_MULTIPLIER, 8317.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.5f * KF_PATTERN_MULTIPLIER, 8107.0f, 0.16f),
    PhysicsControl::EngineRevEntry(1.6f * KF_PATTERN_MULTIPLIER, 7414.0f, 0.0f),
    PhysicsControl::EngineRevEntry(1.7f * KF_PATTERN_MULTIPLIER, 7371.0f, 0.3f),
    PhysicsControl::EngineRevEntry(1.8f * KF_PATTERN_MULTIPLIER, 9029.0f, 1.0f),
    PhysicsControl::EngineRevEntry(1.9f * KF_PATTERN_MULTIPLIER, 9892.0f, 1.0f),
    PhysicsControl::EngineRevEntry(2.0f * KF_PATTERN_MULTIPLIER, 9783.0f, 0.7f),
    PhysicsControl::EngineRevEntry(2.1f * KF_PATTERN_MULTIPLIER, 9170.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.2f * KF_PATTERN_MULTIPLIER, 8492.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.3f * KF_PATTERN_MULTIPLIER, 7793.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.4f * KF_PATTERN_MULTIPLIER, 7077.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.5f * KF_PATTERN_MULTIPLIER, 6360.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.6f * KF_PATTERN_MULTIPLIER, 5646.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.7f * KF_PATTERN_MULTIPLIER, 4927.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.8f * KF_PATTERN_MULTIPLIER, 4209.0f, 0.0f),
    PhysicsControl::EngineRevEntry(2.9f * KF_PATTERN_MULTIPLIER, 3496.0f, 0.0f),
    PhysicsControl::EngineRevEntry(3.0f * KF_PATTERN_MULTIPLIER, 2776.0f, 0.0f),
};

// unk_82F2F508 -- the six EngRevDataSet records the draw indexes (stride 16;
// {mnNumPoints, mpDataPoints, mfTime, mnCurrentPoint}, the last two 0 on disk).
static const PhysicsControl::EngRevDataSet KA_START_LINE_REV_SETS[PhysicsControl::KI_START_LINE_REV_SETS] = {
    PhysicsControl::EngRevDataSet(25, KA_REV_PATTERN5, 0.0f, 0),   // 82F2E920
    PhysicsControl::EngRevDataSet(20, KA_REV_PATTERN6, 0.0f, 0),   // 82F2EA50
    PhysicsControl::EngRevDataSet(16, KA_REV_PATTERN7, 0.0f, 0),   // 82F2EB40
    PhysicsControl::EngRevDataSet(39, KA_REV_PATTERN9, 0.0f, 0),   // 82F2EEC8
    PhysicsControl::EngRevDataSet(31, KA_REV_PATTERN10, 0.0f, 0),   // 82F2F0A0
    PhysicsControl::EngRevDataSet(31, KA_REV_PATTERN11, 0.0f, 0),   // 82F2F218
};
} // namespace

// DWARF BrnPhysicsControl.cpp:969. The time since the respawn, the blue-boost flag and the remaining boost stay unset
// (ARTIST 0x826B2918 stores nothing at +0x28, +0x52 and +0x54); the two rpm limits and the rotation are set last.
PhysicsControl::PhysicsData::PhysicsData()
    : mIsAccelerating(false)
    , mbJustShifted(false)
    , mGear(0)
    , mfDurationInGear(0.0f)
    , mUnityRpm(0.0f)
    , mNormalizedRpm(1000.0f)
    , mThrottle(0.0f)
    , mDeltaThrottle()
    , IsBoosting(false)
    , IsCrashing(false)
    , IsDeforming(false)
    , mPosition3d(rw::math::vpu::GetVector3_Zero())
    , mPosition2d(Vector2(__vspltisw(0)))
    , mVelocity3d(rw::math::vpu::GetVector3_Zero())
    , mVelocity2d(Vector2(__vspltisw(0)))
    , mVelocityMagnitude(0.0f)
    , mSpeedMPH(0.0f)
    , mAcceleration3d(rw::math::vpu::GetVector3_Zero())
    , mAcceleration2d(Vector2(__vspltisw(0)))
    , mAccelerationMagnitude(0.0f)
    , mTransform(Matrix44Affine())
    , mYaw(0.0f)
    , mSpeedMPS(0.0f)
    , mDrifting(0.0f)
{
    mfMaxRpm = 7000.0f;     // 0x820920A4
    mfIdleRpm = 997.0f;     // 0x820B1910
    mfRotation = 0.0f;
}

// DWARF BrnPhysicsControl.h:453. ARTIST 0x826C8890 stores only mpVehiclePhysicsData and runs the member
// constructors (PhysicsData, vehicleengine(0, 0), the DataPoints, EngRevDataSet, InterpolateLine): the
// controller pointers, mAttachInfo and meIntroRevingState stay unset until Attach.
PhysicsControl::PhysicsControl()
    : mpVehiclePhysicsData(0)
    , mVehicleEngineAttributes()
{
}

// ---------------------------------------------------------------------------
// ~PhysicsControl  @ 0x826AF8B0  (anchor for the X360 `vector deleting destructor').
// The observable member teardown is the base BrnEffectControl dtor chain plus the
// PhysicsData / vehicleengine sub-object destructors (compiler-synthesised); this leaf
// adds nothing. The (a2 & 1) allocator-free tail is left to the host toolchain
// (off_82FFB954 not homed here).
// ---------------------------------------------------------------------------
PhysicsControl::~PhysicsControl()
{
}

s32 PhysicsControl::GetController(s32 aiSlot)
{
    // ARTIST 0x82684388: slot 2 has no controller; any other slot streams its index (cpp:408).
    switch (aiSlot)
    {
    case 0:
        return 7;
    case 1:
        return 1;
    case 2:
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't get effect controller " << aiSlot,
                             BRN_PHYSICSCONTROL_CPP_FILE, 408);
        break;
    }
    return -1;
}

void PhysicsControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82684448: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 1:
        mpWheelControl = static_cast<BrnSound::Vehicles::Wheels::WheelControl*>(apController);
        break;
    case 7:
        mp3dCarControl = static_cast<BrnSound::Vehicles::Car3DControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_PHYSICSCONTROL_CPP_FILE, 446);
        break;
    }
}

// DWARF BrnPhysicsControl.cpp:464..:505 (locals lpVehicleState :466, lacPath :474, lacRegistryResourceName :475). ARTIST
// 0x826E35C0: both asserts (:467 / :470) fall through (no early return), the state-1 body is the two components written out
// one after the other (exhaust 1, then engine 0; PS3 :477..:498), each as GenerateEngineBundlePath into lacPath (its result is
// not passed on), LoadAsset(name, pool 6, type 1) and GenerateEngineRegistryResourceName into lacRegistryResourceName,
// LoadAsset(registry, pool 6, type 0); any other state just moves to PREPARING (0x826E3744).
void PhysicsControl::SetupLoadData()
{
    BrnSound::Vehicles::VehicleState* lpVehicleState =
        static_cast<BrnSound::Vehicles::VehicleState*>(GetStateBase());
    CGS_ASSERT_AT(lpVehicleState != 0, "lpVehicleState", BRN_PHYSICSCONTROL_CPP_FILE, 467);

    mpVehiclePhysicsData = lpVehicleState->GetVehicleData();
    CGS_ASSERT_AT(mpVehiclePhysicsData != 0, "mpVehiclePhysicsData", BRN_PHYSICSCONTROL_CPP_FILE, 470);

    if (GetStateId() == 1)
    {
        char lacPath[64];
        char lacRegistryResourceName[64];

        EngineControl::GenerateEngineBundlePath(
            GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_EXHAUST), lacPath);
        LoadAsset(GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_EXHAUST),
                  BrnSound::Logic::IResourceRequester::E_SOUND_DATA_POOL,
                  BrnSound::Logic::ResourceRegistrar::E_ATTRIBSYS);
        EngineControl::GenerateEngineRegistryResourceName(
            GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_EXHAUST), lacRegistryResourceName);
        LoadAsset(lacRegistryResourceName,
                  BrnSound::Logic::IResourceRequester::E_SOUND_DATA_POOL,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);

        EngineControl::GenerateEngineBundlePath(
            GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_ENGINE), lacPath);
        LoadAsset(GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_ENGINE),
                  BrnSound::Logic::IResourceRequester::E_SOUND_DATA_POOL,
                  BrnSound::Logic::ResourceRegistrar::E_ATTRIBSYS);
        EngineControl::GenerateEngineRegistryResourceName(
            GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_ENGINE), lacRegistryResourceName);
        LoadAsset(lacRegistryResourceName,
                  BrnSound::Logic::IResourceRequester::E_SOUND_DATA_POOL,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);
    }
    else
    {
        SetAttachState(CgsSound::Logic::EffectBase::E_ATTACH_STATE_PREPARING);
    }
}

// DWARF locals lpState :538, lpVehicleStateManager :550. ARTIST 0x826CB540: the vehicle data pointer is SetupLoadData's, not
// set again here; the state manager comes from the environment (type 1, module + 0x2958), and its assert falls through.
bool PhysicsControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())                                             // :522
        return false;

    mfOscillator = 0.0f;                                                                    // :531
    mfAngularVelocityAccumulator = 0.0f;                                                    // :532
    mVehicleEngineAttributes.ChangeWithDefault(GetEngineComponentKey(BrnSound::Vehicles::VehicleState::E_EXHAUST));   // :534
    mProcessedPhysicsData.mfTimeSinceRespawn = 0.0f;                                        // :536

    BrnSound::Vehicles::VehicleState* lpState = static_cast<BrnSound::Vehicles::VehicleState*>(GetStateBase());
    mAttachInfo = lpState->GetAttachInfo();
    SetMixerInputValue(7, 0);                                                               // :541

    if (GetStateId() == 1)                                                                  // :544
    {
        BrnSound::Vehicles::VehicleStateManager* lpVehicleStateManager =
            static_cast<BrnSound::Vehicles::VehicleStateManager*>(
                GetLogicModule()->GetEnvironment().GetStateManager(1));
        CGS_ASSERT_AT(lpVehicleStateManager != 0, "lpVehicleStateManager", BRN_PHYSICSCONTROL_CPP_FILE, 552);
        lpVehicleStateManager->AddRegistry(GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_ENGINE), false);
        lpVehicleStateManager->AddRegistry(GetEngineComponentName(BrnSound::Vehicles::VehicleState::E_EXHAUST), false);
    }

    mEngineDataSet = GetRandomEngineDataSet();                                              // :559
    meIntroRevingState = E_NIS_REVING_STATE_OFF;                                            // :560
    return true;
}

// DWARF locals lpState :585, lfUnityRpm :622, lpBoostInfo :672, krMPS2MPH :708, KF_YAW_ZERO_TOLERANCE :716, lfYaw :719,
// lNormalizedVelocity :722, lfVelocityNormalized :756, lCameraState :789, lpLogicModule :800, lpGameModeInterface :803,
// leState :805, lfDot :808. ARTIST 0x826CB710.
void PhysicsControl::UpdateParams(f32 lf32TimeStep)
{
    BrnSound::Vehicles::VehicleState* lpState = static_cast<BrnSound::Vehicles::VehicleState*>(GetStateBase());

    mProcessedPhysicsData.mTransform.Update(mpVehiclePhysicsData->mTransform);              // :588
    mProcessedPhysicsData.mfMaxRpm = lpState->GetMaxRPM();                                  // :589

    // :595: the drift value follows the raw one, by at most the two steps a frame (0x826CB7C4..0x826CB804).
    mProcessedPhysicsData.mDrifting.Update(
        (mpVehiclePhysicsData->mfAbsDriftScale - mProcessedPhysicsData.mDrifting.GetCurrent() > KF_MAX_DELTA_UP_ON_DRIFT)
            ? mProcessedPhysicsData.mDrifting.GetCurrent() + KF_MAX_DELTA_UP_ON_DRIFT
            : (mProcessedPhysicsData.mDrifting.GetCurrent() - mpVehiclePhysicsData->mfAbsDriftScale > KF_MAX_DELTA_DOWN_ON_DRIFT)
                ? mProcessedPhysicsData.mDrifting.GetCurrent() - KF_MAX_DELTA_DOWN_ON_DRIFT
                : mpVehiclePhysicsData->mfAbsDriftScale);

    mProcessedPhysicsData.mGear.Update(mpVehiclePhysicsData->mi8Gear);                      // :601
    mProcessedPhysicsData.mfDurationInGear += lf32TimeStep;                                 // :605
    if (mProcessedPhysicsData.mGear.GetCurrent() != mProcessedPhysicsData.mGear.GetPrevious())   // :606
    {
        mProcessedPhysicsData.mbJustShifted = true;
        mProcessedPhysicsData.mfDurationInGear = 0.0f;
    }
    else
    {
        mProcessedPhysicsData.mbJustShifted = false;
    }

    f32 lfUnityRpm = UnityPhysicsRpm(mpVehiclePhysicsData->mfRPM);                          // :622
    mProcessedPhysicsData.mUnityRpm.Update(lfUnityRpm);
    mProcessedPhysicsData.mNormalizedRpm.Update(lfUnityRpm * 9000.0f + 1000.0f);            // 0x8209D728 / 0x82009E10

    mProcessedPhysicsData.mSpeedMPH.Update(rw::math::vpu::Abs(mpVehiclePhysicsData->mfSpeedMPH));   // :627
    mProcessedPhysicsData.mPosition3d.Update(mpVehiclePhysicsData->mTransform.Pos());       // :633
    // The three 2d values are assigned, not updated: DWARF lists no DataPoint<Vector2>::Update here, and ARTIST's copies (0x826CB8E8) show it.
    // :635: ARTIST 0x826CB8E0..0x826CB904 builds the 2d POSITION from the linear velocity (+0x330) as well.
    mProcessedPhysicsData.mPosition2d =
        Vector2(mpVehiclePhysicsData->mLinearVelocity.X(), mpVehiclePhysicsData->mLinearVelocity.Z());
    mProcessedPhysicsData.mVelocity3d.Update(mpVehiclePhysicsData->mLinearVelocity);        // :639
    mProcessedPhysicsData.mVelocity2d =
        Vector2(mpVehiclePhysicsData->mLinearVelocity.X(), mpVehiclePhysicsData->mLinearVelocity.Z());   // :641
    mProcessedPhysicsData.mVelocityMagnitude.Update(
        rw::math::vpu::Magnitude(mProcessedPhysicsData.mVelocity3d.GetCurrent()));          // :643
    mProcessedPhysicsData.mAcceleration3d.Update(
        mProcessedPhysicsData.mVelocity3d.GetCurrent() - mProcessedPhysicsData.mVelocity3d.GetPrevious());   // :648
    mProcessedPhysicsData.mAcceleration2d =
        Vector2(mProcessedPhysicsData.mAcceleration3d.GetCurrent().X(), mProcessedPhysicsData.mAcceleration3d.GetCurrent().Z());   // :650
    if (!rw::math::fpu::IsZero(lf32TimeStep))
    {
        mProcessedPhysicsData.mAccelerationMagnitude.Update(
            (mProcessedPhysicsData.mVelocityMagnitude.GetCurrent() - mProcessedPhysicsData.mVelocityMagnitude.GetPrevious())
            / lf32TimeStep);                                                                // :654
    }

    // :659: reverse gear drives the engine from the brake.
    if (mProcessedPhysicsData.mGear.GetCurrent() != 0)
        mProcessedPhysicsData.mThrottle.Update(mpVehiclePhysicsData->mfGas);
    else
        mProcessedPhysicsData.mThrottle.Update(mpVehiclePhysicsData->mfBrake);
    mProcessedPhysicsData.mDeltaThrottle.Record(
        mProcessedPhysicsData.mThrottle.GetCurrent() - mProcessedPhysicsData.mThrottle.GetPrevious());   // :669

    const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoostInfo = lpState->GetBoostInfo();   // :672
    CGS_ASSERT_AT(lpBoostInfo != 0, "lpBoostInfo", BRN_PHYSICSCONTROL_CPP_FILE, 673);
    mProcessedPhysicsData.IsBoosting = lpBoostInfo->mbIsBoosting;                           // :674
    mProcessedPhysicsData.IsBlueBoost = lpBoostInfo->mbIsBlueMode;                          // :675
    if (rw::math::fpu::IsZero(lpBoostInfo->mfMaxBoost))                                     // :678
        mProcessedPhysicsData.mfBoostRemaining = 0.0f;
    else
        mProcessedPhysicsData.mfBoostRemaining = lpBoostInfo->mfBoostAmount / lpBoostInfo->mfMaxBoost;   // :684

    mProcessedPhysicsData.IsCrashing.Update(mpVehiclePhysicsData->mbCrashing);              // :692
    mProcessedPhysicsData.IsDeforming.Update(mpVehiclePhysicsData->mbStartedDeforming);     // :695
    if (mProcessedPhysicsData.mThrottle.GetCurrent() > 0.15f)                               // :698, 0x82004E58
        mProcessedPhysicsData.mIsAccelerating.Update(true);
    else
        mProcessedPhysicsData.mIsAccelerating.Update(false);

    const f32 krMPS2MPH = 2.2369363f;                                                       // :708; ARTIST multiplies by 0x8200D4DC
    mProcessedPhysicsData.mSpeedMPS.Update(mProcessedPhysicsData.mSpeedMPH.GetCurrent() / krMPS2MPH);   // :712

    // The slip angle in degrees between the car's At axis and the way it travels, folded onto [0, 90].
    static float KF_YAW_ZERO_TOLERANCE = 0.15f;                                             // :716, 0x82F2FD2C
    f32 lfYaw = 0.0f;                                                                       // :719
    if (!rw::math::vpu::IsZero(mProcessedPhysicsData.mVelocityMagnitude.GetCurrent(), KF_YAW_ZERO_TOLERANCE))   // :720
    {
        Vector3 lNormalizedVelocity = rw::math::vpu::Normalize(mpVehiclePhysicsData->mLinearVelocity);   // :722
        lfYaw = rw::math::vpu::Dot(mpVehiclePhysicsData->mTransform.At(), lNormalizedVelocity);
        lfYaw = rw::math::vpu::ACos(lfYaw);
        lfYaw = rw::math::vpu::RadToDeg(lfYaw);
        if (lfYaw > 90.0f)                                                                  // :732
            lfYaw = 180.0f - lfYaw;
    }
    mProcessedPhysicsData.mYaw.Update(lfYaw);                                               // :735

    if (mProcessedPhysicsData.IsCrashing.HasChangedTo(false))
        mProcessedPhysicsData.mfTimeSinceRespawn = 0.0f;                                    // :742
    if (!mProcessedPhysicsData.IsCrashing.GetCurrent())                                     // :746
        mProcessedPhysicsData.mfTimeSinceRespawn += lf32TimeStep;

    SetMixerInputValue(7, 0x7FFF);                                                          // :754

    f32 lfVelocityNormalized;                                                               // :756
    lfVelocityNormalized = rw::math::vpu::Clamp(mProcessedPhysicsData.mSpeedMPH.GetCurrent(), 0.0f, 5.0f) / 5.0f;
    SetMixerInputValue(0, static_cast<s32>(lfVelocityNormalized * 32767.0f));               // :758
    lfVelocityNormalized = rw::math::vpu::Clamp(mProcessedPhysicsData.mSpeedMPH.GetCurrent(), 0.0f, 30.0f) / 30.0f;
    SetMixerInputValue(1, static_cast<s32>(lfVelocityNormalized * 32767.0f));               // :761
    lfVelocityNormalized = rw::math::vpu::Clamp(mProcessedPhysicsData.mSpeedMPH.GetCurrent(), 0.0f, 80.0f) / 80.0f;
    SetMixerInputValue(2, static_cast<s32>(lfVelocityNormalized * 32767.0f));               // :764
    lfVelocityNormalized = rw::math::vpu::Clamp(mProcessedPhysicsData.mSpeedMPH.GetCurrent(), 0.0f, 150.0f) / 150.0f;
    SetMixerInputValue(3, static_cast<s32>(lfVelocityNormalized * 32767.0f));               // :767

    SetMixerInputValue(4, mpVehiclePhysicsData->mbCrashing ? 0x7FFF : 0);                   // :769
    SetMixerInputValue(5, lpState->GetCollisionOccured());                                  // :772
    if (lpState->GetCollisionOccured())                                                     // :773
        lpState->SetCollisionOccured(false);

    if (mpVehiclePhysicsData->mbIsDriveable)                                                // :775
        SetMixerInputValue(8, 0x7FFF);
    else
        SetMixerInputValue(8, 0);

    // The engine gain of the camera in use: full for the bumper camera while racing, none in the first two mode states,
    // otherwise rising as the camera comes round to face the car.
    const BrnDirector::Camera::CameraState& lCameraState =                                  // :789
        GetBrnLogicModule()->GetBrnInputStructure()->GetDirectorCamera()->GetState();
    if (lCameraState.IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_BUMPER_CAM) &&
        lCameraState.IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_RACING_GAMEPLAY_CAMERA))   // :790
    {
        mProcessedPhysicsData.mfRotation = 1.0f;                                            // :793
        SetMixerInputValue(6, 0x7FFF);                                                      // :795
    }
    else
    {
        BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();            // :800
        CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_PHYSICSCONTROL_CPP_FILE, 801);
        const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =   // :803
            lpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
        CGS_ASSERT_AT(lpGameModeInterface != 0, "lpGameModeInterface", BRN_PHYSICSCONTROL_CPP_FILE, 804);
        BrnGameState::GameStateModuleIO::EGameModeState leState = lpGameModeInterface->GetCurrentState()->GetGameModeState();   // :805
        f32 lfDot = 0.0f;                                                                   // :808
        if (leState == 1 || leState == 0)                                                   // :809
        {
            mProcessedPhysicsData.mfRotation = 0.0f;                                        // :811
        }
        else
        {
            lfDot = rw::math::vpu::Dot(mProcessedPhysicsData.mTransform.GetCurrent().At(),
                GetBrnLogicModule()->GetBrnInputStructure()->GetDirectorCamera()->GetTransform().At());   // :816
            lfDot = 1.0f - lfDot;                                                           // :818
            lfDot = lfDot * 0.5f;                                                           // :819
            lfDot = rw::math::vpu::Clamp(lfDot, 0.0f, 1.0f);
            mProcessedPhysicsData.mfRotation = lfDot;                                       // :821
            lfDot *= 32767.0f;
        }
        SetMixerInputValue(6, static_cast<s32>(lfDot));                                     // :825
    }

    UpdateCollisionPassbys(lf32TimeStep);                                                   // :830
    UpdateFx(lf32TimeStep);                                                                 // :831
    UpdateStartLineReving(lf32TimeStep);                                                    // :832
}

// DWARF BrnPhysicsControl.cpp:940, local lfUnityRpm :943. The rpm between idle and maximum, mapped through the car's
// PhysicsRpmMap spline; both ends clamped (ARTIST 0x826B2860).
f32 PhysicsControl::UnityPhysicsRpm(f32 lfPhysicsRPM) const
{
    f32 lfUnityRpm = rw::math::fpu::Clamp((lfPhysicsRPM - mProcessedPhysicsData.mfIdleRpm) /
                                              (mProcessedPhysicsData.mfMaxRpm - mProcessedPhysicsData.mfIdleRpm), 0.0f, 1.0f);
    lfUnityRpm = CgsSound::Utils::GetValueFromSpline(lfUnityRpm, mVehicleEngineAttributes.PhysicsRpmMap());   // :950
    return rw::math::fpu::Clamp(lfUnityRpm, 0.0f, 1.0f);                                    // :954
}

// DWARF BrnPhysicsControl.cpp:1093 liRandom. ARTIST 0x82684510: one LCG step of the sound module's generator picks one of the
// six patterns (0x82F2F508, stride 16).
PhysicsControl::EngRevDataSet PhysicsControl::GetRandomEngineDataSet() const
{
    s32 liRandom = GetBrnLogicModule()->GetRandomGenerator().RandomInt(0, KI_START_LINE_REV_SETS - 1);
    return KA_START_LINE_REV_SETS[liRandom];
}

// DWARF locals lfAngularVelocityMagnitude :875, KF_MIN_TIME_OFF_GROUND :885, KF_MIN_VELOCITY :886, lpPassMgr :895,
// lPassby :899. ARTIST 0x826B2628: a rolling car posts a collision passby each time the sine of its accumulated roll rises
// through zero, once it has been off the ground long enough.
void PhysicsControl::UpdateCollisionPassbys(f32 lf32TimeStep)
{
    f32 lfAngularVelocityMagnitude = rw::math::vpu::Magnitude(mpVehiclePhysicsData->mAngularVelocity);   // :875
    mfAngularVelocityAccumulator = mfAngularVelocityAccumulator.GetCurrent() + lfAngularVelocityMagnitude * lf32TimeStep;   // :876
    mfOscillator = rw::math::fpu::Sin(mfAngularVelocityAccumulator.GetCurrent() * 2.0f);

    if (KI_DEBUG_ROLL_INFO_VERBOSE != 0)                                                    // :879
    {
        BrnSound::Debug::DebugComponent::mLogCombined
            << "Mag: " << lfAngularVelocityMagnitude
            << "\tAngularAcc: " << mfAngularVelocityAccumulator
            << "\tOsc: " << mfOscillator << "\t\n";
    }

    static f32 KF_MIN_TIME_OFF_GROUND = 0.5f;                                               // :885, 0x82F2FD04
    static f32 KF_MIN_VELOCITY = 0.25f;                                                     // :886, 0x82F2FD08
    if (lfAngularVelocityMagnitude > KF_MIN_VELOCITY
        && mpWheelControl->GetTimeInAir() > KF_MIN_TIME_OFF_GROUND
        && rw::math::fpu::Sgn<float>(mfOscillator.GetCurrent()) > 0.0f
        && rw::math::fpu::Sgn<float>(mfOscillator.GetPrevious()) < 0.0f)                    // :890
    {
        BrnSound::Logic::Passby::PassbyStateManager* lpPassMgr =                            // :895
            static_cast<BrnSound::Logic::Passby::PassbyStateManager*>(
                GetLogicModule()->GetEnvironment().GetStateManager(4));
        BrnSound::Logic::Passby::PassbyStateManager::Passby lPassby(                        // :899
            mp3dCarControl, lfAngularVelocityMagnitude, AttribSys::Enums::ePassbyTypes::Collision, false, 1.0f);
        lpPassMgr->PostPassby(lPassby);                                                     // :901
    }
}

// DWARF locals lpLogicModule :1006, lpGameModeInterface :1009, leState :1011, lEngineRevEntry :1035 and :1048,
// lfUnityRpm / lfNomalized :1050 / :1051 and :1062 / :1063. ARTIST 0x826CC0C0. Before a race starts the car plays one of
// the authored rev patterns, then its rpm ramps back to the live one.
void PhysicsControl::UpdateStartLineReving(f32 lf32TimeStep)
{
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_PHYSICSCONTROL_CPP_FILE, 1007);
    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =
        lpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
    CGS_ASSERT_AT(lpGameModeInterface != 0, "lpGameModeInterface", BRN_PHYSICSCONTROL_CPP_FILE, 1010);
    BrnGameState::GameStateModuleIO::EGameModeState leState = lpGameModeInterface->GetCurrentState()->GetGameModeState();

    switch (meIntroRevingState)                                                             // :1013
    {
    case E_NIS_REVING_STATE_OFF:
        meIntroRevingState = E_NIS_REVING_STATE_OFF;
        if (leState == 1 || leState == 0)                                                   // :1018
        {
            meIntroRevingState = E_NIS_REVING_STATE_STARTLINE;
            mEngineDataSet = GetRandomEngineDataSet();                                      // :1022
        }
        break;

    case E_NIS_REVING_STATE_STARTLINE:
    {
        meIntroRevingState = E_NIS_REVING_STATE_STARTLINE;
        if (mEngineDataSet.IsFinished())                                                    // :1030
            mEngineDataSet = GetRandomEngineDataSet();
        EngineRevEntry lEngineRevEntry = mEngineDataSet.GetEntry(lf32TimeStep);             // :1035

        // The live values this frame's update pushed are taken back before the pattern's go in.
        mProcessedPhysicsData.mThrottle.Update(mProcessedPhysicsData.mThrottle.GetPrevious());             // :1038
        mProcessedPhysicsData.mNormalizedRpm.Update(mProcessedPhysicsData.mNormalizedRpm.GetPrevious());   // :1039
        mProcessedPhysicsData.mThrottle = lEngineRevEntry.mfThrottle;
        mProcessedPhysicsData.mDeltaThrottle.Flush(
            mProcessedPhysicsData.mThrottle.GetCurrent() - mProcessedPhysicsData.mThrottle.GetPrevious());   // :1042
        mProcessedPhysicsData.mNormalizedRpm = lEngineRevEntry.mfRpm;
        mProcessedPhysicsData.mGear.Flush(1);

        if (!(leState == 1 || leState == 0))                                                // :1046
        {
            EngineRevEntry lEngineRevEntry = mEngineDataSet.GetEntry(lf32TimeStep);         // :1048
            f32 lfUnityRpm = UnityPhysicsRpm(GetRawPhysicsData()->mfRPM);                   // :1050
            f32 lfNomalized = lfUnityRpm * 9000.0f + 1000.0f;                               // :1051
            mEngineStartLineRPM.Initialize(lEngineRevEntry.mfRpm, lfNomalized, KF_ENGINE_REVING_RESUME_TIME,
                                           CgsSound::Utils::Curve::E_EQ_PWR_SQ);            // :1053
            meIntroRevingState = E_NIS_REVING_STATE_RESUMING;
        }
        break;
    }

    case E_NIS_REVING_STATE_RESUMING:
        if (!mEngineStartLineRPM.IsFinished())                                              // :1060
        {
            f32 lfUnityRpm = UnityPhysicsRpm(GetRawPhysicsData()->mfRPM);                   // :1062
            f32 lfNomalized = lfUnityRpm * 9000.0f + 1000.0f;                               // :1063
            mEngineStartLineRPM.Update(lf32TimeStep, lfNomalized);                          // :1065
            mProcessedPhysicsData.mNormalizedRpm.Update(mProcessedPhysicsData.mNormalizedRpm.GetPrevious());
            mProcessedPhysicsData.mNormalizedRpm = mEngineStartLineRPM.GetValueFloat();
        }
        else
        {
            meIntroRevingState = E_NIS_REVING_STATE_OFF;
        }
        break;
    }
}

void PhysicsControl::ProcessUpdate()
{
}

// ---------------------------------------------------------------------------
// PhysicsControl::GetEngineComponentKey  @ 0x82682D10
//   Attribute::Key GetEngineComponentKey(VehicleState::EEngineComponentType)
//
//   assert mpVehicleState != 0
//   return mpVehicleState->GetEngineComponentKey(type)
// The console body inlines VehicleState::GetEngineComponentKey: the key array is
// VehicleState's mEngineComponentKey at byte +0x510 with 8-byte element stride
// ((type + 0xA2) * 8 == +0x510 + type*8) and the looked-up key is asserted
// non-zero. Since the wave-5 (2026-08-25) VehicleState reconciliation the walk is
// BY NAME inside VehicleState::GetEngineComponentKey (BrnVehicleState.cpp),
// including the non-zero guard; this forwarder keeps only its own null assert.
// ---------------------------------------------------------------------------
u64 PhysicsControl::GetEngineComponentKey(
    BrnSound::Vehicles::VehicleState::EEngineComponentType aeComponentType )
{
    const BrnSound::Vehicles::VehicleState* lpVehicleState =
        static_cast<const BrnSound::Vehicles::VehicleState*>(GetStateBase());
    CGS_ASSERT_AT(lpVehicleState != 0, "lpVehicleState",
        "..\\..\\..\\GameSource\\Sound/Vehicles/Engines/BrnPhysicsControl.h", 446 /* ARTIST 0x82682D3C */);
    return lpVehicleState->GetEngineComponentKey(aeComponentType);
}

// ---------------------------------------------------------------------------
// PhysicsControl::GetStaticTypeInfo()  @ 0x82684368  (IDA-truncated "BrnSound::Vehicle")
//
//   lis   r11, unk_82F2F578@ha
//   addi  r3,  r11, unk_82F2F578@l   ; r3 = &sTypeInfo (the rodata descriptor)
//   blr
//
// Returns PhysicsControl's per-class static RTTI descriptor. The 2-instruction
// &unk_X; blr shape is the committed per-class GetStaticTypeInfo() accessor form
// (ExplosionState::GetStaticTypeInfo @ 0x82689198) -- a function-local static,
// aggregate-initialised ClassTypeInfo<EffectControl>.
//
// FLAG (confidence medium): ObjectID is unrecovered (the per-leaf registration
// static-init that would seed it was not exported) -> seeded 0 per the in-tree
// placeholder convention; baseTypeInfo (EffectControl RTTI chain) and createObject
// are DEFERRED (un-homed) -> nullptr. typeName "PhysicsControl" is inferred from the
// class identity / the adjacent GetTypeName @ 0x82684378 tag (not proven in-scope,
// mirrors the ExplosionState precedent's inferred-typeName flag).
// ---------------------------------------------------------------------------
// ARTIST 0x82F2F578: {0x10000, "PhysicsControl", BrnEffectControl, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> PhysicsControl::sTypeInfo(
    65536, "PhysicsControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &PhysicsControl::CreateObject);

// ARTIST 0x826CB4E0: the effect factory hook, allocated through the sound MemBase under the
// descriptor's type name (permanent when allocator != 0).
CgsSound::Logic::EffectControl* PhysicsControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) PhysicsControl();
    else
        return new (sTypeInfo.typeName, true) PhysicsControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* PhysicsControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

// ARTIST 0x82684368 (lis / addi / blr: &sTypeInfo) and 0x82684378 (lwz 4(&sTypeInfo): the descriptor's type name).
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* PhysicsControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* PhysicsControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound

#undef CGS_ARTIST_FILE_BRNSOUNDLOGICMODULE_H
#undef CGS_ARTIST_FILE
