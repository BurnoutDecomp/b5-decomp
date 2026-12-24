// ===================================================================================
// BrnGui::GuiTracker  -- implementation
//   class:BrnGui::GuiTracker
//
// Reconstructed store-for-store from the X360 ARTIST build. Member-by-name access; the
// tracker-information record interior and the route-info array body are held opaque in
// the owning header (their full element layout is not recovered by these accessors), so
// the accessor returns a pointer to the named record element.
// ===================================================================================
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT, CgsDev::Assert::MessageAt
#include "GameSource/Gui/BrnGuiCache.h"              // [FIX1] GuiCache::GetWorldCameraPosition
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnGuiTracker.cpp"
#define CGS_ARTIST_FILE_CGSARRAY_H "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsArray.h"
#include <cstring>   // [FIX1] std::memcpy (the three register/record copies)

#define CGS_ARTIST_BRNGUITRACKER_H_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnGuiTracker.h"
namespace BrnGui
{
    namespace
    {
        // -----------------------------------------------------------------------------
        // ⭐ FIX1 (2026-08-29). The five ids RecEvent's switch arms on, exactly as the
        // X360 `cmpwi`/jump table gives them. Named for what each arm does with the
        // record. DWARF's types for them: 64 GuiEventCache, 165 GuiEventEnterLandmarkArea,
        // 211 GuiEventRouteInformation, 232 GuiEventSetTracker, 233 GuiEventForceUpdateTracker.
        // -----------------------------------------------------------------------------
        const s32 KI_EVENT_CACHE_POINTER     = 64;    // the GuiCache handoff
        const s32 KI_EVENT_LANDMARK_REACHED  = 165;   // one landmark reached
        const s32 KI_EVENT_ROUTE_INFORMATION = 211;   // one 5136-byte route record
        const s32 KI_EVENT_SET_TRACKER       = 232;   // GuiEventSetTracker (0xE8/0xC10)
        const s32 KI_EVENT_PLAYER_SECTION    = 233;   // the player's new section id

        // BrnWorld::KI_INVALID_SECTION_INDEX, named verbatim by RegenerateRouteData's
        // assert literal; the value is the tree's committed 0x7FFF (BrnVehicleManager.h)
        // and the X360 comparison is `cmpwi 0x7FFF`.
        const u16 KI_INVALID_SECTION_INDEX = 0x7FFF;

        // ---- the three payloads the arms above reinterpret -----------------------------
        // Each is the MINIMAL shape its arm actually reads; the console hands RecEvent a
        // bare record pointer (there is no GuiEvent<N> header on this path -- see the
        // GuiEventSetTracker banner in the header for the same finding). FLAG
        // consumer-named, sizes not independently attested beyond the fields read.

        // (case 64's one-pointer payload -- BrnGui::GuiEventCachePointer -- moved to the
        // owning header 2026-09-07: BrnGui::GuiModule::Construct publishes one, so it can
        // no longer live in this TU's anonymous namespace.)

        // case 165: the arm reads a single u16 at +0x00 (`*a2`, a2 is `unsigned __int16*`)
        // and compares it against TrackerInformation::mTargetLandmarkIndex, which is itself
        // a u16 -- so the field is a landmark index.
        struct GuiEventLandmarkReached
        {
            BrnGameState::LandmarkIndex mLandmarkIndex;   // +0x00 (ARTIST 0x82502200: a halfword, compared as one)
        };
    }

    // ⭐ X360-INLINED into BrnGui::GuiModule::Construct @0x82518028 -- there is no
    // out-of-line GuiTracker::Construct symbol in the image, so this body is outlined back
    // from the eleven stores the module emits off the tracker base (r29 == gm+1131872,
    // set by `addis r29, r31, 0x11 / addi r29, r29, 0x4560` @0x82518824/@0x8251883C).
    // Store-for-store, in the console's own emission order:
    //
    //   0x82518874  stw   r30, 4(r29)          -> miTrackerCount          = 0
    //   0x8251887C  stb   r30, 0(r29)          -> mbTrackingActive        = false
    //   0x82518884  stwx  r30, r29, 0x65060    -> miCurrentlyTrackedIndex = 0
    //   0x8251888C  stb   r30, 1(r29)          -> mbRouteDataPending      = false
    //   0x82518894  stb   r30, 2(r29)          -> mbIsEntireRoute         = false
    //   0x8251889C  stb   r30, 3(r29)          -> mbHasRoute              = false
    //   0x825188AC  stwx  r30, r29, 0x65050    -> mRoutePoints count      = 0
    //   0x825188B4  sthx  r30, r29, 0x65064    -> muPlayersNewSection = 0
    //   0x825188BC  stwx  r30, r29, 0x51040    -> miNumRouteInfoReceived  = 0
    //   0x825188C4  stfsx f30, r29, 0x65068    -> mfRouteDistance         = 0.0f
    //   0x825188C8  stwx  r30, r29, 0x650EC    -> mpGuiCache              = 0
    //
    // r30 is 0 for the whole of GuiModule::Construct; f30 is flt_82001CC0, which the SAME
    // constant-pool slot proves is 0.0f -- GuiCache::Construct loads it into f31 and stores
    // it to cache+0 (mfTimeStep), which Hex-Rays renders `*v47 = 0.0`. (ClearTracker below
    // reads the identical literal.)
    //
    // ⚠️ TWO honest deltas from the console's stores, both value-identical here:
    //   * +0x65064 is written with a HALF-word (`sthx`) by the console even though the only
    //     other writer -- RecEvent's case-233 arm -- writes the full word. Big-endian, that
    //     `sth 0` clears the member's high half only. The host writes the whole named word
    //     (the member is s32); the observable value is the same 0 either way, and going
    //     through the name is what the x64 gate requires.
    //   * the point-array count word at +0x65050 is mRoutePoints' own CgsArray count, so it
    //     goes through Clear() exactly as ClearTracker's identical store does.
    //
    // ⛔ NOT the same as ClearTracker: Construct seeds miCurrentlyTrackedIndex to 0 (not
    // -1) and DOES clear mbHasRoute (which ClearTracker deliberately leaves alone).
    // Reproduced as the console has it.
    void GuiTracker::Construct()
    {
        miTrackerCount          = 0;       // stw   0, 4(r29)
        mbTrackingActive        = false;   // stb   0, 0(r29)
        miCurrentlyTrackedIndex = 0;       // stwx  0, r29, 0x65060
        mbRouteDataPending      = false;   // stb   0, 1(r29)
        mbIsEntireRoute         = false;   // stb   0, 2(r29)
        mbHasRoute              = false;   // stb   0, 3(r29)
        mRoutePoints.Clear();              // stwx  0, r29, 0x65050
        muPlayersNewSection = 0;       // sthx  0, r29, 0x65064
        miNumRouteInfoReceived  = 0;       // stwx  0, r29, 0x51040
        mfRouteDistance         = 0.0f;    // stfsx flt_82001CC0 (0.0f), r29, 0x65068
        mpGuiCache              = 0;       // stwx  0, r29, 0x650EC
    }

    // @ 0x82443EC0 - bounds-checked pointer to tracker record `liIndex`.
    // The X360 tests both ends (liIndex < 0 || liIndex >= miTrackerCount), streaming the
    // dynamic "Invalid tracker index - out of range: <i> :: <n>" message into the assert
    // buffer (BrnGuiTracker.h:279) on failure; the house assert forwards the static text.
    // Then returns this + 48*liIndex + 0x10 (slwi/add/slwi address arithmetic) ==
    // &maTrackerRecords[liIndex].
    GuiTracker::TrackerInformation* GuiTracker::GetTrackerInformation(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < miTrackerCount,
                   "Invalid tracker index - out of range: " << liIndex << " :: " << miTrackerCount,
                   CGS_ARTIST_BRNGUITRACKER_H_FILE, 279);

        return &maTrackerRecords[liIndex];
    }

    // @ 0x82488ED0 - route-info availability. Returns false when the has-route flag at
    // +0x03 is clear (early `lbz 3` / `beq`). Otherwise reads the route-info array's
    // live-count word at +0x65050, asserting it was Construct/Clear'd (count != -1,
    // CgsArray.h:336), and returns true only when the count is >= 2 (the `cmplwi 2` /
    // `bge` -> 1, else 0). The X360 returns the 0/1 in the low byte (clrlwi 24).
    bool GuiTracker::IsRouteInfoAvailable() const
    {
        // [FIX1] The word at +0x65050 is mRoutePoints' own CgsArray count -- the assert string at ARTIST
        // 0x82488F08 IS CgsArray.h:336's (GetLength). ARTIST has one exit that narrows a bool built by
        // `li 0` / `cmplwi 2; bge -> 1` (0x82488F2C..0x82488F3C): a single `&&` expression.
        return mbHasRoute && mRoutePoints.GetLength() >= static_cast<u32>(KI_ROUTE_MIN_POINTS);
    }

    // @ 0x824FA0A8 - drop the current route / tracker state. A straight-line, branch-free,
    // call-free store sequence (blr right after the last store); reproduced store-for-store
    // in the X360 order:
    //
    //   lfs   f0, flt_82001CC0   /  stfsx f0, r3, 0x65068  -> mfRouteDistance    = 0.0f
    //   li    r11, 0             /  stwx  r11, r3, 0x65050 -> miRouteInfoCount   = 0
    //                               stb   r11, 0(r3)       -> head byte 0        = 0
    //                               stb   r11, 1(r3)       -> head byte 1        = 0
    //                               stb   r11, 2(r3)       -> head byte 2        = 0
    //                               stw   r11, 4(r3)       -> miTrackerCount     = 0
    //   li    r10, -1            /  stwx  r10, r3, 0x65060 -> word @+0x65060     = -1
    //
    // Notes on the two spans this has to reach through, both held opaque by the owning
    // header (BrnGuiTracker.h), which recovered only the offsets its three accessors read:
    //
    //  * The three `stb 0` at +0x00/+0x01/+0x02 are three separate byte flags, not a vtable
    //    pointer: the X360 writes single bytes into them, and IsRouteInfoAvailable reads a
    //    fourth byte flag (mbHasRoute) immediately after at +0x03. ClearTracker
    //    deliberately does NOT clear mbHasRoute -- the has-route flag survives the clear.
    //  * ⭐ FIX1 2026-08-29: the two members this used to reach through reserved carves are
    //    NAMED now. The old note "no X360 reader of +0x65060 is recovered, so it is left
    //    unnamed" is superseded -- RecEvent's 165/232 arms and RegenerateRouteData all read
    //    and write it, and RegenerateRouteData's own assert spells it
    //    "miCurrentlyTrackedIndex != -1", which is the very -1 this writes. The `stwx 0,
    //    r3, 0x65050` is likewise mRoutePoints' CgsArray count, so it goes through Clear().
    void GuiTracker::ClearTracker()
    {
        // Statement order: the array count first and the route distance last; ARTIST builds the three big
        // offsets (0x65050, 0x65060, 0x65068) up front (0x824FA0A8..0x824FA0C0) only in this order.
        mRoutePoints.Clear();     // stwx  0,  r3, 0x65050  (the Array<> count word)

        mbTrackingActive   = false;   // stb 0, 0(r3)
        mbRouteDataPending = false;   // stb 0, 1(r3)
        mbIsEntireRoute    = false;   // stb 0, 2(r3)

        miTrackerCount = 0;        // stw   0,  4(r3)

        miCurrentlyTrackedIndex = -1;   // stwx -1, r3, 0x65060
        mfRouteDistance = 0.0f;    // stfsx flt_82001CC0 (0.0f), r3, 0x65068
    }

    // =================================================================================
    //  ⭐ FIX1 (2026-08-29): the RecEvent slice. Three functions, no invented arms.
    // =================================================================================

    // @ 0x824FA008 -- flatten the received route records into the drawable point line.
    //
    // Store-for-store: clear the point array's count first (`stw 0, this+0x65050`), then
    // for each of the miNumRouteInfoReceived records walk its own miNumPoints entries
    // (cursor `v6` starts at record+0 and strides 16 bytes) and Append each 16-byte VMX
    // register into mRoutePoints. Finish by clearing mbRouteDataPending and RAISING
    // mbHasRoute -- this is the ONLY writer of mbHasRoute in the whole class, which is why
    // IsRouteInfoAvailable could never return true before this body existed.
    //
    // ⚠️ The record loop is driven by the RECEIVE COUNT, not by event id: the console walks
    // maRouteInformation[0 .. miNumRouteInfoReceived), so records land in arrival order but
    // are indexed by miEventId when written (case 211). That is a console behaviour, not a
    // reconstruction choice -- reproduced as-is.
    void GuiTracker::GenerateRouteData()
    {
        s32 liEndIndex;     // DWARF cpp:240
        s32 liRouteIndex;   // DWARF cpp:243
        s32 liNodeIndex;    // DWARF cpp:244

        mRoutePoints.Clear();   // stw 0, this+0x65050

        liEndIndex = miNumRouteInfoReceived;
        for (liRouteIndex = 0; liRouteIndex < liEndIndex; ++liRouteIndex)
        {
            const RouteInformation* lpRouteInfo = &maRouteInformation[liRouteIndex];   // DWARF cpp:247

            // ARTIST 0x824FA070 reloads the record's point count after every Append (`lwz r11,0(r29)`).
            for (liNodeIndex = 0; liNodeIndex < lpRouteInfo->miNumPoints; ++liNodeIndex)
            {
                mRoutePoints.Append(lpRouteInfo->mav3Points[liNodeIndex]);
            }
        }

        mbRouteDataPending = false;   // stb 0, 1(this)
        mbHasRoute         = true;    // stb 1, 3(this)
    }

    // @ 0x824F41E0 -- re-base the tracker set on the player's own record.
    //
    // The console: memcpy the whole 0xC00 record block onto the stack; store the latched
    // player section id into mPlayersTrackerInfo.muTargetSectionId (asserting it is not the
    // invalid-section sentinel 0x7FFF); copy mPlayersTrackerInfo into maTrackerRecords[0]
    // (six 8-byte moves == the 48-byte record); assert a tracker is selected; then set
    // miTrackerCount = 1 and copy the SNAPSHOT's records [miCurrentlyTrackedIndex ..
    // old miTrackerCount) into slots 1.. , bumping miTrackerCount once per copy. Finally
    // miCurrentlyTrackedIndex = 1, mbRouteDataPending = 1, miNumRouteInfoReceived = 0.
    //
    // The stack snapshot is load-bearing, not a Hex-Rays artefact: the source slots overlap
    // the destination slots (source index >= 1 whenever the tracked index is 1), so copying
    // in place would read records this pass has already overwritten.
    void GuiTracker::RegenerateRouteData()
    {
        // DWARF locals (BrnGuiTracker.cpp:272 / :286 / :291).
        TrackerInformation lTrackedItems[KI_TRACKER_RECORD_CAPACITY];
        int32_t liNumTrackedItemsLeft;
        int32_t liIndex;
        std::memcpy(lTrackedItems, maTrackerRecords, sizeof(lTrackedItems));   // memcpy(v15, a1+0x10, 0xC00)

        mPlayersTrackerInfo.muTargetSectionId =
            static_cast<u16>(muPlayersNewSection);                   // sth -> this+0xC30
        CGS_ASSERT_AT(mPlayersTrackerInfo.muTargetSectionId != KI_INVALID_SECTION_INDEX,
                   "mPlayersTrackerInfo.muTargetSectionId != BrnWorld::KI_INVALID_SECTION_INDEX", CGS_ARTIST_FILE, 280);

        maTrackerRecords[0] = mPlayersTrackerInfo;                       // the six 8-byte moves

        CGS_ASSERT_AT(miCurrentlyTrackedIndex != -1, "miCurrentlyTrackedIndex != -1", CGS_ARTIST_FILE, 284);

        liNumTrackedItemsLeft = miTrackerCount - miCurrentlyTrackedIndex;   // v10

        miTrackerCount = 1;                                              // stw 1, 4(this)
        // ARTIST 0x824F42B8 reloads the tracked index at the top of every pass.
        for (liIndex = 0; liIndex < liNumTrackedItemsLeft; ++liIndex)
        {
            maTrackerRecords[1 + liIndex] = lTrackedItems[miCurrentlyTrackedIndex + liIndex];
            ++miTrackerCount;                                            // ++*(a1 + 4)
        }

        miCurrentlyTrackedIndex  = 1;       // stw 1, this+0x65060
        mbRouteDataPending       = true;    // stb 1, 1(this)
        miNumRouteInfoReceived   = 0;       // stw 0, this+0x51000
    }

    // @ 0x82501D28 -- the tracker's event sink.
    //
    // NAME: the X360 symbol and the DWARF row both spell it `RecEvent` (no 'v'); that is
    // the spelling kept here and at the CrashNavMapEvent call site.
    //
    // The console asserts the event pointer through the streamed-message path
    // (StrStream "Invalid event pointer", BrnGuiTracker.cpp:104) and then falls into a
    // five-arm switch; unknown ids do nothing at all. liEventSize
    // is accepted and unused by the console body -- every arm knows its own record size --
    // so it is deliberately not consulted here either.
    void GuiTracker::RecEvent(const CgsModule::Event* lpEvent, s32 liEventId, s32 liEventSize)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event pointer", CGS_ARTIST_FILE, 104);   // cpp:104

        // The arms stand in ARTIST's block order (0x82502090, 0x825021F0, 0x8250228C, 0x82502324, 0x825023AC),
        // which is the order of DWARF's local lines.
        switch (liEventId)
        {
            // 232: the whole tracked set. An empty set is a teardown; any other is adopted and arms the route
            // receive (mbHasRoute stays false until GenerateRouteData raises it).
            case KI_EVENT_SET_TRACKER:
            {
                const GuiEventSetTracker* lpSetTrackerEvent = reinterpret_cast<const GuiEventSetTracker*>(lpEvent);   // cpp:110

                CGS_ASSERT_STREAM_AT(lpSetTrackerEvent->miNumTrackedItems >= 0 && lpSetTrackerEvent->miNumTrackedItems < KI_TRACKER_STACK_SIZE,
                    "Invalid number of trackers", CGS_ARTIST_FILE, 112);   // cpp:112

                if (lpSetTrackerEvent->miNumTrackedItems == 0)
                {
                    ClearTracker();
                }
                else
                {
                    miTrackerCount          = lpSetTrackerEvent->miNumTrackedItems;
                    mbIsEntireRoute         = lpSetTrackerEvent->mbIsEntireRoute;
                    miNumRouteInfoReceived  = 0;
                    mbTrackingActive        = true;
                    mbRouteDataPending      = (lpSetTrackerEvent->miNumTrackedItems > 1);
                    mbHasRoute              = false;
                    mfRouteDistance         = 0.0f;
                    miCurrentlyTrackedIndex = lpSetTrackerEvent->miCurrentlyTrackedIndex;

                    for (s32 liIndex = 0; liIndex < lpSetTrackerEvent->miNumTrackedItems; ++liIndex)   // cpp:131
                    {
                        maTrackerRecords[liIndex] = lpSetTrackerEvent->mTrackedDataInfo[liIndex];
                    }
                }
                break;
            }

            // 165: a landmark was reached. Only the one currently headed for counts; advancing past the last
            // tracker tears the set down, otherwise the route is regenerated for the new leg.
            case KI_EVENT_LANDMARK_REACHED:
            {
                const GuiEventLandmarkReached* lpEnterLandmarkArea = reinterpret_cast<const GuiEventLandmarkReached*>(lpEvent);   // cpp:141

                if (mbTrackingActive &&
                    lpEnterLandmarkArea->mLandmarkIndex == maTrackerRecords[miCurrentlyTrackedIndex].mTargetLandmarkIndex)
                {
                    ++miCurrentlyTrackedIndex;
                    if (miCurrentlyTrackedIndex == miTrackerCount)
                    {
                        ClearTracker();
                    }
                    else
                    {
                        GenerateRouteData();
                    }
                }
                break;
            }

            // 211: one route record. The first tracker has no leg into it, so miTrackerCount - 1 records are due.
            case KI_EVENT_ROUTE_INFORMATION:
            {
                const RouteInformation* lpRouteInformaton = reinterpret_cast<const RouteInformation*>(lpEvent);   // cpp:165

                CGS_ASSERT_AT(lpRouteInformaton->miEventId >= 0 && lpRouteInformaton->miEventId < KI_TRACKER_STACK_SIZE,
                    "lpRouteInformaton->miEventId >= 0 && lpRouteInformaton->miEventId < KI_TRACKER_STACK_SIZE", CGS_ARTIST_FILE, 166);

                maRouteInformation[lpRouteInformaton->miEventId] = *lpRouteInformaton;
                ++miNumRouteInfoReceived;
                mfRouteDistance += lpRouteInformaton->mfRouteDistance;

                if (miNumRouteInfoReceived < miTrackerCount - 1)
                {
                    mbRouteDataPending = true;
                }
                else
                {
                    GenerateRouteData();
                }
                break;
            }

            // 64: the GuiCache hand-off: refresh the player's own record and keep the first cache pointer.
            case KI_EVENT_CACHE_POINTER:
            {
                const GuiEventCachePointer* lpcacheEvent = reinterpret_cast<const GuiEventCachePointer*>(lpEvent);   // cpp:188
                CGS_ASSERT_AT(lpcacheEvent->mpCachePointer != 0, "lpcacheEvent->mpCachePointer", CGS_ARTIST_FILE, 189);

                const GuiPlayerInfo* lpPlayerInfo = lpcacheEvent->mpCachePointer->GetPlayerInfo();   // cpp:191
                CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 192);

                mPlayersTrackerInfo.meIconType  = GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PLAYER_CAR;
                mPlayersTrackerInfo.mv3Position = lpPlayerInfo->mv3PlayerCarPosition;

                if (mpGuiCache == 0)
                {
                    mpGuiCache = lpcacheEvent->mpCachePointer;
                }
                break;
            }

            // 233: the player moved to a new section; re-base the set around the player.
            case KI_EVENT_PLAYER_SECTION:
            {
                const GuiEventForceUpdateTracker* lpForceUpdateEvent = reinterpret_cast<const GuiEventForceUpdateTracker*>(lpEvent);   // cpp:206

                muPlayersNewSection = lpForceUpdateEvent->muPlayersNewSection;
                RegenerateRouteData();
                break;
            }
        }
    }
}

namespace BrnGui
{
// ARTIST 0x824F4358: refresh the compact active landmark list from remaining trackers.
const BrnGameState::LandmarkIndex* GuiTracker::GetActivelyTrackedLandmarks()
{
    if (miCurrentlyTrackedIndex != -1)
    {
        // The assert texts are the stringised conditions (ARTIST 0x82072338 / 0x82072370) and
        // carry the original BrnGuiTracker.cpp lines 347/348 (li r5 @0x824F43D8 / @0x824F4400).
        s32 liActiveTrackedCount = 0;
        for (s32 liIndex = miCurrentlyTrackedIndex; liIndex < miTrackerCount; ++liIndex)
        {
            CGS_ASSERT_AT((liIndex >= 0) && (liIndex < KI_TRACKER_STACK_SIZE),
                       "(liIndex >= 0) && (liIndex < KI_TRACKER_STACK_SIZE)",
                                                 CGS_ARTIST_FILE, 347);
            CGS_ASSERT_AT((liActiveTrackedCount >= 0) && (liActiveTrackedCount < KI_TRACKER_STACK_SIZE),
                       "(liActiveTrackedCount >= 0) && (liActiveTrackedCount < KI_TRACKER_STACK_SIZE)",
                                                 CGS_ARTIST_FILE, 348);
            maActivelyTrackedLandmarks[liActiveTrackedCount++] =
                BrnGameState::LandmarkIndex(maTrackerRecords[liIndex].mTargetLandmarkIndex);
        }
    }
    return maActivelyTrackedLandmarks;
}

// The entry count of the list GetActivelyTrackedLandmarks refreshes.
// Nothing tracked -> 0; otherwise the [miCurrentlyTrackedIndex, miTrackerCount) tail, which
// is exactly the span the refresh loop above writes. No asserts on the console side.
s32 GuiTracker::GetNumActivelyTrackedLandmarks() const
{
    if (miCurrentlyTrackedIndex == -1)
    {
        return 0;
    }
    return miTrackerCount - miCurrentlyTrackedIndex;
}
}

// FOLDED FROM BrnGuiTracker_wY_00.cpp
// ===================================================================================
// BrnGui::GuiTracker -- the route request (GUI out 494, CalculateRoute)
//   class:BrnGui::GuiTracker, partfile of BrnGuiTracker.cpp
//
// GuiTracker::Update asks the game for one route leg at a time; the answer comes back
// as a 211 route record into RecEvent (BrnGuiTracker.cpp), which re-arms the request
// for the next leg until the whole tracked set is routed.
// ===================================================================================
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"
#include "GameSource/Gui/BrnGuiCache.h"                  // GetLandmarkInfoFromIndex / AtPositionInList
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"    // BrnGui::CalculateRoute
#include "GameSource/GameState/BrnGameStateTypes.h"      // BrnGameState::LandmarkIndex
#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"


namespace BrnGui
{
    // GuiTracker::Update (45 insns). Only while mbRouteDataPending: the leg number is the
    // count of route records already received, the leg runs from tracker record [leg] to
    // record [leg + 1] (each record's whole 16-byte position lane), each end is filled by
    // ContructRouteNodeFromTrackedItem, the record is published, and the pending flag
    // drops (`stb 0, 1(this)`).
    //
    // The console leaves the section-index halves as stack residue.
    void GuiTracker::Update(CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        if (!mbRouteDataPending)
        {
            return;
        }

        CalculateRoute lCalculateRoute;

        // DWARF (BrnGuiTracker.cpp:71) lists only lCalculateRoute (:75): ARTIST 0x82511BD0 keeps the address of
        // miNumRouteInfoReceived in r30 and re-reads it before the second ContructRouteNodeFromTrackedItem call.
        lCalculateRoute.mu16EventID    = static_cast<u16>(miNumRouteInfoReceived);           // sth -> +0x44
        lCalculateRoute.maPositions[0] = maTrackerRecords[miNumRouteInfoReceived].mv3Position;
        lCalculateRoute.maPositions[1] = maTrackerRecords[miNumRouteInfoReceived + 1].mv3Position;

        ContructRouteNodeFromTrackedItem(&maTrackerRecords[miNumRouteInfoReceived], &lCalculateRoute, 0);
        ContructRouteNodeFromTrackedItem(&maTrackerRecords[miNumRouteInfoReceived + 1], &lCalculateRoute, 1);

        lpOutput->AddGuiOutEvent(lCalculateRoute);

        mbRouteDataPending = false;
    }

    // GuiTracker::ContructRouteNodeFromTrackedItem (121 insns). Three non-gating asserts,
    // then by the item's icon type:
    //   LANDMARK  -> end type LANDMARK, junction 0, the landmark's CgsID (the `ld` of the
    //                GuiCache::GetLandmarkInfoFromIndex record's +0x10 identity word);
    //   JUNCTION  -> end type JUNCTION, the item's junction id, landmark id 0;
    //   otherwise -> the streamed "can't deal with items of type <n>" assert, nothing written.
    void GuiTracker::ContructRouteNodeFromTrackedItem(const TrackerInfo* lpInTrackedItem,
                                                      CalculateRoute* lpOutCalculateRouteEvent,
                                                      s32 liNodeIndex)
    {
        CGS_ASSERT_AT(lpInTrackedItem != 0, "lpInTrackedItem", CGS_ARTIST_FILE, 418);
        CGS_ASSERT_AT(lpOutCalculateRouteEvent != 0, "lpOutCalculateRouteEvent", CGS_ARTIST_FILE, 419);
        CGS_ASSERT_AT((0 <= liNodeIndex) && (CalculateRoute::KI_MAX_POINTS > liNodeIndex),
                   "(0 <= liNodeIndex) && (CalculateRoute::KI_MAX_POINTS > liNodeIndex)", CGS_ARTIST_FILE, 420);

        switch (lpInTrackedItem->meIconType)
        {
            case GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK:
            {
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 426);

                GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;
                mpGuiCache->GetLandmarkInfoFromIndex(
                    BrnGameState::LandmarkIndex(lpInTrackedItem->mTargetLandmarkIndex),
                    &lLandmarkInfo);

                lpOutCalculateRouteEvent->mePointTypes[liNodeIndex] =
                    CalculateRoute::E_ROUTE_END_POINT_TYPE_LANDMARK;
                lpOutCalculateRouteEvent->muJunctionIDs[liNodeIndex] = 0;
                lpOutCalculateRouteEvent->maLandmarkIDs[liNodeIndex] = lLandmarkInfo.GetCgsId();
                break;
            }

            case GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_JUNCTION:
                lpOutCalculateRouteEvent->mePointTypes[liNodeIndex] =
                    CalculateRoute::E_ROUTE_END_POINT_TYPE_JUNCTION;
                lpOutCalculateRouteEvent->muJunctionIDs[liNodeIndex] =
                    lpInTrackedItem->mTargetJunctionId;
                lpOutCalculateRouteEvent->maLandmarkIDs[liNodeIndex] = 0;
                break;

            default:
                // The console streams the icon type after the text into the assert buffer;
                // the static head is passed through (the house convention for streamed asserts).
                CGS_FAIL_STREAM_AT("Route request mechanism can't deal with items of type " << lpInTrackedItem->meIconType << "\n", CGS_ARTIST_FILE, 457);
                break;
        }
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_CGSARRAY_H
