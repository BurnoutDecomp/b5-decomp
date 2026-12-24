#include "GameShared/GameClasses/Core/CgsCoreConstants.h"

#include <rw/math/fpu/constants.h>   // MIN_FLOAT 0x820DB560, MAX_FLOAT 0x820DB564

// CgsCoreConstants.cpp:25-76 (DWARF), one definition per line in its order. ARTIST registers the 21 vectors, KF_MPS_TO_MPH and the
// 13 VecFloats at CRT slots 0x82CD2BE8..0x82CD2C70 (initialisers 0x82C6CC20..0x82C6D260) in the same order.

const rw::math::vpu::Vector2 CgsCore::K_V2D_XAXIS(1.0f, 0.0f);
const rw::math::vpu::Vector2 CgsCore::K_V2D_YAXIS(0.0f, 1.0f);
const rw::math::vpu::Vector2 CgsCore::K_V2D_ZERO(0.0f, 0.0f);
const rw::math::vpu::Vector2 CgsCore::K_V2D_ONE(1.0f, 1.0f);
const rw::math::vpu::Vector2 CgsCore::K_V2D_MIN(rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT);
const rw::math::vpu::Vector2 CgsCore::K_V2D_MAX(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);

const rw::math::vpu::Vector3 CgsCore::K_V3D_XAXIS(1.0f, 0.0f, 0.0f);
const rw::math::vpu::Vector3 CgsCore::K_V3D_YAXIS(0.0f, 1.0f, 0.0f);
const rw::math::vpu::Vector3 CgsCore::K_V3D_ZAXIS(0.0f, 0.0f, 1.0f);
const rw::math::vpu::Vector3 CgsCore::K_V3D_ZERO(0.0f, 0.0f, 0.0f);
const rw::math::vpu::Vector3 CgsCore::K_V3D_ONE(1.0f, 1.0f, 1.0f);
const rw::math::vpu::Vector3 CgsCore::K_V3D_MIN(rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT);
const rw::math::vpu::Vector3 CgsCore::K_V3D_MAX(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);

const rw::math::vpu::Vector4 CgsCore::K_V4D_XAXIS(1.0f, 0.0f, 0.0f, 0.0f);
const rw::math::vpu::Vector4 CgsCore::K_V4D_YAXIS(0.0f, 1.0f, 0.0f, 0.0f);
const rw::math::vpu::Vector4 CgsCore::K_V4D_ZAXIS(0.0f, 0.0f, 1.0f, 0.0f);
const rw::math::vpu::Vector4 CgsCore::K_V4D_WAXIS(0.0f, 0.0f, 0.0f, 1.0f);
const rw::math::vpu::Vector4 CgsCore::K_V4D_ZERO(0.0f, 0.0f, 0.0f, 0.0f);
const rw::math::vpu::Vector4 CgsCore::K_V4D_ONE(1.0f, 1.0f, 1.0f, 1.0f);
const rw::math::vpu::Vector4 CgsCore::K_V4D_MIN(rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT);
const rw::math::vpu::Vector4 CgsCore::K_V4D_MAX(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);

// Constants at 0x820DB5A4..0x820DB5C4; those computed from another constant live in .data at 0x82F31928..0x82F31930, KF_MPS_TO_MPH in .bss.
const f32 CgsCore::KF_YARDS_TO_METRES = 0.9144f;                                    // 0x820DB5A4
const f32 CgsCore::KF_METRES_TO_YARDS = 1.0936133f;                                 // 0x820DB5A8
const f32 CgsCore::KF_MILES_TO_METRES = 1609.344f;                                  // 0x820DB5AC
const f32 CgsCore::KF_METRES_TO_MILES = 0.000621371f;                               // 0x820DB5B0
const f32 CgsCore::KF_MPH_TO_MPS = CgsCore::KF_MILES_TO_METRES / (60.0f * 60.0f);   // 0x82F31928
const f32 CgsCore::KF_MPS_TO_MPH = 1.0f / CgsCore::KF_MPH_TO_MPS;                   // 0x830180B0, set at 0x82C6D0C0
const f32 CgsCore::KF_KM_TO_METRES = 1000.0f;                                       // 0x820DB5B4
const f32 CgsCore::KF_METRES_TO_KM = 0.001f;                                        // 0x820DB5B8
const f32 CgsCore::KF_PI = 3.14159265f;                                             // 0x820DB5BC
const f32 CgsCore::KF_HALF_PI = CgsCore::KF_PI * 0.5f;                              // 0x82F3192C
const f32 CgsCore::KF_TWO_PI = CgsCore::KF_PI * 2.0f;                               // 0x82F31930
const f32 CgsCore::KF_SMALL_FLOAT = 1.52587890625e-05f;                               // 0x820DB5C0
const f32 CgsCore::KF_MAX_FLOAT = 3.402823466e+38f;                                 // 0x820DB5C4

const rw::math::vpu::VecFloat CgsCore::KVF_YARDS_TO_METRES(CgsCore::KF_YARDS_TO_METRES);
const rw::math::vpu::VecFloat CgsCore::KVF_METRES_TO_YARDS(CgsCore::KF_METRES_TO_YARDS);
const rw::math::vpu::VecFloat CgsCore::KVF_MILES_TO_METRES(CgsCore::KF_MILES_TO_METRES);
const rw::math::vpu::VecFloat CgsCore::KVF_METRES_TO_MILES(CgsCore::KF_METRES_TO_MILES);
const rw::math::vpu::VecFloat CgsCore::KVF_MPH_TO_MPS(CgsCore::KF_MPH_TO_MPS);
const rw::math::vpu::VecFloat CgsCore::KVF_MPS_TO_MPH(CgsCore::KF_MPS_TO_MPH);
const rw::math::vpu::VecFloat CgsCore::KVF_KM_TO_METRES(CgsCore::KF_KM_TO_METRES);
const rw::math::vpu::VecFloat CgsCore::KVF_METRES_TO_KM(CgsCore::KF_METRES_TO_KM);
const rw::math::vpu::VecFloat CgsCore::KVF_PI(CgsCore::KF_PI);
const rw::math::vpu::VecFloat CgsCore::KVF_HALF_PI(CgsCore::KF_HALF_PI);
const rw::math::vpu::VecFloat CgsCore::KVF_TWO_PI(CgsCore::KF_TWO_PI);
const rw::math::vpu::VecFloat CgsCore::KVF_SMALL_FLOAT(CgsCore::KF_SMALL_FLOAT);
const rw::math::vpu::VecFloat CgsCore::KVF_MAX_FLOAT(CgsCore::KF_MAX_FLOAT);
