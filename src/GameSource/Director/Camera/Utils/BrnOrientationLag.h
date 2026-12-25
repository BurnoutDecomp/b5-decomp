#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                    // Matrix44Affine (rw::math::vpu)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"      // Utils::VersionNumber

// BrnDirector::Camera::Utils::OrientationLag - a per-frame orientation smoother: it
// holds the last output transform and, when the slerp spring is enabled, spherically
// blends it toward each new input transform (translation always snaps). DWARF home
// BrnOrientationLag.h:47. Update, Construct, SetParameters, GetTransform and
// Parameters::Construct are all bodied in BrnOrientationLag.cpp (the X360 inlines the last four;
// see the notes there).
namespace BrnDirector
{
namespace Camera
{
namespace Utils
{
    struct OrientationLag
    {
        // DWARF BrnOrientationLag.h:77. The tunables block (X360 offsets pinned by
        // Update's reads: mfSlerpSpring @+0x10 lvlx, mbUseSlerpSpring @+0x14 lbz).
        // ARTIST 0x822310B0 encodes Parameters as a class in the serialiser specialization.
        class Parameters
        {
        public:
            VersionNumber muVersion;        // +0x00 (h:80)
            f32           mfPitchSpring;    // +0x04 (h:82)
            f32           mfYawSpring;      // +0x08 (h:83)
            f32           mfRollSpring;     // +0x0C (h:84)
            f32           mfSlerpSpring;    // +0x10 (h:86)
            bool          mbUseSlerpSpring; // +0x14 (h:87)

            // X360 visitor: `void Serialise<S>(S&)` (camera-tunings TextFile{Read,Write}Serialiser).
            // ARTIST inlines the walk into the debug-menu wrapper at 0x822310B0.
            template<class TSerialiser>
            void Serialise(TSerialiser& lrSerialiser)
            {
                // DWARF BrnOrientationLag.h:62: the local is `luCurrentVersion`; the walk dispatches on the stored
                // version with a switch (ARTIST 0x82202FA4 enters the field block from the no-file path).
                const u32 luCurrentVersion = 1u;
                muVersion.muVersion = luCurrentVersion;
                lrSerialiser.Serialise("Version Number (dont change)", muVersion);
                switch (muVersion.muVersion)
                {
                case luCurrentVersion:
                    lrSerialiser.Serialise("Slerp spring", mfSlerpSpring);
                    lrSerialiser.Serialise("Use slerp spring", mbUseSlerpSpring);
                    break;
                }
            }

            // DWARF h:90 / cpp:28 -- body in BrnOrientationLag.cpp.
            void Construct();
        };

        // DWARF h:53 / h:57 / h:65 -- bodies in BrnOrientationLag.cpp.
        void Construct();
        void SetParameters(const Parameters* lpParameters);
        const rw::math::vpu::Matrix44Affine& GetTransform() const;

        // @0x82222FB8 (this TU, DWARF h:62 / cpp:58) -- fold the new transform into the
        // lagged output: first frame snaps, then either slerp-spring blend (rotation
        // only; translation snaps) or a straight copy.
        void Update(f32 lfTimestep, const rw::math::vpu::Matrix44Affine& lrTransform);

    private:
        rw::math::vpu::Matrix44Affine mLastTransform;   // +0x00 (h:69)
        const Parameters*             mpParameters;      // +0x40 (h:70)
        bool                          mbFirstFrame;      // +0x44 (h:71)
    };
}
}
}

#ifndef CGS_ARTIST_BRNORIENTATIONLAG_H_FILE
#define CGS_ARTIST_BRNORIENTATIONLAG_H_FILE "..\\..\\..\\GameSource\\Director/Camera/Utils/BrnOrientationLag.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnDirector { namespace Camera { namespace Utils {
    // The lagged output transform (DWARF BrnOrientationLag.h:65). Inlined at its one read site,
    // BehaviourRig::Update @0x822427C0, as the header's own tripwire and then the four row loads:
    //     lbz r11, 0x44(lag) ; beq skip        -- mbFirstFrame
    //     assert "!mbFirstFrame"                 (BrnOrientationLag.h:103, 0x82242C80..0x82242C9C)
    //     lvx128 x4 off lag+0x00                 (mLastTransform)
    // [FX-DIRECTOR2 2026-09-25] the tripwire was missing. It fires when the lag is read before
    // the first Update has seeded it.
    inline const rw::math::vpu::Matrix44Affine& OrientationLag::GetTransform() const
    {
        CGS_ASSERT_AT(!mbFirstFrame, "!mbFirstFrame", CGS_ARTIST_BRNORIENTATIONLAG_H_FILE, 103);
        return mLastTransform;
    }
}}}
