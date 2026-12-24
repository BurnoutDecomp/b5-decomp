#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Memory/DataStream/CgsDataStreamResultReader.h"

// CgsMemory::DataStreamResultPoster
// ---------------------------------------------------------------------------
// The posting side that feeds a DataStreamResultReader: callers append fixed-
// stride result records (and optionally variable-size data) which the consuming
// reader plays back. The poster is a thin wrapper that owns nothing but a back
// pointer to the reader (mpReader @ +0); the actual buffers and the packed
// 64-bit lock-free status word live on the reader. The poster mutates the
// reader's status word via an atomic compare-and-swap loop (the reader's
// Futex::AtomicUint64 mEncodedStatus), then block-copies the new records into
// the reader's result buffer.
//
// X360 homes (reconstructed in this pass):
//   AddResults @ 0x828680F0
//   Construct  @ 0x82867FF0
//   Destruct   @ 0x82868070
//
// Layout: a single member mpReader @ +0 (verified against the AddResults
// pseudocode: `r10 = *this` reads mpReader, then dereferences the reader's
// members through it). Member access is by name throughout.
namespace CgsMemory
{
    struct CGS_ALIGN(128) DataStreamResultPoster
    {
        // --- API (CgsDataStreamResultPoster.h:56-83) -------------------------
        // Reconstructed in this pass.
        s32 AddResults(void* lpResults, s32 liResultCount);

        // Reconstructed in this pass (X360 0x82867FF0). Binds this poster to
        // lpReader and registers it as a user of the reader's stream: atomically
        // increments the reader's packed numUsers nibble (bits 48-51 of
        // mEncodedStatus) via a compare-and-swap retry loop, preserving the
        // numResults and dataBufferUsed fields.
        void Construct(DataStreamResultReader* lpReader);

        // Reconstructed in this pass (X360 0x82868070). Atomically decrements
        // the bound reader's packed numUsers nibble via the same compare-and-
        // swap retry loop as Construct (unregisters this poster as a user).
        void Destruct();

        // Declared-only (not reconstructed in this TU pass).
        void* AllocateData(s32 liSize, s32 liAlignment);
        s32   AddResult(void* lpResult);
        // ARTIST 0x82868190 compares the stride unsigned (cmplwi), as DWARF's uint32_t return type gives.
        u32   GetResultSize() const { return mpReader->miResultSize; }
        u32   GetMaxResultsInBuffer() const;

    private:
        // Reader-status helpers (CgsDataStreamResultPoster.h:95/98); AddResults' DWARF call list names both.
        u64  GetReaderEncodedStatus() const { return mpReader->mEncodedStatus.GetValue(); }
        bool SetReaderEncodedStatusConditional(u64 luNewValue, u64 luCurrValue)
        {
            return mpReader->mEncodedStatus.SetValueConditional(luNewValue, luCurrValue);
        }

        // --- member (CgsDataStreamResultPoster.h:92) -------------------------
        DataStreamResultReader* mpReader;  // +0  the reader this poster feeds
    };
}

CGS_STATIC_ASSERT(sizeof(CgsMemory::DataStreamResultPoster) == 128, "ARTIST DataStreamResultPoster size");
CGS_STATIC_ASSERT(__alignof(CgsMemory::DataStreamResultPoster) == 128, "ARTIST DataStreamResultPoster alignment");
