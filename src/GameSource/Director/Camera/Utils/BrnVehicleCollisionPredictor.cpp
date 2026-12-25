#include "GameSource/Director/Camera/Utils/BrnVehicleCollisionPredictor.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"                         // TestInfiniteLineEllipsoid
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"                               // AllVehicleData
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficDirectorInterfaces.h"   // TrafficDirectorEntity
#include "rw/math/vpu/vector3_operation.h"                                                      // NormalizeReturnMagnitude / Dot

// ============================================================================
// BrnDirector::Camera::Utils::VehicleCollisionPredictor::Update @ 0x822230D8 (DWARF BrnVehicleCollisionPredictor.cpp:71).
//
// VisibilityCollisionPolicy::ProcessSceneQueryResults @0x82224530 calls it every frame (0x822245F8). For every traffic record
// it asks whether the camera's line, through its position and along its velocity relative to that vehicle, meets the vehicle's
// ellipsoid (the record's transform and half extents). A hit sets the flag and stores the time to reach the vehicle: the last
// hit's, the console keeps no minimum. lTimestep is never read.
// ============================================================================

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{

void VehicleCollisionPredictor::Update(const AllVehicleData& lAllVehicleData, VecFloat lTimestep, Vector3 lPosition,
                                       Vector3 lVelocity)
{
    const CgsContainers::Array<BrnTraffic::BrnTrafficIO::TrafficDirectorEntity, 32u>& lTraffic = *lAllVehicleData.GetTraffic();   // :74
    u32 luLoop;                                                         // :75
    mbHasPredictedCollision = false;

    const VecFloat lFive(5.0f);                                         // :79

    for (luLoop = 0; luLoop < lTraffic.GetLength(); ++luLoop)           // :81
    {
        const Vector3 lVelocityToVehicle  = lVelocity - lTraffic.GetItem(luLoop).mVelocity;   // :83
        // Nothing reads it: ARTIST keeps only its GetItem call (0x82223210).
        const Vector3 lVelocityToTraffic5 = lTraffic.GetItem(luLoop).mVelocity * lFive;       // :84
        const Vector3 lHalfExtents        = lTraffic.GetItem(luLoop).mHalfExtents;            // :86

        CgsGeometric::Ellipsoid lEllipsoid;                             // :89
        lEllipsoid.Set(lTraffic.GetItem(luLoop).mLocalTransform, lHalfExtents);

        // ARTIST branches on the test itself (0x82223724..0x82223734); with DWARF's bool the XDK makes the value first (one `nor`).
        const bool lbIntersection = CgsGeometric::TestInfiniteLineEllipsoid(lEllipsoid, lPosition, lVelocityToVehicle).GetBool();   // :91
        if (lbIntersection)
        {
            Vector3  lPositionToVehicleNormalised;                      // :98
            VecFloat lDistance;                                         // :99
            lDistance = rw::math::vpu::NormalizeReturnMagnitude(lTraffic.GetItem(luLoop).mLocalTransform.GetW() - lPosition, lPositionToVehicleNormalised);
            const f32 lfTimeToIntersection = lDistance / rw::math::vpu::Dot(lVelocityToVehicle, lPositionToVehicleNormalised);   // :100
            mbHasPredictedCollision = true;
            mSoonestPredictedCollision.mfTimeUntilCollision = lfTimeToIntersection;
        }
    }
}

}
}
}
