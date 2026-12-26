// =====================================================================================
// rw::audio::core::Fir64 -- polyphase FIR (finite-impulse-response) filter kernel bodies.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store and every multiply-accumulate. Reconstructed solely from
// the disassembly at the @0x82xxxxxx addresses below; see Fir64.h for the byte-exact
// work-buffer layout.
//   ClearBuffer        @0x82B69808 -- store-for-store
//   CreateInstance     @0x82B6D688 -- store-for-store
//   GetSize            @0x82B6D678 -- store-for-store
//   HammingWindow      @0x82B69758 -- store-for-store (cos Hamming window)
//   MultiplyAccumulate @0x82B69828 -- the FIR convolution, lowered from the X360 VMX
//                                     vmaddfp MAC loop to a faithful scalar accumulate
//                                     over the committed coefficient/sample rows.
//   Filter             @0x82B6D6E0 -- the polyphase block driver, store-for-store.
// =====================================================================================

#include "rw/audio/core/Fir64.h"
#include "rw/audio/core/Mixer.h" // SampleBuffer: the graph node, sample base +0x04 and stride +0x0E

#include <cmath>   // cos (the X360 cos)
#include <cstring> // memcpy
#include <xtl.h>   // XMemSet / XMemCpy

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// GetSize @0x82B6D678
//   4*(numTaps*numPhases) + 8 -- the (numPhases*numTaps) f32 scratch buffer plus the
//   8-byte header (the buffer starts 8-aligned just past the header).
// -------------------------------------------------------------------------------------
u32 Fir64::GetSize(int numPhases, u32 numTaps)
{
    return 4 * (numPhases * numTaps + 2);
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82B6D688
// Place an 8-aligned scratch buffer just past the 8-byte header, record its relative
// offset at +0x00, store the per-phase byte stride (4*numTaps) at +0x02, the tap count at
// +0x04 and the phase count at +0x06, then zero the (numPhases*numTaps) f32 buffer.
// (IDA renders the leading argument unused; r4=numPhases, r5=numTaps, r6=self.)
// -------------------------------------------------------------------------------------
Fir64 *Fir64::CreateInstance(System *, int numPhases, u32 numTaps, uintptr_t storage)
{
    Fir64 *self = reinterpret_cast<Fir64 *>(storage);
    char *base = reinterpret_cast<char *>(storage);

    // Scratch buffer: first 8-aligned address >= self + 15 (the asm `addi r,self,0xF;
    // clrrwi r,r,3`). uintptr_t keeps the X360 32-bit align-mask semantics on the host.
    char *buffer = reinterpret_cast<char *>(
        (reinterpret_cast<uintptr_t>(base) + 15u) & ~static_cast<uintptr_t>(7u));

    self->mInHistoryOffset = static_cast<u16>(buffer - base);   // sth r,0(self)
    XMemSet(buffer, 0, 4u * numPhases * numTaps);             // zero numPhases*numTaps f32
    self->mFilterOrder   = static_cast<u16>(numTaps);            // sth r,4(self)
    self->mChannels = static_cast<u8>(numPhases);           // stb r,6(self)
    self->mHistoryBytesPerChannel = static_cast<u16>(4 * numTaps);        // sth r,2(self)
    return self;
}

// -------------------------------------------------------------------------------------
// ClearBuffer @0x82B69808
// Re-zero the scratch buffer: numPhases * (4*numTaps) bytes starting at the recorded
// relative offset (asm: XMemSet(self + *self, 0, *(self+6) * self[1])).
// -------------------------------------------------------------------------------------
void Fir64::ClearBuffer()
{
    char *buffer = reinterpret_cast<char *>(this) + mInHistoryOffset;
    XMemSet(buffer, 0, static_cast<u32>(mChannels) * mHistoryBytesPerChannel);
}

// -------------------------------------------------------------------------------------
// HammingWindow @0x82B69758
// Window the design coefficients in place:
//   coeff[i] *= 0.54 - 0.46*cos(2*pi*i / numTaps)    for i in 0 .. numTaps/2
// The asm runs numTaps/2 + 1 iterations (the window is symmetric, so only the first half
// plus the centre tap are touched). Constants are the standard Hamming pair (flt_8214B1DC
// = 0.54, flt_8214B1D8 = 0.46) and 2*pi (flt_82001C94 = 6.2831855). The leading argument
// is forwarded unused; r4 = coeff pointer, r5 = numTaps.
// -------------------------------------------------------------------------------------
void Fir64::HammingWindow(f32 *coefficients, int filterOrder)
{
    for (int i = 0; i < filterOrder / 2 + 1; ++i)
    {
        const f32 cosine = static_cast<f32>(std::cos(static_cast<f32>(i) * 6.2831855f / static_cast<f32>(filterOrder)));
        *coefficients = (0.54f - cosine * 0.46f) * *coefficients;
        ++coefficients;
    }
}

// -------------------------------------------------------------------------------------
// MultiplyAccumulate @0x82B69828 -- the symmetric FIR convolution. The table holds taps
// 0..filterOrder/2; the second half reads it backwards. The three pointers are __restrict in the X360 audio PDB.
// ARTIST reads mFilterOrder behind the test of the sample count (0x82B69834), so the sum stands in this function
// and not in a helper that takes the order.
// -------------------------------------------------------------------------------------
void Fir64::MultiplyAccumulate(f32 *__restrict pDst, f32 *__restrict pSrc, f32 *__restrict pFilterCoefficients, u32 numSamples)
{
    for (int i = 0; i < static_cast<int>(numSamples); ++i)
    {
        f32 accumulator = 0.0f;
        for (int k = 0; k < 33; k += 3)
        {
            accumulator += pSrc[i - k] * pFilterCoefficients[k]
                         + pSrc[i - k - 1] * pFilterCoefficients[k + 1]
                         + pSrc[i - k - 2] * pFilterCoefficients[k + 2];
        }
        for (int k = 0; k < 32; k += 8)
        {
            accumulator += pSrc[i - 33 - k] * pFilterCoefficients[mFilterOrder - 33 - k]
                         + pSrc[i - 34 - k] * pFilterCoefficients[mFilterOrder - 34 - k]
                         + pSrc[i - 35 - k] * pFilterCoefficients[mFilterOrder - 35 - k]
                         + pSrc[i - 36 - k] * pFilterCoefficients[mFilterOrder - 36 - k]
                         + pSrc[i - 37 - k] * pFilterCoefficients[mFilterOrder - 37 - k]
                         + pSrc[i - 38 - k] * pFilterCoefficients[mFilterOrder - 38 - k]
                         + pSrc[i - 39 - k] * pFilterCoefficients[mFilterOrder - 39 - k]
                         + pSrc[i - 40 - k] * pFilterCoefficients[mFilterOrder - 40 - k];
        }
        pDst[i] = accumulator;
    }
}

// -------------------------------------------------------------------------------------
// Filter @0x82B6D6E0 -- the polyphase block driver.
//
// Stage the scratch rows into the dst channel node, copy the src node into the scratch
// tail, run MultiplyAccumulate for each phase in two passes (the leading numTaps phases,
// then the trailing 256-numTaps phases, copying the second pass's tail back), then
// ping-pong the ctx src/dst channel-buffer slots. (r3=self, r4=ctx, r5=coeffs; IDA hides
// the register args behind the _savegpr prologue.)
//
// Per-phase sample pointer into a channel node = node.base + 4*node.stride*phase (bytes,
// i.e. base + stride*phase in f32). The scratch row stride is 4*numTaps bytes
// (self->mHistoryBytesPerChannel == ROL(self->mFilterOrder,2)).
// -------------------------------------------------------------------------------------
void Fir64::Filter(Mixer *pMixer, f32 *filterCoefficients)
{
    SampleBuffer *pSrcSampleBuffer = pMixer->mpSrcBuffer;
    SampleBuffer *pDstSampleBuffer = pMixer->mpDstBuffer;

    // Put the history in front of the first mFilterOrder input samples, in the destination buffer.
    f32 *pInHistory = reinterpret_cast<f32 *>(reinterpret_cast<char *>(this) + mInHistoryOffset);
    f32 *pHistory = pInHistory;
    for (u32 channel = 0; channel < mChannels; ++channel)
    {
        f32 *pDst = pDstSampleBuffer->LockChannel(channel);
        XMemCpy(pDst, pHistory, mHistoryBytesPerChannel);
        pHistory += mFilterOrder;
        XMemCpy(pDst + mFilterOrder, pSrcSampleBuffer->LockChannel(channel), mHistoryBytesPerChannel);
    }

    // The first mFilterOrder samples read that history.
    for (u32 channel = 0; channel < mChannels; ++channel)
    {
        f32 *pDst = pDstSampleBuffer->LockChannel(channel);
        MultiplyAccumulate(pDst, pDst + mFilterOrder, filterCoefficients, mFilterOrder);
    }

    // The rest read the source buffer, whose tail becomes the next history.
    pHistory = pInHistory;
    for (u32 channel = 0; channel < mChannels; ++channel)
    {
        f32 *pSrc = pSrcSampleBuffer->LockChannel(channel);
        MultiplyAccumulate(pDstSampleBuffer->LockChannel(channel) + mFilterOrder, pSrc + mFilterOrder,
                           filterCoefficients, Mixer::KU_FRAME_SIZE - mFilterOrder);
        XMemCpy(pHistory, pSrc + (Mixer::KU_FRAME_SIZE - mFilterOrder), mHistoryBytesPerChannel);
        pHistory += mFilterOrder;
    }

    pMixer->SwapBuffers();
}

} // namespace core
} // namespace audio
} // namespace rw
