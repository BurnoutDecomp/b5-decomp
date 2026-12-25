#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

// The assignment (ARTIST 0x8270BF70) is the compiler's own: the queue's AddEvent emits it.
namespace BrnPhysics
{
namespace Vehicle
{
#define CGS_ARTIST_EVENT_FILE "..\\..\\..\\GameSource\\Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"

    // BrnPhysics::Vehicle::CreateArticulatedTrafficEvent::GetCreateCabEvent  @ 0x825B3030
    // Projects the CAB half of an articulated-traffic event onto a CreatePhysicalTrafficEvent.
    // Field-for-field copy (the X360 body coalesces adjacent fields into ld/std and VMX lvx128/
    // stvx128 16-byte block copies): the cab VolumeInstanceId, the cab transform/velocity/angular-
    // velocity, the cab asset-attrib key and model handle, the shared traffic type, mbIsCab=true and
    // the cab CgsID. mCrasherID (out+0x8) is deliberately NOT written -- left as the caller supplied it.
    void CreateArticulatedTrafficEvent::GetCreateCabEvent( CreatePhysicalTrafficEvent* lpCreateCabEvent ) const
    {
        CGS_ASSERT_AT( lpCreateCabEvent != 0, "lpCreateCabEvent != NULL", CGS_ARTIST_EVENT_FILE, 477 );

        lpCreateCabEvent->mVolumeInstanceID  = mVolumeInstanceID_Cab;
        lpCreateCabEvent->mInitialTransform  = mInitialTransform_Cab;
        lpCreateCabEvent->mInitialVelocity   = mInitialVelocity_Cab;
        lpCreateCabEvent->mAngularVelocity   = mAngularVelocity_Cab;
        lpCreateCabEvent->mCarAssetAttribKey = mAssetAttribKey_Cab;
        lpCreateCabEvent->mModelHandle       = mModelHandle_Cab;
        lpCreateCabEvent->meTrafficType      = meTrafficType;
        lpCreateCabEvent->mCgsID             = mCgsId_Cab;
        lpCreateCabEvent->mbIsCab            = true;
    }

    // BrnPhysics::Vehicle::CreateArticulatedTrafficEvent::GetCreateTrailerEvent  @ 0x825B3108
    // As GetCreateCabEvent, but projects the TRAILER half: the trailer VolumeInstanceId/transform/
    // velocities/attrib-key/model-handle and CgsID, the shared traffic type, and mbIsCab=false.
    // mCrasherID (out+0x8) is again left unwritten.
    void CreateArticulatedTrafficEvent::GetCreateTrailerEvent( CreatePhysicalTrafficEvent* lpCreateTrailerEvent ) const
    {
        CGS_ASSERT_AT( lpCreateTrailerEvent != 0, "lpCreateTrailerEvent != NULL", CGS_ARTIST_EVENT_FILE, 496 );

        lpCreateTrailerEvent->mVolumeInstanceID  = mVolumeInstanceID_Trailer;
        lpCreateTrailerEvent->mInitialTransform  = mInitialTransform_Trailer;
        lpCreateTrailerEvent->mInitialVelocity   = mInitialVelocity_Trailer;
        lpCreateTrailerEvent->mAngularVelocity   = mAngularVelocity_Trailer;
        lpCreateTrailerEvent->mCarAssetAttribKey = mAssetAttribKey_Trailer;
        lpCreateTrailerEvent->mModelHandle       = mModelHandle_Trailer;
        lpCreateTrailerEvent->meTrafficType      = meTrafficType;
        lpCreateTrailerEvent->mCgsID             = mCgsId_Trailer;
        lpCreateTrailerEvent->mbIsCab            = false;
    }
}
}
