#pragma once

#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include <xtl.h>
#include <xboxmath.h>   // XMVectorSinCos (rw::math::vpu::SinCos)
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/vpu/vector3_operation.h"

#define CGS_ARTIST_FILE_BRNTRAFFICSHAREDMATHS_H "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficSharedMaths.h"

namespace BrnTraffic
{
    // DecFIGS BrnTrafficSharedMaths.h:81, ARTIST 0x823610B8: the rotation about Y in the plus lane, with the packed vector as
    // the position row.
    inline Matrix44Affine ExpandPosPlusYRotToTransform(Vector3Plus lPosPlusYRot)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosPlusYRot.GetVector3()), "RwMath::IsValid( lPosPlusYRot.GetVector3() )",
                      CGS_ARTIST_FILE_BRNTRAFFICSHAREDMATHS_H, 83);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosPlusYRot.GetPlus()), "RwMath::IsValid( lPosPlusYRot.GetPlus() )",
                      CGS_ARTIST_FILE_BRNTRAFFICSHAREDMATHS_H, 84);

        Matrix44Affine lTransform = rw::math::vpu::Matrix44AffineFromYRotationAngle(lPosPlusYRot.GetPlus());
        lTransform.SetW(lPosPlusYRot.GetVector3());
        return lTransform;
    }
}

#undef CGS_ARTIST_FILE_BRNTRAFFICSHAREDMATHS_H
