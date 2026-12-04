#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT_AT (GetCamera)
#include "GameShared/GameClasses/Graphics/CgsCamera.h"   // CgsGraphics::Camera
#include "rw/math/vpu/types.h"                         // rw::math::vpu::Vector3

// Environment-map (reflection cube) support. Reconstructed from the DecFIGS DWARF
// (BrnEnvironmentMap.h). Only the cube-face enum is reconstructed so far - it is shared
// by the renderer's per-frame shader constants (env-map view/projection per face); the
// BrnGraphics::EnvironmentMap manager class is reconstructed when reached.
namespace BrnGraphics
{
    enum EEnvironmentMapFace
    {
        E_FACE_POSITIVE_X = 0,
        E_FACE_NEGATIVE_X = 1,
        E_FACE_POSITIVE_Y = 2,
        E_FACE_NEGATIVE_Y = 3,
        E_FACE_POSITIVE_Z = 4,
        E_FACE_NEGATIVE_Z = 5,
        E_FACE_NUM        = 6,
    };

    // ------------------------------------------------------------------------
    // BrnGraphics::EnvironmentMap -- the reflection-cube camera manager
    // (PROMOTED 2026-07-24 from the BrnEnvironmentMap.cpp-local declaration: the
    // WorldModule fleet embed needs the complete type; bodies stay in the .cpp).
    // X360: Construct @0x827B40D0; embedded in WorldModule @+6168096, in the
    // renderer module, and destructed by WorldModule::Destruct @0x827BD0F0.
    // ------------------------------------------------------------------------
    struct EnvironmentMap
    {
        void Construct();
        // WorldModule::Prepare stage 13. Bodied in the .cpp -- it stamps the four
        // env-map face constants (aspect / far / near / fov) onto all six face cameras.
        bool Prepare();
        bool Release();
        void Update(rw::math::vpu::Vector3 lCameraPosition);
        // Destruct: the X360 tears the cameras down; declared for the WorldModule
        // consumer, bodied in the .cpp.
        void Destruct();

        // DWARF BrnEnvironmentMap.h:78, header-inline: WorldModule::GenerateFrustumQueries inlines it
        // twice (0x827DB0E0 / 0x827DB13C: `cmpwi r31, 6 / blt`, else BeginAssert, FireAssert with the
        // relative header path (0x820CA930) and line 0x74 = 116, message at 0x820CA91C).
        const CgsGraphics::Camera* GetCamera(EEnvironmentMapFace leFace) const
        {
            CGS_ASSERT_AT(leFace < E_FACE_NUM, "leFace < E_FACE_NUM",
                          "..\\..\\..\\GameSource\\World/EnvironmentMap/BrnEnvironmentMap.h", 116);
            return &maEnvMapCameras[leFace];
        }

        CgsGraphics::Camera maEnvMapCameras[E_FACE_NUM];
        rw::math::vpu::Vector3 mCameraPosition;
        f32 mfFOV;
        f32 mfAspectRatio;
    };
}
