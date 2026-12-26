#pragma once

#include "types.hpp"
#include "rw/math/vpu/types.h"

// The debris constants of DWARF BrnDebrisRenderer.cpp:42..:69. ARTIST holds them twice: in the effects unit (_cinit slots
// 0x82CD0314..0x82CD0324) and, with the same values in the same order, in the object of the debris job (0x82CD3D10..0x82CD3D20),
// so both sources take them from one place. The header's name is ours.
namespace BrnParticle
{
namespace Native
{
    // :42..:50, in the image in this order at 0x8200DD38..0x8200DD50.
    const f32 krDebrisLifetimeMin = 7.0f;
    const f32 krDebrisLifetimeMax = 10.0f;
    const f32 krRunningAt60LifetimeScale = 0.2f;
    const f32 krDebrisFadeOutDuration = 0.8f;
    const f32 kfMinNumberBounces = 2.0f;
    const f32 kfMaxNumberBounces = 5.0f;
    const f32 KF_DEBRIS_DEFAULT_DRAG_RESISTANCE = 0.8f;

    // :47 kvGravity -- thunk 0x82C4AB70: (0, -9.8, 0, 0), -9.8 = 0x82013FC8 (0xC11CCCCD). unk_82FABA70, no reader.
    const rw::math::vpu::Vector3 kvGravity(0.0f, -9.8f, 0.0f);

    // :48 kvDebrisBounciness (the name and the anonymous namespace below are the ledger's, kept until both are renamed
    // together) -- thunk 0x82C4ABB0, unk_82FAB900. The bounce-damping base every preset scales. Per-axis: the debris
    // keeps 70% of its horizontal speed and 60% of its vertical speed across a bounce.
    namespace
    {
        const rw::math::vpu::Vector3 KV_DEBRIS_BOUNCINESS(0.7f, 0.6f, 0.7f);
    }

    // :59 thunk 0x82C4ABF0 (unk_82FAB8F0): four stores of krRunningAt60LifetimeScale (:42, 0.2 = 0x8200DD40).
    // RenderDebrisArray reads it.
    const rw::math::vpu::Vector4 K_VECTOR4_LIFETIME_60HZ_SCALE(krRunningAt60LifetimeScale, krRunningAt60LifetimeScale,
                                                               krRunningAt60LifetimeScale, krRunningAt60LifetimeScale);

    // :64 thunk 0x82C4AC20 (unk_82FAB910): the four full lifetimes, KAF_DEBRIS_LIFETIMES (:51), loaded as
    // 0x820054D0 / 0x82013FD0 / 0x82013FCC / 0x82004A20 (7, 9.000000954, 7.999999046, 10). RenderDebrisArray reads it.
    const rw::math::vpu::Vector4 K_VECTOR4_DEBRIS_LIFETIMES(krDebrisLifetimeMin, 9.000000953674316f, 7.999999046325684f, krDebrisLifetimeMax);

    // :69 thunk 0x82C4AC68 (unk_82FAB8E0): 0.5 / 0x82004D04 / 0x82005548 / 0x82009BA0 = (0.5, 1.5, 2.5, 3.5).
    const rw::math::vpu::Vector4 K_VECTOR4_INITIALINDICES(0.5f, 1.5f, 2.5f, 3.5f);
}
}
