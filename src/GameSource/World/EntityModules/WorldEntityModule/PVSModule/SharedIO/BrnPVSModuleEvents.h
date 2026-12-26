#ifndef BRN_PVS_MODULE_EVENTS_H
#define BRN_PVS_MODULE_EVENTS_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector4 (== rw::math::vpu::Vector4)
#include "GameShared/GameClasses/Module/CgsDataStructure.h"  // CgsModule::DataStructure
#include "GameShared/GameClasses/Module/CgsEventQueue.h"     // CgsModule::EventQueue<T,N>
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h" // RequestInterface<512>
#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT_AT (GetZoneResponse's accessors)

// ARTIST bakes this header's path into the inlined GetZoneResponse accessors' asserts.
#define BRN_PVSMODULEEVENTS_H_ASSERT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\pvsmodule\\SharedIO/BrnPVSModuleEvents.h"

// ============================================================================
// GameSource/World/EntityModules/WorldEntityModule/PVSModule/SharedIO/BrnPVSModuleEvents.h
//
// The PVS (Potentially Visible Set) module's shared-IO request/response events.
// This slice covers BrnWorld::PVSIO::GetZoneRequest, the "which zone is the
// listener in" request the PVS module's Update processes.
//
// LAYOUT (from GetVelocity @ 0x822A3A48): the request carries a use-velocity flag
// (byte @ +0x24) and a velocity vector (Vector4 @ +0x30). The leading 0x24 bytes
// (the event header / position fields) are opaque in this slice.
//
// FLAG: only the two fields GetVelocity reads are named (mbUseVelocity @+0x24,
// mVelocity @+0x30); the preceding 0x24-byte header and the 11 bytes between the
// flag and the vector are modelled as opaque byte spans at the asm-observed
// offsets. Member names are inferred from the getter's behaviour and its assert
// text ("lpbOutUseVelocity is NULL"); there is no DWARF for this type. Grown
// additively when a later PVS-module TU attests the header fields.
// ============================================================================

namespace BrnWorld
{
namespace PVSIO
{
// DWARF BrnPVSModuleEvents.h:44, members :75..:79. The vector lanes land at +0x10 and +0x30 (GetVelocity 0x822A3A48,
// WorldEntityModule::PreSceneUpdate 0x82302B70..0x82302B88). ARTIST's AddEvent assert string spells both records `class`.
class GetZoneRequest : public CgsModule::Event
{
private:
    s32     miUserId;         // +0x00
    Vector3 mLocation;        // +0x10
    s32     miLookupIndex;    // +0x20
    bool    mbUseVelocity;    // +0x24
    Vector3 mVelocity;        // +0x30

public:
    // DWARF h:48. PreSceneUpdate's unbiased request clears the velocity and its flag (0x82302BA8..0x82302BC0).
    void Construct( s32 liUserId, Vector3 lLocation, s32 liLookupIndex )
    {
        SetUserId( liUserId );
        SetLocation( lLocation );
        SetLookupIndex( liLookupIndex );
        mbUseVelocity = false;
        mVelocity.SetZero();
    }
    void SetUserId( s32 liUserId )           { miUserId = liUserId; }             // h:51
    void SetLocation( Vector3 lLocation )    { mLocation = lLocation; }           // h:54
    void SetLookupIndex( s32 liLookupIndex ) { miLookupIndex = liLookupIndex; }   // h:57
    void SetVelocity( Vector3 lVelocity )                                         // h:60
    {
        mVelocity = lVelocity;
        mbUseVelocity = true;
    }

    s32     GetUserId() const      { return miUserId; }        // h:63, body :190
    Vector3 GetLocation() const    { return mLocation; }       // h:66, body :196
    s32     GetLookupIndex() const { return miLookupIndex; }   // h:69, body :202

    // DWARF h:72, body :206 (the streamed "lpbOutUseVelocity is NULL" assert is :208). ARTIST keeps the copy 0x822A3A48.
    void GetVelocity( Vector3& lOutVelocity, bool* lpbOutUseVelocity ) const;

    static void _AssertLayout();
};

// ============================================================================
// BrnWorld::PVSIO::GetZoneResponse -- the PVS module's per-zone visibility reply.
//
// SIZE (X360, authoritative): sizeof == 736 (0x2E0). Pinned two independent ways:
//   * BaseEventQueue<GetZoneResponse>::AddEvent @ 0x822C9E28 block-copies the
//     event with `memcpy(736 * miLength + mpEvents, src, 736)` -- element stride
//     736.
//   * OutputBuffer::Construct @ 0x822EE658 places the next member (a
//     VariableEventQueue<512,16>) at +0x1718, after the
//     EventQueue<GetZoneResponse,8> sub-object: base 16 + 8*736 = 0x1710,
//     followed by the total-zone word and the aligned OutputInterface tail.
// EventQueue<...,8>::Construct @ 0x822E51B0 lays the inline maEvents at +0x10.
// DecFIGS declares u64 zone IDs and no vector payload; its natural X360 alignment is 8.
//
// INTERIOR (X360 offsets, now FULLY attested -- the whole 736-byte body is written
// field by field by BrnWorld::PVSModule::Update @0x822EE050, which settled the three
// byte arrays and the true type of the zone entries):
//   +0x000 miPlayerIndex          (echo of GetZoneRequest::miPlayerIndex)
//   +0x004 miNumZones
//   +0x008 maZoneIds[48]          (u64 -- a verbatim copy of CgsSceneManager::Zone::GetId())
//   +0x188 mabZoneSafe[48]        (1 = centre zone or reached over a SAFE edge)
//   +0x1B8 mabZoneRender[48]      (Neighbour::IsFlagSet(E_NEIGHBOURFLAG_RENDER))
//   +0x1E8 mabZoneRequired[48]    (Neighbour::IsFlagSet(E_NEIGHBOURFLAG_IMMEDIATE))
//   +0x218 mafZoneWeights[48]
//   +0x2D8 miLookupIndex          (the centre zone's INDEX -- next frame's search hint)
//
// *** CORRECTIONS this brought (all X360-proven, previous slice was inferred) ***
//  - maZones was modelled as {const u8* mpZoneData; u32 muZoneNumber}. The X360 fills
//    each 8-byte slot with ONE instruction, `ld r25,0x10(zone)` / `std r25,0(entry)` --
//    i.e. the Zone's 64-bit muZoneId, copied whole. Nothing in the PVS module ever
//    produces a pointer into "PVS data". The id's LOW 32 bits are the zone NUMBER
//    (UpdateStream @0x822F9740 does `clrlwi r3,r28,0` before MakeTrackUnitId) and the
//    whole 64-bit value is what the world graphics streamer stores as its user id
//    (AddEntry r6 = r28; IsAssetLoaded r5 = r31, PostPhysicsUpdate @0x823080F0).
//  - IsZoneSafe was modelled as `*(u32*)(mpZoneData - 96)`. That -96 is the byte
//    distance between the two ARRAYS: UpdateStream walks mabZoneRequired (r27 =
//    response+0x1E8) and reads the safe flag as `lbz r29,-0x60(r27)` == mabZoneSafe.
//  - ZoneHasPropInstances was modelled as `*(u32*)mpZoneData`. UpdateStream's prop
//    gate is `lbz r11,0(r27)` == mabZoneRequired[i]; the accessor is retired.
//  - +0x000 / +0x2D8: Update stores GetZoneRequest::miPlayerIndex into +0x000 and the
//    centre zone's index ((zone - zoneList->GetZones())) into +0x2D8, and
//    WorldEntityModule::PreSceneUpdate @0x82302A08 feeds +0x2D8 (`lwz r27,0x28F8(r31)`
//    == mPlayerZoneResponse + 0x2D8) back into the next request's miLookupIndex. So
//    +0x2D8 is the lookup index and +0x000 is the player index -- the two names were
//    swapped in the previous slice.
// DWARF BrnPVSModuleEvents.h: members miUserId, miZoneCount, muZone, the three flag arrays, mfZoneBias, miLookupIndex, in
// the order and at the offsets of the map above.
class GetZoneResponse : public CgsModule::Event
{
public:
    static const s32 KI_MAX_ZONES = 48;

private:
    s32  miUserId;                                        // X360 +0x000
    s32  miZoneCount;                                     // X360 +0x004
    u64  muZone[KI_MAX_ZONES];                            // X360 +0x008
    bool mbZoneSafeFlags[KI_MAX_ZONES];                   // X360 +0x188
    bool mbZoneRenderFlags[KI_MAX_ZONES];                 // X360 +0x1B8
    bool mbZoneImmediateNeighbourFlags[KI_MAX_ZONES];     // X360 +0x1E8
    f32  mfZoneBias[KI_MAX_ZONES];                        // X360 +0x218
    s32  miLookupIndex;                                   // X360 +0x2D8

public:
    void Construct( s32 liUserId, s32 liZoneCount, s32 liLookupIndex )
    {
        SetUserId( liUserId );
        SetZoneCount( liZoneCount );
        SetLookupIndex( liLookupIndex );
    }
    void SetUserId( s32 liUserId )           { miUserId = liUserId; }             // body :224
    // Body :230 (the range assert) .. :235: PVSModule::Update inlines it, 0x822EE208..0x822EE258.
    void SetZone( s32 liIndex, u64 luZoneId, bool lbIsSafe, bool lbIsRenderable, bool lbIsImmediate )
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 230 );
        muZone[ liIndex ] = luZoneId;
        mbZoneSafeFlags[ liIndex ] = lbIsSafe;
        mbZoneRenderFlags[ liIndex ] = lbIsRenderable;
        mbZoneImmediateNeighbourFlags[ liIndex ] = lbIsImmediate;
        mfZoneBias[ liIndex ] = 0.0f;
    }
    void SetZoneBias( s32 liIndex, f32 lfBias )                                   // body :241 / :242
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 241 );
        mfZoneBias[ liIndex ] = lfBias;
    }
    void SetZoneCount( s32 liZoneCount )     { miZoneCount = liZoneCount; }       // body :248
    void SetLookupIndex( s32 liLookupIndex ) { miLookupIndex = liLookupIndex; }   // body :254

    s32  GetUserId() const                   { return miUserId; }
    s32  GetLookupIndex() const              { return miLookupIndex; }            // body :286
    s32  GetZoneCount() const                { return miZoneCount; }              // DWARF :124

    // The accessors below are DWARF's (BrnPVSModuleEvents.h :118 / :121 / :130 / :133 / :136), header-inline with
    // one range assert on the header's own path: ARTIST bakes lines 266 / 273 / 292 / 299 / 306 and the identical
    // condition text into WorldEntityModule::PostPhysicsUpdate, QueryWorldGraphicsLoad and UpdateStream.
    // The whole 64-bit Zone id -- the world graphics streamer's per-entry user id.
    u64  GetZoneId( s32 liIndex ) const
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 266 );
        return muZone[ liIndex ];
    }
    f32  GetZoneBias( s32 liIndex ) const
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 273 );
        return mfZoneBias[ liIndex ];
    }
    bool IsZoneSafe( s32 liIndex ) const
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 292 );
        return mbZoneSafeFlags[ liIndex ];
    }
    bool IsZoneRenderable( s32 liIndex ) const
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 299 );
        return mbZoneRenderFlags[ liIndex ];
    }
    bool IsZoneImmediateNeighbour( s32 liIndex ) const
    {
        CGS_ASSERT_AT( ( liIndex >= 0 ) && ( liIndex < KI_MAX_ZONES ),
                       "(liIndex >= 0) && (liIndex < KI_MAX_ZONES)", BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 306 );
        return mbZoneImmediateNeighbourFlags[ liIndex ];
    }
};

// ============================================================================
// BrnWorld::PVSIO::InputBuffer -- the PVS module's single-buffered INPUT data
// structure (the TInputBuffer template argument of the module's
// CgsModule::ModuleSingleBufferedTemplate<InputBuffer, OutputBuffer> base).
//
// The X360 EventQueue_GetZoneRequest_8 instance TU attests that
// BrnWorld::PVSIO::InputBuffer::Construct drives
// CgsModule::EventQueue<GetZoneRequest, 8>::Construct @ 0x822E5140 -- i.e. the
// input buffer owns one fixed-capacity GetZoneRequest queue (the "which zone is
// the listener in" requests WorldEntityModule::PreSceneUpdate enqueues and the
// PVS module's Update drains). DataStructure is the empty single-buffered base
// (CgsDataStructure.h); the queue is the only member, at offset 0.
//
// FLAG (slice): only the GetZoneRequest queue is modelled -- the only member this
// SharedIO slice has X360 evidence for. Grow ADDITIVELY if a later PVS-module TU
// attests further input-buffer members. Construct/Prepare/Release/Destruct are
// the DataStructure lifecycle hooks the ModuleSingleBufferedTemplate calls.

// DWARF BrnPVSModuleInputInterface.h: the zone-request queue (:74) and the two producers PreSceneUpdate inlines.
struct InputInterface
{
    typedef CgsModule::EventQueue<GetZoneRequest, 8> ZoneRequestQueue;   // h:34

    void Construct() { mGetZoneRequestQueue.Construct(); }               // h:50
    void Clear()     { mGetZoneRequestQueue.Clear(); }                   // h:54
    const ZoneRequestQueue* GetZoneRequestQueue() const { return &mGetZoneRequestQueue; }   // h:62

    // h:66, local lRequest :114 (ARTIST 0x82302BA4..0x82302BC8).
    void GetZoneForPoint( s32 liUserId, Vector3 lPosition, s32 liLookupIndex )
    {
        GetZoneRequest lRequest;
        lRequest.Construct( liUserId, lPosition, liLookupIndex );
        mGetZoneRequestQueue.AddEvent( lRequest );
    }
    // h:70, local lRequest :123 (ARTIST 0x82302B70..0x82302BC8).
    void GetZoneForPointBiased( s32 liUserId, Vector3 lPosition, Vector3 lVelocity, s32 liLookupIndex )
    {
        GetZoneRequest lRequest;
        lRequest.Construct( liUserId, lPosition, liLookupIndex );
        lRequest.SetVelocity( lVelocity );
        mGetZoneRequestQueue.AddEvent( lRequest );
    }

private:
    ZoneRequestQueue mGetZoneRequestQueue;                               // h:74
};

struct InputBuffer : public CgsModule::DataStructure
{
    // DWARF BrnPVSModuleIO.cpp:36: out of line (ARTIST 0x822EE620); body in BrnPVSModuleIO.cpp.
    void Construct();
    // X360 0x822D8C20 -- real body (clears the zone-request queue length, returns true).
    // De-inlined; body in BrnPVSModuleIO.cpp.
    bool Prepare();
    // DWARF BrnPVSModuleIO.cpp holds this body too; ARTIST folds it into Prepare (called at 0x827E4258).
    bool Release();
    // X360 0x822D8C38 -- real body (clears the zone-request queue length). De-inlined;
    // body in BrnPVSModuleIO.cpp.
    void Destruct();
    void Clear()     { mInputInterface.Clear(); }

    InputInterface* GetInputInterface() { return &mInputInterface; }               // DWARF BrnPVSModuleIO.h:76
    const InputInterface* GetInputInterface() const { return &mInputInterface; }   // h:80

private:
    InputInterface mInputInterface;   // +0x00, DWARF BrnPVSModuleIO.h:85
};

// DecFIGS BrnPVSModuleOutputInterface.h:74-75. The u64 zone IDs give
// the response queue eight-byte alignment on X360. Its 0x1710 bytes and the
// total-zone word make this interface 0x1718 bytes after aggregate alignment.
struct OutputInterface
{
    typedef CgsModule::EventQueue<GetZoneResponse, 8> ZoneResponseQueue;
    void Construct() { mGetZoneResponseQueue.Construct(); mGetZoneResponseQueue.Clear(); }
    void Clear() { mGetZoneResponseQueue.Clear(); }
    ZoneResponseQueue* GetZoneResponseQueue() { return &mGetZoneResponseQueue; }
    const ZoneResponseQueue* GetZoneResponseQueue() const { return &mGetZoneResponseQueue; }
    u32 GetTotalZones() const { return muTotalZones; }
    void SetTotalZones(u32 luTotalZones) { muTotalZones = luTotalZones; }

    ZoneResponseQueue mGetZoneResponseQueue;
    u32 muTotalZones;
};

// ARTIST 0x822EE658 and 0x822BB068: the output interface starts at zero,
// followed by the game-data request interface at +0x1718. The outer buffer
// remains 16-aligned; its 0x1930-byte extent anchors the following PVS stages.
struct CGS_ALIGN(16) OutputBuffer : public CgsModule::DataStructure
{
    void Construct();   // body in BrnPVSModuleIO.cpp (ARTIST 0x822EE658, called at 0x827E4160)
    bool Prepare();
    bool Release();
    void Destruct();
    void Clear() { mOutputInterface.Clear(); mGameDataRequestInterface.Clear(); }

    OutputInterface* GetOutputInterface() { return &mOutputInterface; }
    const OutputInterface* GetOutputInterface() const { return &mOutputInterface; }
    BrnResource::GameDataIO::RequestInterface<512>* GetGameDataRequestInterface()
        { return &mGameDataRequestInterface; }
    const BrnResource::GameDataIO::RequestInterface<512>* GetGameDataRequestInterface() const
        { return &mGameDataRequestInterface; }

    OutputInterface mOutputInterface;
    BrnResource::GameDataIO::RequestInterface<512> mGameDataRequestInterface;
    static void _AssertLayout();
};
}
}

namespace BrnWorld { namespace PVSIO {
    inline void GetZoneRequest::GetVelocity(Vector3& lOutVelocity, bool* lpbOutUseVelocity) const
    {
        // X360: if (!lpbOutUseVelocity) Begin/Fire/EndAssert("lpbOutUseVelocity is NULL", "...h", 208);
        CGS_ASSERT_STREAM_AT(lpbOutUseVelocity != 0, "lpbOutUseVelocity is NULL\n",
                             BRN_PVSMODULEEVENTS_H_ASSERT_FILE, 208);

        lOutVelocity       = mVelocity;       // lvx128 0x30(this) -> stvx128 lOutVelocity
        *lpbOutUseVelocity = mbUseVelocity;  // lbz 0x24(this) -> stb *lpbOutUseVelocity
    }
}}

#endif // BRN_PVS_MODULE_EVENTS_H
