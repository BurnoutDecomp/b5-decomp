// ============================================================================
// GameSource/Director/Camera/BrnDepthOfField.cpp
//
// Compilation home for the members DWARF defines in BrnDepthOfField.cpp (:37 Construct,
// :45 Clear, :60 Interpolate). Every other DepthOfField member (the three SetParams
// overloads, the band getters, SetBlurriness) is inline in BrnDepthOfField.h.
// ============================================================================
#include "GameSource/Director/Camera/BrnDepthOfField.h"

namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// BrnDirector::Camera::DepthOfField::Construct (DWARF BrnDepthOfField.cpp:37)
//
// Default-initialise the focus band. INLINED on the X360: both director-camera
// bring-up paths (Camera::Construct @0x82255E68 and Camera::Clear @0x8223CE70)
// emit the same five raw stfs into the DOF block at camera +0x124..+0x134 --
// flt_82004014(0.1) / flt_82004744(0.2) / flt_82004740(0.3) / flt_8200473C(0.4)
// / 0.0 -- with NO SetParams range asserts, so this is a plain default-init.
// ----------------------------------------------------------------------------
void DepthOfField::Construct()
{
    mfFocusStartDistanceMeters        = 0.1f;   // +0x00
    mfPerfectFocusStartDistanceMeters = 0.2f;   // +0x04
    mfPerfectFocusEndDistanceMeters   = 0.3f;   // +0x08
    mfFocusEndDistanceMeters          = 0.4f;   // +0x0C
    mfBlurriness                      = 0.0f;   // +0x10
}

// DWARF BrnDepthOfField.cpp:60, expanded in CameraInterpolationController::Update (0x82251674..0x822516F8).
DepthOfField DepthOfField::Interpolate(const DepthOfField& lFrom, const DepthOfField& lTo, f32 lfParametric0To1)
{
    DepthOfField lTemp;
    lTemp.mfFocusStartDistanceMeters        = lFrom.mfFocusStartDistanceMeters + (lTo.mfFocusStartDistanceMeters - lFrom.mfFocusStartDistanceMeters) * lfParametric0To1;
    lTemp.mfPerfectFocusStartDistanceMeters = lFrom.mfPerfectFocusStartDistanceMeters + (lTo.mfPerfectFocusStartDistanceMeters - lFrom.mfPerfectFocusStartDistanceMeters) * lfParametric0To1;
    lTemp.mfPerfectFocusEndDistanceMeters   = lFrom.mfPerfectFocusEndDistanceMeters + (lTo.mfPerfectFocusEndDistanceMeters - lFrom.mfPerfectFocusEndDistanceMeters) * lfParametric0To1;
    lTemp.mfFocusEndDistanceMeters          = lFrom.mfFocusEndDistanceMeters + (lTo.mfFocusEndDistanceMeters - lFrom.mfFocusEndDistanceMeters) * lfParametric0To1;
    lTemp.mfBlurriness                      = lFrom.mfBlurriness + (lTo.mfBlurriness - lFrom.mfBlurriness) * lfParametric0To1;
    return lTemp;
}

} // namespace Camera
} // namespace BrnDirector
