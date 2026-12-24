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

// AptFile::AptFile @0x82AE6268: a file starts out queued, with a copy of its name.
AptFile::AptFile(const EAStringC& name)
    : mnRefCount(0)
    , mFileName(name)
    , mnState(Queued)
    , mnField12(Queued)
    , mpResolveContext(0)
    , mpData(0)
    , mpDataBlock(0)
{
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
int AptFile::isFileImported(AptFilePtr candidate)
{
    for (int32_t i = 0; i < AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mnImportCount; ++i)
    {
        if (EAStringC(AptGetMovieCharacterAnimation(static_cast<AptCharacter*>(mpData))->mpImportTable[i].mpImportFileName) == candidate.pData->mFileName)
            return true;
    }
    return false;
}
