#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"
#include "SDKs/EATech/include/snd/SampleDecoder.h"
#include "SDKs/EATech/include/snd/sndservice.h"
#include "SDKs/EATech/rwcore/filesys/stream.h"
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

// The streamer's chunk descriptor (the PDB's and DWARF's rw::core::filesys::Stream::ChunkInfo, reqId / size / pData;
// the tree's name for it is rw::core::filesys::Chunk) and the stream (a tap handle) are held by pointer.
typedef rw::core::filesys::Chunk ChunkInfo;
typedef rw::core::filesys::Stream StreamHandle;

// The file headers the players walk (X360 audio PDB): every field is raw bytes, which ENDIAN::CopyU / Reverse turn
// into numbers. CHUNK is a RIFF / IFF chunk header (PDB sizeof 8); WAVECCHUNK is the canonical WAVE header up to
// BlockAlign (PDB sizeof 34); AIFCCHUNK is the AIFF-C `form` field (PDB sizeof 4).
struct CHUNK
{
    char id[4];
    char size[4];
};

struct WAVECCHUNK
{
    char chunkID[4];
    char chunkSize[4];
    char format[4];
    char Subchunk1ID[4];
    char Subchunk1Size[4];
    char AudioFormat[2];
    char NumChannels[2];
    char SampleRate[4];
    char ByteRate[4];
    char BlockAlign[2];
};

struct AIFCCHUNK
{
    char form[4];
};

// The AIFF "COMM" chunk the AIFF players read: the PDB has no type for it, so the layout is the AIFF format's own (ARTIST
// reads numChannels at +8, numSampleFrames at +0xA, sampleSize at +0xE and the ten-byte extended sample rate at +0x10:
// aiffPlayMem 0x82B8328C..0x82B832B0, 0x82B83280). PROVISIONAL NAME: no PDB / MAP name found.
struct AIFFCOMMCHUNK
{
    char id[4];
    char size[4];
    char numChannels[2];
    char numSampleFrames[4];
    char sampleSize[2];
    char sampleRate[10];
};

CGS_STATIC_ASSERT((sizeof(AIFFCOMMCHUNK) == 0x1A), "AIFF COMM chunk");
CGS_STATIC_ASSERT((offsetof(AIFFCOMMCHUNK, sampleRate) == 0x10), "AIFF COMM chunk sample rate");
CGS_STATIC_ASSERT((sizeof(CHUNK) == 8), "PDB Snd9::CHUNK");
CGS_STATIC_ASSERT((sizeof(WAVECCHUNK) == 34), "PDB Snd9::WAVECCHUNK");
CGS_STATIC_ASSERT((offsetof(WAVECCHUNK, format) == 8), "PDB Snd9::WAVECCHUNK::format");
CGS_STATIC_ASSERT((sizeof(AIFCCHUNK) == 4), "PDB Snd9::AIFCCHUNK");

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
    Snd::CShortDestDecoder* pDecoder;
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
    Snd::CShortDestDecoder* pDecoder;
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

// The AIFF streaming path: the stream manager keeps four coda buffers in flight, each one chunk of the file
// (ARTIST 0x82B7D6C8, 0x82B7D7F8, 0x82B7D8B0, 0x82B7FA80; the audio MAP lists them as global functions of the Snd9
// namespace).
void GP_AIFF_submitPacketData(AIFFSTATE* apState, void* apData, unsigned int auSize, int aiIndex, bool abContinuation);
void GP_AIFF_streamManager(AIFFSTATE* apState);
void aiffFilePacketRelease(void* apBuffer, void* apState);
void aiffMemPacketRelease(void* apBuffer, void* apState);
rw::core::filesys::Stream::ParseReturnValue aiffParseStreamerChunk(void* apBuffer, unsigned int auSize, int aiRequestId,
                                                                   void* apState, unsigned int* apuConsumed);
Result aiffStop(void* apState);
Result aiffGetLengthInTime(void* apState, float* apfLength);
Result aiffGetCurPosInTime(void* apState, float* apfPosition);

// The same path for WAV files (ARTIST 0x82B7DCE0, 0x82B7DE10, 0x82B7DEC8, 0x82B7FDB8; the stream manager is
// GP_WAVE_getStreamerChunk in the audio MAP).
void GP_WAVE_submitPacketData(WAVESTATE* apState, void* apData, unsigned int auSize, int aiIndex, bool abContinuation);
void GP_WAVE_getStreamerChunk(WAVESTATE* apState);
void waveFilePacketRelease(void* apBuffer, void* apState);
void waveMemPacketRelease(void* apBuffer, void* apState);
rw::core::filesys::Stream::ParseReturnValue waveParseStreamerChunk(void* apBuffer, unsigned int auSize, int aiRequestId,
                                                                   void* apState, unsigned int* apuConsumed);
Result waveStop(void* apState);
Result waveGetLengthInTime(void* apState, float* apfLength);
Result waveGetCurPosInTime(void* apState, float* apfPosition);

// The MP3 streaming path (ARTIST 0x82B73718, 0x82B73950, 0x82B739F0, 0x82B73AE0, 0x82B73B30).
inline int ValidateChunkHeader(int aiHeader);
Result SndErrToResult(int aiError);
int parseLayer3(const unsigned char* apData, MP3STATE* apState);
extern unsigned short layer3bitRate[2][15];
extern unsigned short layer3samplerate[4];
const unsigned char* FindSyncHeader(const unsigned char* apData, unsigned int auSize);
char* findchunk(char* apMem, unsigned int auFindId, int aiMemSize);
void mp3FilePacketRelease(void* apBuffer, void* apState);
rw::core::filesys::Stream::ParseReturnValue mp3ParseStreamerChunk(void* apBuffer, unsigned int auSize, int aiRequestId,
                                                                  void* apState, unsigned int* apuConsumed);
void mp3MemPacketRelease(void* apBuffer, void* apState);
void mp3FileSubmitChunk(ChunkInfo* apChunk, MP3STATE* apState);
void SubmitAllPendingChunks(MP3STATE* apState);
void mp3VariableTimerCallback(void* apUser);
void* mp3PlayFile(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize, char*, StreamHandle* apStream,
                  unsigned int* apSizeParsed, int aiFileSize);
void* mp3PlayMem(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize);
void* wavePlayMem(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize);
void* aiffPlayMem(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize);
void* aiffPlayFile(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize, char*, StreamHandle* apStream,
                   unsigned int* apSizeParsed, int aiFileSize);
double ConvertFromIeeeExtended(char* apBytes);
inline int skipID3Tag(const unsigned char* apMem);
void* wavePlayFile(PlayerState* apPlayerState, unsigned char* apMem, int aiMemSize, char*, StreamHandle* apStream,
                   unsigned int* apSizeParsed, int aiFileSize);
Result mp3GetCurPosInTime(void* apState, float* apfPosition);
Result mp3GetLengthInTime(void* apState, float* apfLength);
Result mp3Stop(void* apState);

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
