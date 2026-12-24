#pragma once

#include "SDKs/EATech/include/NFSMix/MixerAllocator.hpp"   // g_pMixerAllocator

// ===========================================================================
//  MixerMemBase -- the EATech audio-mixer heap-allocation base class shared by
//  the NFS mix system (NFSMixMaster / NFSMixMap / NFSMixMapState) and parts of
//  the Nicotine snapshot mixer.
//
//  The X360 audio PDB shows `class MixerMemBase [sizeof = 1] {}` -- a
//  data-less base whose only role is to route operator new/delete through the
//  mixer's own allocator. Modelled as an EMPTY base so every derived class is
//  empty-base-optimised and its first real member lands at +0x00, exactly as the
//  X360 layout (verified: NFSMixMaster's first member m_pMainMixMap is at +0x00
//  with the MixerMemBase base contributing 0 bytes).
//
//  Global type (no namespace), matching the EA mangled names (e.g.
//  ??0NFSMixMaster ... : public MixerMemBase). The class holds only
//  the allocator-routing operator new/delete.
// ===========================================================================

class MixerMemBase
{
public:
    // The tagged forms name the block for the mixer allocator. ARTIST inlines them into
    // IDynamicMixer::CreateInstance (0x82B44AF0 / 0x82B44B34 / 0x82B44B9C) and
    // SnapshotMixer::InitSnapshots (0x82B473C4 / 0x82B474B8), and keeps the matching
    // tagged delete at 0x82B44A50.
    static void* operator new(size_t luSize, const char* lpcName)
    {
        return g_pMixerAllocator->Alloc(luSize, lpcName, 0);
    }
    static void* operator new[](size_t luSize, const char* lpcName)
    {
        return g_pMixerAllocator->Alloc(luSize, lpcName, 0);
    }

    static void operator delete(void* lpBlock) { g_pMixerAllocator->Free(lpBlock, 0); }
    static void operator delete[](void* lpBlock) { g_pMixerAllocator->Free(lpBlock, 0); }
    static void operator delete(void* lpBlock, const char* lpcName) { g_pMixerAllocator->Free(lpBlock, 0); }
    static void operator delete[](void* lpBlock, const char* lpcName) { g_pMixerAllocator->Free(lpBlock, 0); }
};
