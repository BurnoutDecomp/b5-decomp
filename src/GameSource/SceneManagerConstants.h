#pragma once

// CgsSceneManager's game-side sizes and defaults (DWARF SceneManagerConstants.h, namespace CgsSceneManager). Grown by need:
// the default padding below; the queue and pool sizes stay with their users.

#include "types.hpp"
#include "rw/math/vpu/types.h"

namespace CgsSceneManager
{
    // DWARF :73. LegacySrc gives the expression; ARTIST 0x82C4C630 stores 0.0f (0x82001CC0) in x/y/z and integer 0 in w.
    static const rw::math::vpu::Vector3 K_DEFAULT_PADDING = rw::math::vpu::Vector3(0.0f, 0.0f, 0.0f);

    // DWARF :77 / :78 (values from its _compile lists). The scene manager's unit holds both words, 0x820F25D4 and 0x820F25D8.
    const f32 KF_DEFAULT_MIN_PADDING = 0.1f;
    const f32 KF_DEFAULT_MAX_PADDING = 2.0f;
}
