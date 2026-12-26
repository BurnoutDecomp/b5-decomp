#ifndef GAMESOURCE_MASSIVE_BRNMASSIVE_H
#define GAMESOURCE_MASSIVE_BRNMASSIVE_H

#include "types.hpp"
#include "GameSource/Massive/BrnMassiveDebugComponent.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "SharedClasses/Massive/MassiveLookupTable.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Subscriber.h"   // XMassiveAdClientSubscriber (base of BrnMassiveSubscriber)

// ---------------------------------------------------------------------------
// BrnMassive - Burnout's in-engine bridge to the MassiveAd in-game advertising
// client (MassiveAdClient3). It owns a fixed pool of ad subscribers (one per
// in-world advert impression event), drives the MassiveAd client tick, and feeds
// a debug overlay describing each subscriber's download/render state.
//
// No debug-info declaration exists for this TU (only this platform has Massive); the layout
// is recovered from the console's stores/loads and is reached BY NAME here:
//
//   +0x000  maSubscriberPool           inline BrnMassiveSubscriber pool (15 * 152)
//   +0x8E8  mapSubscribers[15]         pointers into the pool (CreateSubscriber)
//   +0x924  mnNumActiveSubscribers     active-slot count
//   +0x928  mpLookupTable              the loaded "MassiveTable" resource
//   +0x92C  mbField92C                 (= 0 at Construct; never read)
//   +0x92D  mbSafeToDownload           IsSafeToDownload
//   +0x92E  mbImpressionFrameStarted   per-frame latch of the impression pass
//   +0x92F  mbIsPaused                 SetIsPaused mirrors this into the client core
//   +0x930  mDebugComponent            BrnMassiveDebugComponent (60 bytes)
//   +0x96C  maiSubscriberDebugState[9] per-IE debug state codes filled by Update
// ---------------------------------------------------------------------------

#define CGS_ARTIST_BRNMASSIVE_H_FILE "..\\..\\..\\GameSource\\Massive/BrnMassive.h"

namespace BrnMassive
{
    // Maximum pooled subscribers (15) and impression-event count (9).
    const s32 KI_MAX_SUBSCRIBERS       = 15;
    const s32 KI_NUM_IMPRESSION_EVENTS = 9;

    // -----------------------------------------------------------------------
    // Per-surface ad subscriber. Inline-pooled by value inside BrnMassive and
    // constructed in place by CreateSubscriber with the surface's MassiveAd zone
    // name. Implements the SDK's three download callbacks.
    // -----------------------------------------------------------------------
    class BrnMassiveSubscriber : public MassiveAdClient3::XMassiveAdClientSubscriber
    {
    public:
        // Constructs the SDK subscriber and logs "Creating Massive Subscriber IE: <zone>".
        explicit BrnMassiveSubscriber(const char* lpcZoneName);

        // ----- SDK download callbacks ----------------------------------------
        int  MediaDownload(int liAdvertId) ;
        int  MediaDownloadComplete(const void* lpData, int liDataSize,
                                   unsigned int luMediaType, int liAdvertId) ;
        void Tick() ;

        // Latch a fresh impression description when it supersedes the stored one
        // (a larger screen size, or the previous one has been reported by Tick).
        void SetImpressionData(bool lbInView, f32 lfAngle, u32 luScreenSize,
                               u16 luScreenWidth, u16 luScreenHeight);

        // Two small accessors ARTIST only shows expanded; no build keeps their names. The first gives the 0/1 value
        // BrnMassive::Update tests at 0x823C1478..0x823C149C, the second the whole-record copies DrawSubscriber makes before
        // each field it prints (0x823C16F0, 0x823C1750, 0x823C17B4).
        bool IsDownloadFinished() const
        {
            if (miState == 3 || miState == 2)
            {
                return true;
            }
            return false;
        }
        MassiveAdClient3::MAD_Impression GetImpression() const { return mImpression; }

        MassiveAdClient3::MAD_Impression mImpression; // +0x58

        u32  muCrexID;                  // +0x78 delivered creative id
        s32  miInvElementID;            // +0x7C delivered inventory-element id
        u32  miIE;                      // +0x80 impression-event index (GetSubscriberWithIE key)
        u32  muExpectedSize;            // +0x84 replacement texture pixel-data size
        u32  muIdleFrames;              // +0x88 frames since the last download activity
        void* mpTextureData;            // +0x8C replacement texture pixel data
        s32  miState;                   // +0x90 0 idle, 1 downloading, 2 timed out, 3 ready
        bool mbImpressionReported;      // +0x94 Tick has handed the impression to the SDK
    };

    // -----------------------------------------------------------------------
    class BrnMassive
    {
    public:
        int  Construct();
        void Destruct();

        // Cache the lookup table, build + register the debug overlay, clear the
        // per-IE debug state array.
        bool Prepare(MassiveLookupTable* lpLookupTable);

        // PROVISIONAL NAME: no DWARF/PS3/SDK name found (the Massive client is X360-only); ARTIST 0x822A853C
        // (WorldEntityModule::Release's MASSIVE stage) calls the ICF-folded `return true` body 0x82C296C8 on
        // the member at +0x6790 and ignores its result: the module's release hook, a bool no-op.
        bool Release();

        // Per frame: age subscribers, tick the MassiveAd client, and (when the debug
        // overlay is on) recompute the per-IE debug states.
        void Update();

        // Construct a pooled subscriber for impression event liIE.
        BrnMassiveSubscriber* CreateSubscriber(s32 liIE, void* lpTextureData, u32 luExpectedSize);

        // Header bodies: the asserts of GetSubscriberAtIndex 0x822A3E08 name this file, and ARTIST emits both in the world
        // entity unit that calls them.
        BrnMassiveSubscriber* GetSubscriberAtIndex(s32 liIndex)
        {
            CGS_ASSERT_AT(mnNumActiveSubscribers <= KI_MAX_SUBSCRIBERS, "mnNumActiveSubsribers <= kMAXSUBSCRIBERS",
                          CGS_ARTIST_BRNMASSIVE_H_FILE, 175);
            CGS_ASSERT_STREAM_AT(liIndex < mnNumActiveSubscribers, "No Valid Subscriber at Index" << liIndex << "\n",
                                 CGS_ARTIST_BRNMASSIVE_H_FILE, 176);
            return mapSubscribers[liIndex];
        }

        // 0x822A3F08: the lookup table's item for this renderable, its subscriber resolved on first use; null when it has none.
        MassiveLookupTableItem* GetSubscriberDataAtIndex(u8 luRenderableIndex)
        {
            const u32 luNumItems = mpLookupTable->GetNumItems();
            MassiveLookupTableItem* lpItems = mpLookupTable->GetItems();
            for (u32 luItem = 0; luItem < luNumItems; ++luItem)
            {
                if (lpItems[luItem].muRenderableIndex == luRenderableIndex)
                {
                    MassiveLookupTableItem* lpItem = &lpItems[luItem];
                    if (lpItem->mpSubscriber == 0)
                    {
                        lpItem->mpSubscriber = GetSubscriberWithIE(lpItem->miIEIndex);
                    }
                    return lpItem;
                }
            }
            return 0;
        }

        BrnMassiveSubscriber*   GetSubscriberWithIE(s32 liIE);
        bool                    IsSafeToDownload() { return mbSafeToDownload || mbIsPaused; }   // 0x822A3FA8
        void                    SetIsPaused(bool lbPaused);

        s32                     GetNumActiveSubscribers() const { return mnNumActiveSubscribers; }

    private:
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((sizeof(BrnMassiveSubscriber) == 0x98), "native subscriber pool stride");
            CGS_STATIC_ASSERT((__alignof(BrnMassiveSubscriber) == 4), "native subscriber pool alignment");
            CGS_STATIC_ASSERT((offsetof(BrnMassiveSubscriber, mImpression) == 0x58), "native impression block");
            CGS_STATIC_ASSERT((offsetof(BrnMassiveSubscriber, mpTextureData) == 0x8C), "native texture pointer");
            CGS_STATIC_ASSERT((offsetof(BrnMassiveSubscriber, mbImpressionReported) == 0x94), "native impression latch");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, maSubscriberPool) == 0), "native pool at object base");
            CGS_STATIC_ASSERT((sizeof(((BrnMassive*)0)->maSubscriberPool) == 0x8E8), "native pool cleared byte count");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mapSubscribers) == 0x8E8), "native subscriber pointers");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mnNumActiveSubscribers) == 0x924), "native active count");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mpLookupTable) == 0x928), "native table pointer");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mbField92C) == 0x92C), "native unused flag");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mbSafeToDownload) == 0x92D), "native download flag");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mbImpressionFrameStarted) == 0x92E), "native frame flag");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mbIsPaused) == 0x92F), "native pause flag");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, mDebugComponent) == 0x930), "native debug component");
            CGS_STATIC_ASSERT((offsetof(BrnMassive, maiSubscriberDebugState) == 0x96C), "native debug states");
            CGS_STATIC_ASSERT((sizeof(BrnMassive) == 0x990), "native Massive bridge size");
        }

        BrnMassiveSubscriber* GetPoolSlot(s32 liSlot)
        {
            return reinterpret_cast<BrnMassiveSubscriber*>(maSubscriberPool) + liSlot;
        }

        // Construct @823AB5C0 clears exactly 0x8E8 bytes. CreateSubscriber
        // @823C1528 placement-constructs at this + index*0x98. This is raw
        // subscriber storage: its constructors run only when a slot is used.
        CGS_ALIGN(4) u8 maSubscriberPool[KI_MAX_SUBSCRIBERS * sizeof(BrnMassiveSubscriber)]; // +0x000
        BrnMassiveSubscriber*    mapSubscribers[KI_MAX_SUBSCRIBERS];               // +0x8E8
        s32                      mnNumActiveSubscribers;                           // +0x924
        MassiveLookupTable*      mpLookupTable;                                    // +0x928
        bool                     mbField92C;                                       // +0x92C
    public:
        // Read and written directly by the world entity module's impression pass.
        bool                    mbSafeToDownload;                                  // +0x92D
        bool                    mbImpressionFrameStarted;                          // +0x92E
        bool                    mbIsPaused;                                        // +0x92F

    private:
        BrnMassiveDebugComponent mDebugComponent;                                  // +0x930
        s32                      maiSubscriberDebugState[KI_NUM_IMPRESSION_EVENTS]; // +0x96C
    };
}

#endif // GAMESOURCE_MASSIVE_BRNMASSIVE_H
