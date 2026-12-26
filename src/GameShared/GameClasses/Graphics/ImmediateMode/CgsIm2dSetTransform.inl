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

// ARTIST 0x827EF668: the transform built from the origin, the right / up pair and the depth, with no colour change.
template <typename V>
void Im2dBase<V>::SetTransform(rw::math::vpu::Vector2 lOrigin, rw::math::vpu::Vector2 lRight, rw::math::vpu::Vector2 lUp, float lrZ)
{
    Im2dTransform lTransform;
    lTransform.Construct(lOrigin, lRight, lUp, lrZ, rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f),
                         rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f));
    SetTransform(lTransform);
}

#endif
