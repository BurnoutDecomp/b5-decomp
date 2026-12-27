// =====================================================================================
// rw::audio::core::HELPER_CMpegBase bodies -- the EALayer3 codec family's MPEG-audio
// decoder base (distinct from the sibling rw::audio::core::CMpegBase; see the header).
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every offset, width and side-effect. No DecFIGS
// DWARF exists for this TU. See HELPER_CMpegBase.h for the byte-exact layout and PlugIn.h
// for the shared rwaudio System allocator.
//   Open                       @0x82B92168  (vtable slot 2)
//   Close                      @0x82B86430
//   Seek                       @0x82B860A8  (vtable slot 3)
//   GetBits                    @0x82B85FE0
//   GetHeader                  @0x82B86378
//   OpenSynth                  @0x82B860C8
//   OpenLayer                  @0x82B863F8  (vtable slot 4; absent from the ledger's
//                                9-function list for this TU -- discovered via the
//                                0x8215A898 vtable dump)
//   ProcessHeader              @0x82B86150  (vtable slot 1)
//   ~HELPER_CMpegBase          (vector deleting destructor @0x82B92100, vtable slot 0)
//   PolySynth                  @0x82B87080 -- NOT YET reconstructed here; declared in
//                                HELPER_CMpegBase.h. Its previously-blocking inputs are
//                                now fully dumped (the 544-float synthesis window
//                                0x82156740..0x82156FC0, the 31-float DCT32 cosine table
//                                0x82156FC0..0x8215703C, and the file-static DCT32
//                                helper sub_82B86488 with its 64-float scratch
//                                0x8327A328) -- see scratchpad/waveM/HelperMpegBase.spec.md
//                                for the full tables and derivation. It is the one
//                                remaining body of this TU.
//
// The `_savefpr_17` / `_restfpr_17` and the `twllei` / `twlgei` seen in the pseudocode of
// the sibling functions are the compiler's FP register save/restore helpers and its
// divide-by-zero / overflow trap instrumentation around `divw` -- not source-level calls --
// so they are dropped.
// =====================================================================================

#include "rw/audio/core/HELPER_CMpegBase.h"
#include "rw/audio/core/PlugIn.h" // rw::audio::core::System (Alloc / Free)

#include <cstring>
#include <xtl.h>   // XMemSet (the XDK block fill ARTIST calls from OpenSynth, 0x82B86130)

namespace rw
{
namespace audio
{
namespace core
{

namespace
{

// The MPEG bitrate table (word_82156658 @0x82156658 in the X360 rodata, dumped 2026-08-04;
// the standard ISO 11172-3 / 13818-3 table, mpg123's `tabsel_123`, read with `lhax` --
// signed s16). Carries no symbol in the X360 audio PDB (internal linkage there too), so it
// homes here as a file-static. Indexed [lsf][layerValue - 1][bitrateIndex]; index 0 is
// the unsupported "free format" slot and index 15 the reserved one, both 0.
static const s16 KI_BitRateTable[2][3][16] = {
    // MPEG-1 Layer I / II / III (kbps)
    {
        { 0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0 },
        { 0, 32, 48, 56,  64,  80,  96, 112, 128, 160, 192, 224, 256, 320, 384, 0 },
        { 0, 32, 40, 48,  56,  64,  80,  96, 112, 128, 160, 192, 224, 256, 320, 0 },
    },
    // MPEG-2 / 2.5 (LSF) Layer I / II / III
    {
        { 0, 32, 48, 56,  64,  80,  96, 112, 128, 144, 160, 176, 192, 224, 256, 0 },
        { 0,  8, 16, 24,  32,  40,  48,  56,  64,  80,  96, 112, 128, 144, 160, 0 },
        { 0,  8, 16, 24,  32,  40,  48,  56,  64,  80,  96, 112, 128, 144, 160, 0 },
    },
};

} // namespace

// HELPER_MPEGuse_MMX (dword_8327A300 @0x8327A300 in the X360 .data; the real name is in
// the X360 audio PDB: `?HELPER_MPEGuse_MMX@core@audio@rw@@3HA`). mpg123-heritage MMX-synth
// config flag; its ONLY xrefs in the whole image are three reads (OpenSynth here,
// HELPER_CEALayer3::DecodeMono / DecodeStereo) -- nothing ever writes it, so it stays 0
// on this platform.
s32 HELPER_MPEGuse_MMX = 0;

// The MPEG sample-rate table (word_82156718 @0x82156718 in the X360 rodata, dumped
// 2026-08-04; `lhzx` -- unsigned u16). A static class member in the X360 audio PDB
// (`?sSampleRateTable@HELPER_CMpegBase@core@audio@rw@@1QBGB`); indices 0..2 MPEG-1,
// 3..5 MPEG-2 (LSF), 6..8 MPEG-2.5. Also read by HELPER_CEALayer3::ProcessHeader.
const u16 HELPER_CMpegBase::sSampleRateTable[9] = {
    44100, 48000, 32000, 22050, 24000, 16000, 11025, 12000, 8000,
};

// -------------------------------------------------------------------------------------
// ~HELPER_CMpegBase (vector deleting destructor @0x82B92100)
// The compiler emits the vector deleting destructor thunk from this virtual destructor:
// on entry the vptr is reinstalled to the base vtable (off_8215A898), the body then calls
// Close() when the decoder is still open, and the thunk conditionally frees `this`.
// -------------------------------------------------------------------------------------
HELPER_CMpegBase::~HELPER_CMpegBase()
{
    if (mucIsOpen)
        Close();
}

// -------------------------------------------------------------------------------------
// Open @0x82B92168
// (Re-)open the decoder over the caller's encoded byte buffer. Any prior session is closed
// first; the cursor and its reset copy are armed and the open flag is set before the empty
// -buffer guard, matching the asm. On success the open hook runs and the bit reader is
// reset to the frame start.
// -------------------------------------------------------------------------------------
s32 HELPER_CMpegBase::Open(void *mybuf, s32)
{
    if (mucIsOpen)
        Close();

    mpBitPointer = static_cast<u8 *>(mybuf);
    mpDataStart = static_cast<u8 *>(mybuf);
    mucIsOpen = 1;

    if (!mybuf)
        return -1;
    if (GetHeader() != 0)
        return -1;
    if (OpenSynth() < 0)
        return -1;

    OpenLayer(); // vtable slot 4 (+0x10); result ignored, matching the asm

    mpFrameStart = mpBitPointer;
    muBitBuffer = 0;
    miBitsAvailable = 0;
    return 0;
}

// -------------------------------------------------------------------------------------
// Close @0x82B86430
// Tear down an open session: read the poly-synth history pointer, clear the pre-read header
// word and the open flag, then free the history block (when present) through the shared
// rwaudio System allocator. A no-op (returns 0) when already closed.
// -------------------------------------------------------------------------------------
s32 HELPER_CMpegBase::Close()
{
    if (mucIsOpen)
    {
        void *pHistory = mpPolySynthHistoryF;
        muHeaderWord = 0;
        mucIsOpen = 0;

        if (pHistory)
            System::GetInstance()->Free(pHistory, 0);
    }
    return 0;
}

// -------------------------------------------------------------------------------------
// Seek @0x82B860A8
// Re-point the bit reader at `pData` (cursor, data-start and frame-start all reset to it)
// and clear the accumulator and bit count.
// -------------------------------------------------------------------------------------
void HELPER_CMpegBase::Seek(u8 *pData)
{
    mpBitPointer = pData;
    mpDataStart = pData;
    mpFrameStart = pData;
    muBitBuffer = 0;
    miBitsAvailable = 0;
}

// -------------------------------------------------------------------------------------
// GetHeader @0x82B86378
// Fetch the next 32-bit frame header -- big-endian from the byte cursor when it is set,
// otherwise the pre-stored muHeaderWord -- and process it (virtual: dispatched through
// vtable+0x04). Returns 0 on a valid header, -1 on a malformed one.
// -------------------------------------------------------------------------------------
s32 HELPER_CMpegBase::GetHeader()
{
    u32 luHeader;
    if (mpBitPointer == 0)
        luHeader = muHeaderWord;
    else
    {
        luHeader = mpBitPointer[0];
        luHeader = (luHeader << 8) | mpBitPointer[1];
        luHeader = (luHeader << 8) | mpBitPointer[2];
        luHeader = (luHeader << 8) | mpBitPointer[3];
    }

    return ProcessHeader(luHeader) == -1 ? -1 : 0;
}

// -------------------------------------------------------------------------------------
// OpenSynth @0x82B860C8
// Allocate the poly-phase synthesis history (one f32[2][288] double-bank block -- 2304
// bytes -- per channel) through the shared rwaudio System allocator, store it at
// mpPolySynthHistoryF and zero it -- unless the MMX-synth flag is set, in which case
// nothing is allocated. Returns 0 on success, -1 when the allocation fails. (The pointer
// is stored unconditionally, before the null check, matching the asm.)
// -------------------------------------------------------------------------------------
s32 HELPER_CMpegBase::OpenSynth()
{
    if (!HELPER_MPEGuse_MMX)
    {
        void *pHistory = System::GetInstance()->Alloc(sizeof(f32[2][288]) * mucChannelCount, "PolySynthHistoryF", 16, 0);
        mpPolySynthHistoryF = static_cast<f32 (*)[2][288]>(pHistory);

        if (!pHistory)
            return -1;

        XMemSet(pHistory, 0, sizeof(f32[2][288]) * mucChannelCount);
    }
    return 0;
}

// -------------------------------------------------------------------------------------
// OpenLayer @0x82B863F8 (vtable slot 4)
// The per-layer open hook Open dispatches to. Record the frame's decoded sample count --
// 1152, halved to 576 for a low-sampling-frequency (MPEG-2/2.5) stream -- and reset both
// per-channel poly-synth band offsets to 1. Always returns 0. (The asm stores 1152
// unconditionally, then overwrites with 576 under the LSF flag.)
// -------------------------------------------------------------------------------------
s32 HELPER_CMpegBase::OpenLayer()
{
    muFrameSamples = 1152;
    if (mucIsLsf)
        muFrameSamples = 576;

    mucBandOffset[0] = 1;
    mucBandOffset[1] = 1;
    return 0;
}

// -------------------------------------------------------------------------------------
// ProcessHeader @0x82B86150
// Decode a 32-bit MPEG sync word into the header fields, then derive the sample rate,
// bitrate and frame size for the frame. Returns the samples-per-frame count (384 for
// Layer I, 1152 for Layer II / III MPEG-1, 576 for Layer III LSF), or -1 on an invalid
// header. (`mucLayerValue` holds 4 - the layer id, so 1 => Layer I .. 3 => Layer III.)
// -------------------------------------------------------------------------------------
s32 HELPER_CMpegBase::ProcessHeader(u32 uHeader)
{
    s32 iResult;

    // Eleven sync bits.
    if ((uHeader & 0xFFE00000u) != 0xFFE00000u)
        return -1;

    mucLayerValue = 4 - ((uHeader >> 17) & 3);
    mucVersionLowBit = (uHeader >> 19) & 1;
    mucProtectionBit = (uHeader >> 16) & 1;
    mucBitRateIndex = (uHeader >> 12) & 0xF;
    mucPaddingBit = (uHeader >> 9) & 1;
    mucMode = (uHeader >> 6) & 3;
    mucModeExtension = (uHeader >> 4) & 3;
    mucCopyright = (uHeader >> 3) & 1;
    mucOriginal = (uHeader >> 2) & 1;

    if (mucLayerValue == 4)
        return -1;
    if (mucBitRateIndex == 0xF)
        return -1;

    if (uHeader & 0x100000u)
    {
        mucIsLsf = mucVersionLowBit == 0;
        mucIsMpeg25 = 0;
    }
    else
    {
        mucIsLsf = 1;
        mucIsMpeg25 = 1;
    }

    if (mucIsMpeg25)
    {
        mucSampleRateIndex = ((uHeader >> 10) & 3) + 6;
    }
    else
    {
        mucSampleRateIndex = ((uHeader >> 10) & 3) + mucIsLsf * 3;
        mucSampleRateIndex2 = ((uHeader >> 10) & 3) + (mucIsLsf ? 0 : 3);
    }

    mucChannelCount = mucMode == 3 ? 1 : 2;
    muSampleRate = muSampleRateCopy = sSampleRateTable[mucSampleRateIndex];

    if (mucBitRateIndex == 0)
        return -1;

    miBitRate = KI_BitRateTable[mucIsLsf][mucLayerValue - 1][mucBitRateIndex];
    if (mucLayerValue == 1)
    {
        miFrameSize = (miBitRate * 12000 / static_cast<s32>(muSampleRate) + mucPaddingBit) * 4;
        iResult = 384;
    }
    else
    {
        miFrameSize = miBitRate * 144000 / static_cast<s32>(muSampleRate);
        iResult = 1152;
        if (mucLayerValue == 3 && mucIsLsf)
        {
            miFrameSize >>= 1;
            iResult = 576;
        }
        if (mucPaddingBit)
            miFrameSize++;
    }

    miFrameSize -= 4;
    return iResult;
}

} // namespace core
} // namespace audio
} // namespace rw

// FOLDED FROM HELPER_MpegBase_wM_01.cpp
// =====================================================================================
// rw::audio::core::HELPER_CMpegBase -- part-file 01: the TU's one remaining ledger body,
//
//   rw::audio::core::HELPER_CMpegBase::PolySynth  @0x82B87080  (poly-phase synthesis)
//   HELPER_dct64                                         @sub_82B86488 (its 32-point DCT helper)
//
// It lands in this part-file rather than in the committed HELPER_CMpegBase.cpp because
// that file is owned by another worker this wave. Everything the two bodies need beyond
// the class itself (the two const tables, the .data scratch and HELPER_dct64) therefore lives in
// THIS translation unit's anonymous namespace -- internal linkage, so there is no ODR
// interaction with the sibling CMpegBase part-file, which defines its own copies of the
// same-shaped tables and its own HELPER_dct64 for sub_82B8E258.
//
// NAMING NOTE: the wave brief named this part-file MpegBase_wM_01.cpp, but that exact path
// was already taken by the sibling TU's worker (it holds rw::audio::core::CMpegBase::
// PolySynth @0x82B8EE50). Overwriting it would have destroyed that body, so this file
// carries the HELPER_ prefix of its own class instead. Nothing else about the assignment
// changed; see the report for the conductor.
//
// PROVENANCE. No DecFIGS DWARF covers this TU, so the X360 PowerPC asm of BURNOUT_X360_ARTIST.XEX
// is the only authority. MEASURED here means "re-derived for this file", not "quoted from the
// spec":
//   * .ida-exports/BURNOUT_X360_ARTIST.XEX/0x82B87080.json and 0x82B86488.json -- the raw
//     assembly of both functions, walked instruction by instruction.
//   * scratchpad/waveM/HelperMpegBase.spec.md sections 4.1-4.4 -- the recovered contract
//     and the rodata dumps. Every literal in the two tables below was re-checked against
//     the raw big-endian dwords in scratchpad/waveM/probe_mpeg/probe.txt: all 544 window
//     entries and all 31 cosine entries round-trip to the identical IEEE-754 f32 bits.
//   * HELPER_dct64's shape was verified, not assumed: sub_82B86488 is branch-free (766
//     instructions; only fadds/fsubs/fmuls/fmr/lfs/stfs plus the __savefpr_14 /
//     __restfpr helper calls), so it was executed numerically over 94 inputs -- 60 random,
//     all-zero, all-one and the 32 unit impulses -- and compared against the C++ below.
//     All 33 stores matched BIT-EXACTLY on every input (relative deviation 0.0), which is
//     what licenses the recursive form: it is a re-encoding of the measured dataflow, NOT
//     an mpg123 dct64 recalled from memory.
//
// HOST-vs-CONSOLE (gotcha 1). No console pointer, offset or object size is reproduced
// here. Every class member is reached BY NAME, and the history block is indexed through
// the header's typed `f32 (*)[2][288]`, so the console's 0x900 / 0x480 / 0x120 / 0x40 /
// 0x80 byte strides fall out of the type on both platforms instead of being written down.
// The only numeric constants below (16, 32, 288, 31, 64, 544) are FLOAT COUNTS, and f32 is
// 4 bytes on the X360 and on x64 alike, so they carry over unchanged.
//
// NaN POLARITY (gotcha 4): not applicable. There is no fcmpu, and no branch of any kind,
// in either function -- PolySynth's only branches are its two `addic.`/`bne` counted
// loops. Both bodies are straight-line float arithmetic.
// =====================================================================================

#include "rw/audio/core/HELPER_CMpegBase.h"

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
// -------------------------------------------------------------------------------------
// The poly-phase synthesis window -- unk_82156740 .. 0x82156FBC in the X360 rodata, 544
// f32. This TU's private copy; the sibling CMpegBase TU has a byte-identical one at
// 0x82159D70 (the linker kept both, so each was a `static const` in its own source file).
//
// The count is BOUNDED, not guessed: the preceding rodata head is the "PolySynthHistoryF"
// allocation-tag string @0x8215672C, the following head is the cosine table @0x82156FC0,
// and the maximum byte the consumers can reach is 0x82156FB4 -- the windowing code's
// widest span is index (16 - iCol) + 526 with iCol >= 1, i.e. 541 < 544.
//
// The content is ISO 11172-3 Table B.3 scaled by 32768, laid out as 17 rows of 32 in which
// EACH 16-float half-row is stored TWICE (measured: every row satisfies w[32r+k] ==
// w[32r+16+k]). That duplication is what lets the [16 - iCol] base index every rotation
// phase without wrapping.
// -------------------------------------------------------------------------------------
static const f32 HELPER_decwin[544] = {
    0.0f, 14.5f, -106.5f, 229.5f, -1018.5f, 2576.5f, -3287.0f, 18744.5f,  // [0..15]
    -37519.0f, -18744.5f, -3287.0f, -2576.5f, -1018.5f, -229.5f, -106.5f, -14.5f,
    0.0f, 14.5f, -106.5f, 229.5f, -1018.5f, 2576.5f, -3287.0f, 18744.5f,  // [16..31]
    -37519.0f, -18744.5f, -3287.0f, -2576.5f, -1018.5f, -229.5f, -106.5f, -14.5f,
    0.5f, 15.5f, -109.0f, 259.5f, -1000.0f, 2758.5f, -2979.5f, 19668.0f,  // [32..47]
    -37496.0f, -17820.0f, -3567.0f, -2394.0f, -1031.5f, -200.5f, -104.0f, -13.0f,
    0.5f, 15.5f, -109.0f, 259.5f, -1000.0f, 2758.5f, -2979.5f, 19668.0f,  // [48..63]
    -37496.0f, -17820.0f, -3567.0f, -2394.0f, -1031.5f, -200.5f, -104.0f, -13.0f,
    0.5f, 17.5f, -111.0f, 290.5f, -976.0f, 2939.5f, -2644.0f, 20588.0f,  // [64..79]
    -37428.0f, -16895.5f, -3820.0f, -2212.5f, -1040.0f, -173.5f, -101.0f, -12.0f,
    0.5f, 17.5f, -111.0f, 290.5f, -976.0f, 2939.5f, -2644.0f, 20588.0f,  // [80..95]
    -37428.0f, -16895.5f, -3820.0f, -2212.5f, -1040.0f, -173.5f, -101.0f, -12.0f,
    0.5f, 19.0f, -112.5f, 322.5f, -946.5f, 3118.5f, -2280.5f, 21503.0f,  // [96..111]
    -37315.0f, -15973.5f, -4046.0f, -2031.5f, -1043.5f, -147.0f, -98.0f, -10.5f,
    0.5f, 19.0f, -112.5f, 322.5f, -946.5f, 3118.5f, -2280.5f, 21503.0f,  // [112..127]
    -37315.0f, -15973.5f, -4046.0f, -2031.5f, -1043.5f, -147.0f, -98.0f, -10.5f,
    0.5f, 20.5f, -113.5f, 355.5f, -911.0f, 3294.5f, -1888.0f, 22410.5f,  // [128..143]
    -37156.5f, -15056.0f, -4246.0f, -1852.5f, -1042.5f, -122.0f, -95.0f, -9.5f,
    0.5f, 20.5f, -113.5f, 355.5f, -911.0f, 3294.5f, -1888.0f, 22410.5f,  // [144..159]
    -37156.5f, -15056.0f, -4246.0f, -1852.5f, -1042.5f, -122.0f, -95.0f, -9.5f,
    0.5f, 22.5f, -114.0f, 389.5f, -869.5f, 3467.5f, -1467.5f, 23308.5f,  // [160..175]
    -36954.0f, -14144.5f, -4420.0f, -1675.5f, -1037.5f, -98.5f, -91.5f, -8.5f,
    0.5f, 22.5f, -114.0f, 389.5f, -869.5f, 3467.5f, -1467.5f, 23308.5f,  // [176..191]
    -36954.0f, -14144.5f, -4420.0f, -1675.5f, -1037.5f, -98.5f, -91.5f, -8.5f,
    0.5f, 24.5f, -114.0f, 424.0f, -822.0f, 3635.5f, -1018.5f, 24195.0f,  // [192..207]
    -36707.5f, -13241.0f, -4569.5f, -1502.0f, -1028.5f, -76.5f, -88.0f, -8.0f,
    0.5f, 24.5f, -114.0f, 424.0f, -822.0f, 3635.5f, -1018.5f, 24195.0f,  // [208..223]
    -36707.5f, -13241.0f, -4569.5f, -1502.0f, -1028.5f, -76.5f, -88.0f, -8.0f,
    1.0f, 26.5f, -113.5f, 459.5f, -767.5f, 3798.5f, -541.0f, 25068.5f,  // [224..239]
    -36417.5f, -12347.0f, -4694.5f, -1331.5f, -1016.0f, -55.5f, -84.5f, -7.0f,
    1.0f, 26.5f, -113.5f, 459.5f, -767.5f, 3798.5f, -541.0f, 25068.5f,  // [240..255]
    -36417.5f, -12347.0f, -4694.5f, -1331.5f, -1016.0f, -55.5f, -84.5f, -7.0f,
    1.0f, 29.0f, -112.0f, 495.5f, -707.0f, 3955.0f, -35.0f, 25926.5f,  // [256..271]
    -36084.5f, -11464.5f, -4796.0f, -1165.0f, -1000.5f, -36.0f, -80.5f, -6.5f,
    1.0f, 29.0f, -112.0f, 495.5f, -707.0f, 3955.0f, -35.0f, 25926.5f,  // [272..287]
    -36084.5f, -11464.5f, -4796.0f, -1165.0f, -1000.5f, -36.0f, -80.5f, -6.5f,
    1.0f, 31.5f, -110.5f, 532.0f, -640.0f, 4104.5f, 499.0f, 26767.0f,  // [288..303]
    -35710.0f, -10594.5f, -4875.0f, -1003.0f, -981.0f, -18.0f, -77.0f, -5.5f,
    1.0f, 31.5f, -110.5f, 532.0f, -640.0f, 4104.5f, 499.0f, 26767.0f,  // [304..319]
    -35710.0f, -10594.5f, -4875.0f, -1003.0f, -981.0f, -18.0f, -77.0f, -5.5f,
    1.0f, 34.0f, -107.5f, 568.5f, -565.5f, 4245.5f, 1061.0f, 27589.0f,  // [320..335]
    -35295.0f, -9739.0f, -4931.5f, -846.0f, -959.5f, -1.0f, -73.5f, -5.0f,
    1.0f, 34.0f, -107.5f, 568.5f, -565.5f, 4245.5f, 1061.0f, 27589.0f,  // [336..351]
    -35295.0f, -9739.0f, -4931.5f, -846.0f, -959.5f, -1.0f, -73.5f, -5.0f,
    1.5f, 36.5f, -104.0f, 605.0f, -485.0f, 4377.5f, 1650.0f, 28389.0f,  // [352..367]
    -34839.5f, -8899.5f, -4967.5f, -694.0f, -935.0f, 14.5f, -69.5f, -4.5f,
    1.5f, 36.5f, -104.0f, 605.0f, -485.0f, 4377.5f, 1650.0f, 28389.0f,  // [368..383]
    -34839.5f, -8899.5f, -4967.5f, -694.0f, -935.0f, 14.5f, -69.5f, -4.5f,
    1.5f, 39.5f, -100.0f, 641.5f, -397.0f, 4499.0f, 2266.5f, 29166.5f,  // [384..399]
    -34346.0f, -8077.5f, -4983.0f, -547.5f, -908.5f, 28.5f, -66.0f, -4.0f,
    1.5f, 39.5f, -100.0f, 641.5f, -397.0f, 4499.0f, 2266.5f, 29166.5f,  // [400..415]
    -34346.0f, -8077.5f, -4983.0f, -547.5f, -908.5f, 28.5f, -66.0f, -4.0f,
    2.0f, 42.5f, -94.5f, 678.0f, -302.5f, 4609.5f, 2909.0f, 29919.0f,  // [416..431]
    -33814.5f, -7274.0f, -4979.5f, -407.0f, -879.5f, 41.5f, -62.5f, -3.5f,
    2.0f, 42.5f, -94.5f, 678.0f, -302.5f, 4609.5f, 2909.0f, 29919.0f,  // [432..447]
    -33814.5f, -7274.0f, -4979.5f, -407.0f, -879.5f, 41.5f, -62.5f, -3.5f,
    2.0f, 45.5f, -88.5f, 714.0f, -201.0f, 4708.0f, 3577.0f, 30644.5f,  // [448..463]
    -33247.0f, -6490.0f, -4958.0f, -272.5f, -849.0f, 53.0f, -58.5f, -3.5f,
    2.0f, 45.5f, -88.5f, 714.0f, -201.0f, 4708.0f, 3577.0f, 30644.5f,  // [464..479]
    -33247.0f, -6490.0f, -4958.0f, -272.5f, -849.0f, 53.0f, -58.5f, -3.5f,
    2.5f, 48.5f, -81.5f, 749.0f, -92.5f, 4792.5f, 4270.0f, 31342.0f,  // [480..495]
    -32645.0f, -5727.5f, -4919.0f, -144.0f, -817.0f, 63.5f, -55.5f, -3.0f,
    2.5f, 48.5f, -81.5f, 749.0f, -92.5f, 4792.5f, 4270.0f, 31342.0f,  // [496..511]
    -32645.0f, -5727.5f, -4919.0f, -144.0f, -817.0f, 63.5f, -55.5f, -3.0f,
    2.5f, 52.0f, -73.0f, 783.5f, 22.5f, 4863.5f, 4987.5f, 32009.5f,  // [512..527]
    -32009.5f, -4987.5f, -4863.5f, -22.5f, -783.5f, 73.0f, -52.0f, -2.5f,
    2.5f, 52.0f, -73.0f, 783.5f, 22.5f, 4863.5f, 4987.5f, 32009.5f,  // [528..543]
    -32009.5f, -4987.5f, -4863.5f, -22.5f, -783.5f, 73.0f, -52.0f, -2.5f,
};

// The cosine constants of the 32-point DCT, ARTIST 0x82156FC0..0x82157038 (PDB names). cos8_0, cos8_1 and cos4_0 serve the short IMDCT too.
static const f32 HELPER_cos64_0 = 0.50060302f; // 0x82156FC0
static const f32 HELPER_cos64_1 = 0.505470932f; // 0x82156FC4
static const f32 HELPER_cos64_2 = 0.515447319f; // 0x82156FC8
static const f32 HELPER_cos64_3 = 0.531042576f; // 0x82156FCC
static const f32 HELPER_cos64_4 = 0.553103924f; // 0x82156FD0
static const f32 HELPER_cos64_5 = 0.582934976f; // 0x82156FD4
static const f32 HELPER_cos64_6 = 0.622504115f; // 0x82156FD8
static const f32 HELPER_cos64_7 = 0.674808323f; // 0x82156FDC
static const f32 HELPER_cos64_8 = 0.744536281f; // 0x82156FE0
static const f32 HELPER_cos64_9 = 0.839349627f; // 0x82156FE4
static const f32 HELPER_cos64_10 = 0.972568214f; // 0x82156FE8
static const f32 HELPER_cos64_11 = 1.16943991f; // 0x82156FEC
static const f32 HELPER_cos64_12 = 1.4841646f; // 0x82156FF0
static const f32 HELPER_cos64_13 = 2.05778098f; // 0x82156FF4
static const f32 HELPER_cos64_14 = 3.40760851f; // 0x82156FF8
static const f32 HELPER_cos64_15 = 10.1900082f; // 0x82156FFC
static const f32 HELPER_cos32_0 = 0.502419293f; // 0x82157000
static const f32 HELPER_cos32_1 = 0.522498608f; // 0x82157004
static const f32 HELPER_cos32_2 = 0.566944063f; // 0x82157008
static const f32 HELPER_cos32_3 = 0.646821797f; // 0x8215700C
static const f32 HELPER_cos32_4 = 0.788154602f; // 0x82157010
static const f32 HELPER_cos32_5 = 1.06067765f; // 0x82157014
static const f32 HELPER_cos32_6 = 1.72244716f; // 0x82157018
static const f32 HELPER_cos32_7 = 5.10114861f; // 0x8215701C
static const f32 HELPER_cos16_0 = 0.509795606f; // 0x82157020
static const f32 HELPER_cos16_1 = 0.601344883f; // 0x82157024
static const f32 HELPER_cos16_2 = 0.899976194f; // 0x82157028
static const f32 HELPER_cos16_3 = 2.56291556f; // 0x8215702C
static const f32 HELPER_cos8_0 = 0.5411961f; // 0x82157030
static const f32 HELPER_cos8_1 = 1.306563f; // 0x82157034
static const f32 HELPER_cos4_0 = 0.70710677f; // 0x82157038
} // namespace

// ARTIST 0x82B86488 (the X360 audio PDB's HELPER_dct64): the 32-point DCT of the sub-band samples, five butterfly stages between the two
// halves of a static scratch buffer (float bufs[2][32] in the PDB, 0x8327A328), then the outputs of the two columns, 16 floats apart.
// The PDB's line table keeps the five stages between this function's own first and last line, so there is no helper.
void HELPER_dct64(f32* out0, f32* out1, f32* samples)
{
    static f32 bufs[2][0x20];

    bufs[0][0x00] = samples[0x00] + samples[0x1F];
    bufs[0][0x1F] = (samples[0x00] - samples[0x1F]) * HELPER_cos64_0;
    bufs[0][0x01] = samples[0x01] + samples[0x1E];
    bufs[0][0x1E] = (samples[0x01] - samples[0x1E]) * HELPER_cos64_1;
    bufs[0][0x02] = samples[0x02] + samples[0x1D];
    bufs[0][0x1D] = (samples[0x02] - samples[0x1D]) * HELPER_cos64_2;
    bufs[0][0x03] = samples[0x03] + samples[0x1C];
    bufs[0][0x1C] = (samples[0x03] - samples[0x1C]) * HELPER_cos64_3;
    bufs[0][0x04] = samples[0x04] + samples[0x1B];
    bufs[0][0x1B] = (samples[0x04] - samples[0x1B]) * HELPER_cos64_4;
    bufs[0][0x05] = samples[0x05] + samples[0x1A];
    bufs[0][0x1A] = (samples[0x05] - samples[0x1A]) * HELPER_cos64_5;
    bufs[0][0x06] = samples[0x06] + samples[0x19];
    bufs[0][0x19] = (samples[0x06] - samples[0x19]) * HELPER_cos64_6;
    bufs[0][0x07] = samples[0x07] + samples[0x18];
    bufs[0][0x18] = (samples[0x07] - samples[0x18]) * HELPER_cos64_7;
    bufs[0][0x08] = samples[0x08] + samples[0x17];
    bufs[0][0x17] = (samples[0x08] - samples[0x17]) * HELPER_cos64_8;
    bufs[0][0x09] = samples[0x09] + samples[0x16];
    bufs[0][0x16] = (samples[0x09] - samples[0x16]) * HELPER_cos64_9;
    bufs[0][0x0A] = samples[0x0A] + samples[0x15];
    bufs[0][0x15] = (samples[0x0A] - samples[0x15]) * HELPER_cos64_10;
    bufs[0][0x0B] = samples[0x0B] + samples[0x14];
    bufs[0][0x14] = (samples[0x0B] - samples[0x14]) * HELPER_cos64_11;
    bufs[0][0x0C] = samples[0x0C] + samples[0x13];
    bufs[0][0x13] = (samples[0x0C] - samples[0x13]) * HELPER_cos64_12;
    bufs[0][0x0D] = samples[0x0D] + samples[0x12];
    bufs[0][0x12] = (samples[0x0D] - samples[0x12]) * HELPER_cos64_13;
    bufs[0][0x0E] = samples[0x0E] + samples[0x11];
    bufs[0][0x11] = (samples[0x0E] - samples[0x11]) * HELPER_cos64_14;
    bufs[0][0x0F] = samples[0x0F] + samples[0x10];
    bufs[0][0x10] = (samples[0x0F] - samples[0x10]) * HELPER_cos64_15;

    bufs[1][0x00] = bufs[0][0x00] + bufs[0][0x0F];
    bufs[1][0x0F] = (bufs[0][0x00] - bufs[0][0x0F]) * HELPER_cos32_0;
    bufs[1][0x01] = bufs[0][0x01] + bufs[0][0x0E];
    bufs[1][0x0E] = (bufs[0][0x01] - bufs[0][0x0E]) * HELPER_cos32_1;
    bufs[1][0x02] = bufs[0][0x02] + bufs[0][0x0D];
    bufs[1][0x0D] = (bufs[0][0x02] - bufs[0][0x0D]) * HELPER_cos32_2;
    bufs[1][0x03] = bufs[0][0x03] + bufs[0][0x0C];
    bufs[1][0x0C] = (bufs[0][0x03] - bufs[0][0x0C]) * HELPER_cos32_3;
    bufs[1][0x04] = bufs[0][0x04] + bufs[0][0x0B];
    bufs[1][0x0B] = (bufs[0][0x04] - bufs[0][0x0B]) * HELPER_cos32_4;
    bufs[1][0x05] = bufs[0][0x05] + bufs[0][0x0A];
    bufs[1][0x0A] = (bufs[0][0x05] - bufs[0][0x0A]) * HELPER_cos32_5;
    bufs[1][0x06] = bufs[0][0x06] + bufs[0][0x09];
    bufs[1][0x09] = (bufs[0][0x06] - bufs[0][0x09]) * HELPER_cos32_6;
    bufs[1][0x07] = bufs[0][0x07] + bufs[0][0x08];
    bufs[1][0x08] = (bufs[0][0x07] - bufs[0][0x08]) * HELPER_cos32_7;
    bufs[1][0x10] = bufs[0][0x10] + bufs[0][0x1F];
    bufs[1][0x1F] = (bufs[0][0x1F] - bufs[0][0x10]) * HELPER_cos32_0;
    bufs[1][0x11] = bufs[0][0x11] + bufs[0][0x1E];
    bufs[1][0x1E] = (bufs[0][0x1E] - bufs[0][0x11]) * HELPER_cos32_1;
    bufs[1][0x12] = bufs[0][0x12] + bufs[0][0x1D];
    bufs[1][0x1D] = (bufs[0][0x1D] - bufs[0][0x12]) * HELPER_cos32_2;
    bufs[1][0x13] = bufs[0][0x13] + bufs[0][0x1C];
    bufs[1][0x1C] = (bufs[0][0x1C] - bufs[0][0x13]) * HELPER_cos32_3;
    bufs[1][0x14] = bufs[0][0x14] + bufs[0][0x1B];
    bufs[1][0x1B] = (bufs[0][0x1B] - bufs[0][0x14]) * HELPER_cos32_4;
    bufs[1][0x15] = bufs[0][0x15] + bufs[0][0x1A];
    bufs[1][0x1A] = (bufs[0][0x1A] - bufs[0][0x15]) * HELPER_cos32_5;
    bufs[1][0x16] = bufs[0][0x16] + bufs[0][0x19];
    bufs[1][0x19] = (bufs[0][0x19] - bufs[0][0x16]) * HELPER_cos32_6;
    bufs[1][0x17] = bufs[0][0x17] + bufs[0][0x18];
    bufs[1][0x18] = (bufs[0][0x18] - bufs[0][0x17]) * HELPER_cos32_7;

    bufs[0][0x00] = bufs[1][0x00] + bufs[1][0x07];
    bufs[0][0x07] = (bufs[1][0x00] - bufs[1][0x07]) * HELPER_cos16_0;
    bufs[0][0x01] = bufs[1][0x01] + bufs[1][0x06];
    bufs[0][0x06] = (bufs[1][0x01] - bufs[1][0x06]) * HELPER_cos16_1;
    bufs[0][0x02] = bufs[1][0x02] + bufs[1][0x05];
    bufs[0][0x05] = (bufs[1][0x02] - bufs[1][0x05]) * HELPER_cos16_2;
    bufs[0][0x03] = bufs[1][0x03] + bufs[1][0x04];
    bufs[0][0x04] = (bufs[1][0x03] - bufs[1][0x04]) * HELPER_cos16_3;
    bufs[0][0x08] = bufs[1][0x08] + bufs[1][0x0F];
    bufs[0][0x0F] = (bufs[1][0x0F] - bufs[1][0x08]) * HELPER_cos16_0;
    bufs[0][0x09] = bufs[1][0x09] + bufs[1][0x0E];
    bufs[0][0x0E] = (bufs[1][0x0E] - bufs[1][0x09]) * HELPER_cos16_1;
    bufs[0][0x0A] = bufs[1][0x0A] + bufs[1][0x0D];
    bufs[0][0x0D] = (bufs[1][0x0D] - bufs[1][0x0A]) * HELPER_cos16_2;
    bufs[0][0x0B] = bufs[1][0x0B] + bufs[1][0x0C];
    bufs[0][0x0C] = (bufs[1][0x0C] - bufs[1][0x0B]) * HELPER_cos16_3;
    bufs[0][0x10] = bufs[1][0x10] + bufs[1][0x17];
    bufs[0][0x17] = (bufs[1][0x10] - bufs[1][0x17]) * HELPER_cos16_0;
    bufs[0][0x11] = bufs[1][0x11] + bufs[1][0x16];
    bufs[0][0x16] = (bufs[1][0x11] - bufs[1][0x16]) * HELPER_cos16_1;
    bufs[0][0x12] = bufs[1][0x12] + bufs[1][0x15];
    bufs[0][0x15] = (bufs[1][0x12] - bufs[1][0x15]) * HELPER_cos16_2;
    bufs[0][0x13] = bufs[1][0x13] + bufs[1][0x14];
    bufs[0][0x14] = (bufs[1][0x13] - bufs[1][0x14]) * HELPER_cos16_3;
    bufs[0][0x18] = bufs[1][0x18] + bufs[1][0x1F];
    bufs[0][0x1F] = (bufs[1][0x1F] - bufs[1][0x18]) * HELPER_cos16_0;
    bufs[0][0x19] = bufs[1][0x19] + bufs[1][0x1E];
    bufs[0][0x1E] = (bufs[1][0x1E] - bufs[1][0x19]) * HELPER_cos16_1;
    bufs[0][0x1A] = bufs[1][0x1A] + bufs[1][0x1D];
    bufs[0][0x1D] = (bufs[1][0x1D] - bufs[1][0x1A]) * HELPER_cos16_2;
    bufs[0][0x1B] = bufs[1][0x1B] + bufs[1][0x1C];
    bufs[0][0x1C] = (bufs[1][0x1C] - bufs[1][0x1B]) * HELPER_cos16_3;

    bufs[1][0x00] = bufs[0][0x00] + bufs[0][0x03];
    bufs[1][0x03] = (bufs[0][0x00] - bufs[0][0x03]) * HELPER_cos8_0;
    bufs[1][0x01] = bufs[0][0x01] + bufs[0][0x02];
    bufs[1][0x02] = (bufs[0][0x01] - bufs[0][0x02]) * HELPER_cos8_1;
    bufs[1][0x04] = bufs[0][0x04] + bufs[0][0x07];
    bufs[1][0x07] = (bufs[0][0x07] - bufs[0][0x04]) * HELPER_cos8_0;
    bufs[1][0x05] = bufs[0][0x05] + bufs[0][0x06];
    bufs[1][0x06] = (bufs[0][0x06] - bufs[0][0x05]) * HELPER_cos8_1;
    bufs[1][0x08] = bufs[0][0x08] + bufs[0][0x0B];
    bufs[1][0x0B] = (bufs[0][0x08] - bufs[0][0x0B]) * HELPER_cos8_0;
    bufs[1][0x09] = bufs[0][0x09] + bufs[0][0x0A];
    bufs[1][0x0A] = (bufs[0][0x09] - bufs[0][0x0A]) * HELPER_cos8_1;
    bufs[1][0x0C] = bufs[0][0x0C] + bufs[0][0x0F];
    bufs[1][0x0F] = (bufs[0][0x0F] - bufs[0][0x0C]) * HELPER_cos8_0;
    bufs[1][0x0D] = bufs[0][0x0D] + bufs[0][0x0E];
    bufs[1][0x0E] = (bufs[0][0x0E] - bufs[0][0x0D]) * HELPER_cos8_1;
    bufs[1][0x10] = bufs[0][0x10] + bufs[0][0x13];
    bufs[1][0x13] = (bufs[0][0x10] - bufs[0][0x13]) * HELPER_cos8_0;
    bufs[1][0x11] = bufs[0][0x11] + bufs[0][0x12];
    bufs[1][0x12] = (bufs[0][0x11] - bufs[0][0x12]) * HELPER_cos8_1;
    bufs[1][0x14] = bufs[0][0x14] + bufs[0][0x17];
    bufs[1][0x17] = (bufs[0][0x17] - bufs[0][0x14]) * HELPER_cos8_0;
    bufs[1][0x15] = bufs[0][0x15] + bufs[0][0x16];
    bufs[1][0x16] = (bufs[0][0x16] - bufs[0][0x15]) * HELPER_cos8_1;
    bufs[1][0x18] = bufs[0][0x18] + bufs[0][0x1B];
    bufs[1][0x1B] = (bufs[0][0x18] - bufs[0][0x1B]) * HELPER_cos8_0;
    bufs[1][0x19] = bufs[0][0x19] + bufs[0][0x1A];
    bufs[1][0x1A] = (bufs[0][0x19] - bufs[0][0x1A]) * HELPER_cos8_1;
    bufs[1][0x1C] = bufs[0][0x1C] + bufs[0][0x1F];
    bufs[1][0x1F] = (bufs[0][0x1F] - bufs[0][0x1C]) * HELPER_cos8_0;
    bufs[1][0x1D] = bufs[0][0x1D] + bufs[0][0x1E];
    bufs[1][0x1E] = (bufs[0][0x1E] - bufs[0][0x1D]) * HELPER_cos8_1;

    bufs[0][0x00] = bufs[1][0x00] + bufs[1][0x01];
    bufs[0][0x01] = (bufs[1][0x00] - bufs[1][0x01]) * HELPER_cos4_0;
    bufs[0][0x02] = bufs[1][0x02] + bufs[1][0x03];
    bufs[0][0x03] = (bufs[1][0x03] - bufs[1][0x02]) * HELPER_cos4_0;
    bufs[0][0x02] += bufs[0][0x03];
    bufs[0][0x04] = bufs[1][0x04] + bufs[1][0x05];
    bufs[0][0x05] = (bufs[1][0x04] - bufs[1][0x05]) * HELPER_cos4_0;
    bufs[0][0x06] = bufs[1][0x06] + bufs[1][0x07];
    bufs[0][0x07] = (bufs[1][0x07] - bufs[1][0x06]) * HELPER_cos4_0;
    bufs[0][0x06] += bufs[0][0x07];
    bufs[0][0x04] += bufs[0][0x06];
    bufs[0][0x06] += bufs[0][0x05];
    bufs[0][0x05] += bufs[0][0x07];
    bufs[0][0x08] = bufs[1][0x08] + bufs[1][0x09];
    bufs[0][0x09] = (bufs[1][0x08] - bufs[1][0x09]) * HELPER_cos4_0;
    bufs[0][0x0A] = bufs[1][0x0A] + bufs[1][0x0B];
    bufs[0][0x0B] = (bufs[1][0x0B] - bufs[1][0x0A]) * HELPER_cos4_0;
    bufs[0][0x0A] += bufs[0][0x0B];
    bufs[0][0x0C] = bufs[1][0x0C] + bufs[1][0x0D];
    bufs[0][0x0D] = (bufs[1][0x0C] - bufs[1][0x0D]) * HELPER_cos4_0;
    bufs[0][0x0E] = bufs[1][0x0E] + bufs[1][0x0F];
    bufs[0][0x0F] = (bufs[1][0x0F] - bufs[1][0x0E]) * HELPER_cos4_0;
    bufs[0][0x0E] += bufs[0][0x0F];
    bufs[0][0x0C] += bufs[0][0x0E];
    bufs[0][0x0E] += bufs[0][0x0D];
    bufs[0][0x0D] += bufs[0][0x0F];
    bufs[0][0x10] = bufs[1][0x10] + bufs[1][0x11];
    bufs[0][0x11] = (bufs[1][0x10] - bufs[1][0x11]) * HELPER_cos4_0;
    bufs[0][0x12] = bufs[1][0x12] + bufs[1][0x13];
    bufs[0][0x13] = (bufs[1][0x13] - bufs[1][0x12]) * HELPER_cos4_0;
    bufs[0][0x12] += bufs[0][0x13];
    bufs[0][0x14] = bufs[1][0x14] + bufs[1][0x15];
    bufs[0][0x15] = (bufs[1][0x14] - bufs[1][0x15]) * HELPER_cos4_0;
    bufs[0][0x16] = bufs[1][0x16] + bufs[1][0x17];
    bufs[0][0x17] = (bufs[1][0x17] - bufs[1][0x16]) * HELPER_cos4_0;
    bufs[0][0x16] += bufs[0][0x17];
    bufs[0][0x14] += bufs[0][0x16];
    bufs[0][0x16] += bufs[0][0x15];
    bufs[0][0x15] += bufs[0][0x17];
    bufs[0][0x18] = bufs[1][0x18] + bufs[1][0x19];
    bufs[0][0x19] = (bufs[1][0x18] - bufs[1][0x19]) * HELPER_cos4_0;
    bufs[0][0x1A] = bufs[1][0x1A] + bufs[1][0x1B];
    bufs[0][0x1B] = (bufs[1][0x1B] - bufs[1][0x1A]) * HELPER_cos4_0;
    bufs[0][0x1A] += bufs[0][0x1B];
    bufs[0][0x1C] = bufs[1][0x1C] + bufs[1][0x1D];
    bufs[0][0x1D] = (bufs[1][0x1C] - bufs[1][0x1D]) * HELPER_cos4_0;
    bufs[0][0x1E] = bufs[1][0x1E] + bufs[1][0x1F];
    bufs[0][0x1F] = (bufs[1][0x1F] - bufs[1][0x1E]) * HELPER_cos4_0;
    bufs[0][0x1E] += bufs[0][0x1F];
    bufs[0][0x1C] += bufs[0][0x1E];
    bufs[0][0x1E] += bufs[0][0x1D];
    bufs[0][0x1D] += bufs[0][0x1F];

    out0[0x10 * 16] = bufs[0][0x00];
    out0[0x10 * 12] = bufs[0][0x04];
    out0[0x10 * 8] = bufs[0][0x02];
    out0[0x10 * 4] = bufs[0][0x06];
    out0[0x10 * 0] = bufs[0][0x01];
    out1[0x10 * 0] = bufs[0][0x01];
    out1[0x10 * 4] = bufs[0][0x05];
    out1[0x10 * 8] = bufs[0][0x03];
    out1[0x10 * 12] = bufs[0][0x07];

    bufs[0][0x08] += bufs[0][0x0C];
    out0[0x10 * 14] = bufs[0][0x08];
    bufs[0][0x0C] += bufs[0][0x0A];
    out0[0x10 * 10] = bufs[0][0x0C];
    bufs[0][0x0A] += bufs[0][0x0E];
    out0[0x10 * 6] = bufs[0][0x0A];
    bufs[0][0x0E] += bufs[0][0x09];
    out0[0x10 * 2] = bufs[0][0x0E];
    bufs[0][0x09] += bufs[0][0x0D];
    out1[0x10 * 2] = bufs[0][0x09];
    bufs[0][0x0D] += bufs[0][0x0B];
    out1[0x10 * 6] = bufs[0][0x0D];
    bufs[0][0x0B] += bufs[0][0x0F];
    out1[0x10 * 10] = bufs[0][0x0B];
    out1[0x10 * 14] = bufs[0][0x0F];

    bufs[0][0x18] += bufs[0][0x1C];
    out0[0x10 * 15] = bufs[0][0x10] + bufs[0][0x18];
    out0[0x10 * 13] = bufs[0][0x18] + bufs[0][0x14];
    bufs[0][0x1C] += bufs[0][0x1A];
    out0[0x10 * 11] = bufs[0][0x14] + bufs[0][0x1C];
    out0[0x10 * 9] = bufs[0][0x1C] + bufs[0][0x12];
    bufs[0][0x1A] += bufs[0][0x1E];
    out0[0x10 * 7] = bufs[0][0x12] + bufs[0][0x1A];
    out0[0x10 * 5] = bufs[0][0x1A] + bufs[0][0x16];
    bufs[0][0x1E] += bufs[0][0x19];
    out0[0x10 * 3] = bufs[0][0x16] + bufs[0][0x1E];
    out0[0x10 * 1] = bufs[0][0x1E] + bufs[0][0x11];
    bufs[0][0x19] += bufs[0][0x1D];
    out1[0x10 * 1] = bufs[0][0x11] + bufs[0][0x19];
    out1[0x10 * 3] = bufs[0][0x19] + bufs[0][0x15];
    bufs[0][0x1D] += bufs[0][0x1B];
    out1[0x10 * 5] = bufs[0][0x15] + bufs[0][0x1D];
    out1[0x10 * 7] = bufs[0][0x1D] + bufs[0][0x13];
    bufs[0][0x1B] += bufs[0][0x1F];
    out1[0x10 * 9] = bufs[0][0x13] + bufs[0][0x1B];
    out1[0x10 * 11] = bufs[0][0x1B] + bufs[0][0x17];
    out1[0x10 * 13] = bufs[0][0x17] + bufs[0][0x1F];
    out1[0x10 * 15] = bufs[0][0x1F];
}

// ARTIST 0x82B87080. One poly-phase synthesis stage of a channel: step the band offset back, run the DCT into one column of each
// history buffer, then window 32 samples out of the buffer the odd column went into.
void HELPER_CMpegBase::PolySynth(s32 channel, f32* pSamples, f32* pBand)
{
    mucBandOffset[channel] = static_cast<u8>((mucBandOffset[channel] - 1) & 0xF);

    const s32 odd = mucBandOffset[channel] & 1;
    const s32 bo1 = mucBandOffset[channel] + (odd ^ 1);
    f32 (*buffs)[288] = mpPolySynthHistoryF[channel];
    f32* samples = buffs[odd] + ((mucBandOffset[channel] + odd) & 0xF);
    f32* b0 = buffs[odd ^ 1];
    HELPER_dct64(samples, b0 + bo1, pBand);

    const f32* window = &HELPER_decwin[16 - bo1];
    for (s32 j = 16; j != 0; --j)
    {
        f32 sum = window[0] * b0[0];
        sum -= window[1] * b0[1];
        sum += window[2] * b0[2];
        sum -= window[3] * b0[3];
        sum += window[4] * b0[4];
        sum -= window[5] * b0[5];
        sum += window[6] * b0[6];
        sum -= window[7] * b0[7];
        sum += window[8] * b0[8];
        sum -= window[9] * b0[9];
        sum += window[10] * b0[10];
        sum -= window[11] * b0[11];
        sum += window[12] * b0[12];
        sum -= window[13] * b0[13];
        sum += window[14] * b0[14];
        sum -= window[15] * b0[15];
        *pSamples++ = sum;
        window += 32;
        b0 += 16;
    }

    f32 sum = window[0] * b0[0];
    sum += window[2] * b0[2];
    sum += window[4] * b0[4];
    sum += window[6] * b0[6];
    sum += window[8] * b0[8];
    sum += window[10] * b0[10];
    sum += window[12] * b0[12];
    sum += window[14] * b0[14];
    *pSamples++ = sum;
    b0 -= 16;
    window += (bo1 - 16) * 2;

    for (s32 j = 15; j != 0; --j)
    {
        sum = -(window[-1] * b0[0]);
        sum -= window[-2] * b0[1];
        sum -= window[-3] * b0[2];
        sum -= window[-4] * b0[3];
        sum -= window[-5] * b0[4];
        sum -= window[-6] * b0[5];
        sum -= window[-7] * b0[6];
        sum -= window[-8] * b0[7];
        sum -= window[-9] * b0[8];
        sum -= window[-10] * b0[9];
        sum -= window[-11] * b0[10];
        sum -= window[-12] * b0[11];
        sum -= window[-13] * b0[12];
        sum -= window[-14] * b0[13];
        sum -= window[-15] * b0[14];
        sum -= window[0] * b0[15];
        *pSamples++ = sum;
        window -= 32;
        b0 -= 16;
    }
}

} // namespace core
} // namespace audio
} // namespace rw
