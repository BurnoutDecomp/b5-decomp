#pragma once

#include "rw/math/vpu/types.h"   // rw::math::vpu::Matrix33 / Matrix44Affine

// rw::physics::JointHelper (DWARF SDKs/EATech/include/cmn/rw/physics/jointhelper.h:56, members :132 / :133). Only the member
// this tree calls is declared: ArticulatedJointPool::ConstructArticulatedJoint holds a local of the class (DWARF
// BrnArticulatedJointPool.cpp:233) and the PS3 line table inlines jointhelper.h:347 into it for the three angular frames.
namespace rw
{
namespace physics
{
    class JointHelper
    {
    public:
        JointHelper() {}

        // jointhelper.h:113: the upper 3x3 of an affine matrix.
        rw::math::vpu::Matrix33 ConvertTo3x3(const rw::math::vpu::Matrix44Affine& m)
        {
            return rw::math::vpu::Matrix33(m.xAxis, m.yAxis, m.zAxis);
        }

    private:
        rw::math::vpu::Matrix44Affine mParentBodyFrame;   // :132
        rw::math::vpu::Matrix44Affine mChildBodyFrame;    // :133
    };
}
}
