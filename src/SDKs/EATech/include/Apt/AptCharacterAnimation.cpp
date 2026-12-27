#include "SDKs/EATech/include/Apt/AptPseudoData.h"
#include "SDKs/EATech/include/Apt/AptCharacterMorph.h"
#include "SDKs/EATech/include/Apt/AptCharacterShape.h"
#include "SDKs/EATech/include/Apt/AptCharacterDynamicText.h"
#include "SDKs/EATech/include/Apt/AptCharacterFont.h"
#include "SDKs/EATech/include/Apt/AptCharacterImage.h"
#include "SDKs/EATech/include/Apt/AptCharacterStaticText.h"
#include "SDKs/EATech/Apt/AptInit.h"
#include "SDKs/EATech/Apt/AptThreadID.h"   // AptIsSimulationThread
#include "eathread/eathread.h"
#include "eathread/eathread_mutex.h"
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h" // native embedded movie accessor
// ===========================================================================
// EATech Apt -- AptCharacterAnimation accessors.   DECOMPILED from the PS3
// EXTERNAL ELF (cross-checked vs X360 ARTIST). See the header for the
// 32-bit-format / 64-bit-runtime fork: the console walks the in-place file
// records with fixed strides; these reconstruct the same logic against the
// transcoded runtime struct's named members.
//
//   IsImport @0x7E3738 / UnmapCharacter @0x7E36CC /
//   ClearCharacterList @0x810DEC / IncCharacterList @0x80E790
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"
#include "SDKs/EATech/include/Apt/AptCharacter.h"
#include "SDKs/EATech/include/Apt/AptFile.h"
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"   // AptSharedPtrIncRef/DecRef/Delete
#include "SDKs/EATech/include/Apt/AptConstFile.h"   // the serialised .apt header (Resolve/Fixup)
#include "SDKs/EATech/include/Apt/AptMovie.h"       // AptMovie::resolve (sprite/movie records)
#include "SDKs/EATech/include/Apt/Apt.h"            // gAptFuncs.pfnLoadRenderingUnit (case-1 shapes)
#include "SDKs/EATech/include/Apt/AptString/EAString.h"  // EAStringC RAII (import-name bracket)
#include "SDKs/EATech/include/Apt/AptTarget.h"      // gpAptTarget->mpLoader (the import loader)
#include "SDKs/EATech/include/Apt/AptLoader.h"      // AptLoader::Load (the real import loader, homed)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"  // PushStaticData (the register-block window push)
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"   // gAptActionInterpreter (runStream/CleanupAfterExecution)
#include "SDKs/EATech/include/Apt/AptCIH.h"                 // AptCIH (ExecuteInitActions' typed CIH chase)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"       // AptCharacterInst::mpRenderItem
#include "SDKs/EATech/include/Apt/AptRenderItem.h"          // AptRenderItem::mpCharacter

#include "types.hpp"
#include <cstring>   // strstr (ExportClassDefinitionAssets' __Packages label scan)

// ===========================================================================
// Init-action execution (the ActionScript VM path).   The init-action passes
// (ExportClassDefinitionAssets / ExecuteInitAction(s)) drive the global
// AptActionInterpreter VM singleton (gAptActionInterpreter, AptGlobals.cpp) and the
// AS register-block window (AptScriptFunctionBase::PushStaticData) -- both homed
// and live; see the notes below.
// ===========================================================================

// AptActionInterpreter VM singleton (dword_8324E760) + its two entry points the init
// passes call. runStream(pStream, pCIH, frameNo=-1, pScope) parses/executes a class-
// definition / init action stream; CleanupAfterExecution(savedScratch, &localState)
// pops the run. The init passes call the members directly on the GLOBAL singleton.
// The VM singleton (dword_8324E760) is the real AptActionInterpreter object
// gAptActionInterpreter (AptGlobals.cpp), initialised at boot by AptUpdateInitialize;
// the init passes call its runStream/CleanupAfterExecution members directly. (The
// void*-placeholder gAptActionInterpreterVM + the two {} free-function stubs are
// retired -- IGNITION 2026-07-01: init-action ActionScript now actually executes.)
extern AptActionInterpreter gAptActionInterpreter;   // &dword_8324E760

// The "parse-arg scratch heap" IS the AS register-block window (off_8324E3D0 /
// dword_8324E3D4 == AptScriptFunctionBase::spRegBlockCurrentFrameBase /
// snRegBlockCurrentFrameCount): each init-action run pushes a fresh window
// (PushStaticData) and CleanupAfterExecution pops it back. The old
// gAptParseArgHeapPtr/Count duplicate globals are retired.

// (_AptGetAnimationAtLevel @0x82B00788 -- the root AptCIH-at-level resolver -- is
// reached through AptCIH::GetRootAnimation (AptCIH.cpp), which owns the CIHNone/
// type-0x25 level-0 fallback; the direct extern here is retired.)

// Unresolve routes released shape rendering units and image textures back to the
// host through gAptFuncs.pfnFreeRenderingUnit / pfnFreeTexture. The console's
// off-thread deferral apparatus (VM thread id
// dword_8324E500, the deferred-release queue off_8324E2C8/dword_8324E508 under
// unk_8324E728) is owned by AptGlobals.cpp/AptInit.cpp/AptRenderWalk.cpp; the XB1
// Unresolve twin (sub_140845200) frees directly on the single VM thread here, so
// this TU no longer declares it.

// gpAptTarget (off_8324E574) -- the current AS animation target; its import loader
// is mpLoader [c:+0x1C] (AptTarget.h). The asm reads gpAptTarget[+0x1C].

// AptCharacter::SetupCharacter @0x80E894 -- post-relocation per-character init (drops
// the anim-file ref, clears the count, sets the type flags). Bodied in AptCharacter.cpp;
// the asm calls it with r3=pChar only (no extra args), so it is invoked as the member.

// AptFile_::operator_ == AptSharedPtr<AptFile>::operator= (homed in AptSharedPtr.cpp);
// the import slot at entry+0x0C aliases an AptFilePtr (a single AptFile* word), so
// the assignment target is reinterpreted as one.

// IsImport @0x7E3738 -- find the import slot whose local id matches nId.
// A plain scan. ARTIST inlines it in AptMovie::doFrameControls (0x82B0B9A0: the count test, then
// the do-while over the import table) and keeps no out-of-line copy.
int32_t AptCharacterAnimation::IsImport(int32_t nId)
{
    for (int32_t i = 0; i < mnImportCount; ++i)
    {
        if (mpImportTable[i].mnId == nId)
            return i;
    }
    return -1;
}

// UnmapCharacter @0x7E36CC -- index of pCharacter in the character table.
int32_t AptCharacterAnimation::UnmapCharacter(AptCharacter* pCharacter)
{
    for (int32_t i = 0; i < mnCharacterCount; ++i)
    {
        if (mpCharacterTable[i] == pCharacter)
            return i;
    }
    return -1;
}

// ClearCharacterList @0x810DEC -- release one character reference per table entry
// (starting at index 1; index 0 is the movie's own root). Type-9 entries are
// imports still owned by the source movie, so they are left alone.
void AptCharacterAnimation::ClearCharacterList() const
{
    const int32_t nCount = mnCharacterCount;
    for (int32_t i = 1; i < nCount; ++i)
    {
        if (mpCharacterTable[i] && mpCharacterTable[i]->mnType != 9)
            mpCharacterTable[i]->ReleaseCharacterReference();
    }
}

// IncCharacterList @0x80E790 -- add a character reference per table entry,
// binding any character that has no animation file yet to filePtr.
void AptCharacterAnimation::IncCharacterList(AptFilePtr filePtr) const
{
    for (int32_t i = 1; i < mnCharacterCount; ++i)
    {
        if (mpCharacterTable[i])
        {
            if (!mpCharacterTable[i]->mpAnimationFile)
                mpCharacterTable[i]->mpAnimationFile = filePtr;
            mpCharacterTable[i]->AddCharacterReference();
        }
    }
}

// ARTIST Link 0x82AFE158: resolve imports and native character indices.
void AptCharacterAnimation::Link(void* /*pData*/, void* /*pDataBlock*/)
{
    for (int32_t i = 0; i < mnImportCount; ++i)
    {
        mpCharacterTable[mpImportTable[i].mnId] = mpImportTable[i].mpFile->FindExport(mpImportTable[i].mpClassName);
        if (mpCharacterTable[mpImportTable[i].mnId])
        {
            mpCharacterTable[mpImportTable[i].mnId]->mpAnimationFile =
                mpImportTable[i].mpFile;
            mpCharacterTable[mpImportTable[i].mnId]->AddCharacterReference();
        }
    }

    // A font's glyphs and a morph's two shapes are character ids until now (0x82AFE250..0x82AFE320).
    for (int32_t i = 0; i < mnCharacterCount; ++i)
    {
        if (mpCharacterTable[i])
        {
            switch (mpCharacterTable[i]->mnType)
            {
            case 3:
                for (int32_t j = 0; j < static_cast<AptCharacterFont*>(mpCharacterTable[i])->mnGlyphCount; ++j)
                    static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs[j] = mpCharacterTable[reinterpret_cast<intptr_t>(static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs[j])];
                break;
            case 8:
                static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpStartCharacter = mpCharacterTable[reinterpret_cast<intptr_t>(static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpStartCharacter)];
                static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpEndCharacter = mpCharacterTable[reinterpret_cast<intptr_t>(static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpEndCharacter)];
                break;
            default:
                break;
            }
        }
    }
}

// ARTIST Resolve 0x82AFF5E0 relocates the constant table around Fixup.
// ARTIST writes the nullable offset before Fixup at 0x82AFF608 and again at 0x82AFF630.
void AptCharacterAnimation::Resolve(void* pBase, AptConstFile* pConstFile, void* pBlock)
{
    const uintptr_t uBase = reinterpret_cast<uintptr_t>(pConstFile);
    pConstFile->mnSecondaryOffset = pConstFile->mnSecondaryOffset
        ? pConstFile->mnSecondaryOffset + uBase : 0;
    mnParsedValueCount = 0;
    Fixup(pBase, pConstFile, pBlock);
    pConstFile->mnSecondaryOffset = pConstFile->mnSecondaryOffset
        ? pConstFile->mnSecondaryOffset - uBase : 0;
}

// ARTIST 0x82AFF268: relocate native 32-bit character and import records.
void AptCharacterAnimation::Fixup(void* pBase, AptConstFile* pConstFile, void* pBlock)
{
    const intptr_t nBase = reinterpret_cast<intptr_t>(pBase);

    mpCharacterTable = mpCharacterTable ? reinterpret_cast<AptCharacter**>(reinterpret_cast<intptr_t>(mpCharacterTable) + nBase) : 0;
    mpInitList = mpInitList ? reinterpret_cast<AptInitEntry*>(reinterpret_cast<intptr_t>(mpInitList) + nBase) : 0;

    for (int32_t i = 0; i < mnInitListCount; ++i)
        mpInitList[i].mpInitObject = mpInitList[i].mpInitObject ? reinterpret_cast<void*>(reinterpret_cast<intptr_t>(mpInitList[i].mpInitObject) + nBase) : 0;

    for (int32_t i = 0; i < mnCharacterCount; ++i)
    {
        mpCharacterTable[i] = mpCharacterTable[i] ? reinterpret_cast<AptCharacter*>(reinterpret_cast<intptr_t>(mpCharacterTable[i]) + nBase) : 0;
        if (mpCharacterTable[i])
        {
            mpCharacterTable[i]->mpFixupLink = mpCharacterTable[0];
            switch (mpCharacterTable[i]->mnType)
            {
            case 1:
                static_cast<AptCharacterShape*>(mpCharacterTable[i])->mRenderingUnit = gAptFuncs.pfnLoadRenderingUnit(pBlock, i);
                break;
            case 2:
                static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpDefaultText = static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpDefaultText ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpDefaultText) + nBase) : 0;
                static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpVariableName = static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpVariableName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpVariableName) + nBase) : 0;
                break;
            case 3:
                static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpName = static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpName) + nBase) : 0;
                static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs = static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs ? reinterpret_cast<AptCharacter**>(reinterpret_cast<intptr_t>(static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs) + nBase) : 0;
                break;
            // Sprite and animation resolve in a case of their own: the compiler joins them (0x82AFF408), but the register of
            // pConstFile (r26, above pBlock's r25) counts both uses.
            case 5:
                static_cast<AptCharacterSprite*>(mpCharacterTable[i])->mMovie.resolve(nBase, pConstFile, &mnParsedValueCount);
                break;
            case 9:
                static_cast<AptCharacterSprite*>(mpCharacterTable[i])->mMovie.resolve(nBase, pConstFile, &mnParsedValueCount);
                break;
            case 10:
                static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs = static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs ? reinterpret_cast<AptStaticTextParagraph*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs) + nBase) : 0;
                for (int32_t j = 0; j < static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->miNumParagraphs; ++j)
                    static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs[j].mpGlyphs = static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs[j].mpGlyphs ? reinterpret_cast<AptStaticTextGlyph*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs[j].mpGlyphs) + nBase) : 0;
                break;
            default:
                break;
            }
            mpCharacterTable[i]->SetupCharacter();
        }
    }

    mpImportTable = mpImportTable ? reinterpret_cast<AptImportEntry*>(reinterpret_cast<intptr_t>(mpImportTable) + nBase) : 0;

    for (int32_t i = 0; i < mnImportCount; ++i)
    {
        mpImportTable[i].mpImportFileName = mpImportTable[i].mpImportFileName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(mpImportTable[i].mpImportFileName) + nBase) : 0;
        mpImportTable[i].mpClassName = mpImportTable[i].mpClassName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(mpImportTable[i].mpClassName) + nBase) : 0;

        EAStringC name(mpImportTable[i].mpImportFileName);
        mpImportTable[i].mpFile = GetTargetSim()->mpLoader->Load(name);
    }
}



// GetIDFromImportFile @0x82ADE998 -- given an import-table slot index, resolve the
// id of the character that the import's class name names in the imported movie's
// export table. Mirrors AptFile::FindExport's inline strcmp; returns -1 if the
// imported movie has no exports or the class name is absent.
int32_t AptCharacterAnimation::GetIDFromImportFile(int32_t nImportIndex)
{
    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpImportTable[nImportIndex].mpFile->mpData));
    for (int32_t i = 0; i < pAnim->mnInitListCount; ++i)
    {
        if (strcmp(mpImportTable[nImportIndex].mpClassName, static_cast<const char*>(pAnim->mpInitList[i].mpInitObject)) == 0)
            return pAnim->mpInitList[i].mnIndicator;
    }
    return -1;
}

// Native frame-0 init actions. ARTIST 0x82AEA8C8 / 0x82AEE2D8 / 0x82AF4340.
void AptCharacterAnimation::ExportClassDefinitionAssets(void* pCIH)
{
    for (int32_t i = 0; i < mnInitListCount; ++i)
    {
        // A negative id has been executed (0x82AEA914).
        if (mpInitList[i].mnIndicator < 0)
            break;

        if (strstr(static_cast<const char*>(mpInitList[i].mpInitObject), "__Packages."))
        {
            const int32_t nId = mpInitList[i].mnIndicator;
            for (int32_t j = 0; j < static_cast<AptMovieFrame*>(mpFrames)->mnCommandCount; ++j)
            {
                AptTimelineInitAction* const pCommand = static_cast<AptTimelineInitAction*>(static_cast<AptMovieFrame*>(mpFrames)->mpCommands[j]);
                if (pCommand->mnTag == 8 && pCommand->mnIndicator == nId)
                {
                    AptActionSetup oActionSetup;
                    AptValue** const ppSaved = AptScriptFunctionBase::PushStaticData();
                    gAptActionInterpreter.runStream(static_cast<AptTimelineInitAction*>(static_cast<AptMovieFrame*>(mpFrames)->mpCommands[j])->mpStream, static_cast<AptCIH*>(pCIH), -1,
                        pCIH ? static_cast<AptCIH*>(pCIH)->GetRootAnimation()->GetCharacterInst() : 0);
                    gAptActionInterpreter.CleanupAfterExecution(ppSaved, &oActionSetup);
                    break;
                }
            }
            mpInitList[i].mnIndicator = -mpInitList[i].mnIndicator;
        }
    }
}

void AptCharacterAnimation::ExecuteInitAction(void* pCIH, int32_t nId)
{
    for (int32_t i = 0; i < static_cast<AptMovieFrame*>(mpFrames)->mnCommandCount; ++i)
    {
        AptTimelineInitAction* const pCommand = static_cast<AptTimelineInitAction*>(static_cast<AptMovieFrame*>(mpFrames)->mpCommands[i]);
        if (pCommand->mnTag == 8 && pCommand->mnIndicator == nId)
        {
            ExportClassDefinitionAssets(pCIH);

            AptActionSetup oActionSetup;
            AptValue** const ppSaved = AptScriptFunctionBase::PushStaticData();
            gAptActionInterpreter.runStream(static_cast<AptTimelineInitAction*>(static_cast<AptMovieFrame*>(mpFrames)->mpCommands[i])->mpStream, static_cast<AptCIH*>(pCIH), -1,
                pCIH ? static_cast<AptCIH*>(pCIH)->GetRootAnimation()->GetCharacterInst() : 0);
            gAptActionInterpreter.CleanupAfterExecution(ppSaved, &oActionSetup);
            pCommand->mnIndicator = -pCommand->mnIndicator;
            break;
        }
    }
}

void AptCharacterAnimation::ExecuteInitActions(void* pCIH, int32_t nId)
{
    AptCharacterAnimation* owner = this;
    AptCharacter* currentCharacter = static_cast<AptCIH*>(pCIH)->GetCharacterInst()->GetRenderItem()->mpCharacter;
    AptMovie* movie = reinterpret_cast<AptMovie*>(AptGetMovieCharacterAnimation(currentCharacter));
    const int32_t importIndex = IsImport(nId);
    if (importIndex != -1)
    {
        nId = GetIDFromImportFile(importIndex);
        if (nId != -1)
        {
            AptCharacter* importedRoot = static_cast<AptCharacter*>(mpImportTable[importIndex].mpFile->mpData);
            owner = AptGetMovieCharacterAnimation(importedRoot);
            movie = reinterpret_cast<AptMovie*>(AptGetMovieCharacterAnimation(owner->mpCharacterTable[nId]));
        }
    }
    if (movie->mnFrameCount > 0)
    {
        for (int32_t i = 0; i < movie->mpFrames[0].mnCommandCount; ++i)
        {
            AptTimelineCommand* command = static_cast<AptTimelineCommand*>(movie->mpFrames[0].mpCommands[i]);
            if (command->mnTag == 3)
            {
                AptPlaceObjectBody_t* body = reinterpret_cast<AptPlaceObjectInfo_t*>(command)->GetBody();
                if (body->mi32CharacterId != -1) owner->ExecuteInitAction(pCIH, body->mi32CharacterId);
            }
        }
    }
    if (nId != -1) owner->ExecuteInitAction(pCIH, nId);
}

// ARTIST 0x82AF77B0: inverse relocation of the native 32-bit records.
void AptCharacterAnimation::Unresolve(void* pBase)
{
    const intptr_t nBase = reinterpret_cast<intptr_t>(pBase);
    mnParsedValueCount = 0;

    // Morph shapes go back to ids; an imported character loses the reference Link took.
    int32_t i;
    for (i = 0; i < mnCharacterCount; ++i)
    {
        if (mpCharacterTable[i])
        {
            if (IsImport(i) == -1)
            {
                if (mpCharacterTable[i]->mnType == 8)
                {
                    static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpStartCharacter =
                        reinterpret_cast<AptCharacter*>(UnmapCharacter(static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpStartCharacter));
                    static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpEndCharacter =
                        reinterpret_cast<AptCharacter*>(UnmapCharacter(static_cast<AptCharacterMorph*>(mpCharacterTable[i])->mpEndCharacter));
                }
            }
            else
            {
                mpCharacterTable[i]->ReleaseCharacterReference();
            }
        }
    }

    for (i = 0; i < mnCharacterCount; ++i)
    {
        if (mpCharacterTable[i] && IsImport(i) == -1)
        {
            switch (mpCharacterTable[i]->mnType)
            {
            case 1:
                mpCharacterTable[i]->mbBindImages = 0;
                gAptFuncs.pfnFreeRenderingUnit(static_cast<AptCharacterShape*>(mpCharacterTable[i])->mRenderingUnit);
                static_cast<AptCharacterShape*>(mpCharacterTable[i])->mRenderingUnit = reinterpret_cast<AptAssetRenderingUnit>(i);
                break;
            case 2:
                static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpDefaultText = static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpDefaultText ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpDefaultText) - nBase) : 0;
                static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpVariableName = static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpVariableName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterDynamicText*>(mpCharacterTable[i])->mpVariableName) - nBase) : 0;
                break;
            case 3:
                static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpName = static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpName) - nBase) : 0;
                for (int32_t j = 0; j < static_cast<AptCharacterFont*>(mpCharacterTable[i])->mnGlyphCount; ++j)
                    static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs[j] = reinterpret_cast<AptCharacter*>(UnmapCharacter(static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs[j]));
                static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs = static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs ? reinterpret_cast<AptCharacter**>(reinterpret_cast<intptr_t>(static_cast<AptCharacterFont*>(mpCharacterTable[i])->mpGlyphs) - nBase) : 0;
                break;
            case 5:
            case 9:
                static_cast<AptCharacterSprite*>(mpCharacterTable[i])->mMovie.unresolve(nBase, &mnParsedValueCount);
                break;
            case 7:
                if (mpCharacterTable[i]->mbTextureLoaded)
                {
                    // On the simulation thread the texture waits in the release queue (0x82AF7A80..0x82AF7AC8).
                    if (AptIsSimulationThread())
                    {
                        gAptFreeTextureMutex.Lock();
                        gpFreeTextureArray[gAptDeferredReleaseCount++] = static_cast<AptCharacterImage*>(mpCharacterTable[i])->mTexture;
                        gAptFreeTextureMutex.Unlock();
                    }
                    else
                    {
                        gAptFuncs.pfnFreeTexture(static_cast<AptCharacterImage*>(mpCharacterTable[i])->mTexture);
                    }
                }
                mpCharacterTable[i]->mbTextureLoaded = 0;
                mpCharacterTable[i]->mbTextureBound = 0;
                static_cast<AptCharacterImage*>(mpCharacterTable[i])->mTexture = reinterpret_cast<AptAssetTexture>(i);
                break;
            case 10:
                for (int32_t j = 0; j < static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->miNumParagraphs; ++j)
                    static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs[j].mpGlyphs = static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs[j].mpGlyphs ? reinterpret_cast<AptStaticTextGlyph*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs[j].mpGlyphs) - nBase) : 0;
                static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs = static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs ? reinterpret_cast<AptStaticTextParagraph*>(reinterpret_cast<intptr_t>(static_cast<AptCharacterStaticText*>(mpCharacterTable[i])->mpParagraphs) - nBase) : 0;
                break;
            default:
                break;
            }
        }
    }

    for (i = 0; i < mnImportCount; ++i)
    {
        mpImportTable[i].mpFile = AptFilePtr();
        mpCharacterTable[mpImportTable[i].mnId] = 0;
    }

    for (i = 0; i < mnCharacterCount; ++i)
    {
        if (mpCharacterTable[i])
        {
            mpCharacterTable[i]->mpFixupLink = reinterpret_cast<AptCharacter*>(0x09876543u);   // the unresolved mark (0x82AF7D14)
            mpCharacterTable[i] = mpCharacterTable[i] ? reinterpret_cast<AptCharacter*>(reinterpret_cast<intptr_t>(mpCharacterTable[i]) - nBase) : 0;
        }
    }
    mpCharacterTable = mpCharacterTable ? reinterpret_cast<AptCharacter**>(reinterpret_cast<intptr_t>(mpCharacterTable) - nBase) : 0;

    for (i = 0; i < mnImportCount; ++i)
    {
        mpImportTable[i].mpImportFileName = mpImportTable[i].mpImportFileName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(mpImportTable[i].mpImportFileName) - nBase) : 0;
        mpImportTable[i].mpClassName = mpImportTable[i].mpClassName ? reinterpret_cast<const char*>(reinterpret_cast<intptr_t>(mpImportTable[i].mpClassName) - nBase) : 0;
    }

    for (i = 0; i < mnInitListCount; ++i)
    {
        mpInitList[i].mpInitObject = mpInitList[i].mpInitObject ? reinterpret_cast<void*>(reinterpret_cast<intptr_t>(mpInitList[i].mpInitObject) - nBase) : 0;
        if (mpInitList[i].mnIndicator < 0)
            mpInitList[i].mnIndicator = -mpInitList[i].mnIndicator;
    }

    mpImportTable = mpImportTable ? reinterpret_cast<AptImportEntry*>(reinterpret_cast<intptr_t>(mpImportTable) - nBase) : 0;
    mpInitList = mpInitList ? reinterpret_cast<AptInitEntry*>(reinterpret_cast<intptr_t>(mpInitList) - nBase) : 0;
    mnParsedValueCount = 0;
}

// ARTIST 0x82AD92A8: restore each movie's first pending init action,
// then the exported init-list indicators.
void AptCharacterAnimation::ResetInitIndicators()
{
    const int32_t nCharacterCount = mnCharacterCount;
    for (int32_t i = 0; i < nCharacterCount; ++i)
    {
        AptCharacter* const pCharacter = mpCharacterTable[i];
        if (pCharacter)
        {
            // A sprite and an animation keep their movie at the same offset; PS3 0xF19B00 computes it once per type.
            AptMovie* pMovie = 0;
            if (pCharacter->mnType == 5)
                pMovie = &static_cast<AptCharacterSprite*>(pCharacter)->mMovie;
            else if (pCharacter->mnType == 9)
                pMovie = reinterpret_cast<AptMovie*>(AptGetMovieCharacterAnimation(pCharacter));
            if (pMovie != 0 && pMovie->mpFrames != 0 && pMovie->mpFrames[0].mpCommands != 0)
            {
                for (int32_t j = 0; j < pMovie->mpFrames[0].mnCommandCount; ++j)
                {
                    AptTimelineInitAction* const pCommand = static_cast<AptTimelineInitAction*>(pMovie->mpFrames[0].mpCommands[j]);
                    if (pCommand && pCommand->mnTag == 8 && pCommand->mnIndicator < 0)
                    {
                        pCommand->mnIndicator = -pCommand->mnIndicator;
                        break;
                    }
                }
            }
        }
    }

    const int32_t nInitCount = mnInitListCount;
    for (int32_t i = 0; i < nInitCount; ++i)
    {
        AptInitEntry* const pEntry = &mpInitList[i];
        if (pEntry && pEntry->mnIndicator < 0)
            pEntry->mnIndicator = -pEntry->mnIndicator;
    }
}
