// ARTIST's constant block gives the order (0x82085380..0x82085510): the resource names, the rwmath constants, the text tables, then
// 0.85, 15.0 and the network accuracies. The accuracies are named before MAX_FLOAT: 0x8257CA88 and 0x8257F360 address both from 0x82085510.
#include "GameShared/GameClasses/Development/CgsStrStream.h"                                      // 0x82085380
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"                                // 0x820853D4
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"                                              // 0x820853E0
#include "GameShared/GameClasses/Network/Time/CgsTimeManager.h"                                   // 0x82085500
#include "GameSource/Network/Parameters/BrnNetworkCarDeformAmount.h"                              // 0x82085504
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"   // 0x82085508
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"                                       // 0x8208550C
#include "GameSource/Network/Messages/BrnUpdateMessage.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (UpdateMessage validity guards)
#include "rw/math/vpu/vector3_operation.h"          // Magnitude / Normalize / Min / Max
// Order from ARTIST's network message unity (0x82CD12C8..0x82CD1380). They come before this file's own constants: ARTIST's
// block 0x82085618..0x8208563B is followed at once by BrnPlayerFinishedRoundMessage.cpp's (0x8208563C).
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"                          // 0x820855D0
#include "GameSource/PhysicsConstants.h"                                                          // KF_GRAVITY, 0x820855E0
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"          // 0x820855E4
#include "GameSource/Network/BrnNetworkManager.h"                                                 // the traffic tweak constants, 0x820855F0
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h"                        // the joint stress limits, 0x82085610
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Messages/BrnUpdateMessage.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::UpdateData::operator=   @ 0x82579CD0
//   called by: BrnNetwork::UpdateMessage::PrepareForSend, BrnNetwork::UpdateMessage::operator=
//
// Memberwise copy assignment of a per-frame car update payload. The X360 emits the copy
// store-for-store in declared-member order: the two u16 frame counters (lhz/sth), then the
// 64-byte Matrix44Affine + the two 16-byte Vector3 velocities as six vector loads/stores
// (lvx128/stvx128 over base+0x10 with strides 0/0x10/0x20/0x30, then +0x50, +0x60), then the
// three control floats (lfs/stfs), the two status words (lwz/stw), and the eight trailing
// bool flags (lbz/stb). Reproduced here as plain named-member assignments; the aggregate
// vector/matrix members copy as 16-byte units exactly as the SIMD load/store pairs do.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Messages/BrnUpdateMessage.h".

namespace BrnNetwork
{
    // The update message type id.
    const s32 KI_UPDATE_MESSAGE_TYPE = 11;

    // The packing ranges, in the names, values and order of DWARF BrnUpdateMessage.cpp:30..:74
    // (the unity CU lists the same floats in this order, ARTIST's block 0x82085618..0x8208563B:
    // 135, 63, -1, 1, 0, 1, 0, 1, 0.99). The two packed translation bounds (+-20000 / +-2000)
    // have no constant in DWARF: they are Set() literals in the two functions below.
    const int32_t KI_MAX_FRAME_COUNT = 65534;
    const int32_t KI_MIN_FRAME_COUNT = 0;

    const int32_t KI_MATRIX_ROLL_BITS  = 10;
    const int32_t KI_MATRIX_PITCH_BITS = 11;
    const int32_t KI_MATRIX_YAW_BITS   = 10;

    const int32_t KI_POSITIONX_BITS = 20;
    const int32_t KI_POSITIONY_BITS = 20;
    const int32_t KI_POSITIONZ_BITS = 20;

    const int32_t KI_VECTOR_YAW_BITS   = 8;
    const int32_t KI_VECTOR_PITCH_BITS = 8;

    const f32     KF_MAX_LINEAR_SPEED  = 135.0f;
    const int32_t KI_LINEAR_SPEED_BITS = 8;

    const f32     KF_MAX_ANGULAR_SPEED  = 63.0f;
    const int32_t KI_ANGULAR_SPEED_BITS = 8;

    const f32     KF_MIN_STEERING  = -1.0f;
    const f32     KF_MAX_STEERING  = 1.0f;
    const int32_t KI_STEERING_BITS = 5;

    const f32     KF_MIN_ACCELERATION  = 0.0f;
    const f32     KF_MAX_ACCELERATION  = 1.0f;
    const int32_t KI_ACCELERATION_BITS = 4;

    const f32     KF_MIN_BRAKING  = 0.0f;
    const f32     KF_MAX_BRAKING  = 1.0f;
    const int32_t KI_BRAKING_BITS = 3;

    const f32 KF_ROUNDING_ERROR_SAFETY_RATIO_FOR_SPEED = 0.99000001f;

    // BrnNetwork::UpdateMessage::Construct (identical code to AggressiveDrivingMessage's):
    // only the message base fields are reset.
    void UpdateMessage::Construct()
    {
        CgsNetwork::Message::Construct();
    }

    // Take a new update unless the previous one has not been sent yet: copy the payload,
    // pull either velocity that would not pack back inside its range, clamp the position
    // to the packed bounds, then stamp the message for the payload's send frame. The locals
    // are DWARF's (BrnUpdateMessage.cpp:112 lMinPosition / :113 lMaxPosition, each filled by
    // Vector3::Set); the 133.65 / 62.37 thresholds are KF_MAX_*_SPEED times the rounding
    // ratio, folded to literals (ARTIST 0x820861A4 / 0x820861A0).
    // Remaining difference (98.5, 812 B = ARTIST): three constant loads differ by their
    // displacement only. ARTIST addresses the constant block from &KF_MAX_ANGULAR_SPEED
    // (addi r8,r10,0x561c at 0x8257D724), the XDK from &KF_MAX_LINEAR_SPEED.
    void UpdateMessage::PrepareForSend(UpdateData* lpUpdateData)
    {
        if (IsMessageValid())
        {
            return;
        }

        mUpdateData = *lpUpdateData;

        if (rw::math::vpu::Magnitude(mUpdateData.mLinearVelocity) >=
            KF_MAX_LINEAR_SPEED * KF_ROUNDING_ERROR_SAFETY_RATIO_FOR_SPEED)
        {
            const Vector3 lUnit = rw::math::vpu::Normalize(mUpdateData.mLinearVelocity);
            {
                const Vector3 lAggregateValue =
                    (lUnit * KF_MAX_LINEAR_SPEED) * KF_ROUNDING_ERROR_SAFETY_RATIO_FOR_SPEED;
                mUpdateData.mLinearVelocity = lAggregateValue;
            }
        }

        if (rw::math::vpu::Magnitude(mUpdateData.mAngularVelocity) >=
            KF_MAX_ANGULAR_SPEED * KF_ROUNDING_ERROR_SAFETY_RATIO_FOR_SPEED)
        {
            const Vector3 lUnit = rw::math::vpu::Normalize(mUpdateData.mAngularVelocity);
            {
                const Vector3 lAggregateValue =
                    (lUnit * KF_MAX_ANGULAR_SPEED) * KF_ROUNDING_ERROR_SAFETY_RATIO_FOR_SPEED;
                mUpdateData.mAngularVelocity = lAggregateValue;
            }
        }

        Vector3 lMinPosition;
        Vector3 lMaxPosition;
        lMinPosition.Set(-20000.0f, -2000.0f, -20000.0f);
        lMaxPosition.Set(20000.0f, 2000.0f, 20000.0f);
        mUpdateData.mMatrix.wAxis = rw::math::vpu::Max(rw::math::vpu::Min(mUpdateData.mMatrix.wAxis, lMaxPosition),
                                                       lMinPosition);

        CgsNetwork::Message::PrepareForSend(KI_UPDATE_MESSAGE_TYPE, mUpdateData.mu16SentFrame);
        CGS_ASSERT_AT(!IsReliable(),
            "!IsReliable()",
            CGS_ARTIST_FILE, 151 /* ARTIST 0x8257D96C */);
    }

    UpdateData& UpdateData::operator=(const UpdateData& lOther)
    {
        mu16SentFrame              = lOther.mu16SentFrame;              // +0x00 (lhz/sth 0)
        mu16FramesSinceStart       = lOther.mu16FramesSinceStart;       // +0x02 (lhz/sth 2)

        mMatrix                    = lOther.mMatrix;                    // +0x10 (4x lvx/stvx, 64B)
        mLinearVelocity            = lOther.mLinearVelocity;           // +0x50 (lvx/stvx)
        mAngularVelocity           = lOther.mAngularVelocity;          // +0x60 (lvx/stvx)

        mfSteering                 = lOther.mfSteering;                // +0x70 (lfs/stfs)
        mfAcceleration             = lOther.mfAcceleration;            // +0x74 (lfs/stfs)
        mfBraking                  = lOther.mfBraking;                 // +0x78 (lfs/stfs)

        meCameraStatus             = lOther.meCameraStatus;            // +0x7C (lwz/stw)
        meHeadsetStatus            = lOther.meHeadsetStatus;           // +0x80 (lwz/stw)

        mbIsBoosting               = lOther.mbIsBoosting;              // +0x84 (lbz/stb)
        mbIsCrashing               = lOther.mbIsCrashing;              // +0x85 (lbz/stb)
        mbIsFreeBurnLobby          = lOther.mbIsFreeBurnLobby;         // +0x86 (lbz/stb)
        mbIsRoundNumberOdd         = lOther.mbIsRoundNumberOdd;        // +0x87 (lbz/stb)
        mbIsEliminated             = lOther.mbIsEliminated;           // +0x88 (lbz/stb)
        mbSnap                     = lOther.mbSnap;                    // +0x89 (lbz/stb)
        mbIsInCarSelect            = lOther.mbIsInCarSelect;          // +0x8A (lbz/stb)
        mbReceivingPlayerCrashedUs = lOther.mbReceivingPlayerCrashedUs; // +0x8B (lbz/stb)

        return *this;
    }

    // The base status first, then the matrix, both velocities, the three controls, the two
    // frame counters, the two statuses (through int copies written back at the end) and
    // the eight flags, in the console's order; every field status is OR-accumulated.
    // The locals are exactly DWARF's (BrnUpdateMessage.cpp:197 lMinPosition, :198 lMaxPosition,
    // :199 liCameraStatus, :200 liHeadsetStatus, :202 lxResult; Vector3::Set twice).
    // Remaining difference (96.2, 736 B = ARTIST): the three constant loads differ by their
    // displacement only. ARTIST addresses the constant block from &KF_MIN_STEERING
    // (addi r30,r11,0x5620 at 0x82579E50), the XDK from &KF_MAX_LINEAR_SPEED.
    CgsNetwork::PackOrUnpackResult UpdateMessage::PackOrUnpack()
    {
        rw::math::vpu::Vector3 lMinPosition;
        rw::math::vpu::Vector3 lMaxPosition;
        s32 liCameraStatus;
        s32 liHeadsetStatus;
        CgsNetwork::PackOrUnpackResult lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack();

        lMinPosition.Set(-20000.0f, -2000.0f, -20000.0f);
        lMaxPosition.Set(20000.0f, 2000.0f, 20000.0f);
        liCameraStatus  = static_cast<s32>(mUpdateData.meCameraStatus);
        liHeadsetStatus = mUpdateData.meHeadsetStatus;

        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mMatrix,
                                                  KI_MATRIX_ROLL_BITS, KI_MATRIX_PITCH_BITS, KI_MATRIX_YAW_BITS,
                                                  lMinPosition, lMaxPosition,
                                                  KI_POSITIONX_BITS, KI_POSITIONY_BITS,
                                                  KI_POSITIONZ_BITS) | lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mLinearVelocity,
                                                  KI_VECTOR_YAW_BITS, KI_VECTOR_PITCH_BITS,
                                                  KF_MAX_LINEAR_SPEED,
                                                  KI_LINEAR_SPEED_BITS) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mAngularVelocity,
                                                  KI_VECTOR_YAW_BITS, KI_VECTOR_PITCH_BITS,
                                                  KF_MAX_ANGULAR_SPEED,
                                                  KI_ANGULAR_SPEED_BITS) | lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mfSteering,
                                                 KF_MIN_STEERING, KF_MAX_STEERING,
                                                 KI_STEERING_BITS) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mfAcceleration,
                                                 KF_MIN_ACCELERATION, KF_MAX_ACCELERATION,
                                                 KI_ACCELERATION_BITS) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mfBraking,
                                                 KF_MIN_BRAKING, KF_MAX_BRAKING,
                                                 KI_BRAKING_BITS) | lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mu16SentFrame, KI_MIN_FRAME_COUNT, KI_MAX_FRAME_COUNT) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mu16FramesSinceStart, KI_MIN_FRAME_COUNT, KI_MAX_FRAME_COUNT) | lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack(&liCameraStatus, 0, 4) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&liHeadsetStatus, 0, 3) | lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbIsBoosting) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbIsCrashing) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbSnap) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbIsRoundNumberOdd) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbIsFreeBurnLobby) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbIsEliminated) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbIsInCarSelect) | lxResult;
        lxResult = CgsNetwork::Message::PackOrUnpack(&mUpdateData.mbReceivingPlayerCrashedUs) | lxResult;

        mUpdateData.meCameraStatus  = static_cast<ECameraStatus>(liCameraStatus);
        mUpdateData.meHeadsetStatus = liHeadsetStatus;
        return lxResult;
    }

    // BrnNetwork::UpdateMessage::operator=  @ 0x82588CE8
    //   (BrnNetwork::BrnNetworkPlayer::RemoveBufferedMessage)
    // Memberwise copy of the CgsNetwork::Message base scalar fields (NOT the vptr at +0x00),
    // matching the asm store widths exactly: the lifecycle word + the four bitstream cursor
    // words (lwz/stw +0x04..+0x14), the three status bytes (lbz/stb +0x18/+0x19/+0x1A), the
    // frame halfword (lhz/sth +0x1C), then the embedded UpdateData payload via its own
    // operator= (UpdateData::operator=(this+0x20, lOther+0x20)).
    UpdateMessage& UpdateMessage::operator=(const UpdateMessage& lOther)
    {
        mePackOrUnpack     = lOther.mePackOrUnpack;       // +0x04 (lwz/stw)
        mBitstream         = lOther.mBitstream;           // +0x08..+0x14 (four word copies)
        mu8GameID          = lOther.mu8GameID;            // +0x18 (lbz/stb)
        mx8Flags           = lOther.mx8Flags;             // +0x19 (lbz/stb)
        mi8Type            = lOther.mi8Type;              // +0x1A (lbz/stb)
        mu16Frame          = lOther.mu16Frame;            // +0x1C (lhz/sth)

        mUpdateData        = lOther.mUpdateData;          // +0x20 (UpdateData::operator=)
        return *this;
    }

    // Size a representative message: identity rotation with a zero translation row, zero
    // velocities, controls, statuses and flags, and a zero frames-since-start (the sent
    // frame is left as is), then pack through the base.
    s32 UpdateMessage::GetPackedMessageSize()
    {
        mUpdateData.mMatrix.SetIdentity();
        mUpdateData.mu16FramesSinceStart = 0;
        mUpdateData.mfSteering           = 0.0f;
        mUpdateData.mfAcceleration       = 0.0f;
        mUpdateData.mfBraking            = 0.0f;
        mUpdateData.mLinearVelocity.SetZero();
        mUpdateData.mAngularVelocity.SetZero();
        mUpdateData.mbIsBoosting                = false;
        mUpdateData.mbIsCrashing                = false;
        mUpdateData.mbSnap                      = false;
        mUpdateData.mbIsEliminated              = false;
        mUpdateData.mbIsFreeBurnLobby           = false;
        mUpdateData.mbIsRoundNumberOdd          = false;
        mUpdateData.mbIsInCarSelect             = false;
        mUpdateData.mbReceivingPlayerCrashedUs  = false;
        mUpdateData.meCameraStatus              = E_CAMERA_STATUS_NONE;
        mUpdateData.meHeadsetStatus             = 0;
        return CgsNetwork::Message::GetPackedMessageSize();
    }
} // namespace BrnNetwork
