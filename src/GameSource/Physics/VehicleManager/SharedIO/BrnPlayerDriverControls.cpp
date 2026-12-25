// BrnPhysics::Vehicle::BrnPlayerDriverControls ledger TU.
//
// GetAftertouchValues (0x825B2E88) is header-inline (BrnVehicleDriverControls.h); BrnNetworkDriverControls::Clear, whose class
// shares that header, is bodied here.
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"

namespace BrnPhysics
{
namespace Vehicle
{
    // No vehicle and nothing to merge, every control and sensor at rest (the boost speed scale
    // at 1), every button up except the toggle (not written), the transform rows (1,0,0,0)
    // (0,1,0,0) (0,0,1,0) with a zero translation row, no velocity, no catch-up time, no
    // crasher, and neither snap nor crash.
    void BrnNetworkDriverControls::Clear()
    {
        BrnPlayerDriverControls::Clear();
        mTransform.SetIdentity();
        mLinearVelocity.SetZero();
        mAngularVelocity.SetZero();
        mfCatchupTime         = 0.0f;
        meCrasherRaceCarIndex = -1;
        mbSnap                = false;
        mbCrash               = false;
    }
}
}
