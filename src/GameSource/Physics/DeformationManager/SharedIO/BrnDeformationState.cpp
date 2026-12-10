#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include <cstddef>   // offsetof

// X360-attested shape (CarState::GetSensor): 80-byte per-sensor stride and the count byte
// at console +0x6A4.
CGS_STATIC_ASSERT((sizeof(BrnPhysics::Deformation::CarSensorState) == 0x50), "CarSensorState stride 80");
CGS_STATIC_ASSERT((offsetof(BrnPhysics::Deformation::CarState, mu8NumSensors) == 0x6A4), "mu8NumSensors @ +0x6A4");

// BrnPhysics::Deformation::CarState::GetSensor @ 0x825B3678 is header-inline (BrnDeformationState.h:62,
// DWARF `const SensorState* GetSensor(uint8_t) const`): its body lives in the class.
