#pragma once

#include "types.hpp"
#include <xtl.h>
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programvariablehandle.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rendertargetstate.h"
#include "rw/math/vpu/types.h"
#include "SDKs/EATech/include/cmn/renderengine/types.h"   // renderengine::RGBA32
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector4Template (FloatShaderStateIterator::Write)

// ARTIST off_83271608. The native SDK owns the D3DDevice declaration and ABI.
extern D3DDevice* gpD3DDevice;

class BrnRendererModule;

namespace renderengine
{
    struct VertexDescriptorData;
    struct ProgramBufferData;
    class PixelBuffer;
    extern u32 gDeviceFrameCounter83271624; // ARTIST 83271624
    // DWARF device.h:528. The PS3 dump packs the colour into a `uint32_t m_color` behind SetColor(const RGBA32 &)
    // (:534) / GetColor() (:535); the X360 form holds the RGBA32 itself (DWARF cmn/renderengine/types.h:207, four
    // floats: Clear hands &m_color to D3DDevice_ClearF). Members used here: the default constructor (:529) and
    // SetColor. ARTIST's BeginQuarterResBuffer 0x82408CCC..0x82408CF4 builds the RGBA32 temporary, copies it into the
    // local through SetColor (lvx128 / stvx128) and gives Clear's reference parameter a second copy of the local
    // (ld / std): the shape of a named local of a class holding a non-passinreg RGBA32 bound to a const reference
    // (a member of the passinreg Vector4 type makes the XDK bind the local itself, measured).
    struct ClearColorParameters
    {
        RGBA32 m_color;

        ClearColorParameters() : m_color(0.0f, 0.0f, 0.0f, 0.0f) {}
        void SetColor(const RGBA32& lColour) { m_color = lColour; }
    };
    // DWARF device.h:731: the default constructor (:732) is the clear-everything value. ARTIST builds
    // {0x30 (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL), 1.0f, 0} for a default-constructed local at every site
    // (BeginRenderEnvironmentMapFace 0x823F63F0..0x823F6420, DisplayAssertScreen 0x82820254..0x8282028C), and the PS3
    // build's inlined constructor stores the same pair, {3, 0xFFFFFF00} = depth 1.0, stencil 0.
    struct ClearDepthStencilParameters
    {
        u32 m_clearFlags;
        f32 m_depth;
        u32 m_stencil;

        ClearDepthStencilParameters() : m_clearFlags(0x30), m_depth(1.0f), m_stencil(0) {}
        void SetDepth(f32 lfDepth) { m_depth = lfDepth; }   // DWARF device.h:741
    };
    CGS_STATIC_ASSERT((sizeof(ClearColorParameters) == 16), "ARTIST clear colour");
    CGS_STATIC_ASSERT((sizeof(ClearDepthStencilParameters) == 12), "ARTIST depth/stencil clear");
    class VertexProgramState;
    extern VertexProgramState* gpCurrentVertexProgramState; // ARTIST 832716C8
    // ARTIST Device-owned native surfaces 83271100/83271140 and flag8327161C.
    extern PixelBuffer gOriginalColorBuffer;
    extern PixelBuffer gOriginalDepthStencilBuffer;
    extern u32 guTilingEnabled;
    extern PixelBuffer* gpDeviceColorBuffer; // ARTIST 8327160C
    extern PixelBuffer* gpDeviceDepthBuffer; // ARTIST 83271610


    class RenderTargetState;
    class DepthStencilState;
    enum PrimitiveType;

    // DWARF device.h:54 (the PS3 dump of renderengine::DrawParameters: m_startVertex, m_vertexCount, m_primitiveType; SetStartVertex
    // :57, SetVertexCount :58, GetStartVertex :60, GetVertexCount :61, SetPrimitiveType :63, GetPrimitiveType :64). The particle
    // dispatches keep one as a local (SparkRenderer::Dispatch lDrawParams, BrnSparkRenderer.cpp:1172) that ARTIST folds into
    // registers, so only the accessors are load-bearing here; the native member order follows D3DDevice_DrawVertices
    // (primitive, start, count) as DrawIndexedParameters follows its call.
    struct DrawParameters
    {
        DrawParameters() : m_primitiveType(0), m_startVertex(0), m_vertexCount(0) {}

        void SetStartVertex(u32 value) { m_startVertex = value; }
        void SetVertexCount(u32 value) { m_vertexCount = value; }
        void SetPrimitiveType(PrimitiveType value) { m_primitiveType = static_cast<u32>(value); }
        u32 GetStartVertex() const { return m_startVertex; }
        u32 GetVertexCount() const { return m_vertexCount; }
        PrimitiveType GetPrimitiveType() const { return static_cast<PrimitiveType>(m_primitiveType); }

    protected:
        u32 m_primitiveType;
        u32 m_startVertex;
        u32 m_vertexCount;
    };

    // Native X360 descriptor: SkyRender82400540..554 passes these four words
    // directly as primitive,base vertex,start index,index count. The PS3 form
    // omits the base-vertex word; its smaller shape does not apply here.
    struct DrawIndexedParameters
    {
        // ARTIST827E0368..3BC, before engine Construct.
        DrawIndexedParameters()
            : m_primitiveType(0), m_baseVertexIndex(0), m_startIndex(0), m_indexCount(0) {}

        void SetPrimitiveType(PrimitiveType value) { m_primitiveType = static_cast<u32>(value); }
        void SetBaseVertexIndex(u32 value) { m_baseVertexIndex = value; }
        void SetStartIndex(u32 value) { m_startIndex = value; }
        void SetIndexCount(u32 value) { m_indexCount = value; }
        PrimitiveType GetPrimitiveType() const { return static_cast<PrimitiveType>(m_primitiveType); }
        u32 GetBaseVertexIndex() const { return m_baseVertexIndex; }
        u32 GetStartIndex() const { return m_startIndex; }
        u32 GetIndexCount() const { return m_indexCount; }

    protected:
        u32 m_primitiveType;
        u32 m_baseVertexIndex;
        u32 m_startIndex;
        u32 m_indexCount;
    };
    CGS_STATIC_ASSERT((sizeof(DrawIndexedParameters) == 16), "ARTIST indexed draw parameters");

    // ARTIST 822768D0 writes the destination followed by the complete handle.
    struct FloatShaderStateIterator
    {
        // DWARF device.h:832 / :843. Every form leaves m_dest behind what it wrote: CoronaRenderer::Begin stores the cursor
        // back after the matrix (+0x40, ARTIST 0x823FF3A8..0x823FF3B0) and after the vector (+0x10, 0x823FF3D0 / 0x823FF3D4).
        // Where the iterator is not used again the last store is dead (Im3d::PopMask 0x827DD104..0x827DD110). The Matrix44
        // form loads m_dest once and stores the four rows at fixed offsets.
        void Write(const rw::math::vpu::Vector4& lValue)
        {
            *m_dest = lValue;
            ++m_dest;
        }
        // DWARF device.h:857. ARTIST BrnPostFxShader::Shader::SetProgram 0x823FDC1C..0x823FDC40: each row goes through the
        // FPU registers and m_dest ends one row further.
        void Write(const rw::math::vpu::Vector4* lpValues, u32 luNumValues)
        {
            for (u32 i = 0; i < luNumValues; ++i)
                Write(*reinterpret_cast<const rw::math::fpu::Vector4Template<f32>*>(&lpValues[i]));
        }
        void Write(const rw::math::vpu::Matrix44& lValue)
        {
            rw::math::vpu::Vector4* const lpDest = m_dest;
            lpDest[0] = lValue.xAxis;
            lpDest[1] = lValue.yAxis;
            lpDest[2] = lValue.zAxis;
            lpDest[3] = lValue.wAxis;
            m_dest = lpDest + 4;
        }

        // DWARF device.h:902 / :904, the scalar forms of Write: a Vector4Template<float> row and an array of them. ARTIST
        // stores these lane by lane with plain float stores into the destination row (PfxHelper::RenderQuad's zero
        // arm 0x823FE608..0x823FE620 stores four `stfs`; Blur9 0x82403138..0x82403168 copies each row as four
        // lfs / stfs and stores the advanced cursor back into the iterator, 0x82403170).
        void Write(const rw::math::fpu::Vector4Template<f32>& lValue)
        {
            *reinterpret_cast<rw::math::fpu::Vector4Template<f32>*>(m_dest) = lValue;
            ++m_dest;
        }
        void Write(const rw::math::fpu::Vector4Template<f32>* lpValues, u32 luNumValues)
        {
            const rw::math::fpu::Vector4Template<f32>* const lpEnd = lpValues + luNumValues;
            for (; lpValues != lpEnd; ++lpValues)
                Write(*lpValues);
        }
        rw::math::vpu::Vector4* m_dest;
        ProgramVariableHandle m_handle;
    };

    // DecFIGS device.h:585/:671 supplies the renderer parameter API.
    // ARTIST RenderTarget::Begin 0x823F92B8?0x823F9328 passes these native
    // floating viewport and rectangle layouts to the D3D calls.
    struct ViewportParameters : D3DVIEWPORTF9
    {
        ViewportParameters()
        {
            MinZ = 0.0f;
            MaxZ = 1.0f;
            Flags = 0;
            SetRectangle(0, 0, 0, 0);
        }

        void SetRectangle(u32 luX, u32 luY, u32 luWidth, u32 luHeight)
        {
            X = static_cast<f32>(luX);
            Y = static_cast<f32>(luY);
            Width = static_cast<f32>(luWidth);
            Height = static_cast<f32>(luHeight);
        }
    };

    struct ScissorRectParameters : RECT
    {
        ScissorRectParameters() { SetRectangle(0, 0, 0, 0); }

        void SetRectangle(u32 luX, u32 luY, u32 luWidth, u32 luHeight)
        {
            left = luX;
            top = luY;
            right = luX + luWidth;
            bottom = luY + luHeight;
        }
    };

    CGS_STATIC_ASSERT((sizeof(ViewportParameters) == 0x1C), "ARTIST viewport parameter size");
    CGS_STATIC_ASSERT((sizeof(ScissorRectParameters) == 0x10), "ARTIST scissor parameter size");

    class Device
    {
    public:
        enum State
        {
            STATE_NA = -1, STATE_COLD = 0, STATE_INITIALIZE = 1, STATE_START = 2,
            STATE_FORCEENUMSIZEINT = 0x7FFFFFFF
        };
        static State GetState() { return m_currentState; }

        // ARTIST 82B61540 and 82B61960: native creation parameters, copied by
        // value in seven GPR doublewords plus44 stack bytes by Renderer.
        struct Parameters
        {
            enum DisplayType
            {
                DISPLAYTYPE_NTSC = 0,
                DISPLAYTYPE_PAL_50 = 1,
                DISPLAYTYPE_PAL_60 = 2,
                DISPLAYTYPE_HDTV_480P = 3,
                DISPLAYTYPE_HDTV_720P = 4,
                DISPLAYTYPE_HDTV_1080P = 5,
                DISPLAYTYPE_DEFAULT = 6,
                DISPLAYTYPE_FORCEENUMSIZEINT = 0x7FFFFFFF
            };

            // The start-up initializer of m_parameterCopy (0x82C73AE8) is Initialize(DISPLAYTYPE_DEFAULT) expanded; BrnRendererModule
            // calls Initialize (0x82B61540). The second constructor is DecFIGS device.h:1175; no build lists the first.
            Parameters() { Initialize(DISPLAYTYPE_DEFAULT); }
            Parameters(DisplayType leDisplayType) { Initialize(leDisplayType); }
            void Initialize(u32 videoMode);
            bool Validate() const;
            void FixD3DDefaults();
            u32 GetBackBufferWidth() const { return backBufferWidth; }
            u32 GetBackBufferHeight() const { return backBufferHeight; }
            PixelFormat GetBackBufferFormat() const { return backBufferFormat; }
            u32 GetFrontBufferWidth() const { return frontBufferWidth; }
            u32 GetFrontBufferHeight() const { return frontBufferHeight; }
            PixelFormat GetFrontBufferFormat() const { return frontBufferFormat; }
            PixelFormat GetDepthStencilBufferFormat() const { return depthStencilFormat; }
            bool GetAutoDepthStencilEnable() const { return depthStencilAutoCreate; }
            u32 GetNumVSyncToWait() const { return numVsyncs; }

        protected:
            friend class Device;
            friend class ::BrnRendererModule;
            u32 backBufferWidth;
            u32 backBufferHeight;
            PixelFormat backBufferFormat;
            u32 frontBufferWidth;
            u32 frontBufferHeight;
            PixelFormat frontBufferFormat;
            u32 behaviorFlags;
            D3DMULTISAMPLE_TYPE multiSampleType;
            D3DSWAPEFFECT swapEffect;
            PixelFormat depthStencilFormat;
            bool depthStencilAutoCreate;
            u32 flags;
            u32 refreshRate;
            u32 numVsyncs;
            D3DCOLORSPACE frontBufferColorSpace;
            u32 primaryRingBufferSize;
            u32 secondaryRingBufferSize;
            u32 ringBufferSegmentCount;
            D3DVIDEO_SCALER_PARAMETERS videoScalerParameters;
        };

        static void Clear(const ClearDepthStencilParameters& lrDepthStencil); // ARTIST82B61D78
        static void Clear(const ClearColorParameters& lrColor, RenderTargetState::TargetID leTarget); // ARTIST82B61C88
        static void Clear(const ClearColorParameters& lrColor, const ClearDepthStencilParameters& lrDepthStencil,
                          RenderTargetState::TargetID leTarget); // ARTIST82B61E18
        // DecFIGS device.h:988, header-inline like FrameEnd: ARTIST passes the address at each call (0x823FC7F0, 0x823FC9F8). The PS3
        // returns its proxy pointer.
        static PixelBuffer* GetBackBuffer() { return &gOriginalColorBuffer; }
        // ARTIST 0x823FC9F4..0x823FCA00: the frame counter alone.
        static void FrameEnd() { ++gDeviceFrameCounter83271624; }
        static void ShowPixelBuffer(PixelBuffer* lpBuffer); // ARTIST82B63298
        // DecFIGS device.h:1383; ARTIST82B63398 and 82B63450.
        struct LockedFrontBuffer
        {
            const void* pixelData;
            PixelFormat format;
            u32 pitch;
            u16 width;
            u16 height;
        };
        static bool LockFrontBuffer(LockedFrontBuffer& lrLockedFrontBuffer);
        static void UnlockFrontBuffer(LockedFrontBuffer& lrLockedFrontBuffer);
        static bool Initialize();
        static bool Start(const Parameters& lrParameters);

        // Reconstruction access helper for the ARTIST 82F87B40 read.
        static u32 GetSecondaryRingBufferSizeForReconstruction()
        { return m_parameterCopy.secondaryRingBufferSize; }

        struct DirectDraw
        {
            struct Parameters
            {
                Parameters() : m_primitiveType(static_cast<PrimitiveType>(0)) {}
                void SetPrimitiveType(PrimitiveType leType) { m_primitiveType = leType; }
                PrimitiveType GetPrimitiveType() const { return m_primitiveType; }

            protected:
                PrimitiveType m_primitiveType;
            };

            // BeginDirectDraw captures these two values for BeginBatch/EndBatch.
            // ARTIST 823C7098..7290 keeps them in r29/r31; 827DFFF0..FFFC
            // initializes only the device word in the persistent iterator.
            struct BatchIterator
            {
                BatchIterator() : m_device(0) {}

                // DecFIGS device.h:1897 (BeginBatch, `requiredSize` :1908; the other locals are the PS3 ring buffer's)
                // and :1977 (EndBatch), the same member-template shape as VertexBuffer::BatchIterator's. The Xenon
                // bodies are ARTIST's ImRenderer<Basic2dColouredTexturedVertex>::Render, 0x823C70E8..0x823C70F8: the
                // batch size is the vertex count times the stride (slwi / add / slwi: 5 * 4 * count for the 20-byte
                // vertex), a size above 0x80000 inserts a fence on the device first (D3DDevice_InsertFence 0x82946BF8),
                // then D3DDevice_BeginVertices 0x82944448 (device, primitive, count, stride) hands the vertex
                // iterator its buffer, and EndBatch is D3DDevice_EndVertices 0x82944978 (0x823C7290).
                template<class VertexIteratorType>
                bool BeginBatch(u32 numVertices, VertexIteratorType& vertexIterator)
                {
                    const u32 requiredSize = numVertices * vertexIterator.GetStride();
                    if (requiredSize > 0x80000)
                        m_device->InsertFence();
                    // The call's result seeds the cursor directly (ARTIST 0x82402130: addi r9,r3,-4 straight after the call).
                    vertexIterator.SetBuffer(D3DDevice_BeginVertices(m_device, static_cast<D3DPRIMITIVETYPE>(m_primitiveType),
                                                                     numVertices, vertexIterator.GetStride()));
                    return true;
                }

                template<class VertexIteratorType>
                void EndBatch(const VertexIteratorType&)
                {
                    D3DDevice_EndVertices(m_device);
                }

                // Public so that Device::BeginDirectDraw below can fill them (no DWARF names the access of the
                // Xenon members: the PS3 dump of this struct lists none).
                D3DDevice* m_device;
                PrimitiveType m_primitiveType;
            };
        };

        // DecFIGS device.h:1992 / :2005. ARTIST 0x823C7098..0x823C70A4: after FlushVertexProgramState the device
        // global (0x83271608) and the parameters' primitive type are read once into the registers the batch uses;
        // EndDirectDraw leaves no code of its own.
        static bool BeginDirectDraw(const DirectDraw::Parameters& params, DirectDraw::BatchIterator& iterator)
        {
            // The pair is filled aside and handed over as a block: written through the reference member by member, ARTIST's callers
            // would load the device earlier and move it to r3 earlier (0x824020E4, 0x824022C8, 0x82401F18). No build names this local.
            DirectDraw::BatchIterator lIterator;
            lIterator.m_device = gpD3DDevice;
            lIterator.m_primitiveType = params.GetPrimitiveType();
            iterator = lIterator;
            return true;
        }
        static bool EndDirectDraw(const DirectDraw::BatchIterator&) { return true; }

        // ARTIST 822768D0. The native SDK owns the constant arrays and masks.
        static void BeginShaderStates(const ProgramVariableHandle& lrHandle,
                                      FloatShaderStateIterator& lrIterator)
        {
            if (lrHandle.mu8ShaderType == 0)
                D3DDevice_BeginVertexShaderConstantF1(gpD3DDevice, lrHandle.mu8RegisterIndex,
                    reinterpret_cast<D3DVECTOR4**>(&lrIterator.m_dest), lrHandle.mu8RegisterCount);
            else
                D3DDevice_BeginPixelShaderConstantF1(gpD3DDevice, lrHandle.mu8RegisterIndex,
                    reinterpret_cast<D3DVECTOR4**>(&lrIterator.m_dest), lrHandle.mu8RegisterCount);
            lrIterator.m_handle = lrHandle;
        }

        // ARTIST 82B61B38 and the inlined default-state load at 823F926C.
        static void SetState(const RenderTargetState* lpState);
        // ARTIST 82B61B50, called from ImRendererBase::SetState 827DB5AC.
        static void SetState(const DepthStencilState* lpState, unsigned int luStencilRef);
        static const RenderTargetState* GetDefaultRenderTargetState() { return m_renderTargetState; }

        // ARTIST 82B61F08: remove every texture binding of this resource.
        static void UnSetResource(D3DResource* lpResource);
        // ARTIST 82B61F90: clear the vertex declaration when this descriptor's is bound.
        // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B61F90 (IDA sub_82B61F90).
        // Named as an UnSetResource overload: it lies in device.cpp's run of resource unbinders
        // between UnSetResource(D3DResource*) 0x82B61F08 and the ProgramBufferData overload
        // 0x82B62088, and has their shape (D3D*_IsSet on the captured device, clear the binding).
        static void UnSetResource(const VertexDescriptorData* lpDescriptor);
        static void UnSetResource(const ProgramBufferData* lpProgram);

        // DWARF Device::SetNumVSyncToWait, expanded in BrnRendererModule::Render (ARTIST 0x8240C3DC..0x8240C408).
        static void SetNumVSyncToWait(u32 luNumVSyncs)
        {
            m_parameterCopy.numVsyncs = luNumVSyncs;
            D3DDevice_SetRenderState_PresentInterval(gpD3DDevice, luNumVSyncs);
        }

    protected:
        // ARTIST 8240C404 updates m_parameterCopy.numVsyncs from Render.
        friend class ::BrnRendererModule;
        static void InitializeGlobalBuffers();
        static bool UsingGlobalRasters();
        static void EnsureDefaultRenderTarget();
        static void InitPresentParameters(D3DPRESENT_PARAMETERS& lrPresent, const Parameters& lrParameters);
        static Parameters m_parameterCopy; // ARTIST 82F87B00
        static State m_currentState; // ARTIST 83271600
        // DecFIGS device.h:1662; ARTIST dword_83271614.
        static RenderTargetState* m_renderTargetState;
    };
    CGS_STATIC_ASSERT((sizeof(Device::Parameters) == 0x64), "ARTIST device creation parameters");
    CGS_STATIC_ASSERT((sizeof(D3DVIDEO_SCALER_PARAMETERS) == 0x1C), "ARTIST SDK video scaler");
}
