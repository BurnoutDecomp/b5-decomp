#pragma once

#include <cstddef>   // offsetof (layout pins in _AssertLayout)
#include "GameSource/Gui/BrnGuiWorldDataController.h"
#include "types.hpp"
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventTimeInfo (by value: mTimeInfo)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"
#include "GameShared/GameClasses/Core/CgsID.h"     // CgsID (u64) -- mPursuedCarID / mShutdownCarID
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CGS_ASSERT_STREAM_AT (the header-inline race-car accessors)
#define CGS_ARTIST_BRNGUICACHE_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h"   // the header-inline accessors' assert path
#include "GameShared/GameClasses/Language/CgsSku.h" // actual ESku/ELanguage
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"   // BrnGui::GuiFlow (AppendExpectedAptComponent selector)
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h" // EBurnoutSkillType (GetCurrentSkillzSelected / GetBurnoutSkill)
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/BrnGuiOptionsDataProfileDLC1.h" // BrnGui::OptionsDataProfileDLC1 (live DLC1 options block @+0x12BE8; self-contained header, no clashing slices)
#include "GameSource/BurnoutConstants.h"          // EActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_COUNT
#include "BrnCommonTypes.h"                        // Vector3 / Vector4 (event-position / camera accessors)
#include "GameSource/GameState/BrnCgsPlayerName.h" // CgsNetwork::PlayerName (COMPLETE: value member of ReplayPlayerActive below)
#include "GameSource/GameState/BrnGameStateTypes.h" // BrnGameState::LandmarkIndex (COMPLETE: 2-byte value member mCurrentLandmarkIndex below; header pulls only types.hpp)
#include "GameSource/Replays/BrnReplayStatusInterface.h" // BrnReplays::ReplayIO::StatusInterface (by value: mReplayStatusInterface below; pulls only types.hpp + BrnReplayReels.h)
// [gateui r4] CE-4: BrnGui::InGameMessagesQueue is a BY-VALUE member of the cache at
// +0x4080 (see mInGameMessagesQueue), so the COMPLETE type is required here. No cycle:
// that header pulls only types.hpp / BrnCommonTypes.h / BrnGameStateSharedIO.h /
// BrnGuiFlaptComponent.h / BrnFlaptTextFieldRef.h / BrnHudMessageController.h, and none of
// them (transitively) includes BrnGuiCache.h.
#include "GameSource/Gui/BrnGuiRaceCarInfoEvent.h"   // GuiRaceCarInfoEvent (mRaceCarInfo, by value)
#include "GameSource/Gui/Flow/HUD/Components/BrnInGameMessagesComponent.h" // BrnGui::InGameMessagesQueue (by value)
#include "GameShared/GameClasses/Numeric/CgsRandom.h"   // CgsNumeric::Random (by value: mRandom)
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"
#include "GameSource/Gui/Events/BrnGuiEventOnlinePostEvent.h" // BrnGui::GuiEventOnlinePostEvent (by value: mOnlinePostEventData)
#include "GameSource/GameState/Progression/BrnProfile.h" // BrnProgression::Profile (COMPLETE: header-inline UnlockCredits below)

// [friends wave] forward declaration for the +0xB868 branch-mirror friendship
namespace BrnGui { class FriendsListComponent; }

// BrnGui::GuiCache subsystem (DecFIGS DWARF: BrnGuiCache.h). StateLoadingHelper is the
// resource/component watcher embedded in the cache; GuiCache is the cache itself. Only
// the methods reached by the in-scope GUI code are declared on GuiCache (its full data
// layout is an out-of-scope boundary object the leaves only touch through these calls).
namespace CgsGui { struct ObjectController; struct GuiEventAptTriggerPayload; class GuiEventTimeInfo; }
// GuiCache::Construct's second argument and the mpSystemUserProfile member below (pointer
// only; home GameShared/GameClasses/Gui/CgsGuideIntegration.h).
namespace CgsGui { class SystemUserProfile; }
namespace CgsGui { namespace ModelIO { struct InputBuffer; } }
namespace CgsDev { struct StrStream; }            // StateLoadingHelper::AppendResourceInfo arg (by reference)
namespace BrnResource { class ChallengeList; } // GetFreeburnChallengeList return (pointer only)
namespace BrnGui { struct WorldDataController; }  // GetWorldDataController return (pointer only)
namespace BrnProgression { class ProfileEvent; } // GetProfileEvent return (pointer only)
namespace BrnProgression { struct Race; }         // GetPresetRace return (pointer only; home SharedClasses/Progression/BrnRace.h)
namespace BrnProgression { class Profile; }       // DetermineCarUnlockPending arg (pointer only; class per BrnProfile.h:208)
namespace BrnGameState { class LandmarkIndex; }    // GetLandmarkInfoFromIndex arg (by value)
// HandleSpecificPreSetRacesEvent arg (pointer only; the whole per-mode preset-event
// interface the cache adopts by value into mEvents.mEvents). Home:
// GameSource/GameState/BrnGameStateSharedIO.h -- NOT included here, that header pulls the
// whole game-state IO tree into this GUI boundary header.
namespace BrnGameState { namespace GameStateModuleIO { class SpecificGameModeEventInterface; } }
// GetRequiredScoreForMedal arg (by value). Opaque-enum forward declaration with the
// committed underlying type -- the SAME idiom (and the same underlying type) as
// GameSource/GameState/BrnGameStateSharedIO.h:22; the definition lives in
// GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h:144, which cannot be
// included here (it pulls the whole game-state IO tree into this GUI boundary header).
// A fixed-underlying-type enum is a COMPLETE type after an opaque declaration, so it can
// be taken by value and used as an array subscript below.
namespace BrnGameState { enum ECurrentMedalTargetTime ; }
namespace BrnNetwork { namespace BrnNetworkModuleIO { struct InGamePlayerStatusData; } } // GetOnlinePlayerInfo return (pointer only; home BrnNetworkModuleInGamePlayerStatusInterface.h)
// CgsNetwork::PlayerName is now a COMPLETE type (included above): it is the lead value member
// of ReplayPlayerActive (the replay-player-active table entry GetSortedReplayPlayerActive
// returns). Home: GameSource/GameState/BrnCgsPlayerName.h.

// [gateui] The HUD-message controller is BrnResource::HudMessageController
// (SharedClasses/DataLists/BrnHudMessageController.h). It used to be forward-declared a
// SECOND time as `BrnGui::HudMessageController`, an unrelated empty type that the two
// consumers then reinterpret_cast across; the X360 asm settles it (the director's
// mpController is passed straight to BrnResource::HudMessageController::
// GetIndexFromMessageHash @0x8267D4C8 in FilterAndSendOffMessage @0x82511640), so the fork
// is gone and the real type is named here.
namespace BrnResource { struct HudMessageController; struct PopupController; }

namespace BrnGui
{
    // DecFIGS BrnGuiCache.h:82. ARTIST lays out the 16-byte position first.
    struct GuiPlayerInfo
    {
        Vector3                            mv3PlayerCarPosition;  // +0x00
        CgsID                              mSelectedCarId;  // +0x10
        CgsID                              mOriginalCarId;  // +0x18
        EActiveRaceCarIndex                mePlayerActiveRaceCarIndex;  // +0x20
        EGlobalRaceCarIndex                mePlayerGlobalRaceCarIndex;  // +0x24
        s32                                miPlayerMPH;  // +0x28
        s32                                miPlayerRPM;  // +0x2C
        s32                                miPlayerGear;  // +0x30
        f32                                mfRotation;  // +0x34
        BrnWorld::ECounty                  meCurrentCounty;  // +0x38
        BrnWorld::EDistrict                meCurrentDistrict;  // +0x3C
        GuiPlayerEngineEvent::EEngineState meCurrentEngineState;  // +0x40
        u8                                 muPlayerRacePosition;  // +0x44
        bool                               mbPlayerRacePositionchanged;  // +0x45
        bool                               mbShowNearestBodyShop;  // +0x46

        // DWARF BrnGuiCache.h:120, the stores on PS3 h:122..:135; ARTIST expands it in GuiCache::Construct.
        void Construct()
        {
            mePlayerActiveRaceCarIndex  = E_ACTIVE_RACE_CAR_INDEX_INVALID;
            mePlayerGlobalRaceCarIndex  = E_GLOBAL_RACE_CAR_INDEX_INVALID;
            muPlayerRacePosition        = 0;
            mbPlayerRacePositionchanged = false;
            miPlayerMPH                 = 0;
            miPlayerRPM                 = 0;
            miPlayerGear                = 0;
            mfRotation                  = 0.0f;
            mv3PlayerCarPosition.SetZero();
            meCurrentCounty             = BrnWorld::E_COUNTY_INVALID;
            meCurrentDistrict           = BrnWorld::E_DISTRICT_INVALID;
            meCurrentEngineState        = GuiPlayerEngineEvent::E_ENGINE_OFF;
            mSelectedCarId              = 0;
            mbShowNearestBodyShop       = false;
        }
    };

    // Pointer-only members of the GuiCache layout (forward-declared; the cache never
    // dereferences their full type in this TU -- it stores/returns the pointer).
    struct FreeburnChallengeManager;
    struct BurnoutSkillsManager;   // GetBurnoutSkillsManager return (pointer only)
    struct OptionsDataProfile;     // GetOptionsDataProfile return (pointer only; home BrnCrashNavOptions.h family)
    struct GuiCacheDebugComponent; // original state-loading status reader
    struct HudMessageAnalyzer;     // friend of GuiCache (reads the analyzer-carved snapshot members by name)
    struct HudMessageDirector;
    class  MapIconManager;         // [H3b] `class` is the canonical tag (BrnMapIconManager.h);
                                   // the old `struct` fwd MANGLED SetMapIconManager differently
                                   // in TUs that never saw the definition (link round 2's one miss)
    class  GuiTracker;             // GetGuiTracker return (pointer only; home GameSource/Gui/SatNav/BrnGuiTracker.h)
    struct OnlineGameRoomPlayerInfo; // friend of GuiCache (reads its wave-H-carved members by name)
    struct OnlineGameOptions;        // friend of GuiCache (reads its wave-I-carved members by name)
    struct CrashNavEnterOnlineBase;  // friend of GuiCache (reads its wave-I-carved members by name)
    struct OnlineCustomMatch;        // friend of GuiCache (reads its ranked/unranked bytes by name)
    class  EventInfoComponent;       // friend of GuiCache (reads the id-428 stunt block by name)
    struct ReplayClips;              // friends of GuiCache (the replay screens read and write
    struct ReplayClipsOnline;        //   the replay slot/option members by name)
    struct ReplayOptions;
    struct ReplayIntro;
    struct ReplayCredits;
    struct OnlineTeamSelection;      // friend of GuiCache (reads the lobby mirror rows by name)
    struct OnlineLoading;            // friend of GuiCache (reads the params mirror by name)
    struct OnlineGameOptionsSummary; // friend of GuiCache (reads the params mirror by name)
    // [p0 map-event wave, 2026-09-08] `PresetRace` IS `BrnProgression::Race` -- it is not an
    // un-homed record. The recovered declaration outline of every consumer spells the result
    // of GetPresetRace `const Race *` (CrashNavMapEvent::{SetTracker, SetEventData,
    // HandleControllerInput, Update}), and the console layout agrees field for field: the
    // stride is 120 == sizeof(BrnProgression::Race), SetEventData reads the 8-byte id at
    // +0x20 (BaseRace::mId), the u16 landmark array at +0x30 (Race::maLandmarkIndices), the
    // second u16 array at +0x50 (Race::mauAiSectionIndices) and the count byte at +0x70
    // (Race::muNumLandmarks). Kept as a POINTER-ONLY forward declaration here so this
    // boundary header does not have to pull in the progression tree; consumers include
    // SharedClasses/Progression/BrnRace.h.
    typedef BrnProgression::Race PresetRace;   // the committed spelling, kept for existing callers

    // One entry of the cache's replay-player-active table (maReplayPlayersActive @0x141E0,
    // 16 entries, stride 32). IncrementReplayPlayerActive @0x824EEEC0 appends/bumps entries;
    // ClearReplayPlayerActive @0x824EEE28 resets them; SortReplayPlayersActive @0x824F8C58
    // qsorts DESCENDING by muActiveCount; GetSortedReplayPlayerActive @0x824EEFA0 returns
    // &entry. Field offsets/types are console-attested by those store-for-store bodies:
    // the name is cleared/compared/constructed at +0x00, a 64-bit value slot is std'd at
    // +0x10, and the hit count is stw'd/lwz'd at +0x18.
    struct ReplayPlayerActive
    {
        CgsNetwork::PlayerName mName;         // +0x00 (16B; char macName[16])
        u64                    mValue;        // +0x10 (ARTIST 0x824EEF88 stores the full replay record)
        u32                    muActiveCount; // +0x18 (stw; qsort key)
        u8                     mPad_1C[4];    // +0x1C..+0x1F (pad to the attested stride 32)
    };
    CGS_STATIC_ASSERT((sizeof(ReplayPlayerActive) == 0x20), "ReplayPlayerActive stride 0x20 (32)");

    struct StateLoadingHelper
    {
        enum EResourceState
        {
            E_STATE_UNLOADED         = 0,
            E_STATE_LOAD_REQUESTED   = 1,
            E_STATE_LOADING          = 2,
            E_STATE_LOAD_CANCELLED   = 3,
            E_STATE_LOADED           = 4,
            E_STATE_UNLOAD_REQUESTED = 5,
            E_STATE_UNLOADING        = 6,
            E_STATE_UNLOAD_CANCELLED = 7,
        };

        struct ResourceInfo
        {
            EResourceState               meState;
            CgsGui::ResourceRequestTypes meType;
            const void*                  mpResource;

            void Construct();
        };

        struct ComponentsToWatch
        {
            static const u32 KU_MAX_COMPONENTS_TO_WATCH = 192;

            u32  muNumberOfComponentsToWatch;
            u32  mauComponentsToWatchIds[KU_MAX_COMPONENTS_TO_WATCH];
            bool mabComponentsLoaded[KU_MAX_COMPONENTS_TO_WATCH];
        };

        void Construct();

        // @0x8250DC30 -- flush the previous request queue into ModelIO, advance the
        // double buffer, and materialise every dirty resource-state transition as a
        // GuiEventLoadRequest (39).
        void Update(CgsGui::ModelIO::InputBuffer* lpInputBuffer);

        // @0x824FE3D0 / @0x824FE7E0 -- consume the resource module's completion
        // notifications and advance the matching cache slot.
        void OnLoadNotification(const CgsGui::GuiEventLoadNotification* lpEvent);
        void OnUnloadNotification(const CgsGui::GuiEventUnloadNotification* lpEvent);

        // EnsureResourceIsLoaded @ 0x824FDA28 -- step one watched resource's state
        // machine towards LOADED (UNLOADED -> LOAD_REQUESTED with a type-consistency
        // check; the CANCELLED/REQUESTED unload states step back towards their load
        // counterparts), appending the id to the dirty list on any change. Returns
        // whether the resource is now LOADED.
        bool EnsureResourceIsLoaded(const CgsGui::sResourceTuple& lResource);

        // EnsureResourcesAreLoaded @ 0x824FDD20 -- recount + re-latch the pending
        // unload count (asserting consistency); while any unload is pending nothing
        // loads (returns false), else step every tuple and return whether ALL are
        // loaded.
        bool EnsureResourcesAreLoaded(const CgsGui::sResourceTuple* lpResources, u32 luCount);

        bool EnsureResourceIsUnloaded(const CgsGui::sResourceTuple& lResource);
        bool EnsureResourcesAreUnloaded(const CgsGui::sResourceTuple* lpResources, u32 luCount);
        const void* GetLoadedResource(u32 luId) const;

        // UnloadResource @ 0x824FDF58 -- step one watched resource's state machine
        // towards UNLOADED (the mirror of EnsureResourceIsLoaded; the LOADED case
        // asserts the live resource + type consistency and bumps the pending-unload
        // count), appending the id to the dirty list on any change.
        void UnloadResource(const CgsGui::sResourceTuple& lResource);
        void UnloadResources(const CgsGui::sResourceTuple* lpResources, u32 luCount);

        // UnloadAllResources @ 0x824FE1F8 -- walk every watched slot and UnloadResource
        // each non-UNLOADED entry whose recorded type matches leType.
        void UnloadAllResources(CgsGui::ResourceRequestTypes leType);

        // AreAllAptComponentsInitialised @ 0x824EDC20 -- true once every expected apt
        // component registered on the flow layer has been marked initialised.
        bool AreAllAptComponentsInitialised(GuiFlow leFlow) const;

        // ClearComponentInitialised @ 0x824EE058 -- zero the flow layer's per-component
        // loaded flags and its expected count.
        void ClearComponentInitialised(GuiFlow leFlow);

        // AppendExpectedAptComponent @ 0x824F85D8 -- register one component name hash as
        // "expected" on the flow layer (bounds + duplicate asserted, non-gating), with a
        // cleared loaded flag. ADDITIVE GROW (BrnPauseScreen TU): the helper level of the
        // GuiCache::AppendExpectedAptComponent faces declared below.
        void AppendExpectedAptComponent(GuiFlow leFlow, u32 luComponentNameHash);

        // SetExpectedAptComponentList @ 0x824ED748 (DWARF BrnGuiCache.cpp:723; locals lpComponentsToWatch :726,
        // luIndex :735) -- install the caller's hash array as the flow layer's expected components. The layer must
        // be empty (the second assert tells the caller to use AppendExpectedAptComponentList otherwise); the count is
        // stored and the ids copied, and the loaded flags are not touched. GuiCache's face is an `addi r3,r3,8` tail
        // call (0x824EE530).
        void SetExpectedAptComponentList(GuiFlow leFlow, const u32* lauExpectedComponentIds,
                                         u32 luNumExpectedComponents);

        // AppendExpectedAptComponentList @ 0x824ED920 -- ADD the caller's hash array to
        // whatever the flow layer is already waiting on (as opposed to
        // SetExpectedAptComponentList @0x824ED748, which REPLACES). Three console asserts,
        // all non-gating: the flow bound ("Invalid GuiFlow of " << flow,
        // BrnGuiCache.cpp:755), the caller's own count against the 192 capacity
        // (BrnGuiCache.cpp:760) and the post-append total against the same capacity
        // (BrnGuiCache.cpp:762). The append writes the ids only -- it does NOT touch the
        // per-component loaded flags, which is why a screen calls ClearComponentInitialised
        // first. ADDITIVE GROW (wave J: CrashNavMap::AppendExpectedAptComponents, which
        // pushes its 50 "SatNavIcon<n>" hashes through the GuiCache face below).
        void AppendExpectedAptComponentList(GuiFlow leFlow, const u32* lpauComponentNameHashes,
                                            u32 luCount);

        // The CONTROLLED-component registration count. GuiCache::
        // ClearExpectedControlledAptComponentList @0x824EE798 is a single `stw 0` at
        // cache+0x404C, which is this member (the helper is embedded at cache+0x8 and its
        // tail runs muControlledComponentCount @+0x4044 / muPendingUnloadCount @+0x4048).
        // The console reached it as a raw far store because the helper is a plain aggregate;
        // on the host it goes through this named face, per the by-name access rule.
        // ADDITIVE GROW (wave J: CrashNavMap::CheckForLoadComplete).
        void ClearControlledComponentList() { muControlledComponentCount = 0; }

        // Queue a controller to be attached when the apt component with this name hash
        // reports ONLOAD (MarkAptComponentInitialised below). The three asserts do not
        // gate the append.
        void AppendExpectedControlledObject(u32 luHashedComponentName,
                                            CgsGui::ObjectController* lpObjectController);

        // IsWaitingAptComponent @ 0x824EDB08 -- linear-scan the flow layer's expected
        // component ids for the hash. ADDITIVE GROW (BrnPauseScreen TU).
        bool IsWaitingAptComponent(GuiFlow leFlow, u32 luComponentNameHash) const;

        // MarkAptComponentInitialised @ 0x824EDEC8 -- an Apt ONLOAD trigger marks
        // every matching expected component across the three GUI flows and attaches
        // a waiting controlled component, if present.
        void MarkAptComponentInitialised(const CgsGui::GuiEventAptTriggerPayload* lpEvent);

        void IncrementUnloadPending();
        void DecrementUnloadPending();

        // Stream one watched resource's "state - type - name" line (the cache status dump).
        // DWARF BrnGuiCache.h:236 takes the stream BY VALUE (the caller passes a copy of its four words).
        void AppendResourceInfo(u32 luIndex, CgsDev::StrStream lStream);

        // DWARF BrnGuiCache.h:239 / BrnGuiCache.cpp:1189. ARTIST keeps no out-of-line copy: the unity inlines it
        // into GuiCacheDebugComponent::ShowAptComponentGuiCacheStatus (0x824F8148).
        void GetAptComponentInfo(u32 luIndex, GuiFlow leGuiFlow, bool* lbIsUsed, bool* lbIsLoaded, u32* luHash);

    private:
        // Original debug status helper snapshots and reads these actual rows.
        friend struct GuiCacheDebugComponent;

        // X360 ARTIST value: 237 (the 0xED bound + 237-entry walk in EnsureResourceIsLoaded
        // @0x824FDA28 / EnsureResourcesAreLoaded @0x824FDD20 / IncrementUnloadPending
        // @0x824EC008, and the Array<int,237> dirty-list helpers). The PS3-FIGS DWARF says
        // 228 -- version drift; the X360 ledger attestation wins per the DecFIGS rule.
        static const u32 KU_MAX_RESOURCES_TO_WATCH = 237;
        static const s32 KI_NUM_LOAD_REQUEST_QUEUES = 2;

        ResourceInfo               maResources[KU_MAX_RESOURCES_TO_WATCH];
        CgsContainers::Array<u32, KU_MAX_RESOURCES_TO_WATCH> maRequestDirtyList;
        CgsGui::GuiEventQueueSmall mLoadRequestQueues[KI_NUM_LOAD_REQUEST_QUEUES];
        s32                        miCurrentLoadRequestQueue;
        ComponentsToWatch          maComponentsToWatch[3];
        CgsGui::ObjectController*   mpaControlledComponents[192];
        u32                        muControlledComponentNameHash[192];
        u32                        muControlledComponentCount;
        u32                        muPendingUnloadCount;
    };

    class GuiCache
    {
    public:
        // DWARF BrnGuiCache.h:477. Why the friends panel is waiting on the network (meFriendListWaitReason
        // below): the invite / revoke / decline in flight, or the instant-freeburn request.
        enum EFriendsListWaitReason
        {
            E_FRIENDS_LIST_WAIT_REASON_NONE = 0,
            E_FRIENDS_LIST_WAIT_REASON_INVITE_IN_PROGRESS = 1,
            E_FRIENDS_LIST_WAIT_REASON_REVOKE_IN_PROGRESS = 2,
            E_FRIENDS_LIST_WAIT_REASON_DECLINE_IN_PROGRESS = 3,
            E_FRIENDS_LIST_WAIT_INSTANT_FREEBURN = 4
        };

        // @ 0x82505860 -- the cache Construct.
        //
        // ⭐⭐ SIGNATURE RESTORED 2026-09-07 (sat-nav tracker bind). This used to take NO
        // arguments, with the note "the X360 tracker/system-user-profile stores land with
        // their owners". They never did: nothing in the tree wrote mpGuiTracker, so every
        // sat-nav publish in BrnGuiCache_wJ_01.cpp took the guarded "absent" branch and the
        // route line stayed empty. The console's prologue settles the shape --
        //     mr r31, r3 / mr r25, r4 / mr r24, r5    @0x82505878..0x82505884
        //     cmplwi r25, 0 -> FireAssert("Invalid tracker pointer",
        //                                 "...GameSource\Gui/BrnGuiCache.cpp", 0x4CA)
        //     cmplwi r24, 0 -> FireAssert("lpSystemUserProfile", same file, 0x4CB)
        //     stw r25, 0x4054(r31)   @0x82505934   -> mpGuiTracker
        //     stw r24, 0x4058(r31)   @0x8250593C   -> mpSystemUserProfile
        // -- so Construct takes exactly two arguments, in that order. The one caller is
        // BrnGui::GuiModule::Construct @0x82518028 (`mr r4, r29` = the module's own
        // GuiTracker @gm+1131872, `mr r5, r26` = its CgsGui::SystemUserProfile @gm+949152).
        void Construct(GuiTracker* lpGuiTracker,
                       CgsGui::SystemUserProfile* lpSystemUserProfile);

        // @0x8250DD80 -- resource-helper update. The unrelated per-car scratch reset
        // in the tail is outside this cache slice.
        void Update(CgsGui::ModelIO::InputBuffer* lpInputBuffer);

        bool EnsureResourceIsLoaded(const CgsGui::sResourceTuple& lResource);
        bool EnsureResourcesAreLoaded(const CgsGui::sResourceTuple* lpResources, u32 luCount);
        bool EnsureResourceIsUnloaded(const CgsGui::sResourceTuple& lResource);
        bool EnsureResourcesAreUnloaded(const CgsGui::sResourceTuple* lpResources, u32 luCount);
        void* GetLoadedResource(u32 luId) const;     // DWARF h:858 `void *` (StateLoadingHelper's, h:176, is `const void *`)
        // DWARF BrnGuiCache.h:638 (`void UnloadResource(const sResourceTuple &)`) -- the
        // single-tuple form of UnloadResources below. PreRaceFlyByState::OnLeave calls it
        // once for the resolved large-event-icon tuple and once for the per-gamemode screen
        // tuple. Body links from the GuiCache TU.
        void UnloadResource(const CgsGui::sResourceTuple& lResource);
        void UnloadResources(const CgsGui::sResourceTuple* lpResources, u32 luCount);

        f32 GetTimeStep() const { return mTimeInfo.GetTimeStep(); }   // DWARF h:821; header-inline (no ARTIST copy)
        f32 GetTime() const { return mTimeInfo.GetTime(); }           // DWARF h:825; header-inline (ARTIST keeps the copy at 0x8240F0B0 and inlines it elsewhere)
        bool IsLoadingScreenVisible() const { return mbIsLoadingScreenVisible; }
        // BrnGuiCache.h -- the GUI's shared random generator (+0x13B60), header inline.
        CgsNumeric::Random* GetRandomNumberGenerator() { return &mRandom; }

        // DWARF: BrnGuiCache.h:206 -- register a single apt component (by its name hash) as
        // "expected" on the given GUI flow layer, so the cache waits for it to finish
        // initialising before reporting the flow ready. Called by the per-component
        // AppendExpectedAptComponent(s) helpers (TableRow / TableCell / DriveThruMapPanel /
        // CrashNavPanel ...). X360-attested @0x824F87B8. Body links from the GuiCache TU.
        void AppendExpectedAptComponent(GuiFlow leFlow, u32 luComponentNameHash);

        // The name-taking entry @0x824F87C0 (the X360 reaches it as an internal entry of the
        // same function): hash the component name string and register it as above. TableRow /
        // TableCell pass the component's name pointer here; DriveThruMapPanel passes the
        // pre-hashed value to the u32 overload above. Body links from the GuiCache TU.
        void AppendExpectedAptComponent(GuiFlow leFlow, const char* lpacComponentName);

        // ADDITIVE GROW (BrnImageGallery.h TU): replace the flow layer's expected-component
        // list wholesale with the caller's hash array (ImageGalleryState::
        // SetExpectedAptComponentList @0x82484720 passes flow 0, its 7-slot hash list and
        // the live count). Body links from the GuiCache TU.
        void SetExpectedAptComponentList(GuiFlow leFlow, const u32* lpauComponentNameHashes,
                                         u32 luCount);

        // DWARF BrnGuiCache.h:691 -- the APPEND sibling of SetExpectedAptComponentList
        // above: add the caller's hash array to whatever the flow layer is already waiting
        // on, rather than replacing it. CrashNavMap::AppendExpectedAptComponents passes
        // E_GUIFLOW_SCREEN and the 50 "SatNavIcon<n>" hashes Construct precomputed.
        // The DWARF spells the array `uint32_t *`; declared const here to match the Set
        // sibling (read-only in both, and every caller passes a non-const array).
        // Body links from the GuiCache TU.
        void AppendExpectedAptComponentList(GuiFlow leFlow, const u32* lpauComponentNameHashes,
                                            u32 luCount);

        // ADDITIVE GROW (BrnImageGallery.h TU): has every expected component on the flow
        // layer finished initialising (the per-frame init-wait poll -- ImageGalleryState::
        // UpdateWFInit @0x824846B8 gates on it). X360 @0x824EE7A8 (`addi r3,r3,8` +
        // tail-branch into the embedded watcher). Bodied in the GuiCache TU.
        bool AreAllAptComponentsInitialised(GuiFlow leFlow) const;

        // Drop the flow layer's expected-component bookkeeping (the loaded flags + the
        // expected count; the id list itself is left to be overwritten by the next Set/
        // Append). X360 @0x824EE528 (`addi r3,r3,8` + tail-branch into the watcher's
        // ClearComponentInitialised); the online car-select-end state also calls it
        // (@0x824968A8 / @0x82484A3C). Bodied in the GuiCache TU.
        void ClearExpectedAptComponentList(GuiFlow leFlow);

        // DWARF BrnGuiCache.h:720 -- drop the whole CONTROLLED-component registration list
        // (the mpaControlledComponents / muControlledComponentNameHash pair the embedded
        // watcher carries), as opposed to the per-flow EXPECTED list cleared above. Screens
        // call it once, next to ClearExpectedAptComponentList, when they start a fresh apt
        // movie (CrashNavMap::CheckForLoadComplete). Takes no argument -- it is not
        // per-flow. Body links from the GuiCache TU.
        void ClearExpectedControlledAptComponentList();

        // Register a controlled apt component: by name hash, or by name (hashed here). Both
        // go straight to the embedded helper; neither overload calls the other.
        void AppendExpectedControlledAptComponent(u32 luNameHash,
                                                  CgsGui::ObjectController* lpObjectController);
        void AppendExpectedControlledAptComponent(const char* lpComponentName,
                                                  CgsGui::ObjectController* lpObjectController);

        // RecEvent @ 0x8250DDF0 -- resource completion (14/16) and Apt ONLOAD (21)
        // branches used by the module bridges. DWARF cpp:1460 takes the event size too
        // (every ARTIST caller loads r6: 12 / 32 / 192 / the queue's size).
        void RecEvent(const CgsModule::Event* lpEvent, s32 liEventId, s32 liEventSize);

        // DecFIGS BrnGuiCache.h:1487/1491; ARTIST owns the enum words and
        // primary Prepare825193D8 reads this language for its font table.
        const CgsLanguage::ESku GetSku() const { return mSku; }
        // DecFIGS BrnGuiCache.h:1499/1503; ARTIST BootLegal reads these bytes directly.
        bool GetPlayerSignInReported() const { return mbPlayerSignInReported; }
        bool GetPlayerSignOutReported() const { return mbPlayerSignOutReported; }
        const CgsLanguage::ELanguage GetLanguage() const { return mLanguage; }

        // Request the unload of every watched resource of the given type. X360
        // @0x824FEBB0 (`addi r3,r3,8` + tail-branch into the watcher). Bodied in the
        // GuiCache TU.
        void UnloadAllResources(CgsGui::ResourceRequestTypes leType);

        // ADDITIVE GROW (BrnCarSelectOnlineEnd TU): the online-host-game state word the GUI reads
        // to tell whether the local client is the online HOST (== 1). CarSelectOnlineEnd::UpdateWFInit
        // gates the host-choosing clip on it, and HandleLobbyPlayerList gates the host-side
        // car-selection path on it (X360 lwzx r,this,0xA9C8, compared == 1). Exposed by name as the
        // raw state word carved into the layout below. FLAG: consumer-named (no standalone DWARF
        // symbol for this member). Body links from the GuiCache TU.
        s32 GetOnlineHostGameState() const { return mGameOptions.meVehicleChoice; }   // X360 far member @0xA9C8

        // ADDITIVE GROW (BrnOnlinePreEventMessages TU): the cache holds the active game-mode
        // type the GUI reads to pick mode-specific apt key-frames (the X360 reads it as a far
        // member; e.g. the online pre-event messages select the "anim1_StuntRun" key-frame for
        // the online fugitive / free-burn / showtime-end modes). Returned as the raw
        // BrnGameState::GameStateModuleIO::EGameModeType value (s32) so this boundary header
        // does not need to pull in the heavy game-state enum header. Body links from the
        // GuiCache TU.
        // (GetCurrentGameModeType retired: callers use the DWARF GetGameMode() below.)

        // ADDITIVE GROW (BrnOnlinePreEvent TU): resolve the fly-by line-up entry at the given
        // index to its pre-event info record. The online pre-event state indexes it with its
        // running fly-by counter (miCurrentFlyByIndex) and hands the result to
        // OnlinePreEventMessages::Show (X360 UpdatePermanent case 160 @0x824A13E4). Returned by
        // pointer (opaque boundary record). Declaration-only per the far-member convention; body
        // links from the GuiCache TU. FLAG: consumer-named (index/record shape from the caller).
        const PreEventInfo* GetPreEventInfo(s32 liIndex) const;

        // ADDITIVE GROW (BrnGuiFreeburnChallengeManager TU): the cache owns the freeburn
        // challenge list the GUI tracker resolves challenge ids against. The X360
        // FreeburnChallengeManager StartChallenge/TriggerChallenge (@0x82509D60 / @0x8250A160)
        // load mpGuiCache, call this, then drive ChallengeList::GetChallengeIndex /
        // GetChallengeData on the returned list. Returned by pointer (those two callees are
        // const accessors), so a forward declaration of BrnResource::ChallengeList suffices
        // here. Body links from the GuiCache TU.
        const BrnResource::ChallengeList* GetFreeburnChallengeList() const;

        // DWARF h:1319/1326, header-inline: ARTIST holds no standalone copy (the friends list inlines
        // the dword access at +0xB868 through the far-member offset register).
        EFriendsListWaitReason GetFriendsListWaitReason() const { return meFriendListWaitReason; }
        void SetFriendsListWaitReason(EFriendsListWaitReason leFriendListWaitReason)
        {
            meFriendListWaitReason = leFriendListWaitReason;
        }

        // DWARF BrnGuiCache.h:918 GetOnlinePlayerCount (header-inline over int32_t miOnlinePlayerCount, h:1834).
        // ARTIST reads the member at +0xAC74 through it in FriendsListComponent::SetGuiCachePointer / Update /
        // UpdateAptVariables, SetSkillsData and the online game-room screens.
        s32 GetOnlinePlayerCount() const { return miOnlinePlayerCount; }

        // ADDITIVE GROW (BrnGui::MapIconManager TU): the map-icon manager walks the cache's
        // drive-through / junkyard sat-nav icon list when building the on-map selection set
        // (X360 GetDriveThroughOrJunkyardAtIndex @0x824FAC10 reads the count member, then
        // indexes each SatNavIconInfo entry). DWARF (BrnGuiCache.h:1530/1533) gives the
        // accessor shapes: an indexed const SatNavIconInfo* and the entry count. The X360
        // inlines both at the call site; exposing them by name keeps the manager TU off raw
        // offsets. GetDriveThrough's body is header-inline below the class (assert h:5164).
        const GuiEventUpdateSatNav::SatNavIconInfo* GetDriveThrough(s32 liIndex) const;
        s32 GetNumberOfDriveThroughs() const { return miNumDriveThroughs; }   // DWARF h:1485

        // ADDITIVE GROW (BrnGui::MapIconManager TU): UpdateSatNavIcons' network-rivals pass
        // (X360 AddTeamToNetworkRivals @0x824F4FF8) looks up the player's online team for the
        // active-race-car index (X360 indexes maeCurrentPlayerTeam[index], the far member at
        // GuiCache+0xB808). DWARF (BrnGuiCache.h:954) gives the accessor. Returned as the raw
        // GsmIO::EPlayerTeam value (s32) so this GUI boundary header does not pull the heavy
        // GameState IO enum header (same convention as GetCurrentGameModeType). Body links
        // from the GuiCache TU.
        s32 GetCurrentOnlinePlayerTeam(EActiveRaceCarIndex leActiveRaceCarIndex) const;

        // ADDITIVE GROW (BrnSatNavRenderer TU). The sat-nav icon renderer reaches the world /
        // event data through the cache when it builds and refreshes its on-map icon set. DWARF
        // (BrnGuiCache.h) gives every signature; the X360 inlines several at the call site, so
        // exposing them by name keeps the renderer off raw offsets. Bodies link from the GuiCache TU.

        // DWARF h: -- the GUI world-data front-end (event records + landmark counts).
        WorldDataController* GetWorldDataController() const;

        // X360-INLINED at BrnGuiCache.h:2310 (GuiModule::Construct's `*(gm + 1021860) =
        // gm + 307836`, preceded by the "lpController" assert): bind the module's own
        // WorldDataController into the cache. The GUI reaches every world/progression/vehicle
        // resource through it.
        void SetWorldDataController(WorldDataController* lpController);

        // DecFIGS h:829. ARTIST 0x82469500 and 0x8250A944 use the contained record.
        const GuiPlayerInfo* GetPlayerInfo() const { return &mGuiPlayerInfo; }

        // DecFIGS h:1149; ARTIST8250CA44 reads this actual contained owner.
        const GuiPFXHookEnumeration* GetPFXHookEnumeration() const
        {
            return &mPFXHookEnumeration;
        }

        // DWARF h:1386/1389 -- the player's profile-event list (offline events). GetProfileEvent
        // indexes it; GetNumProfileEvents is the live count.
        u32                              GetNumProfileEvents() const;
        const BrnProgression::ProfileEvent* GetProfileEvent(u32 luIndex) const;

        // DWARF h:1392/1398 -- the preset (online) event list mEvents (h:461). GetPresetEvent is
        // header-inline below (ARTIST COMDAT 0x8241E520, asserts h:4639/4640); GetNumPresetEvents
        // is the live count (0x8241E778, the inlined Array::GetLength).
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event*
                             GetPresetEvent(int32_t liIndex) const;
        int32_t              GetNumPresetEvents() const;
        // The preset event whose event id is liEventID (asserts when there is none).
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event*
            GetPresetEventFromEventID(s32 liEventID) const;

        // The PRODUCER of that list, and of the online finish-point bitmask. Adopts a whole
        // SpecificGameModeEventInterface by value (the payload is copied over
        // mEvents.mEvents verbatim), then rebuilds
        // maOnlineFinishPointsMask: bit i is set for preset event i when event i's LAST
        // landmark (its finish point) is not already the last landmark of some EARLIER
        // event, so each distinct finish point is counted once. Reached from the RecEvent
        // switch (arm 194 -- BrnGui::GuiEventSpecificPresetRaces, which the game-state to
        // GUI bridge queues as a verbatim 7704-byte copy of the output buffer's own
        // interface once SendSpecificPreSetRacesModesAction has marked it valid, so the
        // payload IS a SpecificGameModeEventInterface and is spelled as one here).
        // Asserts the payload pointer (BrnGuiCache.cpp:4095) and the bit
        // index against the mask's 256 bits (CgsBitArray.h:222). Body:
        // GameSource/Gui/BrnGuiCache_wB_13.cpp.
        void HandleSpecificPreSetRacesEvent(
            const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface* lpEvent);

        // DWARF BrnGuiCache.h:548..:564 -- the event-start lookups over mCachedEventStarts (the
        // cache's copy of the game state's SetUpAllEventStartsInterface, RecEvent case 203).
        // GetNumEventStarts is ARTIST 0x8241E4C8; the four GetEventStartInfoFrom* are 0x824F8830
        // (index), 0x824F8838 (light trigger id), 0x824F8988 (junction id) and 0x824F8AF0 (event
        // id), each calling SetUpAllEventStartsInterface::GetEventStart 0x824F7688 per element.
        // Bodies: BrnGuiCache.cpp.
        u32 GetNumEventStarts() const;
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
            GetEventStartInfoFromIndex(u32 luIndex) const;
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
            GetEventStartInfoFromLightTriggerID(BrnTraffic::LightTriggerId lLightTriggerID) const;
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
            GetEventStartInfoFromJunctionID(u32 luJunctionID) const;
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart*
            GetEventStartInfoFromEventID(s32 liEventID) const;

        void GetLandmarkInfoAtPositionInList(s32 liIndex,
            GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const; // ARTIST 0x825063C8

        // DWARF h:1456-ish -- fill lpOutIconInfo with the online-landmark icon record at the given
        // position-in-list slot (used for meIconDisplayType == ONLINE_CHECKPOINTS). The element
        // is the GuiEventUpdateSatNav::SatNavIconInfo (committed type). Return type is `void`
        // -- the record is the out parameter and both callers discard the return.
        // Body: GameSource/Gui/BrnGuiCache_wH3b.cpp.
        void GetOnlineLandmarkInfoAtPositionInList(
                 s32 liIndex,
                 GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const;

        // The ONLINE_FINISH_POINTS twin of the landmark accessor above -- fill lpOutIconInfo
        // with the finish-point icon record at the given slot. Its only caller is
        // CrashNavIconRenderer::GetIconInformation's ONLINE_FINISH_POINTS arm, which then
        // reads the record's leading position lane and its sign-extended @+0x20 half-word.
        // The body walks maOnlineFinishPointsMask @+0x7770 to its liIndex-th set bit, takes
        // that bit as an index into the adopted preset-event list (mEvents @+0x8040),
        // reads the event's LAST landmark and fills the record from that landmark.
        // Return type is `void`: the record is the out parameter, and neither the caller nor
        // the recovered image returns the out pointer (the twin GetLandmarkInfoAtPositionInList
        // above is the same shape). Body: GameSource/Gui/BrnGuiCache_wJ_01.cpp.
        void GetOnlineFinishPoint(s32 liIndex,
                                  GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const;

        // ADDITIVE GROW (BrnCompassComponent TU): fill lpOutIconInfo with the sat-nav icon
        // record (world position + type) for the given landmark index, and return the out
        // pointer. CompassComponent::ShowLandmarkOnCompass @0x82428C68 hands mpGuiCache, the
        // landmark index and a stack SatNavIconInfo, then VMX-copies the record's leading
        // mv3Position lane onto the compass. X360-attested @0x8240F0xx (inlined at the call
        // site; the cache forwards to the WorldDataController). Body links from the GuiCache TU.
        void GetLandmarkInfoFromIndex(BrnGameState::LandmarkIndex lLandmarkIndex,
                                      GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const;   // DWARF h:795: void

        // ADDITIVE GROW (wave J: CrashNavMap::CalculateEventZoomFactor and
        // PreRaceFlyByState::CalculateZoomFactor, which both walk an event's checkpoints and
        // resolve each checkpoint's landmark CgsID to its on-map icon record). The id sibling
        // of GetLandmarkInfoFromIndex above: it asserts mpWorldDataController, forwards to
        // WorldDataController::GetLandmarkInfoFromID, asserts the returned landmark, then
        // fills the caller's SatNavIconInfo (position lane, the two float fields at +0x18/
        // +0x1C, the id at +0x10, the district/county bytes, type 4 and the -1 slot at +0x26).
        // X360 out-of-line @0x825067E0; the id rides in ONE GPR (r4) with the out pointer in
        // r5 -- the Xenon ABI passes a 64-bit CgsID whole -- and r3 at return is the
        // DistrictToCounty leftover, NOT a result. Return type is `void` per DWARF
        // (dwarfdump BrnGuiCache.h:798) and neither wave-J caller uses a return value.
        // DECLARATION-ONLY per the far-member convention; body links from the GuiCache TU.
        void GetLandmarkInfoFromID(CgsID lLandmarkID,
                                   GuiEventUpdateSatNav::SatNavIconInfo* lpOutIconInfo) const;

        // ====================================================================
        //  Scalar / pointer snapshot accessors recovered in the GuiCache TU.
        //  Each reads ONE named member at an asm-proven offset, guarded by the
        //  game's debug assert (a no-op CGS_ASSERT in this build). Bodies in
        //  BrnGuiCache.cpp. (Array-indexed accessors -- race-car / online-player
        //  tables, preset/profile-event indexers, replay tables, scoring traffic --
        //  remain declaration-only: their element strides/types and per-element
        //  callees are out-of-scope boundary records not yet recovered.)
        // ====================================================================
        // GuiCache() is implicit: ARTIST emits it (0x827E05B8) among the compiler-made members.

        f32 GetCurrentTimeInEvent() const;          // X360 @0x8240F2C8 (mfEventTime,  >= 0)
        f32 GetTargetTimeInEvent() const;           // X360 @0x8240F330 (mfTargetTime, >= 0)
        s8 GetOpponentsInEvent() const;             // X360 @0x8240F450; DWARF int8_t (callers extsb r3, e.g. 0x82421734)
        s32 GetEventDestinationDistrict() const;    // X360 @0x82472DB0 (mEventDestinationDistrict)
        s32 GetCheckpointReached() const;           // X360 @0x824EC468 (miCheckpointReached, >= 0)
        s32 GetCurrentTakedownsInEvent() const;     // X360 @0x8240F4B0 (miTakedownsCurrent, ROAD_RAGE)
        s32 GetTargetTakedownsInEvent() const;      // X360 @0x8240F550 (miTakedownTarget,   ROAD_RAGE)
        s32 GetCurrentScoreInEvent() const;         // X360 @0x8240F5F0 (miScoreCurrent)
        s32 GetTargetScoreInEvent() const;          // X360 @0x8240F650 (miScoreTarget)
        s32 GetCurrentComboInEvent() const;         // X360 @0x8240F6B0 (miScoreCombo)
        s32 GetMultiplierInEvent() const;           // X360 @0x8240F710 (miComboMultiplier)
        // ---- the SHOWTIME readout triple (showtime score wave 2026-08-29) ----------------
        // DWARF accessor rows BrnGuiCache.h:1197 / :1194 / :1200. The X360 free build INLINED
        // all three -- EventInfoComponent::UpdateCrash @0x82412E98 reads the two it needs as
        // raw `lwzx`/`lfsx` off the cache base, and there is no out-of-line symbol for any of
        // them -- so they are defined inline here rather than given a bogus X360 address.
        // ⚠️ Unlike the accessors above, these carry NO assert: the console's inlined reads have
        // none, and -1 (the Construct seed) is a legal value for all three.
        s32 GetShowTimeCarsCrashed() const       { return miShowTimeCarsCrashed; }       // DWARF :1197
        s32 GetShowTimeComboMultiplier() const   { return miShowTimeComboMultiplier; }   // DWARF :1194
        f32 GetShowTimeDistanceTravelled() const { return mfShowTimeDistanceTravelled; } // DWARF :1200
        CgsID GetPursuitCarID() const;              // X360 @0x8240F7F0 (mPursuedCarID,  PURSUIT)
        CgsID GetShutdownCarID() const;             // X360 @0x824B3060 (mShutdownCarID)
        s32 GetTrophyCarUnlockType() const;         // X360 @0x824B30C0 (meTrophyCarUnlockType, != NONE)
        CgsID GetTrophyCarID() const
        {
            // The inlined assert bakes the header's line 3371 (OfflineTrophyCarUnlock::SetupComponents 0x824B9BAC, li r5,0xD2B).
            CGS_ASSERT_AT(mTrophyCarID != static_cast<CgsID>(0), "kCGSID_NULL != mTrophyCarID",
                          CGS_ARTIST_BRNGUICACHE_H_FILE, 3371);
            return mTrophyCarID;
        }
        GuiEventSetRoadRuleScoreMode::ERoadPanelModes GetActiveRoadRuleScoringMode() const;   // DWARF h:1261; inline below (h:4210)

        const FreeburnChallengeManager* GetFreeburnChallengeManager() const; // X360 @0x8240F168

        // ⭐ [stuntrace] X360-INLINED at BrnGuiCache.h:2374 -- THE ONLY WRITER of
        // mpChallengeManager in the whole image. BrnGui::GuiModule::Construct @0x82518028
        // constructs the module's own FreeburnChallengeManager and stores it here:
        //     BrnGui::FreeburnChallengeManager::Construct(gm + 309584, gm + 1005376);
        //     if (gm == -309584) { ... FireAssert("lpChallengeManager",
        //                                "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 2374); }
        //     *(gm + 1021868) = gm + 309584;    // 1021868 - 1005376 == 16492 == +0x406C
        // -- the same shape as the SetSkillsManager pair four lines above it
        // (BrnGuiCache.h:2341) and the SetWorldDataController/SetHudMessageController/
        // SetHudMessageDirector trio. Until it landed, GetFreeburnChallengeManager's
        // "mpChallengeManager" assert (BrnGuiCache.h:2390) fired on every in-event HUD frame
        // that reached the freeburn-challenge arms of RaceMainHudState.
        void SetChallengeManager(FreeburnChallengeManager* lpChallengeManager);

        // The writer of mpSkillsManager (GuiModule::Construct binds its own skills manager),
        // with the console's "lpSkillsManager" assert.
        void SetSkillsManager(const BurnoutSkillsManager* lpSkillsManager)
        {
            CGS_ASSERT_AT(lpSkillsManager, "lpSkillsManager", CGS_ARTIST_BRNGUICACHE_H_FILE, 2341);
            mpSkillsManager = lpSkillsManager;
        }

        // ADDITIVE GROW (OnlineGameRoomPlayerInfo keystone, wave H): the sat-nav GUI
        // tracker pointer @X360 +0x4054. The screen's HandleGuiCacheEvent asserts
        // "mpGuiCache->GetGuiTracker()" then ClearTracker()s it (@0x824A3F60 region);
        // BrnInGame.cpp's tracker boundary records the same +0x4054 identification.
        GuiTracker* GetGuiTracker() const                        { return mpGuiTracker; }

        // The sat-nav zoom level (miSatNavZoomLevel @0x803C; every X360 reader inlines
        // the raw word load -- e.g. SatNavComponent::Update `lwzx cache+0x803C`).
        // ADDITIVE GROW (H3a), same pattern as GetGuiTracker above.
        s32 GetSatNavZoomLevel() const                           { return miSatNavZoomLevel; }

        // ADDITIVE GROW (H3b), DWARF BrnGuiCache.h:1521/:1524 -- the sat-nav event
        // filter pair (X360-inlined at the FBurn UpdateSetupState read site).
        s32  GetSatNavEventFilter() const                        { return meSatNavEventFilter; }
        bool GetSatNavEventFilterEnabled() const                 { return mbSatNavEventFilterEnabled; }

        // ADDITIVE GROW (PlayerPositionSingle::RenderValue @0x82421F78, which inlines all
        // three): the game-mode word, the active road rule, and the skills-manager pointer
        // (DWARF accessors h:981 GetGameMode / h:1290 GetActiveRoadRule / h:1362
        // GetBurnoutSkillsManager; no standalone X360 symbols).
        BrnGameState::GameStateModuleIO::EGameModeType GetGameMode() const { return meGameModeType; } // DWARF h:833
        // DWARF h:837. Header-inline, no standalone X360 symbol: CrashNavMap::ResetIconManager 0x824B6CB8 inlines it as
        // `cmpwi mode,-1` / `cmpwi mode,15` into one clrlwi-normalised bool (NONE or the online freeburn lobby).
        bool IsInFreeburn() const
        {
            return meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_NONE
                || meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY;
        }

        // ADDITIVE GROW (CompassComponent::Update, which inlines the raw load of
        // mfPlayerOrientation at +0x4B14 and turns it into the compass heading): the
        // player's world heading in RADIANS. Same header-inline precedent as
        // GetGuiTracker / GetGameMode above; no standalone console symbol.
        f32 GetPlayerOrientation() const                         { return mGuiPlayerInfo.mfRotation; }

        // ADDITIVE (results-screen wave 2026-08-29). The offline event-result record at
        // +0x9E68. InstantResultsState::HandleIncomingEvents @0x824DBAD8 case 64 takes a
        // wholesale 192-byte copy of it; expressing that as a struct read keeps the copy off
        // a raw offset cast. No X360 symbol of its own -- the X360 inlines the memcpy at the
        // consumer, which is exactly why the accessor is marked additive here.
        const GuiEventOfflinePostEvent::OfflinePostEventData& GetOfflinePostEventData() const
        {
            return mOfflinePostEventData;
        }

        // ADDITIVE (results-screen wave 2026-08-29). The +0x4B77 byte both
        // InstantResultsState::SelectSubstates and ::WillShowCredits gate on. FLAG:
        // consumer-named -- see the member's own note.
        bool IsPostEventPresentationSuppressed() const   { return mbSuppressPostEventPresentation; }

        // ADDITIVE GROW (RoadRuleComponent::ShouldUseInEventColouring @0x82410568,
        // which inlines the byte load mpGuiCache+0x4B4A): the "use in-event sign
        // colouring" gate byte.
        bool GetInEventColouringGate() const                     { return mbInEventColouringGate; }

        // ADDITIVE GROW (BrnOnlinePlay TU). The online-play main-menu state's multiplayer /
        // invite / online-start surface. IsMultiplayerAllowed is a real out-of-line X360 method
        // (BrnGuiCache.cpp; CheckPrivileges @0x82485980 calls it) -- declaration-only here, body
        // links from the GuiCache TU. The invite/start flag accessors read/write the +0x4B4C..
        // +0x4B53 cluster carved into the layout below. FLAG: consumer-named.
        bool IsMultiplayerAllowed() const;                                       // X360 far member (decl-only)
        // The gameplay-HUD ready trio (+0x4B54/+0x4B56/+0x4B58 -- see the members' carve note).
        // The console inlines both sides (no standalone symbols); header inlines per the
        // cluster's precedent. GetGameplayHudReady is the exact three-byte AND the
        // BoostBarRenderer::Update / FriendsListComponent gates read.
        bool GetGameplayHudReady() const
        {
            return mbGameplayUpdateActive && mbGameplayHudReadyB && mbGameplayHudReadyC;
        }
        // The +0x407C gameplay-HUD gate byte (console-inlined read; the ready-trio publisher
        // in GuiModule::Update mirrors it).
        // DWARF BrnGuiCache.h:853 `bool IsHudMessagingActive() const`.
        bool IsHudMessagingActive() const { return mbGameplayHudActive; }
        // DWARF BrnGuiCache.h:1057 / :1061: the header-inline stunt-run accessors (ARTIST inlines both loads at
        // 0x8247DAC4 / 0x8247DAC8, no out-of-line copy).
        s32 GetLastStuntScore() const { return miLastStuntScore; }
        s32 GetLastStuntMultiplier() const { return miLastStuntMultiplier; }
        // ⭐ [boost-bar gate 2026-08-25] The +0x407C PRODUCERS (all console-inlined stb):
        // the gameplay-HUD flow states' bring-up stores 1 -- FBurnMainHudState::UpdateWFInit
        // @0x8247C710 (stb r28 @0x8247CA58, r28 == 1 on BOTH engine arms),
        // RaceMainHudState::UpdateWFInit @0x82480200, CrashedHudState::UpdateSetupState
        // @0x8247CF60, CrashedStuntHudState::UpdateSetupState @0x8247D9E0 -- and
        // GuiCache::RecEvent case 132 stores 0 (@0x8250F59C). Until this landed NOTHING
        // wrote the byte, so GetGameplayHudReady() stayed false forever and
        // BoostBarRenderer::Update never ran (visibility machine frozen at FULL -> the
        // "Visibility is full but we are not allowed to boost" assert, and the bar never
        // re-keyed toward the live boost amount).
        // DWARF BrnGuiCache.h:857 `void SetHudMessagingActive(bool)`: the byte store ARTIST inlines at cache+0x407C.
        void SetHudMessagingActive(bool lbActive) { mbGameplayHudActive = lbActive; }
        // DWARF header inline (PS3 BrnGuiCache.h:2682): the word at +0x4B30 (CrashedHudState::UpdateSetupState 0x8247D010).
        GuiPlayerCrashingStateChangeEvent::CrashBarState GetCurrentCrashState() const
        {
            return static_cast<GuiPlayerCrashingStateChangeEvent::CrashBarState>(miGameFlowState);
        }
        void SetGameplayHudReady(bool lbReady)
        {
            mbGameplayUpdateActive = lbReady;
            mbGameplayHudReadyB    = lbReady;
            mbGameplayHudReadyC    = lbReady;
        }

        // ==== [stuntrace wS2 wave 2026-08-27] the RACE_MAIN HUD gate accessors ==========
        // The four cache reads BrnRaceMainHudState_wS2.cpp needs that were unnamed padding
        // until this wave. Each member below carries the consuming instruction.

        // THE in-event reveal gate: RaceMainHudState::UpdateWFInit @0x82480200 loads it as
        // `lis r10,0 ; ori r26,r10,0xA014 ; lbzx r10,r11,r26` (@0x824803BC/C0) and branches
        // the whole reveal ladder on it -- CLEAR -> RevealHud(true) immediately; SET -> wait
        // for the pre-race countdown (or mbOnlineStartInProgress). The same byte is re-read
        // `== 1` @0x82480554 for the mode-4 post. The MEMBER was carved by the A9 mode-type
        // arm in this same wave (see it for the two producers); this is only its accessor
        // face, added because the wS2 partfile must not read it as raw padding.
        bool IsEventPreparedForModeStart() const { return mbEventPreparedForModeStart; }  // +0xA014

        // The player's live race position, straight to PositionIndicator::SetPosition.
        // RaceMainHudState::UpdateRunning @0x8247FEE4 `lbz r4, 0x4B24(r11)` -> the value is
        // passed in r4 and range-checked `0 < r4 <= 8` @0x8247FF10/18; 0 hides the indicator.
        bool IsInShortcut() const { return mbInShortcut; } // ARTIST0x8242FD10
        u8   GetPlayerRacePosition() const    { return mGuiPlayerInfo.muPlayerRacePosition; }     // +0x4B24
        // The override that skips that range/enable check (@0x8247FEF8 `lbz r11, 0x4B25(r11)`
        // -> branch straight to SetPosition). FLAG: consumer-named, producer unrecovered.
        bool IsPlayerRacePositionOverridden() const { return mGuiPlayerInfo.mbPlayerRacePositionchanged; } // +0x4B25

        // The friends-list pair. RaceMainHudState::OnLeave @0x824797FC
        // (`ori r10,r10,0xB86C ; lbzx` -> FriendsListComponent::Close) and ::UpdateWFInit
        // @0x824805B8 (`ori r10,r10,0xB86D ; lbzx ; cmplwi 1` -> FriendsListChangeIcon::ShowNow).
        // FLAG: consumer-named -- neither producer is recovered.
        bool IsFreeBurnMenuLocked() const { return mbFreeBurnMenuLocked; } // ARTIST +0x4B57
        // The DWARF-named faces of three pause-gate bytes InGame::PauseAllowed @0x824B8DF8 reads
        // (issue #29 wave, 2026-09-15): `lbz cache+0x4B57` == DWARF BrnGuiCache.h:1675
        // mbIsInJunkyard, `+0x4B59` == h:1677 mbMugshotActive, `+0x13B90` == h:1895
        // mbIsLoadingScreenVisible. The first two members keep the consumer names an earlier
        // wave gave them; the third is carved below. Set == pausing is NOT allowed.
        bool IsInJunkyard() const           { return mbFreeBurnMenuLocked; }     // +0x4B57 (DWARF mbIsInJunkyard)
        bool IsMugshotActive() const        { return mbFreeBurnInputDisabled; }  // +0x4B59 (DWARF mbMugshotActive)
        // (IsLoadingScreenVisible() is declared with the cache accessors above; it reads the
        //  +0x13B90 member carved below.)
        bool IsEATraxChyronActive() const { return mu8EATraxChyronActive != 0; }
        bool IsEasyDriveGateActive() const { return mu8EasyDriveGateState == 1; }
        bool IsGameplayHudReadyC() const { return mbGameplayHudReadyC == true; }
        bool IsReplayExporting() const { return mbReplayExporting; }
        bool IsFriendsListOpen() const        { return mbFriendsListOpen; }          // +0xB86C
        bool IsFriendsListChangePending() const { return mbFriendsListChangePending; } // +0xB86D

        // ADDITIVE GROW (pause wave, 2026-08-28) -- the two carved far members above.
        // Both are inlined at every X360 consumer (no standalone symbol), so exposing them
        // as one-load accessors keeps those consumers off the raw offsets.
        bool IsHighDefinition() const         { return mbIsHighDef; }                // +0x4B49
        // The byte's one writer: GuiModule::Construct @0x82518A24, `*(gm + 1024649) = a6`
        // (1024649 - 1005376 == 19273 == +0x4B49), a6 being the video-mode HD bool the game
        // module received from BrnRendererModule::Construct. Inlined on the console, so it
        // gets a named face here like the accessor above (issue #11).
        void SetIsHighDefinition(bool lbHighDef) { mbIsHighDef = lbHighDef; }         // +0x4B49
        void SetAspectRatio(f32 lfAspectRatio) { mfAspectRatio = lfAspectRatio; }     // +0x4B44, stored by GuiModule::Construct (0x82518A74)
        u16  GetLicencePointsToNextRank() const { return mu16LicencePointsToNextRank; } // +0xB874

        // The online-event timeout-timer gate. RaceMainHudState::UpdateWFInit @0x824802A8
        // (`lis r10,1 ; ori r10,r10,0x3B5C` == +0x13B5C, `lbzx`) ANDs it with the state's own
        // mbOnlineTimeoutTimer flag before OnlineTimeoutComponent::Show.
        // ⚠️ The s2 scout dossier spells this offset "+0x13B1C"; the asm encodes 0x13B5C
        // (Hex-Rays' decimal 80732 == 0x13B5C, not 0x13B1C). Member carved by the A9
        // mode-type arm in this same wave; this is only its accessor face.
        bool IsOnlineTimeoutPending() const   { return mbOnlineTimeoutPending; }    // +0x13B5C

        // The payback "award available" trio RaceMainHudState::UpdateWFInit @0x824805FC-620
        // reads as a group -- `lbz r10,0x4B64` gates, then `lwz r4,0x4B5C ; lwz r5,0x4B60`
        // become the two PaybackComponent::ShowAvailableInstantly arguments (skipped when the
        // type word is 3). FLAG: consumer-named -- the producer side is unrecovered.
        // DWARF GetAvailablePayback(EActiveRaceCarIndex &) const (BrnGuiCache.h:4027, PS3 line table). ARTIST
        // 0x824805FC..0x82480618 inlines it: the flag, then the type and the victim index, both loaded
        // before the caller compares the type with E_PAYBACK_TYPE_COUNT.
        BrnNetwork::EPaybackType GetAvailablePayback(::EActiveRaceCarIndex& leVictimIndex) const
        {
            if (mbPaybackAvailable)
            {
                leVictimIndex = static_cast< ::EActiveRaceCarIndex>(mePaybackVictimRaceCarIndex);
                return static_cast<BrnNetwork::EPaybackType>(mePaybackAvailableType);
            }
            return BrnNetwork::E_PAYBACK_TYPE_COUNT;
        }
        // ================================================================================

        bool IsOnlineStartInProgress() const  { return mbOnlineStartInProgress; }  // +0x4B4C
        bool IsInviteInProgress() const       { return mbInviteInProgress; }       // +0x4B4D
        bool IsPerformingInvite() const       { return mbPerformingInvite; }       // +0x4B4F
        void SetOnlineMatchRanked(bool lbRanked)     { mbOnlineMatchRanked = lbRanked; }     // +0x4B51
        void SetOnlineMatchUnranked(bool lbUnranked) { mbOnlineMatchUnranked = lbUnranked; } // +0x4B52
        bool GetEnteredOnlineViaEasyDrive() const { return mbOnlineStartPending; }      // +0x4B53 (19283) CrashNavEnterOnlineBase Handle{Disconnected,OverlayComplete}Event lbz
        void SetImageExportInProgress(bool lbInProgress) { mbImageExportInProgress = lbInProgress; } // +0x4B5B
        // The named accessors of the same +0x4B4C..+0x4B52 bytes (the member run is mbIsOnline,
        // mbIsPreparingForInvite, mbIsStartingGameDueToPlayerJoin, mbIsPerformInviteReceived,
        // mbIsConnectedToNetwork, mbDoJoinOnlineRankedGame, mbDoJoinOnlineFreeburnGame). InGame reads
        // and writes the bytes through these names.
        bool IsOnline() const                 { return mbOnlineStartInProgress; }  // +0x4B4C
        // DWARF h:996; ARTIST inlines it as a materialised bool (InGame::
        // HandlePerformOnlineMainMenuOption 0x824DA3F4..0x824DA420).
        bool IsOfflineGameMode() const
        {
            return !IsOnline() && meGameModeType != BrnGameState::GameStateModuleIO::E_MODE_NONE;
        }
        bool IsPreparingForInvite() const     { return mbInviteInProgress; }       // +0x4B4D
        bool IsPerformInviteReceived() const  { return mbPerformingInvite; }       // +0x4B4F
        void SetDoJoinOnlineRankedGame(bool lbRanked)     { mbOnlineMatchRanked = lbRanked; }      // +0x4B51
        void SetDoJoinOnlineFreeburnGame(bool lbFreeburn) { mbOnlineMatchUnranked = lbFreeburn; }  // +0x4B52
        const bool GetDoJoinOnlineRankedGame() const      { return mbOnlineMatchRanked; }          // +0x4B51
        const bool GetDoJoinOnlineFreeburnGame() const    { return mbOnlineMatchUnranked; }        // +0x4B52
        // GetDoDisconnectPopupError: the error word SetDoDisconnectPopup latched (+0x4B40).
        s32 GetDoDisconnectPopupError() const { return meLastDisconnectedError; }
        // SetResetOnlineGameOptions: the byte after the params mirror (+0xA9E0).
        void SetResetOnlineGameOptions(bool lbReset) { mbOnlineGameOptionsChanged = lbReset; }
        // DWARF h:989: the +0x4B53 byte InGame::SelectOnlineMenuOption sets last (0x824D0C9C).
        void SetEnteredOnlineViaEasyDrive(bool lbEntered) { mbOnlineStartPending = lbEntered; }
        EActiveRaceCarIndex GetPlayerActiveRaceCarIndex() const  { return mGuiPlayerInfo.mePlayerActiveRaceCarIndex; }  // DWARF h:924

        // [hud reveal gate 2026-08-25] The console spells this accessor out by name in its own
        // assert text -- "( GuiPlayerEngineEvent::E_ENGINE_OFF == mpCache->GetPlayerEngineState( ))
        // || ( GuiPlayerEngineEvent::E_ENGINE_ON == mpCache->GetPlayerEngineState( ))"
        // (BrnFBurnMainHudState.cpp:1536) -- so the name is the console's, not invented. No
        // standalone X360 symbol: both HUD-state call sites inline the load
        // (`lwz r11,0x4B20(r11)`), exactly like the two index accessors above, so this is a
        // header inline too.
        s32 GetPlayerEngineState() const                         { return mGuiPlayerInfo.meCurrentEngineState; }

        // [gateui r3] ADDITIVE GROW -- the twin of the accessor above over the GLOBAL index
        // carved at +0x4B04 (see the member for the Construct/RecEvent pairing that pins it).
        // Consumer: HudMessageAnalyzer::HandleRaceCheckpointReached @0x8251B350. No standalone
        // X360 symbol (the console inlines the load), so this is a header inline like its twin.
        s32 GetPlayerGlobalRaceCarIndex() const                  { return mGuiPlayerInfo.mePlayerGlobalRaceCarIndex; }

        // [gateui r3] ADDITIVE GROW -- the active-landmark count carved at +0x5286. Returns u8:
        // the console STORES it with `stb` behind a `<= 512` assert, so the truncation is the
        // shipped width (see the member). No standalone X360 symbol (inlined at every read).
        u8 GetNumActiveLandmarks() const                         { return muNumActiveLandmarks; }
        // DWARF h:861 / h:1231: the active and the event's landmark tables, `const LandmarkIndex*` (ARTIST 0x82511EC4, 0x82511D88).
        const BrnGameState::LandmarkIndex* GetActiveLandmarks() const
        { return reinterpret_cast<const BrnGameState::LandmarkIndex*>(mau16ActiveLandmarks); }
        const BrnGameState::LandmarkIndex* GetEventLandmarks() const
        { return reinterpret_cast<const BrnGameState::LandmarkIndex*>(maCheckpointLandmarks); }

        // @0x82443C50 -- maRaceCarDisconnected[index] @0xA0F4 (DWARF h:1187); defined after the class.
        bool IsActiveRaceCarDisconnected(EActiveRaceCarIndex leActiveRaceCarIndex) const;

        s32 GetActiveRoadRule() const                            { return meActiveRoadRule; }
        // [tut-ticker] the in-game ticker's controller-present read (see the member carve).
        s32 GetActiveControllerIndex() const                     { return miActiveControllerIndex; }

        // ADDITIVE GROW (BrnCarSelectMain wave G). The car-select flow surface. All three were
        // header-inlines on the X360 (no out-of-line bodies exist in the image); their bodies
        // are attested by the CarSelectMain call-site inlines cited on the members below.

        // ARTIST 0x824DFDFC and 0x824DCD04 preserve the original cache assertion location.
        BrnGameState::GameStateModuleIO::ECarSelectType GetCurrentCarSelectType() const
        {
            CGS_ASSERT_AT(meCarSelectType > BrnGameState::GameStateModuleIO::E_CAR_SELECT_TYPE_NONE,
                "meCarSelectType > GsmIO::E_CAR_SELECT_TYPE_NONE",
                                      "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 4378);
            return meCarSelectType;
        }
        bool IsJunkyardCarUnlockPending() const          { return mbJunkyardCarUnlockPending; }  // +0x4B74 (19316)
        bool IsAllowingSignInOutEvents() const           { return mbIsAllowingSignInOutEvents; }
        void SetAllowingSignInOutEvents(bool lbAllow)    { mbIsAllowingSignInOutEvents = lbAllow; }

        // DWARF h:1425 SetIsNewProfile / h:1428 GetIsNewProfile (member mbIsNewProfile, h:1694; +0x4B78 -- see the
        // member's carve note). Console read site: PostTitleScreenLoad::Update; console write sites:
        // GuiCache::Construct (1) and ProfileManager::ReportTaskCompleted (the loaded profile's mbIsNewProfile).
        bool GetIsNewProfile() const                     { return mbIsNewProfile; }              // +0x4B78 (19320)
        void SetIsNewProfile(bool lbIsNewProfile)        { mbIsNewProfile = lbIsNewProfile; }    // +0x4B78 (19320)

        // DWARF h:1425 SetDoDisconnectPopup(const CgsModule::Event*). Latch the error word the
        // disconnect popup shows: the event's leading word, or 0 when no event rode along. The
        // whole X360 body is the CarSelectMain event-44 inline @0x824D76C0 (positional read of
        // an external event blob -- its layout is fixed by the producer, not a C++ class here).
        void SetDoDisconnectPopup(const CgsModule::Event* lpDisconnectEvent)
        {
            if (lpDisconnectEvent != NULL)
                meLastDisconnectedError = *reinterpret_cast<const s32*>(lpDisconnectEvent);
            else
                meLastDisconnectedError = 0;
        }

        // DWARF h:1666 (member); the CarSelectMain event-93 ENTER_GAME gate reads it.
        bool IsStartingGameDueToPlayerJoin() const { return mbIsStartingGameDueToPlayerJoin; }

        // DWARF h:1588, header-inline (no .cpp entry in the dumps): the one const accessor of the profile
        // pointer (DWARF has no non-const twin; the credits-cheat write is UnlockCredits below).
        // The odometer HUD caches it (OdometerComponent::Construct @0x82415088 loads mpGuiCache+0x405C).
        const BrnProgression::Profile* GetProgressionProfile() const { return mpProfile; }   // X360 far member @0x405C
        f32 GetDistanceDrivenInCurrentCar() const { return mfDistanceDriven; }   // DWARF name                        // X360 far member @0x13B94

        // DWARF h:1004, header-inline: InstantResultsState::OnLeave tests it (ARTIST 0x824C3AE4 `lwz r10,0x4B3C(cache)`).
        s32 GetNumConsecutiveLosses() const { return miConsecutiveLosses; }

        // DWARF h:1539, header-inline (no .cpp entry in the dumps): the helper by value (ARTIST's 0x404C-byte copy,
        // ShowGuiCacheStatus 0x824FD748).
        StateLoadingHelper GetStateLoadingHelper() const { return mStateLoadingHelper; }

        // DWARF h:1610, header-inline (no .cpp entry in the dumps, no ARTIST copy): sets the profile's credits flag
        // (Profile::SetCreditsUnlocked, DWARF BrnProfile.h:1183). Defined below, where BrnProgression::Profile is complete.
        void UnlockCredits();

        // ADDITIVE GROW (CrashNavSettings wave, 2026-08-29). The latched autosave-icon
        // flag -- see the member's own note at +0x12F09 for the producer
        // (ProfileManager::ShowAutosaveIcon @0x82511038) and this reader. Every X360 read
        // site inlines the raw far-member byte load and tests it against zero.
        bool IsAutosaveIconVisible() const { return mbAutosaveIconVisible; }
        void SetIsAutosaving(bool lbAutosaving) { mbAutosaveIconVisible = lbAutosaving; } // ARTIST 0x82511078

        // ADDITIVE GROW (BrnPhotoBoothComponent / BrnLicenseComponent / BrnIntro TUs).
        // The latched BrnGui::GuiEventCamStatus word (X360 far member @0x13B58) -- see the
        // member's own note for the producer and the fifteen readers. Every X360 reader
        // inlines the raw far-member load and tests it against zero; exposing it by name is
        // what keeps those TUs off raw offsets.
        // DECLARATION-ONLY per the far-member convention (body links from the GuiCache TU).
        s32 GetCamStatus() const { return miCamStatus; }                            // X360 far member @0x13B58

        // ADDITIVE GROW (BrnGui::FriendsListComponent TU). BuildShortcutOptions
        // @0x824145B0 gates the offline shortcut list's option-1 entry on this far byte
        // (`lbzx r10, cache, 0x13B9A`). DECLARATION-ONLY per the far-member convention.
        bool GetOfflineShortcutProgressGate() const { return mbAreRoadRulesAvailable; }          // X360 far member @0x13B9A

        // ADDITIVE GROW (BrnCarSelectVehicle TU). The car-select "transition already shown"
        // gate at X360 far member @0x13B5E -- see the member's own note. Header-inline (a
        // single byte read; the X360 reader inlines the raw far-member load too).
        bool GetCarSelectTransitionAlreadyShown() const { return mbCarSelectTransitionAlreadyShown; }

        // ADDITIVE GROW (BrnCarSelectLivery TU). Its OnLeave @0x824D6C30 clears the same far
        // member on the way out (`lis r10,1 / ori r10,r10,0x3B5E / stbx r9(0), cache, r10`),
        // so the screen that consumed the one-shot transition gate is the one that re-arms it.
        // The SET side is BrnGui::Intro::OnLeave @0x824D1640 (`stbx 1`) -- see the member's
        // own note for the full writer/reader roster.
        void SetCarSelectTransitionAlreadyShown(bool lbShown)
        {
            mbCarSelectTransitionAlreadyShown = lbShown;
        }

        // ADDITIVE GROW (BrnCarSelectLivery TU). The params-mirror game mode
        // BrnGui::CarSelectLivery::CanCarBePainted @0x824B52E0 gates on (it reads
        // `*(mpGuiCache + 43008 + 440)`, i.e. the meGameMode slot of the +0xA800 mirror, and
        // refuses to paint in modes 12 and 17). Header-inline, matching the raw far-member
        // load the X360 emits.
        const GuiEventNetworkLobbyPlayerList* GetLobbyPlayerList() const { return &mLobbyPlayerInfoList; }
        BrnGameState::GameStateModuleIO::EGameModeType GetOnlineGameMode() const
        {
            return static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mGameOptions.meGameMode);
        }
        GuiEventNetworkGameParams* GetOnlineGameModeOptions() { return &mGameOptions; }
        const GuiEventNetworkGameParams* GetOnlineGameModeOptions() const { return &mGameOptions; }

        // IsLocalPlayerHost / GetOnlineGameName: header-inline reads of the two members
        // RecEvent's id-245 arm writes (the far-member `lbzx +0xB864` idiom at every reader).
        const bool IsLocalPlayerHost() const { return mbIsOnlineHost; }
        const char* GetOnlineGameName() const { return macOnlineGameName; }

        // ADDITIVE GROW (the GUI per-frame time pump). The cache LEADS with the embedded
        // GuiEventTimeInfo pair (mfTimeStep @+0x00, mfTimeNow @+0x04) and every GUI-side timer
        // in the game reads it -- Intro::HandleStateTransitions @0x824DAA48 does
        // `lfs f13, 0(mpGuiCache)` for its two 2 s dwells, LicenseComponent::Update @0x8243C0B8
        // does `**(this+168)` for its rank tick-up, and so on. The pair is refreshed once a
        // frame from GUI event 26 (CgsGui::GuiEventTimeInfo, payload { delta, now }, 8 bytes,
        // produced by BridgeGameStateToGui @0x823EF300).
        // ⚠ The X360's latch is NOT in GuiCache::RecEvent -- that function was walked
        // instruction by instruction this wave and stores nothing to +0x00/+0x04 in any of its
        // 240 cases -- so it happens inside GuiModule::Update @0x82527A58, the only other
        // per-frame owner of the cache. This is the named PC face of that latch; BrnGuiModule
        // calls it from its own input drain, at the same point in the frame.
        void RecTimeInfo(const CgsGui::GuiEventTimeInfo* lpTimeInfo);

        // @0x824EE7B0 / @0x824EE7C0 -- the player-name LANGUAGE-DATABASE STRING IDs, not the
        // name text. GuiModule::UpdatePlayerName @0x824F0D30 fetches the signed-in gamertag
        // (XUserGetName, or the "DEFAULTPLAYERNAME" database entry when that fails) and
        // registers it in the language manager UNDER these ids
        // (LanguageManager::AddString(mgr, id, name)); every consumer then resolves the id.
        // The X360 bodies are a single load of a .data const char* (off_82F278AC /
        // off_82F278B0) and never touch `this`. Consumers: LicenseComponent::SetPlayerInfo
        // via Intro / CrashNavDriverDetails / CompletedGame / ReplayCredits, RoadPanel,
        // CrashNavPanel (GetPlayerName); RoadRuleComponent, InGameMessageRenderer
        // (GetPlayerNameInQuotes). Bodies in BrnGuiCache.cpp.
        const char* GetPlayerName() const;
        const char* GetPlayerNameInQuotes() const;

        // The player-options profile block (X360 far member @0xB878/47224 -- past the
        // modelled tail; both CrashNavOptions::SetSettingsFromProfile @0x824B8028 and
        // OnlineGameRoomPlayerInfo::ShowSettingsOptions @0x82485140 inline the fetch).
        // DECLARATION-ONLY per the far-member convention (body links from the GuiCache TU).
        OptionsDataProfile* GetMenuOptionsData() { return &mOptionsData; }   // DWARF GetMenuOptionsData   // X360 far member @0xB878

        // The live DLC1 options block that sits directly after it (X360 far member
        // @0x12BE8/76776; ReadProfileData @0x824FF298 inlines the fetch the same way).
        OptionsDataProfileDLC1* GetOptionsDataProfileDLC1() { return &mOptionsDataProfileDLC1; }

        // DWARF h:1373 / h:1379, header-inline: ARTIST has no out-of-line copy of either and reads the skills
        // manager's meCurrentSkill / calls GetBurnoutSkillForARC 0x8240EBB0 in place (FillOutOnlineValueData
        // 0x8241344C..0x82413464). Bodied after BurnoutSkillsManager, in BrnGuiBurnoutSkillsManager.h.
        BrnGameState::BurnoutSkillzData::EBurnoutSkillType GetCurrentSkillzSelected() const;
        f32 GetBurnoutSkill(BrnGameState::BurnoutSkillzData::EBurnoutSkillType leSkill,
                            EActiveRaceCarIndex leActiveRaceCar) const;

        // DWARF h:1203 -- the checkpoint count for the current event (muCheckpointsInEvent).
        // ADDITIVE GROW: real X360 symbol (called by RenderValue @0x82422030);
        // declaration-only (bodied with the GuiCache accessor TUs).
        u8 GetCheckpointsInEvent() const;   // DWARF h:1129; defined after the class
        const BrnResource::HudMessageController* GetHudMessageController() const;  // X360 @0x82472D00
        const HudMessageDirector*       GetHudMessageDirector() const;        // X360 @0x82472D58

        // [gateui r2] DWARF h:2221/:2224 -- the two setters that pair with the getters
        // above. The X360 INLINES both into BrnGui::GuiModule::Construct @0x82518028
        // (line 369 `*(gm + 1021872) = a2` with the assert "lpController"
        // BrnGuiCache.h:2405, and line 376 `*(gm + 1021876) = gm + 639264` with the
        // assert "lpDirector" BrnGuiCache.h:2433), which is why no standalone body
        // exists in the export set -- the ASSERT TEXT + the baked header line numbers
        // are the attestation. Bodied inline here, as the console has them.
        void SetHudMessageController(const BrnResource::HudMessageController* lpController)
        {
            CGS_ASSERT_AT(lpController, "lpController", CGS_ARTIST_BRNGUICACHE_H_FILE, 2405);   // 0x825189A8
            mpHudMessageController = lpController;
        }
        void SetHudMessageDirector(const HudMessageDirector* lpDirector)
        {
            CGS_ASSERT_AT(lpDirector, "lpDirector", CGS_ARTIST_BRNGUICACHE_H_FILE, 2433);       // BrnGuiCache.h:2433
            mpHudMessageDirector = lpDirector;
        }
        // The popup-controller pair. The console inlines the setter into
        // BrnGui::GuiModule::Construct (the store right after the director's, with its own
        // "lpController" assert) and the read into GuiModule::Update, which tests the word
        // for null before handing it to GuiOverlaysDirector::SetController.
        void SetPopupController(const BrnResource::PopupController* lpController)
        {
            CGS_ASSERT_AT(lpController, "lpController", CGS_ARTIST_BRNGUICACHE_H_FILE, 2461);   // 0x82518A04
            mpPopupController = lpController;
        }
        const BrnResource::PopupController* GetPopupController() const { return mpPopupController; }

        // [gateui r2] FLAG: ADDITIVE HOST ACCESSOR -- no X360 symbol. The console never
        // needs to ask: its HUD-message controller is always loaded by the time
        // GuiModule::Update reaches the SetController leg (@0x82527A58 line 912 asserts it
        // outright). This build has no producer for one yet, so the module's leg must be
        // able to TEST the pointer without tripping GetHudMessageController's non-null
        // assert every frame. Same treatment, and same justification, as GetProgressionProfile().
        // DELETE-WHEN a HudMessageController producer lands.
        bool HasHudMessageController() const { return mpHudMessageController != 0; }

        // [gateui r4] CE-4. The console has NO accessor for this -- BrnFBurnMainHudState::
        // OnEnter @0x8247B0E8 forms `cache + 16512` by hand and hands it to
        // InGameMessagesComponent::SetInGameMessagesQueue. This tree does not use console
        // byte offsets, so the member needs a name to travel through. ADDITIVE, and the only
        // way the by-value member is reachable from outside.
        InGameMessagesQueue* GetInGameMessagesQueue() { return &mInGameMessagesQueue; }

        // ---- the road-rule-shot block + the online player records (past the
        // modelled tail; RoadRuleShotComponent::Snap @0x82415620 inlines all
        // three reads). DECLARATION-ONLY per the far-member convention (bodies
        // link from the GuiCache TU). ----

        // DWARF h:1277 (member meRoadRuleShotOpponentARCI, h:1817; X360
        // +0xAC48/44104). s32-typed per this header's ARCI house style.
        s32 GetRoadRuleShotOpponentARCI() const { return meRoadRuleShotOpponentARCI; }

        // The +0xAC5A local-new-ruler flag also gates Snap's "CAPTURED_FOR" line.
        // Keep this accessor used by the existing component; the member name is
        // corroborated by DecFIGS BrnGuiCache.h:1815.
        bool GetRoadRuleShotCapturedLineGate() const { return mbRoadRuleShotLocalPlayerNewRuler; }

        // One online player record by slot (DWARF h:788 GetOnlinePlayerInfoByIndex(int32_t),
        // non-const; maPlayerInfo[8] at X360 +0xAC80, 312-byte stride). ARTIST keeps an
        // out-of-line copy (0x8240F890, asserts h:3645/3646) and its callers branch to it.
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData*
             GetOnlinePlayerInfoByIndex(s32 liPlayerInfoIndex);

        // DWARF h:775 -- the record whose active race car is leActiveRaceCarIndex, or NULL.
        // Header-inline: ARTIST inlines the eight-slot scan at every caller (e.g.
        // HudMessageAnalyzer::GetOnlineName @0x824ECEA0, stride 0x138 on +0xAD94).
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData*
             GetOnlinePlayerInfo(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                if (maPlayerInfo[liIndex].meActiveRaceCarIndex == leActiveRaceCarIndex)
                {
                    return &maPlayerInfo[liIndex];
                }
            }
            return 0;
        }

        // DWARF h:780 -- the record of network player lPlayerID, or NULL. The DWARF parameter is
        // RoadRulesRecvData::NetworkPlayerID (int32_t, == BrnNetwork::NetworkPlayerID).
        // Header-inline (its assert names BrnGuiCache.h:3597); ARTIST calls the COMDAT copy
        // 0x82482738 out of line. Defined after the class.
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData*
             GetOnlinePlayerInfo(BrnNetwork::NetworkPlayerID lPlayerID) const;

        // DWARF h:1552 -- the same record, writable. ARTIST inlines it in RecEvent (0x8250F7F0).
        BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData*
             GetOnlinePlayerInfoForWriting(BrnNetwork::NetworkPlayerID lPlayerID)
        {
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                if (maPlayerInfo[liIndex].mNetworkPlayerID == lPlayerID)
                {
                    return &maPlayerInfo[liIndex];
                }
            }
            return 0;
        }

        // DWARF h:785 -- the active race car of a network player: the in-game record whose network id
        // matches, or E_ACTIVE_RACE_CAR_INDEX_INVALID. ARTIST has no out-of-line copy: every reader inlines
        // the scan (GetOnlinePlayerColourFromARCI's lobby-row scan, CarSelectOnlineEnd::HandleLobbyPlayerList).
        EActiveRaceCarIndex GetActiveRaceCarFromNetworkId(s32 lNetworkPlayerID) const
        {
            for (s32 liPlayer = 0; liPlayer < 8; ++liPlayer)
            {
                if (maPlayerInfo[liPlayer].mNetworkPlayerID == lNetworkPlayerID)
                    return maPlayerInfo[liPlayer].meActiveRaceCarIndex;
            }
            return E_ACTIVE_RACE_CAR_INDEX_INVALID;
        }

        // The player colour an online car is drawn in (the EGuiPlayerColours values, raw s32
        // per this header's enum convention): 11 disconnected, 10 eliminated, else the
        // lobby row of that car -- its team colour in the team modes (12 / 14), its colour
        // index otherwise -- and 0 when no lobby row maps to the car. Non-const. Readers: the
        // position table, the above-car renderer and the map icon manager.
        s32 GetOnlinePlayerColourFromARCI(EActiveRaceCarIndex leActiveRaceCarIndex);

        // DWARF BrnGuiCache.h:869 / :873: the target-landmark table and its count (+0x4B9C / +0x4F9C, DWARF
        // h:1701 / :1702), both header inlines. ARTIST reads them through the accessors (IsTrackedIcon
        // 0x824F49E0: `addi r31,r10,0x4b9c`, the count reloaded each pass). DWARF types the table
        // `LandmarkIndex[512]`; the tree keeps u16 elements, which is what ARTIST's `lhz` / `cmplw` compares read.
        const u16* GetTargetLandmarks() const { return maTargetLandmarkIndices; }
        s32 GetNumTargetLandmarks() const { return miNumTargetLandmarks; }

        // ====================================================================
        //  Remaining GuiCache accessors recovered in this wave (dossier: 60
        //  funcs). All read/index the named far members carved into the layout
        //  below at their asm-proven offsets; bodies link from the GuiCache TU.
        //  Trailing comments give the X360 address + the member each one hits.
        // ====================================================================

        // --- per-event scalar accessors (mode/score/time/distance) ---
        f32 GetDistanceInEvent() const;             // X360 @0x8240F398 (mfDistanceInEvent @0x9F48, >= 0)
        BrnGameState::LandmarkIndex
            GetEventDestinationLandmarkIndex() const; // X360 @0x8240FA88 (mEventDestinationLandmarkIndex @0x9F4C)
        BrnGameState::LandmarkIndex
            GetEventFinishLandmark() const;         // X360 @0x824EC610 (maCheckpointLandmarks[count-1]; see the array's note)
        BrnGameState::LandmarkIndex
            GetOnlineLandmarkIndex(s32 liCheckpointIndex) const; // X360 @0x8240FB50 (miOnlineRoundIndex @0xA7FC + maOnlineGameModeOptions @0xA800)

        // --- race-car info block (ARCI-indexed, mRaceCarInfo SoA @0xA020..) ---
        const Vector4& GetRaceCarPosition(EActiveRaceCarIndex leActiveRaceCarIndex) const; // X360 @0x82443750 (maRaceCarPositions @0xA020)
        u8   GetEventPositionOfRaceCar(EActiveRaceCarIndex leActiveRaceCarIndex) const;    // X360 @0x82443D78 (maEventPositionOfRaceCar @0xA130, gate @0xA140)
        bool HasRaceCarFinished(EActiveRaceCarIndex leActiveRaceCarIndex) const;           // X360 @0x824EC4C8 (maRaceCarFinished @0xA138, gate @0xA140)
        bool IsActiveRaceCarIndexUsed(EActiveRaceCarIndex leActiveRaceCarIndex) const;     // X360 @0x82443A00 (maRaceCarUsed @0xA0E4)
        bool IsActiveRaceCarConnecting(EActiveRaceCarIndex leActiveRaceCarIndex) const;    // X360 @0x82443B28 (maRaceCarConnecting @0xA0EC)
        bool IsRaceCarCrashing(EActiveRaceCarIndex leActiveRaceCarIndex) const;            // X360 @0x824438A8 (maRaceCarCrashing @0xA104, used-gate @0xA0E4)

        // --- online player state tables (ARCI-indexed, @0xB84C..) ---
        bool GetOnlinePlayerDisconnected(EActiveRaceCarIndex leActiveRaceCarIndex) const;  // X360 @0x8240F988 (maOnlinePlayerDisconnected @0xB84C)
        // The last online post-event record (RecEvent 318 copies it in, the
        // mode-start arm clears it). Inlined at every read: OnlineYouWin::UpdateWFWinResult /
        // HasAnyoneTimedOut and OnlineInstantResultsState::CheckForCompletedLoads.
        const GuiEventOnlinePostEvent* GetOnlinePostEventData() const { return &mOnlinePostEventData; }
        bool GetOnlinePlayerInCarSelect(EActiveRaceCarIndex leActiveRaceCarIndex) const;   // X360 @0x824436D0 (maOnlinePlayerInCarSelect @0xB854)
        bool IsOnlinePlayerEliminated(EActiveRaceCarIndex leActiveRaceCarIndex) const;     // X360 @0x8240FA08 (maOnlinePlayerEliminated @0xB85C)

        // --- road-rule / scoring-traffic / stunt / preset tables ---
        bool IsRoadRuleActive(s32 liRoadRuleType) const;   // mabRoadRulesActive +0xAC44, idx 0..1
        // DWARF h:1211, header-inline: no .cpp dump holds a body for it, and ARTIST expands Array::GetLength's assert (CgsArray.h
        // :336, `li r5,0x150`) inside RenderTrafficCarScores 0x8245B9A8..0x8245B9E4 while keeping one out-of-line copy (0x824497C0).
        u32  GetScoringTrafficCount() const { return mTrafficCarInfo.mScoreTargets.GetLength(); }
        const BrnTraffic::BrnTrafficIO::VehicleScoreData*
            GetScoringTrafficData(u32 luIndex) const;      // X360 @0x82450718 (maScoringTrafficData @0xA150)
        const GuiOverheadSignInfoEvent::VisibleOverheadSignArray* GetVisibleOverheadSignArray() const
        {
            return &mVisibleOverheadSignArray;
        }
        // DWARF h:1073. ARTIST expands it in GetStuntToDisplay (0x8240F770) and EventInfoComponent::UpdateStuntAttack
        // (0x8242A548..0x8242A560): the valid records before the first one of type -1.
        s32 GetNumberOfStuntsToDisplay() const
        {
            s32 liCount = 0;
            while (liCount < 1 && maDisplayedStunts[liCount].meStuntType != BrnGameState::E_STUNT_TYPE_INVALID)
            {
                ++liCount;
            }
            return liCount;
        }
        const BrnGameState::StuntToDisplay* GetStuntToDisplay(s32 liIndex) const; // X360 @0x8240F770 (maDisplayedStunts @0xAC5C)
        const PresetRace* GetPresetRace(s32 liPresetRaceIndex) const;   // X360 @0x824B2FE8 (maPresetRaces @0x4FB0, count miNumPresetRaces @0x5280)

        // [p0 map-event wave] ADDITIVE GROW, same header-inline precedent as GetGuiTracker
        // above. Both are named by the recovered declaration outline and INLINED at every
        // console call site -- there is no out-of-line symbol for either, so the owning
        // header is their only home. CrashNavMapEvent::{SetTracker, SetEventData} read the
        // count at +0x5280 guarding "mpGuiCache->GetNumPresetRaces() > 0", and
        // CrashNavMapEvent::HandleSelect reads the landmark half-word at +0x5284 and feeds
        // it to GetLandmarkInfoFromIndex.
        s32 GetNumPresetRaces() const                            { return miNumPresetRaces; }
        BrnGameState::LandmarkIndex GetCurrentLandmarkIndex() const { return mCurrentLandmarkIndex; }
        u32  GetNumOnlineFinishPoints() const;             // X360 @0x8241E7D8 (sum of per-word 64-bit popcounts over maOnlineFinishPointsMask @+0x7770, 4 doublewords)

        // --- replay slot / player tables ---
        bool IsReplayARCRendered(EActiveRaceCarIndex leActiveRaceCarIndex) const;  // X360 @0x824EEDA8 (maReplayARCRendered @0x143C0)
        s32  ReplayConvertGuiSlotIndexToReelIndex(s32 liSlotIndex) const;          // X360 @0x824EEBE0 (maReplayReelForSlot @0x13BA0, miReplaySlotsUsed @0x13BB8)
        const ReplayPlayerActive*
            GetSortedReplayPlayerActive(u32 luIndex) const;                        // X360 @0x824EEFA0 (maReplayPlayersActive @0x143A0, gated on mbReplayHasBeenSorted @0x143F8)
        void ClearReplayPlayerActive();                                            // X360 @0x824EEE28 (clears maReplayPlayersActive/maReplayARCRendered, mbReplayHasBeenSorted=0)
        void IncrementReplayPlayerActive(const char* lpcPlayerName, u64 luValue);  // X360 @0x824EEEC0 (maReplayPlayersActive lookup/append)
        void SortReplayPlayersActive();                                            // X360 @0x824F8C58 (qsort maReplayPlayersActive; sets mbReplayHasBeenSorted)
        // ARTIST AboveCarRenderer::RenderReplayAboveCar reads the byte at141DC.
        // Name recovered from its role; this extension is absent from DecFIGS.
        bool GetRenderReplayPlayerNames() const { return mbRenderReplayPlayerNames; }
        // Typed host access to original replay members. Native replay screens
        // inline these member loads; their guest offsets are not host addresses.
        const BrnReplays::ReplayIO::StatusInterface& GetReplayStatusInterface() const
        {
            return mReplayStatusInterface;
        }
        bool GetReplayDisplayHud() const { return mbReplayDisplayHud; }
        bool GetReplayShowCredits() const { return mbReplayShowCredits; }

        // Both names are the console's own: the replay screens' assert texts spell
        // "mpGuiCache->IsReplayInfoVisible()" and "mpGuiCache->GetReplayNumberSlotsUsed()".
        bool IsReplayInfoVisible() const      { return mbReplayInfoVisible; }   // +0x141D4
        s32  GetReplayNumberSlotsUsed() const { return miReplaySlotsUsed; }     // +0x13BB8
        // The bounds-checked slot read ARTIST inlines in ReplayClips / ReplayClipsOnline::RefreshSlots
        // (0x824BD224..0x824BD270: this header's path, lines 5556 / 5557). PROVISIONAL NAME: X360-only.
        const BrnReplays::Reel* GetReplayReelForSlot(s32 liSlotIndex) const
        {
            CGS_ASSERT_AT(liSlotIndex >= 0, "liSlotIndex >= 0", "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 5556);
            CGS_ASSERT_AT(liSlotIndex < miReplaySlotsUsed, "liSlotIndex < miReplaySlotsUsed", "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 5557);
            return maReplayReelForSlot[liSlotIndex];
        }

        static s32 _SortReplayPlayersActiveByCount(const void* lpA, const void* lpB); // X360 @0x824EF028 (qsort comparator on entry +0x18 count)

        // --- misc setters / sat-nav / car-unlock ---
        void SetMapIconManager(MapIconManager* lpMapIconManager); // X360 @0x824EC3C8 (mpMapIconManager @0x4060)
        void ZoomSatNavOut();                                     // X360 @0x82472FD0 (miSatNavZoomLevel @0x803C)
        void DetermineCarUnlockPending(const BrnProgression::Profile* lpProfile); // X360 @0x824EC678 (sets mbCarUnlockPending/mbCarUnlockDetermined @0x4B75/0x4B76; reads Profile far members -- BrnProfile.h boundary)

        // [H3c] ADDITIVE GROW (MapIconManager::UpdateWorldIcons @0x82511C88, which inlines
        // both byte loads): the nearest-junkyard pass gate (+0x4B75, `lbz` -- an un-shown
        // unlocked car volunteers the junkyard icon) and the nearest-body-shop pass gate
        // (+0x4B26; see the member's carve note). Console-inlined reads; named faces per
        // the cluster precedent above.
        bool IsCarUnlockPending() const       { return mbCarUnlockPending; }      // +0x4B75
        bool GetShowNearestBodyShop() const   { return mGuiPlayerInfo.mbShowNearestBodyShop; }   // +0x4B26

        // ====================================================================
        //  ADDITIVE GROW (wave J: PreRaceFlyByState + CrashNavMap). The pre-race
        //  fly-by / crash-nav map surface. Split by how the X360 built each face:
        //  the two `bl` targets are DECLARATION-ONLY (real out-of-line X360 symbols,
        //  bodies link from the GuiCache TU); the rest have NO X360 symbol at all --
        //  every call site inlines a raw far-member load/store -- so they are
        //  header-inlines over the named members carved below, exactly like the
        //  GetGuiTracker / GetGameMode / GetOnlineGameMode precedents above.
        // ====================================================================

        // DWARF BrnGuiCache.h:993. Re-publish the map state after the fly-by tears its
        // screen down. X360 out-of-line, called by PreRaceFlyByState::OnLeave
        // (`bl` @0x824C6AE8). Body: BrnGuiCache_wMap.cpp (map arm 2026-08-27).
        void RefreshMapState();

        // [map arm 2026-08-27] the active-landmark latch: copy the event's u16 landmark
        // list into maActiveLandmarks (+0x5288) and its count into muNumActiveLandmarks
        // (+0x5286, BYTE store -- the console truncates a > 255 list; keep it). Asserts
        // count <= KI_MAX_LANDMARKS_IN_GAME (512). X360 @0x824EE7D0, called by the
        // HACK_...SetActiveLandmarksByEventID body and (on console) the id-231 RecEvent
        // arm. Body: BrnGuiCache_wMap.cpp.
        struct SetActiveLandmarksEvent
        {
            u32 muNumLandmarks;                    // +0x00
            u16 maLandmarkIndices[512];            // +0x04 (KI_MAX_LANDMARKS_IN_GAME)
        };
        void HandleSetActiveLandmarksEvent(const SetActiveLandmarksEvent* lpEvent);

        // DWARF BrnGuiCache.h:1476 -- EXACT signature (`int32_t (uint32_t, float32_t, bool)`).
        // Re-latch the cache's active-landmark set for one event id at animation parameter
        // lfT, returning the resulting active-landmark count. X360 out-of-line, called by
        // PreRaceFlyByState::UpdateIconManager (`bl` @0x824C7C00) and CrashNavMap::UpdateEvent.
        // The PPC float-arg ABI is why the trailing bool is invisible in Hex-Rays: at the
        // call site r4 = GetEventID(), f1 = the clamped animation t (the float SKIPS its GPR
        // slot, so r5 is dead) and r6 = 0. The result is compared against the screen's
        // miPreviousIconCount, so it is the s32 count. DECLARATION-ONLY.
        s32 HACK_FindABetterPlaceForMe_SetActiveLandmarksByEventID(u32 luEventID, f32 lfT,
                                                                   bool lbFlag);

        // ====================================================================
        //  [wave J] The three internal workers RefreshMapState and the HACK above
        //  dispatch through. All bodied in GameSource/Gui/BrnGuiCache_wJ_01.cpp.
        // ====================================================================

        // @0x824EE7D0 -- consume a GuiEventSetActiveLandmarks: assert the list against the
        // 512 bound (BrnGuiCache.cpp:4067, non-gating), copy muNumLandmarks entries into
        // mau16ActiveLandmarks and store the count with a BYTE store into
        // muNumActiveLandmarks. The X360 reaches it BOTH from the RecEvent switch and
        // directly from the HACK worker above (`bl` @0x82507374), so it is a named method,
        // not a switch arm.
        void HandleSetActiveLandmarksEvent(const GuiEventSetActiveLandmarks* lpActiveLandmarksEvent);

        // @0x82506F28 -- build a GuiEventSetTracker from a raw landmark-index list and
        // publish it to mpGuiTracker. Asserts lpLandmarkIndices (BrnGuiCache.cpp:3913) and
        // the tracker pointer (BrnGuiCache.cpp:3932). Call sites: RefreshMapState's offline
        // arm, and the two RecEvent arms currently FLAG-deferred at BrnGuiCache.cpp:1215 /
        // :1496. The list is the DWARF type `const LandmarkIndex*` (BrnGuiCache.cpp:3811): the
        // parameter's class type is what makes ARTIST's register assignment come out (the u16*
        // spelling scored 85.2, the same instructions with the registers renumbered). Its
        // producers (maCheckpointLandmarks and the other landmark-index arrays) are still
        // spelled u16 in the committed layouts, so the call sites view them as LandmarkIndex
        // (same 2 bytes, same values).
        void UpdateTrackerInfo(const BrnGameState::LandmarkIndex* lpLandmarkIndices, u32 luNumLandmarks);   // DWARF cpp:3811: uint32_t luNumLandmarks

        // @0x82507070 -- the ONLINE twin of UpdateTrackerInfo: same record, same publish,
        // but the landmark indices come from a round's SpecificGameModeEventInterface::Event
        // (Event::GetLandmark(i) for i in [0, GetNumLandmarks())) instead of a flat list.
        // Asserts lpEvent (BrnGuiCache.cpp:3947) and the tracker pointer
        // (BrnGuiCache.cpp:3967). DWARF declares it as the overload
        // `UpdateTrackerInfo(const ...::SpecificGameModeEventInterface::Event*)` (BrnGuiCache.h:1912,
        // definition cpp:3845); the X360 export of 0x82507070 is the unnamed `sub_82507070`.
        void UpdateTrackerInfo(
            const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpEvent);

        // DWARF BrnGuiCache.h:780 -- the map-icon manager SetMapIconManager latched.
        // X360-INLINED at every call site (`lwz r11, 0x4060(cache)`, e.g.
        // PreRaceFlyByState::OnEnter @0x824C679C, CrashNavMap::ResetIconManager).
        MapIconManager* GetMapIconManager() const                { return mpMapIconManager; }

        // DWARF BrnGuiCache.h:987 / :990 -- the current event's id and its junction id.
        // X360-INLINED as far-member word loads (`lwzx r4, cache, 0x9E5C` /
        // `lwzx r11, cache, 0x9E60`, PreRaceFlyByState::UpdateIconManager @0x824C7BDC /
        // @0x824C7C8C; SetupComponents and the five Set*Description workers read the
        // event id the same way).
        u32 GetEventID() const                                   { return muEventID; }
        u32 GetJunctionID() const                                { return muJunctionID; }

        // DWARF BrnGuiCache.h:1215 (member mbIsPreRaceFlyByActive, DWARF h:569). The
        // fly-by-active gate. X360-INLINED as a far-member byte store: OnEnter
        // @0x824C6718 stores 1 and OnLeave @0x824C6BC4 stores 0 (`stbx r, cache, 0xA015`).
        void SetPreRaceFlyByActive(bool lbActive)                { mbIsPreRaceFlyByActive = lbActive; }
        // The DWARF getter of that pair. Its one recovered reader is InGame::PauseAllowed
        // @0x824B8DF8 (`lbz cache+0xA015`, set == pausing NOT allowed) -- issue #29.
        bool IsPreRaceFlyByActive() const                        { return mbIsPreRaceFlyByActive; }

        // DWARF BrnGuiCache.h:1122 -- EXACT signature (`float32_t (ECurrentMedalTargetTime)`,
        // declared NON-const there). The per-medal score target for the current event.
        // X360-INLINED as `ori r9, 0x9F34` + `lfsx` at PreRaceFlyByState::
        // SetRoadRageDescription @0x824C70C0 and ::SetFreestyleDescription @0x824C727C
        // (both with the constant GOLD index 0). The value is a FLOAT: those two callers
        // convert it with `fctiwz`/`stfiwx` before handing it to SPrintf's "%d", which is
        // why the printed target looks like an integer at the call site.
        f32 GetRequiredScoreForMedal(BrnGameState::ECurrentMedalTargetTime leMedal)
        {
            return mafTargetScores[leMedal];
        }

        // ADDITIVE GROW (BrnCrashNavMap wave J): the local player's car id. X360-INLINED as
        // an 8-byte far-member load (`ld r11, 0x4AF0(cache)` @0x824CBCB0) in CrashNavMap::
        // UpdateIconManager, which copies it into the screen's mHoveringRivalId when the map
        // cursor snaps onto the local-player icon. FLAG: consumer-named -- only the WIDTH
        // (8 bytes), the OFFSET (+0x4AF0) and that one use are measured; no DWARF member row
        // can be pinned to this X360 offset.
        CgsID GetLocalPlayerCarId() const                        { return mGuiPlayerInfo.mSelectedCarId; }

        // The ORIGINAL car id twin (see the +0x4AF8 carve note; FBurnMainHudState case 311's
        // `ld r5, 0x4AF8(cache)` is the attested whole-CgsID read this accessor names).
        CgsID GetLocalPlayerOriginalCarId() const                { return mGuiPlayerInfo.mOriginalCarId; }

        // ARTIST 0x825062C0; DecFIGS BrnGuiCache.h:623.
        CgsID GetOriginalCarId(CgsID lCarId);

        // The district-marker source words (the +0x4FA0 carve): the X360 state reads the
        // three words raw off the cache (@0x8247B660 post-loop); these are the named PC
        // faces of those reads. The write-back goes through RecEvent(169).
        // DWARF BrnGuiCache.h:746, header-inline: the cached record by value (ARTIST 0x8247FE6C..0x8247FE88 copies its
        // three words straight out of the cache).
        GuiEventChangeDistrict GetDistrictEvent() const          { return mCachedDistrictEvent; }
        s32  GetChangeDistrictCounty() const                     { return mCachedDistrictEvent.mNewWorldRegion.GetCounty(); }
        s32  GetChangeDistrictDistrict() const                   { return mCachedDistrictEvent.mNewWorldRegion.GetDistrict(); }
        bool IsChangeDistrictConsumed() const                    { return mCachedDistrictEvent.mbProcessed; }

        // ADDITIVE GROW (BrnCrashNavMap wave J): the gate byte for the friend-selected
        // road-rule score prompts. X360-INLINED as a BYTE load (`lbz r11, 0x4B50(cache)` at
        // BOTH read sites, @0x824B6A50 and @0x824B6B3C, in CrashNavMap::UpdateButtonPrompts);
        // ANDed with CrashNavPanel::IsRoadRuleFriendSelected() it picks prompt state 11 over
        // state 9. FLAG: consumer-named -- the producer side is not reconstructed. (The byte
        // width is what makes this carve safe: an `lwz` here would have spanned
        // mbOnlineMatchRanked/mbOnlineMatchUnranked/mbOnlineStartPending at +0x4B51..53.)
        bool AreRoadRuleFriendScoresAvailable() const            { return mbRoadRuleFriendScoresAvailable; }

    private:
        // The HUD-message analyzer reads a handful of consumer-carved snapshot members
        // directly by name (mfTimeStep via GetTimeStep(), mbGameplayHudActive, the +0x4930 pending
        // cluster, miGameFlowState, miLastStuntScore): the X360 inlines the raw loads at
        // its Update / HandleWreckedEvent sites and the PS3 DWARF has no accessor rows
        // for these X360-only offsets, so friendship -- not a fabricated accessor
        // surface -- is the honest exposure. (HudMessageAnalyzer wave-C keystone.)
        friend class MapIconManager; // ARTIST map icon reads of landmark lists.
        friend struct HudMessageAnalyzer;
        friend class GuiModule; // ARTIST82527A58 reads/writes the original cache members inline.
        friend struct GuiCacheDebugComponent; // owns typed helper snapshot access

        // Same exposure rule for the online game-room screen (wave-H keystone): the
        // X360 inlines its raw loads/stores of the freeburn gate bytes (+0x4B57..5A),
        // the disconnect/invite bytes (+0x4B40/+0x4B4E/+0x4B4F/+0x4B53), the params
        // mirror (+0xA800..+0xA9DF memcpy target + field reads), the lobby mirror rows
        // (+0xB640), the host byte (+0xB864) and the world-camera vector (+0x4AE0) --
        // no DWARF accessor rows exist for these.
        friend struct OnlineGameRoomPlayerInfo;

        // Same exposure rule again for the create-match / game-options screen and the
        // sign-in screen (wave I): the X360 inlines their raw loads and stores of the
        // ranked/unranked and online-start bytes (+0x4B51..53), the game-mode options
        // storage, the options-changed byte (+0xA9E0) and the junkyard car-unlock byte
        // (+0x4B74). No DWARF accessor rows exist for these X360-only offsets.
        friend struct OnlineGameOptions;
        friend struct CrashNavEnterOnlineBase;

        // Same exposure rule once more for the online custom-match search screen (wave J):
        // ShowInitialScreen, HandleControllerInputSelectParams, HandleGuiCacheEvent and the
        // three back-out arms all read mbOnlineMatchRanked (+0x4B51, `lbz r11, 0x4B51(r30)`
        // @0x82497D38) and mbOnlineMatchUnranked (+0x4B52, @0x82497D50) as raw inlined byte
        // loads. The cluster has setters but NO getters in the DWARF, so friendship -- not a
        // fabricated accessor pair -- is the honest exposure. (Its IsOnlineStartPending /
        // SetOnlineStartPending / IsOnlineStartInProgress uses go through the public
        // accessors above.)
        friend struct OnlineCustomMatch;
        friend class BrnGui::FriendsListComponent;   // [friends wave]
        // The online loading and game-options-summary screens hand the params mirror
        // (+0xA800) to the route info as an inlined address.
        friend struct OnlineLoading;
        friend struct OnlineGameOptionsSummary;
        // ARTIST route state inlines the same options mirror and round-count reads.
        friend struct OnlineSelectRoute;
        // ARTIST POST_ON_IR reads the original round and lobby snapshots inline.
        friend struct OnlineInstantResultsState;

        // [gateui] Same exposure rule for the HUD-message DIRECTOR: its
        // CheckMessageIsAvailable @0x824F2B28 inlines exactly two raw loads off the cache --
        // the game-mode word (`lwz r30, 0x9E58(r9)`, which picks the offline vs online
        // availability bit) and the game-flow state (`lwz r12, 0x4B30(r9)`, the "is the player
        // crashed" test). meGameModeType does have a public GetGameMode() accessor, but
        // miGameFlowState is one of the X360-only consumer-carved words with no DWARF
        // accessor row -- the same situation, and the same answer, as the analyzer above.
        friend struct HudMessageDirector;
        friend struct SatNavDebugComponent; // the zoom readout reads miPlayerSpeedMph inline.
        friend struct CrashedHudState; // ARTIST crash-state read at cache +0x4B30.
        friend struct CrashedStuntHudState; // ARTIST last combo score/multiplier at +0x9FD4/+0x9FD8.

        // [stunt-readout wave A8 2026-08-27] Same exposure rule once more for the in-race
        // event-info HUD component: UpdateStuntAttack @0x82429C08 inlines FIVE raw loads
        // off the cache that have no DWARF accessor row -- the id-428 stunt block
        // muCurrentStunts (`lwzx r11, r23, 0xAC64` @0x8242A628, tested & 0x100),
        // muAllStunts (`lwzx` @0x8242A6A8, tested & 0x4000), mfComboWarningTimeActive
        // (`lfsx f0, r23, 0xAC6C` @0x8242A04C -- a FLOAT truncated by fctiwz),
        // mbComboWarningActive (`lbzx r11, r23, 0xAC70` @0x8242A028) and the
        // maStuntToDisplay terminator walk (@0x8242A548, the GetNumberOfStuntsToDisplay()
        // the sibling GetStuntToDisplay @0x8240F770 also inlines and names in its own
        // assert text). The scored/timed members it reads DO have accessors and go through
        // them (GetTargetScoreInEvent / GetCurrentScoreInEvent / GetCurrentTimeInEvent /
        // GetCurrentComboInEvent / GetMultiplierInEvent / GetStuntToDisplay / GetTime).
        friend class BrnGui::EventInfoComponent;
        friend struct RaceMainHudState;

        // Same exposure rule for the replay screens: they inline raw loads and stores of the
        // replay slot cursor (+0x13B9C), the slot table (+0x13BA0), the status-interface
        // flags (+0x13BBC) and the replay option bytes (+0x141D4..+0x141DE), and for the
        // online team-selection screen's lobby mirror rows (+0xB640). No debug-info accessor
        // rows exist for these console-only offsets.
        friend struct ReplayClips;
        friend struct ReplayClipsOnline;
        friend struct ReplayOptions;
        friend struct ReplayIntro;
        friend struct ReplayCredits;
        friend struct OnlineTeamSelection;

        // ===================================================================
        //  DATA LAYOUT -- named anchors at asm-proven `this+offset`, gaps
        //  reserved with explicit padding (AGENTS.md "LAYOUT RECOVERY WITH
        //  PADDING"). Member NAMES/TYPES from DecFIGS DWARF (BrnGuiCache.h);
        //  every offset in a trailing comment is X360-attested. Only the members
        //  the recovered accessors touch are named; the object is a large plain
        //  aggregate (no vptr) so the first member sits at offset 0.
        // ===================================================================
        // The cache leads with the embedded per-frame GuiEventTimeInfo pair
        // (CgsGuiEventTypeDefs.h: mfTimeDelta @+0, mfTimeNow @+4). GetTimeStep reads
        // the delta word, GetTime the now stamp. (HudMessageAnalyzer::Update
        // @0x82525FC0 accumulates the same leading delta word into its message timers.)
        CgsGui::GuiEventTimeInfo mTimeInfo;              // +0x0000 (0)     DWARF h:1644: GetTimeStep (the frame delta) / GetTime (!= -FLT_MAX)
        // +0x0008..+0x405B -- the embedded resource/component watcher fills this span
        // (X360: the GuiCache::EnsureResource* forwarders @0x824FEB50/58 are
        // `addi r3,r3,8` + tail-branch into the helper; the ctor's -1 store at +0x0ED8
        // is the helper's own CgsArray sentinel). Widens on x64; access by name.
        StateLoadingHelper mStateLoadingHelper;          // +0x0008 (spans ..+0x4053 on X360)
        // ADDITIVE CARVE (OnlineGameRoomPlayerInfo keystone, wave H): the sat-nav GUI
        // tracker pointer. X360 +0x4054 (16468) -- the "mpGuiCache->GetGuiTracker()"
        // assert + GuiTracker::ClearTracker(*(cache+0x4054)) in the screen's
        // HandleGuiCacheEvent @0x824A3F60 region.
        // ⭐ 2026-09-07: Construct above is now its WRITER (`stw r25, 0x4054(r31)`
        // @0x82505934), which is what makes GetGuiTracker() return a live object.
        GuiTracker*               mpGuiTracker;          // +0x4054 (16468)
        // ⭐ CARVED 2026-09-07 out of the old mPad_4058 "unclaimed word", and NAMED BY THE
        // CONSOLE, not by a consumer: GuiCache::RecEvent @0x8250DDF0's case-126 arm asserts
        // "lpSystemUserProfileEvent->mpSystemUserProfile" (BrnGuiCache.cpp:0xB22) and then
        // `stw r11, 0x4058(r31)` @0x82510D9C -- the same word Construct's second argument
        // lands in (`stw r24, 0x4058(r31)` @0x8250593C, guarded by the "lpSystemUserProfile"
        // assert at BrnGuiCache.cpp:0x4CB).
        // ⚠️ The console's own Construct writes this word TWICE -- the argument at
        // @0x8250593C and then plain 0 at @0x82506058, in the far-member reset run just
        // before the `stfs f31, 0(r31)` that clears mfTimeStep (r31 is reloaded from the
        // saved `this` at @0x82505F9C, r30 is 0 for the whole body, so both stores are real
        // and both target this member). Construct therefore LEAVES IT NULL; the live binding
        // arrives with GUI event 126. Reproduced as-is below rather than "corrected" --
        // see the note in GuiCache::Construct.
        CgsGui::SystemUserProfile* mpSystemUserProfile;  // +0x4058 (16472)
        BrnProgression::Profile*  mpProfile;             // +0x405C (16476) OdometerComponent::Construct @0x82415088 (mpGuiCache+0x405C); DetermineCarUnlockPending source
        MapIconManager*           mpMapIconManager;      // +0x4060 (16480) SetMapIconManager @0x824EC3C8 (v3[4120]=a2)
        WorldDataController*      mpWorldDataController;  // +0x4064 (16484)
        const BurnoutSkillsManager* mpSkillsManager;      // +0x4068 (16488) DWARF h:1632 (PlayerPositionSingle::RenderValue @0x824223FC)
        FreeburnChallengeManager* mpChallengeManager;    // +0x406C (16492)
        // [gateui r2] both pointers are `const` in the DWARF (h:1674/:1677) and both
        // getters already returned const; the setters above are the only writers.
        const BrnResource::HudMessageController* mpHudMessageController; // +0x4070 (16496)
        const HudMessageDirector* mpHudMessageDirector;   // +0x4074 (16500)
        const BrnResource::PopupController* mpPopupController; // +0x4078 (16504) SetPopupController
        // ADDITIVE CARVE (HudMessageAnalyzer keystone): the gameplay-HUD gate byte the
        // analyzer's Update checks before firing crash/challenge/trophy/player-left
        // messages (lbz mpGuiCache+0x407C, X360 @0x82527668/0x825276B0/...). FLAG:
        // consumer-named.
        bool mbGameplayHudActive;                        // +0x407C (16508)
        u8  mPad_407D[0x4080 - 0x407D];                  // +0x407D..+0x407F (alignment tail)

        // ⭐ [gateui r4] CE-4: THE IN-GAME MESSAGE QUEUE'S REAL HOME, replacing the round-2
        // "pending-status cluster" carve (miPendingEventStatusA/B @+0x4930/+0x4934 and
        // mu64PendingEventPayload @+0x4938) that ALIASED three of its members.
        //
        // PROOF, from the X360 asm of HudMessageAnalyzer::Update @0x82525FC0, the wire-id
        // 291/320 arm (0x82526B08..0x82526B44) -- the console forms the queue base ITSELF:
        //     0x82526B08  lwz   r11, 4(r31)          ; mpGuiCache
        //     0x82526B0C  addi  r11, r11, 0x4080     ; == 16512 == &mInGameMessagesQueue
        //     0x82526B10  lwz   r10, 0x8B0(r11)      ; maeMessageState[0]   (16512+2224 = 18736)
        //     0x82526B14  std   r25, 0x8B8(r11)      ; muCurrentEventEndTime = 0  (r25 is
        //                                            ;   `li r25, 0` @0x82525FE0)
        //     0x82526B28  stw   r25, 0x8B0(r11)      ; maeMessageState[0] = 0, if it was 1 or 2
        //     0x82526B2C  lwz   r10, 0x8B4(r11)      ; maeMessageState[1]   (16512+2228 = 18740)
        //     0x82526B40  stw   r25, 0x8B4(r11)      ; maeMessageState[1] = 0, if it was 1 or 2
        // 0x8B0 / 0x8B4 / 0x8B8 are exactly maeMessageState[0], maeMessageState[1] and
        // muCurrentEventEndTime (BrnInGameMessagesComponent.h). So the "unrecovered
        // producer-side semantics" the carve's FLAG admitted to are simply the message
        // component's own slot machine, and the arm means "cancel any WAITING/TRANSIN slot
        // and drop the live expiry".
        //
        // The console binds it into the component from BrnFBurnMainHudState::OnEnter
        // @0x8247B0E8 with the same base -- `SetInGameMessagesQueue(cache + 16512)` -- which
        // is what makes the two views one object.
        //
        // Host width: BrnResource::HudMessageEvent is POINTER-FREE (CgsID + s32/f32 + char
        // arrays + HudMessageParameter), so sizeof is the console's 0x458 on x64 too and the
        // whole queue is exactly 0x8C8 bytes here as well -- the one place in this header
        // where a console span survives the widening intact. Access stays BY NAME regardless.
        InGameMessagesQueue mInGameMessagesQueue;        // +0x4080 (16512), spans ..+0x4947
        // Native+0x4948: count plus100 pointers (404B there). Host width
        // follows the canonical record; later fields are still reached by name.
        GuiPFXHookEnumeration mPFXHookEnumeration;
        u8 mPad_4ADC[4];                                // original trailing gap
        GuiPlayerInfo mGuiPlayerInfo;                   // +0x4AE0..+0x4B2F
        // ADDITIVE CARVE (HudMessageAnalyzer keystone): the game-flow state word the
        // analyzer's Update gates its trigger passes on (lwz mpGuiCache+0x4B30; fire
        // only when it holds 1 or 3, treat -1 as invalid). FLAG: consumer-named -- the
        // enum home is unrecovered (values observed: -1 / 1 / 3).
        s32  miGameFlowState;                             // +0x4B30 (19248)
        // ADDITIVE CARVE (RecEvent case 132, @0x8250F5B0): the byte the game-flow-state
        // change clears when the NEW state is 1 or 3 (stb r10==0 +0x4B34, gated on the
        // cmpwi 1/3 pair). FLAG: producer-named -- the consumer side is unrecovered.
        u8   mu8GameFlowByte_4B34;                        // +0x4B34 (19252)
        u8   mPad_4B35[0x3];                              // +0x4B35..+0x4B37
        // ADDITIVE CARVE ([tut-ticker] wave, 2026-08-24): the active-controller index the
        // in-game ticker reads. X360-attested at BOTH InGameMessageRenderer read sites
        // (Update @0x82446F30 and RecvEvent case 505: `mbGamePausedForDisconnect =
        // (*(cache + 19256) == -1)`) -- -1 == no active controller == "reconnect controller"
        // ticker mode. FLAG: consumer-named (producer side unrecovered; reads 0 on this
        // build, i.e. controller present).
        s32  miActiveControllerIndex;                     // +0x4B38 (19256)
        // RecEvent case 322 (GuiEventStopMode) stores the record's +0x04 word here (`lwz r11, 4(rec) ;
        // stw r11, 0x4B3C(this)` @0x82510150), and that word is the bridge's copy of
        // StopModeAction+0x0C == ModeManager::miNumUnsucessfulGameModeAttempts (BrnModeManager_Start
        // .cpp, SendModeStopMessages). DWARF h:1655 names the member miConsecutiveLosses (its accessor
        // GetNumConsecutiveLosses is h:1004); it sits right before meLastDisconnectedError (h:1657) as here.
        s32  miConsecutiveLosses;                         // +0x4B3C (19260) RecEvent 322 <- GuiEventStopMode+0x04
        // ADDITIVE CARVE (BrnCarSelectMain wave G): the last server-interface error word the
        // disconnect popup shows. DWARF h:1657 `CgsNetwork::EServerInterfaceError
        // meLastDisconnectedError` (order fit: right after miConsecutiveLosses in the DWARF
        // member run that lands this cluster); X360-attested by CarSelectMain::
        // ProcesssIncomingEvents' event-44 inline @0x824D769C (stw mpGuiCache+0x4B40 --
        // the DWARF SetDoDisconnectPopup(const CgsModule::Event*) body) and read by
        // InGame::Update's cache latch (GetDoDisconnectPopupError, then cleared through
        // SetDoDisconnectPopup(0)). Raw s32 per
        // this boundary header's enum convention (see GetCurrentGameModeType).
        s32  meLastDisconnectedError;                     // +0x4B40 (19264) 0 == none
        f32  mfAspectRatio;                               // +0x4B44, DWARF h:1661 (Construct 0x82505A48 stores 0.0f)
        bool mbIsGamePaused;                             // +0x4B48; DecFIGS h:1659, ARTIST825295E0.
        // ADDITIVE CARVE (pause wave, 2026-08-28) from the TAIL of the former
        // mPad_4B44[6] -- the cache's HIGH-DEFINITION byte. Five consumers read it, all
        // with the far-member `lbz +0x4B49` idiom, and all of them pick between an HD and
        // an SD layout constant: MainMapComponent::Construct @0x8245E5D4,
        // BootLegal::Update @0x824778D8, CrashNavDriverDetails::UpdateWFInit @0x824BFEB8
        // (HD -> KV2_LICENSE_POSITION, SD -> KV2_LICENSE_POSITION_SD),
        // CrashNavMapMain::HandleCrashNavInputPressed @0x824CCC74 and
        // RoadSignIconManager::Update @0x82517014. BrnMainMap.cpp:168 asked for exactly
        // this carve by name; it is made here so that its FLAG boundary can retire.
        // No member is shifted (5 + 1 == 6). Consumer-named. The WRITER is GuiModule::Construct
        // @0x82518A24 (`*(gm + 1024649) = a6`, a gm-relative store the +0x4B49 grep could not
        // see): the video-mode HD bool. Written on this build since 2026-09-07 (issue #11);
        // before that it read 0 == SD everywhere.
        bool mbIsHighDef;                                // +0x4B49 (19273)
        bool mbInEventColouringGate;                     // +0x4B4A (19274) RoadRuleComponent::ShouldUseInEventColouring gate byte
        bool mbInShortcut;                               // +0x4B4B, GUI380
        // ADDITIVE GROW (BrnOnlinePlay TU): the online-play main-menu invite / online-start flag
        // cluster the online-play state reads/writes (X360 far bytes GuiCache+0x4B4C..+0x4B53).
        // Carved from the former mPad_4B4B WITHOUT shifting any following member. Names are inferred
        // from the OnlinePlay consumer; FLAG: consumer-named (no standalone DWARF for these bytes).
        bool mbOnlineStartInProgress;                    // +0x4B4C (19276) HandleControllerInputMainMenu confirm gate
        bool mbInviteInProgress;                         // +0x4B4D (19277) HandleGuiCacheEvent source
        // ADDITIVE CARVE (BrnCarSelectMain wave G): "this game start was driven by a
        // drop-in player join" gate. DWARF h:1666 mbIsStartingGameDueToPlayerJoin (the
        // bool run mbIsPreparingForInvite(h:1665)/THIS/mbIsPerformInviteReceived(h:1667)
        // brackets this byte; InGame::Update reads it at +0x4B4E too). Attested by
        // CarSelectMain::ProcesssIncomingEvents' event-93 gate @0x824D7784 (lbz
        // mpGuiCache+0x4B4E: blocks the ENTER_GAME state event while set).
        bool mbIsStartingGameDueToPlayerJoin;            // +0x4B4E (19278)
        bool mbPerformingInvite;                         // +0x4B4F (19279) HandleGuiCacheEvent source
        // MERGE RECONCILED (issue #29 wave, 2026-09-15): an earlier wave ALSO carved a
        // "mbIsLoadingScreenVisible" at this byte, on a DecFIGS claim. The DWARF places
        // mbIsLoadingScreenVisible at h:1895, immediately before mfDistanceDrivenInCurrentCar
        // (h:1898 == X360 +0x13B94), i.e. at +0x13B90 -- where InGame::PauseAllowed
        // @0x824B8DF8 and InGame::HandleControllerInput read it. The duplicate is gone; the
        // one reader of +0x4B4F outside the online flow, BootProfile::OnLeave @0x824784F8
        // (`lbz r11, 0x4B4F(r11)` @0x824785C0), now reads this member by its OnlinePlay name.
        // ADDITIVE CARVE (BrnCrashNavMap wave J): the friend-selected road-rule score gate.
        // X360-attested as an `lbz` at BOTH read sites in CrashNavMap::UpdateButtonPrompts
        // (@0x824B6A50 / @0x824B6B3C) -- a BYTE, so this carve stops short of
        // mbOnlineMatchRanked @+0x4B51. FLAG: consumer-named (producer side unrecovered).
        bool mbRoadRuleFriendScoresAvailable;             // +0x4B50 (19280)
        bool mbOnlineMatchRanked;                        // +0x4B51 (19281) SelectOnlineMenuOption
        bool mbOnlineMatchUnranked;                      // +0x4B52 (19282) SelectOnlineMenuOption
        bool mbOnlineStartPending;                       // +0x4B53 (19283) SelectOnlineMenuOption (cleared)
        // ADDITIVE CARVE (boost-bar wave): the three per-frame "gameplay HUD data ready" bytes
        // the BoostBarRenderer::Update gate reads as a trio (X360 @0x82451CA4: lbz 0x4B54 &&
        // 0x4B56 && 0x4B58; FriendsListComponent::HandleControllerInput reads the same three).
        // PRODUCERS: +0x4B54 is published each frame by the console GuiModule::Update as
        // `(lUpdateSet & 8) != 0` (PS3 0x5A7C6C stores the equivalent cache+0x4AE6); the other
        // two bytes' producers are not yet recovered (FLAG: consumer-named). GuiCache::Construct
        // @0x82505AB8-D8 zeroes all three.
        bool mbGameplayUpdateActive;                     // +0x4B54 (19284) update-set bit 8
        bool mbIsAllowingSignInOutEvents;                // +0x4B55 (DecFIGS h:1673)
        bool mbGameplayHudReadyB;                        // +0x4B56 (19286) FLAG consumer-named
        // ADDITIVE CARVE (OnlineGameRoomPlayerInfo keystone, wave H): the free-burn
        // input gate bytes the game-room screen reads (lbz, X360-attested widths).
        // FLAG: consumer-named -- producer-side semantics unrecovered.
        bool mbFreeBurnMenuLocked;                       // +0x4B57 (19287) blocks pause/map entry from freeburn (HandleControllerInputFreeBurnSubState)
        bool mbGameplayHudReadyC;                        // +0x4B58 (19288) FLAG consumer-named (see +0x4B54)
        bool mbFreeBurnInputDisabled;                    // +0x4B59 (19289) gates ALL freeburn controller handling
        bool mbOnlineEventCompleted;                     // +0x4B5A (19290) set when the online event ends; HandleGuiCacheEvent consumes it (ClearTracker + "TO_ST_POST" when meGameModeType==16), then clears it
        bool mbImageExportInProgress;                    // +0x4B5B (19291) cleared by ImageGalleryState::HandleOverlayComplete when the export overlay closes
        // ADDITIVE CARVE ([stuntrace wS2] wave, 2026-08-27) from the HEAD of the former
        // mPad_4B5B[0x15] -- the payback "award available" trio RaceMainHudState::UpdateWFInit
        // @0x82480200 reads as one group (asm @0x824805FC..0x82480620):
        //     lbz r10, 0x4B64(r11)   ; the gate -- nothing shown while clear
        //     lwz r4,  0x4B5C(r11)   ; -> ShowAvailableInstantly arg 1 (payback type; 3 is skipped)
        //     lwz r5,  0x4B60(r11)   ; -> ShowAvailableInstantly arg 2 (victim ARCI)
        // Widths are the asm's (two `lwz`, one `lbz`). The two words are spelled s32 per this
        // boundary header's enum convention (the real homes are BrnNetwork::EPaybackType and
        // ::EActiveRaceCarIndex, both in headers this one deliberately does not pull in).
        // No member is shifted (1 + 4 + 4 + 1 + 11 == 0x15). FLAG: consumer-named -- the
        // producer side is unrecovered (all three read 0 on this build, i.e. no payback).
        s32  mePaybackAvailableType;                     // +0x4B5C (19292) BrnNetwork::EPaybackType
        s32  mePaybackVictimRaceCarIndex;                // +0x4B60 (19296) ::EActiveRaceCarIndex
        bool mbPaybackAvailable;                         // +0x4B64 (19300)
        u8   mPad_4B65[3];                              // +0x4B65..+0x4B67
        // ARTIST RecEvent event 73 stores its 8-byte GuiCarUnlockNewCarEvent CgsID here;
        // event 74 clears it. No original X360 member name is attested.
        CgsID mCarUnlockNewCarId;                       // +0x4B68..+0x4B6F
        // DecFIGS BrnGuiCache.h:1687, ARTIST loads GuiCache +0x4B70.
        BrnGameState::GameStateModuleIO::ECarSelectType meCarSelectType;
        // ADDITIVE CARVE (CrashNavEnterOnlineBase::HandleEnteringJunkyard @0x824CB070,
        // lbz mpGuiCache+0x4B74 == 1 -> "TO_CUNLOCK" else "TO_CSELECT"). ARTIST
        // GuiCache::Construct clears it; RecEvent event 73 (NewCarUnlockedAction) sets it
        // while storing the car ID at +0x4B68, and event 74 (CarUnlockEndAction) clears it.
        // The C++ name is descriptive; no original X360 member name is attested.
        bool mbJunkyardCarUnlockPending;                 // +0x4B74 (19316)
        // ADDITIVE GROW (BrnGuiCache DetermineCarUnlockPending @0x824EC678): the two car-unlock
        // pending flag bytes (Hex-Rays field_4B75 / field_4B76). FLAG: consumer-named.
        bool mbCarUnlockPending;                         // +0x4B75 (19317) set 1 when an un-shown unlocked car remains
        bool mbCarUnlockDetermined;                      // +0x4B76 (19318) set 1 on entry (determination has run)
        // ADDITIVE CARVE (results-screen wave 2026-08-29) of the single byte that WAS
        // mPad_4B77. Two X360 sites in InstantResultsState read it, both as `lbz` on
        // mpGuiCache + 0x4B77, and both use it the same way: SelectSubstates @0x824D59D0
        // skips raising the RESULTS / RESULTS_TWO / TAKE_PHOTO / RANK_UP_LICENSE sub-states
        // when it is set, and WillShowCredits @0x824C5C38 returns false early on it. So the
        // byte suppresses the post-event presentation.
        // ⚠️ FLAG: CONSUMER-NAMED, exactly like mbJunkyardCarUnlockPending / mbCarUnlockPending
        // above. The producer that writes it is not recovered, so this name records only what
        // the two readers do with it. No member is shifted (1 == 0x4B78 - 0x4B77).
        bool mbSuppressPostEventPresentation;            // +0x4B77 (19319)
        // ⭐⭐ ADDITIVE CARVE ([profile-save] wave, 2026-08-27) out of the head of the former
        // mPad_4B77 run -- THE POST-TITLE INTRO-VIDEO GATE. Three X360 sites pin it, and
        // together they are the console's own "a returning player does not watch the intro
        // again" rule:
        //   GuiCache::Construct              @0x82505860  `stb r11(1), 0x4B78(r31)` @0x82505AF0
        //                                                 -- default 1: a cold cache plays it.
        //   ProfileManager::ReportTaskCompleted @0x82513EC0 `stb r11, 0x4B78(r9)` @0x82514024,
        //                                                 the PROFILE_LOADED arm's last store:
        //                                                 `*(cache + 19320) = *(profile + 118033)`
        //                                                 == BrnProgression::Profile::mbIsNewProfile.
        //   PostTitleScreenLoad::Update      @0x8247E2B8  `lbz r11, 0x4B78(r11)` @0x8247E408
        //                                                 -- set == play "intro", clear == post
        //                                                 phase-complete (70) immediately.
        // No shift: one byte carved from a five-byte pad, four bytes of pad left behind.
        bool mbIsNewProfile;                             // +0x4B78 (19320), DWARF h:1694 (the tree's earlier name was consumer-derived)
        u8   mPad_4B79[0x4B7C - 0x4B79];                 // +0x4B79..+0x4B7B
        // ADDITIVE CARVE (A9 mode-type arm, 2026-08-27) from the head of the former
        // mPad_4B77 -- an 8-word run, zeroed at both of its recovered writers:
        //   GuiCache::Construct @0x82505DD8..0x82505DF4 walks `r11 = this + 0x4B7C`, storing
        //   zero to `0(r11)` AND to `0x5594(r11)` (== the twin run at +0xA110) eight times,
        //   `addi r11, r11, 4` per step -- so both runs are 8 x s32.
        //   GuiCache::RecEvent case 93 @0x8250E9B8..0x8250E9C8 re-zeroes this one alone
        //   (`addi r11, r31, 0x4B7C`, `mtctr 8`, `stw ; addi r11,r11,4 ; bdnz`).
        // FLAG: NAME INFERRED. There is no recovered READER anywhere in the exports, no DWARF
        // row, and no accessor; what is attested is the base, the stride, the count and the
        // reset. Named as a per-active-race-car lane run because it is 8 words wide and is
        // reset on mode start, the shape every other 8-lane table on this class has.
        // No member is shifted (5 + 32 + 1024 == 0x4F9C - 0x4B77).
        s32  maiCheckpointReached[8];                    // +0x4B7C (19324), DWARF h:1699 (the tree's earlier name was inferred)
        u16 maTargetLandmarkIndices[512];                 // +0x4B9C, DecFIGS; ARTIST IsTrackedIcon/IsActiveLandmark
        // ADDITIVE CARVE (E1 event-status wave 2026-08-26) from the TAIL of the former
        // mPad_4B77 -- the count of remaining checkpoints the id-492 GuiEventCurrentStatus
        // record carries. X360 GuiCache::RecEvent case 112 @0x82510540/0x82510558:
        // `lwz r11, 0x34(r30) ; ... ; stw r11, 0x4F9C(r31)`, then the SAME word is reloaded
        // as the bound of the landmark-tracker fill loop (@0x82510590) and passed as the
        // third argument to GuiCache::UpdateTrackerInfo (@0x825105F8). The store is
        // UNCONDITIONAL, as is the landmark mapping loop. Only the tracker publish is
        // gated on mode 13 and a changed count (ARTIST 825105D4..10600).
        // No member is shifted (the pad simply loses its last 4 bytes).
        s32  miNumTargetLandmarks;                       // +0x4F9C (20380), DWARF h:1702
        // ADDITIVE CARVE (HUD H1 wave, 2026-08-25): the district-marker source words -- the
        // latest GUI-event-169 (GuiEventChangeDistrict) record, stored verbatim. Pinned as a
        // TRIO at three ends: GuiCache::Construct @0x82505860 seeds
        // `district := 18 (E_DISTRICT_INVALID); county := WorldRegion::DistrictToCounty(18);
        // consumed byte := 0`; GuiCache::RecEvent @0x8250DDF0 case 169 copies the record's
        // three words here; and FBurnMainHudState::UpdateRunning @0x8247B660's post-loop
        // reads all three, drives DistrictMarkerComponent::SetCounty/SetDistrict when the
        // consumed byte is clear (or the state's own refresh is armed and the district is
        // valid), then hands the record BACK through RecEvent(169) with the consumed byte
        // set. The console flag word's tested byte is its FIRST byte (BE `lbz` at +20392);
        // modelled as a leading u8 so the LE host tests the same authored byte.
        // DWARF BrnGuiCache.h:1704 `GuiEventChangeDistrict mCachedDistrictEvent`: the three words are the record's own
        // members (county +0x4FA0, district +0x4FA4, the consumed byte +0x4FA8).
        GuiEventChangeDistrict mCachedDistrictEvent;     // +0x4FA0 (20384), 12 bytes
        u8   maPad_4FAC[4];                              // +0x4FAC..+0x4FAF
        PresetRace maPresetRaces[6];                     // +0x4FB0, 120-byte canonical Race records (ARTIST8250E600)
        s32 miNumPresetRaces;                            // +0x5280 (21120) count of maPresetRaces (GetPresetRace bound)
        // [p0 map-event wave] ADDITIVE CARVE from the 2-byte pad -- the landmark the map
        // cursor is currently over. CrashNavMapEvent::HandleSelect reads this half-word and
        // passes it straight into GetLandmarkInfoFromIndex, which takes a LandmarkIndex BY
        // VALUE; the recovered outline names the read GuiCache::GetCurrentLandmarkIndex.
        // sizeof(LandmarkIndex) == 2, so no member moves.
        BrnGameState::LandmarkIndex mCurrentLandmarkIndex;   // +0x5284 (21124)
        // [gateui r3] ADDITIVE CARVE from the head of the former mPad_5284[9436] -- the count of
        // ACTIVE landmarks. Producer GuiCache::HandleSetActiveLandmarksEvent @0x824EE7D0 copies
        // the incoming list into the u16 array at +0x5288 (`addi r10, r30, 0x5288`, `sth`) and
        // stores the count with a BYTE store (`stb r11, 0x5286(r30)`) after asserting the source
        // list is <= 0x200 (512); GuiCache::Construct zeroes it. KEEP THIS `u8` -- the console
        // truncates a >255 list and that is the shipped behaviour, not a bug to widen away.
        // Consumer: HudMessageAnalyzer::HandleRaceCheckpointReached @0x8251B350.
        // NOT the same counter as muCheckpointsInEvent (+0x9FB8, GetCheckpointsInEvent
        // @0x8240F1C0) -- two different "checkpoint" counts on this class.
        // No member is shifted (2 + 1 + 9433 == 9436); the u16 array at +0x5288 stays padded.
        u8  muNumActiveLandmarks;                        // +0x5286 (21126)
        u8  mPad_5287[1];                                // +0x5287 (alignment byte before the array)
        // [wave J ADDITIVE CARVE from mPad_5287] the ACTIVE-landmark id table itself, the
        // array muNumActiveLandmarks above counts. Producer
        // GuiCache::HandleSetActiveLandmarksEvent @0x824EE7D0 (`addi r10, r30, 0x5288`, one
        // `sth` per entry, count `stb` at +0x5286); consumer
        // HudMessageAnalyzer::HandleRaceCheckpointReached @0x8251B350. Capacity 512 is the
        // producer's own bound (GuiEventSetActiveLandmarks::KU_MAX_LANDMARKS_IN_GAME) and it
        // lands EXACTLY on the next carved member: 0x5288 + 512*2 == 0x5688, leaving the 8
        // bytes to +0x568F that mSetUpAllEventStartsInterface's 16-byte alignment needs.
        // Spelled u16 (not LandmarkIndex) because the producer's stores are raw `sth` and
        // the whole table is a plain id run -- same call as maCheckpointLandmarks above.
        // No member is shifted (1 + 1024 + 8 == 0x409, the pad's former size).
        u16 mau16ActiveLandmarks[512];                   // +0x5288 (21128)
        u8  mPad_5688[8];                                // +0x5688..+0x568F
        // DWARF BrnGuiCache.h:1714 -- the cache's copy of the game state's
        // SetUpAllEventStartsInterface (X360 @0x5690, 175 x 0x30 + the count word == 0x20E0
        // bytes, the 0x20D0 offset every GetEventStartInfoFrom* reads). RecEvent case 203 assigns
        // it whole (ARTIST memcpys 0x20E0 bytes onto this+0x5690).
        GuiEventUpdateEventStarts mCachedEventStarts;    // +0x5690..+0x776F
        // 256-bit online finish-point set (4 doublewords), DWARF
        // `BitArray<256u> mEventsWithUniqueFinishPoints`. GetNumOnlineFinishPoints
        // @0x8241E7D8 loads each 64-bit word (ld @0x7770/0x7778/0x7780/0x7788), 64-bit
        // SWAR-popcounts it, and sums the four counts; HandleSpecificPreSetRacesEvent sets
        // its bits through SetBit (CgsBitArray.h:222 assert @0x824FEE94).
        CgsContainers::BitArray<256> mEventsWithUniqueFinishPoints;   // +0x7770 (30576)
        // [H3b ADDITIVE CARVE] the drive-through / junkyard sat-nav icon list + its count
        // (X360 GetDriveThroughOrJunkyardAtIndex @0x824FAC10: entries at cache+0x7790,
        // stride 0x30, count word at cache+0x8030 -- 46*0x30 + 4 == the old 2212-byte pad
        // EXACTLY; DWARF rows mDriveThroughInfo[46] / the count).
        GuiEventUpdateSatNav::SatNavIconInfo maDriveThroughInfo[46]; // +0x7790..+0x802F
        s32 miNumDriveThroughs;                          // +0x8030 (32816)
        // ADDITIVE CARVE (H3b): the sat-nav event filter pair the freeburn HUD's
        // UpdateSetupState reads (X360 @0x82480EA0: lwz cache+0x8034 / lbz cache+0x8038
        // -> FBurn +992/+996 and the Enable/DisableSatNavEventsFilter pick). DWARF
        // BrnGuiCache.h:455/:458 names them; the run ends exactly at miSatNavZoomLevel.
        s32 meSatNavEventFilter;                         // +0x8034 (32820) BrnProgression::RaceEventData::EModeType (spelled s32 -- the BrnGameEvents.h precedent)
        bool mbSatNavEventFilterEnabled;                 // +0x8038 (32824)
        u8  mPad_8039[3];                                // +0x8039..+0x803B
        s32 miSatNavZoomLevel;                           // +0x803C (32828) ZoomSatNavOut @0x82472FD0 (result[8207]); clamp [0,1], assert <= E_SAT_NAV_ZOOM_COUNT
        GuiEventSpecificPresetRaces mEvents;             // +0x8040 (32832) DWARF h:461; its Array count word at +0x9E54 (GetPresetEvent / GetNumPresetEvents read mEvents.mEvents)
        BrnGameState::GameStateModuleIO::EGameModeType meGameModeType; // +0x9E58 (40536) DWARF h:1729
        // ADDITIVE CARVE (wave J): the two ids the DWARF member run places IMMEDIATELY after
        // meGameModeType (DWARF BrnGuiCache.h:467 muEventID, :470 muJunctionID -- the order
        // is what pins them here), X360-attested as the far words read by
        // PreRaceFlyByState::UpdateIconManager (`lwzx r4, cache, 0x9E5C` @0x824C7BDC /
        // `lwzx r11, cache, 0x9E60` @0x824C7C8C). No member is shifted (4 + 4 + 116 == 124).
        u32 muEventID;                                   // +0x9E5C (40540) GetEventID
        u32 muJunctionID;                                // +0x9E60 (40544) GetJunctionID
        u8  mPad_9E64[4];                                // +0x9E64..+0x9E68
        // ADDITIVE CARVE (results-screen wave 2026-08-29): the 192 bytes at +0x9E68 are the
        // OFFLINE EVENT-RESULT RECORD, named here in place of what was mPad_9E64[116] +
        // miCtorSentinel_9ED8 + mPad_9EDC[36] + miCtorSentinel_9F00 + mPad_9F04[36] (4 + 192
        // == 4 + 116 + 4 + 36 + 4 + 36; no member below is shifted and sizeof is unchanged).
        //
        // ATTESTED BY THE CONSUMER, verbatim: InstantResultsState::HandleIncomingEvents
        // @0x824DBAD8 case 64 (the "GuiCache is ready" event) does
        //     memcpy(this + 0x2278, lpCache + 40552, 192)
        // -- 40552 == 0x9E68 and the length is 192, so base and extent are both read off the
        // instruction, not inferred.
        //
        // ⭐ AND THE CARVE IS SELF-CHECKING. The two -1 ctor sentinels this replaces sat at
        // +0x9ED8 and +0x9F00 -- i.e. at record-relative +112 and +152. The CONSUMER's own
        // constructor @0x825007F8/0x825007FC writes `stw -1` at 0x22E8 and 0x2310, which with
        // its copy based at 0x2278 is record-relative +112 and +152 EXACTLY. Two independent
        // reconstructions, two unrelated addresses, the same two slots -- which is what pins
        // the record's base here to the byte. (+112 is now expressible as
        // maCarsToUnlockFromSpecialEvent.miCount, so the first sentinel is a named field
        // rather than an anonymous marker; +152 keeps its "un-homed sub-array" status under
        // the name miCtorSentinel98, and BrnGuiCache_wB_12.cpp still writes both.)
        GuiEventOfflinePostEvent::OfflinePostEventData mOfflinePostEventData;  // +0x9E68 (40552)
        // ADDITIVE CARVE (E1 event-status wave 2026-08-26) from the TAIL of the former
        // mPad_9F04[40] -- the medal-target word that leads the event medal/time block.
        // X360-attested by GuiCache::RecEvent case 44 (GUI event 424, GuiEventScoreUpdate):
        // `lwz r11, 0(r30) ; ori r10, 0x9F28 ; stwx r11, r31, r10` @0x825107F8..0x82510800,
        // where the payload's +0x00 word is ScoringOutputInterface::meCurrentMedalTarget
        // (the producer's `lwz r9, 0xA9C(r27)` @0x823EEC5C). NAME is producer-derived; the
        // value home is BrnGameState::ECurrentMedalTargetTime, spelled s32 here per this
        // boundary header's enum convention (same as meSatNavEventFilter/meCarSelectType).
        // No member is shifted (36 + 4 == 40); the pair it leads (mfEventTime/mfTargetTime)
        // is written by the SAME RecEvent arm, gated on the payload's mbTimerActive byte.
        s32 meCurrentMedalTarget;                        // +0x9F28 (40744)
        f32 mfEventTime;                                 // +0x9F2C (40748)
        f32 mfTargetTime;                                // +0x9F30 (40752)
        // ADDITIVE CARVE (wave J): the per-medal score targets the pad comment already
        // labelled. DWARF BrnGuiCache.h:485 `float32_t[4] mafTargetScores`, sitting right
        // after mfTargetTime in the DWARF member run -- which is exactly this slot.
        // X360-attested FLOAT: PreRaceFlyByState::SetRoadRageDescription @0x824C70C0 and
        // ::SetFreestyleDescription @0x824C727C do `ori r9, 0x9F34` + `lfsx` + `fctiwz`.
        f32 mafTargetScores[4];                          // +0x9F34 (40756) GetRequiredScoreForMedal
        s8  miOpponentsInEvent;                          // +0x9F44 (40772)
        u8  mPad_9F45[3];                                // +0x9F45..+0x9F47
        f32 mfDistanceInEvent;                           // +0x9F48 (40776) GetDistanceInEvent @0x8240F398 (result[10194], >= 0)
        BrnGameState::LandmarkIndex mEventDestinationLandmarkIndex; // +0x9F4C (40780) DWARF LandmarkIndex
        u8  mPad_9F4E[2];                                // +0x9F4E..+0x9F4F
        // ⛔ THE UNION IS RETIRED (A9 mode-type arm, 2026-08-27). It used to read
        //       union { s32 mEventDestinationDistrict;                      // +0x9F50
        //               struct { u8 mPad_9F50_pre[2]; u16 maCheckpointLandmarks[49]; } };  // +0x9F52
        // on the premise that GetEventFinishLandmark @0x824EC610's `2*(count + 0x4FA9)` load
        // pinned the landmark array's BASE at +0x9F52 -- which forced it to overlap the
        // district word and made its 49-entry bound region-derived guesswork.
        // REFUTED, and by the only writer of the region: GuiCache::RecEvent's case-93 arm
        // (@0x8250EA18..0x8250EA60) copies GuiEventPrepareForModeStart's two checkpoint
        // tables into TWO SEPARATE arrays with clean bases and clean bounds --
        //     `addi r9, r31, -0x60AC` == cache+0x9F54, `sth` per entry   (u16 landmark)
        //     `addi r7, r31, -0x608C` == cache+0x9F74, `stw` per entry   (s32 district)
        // and the tail-fill loop right after it (@0x8250EA68..) fills the REMAINDER of both up
        // to 16 entries (`4*(i + 10205) + this` == 0x9F74 + 4i, seeded 18 == E_DISTRICT_INVALID;
        // `2*(i + 20394) + this` == 0x9F54 + 2i, seeded 0) with the console's own
        // KI_MAX_LANDMARKS_IN_MODE bound of 16 (its assert literal, BrnGuiCache.cpp:2094,
        // `cmplwi 0x10`). 4 + 32 + 64 == 100 == the exact span to miCheckpointReached, with no
        // overlap and no slack -- the run is PINNED, not derived.
        // GetEventFinishLandmark: `+0x9F52 + 2*count` IS `maCheckpointLandmarks[count - 1]`,
        // i.e. the LAST checkpoint's landmark, which is what "finish landmark" means. Its body
        // in BrnGuiCache_wB_res.cpp indexes [count - 1] accordingly (fixed 2026-08-27 -- the
        // pre-rebase body indexed [count], one u16 past the console's slot).
        s32 mEventDestinationDistrict;                   // +0x9F50 (40784) BrnWorld::EDistrict
        u16 maCheckpointLandmarks[16];                   // +0x9F54 (40788) per-checkpoint LandmarkIndex (KI_MAX_LANDMARKS_IN_MODE)
        s32 maCheckpointDistricts[16];                   // +0x9F74 (40820) per-checkpoint BrnWorld::EDistrict
        s32 miCheckpointReached;                         // +0x9FB4 (40884)
        // ⚠️ WIDTH CORRECTED (A9, 2026-08-27): this is a **u8**, not a u32. Two independent
        // pins, both single-byte: GuiCache::GetCheckpointsInEvent @0x8240F1C0 reads it with
        // `lbzx r3, r31, r30` (r30 == 0x9FB8) and its caller GetEventFinishLandmark masks the
        // result with `clrlwi r30, r3, 24`; and RecEvent's case-93 arm WRITES it with
        // `lbz r11, 0x8C(r30) ; stbx r11, r31, r21` (r21 == 0x9FB8). The console's own assert
        // literal spells the type: "lu8NumCheckpointsInEvent > 0" (BrnGuiCache.h:4108).
        // As a u32 on the little-endian host a byte store would land in the LOW byte while the
        // console's lands in the HIGH one -- the offsets/strides class of bug this campaign
        // keeps re-catching. Name kept (readers spell it muCheckpointsInEvent); 3 bytes of
        // explicit pad keep miTakedownsCurrent at +0x9FBC. No member is shifted.
        u8  muCheckpointsInEvent;                        // +0x9FB8 (40888)
        u8  mPad_9FB9[3];                                // +0x9FB9..+0x9FBB
        s32 miTakedownsCurrent;                          // +0x9FBC (40892)
        s32 miTakedownTarget;                            // +0x9FC0 (40896)
        s32 miScoreCurrent;                              // +0x9FC4 (40900)
        s32 miScoreTarget;                               // +0x9FC8 (40904)
        s32 miScoreCombo;                                // +0x9FCC (40908)
        s32 miComboMultiplier;                           // +0x9FD0 (40912)
        // ADDITIVE CARVE (HudMessageAnalyzer wave-C keystone): the last stunt's score.
        // NAME is DWARF-attested by adjacency (BrnGuiCache.h:1762 miLastStuntScore is the
        // member immediately after h:1760 miComboMultiplier); the OFFSET is X360-attested
        // by HudMessageAnalyzer::HandleWreckedEvent @0x8251CB1C (lwzx cache+0x9FD4 > 0,
        // together with meGameModeType == E_MODE_STUNT_ATTACK, picks the WRECKED_STUNT
        // lane). The PS3-DWARF tail after it (miLastStuntMultiplier / miRivalDamage*)
        // does NOT fit the 12-byte gap to mPursuedCarID @0x9FE0, so only this first
        // member is carved; the rest stays padding.
        s32 miLastStuntScore;                            // +0x9FD4 (40916)
        // ADDITIVE CARVE (RecEvent case 132, @0x8250F5C8/CC): the -1 reset pair -- the
        // flow-state change stores -1 into BOTH +0x9FD4 (miLastStuntScore above) and this
        // word (stwx r29==-1 via the 0x9FD4/0x9FD8 ori pair). DWARF BrnGuiCache.h:1763 names the member after
        // miLastStuntScore miLastStuntMultiplier; the consumer is CrashedStuntHudState::UpdateSetupState
        // (ARTIST 0x8247DAC8: the word it multiplies the last stunt score by, via GetLastStuntMultiplier).
        s32 miLastStuntMultiplier;                       // +0x9FD8 (40920)
        u8  mPad_9FDC[4];                                // +0x9FDC..+0x9FDF
        CgsID mPursuedCarID;                             // +0x9FE0 (40928)
        // ADDITIVE CARVE (A9 mode-type arm, 2026-08-27) from mPad_9FE8[8]. Both words are
        // written by GuiCache::Construct @0x82505CF8/0x82505CFC (`stwx r29`, r29 == -1) and
        // again by RecEvent's case-93 arm: `stwx r29, r31, r24` with r24 == 0x9FE8 (-1) and
        // `lwz r11, 0x88(r30) ; stwx r11, r31, r23` with r23 == 0x9FEC (the wire's
        // miPursuitRivalTotalDamage, GameModeParams+0x50). The +0x9FEC name is the producer's;
        // FLAG: +0x9FE8 has no recovered reader at all -- producer-named after its neighbour
        // (the pursuit pair the DWARF run puts here), reset-to--1 semantics only.
        // No member is shifted (4 + 4 == 8).
        s32 miPursuitRivalDamageLeft_9FE8;               // +0x9FE8 (40936) FLAG: name inferred; only writers recovered
        s32 miPursuitRivalTotalDamage;                   // +0x9FEC (40940)
        CgsID mShutdownCarID;                            // +0x9FF0 (40944)
        CgsID mTrophyCarID;                              // +0x9FF8 (40952)
        s32 meTrophyCarUnlockType;                       // +0xA000 (40960) TrophyUnlockData::UnlockType
        // ---- mRaceCarInfo SoA (ARCI-indexed, 8 lanes) carved from the former mPad_A004[0x9C4] ----
        // ⭐⭐⭐ ADDITIVE CARVE (showtime score wave, 2026-08-29) from the HEAD of the former
        // mPad_A004[16] -- THE SHOWTIME SCORE TRIPLE, the only three words the showtime HUD
        // readout has. NAMES from the DecFIGS DWARF (BrnGuiCache.h:554/:557/:560, whose member
        // ORDER matches these offsets exactly, with the DWARF accessor rows h:1197/:1194/:1200
        // added below). OFFSETS X360-attested three times over:
        //   WRITTEN  GuiCache::RecEvent case 54 (GUI id 434) @0x82510AF0..0x82510B1C --
        //            `ori r10, 0xA008 ; stwx` / `ori r9, 0xA004 ; stwx` / `ori r8, 0xA00C ; stfsx`
        //   SEEDED   GuiCache::Construct @0x82505D30..0x82505D64 -- `stwx r29` (-1) into both
        //            0xA004 and 0xA008, `stfsx f0` (flt_820037C8 == -1.0f) into 0xA00C
        //   READ     EventInfoComponent::UpdateCrash @0x82412E98 -- `lfsx f1, r30, 0xA00C`
        //            (a FLOAT compare, `fcmpu`) and `lwzx r4, r30, 0xA004`
        // ⚠️ +0xA00C IS A FLOAT and the console compares it with fcmpu. The IDA pseudocode for
        // UpdateCrash prints it as an int word compare -- reading it that way would compare bit
        // patterns and, worse, feed a bit pattern to the distance formatter.
        // ⚠️ THE SEEDS ARE -1 / -1 / -1.0f, NOT ZERO, and they are load-bearing: UpdateCrash and
        // ShowtimeInstantResultsState both only act on a CHANGE, so a 0 seed would silently
        // swallow the first legitimate "0 cars crashed" frame.
        // GuiCrashScoreUpdate's fourth word (miScoreMultiplier, payload +0x08) is POSTED by
        // the producer and has no store in RecEvent's arm and no member here.
        // +0xA010 is the next member, mfDistanceToCheckpoint: RecEvent's id-240 arm
        // (GuiEventRaceDistanceToCheckpoint) stores the event's float there with `stfsx`.
        // No member is shifted (4 + 4 + 4 + 4 == 16).
        s32 miShowTimeCarsCrashed;                       // +0xA004 (40964) DWARF :554  GetShowTimeCarsCrashed
        s32 miShowTimeComboMultiplier;                   // +0xA008 (40968) DWARF :557  GetShowTimeComboMultiplier
        f32 mfShowTimeDistanceTravelled;                 // +0xA00C (40972) DWARF :560  GetShowTimeDistanceTravelled
        f32 mfDistanceToCheckpoint;                      // +0xA010 (40976) RecEvent 240
        // ADDITIVE CARVE (A9 mode-type arm, 2026-08-27) from the tail of the former
        // mPad_A004[17]. A single byte, and every recovered access is a byte access:
        //   WRITTEN 0 by GuiCache::Construct @0x82505D6C (`stbx r30, r31, r9`, r9 == 0xA014)
        //   WRITTEN 1 by GuiCache::RecEvent case 93 @0x8250E9B4 (`stbx r20, r31, r11`, r20 == 1)
        //   READ     by RaceMainHudState::UpdateWFInit @0x824803C0 (gates the event-info /
        //            countdown branch), ::UpdateSetupState @0x8247A260 (gates the
        //            GetEventDestinationDistrict lookup), ::UpdateRunning @0x8247F124,
        //            InGame::PauseAllowed @0x824B8E44 (set == pause NOT allowed) and
        //            InGame::PauseGame @0x824DF05C (set == suppress the "ON_PAUSE" state event).
        // FLAG: NAME INFERRED. The DWARF has no row for this byte and the console has no
        // accessor for it; "an event has been prepared for / is starting" is what the one
        // writer and the five readers agree on, and it is what the case-93 arm means.
        // No member is shifted (16 + 1 == 17).
        bool mbEventPreparedForModeStart;                // +0xA014 (40980) FLAG: name inferred
        // ADDITIVE CARVE (BrnPreRaceFlyBy wave J): the fly-by-active gate byte. NAME from
        // DWARF (BrnGuiCache.h:569 mbIsPreRaceFlyByActive, with the DWARF accessor pair
        // IsPreRaceFlyByActive/SetPreRaceFlyByActive); OFFSET X360-attested by the two
        // inlined `stbx r, cache, 0xA015` stores -- PreRaceFlyByState::OnEnter @0x824C6718
        // (r24 == 1) and ::OnLeave @0x824C6BC4 (r29 == 0). Those two are the ONLY recovered
        // writers and no recovered reader exists yet. No member is shifted (17 + 1 + 10 == 28).
        bool mbIsPreRaceFlyByActive;                     // +0xA015 (40981)
        u8  mPad_A016[10];                               // +0xA016..+0xA01F
        // DWARF h:1783. The record of event 207, copied whole (ARTIST memcpy of 240 bytes, 0x8250E4A4) and cleared by its own
        // Construct (0x82505D7C..0x82505DC4). ARTIST's assert text names it: "true == mRaceCarInfo.mabCarsUsed[..]" (0x82443880).
        GuiRaceCarInfoEvent mRaceCarInfo;                // +0xA020, 240 bytes
        s32 maRivalryStatus[8];                         // ARTIST +0xA110
        s8  maEventPositionOfRaceCar[8];                 // +0xA130 (41264) GetEventPositionOfRaceCar @0x82443D78 (place; gated on @0xA140)
        bool maRaceCarFinished[8];                       // +0xA138 (41272) HasRaceCarFinished @0x824EC4C8 (gated on @0xA140)
        bool maEventPositionValid[8];                    // +0xA140 (41280) validity gate for maEventPositionOfRaceCar / maRaceCarFinished
        u8  mPad_A148[8];                                // +0xA148..+0xA14F
        // ---- scoring-traffic CgsArray (mTrafficCarInfo.mScoreTargets) ----
        GuiTrafficCarInfoEvent mTrafficCarInfo;         // +0xA150, 656 bytes; count +0xA3D0
        GuiOverheadSignInfoEvent::VisibleOverheadSignArray mVisibleOverheadSignArray; // +0xA3E0, 1040 bytes
        u8 mPad_A7F0[4];                               // +0xA7F0..+0xA7F3
        CgsLanguage::ESku mSku;                         // ARTIST +0xA7F4, DecFIGS h:1793
        CgsLanguage::ELanguage mLanguage;               // ARTIST +0xA7F8, DecFIGS h:1794
        // ---- online game-mode-options (round-indexed) ----
        s32 miOnlineRoundIndex;                          // +0xA7FC (43004) GetOnlineRoundIndex (GetOnlineLandmarkIndex @0x8240FB50), < KU_MAX_ONLINE_ROUNDS_IN_MODE
        // ARTIST +0xA800 stores the ten-round payload through +0xA9DF.
        // DecFIGS BrnGuiCache.h:1802 declares the cached owner.
        GuiEventNetworkGameParams mGameOptions;
        // ADDITIVE CARVE (OnlineGameOptions wave I): the byte right after the params
        // mirror. OnlineGameOptions::HandleGuiCacheEvent (@0x824A85E8, lbzx cache+0xA9E0)
        // tests it (OR meOnlineGameMode == 15) to publish the id-409 refresh record on
        // first entry, then clears it. FLAG: consumer-named -- the producer side is not
        // yet reconstructed.
        bool mbOnlineGameOptionsChanged;                 // +0xA9E0 (43488)
        u8  mPad_A9E1[3];                                // +0xA9E1..+0xA9E3
        // Written only by RecEvent 317 (a straight 8-word copy of the record).
        GuiEventOnlineEventFinishingOrder mOnlineFinishingOrder; // +0xA9E4 (43492), 32 bytes
        // 0x238 bytes (+0xAA04..+0xAC3B). RecEvent 318 assigns it (operator=),
        // the mode-start arm (event 93) Clear()s it, and the constructor default-constructs
        // the eight records' CgsSystem::Time members (the int/float pairs it writes at
        // +0xAA30 + 56*i). Readers go through GetOnlinePostEventData(): miNumPlayersInEvent
        // lands at +0xAC30, miNumPlayersFinishedEvent at +0xAC34, miNumAwardsGiven at +0xAC38.
        GuiEventOnlinePostEvent mOnlinePostEventData;    // +0xAA04 (43524)
        s32 meActiveRoadRule;                            // +0xAC3C (44092) BrnGameState::EActiveRoadRule (PlayerPositionSingle::RenderValue gate @0x824220B4)
        GuiEventSetRoadRuleScoreMode::ERoadPanelModes meRoadRuleScoreMode;   // +0xAC40 (44096) DWARF type
        // The original declaration order lists mabRoadRulesActive before meActiveRoadRule; on
        // the console the post-event record runs right up to +0xAC3C and the two flags sit
        // here, after meRoadRuleScoreMode (IsRoadRuleActive and the RecEvent road-rule
        // begin/end arms all address +0xAC44).
        bool mabRoadRulesActive[2];                      // +0xAC44 (44100) IsRoadRuleActive (idx 0..1, score type)
        u8  mPad_AC46[2];                                // +0xAC46..+0xAC47
        // ---- road-rule-shot block (RoadRuleShotComponent::Snap @0x82415620) ----
        s32 meRoadRuleShotOpponentARCI;                  // +0xAC48 (44104) GetRoadRuleShotOpponentARCI (DWARF h:1817)
        CgsID mRoadRuleShotRoadId;                       // +0xAC50, naturally 8-aligned (ARTIST8247A3C4)
        bool mbIsRoadRuleShotTime;                       // +0xAC58 (ARTIST8247A3C0)
        bool mbRoadRuleShotActive;                       // +0xAC59 (ARTIST8247A318)
        bool mbRoadRuleShotLocalPlayerNewRuler;           // +0xAC5A (ARTIST8247A3B8)
        bool mbRoadRuleShotTaken;                        // +0xAC5B (ARTIST8247A3E0)
        // ⚠️ CORRECTED BOUND (E1 event-status wave 2026-08-26). This member used to read
        // `maStuntToDisplay[3]`, an unattested space-filler chosen to reach +0xAC74. The
        // console DISAGREES about everything past the first entry: GuiCache::RecEvent
        // case 48 (GUI event 428, GuiAttackScoreUpdate) @0x825109C0..0x825109F8 writes
        // +0xAC5C/+0xAC60 as the stunt pair, but +0xAC64/+0xAC68 as two more score WORDS,
        // +0xAC6C with an `lfs`/`stfsx` FLOAT and +0xAC70/+0xAC71 with two `lbz`/`stbx`
        // BYTES -- which no stride-8 {s32,s32} array can be. GetStuntToDisplay
        // @0x8240F770's own terminator walk is bounded at ONE iteration (`cmpwi r11, 1 ;
        // blt`), so a single entry is what the accessor can ever hand out. The five members
        // below are the rest of the id-428 record, named after the producer's own
        // ScoringOutputInterface fields (:563-:568) whose values they receive. Total is
        // unchanged (8 + 4 + 4 + 4 + 1 + 1 + 2 == 24, +0xAC5C..+0xAC74).
        BrnGameState::StuntToDisplay maDisplayedStunts[1]; // +0xAC5C (44124) DWARF StuntToDisplay[1]; GetStuntToDisplay @0x8240F770 (type -1 ends the list)
        u32 muCurrentStunts;                             // +0xAC64 (44132) RecEvent 428 (stwx, payload +0x10)
        u32 muAllStunts;                                 // +0xAC68 (44136) RecEvent 428 (stwx, payload +0x14)
        f32 mfComboWarningTimeActive;                    // +0xAC6C (44140) RecEvent 428 (stfsx, payload +0x18)
        bool mbComboWarningActive;                       // +0xAC70 (44144) RecEvent 428 (stbx, payload +0x24)
        bool mbComboInProgress;                          // +0xAC71 (44145) RecEvent 428 (stbx, payload +0x25)
        u8  mPad_AC72[2];                                // +0xAC72..+0xAC73
        // DWARF BrnGuiCache.h:1834 `int32_t miOnlinePlayerCount`. The PS3 build stores one word here, the count of the
        // roster event (GUI event 236 at PS3 0x56DDA4: `stw 0xC0(event)` into the member just before maPlayerInfo);
        // the X360 event 243 stores miNumPlayers (+0xA0) here (RecEvent 0x8250FA68).
        s32 miOnlinePlayerCount;                         // +0xAC74 (44148) GetOnlinePlayerCount
        // X360-only second count: the event-243 record's miTotalNumberPlayers (+0xA4) lands here (RecEvent
        // 0x8250FA6C); the PS3 roster event carries no such field. FriendsListComponent::BuildChallengeList
        // (0x8242B8AC, DWARF liPlayerCount) and RaceMainHudState::UpdateRunning read this word where the PS3
        // functions read miOnlinePlayerCount. PROVISIONAL NAME: no DWARF member; named after the event field.
        // ADDITIVE CARVE (friends wave): slot id BuildChallengeList matches each
        // freeburn challenge player-nibble against (read @0x8242B8AC, cache+0xAC78).
        // Consumer-named; no DWARF accessor row.
        s32 miTotalNumberPlayers;                        // +0xAC78 (44152)
        u8  mPad_AC7C[4];                                // +0xAC7C..+0xAC7F
        // One online-player record per player, with the native 312-byte
        // BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData (GetOnlinePlayerInfo @0x8240F890
        // -> 312*idx+44160). ctor field-inits each lane's +0x60(int)/+0x64(float).
        BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData maPlayerInfo[8];                        // +0xAC80 (44160) InGamePlayerStatusData maPlayerInfo[8] (stride 312)
        // ADDITIVE CARVE (OnlineGameRoomPlayerInfo keystone, wave H): the cached lobby
        // player-status mirror (the event-244 payload copied in). Byte storage for the
        // 56-byte BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData stride (home:
        // GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h;
        // kept opaque here for the same include-clash reason as maPlayerInfo above).
        // Row fields the game-room screen reads: mPlayerID @row+16, meReadyStatus
        // @row+20, mePlayerTeam @row+24, meGameConnectionType @row+28,
        // meVoipConnectionType @row+32, mbLocalPlayer @row+48.
        // DecFIGS BrnGuiCache.h:1837. ARTIST event 244 copies this payload at +0xB640.
        GuiEventNetworkLobbyPlayerList mLobbyPlayerInfoList;
        s32 maCurrentPlayerTeam[8];                      // +0xB808 (47112) GetCurrentOnlinePlayerTeam @0x8240F910 (4*(idx+11778)+this; GsmIO::EPlayerTeam)
        // macOnlineGameName[36] (after maeCurrentPlayerTeam). RecEvent's id-245 arm copies the
        // status record's game name here (the inlined StrCpy: "String too long: " then a 36-byte
        // strncpy).
        char macOnlineGameName[36];                      // +0xB828 (47144) RecEvent 245
        bool maOnlinePlayerDisconnected[8];              // +0xB84C (47180) GetOnlinePlayerDisconnected @0x8240F988
        bool maOnlinePlayerInCarSelect[8];               // +0xB854 (47188) GetOnlinePlayerInCarSelect @0x824436D0
        bool maOnlinePlayerEliminated[8];                // +0xB85C (47196) IsOnlinePlayerEliminated @0x8240FA08
        // Far tail. The player-options profile block (GetOptionsDataProfile @0xB878/47224) and
        // the sat-nav icon / drive-through / landmark tables live in this span but are reached
        // only through declaration-only accessors; not individually modelled. See notes.
        // +0xB878 (47224) -- the embedded player-options profile block (GetOptionsDataProfile
        // hands it out; ScreenLoading writes the loaded save into it). BrnGuiOptionsDataProfile.h
        // carries compile-only slices of network/game-state types that clash with the REAL
        // headers inside this cache header's wide include set, so the block is reserved OPAQUE
        // here and typed only inside BrnGuiCache.cpp (which static_asserts the real
        // OptionsDataProfile fits this reservation). Widens on x64; access by name. The 20-byte
        // lead-in (+0xB864..+0xB877) holds un-modelled sat-nav/landmark words.
        // ADDITIVE CARVE (OnlineGameRoomPlayerInfo keystone, wave H): the "local player
        // is the online host" byte (lbzx cache+0xB864 across the screen: host leave
        // question / host pause options / kick option / change-options entry). FLAG:
        // consumer-named (no standalone DWARF for this byte).
        bool mbIsOnlineHost;                             // +0xB864 (47204)
        // DWARF BrnGuiCache.h:1849 (enum :477). The X360 inlines Get/SetFriendsListWaitReason
        // (h:1319/1326) as dword reads/writes here: ShowFriendsListBranch (@0x82422E34 switch),
        // HandleDPadRightFriends (@0x824386F0 test / @0x82438728 store 4), HandleBranchDPadRightFriends
        // (stores 1/2/3), EndWait (@0x82443018 clear).
        EFriendsListWaitReason meFriendListWaitReason;   // +0xB868 (47208)
        // ADDITIVE CARVE ([stuntrace wS2] wave, 2026-08-27) from the HEAD of the former
        // mPad_B86C[12] -- the two friends-list gate bytes the RACE_MAIN HUD state reads.
        // Both are `lbzx` through a materialised offset (the far-member idiom):
        //   +0xB86C  RaceMainHudState::OnLeave     @0x824797FC `ori r10,r10,0xB86C ; lbzx`
        //            -> the ONLY gate on FriendsListComponent::Close (@0x82479810), i.e.
        //            "the friends panel is currently open, tear it down on the way out".
        //   +0xB86D  RaceMainHudState::UpdateWFInit @0x824805B8 `ori r10,r10,0xB86D ; lbzx ;
        //            cmplwi cr6, r11, 1` -> FriendsListChangeIconComponent::ShowNow
        //            (@0x824805CC), i.e. "a friends-list change arrived while the HUD was
        //            down -- pop the change icon straight away, no animate-in".
        // Note the neighbour meFriendListWaitReason at +0xB868 above: this whole
        // cluster is the cache's friends-panel mirror, which is what makes the carve safe.
        // No member is shifted (1 + 1 + 10 == 12). FLAG: consumer-named -- neither producer
        // is recovered, so both read 0 on this build (no panel, no pending change).
        bool mbFriendsListOpen;                          // +0xB86C (47212)
        bool mbFriendsListChangePending;                 // +0xB86D (47213)
        // DWARF medal names; ARTIST event 307 stores these three halfwords.
        u16 mu16NumGoldMedals;                           // +0xB86E rank wins
        u16 mu16NumSilverMedals;                         // +0xB870 non-rank wins
        u16 mu16NumBronzeMedals;                         // +0xB872 special-event wins
        // ADDITIVE CARVE (pause wave, 2026-08-28) from the TAIL of the former
        // mPad_B86E[10] -- the licence card's "points to the next rank" counter, read as a
        // HALFWORD (`ori r10,r10,0xB874 ; lhzx r27, r11, r10`, the far-member idiom) by
        // CrashNavDriverDetails::UpdateSetupLicense @0x824C1D20 and handed straight to
        // LicenseComponent::SetPlayerInfo's liPointsToNextRank slot. u16 because the
        // console loads it with lhzx, not lwz. No member is shifted (6 + 2 + 2 == 10).
        // Updated from GUI event 307, payload halfword +6 (ARTIST 0x8250FEF0).
        u16 mu16LicencePointsToNextRank;                 // +0xB874 (47220)
        u16 mu16NumTotalToNextReward;                    // +0xB876, DWARF h:1858
        OptionsDataProfile mOptionsData;                 // ARTIST +0xB878
        // +0x12BE8 (76776) -- the live DLC-pack-1 options block, which the X360 lays
        // immediately after the options profile (47224 + 0x7370 == 76776). Unlike the block
        // above, both options blocks use their actual native declarations.
        // GuiCache::Construct @0x82505860 seeds it and ProfileManager::ReadProfileData
        // @0x824FF298 reads its four words (`v5 = cache + 76776; field_2EEE8 = v5[0]; ..
        // = v5[3]`) into the stored image's mOptionsDataProfileDLC1 segment.
        OptionsDataProfileDLC1 mOptionsDataProfileDLC1;  // +0x12BE8 (76776)
        // ---- the latched "autosave icon is on screen" flag ----
        // ADDITIVE CARVE (CrashNavSettings wave, 2026-08-29). X360-attested by three sites,
        // all `... , 0x12F09` byte accesses on the cache:
        //   BrnGui::ProfileManager::ShowAutosaveIcon @0x82511038 -- posts event 355 with the
        //     visibility byte and then `stbx r30, r11, 0x12F09`, i.e. THIS IS THAT ARGUMENT;
        //   BrnGui::GuiCache::Construct @0x825062A4 -- clears it;
        //   BrnGui::CrashNavSettings::HandleControllerInput @0x824D93A4 / Update -- reads it
        //     as the gate on raising the on-screen keyboard for the sponsor product code
        //     (the prompt is deferred to E_STATE_PRODUCT_CODE_INPUT_PENDING while it is set).
        GuiEventRivalryFullInfoResponse mRivalInfo;       // +0x12BF8
        GuiShowtimeScoreUpdate maShowtimeScoreData[8];    // +0x12EA8
        bool mbAutoSaveEnabled;                          // +0x12F08
        bool mbAutosaveIconVisible;                      // +0x12F09
        bool mbPlayerSignInReported;                     // +0x12F0A
        bool mbPlayerSignOutReported;                    // +0x12F0B
        // ---- mPreRaceData: fly-by pre-event messages (GetPreEventInfo @0x824827D8) ----
        GuiEventPreRaceMessages mPreRaceData;            // +0x12F0C: three580B rows, count+0x135D8
        // ---- mProfileEventState: offline profile-event CgsArray ----
        GuiEventEventStateResponse mProfileEventState;   // +0x135DC (79324) DWARF h:1880: Array<ProfileEvent,175> + its count word (+0x578); ARTIST GetProfileEvent 0x82449880 / GetNumProfileEvents 0x82449820
        // ---- the latched Live Vision camera status ----
        // +0x13B58 (80728). Written in exactly two places: GuiCache::Construct @0x82506204
        // seeds it 0 (stwx of the zero register through r9 = 0x13B58), and GuiCache::RecEvent
        // @0x82510EDC latches the payload word of GUI event **570**
        // (BrnGui::GuiEventCamStatus, size 4, posted by
        // BrnNetworkManager::OutputPlayerStatusInfo through
        // BrnNetworkModule::AddOutputGuiEvent<GuiEventCamStatus> @0x82595788, which stamps
        // id 0x23A). Both the store and all 15 reads are 32-bit (stwx / lwzx), so this is a
        // word, not a bool.
        //
        // Every reader treats non-zero as "a Live Vision camera is attached": Intro
        // ::HandleTransitionFromWelcomeText @0x824D1B00 picks the "Intro_Take_Photo" voice
        // over when it is set and "Intro_No_Cam" when it is not, and the other fourteen are
        // all photo-booth / mugshot paths (PhotoBoothComponent OnLoad / ShowComponent /
        // SetButtonPromptVisible / SendPlayerPictureEvent, InstantResultsState
        // ::UpdatePhoto / ::UpdateTakePhotoPage, CrashNavDriverDetails, CompletedGame).
        //
        // PC has no Live Vision camera and no producer for event 570, so it stays 0 -- which
        // is exactly an Xbox 360 with no camera plugged in, and selects the retail
        // no-camera path in every one of those readers.
        s32 miCamStatus;                                 // +0x13B58 (80728)
        // ADDITIVE CARVE (A9 mode-type arm, 2026-08-27) from the head of mPad_13B5C[2]. One
        // byte, all three recovered accesses byte-wide:
        //   WRITTEN 0 by GuiCache::Construct @0x825061C4 (`stbx r30, r31, r8`, r8 == 0x13B5C)
        //   WRITTEN 0 by GuiCache::RecEvent case 93 @0x8250E9AC (`stbx r24, r31, r10`, r24 == 0)
        //   READ     by RaceMainHudState::UpdateWFInit @0x824802AC -- and it is the ONLY gate on
        //            `OnlineTimeoutComponent::Show(this + 0x65D0)` (@0x824802BC), behind the
        //            state's own mbOnlineTimeout byte at +0x163.
        // FLAG: NAME INFERRED from that single consumer (no DWARF row, no console accessor).
        // No member is shifted (1 + 1 == 2).
        bool mbOnlineTimeoutPending;                     // +0x13B5C (80732) FLAG: name inferred
        bool mbGetCircleAsSelect;                        // +0x13B5D, DWARF h:1887 (RecEvent 32, 0x8250F268)
        // +0x13B5E (80734). Carved out of the old mPad_13B5C span (2 + 1 + 53 == 56, so the
        // layout is unchanged). The one-shot "skip the car-select presentation" gate; every
        // access image-verified 2026-08-24:
        //   SET   by BrnGui::Intro::OnLeave @0x824D1640 (`stbx 1, mpGuiCache, 0x13B5E`) --
        //         leaving the first-boot intro arms the skip;
        //   READ  by CarSelectVehicle::SetupComponents @0x824C9978 (SET re-shows the ticker
        //         instead of running mMainAnimComponent's "transin"),
        //         CarSelectLivery::SetupComponents @0x824C8240 (SET disables the car-modify
        //         surface) and CarSelectLivery::Update @0x824DFCD0 (SET auto-accepts the
        //         selection on the first interactive frame, so the intro's junkyard visit
        //         never shows the colour-select screen);
        //   CLEAR by CarSelectLivery::OnLeave @0x824D6C30 and GuiCache::Construct.
        bool mbCarSelectTransitionAlreadyShown;          // +0x13B5E (80734)
        u8  mPad_13B5F[1];                               // +0x13B5F
        // +0x13B60 (80736). Reference BrnGuiCache.h `Random mRandom`, carved from the old
        // mPad_13B5F[49] (1 + 48 == 49; Random is 0x30 bytes, 16-aligned, and the host offset
        // here is 16-aligned too, so no member moves). Reader: OnlineInstantResultsState::
        // FillOutTicker draws each award string with RandomInt through GetRandomNumberGenerator.
        // GuiCache::Construct seeds it on the console (an inlined SetSeed-style refill).
        CgsNumeric::Random mRandom;                      // +0x13B60
        // +0x13B90 (80784). Carved out of the old mPad_13B5F[53] span (49 + 1 + 3 == 53, so no
        // member is shifted). DWARF BrnGuiCache.h:1895 `bool mbIsLoadingScreenVisible` -- the
        // member immediately before mfDistanceDrivenInCurrentCar (h:1898 == +0x13B94 below),
        // which pins it. Recovered readers: InGame::PauseAllowed @0x824B8DF8 and
        // InGame::HandleControllerInput (both `lbz cache+0x13B90`, set == suppress). No
        // recovered writer yet -- the byte reads false on this build, as the padding did.
        bool mbIsLoadingScreenVisible;                   // +0x13B90 (80784) DWARF h:1895
        u8  mPad_13B91[3];                               // +0x13B91..+0x13B93
        f32 mfDistanceDriven;                            // +0x13B94 (80788) GetDistanceDriven (OdometerComponent::Update @0x82424160)
        u8  mu8EATraxChyronActive;                       // +0x13B98, event 471
        u8  mu8EasyDriveGateState;                       // +0x13B99, event 96
        bool mbAreRoadRulesAvailable;                    // +0x13B9A (RecEvent 350)
        u8  mPad_13B9B[1];                               // +0x13B9B
        // The replay screens' slot cursor: ReplayClips/ReplayClipsOnline store the highlighted
        // row on every menu move and -1 on the way out; ReplayOptions::PlayReel plays it.
        // Construct seeds -1. FLAG: name inferred from those consumers.
        s32 miReplayCurrentSlot;                         // +0x13B9C (80796)
        // ---- replay slots / status interface / player tables ----
        // Each slot holds the address of a used reel (ReplayConvert compares it against
        // StatusInterface::GetReel; RefreshSlots hands it to MenuComponent::SetText as the
        // reel's name, the Reel's leading macName).
        const BrnReplays::Reel* maReplayReelForSlot[6];  // +0x13BA0 (80800) ReplayConvert... (4*(slot+20200)+this)
        s32 miReplaySlotsUsed;                           // +0x13BB8 (80824) ReplayConvert... bound
        BrnReplays::ReplayIO::StatusInterface mReplayStatusInterface; // +0x13BBC (80828) ReplayConvert walks its reels; the replay screens test its flags
        // The replay option bytes. ReplayOptions::UpdateWFInit seeds its five toggles from
        // them and PlayReel writes them back; Construct seeds D5/D6/DC/DE to 1 and the rest
        // to 0. FLAG: names inferred from the toggle captions ($DISPLAY_REPLAY_HUD,
        // $EXPORT_QUALITY, $CAMERA, $SHOW_CREDITS) and the "ReplayExOK" overlay.
        bool mbReplayInfoVisible;                        // +0x141D4 (82388) IsReplayInfoVisible
        bool mbReplayDisplayHud;                         // +0x141D5 (82389)
        bool mbReplayExportMaximumQuality;               // +0x141D6 (82390)
        u8  mPad_141D7[1];
        s32 miReplayCamera;                              // +0x141D8 (82392)
        bool mbRenderReplayPlayerNames;                 // +0x141DC (82396), RenderReplayAboveCar8245B3A0
        bool mbReplayExporting;                          // +0x141DD (82397)
        bool mbReplayShowCredits;                        // +0x141DE (82398)
        u8  mPad_141DF[1];
        // 16 replay-player-active entries, stride 32 (lead CgsNetwork::PlayerName + value@+0x10 + count@+0x18).
        ReplayPlayerActive maReplayPlayersActive[16];    // +0x141E0 (82400) GetSortedReplayPlayerActive @0x824EEFA0 (32*(idx+2575)+this); qsort'd by muActiveCount
        bool maReplayARCRendered[8];                     // +0x143E0 (82912) IsReplayARCRendered @0x824EEDA8
        bool mbReplayHasBeenSorted;                      // +0x143E8 (82920) SortReplayPlayersActive / GetSortedReplayPlayerActive gate

        static void _AssertLayout();
    };

    // DWARF BrnGuiCache.h:1610 (header-inline, no ARTIST copy): the credits flag lives on the profile, set through
    // its DWARF setter (BrnProfile.h:1183). CrashNavSettings::HandleControllerInput inlines it (ARTIST 0x824D915C).
    inline void GuiCache::UnlockCredits()
    {
        mpProfile->SetCreditsUnlocked(true);
    }

    // Header-inline accessors: ARTIST's asserts name BrnGuiCache.h at these lines, callers in other
    // TUs inline them, and the out-of-line copies are COMDATs in their users' code ranges.
    // @ 0x8240F2C8
    inline f32 GuiCache::GetCurrentTimeInEvent() const
    {
        CGS_ASSERT_AT(0.0f <= mfEventTime,
            "0.0f <= mfEventTime", CGS_ARTIST_BRNGUICACHE_H_FILE, 2962 /* ARTIST 0x8240F2FC */);
        return mfEventTime;
    }

    // @ 0x8240F330
    inline f32 GuiCache::GetTargetTimeInEvent() const
    {
        CGS_ASSERT_AT(0.0f <= mfTargetTime,
            "0.0f <= mfTargetTime", CGS_ARTIST_BRNGUICACHE_H_FILE, 2979 /* ARTIST 0x8240F364 */);
        return mfTargetTime;
    }

    // @ 0x8240F4B0 -- road-rage only.
    inline s32 GuiCache::GetCurrentTakedownsInEvent() const
    {
        CGS_ASSERT_AT(meGameModeType == 3,
            "BrnGameState::GsmIO::E_MODE_ROAD_RAGE == meGameModeType", CGS_ARTIST_BRNGUICACHE_H_FILE, 3047 /* ARTIST 0x8240F4EC */);

        CGS_ASSERT_AT(-1 < miTakedownsCurrent,
            "-1 < miTakedownsCurrent", CGS_ARTIST_BRNGUICACHE_H_FILE, 3048 /* ARTIST 0x8240F51C */);

        return miTakedownsCurrent;
    }

    // @ 0x8240F550 -- road-rage only.
    inline s32 GuiCache::GetTargetTakedownsInEvent() const
    {
        CGS_ASSERT_AT(meGameModeType == 3,
            "BrnGameState::GsmIO::E_MODE_ROAD_RAGE == meGameModeType", CGS_ARTIST_BRNGUICACHE_H_FILE, 3065 /* ARTIST 0x8240F58C */);

        CGS_ASSERT_AT(-1 < miTakedownTarget,
            "-1 < miTakedownTarget", CGS_ARTIST_BRNGUICACHE_H_FILE, 3066 /* ARTIST 0x8240F5BC */);

        return miTakedownTarget;
    }

    // @ 0x8240F5F0
    inline s32 GuiCache::GetCurrentScoreInEvent() const
    {
        CGS_ASSERT_AT(-1 < miScoreCurrent,
            "-1 < miScoreCurrent", CGS_ARTIST_BRNGUICACHE_H_FILE, 3083 /* ARTIST 0x8240F61C */);
        return miScoreCurrent;
    }

    // @ 0x8240F650
    inline s32 GuiCache::GetTargetScoreInEvent() const
    {
        CGS_ASSERT_AT(-1 < miScoreTarget,
            "-1 < miScoreTarget", CGS_ARTIST_BRNGUICACHE_H_FILE, 3099 /* ARTIST 0x8240F67C */);
        return miScoreTarget;
    }

    // @ 0x8240F6B0
    inline s32 GuiCache::GetCurrentComboInEvent() const
    {
        CGS_ASSERT_AT(-1 < miScoreCombo,
            "-1 < miScoreCombo", CGS_ARTIST_BRNGUICACHE_H_FILE, 3115 /* ARTIST 0x8240F6DC */);
        return miScoreCombo;
    }

    // @ 0x8240F710
    inline s32 GuiCache::GetMultiplierInEvent() const
    {
        CGS_ASSERT_AT(-1 < miComboMultiplier,
            "-1 < miComboMultiplier", CGS_ARTIST_BRNGUICACHE_H_FILE, 3130 /* ARTIST 0x8240F73C */);

        return miComboMultiplier;
    }

    // @ 0x8240F7F0 -- pursuit mode; the X360 tests the high word of the 8-byte id
    // for kCGSID_NULL (id != 0).
    inline CgsID GuiCache::GetPursuitCarID() const
    {
        CGS_ASSERT_AT(meGameModeType == 4,
            "BrnGameState::GsmIO::E_MODE_PURSUIT == meGameModeType", CGS_ARTIST_BRNGUICACHE_H_FILE, 3319 /* ARTIST 0x8240F82C */);

        CGS_ASSERT_AT(mPursuedCarID != static_cast<CgsID>(0),
            "kCGSID_NULL != mPursuedCarID", CGS_ARTIST_BRNGUICACHE_H_FILE, 3320 /* ARTIST 0x8240F85C */);

        return mPursuedCarID;
    }

    // @ 0x824B3060
    inline CgsID GuiCache::GetShutdownCarID() const
    {
        CGS_ASSERT_AT(mShutdownCarID != static_cast<CgsID>(0),
            "kCGSID_NULL != mShutdownCarID", CGS_ARTIST_BRNGUICACHE_H_FILE, 3337 /* ARTIST 0x824B308C */);

        return mShutdownCarID;
    }

    // @ 0x824B30C0 -- E_UNLOCKTYPE_NONE is 0.
    inline s32 GuiCache::GetTrophyCarUnlockType() const
    {
        CGS_ASSERT_AT(BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_NONE != meTrophyCarUnlockType,
            "BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_NONE != meTrophyCarUnlockType",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3354 /* ARTIST 0x824B30EC */);

        return meTrophyCarUnlockType;
    }

    // DWARF h:1392; ARTIST's COMDAT 0x8241E520 asserts h:4639 / h:4640 and calls the out-of-line
    // SpecificGameModeEventInterface::GetEvent 0x8241E430.
    inline const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event*
        GuiCache::GetPresetEvent(int32_t liIndex) const
    {
        CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_BRNGUICACHE_H_FILE, 4639);
        CGS_ASSERT_AT(((uint32_t)liIndex) < mEvents.mEvents.GetNumEvents(),
                      "((uint32_t)liIndex) < mEvents.mEvents.GetNumEvents()", CGS_ARTIST_BRNGUICACHE_H_FILE, 4640);
        return mEvents.mEvents.GetEvent(liIndex);
    }

    // DWARF h:1398; header-inline: SelectRoutes::GetStartPointEventIndex 0x82426220 inlines it (the
    // Array::GetLength assert at CgsArray.h:336), the other callers use the COMDAT 0x8241E778.
    inline int32_t GuiCache::GetNumPresetEvents() const
    {
        return mEvents.mEvents.GetNumEvents();
    }

    // DWARF h:1386; header-inline: ARTIST's COMDAT 0x82449820 is the inlined Array::GetLength
    // (CgsArray.h:336) of mProfileEventState.maEvents.
    inline u32 GuiCache::GetNumProfileEvents() const
    {
        return mProfileEventState.maEvents.GetLength();
    }

    // DWARF h:1389; ARTIST's COMDAT 0x82449880 asserts h:4622 and calls Array<ProfileEvent,175>::
    // operator[] const 0x824489F8.
    inline const BrnProgression::ProfileEvent* GuiCache::GetProfileEvent(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < mProfileEventState.maEvents.GetLength(),
                      "luIndex < mProfileEventState.maEvents.GetLength()", CGS_ARTIST_BRNGUICACHE_H_FILE, 4622);
        return &mProfileEventState.maEvents[luIndex];
    }

    // @ 0x8240F890  ( maPlayerInfo @+0xAC80, stride 312 == sizeof(InGamePlayerStatusData) )
    inline const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData*
        GuiCache::GetOnlinePlayerInfoByIndex(s32 liPlayerInfoIndex)
    {
        CGS_ASSERT_AT(liPlayerInfoIndex >= 0, "liPlayerInfoIndex >= 0", CGS_ARTIST_BRNGUICACHE_H_FILE, 3645 /* ARTIST 0x8240F8C8 */);
        CGS_ASSERT_AT(liPlayerInfoIndex < 8, "liPlayerInfoIndex < KI_MAX_PLAYERS", CGS_ARTIST_BRNGUICACHE_H_FILE, 3646 /* ARTIST 0x8240F8EC */);

        return &maPlayerInfo[liPlayerInfoIndex];
    }

    // @ 0x82482738 -- walk the eight records (maPlayerInfo @+0xAC80, mNetworkPlayerID @+272)
    // for lPlayerID. CgsNetwork::K_INVALID_PLAYER_ID is -1 (`cmpwi r31,-1`).
    inline const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData*
        GuiCache::GetOnlinePlayerInfo(BrnNetwork::NetworkPlayerID lPlayerID) const
    {
        CGS_ASSERT_AT(lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNGUICACHE_H_FILE, 3597 /* ARTIST 0x82482764 */);


        for (s32 liIndex = 0; liIndex < 8; ++liIndex)
        {
            if (maPlayerInfo[liIndex].mNetworkPlayerID == lPlayerID)
            {
                return &maPlayerInfo[liIndex];
            }
        }
        return 0;
    }

    // @ 0x8240F988 -- maOnlinePlayerDisconnected @ +0xB84C (47180)
    inline bool GuiCache::GetOnlinePlayerDisconnected(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3684 /* ARTIST 0x8240F9B4 */);

        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3685 /* ARTIST 0x8240F9D8 */);


        return maOnlinePlayerDisconnected[leActiveRaceCarIndex];
    }

    // @ 0x8240FA08 -- maOnlinePlayerEliminated @ +0xB85C (47196)
    inline bool GuiCache::IsOnlinePlayerEliminated(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leCurrentPlayer >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3724 /* ARTIST 0x8240FA34 */);

        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leCurrentPlayer < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3725 /* ARTIST 0x8240FA58 */);


        return maOnlinePlayerEliminated[leActiveRaceCarIndex];
    }

    // @ 0x824436D0 -- is the given race car still in car-select. Bounds-checks the ARCI
    // (>= 0, < 8), then returns maOnlinePlayerInCarSelect[idx] (@0xB854, stride 1).
    inline bool GuiCache::GetOnlinePlayerInCarSelect(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3704 /* ARTIST 0x824436FC */);

        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 3705 /* ARTIST 0x82443720 */);


        return maOnlinePlayerInCarSelect[leActiveRaceCarIndex];
    }

    // @ 0x82472D00
    inline const BrnResource::HudMessageController* GuiCache::GetHudMessageController() const
    {
        CGS_ASSERT_AT(mpHudMessageController,
            "mpHudMessageController", CGS_ARTIST_BRNGUICACHE_H_FILE, 2418 /* ARTIST 0x82472D28 */);

        return mpHudMessageController;
    }

    // @ 0x82472DB0 -- valid only in the race-style game modes; then asserts the
    // district was actually resolved (!= E_DISTRICT_INVALID, value 18).
    inline s32 GuiCache::GetEventDestinationDistrict() const
    {
        // asm @0x82472DD8..E08 skips the assert (beq) for meGameModeType in {0,1,10,6,8,5}.
        // Header-inline on the console: both asserts carry BrnGuiCache.h lines 4078/4080
        // (li r5 @0x82472E14 / @0x82472E44); the texts are the stringised conditions
        // (ARTIST 0x8204DAD8 / 0x8205B470).
        CGS_ASSERT_AT(
            (meGameModeType == 0) || (meGameModeType == 1) || (meGameModeType == 10)
                || (meGameModeType == 6) || (meGameModeType == 8) || (meGameModeType == 5),
            "( meGameModeType == GsmIO::E_MODE_OFFLINE_RACE ) || ( meGameModeType == GsmIO::E_MODE_FACE_OFF ) || "
                "( meGameModeType == GsmIO::E_MODE_ONLINE_RACE ) || ( meGameModeType == GsmIO::E_MODE_ELIMINATOR ) || "
                "( meGameModeType == GsmIO::E_MODE_MARKED_MAN ) || ( meGameModeType == GsmIO::E_MODE_BURNING_ROUTE )",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 4078 /* ARTIST 0x82472E14 */);

        // BrnWorld::E_DISTRICT_INVALID == 18 (asm immediate).
        CGS_ASSERT_AT(mEventDestinationDistrict != BrnWorld::E_DISTRICT_INVALID,
                   "mEventDestinationDistrict != BrnWorld::E_DISTRICT_INVALID",
                                             CGS_ARTIST_BRNGUICACHE_H_FILE, 4080 /* ARTIST 0x82472E44 */);
        return mEventDestinationDistrict;
    }

    // @ 0x824827D8 -- resolve the fly-by pre-event record at liIndex: assert the index is in
    // [0, mPreRaceData.miNumMessages), then return &maPreEventInfo[liIndex] (stride 580 storage
    // @0x12F0C, count miNumMessages @0x135D8). X360: return 580 * liIndex + this + 77580.
    inline const PreEventInfo* GuiCache::GetPreEventInfo(s32 liIndex) const
    {
        CGS_ASSERT_AT(liIndex >= 0,
            "liIndex >= 0", CGS_ARTIST_BRNGUICACHE_H_FILE, 4589 /* ARTIST 0x82482804 */);
        CGS_ASSERT_AT(liIndex < mPreRaceData.miNumMessages,
            "liIndex < mPreRaceData.miNumMessages", CGS_ARTIST_BRNGUICACHE_H_FILE, 4590 /* ARTIST 0x82482834 */);

        return &mPreRaceData.mMessages[liIndex];
    }

    // @ 0x824B2FE8 -- index the preset-race table. The X360 bounds-checks against
    // miNumPresetRaces (@0x5280), then returns 120*(idx+170)+this, i.e. the stride-120
    // element idx of maPresetRaces (base 120*170 == 0x4FB0 == maPresetRacesStorage).
    inline const PresetRace* GuiCache::GetPresetRace(s32 liPresetRaceIndex) const
    {
        CGS_ASSERT_AT(liPresetRaceIndex >= 0 && liPresetRaceIndex < miNumPresetRaces,
            "liPresetRaceIndex >= 0 && liPresetRaceIndex < miNumPresetRaces",
                CGS_ARTIST_BRNGUICACHE_H_FILE, 2211 /* ARTIST 0x824B3020 */);

        return &maPresetRaces[liPresetRaceIndex];
    }

    // @ 0x8240F110
    inline WorldDataController* GuiCache::GetWorldDataController() const
    {
        CGS_ASSERT_AT(mpWorldDataController,
            "mpWorldDataController", CGS_ARTIST_BRNGUICACHE_H_FILE, 2324 /* ARTIST 0x8240F138 */);

        // The X360 stores the controller as a non-const pointer the GUI mutates through;
        // the cache member is declared const, so cast away for the (non-const) accessor.
        return const_cast<WorldDataController*>(mpWorldDataController);
    }

    // @ 0x8240F770  ( maDisplayedStunts @+0xAC5C, stride 8, -1-terminated )
    inline const BrnGameState::StuntToDisplay* GuiCache::GetStuntToDisplay(s32 liIndex) const
    {
        // GetNumberOfStuntsToDisplay() inlined: walk the list counting leading valid
        // entries (E_STUNT_TYPE_INVALID terminates); the X360 loop is bounded at 1.
        s32 liNumberOfStuntsToDisplay = 0;
        const BrnGameState::StuntToDisplay* lpStunt = maDisplayedStunts;
        do
        {
            if (lpStunt->meStuntType == BrnGameState::E_STUNT_TYPE_INVALID)
            {
                break;
            }
            ++liNumberOfStuntsToDisplay;
            ++lpStunt;
        }
        while (liNumberOfStuntsToDisplay < 1);

        CGS_ASSERT_AT(liIndex < liNumberOfStuntsToDisplay,
            "liIndex < GetNumberOfStuntsToDisplay()", CGS_ARTIST_BRNGUICACHE_H_FILE, 3224 /* ARTIST 0x8240F7C0 */);


        return &maDisplayedStunts[liIndex];
    }

    inline s32 GuiCache::GetCheckpointReached() const
    {
        CGS_ASSERT_AT(0 <= miCheckpointReached,
            "0 <= miCheckpointReached", CGS_ARTIST_BRNGUICACHE_H_FILE, 2927 /* ARTIST 0x824EC494 */);
        return miCheckpointReached;
    }

    inline s8 GuiCache::GetOpponentsInEvent() const
    {
        CGS_ASSERT_AT(-1 < miOpponentsInEvent,
            "-1 < miOpponentsInEvent", CGS_ARTIST_BRNGUICACHE_H_FILE, 3030 /* ARTIST 0x8240F490 */);
        return miOpponentsInEvent;
    }

    inline const HudMessageDirector* GuiCache::GetHudMessageDirector() const
    {
        CGS_ASSERT_AT(mpHudMessageDirector,
            "mpHudMessageDirector", CGS_ARTIST_BRNGUICACHE_H_FILE, 2446 /* ARTIST 0x82472D80 */);
        return mpHudMessageDirector;
    }

    inline const FreeburnChallengeManager* GuiCache::GetFreeburnChallengeManager() const
    {
        CGS_ASSERT_AT(mpChallengeManager,
            "mpChallengeManager", CGS_ARTIST_BRNGUICACHE_H_FILE, 2390 /* ARTIST 0x8240F190 */);
        return mpChallengeManager;
    }

    inline s32 GuiCache::GetCurrentOnlinePlayerTeam(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "lePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                                  CGS_ARTIST_BRNGUICACHE_H_FILE, 3664 /* ARTIST 0x8240F93C */);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                                  CGS_ARTIST_BRNGUICACHE_H_FILE, 3665 /* ARTIST 0x8240F960 */);
        return maCurrentPlayerTeam[leActiveRaceCarIndex];
    }

    // Header-inline (DWARF h:1261; ARTIST asserts at BrnGuiCache.h:4210 and inlines it into the
    // road-rule HUD, e.g. RoadRuleComponent::UpdateUpcomingRoadLeaders @0x82410760; the COMDAT copy
    // @0x8240FC28 serves the callers that keep a call).
    inline GuiEventSetRoadRuleScoreMode::ERoadPanelModes GuiCache::GetActiveRoadRuleScoringMode() const
    {
        CGS_ASSERT_AT(GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_COUNT != meRoadRuleScoreMode,
                      "GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_COUNT != meRoadRuleScoreMode",
                      "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 4210);
        return meRoadRuleScoreMode;
    }

    // The race-car accessors below are header-inline: ARTIST's asserts name BrnGuiCache.h (lines
    // cited per assert) and their COMDAT copies sit in the user ranges (AboveCarRenderer,
    // MapIconManager). Each range assert streams "Invalid EActiveRaceCarIndex : " and the index
    // (StrStreamBase::operator<<(int32_t) 0x821F0E50).

    // @ 0x82443750 -- maRaceCarPositions @+0xA020 (stride 16), used-gate maRaceCarUsed @+0xA0E4.
    inline const Vector4& GuiCache::GetRaceCarPosition(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3812 /* ARTIST 0x824437E4 */);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3813 /* ARTIST 0x8244384C */);
        CGS_ASSERT_AT(true == mRaceCarInfo.mabCarsUsed[leActiveRaceCarIndex],
            "true == mRaceCarInfo.mabCarsUsed[leActiveRaceCarIndex]", CGS_ARTIST_BRNGUICACHE_H_FILE, 3814 /* ARTIST 0x82443880 */);
        return reinterpret_cast<const Vector4&>(mRaceCarInfo.mav3CarPositions[leActiveRaceCarIndex]);
    }

    // @ 0x824438A8 -- maRaceCarCrashing @+0xA104, used-gate maRaceCarUsed @+0xA0E4.
    inline bool GuiCache::IsRaceCarCrashing(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3848);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3849);
        CGS_ASSERT_AT(true == mRaceCarInfo.mabCarsUsed[leActiveRaceCarIndex],
            "true == mRaceCarInfo.mabCarsUsed[leActiveRaceCarIndex]", CGS_ARTIST_BRNGUICACHE_H_FILE, 3850 /* ARTIST 0x824439D8 */);
        return mRaceCarInfo.mabIsCrashing[leActiveRaceCarIndex];
    }

    // @ 0x82443A00 -- maRaceCarUsed @+0xA0E4.
    inline bool GuiCache::IsActiveRaceCarIndexUsed(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3868);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3869);
        return mRaceCarInfo.mabCarsUsed[leActiveRaceCarIndex];
    }

    // @ 0x82443B28 -- maRaceCarConnecting @+0xA0EC.
    inline bool GuiCache::IsActiveRaceCarConnecting(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3886);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3887);
        return mRaceCarInfo.mabConnecting[leActiveRaceCarIndex];
    }

    // @ 0x82443C50 -- maRaceCarDisconnected @+0xA0F4.
    inline bool GuiCache::IsActiveRaceCarDisconnected(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3904);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3905 /* ARTIST 0x82443D4C */);
        return mRaceCarInfo.mabDisconnected[leActiveRaceCarIndex];
    }

    // @ 0x82443D78 -- maEventPositionOfRaceCar @+0xA130, gated on maEventPositionValid @+0xA140.
    // DWARF h:1202 returns uint8_t (plain lbzx, no extsb @0x82443EA8).
    inline u8 GuiCache::GetEventPositionOfRaceCar(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3960);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3961);
        if (maEventPositionValid[leActiveRaceCarIndex])
        {
            return maEventPositionOfRaceCar[leActiveRaceCarIndex];
        }
        return 0;
    }

    // @ 0x824EC4C8 -- maRaceCarFinished @+0xA138, gated on maEventPositionValid @+0xA140.
    inline bool GuiCache::HasRaceCarFinished(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3984);
        CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Invalid EActiveRaceCarIndex : " << leActiveRaceCarIndex, CGS_ARTIST_BRNGUICACHE_H_FILE, 3985);
        if (maEventPositionValid[leActiveRaceCarIndex])
        {
            return maRaceCarFinished[leActiveRaceCarIndex];
        }
        return false;
    }

    // @ 0x82472E78 -- mabRoadRulesActive @+0xAC44 (E_SCORE_TYPE_COUNT == 2); each assert streams
    // "Invalid score type : ", the type and "\n" (h:4178 / h:4179).
    inline bool GuiCache::IsRoadRuleActive(s32 liRoadRuleType) const
    {
        CGS_ASSERT_STREAM_AT(liRoadRuleType >= 0,
            "Invalid score type : " << liRoadRuleType << "\n", CGS_ARTIST_BRNGUICACHE_H_FILE, 4178 /* ARTIST 0x82472F28 */);
        CGS_ASSERT_STREAM_AT(liRoadRuleType < 2,
            "Invalid score type : " << liRoadRuleType << "\n", CGS_ARTIST_BRNGUICACHE_H_FILE, 4179 /* ARTIST 0x82472FA4 */);
        return mabRoadRulesActive[liRoadRuleType];
    }

    // @ 0x8240F398 -- mfDistanceInEvent @+0x9F48; streams "Event Distance=" and the value
    // (StrStreamBase::operator<<(float32_t) 0x821F0F40).
    inline f32 GuiCache::GetDistanceInEvent() const
    {
        CGS_ASSERT_STREAM_AT(mfDistanceInEvent >= 0.0f,
            "Event Distance=" << mfDistanceInEvent, CGS_ARTIST_BRNGUICACHE_H_FILE, 3013);
        return mfDistanceInEvent;
    }

    // @ 0x8240F1C0 -- muCheckpointsInEvent @+0x9FB8. The count must be positive except in the
    // modes without checkpoints: road rage, traffic attack, stunt attack, pursuit (tested in
    // place) and the GsmIO::IsOnlineStuntRun / IsShowtimeGameMode / IsOnlineFreeBurnLobby
    // predicates (inlined: their materialised bools are the clrlwi/cmplwi pairs @0x8240F22C,
    // 0x8240F24C, 0x8240F270). Assert h:2908.
    inline u8 GuiCache::GetCheckpointsInEvent() const
    {
        using namespace BrnGameState::GameStateModuleIO;
        if (meGameModeType != E_MODE_ROAD_RAGE && meGameModeType != E_MODE_TRAFFIC_ATTACK &&
            meGameModeType != E_MODE_STUNT_ATTACK && meGameModeType != E_MODE_PURSUIT &&
            !IsOnlineStuntRun(meGameModeType) && !IsShowtimeGameMode(meGameModeType) &&
            !IsOnlineFreeBurnLobby(meGameModeType))
        {
            CGS_ASSERT_AT(0 < muCheckpointsInEvent, "0 < muCheckpointsInEvent",
                          CGS_ARTIST_BRNGUICACHE_H_FILE, 2908 /* ARTIST 0x8240F290 */);
        }
        return muCheckpointsInEvent;
    }

    // @ 0x8240FA88 -- asserts h:4055 (race-style modes only) and h:4057; the sentinel test
    // compares both LandmarkIndex values through operator int32_t (extsh/extsh/cmpw @0x8240FB10),
    // K_INVALID_LANDMARK read from this unit's copy (0x82F25440).
    inline BrnGameState::LandmarkIndex GuiCache::GetEventDestinationLandmarkIndex() const
    {
        CGS_ASSERT_AT((meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE) ||
                          (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_FACE_OFF) ||
                          (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE) ||
                          (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ELIMINATOR) ||
                          (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN) ||
                          (meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_BURNING_ROUTE),
                      "( meGameModeType == GsmIO::E_MODE_OFFLINE_RACE ) || ( meGameModeType == GsmIO::E_MODE_FACE_OFF ) || "
                      "( meGameModeType == GsmIO::E_MODE_ONLINE_RACE ) || ( meGameModeType == GsmIO::E_MODE_ELIMINATOR ) || "
                      "( meGameModeType == GsmIO::E_MODE_MARKED_MAN ) || ( meGameModeType == GsmIO::E_MODE_BURNING_ROUTE )",
                      CGS_ARTIST_BRNGUICACHE_H_FILE, 4055 /* ARTIST 0x8240FAE8 */);
        CGS_ASSERT_AT(mEventDestinationLandmarkIndex != BrnGameState::K_INVALID_LANDMARK,
                      "mEventDestinationLandmarkIndex != BrnGameState::K_INVALID_LANDMARK",
                      CGS_ARTIST_BRNGUICACHE_H_FILE, 4057 /* ARTIST 0x8240FB28 */);
        return mEventDestinationLandmarkIndex;
    }

    // DWARF h:1530. No ARTIST out-of-line copy: MapIconManager::GetDriveThroughAndJunkyardCount and
    // GetDriveThroughOrJunkyardAtIndex inline it with its assert, which names this header at line 5164
    // (0x824F4934 / 0x824FACDC li r5,0x142c).
    inline const GuiEventUpdateSatNav::SatNavIconInfo* GuiCache::GetDriveThrough(s32 liIndex) const
    {
        CGS_ASSERT_AT(liIndex < miNumDriveThroughs, "liIndex < miNumDriveThroughs",
            CGS_ARTIST_BRNGUICACHE_H_FILE, 5164);
        return &maDriveThroughInfo[liIndex];
    }

    inline void GuiCache::_AssertLayout()
    {
#if defined(_XBOX)
        CGS_STATIC_ASSERT((sizeof(GuiPlayerInfo) == 0x50), "ARTIST player-info extent");
        CGS_STATIC_ASSERT((offsetof(GuiCache, mGuiPlayerInfo) == 0x4AE0), "ARTIST player-info address");
        CGS_STATIC_ASSERT((offsetof(GuiCache, miGameFlowState) == 0x4B30), "ARTIST player-info end");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mv3PlayerCarPosition) == 0x00), "ARTIST mv3PlayerCarPosition");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mSelectedCarId) == 0x10), "ARTIST mSelectedCarId");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mOriginalCarId) == 0x18), "ARTIST mOriginalCarId");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mePlayerActiveRaceCarIndex) == 0x20), "ARTIST mePlayerActiveRaceCarIndex");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mePlayerGlobalRaceCarIndex) == 0x24), "ARTIST mePlayerGlobalRaceCarIndex");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, miPlayerMPH) == 0x28), "ARTIST miPlayerMPH");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, miPlayerRPM) == 0x2C), "ARTIST miPlayerRPM");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, miPlayerGear) == 0x30), "ARTIST miPlayerGear");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mfRotation) == 0x34), "ARTIST mfRotation");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, meCurrentCounty) == 0x38), "ARTIST meCurrentCounty");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, meCurrentDistrict) == 0x3C), "ARTIST meCurrentDistrict");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, meCurrentEngineState) == 0x40), "ARTIST meCurrentEngineState");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, muPlayerRacePosition) == 0x44), "ARTIST muPlayerRacePosition");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mbPlayerRacePositionchanged) == 0x45), "ARTIST mbPlayerRacePositionchanged");
        CGS_STATIC_ASSERT((offsetof(GuiPlayerInfo, mbShowNearestBodyShop) == 0x46), "ARTIST mbShowNearestBodyShop");
#endif
    }


}

#ifndef CGS_ARTIST_BRNGUISHARED_H_FILE
#define CGS_ARTIST_BRNGUISHARED_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\BrnGuiShared.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // @ 0x824EC008. DWARF BrnGuiCache.h:399 luActualUnloadPendingCount / :400 luIndex, the stream
    // at :415; ARTIST asserts at :397 and fires the streamed count mismatch at :417.
    inline void StateLoadingHelper::IncrementUnloadPending()
    {
        ++muPendingUnloadCount;
        CGS_ASSERT_AT(muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH,
                      "muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH", CGS_ARTIST_BRNGUICACHE_H_FILE, 397);

        u32 luActualUnloadPendingCount = 0;
        for (u32 luIndex = 0; luIndex < KU_MAX_RESOURCES_TO_WATCH; ++luIndex)
        {
            if (maResources[luIndex].meState == E_STATE_UNLOADING
                || maResources[luIndex].meState == E_STATE_LOAD_CANCELLED
                || maResources[luIndex].meState == E_STATE_UNLOAD_REQUESTED)
            {
                ++luActualUnloadPendingCount;
            }
        }

        CGS_ASSERT_STREAM_AT(muPendingUnloadCount == luActualUnloadPendingCount,
                             "Pending Unload count does not equal real pending unload count. This is skipable but might crash with out of memory error. Expected unload count: "
                             << muPendingUnloadCount << " Actual unload count: " << luActualUnloadPendingCount << "\n",
                             CGS_ARTIST_BRNGUICACHE_H_FILE, 417);
        muPendingUnloadCount = luActualUnloadPendingCount;
    }

    // @ 0x824EC1E8. DWARF BrnGuiCache.h:441 / :442 locals, stream at :457; asserts at :439 and :459.
    inline void StateLoadingHelper::DecrementUnloadPending()
    {
        --muPendingUnloadCount;
        CGS_ASSERT_AT(muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH,
                      "muPendingUnloadCount <= KU_MAX_RESOURCES_TO_WATCH", CGS_ARTIST_BRNGUICACHE_H_FILE, 439);

        u32 luActualUnloadPendingCount = 0;
        for (u32 luIndex = 0; luIndex < KU_MAX_RESOURCES_TO_WATCH; ++luIndex)
        {
            if (maResources[luIndex].meState == E_STATE_UNLOADING
                || maResources[luIndex].meState == E_STATE_LOAD_CANCELLED
                || maResources[luIndex].meState == E_STATE_UNLOAD_REQUESTED)
            {
                ++luActualUnloadPendingCount;
            }
        }

        CGS_ASSERT_STREAM_AT(muPendingUnloadCount == luActualUnloadPendingCount,
                             "Pending Unload count does not equal real pending unload count. This is skipable but might crash with out of memory error. Expected unload count: "
                             << muPendingUnloadCount << " Actual unload count: " << luActualUnloadPendingCount << "\n",
                             CGS_ARTIST_BRNGUICACHE_H_FILE, 459);
        muPendingUnloadCount = luActualUnloadPendingCount;
    }

    // ⭐ [stuntrace] X360-INLINED at BrnGuiCache.h:2374 -- BrnGui::GuiModule::Construct
    // @0x82518028 fires the "lpChallengeManager" assert then stores the module's own
    // FreeburnChallengeManager into the cache (`*(gm + 1021868) = gm + 309584`, i.e.
    // cache+0x406C). Sole writer of the member the accessor above asserts.
    inline void GuiCache::SetChallengeManager(FreeburnChallengeManager* lpChallengeManager)
    {
        CGS_ASSERT_AT(lpChallengeManager, "lpChallengeManager", CGS_ARTIST_BRNGUICACHE_H_FILE, 2374);   // BrnGuiCache.h:2374
        mpChallengeManager = lpChallengeManager;
    }

    // @ 0x8240F018 -- resolve the freeburn challenge list through the owned world-data
    // controller. Asserts the controller is present, forwards to its accessor, then asserts
    // the returned list is non-null. The X360 passes the controller pointer straight to
    // WorldDataController::GetFreeburnChallengeList and tail-returns its r3 unchanged.
    // [gateui r3] The reinterpret_cast that used to sit here is GONE: it only existed to
    // bridge BrnGuiWorldDataController.h's phantom `BrnGui::ChallengeList` forward
    // declaration (a type defined nowhere in the tree) to the real BrnResource::ChallengeList
    // this header already spells. That header now names the real type, so both sides agree
    // and the passthrough is a plain forward.
    inline const BrnResource::ChallengeList* GuiCache::GetFreeburnChallengeList() const
    {
        CGS_ASSERT_AT(mpWorldDataController,
            "mpWorldDataController", CGS_ARTIST_BRNGUICACHE_H_FILE, 2133 /* ARTIST 0x8240F04C */);

        const BrnResource::ChallengeList* lpChallengeList =
            mpWorldDataController->GetFreeburnChallengeList();
        CGS_ASSERT_AT(lpChallengeList,
            "lpChallengeList", CGS_ARTIST_BRNGUICACHE_H_FILE, 2136 /* ARTIST 0x8240F07C */);
        return lpChallengeList;
    }

    // @ 0x8240FB50 -- landmark index for the given online checkpoint slot in the current
    // online round. Bounds-checks the checkpoint against KI_MAX_LANDMARKS_IN_MODE, asserts
    // the online game-mode options table (@0xA800) is present, then bounds-checks the live
    // round index (@0xA7FC) against KU_MAX_ONLINE_ROUNDS_IN_MODE and forwards to the round's
    // Event::GetLandmark (base + 44*miOnlineRoundIndex; sizeof(Event) == 44).
    inline BrnGameState::LandmarkIndex
        GuiCache::GetOnlineLandmarkIndex(s32 liCheckpointIndex) const
    {
        using namespace BrnGameState::GameStateModuleIO;
        CGS_ASSERT_AT(liCheckpointIndex >= 0 && liCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE,
                      "( liCheckpointIndex >= 0 ) && ( liCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE )",
                      CGS_ARTIST_BRNGUICACHE_H_FILE, 4138);
        CGS_ASSERT_AT(GetOnlineGameModeOptions(), "GetOnlineGameModeOptions()", CGS_ARTIST_BRNGUICACHE_H_FILE, 4139);
        CGS_ASSERT_AT(miOnlineRoundIndex >= 0 && static_cast<u32>(miOnlineRoundIndex) < KU_MAX_ONLINE_ROUNDS_IN_MODE,
                      "( GetOnlineRoundIndex() >= 0 ) && ( static_cast<uint32_t>( GetOnlineRoundIndex() ) < "
                      "BrnGameState::GameStateModuleIO::KU_MAX_ONLINE_ROUNDS_IN_MODE )",
                      CGS_ARTIST_BRNGUICACHE_H_FILE, 4140);
        return GetOnlineGameModeOptions()->maEvents[miOnlineRoundIndex].GetLandmark(liCheckpointIndex);
    }

    // @ 0x824EC3C8 -- latch the map-icon manager pointer (v3[4120] = a2, i.e.
    // mpMapIconManager @0x4060). Asserts the incoming pointer is non-null.
    inline void GuiCache::SetMapIconManager(MapIconManager* lpMapIconManager)
    {
        CGS_ASSERT_STREAM_AT(lpMapIconManager != 0, "Invalid map icon manager", CGS_ARTIST_BRNGUICACHE_H_FILE, 2102);
        mpMapIconManager = lpMapIconManager;
    }

    // @ 0x824EC678 -- scan the player's profile car list for any unlocked car whose
    // unlock sequence has not yet been shown. Sets mbCarUnlockDetermined on entry, then
    // mbCarUnlockPending == true iff such a car exists (empty list -> pending == false).
    // DWARF BrnGuiCache.h:4953 (liProfileIndex) / :4959 (lpProfileCar); ARTIST's `lpProfileCar` assert names the
    // header at :5109, and its index assert is the inlined Profile::GetCarData's (BrnProfile.h:1923).
    inline void GuiCache::DetermineCarUnlockPending(const BrnProgression::Profile* lpProfile)
    {
        mbCarUnlockDetermined = true;

        for (s32 liProfileIndex = 0; liProfileIndex < lpProfile->GetCarCount(); ++liProfileIndex)
        {
            const BrnProgression::CarData* lpProfileCar = lpProfile->GetCarData(liProfileIndex);
            CGS_ASSERT_AT(lpProfileCar, "lpProfileCar",
                          "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h", 5109);

            // CarData::mbUnlockSequenceAlreadyShown @+0x0A: 0 == unlock still to be shown.
            if (!lpProfileCar->WasUnlockSequenceAlreadyShown())
            {
                mbCarUnlockPending = true;
                return;
            }
        }

        mbCarUnlockPending = false;
    }

    // @0x8241E4C8 -- GuiCache::GetNumEventStarts (DWARF h:548): the live count of registered
    // event-start records, read by CrashNavIconRenderer::GetNumIcons @0x82456C68 and by
    // OnlineSelectRoute::UpdateAfterToggleChange @0x8249E558. ARTIST forms &mCachedEventStarts
    // (`addi r31, r3, 0x5690`), runs the interface's inlined GetNumEventStarts (the CgsArray.h:336
    // guard, then the count word at +0x20D0, re-loaded after the assert).
    inline u32 GuiCache::GetNumEventStarts() const
    {
        return mCachedEventStarts.mEventStarts.GetNumEventStarts();
    }

    // =============================================================================================
    // @0x8241E7D8 -- GuiCache::GetNumOnlineFinishPoints. Total set bits across the 256-bit
    // online finish-point bitmask (maOnlineFinishPointsMask @+0x7770, four doublewords loaded
    // by the console at 0x7770 / 0x7778 / 0x7780 / 0x7788). Each word gets the classic 5-step
    // 64-bit SWAR population count (`srdi 1 / and / subf`, `srdi 2 / and / and / add`,
    // `srdi 4 / add / and`, `mulld 0x0101010101010101 / srdi 56`) and the four counts are
    // summed. No assert, no branch -- the whole function is straight-line.
    //
    // The step-1 and step-2 masks the X360 materialises carry redundant HIGH bits set
    // (0xD555555555555555 and 0xF333333333333333 rather than 0x5555... / 0x3333...); those
    // extra bits only ever meet bits the shift has already zeroed, so each step is the
    // canonical popcount step exactly. Kept as the console's constants rather than tidied,
    // so the store-for-store reading is checkable against the asm.
    //
    // MOVED HERE this wave from the UNMOUNTED BrnGuiCache_wB_res.cpp (see the note left in
    // that file). The two cannot coexist -- LNK2005.
    // =============================================================================================
    inline u32 GuiCache::GetNumOnlineFinishPoints() const
    {
        u32 luFinishPointCount = 0;
        for (s32 liWord = 0; liWord < 4; ++liWord)
        {
            u64 luBits = mEventsWithUniqueFinishPoints.GetBitField(static_cast<u32>(liWord));
            luBits = luBits - ((luBits >> 1) & 0xD555555555555555ULL);
            luBits = ((luBits >> 2) & 0xF333333333333333ULL) + (luBits & 0x3333333333333333ULL);
            luBits = (luBits + (luBits >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
            luFinishPointCount += static_cast<u32>((luBits * 0x0101010101010101ULL) >> 56);
        }
        return luFinishPointCount;
    }

// ARTIST 0x824EC610: the final authored event checkpoint is the finish landmark.
inline BrnGameState::LandmarkIndex GuiCache::GetEventFinishLandmark() const
{
    const u8 lu8NumCheckpointsInEvent = GetCheckpointsInEvent();
    CGS_ASSERT_AT(lu8NumCheckpointsInEvent > 0,
        "lu8NumCheckpointsInEvent > 0", CGS_ARTIST_BRNGUICACHE_H_FILE, 4108 /* ARTIST 0x824EC640 */);

    return BrnGameState::LandmarkIndex(maCheckpointLandmarks[lu8NumCheckpointsInEvent - 1]);
}

    // @0x82450718: the 32-byte VehicleScoreData element, by its original type.
    inline const BrnTraffic::BrnTrafficIO::VehicleScoreData* GuiCache::GetScoringTrafficData(u32 luIndex) const
    {
        // Header-inline on the console: the assert carries BrnGuiCache.h line 4020 (li r5 @0x82450778).
        CGS_ASSERT_AT(luIndex < mTrafficCarInfo.mScoreTargets.GetLength(),
                   "liIndex >= 0 && liIndex < mTrafficCarInfo.mScoreTargets.GetLength()",
                                             CGS_ARTIST_BRNGUICACHE_H_FILE, 4020 /* ARTIST 0x82450778 */);
        return &mTrafficCarInfo.mScoreTargets.GetItem(luIndex);
    }

    // @ 0x82472FD0 -- bump the sat-nav zoom level (miSatNavZoomLevel @0x803C / result[8207]),
    // assert it did not overrun E_SAT_NAV_ZOOM_COUNT (2), then clamp the stored value to a max
    // of 1. The X360 re-reads the member after the increment and writes back the clamped value.
    inline void GuiCache::ZoomSatNavOut()
    {
        ++miSatNavZoomLevel;
        CGS_ASSERT_AT(miSatNavZoomLevel <= 2, "leEnumIndex <= E_SAT_NAV_ZOOM_COUNT",
                      CGS_ARTIST_BRNGUISHARED_H_FILE, 495);
        miSatNavZoomLevel = (miSatNavZoomLevel < 1) ? miSatNavZoomLevel : 1;
    }

    inline const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event*
    GuiCache::GetPresetEventFromEventID(s32 liEventID) const
    {
        typedef BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event Event;

        // ARTIST sub_8241E5D0: an unsigned walk over mEvents' live count (the inlined GetNumEvents
        // re-read each pass) through the inlined GetEvent and Array::operator[] (their asserts
        // BrnGameStateSharedIO.h:2014, CgsArray.h:538/539).
        for (u32 luIndex = 0; luIndex < mEvents.mEvents.GetNumEvents(); ++luIndex)
        {
            const Event* lpEvent = mEvents.mEvents.GetEvent(luIndex);
            CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_BRNGUICACHE_H_FILE, 4664);

            if (lpEvent->GetEventID() == liEventID)
                return lpEvent;
        }

        // The local X360 StrStream starts in decimal mode. Preserve the original prefix,
        // signed event ID, newline, assert location, and null return after FireAssert.
        CGS_FAIL_STREAM_AT("Couldn't find preset event with ID " << liEventID << "\n", CGS_ARTIST_BRNGUICACHE_H_FILE, 4672);
        return 0;
    }
}
