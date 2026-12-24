// =====================================================================================
// rw::audio::core::Decoder bodies.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every offset, width and side-effect. No LegacySrc source and no
// DecFIGS DWARF exist for this TU. See Decoder.h for the byte layout of Decoder and its
// inline Request-ring / source-Buffer descriptors.
//   AdvanceDecodeState    @0x82B679D8
//   Decode                @0x82B67A50
//   GetCurrentRequestDesc @0x82B92050
//   (GetSamplesRemaining @0x826914D0 and Release @0x82691528 are header-inline in Decoder.h)
//   ~Decoder / 'vector deleting destructor' @0x82B678D8 (compiler thunk; see below)
//
// The `_savegprlr_24` / `_restgprlr_24` calls in Decode's pseudocode are the compiler's
// register save/restore prologue/epilogue helpers -- not source-level calls -- so they
// are dropped. XMemCpy is the Xbox platform block copy (declared here, defined in the
// platform TU). System::spInstance (ARTIST 0x83271928) is the shared rwaudio System singleton, freed through
// System::Free (the same singleton Collection/PlugIn reach).
// =====================================================================================

#include "rw/audio/core/Decoder.h"
#include "rw/audio/core/PlugIn.h" // rw::audio::core::System (Free)

#include <cstddef> // offsetof

namespace rw
{
namespace audio
{
namespace core
{

// Xbox platform interleaved block copy (declaration only for the per-TU compile gate).
#include <xtl.h> // XMemCpy (xbox.h: PVOID XMemCpy(PVOID, CONST VOID*, SIZE_T))

// --- layout pins for the inline request ring ---
//
// ⚠️ REVISED 2026-08-28 (phase E). These used to pin the CONSOLE stride: sizeof == 20 and
// miStartSample/miEndSample at the absolute console offsets +0x08/+0x0C. That held only
// while the record was believed pointer-free. Raw-decoding Decoder::Feed @0x82B67920 (an
// exporter gap) showed the console stores a POINTER at +0x00 -- the chunk it was handed --
// so on x64 the record legitimately grows and those absolute offsets legitimately move.
// The old asserts fired, which is exactly what they were for: they caught the widening
// instead of letting it silently shift the two sample fields.
//
// What is actually invariant is the ORDER and the self-consistency of the ring, so that is
// what is pinned now. Every committed consumer reaches the ring through RequestQueue()[i],
// i.e. host array indexing, so they all stay in step automatically.
//
// ⚠️ THE ONE THING THAT MUST MATCH THIS: whoever ALLOCATES the ring must size it with
// sizeof(DecoderRequest), never the console's 0x14. That is DecoderRegistry::DecoderFactory
// @0x82B6C778 (`mulli r21, r26, 0x14`), which is itself an exporter gap and is not bodied
// on the host yet -- when it lands, it must use the host sizeof or the ring and its
// consumers will disagree.
CGS_STATIC_ASSERT((offsetof(DecoderRequest, miStartSample) < offsetof(DecoderRequest, miEndSample)),
              "DecoderRequest: the sample range must stay in start-then-end order");
CGS_STATIC_ASSERT((offsetof(DecoderRequest, mpFedData) == 0),
              "DecoderRequest: the fed-chunk pointer is the leading word (Feed: stw r4, 0)");
CGS_STATIC_ASSERT((offsetof(DecoderRequest, mpSeekData) == sizeof(void *)),
              "DecoderRequest: the seek-table base is the SECOND word (Feed: stw r8, 4)");
CGS_STATIC_ASSERT((sizeof(DecoderRequest) >= 20),
              "DecoderRequest must still cover every console field it carries");
// ⭐ 2026-08-29: the record carries TWO pointers, not one. `mpSeekData` was `u32
// muReserved04`; on x64 that silently truncated the seek-table base every consumer needs.
// The pin above exists so a future "tidy-up" that reorders or re-narrows either pointer
// fails the build instead of corrupting the ring.
CGS_STATIC_ASSERT((sizeof(DecoderRequest) >= 2 * sizeof(void *) + 3 * sizeof(u32)),
              "DecoderRequest: two pointers plus the sample range and flags must all fit");

// -------------------------------------------------------------------------------------
// ~Decoder @0x82B678D8
// The X360 'vector deleting destructor' thunk simply reinstalls the Decoder vtable and,
// when the deleting flag is set, calls operator delete. That whole thunk is compiler-
// generated from this virtual destructor (per the project convention of dropping
// deleting-destructor thunks), so only the (empty) source destructor is written here.
// -------------------------------------------------------------------------------------
Decoder::~Decoder()
{
}

// -------------------------------------------------------------------------------------
// AdvanceDecodeState @0x82B679D8
// Advance the decode cursor by `iCount`. When it reaches the end of the current request
// slot, clear that slot, step the ring cursor (wrapping at mucRequestCount), and reseed
// the cursor from the next slot's start sample.
// -------------------------------------------------------------------------------------
void Decoder::AdvanceDecodeState(s32 count)
{
    DecoderRequest *request = RequestAt(mucRequestDecodeIndex);
    miCurrentSampleOffset += count;
    if (miCurrentSampleOffset != request->miEndSample)
        return;

    request->miEndSample = 0;
    miCurrentSampleOffset = AdvanceSlot(&mucRequestDecodeIndex)->miStartSample;
}

// -------------------------------------------------------------------------------------
// Decode @0x82B67A50
// Produce up to `iNumSamples` interleaved samples into `pOutput`, returning the count
// actually produced.
//
// Two paths, selected by mucUsesSourceBuffer:
//  * source-buffer path -- the codec decodes into the decoder's inline scratch Buffer,
//    then this method scatters/interleaves the staged samples into the caller's output,
//    first draining any samples carried from the previous call, then decoding fresh
//    chunks a request at a time; and
//  * direct path -- the codec decodes straight into the caller's output buffer, one
//    request chunk at a time, until the request is exhausted or the output is full.
// -------------------------------------------------------------------------------------
s32 Decoder::Decode(DecoderBuffer *pDecodedSampleBuffer, s32 numSamples)
{
    s32 samplesDecoded = 0;

    if (mucUsesSourceBuffer)
    {
        DecoderBuffer *pSource = SourceBuffer();

        // Drain what the previous call left in the source buffer.
        if (muCarrySamples)
        {
            samplesDecoded = muCarrySamples < numSamples ? muCarrySamples : numSamples;
            for (u32 channel = 0; channel < mucChannelCount; ++channel)
            {
                XMemCpy(pDecodedSampleBuffer->mpData + pDecodedSampleBuffer->muStride * channel,
                        pSource->mpData + (pSource->muStride * channel - muCarrySamples + pSource->muSampleCursor),
                        samplesDecoded * sizeof(f32));
            }
            muCarrySamples = static_cast<u16>(muCarrySamples - samplesDecoded);
            AdvanceDecodeState(samplesDecoded);
        }

        while (samplesDecoded < numSamples)
        {
            DecoderRequest *pRequest = RequestAt(mucRequestDecodeIndex);
            if (pRequest->miEndSample == 0)
                break;

            const s32 samplesWanted = numSamples - samplesDecoded;
            const s32 blockSamples = mpDecodeCallback(this, pSource, samplesWanted);
            const s32 samplesLeft = pRequest->miEndSample - miCurrentSampleOffset;
            const u16 available = static_cast<u16>(blockSamples < samplesLeft ? blockSamples : samplesLeft);
            muCarrySamples = available;
            pSource->muSampleCursor = available;

            const s32 samplesToCopy = muCarrySamples < samplesWanted ? muCarrySamples : samplesWanted;
            for (u32 channel = 0; channel < mucChannelCount; ++channel)
            {
                XMemCpy(pDecodedSampleBuffer->mpData + (pDecodedSampleBuffer->muStride * channel + samplesDecoded),
                        pSource->mpData + pSource->muStride * channel, samplesToCopy * sizeof(f32));
            }
            samplesDecoded += samplesToCopy;
            muCarrySamples = static_cast<u16>(muCarrySamples - samplesToCopy);
            AdvanceDecodeState(samplesToCopy);
        }
    }
    else
    {
        while (samplesDecoded < numSamples)
        {
            DecoderRequest *pRequest = RequestAt(mucRequestDecodeIndex);
            if (pRequest->miEndSample == 0)
                break;

            const s32 samplesWanted = numSamples - samplesDecoded;
            const s32 samplesLeft = pRequest->miEndSample - miCurrentSampleOffset;
            const s32 samplesToDecode = samplesWanted < samplesLeft ? samplesWanted : samplesLeft;
            mpDecodeCallback(this, pDecodedSampleBuffer, samplesToDecode);
            samplesDecoded += samplesToDecode;
            AdvanceDecodeState(samplesToDecode);
        }
    }

    return samplesDecoded;
}

// -------------------------------------------------------------------------------------
// GetCurrentRequestDesc @0x82B92050
// Return the request at the read cursor. If that slot is empty, return null (leaving the
// cursor put); otherwise advance the read cursor (wrapping at mucRequestCount) and return
// the (original) request.
// -------------------------------------------------------------------------------------
DecoderRequest *Decoder::GetCurrentRequestDesc()
{
    DecoderRequest *request = RequestAt(mucRequestReadIndex);
    if (!request->miEndSample)
        return 0;

    AdvanceSlot(&mucRequestReadIndex);
    return request;
}

// -------------------------------------------------------------------------------------
// Feed @0x82B67920 -- hand the decoder one more chunk.
//
// EXPORTER GAP: this address has no dossier, so the body below was raw-decoded from the
// decrypted XEX (file_off 0x00B6A920) and hand-disassembled instruction by instruction.
// It is the PRODUCER half of the request ring whose consumer side (Decode /
// AdvanceDecodeState / GetCurrentRequestDesc / GetSamplesRemaining) was already
// reconstructed, and both SndPlayer1 families call it from their SubmitChunk.
//
// Fill the slot at the write cursor, tell the codec about it through FeedEvent, advance
// the cursor, and return the index of the slot just filled -- that index IS the "decoder
// request handle" the players store in their feed descriptors and later pass to
// GetSamplesRemaining.
// -------------------------------------------------------------------------------------
Decoder::RequestHandle Decoder::Feed(const void *data, s32 numSamples, FeedType feedType, s32 startSample,
                                     const u8 *seekData, s32 seekVersion)
{
    const RequestHandle slot = mucRequestWriteIndex;
    DecoderRequest *request = RequestAt(slot);
    if (request->miEndSample)
        return 0;

    request->mpFedData = data;
    request->mpSeekData = seekData;
    request->miStartSample = startSample;
    request->miEndSample = numSamples;
    request->mucFlag11 = static_cast<u8>(seekVersion);
    request->mucContinue = static_cast<u8>(feedType);
    FeedEvent(slot);

    if (mucRequestWriteIndex == mucRequestDecodeIndex)
        miCurrentSampleOffset = request->miStartSample;

    AdvanceSlot(&mucRequestWriteIndex);
    return slot;
}

} // namespace core
} // namespace audio
} // namespace rw
