#ifndef SDKS_EATECH_SND_SAMPLEDECODER_H
#define SDKS_EATECH_SND_SAMPLEDECODER_H

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndmix.h"

// ============================================================================
// SDKs/EATech/include/snd/SampleDecoder.h
//
// EATech "Snd" PCM sample-format decoders. This family converts an incoming
// stream of raw audio samples (in some source encoding) into per-channel s16
// destination buffers. The classes follow the X360 audio PDB: Snd::CShortDestDecoder
// is an abstract base with a vtable and no data (PDB sizeof 4: Feed, Decode and SetState pure
// virtual, a protected constructor and a protected virtual destructor), and each concrete decoder
// (PDB sizeof 24) declares its own private cursor state, a public constructor, the class
// `operator new` / `operator delete` and `GetState`:
//
//   +0x00  vtable
//   +0x04  mpSrc              u8*   read cursor into the source sample stream
//   +0x08  mpDst              s16*  last destination sample slot written
//   +0x0C  mRemainingSamples  s32   source samples still to decode (consumed by Decode)
//   +0x10  mSampleDataSize    s32   total samples handed in by Feed (set @ +0x10)
//   +0x14  mChannels          s16   number of output channels (read as lha, signed)
//
// The offsets are attested by the family's X360 Decode bodies (lwz +0xC remaining,
// lha +0x14 channel count, lwz +4 source cursor, stw +8 last-dest) and by the
// sibling CSign24IntDecS16::Feed @ 0x82B7A7AC (stw r4 -> +4, stw r5 -> +0x10,
// stw r6 -> +0xC). CShortDestDecoder is the shared polymorphic base whose vtable
// (off_821563F0) every derived decoder's destructor resets to during teardown.
//
// The per-format inner conversion differs only in how each source sample is
// widened/byte-ordered into the s16 destination; the surrounding cursor/loop
// bookkeeping is identical across the family. Each Decode is cited by its own
// X360 address in the matching .cpp.
//
// The constructor the generic player inlines (wavePlayMem 0x82B84CE8..0x82B84D5C, the three arms) stores
// the remaining count (+0xC) and the sample data size (+0x10) as zero and the channel count (+0x14)
// as one: the cursor and the last destination slot are left unset. `operator new` is the sound
// allocator hook (Snd::CODANew, 0x83277830, the call 0x82B84CD8); the vector-deleting destructors
// (0x82B7D0E8 ...) call Snd::CODADelete (0x83277834).
//
// Cited by X360 address only -- no reference-source provenance.
// ============================================================================

namespace Snd
{
    // Shared abstract base of the s16-destination sample decoders. The base's own vector-deleting
    // destructor is @ 0x82B73330 (stores off_821563F0, then operator delete on the deleting
    // variant). The three pure virtuals follow the PDB's declaration order (Feed, Decode, SetState, then
    // the destructor): ARTIST's base vtable 0x821563F0 holds three `_purecall` words (0x82C08F60) and
    // the destructor 0x82B73330, and every derived vtable (0x82156550 .. 0x821565AC) holds the
    // folded Feed 0x82B7A7A0 in slot 0, its Decode in slot 1 and the folded SetState 0x82B7A888 in
    // slot 2. The generic player (snd9_player.cpp) calls Feed through slot 0 and Decode through slot 1.
    class CShortDestDecoder
    {
    public:
        // Prime the decoder with a source span (PDB: int Feed(void*, int, int)). Returns 0 on success,
        // -1 if apSource is null or a prior span is still pending (mRemainingSamples != 0).
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining) = 0;

        // Decode aiCount source samples into apDest's per-channel destination
        // buffers. apDest is an array of s16* (one per channel); sample i of channel
        // c lands at apDest[c][i].
        virtual s32 Decode(s16* const* apDest, s32 aiCount) = 0;

        // Set the output channel count from *apNumChannels (PDB: void SetState(short*)).
        virtual void SetState(const s16* apNumChannels) = 0;

    protected:
        CShortDestDecoder() {}

        // Polymorphic base destructor (PDB: protected virtual). The body is empty (no owned resources) and header-inline:
        // every derived deleting destructor ARTIST keeps (0x82B7D098 CSign8IntDecS16, 0x82B7D0E8 ...) holds only the BASE
        // vtable store (0x821563F0) and the conditional operator delete, with no call to a base destructor, and the base
        // deleting destructor 0x82B73330 is the one vtable slot that still exists out of line.
        virtual ~CShortDestDecoder() {}
    };

    // Signed 16-bit source, byte-swapped into the s16 destination.
    // Decode @ 0x82B7A4E0  (stride 2 bytes/sample).
    class CSign16IntDecS16 : public CShortDestDecoder
    {
    public:
        CSign16IntDecS16()
        {
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mChannels = 1;
        }
        static void* operator new(size_t auSize) { return CODANew(auSize); }
        static void operator delete(void* apBlock) { CODADelete(apBlock); }
        virtual ~CSign16IntDecS16();
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining);
        virtual void SetState(const s16* apNumChannels);
        virtual s32 Decode(s16* const* apDest, s32 aiCount);

    private:
        u8* mpSrc;               // +0x04
        s16* mpDst;              // +0x08
        s32 mRemainingSamples;   // +0x0C
        s32 mSampleDataSize;     // +0x10
        s16 mChannels;           // +0x14
    };

    // Signed 16-bit source, copied verbatim into the s16 destination.
    // Decode @ 0x82B7A438  (stride 2 bytes/sample).
    class CSign16BigIntDecS16 : public CShortDestDecoder
    {
    public:
        CSign16BigIntDecS16()
        {
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mChannels = 1;
        }
        static void* operator new(size_t auSize) { return CODANew(auSize); }
        static void operator delete(void* apBlock) { CODADelete(apBlock); }
        virtual ~CSign16BigIntDecS16();
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining);
        virtual void SetState(const s16* apNumChannels);
        virtual s32 Decode(s16* const* apDest, s32 aiCount);

    private:
        u8* mpSrc;               // +0x04
        s16* mpDst;              // +0x08
        s32 mRemainingSamples;   // +0x0C
        s32 mSampleDataSize;     // +0x10
        s16 mChannels;           // +0x14
    };

    // Unsigned 8-bit source: bias by -128 then shift into the high byte of the s16.
    // Decode @ 0x82B7A7D8  (stride 1 byte/sample).
    class CUnSign8IntDecS16 : public CShortDestDecoder
    {
    public:
        CUnSign8IntDecS16()
        {
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mChannels = 1;
        }
        static void* operator new(size_t auSize) { return CODANew(auSize); }
        static void operator delete(void* apBlock) { CODADelete(apBlock); }
        virtual ~CUnSign8IntDecS16();
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining);
        virtual void SetState(const s16* apNumChannels);
        virtual s32 Decode(s16* const* apDest, s32 aiCount);

    private:
        u8* mpSrc;               // +0x04
        s16* mpDst;              // +0x08
        s32 mRemainingSamples;   // +0x0C
        s32 mSampleDataSize;     // +0x10
        s16 mChannels;           // +0x14
    };

    // Signed 24-bit source: take the top two bytes (big-endian) into the s16.
    // Decode @ 0x82B7A598  (stride 3 bytes/sample). No standalone destructor TU is
    // recorded for this format, so it inherits the compiler-generated destructor
    // that chains to ~CShortDestDecoder.
    class CSign24bIntDecS16 : public CShortDestDecoder
    {
    public:
        CSign24bIntDecS16()
        {
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mChannels = 1;
        }
        static void* operator new(size_t auSize) { return CODANew(auSize); }
        static void operator delete(void* apBlock) { CODADelete(apBlock); }
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining);
        virtual void SetState(const s16* apNumChannels);
        virtual s32 Decode(s16* const* apDest, s32 aiCount);

    private:
        u8* mpSrc;               // +0x04
        s16* mpDst;              // +0x08
        s32 mRemainingSamples;   // +0x0C
        s32 mSampleDataSize;     // +0x10
        s16 mChannels;           // +0x14
    };

    // Signed 24-bit source: take the UPPER two bytes of each little-endian 24-bit
    // frame (byte +2 high, byte +1 low) into the s16; the low byte +0 is dropped.
    // Decode @ 0x82B7A648  (stride 3 bytes/sample). Unlike the family's other
    // formats this one also owns a Feed @ 0x82B7A7A0 that primes the source span,
    // and a scalar-deleting destructor @ 0x82B7D188.
    class CSign24IntDecS16 : public CShortDestDecoder
    {
    public:
        CSign24IntDecS16()
        {
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mChannels = 1;
        }
        static void* operator new(size_t auSize) { return CODANew(auSize); }
        static void operator delete(void* apBlock) { CODADelete(apBlock); }
        virtual ~CSign24IntDecS16();
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining);
        virtual s32 Decode(s16* const* apDest, s32 aiCount);
        virtual void SetState(const s16* apNumChannels);

    private:
        u8* mpSrc;               // +0x04
        s16* mpDst;              // +0x08
        s32 mRemainingSamples;   // +0x0C
        s32 mSampleDataSize;     // +0x10
        s16 mChannels;           // +0x14
    };

    // Signed 8-bit source: shift the source byte up into the high byte of the s16
    // (no -128 bias -- the signed counterpart of CUnSign8IntDecS16).
    // Decode @ 0x82B7A6F8  (stride 1 byte/sample). SetState @ 0x82B7A888 sets the
    // channel count (+0x14) from a u16 source word.
    class CSign8IntDecS16 : public CShortDestDecoder
    {
    public:
        CSign8IntDecS16()
        {
            mRemainingSamples = 0;
            mSampleDataSize = 0;
            mChannels = 1;
        }
        static void* operator new(size_t auSize) { return CODANew(auSize); }
        static void operator delete(void* apBlock) { CODADelete(apBlock); }
        virtual ~CSign8IntDecS16();
        virtual s32 Feed(void* apSource, s32 aiCapacity, s32 aiRemaining);
        virtual s32 Decode(s16* const* apDest, s32 aiCount);
        virtual void SetState(const s16* apNumChannels);

    private:
        u8* mpSrc;               // +0x04
        s16* mpDst;              // +0x08
        s32 mRemainingSamples;   // +0x0C
        s32 mSampleDataSize;     // +0x10
        s16 mChannels;           // +0x14
    };
} // namespace Snd

#endif // SDKS_EATECH_SND_SAMPLEDECODER_H
