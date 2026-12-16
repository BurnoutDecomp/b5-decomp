#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include "types.hpp"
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

namespace
{
    template <class T>
    void FixPointer(T*& lrpPointer, const void* lpBaseData)
    {
        // ARTIST 0x824713CC adds the image address to a serialized offset.
        lrpPointer = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lrpPointer) + reinterpret_cast<uintptr_t>(lpBaseData));
    }

    template <class T>
    void FixPointerIfPresent(T*& lrpPointer, const void* lpBaseData)
    {
        if (lrpPointer != 0)
            FixPointer(lrpPointer, lpBaseData);
    }

    template <class T>
    void FixPointerDown(T*& lrpPointer, const void* lpBaseData)
    {
        // ARTIST 0x82471104 subtracts the image address from a live pointer.
        lrpPointer = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lrpPointer) - reinterpret_cast<uintptr_t>(lpBaseData));
    }

    template <class T>
    void FixPointerDownIfPresent(T*& lrpPointer, const void* lpBaseData)
    {
        if (lrpPointer != 0)
            FixPointerDown(lrpPointer, lpBaseData);
    }
}

// ---- MovieClip::FixUp @ 0x82470D70 --------------------------------------
// Relocate the complete authored subgraph. MovieClip::mpFile is serialised as
// zero and deliberately fixes to the image base (the owning FlaptFile).
// DecFIGS BrnFlaptFile.cpp:142/:222 declares both clip fixups with the base pointer.
void MovieClip::FixUp(const void* lpBaseData)
{
    // ARTIST 0x82470D70 stores the same image address in the mutable owner field.
    mpFile = const_cast<FlaptFile*>(static_cast<const FlaptFile*>(lpBaseData));
    FixPointerIfPresent(mpauFrameToKeyFrameMap, lpBaseData);
    FixPointer(mpaRenderLayers, lpBaseData);
    FixPointer(mpaKeyFrames, lpBaseData);
    FixPointer(mpaKeyFrameAnims, lpBaseData);
    FixPointerIfPresent(mpaFScriptStream, lpBaseData);
    FixPointer(mpauChildMovieClips, lpBaseData);
    FixPointer(mpaChildNames, lpBaseData);
    FixPointer(mpaMeshes, lpBaseData);
    FixPointer(mpaTextFields, lpBaseData);
    FixPointer(mpaTextFieldNames, lpBaseData);
    FixPointer(mpaFrameLabels, lpBaseData);
    FixPointer(mpauLabelledFrameIds, lpBaseData);
    FixPointerIfPresent(mpcComponentName, lpBaseData);

    for (u32 luKeyFrame = 0; luKeyFrame < muNumKeyFrames; ++luKeyFrame)
    {
        KeyFrameAnims& lrAnims = mpaKeyFrameAnims[luKeyFrame];
        FixPointer(lrAnims.mpauTransformObjects, lpBaseData);
        FixPointer(lrAnims.mpaTransforms, lpBaseData);
        FixPointer(lrAnims.mpauColourTransformObjects, lpBaseData);
        FixPointer(lrAnims.mpaColourTransforms, lpBaseData);
    }

    for (u32 luChild = 0; luChild < muNumChildren; ++luChild)
        FixPointer(mpaChildNames[luChild].mpacDEBUGString, lpBaseData);

    for (u32 luText = 0; luText < muNumTextFields; ++luText)
    {
        FixPointer(mpaTextFields[luText].mName.mpacDEBUGString, lpBaseData);
        FixPointer(mpaTextFieldNames[luText].mpacDEBUGString, lpBaseData);
    }

    for (u32 luLabel = 0; luLabel < muNumLabelledFrames; ++luLabel)
        FixPointer(mpaFrameLabels[luLabel].mpacDEBUGString, lpBaseData);
}

// ---- MovieClip::FixDown @ 0x82470B08 ------------------------------------
void MovieClip::FixDown(const void* lpBaseData)
{
    FixPointerDownIfPresent(mpauFrameToKeyFrameMap, lpBaseData);

    for (u32 luKeyFrame = 0; luKeyFrame < muNumKeyFrames; ++luKeyFrame)
    {
        KeyFrameAnims& lrAnims = mpaKeyFrameAnims[luKeyFrame];
        FixPointerDown(lrAnims.mpauTransformObjects, lpBaseData);
        FixPointerDown(lrAnims.mpaTransforms, lpBaseData);
        FixPointerDown(lrAnims.mpauColourTransformObjects, lpBaseData);
        FixPointerDown(lrAnims.mpaColourTransforms, lpBaseData);
    }

    FixPointerDownIfPresent(mpaFScriptStream, lpBaseData);

    for (u32 luChild = 0; luChild < muNumChildren; ++luChild)
        FixPointerDown(mpaChildNames[luChild].mpacDEBUGString, lpBaseData);

    for (u32 luText = 0; luText < muNumTextFields; ++luText)
    {
        FixPointerDown(mpaTextFields[luText].mName.mpacDEBUGString, lpBaseData);
        FixPointerDown(mpaTextFieldNames[luText].mpacDEBUGString, lpBaseData);
    }

    for (u32 luLabel = 0; luLabel < muNumLabelledFrames; ++luLabel)
        FixPointerDown(mpaFrameLabels[luLabel].mpacDEBUGString, lpBaseData);

    FixPointerDownIfPresent(mpcComponentName, lpBaseData);
    FixPointerDown(mpaRenderLayers, lpBaseData);
    FixPointerDown(mpaKeyFrames, lpBaseData);
    FixPointerDown(mpaKeyFrameAnims, lpBaseData);
    FixPointerDown(mpauChildMovieClips, lpBaseData);
    FixPointerDown(mpaChildNames, lpBaseData);
    FixPointerDown(mpaMeshes, lpBaseData);
    FixPointerDown(mpaTextFields, lpBaseData);
    FixPointerDown(mpaTextFieldNames, lpBaseData);
    FixPointerDown(mpaFrameLabels, lpBaseData);
    FixPointerDown(mpauLabelledFrameIds, lpBaseData);
    FixPointerDown(mpFile, lpBaseData);
}

// ---- FlaptFile::FixUp @ 0x824712F0 --------------------------------------
void FlaptFile::FixUp(const void* lpBaseData)
{
    // ARTIST 0x82471310 streams the expected version as u32 and the byte field as s32.
    CGS_ASSERT_STREAM_AT(muVersion == 12,
        "Bad FlaptFile version when fixing up. Expected=" << 12u << ", actual=" << muVersion,
        CGS_ARTIST_BRNFLAPTFILE_FILE, 979);
    // DecFIGS BrnFlaptFile.cpp names lpBaseData. ARTIST 0x824713CC adds
    // the base pointer itself to the first serialized offset.

    mpFlaptFile = this;

    FixPointer(mpaMovieClips, lpBaseData);
    FixPointer(mpapTextures, lpBaseData);
    FixPointer(mpaVerts, lpBaseData);
    FixPointer(mpaFontStyles, lpBaseData);
    FixPointer(mpaComponentNames, lpBaseData);
    FixPointer(mpaComponentPaths, lpBaseData);
    FixPointer(mpaTriggerParameters, lpBaseData);
    FixPointer(mpapStrings, lpBaseData);
    FixPointerIfPresent(mpapSpecialTextureNames, lpBaseData);
    FixPointer(mDEBUGData.mpapStrings, lpBaseData);

    for (u32 luClip = 0; luClip < muNumMovieClips; ++luClip)
        mpaMovieClips[luClip].FixUp(lpBaseData);

    for (u32 luFont = 0; luFont < muNumFontStyles; ++luFont)
        FixPointer(mpaFontStyles[luFont].mpacFontName, lpBaseData);

    for (u32 luComponent = 0; luComponent < muNumComponents; ++luComponent)
        FixPointer(mpaComponentNames[luComponent].mpacDEBUGString, lpBaseData);

    for (u32 luTrigger = 0; luTrigger < muNumTriggerParameters; ++luTrigger)
    {
        for (u32 luParameter = 0; luParameter < 4; ++luParameter)
            FixPointerIfPresent(mpaTriggerParameters[luTrigger].mapcParameters[luParameter], lpBaseData);
    }

    for (u32 luString = 0; luString < muNumStrings; ++luString)
        FixPointer(mpapStrings[luString], lpBaseData);
    for (u32 luSpecial = 0; luSpecial < muNumSpecialTextures; ++luSpecial)
        FixPointer(mpapSpecialTextureNames[luSpecial], lpBaseData);
    for (u32 luDebug = 0; luDebug < mDEBUGData.muNumStrings; ++luDebug)
        FixPointer(mDEBUGData.mpapStrings[luDebug], lpBaseData);
}

// ---- FlaptFile::FixDown @ 0x82470FD8 ------------------------------------
void FlaptFile::FixDown(const void* lpBaseData)
{
    // ARTIST 0x82470FF8 streams the expected version as u32 and the byte field as s32.
    CGS_ASSERT_STREAM_AT(muVersion == 12,
        "Bad FlaptFile version when fixing down. Expected=" << 12u << ", actual=" << muVersion,
        CGS_ARTIST_BRNFLAPTFILE_FILE, 880);
    // ARTIST 0x82471104 subtracts lpBaseData directly from the live pointer.

    for (u32 luClip = 0; luClip < muNumMovieClips; ++luClip)
        mpaMovieClips[luClip].FixDown(lpBaseData);
    for (u32 luFont = 0; luFont < muNumFontStyles; ++luFont)
        FixPointerDown(mpaFontStyles[luFont].mpacFontName, lpBaseData);
    for (u32 luComponent = 0; luComponent < muNumComponents; ++luComponent)
        FixPointerDown(mpaComponentNames[luComponent].mpacDEBUGString, lpBaseData);
    for (u32 luTrigger = 0; luTrigger < muNumTriggerParameters; ++luTrigger)
    {
        for (u32 luParameter = 0; luParameter < 4; ++luParameter)
            FixPointerDownIfPresent(mpaTriggerParameters[luTrigger].mapcParameters[luParameter], lpBaseData);
    }
    for (u32 luString = 0; luString < muNumStrings; ++luString)
        FixPointerDown(mpapStrings[luString], lpBaseData);
    for (u32 luSpecial = 0; luSpecial < muNumSpecialTextures; ++luSpecial)
        FixPointerDown(mpapSpecialTextureNames[luSpecial], lpBaseData);
    for (u32 luDebug = 0; luDebug < mDEBUGData.muNumStrings; ++luDebug)
        FixPointerDown(mDEBUGData.mpapStrings[luDebug], lpBaseData);

    FixPointerDown(mDEBUGData.mpapStrings, lpBaseData);
    FixPointerDownIfPresent(mpapSpecialTextureNames, lpBaseData);
    FixPointerDown(mpapStrings, lpBaseData);
    FixPointerDown(mpaTriggerParameters, lpBaseData);
    FixPointerDown(mpaComponentPaths, lpBaseData);
    FixPointerDown(mpaComponentNames, lpBaseData);
    FixPointerDown(mpaFontStyles, lpBaseData);
    FixPointerDown(mpaVerts, lpBaseData);
    FixPointerDown(mpapTextures, lpBaseData);
    FixPointerDown(mpaMovieClips, lpBaseData);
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
        if (std::strcmp(mpFlaptFile->mpapSpecialTextureNames[luSpecialTexture],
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
