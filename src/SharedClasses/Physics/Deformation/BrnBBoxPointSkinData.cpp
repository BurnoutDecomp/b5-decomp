#include "SharedClasses/Physics/Deformation/BrnBBoxPointSkinData.h"
#include "rw/math/vpu/matrix44affine_operation.h"

namespace BrnPhysics
{
namespace Deformation
{
	void BBoxPointSkinData::HackSwapHandedness(const Matrix44Affine& lCurrentOrientation)
	{
		// DecFIGS BrnIKBodyPartSpec.h:494 names the inverse orientation.
		const Matrix44Affine lInverseOrientation =
			rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lCurrentOrientation);
		mVertex = rw::math::vpu::TransformPoint(mVertex, lInverseOrientation);
		// ARTIST 0x825E6E04 loads -1.0 from 0x820037C8 and 0x825E6E64 replaces only X.
		mVertex.X() *= -1.0f;
		mVertex = rw::math::vpu::TransformPoint(mVertex, lCurrentOrientation);
	}
}
}
