#ifndef GAMESOURCE_RESOURCE_SHAREDIO_BRNGAMEDATAREQUESTQUEUE_H
#define GAMESOURCE_RESOURCE_SHAREDIO_BRNGAMEDATAREQUESTQUEUE_H

#include "types.hpp"
#include "BrnCommonTypes.h"                                          // CgsID
#include "GameSource/Resource/SharedIO/BrnAssetIds.h"                // BrnResource::EAssetSet
#include "GameShared/GameClasses/System/Resource/CgsResourceRequestQueue.h"  // ResourceRequestQueue<N>

// ============================================================================
// GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h
//
// BrnResource::GameDataIO::RequestQueue<N> and RequestInterface<N>.
// DWARF home: GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h.
//
// Inheritance chain (DecFIGS DWARF, confirmed against the X360 ARTIST build):
//   RequestInterface<N>      { RequestQueue<N> mRequestQueue; }   (only member, @0x00)
//   RequestQueue<N>          : public CgsResource::ResourceIO::ResourceRequestQueue<N>
//   ResourceRequestQueue<N>  : public CgsModule::VariableEventQueue<N, 16>
//
// Because mRequestQueue is at offset 0 and the whole base chain is single-inheritance
// at offset 0, a RequestInterface<N>* is layout-compatible with its embedded
// VariableEventQueue<N,16>*. The X360 RequestInterface<N> request-builder methods
// exploit this: each builds a typed GameData event on the stack and calls
// queue.AddEvent<EventT>(&event, eventTypeId) directly on the underlying queue.
//
//   sizeof(RequestInterface<N>) == sizeof(VariableEventQueue<N,16>) == N + 16
//   (the 16-byte VEQ header: bool mbIsConstructed + 3*s32, see CgsVariableEventQueue.h).
//   This matches the committed in-tree evidence: BrnGameStateModuleIO.h reserves
//   0x4024-0x3414 == 3088 == 3072+16 bytes for its RequestInterface<3072>.
//
// MINIMAL SLICE: only the RequestInterface<N> request-builder methods this TU bodies
// (RequestInterface<4096>: GetSurfaceList / GetVehicleList / LoadBundle /
// LoadTrafficLanes / LoadWorldCollision) are declared here. The DWARF lists ~50 more
// RequestInterface methods (CreatePool/...); those are
// DEFERRED to their own per-instance TUs. Each method is a thin event-builder, so the
// generic template body covers every N once declared. GROW this header additively when
// sibling methods/instances land -- do NOT fork it.
//
// EVENT TYPE IDS (X360 immediate operands; the `liType` passed to AddEvent):
//   LoadGameDataEvent     family -> 26 (0x1A)   (GetSurfaceList/LoadWorldCollision/LoadTrafficLanes)
//   GetVehicleListRequest        -> 49 (0x31)   (GetVehicleList)
//   LoadBundleRequest            ->  2          (LoadBundle, via the plain 4-arg AddEvent)
// ============================================================================

namespace CgsModule { class BaseEventReceiverQueue; }   // referenced by pointer only

namespace CgsResource { struct ResourceHandle; }

namespace BrnResource
{
namespace GameDataIO
{
    // DWARF: BrnGameDataRequestQueue.h (RequestQueue<N>). Empty derived shape -- no own
    // data members; size/layout is entirely the ResourceRequestQueue<N> base (which is
    // VariableEventQueue<N,16>). The ~50 typed request methods are DEFERRED.
    template <s32 N>
    struct RequestQueue : public CgsResource::ResourceIO::ResourceRequestQueue<N>
    {
    };

    // DWARF: BrnGameDataRequestQueue.h:136 (RequestInterface<512> shown; same shape for
    // every N). Holds exactly one RequestQueue<N> at offset 0.
    // ARTIST AppendRequestInterface<3072> at 0x823EDF88 encodes the class key.
    template <s32 N>
    class RequestInterface
    {
    public:
        RequestQueue<N> mRequestQueue;   // @0x00 (only member)

        // DWARF h:817 / h:824, header-inline.
        RequestQueue<N>* GetRequestQueue() { return &mRequestQueue; }
        const RequestQueue<N>* GetRequestQueue() const { return &mRequestQueue; }

        // ---- ADDITIVE GROW 2026-08-12 (prop-BOOT wave, agent B8) -----------------------
        // The X360 emits no out-of-line RequestInterface<N>::Construct/Clear -- both are
        // header inlines the compiler folds into the owning IO buffer's Construct. Their
        // attested expansion is BrnWorld::PropEntityIO::OutputBuffer_Prepare::Construct
        // @0x822EFC58, which for this member emits exactly
        //     bl CgsModule::VariableEventQueue<1024,16>::Construct(this+4)
        //     bl CgsModule::VariableEventQueue<1024,16>::Clear(this+4)
        // in the Construct pass and a second bare ::Clear(this+4) in the Clear pass -- i.e.
        // Construct == queue.Construct(); queue.Clear();  and  Clear == queue.Clear().
        // (VariableEventQueue::Construct already ends in its own Clear; the extra call is the
        // console's, not an invention.) The sibling owners (OutputBuffer_PreScene::Construct
        // @0x822EFB98, GameStateModuleIO's <3072> interface) emit the same pair.
        // Defined here so every N gets them; pure addition, no member/layout change.
        void Construct() { mRequestQueue.Construct(); mRequestQueue.Clear(); }
        void Clear()     { mRequestQueue.Clear(); }

        // DecFIGS BrnGameDataRequestQueue.h:1370, expanded at ARTIST 0x827D4350,
        // 0x827D45BC and 0x827D4650.
        inline void LoadGameData(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                                 s32 liEventId, s32 liPoolId, CgsID lAssetId,
                                 EAssetSet lAssetType, bool lbAllowFailure);

        // ---- request-builder methods owned/bodied by the RequestInterface<4096> TU ----
        // (declared on the generic so any N inherits them; only <4096> is instantiated
        //  by this TU's .cpp).

        // Push a LoadGameDataEvent (type 26) requesting the world surface list.
        // X360 0x822F1EF0. meType == E_ASSETSET_ATTRIBS, mId == baked surface-list id.
        bool GetSurfaceList(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                            s32 liEventId, s32 liPoolId);

        // Push a GetVehicleListRequest (type 49) requesting the vehicle list.
        // X360 0x82746928. miPoolId == 5, meType == E_ASSETSET_DATA, mId == baked id.
        bool GetVehicleList(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                            s32 liEventId);

        // Push a LoadBundleRequest (type 2) to load a named bundle.
        // X360 0x8229B500. Builds a CgsResource::Events::LoadBundleRequest on the stack.
        bool LoadBundle(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                        s32 liEventId, s32 liPoolId, const char* lpcFileName,
                        bool lbUseHDCache);

        // Push an UnloadBundleRequest (type 3) to unload a named bundle -- the exact inverse of
        // LoadBundle. DWARF BrnGameDataRequestQueue.h:51 `bool UnloadBundle(BaseEventReceiverQueue*,
        // int, int, const char*)`; ADDITIVE GROW 2026-08-16 (envstream), forced by
        // EnvironmentManager::StreamOut @0x827D2EB0, whose two unload arms call
        //     BrnResource::GameDataIO::RequestInterface<4096>::UnloadBundle(iface, &mReceiverQueue,
        //                                                                  eventId, 16, fileName)
        // (asm 0x827D3000-0x827D3014 and 0x827D3118-0x827D312C -- five GPRs, r7 == the name, no
        // HD-cache flag; that is the DWARF signature exactly). The X360 body for <4096> is an
        // EXPORT HOLE (no .ida-exports JSON -- see the grep in the report), so the body below is
        // the LoadBundle twin with the two request-only fields dropped, matching the committed
        // CgsResource::Events::UnloadBundleRequest (a bare BundleLoaderEvent) and the console's
        // own GuiResourceModule::UnloadBundle @0x8285E8C8 (queue type 3).
        bool UnloadBundle(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                          s32 liEventId, s32 liPoolId, const char* lpcFileName);

        // Push a LoadGameDataEvent (type 26) requesting the traffic-lane data.
        // X360 0x827468C0. meType == E_ASSETSET_DATA, mId == baked traffic-lane id.
        bool LoadTrafficLanes(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                              s32 liEventId, s32 liPoolId);

        // Push a LoadGameDataEvent (type 26) requesting the world collision.
        // X360 0x822F1E88. meType == E_ASSETSET_PHYSICS, mId == baked world-collision id.
        bool LoadWorldCollision(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                                s32 liEventId, s32 liPoolId);

        // Load ONE named vehicle's asset slice. Unlike every sibling above the asset id is
        // NOT baked: the caller supplies the <=8-char vehicle NAME, the builder compresses it
        // through BrnResource::MakeVehicleId, and the caller picks the asset SET.
        //
        // ⚠ The 4th parameter is a `const char*` NAME, not a prebuilt CgsID. The DWARF says
        // so (:126 and the per-N repeats), and the X360 keeps MakeVehicleId inside the
        // builder, so a CgsID parameter would move a call out into every caller.
        //
        // <4096>'s out-of-line body is an EXPORT HOLE, but the console inlines the whole
        // builder into TrafficEntityModule::LoadData @0x82746A88 twice, in the ATTRIBS pass
        // (stage 8) and the PHYSICS pass (stage 6). Both stage the same 32-byte record and
        // differ only in meType (4 vs 1). Record layout: miEventId +0x00, mpReceiverQueue
        // +0x04, miPoolId +0x08, mId +0x10 (64-bit CgsID), meType +0x18, mbFailFlag +0x1C,
        // posted with AddEvent<LoadGameDataEvent>(..., 26). Body in
        // BrnGameDataRequestQueueImpl.h beside its siblings.
        bool LoadVehicle(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                         s32 liEventId, s32 liPoolId, const char* lpcVehicleName,
                         BrnResource::EAssetSet leAssetSet);

        // ---- additive sibling request-builders (bodied by the per-N instance TUs) ----
        // All share the generic event-builder shape: stack-build a typed GameData event
        // (members set BY NAME in the X360 store order), then queue.AddEvent<EventT>(...).
        // The generic body lives once in BrnGameDataRequestQueueImpl.h; each N's .cpp
        // explicitly instantiates RequestInterface<N>.

        // Push a GetGameDataEvent (type 49) requesting the AI lane data.
        // X360 0x822563C0 (<512>). meType == E_ASSETSET_DATA, mId == baked ai-lane id.
        bool GetAILanes(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                        s32 liEventId, s32 liPoolId);

        // Push a LoadGameDataEvent (type 26) requesting the AI lane data -- the Load* twin of
        // GetAILanes (SAME baked id 0x71117D7F4337FFFF, meType DATA) but the LOAD family event/type.
        // X360 0x82396980 (<3072>). Caller: BrnProgression::ProgressionManager::LoadAIData.
        bool LoadAILanes(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                         s32 liEventId, s32 liPoolId);

        // Push a GetICEListRequest (type 49) requesting the in-game-camera-editor list.
        // X360 0x82256358 (<512>). miPoolId == 5, meType == E_ASSETSET_DATA, mId baked.
        bool GetICEList(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                        s32 liEventId);

        // Push a LoadGameDataEvent (type 26) requesting the PVS (potentially-visible-set)
        // data. X360 0x822FD250 (<512>). meType == E_ASSETSET_DATA, mId == baked pvs id.
        bool LoadPVS(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                     s32 liEventId, s32 liPoolId);

        // Push a GetGameDataEvent (type 49) requesting the prop instances for a numbered
        // prop-instance group. X360 0x82303E08 (<1024>). The id is built at runtime by
        // SPrintf("PRP_INST_%d", liInstanceIndex) + CgsIDCompress; meType == PHYSICS.
        bool GetPropInstances(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                              s32 liEventId, s32 liInstanceIndex, s32 liPoolId);

        // DWARF BrnGameDataRequestQueue.h:1862 region, header-inline: PropEntityModule::PreSceneUpdate 0x8230A154..0x8230A19C.
        bool GetPropGraphicsList(CgsModule::BaseEventReceiverQueue* lpReceiverQueue, s32 liEventId, s32 liZoneId);

        // Push a LoadGameDataEvent (type 26) requesting the prop physics data.
        // X360 0x82303DA0 (<1024>). meType == E_ASSETSET_PHYSICS, mId == baked id.
        bool LoadPropPhysics(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                             s32 liEventId, s32 liPoolId);

        // Push a GetWheelListRequest (type 49) requesting the wheel list.
        // X360 0x822FD380 (<8192>). miPoolId == 5, meType == E_ASSETSET_DATA, mId baked.
        bool GetWheelList(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                          s32 liEventId);

        // Push a GetFreeburnChallengeListRequest (type 49) requesting the freeburn
        // challenge list. X360 0x8250BBE0 (<32768>). miPoolId == 5, meType == DATA, mId baked.
        bool GetFreeburnChallengeList(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                                      s32 liEventId);

        // Push a CgsResource AcquireResourceRequest (type 4) acquiring a named,
        // already-loaded resource from a pool. X360: inlined into
        // BrnGui::ColourCalibrationScreen::Update @0x8246AA28 (<32768>): record
        // { mpUser, miEventId, miPoolId, mResourceId = HashString(name) | poolId<<48 },
        // AddEvent type 4, X360 record 24 bytes. FLAG: the arg split (the caller passes
        // the literal resource name) and the id's packed top nibble == the pool id are
        // from that single attested site.
        bool AcquireResource(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                             s32 liEventId, s32 liPoolId, const char* lpcResourceName);

        // DWARF BrnGameDataRequestQueue.h:63: the same request for an already-hashed id (ResourceRegistrar's
        // QueuedResource::Prepare 0x827007E8 inlines it).
        bool AcquireResource(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                             s32 liUserEventId, s32 liPoolId, CgsResource::ID lResourceId);

        // DWARF BrnGameDataRequestQueue.h:1008: acquire every resource a hashed id list names.
        bool AcquireResourceList(CgsModule::BaseEventReceiverQueue* lpEventReceiverQueue,
                                 s32 liEventId, s32 liPoolId, CgsResource::ID lListResourceId,
                                 CgsResource::ResourceHandle* lpHandles, s32 liMaxHandles);

        // Acquire the "TRK_CLIL%d" zone-collision resource list into a caller-owned
        // handle array. DWARF BrnGameDataRequestQueue.h:234
        // `AcquireZoneCollision(BaseEventReceiverQueue*, int, ResourceHandle*, int)`;
        // X360 inline expansion in WorldEntityModule::PrepareZoneCollision @0x82302C38
        // (SPrintf "TRK_CLIL%d" -> ID::HashString -> AcquireResourceListRequest, pool 2,
        // AddEvent type 5, event id == the zone number).
        bool AcquireZoneCollision(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                                  s32 liZoneNumber,
                                  CgsResource::ResourceHandle* lpaHandles, s32 liMaxHandles);

        // Swap the collision world in/out (DWARF :240/:237). X360: typed
        // AddEvent<SwapIn/SwapOutCollisionWorldRequest> types 68/67
        // (WorldEntityModule::ValidateCollision @0x82306A48 / InvalidateCollision
        // @0x822F9D78; the request is the plain GameDataEvent pair {id, queue}).
        bool SwapInCollisionWorld(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                                  s32 liEventId);
        bool SwapOutCollisionWorld(CgsModule::BaseEventReceiverQueue* lpReceiverQueue,
                                   s32 liEventId);

        // DWARF BrnGameDataRequestQueue.h:114 (body :1326): the close-file request (queue event type 21) on a file handle
        // the caller owns, built by FileHandleEvent::Construct. ARTIST has no out-of-line copy: ReplayModule::
        // CloseReplayFiles 0x8265F228 inlines it after its GetGameDataRequestInterface() call.
        bool CloseFile(CgsModule::BaseEventReceiverQueue* lpReceiverQueue, s32 liEventId,
                       CgsFileSystem::FileHandle lFile);

        // Merge another request interface's queued requests into this one (the X360
        // VariableEventQueue<N,16>::Append<M,16> template call sites:
        // WorldEntityModule::PostPhysicsUpdate @0x823080F0 appends the streamer's <2048>
        // interface; BridgePVSToOutput_Prepare @0x822F9EC8 appends the PVS <512> one).
        template <s32 M>
        void Append(const RequestInterface<M>& lrOther)
        {
            mRequestQueue.Append(lrOther.mRequestQueue);
        }
    };
}
}

#endif // GAMESOURCE_RESOURCE_SHAREDIO_BRNGAMEDATAREQUESTQUEUE_H
