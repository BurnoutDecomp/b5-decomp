#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsDeAllocatePoolModuleState.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"
#include "GameShared/GameClasses/System/Resource/CgsEntryListResource.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\PoolModuleStates/CgsDeAllocatePoolModuleState.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// THIS TU (GameShared/.../PoolModuleStates/CgsDeAllocatePoolModuleState.cpp) -- the polled
// "deallocating" step the PoolModule runs once per frame:
//   CgsResource::DeAllocatePoolModuleState::Update @ 0x828DA830
// Bodied store-for-store against the X360 asm; members are referenced by name (offsets verified
// in the owning header). The X360 invalid-state assert that streams a formatted message into the
// debug buffer through the shared stream assertion macros.

namespace CgsResource
{
    // Inlined by PoolModule::Construct at ARTIST 828FC0B8.
    void DeAllocatePoolModuleState::Construct(PoolModule* lpPoolModule)
    {
        muState = E_STATE_IDLE;
        mpPoolModule = lpPoolModule;
        miFramesRemaining = 0;
        mbGotPendingAllocationRequest = false;
    }

    // ARTIST 828F7DC8. Leave zero-reference resources in the pool's purgatory
    // countdown. RemoveReference's immediate native cleanup is not this path.
    void DeAllocatePoolModuleState::Begin(Pool* lpPool, ID lListId)
    {
        CGS_ASSERT_STREAM_AT(muState == E_STATE_IDLE || muState == E_STATE_COUNTING,
            "Can not de-allocate unless in idle/de-allocating state\n", CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE, 66);
        muState = E_STATE_COUNTING;
        const s32 liDelay = lpPool->GetRefCountThreshold();
        if (miFramesRemaining < liDelay)
            miFramesRemaining = liDelay;

        s32 liListIndex;
        Entry* lpListEntry = lpPool->FindResource(lListId, false, 2, &liListIndex);
        CGS_ASSERT_STREAM_AT(lpListEntry != 0, "Dynamically created list resource is not loaded\n", CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE, 82);
        const EntryListResource* lpList = static_cast<const EntryListResource*>(
            lpListEntry->GetResourceMemory().m_baseResources[0]);
        CGS_ASSERT_STREAM_AT(lpPool->GetEntryRefCount(liListIndex) > 0, "Decrementing ref count on zero count resource\n", CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE, 88);
        lpPool->DecEntryRefCount(liListIndex);

        for (u32 lu = 0; lu < lpList->muNumEntries; ++lu)
        {
            Pool* lpOwner = 0;
            s32 liIndex;
            Entry* lpEntry = lpPool->FindResourceWithDependencies(
                lpList->mIds[lu], &lpOwner, false, 2, &liIndex);
            CGS_ASSERT_STREAM_AT(lpEntry != 0, "Could not unload resource as it wasn't found in the pool\n", CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE, 113);
            CGS_ASSERT_STREAM_AT(lpOwner->GetEntryRefCount(liIndex) > 0, "Decrementing ref count on zero count resource\n", CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE, 124);
            lpOwner->DecEntryRefCount(liIndex);
        }
    }

    // ARTIST 0x828DA830. The settling state succeeds at zero frames and
    // decrements the signed counter until that point.
    DeAllocatePoolModuleState::EDeAllocateResult DeAllocatePoolModuleState::Update()
    {
        switch (muState)
        {
        case E_STATE_IDLE:
            return E_RESULT_SUCCESS;

        case E_STATE_COUNTING:
            if (miFramesRemaining == 0)
            {
                muState = E_STATE_IDLE;
                return E_RESULT_SUCCESS;
            }
            --miFramesRemaining;
            return E_RESULT_PEND;

        default:
            CGS_FAIL_STREAM_AT("Deallocate state is invalid\n", CGS_ARTIST_CGSDEALLOCATEPOOLMODULESTATE_FILE, 169);
            return E_RESULT_ERROR;
        }
    }

}
