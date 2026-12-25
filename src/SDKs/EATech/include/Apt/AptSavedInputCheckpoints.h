#pragma once

// ===========================================================================
// EATech Apt -- AptSavedInputCheckpoints: the files a saved-input replay waits for.
//
// While a recorded input stream plays, the replay may only go on when every file it loaded is linked or played. The
// class holds one AptFileSavedInputState per file in the string-as-vector container (Reserve 0x82AF5108, Insert
// 0x82AF8460, PushBack 0x82AFB0D0, Swap 0x82AEC4C8, destructor 0x82AF83F8), its only member: 28 bytes, allocated by
// AptUpdateInitialize. AptLinker::Update (0x82B0CC68), the loader's notification (0x82B00C78) and the replay
// (0x82B0D7E8) drive it. Members and signatures are the PS3 symbols' (0x7EF400..0x80D520); the container member's
// name is not recovered.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptDefine.h"
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptFileSavedInputState.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/include/Apt/StringAsVectorPolicy.h"

class AptSavedInputCheckpoints
{
public:
    static void* operator new(size_t size) { return gpNonGCPoolManager->Allocate(size); }                 // 0x82B02E9C
    static void operator delete(void* p, size_t size) { gpNonGCPoolManager->Deallocate(p, size); }        // 0x82B0C270

    // A file streams in: a loaded record becomes linked, a new one starts linked or pending. @0x82AFD3D0
    void Checkpoint(const EAStringC& name);

    // The loader linked a file. ARTIST expands it (0x82B00CE8..0x82B00CFC); PS3 0x8058D0.
    void FileLoaded(const EAStringC& name)
    {
        updateState(name, AptFileSavedInputState::E_APT_SAVED_INPUT_PENDING,
                    AptFileSavedInputState::E_APT_SAVED_INPUT_LINKED,
                    AptFileSavedInputState::E_APT_SAVED_INPUT_LOADED);
    }

    bool CanLinkPendingFiles();      // @0x82AEE938
    bool CanContinueSavedInputs();   // @0x82AEE980
    void AllLinked();                // @0x82AFADB0

private:
    typedef EA::String::BasicString<StringAsVectorEncoding<AptFileSavedInputState>, StringAsVectorPolicy> FileVector;

    // Move the named record from one state to the next, or add it. @0x82AFD318
    void updateState(const EAStringC& name, AptFileSavedInputState::State expected,
                     AptFileSavedInputState::State next, AptFileSavedInputState::State initial);

    // ARTIST expands it in both callers; PS3 0x7EF46C.
    bool allStatesAre2(AptFileSavedInputState::State first, AptFileSavedInputState::State second)
    {
        for (FileVector::DbgIterator it = mFiles.Begin(); it != mFiles.End(); ++it)
        {
            if (it->meState != first && it->meState != second)
                return false;
        }
        return true;
    }

    FileVector mFiles;
};

// The replay's one instance (ARTIST dword_8324D810), defined in AptSavedInputCheckpoints.cpp.
extern AptSavedInputCheckpoints* gpAptSavedInputCheckpoints;
