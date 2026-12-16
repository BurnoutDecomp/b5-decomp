#define CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/BrnBaseStreamer.cpp"
#include "GameSource/World/BrnBaseStreamer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"   // Load/UnloadGameDataEvent
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"
#include <cstdlib>                                              // std::getenv ([car-audio] witness)

// =============================================================================
// BrnWorld::InternalBaseStreamer  (GameSource/World/BrnBaseStreamer.h DWARF home)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. This is the real .cpp home for the
// whole streamer engine: the target/current entry bookkeeping and the three-state
// (IDLE / LOADING / UNLOADING) machine that turns a target list into GameData
// load/unload requests and consumes the replies.
//
// StreamerCurrentEntry on X360 is 24 bytes: mResourceId(CgsID, u64 @+0) +
// mbSafe(bool @+8) + meStatus(EEntryStatus @+0xC) + muUserId(u64 @+0x10);
// StreamerTargetEntry is 24 bytes too: mResourceId@+0, mbSafe@+8, muUserId@+0x10.
// Every body below indexes the lists BY NAME (the X360 24-byte stride arithmetic
// in the asm is that member access, not a byte offset the host must reproduce).
//
// X360 ADDRESSES (all reconstructed in this pass unless noted):
//   Construct                    0x827C4A60      AddEntry                0x827C4B58
//   RemoveEntry                  0x827BDC40      ClearTargetList         0x827B0B50
//   ClearCurrentList             0x827B0B98      IsStreamComplete        0x827B0BE8
//   CalculatePotentialLoadList   0x827BDCB0      CalculatePotentialUnloadList 0x827BDD88
//   FindInTargetList             0x827BDEA8      FindInCurrentList       0x827BE0B8
//   AttemptLoad                  0x827BE2C8      AttemptUnload           0x827BE3D8
//   DebugGetAssetStatus          0x827BE4C8      UpdateIdle              0x827C4D38
//   UpdateLoading                0x827D41E8      UpdateUnloading         0x827D4670
//   Update                       0x827D5F50      IsAssetLoaded           0x822A1300
//   IsEntryReady                 0x827B0258
//
// The GameData request events the machine emits are the committed
// BrnResource::GameDataIO::LoadGameDataEvent (queue type 26) and
// UnloadGameDataEvent (queue type 39) -- the two ids GameDataModule::
// ProcessGameDataEvent @0x826744F0 already dispatches.
// =============================================================================

namespace BrnWorld
{

// ---------------------------------------------------------------------------
// Construct  @ 0x827C4A60
//
// Bind the three entry lists + the pending-entry ring storage, seed the sizing /
// policy fields, empty both lists, then bring up the GameData receiver queue and
// the request queue. Parameter set + store order are the console's.
// ---------------------------------------------------------------------------
void InternalBaseStreamer::Construct( StreamerTargetEntry*   lpTargetEntryList,
                                      StreamerTargetEntry*   lpTargetBuffer,
                                      StreamerCurrentEntry*  lpCurrentEntryList,
                                      s32*                   lpiPendingIndexBuffer,
                                      s32                    liStreamListLength,
                                      s32                    liPoolId,
                                      bool                   lbSlotSystem,
                                      BrnResource::EAssetSet leAssetSet,
                                      bool                   lbAllowFailure )
{
    mpTargetEntryList     = lpTargetEntryList;
    mpPotentialList       = lpTargetBuffer;
    mpCurrentEntryList    = lpCurrentEntryList;
    miStreamListLength    = liStreamListLength;
    miPotentialListLength = 0;

    meCurrentStreamMode  = E_STREAMMODE_IDLE;
    mePreviousStreamMode = E_STREAMMODE_IDLE;
    meLoadStreamStage    = E_LOADSTREAM_REQUEST;
    meUnloadStreamStage  = E_UNLOADSTREAM_REQUEST;

    miPoolId          = liPoolId;
    meAssetSet        = leAssetSet;
    mbAllowFailure    = lbAllowFailure;
    mbSlotPoolSystem  = lbSlotSystem;

    mPendingEntryQueue.Construct( lpiPendingIndexBuffer, liStreamListLength );

    // The X360 empties the TARGET list inline here (the same loop ClearTargetList
    // runs) and calls ClearCurrentList out-of-line for the current list.
    ClearTargetList();
    ClearCurrentList();

    mGDReceiverQueue.Construct();
    mGDRequestInterface.Construct();
}

// ---------------------------------------------------------------------------
// ClearTargetList  @ 0x827B0B50 -- empty every target slot (id 0 == "unused").
// ---------------------------------------------------------------------------
void InternalBaseStreamer::ClearTargetList()
{
    for ( s32 liEntry = 0; liEntry < miStreamListLength; liEntry++ )
    {
        // ARTIST store order: mbSafe (stb 8 at 0x827B0B74) before mResourceId (stdx at 0x827B0B7C).
        mpTargetEntryList[liEntry].mbSafe      = false;
        mpTargetEntryList[liEntry].mResourceId = 0;
    }
}

// ---------------------------------------------------------------------------
// ClearCurrentList  @ 0x827B0B98
// ---------------------------------------------------------------------------
void InternalBaseStreamer::ClearCurrentList()
{
    for ( s32 liEntry = 0; liEntry < miStreamListLength; liEntry++ )
    {
        mpCurrentEntryList[liEntry].mbSafe      = false;
        mpCurrentEntryList[liEntry].mResourceId = 0;
        mpCurrentEntryList[liEntry].meStatus    = StreamerCurrentEntry::E_STATUS_EMPTY;
    }
}

// ---------------------------------------------------------------------------
// FindInTargetList / FindInCurrentList  @ 0x827BDEA8 / 0x827BE0B8
// Linear scans. The ID-only overloads diagnose entries that share the requested
// nonzero resource ID but carry different user data. The two-argument overloads
// compare both fields directly. All four return -1 when absent.
// ---------------------------------------------------------------------------
s32 InternalBaseStreamer::FindInTargetList( CgsID lId ) const
{
    for ( s32 liIndex = 0; liIndex < miStreamListLength; ++liIndex )
    {
        if ( mpTargetEntryList[liIndex].mResourceId == lId )
        {
            if ( lId != 0 )
            {
                s32 liTestIndex = 0;
                do
                {
                    if ( liTestIndex != liIndex && mpTargetEntryList[liTestIndex].mResourceId != 0 &&
                         mpTargetEntryList[liTestIndex].mResourceId == lId &&
                         mpTargetEntryList[liTestIndex].muUserId != mpTargetEntryList[liIndex].muUserId )
                    {
                        CGS_FAIL_STREAM_AT( "Found a partially duplicate asset (" << lId
                            << ") from a streamer in a dangerous way!\n  index=" << liIndex
                            << ", userdata=" << mpTargetEntryList[liIndex].muUserId
                            << "\n  dupe =" << liTestIndex
                            << ", userdata=" << mpTargetEntryList[liTestIndex].muUserId,
                            CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 308 );
                    }
                    ++liTestIndex;
                }
                while ( liTestIndex < miStreamListLength );
            }
            return liIndex;
        }
    }
    return -1;
}

s32 InternalBaseStreamer::FindInTargetList( CgsID lId, u64 luUserId ) const
{
    for ( s32 liEntry = 0; liEntry < miStreamListLength; liEntry++ )
    {
        if ( ( mpTargetEntryList[liEntry].mResourceId == lId ) &&
             ( mpTargetEntryList[liEntry].muUserId    == luUserId ) )
        {
            return liEntry;
        }
    }
    return -1;
}

s32 InternalBaseStreamer::FindInCurrentList( CgsID lId ) const
{
    for ( s32 liIndex = 0; liIndex < miStreamListLength; ++liIndex )
    {
        if ( mpCurrentEntryList[liIndex].mResourceId == lId )
        {
            if ( lId != 0 )
            {
                s32 liTestIndex = 0;
                do
                {
                    if ( liTestIndex != liIndex && mpCurrentEntryList[liTestIndex].mResourceId != 0 &&
                         mpCurrentEntryList[liTestIndex].mResourceId == lId &&
                         mpCurrentEntryList[liTestIndex].muUserId != mpCurrentEntryList[liIndex].muUserId )
                    {
                        CGS_FAIL_STREAM_AT( "Found a partially duplicate asset (" << lId
                            << ") from a streamer in a dangerous way!\n  index=" << liIndex
                            << ", userdata=" << mpCurrentEntryList[liIndex].muUserId
                            << "\n  dupe =" << liTestIndex
                            << ", userdata=" << mpCurrentEntryList[liTestIndex].muUserId,
                            CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 378 );
                    }
                    ++liTestIndex;
                }
                while ( liTestIndex < miStreamListLength );
            }
            return liIndex;
        }
    }
    return -1;
}

s32 InternalBaseStreamer::FindInCurrentList( CgsID lId, u64 luUserId ) const
{
    for ( s32 liEntry = 0; liEntry < miStreamListLength; liEntry++ )
    {
        if ( ( mpCurrentEntryList[liEntry].mResourceId == lId ) &&
             ( mpCurrentEntryList[liEntry].muUserId    == luUserId ) )
        {
            return liEntry;
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// AddEntry  @ 0x827C4B58 -- put one wanted asset into the target list.
// ---------------------------------------------------------------------------
bool InternalBaseStreamer::AddEntry( CgsID lId, bool lbIsSafe, u64 luUserId )
{
    s32 liIndex = FindInTargetList( lId, luUserId );
    if ( liIndex >= 0 )
    {
        CGS_ASSERT_STREAM_AT( mpTargetEntryList[liIndex].mbSafe == lbIsSafe,
                              "Duplicate assets added to streamer with different safety levels",
                              CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 94 );
    }
    else
    {
        liIndex = FindInTargetList( 0 );
        CGS_ASSERT_STREAM_AT( liIndex >= 0, "Could not find empty slot\n",
                              CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 100 );

        // ARTIST 0x827C4CFC..0x827C4D24 reaches these stores after the full-list assert.
        mpTargetEntryList[liIndex].mbSafe      = lbIsSafe;
        mpTargetEntryList[liIndex].mResourceId = lId;
        mpTargetEntryList[liIndex].muUserId    = luUserId;
    }
    return true;
}

// ---------------------------------------------------------------------------
// RemoveEntry  @ 0x827BDC40 (the 2-argument form; the 1-argument form is the same
// scan without the user-id match and was ICF-folded on the console).
// ---------------------------------------------------------------------------
bool InternalBaseStreamer::RemoveEntry( CgsID lId, u64 luUserId )
{
    const s32 liEntry = FindInTargetList( lId, luUserId );
    if ( liEntry >= 0 )
    {
        mpTargetEntryList[liEntry].mResourceId = 0;
    }
    return true;
}

bool InternalBaseStreamer::RemoveEntry( CgsID lId )
{
    const s32 liEntry = FindInTargetList( lId );
    if ( liEntry >= 0 )
    {
        mpTargetEntryList[liEntry].mResourceId = 0;
    }
    return true;
}

// ---------------------------------------------------------------------------
// CalculatePotentialLoadList  @ 0x827BDCB0 -- every wanted entry that is not yet
// in the current list. Fills mpPotentialList (the caller's "target buffer").
// ---------------------------------------------------------------------------
s32 InternalBaseStreamer::CalculatePotentialLoadList()
{
    miPotentialListLength = 0;

    for ( s32 liEntry = 0; liEntry < miStreamListLength; liEntry++ )
    {
        const StreamerTargetEntry& lrTarget = mpTargetEntryList[liEntry];
        if ( lrTarget.mResourceId == 0 )
        {
            continue;
        }
        if ( FindInCurrentList( lrTarget.mResourceId, lrTarget.muUserId ) == -1 )
        {
            mpPotentialList[miPotentialListLength] = lrTarget;
            miPotentialListLength++;
        }
    }
    return miPotentialListLength;
}

// ---------------------------------------------------------------------------
// CalculatePotentialUnloadList  @ 0x827BDD88 -- every live entry that is no longer
// wanted (and is not already unloading).
// ---------------------------------------------------------------------------
s32 InternalBaseStreamer::CalculatePotentialUnloadList()
{
    miPotentialListLength = 0;

    for ( s32 liIndex = 0; liIndex < miStreamListLength; liIndex++ )
    {
        if ( mpCurrentEntryList[liIndex].mResourceId != 0
             && mpCurrentEntryList[liIndex].meStatus != StreamerCurrentEntry::E_STATUS_UNLOADING
             && FindInTargetList( mpCurrentEntryList[liIndex].mResourceId,
                                  mpCurrentEntryList[liIndex].muUserId ) == -1 )
        {
            mpPotentialList[miPotentialListLength].mbSafe = mpCurrentEntryList[liIndex].mbSafe;
            mpPotentialList[miPotentialListLength].muUserId = mpCurrentEntryList[liIndex].muUserId;
            mpPotentialList[miPotentialListLength].mResourceId = mpCurrentEntryList[liIndex].mResourceId;
            miPotentialListLength++;
        }
    }
    return miPotentialListLength;
}

// ---------------------------------------------------------------------------
// AttemptLoad  @ 0x827BE2C8 -- pick one potential load (through the leaf's
// QueryLoad policy) into the first free current-list slot; -1 when nothing to do.
// ---------------------------------------------------------------------------
s32 InternalBaseStreamer::AttemptLoad()
{
    if ( CalculatePotentialLoadList() > 0 )
    {
        const s32 liFreeSlot = FindInCurrentList( 0 );
        if ( liFreeSlot >= 0 )
        {
            const s32 liIndexToLoad = QueryLoad( mpPotentialList, miPotentialListLength );
            if ( liIndexToLoad >= 0 )
            {
                mpCurrentEntryList[liFreeSlot].mbSafe = mpPotentialList[liIndexToLoad].mbSafe;
                mpCurrentEntryList[liFreeSlot].mResourceId = mpPotentialList[liIndexToLoad].mResourceId;
                mpCurrentEntryList[liFreeSlot].meStatus = StreamerCurrentEntry::E_STATUS_LOADING;
                mpCurrentEntryList[liFreeSlot].muUserId = mpPotentialList[liIndexToLoad].muUserId;
                return liFreeSlot;
            }
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// AttemptUnload  @ 0x827BE3D8 -- pick one potential unload (through the leaf's
// QueryUnload policy) and mark its current-list slot UNLOADING.
// ---------------------------------------------------------------------------
s32 InternalBaseStreamer::AttemptUnload()
{
    if ( CalculatePotentialUnloadList() <= 0 )
    {
        return -1;
    }

    const s32 liPick = QueryUnload( mpPotentialList, miPotentialListLength );
    if ( liPick < 0 )
    {
        return -1;
    }

    const s32 liEntry = FindInCurrentList( mpPotentialList[liPick].mResourceId,
                                           mpPotentialList[liPick].muUserId );
    // The X360 falls straight through the not-found path into the status store, i.e.
    // it writes mpCurrentEntryList[-1].meStatus when the picked potential entry has
    // no current-list slot -- a genuine console out-of-bounds store (unreachable in
    // practice: the potential list is built FROM the current list). Guarded here
    // [documented X360 defect]; the return value is identical.
    if ( liEntry >= 0 )
    {
        mpCurrentEntryList[liEntry].meStatus = StreamerCurrentEntry::E_STATUS_UNLOADING;
    }
    return liEntry;
}

// ---------------------------------------------------------------------------
// UpdateIdle  @ 0x827C4D38 -- nothing in flight: drain every possible unload into
// the pending queue first, otherwise start one load.
// ---------------------------------------------------------------------------
InternalBaseStreamer::EStreamMode InternalBaseStreamer::UpdateIdle()
{
    CGS_ASSERT_STREAM_AT( mPendingEntryQueue.GetLength() == 0, "Streamer is idle with pending entries\n", CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 493 );

    s32 liIndexToUnload = AttemptUnload();
    while ( liIndexToUnload >= 0 )
    {
        OnUnloadBegin( liIndexToUnload );
        mPendingEntryQueue.Push( &liIndexToUnload );
        liIndexToUnload = AttemptUnload();
    }

    if ( mPendingEntryQueue.GetLength() > 0 )
    {
        meUnloadStreamStage = E_UNLOADSTREAM_REQUEST;
        return E_STREAMMODE_UNLOADING;
    }

    miCurrentEntryIndex = AttemptLoad();
    if ( miCurrentEntryIndex >= 0 )
    {
        OnLoadBegin( miCurrentEntryIndex );
        meLoadStreamStage = E_LOADSTREAM_REQUEST;

        // Queue a second entry so the load stage can post both requests.
        s32 liNewPendingIndex = AttemptLoad();
        if ( liNewPendingIndex >= 0 )
        {
            mPendingEntryQueue.Push( &liNewPendingIndex );
        }
        return E_STREAMMODE_LOADING;
    }
    return E_STREAMMODE_IDLE;
}

// ---------------------------------------------------------------------------
// UpdateLoading  @ 0x827D41E8 -- the three-stage load leg. Returns true when the
// leg is finished and the machine should go back to IDLE.
// ---------------------------------------------------------------------------
bool InternalBaseStreamer::UpdateLoading()
{
    switch ( meLoadStreamStage )
    {
    case E_LOADSTREAM_REQUEST:
        {
            s32 liPoolToUse = miPoolId + ( mbSlotPoolSystem ? miCurrentEntryIndex : 0 );
            mGDRequestInterface.LoadGameData( &mGDReceiverQueue, miCurrentEntryIndex, liPoolToUse,
                                              mpCurrentEntryList[miCurrentEntryIndex].mResourceId,
                                              meAssetSet, mbAllowFailure );
            if ( mPendingEntryQueue.GetLength() > 0 )
            {
                s32 liIndex = mPendingEntryQueue[0];
                liPoolToUse = miPoolId + ( mbSlotPoolSystem ? liIndex : 0 );
                mGDRequestInterface.LoadGameData( &mGDReceiverQueue, liIndex, liPoolToUse,
                                                  mpCurrentEntryList[mPendingEntryQueue[0]].mResourceId,
                                                  meAssetSet, mbAllowFailure );
            }
            mbLoadHasFailed   = false;
            meLoadStreamStage = E_LOADSTREAM_WAIT;
            return false;
        }

    case E_LOADSTREAM_WAIT:
        {
            mGDRequestInterface.Clear();

            if ( mGDReceiverQueue.GetLength() == 0 )
            {
                return false;
            }

            // ARTIST 0x827D43AC and 0x827D441C diagnose the queue count and the first event.
            CGS_ASSERT_STREAM_AT( mGDReceiverQueue.GetLength() == 1,
                                  "Expected only 1 event from game data module\n",
                                  CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 704 );

            const CgsModule::Event* lpEvent;
            s32 liEventSize;
            const s32 liEventId = mGDReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
            const BrnResource::GameDataIO::GameDataAssetEvent* lpGameDataEvent =
                static_cast<const BrnResource::GameDataIO::GameDataAssetEvent*>( lpEvent );

            // The event range is the pair of immediates at 0x827D440C and 0x827D4414.
            CGS_ASSERT_STREAM_AT( liEventId >= 26 && liEventId < 69,
                                  "Incorrect event type received\n",
                                  CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 712 );

            // DecFIGS :718-719 precedes the failure arm at :724-731.
            if ( !lpGameDataEvent->GetFailureFlag() )
            {
                mpCurrentEntryList[miCurrentEntryIndex].meStatus = StreamerCurrentEntry::E_STATUS_READY;
                OnLoadComplete( lpGameDataEvent, miCurrentEntryIndex );
            }
            else
            {
                mpCurrentEntryList[miCurrentEntryIndex].mbSafe      = false;
                mpCurrentEntryList[miCurrentEntryIndex].mResourceId = 0;
                mpCurrentEntryList[miCurrentEntryIndex].meStatus    = StreamerCurrentEntry::E_STATUS_EMPTY;
                mpCurrentEntryList[miCurrentEntryIndex].muUserId    = 0;
                OnLoadFail( lpGameDataEvent, miCurrentEntryIndex );
                mbLoadHasFailed = true;
            }

            mGDReceiverQueue.Clear();
            meLoadStreamStage = E_LOADSTREAM_DONE;
            return false;
        }

    case E_LOADSTREAM_DONE:
        {
            if ( mPendingEntryQueue.GetLength() > 0 )
            {
                mPendingEntryQueue.Pop( &miCurrentEntryIndex );
                OnLoadBegin( miCurrentEntryIndex );

                // ARTIST 0x827D42BC..0x827D42EC moves to WAIT after each of these exits.
                if ( !mbLoadHasFailed && CalculatePotentialUnloadList() == 0 )
                {
                    s32 liNewPendingEntry = AttemptLoad();  // DWARF BrnBaseStreamer.cpp:754.
                    if ( liNewPendingEntry >= 0 )
                    {
                        s32 liPoolToUse = miPoolId + ( mbSlotPoolSystem ? liNewPendingEntry : 0 );
                        mGDRequestInterface.LoadGameData( &mGDReceiverQueue, liNewPendingEntry, liPoolToUse,
                                                          mpCurrentEntryList[liNewPendingEntry].mResourceId,
                                                          meAssetSet, mbAllowFailure );
                        mPendingEntryQueue.Push( &liNewPendingEntry );
                    }
                }

                meLoadStreamStage = E_LOADSTREAM_WAIT;
                return false;
            }
            return true;
        }

    default:
        CGS_FAIL_STREAM_AT( "Invalid load stage\n", CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 784 );
        return false;
    }
}

// ---------------------------------------------------------------------------
// UpdateUnloading  @ 0x827D4670 -- the unload leg: post one UnloadGameDataEvent
// (queue type 39) per pending index the leaf lets go, then consume the replies.
// ---------------------------------------------------------------------------
bool InternalBaseStreamer::UpdateUnloading()
{
    switch ( meUnloadStreamStage )
    {
    case E_UNLOADSTREAM_REQUEST:
        {
            bool lbRequestsRemaining = false;

            for ( s32 liIndex = 0; liIndex < mPendingEntryQueue.GetLength(); liIndex++ )
            {
                if ( mPendingEntryQueue[liIndex] >= 0 )
                {
                    if ( OnAttemptUnload( mPendingEntryQueue[liIndex] ) )
                    {
                        const s32 liPoolToUse = miPoolId + ( mbSlotPoolSystem ? mPendingEntryQueue[liIndex] : 0 );
                        BrnResource::GameDataIO::UnloadGameDataEvent lEvent;
                        lEvent.Construct( &mGDReceiverQueue, mPendingEntryQueue[liIndex], liPoolToUse,
                                          mpCurrentEntryList[mPendingEntryQueue[liIndex]].mResourceId,
                                          meAssetSet, false );
                        mGDRequestInterface.mRequestQueue.AddEvent( lEvent, 39 );
                        mPendingEntryQueue[liIndex] = -1;
                    }
                    else
                    {
                        lbRequestsRemaining = true;
                    }
                }
            }

            if ( !lbRequestsRemaining )
            {
                meUnloadStreamStage = E_UNLOADSTREAM_WAIT;
            }
            return false;
        }

    case E_UNLOADSTREAM_WAIT:
        {
            mGDRequestInterface.mRequestQueue.Clear();

            if ( mGDReceiverQueue.GetLength() < mPendingEntryQueue.GetLength() )
            {
                return false;
            }
            CGS_ASSERT_STREAM_AT( mGDReceiverQueue.GetLength() == mPendingEntryQueue.GetLength(),
                                  "Expected " << mPendingEntryQueue.GetLength() << " events from game data module\n",
                                  CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 858 );

            const CgsModule::Event* lpEventData = 0;
            s32 liEventSize = 0;
            mGDReceiverQueue.GetFirstEvent( &lpEventData, &liEventSize );

            while ( lpEventData != 0 )
            {
                const BrnResource::GameDataIO::UnloadGameDataResponse* lpReply =
                    static_cast<const BrnResource::GameDataIO::UnloadGameDataResponse*>( lpEventData );
                const s32 liListIndex = lpReply->miEventId;

                OnUnloadComplete( lpReply, liListIndex );
                mpCurrentEntryList[liListIndex].mResourceId = 0;
                mpCurrentEntryList[liListIndex].meStatus    = StreamerCurrentEntry::E_STATUS_EMPTY;

                mGDReceiverQueue.GetNextEvent( lpEventData, &lpEventData, &liEventSize );
            }

            mGDReceiverQueue.Clear();
            mPendingEntryQueue.Clear();
            meUnloadStreamStage = E_UNLOADSTREAM_DONE;
            return false;
        }

    case E_UNLOADSTREAM_DONE:
        return true;

    default:
        CGS_FAIL_STREAM_AT( "Invalid unload stage\n", CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 901 );
        return false;
    }
}

// ---------------------------------------------------------------------------
// Update  @ 0x827D5F50 -- one frame of the machine. The request queue is cleared
// FIRST so the frame's requests are exactly what this call stages.
// ---------------------------------------------------------------------------
void InternalBaseStreamer::Update()
{
    mGDRequestInterface.mRequestQueue.Clear();

    switch ( meCurrentStreamMode )
    {
    case E_STREAMMODE_IDLE:
        meCurrentStreamMode = UpdateIdle();
        break;

    case E_STREAMMODE_LOADING:
        if ( UpdateLoading() )
        {
            meCurrentStreamMode = E_STREAMMODE_IDLE;
        }
        break;

    case E_STREAMMODE_UNLOADING:
        if ( UpdateUnloading() )
        {
            meCurrentStreamMode = E_STREAMMODE_IDLE;
        }
        break;

    default:
        CGS_FAIL_AT( "Invalid stream mode" , CGS_ARTIST_UNITY_BRNBASESTREAMER_CPP_FILE, 472);
        break;
    }
}

// ---------------------------------------------------------------------------
// IsStreamComplete  @ 0x827B0BE8 -- true when every wanted entry is live and READY.
// ---------------------------------------------------------------------------
bool InternalBaseStreamer::IsStreamComplete() const
{
    for ( s32 liEntry = 0; liEntry < miStreamListLength; liEntry++ )
    {
        const StreamerTargetEntry& lrTarget = mpTargetEntryList[liEntry];
        if ( lrTarget.mResourceId == 0 )
        {
            continue;
        }

        const s32 liCurrent = FindInCurrentList( lrTarget.mResourceId, lrTarget.muUserId );
        if ( liCurrent == -1 )
        {
            return false;
        }
        if ( mpCurrentEntryList[liCurrent].meStatus != StreamerCurrentEntry::E_STATUS_READY )
        {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// DebugGetAssetStatus  @ 0x827BE4C8 -- the debug-overlay status of one asset id.
// ---------------------------------------------------------------------------
InternalBaseStreamer::EAssetStatus InternalBaseStreamer::DebugGetAssetStatus( CgsID lId ) const
{
    const s32 liIndexInTarget = FindInTargetList( lId );
    const s32 liIndexInCurrent = FindInCurrentList( lId );

    if ( liIndexInTarget < 0 && liIndexInCurrent < 0 )
    {
        return E_AS_NOT_IN_LIST;
    }
    if ( liIndexInTarget >= 0 && liIndexInCurrent < 0 )
    {
        return E_AS_PENDING_LOAD;
    }

    if ( liIndexInTarget < 0 )
    {
        switch ( mpCurrentEntryList[liIndexInCurrent].meStatus )
        {
        case StreamerCurrentEntry::E_STATUS_LOADING:   return E_AS_PENDING_ABORT_LOAD;
        case StreamerCurrentEntry::E_STATUS_UNLOADING: return E_AS_UNLOADING;
        case StreamerCurrentEntry::E_STATUS_READY:     return E_AS_PENDING_UNLOAD;
        default:                                       return E_AS_UNKNOWN;
        }
    }

    if ( mpCurrentEntryList[liIndexInCurrent].meStatus != StreamerCurrentEntry::E_STATUS_LOADING )
    {
        if ( mpCurrentEntryList[liIndexInCurrent].meStatus == StreamerCurrentEntry::E_STATUS_UNLOADING )
        {
            return E_AS_UNLOADING;
        }
        return mpCurrentEntryList[liIndexInCurrent].meStatus == StreamerCurrentEntry::E_STATUS_READY
            ? E_AS_READY : E_AS_UNKNOWN;
    }
    return E_AS_LOADING;
}

// IsAssetLoaded (0x822A1300: miStreamListLength @ +0x10, mpCurrentEntryList @ +0xC, entry stride 0x18, a match when
// mResourceId == lId, muUserId == luUserData and meStatus == E_STATUS_READY) and IsEntryReady (0x827B0258: the
// liIndex < miStreamListLength assert on BrnBaseStreamer.h:409, then meStatus == 3) are header-inline members of
// InternalBaseStreamer (DWARF BrnBaseStreamer.h:390 / :409): see the header.

} // namespace BrnWorld
