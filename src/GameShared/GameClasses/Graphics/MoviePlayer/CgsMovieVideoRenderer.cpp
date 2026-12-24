#include "SDKs/RenderEngineClub/MAIN/components/src/texture2d.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "GameShared/GameClasses/Graphics/MoviePlayer/CgsMovieVideoRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Graphics/MoviePlayer/CgsMoviePlayer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include <cstddef>
#include <cstring>

#include <new>   // ::operator delete

// CgsGraphics::MovieVideoRenderer position/scale/delay control surface, reconstructed from
// BURNOUT_X360_ARTIST.XEX. The renderer always presents the movie frame full-screen at the default
// transform: position queries assert-false and return 0, scale queries assert-false and return the
// identity 1, the position setters accept only 0 (flt_82001CC0), the scale setters accept only 1
// (flt_82001C98), and the renderer adds no rendering delay.

#define CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\movieplayer\\CgsMovieVideoRenderer.h"

#define CGS_ARTIST_MOVIE_RENDERER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\MoviePlayer/CgsMovieVideoRenderer.cpp"

namespace CgsGraphics
{
    MovieVideoRenderer::TextureInfoType::TextureInfoType()
        : mTextureResource(0), mpTexture(0), mTextureStateResource(0), mpTextureState(0) {}

    MovieVideoRenderer::MovieVideoRenderer()
        : mpParentMoviePlayer(0), mpAllocator(0), mpReleaseFunc(0),
          mpReleaseFuncContext(0), muWidth(0), muHeight(0), muTextureIndex(0),
          mJob(0)
    {
        miMoviePlayerPM1 = miMoviePlayerPM2 = -1;
    }

    MovieVideoRenderer::~MovieVideoRenderer()
    {
        for (u32 i = 0; i < KU_NUM_TEXTURES; ++i)
        {
            TextureInfoType& lrTexture = maTextureInfoTypes[i];
            if (lrTexture.mpTexture != 0)
            {
                lrTexture.mpTexture->Release();
                // ARTIST assertion at 0x827EAAEC.
                CGS_ASSERT_AT(lrTexture.mpTextureState != 0,
                    "maTextureInfoTypes[i].mpTextureState",
                    CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 144);
            }
        }
    }

    MovieVideoRenderer* MovieVideoRenderer::Initialize(rw::Resource& resource)
    {
        // DecFIGS CgsMovieVideoRenderer.cpp:95 and PS3 0xAB9494 place the
        // renderer in resource lane zero. ARTIST inlines it at 0x827FAEE8-0x827FAF04.
        MovieVideoRenderer* vrenderer = new (resource.GetMemoryResource()) MovieVideoRenderer();
        return vrenderer;
    }

    void MovieVideoRenderer::Init(EA::Allocator::ICoreAllocator* lpAllocator, unsigned int luWidth,
                                  unsigned int luHeight)
    {
        CGS_STATIC_ASSERT((offsetof(MovieVideoRenderer, mJob) == 0x180),
                          "ARTIST Init at 0x827FB018 passes the job at 0x180");
        CGS_STATIC_ASSERT((offsetof(MovieVideoRenderer, miMoviePlayerPM1) == 0x4D0),
                          "ARTIST constructor at 0x827EF388 stores PM1 at 0x4D0");
        CGS_STATIC_ASSERT((sizeof(MovieVideoRenderer) == 0x500),
                          "ARTIST resource allocation at 0x827FAE60 reserves 0x500 bytes");

        mpAllocator = lpAllocator;
        muWidth = luWidth;
        muHeight = luHeight;
        mJob.Clear();
        for (u32 i = 0; i < KU_NUM_TEXTURES; ++i)
            CreateOutputTexture(&maTextureInfoTypes[i], luWidth, luHeight);
    }

    // ARTIST 0x827F8120
    void MovieVideoRenderer::CreateOutputTexture(TextureInfoType* lpTextureTypeInfo,
                                                 u32 luWidth, u32 luHeight)
    {
        renderengine::Texture2D::Parameters lTextureParameters;
        lTextureParameters.muFlags = 0;
        lTextureParameters.muWidth = luWidth;
        lTextureParameters.muHeight = luHeight;
        lTextureParameters.muNumLevels = 1;
        lTextureParameters.meFormat = renderengine::PIXELFORMAT_A8R8G8B8;

        const rw::ResourceDescriptor lTextureDescriptor =
            renderengine::Texture2D::GetResourceDescriptor(lTextureParameters);
        const rw::Resource lTextureResource =
            mpParentMoviePlayer->mpRwAllocator->DoAllocate(lTextureDescriptor, 0);
        lpTextureTypeInfo->mTextureResource = lTextureResource;
        if (!lpTextureTypeInfo->mTextureResource.m_baseResources[2])
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpTextureTypeInfo->mTextureResource.GetPhysicalMemoryResource()",
                                       CGS_ASSERT_LOCATION(CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 566));
            CgsDev::Assert::EndAssert();
        }

        lpTextureTypeInfo->mpTexture =
            renderengine::Texture2D::Initialize(lpTextureTypeInfo->mTextureResource, lTextureParameters);
        renderengine::Texture::Locked lLockedTexture;
        if (!lpTextureTypeInfo->mpTexture->Lock(renderengine::Texture::LOCK_WRITE, 0, 0, lLockedTexture))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(
                "lpTextureTypeInfo->mpTexture->Lock(rw::graphics::core::Texture2D::LOCK_WRITE, 0, lLockedTexture)",
                CGS_ASSERT_LOCATION(CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 579));
            CgsDev::Assert::EndAssert();
        }
        lpTextureTypeInfo->mpPixelData = static_cast<u32*>(lLockedTexture.mpPixelData);

        renderengine::TextureState::Parameters lStateParameters;
        lStateParameters.muMagFilter = D3DTEXF_LINEAR;
        lStateParameters.muMinFilter = D3DTEXF_LINEAR;
        lStateParameters.muAddressU = D3DTADDRESS_CLAMP;
        lStateParameters.muAddressV = D3DTADDRESS_CLAMP;
        lStateParameters.mpTexture = lpTextureTypeInfo->mpTexture;
        const rw::ResourceDescriptor lStateDescriptor =
            renderengine::TextureState::GetResourceDescriptor(lStateParameters);
        const rw::Resource lTextureStateResource =
            mpParentMoviePlayer->mpRwAllocator->DoAllocate(lStateDescriptor, 0);
        lpTextureTypeInfo->mTextureStateResource = lTextureStateResource;
        lpTextureTypeInfo->mpTextureState =
            renderengine::TextureState::Initialize(lpTextureTypeInfo->mTextureStateResource, lStateParameters);
    }

    unsigned int MovieVideoRenderer::GetNumberOfVideoBuffers(rw::movie::VideoRenderable::VideoFormat)
    {
        return 3; // ARTIST vtable slot 2 folds to 826D7F68.
    }

    void MovieVideoRenderer::SetReleaseRenderableCallback(rw::movie::ReleaseVideoRenderableFunc* lpFunc,
                                                          rw::movie::MovieDecoder* lpContext)
    {
        mpReleaseFunc = lpFunc;
        mpReleaseFuncContext = lpContext;
    }

    void MovieVideoRenderer::Render(rw::movie::VideoRenderable* lpRenderable)
    {
        Render(0, lpRenderable, true); // ARTIST 827FF2B0.
    }

    // ARTIST 0x827EAE48. The movie shader unpacks the three planes from the
    // texture channels, so the CPU writes the planes without converting to RGB.
    void MovieVideoRenderer::EncodeYuvOntoRgbaTexture(rw::movie::VideoRenderable* lpVideoRenderable,
                                                     u32* lpuRgbaPixelData)
    {
        typedef rw::movie::VideoRenderable VideoRenderable;
        CGS_ASSERT_AT(lpVideoRenderable, "lpVideoRenderable", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 241);
        CGS_ASSERT_AT(lpVideoRenderable->GetFormat() == VideoRenderable::VIDEOFORMAT_YV12 ||
                   lpVideoRenderable->GetFormat() == VideoRenderable::VIDEOFORMAT_YV12_BORDER48,
                   "lpVideoRenderable->GetFormat()==rw::movie::VideoRenderable::VIDEOFORMAT_YV12 || lpVideoRenderable->GetFormat()==rw::movie::VideoRenderable::VIDEOFORMAT_YV12_BORDER48", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 245);
        CGS_ASSERT_AT(lpVideoRenderable->GetNumBuffersUsed() == 3,
                   "lpVideoRenderable->GetNumBuffersUsed() == 3", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 247);

        u32 laBufSizes[3];
        VideoRenderable::GetDataBufSizes(lpVideoRenderable->GetWidth(), lpVideoRenderable->GetHeight(),
                                        lpVideoRenderable->GetFormat(), lpVideoRenderable->GetNumBuffersUsed(), laBufSizes);
        CGS_ASSERT_AT(laBufSizes[0] == 4 * laBufSizes[1] && laBufSizes[0] == 4 * laBufSizes[2],
                   "laBufSizes[0] == 4 * laBufSizes[1] && laBufSizes[0] == 4 * laBufSizes[2]", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 265);

        const u8* lpu8Y = lpVideoRenderable->GetData(0);
        const u8* lpu8Cb = lpVideoRenderable->GetData(1);
        const u8* lpu8Cr = lpVideoRenderable->GetData(2);

        const u32 KU_PIXELS_PER_LOOP = 8;
        CGS_ASSERT_AT(lpVideoRenderable->GetWidth() % KU_PIXELS_PER_LOOP == 0,
                   "lpVideoRenderable->GetWidth() % KU_PIXELS_PER_LOOP == 0", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 274);

        // DecFIGS CgsMovieVideoRenderer.cpp:276..:360.
        for (u32 luLineIndex = 0; luLineIndex < lpVideoRenderable->GetHeight(); ++luLineIndex)
        {
            const u8* lpu8YTemp = lpu8Y;
            const u8* lpu8CbTemp = lpu8Cb;
            const u8* lpu8CrTemp = lpu8Cr;
            for (u32 luPixelIndex = 0; luPixelIndex < lpVideoRenderable->GetWidth(); luPixelIndex += KU_PIXELS_PER_LOOP)
            {
                const u8 luY0 = lpu8YTemp[0];
                const u8 luY1 = lpu8YTemp[1];
                const u8 luY2 = lpu8YTemp[2];
                const u8 luY3 = lpu8YTemp[3];
                const u8 luY4 = lpu8YTemp[4];
                const u8 luY5 = lpu8YTemp[5];
                const u8 luY6 = lpu8YTemp[6];
                const u8 luY7 = lpu8YTemp[7];

                const u8 luCb0 = lpu8CbTemp[0];
                const u8 luCb1 = lpu8CbTemp[1];
                const u8 luCb2 = lpu8CbTemp[2];
                const u8 luCb3 = lpu8CbTemp[3];

                const u8 luCr0 = lpu8CrTemp[0];
                const u8 luCr1 = lpu8CrTemp[1];
                const u8 luCr2 = lpu8CrTemp[2];
                const u8 luCr3 = lpu8CrTemp[3];

                const u32 luEncodedYuvPixelPair0 = (luY0 << 16) | (luCb0 << 8) | luCr0;
                const u32 luEncodedYuvPixelPair1 = (luY1 << 16) | (luCb0 << 8) | luCr0;
                const u32 luEncodedYuvPixelPair2 = (luY2 << 16) | (luCb1 << 8) | luCr1;
                const u32 luEncodedYuvPixelPair3 = (luY3 << 16) | (luCb1 << 8) | luCr1;
                const u32 luEncodedYuvPixelPair4 = (luY4 << 16) | (luCb2 << 8) | luCr2;
                const u32 luEncodedYuvPixelPair5 = (luY5 << 16) | (luCb2 << 8) | luCr2;
                const u32 luEncodedYuvPixelPair6 = (luY6 << 16) | (luCb3 << 8) | luCr3;
                const u32 luEncodedYuvPixelPair7 = (luY7 << 16) | (luCb3 << 8) | luCr3;

                lpuRgbaPixelData[0] = luEncodedYuvPixelPair0;
                lpuRgbaPixelData[1] = luEncodedYuvPixelPair1;
                lpuRgbaPixelData[2] = luEncodedYuvPixelPair2;
                lpuRgbaPixelData[3] = luEncodedYuvPixelPair3;
                lpuRgbaPixelData[4] = luEncodedYuvPixelPair4;
                lpuRgbaPixelData[5] = luEncodedYuvPixelPair5;
                lpuRgbaPixelData[6] = luEncodedYuvPixelPair6;
                lpuRgbaPixelData[7] = luEncodedYuvPixelPair7;

                lpu8YTemp += 8;
                lpu8CbTemp += 4;
                lpu8CrTemp += 4;
                lpuRgbaPixelData += 8;
            }

            lpu8Y += lpVideoRenderable->GetStride(0);
            if (luLineIndex & 1)
            {
                lpu8Cb += lpVideoRenderable->GetStride(1);
                lpu8Cr += lpVideoRenderable->GetStride(2);
            }
        }
    }

    // ARTIST 0x827FB060
    void MovieVideoRenderer::Render(s32 liStartRow, rw::movie::VideoRenderable* lpRenderable, bool lbStep)
    {
        CGS_ASSERT_AT(lpRenderable, "lpNewVideoRenderable", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 395);

        TextureInfoType* lpTextureInfoType = &maTextureInfoTypes[muTextureIndex];
        if (lbStep)
            muTextureIndex = (muTextureIndex + 1) & (KU_NUM_TEXTURES - 1);

        EncodeYuvOntoRgbaTexture(lpRenderable, lpTextureInfoType->mpPixelData + lpTextureInfoType->mpTexture->GetWidth() * liStartRow);

        CGS_ASSERT_AT(mpParentMoviePlayer->mpIm2dRenderBuffer, "mpParentMoviePlayer->mpIm2dRenderBuffer", CGS_ARTIST_MOVIE_RENDERER_CPP_FILE, 463);
        const ImRendererBase::StateLibrary& lrStateLibrary = ImRendererBase::GetStateLibrary();
        mpParentMoviePlayer->mpIm2dRenderBuffer->BeginRendering();
        mpParentMoviePlayer->mpIm2dRenderBuffer->SetState(lrStateLibrary.mpBlendState_Standard);
        mpParentMoviePlayer->mpIm2dRenderBuffer->SetState(lrStateLibrary.mpRasterizerState_CullNone);

        // ARTIST 0x827FB170..0x827FB1CC: the four vertices' positions and UVs are stored before the crossfade is
        // evaluated; the colour word is stored last (0x827FB2A0..0x827FB2AC).
        Basic2dColouredTexturedVertex lVertexList[4];
        lVertexList[0].mv2Pos.Set(mpParentMoviePlayer->mfRectLeft, mpParentMoviePlayer->mfRectTop);
        lVertexList[0].mv2Tex0UV.Set(0.0f, 1.0f);
        lVertexList[1].mv2Pos.Set(mpParentMoviePlayer->mfRectLeft, mpParentMoviePlayer->mfRectBottom);
        lVertexList[1].mv2Tex0UV.Set(0.0f, 0.0f);
        lVertexList[2].mv2Pos.Set(mpParentMoviePlayer->mfRectRight, mpParentMoviePlayer->mfRectTop);
        lVertexList[2].mv2Tex0UV.Set(1.0f, 1.0f);
        lVertexList[3].mv2Pos.Set(mpParentMoviePlayer->mfRectRight, mpParentMoviePlayer->mfRectBottom);
        lVertexList[3].mv2Tex0UV.Set(1.0f, 0.0f);

        const s32 liFrameNumber = lpRenderable->GetFrameNumber();
        f32 lfCrossfadeInAlpha = 1.0f;
        if (liFrameNumber < mpParentMoviePlayer->miCrossfadeInFrames)
            lfCrossfadeInAlpha = static_cast<f32>(liFrameNumber) / static_cast<f32>(mpParentMoviePlayer->miCrossfadeInFrames);
        f32 lfCrossfadeOutAlpha = 1.0f;
        const s32 liReverseFrameNumber = -liFrameNumber;
        if (liReverseFrameNumber < mpParentMoviePlayer->miCrossfadeOutFrames)
            lfCrossfadeOutAlpha = static_cast<f32>(liReverseFrameNumber) / static_cast<f32>(mpParentMoviePlayer->miCrossfadeOutFrames);
        const f32 lfCrossfadeAlpha = rw::math::vpu::Min(lfCrossfadeInAlpha, lfCrossfadeOutAlpha);
        // 255.0f is the float at ARTIST 0x82010C20 (0x827FB254).
        const rw::RGBA lVertexColour(255, 255, 255, static_cast<u8>(255.0f * lfCrossfadeAlpha));
        lVertexList[0].mv4Colour = renderengine::RGBA8(lVertexColour);
        lVertexList[1].mv4Colour = renderengine::RGBA8(lVertexColour);
        lVertexList[2].mv4Colour = renderengine::RGBA8(lVertexColour);
        lVertexList[3].mv4Colour = renderengine::RGBA8(lVertexColour);

        mpParentMoviePlayer->mpIm2dRenderBuffer->SetState(lpTextureInfoType->mpTextureState);
        mpParentMoviePlayer->mpIm2dRenderBuffer->SetTransform(Im2dTransform::GetAspectCorrected());
        mpParentMoviePlayer->mpIm2dRenderBuffer->SetProgram(2);
        mpParentMoviePlayer->mpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
        mpParentMoviePlayer->mpIm2dRenderBuffer->SetProgram(0);
        mpParentMoviePlayer->mpIm2dRenderBuffer->EndRendering();

        if (mpReleaseFunc)
            mpReleaseFunc(lpRenderable, mpReleaseFuncContext);
    }

    float MovieVideoRenderer::GetPositionY()
    {
        CGS_ASSERT_AT(false, "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 113);
        return 0.0f;
    }
    // @ 0x827EAC30. Position-X query is unsupported: asserts-false and returns 0.
    float MovieVideoRenderer::GetPositionX()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 112 /* ARTIST 0x827EAC44 */);
        return 0.0f;
    }

    // @ 0x827EACC0. Position-Z query is unsupported: asserts-false and returns 0.
    float MovieVideoRenderer::GetPositionZ()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 114 /* ARTIST 0x827EACD4 */);
        return 0.0f;
    }

    // @ 0x827EAB30. This renderer adds no rendering delay -- returns 0.
    float MovieVideoRenderer::GetRenderingDelay()
    {
        return 0.0f;
    }

    // @ 0x827EADA8. Scale-X query is unsupported: asserts-false and returns identity 1.
    float MovieVideoRenderer::GetScaleX()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 117 /* ARTIST 0x827EADBC */);
        return 1.0f;
    }

    // @ 0x827EADF0. Scale-Y query is unsupported: asserts-false and returns identity 1.
    float MovieVideoRenderer::GetScaleY()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 118 /* ARTIST 0x827EAE04 */);
        return 1.0f;
    }

    // @ 0x827EAB40. Repositioning in X is unsupported: only the default value (0) is accepted;
    // the X360 compares the argument against 0.0 (flt_82001CC0) and asserts only when they differ.
    void MovieVideoRenderer::SetPositionX(float lfPositionX)
    {
        if (lfPositionX != 0.0f)
        {
            CGS_ASSERT_AT(false,
                "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 109 /* ARTIST 0x827EAB64 */);
        }
    }

    // @ 0x827EAB90. Default position Y is 0.0f (flt_82001CC0); any other value asserts.
    void MovieVideoRenderer::SetPositionY(float lfPositionY)
    {
        CGS_ASSERT_AT(lfPositionY == 0.0f,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 110 /* ARTIST 0x827EABB4 */);
    }

    // @ 0x827EABE0. Default position Z is 0.0f (flt_82001CC0); any other value asserts.
    void MovieVideoRenderer::SetPositionZ(float lfPositionZ)
    {
        CGS_ASSERT_AT(lfPositionZ == 0.0f,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 111 /* ARTIST 0x827EAC04 */);
    }

    // @ 0x827EAD08. Default X scale is 1.0f (flt_82001C98); any other value asserts.
    void MovieVideoRenderer::SetScaleX(float lfScaleX)
    {
        CGS_ASSERT_AT(lfScaleX == 1.0f,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 115 /* ARTIST 0x827EAD2C */);
    }

    // @ 0x827EAD58. Default Y scale is 1.0f (flt_82001C98); any other value asserts.
    void MovieVideoRenderer::SetScaleY(float lfScaleY)
    {
        CGS_ASSERT_AT(lfScaleY == 1.0f,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE, 116 /* ARTIST 0x827EAD7C */);
    }

    // MovieVideoRenderer::'vector deleting destructor' @ 0x827EF3A0. The X360 emits the standard
    // MSVC deleting-destructor thunk:
    //   ~MovieVideoRenderer(this);           // bl CgsGraphics__MovieVideoRenderer___MovieVideoRenderer
    //   if (flags & 1)                       // clrlwi r11,r30,31; cmplwi; beq
    //       operator delete(this);           // bl operator_delete (global ::operator delete)
    //   return this;                         // r3 = this on both paths
    // The destructor it calls is the original four-texture teardown above (0x827EAA98); this thunk
    // only wires up the destroy-then-conditionally-free sequence the binary performs.
    MovieVideoRenderer* MovieVideoRendererVectorDeletingDtor(MovieVideoRenderer* lpRenderer, char lcFlags)
    {
        lpRenderer->~MovieVideoRenderer();
        if (lcFlags & 1)
        {
            ::operator delete(lpRenderer);
        }
        return lpRenderer;
    }
}

#undef CGS_ARTIST_MOVIE_RENDERER_CPP_FILE

#undef CGS_ARTIST_CGSMOVIEVIDEORENDERER_FILE
