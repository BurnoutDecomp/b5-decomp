// ===========================================================================
// EATech Apt -- AptCharacter base methods.   DECOMPILED from the PS3 EXTERNAL ELF
// (cross-checked vs X360 ARTIST).
//
// The reference count lives in the HIGH 16 bits of mnRefAndFlags; the console
// mutates it with the interrupt-masked lwarx/stwcx. +/-0x10000 idiom. Operating
// on the full 32-bit word is endian-independent, so the host interlocked add on
// the whole word (_InterlockedExchangeAdd) is the faithful equivalent.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptCharacter.h"
#include "SDKs/EATech/include/Apt/AptCharacterShape.h"   // the shape / static-text bounds (+0x10)
#include "SDKs/EATech/include/Apt/AptRenderingContext.h" // expandBoundingRect
#include "SDKs/EATech/include/Apt/AptCharacterImage.h"   // the images a shape binds
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h" // AptGetMovieCharacterAnimation
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"     // the movie's character, import and export tables
#include "SDKs/EATech/include/Apt/AptFile.h"        // (mpAnimationFile)
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"   // AptSharedPtrDecRef / AptSharedPtrDelete
#include "SDKs/EATech/include/Apt/AptRenderHooks.h" // AptHook_DrawShape (the RW boundary)

#include <xtl.h>   // _InterlockedExchangeAdd (MSVC)

// GetBoundingRect -- AptCharacter::GetBoundingRect over ARTIST's two cases: shape (type 1) and static text (type 10)
// carry their authored bounds at +0x10 (0x82AE2C30 ddi r3,r11,0x10); the other types add nothing (no NOT_REACHED assert
// is in ARTIST's body).
void AptCharacter::GetBoundingRect(AptRenderingContext* pRenderingContext, const AptMatrix* pMatrix, AptRect* pRect) const
{
    switch (mnType)
    {
        case 1:    // AptCharacterType_Shape
        {
            pRenderingContext->expandBoundingRect(&static_cast<const AptCharacterShape*>(this)->mBounds, pMatrix, pRect);
            break;
        }

        case 0:    // AptCharacterType_None
        {
            // ignore
            break;
        }

        case 10:   // AptCharacterType_StaticText
        {
            pRenderingContext->expandBoundingRect(&static_cast<const AptCharacterShape*>(this)->mBounds, pMatrix, pRect);
            break;
        }

        default:
        {
            break;
        }
    }
}

// ARTIST 0x82AD4F18 (PS3 0x7DEDDC). Type 1 has its own return in both builds, of the same halfword: PS3 keeps the two
// `lhz r3,8(r3)`, ARTIST the compare.
uint32_t AptCharacter::GetRefCount() const
{
    if (mnType == 1)
        return mnRenderRefCount;
    return mnRenderRefCount;
}

// ReleaseAnimationFile @0x80F204 -- drop the AptFilePtr at mpAnimationFile.
void AptCharacter::ReleaseAnimationFile() const
{
    *reinterpret_cast<AptFilePtr*>(&const_cast<AptCharacter*>(this)->mpAnimationFile) = AptFilePtr();
}

// SetupCharacter @0x80E894 -- run after Fixup for each character: release the
// animation-file reference, clear the high-16 count, and set the low-16 flags by
// type. (The flag twiddling is the console's halfword-rotate idiom expressed on
// the full word; behaviour preserved.)
void AptCharacter::SetupCharacter()
{
    AptFile* pNoFile = 0;
    mpAnimationFile = *reinterpret_cast<AptFilePtr*>(&pNoFile);

    switch (mnType)
    {
        case 1:
        {
            mnRenderRefCount = 0;
            // A shape with other flags set is marked for the texture pass of render (0x82AFE5CC).
            if (mnShapeFlags)
                mbBindImages = 1;
            else
                mbBindImages = 0;
            break;
        }
        case 7:
        {
            mnRenderRefCount = 0;
            mbTextureLoaded = 0;
            mbTextureBound = 0;
            break;
        }
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        {
            mnRenderRefCount = 0;
            break;
        }
        default:
        {
            mnRenderRefCount = 0;
            break;
        }
    }
}

// render @0x810E74 -- draw a shape character's geometry.
//
// The console handles only shape characters (mnType == 1) here; other character
// types render through their own paths (the display-list walk / the render-item
// subtypes), so this returns for them. For a shape:
//   * the SIMPLE case (no imported sub-characters -- flag bit 0x8000 clear) hands
//     the shape straight to the host shape-draw rasteriser hook;
//   * the IMPORT case walks the owning movie's character table, resolves each
//     imported sub-character against its source .apt (IsImport/GetIDFromImport-
//     File + the resolve/draw hooks) and draws the resolved glyphs.
//
// FLAG: the import-resolution branch couples to the full loaded-.apt data layout
// (built by the .apt parse) + the import draw/resolve hooks; it is deferred. The
// base shape geometry is still drawn through the hook in both cases, so a plain
// (non-importing) shape -- the common boot-UI case -- renders correctly now. The
// host shape-draw hook (AptHook_DrawShape) IS the RW 2D rasteriser boundary.
void AptCharacter::render(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick)
{
    if (mnType != 1)
        return;

    // The first drawing of a shape binds the images of its movie (0x82AFE62C..0x82AFE9C0): bit 15 of an image
    // says its texture is loaded, bit 14 that a file other than its own has bound it.
    if (mbBindImages == 1)
    {
        const int32_t nCount = AptGetMovieCharacterAnimation(mpFixupLink)->mnCharacterCount;
        for (int32_t i = 0; i < nCount; ++i)
        {
            if (AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])
            {
                if (AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mnType == 7)
                {
                    if (!AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbTextureLoaded)
                    {
                        const int32_t nImpID = AptGetMovieCharacterAnimation(mpFixupLink)->IsImport(i);
                        if (nImpID != -1)
                        {
                            void* const pData = AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mpAnimationFile->mpDataBlock;
                            const int32_t nID = AptGetMovieCharacterAnimation(mpFixupLink)->GetIDFromImportFile(nImpID);
                            const AptAssetTexture texture = gAptFuncs.pfnLoadTexture(pData, nID);
                            static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture = texture;
                            gAptFuncs.pfnBindTexture(mpAnimationFile->mpDataBlock, i, static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture);
                            gAptFuncs.pfnBindTexture(
                                AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mpAnimationFile->mpDataBlock,
                                AptGetMovieCharacterAnimation(mpFixupLink)->GetIDFromImportFile(nImpID),
                                static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture);
                            AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbTextureLoaded = 1;
                            AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbTextureBound = 1;
                        }
                        else
                        {
                            AptFilePtr file(mpAnimationFile);
                            if (!file.pData)
                            {
                                // No file on the shape: the first exported character that has one gives it.
                                for (int32_t j = 0; j < AptGetMovieCharacterAnimation(mpFixupLink)->mnInitListCount; ++j)
                                {
                                    if (AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[AptGetMovieCharacterAnimation(mpFixupLink)->mpInitList[j].mnIndicator]
                                        && AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[AptGetMovieCharacterAnimation(mpFixupLink)->mpInitList[j].mnIndicator]->mpAnimationFile)
                                    {
                                        file = AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[AptGetMovieCharacterAnimation(mpFixupLink)->mpInitList[j].mnIndicator]->mpAnimationFile;
                                        break;
                                    }
                                }
                            }
                            const AptAssetTexture texture = gAptFuncs.pfnLoadTexture(file.pData->mpDataBlock, i);
                            static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture = texture;
                            gAptFuncs.pfnBindTexture(file.pData->mpDataBlock, i, static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture);
                            AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbTextureLoaded = 1;
                        }
                    }
                    else if (AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mpAnimationFile.Get() != mpAnimationFile.Get()
                             && AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mpAnimationFile)
                    {
                        if (!AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbTextureBound || mbBindImages == 1)
                        {
                            gAptFuncs.pfnBindTexture(mpAnimationFile->mpDataBlock, i, static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture);
                            AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbTextureBound = 1;
                        }
                    }
                    else if (!AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mpAnimationFile && mbBindImages == 1)
                    {
                        gAptFuncs.pfnBindTexture(mpAnimationFile->mpDataBlock, i, static_cast<AptCharacterImage*>(AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i])->mTexture);
                    }
                }
                else if (AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mnType == 1)
                {
                    AptGetMovieCharacterAnimation(mpFixupLink)->mpCharacterTable[i]->mbBindImages = 0;
                }
            }
        }
    }

    gAptFuncs.pfnDrawRenderingUnit(static_cast<AptCharacterShape*>(this)->mRenderingUnit, eOp, nTick);
}
