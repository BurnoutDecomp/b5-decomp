#pragma once

// The audio library's own C data structures (the "SND" API of the library the audio MAP lists as one bulk object,
// BB_runtime.rwaudiocore_9.cpp). Names, member order, widths and signedness are the X360 audio PDB's; ARTIST's data
// agrees with every layout below:
//   sndgs  SNDGLOBALSTATE  0x83277838..0x83277910 (sso at +0 = 0x83277838, prevset 0x83277854, installed 0x83277864,
//                          voicestotal 0x83277868, audiotick 0x8327786C, serverclient100hz 0x83277870, chan 0x832778C0,
//                          banklist 0x832778C4, srcchancfg3d 0x832778C8)
// The globals are members of one structure, so the code reaches them from one anchor register (SNDDRV_getsamplechan
// 0x82B733E0: `lis ; addi 0x7838 ; lwz 0x88`).

#include "types.hpp"
#include <cstddef>

struct SNDUSERDATACBINFO;
struct BANKVER5;
struct FXVOLUME;
struct ENVELOPE;
struct SCALINGTABLE;

struct SNDSYSCAP
{
    unsigned char voicesmaincpumax;
};

struct SNDSYSSET
{
    unsigned int randomseed;
    unsigned short maxbanks;
    unsigned char voicesmaincpu;
    unsigned char stealequalpriorityvoices;
    unsigned char usesse;
    unsigned char resamplequality;
    unsigned char maxstreams;
    unsigned char outputchannels;
    unsigned char outputlfe;
};

struct SNDSYSVEC
{
    void (*profileenter)(const char*);
    void (*profileleave)(const char*);
};

struct SNDSYSOPTS
{
    SNDSYSCAP cap;
    SNDSYSSET set;
    SNDSYSVEC vec;
};

// One public voice channel (stride 0x84).
struct CHANPUB
{
    int handle;
    short voices[6];
    unsigned short patnum;
    short bhandle;
    unsigned int frames;
    int sustainend;
    unsigned short azimuth;
    char progfxlevel;
    unsigned char isLfe;
    unsigned short samplerate;
    unsigned char samplerep;
    unsigned char numchan;
    unsigned char patchkey;
    unsigned char ismaster;
    short pitchlfodepth;
    short masterchan;
    unsigned char priority;
    char builtinvol;
    unsigned int timestamp;
    float fadePer100Hz;
    float fadeTargetVol;
    float programmedVol;
    int envpertick;
    int envvol;
    int envduration;
    float finalvol;
    unsigned short builtinazimuth;
    unsigned char vollfolength;
    unsigned char pitchlfolength;
    unsigned char curvollfoentry;
    char pad[3];
    unsigned short azimuthOffsets[6];
    char numenvelopes;
    char curenvelope;
    char releaseenvelope;
    char drylevel;
    FXVOLUME* pFxVolume;
    unsigned char curpitchlfoentry;
    char status;
    unsigned short timemult;
    ENVELOPE* paenvelope;
    SCALINGTABLE* pvoltable;
    SCALINGTABLE* pvollfo;
    SCALINGTABLE* ppitchlfo;
    short initialdetune;
    unsigned short detunepitch;
    unsigned short progpitch;
    unsigned short finalpitch;
};

struct FXVOLUME
{
    float fxLevel;
};

struct ENVELOPE
{
    int duration;
    int targetvol;
};

struct SCALINGTABLE
{
    char xlate[128];
};

struct BANKLIST
{
    BANKVER5* phdr;
    char locked;
    char pad[3];
};

struct SNDGLOBALSTATE
{
    SNDSYSOPTS sso;
    SNDSYSSET prevset;
    char installed;
    char numserverclients100hz;
    char numserverclients;
    short voicestotal;
    char numuserdataclients;
    unsigned char cputypes;
    // SDK declaration (X360 audio PDB): audiotick is volatile (the 100 Hz service tick other code polls).
    volatile unsigned int audiotick;
    void (*serverclient100hz[6])();
    void (*serverclient[6])();
    void (*userdataclient[4])(SNDUSERDATACBINFO*);
    void (*aemsrestore)();
    int (*aemsstreamrestore)();
    int (*bankremove)(int);
    int (*streamrestore)();
    CHANPUB* chan;
    BANKLIST* banklist;
    unsigned short srcchancfg3d[6][6];
};

CGS_STATIC_ASSERT((sizeof(SNDSYSCAP) == 1), "PDB SNDSYSCAP");
CGS_STATIC_ASSERT((sizeof(SNDSYSSET) == 0x10), "PDB SNDSYSSET");
CGS_STATIC_ASSERT((sizeof(SNDSYSVEC) == 8), "PDB SNDSYSVEC");
CGS_STATIC_ASSERT((sizeof(SNDSYSOPTS) == 0x1C), "PDB SNDSYSOPTS");
CGS_STATIC_ASSERT((offsetof(SNDSYSOPTS, set) == 4), "PDB SNDSYSOPTS::set");
CGS_STATIC_ASSERT((offsetof(SNDSYSOPTS, vec) == 0x14), "PDB SNDSYSOPTS::vec");
CGS_STATIC_ASSERT((sizeof(CHANPUB) == 0x84), "PDB CHANPUB");
CGS_STATIC_ASSERT((offsetof(CHANPUB, masterchan) == 0x28), "PDB CHANPUB::masterchan");
CGS_STATIC_ASSERT((offsetof(CHANPUB, timestamp) == 0x2C), "PDB CHANPUB::timestamp");
CGS_STATIC_ASSERT((offsetof(CHANPUB, status) == 0x69), "PDB CHANPUB::status");
CGS_STATIC_ASSERT((offsetof(CHANPUB, finalpitch) == 0x82), "PDB CHANPUB::finalpitch");
CGS_STATIC_ASSERT((sizeof(BANKLIST) == 8), "PDB BANKLIST");
CGS_STATIC_ASSERT((sizeof(SNDGLOBALSTATE) == 0xD8), "PDB SNDGLOBALSTATE");
CGS_STATIC_ASSERT((offsetof(SNDGLOBALSTATE, voicestotal) == 0x30), "PDB SNDGLOBALSTATE::voicestotal");
CGS_STATIC_ASSERT((offsetof(SNDGLOBALSTATE, audiotick) == 0x34), "PDB SNDGLOBALSTATE::audiotick");
CGS_STATIC_ASSERT((offsetof(SNDGLOBALSTATE, serverclient100hz) == 0x38), "PDB SNDGLOBALSTATE::serverclient100hz");
CGS_STATIC_ASSERT((offsetof(SNDGLOBALSTATE, chan) == 0x88), "PDB SNDGLOBALSTATE::chan");
CGS_STATIC_ASSERT((offsetof(SNDGLOBALSTATE, srcchancfg3d) == 0x90), "PDB SNDGLOBALSTATE::srcchancfg3d");

extern SNDGLOBALSTATE sndgs; // ARTIST 0x83277838

// ---- the packet player's structures (the audio MAP's public `sndpps`, SNDPACKETSTATE) ----------------------------
//   sndpps  SNDPACKETSTATE  0x83277910..0x83277C94 (callbackindex 0x83277910, spcb 0x83277914, ppc 0x83277C14)
struct SNDSAMPLEFORMAT
{
    unsigned short samplerate;
    unsigned char channels;
    unsigned char samplerep;
};

// One ring entry. The PDB lists numframes (31 bits, position 1) before continuation (1 bit, position 0): the first
// declared bit-field takes the high end on this big-endian target.
struct SNDPACKETENTRY
{
    int handle;
    int numframes : 31;
    int continuation : 1;
    void* psamples[6];
};

// What a client submits (SNDPKTPLAY_submit's argument).
struct SNDPACKET
{
    SNDSAMPLEFORMAT ssf;
    unsigned int numframes : 31;
    unsigned int continuation : 1;
    int sizeofsamples;
    void* psamples[6];
};

// One packet channel: the header (0x78 bytes) and, behind it in the caller's buffer, the ring of entries (pe).
// The X360 audio PDB declares every counter volatile.
struct SNDPACKETCHAN
{
    // SDK declaration (X360 audio PDB): volatile.
    volatile int shandle;
    volatile int lastpackethandle;
    volatile unsigned int masterReleasePacket;
    // SDK declaration (X360 audio PDB): volatile.
    volatile unsigned int masterCurrentPacket;
    volatile unsigned int numPacketsProcessed[6];
    volatile short playpacket[6];
    // SDK declaration (X360 audio PDB): volatile.
    volatile short outstandingpackets[6];
    volatile short maxpackets;
    volatile char masterpacketchan;
    char pad;
    // SDK declaration (X360 audio PDB): volatile.
    volatile short releasepacket;
    volatile short submitpacket;
    volatile unsigned int outstandingframes;
    // SDK declaration (X360 audio PDB): volatile.
    volatile unsigned int outstandingplatformframes;
    void (*preleasefunc)(void*, void*);
    void (*pframesfunc)(int, int, void*);
    void* pclientdata;
    SNDSAMPLEFORMAT sampleformat;
    void* ptsdata[6];
    SNDPACKETENTRY pe[1];
};

struct SNDIPACKETCALLBACK
{
    unsigned short type;
    unsigned short chan;
    union
    {
        unsigned int frames;
        void* psamples;
    } u;
};

struct SNDPACKETSTATE
{
    int callbackindex;
    SNDIPACKETCALLBACK spcb[96];
    SNDPACKETCHAN* ppc[32];
};

CGS_STATIC_ASSERT((sizeof(SNDSAMPLEFORMAT) == 4), "PDB SNDSAMPLEFORMAT");
CGS_STATIC_ASSERT((sizeof(SNDPACKETENTRY) == 0x20), "PDB SNDPACKETENTRY");
CGS_STATIC_ASSERT((sizeof(SNDPACKET) == 0x24), "PDB SNDPACKET");
CGS_STATIC_ASSERT((sizeof(SNDPACKETCHAN) == 0x98), "PDB SNDPACKETCHAN");
CGS_STATIC_ASSERT((offsetof(SNDPACKETCHAN, playpacket) == 0x28), "PDB SNDPACKETCHAN::playpacket");
CGS_STATIC_ASSERT((offsetof(SNDPACKETCHAN, maxpackets) == 0x40), "PDB SNDPACKETCHAN::maxpackets");
CGS_STATIC_ASSERT((offsetof(SNDPACKETCHAN, preleasefunc) == 0x50), "PDB SNDPACKETCHAN::preleasefunc");
CGS_STATIC_ASSERT((offsetof(SNDPACKETCHAN, sampleformat) == 0x5C), "PDB SNDPACKETCHAN::sampleformat");
CGS_STATIC_ASSERT((offsetof(SNDPACKETCHAN, pe) == 0x78), "PDB SNDPACKETCHAN::pe");
CGS_STATIC_ASSERT((sizeof(SNDIPACKETCALLBACK) == 8), "PDB SNDIPACKETCALLBACK");
CGS_STATIC_ASSERT((sizeof(SNDPACKETSTATE) == 0x384), "PDB SNDPACKETSTATE");
CGS_STATIC_ASSERT((offsetof(SNDPACKETSTATE, ppc) == 0x304), "PDB SNDPACKETSTATE::ppc");

extern SNDPACKETSTATE sndpps; // ARTIST 0x83277910
