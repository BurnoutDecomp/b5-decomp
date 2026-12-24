#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822CA008 references 0x8201AE48.
#include "GameSource/World/BrnWorldGraphicsStreamer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"
#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModule.h"

// =============================================================================
// BrnWorld::WorldGraphicsStreamer -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX; see BrnWorldGraphicsStreamer.h
// for the per-function address map.
// =============================================================================

namespace BrnWorld
{

// ---------------------------------------------------------------------------
// Construct  @ 0x827CA388
// ---------------------------------------------------------------------------
void
WorldGraphicsStreamer::Construct( WorldEntityModule* lpWorldEntityModule )
{
    // X360 0x827CA388: list length 32, pool 3 (E_POOL_OW_GRAPHICS), slot-pool-system
    // false (r10 == 0), asset-set 0, allow-failure true.
    BaseStreamer<32>::Construct( 3, false, static_cast<BrnResource::EAssetSet>( 0 ), true );

    mpWorldEntityModule = lpWorldEntityModule;

    for ( s32 liList = 0; liList < KI_MAX_INSTANCE_LISTS; liList++ )
    {
        maInstanceLists[ liList ] = CgsResource::NULLResourcePtr;
    }
}

// ---------------------------------------------------------------------------
// GetIndexFromId  @ 0x827B0CB8
// ---------------------------------------------------------------------------
// DWARF (BrnWorldGraphicsStreamer.cpp:169..172): int32_t lId, locals liCount /
// liEntryListLength. ARTIST compares the whole u64 user id with the sign-extended
// id (extsw + cmpld at 0x827B0CCC / 0x827B0CD8).
s32
WorldGraphicsStreamer::GetIndexFromId( s32 lId ) const
{
    const s32 liEntryListLength = GetEntryListLength();
    for ( s32 liCount = 0; liCount < liEntryListLength; liCount++ )
    {
        if ( lId == GetUserId( liCount ) )
        {
            return liCount;
        }
    }

    return -1;
}

// ---------------------------------------------------------------------------
// QueryLoad  @ 0x827B0C98
// ---------------------------------------------------------------------------
s32
WorldGraphicsStreamer::QueryLoad( const StreamerTargetEntry* lpPotentialList,
                                  s32 liPotentialListLength )
{
    return mpWorldEntityModule->QueryWorldGraphicsLoad( lpPotentialList, liPotentialListLength );
}

// ---------------------------------------------------------------------------
// QueryUnload  (not separately emitted; ICF-folded "first candidate" policy)
// ---------------------------------------------------------------------------
s32
WorldGraphicsStreamer::QueryUnload( const StreamerTargetEntry* lpPotentialList,
                                    s32 liPotentialListLength )
{
    return mpWorldEntityModule->QueryWorldGraphicsUnload( lpPotentialList, liPotentialListLength );
}

// ---------------------------------------------------------------------------
// OnLoadBegin  @ 0x827B0CA8
// ---------------------------------------------------------------------------
void
WorldGraphicsStreamer::OnLoadBegin( s32 liListIndex )
{
    mpWorldEntityModule->OnWorldGraphicsLoadBegin( liListIndex );
}

// ---------------------------------------------------------------------------
// OnUnloadBegin  @ 0x827B0CB0
// ---------------------------------------------------------------------------
void
WorldGraphicsStreamer::OnUnloadBegin( s32 liListIndex )
{
    mpWorldEntityModule->OnWorldGraphicsUnloadBegin( liListIndex );
}

// ---------------------------------------------------------------------------
// IsListLoaded  @ 0x827B0D00, out of line: every caller branches to this one-instruction body.
// ---------------------------------------------------------------------------
bool
WorldGraphicsStreamer::IsListLoaded( s32 liIndex ) const
{
    return IsEntryReady( liIndex );
}

// ---------------------------------------------------------------------------
// OnLoadComplete  @ 0x827BE5C8
// ---------------------------------------------------------------------------
void
WorldGraphicsStreamer::OnLoadComplete( const BrnResource::GameDataIO::GameDataAssetEvent* lpEvent,
                                       s32 liListIndex )
{
    CGS_ASSERT_AT( mpWorldEntityModule,
        "mpWorldEntityModule",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/BrnWorldGraphicsStreamer.cpp", 129 /* ARTIST 0x827BE5F4 */);


    maInstanceLists[ liListIndex ] = static_cast<const BrnResource::GameDataIO::GetWorldUnitGraphicsResponse*>(lpEvent)->GetWorldUnitGraphicsHandle();

    mpWorldEntityModule->OnWorldGraphicsLoadComplete( lpEvent, liListIndex );
}

// ---------------------------------------------------------------------------
// OnUnloadComplete  @ 0x827BE638
// ---------------------------------------------------------------------------
void
WorldGraphicsStreamer::OnUnloadComplete( const BrnResource::GameDataIO::UnloadGameDataResponse* lpEvent,
                                         s32 liListIndex )
{
    maInstanceLists[ liListIndex ] = CgsResource::NULLResourcePtr;

    mpWorldEntityModule->OnWorldGraphicsUnloadComplete( lpEvent );
}

} // namespace BrnWorld
