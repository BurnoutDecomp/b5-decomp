// ============================================================================
// GameSource/Replays/BrnReplayModule_Prepare.cpp
//
// BrnReplays::ReplayModule prepare, release and serialiser registration.
//
// WHAT THEY ARE FOR: StoreSerialisers is the ONLY place in the engine that gives any
// BrnReplays::BaseSerialiser its stream buffer and its STATIC buffer, and Prepare is what
// acquires the linear region they are carved from. Until they ran,
// BrnEffects::EffectsModule::Update returned at its `GetStaticLayout() == 0` guard
// before it ever reached HandleWheels -- so no tyre marks, sparks, debris or Lion effects.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/BrnReplayModule.cpp"
#include "GameSource/Replays/BrnReplayModule.h"
#include "GameSource/Replays/BrnReplayRequestInterface.h"        // ReplayIO::RequestInterface
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"          // BaseSerialiser
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"  // AllocatorList
#include "GameSource/Resource/BrnResourceAllocator.h"               // GetDebugAllocator
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"       // CgsMemory::LinearMalloc
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnReplays
{
    // ARTIST ReplayModule::Prepare @0x82652768. Preserve the derived stage
    // comparisons, base Prepare/Register order, allocator bank, and allocation order.
    bool ReplayModule::Prepare(const BrnResource::GameDataIO::AllocatorList* lpAllocatorList)
    {
        // ARTIST 0x82652784..0x82652794 tests the stage as `< 1`, `== 1`, `< 3`: START and MANAGER are two
        // case labels with their own (here empty) START arm that fall into one body (0x826527C4), where stacked
        // labels would be one range test (`< 2`). The "Invalid Stage" block is laid out first (0x82652798), while
        // the PS3 line table (BrnReplayModule.cpp:146..:199) has the cases first and `default:` last.
        switch (mePrepareStage)
        {
        case E_PREPARE_STAGE_START:
            ;   // empty arm: falls into E_PREPARE_STAGE_MANAGER (see above)
        case E_PREPARE_STAGE_MANAGER:
            mePrepareStage = E_PREPARE_STAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                return false;

            mDebugComponent.Register();
            mpLinearMalloc = lpAllocatorList->GetLinearAllocator(KI_REPLAY_LINEAR_BANK);
            mpLinearMalloc->SetAlignment(16);
            mpcPrimaryStreamBuffer =
                static_cast<char*>(mpLinearMalloc->Malloc(0x80000));
            mpcHeaderStreamBuffer =
                static_cast<char*>(mpLinearMalloc->Malloc(0x4000));
            mpSecondaryStreamBuffer = static_cast<MemBuffer*>(
                BrnResource::GetDebugAllocator()->AllocateMemoryResource(0x80048, 16, 0));
            mpcHeaderBuffer =
                static_cast<char*>(mpLinearMalloc->Malloc(0x20000));
            break;
        case E_PREPARE_STAGE_DONE:
            break;
        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 218);
            return false;
        }

        mePrepareStage = E_PREPARE_STAGE_MANAGER;
        meReleaseStage = E_RELEASE_STAGE_START;
        return true;
    }

    // ARTIST 8264B400 uses the Replay release stage before the base release.
    bool ReplayModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASE_STAGE_START:
            meReleaseStage = E_RELEASE_STAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            break;

        case E_RELEASE_STAGE_MANAGER:
            meReleaseStage = E_RELEASE_STAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            break;

        case E_RELEASE_STAGE_DONE:
            break;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 268);
            return false;
        }

        meReleaseStage = E_RELEASE_STAGE_MANAGER;
        mePrepareStage = E_PREPARE_STAGE_START;
        return true;
    }

    // =========================================================================================
    // ReplayModule::StoreSerialisers (ARTIST 0x8264B600; DWARF BrnReplayModule.cpp:1303 liIndex, :1312 lpSerialiser,
    // :1324 the streamed allocation assert; calls RequestInterface::GetSerialiser, called out of line, twice per slot).
    // Every member write after the slot is adopted goes through mapSerialisers[liIndex] again (ARTIST reloads
    // `lwz r11,0(r31)` after each call); lpSerialiser only feeds the compare and the store.
    // =========================================================================================
    void ReplayModule::StoreSerialisers(const ReplayIO::RequestInterface* lpInterface)
    {
        for (s32 liIndex = 0; liIndex < KI_NUM_SERIALISERS; ++liIndex)
        {
            if (lpInterface->GetSerialiser(liIndex) != 0)
            {
                BaseSerialiser* lpSerialiser = lpInterface->GetSerialiser(liIndex);
                if (mapSerialisers[liIndex] != lpSerialiser)
                {
                    if (mapSerialisers[liIndex] != 0 && mapSerialisers[liIndex]->mpBuffer != 0)
                    {
                        CGS_FAIL_STREAM_AT("Don't currently support runtime de-allocation of serialisers - see "
                                           "Chris if you REALLY need this\n", CGS_ARTIST_FILE, 1713);
                        mapSerialisers[liIndex]->mpBuffer = 0;
                    }

                    mapSerialisers[liIndex] = lpSerialiser;

                    if (lpSerialiser->miBufferSize > 0)
                    {
                        mapSerialisers[liIndex]->mpBuffer =
                            mpLinearMalloc->Malloc(static_cast<size_t>(lpSerialiser->miBufferSize));
                        CGS_ASSERT_STREAM_AT(mapSerialisers[liIndex]->mpBuffer != 0,
                                             "Could not allocate stream buffer for serialiser "
                                                 << mapSerialisers[liIndex]->macName << "\n",
                                             CGS_ARTIST_FILE, 1728);
                    }
                    else
                    {
                        lpSerialiser->mpBuffer = 0;
                    }

                    if (mapSerialisers[liIndex]->miStaticBufferSize > 0)
                    {
                        mapSerialisers[liIndex]->mpStaticBuffer =
                            mpLinearMalloc->Malloc(static_cast<size_t>(mapSerialisers[liIndex]->miStaticBufferSize));
                        CGS_ASSERT_STREAM_AT(mapSerialisers[liIndex]->mpStaticBuffer != 0,
                                             "Could not allocate static buffer for serialiser "
                                                 << mapSerialisers[liIndex]->macName << "\n",
                                             CGS_ARTIST_FILE, 1737);
                    }
                    else
                    {
                        mapSerialisers[liIndex]->mpStaticBuffer = 0;
                    }
                }
            }
        }
    }
}

#undef CGS_ARTIST_FILE
