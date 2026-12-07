#ifndef CGS_IM2D_SET_TRANSFORM_INL
#define CGS_IM2D_SET_TRANSFORM_INL

// DecFIGS CgsIm2d.h:289, shared by both Im2dBase vertex instantiations.
template <typename V>
void Im2dBase<V>::SetTransform(const Im2dTransform& lTransform)
{
    mCurrentTransform = lTransform;
    renderengine::FloatShaderStateIterator lIterator;
    renderengine::Device::BeginShaderStates(maHandleOffsetXYZ[this->mi8CurrentProgram], lIterator);
    *lIterator.m_dest++ = lTransform.mOriginXYZ;
    renderengine::Device::BeginShaderStates(maHandleRightUp[this->mi8CurrentProgram], lIterator);
    *lIterator.m_dest++ = lTransform.mRightUp;
    renderengine::Device::BeginShaderStates(maHandleColourShift[this->mi8CurrentProgram], lIterator);
    *lIterator.m_dest++ = lTransform.mColourShift;
    renderengine::Device::BeginShaderStates(maHandleColourScale[this->mi8CurrentProgram], lIterator);
    *lIterator.m_dest = lTransform.mColourScale;
}

#endif
