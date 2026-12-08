#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/sndhal.h"
#include "rw/audio/core/PlugIn.h"
#include <cstddef>
#include <cstring>

using rw::audio::core::System;

namespace Snd
{
    void* (*CODANew)(u32);
    void (*CODADelete)(void*);

    namespace Coda
    {
        // ARTIST 0x82F883DC initially points at memcpy, then at the folded copy thunk.
        void* (*gpMemCpy)(void*, const void*, u32) = &std::memcpy;
    }
}

// The audio MAP's public mixer structures (sndtypes.h); ARTIST 0x83277608 / 0x83277620 / 0x83277718.
SNDMIXFXSTATE sndfx;
SNDDRV snddrv;
SNDMIXSTATE sndmix;
CListStack* fxBusesLinkList;                // ARTIST 0x8327761C

static s32 giFxGlobalsCreated;              // ARTIST 0x83277CA0

// The init functions are global C++ functions of the library (the audio MAP: ?SFILTER_unpackfinit@@YAXPAXPAUUNPACKINITPARAMS@@@Z
// and the eight siblings), defined in sndfilter.cpp.
void SFILTER_unpackfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpacklfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackpfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackxafinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackxalfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackxapfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackmtfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackmtlfinit(void*, UNPACKINITPARAMS*);
void SFILTER_unpackmtpfinit(void*, UNPACKINITPARAMS*);

// ARTIST 0x82B7BAB0 and 0x82B7BAD0.
extern "C" void* SNDI_New(u32 auSize)
{
    return System::GetInstance()->Alloc(auSize, "New Dummy ID", 16, 0);
}

extern "C" void SNDI_Delete(void* apBlock)
{
    System::GetInstance()->Free(apBlock, 0);
}

// ARTIST 0x82B6FC80 is also used as the RSA signature copy thunk.
static void* CopySamples(void* apDest, const void* apSource, u32 auBytes)
{
    return std::memcpy(apDest, apSource, auBytes);
}

// ARTIST 0x82B7B360. The first allocation packs buffer pointers, mix flags and tail samples.
extern "C" void MIX_createFxglobals()
{
    const u32 luFxBytes = (sizeof(f32*) + sizeof(s32) + sizeof(f32)) * Snd9::gMaxFxBuses;
    sndfx.inbuf = static_cast<f32**>(
        System::GetInstance()->Alloc(luFxBytes, "Global FX mems", 16, 0));
    // One allocation packs the buffer pointers, the active flags and the tail samples (ARTIST 0x82B7B3B8..0x82B7B3C8
    // derives both views from the block's address and the bus count).
    sndmix.wetbusactive = reinterpret_cast<s32*>(sndfx.inbuf + Snd9::gMaxFxBuses);
    sndmix.stoppedvoiceaccwet = reinterpret_cast<f32*>(sndmix.wetbusactive + Snd9::gMaxFxBuses);
    std::memset(sndfx.inbuf, 0, luFxBytes);

    fxBusesLinkList = static_cast<CListStack*>(
        System::GetInstance()->Alloc(sizeof(CListStack) * Snd9::gMaxFxBuses,
                      "Global FX mems", 16, 0));
    std::memset(fxBusesLinkList, 0, sizeof(CListStack) * Snd9::gMaxFxBuses);
    giFxGlobalsCreated = 1;
}

// ARTIST 0x82B7B418. Read each link before releasing its node.
extern "C" void MIX_destroyFxglobals()
{
    if (!giFxGlobalsCreated)
        return;

    System::GetInstance()->Free(sndfx.inbuf, 0);
    for (s32 i = 0; i < Snd9::gMaxFxBuses; ++i)
    {
        if (!fxBusesLinkList[i].IsEmpty())
        {
            CListNode* lpNode = fxBusesLinkList[i].GetHead();
            while (lpNode)
            {
                CListNode* lpNext = lpNode->GetNext();
                System::GetInstance()->Free(lpNode, 0);
                lpNode = lpNext;
            }
        }
    }
    System::GetInstance()->Free(fxBusesLinkList, 0);
    giFxGlobalsCreated = 0;
}

// ARTIST 0x82B7B4D8. The XDK emits the single-precision fused multiply-add.
extern "C" void mixc(s32 aiCount, f32 afGain, void* apSource, void* apDest)
{
    const f32* lpSource = static_cast<const f32*>(apSource);
    f32* lpDest = static_cast<f32*>(apDest);
    for (s32 i = 0; i < aiCount; ++i)
        lpDest[i] = lpSource[i] * afGain + lpDest[i];
}

// ARTIST 0x82B7CB98. Keep the unscaled signed PCM amplitude.
extern "C" void decode16x87(s32 aiCount, s16* apSource, f32* apDest)
{
    for (s32 i = 0; i < aiCount; ++i)
        apDest[i] = static_cast<f32>(apSource[i]);
}

// ARTIST 0x82B859B8.
extern "C" void MIXI_initunpackmt()
{
    sndmix.filterunpackinit[1][0] = SFILTER_unpackmtfinit;
    sndmix.filterunpacksize[1][0] = 0x2C;
    sndmix.filterunpackinit[1][2] = SFILTER_unpackmtpfinit;
    sndmix.filterunpacksize[1][2] = 0x3C;
    sndmix.filterunpackinit[1][1] = SFILTER_unpackmtlfinit;
    sndmix.filterunpacksize[1][1] = 0x30;
    sndmix.filterunpackinit[1][3] = SFILTER_unpackmtfinit;
    sndmix.filterunpacksize[1][3] = 0x2C;
    sndmix.filterunpackinit[1][5] = SFILTER_unpackmtpfinit;
    sndmix.filterunpacksize[1][5] = 0x3C;
    sndmix.filterunpackinit[1][4] = SFILTER_unpackmtlfinit;
    sndmix.filterunpacksize[1][4] = 0x30;
}

// ARTIST 0x82B85A40.
extern "C" void MIX_create(const MIXCONFIG* apParams)
{
    Snd::CODANew = SNDI_New;
    Snd::CODADelete = SNDI_Delete;
    Snd::Coda::gpMemCpy = CopySamples;
    std::memcpy(&sndmix.mc, apParams, sizeof(sndmix.mc));

    System::GetInstance()->Lock();
    MIX_createFxglobals();
    for (s32 i = 0; i < Snd9::gMaxFxBuses; ++i)
        sndmix.wetbusactive[i] = 0;

    for (s32 i = 0; i < 2; ++i)
    {
        void* lpAllocation = System::GetInstance()->Alloc(0x20BC, "Mixer Ping Pong Temp Buf", 16, 0);
        sndmix.punalignedtempbuf[i] = static_cast<f32*>(lpAllocation);
        // Leave the native 8-byte lead-in before aligning to 64 bytes (ARTIST 0x82B85B10 / 0x82B85B1C: addi 0x47,
        // rlwinm 0,0,0x19).
        sndmix.ptempbuf[i] = reinterpret_cast<f32*>(
            (reinterpret_cast<uintptr_t>(lpAllocation) + 0x47) & ~uintptr_t(0x3F));
    }
    for (s32 i = 0; i < sndmix.mc.outputchannels; ++i)
    {
        void* lpAllocation = System::GetInstance()->Alloc(0x840, "Mixer Output Buffer", 16, 0);
        sndmix.punalignedmixbuf[i] = static_cast<f32*>(lpAllocation);
        // Align to 64 bytes (ARTIST 0x82B85B5C / 0x82B85B68: addi 0x3F, rlwinm 0,0,0x19).
        sndmix.pmixbuf[i] = reinterpret_cast<f32*>(
            (reinterpret_cast<uintptr_t>(lpAllocation) + 0x3F) & ~uintptr_t(0x3F));
    }
    if (sndmix.mc.inputchannels)
    {
        const u32 luBytesPerVoice = sizeof(SNDMIXVOICE) +
                                    2 * sizeof(f32) * Snd9::gMaxFxBuses;
        sndmix.smv = static_cast<SNDMIXVOICE*>(
            System::GetInstance()->Alloc(luBytesPerVoice * sndmix.mc.inputchannels,
                          "Mixer Voice State", 16, 0));
        std::memset(sndmix.smv, 0,
                    (sizeof(SNDMIXVOICE) + 2 * sizeof(f32) * Snd9::gMaxFxBuses) *
                    sndmix.mc.inputchannels);
        // The per-bus gain rows follow the voice array in the allocation (ARTIST 0x82B85BD4..0x82B85BE0 forms the
        // address after the last voice).
        f32* lpGains = reinterpret_cast<f32*>(sndmix.smv + sndmix.mc.inputchannels);
        for (s32 i = 0; i < sndmix.mc.inputchannels; ++i)
        {
            sndmix.smv[i].wetbusgainprev = lpGains;
            lpGains += Snd9::gMaxFxBuses;
            sndmix.smv[i].wetbusgain = lpGains;
            lpGains += Snd9::gMaxFxBuses;
        }
    }
    System::GetInstance()->Unlock();

    sndmix.filterunpackinit[0][0] = SFILTER_unpackfinit;
    sndmix.filterunpacksize[0][0] = 0x28;
    sndmix.filterunpackinit[0][1] = SFILTER_unpacklfinit;
    sndmix.filterunpacksize[0][1] = 0x2C;
    sndmix.filterunpackinit[0][2] = SFILTER_unpackpfinit;
    sndmix.filterunpacksize[0][2] = 0x34;
    sndmix.filterunpackinit[0][3] = SFILTER_unpackxafinit;
    sndmix.filterunpacksize[0][3] = 0x2C;
    sndmix.filterunpacksize[0][4] = 0x54;
    sndmix.filterunpackinit[0][4] = SFILTER_unpackxalfinit;
    sndmix.filterunpackinit[0][5] = SFILTER_unpackxapfinit;
    sndmix.filterunpacksize[0][5] = 0x3C;
    MIXI_initunpackmt();
    sndmix.decode16 = decode16x87;
    sndmix.mix = mixc;

    for (s32 i = 0; i < sndmix.mc.outputchannels; ++i)
        std::memset(sndmix.pmixbuf[i], 0, 0x800);
}

// ARTIST 0x82B7BAE8. The aligned views are never handed to the allocator.
extern "C" void MIX_destroy()
{
    System::GetInstance()->Lock();
    MIX_destroyFxglobals();
    if (sndmix.smv)
    {
        System::GetInstance()->Free(sndmix.smv, 0);
        sndmix.smv = 0;
    }
    for (s32 i = 0; i < 2; ++i)
    {
        if (sndmix.punalignedtempbuf[i])
        {
            System::GetInstance()->Free(sndmix.punalignedtempbuf[i], 0);
            sndmix.punalignedtempbuf[i] = 0;
        }
    }
    for (s32 i = 0; i < sndmix.mc.outputchannels; ++i)
    {
        if (sndmix.punalignedmixbuf[i])
        {
            System::GetInstance()->Free(sndmix.punalignedmixbuf[i], 0);
            sndmix.punalignedmixbuf[i] = 0;
        }
    }
    System::GetInstance()->Unlock();
}
