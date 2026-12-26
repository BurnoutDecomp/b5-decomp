#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Memory/DataStream/CgsDataStreamCommandPoster.h"

// CgsMemory::SimpleDataStreamProducer
// ---------------------------------------------------------------------------
// A convenience front-end that drives a DataStreamCommandPoster: it owns the
// command poster (mCommandPoster) plus cached copies of the command/result
// geometry, a result iterator, and the streaming bookkeeping. Construct() sizes
// and constructs the embedded command poster over the caller-supplied command
// buffer, then caches the geometry the producer needs to replay results.
//
// X360 home (reconstructed in this pass):
//   Construct @ 0x8286A3B0
//
// DecFIGS byte_size 384 and ARTIST 8286A3B0 agree on the native
// layout: shared geometry at 0, private geometry at 0x20, the command poster
// at 0x80, streaming at 0x100 and the added count at 0x104. The poster
// supplies the original 128-byte alignment.
namespace CgsMemory
{
    // CgsSimpleDataStreamProducer.h:47 — read cursor over a producer's results.
    struct SimpleDataStreamResultIterator
    {
        // Construct() wires the iterator's parent back pointer directly.
        // (Additive: layout/sizeof unchanged.)
        friend struct SimpleDataStreamProducer;

        // Declared-only (not reconstructed in this TU pass).
        const void* GetFirst();
        const void* GetCurrent();

        // Header-inline (DWARF h:54): ARTIST has no out-of-line GetNext and inlines it at its call sites. The shape is
        // read off one inline site, VehicleManager::ReadRaceCarTractionLineTestResults 0x82618204..0x82618210:
        //     lwz r11, 0(r30) ; addi r11, r11, 1 ; stw r11, 0(r30)   <- ++miResultIndex
        //     bl  SimpleDataStreamResultIterator::GetCurrent          <- and return its answer
        // the bump happens first and GetCurrent re-validates the new cursor against the parent's command count.
        const void* GetNext()
        {
            ++miResultIndex;
            return GetCurrent();
        }

    private:
        s32                        miResultIndex;  // CgsSimpleDataStreamProducer.h:60
        SimpleDataStreamProducer*  mpParent;       // CgsSimpleDataStreamProducer.h:61
    };

    struct SimpleDataStreamProducer
    {
        // The iterator's GetCurrent reads the producer's private geometry
        // (mbIsStreaming/miNumAddedCommands/mpResultBuffer/miAlignedResultSize).
        // (Additive: layout/sizeof unchanged.)
        friend struct SimpleDataStreamResultIterator;

        // SimpleDataStreamConsumer::Construct @0x82868508 snapshots the producer's
        // whole SharedData head (`XMemCpy(this, lpProducer, 0x20)`) and then binds
        // its reader to mShared.mpPoster. Same precedent and same reason as the
        // iterator above -- the read side is a dual of this class, not a client.
        // (Additive: layout/sizeof unchanged.)
        friend struct SimpleDataStreamConsumer;

        // CgsSimpleDataStreamProducer.h:79 — geometry snapshot shared with the
        // streaming side. Not touched by Construct(); homed for completeness.
        struct SharedData
        {
            s32   miMaxCommands;       // h:81
            s32   miCommandSize;       // h:82
            s32   miMaxResults;        // h:83
            s32   miResultSize;        // h:84
            s32   miAlignedResultSize; // h:85
            void* mpResultBuffer;      // h:86
            DataStreamCommandPoster* mpPoster;  // h:87
        private:
            u32   muPad[1];            // h:89
        };

        // --- API (CgsSimpleDataStreamProducer.h:101-147) ---------------------
        // Reconstructed in this pass.
        void Construct(s32 liMaxCommands, s32 liCommandSize, void* lpCommandBuffer,
                       s32 liMaxResults, s32 liResultSize, void* lpResultBuffer);

        // Reconstructed in this pass (X360 0x8280FFF0). Static helper: the asm
        // takes all six arguments in r3-r8 with no `this` pointer (r3 is used as
        // the numeric liMaxCommands operand), so this is a static class method.
        static void GetRequiredBufferSizes(s32 liMaxCommands, s32 liCommandSize,
                                           s32 liMaxResults, s32 liResultSize,
                                           s32* lpiOutCommandBufferSize,
                                           s32* lpiOutResultBufferSize);
        // Begin / End / AddCommand / AllocateCommand / GetResultIterator / GetNumCommands are header-inline
        // members: DWARF places them at h:115..:147 beside the two out-of-line ones (Construct h:111,
        // GetRequiredBufferSizes h:101), and ARTIST exports no symbol for any of them: it inlines each at its call
        // sites (the shapes below are read off those sites).

        // Begin -- VehicleManager::StartVehicleContactGeneration 0x8262AEE8 inlines it three times (asm 0x8262BEA0..,
        // one per stream producer) and RunTractionLineTestJobs 0x825B5168 once (0x825B51F0..): publish the private stream
        // geometry into the shared snapshot (the six lwz/stw pairs +0x20..+0x34 -> +0x00..+0x14), bind the shared poster
        // pointer to the embedded poster (+0x18 <- this+0x80), raise mbIsStreaming (+0x100 <- 1), then
        // DataStreamCommandPoster::Begin 0x82867AE8. All four copies store the six fields in the same order (+0x00,
        // +0x08, +0x0C, +0x14, +0x04, +0x10: MaxCommands, MaxResults, ResultSize, ResultBuffer, CommandSize,
        // AlignedResultSize), which is the statement order below; in declaration order RunTractionLineTestJobs was 82.8.
        void Begin()
        {
            mShared.miMaxCommands       = miMaxCommands;
            mShared.miMaxResults        = miMaxResults;
            mShared.miResultSize        = miResultSize;
            mShared.mpResultBuffer      = mpResultBuffer;
            mShared.miCommandSize       = miCommandSize;
            mShared.miAlignedResultSize = miAlignedResultSize;
            mShared.mpPoster            = &mCommandPoster;

            mbIsStreaming = true;

            mCommandPoster.Begin();
        }

        // End -- TriangleCacheManager::EndUpdateTriangleCaches 0x828BF1AC..0x828BF1B8:
        //     lwz r31, 0x30(this) ; addi r3, r31, 0x80 ; bl DataStreamCommandPoster::End
        //     li  r20, 0          ; stb r20, 0x100(r31)
        // the mirror of Begin: close the embedded poster, then drop the streaming flag. It publishes nothing, so the
        // shared snapshot stays as the streaming side last saw it (the result iterator can still size itself).
        void End()
        {
            mCommandPoster.End();
            mbIsStreaming = false;
        }

        // AddCommand -- AddSphereListWithTriangleListToStream 0x828113A8..0x828113B4: `addi r3, producer, 0x80 ;
        // bl DataStreamCommandPoster::AddCommand ; stw r3, 0x104(producer)`; the swept twin 0x82811700 is
        // byte-identical. The producer-level return is modelled as the freshly stored count.
        s32 AddCommand(void* lpCommand)
        {
            miNumAddedCommands = mCommandPoster.AddCommand(lpCommand);
            return miNumAddedCommands;
        }

        s32  AddCommands(void* lpCommands, s32 liCommandCount);

        // AllocateCommand -- TriangleCacheManager::StartUpdateTriangleCaches 0x828BEE84..0x828BEE8C:
        //     addi r3, producer, 0x80 ; bl DataStreamCommandPoster::AllocateCommand ; stw r3, 0x104(producer)
        // FLAG: the producer-level return is not observed at that site (the console drops r3 after the store);
        // it is modelled as the freshly stored count, like AddCommand.
        s32 AllocateCommand(void** lppOutBuffer)
        {
            s32 liAdded = mCommandPoster.AllocateCommand(lppOutBuffer);
            miNumAddedCommands = liAdded;
            return liAdded;
        }

        s32  AllocateCommands(s32 liCommandCount, void** lppOutBuffer);

        // GetResultIterator -- TriangleCacheManager::EndUpdateTriangleCaches 0x828BF1F0: `ld r11, 0x38(producer) ;
        // std r11, <local>`, an 8-byte by-value copy of mResultIterator; the caller walks the copy, so the producer's own
        // cursor is left untouched.
        SimpleDataStreamResultIterator GetResultIterator() const
        {
            return mResultIterator;
        }

        // GetNumCommands -- the console reads the member inline (`lwz r11, 0x104(producer)` at 0x82810D54, the same
        // +0x104 the result iterator reads); the name comes from the DWARF declaration.
        s32 GetNumCommands() const
        {
            return miNumAddedCommands;
        }

    private:
        // --- members (CgsSimpleDataStreamProducer.h:152-163) -----------------
        SharedData                     mShared;            // h:152
        s32                            miMaxCommands;      // h:154
        s32                            miCommandSize;      // h:155
        s32                            miMaxResults;       // h:156
        s32                            miResultSize;       // h:157
        s32                            miAlignedResultSize;// h:158
        void*                          mpResultBuffer;     // h:159
        SimpleDataStreamResultIterator mResultIterator;    // h:160
        DataStreamCommandPoster        mCommandPoster;     // h:161
        bool                           mbIsStreaming;      // h:162
        s32                            miNumAddedCommands; // h:163

        static void AssertNativeLayout()
        {
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, mShared) == 0, "ARTIST producer shared geometry");
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, miMaxCommands) == 0x20, "ARTIST producer command capacity");
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, miMaxResults) == 0x28, "ARTIST producer result capacity");
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, mResultIterator) == 0x38, "ARTIST producer iterator");
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, mCommandPoster) == 0x80, "ARTIST producer poster");
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, mbIsStreaming) == 0x100, "ARTIST producer streaming flag");
            CGS_STATIC_ASSERT(offsetof(SimpleDataStreamProducer, miNumAddedCommands) == 0x104, "ARTIST producer added count");
            CGS_STATIC_ASSERT(sizeof(SimpleDataStreamProducer) == 0x180, "ARTIST producer size");
            CGS_STATIC_ASSERT(__alignof(SimpleDataStreamProducer) == 128, "ARTIST producer alignment");
        }
    };
}

#ifndef CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_H_FILE
#define CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Memory/DataStream/CgsSimpleDataStreamProducer.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsMemory {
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
    inline void SimpleDataStreamProducer::GetRequiredBufferSizes(
            s32 liMaxCommands, s32 liCommandSize,
            s32 liMaxResults, s32 liResultSize,
            s32* lpiOutCommandBufferSize, s32* lpiOutResultBufferSize)
    {
        CGS_ASSERT_STREAM_AT(liCommandSize % 16 == 0 && liCommandSize > 0,
                             "Invalid command size: " << liCommandSize << "\n",
                             CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_H_FILE, 182);

        const u32 luAlignedResultSize =
            (static_cast<u32>(liResultSize) + 0x7Fu) & ~0x7Fu;

        *lpiOutCommandBufferSize =
            (static_cast<u32>(liMaxCommands * liCommandSize) + 0x7Fu) & ~0x7Fu;
        *lpiOutResultBufferSize =
            (luAlignedResultSize * static_cast<u32>(liMaxResults) + 0x7Fu) & ~0x7Fu;
    }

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
    inline const void* SimpleDataStreamResultIterator::GetCurrent()
    {
        CGS_ASSERT_STREAM_AT(mpParent != 0, "No parent\n", CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_H_FILE, 287);
        CGS_ASSERT_STREAM_AT(!mpParent->mbIsStreaming, "Parent is streaming\n",
                             CGS_ARTIST_CGSSIMPLEDATASTREAMPRODUCER_H_FILE, 288);

        SimpleDataStreamProducer* const lpParent = mpParent;
        const s32 liNumAddedCommands = lpParent->miNumAddedCommands;

        if (miResultIndex < liNumAddedCommands)
            return reinterpret_cast<const char*>(lpParent->mpResultBuffer)
                 + lpParent->miAlignedResultSize * miResultIndex;

        miResultIndex = liNumAddedCommands;
        return 0;
    }
}
