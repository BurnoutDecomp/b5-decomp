#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceModuleIO.h"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"          // base
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"        // mReceiverQueue
#include "GameShared/GameClasses/System/Resource/CgsResourceModule.h"        // mResourceModule (the streaming engine)
#include "GameShared/GameClasses/Containers/CgsIndexedPool.h"                // mGameDataEventSlotPool
#include "GameSource/Resource/BrnGameDataEventSlot.h"                        // GameDataEventSlot (pool element)
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"           // GameDataIO::AllocatorList (mAllocatorList)
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"                   // maGeneratedLinearAllocators / mAudioStreamAllocator
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"                     // maGeneratedHeapAllocators
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModule.h"      // mAttribSysModule (X360 a1+399000)
#include "SharedClasses/DataLists/VehicleList.h"                             // mVehicleList (X360 a1+444336)
#include "SharedClasses/DataLists/ICEList.h"                                 // mICEList     (X360 a1+457664)
#include "SharedClasses/DataLists/WheelList.h"                               // mWheelList   (X360 a1+458696)
#include "SharedClasses/DataLists/ChallengeList.h"                           // mChallengeList (X360 a1+462800)
#include "SharedClasses/DataLists/BrnHudMessageController.h"                 // [gateui r3] mHudMessageController (X360 a1+416080 == 0x65950)
#include "SharedClasses/DataLists/BrnPopupController.h"                      // mPopupController (console +0x65974)
#include "GameSource/Resource/BrnResourceDebugComponent.h"                   // embedded GameData debug component
#include "GameSource/Resource/BrnDLCManager.h"                               // embedded DLC manager + debug component
#include "rw/rwcore_structs.h"                                               // rw::Resource / ResourceDescriptor (maGeneratedRaw*)
#include "GameShared/GameClasses/System/Resource/CgsLiveUpdateModule.h"
#include "GameShared/GameClasses/System/GameTalk/CgsGameTalk.h"
#include "GameShared/GameClasses/Development/DebugSystem/GameTalk/CgsDebugGameTalkInterface.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"

namespace CgsMemory { struct MemoryMap; }
namespace CgsGraphics { struct Im2dRenderBuffer; }
namespace rw { struct LinearResourceAllocator; namespace core { struct GeneralResourceAllocator; } }
namespace CgsResource { namespace ResourceIO { struct InputBuffer; } }       // handler param (by pointer)
namespace CgsResource { namespace Events { class LoadBundleResponse; class UnloadBundleResponse;
                                           struct AcquireResourceResponse; } } // response params (by pointer)
namespace CgsModule { struct Event; struct IOBufferStack; }                                        // pump param (by pointer)

// BrnResource::GameDataModule - Burnout's game-data streaming module: the ~480KB module that is
// the heart of resource loading. It embeds the CgsResource::ResourceModule (memory + pools +
// bundle loader + filesystem) and layers Burnout's game-data services on top (vehicles, wheels,
// traffic, world units, PVS, AI lanes, surfaces, props, attrib-sys vault, HUD messages, popups,
// freeburn challenges, ICE list, DLC). It is the module the loading machine drives via case 8
// (vtable prepare) while the loading screen / boot videos play.
//
// SOURCES (X360 ARTIST): ctor 0x827E3230, Construct 0x82671B90, Prepare 0x82673F38, Destruct
// 0x82664508, ConstructResourceModule 0x8266D570, CreateBanks 0x8266DA28, CreatePools 0x8266DB88,
// CreateAllocators 0x8266DD00, + the many ProcessGetXxxRequest game-data query handlers and the
// ProcessInternalXxxResponse resource-event handlers. The ctor embeds (by value): ResourceModule
// @a1+640, CgsAttribSys::AttribSysModule @a1+399000, 9x EA::Allocator::GeneralAllocator @a1+427416
// (stride 1312), the DLCManager + per-type IndexedLinkLists + HUD/popup controllers, etc.
//
namespace BrnResource
{
    namespace GameDataIO { struct GameDataAssetEvent; struct InputBuffer; struct OutputBuffer; }   // dispatcher/handler param (by pointer)

    class GameDataModule : public CgsModule::ModuleSingleBuffered
    {
        // The Resource debug component reads the event-slot pool through the
        // same typed GetNumUsed/GetNumFree members the X360 reads at +439320/+439322.
        friend class DebugComponent;

    public:
        void DebugReportPools(CgsResource::PoolModule::FPoolReportCallback lpfCallback, void* lpUserData);
        enum EPrepareStage
        {
            E_PREPARE_START = 0, E_PREPARE_BASE = 1, E_PREPARE_RESOURCE = 2, E_PREPARE_BANKS = 3,
            E_PREPARE_POOLS = 4, E_PREPARE_ALLOCATORS = 5, E_PREPARE_ATTRIBSYS = 6,
            E_PREPARE_GAMETALK = 7, E_PREPARE_LIVE_UPDATE = 8, E_PREPARE_DONE = 19,
            // The X360 numbers its data-table stages 9..14 (PrepareVehicleList 9,
            // PrepareFreeburnChallengeList 10, PrepareICEList 11, PrepareWheelList 12,
            // PrepareHudMessages 13, PreparePopups 14). The ones that are live here keep the
            // console's numbers. DLC stages 16-18 run before ATTRIBSYS (6).
            E_PREPARE_VEHICLE_LIST = 9,
            // [challenge-list wave 2026-08-27] X360 stage 10, PrepareFreeburnChallengeList
            // @0x8266C088 -- "OnlineChallenges.bndl" / "B5ChallengeList" into POOL 26.
            E_PREPARE_CHALLENGE_LIST = 10,
            E_PREPARE_ICE_LIST     = 11,
            E_PREPARE_WHEEL_LIST   = 12,
            // [gateui r3] X360 stage 13, PrepareHudMessages @0x8266C8E0 -- the HUD-message
            // table ("HudMessages.hm"). Live as of the gateui wave.
            E_PREPARE_HUD_MESSAGES = 13,
            // Stage 14, PreparePopups -- the overlay popup table ("Popups.pup") the overlays
            // director resolves every overlay request against.
            E_PREPARE_POPUPS       = 14,
            E_PREPARE_DLC          = 16,
            E_PREPARE_DLC_PATCH    = 17,
            E_PREPARE_DLC_PATCH_WAIT = 18
        };

        enum EReleaseStage
        {
            E_RELEASE_START = 0, E_RELEASE_DLC = 1, E_RELEASE_GAMETALK = 2,
            E_RELEASE_ATTRIBSYS = 3, E_RELEASE_DESTROY_ALLOCATORS = 4,
            E_RELEASE_DESTROY_POOLS = 5, E_RELEASE_DESTROY_BANKS = 6,
            E_RELEASE_RESOURCE = 7, E_RELEASE_BASE = 8, E_RELEASE_DONE = 9
        };

        // X360 @0x82671B90 Construct: event-slot pool capacity (96 slots wired inline:
        // `*(a1+439324) = 96` + element array @a1+439328 + free-index array @a1+443936).
        static const s32 KI_NUM_GAMEDATA_EVENT_SLOTS = 96;

        // DWARF BrnGameDataModule.h:135 lists the constructor and the destructor with no declaration line (implicit),
        // so the original had no user-declared constructor. KEPT as the verified baseline (FAKEMATCH, core r68): ARTIST's
        // out-of-line copy 0x827E3230 (940 B) is emitted by the implicit constructor wherever it is used; nothing in
        // BrnResourceUnity constructs the module, so only this declaration makes the unit emit it. Removing it
        // (measured, bmcheck over BrnResourceUnity.cpp and BrnGameDataModule.cpp) loses four exact functions that no other
        // object holds exact: GameDataModule::GameDataModule 0x827E3230, CgsAttribSys::AttribSysModule::AttribSysModule
        // 0x827DE9D0, BrnResource::DebugComponent::GetName 0x827DD200 and AttribSysGarbageCollector's scalar deleting
        // destructor 0x827DD340. Drop it when a unit that constructs GameDataModule (BrnGameModule's) holds them exact.
        GameDataModule();

        void Construct();   // 0x82671B90 (slot 0; the X360 takes NO arguments -- the old
                            // `const void* lpInitOptions` param here was fabricated)
        virtual bool Prepare(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                             const GameDataIO::InputBuffer* lpInputBuffer, GameDataIO::OutputBuffer* lpOutputBuffer);   // 0x82673F38
        bool Release();                               // deferred
        void Destruct();                              // deferred

        // @ 0x82674670 -- the per-frame pump: drain the GameDataIO::InputBuffer request
        // interface (raw CgsResource requests forward into the embedded ResourceModule input;
        // GameData-level requests route through ProcessGameDataEvent), then run the
        // ResourceModule. lpInputBuffer/lpOutputBuffer are the module's GameDataIO
        // InputBuffer/OutputBuffer (see the .cpp for the reconstructed slice + deferrals).
        enum EUpdateResult { E_RESULT_OK = 0, E_RESULT_REQUIRE_STALL = 1 };
        virtual EUpdateResult Update(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                                     const GameDataIO::InputBuffer* lpInputBuffer, GameDataIO::OutputBuffer* lpOutputBuffer);

        void RenderDebug(const GameDataIO::InputBuffer* lpInputBuffer);

    private:
        void ConstructResourceModule(); // ARTIST8266D570
        void RegisterResourceTypes(rw::IResourceAllocator* lpAllocator); // ARTIST82667EA8
        static void TextureRenderCallback(renderengine::Texture* lpTexture, Vector2 lvPosition,
            Vector2 lvSize, void* lpUserData, bool lbFlag0, bool lbFlag1); // ARTIST8266ACC8

        // Native asynchronous memory-map bring-up.
        bool CreateBanks(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);       // 0x8266DA28
        bool CreatePools(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);       // 0x8266DB88
        bool CreateAllocators(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);  // 0x8266DD00

        CgsResource::ResourceModule::EUpdateResult UpdateResourceModule(CgsModule::IOBufferStack* lpInputStack,
            CgsModule::IOBufferStack* lpOutputStack, const CgsResource::ResourceIO::InputBuffer* lpInput);

        // ---- GameData request dispatch (X360 addresses on each body) --------------------
        // Route one queued GameData-level event by its queue type id (26 load / 39 unload /
        // 49 get / 67 swap-out / 68 swap-in).
        void ProcessGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                  const CgsModule::Event* lpEvent, s32 liEventType);   // 0x826744F0

        // Dispatch a LoadGameDataEvent / GetGameDataEvent by the uncompressed prefix of its
        // CgsID (liSlotIndex -1 = allocate a fresh event slot).
        void ProcessLoadGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                      const GameDataIO::GameDataAssetEvent* lpEvent,
                                      s32 liSlotIndex);                                // 0x82671EA0
        void ProcessGetGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                     const GameDataIO::GameDataAssetEvent* lpEvent,
                                     s32 liSlotIndex);                                 // 0x82672268
        void ProcessUnloadGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                        const GameDataIO::GameDataAssetEvent* lpEvent,
                                        s32 liSlotIndex);                              // 0x826733F8 (deferred body)
        void ProcessSwapInCollisionWorldRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::SwapInCollisionWorldRequest* lpRequest); // ARTIST826717A8
        void ProcessSwapOutCollisionWorldRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::SwapOutCollisionWorldRequest* lpRequest); // ARTIST82671530

        // Fetch (liSlotIndex >= 0) or allocate (liSlotIndex < 0) an event slot and capture
        // the request event into it.
        GameDataEventSlot* GetGameDataEventSlot(const GameDataIO::GameDataAssetEvent* lpEvent,
                                                s32 liSlotIndex);                      // 0x826664A0

        // ---- the ProcessInternal*Response completion routing (THIS BATCH) ---------------
        // Update's mReceiverQueue drain (X360 0x82674670: response type 2/3/4/7/8 switch)
        // routes each CgsResource completion back out to the original requester's receiver
        // queue through the event slot staged at request time.
        void DispatchInternalResourceResponse(s32 liType, const CgsModule::Event* lpEvent,
                                              CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                              CgsAttribSys::AttribSysIO::InputBuffer* lpAttribInput);
        void ProcessInternalLoadBundleResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                               const CgsResource::Events::LoadBundleResponse* lpResponse);   // 0x82672630
        void ProcessInternalUnloadResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                           const CgsResource::Events::UnloadBundleResponse* lpResponse);     // 0x8266E3F0
        // X360 4th arg = the AttribSys module input buffer the vault-registration legs
        // forward into (asserted non-null @ cpp:3357). The attrib legs (40/50-attribs/66)
        // push Register/UnregisterVault requests into it with THIS module's attrib
        // receiver queue as the reply target and the event-slot index as the request's
        // miEventId; the slot stays staged until ProcessAttribSysRegisterVaultResponse /
        // ProcessUnregisterVehicleAttribsResponse completes it.
        void ProcessInternalAcquireResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                            const CgsResource::Events::AcquireResourceResponse* lpResponse,
                                            CgsAttribSys::AttribSysIO::InputBuffer* lpAttribModuleInputBuffer); // 0x826736D8
        void ProcessInternalInvalidateResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                               const CgsModule::Event* lpResponse);                          // 0x8266E5D8
        void ProcessInternalValidateResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                             const CgsModule::Event* lpResponse);                            // 0x8266E858

        // ---- the AttribSys completion routing (THIS BATCH) ------------------------------
        // Update's mAttribSysReceiverQueue drain (X360 0x82674670: reply type 3 -> vault
        // registered, 5 -> vault unregistered). The type-3 payload is the event-slot index
        // the acquire leg staged; the reply to the ORIGINAL requester echoes the captured
        // request (id 50/66, 32 bytes on the X360, asset-set lane 4 = ATTRIBS, no handle).
        void ProcessAttribSysRegisterVaultResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                   const CgsModule::Event* lpResponse);                      // 0x82666590
        void ProcessUnregisterVehicleAttribsResponse(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                     const CgsModule::Event* lpResponse);                    // 0x8266EAA0 (deferred body)

        // @ 0x82673258 -- the staged schema registration (Prepare stage 6 helper): stage 0
        // pushes RegisterSchema (the exe-baked schema .vlt/.bin blobs) into the AttribSys
        // input and runs the module's ProcessInputs directly, stage 1 waits for the
        // SchemaRegisteredResponse on mReceiverQueue, stage 2 reports done. Returns TRUE
        // when complete (Prepare advances), false while still registering.
        bool PrepareAttribSysSchemaResource(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                                             CgsAttribSys::AttribSysIO::InputBuffer* lpAttribModuleInputBuffer);

        // ---- the data-table prepares (Prepare stages 9 and 12) --------------------------
        // @0x8266C410 / @0x8266D1F8. Each is a six-state resumable machine on its own stage
        // word: push a LoadBundleRequest for the table's bundle into the ResourceModule
        // (pool 5), wait for the reply on mReceiverQueue, push an AcquireResourceRequest for
        // the named resource, wait, then hand the resolved handle to the embedded list
        // manager's AddListResource. Returns true only in the terminal state.
        bool PrepareVehicleList(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);   // 0x8266C410  "Vehicles/VehicleList.bundle" / "B5VehicleList"
        bool PrepareWheelList(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);     // 0x8266D1F8  "Wheels/WheelList.bundle"     / "B5WheelList"
        // [challenge-list wave 2026-08-27] @0x8266C088 -- Prepare stage 10. The SAME six-state
        // machine over "OnlineChallenges.bndl" / "B5ChallengeList", but on POOL 26 (`li r25,
        // 0x1A` at 0x8266C0F0, stored as BOTH the LoadBundleRequest's miPoolId @+0x8C and the
        // AcquireResourceRequest's miPoolId @+0x08) with mbAllowFailiure = TRUE (`li r11, 1`
        // stored at +0x90). Its terminal step feeds the handle to
        // BrnResource::ChallengeList::AddListResource @0x8267B598. Both string literals are the
        // IDA asm's own string comments on off_82F2A6F0 / off_82F2A718, and both are CONFIRMED
        // against the shipped bundle: HashString("B5ChallengeList") == 0x0D82D720 is exactly the
        // single resource id in build/game/ONLINECHALLENGES.BNDL (type 0x1001F).
        // Assert lines: cpp:716 / 769 / 776 / 803.
        bool PrepareFreeburnChallengeList(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);  // 0x8266C088
        // @0x8266CEB0 -- Prepare stage 11, the SAME six-state machine over
        // "Cameras.bundle" / "StandardICETakes" (both string literals read straight off the
        // asm's own string comments at off_82F2A6F8 / off_82F2A71C, and both confirmed by
        // hash against the shipped bundle: HashString("StandardICETakes") == 0x0DC0EE8F is
        // its type-65 ICETakeDictionary resource). Its terminal step feeds the handle to
        // BrnResource::ICEList::AddListResource -- UN-GATED 2026-08-01, once the take
        // runtime and the type-65 handler joined the link.
        bool PrepareICEList(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);       // 0x8266CEB0  "Cameras.bundle"              / "StandardICETakes"
        // [gateui r3] @0x8266C8E0 -- Prepare stage 13. The SAME six-state machine, but over
        // POOL 11 (not 5) and with mbAllowFailiure = 0, and its terminal step hands the
        // acquire RESPONSE straight to HudMessageController::AddMessages @0x8267D580.
        // BOTH string literals are the SAME pointer target, "HudMessages.hm" (off_82F2A730
        // is the bundle file, off_82F2A734 the resource name; IDA renders both loads with
        // that comment). MEASURED against the shipped bundle:
        // HashString("HudMessages.hm") == 0x1953150C, which is exactly the single resource
        // id in build/game/HUDMESSAGES.HM -- so the two pointers really are one string.
        // (Its sibling PreparePopups has the identical shape over "Popups.pup",
        // hash 0x2718168B == POPUPS.PUP's only resource id.)
        bool PrepareHudMessages(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);   // 0x8266C8E0  "HudMessages.hm"              / "HudMessages.hm"
        // Prepare stage 14: "Popups.pup" into pool 11 (mbAllowFailiure 0), terminal step hands
        // the acquire response to PopupController::AddPopupResource.
        bool PreparePopups(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack);

        enum EPrepareDataList
        {
            E_PREPARE_DATA_VEHICLES, E_PREPARE_DATA_CHALLENGES, E_PREPARE_DATA_ICE,
            E_PREPARE_DATA_WHEELS, E_PREPARE_DATA_HUD_MESSAGES, E_PREPARE_DATA_POPUPS
        };

        template <EPrepareDataList EList>
        bool PrepareDataListResource(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                                     s32& lriStage, const char* lpcBundleFileName,
                                     const char* lpcResourceName, s32 liPoolId,
                                     s32 liLoadReplyLine, s32 liAcquireReplyLine,
                                     s32 liAcquireIdLine, s32 liStageLine);

        // DWARF BrnGameDataModule.h:1023 / :1038: the id-prefix tests the three dispatchers use. ARTIST
        // reads each side as one 32-bit / 64-bit word (the dispatchers compare lacName against packed
        // constants, e.g. 0x5645485F 'VEH_' at 0x82671F04, cmpld 'TRAFLANE' at 0x82672064).
        bool CompareHashes32(const char* lpcFirst, const char* lpcSecond)
        {
            return *reinterpret_cast<const u32*>(lpcFirst) == *reinterpret_cast<const u32*>(lpcSecond);
        }
        bool CompareHashes64(const char* lpcFirst, const char* lpcSecond)
        {
            return *reinterpret_cast<const u64*>(lpcFirst) == *reinterpret_cast<const u64*>(lpcSecond);
        }

        // Shared completion-post helper (the X360 inlines this 40-byte response build in
        // every acquire/load-fail case): post a GameDataAssetEvent built from the slot's
        // captured request (+ the resolved handle / fail flag) to the requester's queue.
        void PostGameDataResponse(const GameDataEventSlot* lpSlot, s32 liResponseId,
                                  bool lbFailFlag, u32 luTypeLane,
                                  const void* lpResourceMemory, void* lpSourceEntry);

        // ---- the reconstructed world handlers --------------------------------------------
        void ProcessLoadWorldUnitRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                         const GameDataIO::GameDataAssetEvent* lpEvent,
                                         s32 liEventId, s32 liSlotIndex);              // 0x8266F5C8
        void ProcessGetWorldUnitRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                        const GameDataIO::GameDataAssetEvent* lpEvent,
                                        s32 liEventId, s32 liSlotIndex);               // 0x826705D0
        void ProcessUnloadWorldUnitRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                           const GameDataIO::GameDataAssetEvent* lpEvent,
                                           s32 liEventId, s32 liSlotIndex);            // 0x82671160
        void ProcessUnloadWorldCollisionRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                const GameDataIO::GameDataAssetEvent* lpEvent,
                                                s32 liEventId, s32 liSlotIndex);       // 0x826712A0
        void ProcessUnloadTrafficLanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex);
        void ProcessUnloadAILanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex);
        void ProcessUnloadPropInstancesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex);
        void ProcessGetICEMovieRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex);
        void ProcessUnloadPVSRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                     const GameDataIO::GameDataAssetEvent* lpEvent,
                                     s32 liEventId, s32 liSlotIndex);                  // 0x82671420
        void ProcessGetWorldCollisionRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                             const GameDataIO::GameDataAssetEvent* lpEvent,
                                             s32 liEventId, s32 liSlotIndex);           // 0x82670700
        void ProcessLoadPVSRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                   const GameDataIO::GameDataAssetEvent* lpEvent,
                                   s32 liEventId, s32 liSlotIndex);                    // 0x8266F9C0
        // The world-collision LOAD leg (dispatch id 32). ProcessLoadPVSRequest's shape plus the
        // collision-world invalidation guard; note there is NO paired GET -- case 32 of
        // ProcessInternalLoadBundleResponse is terminal, and the console's own case-57 assert
        // says so ("GETWORLDCOLLISION request not supported - use Load world collision and then
        // Acquire zone collision"). The zones arrive through AcquireZoneCollision instead.
        void ProcessLoadWorldCollisionRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                              const GameDataIO::GameDataAssetEvent* lpEvent,
                                              s32 liEventId, s32 liSlotIndex);         // 0x8266F830
        // The vehicle pair (dispatch ids 27 / 50). GET's SOUND leg re-enters itself through
        // ProcessInternalLoadBundleResponse's case 27 -- see the .cpp.
        void ProcessLoadVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                       s32 liEventId, s32 liSlotIndex);                // 0x8266EB98
        void ProcessGetVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                      const GameDataIO::GameDataAssetEvent* lpEvent,
                                      s32 liEventId, s32 liSlotIndex);                 // 0x8266FDA0
        void ProcessUnloadVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                         const GameDataIO::GameDataAssetEvent* lpEvent,
                                         s32 liEventId, s32 liSlotIndex);              // 0x82672DE0
        void PostAcquireVehicleAttribsRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                             const GameDataIO::GameDataAssetEvent* lpEvent,
                                             s32 liEventId, s32 liSlotIndex);          // 0x82670990
        // The wheel pair (dispatch ids 36 / 60) -- the vehicle pair's twin, one asset set
        // only. LOAD streams "Wheels/<WHE_id>_GR.bndl"; ProcessInternalLoadBundleResponse's
        // case 36 then chains straight into GET, which acquires "<id-without-WHE_>_Graphics".
        void ProcessLoadWheelRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                     const GameDataIO::GameDataAssetEvent* lpEvent,
                                     s32 liEventId, s32 liSlotIndex);                  // 0x8266EDB8
        void ProcessGetWheelRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                    const GameDataIO::GameDataAssetEvent* lpEvent,
                                    s32 liEventId, s32 liSlotIndex);                   // 0x82670140
        void ProcessUnloadWheelRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                       s32 liEventId, s32 liSlotIndex);               // 0x82670AA0
        // The traffic-vehicle UNLOAD (dispatch id 41), the wheel unload's twin with the
        // "TVEH<code>" -> "VEH_<code>" prefix swap the load handler also does. LANDED 2026-09-10
        // (BurnoutDecomp/b5-decomp#22): while it was a DEFERRED stand-in every TrafficCarStreamer
        // unload stayed E_LOADSTATE_UNLOAD_STARTED for ever, so AreAllAssetsLoaded() could never
        // come back true after the event-start traffic reset and the module sat in STARTING_UP.
        void ProcessUnloadTrafficVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                const GameDataIO::GameDataAssetEvent* lpEvent,
                                                s32 liEventId, s32 liSlotIndex);      // 0x82670BE0
        // The TRAFFIC-vehicle pair (dispatch ids 28 / 51) -- the wheel pair's twin, GRAPHICS
        // only. LOAD overwrites the id's "TVEH" prefix with "VEH_" and streams
        // "Vehicles\VEH_<code>_GR.bin"; ProcessInternalLoadBundleResponse's case 28 then
        // chains into GET, which acquires "<code>_TrafficStub" (the GraphicsStub, type
        // 65557/0x10015).
        void ProcessLoadTrafficVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                              const GameDataIO::GameDataAssetEvent* lpEvent,
                                              s32 liEventId, s32 liSlotIndex);         // 0x8266EF00
        void ProcessGetTrafficVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                             const GameDataIO::GameDataAssetEvent* lpEvent,
                                             s32 liEventId, s32 liSlotIndex);          // 0x82670280
        void ProcessLoadSurfaceListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                           const GameDataIO::GameDataAssetEvent* lpEvent,
                                           s32 liEventId, s32 liSlotIndex);            // 0x8266F718
        void ProcessLoadPropInstancesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                             const GameDataIO::GameDataAssetEvent* lpEvent,
                                             s32 liEventId, s32 liSlotIndex);          // 0x8266F178
        // The prop-physics LOAD leg (dispatch id 34). DWARF BrnGameDataModule.h:608; it has no
        // X360 address of its own -- the console INLINED it into ProcessLoadGameDataEvent
        // @0x82671EA0 (see the .cpp banner and the file-name constant's provenance note).
        void ProcessLoadPropPhysicsRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                           const GameDataIO::GameDataAssetEvent* lpEvent,
                                           s32 liEventId, s32 liSlotIndex);            // inlined on X360
        // The two lane-data LOAD legs (the director's WorldMap::LoadData feeds off these).
        // Both are line-for-line ProcessLoadPVSRequest with a different baked file name.
        void ProcessLoadTrafficLanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                            const GameDataIO::GameDataAssetEvent* lpEvent,
                                            s32 liEventId, s32 liSlotIndex);           // 0x8266F398
        void ProcessLoadAILanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                       s32 liEventId, s32 liSlotIndex);                // 0x8266F4B0

        // ---- the GET acquire builders the completion routing dispatches (THIS BATCH) ----
        // Each stages its response id at the slot and publishes a type-4 AcquireResource
        // for the target resource into the ResourceModule input (reply -> mReceiverQueue).
        void ProcessGetPVSRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                  const GameDataIO::GameDataAssetEvent* lpEvent,
                                  s32 liEventId, s32 liSlotIndex);                     // 0x82670880
        void ProcessGetSurfaceListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                          const GameDataIO::GameDataAssetEvent* lpEvent,
                                          s32 liEventId, s32 liSlotIndex);             // 0x8266FBF8
        void ProcessGetPropInstancesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                            const GameDataIO::GameDataAssetEvent* lpEvent,
                                            s32 liEventId, s32 liSlotIndex);           // 0x8266FB68
        // The other two prop GET legs. GraphicsList is the instruction-for-instruction twin
        // of PropInstances (hash the request's own id string); PropPhysics hashes the fixed
        // "PRP_PHYSICS_" literal instead and is reached BOTH from the GET dispatcher (id 61)
        // and from ProcessInternalLoadBundleResponse's case 34 (hop 2 of the prop-physics
        // load). DWARF-attested shapes: BrnGameDataModule.h:644 / :650.
        void ProcessGetPropGraphicsListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                               const GameDataIO::GameDataAssetEvent* lpEvent,
                                               s32 liEventId, s32 liSlotIndex);        // 0x8266FC80
        void ProcessGetPropPhysicsRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                          const GameDataIO::GameDataAssetEvent* lpEvent,
                                          s32 liEventId, s32 liSlotIndex);             // 0x8266FAD8
        // The two lane-data GET legs -- hop 2 of the lane fetch, dispatched from
        // ProcessInternalLoadBundleResponse's cases 29/30 once the bundle is in the pool.
        void ProcessGetTrafficLanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                           const GameDataIO::GameDataAssetEvent* lpEvent,
                                           s32 liEventId, s32 liSlotIndex);            // 0x826703B0
        void ProcessGetAILanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                      const GameDataIO::GameDataAssetEvent* lpEvent,
                                      s32 liEventId, s32 liSlotIndex);                 // 0x826704C0

        // ---- the two LIST GET handlers (vehicle-load wave) ------------------------------
        // Unlike every other GET, these stream NOTHING: the tables are already resident in
        // the module (Prepare stages 9/12), so the handler just posts a reply carrying a
        // pointer to the embedded manager and frees the slot immediately.
        void ProcessGetVehicleListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                          const GameDataIO::GameDataAssetEvent* lpEvent,
                                          s32 liEventId, s32 liSlotIndex);             // 0x82666688
        void ProcessGetICEListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                      const GameDataIO::GameDataAssetEvent* lpEvent,
                                      s32 liEventId, s32 liSlotIndex);                 // 0x826667C8
        // [challenge-list wave 2026-08-27] the FOURTH list GET, id 53. Same 20-instruction
        // shape as the vehicle handler, with the two X360 immediates mId ==
        // 0x5AF30CD3F949F838 (the id RequestInterface<N>::GetFreeburnChallengeList puts in the
        // request) and the resource-memory lane carrying `this + 462800` == &mChallengeList
        // (X360 `addis r11, r31, 7 ; addi r11, r11, 0xFD0` -- 0x70000 + 0xFD0 == 462800, the
        // SAME expression PrepareFreeburnChallengeList's AddListResource uses, which is what
        // pins the member).
        void ProcessGetFreeburnChallengeListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                    const GameDataIO::GameDataAssetEvent* lpEvent,
                                                    s32 liEventId, s32 liSlotIndex);    // 0x82666728
        void ProcessGetWheelListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                        const GameDataIO::GameDataAssetEvent* lpEvent,
                                        s32 liEventId, s32 liSlotIndex);               // 0x82666868

    public:
        // ADDITIVE accessors (the console reaches these by member offset -- the GET handlers
        // hand out `this + 444336` / `this + 457664` / `this + 458696`). The three resident
        // data tables every car- and camera-facing subsystem resolves through.
        BrnResource::VehicleList& GetVehicleList() { return mVehicleList; }
        BrnResource::ICEList&     GetICEList()     { return mICEList; }
        BrnResource::WheelList&   GetWheelList()   { return mWheelList; }
        // [challenge-list wave 2026-08-27] the fourth resident table (X360 `this + 462800`).
        BrnResource::ChallengeList& GetChallengeList() { return mChallengeList; }

        // [gateui r3] ADDITIVE accessor. The console never spells one: the module's OWNER
        // hands `&gameDataModule.mHudMessageController` (== `this + 0x65950`) to
        // BrnGui::GuiModule::Construct @0x82518028 as its `a2`, which stores it into the
        // GuiCache (line 369, `*(gm + 1021872) = a2`, assert BrnGuiCache.h:2405 == the
        // inlined GuiCache::SetHudMessageController). This tree reaches nothing by offset,
        // so the pointer needs a name to travel through. [gateui r4] IT NOW TRAVELS:
        // BrnGameModule::Construct passes this accessor's result into
        // BrnGui::GuiModule::Construct(const BrnResource::HudMessageController*), which is
        // the console's `a2`. (The round-3 banner pointed at a "gateui r3 report" that was
        // never written; the decode is in scratch/gateui_wave/verify_r3_fix3hud/VERDICT.md.)
        // Const because every consumer
        // (HudMessageDirector::FilterAndSendOffMessage, InGameMessagesComponent) holds it
        // const -- only PrepareHudMessages writes it.
        const BrnResource::HudMessageController* GetHudMessageController() const
        {
            return &mHudMessageController;
        }

        // ADDITIVE accessor, the popup twin of the one above: the owner hands
        // `&gameDataModule.mPopupController` to BrnGui::GuiModule::Construct as its third
        // argument ("lpPopupController"), which stores it into the GuiCache. Only
        // PreparePopups writes it.
        const BrnResource::PopupController* GetPopupController() const
        {
            return &mPopupController;
        }

        // ADDITIVE accessor (the console reaches the sub-module by member offset). Lets the
        // game module resolve an already-resident resource through the same
        // PoolModule::GetPool -> Pool::FindResource pair the pool module's own
        // DoAcquireResourceRequest @0x828FCD48 uses.
        CgsResource::ResourceModule& GetResourceModule() { return mResourceModule; }

    private:
        static void AssertNativeLayout();

        // ARTIST ctor827E3230, Construct82671B90 and CheckClassSizes823BD4E0.
        // DecFIGS supplies member names; array extents follow the native strides.
        EPrepareStage mePrepareStage;                  // +0x228
        s32 miChallengeListPrepareStage;                // +0x22C
        s32 miVehicleListPrepareStage;                  // +0x230
        s32 miICEListPrepareStage;                      // +0x234
        s32 miWheelListPrepareStage;                    // +0x238
        EReleaseStage meReleaseStage;                  // +0x23C
        s32 miResourcePrepareStage;                     // +0x240
        s32 miHudMessagesPrepareStage;                  // +0x244
        CgsResource::ResourceModule mResourceModule;    // +0x280
        CgsResource::LiveUpdateModule mLiveUpdateModule;// +0x58500
        CgsModule::EventReceiverQueue<32768, 16> mReceiverQueue; // +0x58A58
        CgsModule::EventReceiverQueue<1024, 16> mAttribSysReceiverQueue; // +0x60A70
        CgsResource::PoolModule::InitOptions::GSResourceType maTypes[256]; // +0x60E88
        s32 miNumTypes;                                // +0x61688
        CgsResource::ID mAttribSysSchemaResourceID;     // +0x61690
        CgsAttribSys::AttribSysModule mAttribSysModule; // +0x61698
        CgsGameTalk::GameTalk mGameTalk;                // +0x61908
        CgsDev::DebugGameTalkInterface mDebugGameTalkInterface; // +0x65940
        BrnResource::HudMessageController mHudMessageController; // +0x65950
        BrnResource::PopupController mPopupController;  // +0x65974
        s32 miPopupsPrepareStage;                       // +0x65998
        const CgsMemory::MemoryMap* mpMemoryMap;        // +0x6599C
        char macMapBuffer[10240];                       // +0x659A0
        GameDataIO::AllocatorList mAllocatorList;       // +0x681A0
        rw::Resource maGeneratedRawResources[2];        // +0x68438
        rw::ResourceDescriptor maGeneratedRawResourceDescriptors[2]; // +0x68460
        CgsMemory::LinearMalloc maGeneratedLinearAllocators[8]; // +0x684B0
        CgsMemory::HeapMalloc maGeneratedHeapAllocators[9]; // +0x68590
        rw::LinearResourceAllocator* mapGeneratedRWLinearAllocators[5]; // +0x6B3B0
        rw::core::GeneralResourceAllocator* mapGeneratedRWGeneralAllocators[5]; // +0x6B3C4
        CgsMemory::LinearMalloc mAudioStreamAllocator;  // +0x6B3D8
        u32 muLoadedSoundBundlesCount;                 // +0x6B3F4
        s32 miNumBankCreationRequests;                  // +0x6B3F8
        s32 miNumBanksCreated;                          // +0x6B3FC
        s32 miNumPoolCreationRequests;                  // +0x6B400
        s32 miNumPoolsCreated;                          // +0x6B404
        s32 miNumAllocatorCreationRequests;             // +0x6B408
        s32 miNumAllocatorsCreated;                     // +0x6B40C
        CgsContainers::IndexedPool<GameDataEventSlot, s16> mGameDataEventSlotPool; // +0x6B410
        GameDataEventSlot maGameDataEventSlots[KI_NUM_GAMEDATA_EVENT_SLOTS]; // +0x6B420
        s16 masGameDataEventSlotFreeIndices[KI_NUM_GAMEDATA_EVENT_SLOTS]; // +0x6C620
        BrnResource::DebugComponent mDebugComponent;    // +0x6C6E0
        BrnResource::DLCDebugComponent mDLCDebugComponent; // +0x6C704
        BrnResource::VehicleList mVehicleList;          // +0x6C7B0
        BrnResource::ICEList mICEList;                  // +0x6FBC0
        BrnResource::WheelList mWheelList;              // +0x6FFC8
        BrnResource::ChallengeList mChallengeList;      // +0x70FD0
        CgsGraphics::Im2dRenderBuffer* mpDebug2dRenderBuffer; // +0x742B8
        renderengine::TextureState* mpTextureState;     // +0x742BC
        renderengine::TextureState::Parameters mTextureStateParams; // +0x742C0
        rw::Resource mTextureStateResource;            // +0x7430C
        s32 miCollisionWorldRefCount;                  // +0x74320
        bool mbCollisionWorldInvalidated;              // +0x74324
        uintptr_t muFirstCollisionBlockAddress;        // +0x74328
        uintptr_t muNumCollisionBlocks;                // +0x7432C
        CgsResource::ResourceIO::FileSystemStatusInterface mFileSystemStatus; // +0x74330
        BrnResource::DLCManager mDLCManager;            // +0x74338
        s32 miDLCPatchPackage;                         // +0x74990
    };
}
