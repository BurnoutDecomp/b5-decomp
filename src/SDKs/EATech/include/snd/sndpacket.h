#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/snd/sndtypes.h"

// The audio PDB's SNDPKTPLAY_overhead (int (int maxpackets)): the bytes a packet channel with maxpackets ring entries needs.
extern "C" s32 SNDPKTPLAY_overhead(s32 aiMaxPackets);
extern "C" s32 SNDPKTPLAY_create(void (*apPacketReleased)(void*, void*), void (*apFramesReleased)(s32, s32, void*),
                                 void* apContext, void* apBuffer, s32 aiBufferBytes);
extern "C" s32 SNDPKTPLAY_destroy(s32 aiHandle);
extern "C" s32 SNDPKTPLAY_submit(s32 aiHandle, SNDPACKET* apPacket);
extern "C" s32 SNDPKTPLAY_stop(s32 aiHandle);
extern "C" s32 SNDPKTPLAY_start(s32 aiHandle, SNDSAMPLEFORMAT* apFormat, SNDSAMPLEATTR* apAttr, SNDPLAYOPTS* apOptions);
extern "C" s32 SNDPKTPLAYI_voicetopackethandle(s32 aiVoice);
extern "C" s32 SNDPKTPLAYI_gethighchannel(s32 aiVoice, s32 aiCount);
extern "C" void* SNDPKTPLAYI_get(s32 aiHandle, s32 aiChannel, s32* apFrames, s32* apContinuation);
extern "C" void SNDPKTPLAYI_freeframes(s32 aiHandle, s32 aiChannel, s32 aiFrames);
extern "C" void SNDPKTPLAYI_flushcallbackdata();
