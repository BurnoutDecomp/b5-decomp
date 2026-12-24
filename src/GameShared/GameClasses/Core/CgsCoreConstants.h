#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"   // VecFloat
#include "SDKs/EATech/include/rw/math/vpu/vector3.h"     // Vector3
#include "rw/math/vpu/types.h"                          // Vector2, Vector4

// CgsCoreConstants.h - the engine's shared unit and vector constants (DWARF namespace CgsCore, CgsCoreConstants.cpp:25-76, defined there).
// The addresses are ARTIST storage.
namespace CgsCore
{
    extern const rw::math::vpu::Vector2 K_V2D_XAXIS;
    extern const rw::math::vpu::Vector2 K_V2D_YAXIS;
    extern const rw::math::vpu::Vector2 K_V2D_ZERO;   // 0x83018110. Read by AboveCarRenderer::RecvEvent (0x824544D8).
    extern const rw::math::vpu::Vector2 K_V2D_ONE;
    extern const rw::math::vpu::Vector2 K_V2D_MIN;
    extern const rw::math::vpu::Vector2 K_V2D_MAX;

    extern const rw::math::vpu::Vector3 K_V3D_XAXIS;
    extern const rw::math::vpu::Vector3 K_V3D_YAXIS;   // 0x83017FA0. Read by BehaviourAftertouchCrash::Update (0x82228158).
    extern const rw::math::vpu::Vector3 K_V3D_ZAXIS;
    extern const rw::math::vpu::Vector3 K_V3D_ZERO;   // 0x83018100. Read by AboveCarRenderer::RenderBankingScores (0x8245C284).
    extern const rw::math::vpu::Vector3 K_V3D_ONE;
    extern const rw::math::vpu::Vector3 K_V3D_MIN;
    extern const rw::math::vpu::Vector3 K_V3D_MAX;

    extern const rw::math::vpu::Vector4 K_V4D_XAXIS;
    extern const rw::math::vpu::Vector4 K_V4D_YAXIS;
    extern const rw::math::vpu::Vector4 K_V4D_ZAXIS;
    extern const rw::math::vpu::Vector4 K_V4D_WAXIS;
    extern const rw::math::vpu::Vector4 K_V4D_ZERO;
    extern const rw::math::vpu::Vector4 K_V4D_ONE;
    extern const rw::math::vpu::Vector4 K_V4D_MIN;
    extern const rw::math::vpu::Vector4 K_V4D_MAX;

    extern const f32 KF_YARDS_TO_METRES;
    extern const f32 KF_METRES_TO_YARDS;
    extern const f32 KF_MILES_TO_METRES;
    extern const f32 KF_METRES_TO_MILES;
    extern const f32 KF_MPH_TO_MPS;   // 0x82F31928, 0.44704f. Dynamic initialisers read it from memory, e.g. 0x82C4C108.
    extern const f32 KF_MPS_TO_MPH;   // 0x830180B0. Read by e.g. ResetOnTrackDebugComponent::RenderHUD (0x82778928).
    extern const f32 KF_KM_TO_METRES;
    extern const f32 KF_METRES_TO_KM;
    extern const f32 KF_PI;
    extern const f32 KF_HALF_PI;
    extern const f32 KF_TWO_PI;
    extern const f32 KF_SMALL_FLOAT;
    extern const f32 KF_MAX_FLOAT;

    extern const rw::math::vpu::VecFloat KVF_YARDS_TO_METRES;
    extern const rw::math::vpu::VecFloat KVF_METRES_TO_YARDS;
    extern const rw::math::vpu::VecFloat KVF_MILES_TO_METRES;
    extern const rw::math::vpu::VecFloat KVF_METRES_TO_MILES;
    extern const rw::math::vpu::VecFloat KVF_MPH_TO_MPS;   // 0x83017FE0. Read by VehicleAttribs::SetupAttribs (0x825F5190).
    extern const rw::math::vpu::VecFloat KVF_MPS_TO_MPH;   // 0x83018040. Read by VehiclePhysics::SetCrashing (0x825FD088).
    extern const rw::math::vpu::VecFloat KVF_KM_TO_METRES;
    extern const rw::math::vpu::VecFloat KVF_METRES_TO_KM;
    extern const rw::math::vpu::VecFloat KVF_PI;
    extern const rw::math::vpu::VecFloat KVF_HALF_PI;   // 0x830180F0. Read by FrustrumCollisionResolver::GetHeightAboveTraffic (0x821F9098).
    extern const rw::math::vpu::VecFloat KVF_TWO_PI;
    extern const rw::math::vpu::VecFloat KVF_SMALL_FLOAT;
    extern const rw::math::vpu::VecFloat KVF_MAX_FLOAT;
}
