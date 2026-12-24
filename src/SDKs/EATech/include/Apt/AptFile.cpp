#include "SDKs/EATech/include/Apt/Apt.h" // native user-function table
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h" // native embedded movie accessor
#include "GameShared/GameClasses/Core/CgsAssert.h"
// ===========================================================================
// EATech Apt -- AptFile::~AptFile.   PS3 EXTERNAL @0x812AD4 (D2), 0x80CBBC (D1).
//
// DECOMPILED from the PS3 External ELF. Teardown order (matching the asm):
//   1. unregister this file's weak node from the current target's loader
//      (GetTarget()->loader->Invalidate(this));
//   2. if the async load already resolved (mnState 3..6 with data), unresolve the
//      embedded character animation and free the loaded data block;
//   3. release the file name (the EAStringC member's own destructor -- the
//      asm's explicit DecreaseInternalRefCount(this+4)).
//
// AptSharedPtrDelete calls this, then frees the AptFile block.
// ===========================================================================

#include <cstring>   // strcmp
#include <new>   // placement new for MakeAptFile's EAStringC member construct

#include "SDKs/EATech/include/Apt/AptFile.h"
#include "SDKs/EATech/include/Apt/AptLoader.h"   // GetTarget / AptLoader::Invalidate
#include "SDKs/EATech/include/Apt/AptTarget.h"   // AptTarget::GetLoader (full type for the member call)
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"   // AptImportEntry (import-table record) + AptCharacter
#include "SDKs/EATech/include/Apt/AptCIH.h"                  // native embedded definition offset
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"            // AptSharedPtr<AptFile>::Dispose

// ARTIST @0x82AF7FE0: unregister, unresolve, free, then release the name.
AptFile::~AptFile()
{
    if (GetTarget() && GetTarget()->GetLoader())
        GetTarget()->GetLoader()->Invalidate(this);

    if (mnState == WaitingForImports || mnState == Resolved || mnState == Zombie || mnState == Unloaded)
    {
        if (mpData)
        {
            AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->Unresolve(reinterpret_cast<intptr_t>(mpResolveContext));
            gAptFuncs.pfnFreeAnimation(mpDataBlock);
        }
    }
}

// ---------------------------------------------------------------------------
// MakeAptFile -- AptFile::AptFile @0x82AE6268 (the constructor the loader/linker
// run over a pool-allocated 28-byte block). The X360 ctor is not exported as its
// own symbol (it folds into AptScriptFunctionByteCodeBlock::operator new's range);
// disassembled directly from the decrypted ARTIST.XEX @0x82AE6268:
//   *(this+0)    = 0;                 // mnRefCount = 0
//   *(this+4)    = *(pName+0);        // mFileName.m_pData = pName->m_pData ...
//   if (*(pName+0) != &s_EmptyData)   //   (the EAStringC copy-construct; bump the
//       interrupt-masked lwarx/+0x10000/stwcx. on *m_pData;   // shared refcount
//   *(this+0x10) = 0;                 // mpResolveContext = 0
//   *(this+0x14) = 0;                 // mpData = 0
//   *(this+0x18) = 0;                 // mpDataBlock = 0
//   *(this+8)    = 1;                 // mnState = 1   (requested)
//   *(this+0xC)  = 1;                 // mnField12 = 1
// The EAStringC member copy + its refcount increment (the +0x10000 add on the
// StringDataC refcount, with the empty-string sentinel guard) is exactly the
// EAStringC copy constructor, so it is expressed here as a placement-construct of
// the member from *pName -- semantic parity with the asm, x64-native widths.
// ---------------------------------------------------------------------------
AptFile* MakeAptFile(void* pMem, EAStringC* pName)
{
    AptFile* pFile = static_cast<AptFile*>(pMem);

    pFile->mnRefCount = 0;                                  // *(this+0) = 0

    // mFileName = *pName: copy the shared StringDataC pointer + bump its internal
    // refcount (the empty-string sentinel guard is inside the EAStringC copy ctor).
    ::new (static_cast<void*>(&pFile->mFileName)) EAStringC(*pName);   // *(this+4) = *(pName+0) + IncRef

    pFile->mpResolveContext = 0;                     // *(this+0x10) = 0
    pFile->mpData           = 0;                     // *(this+0x14) = 0
    pFile->mpDataBlock      = 0;                     // *(this+0x18) = 0
    pFile->mnState          = 1;                           // *(this+8)   = 1 (requested)
    pFile->mnField12        = 1;                           // *(this+0xC) = 1

    return pFile;                                          // ctor returns `this`
}

// ---------------------------------------------------------------------------
// FindExport @0x82AD9DF0 -- linear scan of the export table, comparing pName to each
// export's name with an inline strcmp; on a full match return the character the export
// names (mpCharacterTable[entry.mnCharacterId]). Null when the table is empty / no match.
// ---------------------------------------------------------------------------
AptCharacter* AptFile::FindExport(const char* pName) const
{
    for (int32_t i = 0; i < AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mnInitListCount; ++i)
    {
        if (strcmp(pName, static_cast<const char*>(AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mpInitList[i].mpInitObject)) == 0)
            return AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mpCharacterTable[AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mpInitList[i].mnIndicator];
    }
    return 0;
}

// ---------------------------------------------------------------------------
// isFileImported @0x82AEB1C8 -- scan this movie's import table for an entry whose file
// name equals the candidate's, then DISPOSE the candidate (consuming the passed
// reference) regardless of the result. Returns whether the file was an import.
// ---------------------------------------------------------------------------
bool AptFile::isFileImported(AptFilePtr candidate)
{
    for (int32_t i = 0; i < AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mnImportCount; ++i)
    {
        if (EAStringC(AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mpImportTable[i].mpImportFileName) == candidate.pData->mFileName)
            return true;
    }
    return false;
}
