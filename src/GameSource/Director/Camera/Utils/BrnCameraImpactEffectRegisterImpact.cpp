// ============================================================================
// GameSource/Director/Camera/Utils/BrnCameraImpactEffectRegisterImpact.cpp
//
// ⭐ A PARTFILE of Camera/Utils/BrnCameraImpactEffect.cpp, carrying ONE body:
//     BrnDirector::Camera::Utils::CameraImpactEffect::RegisterImpact  @0x821F3648
//
// SAME SPLIT, SAME REASON as Camera/Utils/BrnCameraShakeUpdate.cpp (2026-08-02), which carved
// CameraShake::Update out of BrnCameraShake.cpp: the parent TU also carries the three explicit
// `Parameters::Serialise<S>` instantiations, and DebugMenuSerialiser /
// TextFileWriteSerialiser / TextFileReadSerialiser are NOT on the exe source list, so mounting
// the parent to reach this one function opens serialiser externals to close one impact one --
// "three unresolved opened to close one", exactly what BrnCameraShake.cpp's own mount note
// records. Split out, the mount cost is zero: this file's only dependency is its own header.
//
// WHO NEEDS IT: ImpactShakeController::Update (Behaviours/BehaviourBystanderCamImpactControllers.cpp),
// which ArbStateCrashing::ApplySlomoAndShake @0x8224F8D8 drives every frame of a crash. Before
// this split it was the ONE unresolved external in the whole link.
//
// The class's other two bodies, Construct and Update, are in BrnCameraShakeUpdate.cpp with the rest of
// BrnCameraShake.cpp (the PS3 line table puts Update at BrnCameraShake.cpp:182..:190).
// ============================================================================

#include "GameSource/Director/Camera/Utils/BrnCameraImpactEffect.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// CameraImpactEffect::RegisterImpact is inline in BrnCameraImpactEffect.h (DWARF BrnCameraShake.h:221).
