#ifndef GAMESOURCE_RESOURCE_SHAREDIO_BRNGAMEDATAEVENTS_H
#define GAMESOURCE_RESOURCE_SHAREDIO_BRNGAMEDATAEVENTS_H

#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceBasePool.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"
#include "BrnCommonTypes.h"                                  // CgsID (typedef u64)
#include "GameSource/Resource/SharedIO/BrnAssetIds.h"        // BrnResource::EAssetSet
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::Event base

// ============================================================================
// GameSource/Resource/SharedIO/BrnGameDataEvents.h
//
// BrnResource::GameDataIO event payloads -- the typed event structs the GameData
// request interface (BrnGameDataRequestQueue.h) pushes into its underlying
// VariableEventQueue<N,16>. Reconstructed from the DecFIGS DWARF
// (BrnGameDataEvents.h) plus the X360 ARTIST build:
//
//   * GameDataEvent : public CgsModule::Event
//       +0x00  s32                          miEventId
//       +0x04  CgsModule::BaseEventReceiverQueue*  mpReceiverQueue
//   * GameDataAssetEvent : public GameDataEvent
//       +0x08  s32                 miPoolId
//       +0x10  CgsID               mId          (u64, 8-aligned)
//       +0x18  BrnResource::EAssetSet  meType   (4-byte enum)
//       +0x1C  bool                mbFailFlag
//     sizeof(GameDataAssetEvent) == 0x20 (32) -- matches the X360 typed AddEvent size
//     argument (the templated AddEvent<LoadGameDataEvent>/<GetVehicleListRequest> both
//     forward liSize == 32; see 0x82296320 / 0x8273FB48).
//   * LoadGameDataEvent / GetGameDataEvent / GetVehicleListRequest : public
//     GameDataAssetEvent (no own data members -- DWARF; the request-builder methods
//     populate the base fields directly and pick the event TYPE id at the call site).
//
// FIELD-ORDER NOTE (X360 store order authoritative): in
// RequestInterface<N>::GetSurfaceList / LoadWorldCollision / LoadTrafficLanes the
// build sequence is miEventId@0 = eventId, mpReceiverQueue@4 = queue, miPoolId@8 =
// poolId, mId@0x10 = <baked CgsID>, meType@0x18 = <asset set>, mbFailFlag@0x1C = 0.
//
// MINIMAL SLICE: only the layout + inheritance the RequestInterface<4096> TU needs is
// modelled (the Set*/Get*/Construct accessors the DWARF lists for these events are
// DEFERRED to a dedicated GameDataEvents TU; this is a complete, correctly-sized type
// sufficient to build the events on the stack and memcpy them into the queue). GROW
// this header (add the accessor methods + the remaining response/request events) when
// that TU lands -- do NOT fork it.
// ============================================================================

namespace CgsModule { class BaseEventReceiverQueue; }   // referenced by pointer only

namespace BrnResource
{
    struct VehicleList;
    class ICEList;
    class WheelList;
    class ChallengeList;
    // ========================================================================
    // EGeneratedPoolIds -- the generated resource-pool id table.
    //
    // ⛔ CANONICAL HOME is GameSource/Resource/ps3mem.h, per the DWARF, which spells
    // the whole enum at ps3mem.h:77. That generated header has no reconstruction in
    // b5-decomp yet. MOVE THIS THERE and delete it here the day it lands. It sits in
    // this SharedIO header meanwhile because every request/response consumer already
    // includes it, and no other declaration of EGeneratedPoolIds or of any E_POOL_*
    // enumerator exists under b5-decomp/src.
    //
    // Values are DWARF-verbatim. Three are corroborated on the X360 ARTIST build:
    // E_POOL_OW_GRAPHICS == 3 (WorldGraphicsStreamer::Construct @0x827CA388 passes
    // liPoolId 3), E_POOL_GAMEDATA == 5 (TrafficEntityModule::GetVehicleList
    // @0x82746928 bakes miPoolId 5), E_POOL_SOUND == 6 (RaceCarAudioStreamer::
    // Construct @0x822ECA68 passes liPoolId 6).
    //
    // ⚠ E_POOL_TRAFFIC (15) is DWARF-only. Its single X360 consumer,
    // TrafficCarStreamer::Construct @0x827539A0, is an EXPORT HOLE, so the value
    // cannot be read back off the ARTIST build. FLAGGED as such at the call site.
    // ========================================================================
    enum EGeneratedPoolIds
    {
        E_POOL_FONTS               = 0,
        E_POOL_PHYSICS             = 1,
        E_POOL_OW_PHYSICS          = 2,
        E_POOL_OW_GRAPHICS         = 3,
        E_POOL_CARS                = 4,
        E_POOL_GAMEDATA            = 5,
        E_POOL_SOUND               = 6,
        E_POOL_ATTRIBSYS           = 7,
        E_POOL_APT_PERSIST         = 8,
        E_POOL_APT_STREAM          = 9,
        E_POOL_GLOBALTEXTURES      = 10,
        E_POOL_GUI_DATA            = 11,
        E_POOL_GUI_SATNAV          = 12,
        E_POOL_VFX                 = 13,
        E_POOL_ICE                 = 14,
        E_POOL_TRAFFIC             = 15,
        E_POOL_ENVIRONMENT         = 16,
        E_POOL_PC0_PHYSICS         = 17,
        E_POOL_PC1_PHYSICS         = 18,
        E_POOL_PC2_PHYSICS         = 19,
        E_POOL_PC3_PHYSICS         = 20,
        E_POOL_PC4_PHYSICS         = 21,
        E_POOL_PC5_PHYSICS         = 22,
        E_POOL_PC6_PHYSICS         = 23,
        E_POOL_PC7_PHYSICS         = 24,
        E_POOL_CARSHARED           = 25,
        E_POOL_FREEBURN_CHALLENGES = 26,
        E_GENERATED_POOL_COUNT     = 27,
    };

namespace GameDataIO
{
    // DWARF: BrnGameDataEvents.h:51
    // Receiver-side reply id for the surface-list fetch (the X360 assert text
    // "liEventId == BrnResource::GameDataIO::EVENT_GET_SURFACE_LIST" in
    // WorldEntityModule::PrepareSurfaceList @0x822F9B70; observed value 66).
    static const s32 EVENT_GET_SURFACE_LIST = 66;

    // Receiver-side reply id for the traffic-lane (TrafficData) fetch. X360-attested:
    // TrafficEntityModule::LoadData @0x82746A88 guards the receiver record's leading
    // event-kind word against the literal 55 before accepting the resource, else
    // asserts (BrnTrafficEntityModule.cpp:1051). The record's own
    // GameDataEvent::miEventId at +8 is a DIFFERENT word, checked against the
    // liEventId passed to LoadTrafficLanes. Same record shape as
    // EVENT_GET_SURFACE_LIST (66); the vehicle replies use 50 (:1214 / :1291).
    static const s32 EVENT_GET_TRAFFIC_LANES = 55;

    struct GameDataEvent : public CgsModule::Event
    {
        s32                                 miEventId;       // +0x00
        CgsModule::BaseEventReceiverQueue*  mpReceiverQueue; // +0x04

        // DWARF BrnGameDataEvents.h:69 (protected in the original). ARTIST stores the
        // queue before the id (RequestInterface<1024>::GetPropInstances @0x82303E3C).
        void Construct(CgsModule::BaseEventReceiverQueue* lpReceiverQueue, s32 liEventId)
        {
            SetReceiverQueue(lpReceiverQueue);
            SetEventId(liEventId);
        }

        // DWARF BrnGameDataEvents.h:55 / :58 / :61 / :64.
        void SetEventId(s32 liEventId)                                        { miEventId = liEventId; }
        void SetReceiverQueue(CgsModule::BaseEventReceiverQueue* lpQueue)     { mpReceiverQueue = lpQueue; }
        s32 GetEventId() const                                                { return miEventId; }
        CgsModule::BaseEventReceiverQueue* GetReceiverQueue() const           { return mpReceiverQueue; }
    };

    // DWARF: BrnGameDataEvents.h:86. sizeof == 0x20 (the X360 typed-AddEvent size arg).
    struct GameDataAssetEvent : public GameDataEvent
    {
        s32       miPoolId;    // +0x08
        CgsID     mId;         // +0x10 (u64, 8-aligned)
        EAssetSet meType;      // +0x18 (4-byte enum)
        bool      mbFailFlag;  // +0x1C

        // DWARF BrnGameDataEvents.h:96. Store order as ARTIST's request builders show it
        // (RequestInterface<3072>::GetVehicleList @0x82396A6C..0x82396AA0: queue, id, asset id,
        // type, pool, flag; <1024>::GetPropInstances @0x82303E08 agrees).
        void Construct(CgsModule::BaseEventReceiverQueue* lpReceiverQueue, s32 liEventId, s32 liPoolId,
                       CgsID lId, EAssetSet leType, bool lbFailFlag)
        {
            GameDataEvent::Construct(lpReceiverQueue, liEventId);
            mId        = lId;
            meType     = leType;
            miPoolId   = liPoolId;
            mbFailFlag = lbFailFlag;
        }
        // ADDITIVE GROW: the asset-id accessor the GameData event consumers read. The
        // X360 load-complete handlers read mId straight from +0x10 (e.g.
        // RaceCarBaseComponentStreamer::OnLoadComplete @0x822C0450 `ld r11,0x10(event)`),
        // which is this accessor inlined. Header-inline, zero-risk additive (no layout
        // change). GROW with the remaining Set*/Get* accessors when the dedicated
        // GameDataEvents TU lands -- do NOT fork.
        CgsID GetGameDataId() const { return mId; }
        s32 GetPoolId() const { return miPoolId; }                 // DWARF BrnGameDataEvents.h:111
        EAssetSet GetGameDataType() const { return meType; }       // h:117
        bool GetFailureFlag() const { return mbFailFlag; }         // h:120
    };

    // DWARF: BrnGameDataEvents.h:138 -- no own members.
    struct LoadGameDataEvent : public GameDataAssetEvent {};

    // DWARF: BrnGameDataEvents.h:169 -- no own members.
    struct GetGameDataEvent : public GameDataAssetEvent {};

    // DWARF: BrnGameDataEvents.h:657 -- no own members (Construct(queue, eventId) only).
    struct GetVehicleListRequest : public GameDataAssetEvent {};

    // ADDITIVE GROW: sibling typed GameData request events used by the per-N
    // RequestInterface request-builders. Each is an empty GameDataAssetEvent derivative
    // (no own members; the builder populates the base fields by NAME and picks the
    // event TYPE id at the call site, exactly like GetVehicleListRequest above). The
    // X360 emits one typed AddEvent<EventT> per family; the distinct event TYPES are
    // what differentiate the request, not the struct shape.
    //   GetICEListRequest              (RequestInterface<512>::GetICEList            @ 0x82256358)
    //   GetWheelListRequest            (RequestInterface<8192>::GetWheelList         @ 0x822FD380)
    //   GetFreeburnChallengeListRequest(RequestInterface<32768>::GetFreeburnChallengeList @ 0x8250BBE0)
    struct GetICEListRequest : public GameDataAssetEvent {};
    struct GetWheelListRequest : public GameDataAssetEvent {};
    struct GetFreeburnChallengeListRequest : public GameDataAssetEvent {};

    // DWARF: BrnGameDataEvents.h:637 -- the "asset finished unloading" response. No own
    // data members (the DWARF lists only a Construct(int,int,CgsID,EAssetSet)); it carries
    // the unloaded asset's id in the inherited GameDataAssetEvent::mId, read back via
    // GetGameDataId() (e.g. RaceCarAudioStreamer::OnUnloadComplete @0x822A55C0
    // `ld r10,0x10(event)`). ADDITIVE GROW of this header's event family; the BrnBaseStreamer
    // forward-decl stays compatible. GROW with its Construct when the GameDataEvents TU lands.
    struct UnloadGameDataResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h:637 Construct(int, int, CgsID, EAssetSet): the queue is null and the
        // failure flag clear (ARTIST 0x8266E5A4 / 0x8266E5A8 store the zeros).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId, EAssetSet leType)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, leType, false);
        }
    };

    // ADDITIVE GROW (VEQ typed-AddEvent family): three more typed GameData request events the
    // per-N RequestInterface builders push via VariableEventQueue<N,16>::AddEvent<EventT>.
    //
    //   * UnloadGameDataEvent : public GameDataAssetEvent (DWARF BrnGameDataEvents.h) -- the
    //     asset-unload request; empty derivative like LoadGameDataEvent. The X360 typed
    //     AddEvent<UnloadGameDataEvent> (VariableEventQueue<2048,16> @ 0x827D10D0) forwards
    //     liSize == 32 == sizeof(GameDataAssetEvent), so it is an asset event.
    //
    //   * SwapInCollisionWorldRequest / SwapOutCollisionWorldRequest : public GameDataEvent
    //     (DWARF BrnGameDataEvents.h:431 "struct SwapInCollisionWorldRequest : public
    //     GameDataEvent"; only a Construct(BaseEventReceiverQueue*, s32), no own members). The
    //     X360 typed AddEvent<Swap*CollisionWorldRequest> (VariableEventQueue<2048,16> @
    //     0x82512E10 / 0x82512D58) forwards liSize == 8 == sizeof(GameDataEvent) (miEventId@0 +
    //     mpReceiverQueue@4 on the X360), confirming the plain GameDataEvent base (NOT the
    //     0x20 asset event). Empty derivatives; the swap builder sets the base fields by name.
    struct UnloadGameDataEvent : public GameDataAssetEvent {};
    // DWARF BrnGameDataEvents.h:431: Construct(BaseEventReceiverQueue*, s32), forwarding to
    // GameDataEvent::Construct (queue stored first: ARTIST 0x82306AB8 / 0x822F9E00).
    struct SwapInCollisionWorldRequest : public GameDataEvent
    {
        void Construct(CgsModule::BaseEventReceiverQueue* lpReceiverQueue, s32 liEventId)
        {
            GameDataEvent::Construct(lpReceiverQueue, liEventId);
        }
    };
    struct SwapOutCollisionWorldRequest : public GameDataEvent
    {
        void Construct(CgsModule::BaseEventReceiverQueue* lpReceiverQueue, s32 liEventId)
        {
            GameDataEvent::Construct(lpReceiverQueue, liEventId);
        }
    };

    // DecFIGS867..885; native8266E5D8 copies these actual resource/descriptor
    // values. Resource pointers widen; they are not three host u32 echo words.
    struct SwapOutCollisionWorldResponse : public GameDataEvent
    {
        void Construct(s32 liEventId, const CgsResource::SmallResource& lrResource,
            const CgsResource::Entry::ResourceDescriptor& lrDescriptor)
        {
            miEventId = liEventId;
            mpReceiverQueue = 0;
            mResource = lrResource;
            mDescriptor = lrDescriptor;
        }
        const CgsResource::SmallResource& GetResource() const { return mResource; }
        const CgsResource::Entry::ResourceDescriptor& GetDescriptor() const { return mDescriptor; }
    private:
        CgsResource::SmallResource mResource;
        CgsResource::Entry::ResourceDescriptor mDescriptor;
    };
    struct SwapInCollisionWorldResponse : public GameDataEvent
    {
        void Construct(s32 liEventId)
        {
            miEventId = liEventId;
            mpReceiverQueue = 0;
        }
    };

    // Response payloads follow the distinct DecFIGS declarations.
    struct GetTrafficVehicleGraphicsResponse : public GameDataAssetEvent
    {
        const CgsResource::ResourceHandle& GetTrafficVehicleGraphicsObjectHandle() const { return mVehicleGraphicsObjectHandle; }
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            mVehicleGraphicsObjectHandle = lrHandle;
        }
    private:
        CgsResource::ResourceHandle mVehicleGraphicsObjectHandle;
    };

    struct GetVehicleGraphicsResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the failure arms of
        // ARTIST's ProcessInternalLoadBundleResponse store queue 0 and asset set 0 (0x82672770..0x826727A0).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            mVehicleGraphicsObjectHandle = lrHandle;
        }
        const CgsResource::ResourceHandle& GetVehicleGraphicsObjectHandle() const { return mVehicleGraphicsObjectHandle; }
        void SetVehicleGraphicsObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mVehicleGraphicsObjectHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mVehicleGraphicsObjectHandle;
    };

    struct GetVehiclePhysicsResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x826738E8).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_PHYSICS, lbFailFlag);
            SetVehiclePhysicsObjectHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetVehiclePhysicsObjectHandle() const { return mVehiclePhysicsObjectHandle; }
        void SetVehiclePhysicsObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mVehiclePhysicsObjectHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mVehiclePhysicsObjectHandle;
    };

    struct GetWheelGraphicsResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the failure arms of
        // ARTIST's ProcessInternalLoadBundleResponse store queue 0 and asset set 0 (0x82672770..0x826727A0).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            SetWheelGraphicsObjectHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetWheelGraphicsObjectHandle() const { return mWheelGraphicsObjectHandle; }
        void SetWheelGraphicsObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mWheelGraphicsObjectHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mWheelGraphicsObjectHandle;
    };

    struct GetPropPhysicsResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673B30).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_PHYSICS, lbFailFlag);
            SetPropPhysicsObjectHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetPropPhysicsObjectHandle() const { return mPropPhysicsHandle; }
        void SetPropPhysicsObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mPropPhysicsHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mPropPhysicsHandle;
    };

    struct GetPropInstancesResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673BA0).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_PHYSICS, lbFailFlag);
            SetPropInstancesObjectHandle(lrHandle);
        }
        s32 GetZoneId() const { return GetZoneIdFromPropInstancesId(GetGameDataId()); }
        const CgsResource::ResourceHandle& GetPropInstancesObjectHandle() const { return mPropInstancesHandle; }
        void SetPropInstancesObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mPropInstancesHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mPropInstancesHandle;
    };

    struct GetPropGraphicsListResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673C10).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            SetPropGraphicsListObjectHandle(lrHandle);
        }
        s32 GetZoneId() const { return GetZoneIdFromPropGraphicsId(GetGameDataId()); }
        const CgsResource::ResourceHandle& GetPropGraphicsListObjectHandle() const { return mPropGraphicsListHandle; }
        void SetPropGraphicsListObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mPropGraphicsListHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mPropGraphicsListHandle;
    };

    struct GetPVSResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673E34).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_DATA, lbFailFlag);
            SetPVSHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetPVSHandle() const { return mPVSHandle; }
        void SetPVSHandle(const CgsResource::ResourceHandle& lrHandle) { mPVSHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mPVSHandle;
    };

    struct GetTrafficLaneDataResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673CE8).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            SetTrafficLaneHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetTrafficLaneHandle() const { return mTrafficLaneHandle; }
        void SetTrafficLaneHandle(const CgsResource::ResourceHandle& lrHandle) { mTrafficLaneHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mTrafficLaneHandle;
    };

    struct GetAIDataResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673C7C).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            SetAIDataHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetAIDataHandle() const { return mAIDataHandle; }
        void SetAIDataHandle(const CgsResource::ResourceHandle& lrHandle) { mAIDataHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mAIDataHandle;
    };

    struct GetWorldUnitGraphicsResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the failure arms of
        // ARTIST's ProcessInternalLoadBundleResponse store queue 0 and asset set 0 (0x82672770..0x826727A0).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            SetWorldUnitGraphicsHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetWorldUnitGraphicsHandle() const { return mWorldUnitGraphicsHandle; }
        void SetWorldUnitGraphicsHandle(const CgsResource::ResourceHandle& lrHandle) { mWorldUnitGraphicsHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mWorldUnitGraphicsHandle;
    };

    struct GetICEMovieResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h: Construct(eventId, poolId, id, handle, failFlag); the asset set is the
        // struct's own constant (ARTIST's ProcessInternalAcquireResponse arm near 0x82673A58).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId,
                       const CgsResource::ResourceHandle& lrHandle, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_GRAPHICS, lbFailFlag);
            SetICEMovieObjectHandle(lrHandle);
        }
        const CgsResource::ResourceHandle& GetICEMovieObjectHandle() const { return mICEMovieObjectHandle; }
        void SetICEMovieObjectHandle(const CgsResource::ResourceHandle& lrHandle) { mICEMovieObjectHandle = lrHandle; }
    private:
        CgsResource::ResourceHandle mICEMovieObjectHandle;
    };

    struct GetVehicleListResponse : public GameDataAssetEvent
    {
        const VehicleList* GetVehicleListPtr() const { return mpVehicleList; }
        void Construct(s32 liEventId, const VehicleList* lpList, bool lbFailFlag)
        {
            // DWARF BrnGameDataEvents.h:96: the base Construct, as the request builders do.
            GameDataAssetEvent::Construct(0, liEventId, 5, 0xC98B447411F97E38ull, static_cast<EAssetSet>(3), lbFailFlag);
            mpVehicleList = lpList;
        }
    private:
        const VehicleList* mpVehicleList;
    };

    struct GetICEListResponse : public GameDataAssetEvent
    {
        const ICEList* GetICEListPtr() const { return mpICEList; }
        void Construct(s32 liEventId, const ICEList* lpList, bool lbFailFlag)
        {
            // DWARF BrnGameDataEvents.h:96: the base Construct, as the request builders do.
            GameDataAssetEvent::Construct(0, liEventId, 5, 0x7DDFC0102EE70838ull, static_cast<EAssetSet>(3), lbFailFlag);
            mpICEList = lpList;
        }
    private:
        const ICEList* mpICEList;
    };

    struct GetWheelListResponse : public GameDataAssetEvent
    {
        const WheelList* GetWheelListPtr() const { return mpWheelList; }
        void Construct(s32 liEventId, const WheelList* lpList, bool lbFailFlag)
        {
            // DWARF BrnGameDataEvents.h:96: the base Construct, as the request builders do.
            GameDataAssetEvent::Construct(0, liEventId, 5, 0xCF5D625701228838ull, static_cast<EAssetSet>(3), lbFailFlag);
            mpWheelList = lpList;
        }
    private:
        const WheelList* mpWheelList;
    };

    struct GetFreeburnChallengeListResponse : public GameDataAssetEvent
    {
        const ChallengeList* GetFreeburnChallengeListPtr() const { return mpChallengeList; }
        void Construct(s32 liEventId, const ChallengeList* lpList, bool lbFailFlag)
        {
            // DWARF BrnGameDataEvents.h:96: the base Construct, as the request builders do.
            GameDataAssetEvent::Construct(0, liEventId, 5, 0x5AF30CD3F949F838ull, static_cast<EAssetSet>(3), lbFailFlag);
            mpChallengeList = lpList;
        }
    private:
        const ChallengeList* mpChallengeList;
    };

    struct LoadICEMovieResponse : public GameDataAssetEvent {};
    // DWARF BrnGameDataEvents.h:463 / :482: Construct(eventId, poolId, id, failureFlag); the response's
    // asset set is ATTRIBS (ARTIST 0x82666638: meType word 4, queue word 0).
    struct GetVehicleAttribsResponse : public GameDataAssetEvent
    {
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_ATTRIBS, lbFailFlag);
        }
    };
    struct GetSurfaceListResponse : public GameDataAssetEvent
    {
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_ATTRIBS, lbFailFlag);
        }
    };
    struct LoadWorldCollisionResponse : public GameDataAssetEvent
    {
        // DWARF BrnGameDataEvents.h:561: Construct(eventId, poolId, id, failFlag); ARTIST 0x82672A60 stores
        // queue 0 and asset set 1 (the physics set).
        void Construct(s32 liEventId, s32 liPoolId, CgsID lId, bool lbFailFlag)
        {
            GameDataAssetEvent::Construct(0, liEventId, liPoolId, lId, E_ASSETSET_PHYSICS, lbFailFlag);
        }
    };

}
}

#endif // GAMESOURCE_RESOURCE_SHAREDIO_BRNGAMEDATAEVENTS_H
