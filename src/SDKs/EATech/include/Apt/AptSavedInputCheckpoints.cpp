// EATech Apt -- AptSavedInputCheckpoints: the files a saved-input replay waits for (AptSavedInputCheckpoints.h).

#include "SDKs/EATech/include/Apt/AptSavedInputCheckpoints.h"
#include "SDKs/EATech/include/Apt/AptLoader.h"        // AptLoader::IsLoaded / AptFilePtr
#include "SDKs/EATech/include/Apt/AptTarget.h"        // AptTarget::GetLoader
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"

AptSavedInputCheckpoints* gpAptSavedInputCheckpoints = 0;   // dword_8324D810

// ARTIST 0x82AFADB0. Swap the records with an empty container, which frees them.
void AptSavedInputCheckpoints::AllLinked()
{
    FileVector lEmpty;
    mFiles.Swap(lEmpty);
}

// ARTIST 0x82AEE980.
bool AptSavedInputCheckpoints::CanContinueSavedInputs()
{
    return allStatesAre2(AptFileSavedInputState::E_APT_SAVED_INPUT_PLAYED,
                         AptFileSavedInputState::E_APT_SAVED_INPUT_LOADED);
}

// ARTIST 0x82AEE938.
bool AptSavedInputCheckpoints::CanLinkPendingFiles()
{
    return allStatesAre2(AptFileSavedInputState::E_APT_SAVED_INPUT_LINKED,
                         AptFileSavedInputState::E_APT_SAVED_INPUT_LOADED);
}

// ARTIST 0x82AFD3D0.
void AptSavedInputCheckpoints::Checkpoint(const EAStringC& name)
{
    for (FileVector::DbgIterator it = mFiles.Begin(); it != mFiles.End(); ++it)
    {
        if (it->mInputName == name)
        {
            if (it->meState == AptFileSavedInputState::E_APT_SAVED_INPUT_LOADED)
                it->meState = AptFileSavedInputState::E_APT_SAVED_INPUT_LINKED;
            return;
        }
    }

    const bool bLoaded = (GetTargetSim()->GetLoader()->IsLoaded(name).pData != 0);
    if (bLoaded)
        mFiles.PushBack(AptFileSavedInputState(name, AptFileSavedInputState::E_APT_SAVED_INPUT_LINKED));
    else
        mFiles.PushBack(AptFileSavedInputState(name, AptFileSavedInputState::E_APT_SAVED_INPUT_PENDING));
}

// ARTIST 0x82AFD318. The first record of the name ends the search, whatever its state.
void AptSavedInputCheckpoints::updateState(const EAStringC& name, AptFileSavedInputState::State expected,
                                           AptFileSavedInputState::State next, AptFileSavedInputState::State initial)
{
    for (FileVector::DbgIterator it = mFiles.Begin(); it != mFiles.End(); ++it)
    {
        if (it->mInputName == name)
        {
            if (it->meState == expected)
                it->meState = next;
            return;
        }
    }

    mFiles.PushBack(AptFileSavedInputState(name, initial));
}
