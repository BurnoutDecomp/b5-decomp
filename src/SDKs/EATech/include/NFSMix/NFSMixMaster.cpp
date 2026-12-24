#include "SDKs/EATech/include/NFSMix/NFSMixMaster.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixMap.hpp"        // complete type
#include "SDKs/EATech/include/NFSMix/NFSMixMapState.hpp"
#include "SDKs/EATech/include/NFSMix/MixerAllocator.hpp"   // off_83250004 mixer allocator

// ===========================================================================
//  NFSMixMaster -- ctor/dtor bodies, store-for-store from BURNOUT_X360_ARTIST.XEX.
//  See NFSMixMaster.hpp for the layout rationale (ARTIST-verified).
// ===========================================================================

// off_83250008 -- the process-wide NFSMixMaster singleton pointer. The ctor stores
// `this` here; the dtor clears it. Modelled as a TU-local global (the only writers
// are these two bodies in the ARTIST asm).
NFSMixMaster* g_pNFSMixMaster = 0;

// ---------------------------------------------------------------------------
// NFSMixMaster::NFSMixMaster @0x82B45740
//   off_83250008 = this;                       (install the singleton)
//   for (i=0; i<25; ++i) m_StateRefCount[i]=0; (addi r11,r3,0xC; bdnz x0x19)
//   m_pMainMixMapData = 0;  (+0x04)   m_pMainMixMap = 0;  (+0x00)
//   mNumStates = 0;         (+0x08)   m_bMapReady = 0;    (+0x70, stb)
//   m_pMixMaster = 0;       (+0x7C)
// (the X360 leaves +0x74 m_pSBActiveMasks and +0x78 m_LoadMapID untouched here;
//  CreateMainMainMap sets +0x74, and the load path sets +0x78.)
// ---------------------------------------------------------------------------
NFSMixMaster::NFSMixMaster()
{
    g_pNFSMixMaster = this;

    for (int li = 0; li < 25; ++li)
        m_StateRefCount[li] = 0;

    m_pMainMixMapData = 0;
    m_pMainMixMap     = 0;
    mNumStates        = 0;
    m_bMapReady       = false;
    m_pMixMaster      = 0;
}

// ---------------------------------------------------------------------------
// NFSMixMaster::~NFSMixMaster @0x82B45780
//   off_83250008 = 0;                          (clear the singleton)
//   if (m_pMainMixMap) { (*vt[0])(m_pMainMixMap, 1); m_pMainMixMap = 0; }
//     -- the X360 calls the main map's scalar-deleting destructor (vtable slot 0,
//        deleting-flag = 1), i.e. `delete m_pMainMixMap`. NFSMixMap is now homed (with
//        a virtual dtor), so the faithful virtual delete is expressed directly.
// ---------------------------------------------------------------------------
NFSMixMaster::~NFSMixMaster()
{
    g_pNFSMixMaster = 0;

    if (m_pMainMixMap)
    {
        delete m_pMainMixMap;
        m_pMainMixMap = 0;
    }
}

// ---------------------------------------------------------------------------
// NFSMixMaster::CreateMainMainMap @0x82B45868 -- CreateMainMainMap(this, a2, a3)
//   m_pMixMaster = this;        (+0x7C, stw r30)
//   m_bMapReady  = 0;           (+0x70, stb)
//   r3 = mixerSystem->Alloc(0x234, "NFSMixMap", 0);   (off_83250004 vtable+8)
//   if (r3) NFSMixMap::NFSMixMap(r3);                     (placement ctor)
//   m_pMainMixMap = r3;         (+0x00)
//   NFSMixMap::Init(r3, this);                            (Init(map, this))
//   m_pSBActiveMasks  = a3;     (+0x74)
//   m_pMainMixMapData = a2;     (+0x04)
// ---------------------------------------------------------------------------
void NFSMixMaster::CreateMainMainMap(int* lpMapData, int* lpSBActiveMasks)
{
    m_pMixMaster = this;
    m_bMapReady  = false;
    m_pMainMixMap = new ("NFSMixMap") NFSMixMap();
    m_pMainMixMap->Init(this);
    m_pSBActiveMasks  = lpSBActiveMasks;
    m_pMainMixMapData = lpMapData;
}

// ---------------------------------------------------------------------------
// NFSMixMaster::ProcessMixMap @0x82B45A88 -- per-frame drive.
//   if (m_bMapReady == 0) return;                 (lbz 0x70; beqlr)
//   m_pMainMixMap->ProcessMixMap(dt, camstate);   (tail-call vtable slot 2)
// ---------------------------------------------------------------------------
void NFSMixMaster::ProcessMixMap(float lfDeltaTime, int liCamState)
{
    if (!m_bMapReady)            // +0x70
        return;
    m_pMainMixMap->ProcessMixMap(lfDeltaTime, liCamState); // vtable[2]
}

// NFSMixMaster::InitMixMap -- build the main mix map. Its callees (InitMixMap,
// CreateMainMapState, AllocateInputArrays, InitMainMapStates, ...) are in NFSMixMap.cpp.
void NFSMixMaster::InitMixMap()
{
    m_pMainMixMap->InitMixMap(m_pMainMixMapData, m_pMainMixMap);
    m_pMainMixMap->AllocateMixerMemory();

    for (int liState = 0; liState < mNumStates; ++liState)
        m_StateRefCount[liState] = m_pMainMixMap->GetMapStateCopies(liState);

    for (int liState = 0; liState < mNumStates; ++liState)
    {
        for (int liCopy = 0; liCopy < m_StateRefCount[liState]; ++liCopy)
            m_pMainMixMap->CreateMainMapState(liState, m_StateRefCount[liState], liCopy);
    }

    m_pMainMixMap->AllocateInputArrays();

    for (int liState = 0; liState < mNumStates; ++liState)
    {
        for (int liCopy = 0; liCopy < m_pMainMixMap->m_StateRefCount[liState]; ++liCopy)
        {
            NFSMixMapState* lpState = m_pMainMixMap->m_pStateProcs[liState]->GetMixMapProc(liCopy);
            lpState->CreateSubMixChannels();
            lpState->CreateMasterMixChannels();
        }
    }

    m_pMainMixMap->InitMainMapStates();
    m_bMapReady = true;
}

// NFSMixMaster::DestroyMainMainMap @0x82B457E0 (targeted export 2026-08-07) -- tear
// down the owned main map + the load bookkeeping. The console: DestroyMainMixMap on
// the map, then (*vt[0])(map, 1) == the NFSMixMap scalar-deleting dtor, null the
// slot; m_bMapReady = 0 (unconditional stb 0x70); null m_pMainMixMapData if set.
void NFSMixMaster::DestroyMainMainMap()
{
    if (m_pMainMixMap)
    {
        m_pMainMixMap->DestroyMainMixMap();
        delete m_pMainMixMap;
        m_pMainMixMap = 0;
    }
    m_bMapReady = false;
    if (m_pMainMixMapData)
        m_pMainMixMapData = 0;
}
// NFSMixMaster::AssignSFXCallbacks @0x82B45A80 -- forward the SFX-callback owner into
// the main map (tail-call NFSMixMap::AssignSFXCallbacks @0x82B481B8, homed; the
// console derefs m_pMainMixMap unguarded -- reproduced).
void NFSMixMaster::AssignSFXCallbacks(void* lpOwner)
{
    m_pMainMixMap->AssignSFXCallbacks(lpOwner);
}
