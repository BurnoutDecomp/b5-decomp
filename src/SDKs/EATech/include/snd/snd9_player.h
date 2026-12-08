#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"
#include <cstddef>

// ============================================================================
// SDKs/EATech/include/snd/snd9_player.h
//
// The audio library's generic player (Snd9::GenericPlayer): a table of function pointers per file format
// (Snd9::PlayerDriver, the X360 audio PDB: PlayMem, PlayFile, Pause, Resume, Stop, SetDry, SetWet, SetPitch, SetVol,
// SetLowPass, SetHighPass, GetPlayStatus, GetCurPosInTime, GetLengthInTime, Parse) and one state structure per format
// (AIFFSTATE, MP3STATE, WAVESTATE). Every driver function the PDB lists takes the player's PlayerState (volume, pitch,
// dry, wet, low-pass and high-pass settings as floats) and the format's own state pointer. The audio MAP lists them as
// global functions of the Snd9 namespace.
// ============================================================================

namespace Snd9
{
enum Result
{
    RESULT_ERR_INVDATAFORMAT = -11,
    RESULT_ERR_INVPARAM = -10,
    RESULT_ERR_DRIVER = -9,
    RESULT_ERR_UNSUPPORTEDOPT = -8,
    RESULT_ERR_ALREADYINUSE = -7,
    RESULT_ERR_GENERAL = -6,
    RESULT_ERR_INVOPT = -5,
    RESULT_ERR_NOTINIT = -4,
    RESULT_ERR_INVPLAYERTYPE = -3,
    RESULT_ERR_MEMERROR = -2,
    RESULT_ERR_FILEERROR = -1,
    RESULT_OK = 0
};

enum Status
{
    STATUS_PLAYING = 0,
    STATUS_PAUSED = 1,
    STATUS_STOPPED = 2,
    STATUS_OVER = 3
};

enum _CODA_BUFFER_STATE
{
    CODA_BUFFER_READY = 0,
    CODA_BUFFER_PROCESSING = 1
};

enum _AIFF_CODA_BUFFER_STATE
{
    AIFF_CODA_BUFFER_READY = 0,
    AIFF_CODA_BUFFER_PROCESSING = 1
};

// The player's settings (PDB PlayerState, 0x18 bytes); the driver functions scale them to the SND API's integers.
struct PlayerState
{
    float volume;
    float pitch;
    float dry;
    float* wet;
    float lowpass;
    float highpass;
};

// The play options a state keeps (PDB SNDPLAYOPTS, 0x10 bytes).
struct SNDPLAYOPTS
{
    char vol;
    char keynum;
    char velocity;
    char drylevel;
    char fxlevel0;
    char pad;
    unsigned short azimuth;
    unsigned short pitchmult;
    unsigned short timemult;
    unsigned short lowpasscutoff;
    unsigned short highpasscutoff;
};

// The streamer's chunk descriptor (the PDB's rw::core::filesys::Stream::ChunkInfo, 12 bytes) and the stream itself
// are only ever held by pointer here.
struct ChunkInfo
{
    int reqId;
    unsigned int size;
    void* pData;
};

struct StreamHandle;      // rw::core::filesys::Stream

struct CListDNode
{
    CListDNode* pnext;
    CListDNode* pprev;
};

struct VariableTimerClient
{
    CListDNode ln;
    void (*pClientFunc)(void*);
    void* pClientData;
};

// PDB AIFFSTATE (0xFC bytes).
struct AIFFSTATE
{
    int submitPosition;
    int playPosition;
    int playSamples;
    Status status;
    int playMode;
    PlayerState* pPlayerState;
    SNDPLAYOPTS spo;
    SNDSAMPLEATTR ssa;
    SNDSAMPLEFORMAT ssf;
    unsigned int fileSizeRemaining;
    StreamHandle* pStream;
    int bFirstFrame;
    int memSize;
    unsigned char* pMem;
    int packetHandle;
    int sHandle;
    void* pDecoder;                          // Snd::CShortDestDecoder *
    unsigned int numSampleFrames;
    float sampleRate;
    short numChannels;
    short sampleSize;
    int submittedPackets;
    unsigned int streamerChunkSize;
    ChunkInfo* pPreBufferChunk;
    int numPreBuffered;
    unsigned char* pCodaBuffer[4];
    ChunkInfo* pChunkBeingProcessed[4];
    _AIFF_CODA_BUFFER_STATE codaBufferStatus[4];
};

// PDB WAVESTATE (0xFC bytes).
struct WAVESTATE
{
    int submitPosition;
    int playPosition;
    int playSamples;
    Status status;
    int playMode;
    PlayerState* pPlayerState;
    SNDPLAYOPTS spo;
    SNDSAMPLEATTR ssa;
    SNDSAMPLEFORMAT ssf;
    unsigned int fileSizeRemaining;
    StreamHandle* pStream;
    int memSize;
    unsigned char* pMem;
    int packetHandle;
    int sHandle;
    unsigned int streamerChunkSize;
    void* pDecoder;                          // Snd::CShortDestDecoder *
    int firstFrame;
    int numPreBuffered;
    ChunkInfo* pPreBufferChunk;
    unsigned long numSampleFrames;
    unsigned long sampleRate;
    short numChannels;
    short sampleSize;
    int submittedPackets;
    unsigned char* pCodaBuffer[4];
    ChunkInfo* pChunkBeingProcessed[4];
    _CODA_BUFFER_STATE codaBufferStatus[4];
};

// PDB MP3STATE (0x104 bytes).
struct MP3STATE
{
    int submitPosition;
    int playSamples;
    Status status;
    int playMode;
    int bitRate;
    int version;
    int frameBytes;
    int numframes;
    PlayerState* pPlayerState;
    SNDPLAYOPTS spo;
    SNDSAMPLEATTR ssa;
    SNDSAMPLEFORMAT ssf;
    int fileSize;
    // SDK declaration (X360 audio PDB): fileSizeRemaining is volatile.
    volatile int fileSizeRemaining;
    int fileOffset;
    int memSize;
    const unsigned char* pMem;
    int packetHandle;
    int sHandle;
    ChunkInfo* chunksBeingProcessed[10];
    StreamHandle* pStream;
    int resyncAttempts;
    // SDK declaration (X360 audio PDB): submittedPackets is volatile.
    volatile int submittedPackets;
    int numPrebuffered;
    ChunkInfo* pPreBufferChunk;
    VariableTimerClient variableTimerClient;
};

CGS_STATIC_ASSERT((sizeof(PlayerState) == 0x18), "PDB PlayerState");
CGS_STATIC_ASSERT((sizeof(SNDPLAYOPTS) == 0x10), "PDB SNDPLAYOPTS");
CGS_STATIC_ASSERT((sizeof(ChunkInfo) == 0xC), "PDB ChunkInfo");
CGS_STATIC_ASSERT((sizeof(VariableTimerClient) == 0x10), "PDB VariableTimerClient");
CGS_STATIC_ASSERT((sizeof(AIFFSTATE) == 0xFC), "PDB AIFFSTATE");
CGS_STATIC_ASSERT((offsetof(AIFFSTATE, status) == 0xC), "PDB AIFFSTATE::status");
CGS_STATIC_ASSERT((offsetof(AIFFSTATE, ssa) == 0x28), "PDB AIFFSTATE::ssa");
CGS_STATIC_ASSERT((offsetof(AIFFSTATE, sHandle) == 0xA8), "PDB AIFFSTATE::sHandle");
CGS_STATIC_ASSERT((offsetof(AIFFSTATE, numSampleFrames) == 0xB0), "PDB AIFFSTATE::numSampleFrames");
CGS_STATIC_ASSERT((offsetof(AIFFSTATE, codaBufferStatus) == 0xEC), "PDB AIFFSTATE::codaBufferStatus");
CGS_STATIC_ASSERT((sizeof(WAVESTATE) == 0xFC), "PDB WAVESTATE");
CGS_STATIC_ASSERT((offsetof(WAVESTATE, status) == 0xC), "PDB WAVESTATE::status");
CGS_STATIC_ASSERT((offsetof(WAVESTATE, sHandle) == 0xA4), "PDB WAVESTATE::sHandle");
CGS_STATIC_ASSERT((offsetof(WAVESTATE, numSampleFrames) == 0xBC), "PDB WAVESTATE::numSampleFrames");
CGS_STATIC_ASSERT((offsetof(WAVESTATE, codaBufferStatus) == 0xEC), "PDB WAVESTATE::codaBufferStatus");
CGS_STATIC_ASSERT((sizeof(MP3STATE) == 0x104), "PDB MP3STATE");
CGS_STATIC_ASSERT((offsetof(MP3STATE, status) == 8), "PDB MP3STATE::status");
CGS_STATIC_ASSERT((offsetof(MP3STATE, ssa) == 0x34), "PDB MP3STATE::ssa");
CGS_STATIC_ASSERT((offsetof(MP3STATE, sHandle) == 0xB4), "PDB MP3STATE::sHandle");
CGS_STATIC_ASSERT((offsetof(MP3STATE, variableTimerClient) == 0xF4), "PDB MP3STATE::variableTimerClient");

// The driver functions of one format (the audio MAP: ?aiffSetPitch@Snd9@@YA?AW4Result@1@PAUPlayerState@1@PAX@Z and the
// siblings); every one of them returns RESULT_OK.
Result aiffSetPitch(PlayerState* apPlayer, void* apState);
Result aiffSetDry(PlayerState* apPlayer, void* apState);
Result aiffSetWet(PlayerState* apPlayer, int aiBus, void* apState);
Result aiffPause(void* apState);
Result aiffResume(PlayerState* apPlayer, void* apState);
Result aiffSetVolume(PlayerState* apPlayer, void* apState);
Result aiffSetLowPass(PlayerState* apPlayer, void* apState);
Result aiffSetHighPass(PlayerState* apPlayer, void* apState);
Result aiffGetStatus(void* apState, Status* apStatus);
Result waveGetStatus(void* apState, Status* apStatus);

Result mp3SetPitch(PlayerState* apPlayer, void* apState);
Result mp3SetDry(PlayerState* apPlayer, void* apState);
Result mp3SetWet(PlayerState* apPlayer, int aiBus, void* apState);
Result mp3Pause(void* apState);
Result mp3Resume(PlayerState* apPlayer, void* apState);
Result mp3SetVolume(PlayerState* apPlayer, void* apState);
Result mp3SetLowPass(PlayerState* apPlayer, void* apState);
Result mp3SetHighPass(PlayerState* apPlayer, void* apState);
Result mp3GetStatus(void* apState, Status* apStatus);

Result waveSetPitch(PlayerState* apPlayer, void* apState);
Result waveSetDry(PlayerState* apPlayer, void* apState);
Result waveSetWet(PlayerState* apPlayer, int aiBus, void* apState);
Result wavePause(void* apState);
Result waveResume(PlayerState* apPlayer, void* apState);
Result waveSetVolume(PlayerState* apPlayer, void* apState);
Result waveSetLowPass(PlayerState* apPlayer, void* apState);
Result waveSetHighPass(PlayerState* apPlayer, void* apState);
} // namespace Snd9
