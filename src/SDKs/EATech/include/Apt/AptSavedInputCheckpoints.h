#pragma once

// ===========================================================================
// EATech Apt -- AptSavedInputCheckpoints: the saved-input replay/debug helpers.
//
// AptSavedInputCheckpoints is a NAMESPACE of free functions operating on the Apt
// saved-input (input replay / debug record-and-playback) list -- a single global
// vector of AptFileSavedInputState records (ARTIST dword_8324D810). Each record is
// {EAStringC mInputName; E_APT_SAVED_INPUT_STATE meState}. The AptLinker
// (AptLinker::Update @0x82B0CC68) and the saved-input replay tick (sub_82B0D7E8)
// drive the list through these:
//   - Checkpoint(list, name)        register/promote a file as it streams in.
//   - CanLinkPendingFiles(list)     gate AptLinker::Update (every record 2 or 3).
//   - CanContinueSavedInputs(list)  gate the replay tick (every record 2 or 4).
//   - AllLinked(list)               clear the list once all files are linked.
// (On the X360 each takes the list as the implicit `this` / first __fastcall arg
// r3 -- the saved-input vector itself.)
//
// THE CONTAINER: on the X360 the list is the EA "string-as-vector" idiom --
//   BasicString<StringAsVectorEncoding<AptFileSavedInputState>, StringAsVectorPolicy>
// i.e. the EAStringC/BasicString template reused as a generic vector (the same
// StringAsVectorPolicy<AptFileSavedInputState>::ReAlloc that AptFileSavedInputState.h
// names; ReAlloc @0x82AEFC00 / Insert @0x82AF8460 / the swap-assign @0x82AEC4C8).
// The header is {size, capacity, begin} followed by an inline buffer of two records
// (28 bytes: ctor in AllLinked 0x82AFADBC..0x82AFADF0, dtor 0x82AF83F8). It is
// reconstructed as the typed vector AptFileSavedInputStateVector, the counterpart of
// AptLinker::PendingFileVector.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptFileSavedInputState.h"   // element type + E_APT_SAVED_INPUT_STATE
#include "SDKs/EATech/include/Apt/AptString/EAString.h"        // EAStringC (the Checkpoint key)

struct AptFileSavedInputStateVector
{
    int32_t                 mnSize;              // +0x00 logical element count
    int32_t                 mnCapacity;          // +0x04 allocated slots
    AptFileSavedInputState* mpData;              // +0x08 storage (mInlineStorage while small)
    AptFileSavedInputState  mInlineStorage[2];   // +0x0C

    AptFileSavedInputStateVector() : mnSize(0), mnCapacity(0), mpData(mInlineStorage) {}
    ~AptFileSavedInputStateVector();                       // 0x82AF83F8

    AptFileSavedInputState*       begin()       { return mpData; }
    AptFileSavedInputState*       end()         { return mpData + mnSize; }
    const AptFileSavedInputState* begin() const { return mpData; }
    const AptFileSavedInputState* end()   const { return mpData + mnSize; }
    int32_t                       size()  const { return mnSize; }

    void PushBack(const AptFileSavedInputState& rState);   // 0x82AFB0D0
    void Swap(AptFileSavedInputStateVector& rOther);       // 0x82AEC4C8
    void Clear();                                          // release all + free storage

private:
    void Reserve(int32_t nCount);                          // 0x82AF5108
};

// ---------------------------------------------------------------------------
// The saved-input checkpoint operations. A namespace (not a class) -- the IDA
// `AptSavedInputCheckpoints::` qualifier is a namespace; the container's real type
// is BasicString<StringAsVectorEncoding<AptFileSavedInputState>> (above).
// ---------------------------------------------------------------------------
namespace AptSavedInputCheckpoints
{
    // @0x82AFADB0 -- clear the checkpoint list (the X360 swaps the vector with an
    // empty temporary and destroys the temporary, freeing the elements + storage;
    // the leftover return value is unused). Symbol name kept verbatim.
    void AllLinked(AptFileSavedInputStateVector& rList);

    // @0x82AEE980 -- true iff every record is LOADED(2) or PLAYED(4) (the replay
    // may continue: nothing is still PENDING / being-linked).
    bool CanContinueSavedInputs(const AptFileSavedInputStateVector& rList);

    // @0x82AEE938 -- true iff every record is LOADED(2) or LINKED(3) (all pending
    // files are ready for the linker).
    bool CanLinkPendingFiles(const AptFileSavedInputStateVector& rList);

    // @0x82AFD3D0 -- register a checkpoint for `name`. If a record for the name
    // already exists, promote it from LOADED(2) to LINKED(3); otherwise append a
    // new record, LINKED(3) when the file is already loaded or PENDING(1) when it
    // is not (queried through the current AptTarget's loader).
    void Checkpoint(AptFileSavedInputStateVector& rList, const EAStringC& name);

    // @0x82AFD318 -- update the named record if its state matches, or append it.
    void updateState(AptFileSavedInputStateVector& rList, const EAStringC& name,
                     E_APT_SAVED_INPUT_STATE expected, E_APT_SAVED_INPUT_STATE next,
                     E_APT_SAVED_INPUT_STATE initial);
}

// ---------------------------------------------------------------------------
// The single global checkpoint list (ARTIST dword_8324D810), defined in
// AptSavedInputCheckpoints.cpp and constructed empty by the Apt update bring-up
// (AptInit.cpp). AptLinker::Update and the replay tick operate on this instance.
// ---------------------------------------------------------------------------
extern AptFileSavedInputStateVector* gpAptSavedInputCheckpoints;   // dword_8324D810
