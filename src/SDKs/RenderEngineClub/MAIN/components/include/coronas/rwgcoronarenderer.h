// b5-decomp/src/SDKs/RenderEngineClub/MAIN/components/include/coronas/rwgcoronarenderer.h
#ifndef RENDERENGINE_CORONARENDERER_H
#define RENDERENGINE_CORONARENDERER_H

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/include/coronas/rwgcoronabuffer.h"   // CoronaBuffer, Corona
#include "SDKs/EATech/include/cmn/renderengine/vertexiterator.h"         // VertexIterator4
#include "BrnCommonTypes.h"                                              // Vector2, Vector4, Matrix44
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"  // ProgramBufferData, ProgramVariableHandle
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"                 // Device::BeginShaderStates, FloatShaderStateIterator
// =================================================================================================
// renderengine::CoronaRenderer -- the corona (light-flare) render pass.
//
// DECLARATION SHAPE IS THE DecFIGS DWARF
// (references/DecFIGS/dwarfdump/SDKs/RenderEngineClub/MAIN/components/include/coronas/
//  rwgcoronarenderer.h), gated on the X360 ledger:
//     :73  void Initialize(rw::IResourceAllocator&)                          X360 0x822850F8
//     :74  void Release(rw::IResourceAllocator&)                             X360 -- not attested, declared only
//     :75  void SetBlendState(const BlendState*)                             INLINED into BrnCoronaManager::Construct
//     :77  void SetDepthStencilStates(const DepthStencilState*, const DepthStencilState*)  same
//     :80  void SetTextureAtlas(const TextureState*, uint32_t, Vector2*)     INLINED into BrnCoronaManager::SetTextureAtlas
//     :202 void Begin<Device>(const RenderParameters&)                       X360 0x823FF2C0
//     :235 void End<Device>()                                                INLINED (BrnCoronaManager::Render's tail)
//     :246 void Dispatch<Device>(const BatchParameters&, CoronaBuffer*)      X360 0x82404F30
// The private statics are the console's file-scope corona globals; the DWARF names them, so the
// invented spellings the first reconstruction used (gsuCoronaRenderStateWord etc.) are gone:
//     s_numSubImages            dword_82FAB6A8   s_vertexDescriptor  dword_82FAB6AC
//     s_pixelProgram            dword_82FAB6B0   s_vertexProgram     dword_82FAB6B4
//     s_atlasUVs                dword_82FAB6B8   s_textureState      dword_82FAB6BC
//     s_blendState              dword_82FAB6C0   s_enabledZTestState dword_82FAB6C4
//     s_disabledZTestState      dword_82FAB6C8   s_beginLock         byte_82FAB695
//     s_viewXyScaleHandle       byte_82FAB618    s_viewProjectionMatrixHandle byte_82FAB61C
//     s_cameraPositionHandle    byte_82FAB620
// (blend-state cite: `stw r11, dword_82FAB6C0@l(r9)` @0x823FCDDC in BrnCoronaManager::Construct.)
//
// The three draw entry points are templates on the device layer, instantiated once for `shadow::Device`
// (ARTIST ??$Begin@VDevice@shadow@@ 0x823FF2C0, ??$Dispatch@VDevice@shadow@@ 0x82404F30).
// =================================================================================================

namespace rw { struct IResourceAllocator; }

namespace renderengine
{
    class  TextureState;          // pc/gcm/renderengine/renderstates.h
    class  DepthStencilState;     // pc/gcm/renderengine/renderstates.h
    class BlendState; typedef BlendState BlendMaterialState;    // SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h
    class  CoronaBuffer;          // GameSource/Graphics/BrnCoronaManager.h

    class CoronaRenderer
    {
    public:
        // rwgcoronarenderer.h:25. Read by Begin at +0x10 / +0x20 / +0x60 -- confirmed against the
        // X360 asm of BrnCoronaManager::Render @0x824075D8, which stages exactly those three
        // lanes and NEVER writes m_flags (see the .cpp banner).
        struct RenderParameters
        {
            static const u32 FLAG_USE_DIRECTION        = 1;   // :26
            static const u32 FLAG_CALCULATE_ROTATION   = 2;   // :27
            static const u32 FLAG_CALCULATE_INTENSITY  = 4;   // :28

            u32      muFlags;                        // +0x00  :35
            Vector4  mvCameraPositionPlusWhiteLevel; // +0x10  :36
            Matrix44 mViewProjectionMatrix;          // +0x20  :37
            Vector4  mvViewXyScale;                  // +0x60  :38

            void SetFlags(u32 luFlags)                          { muFlags = luFlags; }                     // :30
            void SetCameraPositionPlusWhiteLevel(const Vector4& lrValue) { mvCameraPositionPlusWhiteLevel = lrValue; } // :31
            void SetViewProjectionMatrix(const Matrix44& lrValue)        { mViewProjectionMatrix = lrValue; }          // :32
            void SetViewXyScale(const Vector4& lrValue)         { mvViewXyScale = lrValue; }               // :33
        };

        // rwgcoronarenderer.h:42
        struct BatchParameters
        {
            static const u32 FLAG_OCCLUSION_ZTEST            = 1;  // :43
            static const u32 FLAG_OCCLUSION_CONDITIONALRENDER = 2;  // :44

            u32 muNumCoronas;   // +0x00  :49
            u32 muFlags;        // +0x04  :50

            void SetNumCoronas(u32 luNumCoronas) { muNumCoronas = luNumCoronas; }  // :46
            void SetFlags(u32 luFlags)           { muFlags = luFlags; }            // :47
        };

        static void Initialize(rw::IResourceAllocator& lrAllocator);                       // :73
        static void Release(rw::IResourceAllocator& lrAllocator);
        // :75 / :77 / :80 are defined in the class: ARTIST has no out-of-line copy and expands them in
        // BrnCoronaManager::Construct (0x823FCDDC..0x823FCE18) and ::SetTextureAtlas (0x823FD11C..0x823FD12C).
        static void SetBlendState(const BlendMaterialState* lpBlendState) { s_blendState = lpBlendState; }
        static void SetDepthStencilStates(const DepthStencilState* lpEnabledZTest,
                                          const DepthStencilState* lpDisabledZTest)
        {
            s_enabledZTestState = lpEnabledZTest;
            s_disabledZTestState = lpDisabledZTest;
        }
        static void SetTextureAtlas(const TextureState* lpTextureState, u32 luNumSubImages, const Vector2* lpAtlasUVs)
        {
            s_textureState = lpTextureState;
            s_numSubImages = luNumSubImages;
            s_atlasUVs = lpAtlasUVs;
        }

        template <class Device> static void Begin(const RenderParameters& parameters);              // :202
        template <class Device> static void End() { s_beginLock = false; }                          // :235
        // :246. ARTIST's own name for 0x82404F30 has the parameters by plain reference (AAUBatchParameters).
        template <class Device> static void Dispatch(BatchParameters& parameters, CoronaBuffer* buffer);

    private:
        template <class Device, class VertexIteratorType>
        static u32 GetMaxCoronasBatch(const VertexIteratorType& vertexIterator);                               // :439
        static u32                       s_numSubImages;               // :102  dword_82FAB6A8
        static bool                      s_beginLock;                  // :103  byte_82FAB695
        static bool                      s_beginBatchLock;             // :104  (no attested writer -- see .cpp)
        static VertexDescriptorData*     s_vertexDescriptor;           // :105  dword_82FAB6AC
        static ProgramBufferData*        s_pixelProgram;               // :106  dword_82FAB6B0
        static ProgramBufferData*        s_vertexProgram;              // :107  dword_82FAB6B4
        static ProgramVariableHandle     s_cameraPositionHandle;       // :108  byte_82FAB620
        static ProgramVariableHandle     s_viewProjectionMatrixHandle; // :109  byte_82FAB61C
        static ProgramVariableHandle     s_viewXyScaleHandle;          // :110  byte_82FAB618
        static const Vector2*            s_atlasUVs;                   // :115  dword_82FAB6B8
        static const TextureState*       s_textureState;               // :116  dword_82FAB6BC
        static const BlendMaterialState* s_blendState;                 // :117  dword_82FAB6C0
        static const DepthStencilState*  s_enabledZTestState;          // :118  dword_82FAB6C4
        static const DepthStencilState*  s_disabledZTestState;         // :119  dword_82FAB6C8
        // Initialize and Release own the three resource records in rwgcoronarenderer.cpp.
    };

    // ARTIST 0x823FF2C0.
    template <class Device>
    void CoronaRenderer::Begin(const RenderParameters& parameters)
    {
        s_beginLock = true;
        Device::SetState(s_textureState, 0);
        Device::SetState(s_blendState);
        Device::SetVertexProgram(s_vertexProgram);
        Device::SetPixelProgram(s_pixelProgram);

        FloatShaderStateIterator iterator;                                                          // :218
        renderengine::Device::BeginShaderStates(s_viewProjectionMatrixHandle, iterator);
        iterator.Write(parameters.mViewProjectionMatrix);
        renderengine::Device::BeginShaderStates(s_cameraPositionHandle, iterator);
        iterator.Write(parameters.mvCameraPositionPlusWhiteLevel);
        renderengine::Device::BeginShaderStates(s_viewXyScaleHandle, iterator);
        iterator.Write(parameters.mvViewXyScale);
    }

    // DWARF :439. Expanded in Dispatch, 0x82404F7C..0x82404F9C: a batch takes at most a quarter of the secondary ring
    // buffer and 65535 vertices, four to a corona.
    template <class Device, class VertexIteratorType>
    inline u32 CoronaRenderer::GetMaxCoronasBatch(const VertexIteratorType& vertexIterator)
    {
        u32 maxVertices = (renderengine::Device::GetSecondaryRingBufferSizeForReconstruction() / 4) / vertexIterator.GetStride();
        if (maxVertices > 0xffff)
            maxVertices = 0xffff;
        return maxVertices / 4;
    }

    // ARTIST 0x82404F30. The locals are DWARF's (:269..:301).
    template <class Device>
    void CoronaRenderer::Dispatch(BatchParameters& parameters, CoronaBuffer* buffer)
    {
        if (parameters.muFlags & BatchParameters::FLAG_OCCLUSION_ZTEST)
            Device::SetState(s_enabledZTestState);
        else
            Device::SetState(s_disabledZTestState);

        VertexIterator4<VertexTypeFloat4, VertexTypeFloat3, VertexTypeFloat4, VertexTypePS3Color> vertexIterator;
        u32 maxCoronasPerBatch = GetMaxCoronasBatch<Device>(vertexIterator);
        u32 numCoronasLeft = parameters.muNumCoronas;
        const Corona* coronas = buffer->GetCoronas();

        renderengine::Device::DirectDraw::Parameters drawParameters;
        drawParameters.SetPrimitiveType(static_cast<PrimitiveType>(D3DPT_QUADLIST));
        Device::SetVertexDescriptor(s_vertexDescriptor);

        renderengine::Device::DirectDraw::BatchIterator batchIterator;
        Device::FlushVertexProgramState();
        renderengine::Device::BeginDirectDraw(drawParameters, batchIterator);

        while (numCoronasLeft)
        {
            u32 numCoronas = numCoronasLeft > maxCoronasPerBatch ? maxCoronasPerBatch : numCoronasLeft;

            if (batchIterator.BeginBatch(numCoronas * 4, vertexIterator))
            {
                for (u32 i = 0; i < numCoronas; ++i)
                {
                    f32 sizeX = coronas->mvSize.GetX();
                    f32 sizeY = coronas->mvSize.GetY();
                    f32 oneMinusSizeX = -sizeX;
                    f32 oneMinusSizeY = -sizeY;

                    Vector4 positionAndDistance(coronas->mvPosition);
                    positionAndDistance.W() = coronas->mfDistance;

                    vertexIterator.Write(positionAndDistance, coronas->mvDirection,
                        Vector4(s_atlasUVs[coronas->miTextureID * 4 + 0].GetX(), s_atlasUVs[coronas->miTextureID * 4 + 0].GetY(), oneMinusSizeX, sizeY), coronas->muColour);
                    vertexIterator.Write(positionAndDistance, coronas->mvDirection,
                        Vector4(s_atlasUVs[coronas->miTextureID * 4 + 1].GetX(), s_atlasUVs[coronas->miTextureID * 4 + 1].GetY(), sizeX, sizeY), coronas->muColour);
                    vertexIterator.Write(positionAndDistance, coronas->mvDirection,
                        Vector4(s_atlasUVs[coronas->miTextureID * 4 + 2].GetX(), s_atlasUVs[coronas->miTextureID * 4 + 2].GetY(), sizeX, oneMinusSizeY), coronas->muColour);
                    vertexIterator.Write(positionAndDistance, coronas->mvDirection,
                        Vector4(s_atlasUVs[coronas->miTextureID * 4 + 3].GetX(), s_atlasUVs[coronas->miTextureID * 4 + 3].GetY(), oneMinusSizeX, oneMinusSizeY), coronas->muColour);

                    ++coronas;
                }
                batchIterator.EndBatch(vertexIterator);
            }
            numCoronasLeft -= numCoronas;
        }
        renderengine::Device::EndDirectDraw(batchIterator);
    }
}

#endif // RENDERENGINE_CORONARENDERER_H
