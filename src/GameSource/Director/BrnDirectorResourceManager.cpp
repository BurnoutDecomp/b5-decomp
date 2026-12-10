// ============================================================================
// GameSource/Director/BrnDirectorResourceManager.cpp
//
// BrnDirector::DirectorResourceManager -- the out-of-line bodies.
//
// ⭐ REWRITTEN 2026-07-31 (shot-group wave). What used to be in this file was a
// reconstruction of the CONSTRUCTOR @0x827DEB98 written through raw console byte offsets
// (`*(void**)(base + 552) = vtable; for (off = 568; off <= 1592; off += 16) ...`), over a
// LOCAL `struct DirectorResourceManager { DirectorResourceManager(); };` re-declaration.
// It was never mountable: those are 4-byte-pointer console offsets, so on x64 it would
// have scribbled across the live class and the DirectorModule that embeds it, and its
// ctor collided at link with the header's implicit one (LNK2005 vs BrnGameModule.obj).
//
// That whole TU is now OBSOLETE rather than merely wrong: the header declares all 65
// shot-group slots as real members, so the console's "default-construct 65 sub-objects at
// stride 0x10, one of them with a different element ctor" IS the compiler-generated
// default constructor, member by member, in the same order. There is nothing left for a
// hand-written ctor to do. (The element ctors it called through -- sub_827DC838 and
// sub_827DC8C8 -- are now named: Attrib::Gen::shotgroup(Collection*, owner) and
// Attrib::Gen::cameradefaults(Collection*, owner).)
//
// ⚠️ ONE CONSOLE BEHAVIOUR THE IMPLICIT CTOR DROPS, deliberately: the console ctor also
// clears bytes 1608..1627 (std/std/stw == the whole 20-byte Attrib::RefSpec
// mAfterTouchCam). Attrib::RefSpec's own default ctor zeroes all three of its fields by
// name, so the effect is reproduced -- but by RefSpec, not here.
//
// What lives here now are the manager's genuinely out-of-line members. Two of them are
// X360-attested symbols; the rest are the ones the header cannot define inline because
// BrnDirector::ICEWrapper is only forward-declared there (its home drags the whole ICE
// manager/camera/editor cone and forward-declares this class in return).
//
// ⭐ MOUNTED 2026-08-01 (Prepare wave). The blocker was never this file's own code: it was
// that the five ICE-cone bodies dragged six unresolved externals (MakeICEMovieId,
// ICEWrapper::GetICETakeData / GetAuthor,
// ICEAuthor::FindEditedTakeFromGuid, ICEList::GetICETakeDataFromGuid) into the link. Those
// five moved VERBATIM to BrnDirectorResourceManagerICE.cpp, which stays out of the link;
// nothing was stubbed and nothing was invented. What is left here -- GetEventIntroShots and
// the real Prepare @0x8225CA08 -- is self-contained.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/BrnDirectorResourceManager.cpp"
#include "GameSource/Director/BrnDirectorResourceManager.h"
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp"  // Prepare's r4
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"  // RequestInterface<512> builders
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"            // GameDataAssetEvent (the two list replies)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"// AcquireResourceResponse
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h" // AttribSysRequestInterface<512>::RegisterVault
#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // the one-shot bank diagnostic
#include "GameSource/AttribSys/Generated/classes/aftertouchcam.h"      // the mAfterTouchCam class key
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"    // KU_BURNOUTCARASSET_CLASS_KEY (GetVehicleInfoRef)
#include "SharedClasses/DataLists/VehicleList.h"                       // VehicleList::GetVehicleData (GetVehicleInfoRef)
#include "SharedClasses/DataLists/VehicleListEntry.h"                  // VehicleListEntry::GetAttribCollectionKeyHash
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"  // Attrib::StringToKey
#include "SharedClasses/DataLists/ICEList.h"                            // ICEResourceMgr::GetTakeData's dictionary lookup

namespace BrnDirector
{

namespace
{
    // Prepare's own immediates, named. All four are literal `li` operands in the asm.
    const s32 KI_EVENTID_CAMERA_VAULT   = 0;   // the AcquireResource("CameraVault") event id
    const s32 KI_EVENTID_VEHICLE_LIST   = 1;   // GetVehicleList's
    const s32 KI_EVENTID_ICE_LIST       = 2;   // GetICEList's
    const s32 KI_CAMERA_VAULT_POOL_ID   = 5;   // `li r10, 5` -- the GameData resource pool

    // The receiver-queue event TYPE ids the stage-2 drain switches on (the `cmpwi r3, N`
    // chain at 0x8225CB64): the shared CgsResource acquire reply, and the two GameData
    // response ids GameDataModule::ProcessGetGameDataEvent stamps (52 VehicleList,
    // 64 ICEList).
    const s32 KI_EVENT_ACQUIRE_RESOURCE = 4;
    const s32 KI_EVENT_GET_VEHICLE_LIST = 52;
    const s32 KI_EVENT_GET_ICE_LIST     = 64;

    // ========================================================================================
    // [RESOLVED 2026-08-01 -- the PC DATA GATE that used to live here is GONE]
    //
    // Prepare bakes 100 asserts in stage 4: 63 IsValid() statements (over 26 distinct slots,
    // mRankUpGroup twice thanks to the console's own copy-paste bug) and 37 Num_ShotList()
    // minimum-count statements. Until today the count half could not pass and was held behind
    // a KB_PC_ATTRIB_ARRAY_LENGTHS_VALID bool, because every array attribute in every ported
    // vault reported exactly ONE element.
    //
    // The cause was in the PC vault PORT, and the previous diagnosis of it was WRONG in a way
    // worth recording: it read "widen the entry stride to 24 in BOTH the transcoder and
    // Attrib::CollectionLoadData::Entry". The record does NOT widen. The serialised entry is
    // 16 bytes on x64 exactly as on the X360 --
    //     { u64 mKey; u32 muValue; u16 muTypeIndex; u8 mu8Flags; u8 mu8Pad }
    // -- because muValue is a POINTER SLOT INSIDE A SERIALISED RECORD, and Vault::Initialize's
    // PtrN type-3 case rebases it with a 32-BIT store (attribloadandgo.cpp; the resource heap
    // lives below 4 GB, the committed PointerFromU32 convention). attribsys_transcode.py was
    // byte-swapping that slot as one u64 because a PtrN record names it, which walked
    // mu8Flags off +0x0E; Attrib::Node::GetCount then took its `(muFlags & 0x2) == 0`
    // non-array exit for every attribute in the vault.
    //
    // Fixed in the porter (attribsys_transcode.py walk_attribute_header) and CAMERAS.BUNDLE /
    // SURFACELIST.BIN / WORLDVAULT.BIN re-emitted. Oracle: over the 74 entries the X360 and
    // the Remaster's shipped LE vaults share by collection key, {u32,u16,u8,u8} agrees 74/74
    // and one-u64 0/74. mGameIntroGroup("606002") now reports 3 shots -- guids 610132
    // Intro_FlyCam_Loop / 605855 DMV_IntroA / 605858 DMV_IntroB -- and all 37 count asserts
    // are armed and passing. Nothing in this file or in the AttribSys runtime changed.
    // ========================================================================================
}


// ⚠️ THE FIVE ICE-CONE BODIES MOVED OUT 2026-08-01, verbatim, to the sibling
// BrnDirectorResourceManagerICE.cpp (GetKeyAnim / GetICEAuthor /
// GetKeyAnimFromGuid). They are ONE console TU with what is left here; the split exists
// only so this file can be mounted for Prepare without pulling six unresolved ICE externals
// into the link, and it must be merged back when the ICE take-runtime group lands. See that
// file's header for why a split and not six link stubs.

// ----------------------------------------------------------------------------
// @0x821F6A00 -- BrnDirector::ICEResourceMgr::GetTakeData(CgsResource::ID) const
//
// ⭐ THE ONE BRIDGE between the ICE take runtime and the loaded take dictionaries.
// Every ICETake resolves its data through this virtual (ICETake::SetSubTake calls
// vtable slot 0 with the guid). Never stub it to `return 0`: a null return here is a
// legal answer that every caller null-checks, so a take that IS resident would simply
// never play, with no crash and no assert.
//
//     lwz r30, 4(r3)       ; ICEResourceMgr::mpResourceManager
//     lwz r3,  0x220(r30)  ; mpICEDictionaryList          (DirectorResourceManager +544)
//     bl  BrnResource::ICEList::GetICETakeData            ; r4 = the key, passed through
//     if (!result) return 0
//     lwz r11, 0x230(r30)  ; mpICEWrapper                 (DirectorResourceManager +560)
//     lwz r4,  8(r31)      ; foundTake->miGuid
//     addi r3, r11, 0x2750 ; &mpICEWrapper->mAuthor
//     bl  ICE::ICEAuthor::FindEditedTakeFromGuid
//     return result ? result : foundTake
//
// ⚠️ [marked deviation] the ICEAuthor overlay is OMITTED, not stubbed away. It is the
// in-game take editor's "an edit of this take is open, play that instead" override,
// and ICEAuthor has no instance on this build (BrnDirectorICEWrapper.cpp is unmounted,
// so the wrapper constructor never builds the ICE manager or its editor), so
// FindEditedTakeFromGuid would return 0 for every guid and the console would fall
// straight through to the dictionary take -- which is what this returns. Restoring the
// two lines is mechanical once BrnDirectorICEWrapper.cpp + ICEAuthorTakeOps.cpp land
// (DirectorResourceManager::GetKeyAnimFromGuid in BrnDirectorResourceManagerICE.cpp
// already spells the identical pair).
// ----------------------------------------------------------------------------
const ICE::ICETakeData* ICEResourceMgr::GetTakeData(CgsResource::ID lId) const
{
    const BrnResource::ICEList& lrICEList = mpResourceManager->GetICEList();

    // The console never converts: the id arrives in r4 and is handed to
    // ICEList::GetICETakeData in the same register (which is why Hex-Rays shows the
    // call as taking no argument). CgsResource::ID is the 64-bit hash and
    // DictEntry::DictionaryKey is s64, so the source-level spelling of that identity
    // is the reinterpretation below. (Measured on the shipped dictionary: every one of
    // the 549 keys is a zero-extended 32-bit value, e.g. 0x00000000F01FF01D for
    // Intro_FlyCam_Loop -- so the two widths agree on real data too.)
    return lrICEList.GetICETakeData(
        static_cast<CgsContainers::DictEntry::DictionaryKey>(lId.GetHash()));
}

// @0x821F6A60 -- BrnDirector::ICEResourceMgr::GetTakeData(s32) const
//
// ⭐ RESOLVED 2026-08-05 (the junkyard-reveal wave). The previous banner here said "the
// ARTIST image contains no out-of-line body for it and no call site" and returned null.
// BOTH claims were false, and the null was load-bearing: ICETake::SetSubTake dispatches
// vtable SLOT 0 with the assembly track's take number, and the image's vtable at
// 0x820CEA3C reads {slot 0 = 0x821F6A60, slot 1 = 0x821F6A00} -- MSVC lays adjacent
// overloaded virtuals in REVERSE declaration order, so the second-declared s32 overload
// is slot 0, and 0x821F6A60 is simply UNNAMED in the export set (the known holes class).
// Its nine instructions, read out of the unpacked .i64:
//
//     lwz  r30, 4(r3)       ; mpResourceManager
//     mr   r31, r4          ; the guid
//     lwz  r11, 0x230(r30)  ; mpICEWrapper            (DirectorResourceManager +560)
//     addi r3, r11, 0x2750  ; &mpICEWrapper->mAuthor
//     bl   0x82531878       ; ICE::ICEAuthor::FindEditedTakeFromGuid
//     cmplwi/bne            ; edited copy wins
//     mr   r4, r31
//     lwz  r3, 0x220(r30)   ; mpICEDictionaryList     (DirectorResourceManager +544)
//     bl   0x8267BEC0       ; BrnResource::ICEList::GetICETakeDataFromGuid
//
// i.e. the s32 overload is the take-GUID resolve (the miGuid walk), where the ID
// overload above is the dictionary-KEY (name-hash) resolve. With the null body, every
// assembly-driven take -- the whole authored game-intro reveal is one -- failed its
// sub-take bind each frame ("lpSubTakeData" x462/run) and froze on its Prepare seek.
//
// ⚠️ [marked deviation] the ICEAuthor overlay is OMITTED here for exactly the reason
// the ID overload above documents: ICEAuthor has no instance on this build, so
// FindEditedTakeFromGuid would answer null for every guid and the console falls
// through to the dictionary walk -- which is what this returns. Restore the pair when
// BrnDirectorICEWrapper.cpp lands.
const ICE::ICETakeData* ICEResourceMgr::GetTakeData(s32 liTakeIndex) const
{
    return mpResourceManager->GetICEList().GetICETakeDataFromGuid(liTakeIndex);
}

// ----------------------------------------------------------------------------
// @0x821F6AB8 -- BrnDirector::DirectorResourceManager::GetEventIntroShots.
//
// Reconstructed 2026-07-31 from the export, jump table and all: 18 cases over
// jpt_821F6AF0, r4 = the mode, r5 = lbCarInFront, every arm an `addi r3,r31,<offset>`.
// It is one of only SEVEN out-of-line DirectorResourceManager symbols in the image.
//
// ⭐ IT IS ALSO AN INDEPENDENT CONFIRMATION OF NINE MEMBER OFFSETS: 0x238/0x248/0x268/
// 0x278/0x2B8/0x2D8/0x2E8 and 0x258 land exactly on mRaceStartGroup /
// mRoadRageStartGroup / mOnlineRaceStart / mBurningRouteStartGroup /
// mOnlineLobbyStartGroup / mStuntRaceStartGroup / mMarkedManStartGroup /
// mRaceStartRivalInFrontGroup, which is the head of the DWARF declaration order the
// 65-slot table is built on.
//
// ⚠️ TWO CONSOLE ODDITIES, REPRODUCED, DO NOT "FIX":
//   * E_MODE_ELIMINATOR (6) is NOT a case -- it falls into the default arm and fires the
//     "Invalid Event Requested" assert (cpp:615) before returning the race group. The
//     manager has an mEliminatorStartGroup (+664) and this function never returns it.
//   * mSurvivorStartGroup (+648), mTrafficAttackStartGroup (+680) and mPursuitStartGroup
//     (+712) are likewise never returned here: E_MODE_PURSUIT (4) and
//     E_MODE_TRAFFIC_ATTACK (9) both route to the plain race pair instead.
// (Both are consistent with those four groups being driven from somewhere else, or with
// them being dead vault entries; either way this function's behaviour is what it is.)
//
// ⚠️ The default arm falls THROUGH the assert into the same tail as 0/1/4/9 -- it does
// not return early. That is the console's `goto LABEL_9`.
// ----------------------------------------------------------------------------
const Attrib::Gen::shotgroup& DirectorResourceManager::GetEventIntroShots(
    s32 liEventMode, bool lbCarInFront) const
{
    switch (liEventMode)
    {
    // Arm order follows ARTIST's code blocks (0x821F6B3C online, 0x821F6B44 lobby, 0x821F6B4C road rage, 0x821F6B54
    // burning route, 0x821F6B5C stunt, 0x821F6B64 marked man); the two showtime ids resolve to the final
    // `addi r3,r31,0x238` at 0x821F6B9C.
    case 10:    // E_MODE_ONLINE_RACE
    case 11:    // E_MODE_ONLINE_ROAD_RAGE
    case 12:    // E_MODE_ONLINE_FUGITIVE
    case 13:    // E_MODE_ONLINE_BURNING_HOME_RUN
    case 14:    // E_MODE_ONLINE_FREE_BURN
    case 17:    // E_MODE_ONLINE_MODE_END / E_MODE_COUNT
        return mOnlineRaceStart;                      // +616  (0x268)

    case 15:    // E_MODE_ONLINE_FREE_BURN_LOBBY
        return mOnlineLobbyStartGroup;                // +696  (0x2B8)

    case 3:     // E_MODE_ROAD_RAGE
        return mRoadRageStartGroup;                   // +584  (0x248)

    case 5:     // E_MODE_BURNING_ROUTE
        return mBurningRouteStartGroup;               // +632  (0x278)

    case 7:     // E_MODE_STUNT_ATTACK
        return mStuntRaceStartGroup;                  // +728  (0x2D8)

    case 8:     // E_MODE_MARKED_MAN
        return mMarkedManStartGroup;                  // +744  (0x2E8)

    case 2:     // E_MODE_OFFLINE_SHOWTIME
    case 16:    // E_MODE_ONLINE_SHOWTIME
        return mRaceStartGroup;                       // +568  (0x238)

    case 0:     // E_MODE_OFFLINE_RACE
    case 1:     // E_MODE_FACE_OFF
    case 4:     // E_MODE_PURSUIT
    case 9:     // E_MODE_TRAFFIC_ATTACK
        break;

    default:    // includes E_MODE_ELIMINATOR (6) -- see the note above
        CGS_FAIL_AT("Invalid Event Requested", CGS_ARTIST_FILE, 615);
        break;
    }

    return lbCarInFront ? mRaceStartRivalInFrontGroup   // +600  (0x258)
                        : mRaceStartGroup;              // +568  (0x238)
}

// ----------------------------------------------------------------------------
// DirectorResourceManager::GetEventCompletionShots -- the post-event completion group.
//
// The sibling of GetEventIntroShots above, and the last unbodied leaf under the post-event
// arbitrator state. Reconstructed from the export, jump table and all: a 10-case switch on the
// mode (r4), every non-race arm a single `addi r3,r31,<offset>`; the RACE arm is a LADDER of
// eight 64-bit equality tests on the finish-line id (r5) selecting the eight compass finish
// groups, with an "Unknown finish line" assert falling through into the plain race group.
//
// ⭐ IT IS ALSO AN INDEPENDENT CONFIRMATION OF THIRTEEN MEMBER OFFSETS: 0x2F8/0x308/0x318/
// 0x328/0x338 land exactly on mBurningRouteFinishGroup / mMarkedManFinishGroup /
// mRaceFinishGroup / mRoadRageFinishGroup / mStuntFinishGroup, and the eight ids below land
// on mRaceFinishNorth..mRaceFinishNorthWest in the declaration order this header records --
// the compass names and the id ladder agree slot for slot.
//
// ⚠️ CONSOLE ODDITIES, REPRODUCED, DO NOT "FIX":
//   * only modes 0 / 3 / 5 / 7 / 8 have arms. Every other mode -- including the whole online
//     range and E_MODE_OFFLINE_SHOWTIME -- falls into the default and returns the plain race
//     finish group, with NO assert (unlike the intro sibling, whose default does assert).
//   * the finish-line ladder's own default DOES assert, then falls through to that same
//     group rather than returning early.
// ----------------------------------------------------------------------------
const Attrib::Gen::shotgroup& DirectorResourceManager::GetEventCompletionShots(
    s32 liEventMode, CgsID lFinishLineCgsID) const
{
    // The eight compass finish-line ids, in the order the ladder tests them.
    const CgsID KI_FINISH_LINE_NORTH      = 557289;
    const CgsID KI_FINISH_LINE_NORTH_EAST = 557288;
    const CgsID KI_FINISH_LINE_EAST       = 557321;
    const CgsID KI_FINISH_LINE_SOUTH_EAST = 557287;
    const CgsID KI_FINISH_LINE_SOUTH      = 557285;
    const CgsID KI_FINISH_LINE_SOUTH_WEST = 557284;
    const CgsID KI_FINISH_LINE_WEST       = 557286;
    const CgsID KI_FINISH_LINE_NORTH_WEST = 557290;

    switch (liEventMode)
    {
    case 3:     // E_MODE_ROAD_RAGE
        return mRoadRageFinishGroup;                  // +808  (0x328)

    case 5:     // E_MODE_BURNING_ROUTE
        return mBurningRouteFinishGroup;              // +760  (0x2F8)

    case 8:     // E_MODE_MARKED_MAN (the arms lie in the order 3, 5, 8, 7 at 0x821F6C14 / 0x821F6C2C / 0x821F6C44 / 0x821F6C5C)
        return mMarkedManFinishGroup;                 // +776  (0x308)

    case 7:     // E_MODE_STUNT_ATTACK
        return mStuntFinishGroup;                     // +824  (0x338)

    case 0:     // E_MODE_OFFLINE_RACE -- the compass ladder
        if (lFinishLineCgsID == KI_FINISH_LINE_NORTH)      return mRaceFinishNorth;      // +840
        if (lFinishLineCgsID == KI_FINISH_LINE_NORTH_EAST) return mRaceFinishNorthEast;  // +856
        if (lFinishLineCgsID == KI_FINISH_LINE_EAST)       return mRaceFinishEast;       // +872
        if (lFinishLineCgsID == KI_FINISH_LINE_SOUTH_EAST) return mRaceFinishSouthEast;  // +888
        if (lFinishLineCgsID == KI_FINISH_LINE_SOUTH)      return mRaceFinishSouth;      // +904
        if (lFinishLineCgsID == KI_FINISH_LINE_SOUTH_WEST) return mRaceFinishSouthWest;  // +920
        if (lFinishLineCgsID == KI_FINISH_LINE_WEST)       return mRaceFinishWest;       // +936
        if (lFinishLineCgsID == KI_FINISH_LINE_NORTH_WEST) return mRaceFinishNorthWest;  // +952
        CGS_FAIL_AT("Unknown finish line", CGS_ARTIST_FILE, 704);
        break;

    case 9:     // E_MODE_TRAFFIC_ATTACK: ARTIST's jump table has ten entries (0x821F6BEC..0x821F6C10, `cmplwi 9`), the
                // last one the default's own target (the same `addi r3,r31,0x318` at 0x821F6DD4): the label returns the plain group
        return mRaceFinishGroup;                      // +792  (0x318)

    default:    // every other mode -- no assert here, see the note above
        break;
    }

    return mRaceFinishGroup;                          // +792  (0x318)
}

// ----------------------------------------------------------------------------
// DirectorResourceManager::GetVehicleInfoRef -- X360 0x82239620 (216 B), DWARF BrnDirectorResourceManager.cpp:483
// (`const Attrib::RefSpec GetVehicleInfoRef(CgsID lVehicleId) const`, local `const VehicleListEntry* lpEntry` at :487).
//
// The vehicle-info reference for a car id: the car's burnoutcarasset collection. ARTIST's body, in order:
//   * assert mpVehicleList (+0x234), cpp:485 (`li r5,0x1e5`, the text "mpVehicleList" at 0x820097D4);
//   * the id -> index lookup VehicleList::GetVehicleIndex (0x822188C8) and, for a non-negative index,
//     VehicleList::GetVehicleData (0x822187E0), a negative index giving NULL (0x822396F0): the header-inline
//     GetVehicleData(CgsID) overload;
//   * assert lpEntry, cpp:489 (`li r5,0x1e9`, "lpEntry" at 0x820097CC);
//   * the RefSpec: the class key hash64("burnoutcarasset") 0x52B81656F3ADF675 (lis/ori pair + rldimi,
//     0x822396BC..0x822396D0) and the entry's collection key (+0xA0, AttribSysCollectionKey::GetHashKey
//     0x82805C20, a call) stored through the returned-record pointer (r3), the resolved-collection pointer
//     cleared (`stw 0,0x10`).
// ----------------------------------------------------------------------------
const Attrib::RefSpec DirectorResourceManager::GetVehicleInfoRef(CgsID lVehicleId) const
{
    CGS_ASSERT_AT(mpVehicleList != NULL, "mpVehicleList", CGS_ARTIST_FILE, 485);
    const BrnResource::VehicleListEntry* lpEntry = mpVehicleList->GetVehicleData(lVehicleId);
    CGS_ASSERT_AT(lpEntry != NULL, "lpEntry", CGS_ARTIST_FILE, 489);
    return Attrib::RefSpec(Attrib::Gen::burnoutcarasset::KU_BURNOUTCARASSET_CLASS_KEY,
                           lpEntry->GetAttribCollectionKeyHash());
}


// ----------------------------------------------------------------------------
// [PC diagnostic] one-shot report of how many of the 65 slots actually bound a collection.
// NOT an X360 function. Precedent: GameDataModule::PrepareVehicleList's own "430 vehicles /
// PUSMC01 index=0" probe. Rationale (the standing rule: when data can arrive
// wrong-but-plausible, print it at BOTH ENDS): a slot that misses its collection is
// indistinguishable at runtime from a slot that was never built -- both are null -- so
// without this line a silently empty CameraVault and a silently broken key hash look the
// same. It also prints the ONE slot the whole intro campaign is about.
// ----------------------------------------------------------------------------
void DirectorResourceManager::LogShotGroupBankState() const
{
    static bool sbLogged = false;
    if (sbLogged)
        return;
    sbLogged = true;

    const Attrib::Gen::shotgroup* lapSlots[64] = {
        &mRaceStartGroup, &mRoadRageStartGroup, &mRaceStartRivalInFrontGroup, &mOnlineRaceStart,
        &mBurningRouteStartGroup, &mSurvivorStartGroup, &mEliminatorStartGroup,
        &mTrafficAttackStartGroup, &mOnlineLobbyStartGroup, &mPursuitStartGroup,
        &mStuntRaceStartGroup, &mMarkedManStartGroup, &mBurningRouteFinishGroup,
        &mMarkedManFinishGroup, &mRaceFinishGroup, &mRoadRageFinishGroup, &mStuntFinishGroup,
        &mRaceFinishNorth, &mRaceFinishNorthEast, &mRaceFinishEast, &mRaceFinishSouthEast,
        &mRaceFinishSouth, &mRaceFinishSouthWest, &mRaceFinishWest, &mRaceFinishNorthWest,
        &mRankUpGroup, &mDriveThruGasStationGroup, &mDriveThruBodyShopGroup,
        &mDriveThruTyreShopGroup, &mDriveThruAutoPartsGroup, &mDriveThruTuningShopGroup,
        &mCarSelectMotorCity, &mCarSelectMotorCityRivalUnlock, &mCarSelectWestAcres,
        &mCarSelectWestAcresRivalUnlock, &mCarSelectSouthBay, &mCarSelectSouthBayRivalUnlock,
        &mCarSelectHeartbreak, &mCarSelectHeartbreakRivalUnlock, &mCarSelectLowerPeaks,
        &mCarSelectLowerPeaksRivalUnlock, &mCarSelectIdle, &mCarSelectOutro, &mCarUnlock,
        &mGameIntroGroup, &mBurnoutLicense, &mShakeAnimsGroup, &mJumpRig, &mHardStopWorldLeft,
        &mHardStopWorldRight, &mHardStopCarLeft, &mHardStopCarRight, &mFastCrashShotGroup,
        &mNormalCrashShotGroup, &mSlowCrashShotGroup, &mAfterCrash, &mAfterCrashSafe,
        &mOnlineCarSelect, &mFailsafe, &mTakedown, &mCrashbreaker, &mTakendown,
        &mTestbed, &mTestbed2
    };

    s32 liValid = 0;
    s32 liWithShots = 0;
    for (s32 li = 0; li < 64; ++li)
    {
        if (lapSlots[li]->IsValid())
        {
            ++liValid;
            if (lapSlots[li]->Num_ShotList() > 0)
                ++liWithShots;
        }
    }

    *CgsDev::Log::gpDebugPrint
        << "[Director] shot-group bank: " << liValid << "/64 shotgroups bound ("
        << liWithShots << " with shots), cameradefaults "
        << (mCameraDefaults.IsValid() ? "bound" : "NULL")
        << ", mGameIntroGroup(\"606002\") "
        << (mGameIntroGroup.IsValid() ? "bound" : "NULL")
        << " shots=" << (mGameIntroGroup.IsValid() ? (s32)mGameIntroGroup.Num_ShotList() : -1)
        << "\n";

    // [PC diagnostic -- CONSUMER end] the two GameData list replies stage-2 collected. Print
    // both ends of the seam (GameDataModule::ProcessGetICEListRequest logs the producer end)
    // so a null here bisects "reply never posted" from "reply arrived after the drain".
    *CgsDev::Log::gpDebugPrint
        << "[Director] list replies: mpVehicleList=" << const_cast<void*>(static_cast<const void*>(mpVehicleList))
        << " mpICEDictionaryList=" << const_cast<void*>(static_cast<const void*>(mpICEDictionaryList)) << "\n";
}


// ============================================================================
// @0x8225CA08 -- BrnDirector::DirectorResourceManager::Prepare.
//
// The manager's staged resource bring-up, and the ONLY thing that ever fills the 65-slot
// shot-group bank; without it every slot stays a null-collection default construction.
//
// SIGNATURE, from the one call site (DirectorModule::Prepare @0x82271374):
//     r3 = &mDirectorResourceManager, r4 = the director OUTPUT buffer, r5 = the ICE wrapper.
// Nothing else is read. (The "dropped OutputBuffer_Prepare* argument" warning in the older
// notes belongs to RaceCarEntityModule::Prepare, a different function.)
//
// THE STAGE MACHINE (switch on mePrepareStage, falling through stage to stage; every
// non-terminal exit returns false and the module framework re-enters next tick):
//   0 CONSTRUCTED       Clear the receiver queue; stash the ICE wrapper (the ONLY write of
//                       mpICEWrapper anywhere).                              -> falls into 1
//   1 REQUEST_RESOURCES Clear AGAIN (the second Clear really is in the binary), then, all
//                       through the output buffer's GameData request interface:
//                         GetICEList(&mReceiverQueue, 2)
//                         GetVehicleList(&mReceiverQueue, 1)
//                         AcquireResource(&mReceiverQueue, 0, 5, "CameraVault")
//                                                                            -> falls into 2
//   2 ACQUIRE_RESOURCES store stage 2; wait for miCount >= 2; drain the replies:
//                         type  4 -> mAttribsysVaultResourceHandle = the response handle
//                                    (asserts the response's miEventId == 0, cpp:132)
//                         type 52 -> mpVehicleList       = reply.mHandle.mpResourceMemory
//                                    (asserts miEventId == 1, cpp:121)
//                         type 64 -> mpICEDictionaryList = reply.mHandle.mpResourceMemory
//                                    (asserts miEventId == 2, cpp:110)
//                         default -> assert "Invalid event id received" (cpp:139)
//                                                                            -> falls into 3
//   3 REGISTER_ATTRIBSYSVAULT   Clear, then RegisterVault(&mReceiverQueue, the handle,
//                       eventId 1, E_VAULT_TYPE_RESIDENT) on the output buffer's ATTRIBSYS
//                       vault request interface (+0x510).                    -> falls into 4
//                       (An ENTRY POINT only -- Prepare never STORES 3.)
//   4 ..._WAIT          store stage 4; wait for ANY event on the queue (its type and id are
//                       never checked); then build the 65 attrib slots + mAfterTouchCam with
//                       the 100 baked asserts.                               -> falls into 5
//   5 PREPARED          store stage 5, return true.
//   default             return true WITHOUT touching the stage.
//
// [!] THE STAGE-2 RELEASE GATE IS A CONSOLE RACE -- REPRODUCED, NOT FIXED. Three replies are
// outstanding (ICE list id 2, vehicle list id 1, CameraVault acquire id 0) and the gate is
// `miCount >= 2`, after which the queue is Clear()ed and any late reply is dropped. On this
// PC build that is not merely latent, it is LOAD-BEARING: GameDataModule's GetICEList
// handler is still the deferred one (BrnGameDataModule.cpp `DeferredGameDataRequest
// ("GetICEList (id 64)")`), so exactly TWO of the three ever arrive and the console's own
// early gate is what lets the machine advance. mpICEDictionaryList consequently stays null
// here -- the same value it had before this function existed. DO NOT "correct" the gate to
// 3 without landing BrnResource::ICEList first: that would deadlock the loading flow.
//
// [!] ONE CONSOLE COPY-PASTE BUG, REPRODUCED (confirmed from the asm): r30 is loaded with
// `this + 0x3C8` (== mRankUpGroup) for the cpp:325/:326 asserts and is NEVER reloaded before
// cpp:329/:330, even though the operator= between them targets `this + 0x5C8`
// (== mOnlineCarSelect) through a scratch register. So mOnlineCarSelect is constructed and
// then never validated, and cpp:329/:330 duplicate cpp:325/:326 verbatim.
//
// CONSTRUCTION ORDER IS NOT DECLARATION ORDER. It starts at mCameraDefaults (+1496), then
// mRoadRageStartGroup (+584), mRaceStartGroup (+568), ... and ends mRankUpGroup (+968),
// mOnlineCarSelect (+1480), mAfterTouchCam, mTestbed (+1576), mTestbed2 (+1592). The order
// below is the binary's, slot for slot.
//
// ASSERT COUNT CORRECTION: the header prose says "101 asserts". Counted mechanically off the
// pseudocode it is 100 in stage 4 plus 4 in the drain loop == 104.
// ============================================================================
bool DirectorResourceManager::Prepare(DirectorIO::OutputBuffer* lpOutputBuffer,
                                      ICEWrapper* lpHACKIceWrapper)
{
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_CONSTRUCTED:                        // 0
        mReceiverQueue.Clear();
        mpICEWrapper = lpHACKIceWrapper;                    // asm: stw r30, 0x230(r31)
        // fall through

    case E_PREPARESTAGE_REQUEST_RESOURCES:                  // 1
        mReceiverQueue.Clear();
        lpOutputBuffer->GetResour()->GetICEList(&mReceiverQueue, KI_EVENTID_ICE_LIST);
        lpOutputBuffer->GetResour()->GetVehicleList(&mReceiverQueue, KI_EVENTID_VEHICLE_LIST);
        // The console builds the 24-byte AcquireResourceRequest inline and AddEvent(.., 4, 24)s
        // it; that IS RequestInterface<512>::AcquireResource, store for store.
        lpOutputBuffer->GetResour()->AcquireResource(
            &mReceiverQueue, KI_EVENTID_CAMERA_VAULT, KI_CAMERA_VAULT_POOL_ID, "CameraVault");
        // fall through

    case E_PREPARESTAGE_ACQUIRE_RESOURCES:                  // 2
    {
        mePrepareStage = E_PREPARESTAGE_ACQUIRE_RESOURCES;
        if (mReceiverQueue.GetCount() < 2)                  // asm: lwz r11,8(r31); cmpwi 2; blt
            return false;

        const CgsModule::Event* lpEventData = 0;
        s32 liSize = 0;
        s32 liEventType = mReceiverQueue.GetFirstEvent(&lpEventData, &liSize);
        while (lpEventData != 0)
        {
            switch (liEventType)
            {
            case KI_EVENT_ACQUIRE_RESOURCE:                 // 4
            {
                const CgsResource::Events::AcquireResourceResponse* lpResponse =
                    reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEventData);
                CGS_ASSERT(lpResponse->miEventId == KI_EVENTID_CAMERA_VAULT,
                           "Invalid event id received\n");                              // cpp:132
                // asm: two lwz/stw from payload+0x18/+0x1C into this+0x218 -- the 8-byte handle.
                mAttribsysVaultResourceHandle = lpResponse->GetHandle();
                // DWARF CgsResourceIOEvents.h:816 GetHandle()
                break;
            }

            case KI_EVENT_GET_VEHICLE_LIST:                 // 52
            {
                const BrnResource::GameDataIO::GameDataAssetEvent* lpReply =
                    reinterpret_cast<const BrnResource::GameDataIO::GameDataAssetEvent*>(lpEventData);
                CGS_ASSERT(lpReply->miEventId == KI_EVENTID_VEHICLE_LIST,
                           "Invalid event id received\n");                              // cpp:121
                // asm: lwz r11,0x20(payload) -- the reply's mHandle.mpResourceMemory, which
                // ProcessGetVehicleListRequest sets to &GameDataModule::mVehicleList.
                mpVehicleList = static_cast<const BrnResource::GameDataIO::GetVehicleListResponse*>(lpReply)->GetVehicleListPtr();
                break;
            }

            case KI_EVENT_GET_ICE_LIST:                     // 64
            {
                const BrnResource::GameDataIO::GameDataAssetEvent* lpReply =
                    reinterpret_cast<const BrnResource::GameDataIO::GameDataAssetEvent*>(lpEventData);
                CGS_ASSERT(lpReply->miEventId == KI_EVENTID_ICE_LIST,
                           "Invalid event id received\n");                              // cpp:110
                mpICEDictionaryList = static_cast<const BrnResource::GameDataIO::GetICEListResponse*>(lpReply)->GetICEListPtr();
                break;
            }

            default:
                CGS_FAIL("Invalid event id received\n");                       // cpp:139
                break;
            }

            liEventType = mReceiverQueue.GetNextEvent(lpEventData, &lpEventData, &liSize);
        }
    }
    // fall through

    case E_PREPARESTAGE_REGISTER_ATTRIBSYSVAULT:            // 3  (asm LABEL_22)
        mReceiverQueue.Clear();
        lpOutputBuffer->GetVaultRequestInterface()->RegisterVault(
            &mReceiverQueue, mAttribsysVaultResourceHandle,
            /*liEventId*/ 1, CgsAttribSys::AttribSysIO::E_VAULT_TYPE_RESIDENT);
        // fall through

    case E_PREPARESTAGE_REGISTER_ATTRIBSYSVAULT_WAIT:       // 4  (asm LABEL_23)
    {
        mePrepareStage = E_PREPARESTAGE_REGISTER_ATTRIBSYSVAULT_WAIT;
        if (mReceiverQueue.GetCount() == 0)                 // asm: lwz r10,8(r31); cmpwi 0; beq
            return false;

        mCameraDefaults = Attrib::Gen::cameradefaults(Attrib::StringToKey("430819"), 0);   // +1496
        mRoadRageStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("474399"), 0);   // +584
        mRaceStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("424409"), 0);   // +568
        mRaceStartRivalInFrontGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428119"), 0);   // +600
        mOnlineRaceStart = Attrib::Gen::shotgroup(Attrib::StringToKey("428118"), 0);   // +616
        mBurningRouteStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("475199"), 0);   // +632
        mSurvivorStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("474394"), 0);   // +648
        mEliminatorStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("474388"), 0);   // +664
        mTrafficAttackStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("475200"), 0);   // +680
        mOnlineLobbyStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("480584"), 0);   // +696
        mPursuitStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("474389"), 0);   // +712
        mStuntRaceStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("559418"), 0);   // +728
        CGS_ASSERT_AT(mStuntRaceStartGroup.IsValid(), "mStuntRaceStartGroup.IsValid()", CGS_ARTIST_FILE, 181);   // cpp:181
        CGS_ASSERT_AT(mStuntRaceStartGroup.Num_ShotList() > 0, "mStuntRaceStartGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 182);   // cpp:182
        mMarkedManStartGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("559367"), 0);   // +744
        CGS_ASSERT_AT(mMarkedManStartGroup.IsValid(), "mMarkedManStartGroup.IsValid()", CGS_ARTIST_FILE, 185);   // cpp:185
        CGS_ASSERT_AT(mMarkedManStartGroup.Num_ShotList() > 0, "mMarkedManStartGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 186);   // cpp:186
        mBurningRouteFinishGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("480563"), 0);   // +760
        mMarkedManFinishGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("480562"), 0);   // +776
        mRaceFinishGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("476830"), 0);   // +792
        mRoadRageFinishGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("561160"), 0);   // +808
        mStuntFinishGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("480560"), 0);   // +824
        CGS_ASSERT_AT(mBurningRouteFinishGroup.IsValid(), "mBurningRouteFinishGroup.IsValid()", CGS_ARTIST_FILE, 194);   // cpp:194
        CGS_ASSERT_AT(mMarkedManFinishGroup.IsValid(), "mMarkedManFinishGroup.IsValid()", CGS_ARTIST_FILE, 195);   // cpp:195
        CGS_ASSERT_AT(mRaceFinishGroup.IsValid(), "mRaceFinishGroup.IsValid()", CGS_ARTIST_FILE, 196);   // cpp:196
        CGS_ASSERT_AT(mRoadRageFinishGroup.IsValid(), "mRoadRageFinishGroup.IsValid()", CGS_ARTIST_FILE, 197);   // cpp:197
        CGS_ASSERT_AT(mStuntFinishGroup.IsValid(), "mStuntFinishGroup.IsValid()", CGS_ARTIST_FILE, 198);   // cpp:198
        CGS_ASSERT_AT(mBurningRouteFinishGroup.Num_ShotList() > 0, "mBurningRouteFinishGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 200);   // cpp:200
        CGS_ASSERT_AT(mMarkedManFinishGroup.Num_ShotList() > 0, "mMarkedManFinishGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 201);   // cpp:201
        CGS_ASSERT_AT(mRaceFinishGroup.Num_ShotList() > 0, "mRaceFinishGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 202);   // cpp:202
        CGS_ASSERT_AT(mRoadRageFinishGroup.Num_ShotList() > 0, "mRoadRageFinishGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 203);   // cpp:203
        CGS_ASSERT_AT(mStuntFinishGroup.Num_ShotList() > 0, "mStuntFinishGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 204);   // cpp:204
        mRaceFinishNorth = Attrib::Gen::shotgroup(Attrib::StringToKey("561973"), 0);   // +840
        mRaceFinishNorthEast = Attrib::Gen::shotgroup(Attrib::StringToKey("561960"), 0);   // +856
        mRaceFinishEast = Attrib::Gen::shotgroup(Attrib::StringToKey("561961"), 0);   // +872
        mRaceFinishSouthEast = Attrib::Gen::shotgroup(Attrib::StringToKey("561962"), 0);   // +888
        mRaceFinishSouth = Attrib::Gen::shotgroup(Attrib::StringToKey("561963"), 0);   // +904
        mRaceFinishSouthWest = Attrib::Gen::shotgroup(Attrib::StringToKey("561964"), 0);   // +920
        mRaceFinishWest = Attrib::Gen::shotgroup(Attrib::StringToKey("561965"), 0);   // +936
        mRaceFinishNorthWest = Attrib::Gen::shotgroup(Attrib::StringToKey("561972"), 0);   // +952
        CGS_ASSERT_AT(mRaceFinishNorth.IsValid(), "mRaceFinishNorth.IsValid()", CGS_ARTIST_FILE, 215);   // cpp:215
        CGS_ASSERT_AT(mRaceFinishNorthEast.IsValid(), "mRaceFinishNorthEast.IsValid()", CGS_ARTIST_FILE, 216);   // cpp:216
        CGS_ASSERT_AT(mRaceFinishEast.IsValid(), "mRaceFinishEast.IsValid()", CGS_ARTIST_FILE, 217);   // cpp:217
        CGS_ASSERT_AT(mRaceFinishSouthEast.IsValid(), "mRaceFinishSouthEast.IsValid()", CGS_ARTIST_FILE, 218);   // cpp:218
        CGS_ASSERT_AT(mRaceFinishSouth.IsValid(), "mRaceFinishSouth.IsValid()", CGS_ARTIST_FILE, 219);   // cpp:219
        CGS_ASSERT_AT(mRaceFinishSouthWest.IsValid(), "mRaceFinishSouthWest.IsValid()", CGS_ARTIST_FILE, 220);   // cpp:220
        CGS_ASSERT_AT(mRaceFinishWest.IsValid(), "mRaceFinishWest.IsValid()", CGS_ARTIST_FILE, 221);   // cpp:221
        CGS_ASSERT_AT(mRaceFinishNorthWest.IsValid(), "mRaceFinishNorthWest.IsValid()", CGS_ARTIST_FILE, 222);   // cpp:222
        mDriveThruGasStationGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428141"), 0);   // +984
        mDriveThruBodyShopGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428144"), 0);   // +1000
        mDriveThruTyreShopGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428142"), 0);   // +1016
        mDriveThruAutoPartsGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428143"), 0);   // +1032
        mDriveThruTuningShopGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428140"), 0);   // +1048
        mShakeAnimsGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("428114"), 0);   // +1304
        mCarSelectMotorCity = Attrib::Gen::shotgroup(Attrib::StringToKey("432577"), 0);   // +1064
        CGS_ASSERT_AT(mCarSelectMotorCity.IsValid(), "mCarSelectMotorCity.IsValid()", CGS_ARTIST_FILE, 233);   // cpp:233
        CGS_ASSERT_AT(mCarSelectMotorCity.Num_ShotList() >= 4, "mCarSelectMotorCity.Num_ShotList() >= 4", CGS_ARTIST_FILE, 234);   // cpp:234
        mCarSelectMotorCityRivalUnlock = Attrib::Gen::shotgroup(Attrib::StringToKey("558663"), 0);   // +1080
        CGS_ASSERT_AT(mCarSelectMotorCityRivalUnlock.IsValid(), "mCarSelectMotorCityRivalUnlock.IsValid()", CGS_ARTIST_FILE, 237);   // cpp:237
        CGS_ASSERT_AT(mCarSelectMotorCityRivalUnlock.Num_ShotList() >= 2, "mCarSelectMotorCityRivalUnlock.Num_ShotList() >= 2", CGS_ARTIST_FILE, 238);   // cpp:238
        mCarSelectWestAcres = Attrib::Gen::shotgroup(Attrib::StringToKey("450907"), 0);   // +1096
        CGS_ASSERT_AT(mCarSelectWestAcres.IsValid(), "mCarSelectWestAcres.IsValid()", CGS_ARTIST_FILE, 241);   // cpp:241
        CGS_ASSERT_AT(mCarSelectWestAcres.Num_ShotList() >= 4, "mCarSelectWestAcres.Num_ShotList() >= 4", CGS_ARTIST_FILE, 242);   // cpp:242
        mCarSelectWestAcresRivalUnlock = Attrib::Gen::shotgroup(Attrib::StringToKey("558657"), 0);   // +1112
        CGS_ASSERT_AT(mCarSelectWestAcresRivalUnlock.IsValid(), "mCarSelectWestAcresRivalUnlock.IsValid()", CGS_ARTIST_FILE, 245);   // cpp:245
        CGS_ASSERT_AT(mCarSelectWestAcresRivalUnlock.Num_ShotList() >= 2, "mCarSelectWestAcresRivalUnlock.Num_ShotList() >= 2", CGS_ARTIST_FILE, 246);   // cpp:246
        mCarSelectSouthBay = Attrib::Gen::shotgroup(Attrib::StringToKey("450916"), 0);   // +1128
        CGS_ASSERT_AT(mCarSelectSouthBay.IsValid(), "mCarSelectSouthBay.IsValid()", CGS_ARTIST_FILE, 249);   // cpp:249
        CGS_ASSERT_AT(mCarSelectSouthBay.Num_ShotList() >= 4, "mCarSelectSouthBay.Num_ShotList() >= 4", CGS_ARTIST_FILE, 250);   // cpp:250
        mCarSelectSouthBayRivalUnlock = Attrib::Gen::shotgroup(Attrib::StringToKey("558658"), 0);   // +1144
        CGS_ASSERT_AT(mCarSelectSouthBayRivalUnlock.IsValid(), "mCarSelectSouthBayRivalUnlock.IsValid()", CGS_ARTIST_FILE, 253);   // cpp:253
        CGS_ASSERT_AT(mCarSelectSouthBayRivalUnlock.Num_ShotList() >= 2, "mCarSelectSouthBayRivalUnlock.Num_ShotList() >= 2", CGS_ARTIST_FILE, 254);   // cpp:254
        mCarSelectHeartbreak = Attrib::Gen::shotgroup(Attrib::StringToKey("451080"), 0);   // +1160
        CGS_ASSERT_AT(mCarSelectHeartbreak.IsValid(), "mCarSelectHeartbreak.IsValid()", CGS_ARTIST_FILE, 257);   // cpp:257
        CGS_ASSERT_AT(mCarSelectHeartbreak.Num_ShotList() >= 4, "mCarSelectHeartbreak.Num_ShotList() >= 4", CGS_ARTIST_FILE, 258);   // cpp:258
        mCarSelectHeartbreakRivalUnlock = Attrib::Gen::shotgroup(Attrib::StringToKey("558660"), 0);   // +1176
        CGS_ASSERT_AT(mCarSelectHeartbreakRivalUnlock.IsValid(), "mCarSelectHeartbreakRivalUnlock.IsValid()", CGS_ARTIST_FILE, 261);   // cpp:261
        CGS_ASSERT_AT(mCarSelectHeartbreakRivalUnlock.Num_ShotList() >= 2, "mCarSelectHeartbreakRivalUnlock.Num_ShotList() >= 2", CGS_ARTIST_FILE, 262);   // cpp:262
        mCarSelectLowerPeaks = Attrib::Gen::shotgroup(Attrib::StringToKey("450948"), 0);   // +1192
        CGS_ASSERT_AT(mCarSelectLowerPeaks.IsValid(), "mCarSelectLowerPeaks.IsValid()", CGS_ARTIST_FILE, 265);   // cpp:265
        CGS_ASSERT_AT(mCarSelectLowerPeaks.Num_ShotList() >= 4, "mCarSelectLowerPeaks.Num_ShotList() >= 4", CGS_ARTIST_FILE, 266);   // cpp:266
        mCarSelectLowerPeaksRivalUnlock = Attrib::Gen::shotgroup(Attrib::StringToKey("558659"), 0);   // +1208
        CGS_ASSERT_AT(mCarSelectLowerPeaksRivalUnlock.IsValid(), "mCarSelectLowerPeaksRivalUnlock.IsValid()", CGS_ARTIST_FILE, 269);   // cpp:269
        CGS_ASSERT_AT(mCarSelectLowerPeaksRivalUnlock.Num_ShotList() >= 2, "mCarSelectLowerPeaksRivalUnlock.Num_ShotList() >= 2", CGS_ARTIST_FILE, 270);   // cpp:270
        mCarSelectIdle = Attrib::Gen::shotgroup(Attrib::StringToKey("611284"), 0);   // +1224
        CGS_ASSERT_AT(mCarSelectIdle.IsValid(), "mCarSelectIdle.IsValid()", CGS_ARTIST_FILE, 273);   // cpp:273
        CGS_ASSERT_AT(mCarSelectIdle.Num_ShotList() > 0, "mCarSelectIdle.Num_ShotList() >= 1", CGS_ARTIST_FILE, 274);   // cpp:274
        mCarSelectOutro = Attrib::Gen::shotgroup(Attrib::StringToKey("611285"), 0);   // +1240
        CGS_ASSERT_AT(mCarSelectOutro.IsValid(), "mCarSelectOutro.IsValid()", CGS_ARTIST_FILE, 277);   // cpp:277
        CGS_ASSERT_AT(mCarSelectOutro.Num_ShotList() > 0, "mCarSelectOutro.Num_ShotList() >= 1", CGS_ARTIST_FILE, 278);   // cpp:278
        mCarUnlock = Attrib::Gen::shotgroup(Attrib::StringToKey("553098"), 0);   // +1256
        CGS_ASSERT_AT(mCarUnlock.IsValid(), "mCarUnlock.IsValid()", CGS_ARTIST_FILE, 281);   // cpp:281
        CGS_ASSERT_AT(mCarUnlock.Num_ShotList() > 0, "mCarUnlock.Num_ShotList() > 0", CGS_ARTIST_FILE, 282);   // cpp:282
        mGameIntroGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("606002"), 0);   // +1272
        CGS_ASSERT_AT(mGameIntroGroup.IsValid(), "mGameIntroGroup.IsValid()", CGS_ARTIST_FILE, 285);   // cpp:285
        CGS_ASSERT_AT(mGameIntroGroup.Num_ShotList() > 0, "mGameIntroGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 286);   // cpp:286
        mBurnoutLicense = Attrib::Gen::shotgroup(Attrib::StringToKey("605835"), 0);   // +1288
        CGS_ASSERT_AT(mBurnoutLicense.IsValid(), "mBurnoutLicense.IsValid()", CGS_ARTIST_FILE, 289);   // cpp:289
        CGS_ASSERT_AT(mBurnoutLicense.Num_ShotList() > 0, "mBurnoutLicense.Num_ShotList() > 0", CGS_ARTIST_FILE, 290);   // cpp:290
        mJumpRig = Attrib::Gen::shotgroup(Attrib::StringToKey("440805"), 0);   // +1320
        mHardStopWorldLeft = Attrib::Gen::shotgroup(Attrib::StringToKey("461063"), 0);   // +1336
        mHardStopWorldRight = Attrib::Gen::shotgroup(Attrib::StringToKey("461057"), 0);   // +1352
        mHardStopCarLeft = Attrib::Gen::shotgroup(Attrib::StringToKey("466945"), 0);   // +1368
        mHardStopCarRight = Attrib::Gen::shotgroup(Attrib::StringToKey("466946"), 0);   // +1384
        mAfterCrash = Attrib::Gen::shotgroup(Attrib::StringToKey("461719"), 0);   // +1448
        mAfterCrashSafe = Attrib::Gen::shotgroup(Attrib::StringToKey("466949"), 0);   // +1464
        mFailsafe = Attrib::Gen::shotgroup(Attrib::StringToKey("467917"), 0);   // +1512
        mTakedown = Attrib::Gen::shotgroup(Attrib::StringToKey("475241"), 0);   // +1528
        mCrashbreaker = Attrib::Gen::shotgroup(Attrib::StringToKey("478055"), 0);   // +1544
        mTakendown = Attrib::Gen::shotgroup(Attrib::StringToKey("575796"), 0);   // +1560
        CGS_ASSERT_AT(mTakendown.IsValid(), "mTakendown.IsValid()", CGS_ARTIST_FILE, 309);   // cpp:309
        CGS_ASSERT_AT(mTakendown.Num_ShotList() > 0, "mTakendown.Num_ShotList() > 0", CGS_ARTIST_FILE, 310);   // cpp:310
        mFastCrashShotGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("494628"), 0);   // +1400
        CGS_ASSERT_AT(mFastCrashShotGroup.IsValid(), "mFastCrashShotGroup.IsValid()", CGS_ARTIST_FILE, 313);   // cpp:313
        CGS_ASSERT_AT(mFastCrashShotGroup.Num_ShotList() > 0, "mFastCrashShotGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 314);   // cpp:314
        mNormalCrashShotGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("543590"), 0);   // +1416
        CGS_ASSERT_AT(mNormalCrashShotGroup.IsValid(), "mNormalCrashShotGroup.IsValid()", CGS_ARTIST_FILE, 317);   // cpp:317
        CGS_ASSERT_AT(mNormalCrashShotGroup.Num_ShotList() > 0, "mNormalCrashShotGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 318);   // cpp:318
        mSlowCrashShotGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("542963"), 0);   // +1432
        CGS_ASSERT_AT(mSlowCrashShotGroup.IsValid(), "mSlowCrashShotGroup.IsValid()", CGS_ARTIST_FILE, 321);   // cpp:321
        CGS_ASSERT_AT(mSlowCrashShotGroup.Num_ShotList() > 0, "mSlowCrashShotGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 322);   // cpp:322
        mRankUpGroup = Attrib::Gen::shotgroup(Attrib::StringToKey("544056"), 0);   // +968
        CGS_ASSERT(mRankUpGroup.IsValid(), "mRankUpGroup.IsValid()");   // cpp:325
        CGS_ASSERT(mRankUpGroup.Num_ShotList() > 0, "mRankUpGroup.Num_ShotList() > 0");   // cpp:326
        mOnlineCarSelect = Attrib::Gen::shotgroup(Attrib::StringToKey("613970"), 0);   // +1480
        CGS_ASSERT(mRankUpGroup.IsValid(), "mRankUpGroup.IsValid()");   // cpp:329
        CGS_ASSERT(mRankUpGroup.Num_ShotList() > 0, "mRankUpGroup.Num_ShotList() > 0");   // cpp:330

        // ---- mAfterTouchCam (+1608) -------------------------------------------------------
        // @0x8225E3FC. NOT a generated-class slot: the console builds a BARE Attrib::RefSpec on
        // the stack from {aftertouchcam class key, StringToKey("428410")} with a null resolved
        // collection, assigns it through RefSpec::operator= @0x8280DFB0 (which resolves + AddRefs
        // into the destination) and then Clean()s the temp IF the assignment left it holding a
        // resolved collection. Reproduced verbatim.
        // ⚠️ The pseudocode's `StringToKey("428410") | 0x632388D600000000` is the same Hex-Rays
        // fusion artifact as the CameraVault id: the `mr r11,r3` copies the key whole and the
        // 0x632388D6 half belongs to the SEPARATE class-key doubleword stored at temp+0.
        {
            Attrib::RefSpec lAfterTouchCam(
                Attrib::Gen::aftertouchcam::KU_AFTERTOUCHCAM_CLASS_KEY,
                Attrib::StringToKey("428410"));
            mAfterTouchCam = lAfterTouchCam;
            if (lAfterTouchCam.HasResolvedCollection())
                lAfterTouchCam.Clean();
        }

        mTestbed = Attrib::Gen::shotgroup(Attrib::StringToKey("535488"), 0);   // +1576
        mTestbed2 = Attrib::Gen::shotgroup(Attrib::StringToKey("568320"), 0);   // +1592
        CGS_ASSERT_AT(mTestbed.IsValid(), "mTestbed.IsValid()", CGS_ARTIST_FILE, 337);   // cpp:337
        CGS_ASSERT_AT(mTestbed2.IsValid(), "mTestbed2.IsValid()", CGS_ARTIST_FILE, 338);   // cpp:338
        CGS_ASSERT_AT(mRoadRageStartGroup.IsValid(), "mRoadRageStartGroup.IsValid()", CGS_ARTIST_FILE, 342);   // cpp:342
        CGS_ASSERT_AT(mRaceStartGroup.IsValid(), "mRaceStartGroup.IsValid()", CGS_ARTIST_FILE, 343);   // cpp:343
        CGS_ASSERT_AT(mRaceStartRivalInFrontGroup.IsValid(), "mRaceStartRivalInFrontGroup.IsValid()", CGS_ARTIST_FILE, 344);   // cpp:344
        CGS_ASSERT_AT(mBurningRouteStartGroup.IsValid(), "mBurningRouteStartGroup.IsValid()", CGS_ARTIST_FILE, 345);   // cpp:345
        CGS_ASSERT_AT(mSurvivorStartGroup.IsValid(), "mSurvivorStartGroup.IsValid()", CGS_ARTIST_FILE, 346);   // cpp:346
        CGS_ASSERT_AT(mEliminatorStartGroup.IsValid(), "mEliminatorStartGroup.IsValid()", CGS_ARTIST_FILE, 347);   // cpp:347
        CGS_ASSERT_AT(mTrafficAttackStartGroup.IsValid(), "mTrafficAttackStartGroup.IsValid()", CGS_ARTIST_FILE, 348);   // cpp:348
        CGS_ASSERT_AT(mOnlineRaceStart.IsValid(), "mOnlineRaceStart.IsValid()", CGS_ARTIST_FILE, 349);   // cpp:349
        CGS_ASSERT_AT(mOnlineLobbyStartGroup.IsValid(), "mOnlineLobbyStartGroup.IsValid()", CGS_ARTIST_FILE, 350);   // cpp:350
        CGS_ASSERT_AT(mPursuitStartGroup.IsValid(), "mPursuitStartGroup.IsValid()", CGS_ARTIST_FILE, 351);   // cpp:351
        CGS_ASSERT_AT(mDriveThruGasStationGroup.IsValid(), "mDriveThruGasStationGroup.IsValid()", CGS_ARTIST_FILE, 353);   // cpp:353
        CGS_ASSERT_AT(mDriveThruBodyShopGroup.IsValid(), "mDriveThruBodyShopGroup.IsValid()", CGS_ARTIST_FILE, 354);   // cpp:354
        CGS_ASSERT_AT(mDriveThruTyreShopGroup.IsValid(), "mDriveThruTyreShopGroup.IsValid()", CGS_ARTIST_FILE, 355);   // cpp:355
        CGS_ASSERT_AT(mDriveThruAutoPartsGroup.IsValid(), "mDriveThruAutoPartsGroup.IsValid()", CGS_ARTIST_FILE, 356);   // cpp:356
        CGS_ASSERT_AT(mDriveThruTuningShopGroup.IsValid(), "mDriveThruTuningShopGroup.IsValid()", CGS_ARTIST_FILE, 357);   // cpp:357
        CGS_ASSERT_AT(mShakeAnimsGroup.IsValid(), "mShakeAnimsGroup.IsValid()", CGS_ARTIST_FILE, 359);   // cpp:359
        CGS_ASSERT_AT(mJumpRig.IsValid(), "mJumpRig.IsValid()", CGS_ARTIST_FILE, 360);   // cpp:360
        CGS_ASSERT_AT(mHardStopWorldLeft.IsValid(), "mHardStopWorldLeft.IsValid()", CGS_ARTIST_FILE, 361);   // cpp:361
        CGS_ASSERT_AT(mHardStopWorldRight.IsValid(), "mHardStopWorldRight.IsValid()", CGS_ARTIST_FILE, 362);   // cpp:362
        CGS_ASSERT_AT(mHardStopCarLeft.IsValid(), "mHardStopCarLeft.IsValid()", CGS_ARTIST_FILE, 363);   // cpp:363
        CGS_ASSERT_AT(mHardStopCarRight.IsValid(), "mHardStopCarRight.IsValid()", CGS_ARTIST_FILE, 364);   // cpp:364
        CGS_ASSERT_AT(mAfterCrash.IsValid(), "mAfterCrash.IsValid()", CGS_ARTIST_FILE, 365);   // cpp:365
        CGS_ASSERT_AT(mAfterCrashSafe.IsValid(), "mAfterCrashSafe.IsValid()", CGS_ARTIST_FILE, 366);   // cpp:366
        CGS_ASSERT_AT(mFailsafe.IsValid(), "mFailsafe.IsValid()", CGS_ARTIST_FILE, 367);   // cpp:367
        CGS_ASSERT_AT(mCrashbreaker.IsValid(), "mCrashbreaker.IsValid()", CGS_ARTIST_FILE, 368);   // cpp:368
        CGS_ASSERT_AT(mRaceStartGroup.Num_ShotList() > 0, "mRaceStartGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 371);   // cpp:371  [v149 == &mRaceStartGroup]
        CGS_ASSERT_AT(mRaceStartRivalInFrontGroup.Num_ShotList() > 0, "mRaceStartRivalInFrontGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 372);   // cpp:372
        CGS_ASSERT_AT(mOnlineRaceStart.Num_ShotList() > 0, "mOnlineRaceStart.Num_ShotList() > 0", CGS_ARTIST_FILE, 373);   // cpp:373
        CGS_ASSERT_AT(mJumpRig.Num_ShotList() > 0, "mJumpRig.Num_ShotList() > 0", CGS_ARTIST_FILE, 374);   // cpp:374
        CGS_ASSERT_AT(mAfterCrash.Num_ShotList() > 0, "mAfterCrash.Num_ShotList() > 0", CGS_ARTIST_FILE, 375);   // cpp:375
        CGS_ASSERT_AT(mAfterCrashSafe.Num_ShotList() > 0, "mAfterCrashSafe.Num_ShotList() > 0", CGS_ARTIST_FILE, 376);   // cpp:376
        CGS_ASSERT_AT(mFailsafe.Num_ShotList() > 0, "mFailsafe.Num_ShotList() > 0", CGS_ARTIST_FILE, 377);   // cpp:377
        CGS_ASSERT_AT(mCrashbreaker.Num_ShotList() > 0, "mCrashbreaker.Num_ShotList() > 0", CGS_ARTIST_FILE, 378);   // cpp:378
        CGS_ASSERT_AT(mPursuitStartGroup.Num_ShotList() > 0, "mPursuitStartGroup.Num_ShotList() > 0", CGS_ARTIST_FILE, 379);   // cpp:379
        LogShotGroupBankState();
    }
    // fall through

    case E_PREPARESTAGE_PREPARED:                           // 5  (asm LABEL_226)
        mePrepareStage = E_PREPARESTAGE_PREPARED;
        return true;                                        //    (asm LABEL_227)

    default:
        // The console default arm returns true WITHOUT touching the stage word.
        return true;
    }
}

}

#undef CGS_ARTIST_FILE
