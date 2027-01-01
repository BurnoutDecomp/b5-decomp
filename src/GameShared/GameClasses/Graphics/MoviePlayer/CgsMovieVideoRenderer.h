#pragma once
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/rwmovie/ivideorenderer.h"
#include "SDKs/EATech/eajobs/job.h"
#include "GameShared/Jobs/MovieTexture/MovieTexture.h"
#include "rw/rwcore_structs.h"
namespace renderengine { class Texture2D; class TextureState; }
namespace BrnGui { class MovieManager; }
namespace CgsGraphics
{
    class MoviePlayer;

    // Original owner: four separately allocated texture/state resources.
    // ARTIST 827EF2E0/827FB000/827FB060, DecFIGS CgsMovieVideoRenderer.h.
    class MovieVideoRenderer : public rw::movie::IVideoRenderer
    {
    public:
        static const u32 KU_NUM_TEXTURES = 4;
        struct TextureInfoType
        {
            rw::Resource mTextureResource;
            renderengine::Texture2D* mpTexture;
            rw::Resource mTextureStateResource;
            renderengine::TextureState* mpTextureState;
            u32* mpPixelData;
            TextureInfoType();
        };

        MovieVideoRenderer();
        ~MovieVideoRenderer() ;
        static rw::ResourceDescriptor GetResourceDescriptor()
        {
            u32 luAlignment = __alignof(MovieVideoRenderer);
            u32 luSize = sizeof(MovieVideoRenderer);
            return rw::ResourceDescriptor(luSize, luAlignment);
        }
        static MovieVideoRenderer* Initialize(rw::Resource& lrResource);
        void SetParentMoviePlayer(MoviePlayer* lpParent) { mpParentMoviePlayer = lpParent; }
        void Init(EA::Allocator::ICoreAllocator*, unsigned int, unsigned int) ;
        unsigned int GetNumberOfVideoBuffers(rw::movie::VideoRenderable::VideoFormat) ;
        float GetRenderingDelay() ;
        void SetReleaseRenderableCallback(rw::movie::ReleaseVideoRenderableFunc*, rw::movie::MovieDecoder*) ;
        void Render(rw::movie::VideoRenderable*) ;
        void Render(s32 liStartRow, rw::movie::VideoRenderable* lpRenderable, bool lbStep);
        void SetPositionX(float) ;
        void SetPositionY(float) ;
        void SetPositionZ(float) ;
        float GetPositionX() ;
        float GetPositionY() ;
        float GetPositionZ() ;
        void SetScaleX(float) ;
        void SetScaleY(float) ;
        float GetScaleX() ;
        float GetScaleY() ;

    private:
        friend class MoviePlayer;
        friend class BrnGui::MovieManager;
        void CreateOutputTexture(TextureInfoType*, u32, u32);
        void EncodeYuvOntoRgbaTexture(rw::movie::VideoRenderable*, u32*);
        MoviePlayer* mpParentMoviePlayer;
        EA::Allocator::ICoreAllocator* mpAllocator;
        rw::movie::ReleaseVideoRenderableFunc* mpReleaseFunc;
        rw::movie::MovieDecoder* mpReleaseFuncContext;
        u32 muWidth, muHeight;
        TextureInfoType maTextureInfoTypes[KU_NUM_TEXTURES];
        u32 muTextureIndex;
        MovieTextureData mJobData;
        __declspec(align(128)) EA::Jobs::Job mJob; // ARTIST Init passes this + 0x180.
        s32 miMoviePlayerPM1, miMoviePlayerPM2;
    };
    MovieVideoRenderer* MovieVideoRendererVectorDeletingDtor(MovieVideoRenderer*, char);
}

#ifndef CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE
#define CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\movieplayer\\CgsMovieVideoRenderer.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGraphics {
    inline float MovieVideoRenderer::GetPositionY()
    {
        CGS_ASSERT_AT(false, "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 113);
        return 0.0f;
    }

    // @ 0x827EAC30. Position-X query is unsupported: asserts-false and returns 0.
    inline float MovieVideoRenderer::GetPositionX()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 112 /* ARTIST 0x827EAC44 */);
        return 0.0f;
    }

    // @ 0x827EACC0. Position-Z query is unsupported: asserts-false and returns 0.
    inline float MovieVideoRenderer::GetPositionZ()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 114 /* ARTIST 0x827EACD4 */);
        return 0.0f;
    }

    // @ 0x827EADA8. Scale-X query is unsupported: asserts-false and returns identity 1.
    inline float MovieVideoRenderer::GetScaleX()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 117 /* ARTIST 0x827EADBC */);
        return 1.0f;
    }

    // @ 0x827EADF0. Scale-Y query is unsupported: asserts-false and returns identity 1.
    inline float MovieVideoRenderer::GetScaleY()
    {
        CGS_ASSERT_AT(false,
            "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 118 /* ARTIST 0x827EAE04 */);
        return 1.0f;
    }

    // @ 0x827EAB40. Repositioning in X is unsupported: only the default value (0) is accepted;
    // the X360 compares the argument against 0.0 (flt_82001CC0) and asserts only when they differ.
    inline void MovieVideoRenderer::SetPositionX(float lfPositionX)
    {
        if (lfPositionX != 0.0f)
        {
            CGS_ASSERT_AT(false,
                "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 109 /* ARTIST 0x827EAB64 */);
        }
    }

    // @ 0x827EAB90. Default position Y is 0.0f (flt_82001CC0); any other value asserts.
    inline void MovieVideoRenderer::SetPositionY(float lfPositionY)
    {
        if (lfPositionY != 0.0f)
        {
            CGS_ASSERT_AT(false,
                "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 110 /* ARTIST 0x827EABB4 */);
        }
    }

    // @ 0x827EABE0. Default position Z is 0.0f (flt_82001CC0); any other value asserts.
    inline void MovieVideoRenderer::SetPositionZ(float lfPositionZ)
    {
        if (lfPositionZ != 0.0f)
        {
            CGS_ASSERT_AT(false,
                "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 111 /* ARTIST 0x827EAC04 */);
        }
    }

    // @ 0x827EAD08. Default X scale is 1.0f (flt_82001C98); any other value asserts.
    inline void MovieVideoRenderer::SetScaleX(float lfScaleX)
    {
        if (lfScaleX != 1.0f)
        {
            CGS_ASSERT_AT(false,
                "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 115 /* ARTIST 0x827EAD2C */);
        }
    }

    // @ 0x827EAD58. Default Y scale is 1.0f (flt_82001C98); any other value asserts.
    inline void MovieVideoRenderer::SetScaleY(float lfScaleY)
    {
        if (lfScaleY != 1.0f)
        {
            CGS_ASSERT_AT(false,
                "false", CGS_ARTIST_CGSMOVIEVIDEORENDERER_H_FILE, 116 /* ARTIST 0x827EAD7C */);
        }
    }
}
