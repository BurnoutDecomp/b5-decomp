#ifndef GAMESOURCE_DIRECTOR_BRN_REPLAY_DIRECTOR_H
#define GAMESOURCE_DIRECTOR_BRN_REPLAY_DIRECTOR_H

#include <cstddef>
#include "GameSource/Director/Camera/Camera.h"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourGameplayExternal.h"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourGameplayBumper.h"
#include "GameSource/Director/Camera/Utils/BrnCamera2DRotationController.h"
#include "GameSource/Director/Camera/Utils/BrnCameraSphericalRotationController.h"
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"
#include "GameSource/Director/Utils/BrnDirectorVehicleTracker.h"
#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"
#include "GameSource/Director/DirectorModule/BrnDirectorInputOutput.h"

namespace BrnDirector
{
// The recorded replay frame the three frame methods read (BrnReplays::DirectorSerialiser's 384-byte static layout:
// KI_STATIC_LAYOUT_SIZE). PROVISIONAL NAME: no DWARF/PS3/SDK name found for the type (ARTIST's asserts call the
// parameter `lpDirectorSerialiserFrame`). Searched again: the DWARF dump declares no DirectorSerialiser and no
// ReplayDirector (only its sibling channels' layouts: BrnReplays::DirectorBridgeStaticLayout, GameModuleStaticLayout
// and RaceCarStaticLayout), and the PS3 DecFIGS export names and the recovered PS3 symbol tables hold none of the
// three identifiers. The members are the ones ARTIST reads, at its offsets: the camera image the
// serialiser writes (+0x000), the car asset's attribute key (+0x160, named by the assert text at 0x8200AED0), and the
// three scalars FillInSharedInfo copies into the shared info (the temp-boost responder's parametric time through
// SineLerp, the speed ratio and the last handbrake time).
struct DirectorSerialiserFrame
{
    Camera::Camera mCamera;                   // +0x000 (0x160)
    u64            mCarBaseAssetAttribsKey;   // +0x160
    u8             maUnread168[4];            // +0x168 (not read by the director)
    f32            mfTempBoostParametricTime; // +0x16C (0x82250D00: SineLerp(0, 1, t) -> mfTempFOVBoostAmount)
    f32            mfSpeedRatio;              // +0x170
    f32            mfLastHandbrakeTime;       // +0x174
    u8             maUnread178[8];            // +0x178 (not read by the director)
};

// ARTIST 827E2020 and 82250558/8225BD28/8225C298 establish these actual
// contained objects. Member names describe the native roles; an original
// ReplayDirector DWARF declaration is absent in the PS3 reference build.
class ReplayDirector
{
public:
    ReplayDirector();

    // The three frame methods (ARTIST 0x82250558 / 0x8225BD28 / 0x8225C298; bodies in BrnReplayDirector.cpp).
    void FillInSharedInfo(Camera::BehaviourSharedInfo& lrSharedInfo,
                          Camera::CollisionPolicySharedInfo& lrPolicyInfo,
                          const DirectorSerialiserFrame* lpDirectorSerialiserFrame,
                          const DirectorInputOutput* lpIO);
    void PreSceneQueryUpdate(const DirectorSerialiserFrame* lpDirectorSerialiserFrame,
                             const DirectorInputOutput* lpIO);
    void Update(const DirectorSerialiserFrame* lpDirectorSerialiserFrame,
                const DirectorInputOutput* lpIO);

    Camera::Camera mExternalCamera;                              //0000
    Camera::Camera mBumperCamera;                                //0160
    CgsGraphics::Camera mGraphicsCamera;                         //02C0
    Camera::Camera mLastCamera;                                  //0430
    Camera::BehaviourGameplayExternal::Parameters mExternalParameters; //0590
    Camera::BehaviourGameplayBumper::Parameters mBumperParameters; //0640
    Camera::BehaviourGameplayExternal mExternalBehaviour;        //0690
    Camera::BehaviourGameplayBumper mBumperBehaviour;            //1200
    Camera::Utils::Camera2DRotationController mRotationController; //1A30
    Camera::Utils::CameraSphericalRotationController mSphericalRotationController; //1A60
    Matrix44Affine mSceneSpace;                                  //1A90
    Matrix44Affine mCameraSceneSpace;                            //1AD0
    AllVehicleData mAllVehicleData;                              //1B10
    GameState mGameState;                                        //1C50
    VehicleTracker mVehicleTracker;                              //1E50
    CgsNumeric::Random mRandom;                                  //2100
    DebugLog mDebugLog;                                          //2130
    DebugPrinter mDebugPrinter;                                  //2790
    ICE::CameraSpaceHandler mCameraSpaceHandler;                 //27C0
    s32 miCameraType;                                            //29D0
    u8 mbStartedThisFrame;                                       //29D4
};

#if defined(D_PLATFORM_X360)
CGS_STATIC_ASSERT((sizeof(DirectorSerialiserFrame) == 0x180), "native DirectorSerialiserFrame extent");
CGS_STATIC_ASSERT((offsetof(DirectorSerialiserFrame, mCarBaseAssetAttribsKey) == 0x160), "native frame key");
CGS_STATIC_ASSERT((offsetof(DirectorSerialiserFrame, mfLastHandbrakeTime) == 0x174), "native frame handbrake time");
CGS_STATIC_ASSERT((sizeof(ReplayDirector) == 0x29E0), "native ReplayDirector extent");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mExternalCamera) == 0x0), "native ReplayDirector mExternalCamera");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mBumperCamera) == 0x160), "native ReplayDirector mBumperCamera");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mGraphicsCamera) == 0x2C0), "native ReplayDirector mGraphicsCamera");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mLastCamera) == 0x430), "native ReplayDirector mLastCamera");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mExternalParameters) == 0x590), "native ReplayDirector mExternalParameters");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mBumperParameters) == 0x640), "native ReplayDirector mBumperParameters");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mExternalBehaviour) == 0x690), "native ReplayDirector mExternalBehaviour");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mBumperBehaviour) == 0x1200), "native ReplayDirector mBumperBehaviour");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mRotationController) == 0x1A30), "native ReplayDirector mRotationController");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mSphericalRotationController) == 0x1A60), "native ReplayDirector mSphericalRotationController");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mSceneSpace) == 0x1A90), "native ReplayDirector mSceneSpace");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mCameraSceneSpace) == 0x1AD0), "native ReplayDirector mCameraSceneSpace");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mAllVehicleData) == 0x1B10), "native ReplayDirector mAllVehicleData");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mGameState) == 0x1C50), "native ReplayDirector mGameState");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mVehicleTracker) == 0x1E50), "native ReplayDirector mVehicleTracker");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mRandom) == 0x2100), "native ReplayDirector mRandom");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mDebugLog) == 0x2130), "native ReplayDirector mDebugLog");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mDebugPrinter) == 0x2790), "native ReplayDirector mDebugPrinter");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mCameraSpaceHandler) == 0x27C0), "native ReplayDirector mCameraSpaceHandler");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, miCameraType) == 0x29D0), "native ReplayDirector miCameraType");
CGS_STATIC_ASSERT((offsetof(ReplayDirector, mbStartedThisFrame) == 0x29D4), "native ReplayDirector mbStartedThisFrame");
#endif
}

#endif
