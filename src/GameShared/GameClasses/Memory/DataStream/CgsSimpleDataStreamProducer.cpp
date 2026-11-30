// ⭐ THIS TU MOUNTS as of 2026-08-10 (ground wave). It was held off the link since 2026-08-06 by a
// single unresolved edge -- its Construct calls DataStreamCommandPoster::Construct @0x82869E08,
// which is an export-set hole -- and that edge is now carried by the loud dead trap in
// CgsDataStreamCommandPoster_LinkStub.cpp, exactly as CgsCollisionGenerator_StreamStubs.cpp carries
// the collide-stream family's. Nothing here is reachable yet; the mount is for LINK CLOSURE.
// GetCurrent/GetNext live in the sibling slice CgsSimpleDataStreamProducer_ResultIterator.cpp.

#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE "..\\..\\..\\GameShared\\GameClasses\\Memory/DataStream/CgsSimpleDataStreamProducer.h"

namespace CgsMemory
{
    // ARTIST 8286A3B0. r7 (liMaxResults) is unused. The native body stores
    // r4 at +0x28 (the DWARF-named result capacity), and leaves +0x20 untouched.
    // Retain that exact contract, including the untouched private/shared bytes.
    void SimpleDataStreamProducer::Construct(s32 liMaxCommands, s32 liCommandSize,
                                             void* lpCommandBuffer, s32 liMaxResults,
                                             s32 liResultSize, void* lpResultBuffer)
    {
        (void)liMaxResults;
        const s32 liCommandBufferSize = (liMaxCommands * liCommandSize + 127) & ~127;
        mCommandPoster.Construct(lpCommandBuffer, liCommandBufferSize, liCommandSize,
                                 0, 0, 0, 0);
        miResultSize = liResultSize;
        mpResultBuffer = lpResultBuffer;
        mResultIterator.mpParent = this;
        miMaxResults = liMaxCommands;
        miCommandSize = liCommandSize;
        miAlignedResultSize = (liResultSize + 127) & ~127;
        mbIsStreaming = false;
        mResultIterator.miResultIndex = 0;
        miNumAddedCommands = 0;
    }

    // X360 0x8280FFF0.
    // Computes the two backing-buffer sizes a producer needs for the requested
    // geometry, both rounded up to a 128-byte boundary:
    //   *lpuOutCommandBufferSize = round128(liMaxCommands * liCommandSize)
    //   *lpuOutResultBufferSize  = round128(round128(liResultSize) * liMaxResults)
    // The command size must be a positive multiple of 16; otherwise the assert
    // tripwire fires ("Invalid command size:" + the offending value).
    //
    // Asm: r29=liCommandSize validated as (liCommandSize % 16 == 0 && liCommandSize > 0);
    // command size = ((liMaxCommands*liCommandSize)+0x7F) & ~0x7F stored to r24;
    // result size = (((liResultSize+0x7F)&~0x7F)*liMaxResults + 0x7F) & ~0x7F stored to r23.
    void SimpleDataStreamProducer::GetRequiredBufferSizes(
            s32 liMaxCommands, s32 liCommandSize,
            s32 liMaxResults, s32 liResultSize,
            u32* lpuOutCommandBufferSize, u32* lpuOutResultBufferSize)
    {
        CGS_ASSERT_STREAM_AT(liCommandSize % 16 == 0 && liCommandSize > 0,
                             "Invalid command size: " << liCommandSize << "\n",
                             CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE, 182);

        const u32 luAlignedResultSize =
            (static_cast<u32>(liResultSize) + 0x7Fu) & ~0x7Fu;

        *lpuOutCommandBufferSize =
            (static_cast<u32>(liMaxCommands * liCommandSize) + 0x7Fu) & ~0x7Fu;
        *lpuOutResultBufferSize =
            (luAlignedResultSize * static_cast<u32>(liMaxResults) + 0x7Fu) & ~0x7Fu;
    }

    // ⭐ ADDED 2026-08-10 (cache-fill wave). Both are INLINED by the X360 at every call
    // site, so neither carries a symbol; the shapes are read off the sites the triangle-cache
    // fill uses.
    //
    // AllocateCommand -- TriangleCacheManager::StartUpdateTriangleCaches @0x828BEE84..0x828BEE8C:
    //     addi r3, producer, 0x80          <- &mCommandPoster
    //     bl   DataStreamCommandPoster::AllocateCommand
    //     stw  r3, 0x104(producer)         <- miNumAddedCommands = <the poster's new count>
    // ⚠️ FLAG: the producer-level RETURN value is not observed at that site (the console drops
    // r3 after the store). Modelled as the freshly stored count, mirroring the sibling
    // AddCommand shape; nothing in this tree reads it yet.
    s32 SimpleDataStreamProducer::AllocateCommand(void** lppOutBuffer)
    {
        miNumAddedCommands = mCommandPoster.AllocateCommand(lppOutBuffer);
        return miNumAddedCommands;
    }

    // ⭐ ADDED 2026-08-14 (walls leg 1). AddCommand -- declared since the class landed, never
    // bodied; nothing called it until the two collide-stream posters did. Same inlined shape as
    // AllocateCommand above, read off the poster sites (AddSphereListWithTriangleListToStream
    // @0x828113A8..0x828113B4: `addi r3, producer, 0x80 ; bl DataStreamCommandPoster::AddCommand ;
    // stw r3, 0x104(producer)`; the swept twin @0x82811700 is byte-identical). The producer-level
    // return is modelled as the freshly stored count, mirroring AllocateCommand's own FLAG note.
    s32 SimpleDataStreamProducer::AddCommand(void* lpCommand)
    {
        miNumAddedCommands = mCommandPoster.AddCommand(lpCommand);
        return miNumAddedCommands;
    }

    // End -- TriangleCacheManager::EndUpdateTriangleCaches @0x828BF1AC..0x828BF1B8:
    //     lwz r31, 0x30(this) ; addi r3, r31, 0x80 ; bl DataStreamCommandPoster::End
    //     li  r20, 0          ; stb r20, 0x100(r31)
    // i.e. the exact mirror of Begin() (which is CgsSimpleDataStreamProducer_Begin.cpp): close the
    // embedded poster, then drop the streaming flag. Unlike Begin it publishes nothing -- the
    // shared snapshot is left as the streaming side last saw it, which is what lets the result
    // iterator still size itself afterwards.
    void SimpleDataStreamProducer::End()
    {
        mCommandPoster.End();
        mbIsStreaming = false;
    }

    // GetResultIterator -- TriangleCacheManager::EndUpdateTriangleCaches @0x828BF1F0:
    //     ld  r11, 0x38(producer) ; std r11, <local>
    // i.e. an 8-byte BY-VALUE copy of mResultIterator (s32 miResultIndex + the 4-byte console
    // parent pointer) into the caller's frame. The caller then walks the COPY, so the
    // producer's own cursor is left untouched.
    SimpleDataStreamResultIterator SimpleDataStreamProducer::GetResultIterator() const
    {
        return mResultIterator;
    }

    // ⭐ MOVED OUT 2026-08-10 (ground wave): SimpleDataStreamResultIterator::GetCurrent
    // (X360 0x825B29A0) now lives in the mountable slice
    // CgsSimpleDataStreamProducer_ResultIterator.cpp, alongside GetNext, because the traction-line
    // harvest needs it and THIS home TU is still unmountable (its Construct calls the
    // declared-only DataStreamCommandPoster::Construct). Same reason CgsSimpleDataStream-
    // Producer_Begin.cpp exists. It was MOVED, not copied -- one definition, no LNK2005 --
    // and folds back here when this TU mounts.

    // ⭐ GetNumCommands -- ADDED 2026-08-10 (fill-worker wave 2). Declared since the class
    // landed, never bodied; nothing called it until RunFillTriangleCacheStream did.
    // The console does not call an accessor at all -- it reads the member inline
    // (`lwz r11, 0x104(producer)` @0x82810D54, and the same +0x104 the result iterator
    // reads) -- so the name comes from the DWARF declaration and the body is that load.
    s32 SimpleDataStreamProducer::GetNumCommands() const
    {
        return miNumAddedCommands;
    }
}

// FOLDED FROM CgsSimpleDataStreamProducer_Begin.cpp
// ============================================================================
// GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer_Begin.cpp
//
// ⭐ SLICE TU (big-five #2 wave, 2026-08-06): SimpleDataStreamProducer::Begin.
// The home TU (CgsSimpleDataStreamProducer.cpp) stays UNMOUNTED -- its Construct calls the
// still-declared-only DataStreamCommandPoster::Construct -- so the one method the mounted
// contact-generation chain needs lives here. Fold back when the home mounts.
//
// The X360 has no out-of-line emission: VehicleManager::StartVehicleContactGeneration
// @0x8262AEE8 INLINES this body three times (asm 0x8262BE10.., one per stream producer):
//   * publish the private stream geometry into the shared snapshot
//     (mShared.{miMaxCommands,miCommandSize,miMaxResults,miResultSize,miAlignedResultSize,
//     mpResultBuffer} <- the same-named private members -- the six lwz/stw pairs
//     +32..+52 -> +0..+20),
//   * bind the shared poster pointer to the embedded poster (+24 <- this+128),
//   * raise mbIsStreaming (+256 <- 1),
//   * then DataStreamCommandPoster::Begin @0x82867AE8.
// The PS3 DecFIGS keeps it out-of-line behind its thunks (sub_4BFEC8 family), same shape.
// ============================================================================

#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"

namespace CgsMemory
{
    void SimpleDataStreamProducer::Begin()
    {
        mShared.miMaxCommands       = miMaxCommands;
        mShared.miCommandSize       = miCommandSize;
        mShared.miMaxResults        = miMaxResults;
        mShared.miResultSize        = miResultSize;
        mShared.miAlignedResultSize = miAlignedResultSize;
        mShared.mpResultBuffer      = mpResultBuffer;
        mShared.mpPoster            = &mCommandPoster;

        mbIsStreaming = true;

        mCommandPoster.Begin();
    }
}

// FOLDED FROM CgsSimpleDataStreamProducer_ResultIterator.cpp
// ============================================================================
// GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer_ResultIterator.cpp
//
// ⭐ SLICE TU (ground wave, 2026-08-10): the SimpleDataStreamResultIterator read cursor.
// Same reason CgsSimpleDataStreamProducer_Begin.cpp exists -- the home TU
// (CgsSimpleDataStreamProducer.cpp) is still unmountable because its Construct calls the
// declared-only DataStreamCommandPoster::Construct, and the traction-line harvest
// (VehicleManager::ReadRaceCarTractionLineTestResults @0x82618058) needs the cursor.
// GetCurrent was MOVED here from the home TU, not copied; fold both back when the home mounts.
//
//   SimpleDataStreamResultIterator::GetCurrent  @ X360 0x825B29A0 (out-of-line, exported)
//   SimpleDataStreamResultIterator::GetNext     -- inlined by the console at its call sites
// ============================================================================

#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT

namespace CgsMemory
{
    // X360 0x825B29A0.
    // Returns a pointer to the result record the iterator currently points at.
    // The record address is mpResultBuffer + miAlignedResultSize * miResultIndex
    // (results are stored at the aligned stride). If the cursor has reached the
    // end (miResultIndex >= parent->miNumAddedCommands) the cursor is clamped to
    // the count and a null pointer is returned.
    //
    // Asm: a1[1]=mpParent checked non-null ('No parent'); mpParent+0x100=mbIsStreaming
    // checked false ('Parent is streaming'); then compares miResultIndex (a1[0]) with
    // mpParent[0x104]=miNumAddedCommands; else-branch computes
    // miAlignedResultSize(0x30)*miResultIndex + mpResultBuffer(0x34).
    const void* SimpleDataStreamResultIterator::GetCurrent()
    {
        CGS_ASSERT_STREAM_AT(mpParent != 0, "No parent\n", CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE, 287);
        CGS_ASSERT_STREAM_AT(!mpParent->mbIsStreaming, "Parent is streaming\n",
                             CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE, 288);

        SimpleDataStreamProducer* const lpParent = mpParent;
        const s32 liNumAddedCommands = lpParent->miNumAddedCommands;

        if (miResultIndex < liNumAddedCommands)
            return reinterpret_cast<const char*>(lpParent->mpResultBuffer)
                 + lpParent->miAlignedResultSize * miResultIndex;

        miResultIndex = liNumAddedCommands;
        return 0;
    }

    // No out-of-line X360 emission -- the console inlines this. The shape is read off one of the
    // inline sites, VehicleManager::ReadRaceCarTractionLineTestResults @0x82618204..0x82618210:
    //     lwz r11, 0(r30) ; addi r11, r11, 1 ; stw r11, 0(r30)   <- ++miResultIndex
    //     bl  SimpleDataStreamResultIterator::GetCurrent          <- and return its answer
    // i.e. the bump happens FIRST and GetCurrent then re-validates the new cursor against the
    // parent's command count (so a walk past the end yields null rather than an out-of-range read).
    const void* SimpleDataStreamResultIterator::GetNext()
    {
        ++miResultIndex;
        return GetCurrent();
    }
}

#undef CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_FILE
