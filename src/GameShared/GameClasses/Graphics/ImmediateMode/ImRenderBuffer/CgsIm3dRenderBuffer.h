#pragma once

#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h"
#include "BrnCommonTypes.h"

namespace CgsGraphics {
struct Im3d;
template<class V> struct Im3dBase;

// ARTIST8244FC48/827E1878: one view-projection matrix (command16), or
// model-to-world plus view-projection (command20). Matrix alignment makes
// their payload begin at16, as in the console command stream.
struct ImCommandSetTransform3dVp : ImCommand { Matrix44 mViewProjectionMatrix; };
struct ImCommandSetTransform3dMtwVp : ImCommand
{
    Matrix44 mModelToWorldMatrix;
    Matrix44 mViewProjectionMatrix;
};
CGS_STATIC_ASSERT((sizeof(ImCommandSetTransform3dVp) == 80), "ARTIST transform command");
CGS_STATIC_ASSERT((sizeof(ImCommandSetTransform3dMtwVp) == 144), "ARTIST paired transform command");

template<class V>
class Im3dRenderBufferBase : public ImRenderBuffer<V>
{
public:
    Im3dRenderBufferBase() {}
    void Dispatch(Im3dBase<V>* lpRenderer) const;
    void SetTransform(Matrix44::InParam lViewProjection);
    void SetTransform(Matrix44::InParam lModelToWorld, Matrix44::InParam lViewProjection);
protected:
    virtual bool HandleCommand(const ImCommand* lpCommand, Im3dBase<V>* lpRenderer) const;
};

// DWARF CgsIm3dRenderBuffer.h:190. Both bodies are the header's.
template<class V> void Im3dRenderBufferBase<V>::SetTransform(Matrix44::InParam lViewProjectionMatrix)
{
    ImCommandSetTransform3dVp lCommand;
    lCommand.mViewProjectionMatrix = lViewProjectionMatrix;
    this->PostCommand(16, &lCommand, sizeof(lCommand));
}

// DWARF CgsIm3dRenderBuffer.h:179.
template<class V> void Im3dRenderBufferBase<V>::SetTransform(Matrix44::InParam lModelToWorldMatrix, Matrix44::InParam lViewProjectionMatrix)
{
    ImCommandSetTransform3dMtwVp lCommand;
    lCommand.mModelToWorldMatrix = lModelToWorldMatrix;
    lCommand.mViewProjectionMatrix = lViewProjectionMatrix;
    this->PostCommand(20, &lCommand, sizeof(lCommand));
}

// DecFIGS CgsIm3dRenderBuffer.h:130; the CPU vertex is32bytes and the
// immediate renderer writes the packed24-byte native stream.
class Im3dRenderBuffer : public Im3dRenderBufferBase<BasicColouredTexturedVertex>
{
protected:
    bool HandleCommand(const ImCommand* lpCommand, Im3dBase<BasicColouredTexturedVertex>* lpRenderer) const ;
};

// DecFIGS CgsIm3dRenderBuffer.h:163; ARTIST Prepare 82409DAC and Swap
// 823FC724 address this command buffer, independently of Im3dUntex.
class Im3dRenderBufferUntex : public Im3dRenderBufferBase<BasicColouredVertex>
{
};
}
