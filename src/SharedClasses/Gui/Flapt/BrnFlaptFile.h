#ifndef BRN_FLAPT_FILE_H
#define BRN_FLAPT_FILE_H

#include "types.hpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // ARTIST: VEC_EPSILON is the Flapt unity's last start-up constant (0x82CD0B78)
#include "rw/math/vpu/types.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector2Template (DWARF SmoothStep::Vector2)

namespace rw { struct Resource; }
namespace renderengine { class Texture; }

// Serialised FLApt movie data.  The declarations below are the full DecFIGS
// member set, widened with the native x64 ABI used by the PC bundle converter.
// ARTIST remains the behavioural authority for FixUp/FixDown and the timeline
// accessors; tools/assets/bundles/flapt_widen.py emits this exact layout.
namespace BrnFlapt
{
    struct FlaptFile;

    // DWARF BrnFlaptFile.h:45..:53
    const u32 KU_MAX_MOVIECLIPS_PER_LAYER = 32;
    const u32 KU_MAX_MESHES_PER_LAYER = 32;
    const u32 KU_MAX_TEXTFIELDS_PER_LAYER = 32;
    const u32 KU_MAX_MOVIECLIP_NESTING = 32;
    const u32 KU_SIZE_PLACED_CHILDREN_BITFIELD = 3;
    const u32 KU_MAX_CHILDREN_PER_MOVIECLIP = 96;
    const u32 KU_MAX_TRIGGER_PARAMETERS = 4;   // DWARF :55

    struct HashedString
    {
        u32         muHash;
        const char* mpacDEBUGString;

        void FixDown(const void* lpBaseData);
        void FixUp(const void* lpBaseData);
    };

    struct TextField
    {
        HashedString mName;
        u16          muInitialStringId;
        u8           muFontStyleIndex;
        u8           mxFlags;
        u8           muAlignment;
        // DWARF BrnFlaptFile.h:195/:196 SmoothStep::Vector2, the rwmath fpu 2-vector (the tree's other SmoothStep::Vector2
        // members use Vector2Template<f32>: BrnActiveRaceCar.h:685); read through X() / Y().
        rw::math::fpu::Vector2Template<f32> mTopLeft;
        rw::math::fpu::Vector2Template<f32> mBottomRight;

        void FixDown(const void* lpBaseData);
        void FixUp(const void* lpBaseData);
    };

    struct FontStyle
    {
        char* mpacFontName;
        u32   muColour;
        f32   mfFontHeight;

        void FixDown(const void* lpBaseData);
        void FixUp(const void* lpBaseData);
    };

    struct Mesh
    {
        s8  miTextureId;
        u8  muNumVerts;
        u16 muVertOffset;

        void EndianSwap();
    };

    // DWARF BrnFlaptFile.h:97/:98 and :112/:113: two Vector4 lanes each (ARTIST ApplyKeyFrame copies them with
    // lvx128 / stvx128, 0x8246F004..0x8246F020).
    struct Transform
    {
        rw::math::vpu::Vector4 mRightUp;
        rw::math::vpu::Vector4 mOriginXYZ;

        void EndianSwap();
    };

    struct ColourTransform
    {
        rw::math::vpu::Vector4 mScale;
        rw::math::vpu::Vector4 mTranslate;

        void EndianSwap();
    };

    struct RenderLayer
    {
        u8 mxFlags;
        u8 muMovieClipOffset;
        u8 muMovieClipCount;
        u8 muMeshOffset;
        u8 muMeshCount;
        u8 muTextFieldOffset;
        u8 muTextFieldCount;

        bool IsMask() const             { return (mxFlags & 1) != 0; }   // DWARF h:263
        bool ShouldPopMaskAfter() const { return (mxFlags & 2) != 0; }   // DWARF h:264
    };

    struct RenderLayerKeyFrame
    {
        u32 mxEnabledMovieClips;
        u32 mxEnabledMeshes;
        u32 mxEnabledTextFields;

        void EndianSwap();
    };

    struct FScriptCommand
    {
        enum TriggerTypes
        {
            E_TRIGGER_SOUND = 0,
            E_TRIGGER_TRANSITIONCOMPLETE = 1,
            E_TRIGGERTYPE_COUNT = 2,
        };

        u8  muCommand;
        u8  muParam8;
        u16 muParam16;

        void EndianSwap();
    };

    struct KeyFrameAnims
    {
        u32             maxPlacedChildren[3];
        u8              muCommandOffset;
        u8              muCommandCount;
        u8              muNumTransforms;
        u8              muNumColourTransforms;
        u8*             mpauTransformObjects;
        Transform*      mpaTransforms;
        u8*             mpauColourTransformObjects;
        ColourTransform* mpaColourTransforms;

        void FixDown(const void* lpBaseData);
        void FixUp(const void* lpBaseData);
    };

    struct IndexPath
    {
        u8 muDepth;
        u8 mauPath[32];
    };

    struct TriggerParameters
    {
        const char* mapcParameters[4];

        void FixDown(const void* lpBaseData);
        void FixUp(const void* lpBaseData);
    };

    struct FileDebugData
    {
        u32    muNumStrings;
        char** mpapStrings;

        void FixDown(const void* lpBaseData);
        void FixUp(const void* lpBaseData);
    };

    struct MovieClip
    {
        u32 GetNumObjects() const { return muNumChildren + muNumMeshes + muNumTextFields; }   // DWARF h:422
        bool IsComponent() const  { return (mxFlags & 1) != 0; }                              // DWARF h:424
        u32 GetKeyframeForFrame(u32 luFrame) const;
        s32 FindLabelledFrameIndex(u32 luLabelHash, const char* lpcDEBUGName) const;
        void FixUp(const void* lpBaseData);
        void FixDown(const void* lpBaseData);

        u8  mxFlags;
        u8  muNumChildren;
        u8  muNumMeshes;
        u8  muNumTextFields;
        u8  muNumRenderLayers;
        u8  muNumLabelledFrames;
        u8  muNumFScriptCommands;
        u8  muPad07;
        u16 muNumFramesInTimeline;
        u16 muNumKeyFrames;

        FlaptFile*          mpFile;
        u16*                mpauFrameToKeyFrameMap;
        RenderLayer*        mpaRenderLayers;
        RenderLayerKeyFrame* mpaKeyFrames;
        KeyFrameAnims*      mpaKeyFrameAnims;
        FScriptCommand*     mpaFScriptStream;
        u16*                mpauChildMovieClips;
        HashedString*       mpaChildNames;
        Mesh*               mpaMeshes;
        TextField*          mpaTextFields;
        HashedString*       mpaTextFieldNames;
        HashedString*       mpaFrameLabels;
        u16*                mpauLabelledFrameIds;
        char*               mpcComponentName;
    };

    struct FlaptFile
    {
        typedef renderengine::Texture                       GuiTexture;
        typedef CgsGraphics::Basic2dColouredTexturedVertex GuiVertex;

        void FixUp(const void* lpBaseData);
        void FixDown(const void* lpBaseData);
        static void SetSpecialTexture(GuiTexture* lpFLAptCustomTexture,
                                      const char* lpcSpecialTextureName);

        static FlaptFile* mpFlaptFile;
        static const u32 KU_VERSION = 12;   // DWARF

        u8   muVersion;
        u8   mau8Pad01[3];
        u32  muSizeInBytes;
        f32  mfTimePerFrame;
        u32  muNumMovieClips;
        MovieClip* mpaMovieClips;

        u32         muNumTextures;
        GuiTexture** mpapTextures;
        u32         muNumVerts;
        GuiVertex*  mpaVerts;
        u32         muNumFontStyles;
        FontStyle*  mpaFontStyles;

        u32          muNumComponents;
        HashedString* mpaComponentNames;
        IndexPath*   mpaComponentPaths;
        u32          muNumTriggerParameters;
        TriggerParameters* mpaTriggerParameters;
        u32          muNumStrings;
        CgsUnicode::CgsUtf8** mpapStrings;
        u32          muNumSpecialTextures;
        CgsUnicode::CgsUtf8** mpapSpecialTextureNames;
        FileDebugData mDEBUGData;
    };

    CGS_STATIC_ASSERT((sizeof(RenderLayer) == 0x07), "FLApt RenderLayer layout");
    CGS_STATIC_ASSERT((sizeof(RenderLayerKeyFrame) == 0x0C), "FLApt RenderLayerKeyFrame layout");
    CGS_STATIC_ASSERT((sizeof(IndexPath) == 0x21), "FLApt IndexPath layout");

    // DecFIGS BrnGuiFlaptUnity puts these bodies in BrnFlaptFile.h.
#define BRN_FLAPT_FILE_ASSERT_FILE "..\\..\\..\\SharedClasses\\Gui/Flapt/BrnFlaptFile.h"

    inline u32 MovieClip::GetKeyframeForFrame(u32 luFrame) const
    {
        CGS_ASSERT_STREAM_AT(luFrame < muNumFramesInTimeline,
                             "Tried to get frame " << luFrame << " when num frames=" << muNumFramesInTimeline,
                             BRN_FLAPT_FILE_ASSERT_FILE, 631);
        if (mpauFrameToKeyFrameMap != 0)
            return mpauFrameToKeyFrameMap[luFrame];
        return luFrame;
    }

    inline s32 MovieClip::FindLabelledFrameIndex(u32 luLabelHash, const char* lpcDEBUGName) const
    {
        const HashedString* lpLabel = mpaFrameLabels;
        for (u32 luLabel = 0; luLabel < muNumLabelledFrames; ++luLabel, ++lpLabel)
        {
            CGS_ASSERT_AT(lpLabel, "lpLabel", BRN_FLAPT_FILE_ASSERT_FILE, 658);
            if (lpLabel->muHash == luLabelHash)
            {
                CGS_ASSERT_AT(mpauLabelledFrameIds, "mpauLabelledFrameIds", BRN_FLAPT_FILE_ASSERT_FILE, 662);
                return mpauLabelledFrameIds[luLabel];
            }
        }

        CGS_FAIL_STREAM_AT("Tried to find missing frame labelled " << luLabelHash << ", string=" << lpcDEBUGName,
                           BRN_FLAPT_FILE_ASSERT_FILE, 667);
        return -1;
    }

#undef BRN_FLAPT_FILE_ASSERT_FILE
}

#endif // BRN_FLAPT_FILE_H
