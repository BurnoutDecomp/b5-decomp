// ===========================================================================
// EATech Apt -- AptSavedInputCheckpoints (the saved-input replay/debug helpers).
//
// DECOMPILED from BURNOUT_X360_ARTIST.XEX (X360 asm is authoritative):
//   AptSavedInputCheckpoints::AllLinked               @ 0x82AFADB0
//   AptSavedInputCheckpoints::CanContinueSavedInputs  @ 0x82AEE980
//   AptSavedInputCheckpoints::CanLinkPendingFiles     @ 0x82AEE938
//   AptSavedInputCheckpoints::Checkpoint              @ 0x82AFD3D0
//
// These are a namespace of free functions over the saved-input list (the
// AptFileSavedInputStateVector, = the X360 BasicString<StringAsVectorEncoding<
// AptFileSavedInputState>>); each takes the list as the implicit `this` / first
// __fastcall arg. See AptSavedInputCheckpoints.h for the container lineage + the
// named-member treatment. Its storage comes from StringAsVectorPolicy::ReAlloc.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptSavedInputCheckpoints.h"
#include "SDKs/EATech/include/Apt/AptLoader.h"        // AptLoader::IsLoaded / AptFilePtr
#include "SDKs/EATech/include/Apt/AptTarget.h"        // AptTarget::GetLoader (full type for the member call)
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"     // AptSharedPtrDecRef / AptSharedPtrDelete

#include "SDKs/EATech/include/Apt/StringAsVectorPolicy.h"

// ---------------------------------------------------------------------------
// The current AptTarget the saved-input system runs against (ARTIST off_8324E574
// -- the same global AptLinker::Update reads). off_8324E574's LIVE definition is
// `gpAptTarget` (AptTarget.cpp, declared by the included AptTarget.h, stamped by
// AptInit's target bring-up + AptUpdate); the old `gpCurrentAptTarget` extern
// bound AptGlobals.cpp's dead never-written duplicate of the same console slot,
// so Checkpoint dereferenced null. The loader is reached through the named
// GetLoader accessor (console: target+0x1C).
// ---------------------------------------------------------------------------

// The single global checkpoint list (declared in the header; homed by the boot TU).
AptFileSavedInputStateVector* gpAptSavedInputCheckpoints = 0;   // dword_8324D810

// ===========================================================================
// AptFileSavedInputStateVector. The slot after the last record always holds an empty
// record (the string template's terminator), so a heap block has one slot more than
// the capacity.
// ===========================================================================
AptFileSavedInputStateVector::~AptFileSavedInputStateVector()
{
    if (mpData != mInlineStorage)
        StringAsVectorPolicy::ReAlloc(mpData, 0, 0);
}

void AptFileSavedInputStateVector::Reserve(int32_t nCount)
{
    if (nCount > mnCapacity)
    {
        if (nCount <= 1)
        {
            mnCapacity = nCount;   // the inline buffer: one record and the terminator
        }
        else
        {
            AptFileSavedInputState* pNew =
                StringAsVectorPolicy::ReAlloc<AptFileSavedInputState>(0, 0, nCount + 1);
            for (int32_t i = 0; i < mnSize; ++i)
                pNew[i] = mpData[i];
            mnCapacity = nCount;
            if (mpData != mInlineStorage)
                StringAsVectorPolicy::ReAlloc(mpData, 0, 0);
            mpData = pNew;
            mpData[mnSize] = AptFileSavedInputState();
        }
    }
}

// The insertion at the end (Insert 0x82AF8460 with the end position): the capacity doubles (2.0 at 0x82001D9C)
// when the new size reaches it.
void AptFileSavedInputStateVector::PushBack(const AptFileSavedInputState& rState)
{
    const int32_t nNewSize = mnSize + 1;
    if (nNewSize >= mnCapacity)
    {
        int32_t nCapacity = static_cast<int32_t>(static_cast<float>(mnCapacity) * 2.0f);
        if (nCapacity < nNewSize)
            nCapacity = nNewSize;
        // Insert runs again after the growth (0x82AF8610), so a capacity that only equals the new size grows once more.
        Reserve(nCapacity);
        PushBack(rState);
        return;
    }
    mpData[mnSize] = rState;
    mpData[nNewSize] = AptFileSavedInputState();
    mnSize = nNewSize;
}

// 0x82AEC4C8: exchange the headers; a side that lived in its inline buffer keeps pointing at its own, and the two
// buffers are exchanged through a scratch pair.
void AptFileSavedInputStateVector::Swap(AptFileSavedInputStateVector& rOther)
{
    const int32_t nSize = mnSize;
    mnSize = rOther.mnSize;
    rOther.mnSize = nSize;

    const int32_t nCapacity = mnCapacity;
    mnCapacity = rOther.mnCapacity;
    rOther.mnCapacity = nCapacity;

    AptFileSavedInputState* const pData = mpData;
    const bool bInline      = (mpData == mInlineStorage);
    const bool bOtherInline = (rOther.mpData == rOther.mInlineStorage);
    mpData        = bOtherInline ? mInlineStorage : rOther.mpData;
    rOther.mpData = bInline ? rOther.mInlineStorage : pData;

    if (bOtherInline || bInline)
    {
        AptFileSavedInputState aScratch[2];
        for (int32_t i = 0; i < 2; ++i)
            aScratch[i] = mInlineStorage[i];
        for (int32_t i = 0; i < 2; ++i)
            mInlineStorage[i] = rOther.mInlineStorage[i];
        for (int32_t i = 0; i < 2; ++i)
            rOther.mInlineStorage[i] = aScratch[i];
    }
}

void AptFileSavedInputStateVector::Clear()
{
    AptFileSavedInputStateVector lEmpty;
    Swap(lEmpty);
}

// ===========================================================================
// AptSavedInputCheckpoints -- the saved-input checkpoint operations.
// ===========================================================================
namespace AptSavedInputCheckpoints
{

// ---------------------------------------------------------------------------
// AllLinked @0x82AFADB0 -- drop every record: swap the list with an empty one, which
// frees the old records on the way out.
// ---------------------------------------------------------------------------
void AllLinked(AptFileSavedInputStateVector& rList)
{
    AptFileSavedInputStateVector lEmpty;
    rList.Swap(lEmpty);
}

// ---------------------------------------------------------------------------
// CanContinueSavedInputs @0x82AEE980 -- true unless some record is still in a
// state other than LOADED(2) or PLAYED(4). (Walks begin..begin+count, stride 8;
// reads *(element+4) = meState. The X360 short-circuits on the first failure.)
// ---------------------------------------------------------------------------
bool CanContinueSavedInputs(const AptFileSavedInputStateVector& rList)
{
    const AptFileSavedInputState* const pEnd = rList.end();
    for (const AptFileSavedInputState* pRec = rList.begin(); pRec != pEnd; ++pRec)
    {
        if (pRec->meState != E_APT_SAVED_INPUT_PLAYED &&
            pRec->meState != E_APT_SAVED_INPUT_LOADED)
        {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// CanLinkPendingFiles @0x82AEE938 -- true unless some record is still in a state
// other than LOADED(2) or LINKED(3) (every pending file is ready for the linker).
// ---------------------------------------------------------------------------
bool CanLinkPendingFiles(const AptFileSavedInputStateVector& rList)
{
    const AptFileSavedInputState* const pEnd = rList.end();
    for (const AptFileSavedInputState* pRec = rList.begin(); pRec != pEnd; ++pRec)
    {
        if (pRec->meState != E_APT_SAVED_INPUT_LINKED &&
            pRec->meState != E_APT_SAVED_INPUT_LOADED)
        {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Checkpoint @0x82AFD3D0 -- register a checkpoint for `name`.
//
// X360 flow:
//   1. Scan the existing records for one whose mInputName equals `name`
//      (Burnout_X360_Artist_0040_0 @0x82AD85D8 = the AptFileSavedInputState name
//      equality, which only compares the embedded EAStringC). On a hit: if that
//      record is LOADED(2), promote it to LINKED(3); either way, return.
//   2. On a miss: ask the current target's loader whether the file is loaded
//      (AptLoader::IsLoaded), releasing the counted reference it hands back, and
//      append a new record -- LINKED(3) if loaded, PENDING(1) if not.
// The trailing DecreaseInternalRefCount the asm performs is the temporary record's
// ~EAStringC after PushBack copies it in; the temp here does that on scope exit.
// ---------------------------------------------------------------------------
void Checkpoint(AptFileSavedInputStateVector& rList, const EAStringC& name)
{
    // 1. Promote an existing record for this name.
    AptFileSavedInputState* const pEnd = rList.end();
    for (AptFileSavedInputState* pRec = rList.begin(); pRec != pEnd; ++pRec)
    {
        if (pRec->mInputName == name)
        {
            if (pRec->meState == E_APT_SAVED_INPUT_LOADED)
                pRec->meState = E_APT_SAVED_INPUT_LINKED;
            return;
        }
    }

    // 2. Not present -- is the file already loaded?
    AptLoader* pLoader = GetTargetSim()->GetLoader();
    const bool bLoaded = (pLoader->IsLoaded(name).pData != 0);

    if (bLoaded)
        rList.PushBack(AptFileSavedInputState(name, E_APT_SAVED_INPUT_LINKED));
    else
        rList.PushBack(AptFileSavedInputState(name, E_APT_SAVED_INPUT_PENDING));
}

// ARTIST @0x82AFD318. The first match either changes state or ends the scan.
void updateState(AptFileSavedInputStateVector& rList, const EAStringC& name,
                 E_APT_SAVED_INPUT_STATE expected, E_APT_SAVED_INPUT_STATE next,
                 E_APT_SAVED_INPUT_STATE initial)
{
    AptFileSavedInputState* const end = rList.end();
    for (AptFileSavedInputState* record = rList.begin(); record != end; ++record)
    {
        if (record->mInputName == name)
        {
            if (record->meState == expected)
                record->meState = next;
            return;
        }
    }

    rList.PushBack(AptFileSavedInputState(name, initial));
}

}   // namespace AptSavedInputCheckpoints
