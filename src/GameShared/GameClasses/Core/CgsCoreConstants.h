#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"   // VecFloat (KVF_MPH_TO_MPS)
#include "SDKs/EATech/include/rw/math/vpu/vector3.h"     // Vector3 (K_V3D_ZERO)

// CgsCoreConstants.h - the engine's shared unit and vector constants (DWARF namespace CgsCore,
// defined in CgsCoreConstants.cpp). Grown by attestation: only the constants an X360 body is
// shown to read from their own storage are declared here.
namespace CgsCore
{
    // CgsCoreConstants.h:40 (defined CgsCoreConstants.cpp:35). ARTIST storage 0x83018100 (.bss), filled by the dynamic initialiser
    // 0x82C6CE40: Vector3(0.0f, 0.0f, 0.0f) (lfs 0x82001CC0, three stfs, the w word stored through its own address, lvx / stvx).
    // Read by AboveCarRenderer::RenderBankingScores 0x8245C284 (lvx128 v0 from 0x83018100, stored to the banking score's world position).
    extern const rw::math::vpu::Vector3 K_V3D_ZERO;

    // CgsCoreConstants.h:58 (defined CgsCoreConstants.cpp:53). ARTIST storage 0x82F31928 ==
    // 0x3EE4E26D (0.44704f): one mile per hour in metres per second. Dynamic initialisers read
    // it from memory, e.g. BoostStrategy::KF_ONCOMING_MINSPEED's at 0x82C4C108.
    extern const f32 KF_MPH_TO_MPS;

    // CgsCoreConstants.cpp:51 (DWARF): KF_MPH_TO_MPS is derived from it.
    extern const f32 KF_MILES_TO_METRES;

    // CgsCoreConstants.h (defined CgsCoreConstants.cpp:54). ARTIST storage 0x830180B0 (.bss),
    // filled by the dynamic initialiser 0x82C6D0C0: 1.0f / KF_MPH_TO_MPS read from memory
    // (lfs 0x82001C98; lfs 0x82F31928; fdivs; stfs). Read by e.g. ResetOnTrackDebugComponent::
    // RenderHUD 0x82778928.
    extern const f32 KF_MPS_TO_MPH;

    // CgsCoreConstants.h:72 (defined CgsCoreConstants.cpp:68). ARTIST storage 0x83017FE0 (.bss), filled by the dynamic
    // initialiser 0x82C6D160: a splat of KF_MPH_TO_MPS read from memory (lvlx 0x82F31928; vspltw; stvx), which is what
    // VecFloat(const float&) compiles to. Read by VehicleAttribs::SetupAttribs 0x825F4CD8 (0x825F5190, vmulfp128).
    extern const rw::math::vpu::VecFloat KVF_MPH_TO_MPS;
}
