#ifndef SDKS_EATECH_SND_CMPEGBASE_H
#define SDKS_EATECH_SND_CMPEGBASE_H

#include "types.hpp"

// ============================================================================
// SDKs/EATech/include/snd/CMpegBase.h
//
// EATech "Snd" MPEG-audio decoder base. The shared MPEG-1/2/2.5 Layer I/II/III
// frame machinery that the concrete Snd EALayer3 decoder (Snd::CEALayer3)
// derives from: it routes every bitstream read through GetBits, decodes each
// frame header (GetHeader / ProcessHeader), and owns the poly-phase synthesis
// history block (OpenSynth allocates it; the destructor's Close tail frees it).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative
// for every offset, width and side-effect. No LegacySrc source and no DecFIGS
// DWARF exist for this TU/source path. This is a DISTINCT class from the
// rwaudio rw::audio::core::CMpegBase home (that one has mpBitPointer @ +0x20 and
// the header word @ +0x1C; this Snd class has the byte cursor @ +0x24 and the
// header word @ +0x4C -- a genuinely different layout, so it is not forked from
// or merged with the rwaudio home).
//
// LAYOUT NOTE (X360 byte offsets, from the asm). The compile target is x64 PC, so
// the vptr and the byte-stream / history pointers widen; the fixed offsets below
// describe the X360 image and are reached only by named member -- never by a
// hardcoded offset. Gaps the reconstructed methods never touch are preserved as
// opaque padding.
//   +0x00  vptr
//   +0x04  muSampleRate          (Hz; the divisor in the frame-size computation)
//   +0x08  muSampleRateCopy      (duplicate written alongside muSampleRate)
//   +0x0C  miDecodeSize          (PCM output bytes/frame: 768/2304/1152 * channels)
//   +0x10  miBitRate             (bitrate table value for this frame)
//   +0x14  miFrameSize           (encoded frame size in bytes, less 4)
//   +0x18  mucLayerValue         (4 - layer id: 1 => Layer I, 2 => II, 3 => III)
//   +0x24  mpBitPointer          (byte cursor for GetBits / GetHeader)
//   +0x28  mpStreamStart         (saved copy of the stream start pointer)
//   +0x2C  mpFrameStart          (saved copy of the current-frame data pointer)
//   +0x30  muBitBuffer           (left-justified bit accumulator)
//   +0x34  miBitsAvailable       (valid bits currently in muBitBuffer)
//   +0x38  mBandOffset[2]         (rotating poly-synth history offset, one per channel)
//   +0x3A  mucIsMpeg25           (MPEG 2.5 flag)
//   +0x3B  mucIsLsf              (low-sampling-frequency: MPEG 2 or 2.5)
//   +0x3C  sfreq                 (sample-rate table index; PDB name, indexes sfBandIndex)
//   +0x3E  mucVersionLowBit      (version-id low bit)
//   +0x3F  mucProtectionBit      (CRC-protection-absent bit)
//   +0x40  mucBitRateIndex       (raw 4-bit bitrate index)
//   +0x41  mucSampleRateIndex    (combined 0..8 sample-rate table index)
//   +0x42  mucPaddingBit         (frame padding flag)
//   +0x43  mucMode               (channel mode)
//   +0x44  mucModeExtension      (mode extension)
//   +0x45  mucCopyright          (copyright flag)
//   +0x46  mucOriginal           (original/home flag)
//   +0x47  mucIsOpen             (a stream is currently open)
//   +0x48  mucChannelCount       (1 mono / 2 stereo)
//   +0x4C  muHeaderWord          (pre-read header word, used when mpBitPointer null)
//   +0x50  mpPolySynthHistoryF   (poly-synth history block, or null)
// ============================================================================

namespace Snd
{

// The cosine constants of the 32-point DCT (the audio PDB's cos64_0..15, cos32_0..7, cos16_0..3, cos8_0..1 and cos4_0; one
// run of literals from 0x8214BF40). cos8_0, cos8_1 and cos4_0 serve the short IMDCT too.
static const f32 cos64_0 = 0.50060302f;
static const f32 cos64_1 = 0.505470932f;
static const f32 cos64_2 = 0.515447319f;
static const f32 cos64_3 = 0.531042576f;
static const f32 cos64_4 = 0.553103924f;
static const f32 cos64_5 = 0.582934976f;
static const f32 cos64_6 = 0.622504115f;
static const f32 cos64_7 = 0.674808323f;
static const f32 cos64_8 = 0.744536281f;
static const f32 cos64_9 = 0.839349627f;
static const f32 cos64_10 = 0.972568214f;
static const f32 cos64_11 = 1.16943991f;
static const f32 cos64_12 = 1.4841646f;
static const f32 cos64_13 = 2.05778098f;
static const f32 cos64_14 = 3.40760851f;
static const f32 cos64_15 = 10.1900082f;
static const f32 cos32_0 = 0.502419293f;
static const f32 cos32_1 = 0.522498608f;
static const f32 cos32_2 = 0.566944063f;
static const f32 cos32_3 = 0.646821797f;
static const f32 cos32_4 = 0.788154602f;
static const f32 cos32_5 = 1.06067765f;
static const f32 cos32_6 = 1.72244716f;
static const f32 cos32_7 = 5.10114861f;
static const f32 cos16_0 = 0.509795606f;
static const f32 cos16_1 = 0.601344883f;
static const f32 cos16_2 = 0.899976194f;
static const f32 cos16_3 = 2.56291556f;
static const f32 cos8_0 = 0.5411961f;
static const f32 cos8_1 = 1.306563f;
static const f32 cos4_0 = 0.70710677f;

// ----------------------------------------------------------------------------
// CMpegBase -- see the file header for the byte layout. Polymorphic base. The
// X360 vtable @0x82156438 has SIX slots (dumped from the image, wave O):
//   +0x00 scalar deleting dtor   +0x04 ProcessHeader   +0x08 Open
//   +0x0C Close                  +0x10 Seek            +0x14 OpenLayer
// The derived Snd::CEALayer3 (vtable @0x821565D8, dumped) overrides ONLY
// ProcessHeader and Open, inherits Close / Seek / OpenLayer from this class,
// and appends its own Decode slot. The declaration order below mirrors the
// X360 slot order so MSVC lays the vtable out the same way.
// ----------------------------------------------------------------------------
extern int MPEGuse_MMX; // ARTIST 0x83277C9C

class CMpegBase
{
public:
    CMpegBase()
    {
        mucIsOpen = 0;
        muHeaderWord = 0;
    }

    // @0x82B7E688 (X360 vtable +0x00) -- scalar deleting destructor: reinstall the
    // CMpegBase vtable (compiler-emitted), call Close() when a stream is open, and
    // (on the deleting variant) operator delete `this`. Modelled as the real virtual
    // destructor so MSVC emits exactly that vtable-store + conditional Close +
    // operator-delete.
    virtual ~CMpegBase();

    // @0x82B74A28 (X360 vtable +0x04) -- decode a 32-bit MPEG sync word into the
    // header fields and derive the sample rate, bitrate and frame size. Returns 0
    // on a valid header, -1 if the sync word or bitrate index is invalid.
    virtual s32 ProcessHeader(u32 hdr);

    // @0x82B7E6F0 (X360 vtable +0x08) -- open a byte stream: reset if already open,
    // read+process the first header, allocate the synth history and size the output.
    // Returns 0 on success, -1 on a null stream or a malformed first header.
    // VIRTUAL (measured): it occupies vtable slot +0x08 and the derived CEALayer3
    // overrides it with its own Open @0x82B76520.
    // PDB: (void*, int); the callers pass a second zero (ARTIST 0x82B8046C) that no body reads.
    virtual s32 Open(void* mybuf, s32 filesize);

    // @0x82B74CF0 (X360 vtable +0x0C) -- close the stream: when open, release
    // mpPolySynthHistory through the paired Snd free hook (dword_83277834), zero
    // muHeaderWord and clear mucIsOpen. Always returns 0. The body is NOT one of
    // this TU's 9 ledger functions (the address is absent from identity.json --
    // an identity gap; see scratchpad/waveO/SndCMpegBase.spec.md section 6), so it
    // is declared here from the dumped asm. RECONSTRUCTED (wave O) -- the body lives
    // in CMpegBase_wO_01.cpp. DO NOT write another definition.
    virtual s32 Close();

    // @0x82B749A0 (X360 vtable +0x10) -- reposition the bit reader onto `apPos`
    // (cursor + both saved copies) and clear the bit accumulator. Returns `this`.
    // VIRTUAL (measured): it occupies vtable slot +0x10 (not overridden by
    // CEALayer3, which inherits it).
    virtual CMpegBase* Seek(u8* apPos);

    // @0x82B74C98 (X360 vtable +0x14) -- size the per-frame PCM output buffer from
    // the layer id and channel count and prime the poly-synth phase counters.
    // Always returns 0.
    virtual s32 OpenLayer();

    // @0x82B74C18 -- read the next 32-bit frame header (big-endian from the byte
    // cursor, or the pre-stored muHeaderWord when the cursor is null) and process
    // it (virtual ProcessHeader). Returns 0 on a valid header, -1 otherwise.
    s32 GetHeader();

    // @0x82B73378 -- read `aiNumBits` bits MSB-first from the byte stream, refilling
    // the accumulator a byte at a time; returns the bits right-justified.
    // Defined in the class (PDB: libmpeg's header): ARTIST's callers keep nothing in volatile registers across it, which
    // the compiler does only for a callee it may not look into. No zero-count guard on the console: `srw` by 32 gives 0.
    u32 GetBits(s32 n)
    {
        while (miBitsAvailable < n)
        {
            muBitBuffer |= static_cast<u32>(*mpBitPointer) << (24 - miBitsAvailable);
            ++mpBitPointer;
            miBitsAvailable += 8;
        }

        const u32 bits = muBitBuffer;
        miBitsAvailable -= n;
        muBitBuffer = bits << n;
        return bits >> (32 - n);
    }

    // The stream position in bits, and the way back over n bits (PDB; inlined everywhere in ARTIST).
    u32 GetBitPos()
    {
        return (mpBitPointer - mpStreamStart) * 8 - miBitsAvailable;
    }

    void RewindBits(s32 n)
    {
        miBitsAvailable += n;
        mpBitPointer -= static_cast<u32>(miBitsAvailable) >> 3;
        miBitsAvailable &= 7;
        if (miBitsAvailable)
            muBitBuffer = static_cast<u32>(mpBitPointer[-1]) << (32 - miBitsAvailable);
    }

    // @0x82B749C0 -- allocate the poly-synth history (float[2][288] per channel) through the CODANew hook and zero it,
    // unless MPEGuse_MMX is set.
    void OpenSynth();

    // @0x82B771D8 -- one poly-phase synthesis stage of a channel: 32 sub-band samples in, 32 PCM samples out.
    void PolySynth(s32 channel, f32* pSamples, f32* pBand);

    static const u16 sSampleRateTable[10]; // ARTIST 0x8214B6A8

    // ---- fixed header (X360 offsets in the file-header comment) ----
    // vptr occupies +0x00 (compiler-owned).
    s32   muSampleRate;             // +0x04
    s32   muSampleRateCopy;         // +0x08
    s32   miDecodeSize;             // +0x0C
    s32   miBitRate;                // +0x10
    s32   miFrameSize;              // +0x14
    u8    mucLayerValue;            // +0x18
    u8    mPad19[11];               // +0x19 .. +0x23  (opaque)
    u8*   mpBitPointer;             // +0x24
    u8*   mpStreamStart;            // +0x28
    u8*   mpFrameStart;             // +0x2C
    u32   muBitBuffer;              // +0x30
    s32   miBitsAvailable;          // +0x34
    u8    mBandOffset[2];           // +0x38  PDB Snd::CMpegBase::mBandOffset
    u8    mucIsMpeg25;              // +0x3A
    u8    mucIsLsf;                 // +0x3B
    u8    sfreq;                    // +0x3C  PDB Snd::CMpegBase::sfreq
    u8    max_gr;                   // +0x3D  PDB Snd::CMpegBase::max_gr
    u8    mucVersionLowBit;         // +0x3E
    u8    mucProtectionBit;         // +0x3F
    u8    mucBitRateIndex;          // +0x40
    u8    mucSampleRateIndex;       // +0x41
    u8    mucPaddingBit;            // +0x42
    u8    mucMode;                  // +0x43
    u8    mucModeExtension;         // +0x44
    u8    mucCopyright;             // +0x45
    u8    mucOriginal;              // +0x46
    u8    mucIsOpen;                // +0x47
    u8    mucChannelCount;          // +0x48
    u8    mPad49[3];                // +0x49 .. +0x4B  (opaque)
    u32   muHeaderWord;             // +0x4C
    f32 (*mpPolySynthHistoryF)[2][288]; // +0x50  PDB Snd::CMpegBase::mpPolySynthHistoryF
};

} // namespace Snd

#endif // SDKS_EATECH_SND_CMPEGBASE_H
