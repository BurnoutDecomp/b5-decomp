#pragma once

// BrnAI::RouteMapModuleIO -- the IO surface for the AI route-map module. The
// module's input buffer carries route-request queues (RaceRouteRequest,
// ExtrapolatedRouteRequest) and its output buffer carries a RouteResponse queue.
// Each element type derives from the empty CgsModule::Event base (EBO -> 0 bytes)
// and is stored by its byte image in a fixed-capacity CgsModule::EventQueue<T,N>.
//
// FIELD LAYOUT NOW FINALISED (was opaque). The member names/types/order come from
// the DecFIGS DWARF (BrnRouteMapModuleIO.h); every byte offset is X360-attested by
// the field reads/writes in RouteMapModule::ProcessRaceRoute (@0x8278C2E0) and
// ProcessExtrapolatedRoute (@0x8278C4C8) and pinned with static_assert below.
//
// X360-attested element strides + queue offsets (all from BURNOUT_X360_ARTIST.XEX):
//   * RaceRouteRequest         stride 128 (AddEventSafe @0x8277AF20: `slwi r,r,7`,
//                              16 x `std` 8-byte stores). EventQueue<...,1>::Construct
//                              @0x82789FB8 puts maEvents at this+0x10, N=1.
//   * ExtrapolatedRouteRequest stride 64  (AddEventSafe @0x8277AFD8: `slwi r,r,6`,
//                              8 x `std` 8-byte stores). EventQueue<...,12>::Construct
//                              @0x8278A028 puts maEvents at this+0x10, N=12.
//   * RouteResponse            stride 5136 (AddEvent @0x8277B090: memcpy 5136 bytes;
//                              Append @0x8277B668: XMemCpy 5136*count). EventQueue<...,16>
//                              ::Construct @0x8278A098 puts maEvents at this+0xC, N=16.
//
// The two REQUEST records (RaceRouteRequest, ExtrapolatedRouteRequest) embed the rw
// vpu Vector2/Vector3 lane registers (alignas(16)); the resulting natural offsets land
// EXACTLY on the X360-attested offsets, so they are modelled as honest typed structs
// (sizeof pinned to the 128/64 stride with static_assert).
//
// The response embeds the same scalar Route used by AICar. Its 0x140C extent
// is followed by the two u16 ids, giving the original 5136-byte, four-aligned
// event without a byte-image alias or reuse of SIMD alignment padding.

#include "types.hpp"                                            // u8/u16/u32/s32
#include "GameShared/GameClasses/Module/CgsEventQueue.h"        // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::Event (empty event base)
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"          // CgsModule::IOBuffer base
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT (the lock-bit tripwires)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#include "GameShared/GameClasses/Development/CgsStrStream.h"        // the streamed lock asserts

// ARTIST's own spelling of this header's path, as the asserts it carries record it.
#define CGS_ARTIST_BRNROUTEMAPMODULEIO_H_FILE "..\\..\\..\\GameSource\\World/AI/Route/BrnRouteMapModuleIO.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"         // Array<T,N> (block-section list)
#include "GameSource/World/AI/Route/BrnAStar.h"                 // AStarQuality / AStarDistanceFunction
#include "GameSource/World/AI/Route/BrnRoute.h"                 // BrnAI::Route (response view target)
#include "BrnCommonTypes.h"                                     // Vector2 / Vector3 (rw vpu)

#include <cstddef>   // offsetof / size_t (layout pinning)

namespace BrnAI
{
    namespace RouteMapModuleIO
    {
        // ---- shared constants (DWARF BrnRouteMapModuleIO.h:43/44) ----
        const s32 KI_MAX_PLAYER_ROUTE_EXTRAPOLATION_GENERATED_SECTIONS = 16;
        const s32 KI_MAX_BLOCK_SECTIONS = 16;

        // The request "owner" tag (DWARF BrnRouteMapModuleIO.h:51).
        enum RequestOwner
        {
            E_OWNER_AI           = 0,
            E_OWNER_GUI          = 1,
            E_OWNER_MODE_MANAGER = 2,
            E_OWNER_COUNT        = 3,
        };

        // The extrapolated look-ahead flavour (DWARF BrnAI::EExtrapolatedType, used by
        // meRouteType @0x34 in ExtrapolatedRouteRequest). ProcessExtrapolatedRoute
        // (@0x8278C650): `lwz 0x34; cmpwi 0; bne -> ExtrapolateTwistyRoute, else
        // ExtrapolateRouteForwards` -- so NORMAL == 0, TWISTY != 0.
        enum EExtrapolatedType
        {
            E_EXTRAPOLATED_NORMAL = 0,
            E_EXTRAPOLATED_TWISTY = 1,
        };

        // AISection::AISectionId is a plain u32 (see AISectionsResourceType.h: AISection::mId
        // == u32). Spelled out here for the block-section list, matching BrnAStar.h's
        // `u32 maBlockSectionIds[...]` convention (no separate typedef is committed).

        // =====================================================================
        // Input request: a full race-route query. X360 stride 128, embeds two
        // Vector3 lane registers so the natural offsets are the attested ones.
        // =====================================================================
        struct RaceRouteRequest : public CgsModule::Event
        {
            // ProcessRaceRoute (@0x8278C340..): lvx128 v0,r0,r31 (mStartPosition @0x00),
            // lvx128 v0,r31,0x10 (mEndPosition @0x10); lhz 0x20/0x22 (start/end section);
            // base 0x24 + 0x40 count (Array<u32,16>); lhz 0x68/0x6A (owner/event ids);
            // lwz 0x6C/0x70, lbz 0x74 (quality / distance function / shortcuts).
            Vector3                mStartPosition;        // +0x00
            Vector3                mEndPosition;          // +0x10
            u16                    muStartSectionIndex;   // +0x20
            u16                    muEndSectionIndex;     // +0x22
            CgsContainers::Array<u32, 16>         mauBlockSections;      // +0x24 (16 ids; count @ +0x64)
            u16                    muOwnerId;             // +0x68
            u16                    muEventId;             // +0x6A
            AStarQuality           meQuality;             // +0x6C
            AStarDistanceFunction  meDistanceFunction;    // +0x70
            bool                   mbUseAIShortcuts;      // +0x74

            // ---- builder (RouteRequestManager calls these by name) ----
            // RouteRequestManager passes (position, endMiddle, startSection, endSection,
            // raceCarIndex); the DWARF declares the canonical arg order (ownerId, eventId,
            // startPos, endPos, startSection, endSection).
            //
            // ⭐ ID SEMANTICS CORRECTED 2026-09-03 (aiwave A5): every AI-side builder on the
            // console stores muOwnerId = 0 == E_OWNER_AI and muEventId = AICar::miRaceCarIndex --
            // GenerateStandardRouteRequest @0x82791568..0x82791578 (`li r28,0 ; sth r29(+0x14C4),
            // +0x6A ; sth r28, +0x68`), GenerateAlternativeRouteRequest @0x82789028..0x82789038,
            // and the two extrapolated builders (@0x82789128/0x8278915C, @0x82789248/0x8278927C
            // for the 64-byte record). The consumer, AIModule::UpdateCarRoutes @0x827956B4, only
            // accepts responses whose muOwnerId == 0 and looks the car up by muEventId. The
            // previous overload stored the race-car index into muOwnerId, so no AI car could ever
            // have received its route. The last parameter is therefore the EVENT id.
            // DWARF BrnRouteMapModuleIO.h:79: Construct(uint16_t ownerId, uint16_t eventId, Vector3
            // startPos, Vector3 endPos, uint16_t startSection, uint16_t endSection).
            void Construct(u16 luOwnerId, u16 luEventId, Vector3 lStartPosition, Vector3 lEndPosition,
                           u16 luStartSectionIndex, u16 luEndSectionIndex)
            {
                mStartPosition      = lStartPosition;
                mEndPosition        = lEndPosition;
                muStartSectionIndex = luStartSectionIndex;
                muEndSectionIndex   = luEndSectionIndex;
                muOwnerId           = luOwnerId;
                muEventId           = luEventId;
                meQuality           = E_ASTAR_QUALITY_LOW;
                meDistanceFunction  = E_ASTAR_DISTANCE_EUCLIDEAN;
                mbUseAIShortcuts    = false;
                mauBlockSections.Construct();           // live count -> 0
            }

            void SetUseAIShortcuts(bool lbUseAIShortcuts)        { mbUseAIShortcuts   = lbUseAIShortcuts; }
            void SetDistanceFunction(AStarDistanceFunction leDF) { meDistanceFunction = leDF; }
            void SetQuality(AStarQuality leQuality)              { meQuality          = leQuality; }
            void AddBlockSectionId(u32 luSectionId)              { mauBlockSections.Append(luSectionId); }

            // ---- accessors (ProcessRaceRoute reads via these) ----
            u16                   GetOwnerId() const             { return muOwnerId; }
            u16                   GetEventId() const             { return muEventId; }
            Vector3               GetStartPosition() const       { return mStartPosition; }
            Vector3               GetEndPosition() const         { return mEndPosition; }
            u16                   GetStartSectionIndex() const   { return muStartSectionIndex; }
            u16                   GetEndSectionIndex() const     { return muEndSectionIndex; }
            u32                   GetBlockSectionId(s32 liIndex) const
                                  { return mauBlockSections[static_cast<u32>(liIndex)]; }
            s32                   GetBlockSectionIdCount() const { return static_cast<s32>(mauBlockSections.GetLength()); }
            AStarQuality          GetQuality() const             { return meQuality; }
            AStarDistanceFunction GetDistanceFunction() const    { return meDistanceFunction; }
            bool                  UseAIShortcuts() const         { return mbUseAIShortcuts; }
        };

        // =====================================================================
        // Input request: an extrapolated (look-ahead) route query. X360 stride 64.
        // =====================================================================
        struct ExtrapolatedRouteRequest : public CgsModule::Event
        {
            // ProcessExtrapolatedRoute (@0x8278C4C8..): lhz 0(owner)/2(event); the racing-line
            // generators read mCarPosition (a2+0x10), mCarDirection (a2+0x20),
            // muCurrentSectionIndex (a2+0x30 -> clrlwi to u16) and meRouteType (a2+0x34).
            u16                muOwnerId;                    // +0x00
            u16                muEventId;                    // +0x02
            u8                 muNumberOfSectionsToGenerate; // +0x04
            Vector2            mCarPosition;                 // +0x10
            Vector2            mCarDirection;                // +0x20
            u32                muCurrentSectionIndex;        // +0x30
            EExtrapolatedType  meRouteType;                  // +0x34

            // DWARF _compile/BrnWorldAIUnity.cpp:13381, inlined in both callers (ARTIST 0x82789120..0x82789188,
            // 0x82789240..0x827892A8): the owner is E_OWNER_AI, the event id the race car's index, and the two vectors keep x and z.
            void Construct(u16 luOwnerId, u16 luEventId, u8 luNumSectionsToGenerate, const Vector3 lCarPosition,
                           const Vector3 lCarDirection, u32 luCurrentSectionIndex, EExtrapolatedType leRouteType)
            {
                muOwnerId = luOwnerId;
                muEventId = luEventId;
                muNumberOfSectionsToGenerate = luNumSectionsToGenerate;
                mCarPosition.SetZero();
                mCarPosition.SetX(lCarPosition.X());
                mCarPosition.SetY(lCarPosition.Z());
                mCarDirection.SetZero();
                mCarDirection.SetX(lCarDirection.X());
                mCarDirection.SetY(lCarDirection.Z());
                muCurrentSectionIndex = luCurrentSectionIndex;
                meRouteType = leRouteType;
            }

            u16               GetOwnerId() const              { return muOwnerId; }
            u16               GetEventId() const              { return muEventId; }
            u8                GetNumSectionsToGenerate() const { return muNumberOfSectionsToGenerate; }
            u32               GetCurrentSectionIndex() const  { return muCurrentSectionIndex; }
            Vector2           GetCarPosition() const          { return mCarPosition; }
            Vector2           GetCarDirection() const         { return mCarDirection; }
            EExtrapolatedType GetRouteType() const            { return meRouteType; }
        };

        // =====================================================================
        // Output response: DecFIGS BrnRouteMapModuleIO.h:158..180.
        // ARTIST ProcessRaceRoute/ProcessExtrapolatedRoute attest the id stores
        // at 0x140C/0x140E and the EventQueue copy stride of 5136.
        // =====================================================================
        class RouteResponse : public CgsModule::Event
        {
        public:
            Route mRoute;
            u16 muOwnerId;
            u16 muEventId;

            Route* GetRoute() { return &mRoute; }
            const Route* GetRoute() const { return &mRoute; }
            u16 GetOwnerId() const { return muOwnerId; }
            u16 GetEventId() const { return muEventId; }
            void Construct(u16 luOwnerId, u16 luEventId)
            {
                muOwnerId = luOwnerId;
                muEventId = luEventId;
                mRoute.Construct();     // PS3 lines BrnRouteMapModuleIO.h:441 / :442, then BrnRoute.h:256..:258
            }
        };

        // ---- queue typedefs (DWARF :146 / :243 / :183) ----
        typedef CgsModule::EventQueue<RaceRouteRequest, 1>          RaceRouteRequestQueue;
        typedef CgsModule::EventQueue<ExtrapolatedRouteRequest, 12> ExtrapolatedRouteRequestQueue;
        typedef CgsModule::EventQueue<RouteResponse, 16>           RouteResponseQueue;

        // =====================================================================
        // InputBuffer : public CgsModule::IOBuffer (DWARF :258). Holds the two
        // request queues; Update drains them under a read lock.
        // =====================================================================
        struct InputBuffer : public CgsModule::IOBuffer
        {
            // ⭐ MOVED INLINE 2026-08-15 (IO-buffer zero-fill removal audit). This body used to
            // live in BrnRouteMapModuleIO.cpp -- a TU that is NOT on tools/build/build_game_exe.bat,
            // so it was never compiled into the exe and `Construct()` silently resolved to the
            // inherited CgsModule::IOBuffer::Construct, leaving both request queues with
            // mbIsConstructed == false. Inline here it is actually emitted.
            //
            // X360-attested by the CreateIOBuffer<InputBuffer> instantiation @0x82791878, which
            // inlines it whole after `Alloc(this, 0x3B0, name)`:
            //     li r11,1 ; stb r11,0(r31)                              -- IOBuffer::Construct
            //     addi r3,r31,0x10 ; bl EventQueue<RaceRouteRequest,1>::Construct
            //     addi r3,r31,0xA0 ; bl EventQueue<ExtrapolatedRouteRequest,12>::Construct
            // +0x10 / +0xA0 are mRaceRouteRequestQueue / mExtrapolatedRouteRequestQueue (the
            // queues are 16-aligned because their records embed rw vpu Vector3s, which is what
            // puts the first one at +0x10 rather than +0x04).
            void Construct()
            {
                CgsModule::IOBuffer::Construct();
                mRaceRouteRequestQueue.Construct();
                mExtrapolatedRouteRequestQueue.Construct();
            }
            // BODIED 2026-08-15 (same audit): CgsIOBufferStack.h's DestroyIOBuffer<T> is the
            // console's mirror now and calls T::Destruct. DestroyIOBuffer<RouteMapModuleIO::
            // InputBuffer> @0x8278A200 (Free 944) shows the call resolving straight to
            // `CgsModule::IOBuffer::Destruct` -- base-only, no queue teardown.
            void Destruct() { CgsModule::IOBuffer::Destruct(); }

            // The four request-queue getters are header-inline members (their streamed lock asserts
            // record BrnRouteMapModuleIO.h:583 / :590 / :597 / :604); the XDK keeps assert-bearing
            // bodies out of line and ARTIST holds one copy of each: the producer-side non-const
            // pair (write lock) at 0x8276AE00 / 0x8276AF50, the consumer-side const pair (read
            // lock, `lbz 0(this); extrwi 1,27` == the READ bit) at 0x8276AEA8 / 0x8276AFF8, the
            // latter called by RouteMapModule::Update on the read-locked input.
            RaceRouteRequestQueue* GetRaceRouteRequestQueue()
            {
                CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROUTEMAPMODULEIO_H_FILE, 583);
                return &mRaceRouteRequestQueue;
            }
            const RaceRouteRequestQueue* GetRaceRouteRequestQueue() const
            {
                CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROUTEMAPMODULEIO_H_FILE, 590);
                return &mRaceRouteRequestQueue;
            }
            ExtrapolatedRouteRequestQueue* GetExtrapolatedRouteRequestQueue()
            {
                CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROUTEMAPMODULEIO_H_FILE, 597);
                return &mExtrapolatedRouteRequestQueue;
            }
            const ExtrapolatedRouteRequestQueue* GetExtrapolatedRouteRequestQueue() const
            {
                CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROUTEMAPMODULEIO_H_FILE, 604);
                return &mExtrapolatedRouteRequestQueue;
            }

        private:
            RaceRouteRequestQueue         mRaceRouteRequestQueue;         // :282
            ExtrapolatedRouteRequestQueue mExtrapolatedRouteRequestQueue; // :283
        };

        // =====================================================================
        // OutputBuffer : public CgsModule::IOBuffer (DWARF :295). Holds the
        // response queue; ProcessRaceRoute / ProcessExtrapolatedRoute post into it
        // under a write lock.
        // =====================================================================
        struct OutputBuffer : public CgsModule::IOBuffer
        {
            // ⭐ MOVED INLINE 2026-08-15 (IO-buffer zero-fill removal audit) -- same reason as
            // the InputBuffer twin above: the body's old home, BrnRouteMapModuleIO.cpp, is not on
            // tools/build/build_game_exe.bat, so it never reached the exe.
            //
            // X360-attested by CreateIOBuffer<OutputBuffer> @0x82791960 (`Alloc(this, 82192,
            // name)` then `*p = 1; EventQueue<RouteResponse,16>::Construct(p+4)`). +4 is
            // mRouteResponseQueue (== KU_ROUTE_RESPONSE_QUEUE_OFFSET, pinned below).
            void Construct()
            {
                CgsModule::IOBuffer::Construct();
                mRouteResponseQueue.Construct();
            }
            // BODIED 2026-08-15 (same audit). DestroyIOBuffer<RouteMapModuleIO::OutputBuffer>
            // @0x8278A2D8 (Free 82192) calls `CgsModule::IOBuffer::Destruct` directly -- this
            // buffer's Destruct ICF-folded into the base. Reached every frame through
            // IOHelper<OutputBuffer>::~IOHelper @0x82791820.
            void Destruct() { CgsModule::IOBuffer::Destruct(); }

            // X360 member offset of mRouteResponseQueue, for the record ONLY (the IOBuffer
            // FlagSet<s8> base pads to 4 on the console, so the queue lands @+4 THERE). On this
            // host BaseEventQueue<T> starts with a pointer, so the queue lands @+8 -- the
            // accessors below return &mRouteResponseQueue BY NAME, never this + 4
            // (fixed 2026-09-03, aiwave A5: the write accessor used to return this + 4).
            enum EMemberOffset { KU_ROUTE_RESPONSE_QUEUE_OFFSET_X360 = 0x4 };

            RouteResponseQueue*       GetRouteResponseQueue()       { return &mRouteResponseQueue; }

            // X360 0x8276B148 (R, BrnRouteMapModuleIO.h:624) -- read-lock (status bit 4, `lbz 0(this);
            // extrwi r11,r11,1,27`), "Not locked for reading\n", returns &mRouteResponseQueue.
            // Callers: AIModule::UpdateCarRoutes / Update / PausedUpdate on the read-locked
            // transient "Route" output buffer.
            const RouteResponseQueue* GetRouteResponseQueue() const
            {
                CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", "..\\..\\..\\GameSource\\World/AI/Route/BrnRouteMapModuleIO.h", 624);
                return &mRouteResponseQueue;
            }

            // X360 0x8276B0A0 (W, :617) -- write-lock (status bit 3); returns &mRouteResponseQueue
            // as a raw u8*. Body in BrnRouteMapModuleIO.cpp. RouteMapModule::Update is the caller.
            u8* GetRouteResponseQueueForWrite();

        private:
            RouteResponseQueue mRouteResponseQueue;   // :313
        };

        // ---- layout pinning (never called; enforced at compile time) ----
        // The request offsets are X360-attested by the field reads in
        // ProcessRaceRoute / ProcessExtrapolatedRoute; the strides are pinned by the
        // committed EventQueue<T,N> instantiations.
        inline void _AssertIoLayout()
        {
            CGS_STATIC_ASSERT((sizeof(RaceRouteRequest) == 128), "RaceRouteRequest stride must be 128");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, mStartPosition)      == 0x00), "mStartPosition @0x00");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, mEndPosition)        == 0x10), "mEndPosition @0x10");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, muStartSectionIndex) == 0x20), "muStartSectionIndex @0x20");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, muEndSectionIndex)   == 0x22), "muEndSectionIndex @0x22");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, mauBlockSections)    == 0x24), "mauBlockSections @0x24");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, muOwnerId)           == 0x68), "muOwnerId @0x68");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, muEventId)           == 0x6A), "muEventId @0x6A");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, meQuality)           == 0x6C), "meQuality @0x6C");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, meDistanceFunction)  == 0x70), "meDistanceFunction @0x70");
            CGS_STATIC_ASSERT((offsetof(RaceRouteRequest, mbUseAIShortcuts)    == 0x74), "mbUseAIShortcuts @0x74");

            CGS_STATIC_ASSERT((sizeof(ExtrapolatedRouteRequest) == 64), "ExtrapolatedRouteRequest stride must be 64");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, muOwnerId)                    == 0x00), "muOwnerId @0x00");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, muEventId)                    == 0x02), "muEventId @0x02");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, muNumberOfSectionsToGenerate) == 0x04), "muNumberOfSectionsToGenerate @0x04");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, mCarPosition)                 == 0x10), "mCarPosition @0x10");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, mCarDirection)                == 0x20), "mCarDirection @0x20");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, muCurrentSectionIndex)        == 0x30), "muCurrentSectionIndex @0x30");
            CGS_STATIC_ASSERT((offsetof(ExtrapolatedRouteRequest, meRouteType)                  == 0x34), "meRouteType @0x34");

            CGS_STATIC_ASSERT((sizeof(RouteResponse) == 5136), "RouteResponse stride must be 5136");
            CGS_STATIC_ASSERT((__alignof(RouteResponse) == 4), "RouteResponse scalar alignment");
            CGS_STATIC_ASSERT((offsetof(RouteResponse, mRoute) == 0), "route @0");
            CGS_STATIC_ASSERT((offsetof(RouteResponse, muOwnerId) == 0x140C), "owner id follows route");
            CGS_STATIC_ASSERT((offsetof(RouteResponse, muEventId) == 0x140E), "event id follows owner");
        }
    }
}
