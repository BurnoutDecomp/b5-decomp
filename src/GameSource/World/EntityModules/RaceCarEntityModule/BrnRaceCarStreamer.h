#pragma once

// ============================================================================
// BrnWorld::RaceCarStreamer
//   GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarStreamer.h
//   (DWARF home; matching .cpp beside it is this TU's real home).
//
// The per-race-car asset director. It owns the five concrete component streamers
// (graphics / attributes / physics / wheel-graphics / audio) BY VALUE, one
// shared maxLoadFlags[] bitfield per active race car, the loaded resource-pointer
// tables, and the "desired car" request bookkeeping. The component streamers call
// back into the On*Loaded / On*Unloading hooks here, which fold the per-resource
// load bit into maxLoadFlags[] and cache the loaded ResourcePtr.
//
// Declaration shape (members, the ELoadFlags enum + its values, method set,
// const/by-value vs by-ref returns) is from the DecFIGS DWARF for
// BrnRaceCarStreamer.h, gated on the X360 ledger. Behaviour + the bit/flag
// CONSTANTS are the X360 ARTIST asm (BURNOUT_X360_ARTIST.XEX); the LegacySrc
// partial source (BrnRaceCarStreamer.h) is the style/idiom reference. NOTE: the
// LegacySrc layout is an OLDER revision (no audio streamer, different ELoadFlags
// values, a RefCountedId remap table); the ARTIST/DWARF layout reproduced here is
// authoritative and supersedes it.
//
// This TU bodies the 21 functions the dossier lists (ctor, the flag/active/loaded
// queries, GetCarModelId, the two resource getters, the ten On*Loaded/Unloading
// hooks, the two OnResource* helpers, SetAudioLoadDataStatus, HACKGetValidModelIds).
// The remaining DWARF methods (Construct/Prepare/Destruct/AddVehicleData/Update/...)
// are DECLARED here for home completeness and bodied by their own TUs -- GROW this
// header, do NOT fork it.
// ============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"                                                  // CgsID (typedef u64)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"           // CgsResource::ResourcePtr<T>
#include "GameShared/GameClasses/Core/CgsAssert.h"                           // CGS_ASSERT_AT (the header-inline getters)
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarComponentStreamers.h" // the 5 component streamers

namespace BrnResource
{
    struct VehicleList;   // SharedClasses/DataLists/VehicleList.h
    class  WheelList;     // SharedClasses/DataLists/WheelList.h
}

// FLAG: the streamed resource payload types. ResourcePtr<T> only needs T as an
// incomplete type for member declaration + the by-name accesses this TU performs
// (it never dereferences them), so these are forward-declared. Their real homes
// (BrnVehicleGraphicsSpec.h / BrnWheelGraphicsSpec.h, and the deformation spec
// header) are not yet reconstructed; replace the forward decls with the includes
// when those homes land.
namespace BrnVehicle { struct GraphicsSpec; }
namespace BrnWheel   { struct GraphicsSpec; }
namespace BrnPhysics { namespace Deformation { struct StreamedDeformationSpec; } }

namespace BrnWorld
{

// BrnRaceCarStreamer.h:278 (DWARF: namespace-scope `extern const float32_t`). The minimum
// time (seconds) that must elapse since the last desired-car load before UpdateDesiredCars
// will start a new un-prioritised desired load. Defined in BrnRaceCarStreamer.cpp.
extern const f32 KF_TIME_BETWEEN_DESIRED_LOADS;

// Forward decls for the PreScene IO buffers (Update only; pointer params).
namespace RaceCarEntityModuleIO
{
    struct InputBuffer_PreScene;
    struct OutputBuffer_PreScene;
    struct OutputBuffer_Prepare;
    struct ResourceRequestInterface;
}

class RaceCarStreamer
{
    friend struct RaceCarEntityModuleDebugComponent;   // the streaming-state HUD reads the per-slot arrays

public:
    // The streamed resource pointer aliases (LegacySrc typedefs; DWARF uses the
    // expanded ResourcePtr<...> forms, identical type).
    typedef CgsResource::ResourcePtr<BrnVehicle::GraphicsSpec>                       GraphicsResourcePtr;
    typedef CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> PhysicsResourcePtr;
    typedef CgsResource::ResourcePtr<BrnWheel::GraphicsSpec>                         WheelGraphicsResourcePtr;

    // BrnRaceCarStreamer.h:263 (DWARF). Per-car resource load-state bitfield values.
    // Values are X360-authoritative (each is the immediate the ARTIST On*Loaded asm
    // stores: gfx=4, physics=8, attrs=16, wheelgfx=32, audio=64).
    enum ELoadFlags
    {
        E_LOADFLAG_ACTIVE           = 1,
        E_LOADFLAG_UNUSED           = 2,
        E_LOADFLAG_LOADEDGFX        = 4,
        E_LOADFLAG_LOADEDPHYSICS    = 8,
        E_LOADFLAG_LOADEDATTRS      = 16,
        E_LOADFLAG_LOADEDWHEELGFX   = 32,
        E_LOADFLAG_LOADEDAUDIO      = 64,
        E_LOADFLAG_ALLRESOURCES     = 124,  // gfx|physics|attrs|wheelgfx|audio
        E_LOADFLAG_ALL_EXCEPT_AUDIO = 60,   // gfx|physics|attrs|wheelgfx
    };

    static const s32 KI_MAX_ACTIVE_RACE_CARS = 8;

    // @ 0x827E4BC8: the constructor is implicit (DWARF declares no constructor; Construct() below
    // sets the scalars), so its out-of-line copy is generated where a RaceCarStreamer is built.

    // ---- declared for home completeness; bodied by their own TUs ----
    void Construct();
    void Prepare( const BrnResource::VehicleList* lpVehicleList, const BrnResource::WheelList* lpWheelList );
    void Destruct();

    void AddVehicleData( s32 liActiveRaceCar, CgsID lModelId, CgsID lWheelId, bool lbActive );
    void PrefetchVehicleData( s32 liActiveRaceCar, CgsID lModelId, CgsID lWheelId );
    void RemoveVehicleData( s32 liActiveRaceCar );
    void SetRequiredVehicleData( s32 liActiveRaceCar, CgsID lModelId, CgsID lWheelId, bool lbActive );
    void SetDesiredVehicleData( s32 liActiveRaceCar, CgsID lModelId, CgsID lWheelId, s32 liPriority );

    void Update( const RaceCarEntityModuleIO::InputBuffer_PreScene* lpInput,
                 RaceCarEntityModuleIO::OutputBuffer_PreScene* lpOutput, f32 lfTimeStep );

    // @ 0x82302038. SIGNATURE RECOVERED FROM THE ASM: the console's caller
    // (RaceCarEntityModule::SendStreamerEvents @0x82304F70) calls the output buffer's
    // GetResourceRequestInterface() FIRST and passes the INTERFACE, not the buffer --
    // `v4 = sub_822B6338(lpOutput); AppendGameDataRequests(this + 69888, v4)`. The earlier
    // `OutputBuffer_Prepare*` spelling would have taken the write lock in the wrong place.
    void AppendGameDataRequests(
            RaceCarEntityModuleIO::ResourceRequestInterface* lpInterface ) const;

    // ---- bodied by THIS TU ----
    bool  IsRaceCarLoaded( s32 liActiveRaceCar ) const;
    bool  IsRaceCarActive( s32 liActiveRaceCar ) const;
    bool  IsDesiredRaceCarLoadedForCarSelect( s32 liActiveRaceCar ) const;
    CgsID GetCarModelId( s32 liActiveRaceCar ) const;

    // Same relaxation, for the deformation spec: the wheel-pose stand-in in
    // RaceCarEntityModule::PublishRenderPoseWithoutPhysicsBringUp reads the car's four
    // authored WheelSpecs out of it. LOADEDPHYSICS is one of the three bits a car
    // actually gets on this build, so this is only dropping the all-five predicate.

    // The two resource HANDLES ActiveRaceCar::OnResourcesLoaded binds (the console reads
    // them off the same ResourcePtrs the getters below return; it never goes through
    // IsRaceCarLoaded to get at them -- OnRaceCarResourcesLoaded already knows the car is
    // loaded). Kept assert-free for the same reason the BringUp trio above is.
    CgsResource::ResourceHandle GetPhysicsResourceHandle( s32 liActiveRaceCar ) const
    {
        return maPhysicsResources[liActiveRaceCar].GetResourceHandle();
    }
    CgsResource::ResourceHandle GetGraphicsResourceHandle( s32 liActiveRaceCar ) const
    {
        return maGraphicsResources[liActiveRaceCar].GetResourceHandle();
    }

    const GraphicsResourcePtr&      GetGraphicsResource( s32 liActiveRaceCar ) const;
    const PhysicsResourcePtr&       GetPhysicsResource( s32 liActiveRaceCar ) const;
    const WheelGraphicsResourcePtr& GetWheelGraphicsResource( s32 liActiveRaceCar ) const;

    void OnGraphicsLoaded( s32 liActiveRaceCar, GraphicsResourcePtr lResource );
    void OnPhysicsLoaded( s32 liActiveRaceCar, PhysicsResourcePtr lResource );
    void OnAttributesLoaded( s32 liActiveRaceCar );
    void OnWheelGraphicsLoaded( s32 liActiveRaceCar, WheelGraphicsResourcePtr lResource );
    void OnAudioLoaded( s32 liActiveRaceCar );

    void OnGraphicsUnloading( s32 liActiveRaceCar );
    void OnPhysicsUnloading( s32 liActiveRaceCar );
    void OnAttributesUnloading( s32 liActiveRaceCar );
    void OnWheelGraphicsUnloading( s32 liActiveRaceCar );
    void OnAudioUnloading( s32 liActiveRaceCar );

    bool                  GetAudioLoadDataStatus( s32 liActiveRaceCar );
    RaceCarAudioStreamer* GetAudioCarStreamer();
    void                  SetAudioLoadDataStatus( s32 liActiveRaceCar, bool lbStatus );

    // DWARF BrnRaceCarStreamer.h:237 (no .cpp line): header-inline; ARTIST expands it inside the audio streamer's
    // SendLoadRequest (0x822D5138: lwz r11,0x15b8(r27) ; lwz r3,0(r11)) and has no out-of-line copy.
    const BrnResource::VehicleList* GetVehicleList() const { return mpVehicleList; }
    bool HACK_IsWaitingForAudioAfterCarSelect() const { return mbHACK_WaitingForAudioAfterCarSelect; }
    void HACK_SetWaitingForAudioAfterCarSelect( bool lbWaiting ) { mbHACK_WaitingForAudioAfterCarSelect = lbWaiting; }   // PS3 h:845

    // @ 0x822A1950. Re-prefix the two ids: "VEH_" + decode(lrModelId) -> compress,
    // "WHE_" + decode(lrWheelId) -> compress, writing the results back through the refs.
    void HACKGetValidModelIds( CgsID& lrModelId, CgsID& lrWheelId );

private:
    bool    IsFlagSet( s32 liActiveRaceCar, ELoadFlags leFlag ) const;
    u8      GetFlags( s32 liActiveRaceCar ) const;
    void    OnResourceLoaded( s32 liActiveRaceCar, u8 lxResourceFlag );
    void    OnResourceUnloading( s32 liActiveRaceCar, u8 lxResourceFlag );
    void    UpdateDesiredCars();

private:
    const BrnResource::VehicleList* mpVehicleList;                          // :280
    u8                              maxLoadFlags[KI_MAX_ACTIVE_RACE_CARS];  // :282

    RaceCarGraphicsStreamer      mGraphicsStreamer;        // :284
    RaceCarAttributeStreamer     mAttributeStreamer;       // :285
    RaceCarPhysicsStreamer       mPhysicsStreamer;         // :286
    RaceCarWheelGraphicsStreamer mWheelGraphicsStreamer;   // :287
    RaceCarAudioStreamer         mAudioStreamer;           // :288

    GraphicsResourcePtr      maGraphicsResources[KI_MAX_ACTIVE_RACE_CARS];      // :291
    PhysicsResourcePtr       maPhysicsResources[KI_MAX_ACTIVE_RACE_CARS];       // :292
    bool                     mabAttribsLoaded[KI_MAX_ACTIVE_RACE_CARS];         // :293
    WheelGraphicsResourcePtr maWheelGraphicsResources[KI_MAX_ACTIVE_RACE_CARS]; // :294
    bool                     mabAudioLoaded[KI_MAX_ACTIVE_RACE_CARS];           // :295

    CgsID maDesiredCarIds[KI_MAX_ACTIVE_RACE_CARS];     // :297
    CgsID maDesiredWheelIds[KI_MAX_ACTIVE_RACE_CARS];   // :298
    s32   maDesiredPriorities[KI_MAX_ACTIVE_RACE_CARS]; // :299

    f32  mfTimeSinceLastLoad;                       // :301
    bool mbHACK_WaitingForAudioAfterCarSelect;      // :303
};

// The three resource getters are header-inline: DWARF declares them at BrnRaceCarStreamer.h:152 / :157 /
// :162 and no .cpp dump defines them, and ARTIST's own asserts bake the HEADER path (0x82015798) with the
// lines below (GetGraphicsResource 0x822CC650: 0x1D5 / 0x1D6; GetPhysicsResource: 0x1E6 / 0x1E7;
// GetWheelGraphicsResource 0x822CC780: 0x1F7 / 0x1F8). ARTIST also emits an out-of-line copy of each.
#ifndef CGS_ARTIST_FILE_RACECARSTREAMER_H
#define CGS_ARTIST_FILE_RACECARSTREAMER_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnRaceCarStreamer.h"
#endif

// @ 0x822A13C8. True iff every bit in leFlag is set in this car's load-flag byte.
inline bool RaceCarStreamer::IsFlagSet( s32 liActiveRaceCar, ELoadFlags leFlag ) const
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0,
        "liActiveRaceCar >= 0", CGS_ARTIST_FILE_RACECARSTREAMER_H, 348 /* ARTIST 0x822A13F8 */);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
        "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_FILE_RACECARSTREAMER_H, 349 /* ARTIST 0x822A141C */);

    return ( maxLoadFlags[liActiveRaceCar] & leFlag ) == leFlag;
}

// IsRaceCarLoaded (declared in header; bodied here as it gates the resource getters and
// IsDesiredRaceCarLoadedForCarSelect in this TU). All resource bits present.
inline bool RaceCarStreamer::IsRaceCarLoaded( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0,
        "liActiveRaceCar >= 0", CGS_ARTIST_FILE_RACECARSTREAMER_H, 382 /* ARTIST 0x822A147C */);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
        "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS",
            CGS_ARTIST_FILE_RACECARSTREAMER_H, 383 /* ARTIST 0x822A14A0 */);

    CGS_ASSERT_AT( ( maxLoadFlags[liActiveRaceCar] & E_LOADFLAG_ACTIVE ) != 0,
        "maxLoadFlags[liActiveRaceCar] & E_LOADFLAG_ACTIVE",
            CGS_ARTIST_FILE_RACECARSTREAMER_H, 384 /* ARTIST 0x822A14D0 */);

    return ( maxLoadFlags[liActiveRaceCar] & E_LOADFLAG_ALLRESOURCES ) == E_LOADFLAG_ALLRESOURCES;
}

// The three pure accessors the audio leaf calls back through (the X360 inlines all
// three at their call sites inside RaceCarAudioStreamer::SendLoadRequest @0x822D5080
// and ::Update @0x822ECC00 -- a single load/store of the member, no other work).
// Bodied here because they are members of THIS class and the audio TU references them.
// DWARF BrnRaceCarStreamer.h:165. Inlined at its one ARTIST call site, RaceCarEntityModule::
// HandleGameActions case 74 (`addis r30, r31, 1 ; addi r30, r30, 0x5ED0` @0x8230C574 == module
// +0x15ED0 == streamer +0x11100 + 0x4DD0, the same mAudioStreamer UpdateStreaming pumps at
// 0x822FEFE0 `RaceCarAudioStreamer::Update(a1 + 89808)`). Bodied here with its sibling accessors
// (crash parity G68-D11, 2026-09-24) -- it had a declaration and no definition.
inline RaceCarAudioStreamer* RaceCarStreamer::GetAudioCarStreamer()
{
    return &mAudioStreamer;
}

inline u8 RaceCarStreamer::GetFlags( s32 liActiveRaceCar ) const
{
    CGS_ASSERT( liActiveRaceCar >= 0, "liActiveRaceCar >= 0" );
    CGS_ASSERT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS, "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS" );

    return maxLoadFlags[liActiveRaceCar];
}

// @ 0x822A1500. The car slot is active (its E_LOADFLAG_ACTIVE bit is set).
inline bool RaceCarStreamer::IsRaceCarActive( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0,
        "liActiveRaceCar >= 0", CGS_ARTIST_FILE_RACECARSTREAMER_H, 400 /* ARTIST 0x822A152C */);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
        "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_FILE_RACECARSTREAMER_H, 401 /* ARTIST 0x822A1550 */);

    return ( maxLoadFlags[liActiveRaceCar] & E_LOADFLAG_ACTIVE ) != 0;
}

// @ 0x822B72F8. For car-select: the desired car (maDesiredCarIds) is either unset (treat
// as satisfied) or it must match the current model id AND be loaded (or all-non-audio
// resources present).
inline bool RaceCarStreamer::IsDesiredRaceCarLoadedForCarSelect( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0,
        "liActiveRaceCar >= 0", CGS_ARTIST_FILE_RACECARSTREAMER_H, 417 /* ARTIST 0x822B7324 */);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
        "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_FILE_RACECARSTREAMER_H, 418 /* ARTIST 0x822B7348 */);

    if( maDesiredCarIds[liActiveRaceCar] == 0 )
        return true;

    return maDesiredCarIds[liActiveRaceCar] == GetCarModelId( liActiveRaceCar )
        && ( IsRaceCarLoaded( liActiveRaceCar )
          || IsFlagSet( liActiveRaceCar, E_LOADFLAG_ALL_EXCEPT_AUDIO ) );
}

// @ 0x822B73E8. Attributes carry no resource pointer; fold the bit + flag mabAttribsLoaded.
inline void RaceCarStreamer::OnAttributesLoaded( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Attributes loaded: " << liActiveRaceCar << "\n";

    OnResourceLoaded( liActiveRaceCar, E_LOADFLAG_LOADEDATTRS );
    mabAttribsLoaded[liActiveRaceCar] = true;
}

// @ 0x822B7488. Audio may be (re-)notified while already flagged: only fold the bit when
// it is not already set (avoids the loaded-twice assert); always mark mabAudioLoaded.
inline void RaceCarStreamer::OnAudioLoaded( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Audio loaded: " << liActiveRaceCar << "\n";

    if( ( maxLoadFlags[liActiveRaceCar] & E_LOADFLAG_LOADEDAUDIO ) != E_LOADFLAG_LOADEDAUDIO )
        OnResourceLoaded( liActiveRaceCar, E_LOADFLAG_LOADEDAUDIO );

    mabAudioLoaded[liActiveRaceCar] = true;
}

// @ 0x822B7538.
inline void RaceCarStreamer::OnGraphicsUnloading( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Graphics unloading: " << liActiveRaceCar << "\n";

    OnResourceUnloading( liActiveRaceCar, E_LOADFLAG_LOADEDGFX );
    maGraphicsResources[liActiveRaceCar] = CgsResource::NULLResourcePtr;
}

// @ 0x822B75E8.
inline void RaceCarStreamer::OnPhysicsUnloading( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Physics unloading: " << liActiveRaceCar << "\n";

    OnResourceUnloading( liActiveRaceCar, E_LOADFLAG_LOADEDPHYSICS );
    maPhysicsResources[liActiveRaceCar] = CgsResource::NULLResourcePtr;
}

// @ 0x822B7698.
inline void RaceCarStreamer::OnAttributesUnloading( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Attributes unloading: " << liActiveRaceCar << "\n";

    OnResourceUnloading( liActiveRaceCar, E_LOADFLAG_LOADEDATTRS );
    mabAttribsLoaded[liActiveRaceCar] = false;
}

// @ 0x822B7738.
inline void RaceCarStreamer::OnWheelGraphicsUnloading( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Wheel graphics unloading: " << liActiveRaceCar << "\n";

    OnResourceUnloading( liActiveRaceCar, E_LOADFLAG_LOADEDWHEELGFX );
    maWheelGraphicsResources[liActiveRaceCar] = CgsResource::NULLResourcePtr;
}

// @ 0x822B77E8.
inline void RaceCarStreamer::OnAudioUnloading( s32 liActiveRaceCar )
{
    gRaceCarLogOutput << "STRM: " << "Audio unloading: " << liActiveRaceCar << "\n";

    OnResourceUnloading( liActiveRaceCar, E_LOADFLAG_LOADEDAUDIO );
    mabAudioLoaded[liActiveRaceCar] = false;
}

// @ 0x822A1578. The base car model id with its 4-char livery/group prefix stripped:
// decode the graphics streamer's currently-desired CgsID into its printable form, then
// re-compress only from char index 4 onward. Inactive slot -> 0.
inline CgsID RaceCarStreamer::GetCarModelId( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0,
        "liActiveRaceCar >= 0", CGS_ARTIST_FILE_RACECARSTREAMER_H, 443 /* ARTIST 0x822A15A4 */);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
        "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_FILE_RACECARSTREAMER_H, 444 /* ARTIST 0x822A15C8 */);

    if( ( maxLoadFlags[liActiveRaceCar] & E_LOADFLAG_ACTIVE ) == 0 )
        return 0;

    const CgsID lDesiredAsset = mGraphicsStreamer.GetDesiredAsset( liActiveRaceCar );

    char lacIDBuffer[KI_CGSID_STRING_LEN];
    CgsIDUnCompress( lDesiredAsset, lacIDBuffer );
    return CgsIDCompress( lacIDBuffer + 4 );
}

inline const RaceCarStreamer::GraphicsResourcePtr& RaceCarStreamer::GetGraphicsResource( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( IsRaceCarLoaded( liActiveRaceCar ), "IsRaceCarLoaded( liActiveRaceCar )",
                   CGS_ARTIST_FILE_RACECARSTREAMER_H, 469 );
    CGS_ASSERT_AT( maGraphicsResources[liActiveRaceCar] != CgsResource::NULLResourcePtr,
                   "maGraphicsResources[liActiveRaceCar] != CgsResource::NULLResourcePtr",
                   CGS_ARTIST_FILE_RACECARSTREAMER_H, 470 );

    return maGraphicsResources[liActiveRaceCar];
}

inline const RaceCarStreamer::PhysicsResourcePtr& RaceCarStreamer::GetPhysicsResource( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( IsRaceCarLoaded( liActiveRaceCar ), "IsRaceCarLoaded( liActiveRaceCar )",
                   CGS_ARTIST_FILE_RACECARSTREAMER_H, 486 );
    CGS_ASSERT_AT( maPhysicsResources[liActiveRaceCar] != CgsResource::NULLResourcePtr,
                   "maPhysicsResources[liActiveRaceCar] != CgsResource::NULLResourcePtr",
                   CGS_ARTIST_FILE_RACECARSTREAMER_H, 487 );

    return maPhysicsResources[liActiveRaceCar];
}

inline const RaceCarStreamer::WheelGraphicsResourcePtr& RaceCarStreamer::GetWheelGraphicsResource( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( IsRaceCarLoaded( liActiveRaceCar ), "IsRaceCarLoaded( liActiveRaceCar )",
                   CGS_ARTIST_FILE_RACECARSTREAMER_H, 503 );
    CGS_ASSERT_AT( maWheelGraphicsResources[liActiveRaceCar] != CgsResource::NULLResourcePtr,
                   "maWheelGraphicsResources[liActiveRaceCar] != CgsResource::NULLResourcePtr",
                   CGS_ARTIST_FILE_RACECARSTREAMER_H, 504 );

    return maWheelGraphicsResources[liActiveRaceCar];
}

// @ 0x822CC818.
inline void RaceCarStreamer::OnGraphicsLoaded( s32 liActiveRaceCar, GraphicsResourcePtr lResource )
{
    gRaceCarLogOutput << "STRM: " << "Graphics loaded: " << liActiveRaceCar << "\n";

    OnResourceLoaded( liActiveRaceCar, E_LOADFLAG_LOADEDGFX );

    CGS_ASSERT_AT( lResource != CgsResource::NULLResourcePtr, "lpResource != CgsResource::NULLResourcePtr" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 525);
    maGraphicsResources[liActiveRaceCar] = lResource;
}

// @ 0x822CC930.
inline void RaceCarStreamer::OnPhysicsLoaded( s32 liActiveRaceCar, PhysicsResourcePtr lResource )
{
    gRaceCarLogOutput << "STRM: " << "Physics loaded: " << liActiveRaceCar << "\n";

    OnResourceLoaded( liActiveRaceCar, E_LOADFLAG_LOADEDPHYSICS );

    CGS_ASSERT_AT( lResource != CgsResource::NULLResourcePtr, "lpResource != CgsResource::NULLResourcePtr" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 545);
    maPhysicsResources[liActiveRaceCar] = lResource;
}

// @ 0x822CCA48.
inline void RaceCarStreamer::OnWheelGraphicsLoaded( s32 liActiveRaceCar, WheelGraphicsResourcePtr lResource )
{
    gRaceCarLogOutput << "STRM: " << "Wheel graphics loaded: " << liActiveRaceCar << "\n";

    OnResourceLoaded( liActiveRaceCar, E_LOADFLAG_LOADEDWHEELGFX );

    CGS_ASSERT_AT( lResource != CgsResource::NULLResourcePtr, "lpResource != CgsResource::NULLResourcePtr" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 583);
    maWheelGraphicsResources[liActiveRaceCar] = lResource;
}

// @ 0x822A1620. Record whether this car's audio "load data" arrived (mabAudioLoaded).
inline void RaceCarStreamer::SetAudioLoadDataStatus( s32 liActiveRaceCar, bool lbStatus )
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0,
        "liActiveRaceCar >=0", CGS_ARTIST_FILE_RACECARSTREAMER_H, 735 /* ARTIST 0x822A1650 */);
    CGS_ASSERT_AT( liActiveRaceCar < static_cast<s32>( sizeof( mabAudioLoaded ) / sizeof( mabAudioLoaded[0] ) ),
        "liActiveRaceCar < static_cast<int32_t>(sizeof(mabAudioLoaded)/sizeof(mabAudioLoaded[0]))",
            CGS_ARTIST_FILE_RACECARSTREAMER_H, 736 /* ARTIST 0x822A1674 */);

    mabAudioLoaded[liActiveRaceCar] = lbStatus;
}

// @ 0x822A1698. Fold lxResourceFlag into this car's load-flag byte. The slot must be
// active and the bit must not already be set (loading the same resource twice is a bug).
inline void RaceCarStreamer::OnResourceLoaded( s32 liActiveRaceCar, u8 lxResourceFlag )
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0, "liActiveRaceCar >= 0" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 767);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS, "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 768);

    const u8 lxLoadFlags = maxLoadFlags[liActiveRaceCar];

    CGS_ASSERT_AT( ( lxLoadFlags & E_LOADFLAG_ACTIVE ) != 0, "lxLoadFlags & E_LOADFLAG_ACTIVE" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 771);
    CGS_ASSERT_STREAM_AT( ( lxResourceFlag & lxLoadFlags ) == 0,
                "RaceCar resource " << static_cast<s32>( lxResourceFlag ) << " for car " << liActiveRaceCar
                    << " to have been loaded twice, curr load flags " << static_cast<s32>( lxLoadFlags ) << "\n",
                CGS_ARTIST_FILE_RACECARSTREAMER_H, 772);

    maxLoadFlags[liActiveRaceCar] = static_cast<u8>( lxLoadFlags | lxResourceFlag );
}

// @ 0x822A1840. Log the unload (hex flag + the pre-clear flag byte). The X360 only logs
// here; the bit is cleared by the caller's path / the base streamer notification.
inline void RaceCarStreamer::OnResourceUnloading( s32 liActiveRaceCar, u8 lxResourceFlag )
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0, "liActiveRaceCar >= 0" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 791);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS, "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS" , CGS_ARTIST_FILE_RACECARSTREAMER_H, 792);

    gRaceCarLogOutput << "STRM: " << "Unloading resource "
                    << CgsDev::E_PRINTMODE_HEX << static_cast<u32>( lxResourceFlag )
                    << ". Flags were "
                    << static_cast<u32>( maxLoadFlags[liActiveRaceCar] )
                    << CgsDev::E_PRINTMODE_DECIMAL << "\n";
}
} // namespace BrnWorld
