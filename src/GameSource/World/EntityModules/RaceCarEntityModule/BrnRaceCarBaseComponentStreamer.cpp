// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. RaceCarBaseComponentStreamer::AddEntry 0x822B6D30): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#define CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCarBaseComponentStreamer.cpp"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarBaseComponentStreamer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT

// ============================================================================
// BrnWorld::RaceCarBaseComponentStreamer
//   (GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarBaseComponentStreamer.h DWARF home)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Only the four functions the TU's
// ledger lists are bodied here; member access is by NAME (the X360 absolute member
// offsets -- maDesiredAssets @ +0x12D8, maLoadedAssets @ +0x1318, mAddedEntries @
// +0x1358, mLoadedEntries @ +0x1360 in the Construct asm -- are X360 32-bit facts,
// not load-bearing for the host build's member-by-name access).
//
// The X360 build inlines BitArray<8>::IsBitSet/SetBit/UnSetBit at each call site,
// dragging in the BitArray's own internal bounds asserts (CgsBitArray.h:203/:222/:241);
// CgsContainers::BitArray carries them, so they appear at the inlined call sites below.
// The class-level race-car asserts keep their ARTIST locations (this unit's unity path,
// or the header's path where the function is header-inline).
//
// The "STRM:" debug prints are unconditional -- the X360 asm for OnLoadComplete
// (0x822C0450) and OnUnloadComplete (0x822A5518) calls the StrStreamBase operator<<
// chain directly with no gxMessageFilterFlags load/test anywhere in either function
// (the LegacySrc reference wraps them in a message-filter check, but that does not
// match the ASM here and is not reproduced).
// ============================================================================

namespace BrnWorld
{

// DWARF BrnRaceCarBaseComponentStreamer.cpp:28.
CgsDev::Log::LogChannelOutput gRaceCarLogOutput;

// DWARF BrnRaceCarBaseComponentStreamer.h:155..:268 declare AddEntry / RemoveEntry / IsVehicleAssetLoaded / GetDesiredAsset and
// ARTIST's out-of-line copies assert with the HEADER's path and lines (166/167, 211/212, 231, 255): the bodies are
// header-inline on the console, emitted here.
static const char* const KPC_ARTIST_STREAMER_HEADER_FILE =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\"
    "BrnRaceCarBaseComponentStreamer.h";

// @ 0x822D4C08. Forward the base streamer Construct (8 slots, lbAllowFailure from the
// caller -- the X360 always passes 1/true) and clear both per-car asset tables to 0,
// then clear the two per-car bit sets. The X360 Construct asm zeroes maDesiredAssets
// (0x12D8..0x1310) AND maLoadedAssets (0x1318..0x1350) AND mAddedEntries (0x1358) AND
// mLoadedEntries (0x1360) -- the LegacySrc source does the bit-array clear via the
// inlined BitArray::Construct(); on the committed BitArray that is UnSetAll().
void RaceCarBaseComponentStreamer::Construct( s32 liPoolId, bool lbSlotPoolSystem, BrnResource::EAssetSet leAssetSet )
{
    // BaseStreamer<8>::Construct( liPoolId, lbSlotPoolSystem, leAssetSet, lbAllowFailure ).
    // [fixed on mount] the previous 3-argument call predates the BaseStreamer<N> header
    // landing and did not compile. The X360 race-car component streamers are NOT slot-pool
    // streamers -- each posts its load into the ONE pool its Construct names (pool 4 for
    // graphics/wheel-graphics, 17 for physics/attribs, 6 for sound), with no per-slot pool
    // offset; InternalBaseStreamer::PostLoadRequest only adds the list index to the pool id
    // when mbSlotPoolSystem is set, and the runtime-observed load really did land in pool 4
    // rather than 4+slot.
    // [takedown wave 2026-09-02] CORRECTED against the asm of @0x822D4C08 (the comment above was the
    // earlier wave's misread). The outer r5 is handed straight to the inner r10 == the 7th
    // InternalBaseStreamer::Construct parameter, lbSlotPoolSystem; the 9th (lbAllowFailure) is the
    // `li r11, 1; stb r11, var_11` == TRUE for every race-car component streamer; r8 = 8 is the
    // list length. So the physics / attribs leaves (r5 = 1 in RaceCarStreamer::Construct @0x822F7FA0)
    // ARE slot-pool streamers -- their load for list slot i goes to pool 17 + i, i.e. the memory
    // map's "Car0..Car7 Physics" pools (5 entries each). With the flag off every car's physics and
    // attribute vaults piled into pool 17 and the second car ran it out of entries (run 7).
    BaseClass::Construct( liPoolId, lbSlotPoolSystem, leAssetSet, true /*lbAllowFailure*/ );

    mAddedEntries.UnSetAll();
    mLoadedEntries.UnSetAll();

    for( s32 liActiveRaceCar = 0; liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS; liActiveRaceCar++ )
    {
        maDesiredAssets[liActiveRaceCar] = 0;
        maLoadedAssets[liActiveRaceCar]  = 0;
    }
}

// ARTIST inlines both bit-array clears in RaceCarStreamer::Destruct,
// for example at 0x822EBCEC and 0x822EBCF0.
void RaceCarBaseComponentStreamer::Destruct()
{
    mAddedEntries.UnSetAll();
    mLoadedEntries.UnSetAll();
}

// @ 0x822B6D30. Record the desired asset for a race-car slot and forward the
// request into the base streamer engine. Sets the per-car 'added' bit + desired-
// asset table, then InternalBaseStreamer::AddEntry(lAssetId, lbIsSafe=false,
// luUserId=liActiveRaceCar). Header-inline on the console (DWARF BrnRaceCarBaseComponentStreamer.h:155 area):
// its two asserts carry the header's path and lines 166 / 167, and BitArray<8>'s own bounds asserts
// (CgsBitArray.h:203/:222) are inlined at the IsBitSet / SetBit sites by the container.
void RaceCarBaseComponentStreamer::AddEntry( CgsID lAssetId, s32 liActiveRaceCar )
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
                   "liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS",
                   KPC_ARTIST_STREAMER_HEADER_FILE, 166 );

    CGS_ASSERT_STREAM_AT( !mAddedEntries.IsBitSet( static_cast<u32>( liActiveRaceCar ) ),
                          "Adding a streaming asset that for a racecar that already has one, racecar=" << liActiveRaceCar,
                          KPC_ARTIST_STREAMER_HEADER_FILE, 167 );

    mAddedEntries.SetBit( static_cast<u32>( liActiveRaceCar ) );
    maDesiredAssets[liActiveRaceCar] = lAssetId;

    InternalBaseStreamer::AddEntry( lAssetId, false, static_cast<u64>( liActiveRaceCar ) );
}

// @ 0x822B6FA0. The counterpart of AddEntry: drop the race-car slot's request.
// The X360 asserts the index (BrnRaceCarBaseComponentStreamer.h:211) and that the
// slot actually HAS an added entry (:212, "Removing a streaming asset that hasn't
// been set, racecar=" with the index streamed into the message buffer), then calls
// InternalBaseStreamer::RemoveEntry with the slot's own desired asset id and the
// race-car index as the user id (asm: the id is read from `8*(i+603)+this`, i.e.
// maDesiredAssets[i], and passed as the id/userId pair), clears the added bit
// (`this+0x1358` == mAddedEntries) and finally zeroes maDesiredAssets[i].
// Header-inline on the console: the asserts carry the header's path and lines 211 / 212; BitArray<8>'s own
// bounds asserts (CgsBitArray.h:203/:241) are inlined at the IsBitSet / UnSetBit sites by the container.
void RaceCarBaseComponentStreamer::RemoveEntry( s32 liActiveRaceCar )
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
                   "liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS",
                   KPC_ARTIST_STREAMER_HEADER_FILE, 211 );

    CGS_ASSERT_STREAM_AT( mAddedEntries.IsBitSet( static_cast<u32>( liActiveRaceCar ) ),
                          "Removing a streaming asset that hasn't been set, racecar=" << liActiveRaceCar,
                          KPC_ARTIST_STREAMER_HEADER_FILE, 212 );

    InternalBaseStreamer::RemoveEntry( maDesiredAssets[liActiveRaceCar],
                                       static_cast<u64>( liActiveRaceCar ) );

    mAddedEntries.UnSetBit( static_cast<u32>( liActiveRaceCar ) );
    maDesiredAssets[liActiveRaceCar] = 0;
}


// @ 0x822A1358. Return the CgsID the given race-car slot currently WANTS loaded
// (0 == none). Pure accessor into maDesiredAssets (this+0x12D8).
CgsID RaceCarBaseComponentStreamer::GetDesiredAsset( s32 liActiveRaceCar ) const
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
                   "liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS",
                   KPC_ARTIST_STREAMER_HEADER_FILE, 255 );

    return maDesiredAssets[liActiveRaceCar];
}


// @ 0x822B7198. True iff the race-car slot's LOADED asset (mLoadedEntries bit set)
// matches lAssetId. Gated read of maLoadedAssets (this+0x1318) behind the per-car
// loaded bit (mLoadedEntries, this+0x1360). The one range assert is a single `&&` (ARTIST 0x822B71B0:
// cmpwi 0 / cmpwi 8) and BitArray<8>::IsBitSet inlines its own tripwire (CgsBitArray.h:203) at the test site.
bool RaceCarBaseComponentStreamer::IsVehicleAssetLoaded( CgsID lAssetId, s32 liActiveRaceCar )
{
    CGS_ASSERT_AT( liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS,
                   "liActiveRaceCar >= 0 && liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS",
                   KPC_ARTIST_STREAMER_HEADER_FILE, 231 );

    // ARTIST tests the materialised bit first, then sets the result register to 0 and stores 1 only on a match
    // (0x822B72B8..0x822B72E8); a `&&` return or a direct `return ==` materialises the compare instead.
    const bool lbEntryLoaded = mLoadedEntries.IsBitSet( static_cast<u32>( liActiveRaceCar ) );
    bool lbIsLoaded = false;
    if( lbEntryLoaded )
    {
        if( maLoadedAssets[liActiveRaceCar] == lAssetId )
            lbIsLoaded = true;
    }
    return lbIsLoaded;
}

// The base streamer's load/unload query hooks. The X360 ARTIST build did not emit a
// standalone body for these in this TU (they are not in the boot-trace/X360 ledger --
// the load/unload list selection is driven from the leaf streamers/base engine), but
// the DecFIGS DWARF homes them in this .cpp (lines 89/108/123) and the LegacySrc
// reference bodies them trivially. Reproduced here so the class vtable is complete and
// links cleanly; behaviour matches the trivial LegacySrc bodies.
s32 RaceCarBaseComponentStreamer::QueryLoad( const StreamerTargetEntry* lpPotentialList, s32 liPotentialListLength )
{
    (void)lpPotentialList;
    (void)liPotentialListLength;
    return 0;
}

s32 RaceCarBaseComponentStreamer::QueryUnload( const StreamerTargetEntry* lpPotentialList, s32 liPotentialListLength )
{
    (void)lpPotentialList;
    (void)liPotentialListLength;
    return 0;
}

void RaceCarBaseComponentStreamer::OnLoadBegin( s32 liListIndex )
{
    (void)liListIndex;
}

// @ 0x822C0220. The streamer is unloading list slot liListIndex: map it back to the
// race-car index via the base GetUserId(), clear the loaded bit + loaded asset, and
// notify the concrete streamer.
void RaceCarBaseComponentStreamer::OnUnloadBegin( s32 liListIndex )
{
    const s32 liActiveRaceCar = static_cast<s32>( GetUserId( liListIndex ) );

    CGS_ASSERT_AT( liActiveRaceCar >= 0, "liActiveRaceCar >= 0" , CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE, 139);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS, "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS" , CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE, 140);
    CGS_ASSERT_STREAM_AT( mLoadedEntries.IsBitSet( static_cast<u32>( liActiveRaceCar ) ),
                "Trying to unload a vehicle asset that hasn't been loaded yet, racecar=" << liActiveRaceCar,
                CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE, 141);

    mLoadedEntries.UnSetBit( static_cast<u32>( liActiveRaceCar ) );
    maLoadedAssets[liActiveRaceCar] = 0;

    OnAssetUnloading( liActiveRaceCar );
}

// @ 0x822C0450. A load of list slot liListIndex completed: map it to the race-car
// index, set the loaded bit + record the loaded asset id. If the car is no longer
// added, or the car's desired asset has changed since the request, just log and bail;
// otherwise notify the concrete streamer.
void RaceCarBaseComponentStreamer::OnLoadComplete( const BrnResource::GameDataIO::GameDataAssetEvent* lpEvent, s32 liListIndex )
{
    const s32 liActiveRaceCar = static_cast<s32>( GetUserId( liListIndex ) );

    CGS_ASSERT_AT( liActiveRaceCar >= 0, "liActiveRaceCar >= 0" , CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE, 164);
    CGS_ASSERT_AT( liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS, "liActiveRaceCar < KI_MAX_ACTIVE_RACE_CARS" , CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE, 165);
    CGS_ASSERT_STREAM_AT( !mLoadedEntries.IsBitSet( static_cast<u32>( liActiveRaceCar ) ),
                "Loading a vehicle asset twice, racecar=" << liActiveRaceCar,
                CGS_ARTIST_UNITY_BRNRACECARBASECOMPONENTSTREAMER_CPP_FILE, 166);

    mLoadedEntries.SetBit( static_cast<u32>( liActiveRaceCar ) );
    maLoadedAssets[liActiveRaceCar] = lpEvent->GetGameDataId();

    if( !mAddedEntries.IsBitSet( static_cast<u32>( liActiveRaceCar ) ) )
    {
        gRaceCarLogOutput << "STRM: " << "(base) Completed load of asset for racecar: "
                          << static_cast<s32>( GetUserId( liListIndex ) )
                                   << ", but racecar is no longer added\n";
        return;
    }

    if( maDesiredAssets[liActiveRaceCar] != maLoadedAssets[liActiveRaceCar] )
    {
        gRaceCarLogOutput << "STRM: " << "(base) Completed load of asset for racecar: "
                          << static_cast<s32>( GetUserId( liListIndex ) )
                                   << ", but desired resource has changed\n";
        return;
    }

    OnAssetLoaded( liActiveRaceCar, lpEvent );
}

// @ 0x822A5518. An unload completed: debug-log only (lpEvent unused -- the X360 reads
// only the race-car index back out of the current-entry list via GetUserId()).
void RaceCarBaseComponentStreamer::OnUnloadComplete( const BrnResource::GameDataIO::UnloadGameDataResponse* lpEvent, s32 liListIndex )
{
    (void)lpEvent;

    gRaceCarLogOutput << "STRM: " << "(base) Completed unload of asset for racecar: "
                               << static_cast<s32>( GetUserId( liListIndex ) ) << "\n";
}

} // namespace BrnWorld
