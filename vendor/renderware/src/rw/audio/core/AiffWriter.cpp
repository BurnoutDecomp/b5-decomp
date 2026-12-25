// =====================================================================================
// rw::audio::core::AiffWriter bodies -- the audio-core "record the mix to an AIFF file"
// debug plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store and branch. The X360 audio MAP identifies the timer callback.
//   CreateInstance                @0x82B9D488 -- store-for-store placement init
//   EventEvent                    @0x82BA5448 -- post a start/stop record into the ring
//   GetPlugInDescRunTime          @0x82B968B0 -- returns the registered "AiffWriter" desc
//   GetSize                       @0x82B96838 -- returns 0x50 (80)
//   IntToExtended                 @0x82B96848 -- u32 -> 80-bit big-endian extended float
//   Process                       @0x82BA2168 -- interleave one block to s16 PCM
//   ReleaseEvent                  @0x82BA53F8 -- flush/close then free the buffer
//   StartHandler                  @0x82B9D510 -- open file + placeholder header + timer
//   StopHandler                   @0x82BA1EC0 -- rewrite the AIFF header, close, drop timer
//   `scalar deleting destructor'  @0x82B9D428 -- destruct TimerHandle, reinstall vtable, free
// See AiffWriter.h for the byte-exact layout.
// =====================================================================================

#include "rw/audio/core/AiffWriter.h"
#include "rw/audio/core/PlugIn.h"       // rw::audio::core::System (Alloc/Free/RemoveTimer, ring)
#include "rw/audio/core/Mixer.h"
#include "rw/audio/core/StackAllocator.h"
#include "rw/audio/core/TimerManager.h" // rw::audio::core::TimerManager::AddTimer
#include "rw/audio/core/Iir2Filters.h"  // AudioProcessContext / AudioChannelBuffer / AudioFormat

#include <cstdio>  // std::fopen / fwrite / fseek / fclose / FILE
#include <cstring> // std::memcpy / std::memset
#include <cstddef> // offsetof -- the start record's header size on the host
#include <new>
#include <xtl.h>  // XMemCpy, XMemSet

namespace rw
{
namespace audio
{
namespace core
{

// off_82F8C228 -- the "AiffWriter" runtime descriptor, REAL (descriptor-record wave
// 2026-08-28; XEX record recovery + field proof: progress/scratch_dossiers/
// plugindesc_layout_codex.md). Host callbacks; the four metadata pointers are
// FLAG'd null (unproven-consumer on X360; console 82F8C1F4/82F8C1F8/82F8C218/0).
static PlugInDescRunTime g_AiffWriterDesc = {
    "AiffWriter",
    reinterpret_cast<void *>(&AiffWriter::GetSize),        // @0x82B96838
    &AiffWriter::CreateInstance, // @0x82B9D488
    0,
    reinterpret_cast<void *>(&AiffWriter::Process),        // @0x82BA2168
    0, 0, 0, 0,
    0,                 // mpNext
    0x41695730u,       // 'AiW0'
    4, 0, 0, 2, 0, 0,  // type/ctorParams/attrs/events/varIn/varOut (console tail)
    0                  // seq
};

// The clamp / scale constants Process uses (flt_82001C98 == 1.0, flt_820037C8 == -1.0,
// flt_820AD310 == 32767.0 -- the full-scale s16 magnitude).
static const f32 KF_ONE       = 1.0f;
static const f32 KF_MINUS_ONE = -1.0f;
static const f32 KF_S16_SCALE = 32767.0f;

// The Process staging reservation: 3072 bytes == 256 f32 sample frames * 6 channels * 2
// bytes (the interleaved s16 span), carved off the System object table's scratch cursor.
enum { KI_AIFF_SCRATCH_BYTES = 3072, KI_AIFF_BLOCK_SAMPLES = 256 };


// The deferred-command ring records EventEvent posts. The "start" record is variable length
// (a header + the NUL-terminated path, rounded up so the next record stays aligned); the
// "stop" record is a fixed header-only record. Grounded in EventEvent @0x82BA5448 and read
// back by StartHandler / StopHandler.
//
// RECORD STRIDE (X360-literal trap): every cursor advance and handler return below is the
// record's OWN size. The console immediates (the start path's `(strlen + 16) & ~3` and the
// stop path's `addi r10,r10,8` @0x82BA54E4 / `li r3,8` @0x82BA215C) are the 32-bit sizes of
// these same structs; on the host the handler/writer pointers widen to 8 bytes, so the sizes
// are taken from sizeof/offsetof and the console values are kept only as comments.
//
// Start record (X360 12-byte header + path; host offsetof(maPath) == 20):
//   +0x00  handler   (StartHandler)
//   +0x04  mpWriter      (the AiffWriter this)
//   +0x08  muRecordSize  (the rounded record byte size, returned by StartHandler)
//   +0x0C  maPath[]      (the NUL-terminated output path)
struct AiffWriter::StartCommand : Command
{
    int  mSize;
    char mFileName[1];
};

// Stop record (X360 sizeof 8; host 16) -- header only. StopHandler reads just mpWriter and
// returns this record's size as the ring advance.
//   +0x00  handler   (StopHandler)
//   +0x04  mpWriter      (the AiffWriter this)

// -------------------------------------------------------------------------------------
// Store a 32-bit value big-endian (MSB first) into `p` -- the byte order every AIFF size /
// count field uses. The X360 asm produces this naturally by storing the word and copying
// its (big-endian) bytes; on the little-endian PC target it is written out explicitly.
// -------------------------------------------------------------------------------------
static inline void StoreBE32(u8 *p, u32 v)
{
    p[0] = static_cast<u8>(v >> 24);
    p[1] = static_cast<u8>(v >> 16);
    p[2] = static_cast<u8>(v >> 8);
    p[3] = static_cast<u8>(v);
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B96838 -- the plug-in instance footprint.
// -------------------------------------------------------------------------------------
int AiffWriter::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit, phase-D follow-up): the console
    // immediate under-allocates the widened host object -- GetSize is the stage
    // factory's allocation stride, so return host sizeof (the RawPuller2/Send/
    // SinePlayer precedent).
    return static_cast<int>(sizeof(AiffWriter));   // X360: li r3, 0x50
}

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B968B0 -- return the address of the registered descriptor
// record (its label is the string "AiffWriter").
// -------------------------------------------------------------------------------------
char **AiffWriter::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_AiffWriterDesc); // &off_82F8C228 (the record address)
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82B9D488 -- placement-init an AiffWriter over `self`.
//   If self is present, install the writer vtable and construct its timer.
//   self->mpFile = 0;  self->mbDataWritten = 0;  self->mbTimerCreated = 0;
//   buf = self->mpSystemUseGetSystemAccessor->Alloc(muBufferChannels<<9, "...mpBuf", 16, 0);
//   self->mpBuf = buf;  return buf != 0;
// -------------------------------------------------------------------------------------
bool AiffWriter::CreateInstance(PlugIn* instance, void* /*context*/)
{
    // ARTIST 0x82B9D4A4..0x82B9D4B4 installs the derived vtable and
    // constructs the member timer on the non-null placement path.
    AiffWriter* self = static_cast<AiffWriter*>(instance);
    if (self)
        ::new (self) AiffWriter;

    self->mpFile        = 0; // stw 0 -> +0x3C
    self->mbDataWritten = 0;       // stb 0 -> +0x4C
    self->mbTimerCreated = 0;      // stb 0 -> +0x4D

    // Buffer size = muBufferChannels * 512 bytes (rotlwi r4, r10, 9 == <<9).
    void *buf = self->mpSystemUseGetSystemAccessor->Alloc(
        static_cast<u32>(self->mOutputChannels) << 9, "rw::audio::core::AiffWriter::mpBuf", 16, 0);
    self->mpBuf = buf; // +0x40
    return buf != 0;
}

// -------------------------------------------------------------------------------------
// EventEvent @0x82BA5448 -- append a start / stop record to the System deferred-command
// ring for the audio thread to dispatch.
//   sys = self->mpSystemUseGetSystemAccessor;
//   if (a2) {  // stop: fixed 8-byte record
//     rec = sys->mpDeferredRingBase + sys->muDeferredRingCursor;
//     sys->muDeferredRingCursor += 8;
//     rec->handler = &StopHandler;  rec->pObject = self;
//   } else {   // start: 12-byte header + path, rounded up to 4 bytes
//     name = *pName;  size = (strlen(name) + 16) & ~3;
//     rec = sys->mpDeferredRingBase + sys->muDeferredRingCursor;
//     sys->muDeferredRingCursor += size;
//     rec->handler = &StartHandler;  rec->pObject = self;  rec->muRecordSize = size;
//     strcpy(rec->maPath, name);
//   }
//   return self;
// -------------------------------------------------------------------------------------
void AiffWriter::EventEvent(int event, void *pParameterBuffer)
{
    System *pSystem = mpSystemUseGetSystemAccessor;

    if (event == 0)
    {
        StartParams *pParams = static_cast<StartParams *>(pParameterBuffer);
        // The record carries the path and its terminator, rounded up to a word.
        const int size = (strlen(pParams->pFileName) + 1 + sizeof(int) + sizeof(Command) + 3) & ~3;
        Command *pCommand = pSystem->GetCommandSlot(size);
        pCommand->handler = &AiffWriter::StartHandler;
        pCommand->pObject = this;
        int *pRecordSize = reinterpret_cast<int *>(pCommand + 1);
        *pRecordSize = size;
        strcpy(reinterpret_cast<char *>(pRecordSize + 1), pParams->pFileName);
    }
    else
    {
        pSystem->SetHandler(&AiffWriter::StopHandler, this);
    }
}

// -------------------------------------------------------------------------------------
// IntToExtended @0x82B96848 -- convert `uValue` to its 80-bit IEEE-754 extended-precision
// big-endian representation (the AIFF COMM chunk's sample-rate encoding).
//   iBits  = bit position (1-based) of the most-significant set bit;
//   exp    = iBits + 16382 (= 16383 bias + (iBits - 1));   16-bit big-endian at [0..1];
//   mant   = uValue << (32 - iBits)  (leading 1 normalised to the top);  the 64-bit
//            mantissa's top 32 bits are `mant` big-endian at [2..5], the low 32 bits 0.
// -------------------------------------------------------------------------------------
void AiffWriter::IntToExtended(u8 *pExtended, u32 uValue)
{
    u32 uShifted = uValue >> 1;
    int iBits = 1;
    while (uShifted)
    {
        uShifted >>= 1;
        ++iBits;
    }

    const u32 uExponent = static_cast<u32>(iBits + 16382); // 16383 bias + (iBits - 1)
    const u32 uMantissa = uValue << (32 - iBits);          // normalised, leading 1 at top

    pExtended[0] = static_cast<u8>(uExponent >> 8); // exponent high byte
    pExtended[1] = static_cast<u8>(uExponent);      // exponent low byte
    pExtended[2] = static_cast<u8>(uMantissa >> 24);
    pExtended[3] = static_cast<u8>(uMantissa >> 16);
    pExtended[4] = static_cast<u8>(uMantissa >> 8);
    pExtended[5] = static_cast<u8>(uMantissa);
    pExtended[6] = 0; // low 32 mantissa bits are 0
    pExtended[7] = 0;
    pExtended[8] = 0;
    pExtended[9] = 0;
}

// -------------------------------------------------------------------------------------
// Process @0x82BA2168 -- when recording is live, interleave one 256-sample block of the
// source buffer's channels to signed-16-bit PCM in mpBuf.
//   if (!mpFile) return 1;                       // not recording
//   if (!muSampleRate) muSampleRate = (u32)ctx->mpFormat->mfSampleRate;
//   reserve 3072 bytes off the System object-table scratch cursor (word[3]);
//   for each channel c in [0, muChannelCount):
//     src = ctx->mpSrcBuffer->mpSamples + ctx->mpSrcBuffer->muStride * c;
//     for each sample s in [0, 256):
//       v = clamp(src[s], -1, 1) * 32767;
//       scratch[muChannelCount * s + c] = (s16)v;   // interleaved
//   XMemCpy(mpBuf, scratch, muChannelCount << 9);
//   restore the scratch cursor;  mbDataWritten = 1;  return 1;
// (Note: the block's frame count is metered into muSampleFrameCount by RwacTimerClient, not
// here -- Process only flushes the interleaved PCM.)
// -------------------------------------------------------------------------------------
BufferStatus AiffWriter::Process(PlugIn *pPlugIn, Mixer *pMixer, bool)
{
    AiffWriter *pThis = static_cast<AiffWriter *>(pPlugIn);

    if (pThis->mpFile)
    {
        if (pThis->muSampleRate == 0)
            pThis->muSampleRate = static_cast<u32>(pMixer->mpFormat->mfSampleRate);

        SampleBuffer *pSrc = pMixer->mpSrcBuffer;
        StackMemoryHandle handle;
        StackAllocator *pStack = pThis->mpSystemUseGetSystemAccessor->GetStackAllocator();
        pStack->Alloc(&handle, KI_AIFF_SCRATCH_BYTES);
        s16 *pBuf = static_cast<s16 *>(handle.pMem);

        for (unsigned channel = 0; channel < pThis->mInputChannels; channel++)
        {
            f32 *pSamples = pSrc->LockChannel(channel);
            for (int i = 0; i < 256; i++)
            {
                f32 sample = pSamples[i];
                if (sample > 1.0f)
                    sample = 1.0f;
                else if (sample < -1.0f)
                    sample = -1.0f;
                sample *= 32767.0f;
                s16 temp = static_cast<s16>(sample);
                char *pDest = reinterpret_cast<char *>(&pBuf[i * pThis->mInputChannels + channel]);
                pDest[0] = reinterpret_cast<char *>(&temp)[0];
                pDest[1] = reinterpret_cast<char *>(&temp)[1];
            }
        }

        XMemCpy(pThis->mpBuf, pBuf, pThis->mInputChannels * 256 * sizeof(s16));
        pThis->mpSystemUseGetSystemAccessor->GetStackAllocator()->Free(&handle);
        pThis->mbDataWritten = 1;
    }
    return BUFFERSTATUS_AVAILABLE;
}

// -------------------------------------------------------------------------------------
// StartHandler @0x82B9D510 -- deferred "start recording" ring handler. Runs on the audio
// thread with `pCommandRecord` -> the start record EventEvent posted.
//   self = static_cast<AiffWriter *>(record->pObject);
//   build an 82-byte header placeholder (12-byte tag + 70 zero bytes);
//   if (!self->mpFile) {
//     self->mbTimerCreated = 0; self->muSampleFrameCount = 0; self->muSampleRate = 0;
//     self->mpFile = fopen(record->maPath, "wb");
//     if (self->mpFile) {
//       fwrite(header, 1, 82, self->mpFile);
//       if (!TimerManager::AddTimer(&mpSystem->mTimerManager, &mTimerHandle,
//                                   RwacTimerClient, self, "AiffWriter", 1, 1))
//         self->mbTimerCreated = 1;
//     }
//   }
//   return record->muRecordSize;
// -------------------------------------------------------------------------------------
int AiffWriter::StartHandler(Command *pCommandRecord)
{
    StartCommand *record = static_cast<StartCommand *>(pCommandRecord);
    AiffWriter *self = static_cast<AiffWriter *>(record->pObject); // v1 = *(a1+4)

    // The 82-byte header placeholder: a 12-byte "PlaceHolder\0" tag then 70 zero bytes.
    char header[82];
    std::memcpy(header, "PlaceHolder", 12); // strcpy -> memcpy(Size=0xC)
    std::memset(&header[12], 0, 70);

    if (!self->mpFile) // *(v1+60)
    {
        self->mbTimerCreated     = 0; // *(v1+77) = 0
        self->muSampleFrameCount = 0; // *(v1+68) = 0
        self->muSampleRate       = 0; // *(v1+72) = 0

        self->mpFile = std::fopen(record->mFileName, "wb");
        if (self->mpFile)
        {
            std::fwrite(header, 1, 82, self->mpFile);

            // Register the pump timer in the System TimerManager (collection 1, visible).
            // AddTimer returns 0 on success; the asm tests only its low byte.
            if (!self->mpSystemUseGetSystemAccessor->mTimerManager.AddTimer(
                      &self->mTimerHandle,
                      &AiffWriter::RwacTimerClient,
                      self, "AiffWriter", TIMERSTAGE_BEFOREMIXER, TIMERVISIBILITY_HIDDEN))
            {
                self->mbTimerCreated = 1; // *(v1+77) = 1
            }
        }
    }

    return static_cast<int>(record->mSize); // result = *(a1+8)
}

// -------------------------------------------------------------------------------------
// StopHandler @0x82BA1EC0 -- deferred "stop recording" ring handler. Seeks back to the file
// start and rewrites the AIFF header now that the final sizes are known, then closes the
// file and unregisters the pump timer. Returns the stop record's byte size (the ring
// advance) -- host sizeof(Command); X360: li r3, 8 @0x82BA215C.
//
// The 82-byte header is FORM(8) + "AIFF"(4) + COMM(8+18) + INST(8+20) + SSND(8+8). All size
// / count fields are big-endian (the asm builds them MSB-first).
// -------------------------------------------------------------------------------------
struct AIFCCHUNK { char form[4]; };
struct AIFCCHUNKHDR { char id[4]; char size[4]; };
struct AIFCCOMMONCHUNK { char numchannels[2]; char numframes[4]; char bitspersample[2]; u8 samplerate[10]; };
struct AIFCSOUNDCHUNK { char offset[4]; char blocksize[4]; };
struct AIFCLOOP { char playmode[2]; char beginloop[2]; char endloop[2]; };
struct InstrumentChunkStruct
{
    char basenote[1]; char detune[1]; char lownote[1]; char highnote[1]; char lowvelocity[1]; char highvelocity[1];
    char gain[2]; AIFCLOOP sustainloop; AIFCLOOP releaseloop;
};

// Copies a word or a half word in memory order: AIFF is big-endian, as the console is.
inline void CopyBytes4(void *pDst, const void *pSrc)
{
    static_cast<char *>(pDst)[0] = static_cast<const char *>(pSrc)[0];
    static_cast<char *>(pDst)[1] = static_cast<const char *>(pSrc)[1];
    static_cast<char *>(pDst)[2] = static_cast<const char *>(pSrc)[2];
    static_cast<char *>(pDst)[3] = static_cast<const char *>(pSrc)[3];
}
inline void CopyBytes2(void *pDst, const void *pSrc)
{
    static_cast<char *>(pDst)[0] = static_cast<const char *>(pSrc)[0];
    static_cast<char *>(pDst)[1] = static_cast<const char *>(pSrc)[1];
}

int AiffWriter::StopHandler(Command *pCommand)
{
    AiffWriter *pThis = static_cast<AiffWriter *>(pCommand->pObject);

    if (!pThis->mpFile)
        goto abort;

    fseek(pThis->mpFile, 0, SEEK_SET);
    {
        AIFCCHUNK ac;
        AIFCSOUNDCHUNK asc;
        AIFCCOMMONCHUNK acc;
        AIFCCHUNKHDR ach;
        InstrumentChunkStruct aic;

        const int dataSize = pThis->muSampleFrameCount * pThis->mInputChannels * sizeof(s16);
        {
            int aifcDataSize = dataSize + 74;
            strncpy(ach.id, "FORM", 4);
            CopyBytes4(ach.size, &aifcDataSize);
        }
        fwrite(&ach, 1, sizeof(ach), pThis->mpFile);
        strncpy(ac.form, "AIFF", 4);
        fwrite(&ac, 1, sizeof(ac), pThis->mpFile);

        strncpy(ach.id, "COMM", 4);
        {
            const u32 value = sizeof(acc);
            CopyBytes4(ach.size, &value);
        }
        fwrite(&ach, 1, sizeof(ach), pThis->mpFile);
        IntToExtended(acc.samplerate, pThis->muSampleRate);
        {
            const u16 valueshort = 16;
            CopyBytes2(acc.bitspersample, &valueshort);
        }
        {
            const u16 valueshort = pThis->mInputChannels;
            CopyBytes2(acc.numchannels, &valueshort);
        }
        CopyBytes4(acc.numframes, &pThis->muSampleFrameCount);
        fwrite(&acc, 1, sizeof(acc), pThis->mpFile);

        strncpy(ach.id, "INST", 4);
        {
            const u32 value = sizeof(aic);
            CopyBytes4(ach.size, &value);
        }
        fwrite(&ach, 1, sizeof(ach), pThis->mpFile);
        aic.basenote[0] = 60;
        aic.detune[0] = 0;
        aic.lownote[0] = 0;
        aic.highnote[0] = 127;
        aic.lowvelocity[0] = 0;
        aic.highvelocity[0] = 127;
        aic.gain[0] = 0;
        aic.gain[1] = 0;
        aic.sustainloop.playmode[0] = 0;
        aic.sustainloop.playmode[1] = 0;
        aic.sustainloop.beginloop[0] = 0;
        aic.sustainloop.beginloop[1] = 0;
        aic.sustainloop.endloop[0] = 0;
        aic.sustainloop.endloop[1] = 0;
        aic.releaseloop.playmode[0] = 0;
        aic.releaseloop.playmode[1] = 0;
        aic.releaseloop.beginloop[0] = 0;
        aic.releaseloop.beginloop[1] = 0;
        aic.releaseloop.endloop[0] = 0;
        aic.releaseloop.endloop[1] = 0;
        fwrite(&aic, 1, sizeof(aic), pThis->mpFile);

        strncpy(ach.id, "SSND", 4);
        {
            u32 value = dataSize + 8;
            CopyBytes4(ach.size, &value);
        }
        fwrite(&ach, 1, sizeof(ach), pThis->mpFile);
        asc.offset[0] = 0;
        asc.offset[1] = 0;
        asc.offset[2] = 0;
        asc.offset[3] = 0;
        asc.blocksize[0] = 0;
        asc.blocksize[1] = 0;
        asc.blocksize[2] = 0;
        asc.blocksize[3] = 0;
        fwrite(&asc, 1, sizeof(asc), pThis->mpFile);
    }

    fclose(pThis->mpFile);
    pThis->mpFile = 0;

    if (pThis->mbTimerCreated)
    {
        System::RemoveTimer(pThis->mpSystemUseGetSystemAccessor, &pThis->mTimerHandle);
        pThis->mbTimerCreated = 0;
    }

abort:
    return sizeof(Command);
}

// -------------------------------------------------------------------------------------
// ReleaseEvent @0x82BA53F8 finalizes the writer and frees the PCM buffer.
// The audio PDB declares a void release hook. ARTIST passes the stop record
// directly at 0x82BA5414, so only its writer field is initialized.
// -------------------------------------------------------------------------------------
void AiffWriter::ReleaseEvent()
{
    Command rec;
    rec.pObject = this;

    StopHandler(&rec);

    if (mpBuf)
        mpSystemUseGetSystemAccessor->Free(mpBuf, 0);
}

unsigned int AiffWriter::GetPpuTicksEvent() const
{
    return mTimerHandle.mCpuTicks;
}

// -------------------------------------------------------------------------------------
// ARTIST 82B968C0: the timer writes one 256-frame interleaved block.
void AiffWriter::RwacTimerClient(void *context, f32)
{
    AiffWriter *self = static_cast<AiffWriter *>(context);
    const u32 bytes = self->mInputChannels * KI_AIFF_BLOCK_SAMPLES * sizeof(s16);
    if (!self->mbDataWritten)
        XMemSet(self->mpBuf, 0, bytes);
    std::fwrite(self->mpBuf, 1, bytes, self->mpFile);
    self->mbDataWritten = 0;
    self->muSampleFrameCount += KI_AIFF_BLOCK_SAMPLES;
}

} // namespace core
} // namespace audio
} // namespace rw

namespace rw { namespace audio { namespace core {
} } }
