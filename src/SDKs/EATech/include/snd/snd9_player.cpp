#include "SDKs/EATech/include/snd/sndsys.h"
#include "SDKs/EATech/include/snd/snd9_player.h"

#include "SDKs/EATech/include/snd/sndcontrol.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/snd_endian.h"
#include "SDKs/EATech/include/snd/sndpacket.h"
#include "rw/audio/core/PlugIn.h"
#include <math.h>
#include <string.h>

// The generic player's per-format drivers, the setters and the pause / resume pair: each takes the player's PlayerState
// and the format's state, scales one setting to the SND API's integer (rounded half away from zero: the
// `x < 0 ? x - 0.5 : x + 0.5` of 0x82001CC0 / 0x82001DA0) and hands it to the handle the format keeps in sHandle.
// The three formats' bodies are the same text over different state structures (the audio MAP lists each under its
// own name, aiff*, mp3*, wave*, and ARTIST keeps nine separate copies of every setter).
namespace Snd9
{

// ARTIST 0x82B7FB18. The pitch is scaled by 4096.0f (0x821478DC) into SNDpitchmult's 4.12 fixed point.
Result aiffSetPitch(PlayerState* apPlayer, void* apState)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    // 0x821478DC: 4096.0f.
    SNDpitchmult(lpState->sHandle, SNDI_ftoiround(apPlayer->pitch * 4096.0f));
    return RESULT_OK;
}

// ARTIST 0x82B819A8. The dry level is scaled by 127.0f (0x820D6E84) into SNDCTRL_drylevel's integer.
Result aiffSetDry(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_drylevel(static_cast<AIFFSTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->dry * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7DAF8. The bus's wet level is scaled by 127.0f into SNDfxlevel's integer.
Result aiffSetWet(PlayerState* apPlayer, int aiBus, void* apState)
{
    SNDfxlevel(static_cast<AIFFSTATE*>(apState)->sHandle, aiBus, SNDI_ftoiround(apPlayer->wet[aiBus] * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7FB88. Pausing sets the pitch multiplier to zero (the voice stops advancing) and records the state.
Result aiffPause(void* apState)
{
    SNDpitchmult(static_cast<AIFFSTATE*>(apState)->sHandle, 0);
    static_cast<AIFFSTATE*>(apState)->status = STATUS_PAUSED;
    return RESULT_OK;
}

// ARTIST 0x82B7FBC8. Resuming re-applies the player's pitch and records the state.
Result aiffResume(PlayerState* apPlayer, void* apState)
{
    aiffSetPitch(apPlayer, apState);
    static_cast<AIFFSTATE*>(apState)->status = STATUS_PLAYING;
    return RESULT_OK;
}

// ARTIST 0x82B81A18. The volume is scaled by 127.0f into SNDvol's integer.
Result aiffSetVolume(PlayerState* apPlayer, void* apState)
{
    SNDvol(static_cast<AIFFSTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->volume * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7FC00. The low-pass setting goes to SNDCTRL_lowpass rounded, unscaled.
Result aiffSetLowPass(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_lowpass(static_cast<AIFFSTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->lowpass));
    return RESULT_OK;
}

// ARTIST 0x82B81A88. The high-pass setting goes to SNDCTRL_highpass rounded, unscaled.
Result aiffSetHighPass(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_highpass(static_cast<AIFFSTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->highpass));
    return RESULT_OK;
}

// ARTIST 0x82B734C0. The state's status word.
Result aiffGetStatus(void* apState, Status* apStatus)
{
    *apStatus = static_cast<AIFFSTATE*>(apState)->status;
    return RESULT_OK;
}

// The audio MAP lists waveGetStatus as its own function (?waveGetStatus@Snd9@@YA?AW4Result@1@PAXPAW4Status@1@@Z).
// ARTIST's wave driver table slot 0x82F88054 holds 0x82B734C0, aiffGetStatus's address: the linker folded the two
// identical bodies (status word at +0xC in WAVESTATE as in AIFFSTATE). The fold is filed in msgs/sdk-r37-folds.json.
Result waveGetStatus(void* apState, Status* apStatus)
{
    *apStatus = static_cast<WAVESTATE*>(apState)->status;
    return RESULT_OK;
}

// ARTIST 0x82B7D6C8. Feed one chunk of the file to the decoder and submit the decoded frames to the packet player
// as coda buffer aiIndex. The X360 audio PDB declares no locals; the packet and the six channel pointers are the
// two stack arrays ARTIST shows (0x70 and 0x50). The packet's sample format and byte size are left unset, as in
// ARTIST (no store to 0x70 or 0x78 before the submit).
void GP_AIFF_submitPacketData(AIFFSTATE* apState, void* apData, unsigned int auSize, int aiIndex, bool abContinuation)
{
    SNDPACKET lPacket;
    s16* lapChannel[6];

    lPacket.continuation = abContinuation;
    const unsigned int luFrames = auSize / (apState->sampleSize * apState->numChannels);
    apState->pDecoder->Feed(apData, auSize, luFrames);

    u8* lpBuffer = apState->pCodaBuffer[aiIndex];
    // 0x4000: the coda buffer's size in bytes; each channel gets an equal share (the `divw` ARTIST traps on zero).
    for (s32 liChannel = 0; liChannel < apState->numChannels; ++liChannel)
    {
        // Cast: the X360 audio PDB declares pCodaBuffer as `uchar *[4]` and Decode as `int (short * *, int)`; ARTIST stores
        // the one channel address into both arrays (the `stwx` pair at 0x82B7D75C / 0x82B7D760).
        lapChannel[liChannel] = reinterpret_cast<s16*>(lpBuffer + liChannel * (0x4000 / (apState->numChannels * 4)));
        lPacket.psamples[liChannel] = lpBuffer + liChannel * (0x4000 / (apState->numChannels * 4));
    }
    apState->pDecoder->Decode(lapChannel, luFrames);
    lPacket.numframes = luFrames;

    rw::audio::core::System::GetInstance()->Lock();
    SNDPKTPLAY_submit(apState->packetHandle, &lPacket);
    rw::audio::core::System::GetInstance()->Unlock();

    apState->codaBufferStatus[aiIndex] = AIFF_CODA_BUFFER_PROCESSING;
    apState->submittedPackets += 1;
    apState->playSamples += luFrames;
    apState->submitPosition += auSize;
}

// ARTIST 0x82B7D7F8. Keep the coda buffers filled from the stream: the first pass drains the pre-buffered chunk once
// numPreBuffered runs out, then every ready buffer takes the next chunk of the file.
void GP_AIFF_streamManager(AIFFSTATE* apState)
{
    int liIndex = 0;
    if (apState->bFirstFrame != 0)
    {
        if (apState->pPreBufferChunk == 0)
            apState->pPreBufferChunk = apState->pStream->GetChunk();
        apState->numPreBuffered -= 1;
        if (apState->numPreBuffered <= 0)
        {
            if (apState->pPreBufferChunk == 0)
                return;
            apState->pStream->ReleaseChunk(apState->pPreBufferChunk);
            apState->pPreBufferChunk = 0;
            apState->bFirstFrame = 0;
        }
    }
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (apState->codaBufferStatus[liIndex] == AIFF_CODA_BUFFER_READY)
        {
            ChunkInfo* lpChunk = apState->pStream->GetChunk();
            if (lpChunk == 0)
                return;
            GP_AIFF_submitPacketData(apState, lpChunk->mpData, lpChunk->muSize, liIndex, true);
            apState->pChunkBeingProcessed[liIndex] = lpChunk;
        }
    }
}

// ARTIST 0x82B7D8B0. The packet player is done with one coda buffer: find it, hand its chunk back to the stream,
// mark it ready, and finish the playback when nothing is left in flight or in the file.
void aiffFilePacketRelease(void* apBuffer, void* apState)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    int liIndex;
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (apBuffer == lpState->pCodaBuffer[liIndex])
            break;
    }
    lpState->submittedPackets -= 1;
    if (lpState->pChunkBeingProcessed[liIndex] != 0)
    {
        lpState->pStream->ReleaseChunk(lpState->pChunkBeingProcessed[liIndex]);
        lpState->pChunkBeingProcessed[liIndex] = 0;
    }
    lpState->codaBufferStatus[liIndex] = AIFF_CODA_BUFFER_READY;
    if (lpState->submittedPackets == 0 && lpState->fileSizeRemaining <= 0)
        lpState->status = STATUS_OVER;
    GP_AIFF_streamManager(lpState);
}

// ARTIST 0x82B7FA80. The streamer's chunk parser: one chunk is streamerChunkSize bytes of the file, the last one is
// whatever remains. It returns 0 (more data needed) until the buffer holds the whole chunk, then reports the bytes it
// took, and wakes the stream manager once playback has started.
rw::core::filesys::Stream::ParseReturnValue aiffParseStreamerChunk(void* apBuffer, unsigned int auSize, int aiRequestId,
                                                                   void* apState, unsigned int* apuConsumed)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    *apuConsumed = 0;
    if (lpState->fileSizeRemaining > lpState->streamerChunkSize)
    {
        if (auSize >= lpState->streamerChunkSize)
        {
            *apuConsumed = lpState->streamerChunkSize;
            lpState->fileSizeRemaining -= lpState->streamerChunkSize;
            if (lpState->bFirstFrame == 0)
                GP_AIFF_streamManager(lpState);
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
        }
    }
    else if (auSize >= lpState->fileSizeRemaining)
    {
        *apuConsumed = lpState->fileSizeRemaining;
        lpState->fileSizeRemaining = 0;
        if (lpState->bFirstFrame == 0)
            GP_AIFF_streamManager(lpState);
        return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
    }
    return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
}

// ARTIST 0x82B734D0. The length in seconds: the sample-frame count over the rate. -1.0f (0x820037C8) marks "unknown":
// a one-shot player (playMode 1) that is neither playing nor paused, and an empty file.
Result aiffGetLengthInTime(void* apState, float* apfLength)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    if ((lpState->playMode != 1 || lpState->status == STATUS_PLAYING || lpState->status == STATUS_PAUSED)
        && lpState->numSampleFrames != 0)
        *apfLength = static_cast<float>(lpState->numSampleFrames) / lpState->sampleRate;
    else
        *apfLength = -1.0f; // 0x820037C8
    return RESULT_OK;
}

// ARTIST 0x82B73C40. The position in seconds: the samples played over the sample format's rate. AIFFSTATE and
// WAVESTATE keep both words at the same offsets (+8, +0x8C), so the audio MAP's aiffGetCurPosInTime shares this body
// (the linker folded the two; the registry carries the aiff name as an alias).
Result waveGetCurPosInTime(void* apState, float* apfPosition)
{
    WAVESTATE* lpState = static_cast<WAVESTATE*>(apState);
    *apfPosition = static_cast<float>(lpState->playSamples) / static_cast<float>(lpState->ssf.samplerate);
    return RESULT_OK;
}

Result aiffGetCurPosInTime(void* apState, float* apfPosition)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    *apfPosition = static_cast<float>(lpState->playSamples) / static_cast<float>(lpState->ssf.samplerate);
    return RESULT_OK;
}

// ARTIST 0x82B73C80. The length in seconds, whole seconds (the frame count over the rate in integers). -1.0f
// (0x820037C8) marks "unknown": a one-shot player (playMode 1) that is neither playing nor paused, and an empty file.
Result waveGetLengthInTime(void* apState, float* apfLength)
{
    WAVESTATE* lpState = static_cast<WAVESTATE*>(apState);
    if ((lpState->playMode != 1 || lpState->status == STATUS_PLAYING || lpState->status == STATUS_PAUSED)
        && lpState->numSampleFrames != 0)
        *apfLength = static_cast<float>(lpState->numSampleFrames / lpState->sampleRate);
    else
        *apfLength = -1.0f; // 0x820037C8
    return RESULT_OK;
}

// ARTIST 0x82B7DCE0: GP_AIFF_submitPacketData for a WAVESTATE (same text, the state's offsets differ).
void GP_WAVE_submitPacketData(WAVESTATE* apState, void* apData, unsigned int auSize, int aiIndex, bool abContinuation)
{
    SNDPACKET lPacket;
    s16* lapChannel[6];

    lPacket.continuation = abContinuation;
    const unsigned int luFrames = auSize / (apState->sampleSize * apState->numChannels);
    apState->pDecoder->Feed(apData, auSize, luFrames);

    u8* lpBuffer = apState->pCodaBuffer[aiIndex];
    for (s32 liChannel = 0; liChannel < apState->numChannels; ++liChannel)
    {
        // Cast: the X360 audio PDB declares pCodaBuffer as `uchar *[4]` and Decode as `int (short * *, int)`; ARTIST stores
        // the one channel address into both arrays (the `stwx` pair at 0x82B7D75C / 0x82B7D760).
        lapChannel[liChannel] = reinterpret_cast<s16*>(lpBuffer + liChannel * (0x4000 / (apState->numChannels * 4)));
        lPacket.psamples[liChannel] = lpBuffer + liChannel * (0x4000 / (apState->numChannels * 4));
    }
    apState->pDecoder->Decode(lapChannel, luFrames);
    lPacket.numframes = luFrames;

    rw::audio::core::System::GetInstance()->Lock();
    SNDPKTPLAY_submit(apState->packetHandle, &lPacket);
    rw::audio::core::System::GetInstance()->Unlock();

    apState->codaBufferStatus[aiIndex] = CODA_BUFFER_PROCESSING;
    apState->submittedPackets += 1;
    apState->playSamples += luFrames;
    apState->submitPosition += auSize;
}

// ARTIST 0x82B7DE10: GP_AIFF_streamManager for a WAVESTATE.
void GP_WAVE_getStreamerChunk(WAVESTATE* apState)
{
    int liIndex = 0;
    if (apState->firstFrame != 0)
    {
        if (apState->pPreBufferChunk == 0)
            apState->pPreBufferChunk = apState->pStream->GetChunk();
        apState->numPreBuffered -= 1;
        if (apState->numPreBuffered <= 0)
        {
            if (apState->pPreBufferChunk == 0)
                return;
            apState->pStream->ReleaseChunk(apState->pPreBufferChunk);
            apState->pPreBufferChunk = 0;
            apState->firstFrame = 0;
        }
    }
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (apState->codaBufferStatus[liIndex] == CODA_BUFFER_READY)
        {
            ChunkInfo* lpChunk = apState->pStream->GetChunk();
            if (lpChunk == 0)
                return;
            GP_WAVE_submitPacketData(apState, lpChunk->mpData, lpChunk->muSize, liIndex, true);
            apState->pChunkBeingProcessed[liIndex] = lpChunk;
        }
    }
}

// ARTIST 0x82B7DEC8: aiffFilePacketRelease for a WAVESTATE.
void waveFilePacketRelease(void* apBuffer, void* apState)
{
    WAVESTATE* lpState = static_cast<WAVESTATE*>(apState);
    int liIndex;
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (apBuffer == lpState->pCodaBuffer[liIndex])
            break;
    }
    lpState->submittedPackets -= 1;
    if (lpState->pChunkBeingProcessed[liIndex] != 0)
    {
        lpState->pStream->ReleaseChunk(lpState->pChunkBeingProcessed[liIndex]);
        lpState->pChunkBeingProcessed[liIndex] = 0;
    }
    lpState->codaBufferStatus[liIndex] = CODA_BUFFER_READY;
    if (lpState->submittedPackets == 0 && lpState->fileSizeRemaining <= 0)
        lpState->status = STATUS_OVER;
    GP_WAVE_getStreamerChunk(lpState);
}

// ARTIST 0x82B7FDB8: aiffParseStreamerChunk for a WAVESTATE (it does not clear *apuConsumed first).
rw::core::filesys::Stream::ParseReturnValue waveParseStreamerChunk(void* apBuffer, unsigned int auSize, int aiRequestId,
                                                                   void* apState, unsigned int* apuConsumed)
{
    WAVESTATE* lpState = static_cast<WAVESTATE*>(apState);
    if (lpState->fileSizeRemaining > lpState->streamerChunkSize)
    {
        if (auSize >= lpState->streamerChunkSize)
        {
            *apuConsumed = lpState->streamerChunkSize;
            lpState->fileSizeRemaining -= lpState->streamerChunkSize;
            if (lpState->firstFrame == 0)
                GP_WAVE_getStreamerChunk(lpState);
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
        }
    }
    else if (auSize >= lpState->fileSizeRemaining)
    {
        *apuConsumed = lpState->fileSizeRemaining;
        lpState->fileSizeRemaining = 0;
        if (lpState->firstFrame == 0)
            GP_WAVE_getStreamerChunk(lpState);
        return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
    }
    return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
}

// ARTIST 0x82B7D950 (unnamed in the export; the audio MAP's aiffMemPacketRelease). The packet player is done with one
// coda buffer of a memory-backed file: feed the decoder the next slice of the file image (half a chunk for 8-bit
// samples, a chunk otherwise, never past the end), decode it into the same buffer and submit it again. When nothing is
// left to submit and nothing is in flight the playback is over. Unlike the streamed path this one does not take the
// system lock (the release callback already runs under it) and does not touch the buffer's status.
void aiffMemPacketRelease(void* apBuffer, void* apState)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    int liIndex;
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (apBuffer == lpState->pCodaBuffer[liIndex])
            break;
    }
    lpState->submittedPackets -= 1;
    if (lpState->submitPosition < lpState->memSize && lpState->fileSizeRemaining != 0)
    {
        SNDPACKET lPacket;
        s16* lapChannel[6];

        unsigned int luBytes = lpState->sampleSize > 1 ? lpState->streamerChunkSize : lpState->streamerChunkSize / 2;
        if (luBytes > lpState->fileSizeRemaining)
            luBytes = lpState->fileSizeRemaining;
        const unsigned int luFrames = luBytes / (lpState->numChannels * lpState->sampleSize);
        lpState->pDecoder->Feed(lpState->pMem, luBytes, luFrames);

        u8* lpBuffer = lpState->pCodaBuffer[liIndex];
        for (s32 liChannel = 0; liChannel < lpState->numChannels; ++liChannel)
        {
        // Cast: the X360 audio PDB declares pCodaBuffer as `uchar *[4]` and Decode as `int (short * *, int)`; ARTIST stores
        // the one channel address into both arrays (the `stwx` pair at 0x82B7D75C / 0x82B7D760).
            lapChannel[liChannel] = reinterpret_cast<s16*>(lpBuffer + liChannel * (0x4000 / (lpState->numChannels * 4)));
            lPacket.psamples[liChannel] = lpBuffer + liChannel * (0x4000 / (lpState->numChannels * 4));
        }
        lpState->pDecoder->Decode(lapChannel, luFrames);
        lPacket.numframes = luFrames;
        lPacket.continuation = 1;
        SNDPKTPLAY_submit(lpState->packetHandle, &lPacket);

        lpState->submittedPackets += 1;
        lpState->playPosition += luBytes;
        lpState->playSamples += luFrames;
        lpState->submitPosition += luBytes;
        lpState->pMem += luBytes;
        lpState->fileSizeRemaining -= luBytes;
    }
    else if (lpState->submittedPackets == 0 && lpState->fileSizeRemaining <= 0)
        lpState->status = STATUS_OVER;
}

// ARTIST 0x82B7DF68: aiffMemPacketRelease for a WAVESTATE.
void waveMemPacketRelease(void* apBuffer, void* apState)
{
    WAVESTATE* lpState = static_cast<WAVESTATE*>(apState);
    int liIndex;
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (apBuffer == lpState->pCodaBuffer[liIndex])
            break;
    }
    lpState->submittedPackets -= 1;
    if (lpState->submitPosition < lpState->memSize && lpState->fileSizeRemaining != 0)
    {
        SNDPACKET lPacket;
        s16* lapChannel[6];

        unsigned int luBytes = lpState->sampleSize > 1 ? lpState->streamerChunkSize : lpState->streamerChunkSize / 2;
        if (luBytes > lpState->fileSizeRemaining)
            luBytes = lpState->fileSizeRemaining;
        const unsigned int luFrames = luBytes / (lpState->numChannels * lpState->sampleSize);
        lpState->pDecoder->Feed(lpState->pMem, luBytes, luFrames);

        u8* lpBuffer = lpState->pCodaBuffer[liIndex];
        for (s32 liChannel = 0; liChannel < lpState->numChannels; ++liChannel)
        {
        // Cast: the X360 audio PDB declares pCodaBuffer as `uchar *[4]` and Decode as `int (short * *, int)`; ARTIST stores
        // the one channel address into both arrays (the `stwx` pair at 0x82B7D75C / 0x82B7D760).
            lapChannel[liChannel] = reinterpret_cast<s16*>(lpBuffer + liChannel * (0x4000 / (lpState->numChannels * 4)));
            lPacket.psamples[liChannel] = lpBuffer + liChannel * (0x4000 / (lpState->numChannels * 4));
        }
        lpState->pDecoder->Decode(lapChannel, luFrames);
        lPacket.numframes = luFrames;
        lPacket.continuation = 1;
        SNDPKTPLAY_submit(lpState->packetHandle, &lPacket);

        lpState->submittedPackets += 1;
        lpState->playPosition += luBytes;
        lpState->playSamples += luFrames;
        lpState->submitPosition += luBytes;
        lpState->pMem += luBytes;
        lpState->fileSizeRemaining -= luBytes;
    }
    else if (lpState->submittedPackets == 0 && lpState->fileSizeRemaining <= 0)
        lpState->status = STATUS_OVER;
}

// ARTIST 0x82B81870 (unnamed in the export; the audio MAP's aiffStop). Stop the voice, give back the stream's chunks
// and the coda buffers, and free the state. A state that is already stopped is only freed.
Result aiffStop(void* apState)
{
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(apState);
    if (lpState != 0)
    {
        lpState->bFirstFrame = 0;
        if (lpState->status != STATUS_STOPPED)
        {
            if (lpState->pDecoder != 0)
            {
                // The base destructor is protected (X360 audio PDB: ~CShortDestDecoder is a protected virtual), so the delete
                // goes through a derived decoder class; the virtual destructor then runs the created decoder's own. ARTIST
                // holds one test for sizes 2 and 3 (0x82B818CC..0x82B818DC, one delete call at 0x82B818E0..0x82B818F8), and a separate arm per size
                // compiles to 348 B against ARTIST's 312 B, so the 2/3 arm names one class.
                if (lpState->sampleSize == 1)
                    delete static_cast<Snd::CSign8IntDecS16*>(lpState->pDecoder);
                if (lpState->sampleSize == 2 || lpState->sampleSize == 3)
                    delete static_cast<Snd::CSign16BigIntDecS16*>(lpState->pDecoder);
                lpState->pDecoder = 0;
            }
            SNDPKTPLAY_stop(lpState->packetHandle);
            SNDPKTPLAY_destroy(lpState->packetHandle);
            if (lpState->pPreBufferChunk != 0)
            {
                lpState->pStream->ReleaseChunk(lpState->pPreBufferChunk);
                lpState->pPreBufferChunk = 0;
            }
            for (int liIndex = 0; liIndex < 4; ++liIndex)
            {
                if (lpState->codaBufferStatus[liIndex] == AIFF_CODA_BUFFER_PROCESSING)
                {
                    aiffFilePacketRelease(lpState->pCodaBuffer[liIndex], lpState);
                    lpState->codaBufferStatus[liIndex] = AIFF_CODA_BUFFER_READY;
                }
            }
            if (lpState->pCodaBuffer[0] != 0)
            {
                SNDMEMI_free(lpState->pCodaBuffer[0]);
                for (int liClear = 0; liClear < 4; ++liClear)
                    lpState->pCodaBuffer[liClear] = 0;
            }
            lpState->status = STATUS_STOPPED;
        }
        SNDMEMI_free(lpState);
    }
    return RESULT_OK;
}

// ARTIST 0x82B82028: aiffStop for a WAVESTATE (the decoder is released for the 16- and 24-bit formats only).
Result waveStop(void* apState)
{
    WAVESTATE* lpState = static_cast<WAVESTATE*>(apState);
    if (lpState != 0)
    {
        lpState->firstFrame = 0;
        if (lpState->status != STATUS_STOPPED)
        {
            if (lpState->pDecoder != 0)
            {
                // The base destructor is protected (X360 audio PDB): each arm deletes through the decoder class wavePlayMem
                // creates for that sample size (16-bit little-endian, 24-bit little-endian).
                if (lpState->sampleSize == 2)
                    delete static_cast<Snd::CSign16IntDecS16*>(lpState->pDecoder);
                else if (lpState->sampleSize == 3)
                    delete static_cast<Snd::CSign24IntDecS16*>(lpState->pDecoder);
                lpState->pDecoder = 0;
            }
            SNDPKTPLAY_stop(lpState->packetHandle);
            SNDPKTPLAY_destroy(lpState->packetHandle);
            if (lpState->pPreBufferChunk != 0)
            {
                lpState->pStream->ReleaseChunk(lpState->pPreBufferChunk);
                lpState->pPreBufferChunk = 0;
            }
            for (int liIndex = 0; liIndex < 4; ++liIndex)
            {
                if (lpState->codaBufferStatus[liIndex] == CODA_BUFFER_PROCESSING)
                {
                    waveFilePacketRelease(lpState->pCodaBuffer[liIndex], lpState);
                    lpState->codaBufferStatus[liIndex] = CODA_BUFFER_READY;
                }
            }
            if (lpState->pCodaBuffer[0] != 0)
            {
                SNDMEMI_free(lpState->pCodaBuffer[0]);
                for (int liClear = 0; liClear < 4; ++liClear)
                    lpState->pCodaBuffer[liClear] = 0;
            }
            lpState->status = STATUS_STOPPED;
        }
        SNDMEMI_free(lpState);
    }
    return RESULT_OK;
}

// The MPEG audio layer III tables the header parser reads (the audio MAP's Snd9::layer3bitRate and
// Snd9::layer3samplerate), read from the image: the bitrates in kbit/s for MPEG 2 / 2.5 (row 0, 0x82F87FA8) and MPEG 1
// (row 1, 0x82F87FC6), indexed by the header's bitrate index, and the MPEG 1 sampling rates (0x82F87FE4).
unsigned short layer3bitRate[2][15] = {
    {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
    {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}};
unsigned short layer3samplerate[4] = {44100, 48000, 32000, 0};

// ARTIST 0x82B73798. Parse one MPEG audio frame header (four bytes, big-endian) into the state: the negative tag codes
// and 0 of ValidateChunkHeader are returned as they are; a valid layer III header fills in the version, the channel
// count, the sampling rate, the bitrate, the samples per frame and the frame size in bytes (the padding bit included),
// which is the result; a reserved layer, bitrate index 0 or 15, version 1 or sampling-rate index 3 gives 0.
int parseLayer3(const unsigned char* apData, MP3STATE* apState)
{
    int liResult = ValidateChunkHeader((((((apData[0] << 8) | apData[1]) << 8) | apData[2]) << 8) | apData[3]);
    switch (liResult)
    {
    case -3:
    case -2:
    case -1:
    case 0:
        return liResult;
    }
    unsigned int luBitrateIndex = (liResult >> 12) & 0xF;
    int luPadding = (liResult >> 9) & 1;
    apState->version = (liResult >> 19) & 3;
    unsigned int luRateIndex = (liResult >> 10) & 3;
    unsigned int luLayer = 4 - ((liResult >> 17) & 3);
    if (luLayer == 4)
        return 0;
    if (luBitrateIndex == 0xF)
        return 0;
    if (((liResult >> 19) & 3) == 1)
        return 0;
    if (luRateIndex == 3)
        return 0;
    if (luBitrateIndex == 0)
        return 0;
    apState->ssf.channels = (liResult & 0xC0) == 0xC0 ? 1 : 2;
    apState->ssf.samplerate = layer3samplerate[luRateIndex];
    switch ((liResult >> 19) & 3)
    {
    case 3:
        apState->bitRate = layer3bitRate[1][luBitrateIndex];
        apState->frameBytes = apState->bitRate * 144000 / apState->ssf.samplerate;
        apState->numframes = 1152;
        break;
    case 2:
        apState->ssf.samplerate >>= 1;
        apState->bitRate = layer3bitRate[0][luBitrateIndex];
        apState->frameBytes = (apState->bitRate * 144000 / apState->ssf.samplerate) >> 1;
        apState->numframes = 576;
        break;
    case 0:
        apState->ssf.samplerate >>= 2;
        apState->bitRate = layer3bitRate[0][luBitrateIndex];
        apState->frameBytes = (apState->bitRate * 144000 / apState->ssf.samplerate) >> 1;
        apState->numframes = 576;
        break;
    }
    apState->frameBytes += luPadding;
    return apState->frameBytes;
}

// ARTIST 0x82B746F8. Translate the SND API's negative error codes into the player's Result: a jump table of ten arms
// (byte table 0x821563C8 over -19 .. 0; every code it does not list is RESULT_ERR_GENERAL). The SND API's own codes have
// no names in the audio PDB's types, so they stay numbers.
Result SndErrToResult(int aiError)
{
    switch (aiError)
    {
    case 0:
        return RESULT_OK;
    case -19:
        return RESULT_ERR_FILEERROR;
    case -18:
        return RESULT_ERR_ALREADYINUSE;
    case -15:
        return RESULT_ERR_UNSUPPORTEDOPT;
    case -14:
        return RESULT_ERR_NOTINIT;
    case -10:
        return RESULT_ERR_DRIVER;
    case -9:
    case -6:
        return RESULT_ERR_MEMERROR;
    case -8:
        return RESULT_ERR_INVPARAM;
    case -7:
        return RESULT_ERR_INVDATAFORMAT;
    default:
        return RESULT_ERR_GENERAL;
    }
}

// ARTIST 0x82B73718 (the audio MAP lists it as an inline function, `f i`: ARTIST links one COMDAT copy and its callers
// call it). Classify a 32-bit big-endian header word: -1 for an ID3v1 "TAG" tag, -2 for an ID3v2 "ID3" tag, -3
// for a RIFF file, the word itself when it is an MPEG audio frame header (11 sync bits, the bitrate index not 15, the
// sampling-rate index not 3), and 0 otherwise.
inline int ValidateChunkHeader(int aiHeader)
{
    if ((aiHeader & ~0xFF) == 0x54414700) // "TAG"
        return -1;
    if ((aiHeader & ~0xFF) == 0x49443300) // "ID3"
        return -2;
    if (aiHeader == 0x52494646) // "RIFF"
        return -3;
    if ((aiHeader & 0xFFE00000) == 0xFFE00000 && (aiHeader & 0xF000) != 0xF000 && (aiHeader & 0xC00) != 0xC00)
        return aiHeader;
    return 0;
}

// The X360 audio PDB's Snd9::skipID3Tag(const unsigned char* pMem) (flagged inlined, no ARTIST copy; local constant
// ID3_TAG_SIZE_OFFSET = 6): the size of an ID3v2 tag at pMem, its ten-byte header plus the 28-bit synchsafe size in bytes
// 6..9 (seven bits per byte). mp3ParseStreamerChunk (0x82B81B88..) and mp3PlayMem (0x82B83904..) expand it.
inline int skipID3Tag(const unsigned char* apMem)
{
    const int ID3_TAG_SIZE_OFFSET = 6;
    return (((((((apMem[ID3_TAG_SIZE_OFFSET] & 0x7F) << 7) | (apMem[ID3_TAG_SIZE_OFFSET + 1] & 0x7F)) << 7) |
              (apMem[ID3_TAG_SIZE_OFFSET + 2] & 0x7F))
             << 7) |
            (apMem[ID3_TAG_SIZE_OFFSET + 3] & 0x7F)) +
           10;
}

// ARTIST 0x82B735E8 (the X360 audio PDB's Snd9::ConvertFromIeeeExtended(char* bytes), double): the ten-byte IEEE 80-bit
// extended number of an AIFF file (sign and 15-bit exponent, 64-bit mantissa) as a double. The mantissa halves go through
// the signed-to-double bias form (0x82156400: 2147483648.0) and ldexp (the CRT's, 0x82C0EB48); 0x82001CA8 is the zero and
// 0x82F892C0 the infinity returned for the all-ones exponent.
static inline double UnsignedToFloat(unsigned long aulValue)
{
    return static_cast<double>(static_cast<long>(aulValue - 2147483647L - 1)) + 2147483648.0;
}

double ConvertFromIeeeExtended(char* apBytes)
{
    double lfResult;
    long llExponent = ((apBytes[0] & 0x7F) << 8) | (apBytes[1] & 0xFF);
    unsigned long lulHiMant = (static_cast<unsigned long>(apBytes[2] & 0xFF) << 24) |
                              (static_cast<unsigned long>(apBytes[3] & 0xFF) << 16) |
                              (static_cast<unsigned long>(apBytes[4] & 0xFF) << 8) |
                              static_cast<unsigned long>(apBytes[5] & 0xFF);
    unsigned long lulLoMant = (static_cast<unsigned long>(apBytes[6] & 0xFF) << 24) |
                              (static_cast<unsigned long>(apBytes[7] & 0xFF) << 16) |
                              (static_cast<unsigned long>(apBytes[8] & 0xFF) << 8) |
                              static_cast<unsigned long>(apBytes[9] & 0xFF);
    if (llExponent == 0 && lulHiMant == 0 && lulLoMant == 0)
    {
        lfResult = 0;
    }
    else if (llExponent == 0x7FFF)
    {
        lfResult = HUGE_VAL;
    }
    else
    {
        llExponent -= 16383;
        lfResult = ldexp(UnsignedToFloat(lulHiMant), llExponent -= 31);
        lfResult += ldexp(UnsignedToFloat(lulLoMant), llExponent -= 32);
    }
    if (apBytes[0] & 0x80)
        return -lfResult;
    return lfResult;
}

// ARTIST 0x82B73530 (the X360 audio PDB's Snd9::findchunk(char* pMem, unsigned findid, int memsize), frameless). Search
// memsize start positions of the buffer for the four id characters (the id's bytes, most significant first, compared as
// signed chars); a hit is returned at once, except that a "data" chunk of size zero (the raw word at +4) is passed over.
char* findchunk(char* apMem, unsigned int auFindId, int aiMemSize)
{
    // The position count is a down-counter beside the pointer, set first (ARTIST 0x82B73530 mtctr r5 ... 0x82B735D8
    // bdnz): the count-register loop only arises from a counter variable of its own, not from a loop over the parameter.
    // The PDB lists no register locals (only pMem, findid and memsize), so the counter's name is ours.
    int liCount = aiMemSize;
    // The four id characters are masked to a byte before the char conversion (ARTIST 0x82B73534..0x82B7354C: srwi, then
    // clrlwi of every byte, hoisted out of the loop; the bare char casts compile to srwi / extsb only).
    char lcId0 = (auFindId >> 24) & 0xFF;
    char lcId1 = (auFindId >> 16) & 0xFF;
    char lcId2 = (auFindId >> 8) & 0xFF;
    char lcId3 = auFindId & 0xFF;
    for (; liCount > 0; --liCount, ++apMem)
    {
        if (apMem[0] == lcId0 && apMem[1] == lcId1 && apMem[2] == lcId2 && apMem[3] == lcId3)
        {
            if (lcId0 != 'd' || lcId1 != 'a' || lcId2 != 't' || lcId3 != 'a')
                return apMem;
            // The chunk's size field is tested as the raw word (ARTIST 0x82B735C8: lwz 4(r3); cmplwi 0), not byte-swapped.
            if (*reinterpret_cast<unsigned int*>(reinterpret_cast<CHUNK*>(apMem)->size) > 0)
                return apMem;
        }
    }
    return 0;
}

// ARTIST 0x82B73950. Scan the buffer for the first MPEG frame header, one byte at a time: the pointer to it, or null
// when the buffer ends first (the scan stops four bytes short of the end, the size of a header).
const unsigned char* FindSyncHeader(const unsigned char* apData, unsigned int auSize)
{
    bool lbFound = false;
    const unsigned char* lpEnd = apData + auSize - 4;
    if (apData < lpEnd)
    {
        unsigned int luHeader = (((((apData[0] << 8) | apData[1]) << 8) | apData[2]) << 8) | apData[3];
        apData += 4;
        while (!lbFound && apData < lpEnd)
        {
            if (ValidateChunkHeader(luHeader) != 0)
            {
                apData -= 4;
                lbFound = true;
                break;
            }
            luHeader = (luHeader << 8) | *apData;
            apData += 1;
        }
    }
    return lbFound ? apData : 0;
}

// ARTIST 0x82B7DB70 (98.4: the only difference is the operand order of the `add` that forms lpData, D18). The packet
// player is done with one packet of a memory-backed MP3: count the frame it played (its
// header gives the samples per frame), find the next frame header in the file image (resynchronising with
// FindSyncHeader when the bytes at the position are not one), submit that frame, and end the playback when no frame
// could be submitted.
void mp3MemPacketRelease(void* apBuffer, void* apState)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apState);
    bool lbSubmitted = false;
    SNDPACKET lPacket = {};

    parseLayer3(static_cast<const unsigned char*>(apBuffer), lpState);
    lpState->playSamples += lpState->numframes;
    if (lpState->submitPosition < lpState->memSize)
    {
        const unsigned char* lpData = lpState->submitPosition + lpState->pMem;
        int liFrameBytes = parseLayer3(lpData, lpState);
        lPacket.numframes = lpState->numframes;
        if (liFrameBytes > 0
            || (liFrameBytes == 0 && (lpData = FindSyncHeader(lpData, lpState->memSize - (lpData - lpState->pMem))) != 0
                && (liFrameBytes = parseLayer3(lpData, lpState)) > 0))
        {
            lPacket.continuation = 1;
            // Cast: the X360 audio PDB declares SNDPACKET::psamples as `void *[6]` and MP3STATE::pMem as `const uchar *`;
            // ARTIST stores the frame's address unchanged (0x82B7DC34).
            lPacket.psamples[0] = const_cast<unsigned char*>(lpData);
            SNDPKTPLAY_submit(lpState->packetHandle, &lPacket);
            lpState->submitPosition += liFrameBytes;
            lbSubmitted = true;
        }
    }
    if (!lbSubmitted)
        lpState->status = STATUS_OVER;
}

// ARTIST 0x82B739F0. The packet player is done with one buffer: give back the chunk whose data it was, and finish the
// playback once nothing is in flight and the stream has ended.
void mp3FilePacketRelease(void* apBuffer, void* apState)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apState);
    for (int liIndex = 0; liIndex < 10; ++liIndex)
    {
        if (lpState->chunksBeingProcessed[liIndex] != 0 && lpState->chunksBeingProcessed[liIndex]->mpData == apBuffer)
        {
            lpState->pStream->ReleaseChunk(lpState->chunksBeingProcessed[liIndex]);
            lpState->chunksBeingProcessed[liIndex] = 0;
            break;
        }
    }
    lpState->submittedPackets -= 1;
    if (lpState->submittedPackets == 0 && lpState->pStream->IsEndOfStream())
        lpState->status = STATUS_OVER;
    if (lpState->submittedPackets == 0 && lpState->fileSizeRemaining <= 0 && lpState->pStream->IsEndOfStream())
        lpState->status = STATUS_OVER;
}

// ARTIST 0x82B81AF0. The streamer's chunk parser for an MP3 file: classify the bytes at the front of the buffer
// (parseLayer3) and report how many of them the stream may hand on. A frame header consumes the frame; an ID3v2 tag
// (-2: the 28-bit synchsafe size of bytes 6..9 plus its ten-byte header) and a RIFF file (-3: the bytes up to the
// "data" chunk of a WAVE whose "fmt " tag is 0x55) are skipped; an ID3v1 tag (-1) ends the file; anything else (0)
// is searched for the next header (FindSyncHeader), advancing three bytes of the remaining count when there is none.
// A request that cannot be satisfied from this buffer answers PARSE_RETURN_MORE_DATA_NEEDED.
// The header fields are read the way the audio PDB's ENDIAN helpers read them (snd_endian.h): the PDB types the RIFF
// header's fields as byte arrays (Snd9::CHUNK, Snd9::WAVECCHUNK), and the helper keeps the bytes in a buffer the size of
// the source field, which is what gives ARTIST's stack slots (the 4-byte form type and the 2-byte tag share 0x50, the two
// reads of the 8-byte CHUNK take 0x58 and 0x60).
// Not exact (98.7): ARTIST schedules the constant 0x666D7420 ("fmt ") (lis / ori, 0x82B81C50) after the second byte pair
// of the chunk id, ours after the first; everything else (frame, slots, branches, registers) is the same.
rw::core::filesys::Stream::ParseReturnValue mp3ParseStreamerChunk(void* apBuffer, unsigned int auSize, int aiRequestId,
                                                                  void* apState, unsigned int* apuConsumed)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apState);
    const unsigned char* lpData = static_cast<const unsigned char*>(apBuffer);

    if (auSize < 4)
    {
        *apuConsumed = 0;
        return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
    }
    int liResult = parseLayer3(lpData, lpState);
    // ARTIST compares the frame size to auSize with the signed cmpw (0x82B81B3C); every other size test is unsigned.
    if (liResult > 0 && liResult <= static_cast<int>(auSize))
    {
        lpState->fileSizeRemaining -= liResult;
        *apuConsumed = liResult;
        if (lpState->fileSizeRemaining <= 0)
        {
            if (lpState->fileSizeRemaining < 0)
            {
                *apuConsumed = 0;
                lpState->fileSizeRemaining = 0;
            }
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
        }
        return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
    }
    if (liResult == -2)
    {
        unsigned int luSkip = skipID3Tag(lpData);
        if (luSkip < auSize)
        {
            lpState->fileSizeRemaining -= luSkip;
            *apuConsumed = luSkip;
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
        }
    }
    else if (liResult == -3)
    {
        // A RIFF file: the "WAVE" form, then its chunks up to "data".
        if (auSize < 20)
            return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
        // The buffer holds the file's raw header: the audio PDB types its fields as byte arrays (Snd9::WAVECCHUNK,
        // Snd9::CHUNK), and ARTIST 0x82B81BE8 reads the form type from bytes 8..11 of it.
        int liRiffType;
        ENDIAN::PutUB(liRiffType, reinterpret_cast<const WAVECCHUNK*>(lpData)->format);
        if (0x57415645 != liRiffType) // "WAVE"
        {
            *apuConsumed = 0;
            lpState->fileSizeRemaining = 0;
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
        }
        const unsigned char* lpChunk = lpData + 12;
        const unsigned char* lpEnd = lpData + auSize;
        while (lpChunk < lpEnd)
        {
            // ARTIST 0x82B81C40..0x82B81C84: the chunk header's two fields, the id forwards and the size backwards. The
            // 8-byte CHUNK is the source of both reads, so each takes an 8-byte stack slot (0x58, 0x60).
            int liChunkId;
            ENDIAN::PutUB(liChunkId, reinterpret_cast<const CHUNK*>(lpChunk)->id);
            unsigned int luChunkSize;
            // The same CHUNK, read backwards (ARTIST 0x82B81C68..0x82B81C84: bytes 7, 6, 5, 4).
            ENDIAN::PutUL(luChunkSize, reinterpret_cast<const CHUNK*>(lpChunk)->size);
            if (liChunkId == 0x666D7420) // "fmt "
            {
                if (luChunkSize < 16)
                    break;
                // ARTIST 0x82B81CA0: the fmt chunk's AudioFormat (WAVECCHUNK's tail from Subchunk1ID on).
                unsigned short lusFormatTag;
                ENDIAN::PutUL(
                    lusFormatTag,
                    // ARTIST reads the tag at the chunk's byte 8 (0x82B81CA0, 0x82B81CA8).
                    reinterpret_cast<const WAVECCHUNK*>(lpChunk - offsetof(WAVECCHUNK, Subchunk1ID))->AudioFormat);
                if (lusFormatTag != 0x55)
                {
                    *apuConsumed = 0;
                    lpState->fileSizeRemaining = 0;
                    return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
                }
            }
            else if (liChunkId == 0x64617461) // "data"
            {
                lpChunk += 8;
                break;
            }
            lpChunk += luChunkSize + 8;
        }
        if (lpChunk < lpEnd)
        {
            *apuConsumed = lpChunk - lpData;
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
        }
    }
    else if (liResult == -1)
    {
        lpState->fileSizeRemaining = 0;
        *apuConsumed = 0;
        return rw::core::filesys::Stream::PARSE_RETURN_CHUNK_END_REQ;
    }
    else if (liResult == 0)
    {
        const unsigned char* lpSync = FindSyncHeader(lpData, auSize);
        if (lpSync != 0)
        {
            unsigned int luSkip = lpSync - lpData;
            if (luSkip < auSize)
            {
                lpState->resyncAttempts = 0;
                lpState->fileSizeRemaining -= luSkip;
                *apuConsumed = luSkip;
                return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
            }
        }
        else
        {
            lpState->fileSizeRemaining += 3;
            *apuConsumed = 0;
            return rw::core::filesys::Stream::PARSE_RETURN_CHUNK;
        }
    }
    *apuConsumed = 0;
    return rw::core::filesys::Stream::PARSE_RETURN_MORE_DATA_NEEDED;
}

// ARTIST 0x82B81DD8. Stop the voice, give back the stream's chunks (the pre-buffered one and the ten in flight), take the
// state's variable-timer client off the services list (the list's Remove, inlined: 0x82B81E68..0x82B81EB8) and free the
// state. A state that is already stopped is left alone (0x82B81DF8).
Result mp3Stop(void* apState)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apState);
    if (lpState != 0 && lpState->status != STATUS_STOPPED)
    {
        SNDPKTPLAY_stop(lpState->packetHandle);
        SNDPKTPLAY_destroy(lpState->packetHandle);
        if (lpState->pPreBufferChunk != 0)
        {
            lpState->pStream->ReleaseChunk(lpState->pPreBufferChunk);
            lpState->pPreBufferChunk = 0;
        }
        for (int liIndex = 0; liIndex < 10; ++liIndex)
        {
            if (lpState->chunksBeingProcessed[liIndex] != 0)
            {
                lpState->pStream->ReleaseChunk(lpState->chunksBeingProcessed[liIndex]);
                lpState->chunksBeingProcessed[liIndex] = 0;
            }
        }
        lpState->status = STATUS_STOPPED;
        if (lpState->variableTimerClient.pClientFunc != 0)
        {
            Util::RemoveVariableTimerClient(&lpState->variableTimerClient);
            memset(&lpState->variableTimerClient, 0, sizeof(lpState->variableTimerClient));
        }
        SNDMEMI_free(lpState);
    }
    return RESULT_OK;
}

// ARTIST 0x82B73AE0. The position in seconds: the samples played over the sample format's rate (0.0f, 0x82001CC0,
// before the rate is known).
Result mp3GetCurPosInTime(void* apState, float* apfPosition)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apState);
    if (lpState->ssf.samplerate == 0)
        *apfPosition = 0.0f; // 0x82001CC0
    else
        *apfPosition = static_cast<float>(lpState->playSamples) / static_cast<float>(lpState->ssf.samplerate);
    return RESULT_OK;
}

// ARTIST 0x82B73B30. The length in seconds from the file's (or memory image's) size: the frame count, times the
// samples per frame of the stream's MPEG version (3: 1152.0f 0x8215640C, 2: 576.0f 0x820DDC34, else 384.0f
// 0x82156408), over the rate. -1.0f (0x820037C8) while a one-shot player (playMode 1) is neither playing nor paused.
Result mp3GetLengthInTime(void* apState, float* apfLength)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apState);
    if (lpState->ssf.samplerate == 0)
    {
        *apfLength = -1.0f; // 0x820037C8
        return RESULT_ERR_NOTINIT;
    }
    float lfLength;
    if (lpState->playMode == 1 && lpState->status != STATUS_PLAYING && lpState->status != STATUS_PAUSED)
        lfLength = -1.0f; // 0x820037C8
    else
    {
        // 0x82001DA0: 0.5f.
        lfLength = static_cast<float>(lpState->frameBytes) * 0.5f;
        if (lpState->playMode == 1)
            lfLength = static_cast<float>(lpState->fileSize) / lfLength;
        else
            lfLength = static_cast<float>(lpState->memSize) / lfLength;
        if (lpState->version == 3)
            lfLength = lfLength * 1152.0f / static_cast<float>(lpState->ssf.samplerate) * 0.5f; // 0x8215640C
        else if (lpState->version == 2)
            lfLength = lfLength * 576.0f / static_cast<float>(lpState->ssf.samplerate) * 0.5f; // 0x820DDC34
        else
            lfLength = lfLength * 384.0f / static_cast<float>(lpState->ssf.samplerate) * 0.5f; // 0x82156408
    }
    *apfLength = lfLength;
    return RESULT_OK;
}

// ARTIST 0x82B7FC68. The pitch is scaled by 4096.0f (0x821478DC) into SNDpitchmult's 4.12 fixed point.
Result mp3SetPitch(PlayerState* apPlayer, void* apState)
{
    SNDpitchmult(static_cast<MP3STATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->pitch * 4096.0f));
    return RESULT_OK;
}

// ARTIST 0x82B81D68. The dry level is scaled by 127.0f (0x820D6E84) into SNDCTRL_drylevel's integer.
Result mp3SetDry(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_drylevel(static_cast<MP3STATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->dry * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7DC68. The bus's wet level is scaled by 127.0f into SNDfxlevel's integer.
Result mp3SetWet(PlayerState* apPlayer, int aiBus, void* apState)
{
    SNDfxlevel(static_cast<MP3STATE*>(apState)->sHandle, aiBus, SNDI_ftoiround(apPlayer->wet[aiBus] * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7FCD8. Pausing sets the pitch multiplier to zero (the voice stops advancing) and records the state.
Result mp3Pause(void* apState)
{
    SNDpitchmult(static_cast<MP3STATE*>(apState)->sHandle, 0);
    static_cast<MP3STATE*>(apState)->status = STATUS_PAUSED;
    return RESULT_OK;
}

// ARTIST 0x82B7FD18. Resuming re-applies the player's pitch and records the state.
Result mp3Resume(PlayerState* apPlayer, void* apState)
{
    mp3SetPitch(apPlayer, apState);
    static_cast<MP3STATE*>(apState)->status = STATUS_PLAYING;
    return RESULT_OK;
}

// ARTIST 0x82B81EE0. The volume is scaled by 127.0f into SNDvol's integer.
Result mp3SetVolume(PlayerState* apPlayer, void* apState)
{
    SNDvol(static_cast<MP3STATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->volume * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7FD50. The low-pass setting goes to SNDCTRL_lowpass rounded, unscaled.
Result mp3SetLowPass(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_lowpass(static_cast<MP3STATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->lowpass));
    return RESULT_OK;
}

// ARTIST 0x82B81F50. The high-pass setting goes to SNDCTRL_highpass rounded, unscaled.
Result mp3SetHighPass(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_highpass(static_cast<MP3STATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->highpass));
    return RESULT_OK;
}

// ARTIST 0x82B73AD0. The state's status word.
Result mp3GetStatus(void* apState, Status* apStatus)
{
    *apStatus = static_cast<MP3STATE*>(apState)->status;
    return RESULT_OK;
}

// ARTIST 0x82B7FE50. The pitch is scaled by 4096.0f (0x821478DC) into SNDpitchmult's 4.12 fixed point.
Result waveSetPitch(PlayerState* apPlayer, void* apState)
{
    SNDpitchmult(static_cast<WAVESTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->pitch * 4096.0f));
    return RESULT_OK;
}

// ARTIST 0x82B81FB8. The dry level is scaled by 127.0f (0x820D6E84) into SNDCTRL_drylevel's integer.
Result waveSetDry(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_drylevel(static_cast<WAVESTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->dry * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7E110. The bus's wet level is scaled by 127.0f into SNDfxlevel's integer.
Result waveSetWet(PlayerState* apPlayer, int aiBus, void* apState)
{
    SNDfxlevel(static_cast<WAVESTATE*>(apState)->sHandle, aiBus, SNDI_ftoiround(apPlayer->wet[aiBus] * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7FEC0. Pausing sets the pitch multiplier to zero (the voice stops advancing) and records the state.
Result wavePause(void* apState)
{
    SNDpitchmult(static_cast<WAVESTATE*>(apState)->sHandle, 0);
    static_cast<WAVESTATE*>(apState)->status = STATUS_PAUSED;
    return RESULT_OK;
}

// ARTIST 0x82B7FF00. Resuming re-applies the player's pitch and records the state.
Result waveResume(PlayerState* apPlayer, void* apState)
{
    waveSetPitch(apPlayer, apState);
    static_cast<WAVESTATE*>(apState)->status = STATUS_PLAYING;
    return RESULT_OK;
}

// ARTIST 0x82B82138. The volume is scaled by 127.0f into SNDvol's integer.
Result waveSetVolume(PlayerState* apPlayer, void* apState)
{
    SNDvol(static_cast<WAVESTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->volume * 127.0f));
    return RESULT_OK;
}

// ARTIST 0x82B7FF38. The low-pass setting goes to SNDCTRL_lowpass rounded, unscaled.
Result waveSetLowPass(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_lowpass(static_cast<WAVESTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->lowpass));
    return RESULT_OK;
}

// ARTIST 0x82B821A8. The high-pass setting goes to SNDCTRL_highpass rounded, unscaled.
Result waveSetHighPass(PlayerState* apPlayer, void* apState)
{
    SNDCTRL_highpass(static_cast<WAVESTATE*>(apState)->sHandle, SNDI_ftoiround(apPlayer->highpass));
    return RESULT_OK;
}

// ARTIST 0x82B83D50 (the X360 audio PDB's parameters pChunk, pMp3State and the local `sp`). Submit one chunk of the file
// to the packet player as a packet of numframes frames (a continuation of the stream); the first chunk starts the
// packet stream (SNDPKTPLAY_start) with each leg's default azimuth (gAzimuthSpacingsLut, 0x8214B360, shifted into the
// 16-bit azimuth) and is no continuation. No debug information covers the library.
void mp3FileSubmitChunk(ChunkInfo* apChunk, MP3STATE* apState)
{
    const unsigned int luChunkSize = apChunk->muSize;
    SNDPACKET lPacket = {};
    lPacket.continuation = 1;
    lPacket.psamples[0] = apChunk->mpData;
    lPacket.numframes = apState->numframes;
    if (apState->sHandle == -1)
    {
        const u8* lpRow = gAzimuthSpacingsLut[apState->ssf.channels - 1];
        for (s32 i = 0; i < apState->ssf.channels; ++i)
            apState->ssa.azimuth[i] = lpRow[i] << 8;
        apState->sHandle = SNDPKTPLAY_start(apState->packetHandle, &apState->ssf, &apState->ssa, &apState->spo);
        lPacket.continuation = 0;
    }
    SNDPKTPLAY_submit(apState->packetHandle, &lPacket);
    apState->submittedPackets += 1;
    apState->playSamples += lPacket.numframes;
    apState->submitPosition += luChunkSize;
}

// ARTIST 0x82B83E50 (the X360 audio PDB's parameter pMp3State). Keep up to ten chunks in flight: for each free slot take
// the next chunk from the stream, drop it when its header is one of the error codes ValidateChunkHeader returns
// (-3 .. 0), otherwise parse the frame header into the state (asking the stream whether it is at its end when the frame
// does not cover the chunk) and submit it under the system lock. Stops when the stream has nothing more to give or ten
// packets are submitted.
void SubmitAllPendingChunks(MP3STATE* apState)
{
    for (s32 i = 0; i < 10; ++i)
    {
        if (!apState->pStream->Gettable())
            return;
        if (apState->submittedPackets >= 10)
            return;
        if (apState->chunksBeingProcessed[i] == 0)
        {
            ChunkInfo* lpChunk = apState->pStream->GetChunk();
            const unsigned char* lpData = static_cast<const unsigned char*>(lpChunk->mpData);
            const int liResult = ValidateChunkHeader((((((lpData[0] << 8) + lpData[1]) << 8) + lpData[2]) << 8) + lpData[3]);
            if (liResult >= -3 && liResult <= 0)
            {
                apState->pStream->ReleaseChunk(lpChunk);
                lpChunk = 0;
            }
            if (lpChunk)
            {
                if (parseLayer3(static_cast<const unsigned char*>(lpChunk->mpData), apState) != static_cast<int>(lpChunk->muSize))
                    apState->pStream->IsEndOfStream();
                apState->chunksBeingProcessed[i] = lpChunk;
                rw::audio::core::System::GetInstance()->Lock();
                mp3FileSubmitChunk(apState->chunksBeingProcessed[i], apState);
                rw::audio::core::System::GetInstance()->Unlock();
            }
        }
    }
}

// ARTIST 0x82B83F50, the variable-timer client of an MP3 player (mp3PlayFile registers it, 0x82B8405C): while the stream
// can give a chunk and fewer than ten packets are in flight, top the player up. No debug information covers the library.
// PROVISIONAL NAME: no audio PDB / MAP / DWARF name found for this callback; ARTIST 0x82B83F50.
void mp3VariableTimerCallback(void* apUser)
{
    MP3STATE* lpState = static_cast<MP3STATE*>(apUser);
    if (lpState != 0)
    {
        if (lpState->pStream->Gettable() && lpState->submittedPackets < 10)
            SubmitAllPendingChunks(lpState);
    }
}

// ARTIST 0x82B83FA8 (the X360 audio PDB's parameters pPlayerState, pMem, memSize, pStream, pSizeParsed, fileSize; the
// fourth argument, a `char*`, is unused). Create the player of an MP3 file: the state (0x2FC bytes allocated under the
// system lock, the state itself is 0x104), the packet channel (a 0x1F8-byte ring behind the state), the variable-timer
// client that keeps the chunks coming, and the play options and sample attributes from the player's settings. The size
// the caller passes is -1 when unknown: the stream is asked. Returns the state.
void* mp3PlayFile(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize, char*, StreamHandle* apStream,
                  unsigned int* apSizeParsed, int aiFileSize)
{
    rw::audio::core::System::GetInstance()->Lock();
    MP3STATE* lpState = static_cast<MP3STATE*>(
        SNDMEMI_alloc("MP3 Player Instance", sizeof(MP3STATE) + SNDPKTPLAY_overhead(11))); // 0x8214B44C
    rw::audio::core::System::GetInstance()->Unlock();
    lpState->pPlayerState = apPlayerState;
    lpState->pMem = apMem;
    lpState->memSize = aiMemSize;
    lpState->fileSize = aiFileSize;
    lpState->pStream = apStream;
    lpState->submitPosition = 0;
    lpState->submittedPackets = 0;
    lpState->numPrebuffered = 0;
    lpState->pPreBufferChunk = 0;
    lpState->playSamples = 0;
    lpState->status = STATUS_PLAYING;
    lpState->resyncAttempts = 0;
    for (int liIndex = 0; liIndex < 10; ++liIndex)
        lpState->chunksBeingProcessed[liIndex] = 0;
    lpState->variableTimerClient.pClientData = lpState;
    lpState->variableTimerClient.pClientFunc = mp3VariableTimerCallback;
    Util::AddVariableTimerClient(&lpState->variableTimerClient);
    lpState->packetHandle = SNDPKTPLAY_create(mp3FilePacketRelease, 0, lpState, lpState + 1, SNDPKTPLAY_overhead(11));
    lpState->playMode = 1;
    if (lpState->fileSize == -1)
        lpState->fileSize = static_cast<int>(apStream->GetFileSize());
    lpState->fileSizeRemaining = lpState->fileSize;
    SNDplaysetdef(&lpState->spo);
    SND_attrsetdef(&lpState->ssa);
    lpState->ssa.fxlevel0 = 0x7F;
    lpState->ssf.samplerep = 16;
    // 0x820D6E84: 127.0f (loaded at 0x82B84128).
    lpState->spo.vol = SNDI_ftoiround(lpState->pPlayerState->volume * 127.0f);
    // 0x821478DC: 4096.0f (loaded at 0x82B84174).
    lpState->spo.pitchmult = SNDI_ftoiround(lpState->pPlayerState->pitch * 4096.0f);
    // 0x820D6E84: 127.0f.
    lpState->spo.drylevel = SNDI_ftoiround(lpState->pPlayerState->dry * 127.0f);
    lpState->spo.lowpasscutoff = SNDI_ftoiround(lpState->pPlayerState->lowpass);
    lpState->spo.highpasscutoff = SNDI_ftoiround(lpState->pPlayerState->highpass);
    // 0x820D6E84: 127.0f.
    lpState->spo.fxlevel0 = SNDI_ftoiround(lpState->pPlayerState->wet[0] * 127.0f);
    lpState->sHandle = -1;
    lpState->fileOffset = lpState->submitPosition;
    lpState->fileSizeRemaining = lpState->fileSize - lpState->submitPosition;
    *apSizeParsed = lpState->submitPosition;
    return lpState;
}

// ARTIST 0x82B83860 (the X360 audio PDB's parameters pPlayerState, pMem, memSize and locals sp, riffType, chunkSize,
// chunkId, formatTag). Play an MP3 held in memory: the state (0x2DC bytes, no timer client), the packet player over the
// state's tail, then a walk to the first frame (parseLayer3's answer picks the arm: a RIFF wrapper is searched for its
// "data" chunk, an ID3v2 tag skipped, anything unparseable resynchronised with FindSyncHeader, a failure ends the
// playback), the player's settings in the SND API's integers and ten packets of one frame each.
void* mp3PlayMem(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize)
{
    SNDPACKET lPacket = {};
    // One size for the allocation and the packet channel, kept in a register: the audio PDB lists no such local, the name is ours (0x82B838A0 and 0x82B838BC).
    int liPacketSize = SNDPKTPLAY_overhead(10);
    MP3STATE* lpState = static_cast<MP3STATE*>(
        SNDMEMI_alloc("MP3 Player Instance", sizeof(MP3STATE) + liPacketSize)); // 0x8214B438
    lpState->packetHandle = SNDPKTPLAY_create(mp3MemPacketRelease, 0, lpState, lpState + 1, liPacketSize);
    SNDplaysetdef(&lpState->spo);
    SND_attrsetdef(&lpState->ssa);
    lpState->pPlayerState = apPlayerState;
    lpState->submitPosition = 0;
    lpState->playSamples = 0;
    lpState->pMem = apMem;
    lpState->memSize = aiMemSize;
    lpState->status = STATUS_PLAYING;
    lpState->playMode = 0;
    lpState->pPreBufferChunk = 0;
    lpState->numPrebuffered = 0;
    for (int liIndex = 0; liIndex < 10; ++liIndex)
        lpState->chunksBeingProcessed[liIndex] = 0;
    lpState->variableTimerClient.pClientFunc = 0;
    const unsigned char* lpData = apMem;
    int liResult = parseLayer3(lpData, lpState);
    bool lbDone = false;
    do
    {
        switch (liResult)
        {
        case 0:
            lpData = FindSyncHeader(lpData, lpState->memSize - (lpData - lpState->pMem));
            if (lpData == 0)
            {
                lpState->submitPosition = lpState->memSize;
                lpState->status = STATUS_OVER;
                return lpState;
            }
            lpState->submitPosition = lpData - lpState->pMem;
            // fall through: a frame was found
        default:
            lbDone = true;
            break;
        case -2:
        {
            // An ID3v2 tag: the 28-bit synchsafe size of bytes 6..9 plus its ten-byte header.
            unsigned int luSkip = skipID3Tag(lpData);
            lpState->submitPosition += luSkip;
            lpData += luSkip;
            parseLayer3(lpData, lpState);
            break;
        }
        case -3:
        {
            // A RIFF file: the "WAVE" form, then its chunks up to "data" (the same walk as mp3ParseStreamerChunk). Here the
            // form type takes an 8-byte stack slot (0x58, with the chunk reads at 0x60 / 0x68; the format tag and the
            // rounding results share 0x50), which an 8-byte source gives: the CHUNK-sized unit that follows the RIFF
            // header's own id and size (bytes 8..15; ARTIST reads bytes 8..11, 0x82B83A00..0x82B83A24).
            int liRiffType;
            ENDIAN::PutUB(liRiffType, reinterpret_cast<const CHUNK*>(lpData)[1]);
            if (0x57415645 != liRiffType) // "WAVE"
            {
                lpState->submitPosition = lpState->memSize;
                lpState->status = STATUS_OVER;
                return lpState;
            }
            lpData += 12;
            const unsigned char* lpEnd = apMem + aiMemSize;
            while (lpData < lpEnd)
            {
                // ARTIST 0x82B83A3C..0x82B83A80: the chunk header's id forwards and size backwards (8-byte CHUNK source).
                int liChunkId;
                ENDIAN::PutUB(liChunkId, reinterpret_cast<const CHUNK*>(lpData)->id);
                unsigned int luChunkSize;
                // The same CHUNK, read backwards (ARTIST 0x82B83A64..0x82B83A80: bytes 7, 6, 5, 4).
                ENDIAN::PutUL(luChunkSize, reinterpret_cast<const CHUNK*>(lpData)->size);
                if (liChunkId == 0x666D7420) // "fmt "
                {
                    if (luChunkSize < 16)
                        break;
                    unsigned short lusFormatTag;
                    // ARTIST 0x82B83A9C: the fmt chunk's AudioFormat (WAVECCHUNK's tail from Subchunk1ID on).
                    ENDIAN::PutUL(
                        lusFormatTag,
                        // The tag sits at the chunk's byte 8 (ARTIST 0x82B83A9C, 0x82B83AA4).
                        reinterpret_cast<const WAVECCHUNK*>(lpData - offsetof(WAVECCHUNK, Subchunk1ID))->AudioFormat);
                    if (lusFormatTag != 0x55)
                    {
                        lpState->submitPosition = lpState->memSize;
                        lpState->status = STATUS_OVER;
                        return lpState;
                    }
                }
                else if (liChunkId == 0x64617461) // "data"
                {
                    lpData += 8;
                    break;
                }
                lpData += luChunkSize + 8;
            }
            lpState->submitPosition += lpData - apMem;
            parseLayer3(lpData, lpState);
            break;
        }
        case -1:
            lpState->submitPosition = lpState->memSize;
            lpState->status = STATUS_OVER;
            return lpState;
        }
        liResult = parseLayer3(lpData, lpState);
    } while (!lbDone);
    lpState->ssa.fxlevel0 = 0x7F;
    lpState->ssf.samplerep = 16;
    // 0x820D6E84: 127.0f (loaded at 0x82B83B3C).
    lpState->spo.vol = SNDI_ftoiround(lpState->pPlayerState->volume * 127.0f);
    // 0x821478DC: 4096.0f (loaded at 0x82B83B88).
    lpState->spo.pitchmult = SNDI_ftoiround(lpState->pPlayerState->pitch * 4096.0f);
    // 0x820D6E84: 127.0f.
    lpState->spo.drylevel = SNDI_ftoiround(lpState->pPlayerState->dry * 127.0f);
    lpState->spo.lowpasscutoff = SNDI_ftoiround(lpState->pPlayerState->lowpass);
    lpState->spo.highpasscutoff = SNDI_ftoiround(lpState->pPlayerState->highpass);
    // 0x820D6E84: 127.0f.
    lpState->spo.fxlevel0 = SNDI_ftoiround(lpState->pPlayerState->wet[0] * 127.0f);
    // The default azimuth of each leg (as mp3FileSubmitChunk does for the first chunk of a file).
    const u8* lpRow = gAzimuthSpacingsLut[lpState->ssf.channels - 1];
    for (s32 i = 0; i < lpState->ssf.channels; ++i)
        lpState->ssa.azimuth[i] = lpRow[i] << 8;
    lpState->sHandle = SNDPKTPLAY_start(lpState->packetHandle, &lpState->ssf, &lpState->ssa, &lpState->spo);
    for (int liIndex = 0; liIndex < 10; ++liIndex)
    {
        unsigned char* lpFrame = apMem + lpState->submitPosition;
        int liFrameBytes = parseLayer3(lpFrame, lpState);
        lPacket.numframes = lpState->numframes;
        lPacket.continuation = liIndex > 0;
        lPacket.psamples[0] = lpFrame;
        SNDPKTPLAY_submit(lpState->packetHandle, &lPacket);
        lpState->submitPosition += liFrameBytes;
    }
    return lpState;
}

// ARTIST 0x82B84868 (the X360 audio PDB's parameters pPlayerState, pMem, memSize and locals sp, pDstBuf, sampleRate,
// sampleSize, numChannels, numSampleFrames). Play a WAV held in memory (the buffer starts at the "fmt " chunk's
// neighbourhood: findchunk searches memSize start positions): the state (0x314 bytes), the packet player over its
// tail (0x218 bytes), the default play options, the format fields of the "fmt " chunk and the length of the "data" chunk
// (each read through ENDIAN, a local slot first and the state's field after), the decode buffers (one 0x4000-byte
// block cut into four), a decoder object for the sample size (one byte: CUnSign8IntDecS16, two: CSign16IntDecS16, three:
// CSign24IntDecS16) and four packets of one chunk each.
void* wavePlayMem(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize)
{
    SNDPACKET lPacket;
    short* lapDstBuf[6];
    unsigned long lulSampleRate;
    unsigned short lusSampleSize;
    short lsNumChannels;
    unsigned long lulNumSampleFrames;
    // One size for the allocation and the packet channel, kept in a register: the audio PDB lists no such local, the name is ours (0x82B84894 and 0x82B848B4).
    int liPacketSize = SNDPKTPLAY_overhead(12);
    WAVESTATE* lpState = static_cast<WAVESTATE*>(
        SNDMEMI_alloc("WAVE Player Instance", sizeof(WAVESTATE) + liPacketSize)); // 0x8214B494
    lpState->pPlayerState = apPlayerState;
    lpState->submitPosition = 0;
    lpState->playPosition = 0;
    lpState->playSamples = 0;
    lpState->memSize = aiMemSize;
    lpState->status = STATUS_PLAYING;
    lpState->playMode = 0;
    lpState->numSampleFrames = 0;
    lpState->sampleRate = 0;
    lpState->numChannels = 0;
    lpState->sampleSize = 0;
    lpState->submittedPackets = 0;
    lpState->numPreBuffered = 0;
    lpState->pPreBufferChunk = 0;
    lpState->fileSizeRemaining = aiMemSize;
    lpState->firstFrame = 1;
    lpState->pStream = 0;
    lpState->packetHandle = SNDPKTPLAY_create(waveMemPacketRelease, 0, lpState, lpState + 1, liPacketSize);
    SNDplaysetdef(&lpState->spo);
    SND_attrsetdef(&lpState->ssa);
    // The X360 audio PDB declares findchunk(char* pMem, unsigned findid, int memsize); the player's buffer is `unsigned char*` (call at ARTIST 0x82B84970 / 0x82B84404).
    char* lpFmt = findchunk(reinterpret_cast<char*>(apMem), 0x666D7420, aiMemSize); // "fmt "
    // The "fmt " chunk is read as the tail of the PDB's WAVECCHUNK from Subchunk1ID: NumChannels at +0xA, ARTIST 0x82B84980 / 0x82B84990.
    Util::MemCpy(&lsNumChannels, reinterpret_cast<const WAVECCHUNK*>(lpFmt - offsetof(WAVECCHUNK, Subchunk1ID))->NumChannels, sizeof(lsNumChannels));
    // The "fmt " chunk is read as the tail of the PDB's WAVECCHUNK from Subchunk1ID: SampleRate at +0xC, ARTIST 0x82B84974..0x82B84998.
    Util::MemCpy(&lulSampleRate, reinterpret_cast<const WAVECCHUNK*>(lpFmt - offsetof(WAVECCHUNK, Subchunk1ID))->SampleRate, sizeof(lulSampleRate));
    // The "fmt " chunk is read as the tail of the PDB's WAVECCHUNK from Subchunk1ID: BlockAlign at +0x14, ARTIST 0x82B849A4 / 0x82B849AC.
    Util::MemCpy(&lusSampleSize, reinterpret_cast<const WAVECCHUNK*>(lpFmt - offsetof(WAVECCHUNK, Subchunk1ID))->BlockAlign, sizeof(lusSampleSize));
    ENDIAN::PutUL(lpState->numChannels, lsNumChannels);
    ENDIAN::PutUL(lpState->sampleRate, lulSampleRate);
    ENDIAN::PutUL(lpState->sampleSize, lusSampleSize);
    lpState->ssf.samplerate = lpState->sampleRate;
    lpState->ssf.channels = lpState->numChannels;
    lpState->ssf.samplerep = 7;
    lpState->ssa.fxlevel0 = 0x7F;
    lpState->sampleSize = lpState->sampleSize / lpState->numChannels;
    // 0x820D6E84: 127.0f (loaded at 0x82B84A58).
    lpState->spo.vol = SNDI_ftoiround(lpState->pPlayerState->volume * 127.0f);
    // 0x821478DC: 4096.0f (loaded at 0x82B84AA4).
    lpState->spo.pitchmult = SNDI_ftoiround(lpState->pPlayerState->pitch * 4096.0f);
    // 0x820D6E84: 127.0f.
    lpState->spo.drylevel = SNDI_ftoiround(lpState->pPlayerState->dry * 127.0f);
    lpState->spo.lowpasscutoff = SNDI_ftoiround(lpState->pPlayerState->lowpass);
    lpState->spo.highpasscutoff = SNDI_ftoiround(lpState->pPlayerState->highpass);
    // 0x820D6E84: 127.0f.
    lpState->spo.fxlevel0 = SNDI_ftoiround(lpState->pPlayerState->wet[0] * 127.0f);
    // The default azimuth of each leg (as mp3PlayMem does).
    const u8* lpRow = gAzimuthSpacingsLut[lpState->ssf.channels - 1];
    for (s32 i = 0; i < lpState->ssf.channels; ++i)
        lpState->ssa.azimuth[i] = lpRow[i] << 8;
    lpState->sHandle = SNDPKTPLAY_start(lpState->packetHandle, &lpState->ssf, &lpState->ssa, &lpState->spo);
    // As above (the PDB's findchunk takes `char*`; call at ARTIST 0x82B84BFC / 0x82B8469C).
    char* lpData = findchunk(reinterpret_cast<char*>(apMem), 0x64617461, aiMemSize); // "data"
    // The data chunk's size is CHUNK::size, the four bytes after its id (ARTIST lbz 4..7(r3) at 0x82B84C00..0x82B84C14).
    Util::MemCpy(&lulNumSampleFrames, reinterpret_cast<const CHUNK*>(lpData)->size, sizeof(lulNumSampleFrames));
    ENDIAN::PutUL(lpState->numSampleFrames, lulNumSampleFrames);
    // pMem is `unsigned char*` (PDB WAVESTATE) and findchunk returns `char*`; the samples start after the chunk's eight-byte
    // header (ARTIST addi r10,r3,8 at 0x82B84C10 / 0x82B846B0).
    lpState->pMem = reinterpret_cast<unsigned char*>(lpData + 8);
    lpState->numSampleFrames = lpState->numSampleFrames / (lpState->numChannels * lpState->sampleSize);
    lpState->pCodaBuffer[0] = static_cast<unsigned char*>(
        SNDMEMI_alloc("Wave Player decode buffers", 0x4000)); // 0x8214B4AC
    for (int liIndex = 0; liIndex < 4; ++liIndex)
    {
        lpState->pCodaBuffer[liIndex] = &lpState->pCodaBuffer[0][liIndex * 0x1000];
        lpState->codaBufferStatus[liIndex] = CODA_BUFFER_READY;
        lpState->pChunkBeingProcessed[liIndex] = 0;
    }
    lpState->streamerChunkSize = lpState->sampleSize << 11;
    if (lpState->sampleSize == 1)
        lpState->pDecoder = new Snd::CUnSign8IntDecS16;
    else if (lpState->sampleSize == 2)
        lpState->pDecoder = new Snd::CSign16IntDecS16;
    else if (lpState->sampleSize == 3)
        lpState->pDecoder = new Snd::CSign24IntDecS16;
    lpState->pDecoder->SetState(&lpState->numChannels);
    lpState->fileSizeRemaining = lpState->numChannels * lpState->sampleSize * lpState->numSampleFrames;
    for (int liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (lpState->submitPosition < lpState->memSize)
        {
            unsigned long lulBytes;
            if (lpState->sampleSize > 1)
                lulBytes = lpState->streamerChunkSize;
            else
                lulBytes = lpState->streamerChunkSize / lpState->sampleSize;
            if (lulBytes > lpState->fileSizeRemaining)
                lulBytes = lpState->fileSizeRemaining;
            unsigned long lulFrames = lulBytes / (lpState->numChannels * lpState->sampleSize);
            lpState->pDecoder->Feed(lpState->pMem, lulBytes, lulFrames);
            unsigned char* lpBuffer = lpState->pCodaBuffer[liIndex];
            for (int liChannel = 0; liChannel < lpState->numChannels; ++liChannel)
            {
                // The decode buffer is a byte block (PDB pCodaBuffer `unsigned char*[4]`); each channel's s16 samples fill a slice of it
                // (PDB pDstBuf `short*[6]`; ARTIST adds the slice offset to the buffer at 0x82B84E50, stores it at 0x82B84E58).
                lapDstBuf[liChannel] = reinterpret_cast<short*>(
                    lpBuffer + (0x4000 / (lpState->numChannels * 4)) * liChannel);
                lPacket.psamples[liChannel] = lapDstBuf[liChannel];
            }
            lpState->pDecoder->Decode(lapDstBuf, lulFrames);
            lPacket.numframes = lulFrames;
            lPacket.continuation = liIndex > 0;
            SNDPKTPLAY_submit(lpState->packetHandle, &lPacket);
            lpState->submittedPackets += 1;
            lpState->playPosition += lulBytes;
            lpState->playSamples += lulFrames;
            lpState->submitPosition += lulBytes;
            lpState->pMem += lulBytes;
            lpState->fileSizeRemaining -= lulBytes;
        }
    }
    return lpState;
}

// ARTIST 0x82B84290 (the X360 audio PDB's parameters pPlayerState, pMem, memSize, an unused `char*`, pStream, parsedSize,
// fileSize and locals sampleRate, sampleSize, numChannels, fileSizeRemaining; the fileSize argument is not read). Play a WAV
// file through the stream: the same state and "fmt " / "data" reading as wavePlayMem over the first buffer the caller holds
// (memSize bytes at pMem), the allocations made under the system lock, the decoder created under it for sample sizes two and
// three (the one-byte format needs none here), the "data" chunk's size kept in the state's fileSizeRemaining and the
// offset of the first sample returned in *parsedSize, then up to four chunks of the buffer handed to the packet player
// (GP_WAVE_submitPacketData) while more than a chunk of it is left.
void* wavePlayFile(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize, char*, StreamHandle* apStream,
                   unsigned int* apSizeParsed, int aiFileSize)
{
    unsigned long lulSampleRate;
    unsigned short lusSampleSize;
    short lsNumChannels;
    unsigned long lulFileSizeRemaining;
    int liIndex;
    rw::audio::core::System::GetInstance()->Lock();
    WAVESTATE* lpState = static_cast<WAVESTATE*>(
        SNDMEMI_alloc("WAVE Player Instance", sizeof(WAVESTATE) + SNDPKTPLAY_overhead(12))); // 0x8214B460
    rw::audio::core::System::GetInstance()->Unlock();
    lpState->pPlayerState = apPlayerState;
    lpState->pStream = apStream;
    lpState->pMem = apMem;
    lpState->memSize = aiMemSize;
    lpState->submitPosition = 0;
    lpState->playPosition = 0;
    lpState->playSamples = 0;
    lpState->status = STATUS_PLAYING;
    lpState->numSampleFrames = 0;
    lpState->sampleRate = 0;
    lpState->numChannels = 0;
    lpState->sampleSize = 0;
    lpState->submittedPackets = 0;
    lpState->numPreBuffered = 0;
    lpState->pPreBufferChunk = 0;
    lpState->streamerChunkSize = 0;
    SNDplaysetdef(&lpState->spo);
    SND_attrsetdef(&lpState->ssa);
    rw::audio::core::System::GetInstance()->Lock();
    lpState->pCodaBuffer[0] = static_cast<unsigned char*>(
        SNDMEMI_alloc("Wave Player decode buffers", 0x4000)); // 0x8214B478
    rw::audio::core::System::GetInstance()->Unlock();
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        lpState->pCodaBuffer[liIndex] = lpState->pCodaBuffer[0] + liIndex * 0x1000;
        lpState->codaBufferStatus[liIndex] = CODA_BUFFER_READY;
        lpState->pChunkBeingProcessed[liIndex] = 0;
    }
    lpState->packetHandle = SNDPKTPLAY_create(waveFilePacketRelease, 0, lpState, lpState + 1, SNDPKTPLAY_overhead(12));
    // The X360 audio PDB declares findchunk(char* pMem, unsigned findid, int memsize); the player's buffer is `unsigned char*` (call at ARTIST 0x82B84970 / 0x82B84404).
    char* lpFmt = findchunk(reinterpret_cast<char*>(apMem), 0x666D7420, aiMemSize); // "fmt "
    // The "fmt " chunk is read as the tail of the PDB's WAVECCHUNK from Subchunk1ID: NumChannels at +0xA, ARTIST 0x82B84980 / 0x82B84990.
    Util::MemCpy(&lsNumChannels, reinterpret_cast<const WAVECCHUNK*>(lpFmt - offsetof(WAVECCHUNK, Subchunk1ID))->NumChannels, sizeof(lsNumChannels));
    // The "fmt " chunk is read as the tail of the PDB's WAVECCHUNK from Subchunk1ID: SampleRate at +0xC, ARTIST 0x82B84974..0x82B84998.
    Util::MemCpy(&lulSampleRate, reinterpret_cast<const WAVECCHUNK*>(lpFmt - offsetof(WAVECCHUNK, Subchunk1ID))->SampleRate, sizeof(lulSampleRate));
    // The "fmt " chunk is read as the tail of the PDB's WAVECCHUNK from Subchunk1ID: BlockAlign at +0x14, ARTIST 0x82B849A4 / 0x82B849AC.
    Util::MemCpy(&lusSampleSize, reinterpret_cast<const WAVECCHUNK*>(lpFmt - offsetof(WAVECCHUNK, Subchunk1ID))->BlockAlign, sizeof(lusSampleSize));
    ENDIAN::PutUL(lpState->numChannels, lsNumChannels);
    ENDIAN::PutUL(lpState->sampleRate, lulSampleRate);
    ENDIAN::PutUL(lpState->sampleSize, lusSampleSize);
    lpState->ssf.samplerate = lpState->sampleRate;
    lpState->ssf.channels = lpState->numChannels;
    lpState->ssf.samplerep = 7;
    lpState->ssa.fxlevel0 = 0x7F;
    lpState->sampleSize = lpState->sampleSize / lpState->numChannels;
    // 0x820D6E84: 127.0f (loaded at 0x82B844E4).
    lpState->spo.vol = SNDI_ftoiround(lpState->pPlayerState->volume * 127.0f);
    // 0x821478DC: 4096.0f (loaded at 0x82B84534).
    lpState->spo.pitchmult = SNDI_ftoiround(lpState->pPlayerState->pitch * 4096.0f);
    // 0x820D6E84: 127.0f.
    lpState->spo.drylevel = SNDI_ftoiround(lpState->pPlayerState->dry * 127.0f);
    lpState->spo.lowpasscutoff = SNDI_ftoiround(lpState->pPlayerState->lowpass);
    lpState->spo.highpasscutoff = SNDI_ftoiround(lpState->pPlayerState->highpass);
    // 0x820D6E84: 127.0f.
    lpState->spo.fxlevel0 = SNDI_ftoiround(lpState->pPlayerState->wet[0] * 127.0f);
    // The default azimuth of each leg (as mp3PlayFile does).
    const u8* lpRow = gAzimuthSpacingsLut[lpState->ssf.channels - 1];
    for (liIndex = 0; liIndex < lpState->ssf.channels; ++liIndex)
        lpState->ssa.azimuth[liIndex] = lpRow[liIndex] << 8;
    rw::audio::core::System::GetInstance()->Lock();
    lpState->sHandle = SNDPKTPLAY_start(lpState->packetHandle, &lpState->ssf, &lpState->ssa, &lpState->spo);
    rw::audio::core::System::GetInstance()->Unlock();
    // As above (the PDB's findchunk takes `char*`; call at ARTIST 0x82B84BFC / 0x82B8469C).
    char* lpData = findchunk(reinterpret_cast<char*>(apMem), 0x64617461, aiMemSize); // "data"
    // The data chunk's size is CHUNK::size, the four bytes after its id (ARTIST lbz 4..7(r3) at 0x82B846A0..0x82B846B4).
    Util::MemCpy(&lulFileSizeRemaining, reinterpret_cast<const CHUNK*>(lpData)->size, sizeof(lulFileSizeRemaining));
    ENDIAN::PutUL(lpState->fileSizeRemaining, lulFileSizeRemaining);
    // pMem is `unsigned char*` (PDB WAVESTATE) and findchunk returns `char*`; the samples start after the chunk's eight-byte
    // header (ARTIST addi r10,r3,8 at 0x82B84C10 / 0x82B846B0).
    lpState->pMem = reinterpret_cast<unsigned char*>(lpData + 8);
    lpState->numSampleFrames = lpState->fileSizeRemaining / (lpState->numChannels * lpState->sampleSize);
    *apSizeParsed = lpState->pMem - apMem;
    lpState->streamerChunkSize = lpState->sampleSize << 11;
    if (lpState->sampleSize != 1)
    {
        rw::audio::core::System::GetInstance()->Lock();
        if (lpState->sampleSize == 2)
            lpState->pDecoder = new Snd::CSign16IntDecS16;
        else if (lpState->sampleSize == 3)
            lpState->pDecoder = new Snd::CSign24IntDecS16;
        rw::audio::core::System::GetInstance()->Unlock();
    }
    lpState->pDecoder->SetState(&lpState->numChannels);
    lpState->playMode = 1;
    lpState->firstFrame = 1;
    for (liIndex = 0; liIndex < 4 && static_cast<unsigned int>(aiMemSize - *apSizeParsed) > lpState->streamerChunkSize;
         ++liIndex)
    {
        GP_WAVE_submitPacketData(lpState, lpState->pMem, lpState->streamerChunkSize, liIndex, liIndex > 0);
        *apSizeParsed += lpState->streamerChunkSize;
        lpState->numPreBuffered += 1;
        lpState->pMem += lpState->streamerChunkSize;
        lpState->fileSizeRemaining -= lpState->streamerChunkSize;
    }
    lpState->status = STATUS_PLAYING;
    return lpState;
}

// The X360 audio PDB's Snd9::ReadIeeeExtendedHighLow(char*) (flagged inlined, returns float): the AIFF sample rate, a ten-byte
// extended number, copied to a local and converted (ARTIST's second memcpy and the call at 0x82B83318..0x82B83330).
inline float ReadIeeeExtendedHighLow(char* apBytes)
{
    char lacBytes[10];
    Util::MemCpy(lacBytes, apBytes, sizeof(lacBytes));
    return static_cast<float>(ConvertFromIeeeExtended(lacBytes));
}

// ARTIST 0x82B83160 (the X360 audio PDB's parameters pPlayerState, pMem, memSize and locals sampleRate (a ten-byte array), sp,
// pDstBuf, numSampleFrames, sampleSize, numChannels). Play an AIFF held in memory: wavePlayMem's counterpart. The "COMM"
// chunk gives the big-endian channel count, frame count, sample size (in bits: clamped to a byte count of one to four) and
// the extended sample rate; the "SSND" chunk's samples start sixteen bytes in. The decoders are the signed 8-bit, big-endian
// 16-bit and 24-bit ones.
void* aiffPlayMem(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize)
{
    SNDPACKET lPacket;
    short* lapDstBuf[6];
    char lacSampleRate[10];
    unsigned int luNumSampleFrames;
    short lsSampleSize;
    short lsNumChannels;
    // One size for the allocation and the packet channel, kept in a register: the audio PDB lists no such local, the name is ours (0x82B83190 and 0x82B831B0).
    int liPacketSize = SNDPKTPLAY_overhead(12);
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(
        SNDMEMI_alloc("AIFF Player Instance", sizeof(AIFFSTATE) + liPacketSize)); // 0x8214B3FC
    lpState->pPlayerState = apPlayerState;
    lpState->submitPosition = 0;
    lpState->playPosition = 0;
    lpState->playSamples = 0;
    lpState->memSize = aiMemSize;
    lpState->status = STATUS_PLAYING;
    lpState->playMode = 0;
    lpState->numSampleFrames = 0;
    lpState->sampleRate = 0.0f;
    lpState->numChannels = 0;
    lpState->sampleSize = 0;
    lpState->submittedPackets = 0;
    lpState->fileSizeRemaining = aiMemSize;
    lpState->bFirstFrame = 1;
    lpState->pStream = 0;
    lpState->pPreBufferChunk = 0;
    lpState->numPreBuffered = 0;
    lpState->packetHandle = SNDPKTPLAY_create(aiffMemPacketRelease, 0, lpState, lpState + 1, liPacketSize);
    SNDplaysetdef(&lpState->spo);
    SND_attrsetdef(&lpState->ssa);
    // The X360 audio PDB declares findchunk(char* pMem, unsigned findid, int memsize); the player's buffer is `unsigned char*`
    // (call at ARTIST 0x82B83274).
    AIFFCOMMCHUNK* lpComm = reinterpret_cast<AIFFCOMMCHUNK*>(findchunk(reinterpret_cast<char*>(apMem), 0x434F4D4D, aiMemSize)); // "COMM"
    Util::MemCpy(&lsNumChannels, lpComm->numChannels, sizeof(lsNumChannels));
    Util::MemCpy(&luNumSampleFrames, lpComm->numSampleFrames, sizeof(luNumSampleFrames));
    Util::MemCpy(&lsSampleSize, lpComm->sampleSize, sizeof(lsSampleSize));
    ENDIAN::PutUB(lpState->numChannels, lsNumChannels);
    ENDIAN::PutUB(lpState->numSampleFrames, luNumSampleFrames);
    ENDIAN::PutUB(lpState->sampleSize, lsSampleSize);
    Util::MemCpy(lacSampleRate, lpComm->sampleRate, sizeof(lacSampleRate));
    lpState->sampleRate = ReadIeeeExtendedHighLow(lacSampleRate);
    if (lpState->sampleSize >= 1 && lpState->sampleSize <= 8)
        lpState->sampleSize = 1;
    if (lpState->sampleSize > 8 && lpState->sampleSize <= 16)
        lpState->sampleSize = 2;
    if (lpState->sampleSize > 16 && lpState->sampleSize <= 24)
        lpState->sampleSize = 3;
    if (lpState->sampleSize > 24 && lpState->sampleSize <= 32)
        lpState->sampleSize = 4;
    lpState->ssa.fxlevel0 = 0x7F;
    lpState->ssf.channels = lpState->numChannels;
    lpState->ssf.samplerep = 7;
    lpState->ssf.samplerate = static_cast<unsigned short>(lpState->sampleRate);
    // 0x820D6E84: 127.0f (loaded at 0x82B833DC).
    lpState->spo.vol = SNDI_ftoiround(lpState->pPlayerState->volume * 127.0f);
    // 0x821478DC: 4096.0f (loaded at 0x82B83420).
    lpState->spo.pitchmult = SNDI_ftoiround(lpState->pPlayerState->pitch * 4096.0f);
    // 0x820D6E84: 127.0f.
    lpState->spo.drylevel = SNDI_ftoiround(lpState->pPlayerState->dry * 127.0f);
    lpState->spo.lowpasscutoff = SNDI_ftoiround(lpState->pPlayerState->lowpass);
    lpState->spo.highpasscutoff = SNDI_ftoiround(lpState->pPlayerState->highpass);
    // 0x820D6E84: 127.0f.
    lpState->spo.fxlevel0 = SNDI_ftoiround(lpState->pPlayerState->wet[0] * 127.0f);
    // The default azimuth of each leg (as wavePlayMem does).
    const u8* lpRow = gAzimuthSpacingsLut[lpState->ssf.channels - 1];
    for (s32 i = 0; i < lpState->ssf.channels; ++i)
        lpState->ssa.azimuth[i] = lpRow[i] << 8;
    lpState->sHandle = SNDPKTPLAY_start(lpState->packetHandle, &lpState->ssf, &lpState->ssa, &lpState->spo);
    // As above (call at ARTIST 0x82B83578); the samples start after the chunk's sixteen-byte header (ARTIST addi r11,r3,0x10 at
    // 0x82B8357C).
    char* lpSound = findchunk(reinterpret_cast<char*>(apMem), 0x53534E44, aiMemSize); // "SSND"
    lpState->pMem = reinterpret_cast<unsigned char*>(lpSound + sizeof(CHUNK));
    lpState->pMem += 8; // then the chunk's offset and block size (the audio PDB's lines 715 and 720 lie between the search and the loop)
    lpState->pCodaBuffer[0] = static_cast<unsigned char*>(
        SNDMEMI_alloc("Aiff Player decode buffers", 0x4000)); // 0x8214B414
    for (int liIndex = 0; liIndex < 4; ++liIndex)
    {
        lpState->pCodaBuffer[liIndex] = &lpState->pCodaBuffer[0][liIndex * 0x1000];
        lpState->codaBufferStatus[liIndex] = AIFF_CODA_BUFFER_READY;
        lpState->pChunkBeingProcessed[liIndex] = 0;
    }
    lpState->streamerChunkSize = lpState->sampleSize << 11;
    if (lpState->sampleSize == 1)
        lpState->pDecoder = new Snd::CSign8IntDecS16;
    if (lpState->sampleSize == 2)
        lpState->pDecoder = new Snd::CSign16BigIntDecS16;
    else if (lpState->sampleSize == 3)
        lpState->pDecoder = new Snd::CSign24bIntDecS16;
    lpState->pDecoder->SetState(&lpState->numChannels);
    lpState->fileSizeRemaining = lpState->numChannels * lpState->sampleSize * lpState->numSampleFrames;
    for (int liIndex = 0; liIndex < 4; ++liIndex)
    {
        if (lpState->submitPosition < lpState->memSize)
        {
            unsigned long lulBytes;
            if (lpState->sampleSize > 1)
                lulBytes = lpState->streamerChunkSize;
            else
                lulBytes = lpState->streamerChunkSize / lpState->sampleSize;
            if (lulBytes > lpState->fileSizeRemaining)
                lulBytes = lpState->fileSizeRemaining;
            unsigned long lulFrames = lulBytes / (lpState->numChannels * lpState->sampleSize);
            lpState->pDecoder->Feed(lpState->pMem, lulBytes, lulFrames);
            unsigned char* lpBuffer = lpState->pCodaBuffer[liIndex];
            for (int liChannel = 0; liChannel < lpState->numChannels; ++liChannel)
            {
                // The decode buffer is a byte block (PDB pCodaBuffer `unsigned char*[4]`); each channel's s16 samples fill a slice of it
                // (PDB pDstBuf `short*[6]`; ARTIST adds the slice offset to the buffer at 0x82B83784, stores it at 0x82B8378C).
                lapDstBuf[liChannel] = reinterpret_cast<short*>(
                    lpBuffer + (0x4000 / (lpState->numChannels * 4)) * liChannel);
                lPacket.psamples[liChannel] = lapDstBuf[liChannel];
            }
            lpState->pDecoder->Decode(lapDstBuf, lulFrames);
            lPacket.numframes = lulFrames;
            lPacket.continuation = liIndex > 0;
            SNDPKTPLAY_submit(lpState->packetHandle, &lPacket);
            lpState->submittedPackets += 1;
            lpState->playPosition += lulBytes;
            lpState->playSamples += lulFrames;
            lpState->submitPosition += lulBytes;
            lpState->pMem += lulBytes;
            lpState->fileSizeRemaining -= lulBytes;
        }
    }
    return lpState;
}

// ARTIST 0x82B82B58 (the X360 audio PDB's parameters pPlayerState, pMem, memSize, an unused `char*`, pStream, parsedSize,
// fileSize and locals sampleRate, numSampleFrames, sampleSize, numChannels; the fileSize argument is not read). Play an AIFF
// file through the stream: aiffPlayMem's reading of the "COMM" and "SSND" chunks over the first buffer the caller holds, wavePlayFile's
// locking, offset return and chunk loop (GP_AIFF_submitPacketData); the decoders for sample sizes two and three only.
void* aiffPlayFile(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize, char*, StreamHandle* apStream,
                   unsigned int* apSizeParsed, int aiFileSize)
{
    char lacSampleRate[10];
    unsigned int luNumSampleFrames;
    short lsSampleSize;
    short lsNumChannels;
    int liIndex;
    rw::audio::core::System::GetInstance()->Lock();
    AIFFSTATE* lpState = static_cast<AIFFSTATE*>(
        SNDMEMI_alloc("AIFF Player Instance", sizeof(AIFFSTATE) + SNDPKTPLAY_overhead(12))); // 0x8214B3C8
    rw::audio::core::System::GetInstance()->Unlock();
    lpState->pPlayerState = apPlayerState;
    lpState->pStream = apStream;
    lpState->pMem = apMem;
    lpState->memSize = aiMemSize;
    lpState->sampleRate = 0.0f;
    lpState->submitPosition = 0;
    lpState->playPosition = 0;
    lpState->playSamples = 0;
    lpState->status = STATUS_PLAYING;
    lpState->numSampleFrames = 0;
    lpState->numChannels = 0;
    lpState->sampleSize = 0;
    lpState->submittedPackets = 0;
    lpState->streamerChunkSize = 0;
    lpState->numPreBuffered = 0;
    lpState->pPreBufferChunk = 0;
    SNDplaysetdef(&lpState->spo);
    SND_attrsetdef(&lpState->ssa);
    rw::audio::core::System::GetInstance()->Lock();
    lpState->pCodaBuffer[0] = static_cast<unsigned char*>(
        SNDMEMI_alloc("Aiff Player decode buffers", 0x4000)); // 0x8214B3E0
    rw::audio::core::System::GetInstance()->Unlock();
    for (liIndex = 0; liIndex < 4; ++liIndex)
    {
        lpState->pCodaBuffer[liIndex] = lpState->pCodaBuffer[0] + liIndex * 0x1000;
        lpState->codaBufferStatus[liIndex] = AIFF_CODA_BUFFER_READY;
        lpState->pChunkBeingProcessed[liIndex] = 0;
    }
    lpState->packetHandle = SNDPKTPLAY_create(aiffFilePacketRelease, 0, lpState, lpState + 1, SNDPKTPLAY_overhead(12));
    // The X360 audio PDB declares findchunk(char* pMem, unsigned findid, int memsize); the player's buffer is `unsigned char*`
    // (call at ARTIST 0x82B82CD8).
    AIFFCOMMCHUNK* lpComm = reinterpret_cast<AIFFCOMMCHUNK*>(findchunk(reinterpret_cast<char*>(apMem), 0x434F4D4D, aiMemSize)); // "COMM"
    Util::MemCpy(&lsNumChannels, lpComm->numChannels, sizeof(lsNumChannels));
    Util::MemCpy(&luNumSampleFrames, lpComm->numSampleFrames, sizeof(luNumSampleFrames));
    Util::MemCpy(&lsSampleSize, lpComm->sampleSize, sizeof(lsSampleSize));
    ENDIAN::PutUB(lpState->numChannels, lsNumChannels);
    ENDIAN::PutUB(lpState->numSampleFrames, luNumSampleFrames);
    ENDIAN::PutUB(lpState->sampleSize, lsSampleSize);
    Util::MemCpy(lacSampleRate, lpComm->sampleRate, sizeof(lacSampleRate));
    lpState->sampleRate = ReadIeeeExtendedHighLow(lacSampleRate);
    if (lpState->sampleSize >= 1 && lpState->sampleSize <= 8)
    {
        // Nothing here, unlike aiffPlayMem: ARTIST tests the range (0x82B82D9C..0x82B82DAC) and leaves the size in bits.
    }
    else if (lpState->sampleSize > 8 && lpState->sampleSize <= 16)
        lpState->sampleSize = 2;
    else if (lpState->sampleSize > 16 && lpState->sampleSize <= 24)
        lpState->sampleSize = 3;
    else if (lpState->sampleSize > 24 && lpState->sampleSize <= 32)
        lpState->sampleSize = 4;
    lpState->fileSizeRemaining = lpState->numChannels * lpState->sampleSize * lpState->numSampleFrames;
    lpState->ssf.channels = lpState->numChannels;
    lpState->ssf.samplerep = 7;
    lpState->ssf.samplerate = static_cast<unsigned short>(lpState->sampleRate);
    lpState->ssa.fxlevel0 = 0x7F;
    // 0x820D6E84: 127.0f.
    lpState->spo.vol = SNDI_ftoiround(lpState->pPlayerState->volume * 127.0f);
    // 0x821478DC: 4096.0f.
    lpState->spo.pitchmult = SNDI_ftoiround(lpState->pPlayerState->pitch * 4096.0f);
    // 0x820D6E84: 127.0f.
    lpState->spo.drylevel = SNDI_ftoiround(lpState->pPlayerState->dry * 127.0f);
    lpState->spo.lowpasscutoff = SNDI_ftoiround(lpState->pPlayerState->lowpass);
    lpState->spo.highpasscutoff = SNDI_ftoiround(lpState->pPlayerState->highpass);
    // 0x820D6E84: 127.0f.
    lpState->spo.fxlevel0 = SNDI_ftoiround(lpState->pPlayerState->wet[0] * 127.0f);
    const u8* lpRow = gAzimuthSpacingsLut[lpState->ssf.channels - 1];
    for (liIndex = 0; liIndex < lpState->ssf.channels; ++liIndex)
        lpState->ssa.azimuth[liIndex] = lpRow[liIndex] << 8;
    rw::audio::core::System::GetInstance()->Lock();
    lpState->sHandle = SNDPKTPLAY_start(lpState->packetHandle, &lpState->ssf, &lpState->ssa, &lpState->spo);
    rw::audio::core::System::GetInstance()->Unlock();
    // As above (call at ARTIST 0x82B82FF4); the samples start after the chunk's sixteen-byte header (ARTIST addi r11,r3,0x10 at
    // 0x82B82FF8).
    char* lpSound = findchunk(reinterpret_cast<char*>(apMem), 0x53534E44, aiMemSize); // "SSND"
    lpState->pMem = reinterpret_cast<unsigned char*>(lpSound + sizeof(CHUNK));
    lpState->pMem += 8; // the chunk's offset and block size fields
    *apSizeParsed = lpState->pMem - apMem;
    lpState->streamerChunkSize = lpState->sampleSize << 11;
    if (lpState->sampleSize != 1)
    {
        rw::audio::core::System::GetInstance()->Lock();
        if (lpState->sampleSize == 2)
            lpState->pDecoder = new Snd::CSign16BigIntDecS16;
        else if (lpState->sampleSize == 3)
            lpState->pDecoder = new Snd::CSign24bIntDecS16;
        rw::audio::core::System::GetInstance()->Unlock();
    }
    lpState->pDecoder->SetState(&lpState->numChannels);
    lpState->playMode = 1;
    lpState->bFirstFrame = 1;
    for (liIndex = 0; liIndex < 4 && static_cast<unsigned int>(aiMemSize - *apSizeParsed) > lpState->streamerChunkSize;
         ++liIndex)
    {
        GP_AIFF_submitPacketData(lpState, lpState->pMem, lpState->streamerChunkSize, liIndex, liIndex > 0);
        *apSizeParsed += lpState->streamerChunkSize;
        lpState->numPreBuffered += 1;
        lpState->pMem += lpState->streamerChunkSize;
        lpState->fileSizeRemaining -= lpState->streamerChunkSize;
    }
    lpState->status = STATUS_PLAYING;
    return lpState;
}

} // namespace Snd9
