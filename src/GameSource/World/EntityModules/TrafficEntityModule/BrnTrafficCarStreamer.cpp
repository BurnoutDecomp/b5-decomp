// =============================================================================
// BrnTrafficCarStreamer.cpp
//
// BrnTraffic::TrafficCarStreamer -- the traffic system's streamed vehicle-GRAPHICS
// table. See BrnTrafficCarStreamer.h for the member map, the three sources it was
// recovered from, and the ship-vs-reference divergence list.
//
// Bodies recovered here (X360 ARTIST addresses; * = EXPORT HOLE, see each banner):
//   Construct()                                   * 0x827539A0
//   Destruct()                                      0x8274F690
//   SetAssetList( u32, const VehicleAsset* )        0x82753A38
//   AddVehiclesToTargetList( u32, const u8* )       0x8274F6A0
//   Update( const u8*, u32 )                        0x8274F740
//   GetBonusAssets( u8*, u32* )                     0x8274F8C0
//   QueryLoad / QueryUnload                         (ICF-folded `return 0`; reference)
//   OnLoadBegin( s32 )                              0x82757E40
//   OnUnloadBegin( s32 )                            0x82758008
//   OnLoadComplete( const GameDataAssetEvent*, s32 )0x82758270
//   OnUnloadComplete( const UnloadGameDataResponse*, s32 ) 0x82753F08
// plus the five header inlines (IsTrafficAssetLoaded @0x82706160,
// AreAllAssetsLoaded @0x82706288, GetGraphicsSpec @0x8271D440,
// GetWheelGraphicsSpec @0x8271D678, NotifyAssetRenderedThisFrame *0x82706300)
// and ClearAssetList (inlined into its callers on the console).
//
// The class's constructor @0x827E3E98 is deliberately not written by hand: instruction by
// instruction it is the compiler-generated default constructor, not source. It installs the
// vtable at +0, stores 0 at +0x18 (the base's embedded VariableEventQueue's leading
// mbIsConstructed), then runs 64 iterations of a 32-byte-stride loop writing 0 to +0/+4/+8,
// `&record` to +0xC/+0x10/+0x14 and 0 to +0x18 from +10232 -- exactly
// CgsResource::BaseResourcePtr::BaseResourcePtr() @0x82204E20 applied to maGraphicsStubs[64].
// An explicit constructor would add a symbol the original does not have.
//
// The X360 asserts that stream an asset index and a state into the message buffer
// (OnLoadBegin / OnUnloadBegin / OnLoadComplete / OnUnloadComplete) are written with
// CGS_ASSERT_STREAM_AT; the message pieces and baked lines are read from ARTIST's strings.
// =============================================================================

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficCarStreamer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include <cstring>   // strstr, strlen

#include "GameShared/GameClasses/Core/CgsID.h"                        // CgsIDUnCompress, KI_CGSID_STRING_LEN

#define CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficCarStreamer.cpp"  // the original's __FILE__ literal (one per member: the unity holds several)

namespace BrnTraffic
{


// -----------------------------------------------------------------------------
// * @0x827539A0 -- export hole; the raw ARTIST instructions attest the base
// arguments, the sentinel handle and each of the 64 slot stores.
//
// The call is attested from the caller: TrafficEntityModule::Construct @0x82740220 calls
// `TrafficCarStreamer::Construct( this + 469848 )`, and UpdateStreaming @0x82748848
// addresses the same member. Every store in the reference's body has a reader in the exported
// siblings: mauLoadStates starts 0 (OnLoadBegin @0x82757E40 asserts ==0), maxLoadFlags
// starts 0 (AreAllAssetsLoaded @0x82706288 skips slots with the low two bits clear),
// mauRenderingHistory starts 0 (Update @0x8274F740 treats non-zero as recently drawn), and
// every maGraphicsStubs slot starts null (OnLoadBegin asserts it).
//
// The adaptation: the reference calls the 3-parameter
// `BaseClass::Construct( E_POOL_TRAFFIC, E_ASSETSET_GRAPHICS, false )`, but the ship base is
// 4-parameter, `Construct( liPoolId, lbSlotPoolSystem, leAssetSet, lbAllowFailure )` (pinned
// by WorldGraphicsStreamer::Construct @0x827CA388). lbSlotPoolSystem is false here because
// InternalBaseStreamer::PostLoadRequest only adds the entry index to the pool id when it is
// set, and traffic graphics all land in the single E_POOL_TRAFFIC pool.
// ARTIST827539AC..DC passes pool 15, slot-pool false, graphics set 0 and
// allow-failure true to the underlying InternalBaseStreamer::Construct.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::Construct()
{
    BaseClass::Construct( BrnResource::E_POOL_TRAFFIC,
                          false /*lbSlotPoolSystem*/,
                          BrnResource::E_ASSETSET_GRAPHICS,
                          true /*lbAllowFailure*/ );

    muNumAssets = 0;

    for( u32 luAsset = 0; luAsset < KU_MAX_VEHICLE_ASSETS; luAsset++ )
    {
        maxLoadFlags[luAsset]         = E_LOADFLAG_NONE;
        mauLoadStates[luAsset]        = E_LOADSTATE_NOT_LOADED;
        mauRenderingHistory[luAsset]  = 0;

        // The reference spells this as the fully-expanded base-40 fold of the empty string,
        // `((CgsID)0) + (CgsID)40 * (...)` twelve deep, which is CgsIDCompress("") == 0.
        maAssetIds[luAsset]           = 0;

        // ARTIST827539F8 binds from this translation unit's sentinel handle.
        maGraphicsStubs[luAsset]      = CgsResource::NULLResourcePtr;
    }
}


// -----------------------------------------------------------------------------
// @0x8274F690. The entire body is `*(this + 12280) = 0`.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::Destruct()
{
    muNumAssets = 0;
}


// -----------------------------------------------------------------------------
// @0x82753A38.
// Publish TrafficData's vehicle-asset catalogue into the streamer: for each
// asset, uncompress its CgsID to text, truncate at the first space (the baked
// ids are space-padded to 12 characters by CgsIDUnCompress), and re-compress the
// bare name through BrnResource::MakeTrafficVehicleId -- which prefixes "TVEH",
// i.e. the id the resource system streams VEH_T<code>_GR by. Then verify no two
// assets resolved to the same id.
//
// Store-for-store against the asm:
//   0x82753A38  a2 >= 0x40           -> assert "luNumAssets < KU_MAX_VEHICLE_ASSETS" (cpp:115)
//               !a3                  -> assert "lpaAssets"                           (cpp:116)
//               v4[3070] = a2        -> muNumAssets = luNumAssets
//               v8 = v4 + 2430       -> &maAssetIds[0]   (2430*4 == 9720 ✓)
//               v7 = a3, v7 += 8     -> the VehicleAsset stride is 8 ✓ (one CgsID)
//               CgsIDUnCompress(*(v7 + 4), v62)   -- Hex-Rays' split of the 8-byte
//                                       load; the source reads lpaAssets[i].GetVehicleId()
//               strstr(v62, " ")     -> truncate at the first space
//               strlen == 0          -> assert "Traffic asset <n> has no name"       (cpp:131)
//               strlen  > 8          -> assert "...longer than the max 8 characters"  (cpp:132)
//               *v8 = MakeTrafficVehicleId(v62)
//   then the O(n^2) duplicate scan (v22/v25 walking by 2 dwords == 8 bytes)
//               -> assert "Duplicate asset id ... - ids <i> and <j>"                  (cpp:147)
//
// The baked line numbers moved by two versus the reference (113/114/129/130/145), which is normal
// post-LegacySrc drift and confirms this is the same function rather than a look-alike.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::SetAssetList( u32 luNumAssets, const VehicleAsset* lpaAssets )
{
    u32 luAsset;
    char lacBuffer[KI_CGSID_STRING_LEN];
    char* lpcLastChar;

    CGS_ASSERT_AT( luNumAssets < KU_MAX_VEHICLE_ASSETS, "luNumAssets < KU_MAX_VEHICLE_ASSETS" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 115);
    CGS_ASSERT_AT( lpaAssets != 0, "lpaAssets" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 116);

    muNumAssets = luNumAssets;

    for( luAsset = 0; luAsset < luNumAssets; luAsset++ )
    {
        CgsIDUnCompress( lpaAssets[luAsset].GetVehicleId(), lacBuffer );

        // CgsIDUnCompress right-pads with spaces; the asset name is the head.
        lpcLastChar = strstr( lacBuffer, " " );
        if( lpcLastChar != 0 )
        {
            *lpcLastChar = '\0';
        }

        CGS_ASSERT_STREAM_AT( strlen( lacBuffer ) > 0, "Traffic asset " << luAsset << " has no name",
                              CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 131 );
        CGS_ASSERT_STREAM_AT( strlen( lacBuffer ) <= 8, "Traffic asset name '" << lacBuffer << "' is longer than the max 8 characters",
                              CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 132 );

        maAssetIds[luAsset] = BrnResource::MakeTrafficVehicleId( lacBuffer );
    }

    // The console keeps this scan unconditionally (it is an assert-only pass; the
    // ids are already published above).
    for( luAsset = 0; luAsset < luNumAssets; luAsset++ )
    {
        for( u32 luTestAsset = luAsset + 1; luTestAsset < luNumAssets; luTestAsset++ )
        {
            CGS_ASSERT_STREAM_AT( maAssetIds[luAsset] != maAssetIds[luTestAsset],
                                  "Duplicate asset id " << maAssetIds[luAsset] << " found in traffic asset list - ids "
                                                        << luAsset << " and " << luTestAsset,
                                  CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 147 );
        }
    }
}


// -----------------------------------------------------------------------------
// @0x8274F6A0. Flag every asset the caller's hull needs as REQUESTED this frame.
// The asm's loop body is literally `*(v3 + v7 + 9592) |= 1u` with
// `v7 = *(i + a3)` -- a byte index into maxLoadFlags.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::AddVehiclesToTargetList( u32 luNumVehicles, const u8* lpauVehicleAssetIds )
{
    CGS_ASSERT_AT( luNumVehicles <= muNumAssets,
        "luNumVehicles <= muNumAssets", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 169 /* ARTIST 0x8274F6D4 */);

    CGS_ASSERT_AT( lpauVehicleAssetIds != 0,
        "lpauVehicleAssetIds", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 170 /* ARTIST 0x8274F6F8 */);

    for( u32 luVehicle = 0; luVehicle < luNumVehicles; luVehicle++ )
    {
        const u32 luAsset = lpauVehicleAssetIds[luVehicle];

        maxLoadFlags[luAsset] |= E_LOADFLAG_REQUESTED;
    }
}


// -----------------------------------------------------------------------------
// @0x8274F740. Rebuild the base streamer's target list for this frame, then pump
// the base engine.
//
// SHIP DIVERGENCE (the asm wins over the reference): Update takes an override bonus
// list. The asm's first block is `if (a3 > 2) assert("luNumBonusAssets <=
// KU_MAX_BONUS_STREAMED_ASSETS", cpp:195)`, then ClearTargetList, then a
// two-armed branch on a2:
//   * a2 != 0 -- use the caller's list verbatim: for each entry assert
//     "lpauOverrideBonusAssets[luAsset] < muNumAssets" (cpp:234) and OR in
//     E_LOADFLAG_BONUS. The rendering history is NOT aged in this arm.
//   * a2 == 0 -- the reference's behaviour: age every history word one frame
//     (`*v8 = *v8 >> 1`) and promote up to KU_MAX_BONUS_STREAMED_ASSETS
//     still-non-zero, not-already-requested assets to BONUS.
// The sole caller, TrafficEntityModule::UpdateStreaming @0x82748848, chooses
// between the two: it passes {0, 0} normally, and a pointer+count taken out of
// its network/replay record when one is active.
//
// Then, in both arms, every asset whose low two flag bits are set is pushed into
// the base target list as `AddEntry( maAssetIds[i], true, i )` -- the user id is
// the ASSET INDEX, which is exactly what the four On* hooks read back through
// GetUserId(liListIndex).
// -----------------------------------------------------------------------------
void TrafficCarStreamer::Update( const u8* lpauOverrideBonusAssets, u32 luNumBonusAssets )
{
    CGS_ASSERT_AT( luNumBonusAssets <= KU_MAX_BONUS_STREAMED_ASSETS,
                "luNumBonusAssets <= KU_MAX_BONUS_STREAMED_ASSETS" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 195);

    ClearTargetList();

    if( lpauOverrideBonusAssets == 0 )
    {
        u32 luBonusAssetsUsed = 0;

        for( u32 luAsset = 0; luAsset < muNumAssets; luAsset++ )
        {
            // Age the 64-frame "was drawn" history one frame.
            mauRenderingHistory[luAsset] >>= 1;

            if( luBonusAssetsUsed < KU_MAX_BONUS_STREAMED_ASSETS )
            {
                if( mauRenderingHistory[luAsset] != 0 )
                {
                    if( ( maxLoadFlags[luAsset] & E_LOADFLAG_REQUESTED ) == E_LOADFLAG_REQUESTED )
                    {
                        // Already wanted for real; it does not spend a bonus slot.
                        continue;
                    }

                    maxLoadFlags[luAsset] |= E_LOADFLAG_BONUS;
                    luBonusAssetsUsed++;
                }
            }
        }
    }
    else
    {
        for( u32 luAsset = 0; luAsset < luNumBonusAssets; luAsset++ )
        {
            CGS_ASSERT_AT( lpauOverrideBonusAssets[luAsset] < muNumAssets,
                        "lpauOverrideBonusAssets[luAsset] < muNumAssets" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 234);

            maxLoadFlags[lpauOverrideBonusAssets[luAsset]] |= E_LOADFLAG_BONUS;
        }
    }

    for( u32 luAsset = 0; luAsset < muNumAssets; luAsset++ )
    {
        if( maxLoadFlags[luAsset] & E_LOADFLAG_SHOULD_BE_LOADED )
        {
            AddEntry( maAssetIds[luAsset], true /*lbIsSafe*/, luAsset /*luUserId*/ );
        }
    }

    // ORDER: UpdateLoading clears mGDRequestInterface at the top of its WAIT stage on the NEXT
    // visit, so TrafficEntityModule::UpdateStreaming must Append that queue in the SAME frame as
    // this Update and after it (its step 3 then step 5) -- the pump and the carry-over cannot
    // be split. Chain: AddEntry -> BaseClass::Update -> InternalBaseStreamer::UpdateLoading
    // E_LOADSTREAM_REQUEST -> PostLoadRequest -> mGDRequestInterface.mRequestQueue
    // .AddEvent(LoadGameDataEvent, 26).  (BrnBaseStreamer.cpp:354/364/416.)

    BaseClass::Update();
}


// -----------------------------------------------------------------------------
// @0x8274F8C0. SHIP-ONLY. Report which assets are currently held as BONUS (flag
// bits == exactly E_LOADFLAG_BONUS, i.e. bonus and NOT requested), as byte
// indices. This is the producer whose output feeds back into Update's override
// arm across a network/replay boundary.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::GetBonusAssets( u8* lpauOutBonusAssets, u32* lpuOutNumBonusAssets ) const
{
    CGS_ASSERT_AT( lpauOutBonusAssets != 0,
        "lpauOutBonusAssets", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 269 /* ARTIST 0x8274F8F0 */);
    CGS_ASSERT_AT( lpuOutNumBonusAssets != 0,
        "lpuOutNumBonusAssets", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 270 /* ARTIST 0x8274F914 */);

    u32 luBonusAssetsUsed = 0;

    for( u32 luAsset = 0; luAsset < muNumAssets; luAsset++ )
    {
        if( ( maxLoadFlags[luAsset] & E_LOADFLAG_SHOULD_BE_LOADED ) == E_LOADFLAG_BONUS )
        {
            CGS_ASSERT_AT( luBonusAssetsUsed < KU_MAX_BONUS_STREAMED_ASSETS,
                "luBonusAssetsUsed < KU_MAX_BONUS_STREAMED_ASSETS",
                    CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 277 /* ARTIST 0x8274F964 */);


            lpauOutBonusAssets[luBonusAssetsUsed] = static_cast< u8 >( luAsset );
            luBonusAssetsUsed++;
        }
    }

    *lpuOutNumBonusAssets = luBonusAssetsUsed;
}


// -----------------------------------------------------------------------------
// The two "should I load/unload one of these candidates?" hooks. The traffic
// streamer declines to arbitrate -- it drives everything through the target list
// it rebuilds each Update -- so both are `return 0`.
//
// Neither is in the X360 ledger for this class: the fourteen TrafficCarStreamer
// symbols in progress/identity.json do not include them. That is expected, not
// suspicious -- a body that is one `li r3,0 ; blr` is identical for every streamer
// that declines, so the console's ICF folds them all onto one shared thunk. The
// DecFIGS DWARF declares both in the protected virtual block (.cpp:247 / .cpp:258),
// which is what makes these recoveries rather than inventions, and they must exist
// because InternalBaseStreamer declares both pure virtual. Bodies are the reference's
// (BrnTrafficCarStreamer.cpp:242 / :258) verbatim.
// -----------------------------------------------------------------------------
s32 TrafficCarStreamer::QueryLoad( const BrnWorld::StreamerTargetEntry* lpPotentialList,
                                   s32 liPotentialListLength )
{
    (void)lpPotentialList;
    (void)liPotentialListLength;

    return 0;
}

s32 TrafficCarStreamer::QueryUnload( const BrnWorld::StreamerTargetEntry* lpPotentialList,
                                     s32 liPotentialListLength )
{
    (void)lpPotentialList;
    (void)liPotentialListLength;

    return 0;
}


// -----------------------------------------------------------------------------
// @0x82757E40. The base engine has begun loading list slot liListIndex; move the
// asset it stands for into the LOAD_STARTED state.
//
// The asm reads the user id as `*(24 * a2 + *(a1 + 12) + 16)` -- the current-entry
// list (console +12) at a 24-byte stride, field +16 -- which is exactly
// InternalBaseStreamer::GetUserId( liListIndex ), and it reads it as a 64-bit
// value (`__int64 v3`). Written by name.
//
// SHIP DIVERGENCE: the reference has FOUR asserts here; the ship has THREE -- the
// reference's "Loading traffic asset <n>, which is currently not requested" flags
// check is gone (the asm's three baked lines are 331 / 333 / 334).
// -----------------------------------------------------------------------------
void TrafficCarStreamer::OnLoadBegin( s32 liListIndex )
{
    const u64 luAsset = GetUserId( liListIndex );
    CGS_ASSERT_AT( luAsset < muNumAssets, "luAsset < muNumAssets" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 331);

    CGS_ASSERT_STREAM_AT( mauLoadStates[luAsset] == E_LOADSTATE_NOT_LOADED,
                "Traffic asset " << luAsset << " was in the wrong state when starting loading: " << mauLoadStates[luAsset],
                CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 333);
    CGS_ASSERT_STREAM_AT( maGraphicsStubs[luAsset] == CgsResource::NULLResourcePtr,
                "Loading asset " << luAsset << ", which already has a resource", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 334);

    mauLoadStates[luAsset] = E_LOADSTATE_LOAD_STARTED;
}


// -----------------------------------------------------------------------------
// @0x82758008. The base engine has begun unloading slot liListIndex: mark the
// asset UNLOAD_STARTED and drop its resource pointer back to null.
//
// The asm's last instruction is `CreateFromHandle( &maGraphicsStubs[asset],
// &dword_8300D44C )`, where dword_8300D44C == the null-sentinel + 0x14, i.e. the
// actual handle within this translation unit's NULLResourcePtr sentinel.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::OnUnloadBegin( s32 liListIndex )
{
    const u64 luAsset = GetUserId( liListIndex );
    CGS_ASSERT_AT( luAsset < muNumAssets, "luAsset < muNumAssets" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 353);

    CGS_ASSERT_STREAM_AT( mauLoadStates[luAsset] == E_LOADSTATE_LOADED,
                "Traffic asset " << luAsset << " was in the wrong state when starting unloading: " << mauLoadStates[luAsset],
                CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 355);
    CGS_ASSERT_STREAM_AT( ( maxLoadFlags[luAsset] & E_LOADFLAG_SHOULD_BE_LOADED ) == 0,
                "Unloading traffic asset " << luAsset << ", which is currently requested", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 356);
    CGS_ASSERT_STREAM_AT( maGraphicsStubs[luAsset] != CgsResource::NULLResourcePtr,
                "Unloading asset " << luAsset << ", which has no resource", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 357);

    mauLoadStates[luAsset] = E_LOADSTATE_UNLOAD_STARTED;

    maGraphicsStubs[luAsset] = CgsResource::NULLResourcePtr;
}


// -----------------------------------------------------------------------------
// @0x82758270. The bundle arrived: mark the asset LOADED and bind its
// GraphicsStub resource pointer from the response's handle.
//
// The asm's binding step is
//     CgsResource::BaseResourcePtr::CreateFromHandle( &maGraphicsStubs[asset],
//                                                     lpEvent + 32 );
// -- event byte +0x20, the GetTrafficVehicleGraphicsResponse's own resource handle,
// reached through the inherited `mHandle` (see that struct's banner in
// BrnGameDataEvents.h). The downcast below is the reference's
// (BrnTrafficCarStreamer.cpp:342) and is what gives the response type its consumer.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::OnLoadComplete( const BrnResource::GameDataIO::GameDataAssetEvent* lpEvent,
                                         s32 liListIndex )
{
    CGS_ASSERT_AT( lpEvent != 0, "lpEvent" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 382);

    const u64 luAsset = GetUserId( liListIndex );
    CGS_ASSERT_AT( luAsset < muNumAssets, "luAsset < muNumAssets" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 385);

    CGS_ASSERT_STREAM_AT( mauLoadStates[luAsset] == E_LOADSTATE_LOAD_STARTED,
                "Traffic asset " << luAsset << " was in the wrong state when finished loading: " << mauLoadStates[luAsset],
                CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 387);
    CGS_ASSERT_STREAM_AT( maGraphicsStubs[luAsset] == CgsResource::NULLResourcePtr,
                "Loading asset " << luAsset << ", which already has a resource", CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 388);

    mauLoadStates[luAsset] = E_LOADSTATE_LOADED;

    const BrnResource::GameDataIO::GetTrafficVehicleGraphicsResponse* lpResponse =
        static_cast< const BrnResource::GameDataIO::GetTrafficVehicleGraphicsResponse* >( lpEvent );
    maGraphicsStubs[luAsset] = lpResponse->GetTrafficVehicleGraphicsObjectHandle();

    CGS_ASSERT_STREAM_AT( maGraphicsStubs[luAsset] != CgsResource::NULLResourcePtr,
                "Didn't get a resource back after loading traffic asset " << luAsset, CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 395);
}


// -----------------------------------------------------------------------------
// @0x82753F08. The unload finished: the slot is free again. (The resource
// pointer was already dropped in OnUnloadBegin.)
// -----------------------------------------------------------------------------
void TrafficCarStreamer::OnUnloadComplete( const BrnResource::GameDataIO::UnloadGameDataResponse* lpEvent,
                                           s32 liListIndex )
{
    (void)lpEvent;   // the console reads nothing out of it

    const u64 luAsset = GetUserId( liListIndex );
    CGS_ASSERT_AT( luAsset < muNumAssets, "luAsset < muNumAssets" , CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 413);

    CGS_ASSERT_STREAM_AT( mauLoadStates[luAsset] == E_LOADSTATE_UNLOAD_STARTED,
                "Traffic asset " << luAsset << " was in the wrong state when finished unloading: " << mauLoadStates[luAsset],
                CGS_ARTIST_UNITY_BRNTRAFFICCARSTREAMER_CPP_FILE, 415);

    mauLoadStates[luAsset] = E_LOADSTATE_NOT_LOADED;
}


// -----------------------------------------------------------------------------
// Never called. See the header for why only the pointer-free runs are pinned.
// -----------------------------------------------------------------------------
void TrafficCarStreamer::_AssertLayout()
{
    // The three POINTER-FREE runs. Each of these spans is identical on the X360
    // and on x64 because every element is a fixed-width integer type, so the
    // console's own arithmetic (9080 + 512 == 9592 == maxLoadFlags, + 64 ==
    // mauLoadStates, + 64 == maAssetIds, + 512 == maGraphicsStubs) holds here as
    // a RELATIVE fact even though every absolute offset has moved.
    CGS_STATIC_ASSERT(( sizeof( u64 ) * KU_MAX_VEHICLE_ASSETS == 512),
                   "mauRenderingHistory is 64 x u64 == the console's 9592-9080 span" );
    CGS_STATIC_ASSERT(( sizeof( CgsID ) * KU_MAX_VEHICLE_ASSETS == 512),
                   "maAssetIds is 64 x CgsID == the console's 10232-9720 span "
                   "(Update @0x8274F740 walks it at an 8-byte stride)" );

    CGS_STATIC_ASSERT(( offsetof( TrafficCarStreamer, maxLoadFlags )
                     - offsetof( TrafficCarStreamer, mauRenderingHistory ) == 512),
                   "maxLoadFlags follows mauRenderingHistory immediately (console +9592)" );
    CGS_STATIC_ASSERT(( offsetof( TrafficCarStreamer, mauLoadStates )
                     - offsetof( TrafficCarStreamer, maxLoadFlags ) == KU_MAX_VEHICLE_ASSETS),
                   "mauLoadStates follows maxLoadFlags immediately (console +9656; the two "
                   "byte tables are exactly 0x40 apart in every exported body)" );
    CGS_STATIC_ASSERT(( offsetof( TrafficCarStreamer, maAssetIds )
                     - offsetof( TrafficCarStreamer, mauLoadStates ) == KU_MAX_VEHICLE_ASSETS),
                   "maAssetIds follows mauLoadStates immediately (console +9720)" );

    // ORDER ONLY past this point -- maGraphicsStubs holds pointers, so its stride
    // is 32 on the console and larger here. Pinning its span would be precisely
    // the X360-offsets-on-x64 bug this project keeps re-learning.
    CGS_STATIC_ASSERT(( offsetof( TrafficCarStreamer, maGraphicsStubs )
                     > offsetof( TrafficCarStreamer, maAssetIds )),
                   "maGraphicsStubs follows maAssetIds (console +10232)" );
    CGS_STATIC_ASSERT(( offsetof( TrafficCarStreamer, muNumAssets )
                     > offsetof( TrafficCarStreamer, maGraphicsStubs )),
                   "muNumAssets is the last member (console +12280)" );

    // The catalogue capacity itself, which IsTrafficAssetLoaded @0x82706160 bakes
    // as the literal 0x40 in its first assert.
    CGS_STATIC_ASSERT(( KU_MAX_VEHICLE_ASSETS == 64),
                   "KU_MAX_VEHICLE_ASSETS == 64 (cmplwi r28,0x40 @0x82706178)" );
}

}   // namespace BrnTraffic
