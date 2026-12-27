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

// A sample's default attributes (the X360 audio PDB's SNDSAMPLEATTR; SND_attrsetdef at ARTIST 0x82B73130 fills it).
struct SNDSAMPLEATTR
{
    short detune;
    char priority;
    char vol;
    char pan;
    char fxlevel0;
    unsigned char platformver;
    char pad;
    unsigned short azimuth[6];
    void* ptsdata[6];
    int tsdatasize[6];
    void* puserdata[4];
    int userdatasize[4];
};
CGS_STATIC_ASSERT((sizeof(SNDSAMPLEATTR) == 0x64), "PDB SNDSAMPLEATTR size");
CGS_STATIC_ASSERT((offsetof(SNDSAMPLEATTR, azimuth) == 0x08), "PDB SNDSAMPLEATTR::azimuth");
CGS_STATIC_ASSERT((offsetof(SNDSAMPLEATTR, ptsdata) == 0x14), "PDB SNDSAMPLEATTR::ptsdata");
CGS_STATIC_ASSERT((offsetof(SNDSAMPLEATTR, puserdata) == 0x44), "PDB SNDSAMPLEATTR::puserdata");
CGS_STATIC_ASSERT((offsetof(SNDSAMPLEATTR, userdatasize) == 0x54), "PDB SNDSAMPLEATTR::userdatasize");

extern "C" s32 SND_attrsetdef(SNDSAMPLEATTR* apAttr); // ARTIST 0x82B73130 (sndsys.cpp)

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

// The play options a client passes to SNDPKTPLAY_start and a player state keeps (the X360 audio PDB's SNDPLAYOPTS, a
// global struct, 0x10 bytes).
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

CGS_STATIC_ASSERT((sizeof(SNDPLAYOPTS) == 0x10), "PDB SNDPLAYOPTS");

// The audio PDB's SNDI_ftoiround (a file-local function marked inline, int (float), with the local `result`): round half
// away from zero (0x82001CC0 is 0.0f, 0x82001DA0 is 0.5f), then truncate. Each arm converts its own sum into `result`;
// with one `val += ..` and a single cast the frame address of `result` is computed below the branch, where ARTIST
// computes it above. ARTIST expands it in every player setter (aiffSetPitch 0x82B7FB18 ... waveSetHighPass 0x82B821A8),
// in mp3PlayFile (0x82B84124..0x82B8425C) and in the mixer's low-pass setter.
static inline s32 SNDI_ftoiround(f32 val)
{
    s32 result;
    if (val >= 0.0f)
        result = static_cast<s32>(val + 0.5f);
    else
        result = static_cast<s32>(val - 0.5f);
    return result;
}

// The audio PDB's SNDplaysetdef (a global function of the SND library flagged `inlined`, int (SNDPLAYOPTS* pspo); ARTIST keeps
// no copy: mp3PlayFile 0x82B840CC..0x82B84108 holds its stores). The default play options: full volume, middle C, full
// velocity and dry level, no effect send, centred, unity pitch and time multipliers, the low-pass wide open (0xFFFF), the
// high-pass closed (0).
inline int SNDplaysetdef(SNDPLAYOPTS* pspo)
{
    pspo->keynum = 60;
    pspo->pitchmult = 4096;
    pspo->timemult = 4096;
    pspo->lowpasscutoff = 0xFFFF;
    pspo->highpasscutoff = 0;
    pspo->velocity = 127;
    pspo->vol = 127;
    pspo->drylevel = 127;
    pspo->fxlevel0 = 0;
    pspo->azimuth = 0;
    return 0;
}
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

// ---- the mixer and the speaker driver (the audio MAP's public `sndmix`, `sndfx`, `snddrv`, `fxBusesLinkList`) ------
//   sndfx            SNDMIXFXSTATE  0x83277608 (inbuf 0x83277608, timeout 0x8327760C)
//   sndvoicereserved short[6]       0x83277610
//   fxBusesLinkList  CListStack *   0x8327761C
//   snddrv           SNDDRV         0x83277620 (voice)
//   sndmix           SNDMIXSTATE    0x83277718..0x83277828 (mc 0x83277718, resamplequality 0x83277724, fxadd 0x83277728,
//                                   wetbusactive 0x8327772C, filterunpackinit 0x83277730, filterunpacksize 0x83277778,
//                                   punalignedtempbuf 0x832777C0, ptempbuf 0x832777C8, punalignedmixbuf 0x832777D0,
//                                   pmixbuf 0x832777E8, stoppedvoiceaccdry 0x83277800, stoppedvoiceaccwet 0x83277818,
//                                   smv 0x8327781C, mix 0x83277820, decode16 0x83277824)
// The X360 audio PDB names every member; ARTIST's mixer code reaches each structure from one anchor register
// (MIX_createFxglobals 0x82B7B3B4 / 0x82B7B3BC: `lis r10,-0x7cd9 ; addi r10,r10,0x7718`, then stw 0x14(r10), 0x100(r10)).

namespace Snd
{
    class CEAXABLKDecf;
    class CMTBLKDecf;
    class CEALayer3DecF;
}

struct SNDDRVVOICE
{
    float balances[6];
};

struct SNDDRV
{
    SNDDRVVOICE* voice;
};

// The gains of a source between two speakers (SNDI_equalpower's result).
struct SNDGAINPAIR
{
    float gain1;
    float gain2;
};

struct MIXCONFIG
{
    int outputrate;
    void (*chanovercallback)(int);
    unsigned char inputchannels;
    unsigned char outputchannels;
    unsigned char outputinterleaved;
};

// The header of every filter in a voice's chain (stride 0x1C); each filter's own state begins with it.
struct SFILTERNODE
{
    int (*filterfn)(void*, int, void*, void*, int);
    void (*restorefn)(void*);
    SFILTERNODE* pfnnext;
    SFILTERNODE* pfnnext2;
    SFILTERNODE* pfnprev1;
    SFILTERNODE* pfnprev2;
    unsigned short priority;
    unsigned char requester;
    unsigned char clean;
};

struct TIMESTRETCHSTATE;
struct RSFSTATE;
struct LPFRCSTATE;
struct HPFSTATE;

// One mixer voice (stride 0x5C; the per-output gain rows follow the voice array in MIX_create's allocation).
struct SNDMIXVOICE
{
    char status;
    char gainchanged;
    short pad;
    float drybusgainprev[6];
    float drybusgain[6];
    float* wetbusgainprev;
    float* wetbusgain;
    float lastmixed;
    SFILTERNODE* filterhead;
    int (*unpackgetframe)(void*);
    void* pups;
    TIMESTRETCHSTATE* ptss;
    RSFSTATE* prss;
    LPFRCSTATE* plps;
    HPFSTATE* phps;
};

struct UNPACKINITPARAMS
{
    void* psample;
    void* ploopstart;
    int numchan;
    int totalframes;
    int sustainstart;
    int sustainend;
    int voice;
    int cpu;
    int platformver;
    int (*unpackgetframe)(void*);
};

struct SNDMIXSTATE
{
    MIXCONFIG mc;
    unsigned char resamplequality;
    char pad[3];
    void (*fxadd)(int);
    int* wetbusactive;
    void (*filterunpackinit[6][3])(void*, UNPACKINITPARAMS*);
    int filterunpacksize[6][3];
    float* punalignedtempbuf[2];
    float* ptempbuf[2];
    float* punalignedmixbuf[6];
    float* pmixbuf[6];
    float stoppedvoiceaccdry[6];
    float* stoppedvoiceaccwet;
    SNDMIXVOICE* smv;
    void (*mix)(int, float, void*, void*);
    void (*decode16)(int, short*, float*);
};

struct SNDMIXFXSTATE
{
    float** inbuf;
    int timeout;
};

// The linked-list helpers the PDB lists for CListStack / CListNode (4 bytes each; inline in the original: the audio
// MAP's COMDATs ?IsEmpty@CListStack@@QAA_NXZ, ?GetHead@CListStack@@QAAPAVCListNode@@XZ and the others are  i).
// Only the members a body here calls are written (MIX_destroyFxglobals 0x82B7B418 is exact through IsEmpty / GetHead /
// GetNext); the PDB also lists the constructor, Reset, Push, Pop and SetNext.
class CListNode
{
public:
    CListNode* GetNext() { return pnext; }

private:
    CListNode* pnext;
};

class CListStack
{
public:
    bool IsEmpty() { return phead == 0; }
    CListNode* GetHead() { return phead; }

private:
    CListNode* phead;
};

CGS_STATIC_ASSERT((sizeof(SNDDRVVOICE) == 0x18), "PDB SNDDRVVOICE");
CGS_STATIC_ASSERT((sizeof(MIXCONFIG) == 0xC), "PDB MIXCONFIG");
CGS_STATIC_ASSERT((sizeof(SFILTERNODE) == 0x1C), "PDB SFILTERNODE");
CGS_STATIC_ASSERT((offsetof(SFILTERNODE, pfnnext) == 8), "PDB SFILTERNODE::pfnnext");
CGS_STATIC_ASSERT((offsetof(SFILTERNODE, pfnprev1) == 0x10), "PDB SFILTERNODE::pfnprev1");
CGS_STATIC_ASSERT((offsetof(SFILTERNODE, priority) == 0x18), "PDB SFILTERNODE::priority");
CGS_STATIC_ASSERT((sizeof(SNDMIXVOICE) == 0x5C), "PDB SNDMIXVOICE");
CGS_STATIC_ASSERT((offsetof(SNDMIXVOICE, drybusgainprev) == 4), "PDB SNDMIXVOICE::drybusgainprev");
CGS_STATIC_ASSERT((offsetof(SNDMIXVOICE, drybusgain) == 0x1C), "PDB SNDMIXVOICE::drybusgain");
CGS_STATIC_ASSERT((offsetof(SNDMIXVOICE, wetbusgainprev) == 0x34), "PDB SNDMIXVOICE::wetbusgainprev");
CGS_STATIC_ASSERT((offsetof(SNDMIXVOICE, lastmixed) == 0x3C), "PDB SNDMIXVOICE::lastmixed");
CGS_STATIC_ASSERT((offsetof(SNDMIXVOICE, filterhead) == 0x40), "PDB SNDMIXVOICE::filterhead");
CGS_STATIC_ASSERT((offsetof(SNDMIXVOICE, prss) == 0x50), "PDB SNDMIXVOICE::prss");
CGS_STATIC_ASSERT((sizeof(UNPACKINITPARAMS) == 0x28), "PDB UNPACKINITPARAMS");
CGS_STATIC_ASSERT((sizeof(SNDMIXSTATE) == 0x110), "PDB SNDMIXSTATE");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, fxadd) == 0x10), "PDB SNDMIXSTATE::fxadd");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, filterunpackinit) == 0x18), "PDB SNDMIXSTATE::filterunpackinit");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, filterunpacksize) == 0x60), "PDB SNDMIXSTATE::filterunpacksize");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, punalignedtempbuf) == 0xA8), "PDB SNDMIXSTATE::punalignedtempbuf");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, pmixbuf) == 0xD0), "PDB SNDMIXSTATE::pmixbuf");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, stoppedvoiceaccdry) == 0xE8), "PDB SNDMIXSTATE::stoppedvoiceaccdry");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, smv) == 0x104), "PDB SNDMIXSTATE::smv");
CGS_STATIC_ASSERT((offsetof(SNDMIXSTATE, decode16) == 0x10C), "PDB SNDMIXSTATE::decode16");
CGS_STATIC_ASSERT((sizeof(SNDMIXFXSTATE) == 8), "PDB SNDMIXFXSTATE");
// The low-pass / high-pass filter states (the X360 audio PDB's LPFRC, LPFRCSTATE, SNDFIRSTATE and HPFSTATE; every one
// starts with the SFILTERNODE header). The RC low-pass keeps one accumulator, its leakage and its input gain; the
// eight-tap symmetric FIR keeps eight history samples, five tap coefficients and its two cut-off fractions.
struct LPFRC
{
    float accumulator;
    float leakage;
    float inverse;
};

struct LPFRCSTATE
{
    SFILTERNODE sfn;
    LPFRC lpf;
};

struct SNDFIRSTATE
{
    float history[8];
    float coef[5];
    float cutLow;
    float cutHigh;
};

struct HPFSTATE
{
    SFILTERNODE sfn;
    SNDFIRSTATE fir;
};

// The two-input mixer filter: the second input is rendered into a buffer of its own that grows with the request.
struct MIXERSTATE
{
    SFILTERNODE sfn;
    float* ptempbuf;
    int tempbufframes;
};

CGS_STATIC_ASSERT((sizeof(MIXERSTATE) == 0x24), "PDB MIXERSTATE");
CGS_STATIC_ASSERT((sizeof(LPFRC) == 0xC), "PDB LPFRC");
CGS_STATIC_ASSERT((sizeof(LPFRCSTATE) == 0x28), "PDB LPFRCSTATE");
CGS_STATIC_ASSERT((offsetof(LPFRCSTATE, lpf) == 0x1C), "PDB LPFRCSTATE::lpf");
CGS_STATIC_ASSERT((sizeof(SNDFIRSTATE) == 0x3C), "PDB SNDFIRSTATE");
CGS_STATIC_ASSERT((offsetof(SNDFIRSTATE, coef) == 0x20), "PDB SNDFIRSTATE::coef");
CGS_STATIC_ASSERT((offsetof(SNDFIRSTATE, cutLow) == 0x34), "PDB SNDFIRSTATE::cutLow");
CGS_STATIC_ASSERT((sizeof(HPFSTATE) == 0x58), "PDB HPFSTATE");
CGS_STATIC_ASSERT((offsetof(HPFSTATE, fir) == 0x1C), "PDB HPFSTATE::fir");
CGS_STATIC_ASSERT((sizeof(CListNode) == 4), "PDB CListNode");
CGS_STATIC_ASSERT((sizeof(CListStack) == 4), "PDB CListStack");

extern SNDMIXSTATE sndmix;        // ARTIST 0x83277718
extern SNDMIXFXSTATE sndfx;       // ARTIST 0x83277608
extern SNDDRV snddrv;             // ARTIST 0x83277620
extern short sndvoicereserved[6]; // ARTIST 0x83277610 (the audio MAP's public sndvoicereserved: the voices an allocation holds)
extern CListStack* fxBusesLinkList; // ARTIST 0x8327761C

// ---- the per-codec filter states (the PDB's UNPACK*STATE; every one starts with the SFILTERNODE header) ---------------
struct UNPACKFSTATE
{
    SFILTERNODE sfn;
    char* psample;
    unsigned int curframe;
    unsigned int totalframes;
};

struct UNPACKLFSTATE
{
    SFILTERNODE sfn;
    char* psample;
    unsigned int curframe;
    unsigned int sustainstart;
    unsigned int sustainend;
};

struct UNPACKPFSTATE
{
    SFILTERNODE sfn;
    char* psample;
    int totalframes;
    int curframe;
    int packetinstancehandle;
    unsigned int prevframesunpacked;
    unsigned char samplechan;
    char pad[3];
};

struct UNPACKXAFSTATE
{
    SFILTERNODE sfn;
    Snd::CEAXABLKDecf* pDecoder;
    unsigned char* psample;
    int totalframes;
    int curframe;
};

struct UNPACKXALFSTATE
{
    SFILTERNODE sfn;
    Snd::CEAXABLKDecf* pDecoder;
    int curframe;
    int loopstart;
    int loopend;
    void* ploop;
    int platformver;
    unsigned char* psample;
    int totalframes;
    int startblockmet;
    int feddatabeforess;
    int sustainstart;
    int sustainend;
    float sustainstarts1;
    float sustainstarts2;
};

struct UNPACKXAPFSTATE
{
    SFILTERNODE sfn;
    Snd::CEAXABLKDecf* pDecoder;
    unsigned char* psample;
    int totalframes;
    int curframe;
    int platformver;
    int packetinstancehandle;
    unsigned int prevframesunpacked;
    unsigned char samplechan;
    char pad[2];
};

struct UNPACKMTFSTATE
{
    SFILTERNODE sfn;
    unsigned int totalframes;
    unsigned int curframe;
    int platformver;
    Snd::CMTBLKDecf* pDecoder;
};

struct UNPACKMTLFSTATE
{
    SFILTERNODE sfn;
    Snd::CMTBLKDecf* pDecoder;
    int curframe;
    int loopstart;
    int loopend;
    void* ploop;
};

struct UNPACKMTPFSTATE
{
    SFILTERNODE sfn;
    unsigned char* psample;
    int totalframes;
    int packetinstancehandle;
    unsigned int prevframesunpacked;
    unsigned short curframe;
    int platformver;
    Snd::CMTBLKDecf* pDecoder;
    unsigned char samplechan;
    char pad[3];
};

// The EALayer3 filters (PDB): one decoder shared by the two channels of a stereo voice; the first requester decodes both and
// parks the second one's frames in pRightBuf, requestdecoded counts what each took.
struct EALAYER3_DECODESTATE
{
    Snd::CEALayer3DecF* decoder;
    float* pRightBuf;
    int rightBufSize;
    unsigned short requestdecoded[2];
    int curframe;
    int totalframes;
    unsigned char numchannels;
    unsigned char refCount;
};

struct UNPACKEALAYER3STATE
{
    SFILTERNODE sfn;
    EALAYER3_DECODESTATE* pdecstate;
};

struct EALAYER3L_DECODESTATE
{
    Snd::CEALayer3DecF* decoder;
    float* pRightBuf;
    int rightBufSize;
    unsigned short requestdecoded[2];
    int refCount;
};

struct UNPACKEALAYER3LSTATE
{
    SFILTERNODE sfn;
    EALAYER3L_DECODESTATE* pdecstate;
    int curframe;
    int numchannels;
    int loopstart;
    int loopend;
    unsigned char* ploop;
};

struct EALAYER3P_DECODESTATE
{
    Snd::CEALayer3DecF* decoder;
    float* pRightBuf;
    int rightBufSize;
    unsigned short requestdecoded[6];
    int refCount;
};

struct UNPACKEALAYER3PSTATE
{
    SFILTERNODE sfn;
    EALAYER3P_DECODESTATE* pdecstate;
    int totalframes;
    int curframe;
    int prevframesunpacked;
    int packetinstancehandle;
    unsigned char* psample;
    unsigned char numchannels;
    unsigned char samplechan;
    char pad[2];
};

// The resampler's state (RSFSTATE, 0x3C): the pitch step in 16.16 source samples per output, the fractional phase at
// block entry and the kernel (linear `rsflc` or cubic `rsfcc`).
struct RSFSTATE
{
    SFILTERNODE sfn;
    unsigned int incr16_16;
    unsigned int acc16_16;
    void (*rsf)(int, float*, float*, unsigned int*, unsigned int*, unsigned int, unsigned int);
    short firstdone;
    short centersample;
    float history[4];
};

// The time-stretch filter's state (TIMESTRETCHSTATE, 0x1834).
struct TIMESTRETCHSTATE
{
    SFILTERNODE sfn;
    unsigned char* psideband;
    int packetinstancehandle;
    float stretchratio;
    float sampleerror;
    int windowsize;
    int framesleft;
    int inputsamples;
    int outputsamples;
    int outputstart;
    float input[510];
    float output[1020];
    float* plocalsrc;
    int srcBufSize;
    int staticPingPongBufSize;
};

CGS_STATIC_ASSERT((sizeof(TIMESTRETCHSTATE) == 0x1834), "PDB TIMESTRETCHSTATE");
CGS_STATIC_ASSERT((offsetof(TIMESTRETCHSTATE, stretchratio) == 0x24), "PDB TIMESTRETCHSTATE::stretchratio");
CGS_STATIC_ASSERT((offsetof(TIMESTRETCHSTATE, input) == 0x40), "PDB TIMESTRETCHSTATE::input");
CGS_STATIC_ASSERT((offsetof(TIMESTRETCHSTATE, plocalsrc) == 0x1828), "PDB TIMESTRETCHSTATE::plocalsrc");
CGS_STATIC_ASSERT((sizeof(UNPACKFSTATE) == 0x28), "PDB UNPACKFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKLFSTATE) == 0x2C), "PDB UNPACKLFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKPFSTATE) == 0x34), "PDB UNPACKPFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKXAFSTATE) == 0x2C), "PDB UNPACKXAFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKXALFSTATE) == 0x54), "PDB UNPACKXALFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKXAPFSTATE) == 0x3C), "PDB UNPACKXAPFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKMTFSTATE) == 0x2C), "PDB UNPACKMTFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKMTLFSTATE) == 0x30), "PDB UNPACKMTLFSTATE");
CGS_STATIC_ASSERT((sizeof(UNPACKMTPFSTATE) == 0x3C), "PDB UNPACKMTPFSTATE");
CGS_STATIC_ASSERT((offsetof(UNPACKMTPFSTATE, curframe) == 0x2C), "PDB UNPACKMTPFSTATE::curframe");
CGS_STATIC_ASSERT((offsetof(UNPACKMTPFSTATE, pDecoder) == 0x34), "PDB UNPACKMTPFSTATE::pDecoder");
CGS_STATIC_ASSERT((offsetof(UNPACKXALFSTATE, sustainstarts2) == 0x50), "PDB UNPACKXALFSTATE::sustainstarts2");
CGS_STATIC_ASSERT((sizeof(RSFSTATE) == 0x3C), "PDB RSFSTATE");
CGS_STATIC_ASSERT((offsetof(RSFSTATE, history) == 0x2C), "PDB RSFSTATE::history");
