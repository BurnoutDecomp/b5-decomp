#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include "types.hpp"
#include "rw/core/base/endianswap.h"         // rw::EndianSwap / EndianSwapArray
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr
#include <cstring>

// BrnFlapt::MovieClip member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.
// This TU (class:BrnFlapt::MovieClip) bodies the two X360-emitted functions:
//
//   GetKeyframeForFrame    @ 0x8246B098
//   FindLabelledFrameIndex @ 0x8246B190
//
// Both originally streamed a dynamic failure message into the assert buffer via
// CgsDev::StrStreamBase (the "Tried to get frame N when num frames=M" / "Tried to
// find missing frame labelled 0xID, string=..." text). Under the project's house
// CGS_ASSERT the message is forwarded as a single static string and the streamed
// construction is semantically vacuous (the assert is advisory and only runs on
// failure); the observable behaviour — the value returned on the success path — is
// unchanged. The X360-baked BrnFlaptFile.h file/line cites are discarded per
// project convention.

#define CGS_ARTIST_BRNFLAPTFILE_FILE "..\\..\\..\\SharedClasses\\Gui/Flapt/BrnFlaptFile.cpp"

namespace BrnFlapt
{

FlaptFile* FlaptFile::mpFlaptFile = 0;

// Relocation of the serialised image, from the PS3 line table (BrnFlaptFile.cpp :66..:1067) and ARTIST 0x82470B08..0x8247160C. Each
// record relocates its own pointers. The EndianSwap calls and their loops emit no code in ARTIST beyond Mesh's alignment assert;
// the PS3 build keeps the loops over the frames, the vertices and the placed children empty as well.
// Which members are swapped: DWARF lists one rw::EndianSwap instance per type below (BrnGuiFlaptUnity), and the PS3 line gaps have
// room for exactly one line per member (MovieClip::FixUp :528..:543, FlaptFile::FixDown :947..:965). The packed vertex colour has
// no overload in that list.
void HashedString::FixDown(const void* lpBaseData)
{
    mpacDEBUGString = rw::RwPtrSubtractBasePtr(mpacDEBUGString, lpBaseData);
    rw::EndianSwap(muHash);
    rw::EndianSwap(mpacDEBUGString);
}

void HashedString::FixUp(const void* lpBaseData)
{
    rw::EndianSwap(muHash);
    rw::EndianSwap(mpacDEBUGString);

    mpacDEBUGString = rw::RwPtrAddBasePtr(mpacDEBUGString, lpBaseData);
}

void Transform::EndianSwap()
{
    rw::EndianSwap(mRightUp);
    rw::EndianSwap(mOriginXYZ);
}

void ColourTransform::EndianSwap()
{
    rw::EndianSwap(mScale);
    rw::EndianSwap(mTranslate);
}

void TextField::FixDown(const void* lpBaseData)
{
    mName.FixDown(lpBaseData);
    rw::EndianSwap(muInitialStringId);
    rw::EndianSwap(mTopLeft);
    rw::EndianSwap(mBottomRight);
}

void TextField::FixUp(const void* lpBaseData)
{
    rw::EndianSwap(muInitialStringId);
    rw::EndianSwap(mTopLeft);
    rw::EndianSwap(mBottomRight);
    mName.FixUp(lpBaseData);
}

void Mesh::EndianSwap()
{
    CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(this) & 0x1) == 0, "(((uint32_t)this) & (0x1)) == 0", CGS_ARTIST_BRNFLAPTFILE_FILE, 209);
    rw::EndianSwap(muVertOffset);
}

void RenderLayerKeyFrame::EndianSwap()
{
    rw::EndianSwap(mxEnabledMovieClips);
    rw::EndianSwap(mxEnabledMeshes);
    rw::EndianSwap(mxEnabledTextFields);
}

void FScriptCommand::EndianSwap()
{
    rw::EndianSwap(muParam16);
}

void KeyFrameAnims::FixDown(const void* lpBaseData)
{
    for (u32 luTransform = 0; luTransform < muNumTransforms; ++luTransform)
    {
        mpaTransforms[luTransform].EndianSwap();
    }
    for (u32 luColourTransform = 0; luColourTransform < muNumColourTransforms; ++luColourTransform)
    {
        mpaColourTransforms[luColourTransform].EndianSwap();
    }
    mpauTransformObjects = rw::RwPtrSubtractBasePtr(mpauTransformObjects, lpBaseData);
    mpaTransforms = rw::RwPtrSubtractBasePtr(mpaTransforms, lpBaseData);
    mpauColourTransformObjects = rw::RwPtrSubtractBasePtr(mpauColourTransformObjects, lpBaseData);
    mpaColourTransforms = rw::RwPtrSubtractBasePtr(mpaColourTransforms, lpBaseData);
    for (u32 luIndex = 0; luIndex < KU_SIZE_PLACED_CHILDREN_BITFIELD; ++luIndex)
    {
        rw::EndianSwap(maxPlacedChildren[luIndex]);
    }
    rw::EndianSwap(mpauTransformObjects);
    rw::EndianSwap(mpaTransforms);
    rw::EndianSwap(mpauColourTransformObjects);
    rw::EndianSwap(mpaColourTransforms);
}

void KeyFrameAnims::FixUp(const void* lpBaseData)
{
    for (u32 luIndex = 0; luIndex < KU_SIZE_PLACED_CHILDREN_BITFIELD; ++luIndex)
    {
        rw::EndianSwap(maxPlacedChildren[luIndex]);
    }

    rw::EndianSwap(mpauTransformObjects);
    rw::EndianSwap(mpaTransforms);
    rw::EndianSwap(mpauColourTransformObjects);
    rw::EndianSwap(mpaColourTransforms);

    mpauTransformObjects = rw::RwPtrAddBasePtr(mpauTransformObjects, lpBaseData);
    mpaTransforms = rw::RwPtrAddBasePtr(mpaTransforms, lpBaseData);
    mpauColourTransformObjects = rw::RwPtrAddBasePtr(mpauColourTransformObjects, lpBaseData);
    mpaColourTransforms = rw::RwPtrAddBasePtr(mpaColourTransforms, lpBaseData);
    for (u32 luTransform = 0; luTransform < muNumTransforms; ++luTransform)
    {
        mpaTransforms[luTransform].EndianSwap();
    }
    for (u32 luColourTransform = 0; luColourTransform < muNumColourTransforms; ++luColourTransform)
    {
        mpaColourTransforms[luColourTransform].EndianSwap();
    }
}

// ---- MovieClip::FixDown @ 0x82470B08 ------------------------------------
void MovieClip::FixDown(const void* lpBaseData)
{
    if (mpauFrameToKeyFrameMap != 0)
    {
        for (u32 luFrame = 0; luFrame < muNumFramesInTimeline; ++luFrame)
        {
            rw::EndianSwap(mpauFrameToKeyFrameMap[luFrame]);
        }
        mpauFrameToKeyFrameMap = rw::RwPtrSubtractBasePtr(mpauFrameToKeyFrameMap, lpBaseData);
    }

    for (u32 luKeyFrame = 0; luKeyFrame < muNumKeyFrames; ++luKeyFrame)
    {
        for (u32 luRenderLayer = 0; luRenderLayer < muNumRenderLayers; ++luRenderLayer)
        {
            mpaKeyFrames[luKeyFrame * muNumRenderLayers + luRenderLayer].EndianSwap();
        }
        mpaKeyFrameAnims[luKeyFrame].FixDown(lpBaseData);
    }

    if (mpaFScriptStream != 0)
    {
        for (u32 luCommand = 0; luCommand < muNumFScriptCommands; ++luCommand)
        {
            mpaFScriptStream[luCommand].EndianSwap();
        }
        mpaFScriptStream = rw::RwPtrSubtractBasePtr(mpaFScriptStream, lpBaseData);
    }

    for (u32 luChild = 0; luChild < muNumChildren; ++luChild)
    {
        rw::EndianSwap(mpauChildMovieClips[luChild]);
        mpaChildNames[luChild].FixDown(lpBaseData);
    }
    for (u32 luMesh = 0; luMesh < muNumMeshes; ++luMesh)
    {
        mpaMeshes[luMesh].EndianSwap();
    }
    for (u32 luTextField = 0; luTextField < muNumTextFields; ++luTextField)
    {
        mpaTextFields[luTextField].FixDown(lpBaseData);
        mpaTextFieldNames[luTextField].FixDown(lpBaseData);
    }
    for (u32 luLabelledFrame = 0; luLabelledFrame < muNumLabelledFrames; ++luLabelledFrame)
    {
        mpaFrameLabels[luLabelledFrame].FixDown(lpBaseData);
        rw::EndianSwap(mpauLabelledFrameIds[luLabelledFrame]);
    }

    if (mpcComponentName != 0)
    {
        mpcComponentName = rw::RwPtrSubtractBasePtr(mpcComponentName, lpBaseData);
    }

    mpFile = rw::RwPtrSubtractBasePtr(mpFile, lpBaseData);
    mpaRenderLayers = rw::RwPtrSubtractBasePtr(mpaRenderLayers, lpBaseData);
    mpaKeyFrames = rw::RwPtrSubtractBasePtr(mpaKeyFrames, lpBaseData);
    mpaKeyFrameAnims = rw::RwPtrSubtractBasePtr(mpaKeyFrameAnims, lpBaseData);
    mpauChildMovieClips = rw::RwPtrSubtractBasePtr(mpauChildMovieClips, lpBaseData);
    mpaChildNames = rw::RwPtrSubtractBasePtr(mpaChildNames, lpBaseData);
    mpaMeshes = rw::RwPtrSubtractBasePtr(mpaMeshes, lpBaseData);
    mpaTextFields = rw::RwPtrSubtractBasePtr(mpaTextFields, lpBaseData);
    mpaTextFieldNames = rw::RwPtrSubtractBasePtr(mpaTextFieldNames, lpBaseData);
    mpaFrameLabels = rw::RwPtrSubtractBasePtr(mpaFrameLabels, lpBaseData);
    mpauLabelledFrameIds = rw::RwPtrSubtractBasePtr(mpauLabelledFrameIds, lpBaseData);

    rw::EndianSwap(muNumFramesInTimeline);
    rw::EndianSwap(muNumKeyFrames);
    rw::EndianSwap(mpFile);
    rw::EndianSwap(mpauFrameToKeyFrameMap);
    rw::EndianSwap(mpaRenderLayers);
    rw::EndianSwap(mpaKeyFrames);
    rw::EndianSwap(mpaKeyFrameAnims);
    rw::EndianSwap(mpaFScriptStream);
    rw::EndianSwap(mpauChildMovieClips);
    rw::EndianSwap(mpaChildNames);
    rw::EndianSwap(mpaMeshes);
    rw::EndianSwap(mpaTextFields);
    rw::EndianSwap(mpaTextFieldNames);
    rw::EndianSwap(mpaFrameLabels);
    rw::EndianSwap(mpauLabelledFrameIds);
    rw::EndianSwap(mpcComponentName);
}

// ---- MovieClip::FixUp @ 0x82470D70 --------------------------------------
void MovieClip::FixUp(const void* lpBaseData)
{
    rw::EndianSwap(muNumFramesInTimeline);
    rw::EndianSwap(muNumKeyFrames);
    rw::EndianSwap(mpFile);
    rw::EndianSwap(mpauFrameToKeyFrameMap);
    rw::EndianSwap(mpaRenderLayers);
    rw::EndianSwap(mpaKeyFrames);
    rw::EndianSwap(mpaKeyFrameAnims);
    rw::EndianSwap(mpaFScriptStream);
    rw::EndianSwap(mpauChildMovieClips);
    rw::EndianSwap(mpaChildNames);
    rw::EndianSwap(mpaMeshes);
    rw::EndianSwap(mpaTextFields);
    rw::EndianSwap(mpaTextFieldNames);
    rw::EndianSwap(mpaFrameLabels);
    rw::EndianSwap(mpauLabelledFrameIds);
    rw::EndianSwap(mpcComponentName);

    mpFile = rw::RwPtrAddBasePtr(mpFile, lpBaseData);
    mpaRenderLayers = rw::RwPtrAddBasePtr(mpaRenderLayers, lpBaseData);
    mpaKeyFrames = rw::RwPtrAddBasePtr(mpaKeyFrames, lpBaseData);
    mpaKeyFrameAnims = rw::RwPtrAddBasePtr(mpaKeyFrameAnims, lpBaseData);
    mpauChildMovieClips = rw::RwPtrAddBasePtr(mpauChildMovieClips, lpBaseData);
    mpaChildNames = rw::RwPtrAddBasePtr(mpaChildNames, lpBaseData);
    mpaMeshes = rw::RwPtrAddBasePtr(mpaMeshes, lpBaseData);
    mpaTextFields = rw::RwPtrAddBasePtr(mpaTextFields, lpBaseData);
    mpaTextFieldNames = rw::RwPtrAddBasePtr(mpaTextFieldNames, lpBaseData);
    mpaFrameLabels = rw::RwPtrAddBasePtr(mpaFrameLabels, lpBaseData);
    mpauLabelledFrameIds = rw::RwPtrAddBasePtr(mpauLabelledFrameIds, lpBaseData);

    if (mpcComponentName != 0)
    {
        mpcComponentName = rw::RwPtrAddBasePtr(mpcComponentName, lpBaseData);
    }

    if (mpauFrameToKeyFrameMap != 0)
    {
        mpauFrameToKeyFrameMap = rw::RwPtrAddBasePtr(mpauFrameToKeyFrameMap, lpBaseData);
        for (u32 luFrame = 0; luFrame < muNumFramesInTimeline; ++luFrame)
        {
            rw::EndianSwap(mpauFrameToKeyFrameMap[luFrame]);
        }
    }

    for (u32 luKeyFrame = 0; luKeyFrame < muNumKeyFrames; ++luKeyFrame)
    {
        for (u32 luRenderLayer = 0; luRenderLayer < muNumRenderLayers; ++luRenderLayer)
        {
            mpaKeyFrames[luKeyFrame * muNumRenderLayers + luRenderLayer].EndianSwap();
        }
        mpaKeyFrameAnims[luKeyFrame].FixUp(lpBaseData);
    }

    if (mpaFScriptStream != 0)
    {
        mpaFScriptStream = rw::RwPtrAddBasePtr(mpaFScriptStream, lpBaseData);
        for (u32 luCommand = 0; luCommand < muNumFScriptCommands; ++luCommand)
        {
            mpaFScriptStream[luCommand].EndianSwap();
        }
    }

    for (u32 luChild = 0; luChild < muNumChildren; ++luChild)
    {
        rw::EndianSwap(mpauChildMovieClips[luChild]);
        mpaChildNames[luChild].FixUp(lpBaseData);
    }
    for (u32 luMesh = 0; luMesh < muNumMeshes; ++luMesh)
    {
        mpaMeshes[luMesh].EndianSwap();
    }
    for (u32 luTextField = 0; luTextField < muNumTextFields; ++luTextField)
    {
        mpaTextFields[luTextField].FixUp(lpBaseData);
        mpaTextFieldNames[luTextField].FixUp(lpBaseData);
    }
    for (u32 luLabelledFrame = 0; luLabelledFrame < muNumLabelledFrames; ++luLabelledFrame)
    {
        mpaFrameLabels[luLabelledFrame].FixUp(lpBaseData);
        rw::EndianSwap(mpauLabelledFrameIds[luLabelledFrame]);
    }
}

void FileDebugData::FixDown(const void* lpBaseData)
{
    for (u32 luString = 0; luString < muNumStrings; ++luString)
    {
        mpapStrings[luString] = rw::RwPtrSubtractBasePtr(mpapStrings[luString], lpBaseData);
        rw::EndianSwap(mpapStrings[luString]);
    }
    mpapStrings = rw::RwPtrSubtractBasePtr(mpapStrings, lpBaseData);
    rw::EndianSwap(muNumStrings);
    rw::EndianSwap(mpapStrings);
}

void FileDebugData::FixUp(const void* lpBaseData)
{
    rw::EndianSwap(muNumStrings);
    rw::EndianSwap(mpapStrings);

    mpapStrings = rw::RwPtrAddBasePtr(mpapStrings, lpBaseData);
    for (u32 luString = 0; luString < muNumStrings; ++luString)
    {
        rw::EndianSwap(mpapStrings[luString]);
        mpapStrings[luString] = rw::RwPtrAddBasePtr(mpapStrings[luString], lpBaseData);
    }
}

void TriggerParameters::FixDown(const void* lpBaseData)
{
    u32 luIndex;
    for (luIndex = 0; luIndex < KU_MAX_TRIGGER_PARAMETERS; ++luIndex)
    {
        if (mapcParameters[luIndex] != 0)
        {
            mapcParameters[luIndex] = rw::RwPtrSubtractBasePtr(mapcParameters[luIndex], lpBaseData);
            rw::EndianSwap(mapcParameters[luIndex]);
        }
    }
}

void TriggerParameters::FixUp(const void* lpBaseData)
{
    u32 luIndex;
    for (luIndex = 0; luIndex < KU_MAX_TRIGGER_PARAMETERS; ++luIndex)
    {
        if (mapcParameters[luIndex] != 0)
        {
            rw::EndianSwap(mapcParameters[luIndex]);
            mapcParameters[luIndex] = rw::RwPtrAddBasePtr(mapcParameters[luIndex], lpBaseData);
        }
    }
}

void FontStyle::FixDown(const void* lpBaseData)
{
    mpacFontName = rw::RwPtrSubtractBasePtr(mpacFontName, lpBaseData);

    rw::EndianSwap(mpacFontName);
    rw::EndianSwap(muColour);
    rw::EndianSwap(mfFontHeight);
}

void FontStyle::FixUp(const void* lpBaseData)
{
    rw::EndianSwap(mpacFontName);
    rw::EndianSwap(muColour);
    rw::EndianSwap(mfFontHeight);

    mpacFontName = rw::RwPtrAddBasePtr(mpacFontName, lpBaseData);
}

// ---- FlaptFile::FixDown @ 0x82470FD8 ------------------------------------
void FlaptFile::FixDown(const void* lpBaseData)
{
    // ARTIST 0x82470FF8 streams the expected version as u32 and the byte field as s32.
    CGS_ASSERT_STREAM_AT(muVersion == KU_VERSION,
        "Bad FlaptFile version when fixing down. Expected=" << KU_VERSION << ", actual=" << muVersion,
        CGS_ARTIST_BRNFLAPTFILE_FILE, 880);

    for (u32 luMovieClip = 0; luMovieClip < muNumMovieClips; ++luMovieClip)
    {
        mpaMovieClips[luMovieClip].FixDown(lpBaseData);
    }
    for (u32 luVert = 0; luVert < muNumVerts; ++luVert)
    {
        rw::EndianSwap(mpaVerts[luVert].mv2Pos);
        rw::EndianSwap(mpaVerts[luVert].mv2Tex0UV);
    }
    for (u32 luFontStyle = 0; luFontStyle < muNumFontStyles; ++luFontStyle)
    {
        mpaFontStyles[luFontStyle].FixDown(lpBaseData);
    }
    for (u32 luComponent = 0; luComponent < muNumComponents; ++luComponent)
    {
        mpaComponentNames[luComponent].FixDown(lpBaseData);
    }
    for (u32 luTriggerParameter = 0; luTriggerParameter < muNumTriggerParameters; ++luTriggerParameter)
    {
        mpaTriggerParameters[luTriggerParameter].FixDown(lpBaseData);
    }
    for (u32 luString = 0; luString < muNumStrings; ++luString)
    {
        mpapStrings[luString] = rw::RwPtrSubtractBasePtr(mpapStrings[luString], lpBaseData);
        rw::EndianSwap(mpapStrings[luString]);
    }
    for (u32 luSpecialTextures = 0; luSpecialTextures < muNumSpecialTextures; ++luSpecialTextures)
    {
        mpapSpecialTextureNames[luSpecialTextures] = rw::RwPtrSubtractBasePtr(mpapSpecialTextureNames[luSpecialTextures], lpBaseData);
        rw::EndianSwap(mpapSpecialTextureNames[luSpecialTextures]);
    }
    mDEBUGData.FixDown(lpBaseData);

    mpaMovieClips = rw::RwPtrSubtractBasePtr(mpaMovieClips, lpBaseData);
    mpapTextures = rw::RwPtrSubtractBasePtr(mpapTextures, lpBaseData);
    mpaVerts = rw::RwPtrSubtractBasePtr(mpaVerts, lpBaseData);
    mpaFontStyles = rw::RwPtrSubtractBasePtr(mpaFontStyles, lpBaseData);
    mpaComponentNames = rw::RwPtrSubtractBasePtr(mpaComponentNames, lpBaseData);
    mpaComponentPaths = rw::RwPtrSubtractBasePtr(mpaComponentPaths, lpBaseData);
    mpaTriggerParameters = rw::RwPtrSubtractBasePtr(mpaTriggerParameters, lpBaseData);
    mpapStrings = rw::RwPtrSubtractBasePtr(mpapStrings, lpBaseData);
    if (mpapSpecialTextureNames != 0)
    {
        mpapSpecialTextureNames = rw::RwPtrSubtractBasePtr(mpapSpecialTextureNames, lpBaseData);
    }

    rw::EndianSwap(muSizeInBytes);
    rw::EndianSwap(mfTimePerFrame);
    rw::EndianSwap(muNumMovieClips);
    rw::EndianSwap(mpaMovieClips);
    rw::EndianSwap(muNumTextures);
    rw::EndianSwap(mpapTextures);
    rw::EndianSwap(muNumVerts);
    rw::EndianSwap(mpaVerts);
    rw::EndianSwap(muNumFontStyles);
    rw::EndianSwap(mpaFontStyles);
    rw::EndianSwap(muNumComponents);
    rw::EndianSwap(mpaComponentNames);
    rw::EndianSwap(mpaComponentPaths);
    rw::EndianSwap(muNumTriggerParameters);
    rw::EndianSwap(mpaTriggerParameters);
    rw::EndianSwap(muNumStrings);
    rw::EndianSwap(mpapStrings);
    rw::EndianSwap(muNumSpecialTextures);
    rw::EndianSwap(mpapSpecialTextureNames);
}

// ---- FlaptFile::FixUp @ 0x824712F0 --------------------------------------
void FlaptFile::FixUp(const void* lpBaseData)
{
    // ARTIST 0x82471310 streams the expected version as u32 and the byte field as s32.
    CGS_ASSERT_STREAM_AT(muVersion == KU_VERSION,
        "Bad FlaptFile version when fixing up. Expected=" << KU_VERSION << ", actual=" << muVersion,
        CGS_ARTIST_BRNFLAPTFILE_FILE, 979);

    mpFlaptFile = this;

    rw::EndianSwap(muSizeInBytes);
    rw::EndianSwap(mfTimePerFrame);
    rw::EndianSwap(muNumMovieClips);
    rw::EndianSwap(mpaMovieClips);
    rw::EndianSwap(muNumTextures);
    rw::EndianSwap(mpapTextures);
    rw::EndianSwap(muNumVerts);
    rw::EndianSwap(mpaVerts);
    rw::EndianSwap(muNumFontStyles);
    rw::EndianSwap(mpaFontStyles);
    rw::EndianSwap(muNumComponents);
    rw::EndianSwap(mpaComponentNames);
    rw::EndianSwap(mpaComponentPaths);
    rw::EndianSwap(muNumTriggerParameters);
    rw::EndianSwap(mpaTriggerParameters);
    rw::EndianSwap(muNumStrings);
    rw::EndianSwap(mpapStrings);
    rw::EndianSwap(muNumSpecialTextures);
    rw::EndianSwap(mpapSpecialTextureNames);

    mpaMovieClips = rw::RwPtrAddBasePtr(mpaMovieClips, lpBaseData);
    mpapTextures = rw::RwPtrAddBasePtr(mpapTextures, lpBaseData);
    mpaVerts = rw::RwPtrAddBasePtr(mpaVerts, lpBaseData);
    mpaFontStyles = rw::RwPtrAddBasePtr(mpaFontStyles, lpBaseData);
    mpaComponentNames = rw::RwPtrAddBasePtr(mpaComponentNames, lpBaseData);
    mpaComponentPaths = rw::RwPtrAddBasePtr(mpaComponentPaths, lpBaseData);
    mpaTriggerParameters = rw::RwPtrAddBasePtr(mpaTriggerParameters, lpBaseData);
    mpapStrings = rw::RwPtrAddBasePtr(mpapStrings, lpBaseData);
    if (mpapSpecialTextureNames != 0)
    {
        mpapSpecialTextureNames = rw::RwPtrAddBasePtr(mpapSpecialTextureNames, lpBaseData);
    }

    for (u32 luMovieClip = 0; luMovieClip < muNumMovieClips; ++luMovieClip)
    {
        mpaMovieClips[luMovieClip].FixUp(lpBaseData);
    }
    for (u32 luVert = 0; luVert < muNumVerts; ++luVert)
    {
        rw::EndianSwap(mpaVerts[luVert].mv2Pos);
        rw::EndianSwap(mpaVerts[luVert].mv2Tex0UV);
    }
    for (u32 luFontStyle = 0; luFontStyle < muNumFontStyles; ++luFontStyle)
    {
        mpaFontStyles[luFontStyle].FixUp(lpBaseData);
    }
    for (u32 luComponent = 0; luComponent < muNumComponents; ++luComponent)
    {
        mpaComponentNames[luComponent].FixUp(lpBaseData);
    }
    for (u32 luTriggerParameter = 0; luTriggerParameter < muNumTriggerParameters; ++luTriggerParameter)
    {
        mpaTriggerParameters[luTriggerParameter].FixUp(lpBaseData);
    }
    for (u32 luString = 0; luString < muNumStrings; ++luString)
    {
        rw::EndianSwap(mpapStrings[luString]);
        mpapStrings[luString] = rw::RwPtrAddBasePtr(mpapStrings[luString], lpBaseData);
    }
    mDEBUGData.FixUp(lpBaseData);
    for (u32 luSpecialTextures = 0; luSpecialTextures < muNumSpecialTextures; ++luSpecialTextures)
    {
        rw::EndianSwap(mpapSpecialTextureNames[luSpecialTextures]);
        mpapSpecialTextureNames[luSpecialTextures] = rw::RwPtrAddBasePtr(mpapSpecialTextureNames[luSpecialTextures], lpBaseData);
    }
}

// ---- FlaptFile::SetSpecialTexture @ 0x8246D750 ---------------------------
// FixUp publishes the currently loaded file in mpFlaptFile. Special textures
// occupy the final muNumSpecialTextures slots of the texture table; replace the
// slot whose authored name matches the requested name.
void FlaptFile::SetSpecialTexture(GuiTexture* lpFLAptCustomTexture,
                                  const char* lpcSpecialTextureName)
{
    if (mpFlaptFile == 0)
        return;

    for (u32 luSpecialTexture = 0;
         luSpecialTexture < mpFlaptFile->muNumSpecialTextures;
         ++luSpecialTexture)
    {
        if (std::strcmp(reinterpret_cast<const char*>(mpFlaptFile->mpapSpecialTextureNames[luSpecialTexture]),
                        lpcSpecialTextureName) == 0)
        {
            const u32 luTexture = mpFlaptFile->muNumTextures
                                - mpFlaptFile->muNumSpecialTextures
                                + luSpecialTexture;
            mpFlaptFile->mpapTextures[luTexture] = lpFLAptCustomTexture;
            return;
        }
    }
}

}
