#ifndef BRN_FLAPT_FILE_H
#define BRN_FLAPT_FILE_H

#include "types.hpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // ARTIST: VEC_EPSILON is the Flapt unity's last start-up constant (0x82CD0B78)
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

    struct HashedString
    {
        u32         muHash;
        const char* mpacDEBUGString;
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
    };

    struct FontStyle
    {
        char* mpacFontName;
        u32   muColour;
        f32   mfFontHeight;
    };

    struct Mesh
    {
        s8  miTextureId;
        u8  muNumVerts;
        u16 muVertOffset;
    };

    struct FloatVector4
    {
        f32 x;
        f32 y;
        f32 z;
        f32 w;
    };

    // The authored transform and colour-transform records are both two packed
    // Vector4 lanes (32 bytes, 16-byte aligned) in the serialised image. They
    // are distinct records in the DecFIGS declaration and feed different rows
    // of the live Im2dTransform.
    struct CGS_ALIGN(16) Transform
    {
        FloatVector4 mRightUp;
        FloatVector4 mOriginXYZ;
    };

    struct CGS_ALIGN(16) ColourTransform
    {
        FloatVector4 mScale;
        FloatVector4 mTranslate;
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
    };

    struct RenderLayerKeyFrame
    {
        u32 mxEnabledMovieClips;
        u32 mxEnabledMeshes;
        u32 mxEnabledTextFields;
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
    };

    struct IndexPath
    {
        u8 muDepth;
        u8 mauPath[32];
    };

    struct TriggerParameters
    {
        const char* mapcParameters[4];
    };

    struct FileDebugData
    {
        u32          muNumStrings;
        const char** mpapStrings;
    };

    struct MovieClip
    {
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
        const char*         mpcComponentName;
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
        const CgsUnicode::CgsUtf8** mpapStrings;
        u32          muNumSpecialTextures;
        const char** mpapSpecialTextureNames;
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
