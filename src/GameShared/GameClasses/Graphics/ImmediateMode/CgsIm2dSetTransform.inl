#ifndef CGS_IM2D_SET_TRANSFORM_INL
#define CGS_IM2D_SET_TRANSFORM_INL

// DecFIGS CgsIm2d.h:289, shared by both Im2dBase vertex instantiations.
template <typename V>
void Im2dBase<V>::SetTransform(const Im2dTransform& lTransform)
{
    mCurrentTransform = lTransform;
    renderengine::FloatShaderStateIterator lShaderStateIterator;
    renderengine::Device::BeginShaderStates(maHandleOffsetXYZ[this->mi8CurrentProgram], lShaderStateIterator);
    *lShaderStateIterator.m_dest++ = lTransform.mOriginXYZ;
    renderengine::Device::BeginShaderStates(maHandleRightUp[this->mi8CurrentProgram], lShaderStateIterator);
    *lShaderStateIterator.m_dest++ = lTransform.mRightUp;
    renderengine::Device::BeginShaderStates(maHandleColourShift[this->mi8CurrentProgram], lShaderStateIterator);
    *lShaderStateIterator.m_dest++ = lTransform.mColourShift;
    renderengine::Device::BeginShaderStates(maHandleColourScale[this->mi8CurrentProgram], lShaderStateIterator);
    *lShaderStateIterator.m_dest = lTransform.mColourScale;
}

// ARTIST 0x827EF668, DWARF CgsIm2d.h:347..:354: the transform built from the origin, the right / up pair and the depth, with no
// colour change.
template <typename V>
void Im2dBase<V>::SetTransform(rw::math::vpu::Vector2 lOrigin, rw::math::vpu::Vector2 lRight, rw::math::vpu::Vector2 lUp, float lfZ)
{
    const rw::math::vpu::Vector4 lOriginXYZ(lOrigin.X(), lOrigin.Y(), lfZ, 0.0f);
    const rw::math::vpu::Vector4 lRightUp(lRight.X(), lRight.Y(), lUp.X(), lUp.Y());

    const rw::math::vpu::Vector4 lColourShift(0.0f, 0.0f, 0.0f, 0.0f);
    const rw::math::vpu::Vector4 lColourScale(1.0f, 1.0f, 1.0f, 1.0f);

    Im2dTransform lTransform;
    lTransform.mOriginXYZ = lOriginXYZ;
    lTransform.mRightUp = lRightUp;
    lTransform.mColourShift = lColourShift;
    lTransform.mColourScale = lColourScale;
    SetTransform(lTransform);
}

#endif
