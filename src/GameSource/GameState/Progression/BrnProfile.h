#ifndef BRN_PROFILE_H
#define BRN_PROFILE_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstddef>  // offsetof (Profile::_AssertLayout)
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT (GetNumLossesForGameMode)
#ifndef CGS_ARTIST_FILE_BRNPROFILE
#define CGS_ARTIST_FILE_BRNPROFILE "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h"
#endif
#include <cfloat>
#include "BrnCommonTypes.h"                               // CgsID, Vector3 (rw::math::vpu::Vector3)
#include "SharedClasses/Progression/BrnRaceEventData.h"    // RaceEventData::EModeType
#include "SharedClasses/Progression/BrnTrophyUnlockData.h" // TrophyUnlockData::UnlockType
#include "SharedClasses/Progression/BrnTrainingTypes.h"  // BrnProgression::ETrainingType (Profile training-flag accessors)
#include "SharedClasses/Trigger/BrnGenericRegion.h"      // BrnTrigger::GenericRegion::Type (drive-thru discovery accessors)
#include "GameShared/GameClasses/Containers/CgsSet.h"     // Set<CgsID,N> (stunt-element + drive-thru sets, embedded by value)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"// CgsContainers::BitArray<N> (training/trophy/achievement/mugshot bit sets)
#include "GameShared/GameClasses/Containers/CgsArray.h"   // CgsContainers::Array<T,N> (freeburn-challenge + mugshot arrays)
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h"  // CgsSystem::DateAndTime (licence / 100% dates)
#include "GameShared/GameClasses/Network/Texture/CgsNetworkTexture.h"   // CgsNetwork::NetworkTexture (player licence picture)
#include "GameShared/GameClasses/Network/Players/X360/CgsUniquePlayerIDX360.h"  // CgsNetwork::UniquePlayerIDX360 (MugshotInfo::UniquePlayerID, 24B)
#include "SharedClasses/StreetData/BrnChallengeData.h"                  // BrnStreetData::ChallengePlayerScoreEntry
#include "GameSource/GameState/StreetData/BrnChallengeHighScoreEntry.h" // BrnStreetData::ChallengeHighScoreEntry
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"   // CgsContainers::FastBitArray<15> (developer-challenge bits)
#include "GameSource/GameState/BrnGameStateTypes.h"              // BrnGameState::StuntElementType (stunt-element tallies)
#include "GameSource/GameState/BrnTakedownType.h"                // BrnGameState::ETakedownType (AddTakedown)
#include "GameSource/GameState/BrnGameStateSharedIO.h"           // GameStateModuleIO::EGameModeType (game-mode tallies)
#include "SharedClasses/World/BrnWorldRegion.h"                  // BrnWorld::ECounty (per-county stunt tallies)
#include "GameSource/GameState/SharedIO/BrnTargetEventScore.h"   // GameStateModuleIO::TargetEventScore (maTargetEventScores element)
#include "GameSource/Network/Managers/BrnEventScoresManager.h"   // BrnNetwork::LocalEventScoreUploadData (maEventScoresToUpload element)
#include "BrnProgressionCarData.h"        // BrnProgression::CarData (maCars element, full layout)
#include "BrnProgressionLiveryData.h"     // BrnProgression::LiveryData (maLiveryChoices element)
#include "BrnProgressionRivalData.h"      // BrnProgression::RivalData (maRivals element)
#include "GameSource/Gui/SaveLoad/BrnGuiSaveLoadProfileRecords.h"  // BrnGuiSaveLoad::{Car,Livery,Rival,ProfileEvent}Data (SplitArray save-image twins)

// The two serialised save images Profile::Serialise / ::Deserialise codec between.
// FORWARD-DECLARED (documented exception (b)): the use here is pointer-only, and this
// header is included by most of the Progression/Gui tree -- pulling the GameSource/Gui
// SaveLoad headers in from it would cascade the whole save-image surface into every
// Profile consumer. The codec TU (BrnProfile_SaveImage.cpp) includes them for real.
namespace BrnGuiSaveLoad { class Profile; class ProfileDLC1; }

namespace BrnProgression
{

// ------------------------------------------------------------------------------------
// ProfileUpgradeTable -- the fixed-up PROFILEUPG resource body.
//
// The "profile upgrade" resource (BrnProgression::ProfileUpgradeResourceType, whose
// GetSerialisedResourceDescriptor sizes the block at (count + 1) * 8 and whose FixUp
// rebases the self-relative table offset at +4) is a prop-hit bit-index TRANSLATION table:
// when a content patch renumbers the world's props, it maps each moved bit between the
// index the SAVE IMAGE uses and the index THIS BUILD's live profile uses.
// Profile::Serialise / ::Deserialise are its only consumers -- ProfileManager::
// ReadProfileData @0x824FF298 and ::ReportTaskCompleted @0x82513EC0 pass it straight
// through (NULL unless the DLC entitlement gate passes) -- so it is homed here.
//
// X360-attested shape: the head is read as `lwz 0(r24)` / `lwz 4(r24)` (count, table) and
// each record as `lwz 0(r11)` / `lwz 4(r11)` at an 8-byte stride. The head's pointer slot
// widens on x64; only the RECORDS are a serialised layout, and they are pointer-free.
// ------------------------------------------------------------------------------------
struct ProfileUpgradeTable
{
    struct Entry
    {
        u32 muImageBitIndex;   // +0x00 the bit's index in the SAVE IMAGE's prop-hit array
        u32 muLiveBitIndex;    // +0x04 the bit's index in the LIVE profile's prop-hit array
    };

    s32          miCount;      // +0x00 number of Entry records
    const Entry* mpaEntries;   // +0x04 on console (self-relative until ProfileUpgradeResourceType::FixUp)
};

// ------------------------------------------------------------------------------------
// SplitArray<TSrc, TDst>  -- Profile::Serialise's save-image splitter.
//
// Walk liCount live progression records (lpSrc) and copy each into either the "base game"
// run (lpBase / lriBaseCount) or the "DLC" run (lpDlc / lriDlcCount), preserving order
// within each run. A record is classified as DLC by BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId
// (its packed id at +0) for the id-keyed records, or by its id threshold for events; the DLC
// run is capped at liMaxDlcCount (asserted "liDLCIndex < liMaxDlcCount", BrnProfile.cpp:56).
// Each of the four instantiations is a distinct X360 body (different stride/predicate), so
// each is provided as an explicit specialisation in BrnProfile.cpp; the primary template is
// intentionally left undefined.
// ------------------------------------------------------------------------------------
template<typename TSrc, typename TDst>
void SplitArray(s32 liCount, TSrc* lpSrc,
                s32& lriBaseCount, TDst* lpBase,
                s32& lriDlcCount,  TDst* lpDlc, s32 liMaxDlcCount);

class ProfileEvent
{
public:
    // DWARF BrnProfile.h:296 (Flags enum).
    enum Flags
    {
        E_FLAG_UNDISCOVERED             = 0,
        E_FLAG_DISCOVERED               = 1,
        E_FLAG_FINISHED                 = 2,
        E_FLAG_RANK_WIN                 = 4,
        E_FLAG_NON_RANK_WIN             = 8,
        E_FLAG_WON_SPECIAL_EVENT_BEFORE = 16,
        E_FLAG_WON_EVENT_BEFORE         = 32
    };

    // DWARF BrnProfile.h:309..:332, header-inline: ARTIST holds no standalone copy of any
    // ProfileEvent method (AddEvent, DEBUG_ClearMedals and CheckIfPlayerIsAtJunctionWithAnEvent
    // 0x82390750 open-code them).
    void Construct(u32 luEventID)       { muEventID = luEventID; muFlags = 0; }
    u32  GetID() const                  { return muEventID; }
    u16  GetFlags() const               { return muFlags; }
    void SetFlags(u16 lu16Flags)        { muFlags = lu16Flags; }
    bool IsFlagSet(Flags leFlag) const  { return (muFlags & leFlag) != 0; }
    void EnableFlags(u16 lu16Flags)     { muFlags = static_cast<u16>(muFlags | lu16Flags); }
    void ClearFlags(u16 lu16Flags)      { muFlags = static_cast<u16>(muFlags & static_cast<u16>(~lu16Flags)); }
    bool IsFound() const;
    void SetFound(bool lbFound);

private:
    u32 muEventID;   // BrnProfile.h:335  (+0)
    u16 muFlags;     // BrnProfile.h:336  (+4)
    // 2 bytes trailing pad -> 8-byte stride (X360 GetItem: 8*index)
};

// The four explicit SplitArray specialisations (bodies in BrnProfile.cpp). Declared here so
// the save-image codec TU that calls them binds to the specialisation rather than implicitly
// instantiating the (deliberately undefined) primary template.
template<> void SplitArray<CarData, BrnGuiSaveLoad::CarData>(
        s32 liCount, CarData* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::CarData* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::CarData* lpDlc, s32 liMaxDlcCount);
template<> void SplitArray<LiveryData, BrnGuiSaveLoad::LiveryData>(
        s32 liCount, LiveryData* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::LiveryData* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::LiveryData* lpDlc, s32 liMaxDlcCount);
template<> void SplitArray<RivalData, BrnGuiSaveLoad::RivalData>(
        s32 liCount, RivalData* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::RivalData* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::RivalData* lpDlc, s32 liMaxDlcCount);
template<> void SplitArray<ProfileEvent, BrnGuiSaveLoad::ProfileEvent>(
        s32 liCount, ProfileEvent* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::ProfileEvent* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::ProfileEvent* lpDlc, s32 liMaxDlcCount);

// BrnProgression::MugshotInfo -- one persisted gallery photo record; the element type of
// Array<BrnProgression::MugshotInfo, 20>. N==20 and the 56-byte stride are X360-proven
// (Array<MugshotInfo,20>::GetItem returns `56*index + this`; live-count word at +1120 == 20*56;
// IsFull returns count==20).
//
// ⭐ [progression wave 2026-09-06, lane profile] THE OPAQUE 56-BYTE PAD IS GONE. The member list
// is the DecFIGS DWARF's (BrnProfile.h:345-366: mUniquePlayerID / mCaptureDate / mWorldRegion /
// miNumCaptures / mu16FileID / mbLocked, then `void Construct(UniquePlayerID, DateAndTime,
// WorldRegion, uint16_t)`), and every offset below is pinned by Profile::AddMugshot @0x82370D70,
// which builds the record on its stack and Appends it:
//   +0x00 (24B)  `std r6,0(r10) / std r31,8(r10) / std r11,0x10(r10)` -- the r5/r6/r7 doubleword
//                triple AddMugshot was handed == a 24-byte UniquePlayerID. On the X360 the DWARF's
//                `typedef UniquePlayerIDPS3 UniquePlayerID` resolves to CgsNetwork::
//                UniquePlayerIDX360 (PlayerName macName[16] @+0x00 + u64 mqXuid @+0x10 == 24B),
//                which is exactly the width and exactly the two sub-blocks the ImageManager reads.
//   +0x18 (12B)  `stw var_78 / stw var_78+4 / stw var_70` from r8 (8B) + r9's HIGH half (4B) --
//                a 12-byte struct passed left-justified in a register pair == CgsSystem::
//                DateAndTime (bool mbIsLocal @+0, FileTime @+4).
//   +0x24 (8B)   `std r23, var_6C` from r10 == BrnWorld::WorldRegion (ECounty @+0, EDistrict @+4).
//   +0x2C (4B)   `stw r7(1), var_64` / `li r11,1 ; stw r11, var_64` -- BOTH AddMugshot paths store
//                literal 1, i.e. miNumCaptures starts at one capture.
//   +0x30 (2B)   `sth r30/r31, var_60` -- mu16FileID; DeleteMugshot reads it back with `lhz 0x30`.
//   +0x32 (1B)   `stb r24(0), var_5E` -- mbLocked starts false.
// 0x33 rounded to the 8-byte alignment the 24-byte UniquePlayerID forces == 56. The layout is
// pointer-free, so it is byte-identical on the x64 host.
struct MugshotInfo
{
    typedef CgsNetwork::UniquePlayerIDX360 UniquePlayerID;   // DWARF BrnProfile.h:347

    // DWARF BrnProfile.h:365. Inlined into both of Profile::AddMugshot's Append paths on the
    // X360 (no standalone symbol); the six stores above ARE its body.
    void Construct(UniquePlayerID lUniquePlayerID, CgsSystem::DateAndTime lCaptureDate,
                   BrnWorld::WorldRegion lWorldRegion, u16 lu16FileID);

    // The named sub-block getters the BrnGameStateImageManagerBase TU builds its type-290
    // "image info" GUI record out of. They were minted declare-only when this struct was an
    // opaque pad; they are kept (that TU calls them by these names) and are now real bodies over
    // the real members -- see BrnProfile.cpp.
    // ⚠️ NAME NOTE, now that the record is recovered: `GetImageWord0/1/2` are the three words of
    // mCaptureDate (+0x18/+0x1C/+0x20) and `GetDateTaken` is mWorldRegion's 8 bytes (+0x24) -- the
    // ImageManager lane named them from the offsets it saw moved, before the DWARF member list was
    // attached. Rename them at that TU (GetCaptureDate / GetWorldRegion) rather than re-deriving
    // the offsets; the wire record they fill is unchanged either way.
    struct UniquePlayerIDImage { u64 mu64Lo; u64 mu64Hi; };
    UniquePlayerIDImage GetUniquePlayerID() const;  // +0x00 (16 bytes == the PlayerName base)
    s32  GetImageWord0() const;                      // +0x18 (mCaptureDate.mbIsLocal word)
    s32  GetImageWord1() const;                      // +0x1C (mCaptureDate FILETIME low)
    s32  GetImageWord2() const;                      // +0x20 (mCaptureDate FILETIME high)
    u64  GetDateTaken() const;                       // +0x24 (mWorldRegion's 8 bytes)
    s32  GetImageWord2C() const;                     // +0x2C (miNumCaptures)
    s32  GetFileID() const;                           // +0x30 (mu16FileID, zero-extended)
    u8   GetLockedFlag() const;                       // +0x32 (mbLocked)

    UniquePlayerID         mUniquePlayerID;   // +0x00 (24 bytes)
    CgsSystem::DateAndTime mCaptureDate;      // +0x18 (12 bytes)
    BrnWorld::WorldRegion  mWorldRegion;      // +0x24 (8 bytes)
    s32                    miNumCaptures;     // +0x2C
    u16                    mu16FileID;        // +0x30
    bool                   mbLocked;          // +0x32
    // 5 bytes trailing pad -> sizeof(MugshotInfo) == 56 (the X360 GetItem stride)
};

// ============================================================================================
// BrnProgression::Profile -- the player's persisted progression record (embedded by value
// inside ProgressionManager at +0x170).
//
// FULL BYTE-EXACT LAYOUT. Member names/types/order are the DecFIGS DWARF (BrnProfile.h:1171..);
// EVERY offset below is proven against BURNOUT_X360_ARTIST.XEX -- the count words
// (miCarCount@0x26C, miLiveryDataCount@0x270, miRivalCount@0x274, miEventCount@0x278), the
// per-record array bases (maCars@0x280 / maLiveryChoices@0x3280 / maRivals@0x6280 /
// maEvents@0x7080), the licence-picture region (NetworkTexture@102620, texture@102648, valid
// flag@112248), the mugshot region (maaMugshotInfo@112256, fileID bitfields@117896), the dates
// (licence@117996, 100%@118008) and the completion-sequence flags (seen100%@118032,
// seenElite@118038) are all read/written verbatim by this TU's functions and by
// Profile::Construct @0x823708A8 (cross-checked store-by-store).
//
// DWARF-vs-X360 deltas resolved from the binary (PS3 DWARF drift; the shipped X360 build is
// DLC-era and grew the layout):
//   * The FOUR game-mode tally arrays are int32[18] on X360 (DWARF says [17]) -- the DLC
//     island mode adds an 18th slot. PROVEN: AddGameModeTypeToDiscovered @0x82354AA0 and
//     GetGameModeTypeDiscovered @0x8240E940 hit base +192 (== 120 + 18*4), AddGameModeType-
//     Completed @0x82354B10 hits bases +264 / +336, AddTakedown @0x82354C00 pins
//     miTotalTakedownCount at +408 and maiTakedownTypeCounts at +416, and Deserialise
//     @0x8237D308 restores each array's element 17 (+188/+260/+332/+404) from the DLC blob.
//   * maiTakedownTypeCounts stays the DWARF int32[13] (Deserialise memcpy's exactly 52 bytes
//     into +416). Net size of the block is unchanged, so maiWinsPerOfflineGameMode still
//     lands at +468 and miCompletedBarrelRolls at +588 (DEBUG_ClearMedals' win-array loop
//     @0x1FC/-0x28 and SetBestStuntStats' +588 write).
//   * maNetworkChallengeData[64] (ChallengeHighScoreEntry, 56B each) + maChallengeData[64]
//     (ChallengePlayerScoreEntry, 40B each) sizes land mPlayerLicencePicture at +102620 exactly.
//   * mSeenTrophyAwardBitArray (DWARF BrnProfile.h:1279, BitArray<35u>) sits at +118024 on
//     X360 too (Get/SetSeenTrophyUnlockSequence @0x82475A30/@0x824BAA30 bit-op the qword at
//     8*(idx>>6 + 14753) == +118024). The DWARF's FOLLOWING member mAchievementsEarnt
//     (BitArray<60u>) is NOT at +118032 on X360 (the completion booleans live there); its
//     X360 home is unrecovered and it is deliberately NOT placed here.
//   * The X360 DLC-era tail (absent from the PS3 DWARF member list, which stops at miPad4):
//     maTargetEventScores Array<TargetEventScore,49> @+118072 (count word +120032, proven by
//     Get/Set/RemoveTargetEventScore), maEventScoresToUpload Array<LocalEventScoreUpload-
//     Data,49> @+120040 (count word +120824, proven by Set/RemoveEventScoreToUpload) and
//     mDeveloperChallengesCompleted FastBitArray<15> @+120832 (SetDeveloperChallengeComplete
//     @0x823621F0). sizeof(Profile) == 120840.
// ============================================================================================
class Profile
{
public:
    friend struct ProgressionDebugComponent;   // the progression debug HUD / win cheats read the profile directly
    // The persisted profile-format version Construct stamps (X360 Construct stores 28 at +0).
    static const s32 KI_NAME_LENGTH               = 32;
    static const s32 KI_MAX_RIVAL_COUNT           = 64;
    static const s32 KI_MAX_EVENTS                = 175;
    static const s32 KI_MAX_PROFILE_CAR_COUNT     = 512;
    static const s32 KI_VERSION_NUMBER            = 28;   // Construct: *(this+0) = 28
    static const s32 KI_PLAYERLICENCEPICTURE_WIDTH               = 160;
    static const s32 KI_PLAYERLICENCEPICTURE_HEIGHT              = 120;
    static const s32 KI_PLAYERLICENCEPICTURE_TEXTURESIZEINBYTES  = 9600;

    // ------------------------------------------------------------------------
    // Functions reconstructed in this TU (BrnProfile.cpp).
    // ------------------------------------------------------------------------
    void Construct();

    // ------------------------------------------------------------------------
    // The save-image codec (bodies in BrnProfile_SaveImage.cpp -- a per-function split of
    // this class's BrnProfile.cpp, the console's own home for both).
    //
    //   Serialise   @0x8237C1F0 -- live profile -> the two console save images.
    //   Deserialise @0x8237D308 -- the exact inverse.
    //
    // Argument order/roles are the X360 asm's (r3 = this, r4 = the progression image,
    // r5 = the optional PROFILEUPG table, r6 = the DLC1 image); ProfileManager::
    // ReadProfileData @0x824FF298 and ::ReportTaskCompleted @0x82513EC0 are the callers.
    // ------------------------------------------------------------------------
    void Serialise(BrnGuiSaveLoad::Profile* lpImage,
                   const ProfileUpgradeTable* lpUpgrade,
                   BrnGuiSaveLoad::ProfileDLC1* lpImageDLC1);
    void Deserialise(const BrnGuiSaveLoad::Profile* lpImage,
                     const ProfileUpgradeTable* lpUpgrade,
                     const BrnGuiSaveLoad::ProfileDLC1* lpImageDLC1);

    CarData*   AddCar(CgsID lCarId, CarData::UnlockType leUnlockType);
    void       SetCarUnlockAlreadyShown(CgsID lCarId);
    RivalData* AddRival(CgsID lRivalId, CgsID lCarId);
    ProfileEvent* AddEvent(u32 luEventID);

    CarData*       FindCar(CgsID lCarId);
    const CarData* FindCar(CgsID lCarId) const;   // DWARF h:898 (cpp:314): the same loop, ARTIST folds both onto 0x82359BF8
    RivalData*     FindRival(CgsID lRivalId);
    const RivalData* FindRival(CgsID lRivalId) const;   // DWARF h:913 (cpp:355): the same loop, ARTIST folds both onto 0x82359C48
    LiveryData*    GetChosenLiveryDataForBaseCar(CgsID lBaseCarId);
    void           SetChosenLiveryIdForBaseCar(CgsID lBaseCarId, CgsID lChosenLiveryId);
    CgsID          GetChosenLiveryIdForBaseCar(CgsID lBaseCarId) const;

    // 1-arg convenience overload (declare-only; body in another Progression TU). Named by
    // CarSelectManager::EnterJunkyard with the active player car id -- pins the chosen livery so
    // base == chosen. Kept alongside the 2-arg form this TU implements.
    void           SetChosenLiveryIdForBaseCar(CgsID lBaseCarId);

    void SetBestStuntStats(s32 liCompletedBarrelRolls, f32 lfCompletedAirSpinAngle,
                           f32 lfCompletedHandbreakTurnAngle, f32 lfCompletedDriftDistance);

    // ARTIST 0x82370D70 receives the three-qword player ID in r5-r7,
    // the date in r8-r9, and the complete WorldRegion in r10.
    s32  AddMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, MugshotInfo::UniquePlayerID lUniqueID,
                    CgsSystem::DateAndTime lDateTaken, BrnWorld::WorldRegion lRegion);
    s32  GetNumMugshots(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType);
    s32  GetNumAllMugshots();
    // Debug-info accessors, inlined into ProgressionManager::OnMugshotSent (+117992 increment, then read).
    void OnMugshotSent()            { ++miNumMugshotsSent; }
    s32  GetNumMugshotsSent() const { return miNumMugshotsSent; }

    // ADDITIVE GROW (declare-only) for the BrnGameStateImageManagerBase TU. The image-gallery
    // manager queries / mutates the persisted mugshot records through these (X360-asm-attested):
    //   GetMugshotInfo (Profile +112256 region): the leMugshotType'th gallery's liImageIndex'th
    //     mugshot record, or NULL. leMugshotType is a GameStateModuleIO::EImageGalleryType (the
    //     X360 validates < 5); taken as the s32 the X360 compares against 5.
    //   DeleteMugshot: removes the liImageIndex'th mugshot of that gallery type (returns >=0 on success).
    //   LockOrUnlockMugshot: toggles that mugshot's locked-for-deletion flag (returns true if found).
    // Bodies + the real members land with the Progression mugshot TU.
    MugshotInfo* GetMugshotInfo(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liImageIndex);
    s32          DeleteMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liImageIndex);
    bool         LockOrUnlockMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liImageIndex);

    void SetPlayerLicencePicture(const CgsNetwork::NetworkTexture* lpNewPlayerImage);
    CgsSystem::DateAndTime GetLicenceIssuedDate() const;
    void SetLicenceIssuedDateAsNow();
    CgsSystem::DateAndTime Get100PercentCompletedDate() const;

    bool GetSeen100PercentCompletionSequence() const;
    void SetSeen100PercentCompletionSequence();
    bool GetSeenEliteCompletionSequence() const;
    void SetSeenEliteCompletionSequence();

    // ADDITIVE GROW (BrnGuiHudMessageAnalyzer::Update): the "100%-complete HUD message
    // seen" flag pair, DWARF-attested shapes (BrnProfile.h:556 / :560). The X360 image
    // has no standalone symbols for either (no ledger rows; Update @0x82525FC0 inlines
    // the +118035 lbz/stb at both callsites), so they are defined inline here.
    bool GetOneHundredHudMessageViewed() const   { return mbOneHundredHudMessageViewed; }
    void SetOneHundredHudMessageViewed(bool lbViewed) { mbOneHundredHudMessageViewed = lbViewed; }

    // ADDITIVE GROW: the "this profile has never played" flag pair, DWARF-attested shapes
    // (BrnProfile.h:1129 SetIsNewProfile / :1132 GetIsNewProfile). Construct seeds it true;
    // it gates the first-boot intro (licence / photo-booth) sequence:
    //   BrnGui::InGame::Update  @0x824E0ED0 -- `lbz +118033` -> "TO_INTRO" + command 476
    //   BrnGui::Intro::Update   @0x824DF0B0 -- case WAIT_FOR_FLYBY_FINISH picks
    //                                          "ADVANCE" vs "GO_BACK" on it
    //   BrnGui::Intro::OnLeave  @0x824D1640 -- `stb 0, +118033` (clears it)
    // The X360 image has no standalone symbol for either accessor (every callsite inlines
    // the +118033 lbz/stb), so they are defined inline here -- same as the pair above.
    bool GetIsNewProfile() const               { return mbIsNewProfile; }
    void SetIsNewProfile(bool lbIsNewProfile)  { mbIsNewProfile = lbIsNewProfile; }

    // ADDITIVE GROW: the cached "type of car the player is currently in" word at +117948
    // (meCurrentCarType, logical BrnResource::ECarType). The X360 emits no accessor symbol --
    // GameStateModule::OnSpecialEventPlayerCarChange @0x8238FB40 open-codes the store as
    // `stwx r29, profile, 0x1CCBC` after reading the VehicleListEntry's car-type byte (+0xE8).
    // Defined inline here, same precedent as the GetIsNewProfile pair above.
    s32  GetCurrentCarType() const             { return meCurrentCarType; }
    void SetCurrentCarType(s32 leCarType)      { meCurrentCarType = leCarType; }

    // ---- [issue #10 odometer, 2026-09-06] the six per-frame mutators ProgressionManager::
    // PreWorldUpdate @0x823A4F68 / AddDistanceDriven @0x823668F0 drive. DWARF-declared
    // (BrnProfile.h:631 SetCarPosition, :635 SetCarDirection, :647 AddDistanceDrivenOnline,
    // :651 AddDistanceDrivenOffline, :655 AddInCarTimePlayed, :659 AddRealTimePlayed); the X360
    // emits no out-of-line symbol for any of them -- every caller inlines the load/add/store --
    // so they are defined inline here, the GetIsNewProfile precedent. Bodies are the asm's:
    //   AddDistanceDrivenOnline   `lfs/fadds/stfs 0x1D4(pm)`  == Profile+0x64 (+100)
    //   AddDistanceDrivenOffline  `lfs/fadds/stfs 0x68(profile)` == +104, THEN the per-car-type
    //                             tally: `lwzx r10, profile, 0x1CCBC` (meCurrentCarType) ->
    //                             `lfsx/fadds/stfsx profile + 0x1CCB0 + 4*type` (mafCarTypes[]).
    //                             The console indexes with no bounds test; meCurrentCarType is
    //                             written only from a VehicleListEntry's car-type byte (0..2)
    //                             and Construct seeds 0.
    //   AddInCarTimePlayed        `lfs/fadds/stfs 0x6C(profile)`  == +108
    //   AddRealTimePlayed         `lfs/fadds/stfs 0x1CD28(profile)` == +118056
    //   SetCarPosition/Direction  `lvx128 rcs+0x220 ; stvx128 pm+0x1A0` / `+0x210 -> +0x1B0`
    //                             == Profile+0x30 / +0x40 (the spawn-on-load pose).
    void AddDistanceDrivenOnline(f32 lfDistance)   { mfDistanceDrivenOnline  += lfDistance; }
    void AddDistanceDrivenOffline(f32 lfDistance)
    {
        mfDistanceDrivenOffline += lfDistance;
        mafCarTypes[meCurrentCarType] += lfDistance;
    }
    void AddInCarTimePlayed(f32 lfSeconds)         { mfInCarTimePlayed += lfSeconds; }
    void AddRealTimePlayed(f32 lfSeconds)          { mfRealTimePlayed  += lfSeconds; }
    void SetCarPosition(Vector3 lPosition)         { mCarPosition  = lPosition; }
    void SetCarDirection(Vector3 lDirection)       { mCarDirection = lDirection; }
    // [L4 boot order 2026-09-28] DWARF BrnProfile.h `Vector3 GetCarPosition() const`. No X360 symbol:
    // GameStateModule::OnProfileLoaded @0x823973D0 inlines it as `lvx128 v1, r30(profile), 0x30` and hands
    // the saved pose's position to FindNearestJunkyardID.
    Vector3 GetCarPosition() const                 { return mCarPosition; }

    // ADDITIVE GROW (BrnGui::PreRaceFlyByState::Set*Description): the progression-rank byte
    // at +112 (mi8CurrentProgressionRank, Construct seeds it -2). DWARF BrnProfile.h:553
    // gives the shape (`int8_t GetCurrentProgressionRank() const`). No standalone X360
    // symbol -- every callsite inlines the byte load `lbz r10, 0x70(profile)` and re-stores
    // it as a byte into the description record (0x824C6FCC / 0x824C762C / 0x824C7AC4) -- so
    // it is defined inline here, same precedent as the pairs above.
    s8   GetCurrentProgressionRank() const     { return mi8CurrentProgressionRank; }

    // The credits-unlock flag at +118036 (mbHasUnlockedCredits, declared below). DWARF names the pair
    // GetCreditsUnlocked / SetCreditsUnlocked (BrnProfile.h:1180 / :1183, bodies in a header: the
    // _compile dump defines both with the unit's header-inline members). Two X360 sites inline the raw
    // far-member byte through the GuiCache's profile pointer, so there is no standalone symbol:
    //   GuiCache::UnlockCredits (BrnGuiCache.h:1610), reached from CrashNavSettings::HandleControllerInput
    //     @0x824D916C -- `stbx r30(1), profile, 0x1CD14` when the credits cheat sequence completes;
    //   CrashNavSettings::ShowMenu @0x824BCE28 -- `lbzx r11, profile, 0x1CD14`, which decides
    //     whether the Credits row is selectable.
    bool GetCreditsUnlocked() const            { return mbHasUnlockedCredits; }
    void SetCreditsUnlocked(bool lbUnlocked)   { mbHasUnlockedCredits = lbUnlocked; }

    // ADDITIVE GROW: the persisted "car the player is in / where they left it" pair at +80/+88
    // (mSpawnCarId / mSpawnWheelId). The X360 emits no accessor symbols -- ProgressionManager::
    // OnPlayerCarChange @0x8237AC38 open-codes the two stores as `std r29, 0x1C0(progMgr)` /
    // `std r5, 0x1C8(progMgr)` (i.e. Profile+80/+88), and GameStateModule::OnProfileLoaded
    // @0x82397310 reads them back as `ld 0x50(profile)` / `ld 0x58(profile)` with the
    // "mSpawnCarId != 0" assert between. Defined inline, same precedent as the pairs above.
    // The accessor carries the assert (BrnProfile.h:1903): ARTIST expands it at 0x82376414, 0x82397430 and 0x8238B3E4.
    CgsID GetSpawnCarId() const
    {
        CGS_ASSERT_AT(mSpawnCarId != 0, "mSpawnCarId != 0", "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 1903);
        return mSpawnCarId;
    }
    void  SetSpawnCarId(CgsID lCarId)          { mSpawnCarId = lCarId; }
    CgsID GetSpawnWheelId() const              { return mSpawnWheelId; }
    void  SetSpawnWheelId(CgsID lWheelId)      { mSpawnWheelId = lWheelId; }

    // ⭐⭐ THE PAIR WAS SWAPPED (fixed 2026-08-27). The two derived-car unlock flags at
    // +42516/+42517 were named in DWARF DECLARATION ORDER (mbGoldCarsUnlocked first), and the
    // ARTIST asm says that order is wrong. ProgressionManager::CheckForSpecialCarUnlocks
    // @0x82396058 prints each flag next to its own accessor name, and the load is right there:
    //     ori  r28, r10, 0xA784      ; 42884 == Profile+42516
    //     lbzx r29, r31, r28         ; @0x823960A4
    //     addi r4, r11, aMprofileAresil@l   ; "mProfile.AreSilverCarsUnlocked(): "
    // ...and +42885 (Profile+42517) is the one printed "mProfile.AreGoldCarsUnlocked() : ".
    // The GATES corroborate it independently, and match the shipped game:
    //     +42516  <- GetCurrentProgressionRank() >= ProgressionData+0x14   (a licence rank) = SILVER
    //     +42517  <- ComputeCompletionPercentage() >= 100.0f               (game complete)  = GOLD
    // Rung 1 arbitrates over rung 2; DecFIGS additionally declares the accessor pair as
    // AreChromeCarsUnlocked/AreGoldCarsUnlocked (BrnProfile.h:757/:760), i.e. by ARTIST the
    // first flag's accessor had been renamed Chrome -> Silver, which is how the member names
    // and the accessor names drifted apart in the first place.
    // ⚠️ NOTHING MOVES: this is a rename only. Both bytes keep their offsets, and
    // BrnProfile_SaveImage.cpp stores them at image+42500/+42501 in the same offset order, so
    // the save layout is byte-identical before and after (the two KU_ names are renamed with
    // them so the pairing stays honest).
    // The X360 tests the SILVER one inline in ProgressionManager::AddCar @0x8237A970
    // (`lwz *(progMgr + 42884)`, i.e. Profile+42516) to decide whether to fan a new car out to
    // its derived variants -- which is why that leg's own comment already called itself the
    // "derived-(silver)-car fan-out" while testing a member spelled Gold.
    bool GetSilverCarsUnlocked() const         { return mbSilverCarsUnlocked; }
    bool GetGoldCarsUnlocked() const           { return mbGoldCarsUnlocked; }

    // ADDITIVE GROW: the two profile reads BrnGui::LicenseComponent inlines. Neither has a
    // standalone symbol in the X360 image -- every call site open-codes the load pair -- so
    // both are defined inline here, exactly as the GetIsNewProfile pair above.
    //   GetPlayerLicencePicture: `mbPlayerLicencePictureIsValid ? &mPlayerLicencePicture : NULL`
    //     (the lbz +112248 / addi +102620 pair in LicenseComponent::OnLoad @0x82440AC0,
    //      ShowLicense @0x82440C98, SetVisible @0x82440E38, SendPlayerPictureEvent @0x8243CB90).
    //   GetHaveSet100PercentCompletedDate: the +118037 byte LicenseComponent::SetPlayerInfo
    //     @0x8243C380 gates the completion-date fields on.
    const CgsNetwork::NetworkTexture* GetPlayerLicencePicture() const
    { return mbPlayerLicencePictureIsValid ? &mPlayerLicencePicture : 0; }
    bool GetHaveSet100PercentCompletedDate() const { return mbHaveSet100PercentCompletedDate; }
    // [L4 boot order 2026-09-28] DWARF BrnProfile.h:425 `void FixUp()` -- re-point the licence-picture
    // texture at the profile's own pixel buffer after a load (the NetworkTexture's buffer pointer is not
    // part of the save). The PS3 keeps it out of line (DecFIGS 0x23E8E8: Construct + the buffer Prepare);
    // the X360 inlines it into GameStateModule::OnProfileLoaded @0x82397364..0x8239738C:
    //     NetworkTexture::Construct(profile+102620)
    //     sub_82893A80(profile+102620, profile+102648, 0x2580, 0xA0, 0x78, 0x1A200052)
    // i.e. NetworkTexture::Prepare(buffer, 9600, 160, 120, PIXELFORMAT_DXT1) -- the same call and the
    // same constants SetPlayerLicencePicture @0x8235A020 uses.
    void FixUp()
    {
        mPlayerLicencePicture.Construct();
        mPlayerLicencePicture.Prepare(&macPlayerLicenceTextureData[0],
                                      KI_PLAYERLICENCEPICTURE_TEXTURESIZEINBYTES,
                                      KI_PLAYERLICENCEPICTURE_WIDTH,
                                      KI_PLAYERLICENCEPICTURE_HEIGHT,
                                      renderengine::PIXELFORMAT_DXT1);
    }

    // ---- [drive-thru wave 2026-08-27] the three setters the completion chain needs.
    // The X360 emits no standalone symbol for any of them -- ProgressionManager::
    // SendGameCompletionResults @0x82395C28 and ::CheckForSpecialCarUnlocks @0x82396058 poke
    // the bytes directly through the manager (manager+118405, manager+42884/+42885) while
    // inlining -- so they are defined inline here, the same precedent as the getters above.
    //   Set100PercentCompletedDateAsNow: `CgsSystem::DateAndTime::Update(Profile + 118008)`
    //     followed by `stbx 1 -> Profile + 118037` (0x82395C9C / 0x82395CA8) -- ONE operation
    //     in the console, so it is one method here rather than two that can be called apart.
    void Set100PercentCompletedDateAsNow()
    {
        mDate100PercentCompleted.Update();
        mbHaveSet100PercentCompletedDate = true;
    }
    void SetSilverCarsUnlocked(bool lbUnlocked) { mbSilverCarsUnlocked = lbUnlocked; }  // +42516
    void SetGoldCarsUnlocked(bool lbUnlocked)   { mbGoldCarsUnlocked   = lbUnlocked; }  // +42517

    // ADDITIVE GROW (pause wave, 2026-08-28) -- the DWARF-named readers (BrnProfile.h:757/
    // :760) for the two bytes the setters above write. CrashNavDriverDetails::
    // UpdateSetupLicense @0x824C1D6C reads +42517 inline (`ori r10,r10,0xA615 ; lbzx`) and
    // hands it to LicenseComponent::SetPlayerInfo's lbFinishedGame slot -- i.e. "the card
    // shows the completed-game face once the gold cars are unlocked", which is exactly the
    // 100%-completion gate documented at :351. Exposed by name so that caller stays off
    // the raw offset. No layout change.
    bool AreSilverCarsUnlocked() const { return mbSilverCarsUnlocked; }                 // +42516
    bool AreGoldCarsUnlocked() const   { return mbGoldCarsUnlocked; }                   // +42517

    void DEBUG_ClearMedals();
    void DEBUG_LockUnlockAllRivals(bool lbLock);   // ARTIST expands it in ProgressionManager::DEBUG_ClearMedals (0x82366C10..0x82366C3C)

    // ------------------------------------------------------------------------
    // Tally / query / persistence-tail functions reconstructed in this TU (BrnProfile.cpp);
    // method shapes (param enum types, constness, returns) follow the DecFIGS DWARF
    // (BrnProfile.h:709..1171) where attested, the X360 asm otherwise.
    // ------------------------------------------------------------------------

    // Drive-thru discovery. AddDriveThru returns the TrophyUnlockData::UnlockType awarded when
    // a category completes (0 == E_UNLOCKTYPE_NONE); the DWARF return type is
    // BrnProgression::TrophyUnlockData::UnlockType, whose full enum home is not yet
    // reconstructed (only NONE=0/COUNT=35 are committed), so the s32 underlying value is used.
    TrophyUnlockData::UnlockType AddDriveThru(CgsID lId, BrnTrigger::GenericRegion::Type leType);           // 0x82374DB8
    bool AreAllDriveThrusCompleted();                                               // 0x82361870 (DWARF: non-const)
    s32  GetDriveThrusFound() const;                                                // 0x82361778 (car parks excluded!)
    s32  GetDiscoveredEventsCount() const;                                          // DWARF h:1108; inlined (no ARTIST copy)

    // Game-mode tallies (indexed by GsmIO::EGameModeType; the X360 [18] arrays below).
    // ⭐ [D1 profile-event-list wave, 2026-08-27] AddGameModeTypeToTotals is DWARF-attested
    // (BrnProfile.h:751 `void AddGameModeTypeToTotals(EGameModeType)`) and has no standalone X360
    // symbol -- ProgressionManager::AddEventTypeToEventTotals @0x82366628 INLINES it as
    // `++*(4*(mode+30) + profile)`, i.e. `++maGameModeTypeAmount[mode]`, immediately after firing
    // the range assert whose baked location is BrnProfile.h:2047 (the same "lEGameModeType >
    // GsmIO::E_MODE_NONE" string its three siblings below carry). It is the "how many events of
    // this type exist at all" tally -- the denominator of the HUD's "Races 3/12".
    // Header-inline: the BrnProfile.cpp dump has no entry for it and the range assert is this header's line 2047
    // (ARTIST expands it in ProgressionManager::AddEventTypeToEventTotals, 0x82366684..0x823666B4).
    void AddGameModeTypeToTotals(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType)
    {
        CGS_ASSERT_AT(lEGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE,
                      "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2047);
        ++maGameModeTypeAmount[lEGameModeType];
    }
    void AddGameModeTypeCompleted(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType);    // 0x82354B10
    void AddGameModeTypeToDiscovered(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType); // 0x82354AA0
    s32  GetGameModeTypeAmount(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const;     // 0x82354A38
    s32  GetGameModeTypeDiscovered(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const; // 0x8240E940

    // ---- [drive-thru wave 2026-08-27] the four tallies ProgressionManager::OnTrophyUnlock
    // @0x82389740 reads. The X360 emits NO standalone symbol for any of them -- that function
    // reaches each one as a raw interior offset off the MANAGER while inlining the accessor
    // (manager+776/+780/+482, i.e. Profile+408/+412/+114, and Profile+304/+308/+316 for the
    // completed tallies) -- so they are defined inline here, the same precedent as
    // GetNumWinsForGameMode / GetIsNewProfile above. Named-member access replaces the console's
    // offset arithmetic; nothing is widened or moved.
    s32  GetTotalTakedownCount() const                  { return miTotalTakedownCount; }
    s32  GetTotalOnlineVerticleTakedownCount() const    { return miTotalOnlineVerticleTakedownCount; }  // sic -- DWARF spelling
    // ⭐ [road-rage wave, agent C] the writer half of the tally above. X360 inlines it into
    // GameStateModule::ProcessTakedownEvents @0x8238FF40..0x8238FF50 (`lwz/addi 1/stw 0x19C` off
    // gsm+48288 == the embedded Profile) for an online VERTICAL takedown. No symbol exists in the
    // image; de-inlined here beside its reader so no body pokes Profile+412.
    void IncrementTotalOnlineVerticleTakedownCount()    { ++miTotalOnlineVerticleTakedownCount; }
    // Profile+114. OnTrophyUnlock loads it with `lbz` + `extsb` (a SIGNED byte) for the
    // E_UNLOCKTYPE_NUM_PERCENTAGE_PARALLELPARK_ONLINE trophy.
    s8   GetPowerParkingBetweenOtherPlayersBestRating() const { return mi8PowerParkingBetweenOtherPlayersBestRating; }
    s32  GetGameModeTypeCompleted(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const
    {
        return maGameModeTypeAmountCompleted[lEGameModeType];
    }
    // DWARF :775. ARTIST has it only expanded, in ProgressionManager::OnTrophyUnlock (0x82389E18..0x82389E44): the completed
    // counts of the online race, road rage and burning home run modes against the literal 5; the number is not read.
    bool CheckForOnlineEventCompletionTrophyUnlock(u32 /*luNumber*/)
    {
        if (GetGameModeTypeCompleted(BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE) >= 5 &&
            GetGameModeTypeCompleted(BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE) >= 5 &&
            GetGameModeTypeCompleted(BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN) >= 5)
        {
            return true;
        }
        return false;
    }
    // ADDITIVE GROW [pause-stats wave 2026-08-29] -- the FOURTH tally array (+336), the sibling
    // of the +264 one above. AddGameModeTypeCompleted @0x82354B10 increments BOTH, which is what
    // pins the pair; this is the "since the start of the game" copy that survives a rank reset.
    // The Driver Details panel's five "won" counters are five indexed reads of exactly this
    // array -- TranslateGameActionsToGuiEvents case 180 reads Profile+336/+348/+356/+364/+368
    // (`lwzx` off the module base), i.e. modes 0 / 3 / 5 / 7 / 8 == OFFLINE_RACE / ROAD_RAGE /
    // BURNING_ROUTE / STUNT_ATTACK / MARKED_MAN, which is exactly how the GUI labels them
    // (races / road rages / "challenges" == burning routes / stunt runs / marked man).
    // X360-INLINED at every call site (no standalone symbol), so an inline body is the faithful
    // form -- the same precedent as GetGameModeTypeCompleted above.
    s32  GetGameModeTypeCompletedSinceTheStart(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const
    {
        return maGameModeTypeAmountCompletedSinceTheStart[lEGameModeType];
    }

    // ---- [progression wave: profile] ------------------------------------------------------
    // The SAME array under the name the console gave the out-of-line copy it emitted. The X360
    // has BOTH forms: the inline above (open-coded at the pause-stats / Driver-Details sites) and
    // a standalone symbol @0x82354B98 -- `if (lEGameModeType <= -1) assert(...)` at the baked
    // location BrnProfile.h:2108, then `return *(4 * (mode + 84) + this)` == +336 + 4*mode ==
    // maGameModeTypeAmountCompletedSinceTheStart[mode]. Its one caller is ProgressionManager::
    // OnEventFinishUpdateProfile @0x823A0040 (asm 0x823A0424), which compares it against
    // GetGameModeTypeAmount to decide the "every event of this mode completed" trophy -- the
    // comparison BrnProgressionManager_EventFinish.cpp's PARK P4 used to stand in for.
    // Bodied out-of-line (BrnProfile.cpp) because it carries the range assert the inline does not;
    // both names are kept because both shapes are in the image.
    s32  GetGameModeTypeCompletedAmountSinceTheStart(
             BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const;   // 0x82354B98

    // Offline win/loss tallies.
    void AddWinForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType);   // 0x82354C80
    void AddLossForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType);  // 0x8230FB20
    // Header-inline: the assert is this header's line 2195 (ARTIST's copy 0x8230FA40), and GetRoadRageTakedownTarget loads the
    // mode-3 tally in place (0x823277C8 `lwz 0x378`).
    s32  GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const
    {
        CGS_ASSERT_AT((leGameModeType < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT) &&
                          (leGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE),
            "( leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT ) && ( leGameModeType > GsmIO::E_MODE_NONE )",
                CGS_ARTIST_FILE_BRNPROFILE, 2195 /* ARTIST 0x8230FA74 */);
        return maiRankWinsPerOfflineGameMode[leGameModeType];
    }
    // Header-inline: the DWARF dump holds only the declaration (BrnProfile.h:587) and the unity's own
    // definition, no .cpp entry; the assert's file is this header (ARTIST 0x8230FAE4, line 2212). The
    // PreRaceFlyBy Set*Description functions load the tally straight from the profile
    // (`lwz r8,0x244(r9)` at 0x824C7620, the constant-mode assert folded away); 0x8230FAB0 is the
    // out-of-line copy the other callers use.
    s32  GetNumLossesForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const
    {
        CGS_ASSERT_AT((leGameModeType < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT) &&
                          (leGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE),
            "( leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT ) && ( leGameModeType > GsmIO::E_MODE_NONE )",
                CGS_ARTIST_FILE_BRNPROFILE, 2212 /* ARTIST 0x8230FAE4 */);

        return maiLossesPerOfflineGameMode[leGameModeType];
    }

    // ADDITIVE GROW (BrnGui::PreRaceFlyByState::Set*Description). The PLAIN offline win
    // tally -- maiWinsPerOfflineGameMode @+468 (0x1D4), NOT the rank-only array at +508.
    // Which array is which is settled by AddWinForGameMode @0x82354C80, which increments
    // BOTH `4*mode + 0x1D4` and `4*mode + 0x1FC`; the out-of-line GetNumRankWinsForGameMode
    // @0x8230FA40 reads `4*mode + 0x1FC` (+508), so +468 is the one this accessor reads.
    // Shape is the DWARF's (BrnProfile.h:574 -- int32_t, const, EGameModeType param).
    // The X360 image has NO standalone symbol for it (no `Profile::GetNumWinsForGameMode`
    // in identity.json): every caller inlines the single indexed load --
    //   0x824C6FC8 `lwz r11, 0x1D4(profile)` (SetRaceDescription,          mode 0)
    //   0x824C7AC0 `lwz r11, 0x1E8(profile)` (SetBurningRouteDescription,  mode 5)
    //   0x824C7628 `lwz r11, 0x1F4(profile)` (SetMarkedManDescription,     mode 8)
    // so it is defined inline here, the same precedent as the accessor pairs above.
    // The body opens with the same range assert as its siblings (GetNumRankWinsForGameMode 0x8230FA74 line 2195, GetNumLosses
    // 0x8230FAE4 line 2212): every caller passes a constant, so the assert folds away, but its block still separates this read
    // from the next inlined call -- the PreRaceFlyBy Set*Description functions load GuiCache::mpProfile again for the losses
    // (0x824C7394 / 0x824C7398 / 0x824C73AC). No copy of the assert survives in ARTIST; its line is the siblings' spacing (17).
    s32  GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const
    {
        CGS_ASSERT_AT((leGameModeType < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT) &&
                          (leGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE),
            "( leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT ) && ( leGameModeType > GsmIO::E_MODE_NONE )",
                CGS_ARTIST_FILE_BRNPROFILE, 2178);
        return maiWinsPerOfflineGameMode[leGameModeType];
    }

    // Takedown tallies.
    void AddTakedown(BrnGameState::ETakedownType leTakedownType);                   // 0x82354C00

    // Stunt-element sets + per-county tallies.
    void AddStuntElement(BrnGameState::StuntElementType leStuntElementType, CgsID lId,
                         BrnWorld::ECounty leCounty);                               // 0x8236AB00
    bool IsStuntElementDone(BrnGameState::StuntElementType leStuntElementType, CgsID lId) const; // 0x823619B0
    s32  GetStuntElementCount(BrnGameState::StuntElementType leStuntElementType) const;          // 0x82361950
    s32  GetStuntElementCountByCounty(BrnGameState::StuntElementType leStuntElementType,
                                      BrnWorld::ECounty leCounty) const;            // 0x82354D10

    // Event records / medals.
    const ProfileEvent* GetEvent(u32 luIndex) const;                                // 0x82354DA0

    // ⭐ [D1 profile-event-list wave, 2026-08-27] THE id->record lookup, DWARF-attested as a
    // const/non-const overload pair (BrnProfile.h:709 / :713 -- `const ProfileEvent* FindEvent
    // (uint32_t) const` / `ProfileEvent* FindEvent(uint32_t)`), matching the FindCar / FindRival
    // pair above. No standalone X360 symbol: every console caller inlines the same open-coded
    // scan (`lwz r9, 0x278(profile)` as the bound, `addi r10, profile, 0x7080` as the base, 8-byte
    // stride, `cmplw` against muEventID @+0) -- ProgressionManager::UnlockToProgressionRank
    // @0x8239DEDC, GameStateModule::CheckIfPlayerIsAtJunctionWithAnEvent @0x823906B0,
    // ProgressionManager::OnEventFinishUpdateProfile @0x823A0084 and
    // HasEventBeenWonPreviously @0x82366B30 are four copies of it. NULL when the id is unknown
    // (the console's own "not found" answer -- its callers then fire their own assert).
    const ProfileEvent* FindEvent(u32 luEventID) const;                             // inlined (see banner)
          ProfileEvent* FindEvent(u32 luEventID);                                   // inlined (see banner)

    // ADDITIVE GROW (BrnGui::PreRaceFlyByState::Set*Description). The live length of maEvents.
    // DWARF BrnProfile.h:833 gives the shape -- `uint32_t GetEventCount() const` -- while the
    // backing member miEventCount @+0x278 is a signed word (already committed below).
    // No standalone X360 symbol: every caller inlines `lwz r11, 0x278(profile)` as the bound of
    // the maEvents walk (0x824C6FDC / 0x824C763C / 0x824C7AD4), so it is defined inline here.
    // FLAG: those callsites compare the value SIGNED -- `cmpwi r11, 0 / ble` for the zero-trip
    // guard and `cmpw r7, r11 / blt` for the loop bound -- i.e. the original callers took the
    // count into an s32 before comparing. The DWARF return type is kept (it is the declaration
    // authority); reconstructed callers cast back to s32 at the comparison to match the asm.
    u32  GetEventCount() const                        { return static_cast<u32>(miEventCount); }

    // DWARF BrnProfile.h:841 (`const ProfileEvent* GetEventWithID(int32_t liEventID) const`; the dump has
    // no .cpp entry, so the body is header-inline). ARTIST holds no standalone copy: the PreRaceFlyBy
    // Set*Description functions open-code it (0x824C763C..0x824C7668 in SetMarkedManDescription: a
    // zero-trip test on miEventCount @+0x278 as a signed word, then `cmplw` of each record's id
    // against the argument over maEvents @+0x7080 with stride 8, `mr r10,<null>` when none matches).
    // The PS3 line table puts the loop at BrnProfile.h:2918..2921.
    const ProfileEvent* GetEventWithID(s32 liEventID) const
    {
        // DWARF locals: liIndex (BrnProfile.h:2917) and, in the loop block, lpEvent (:2920).
        for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
        {
            const ProfileEvent* lpEvent = &maEvents[liIndex];
            if (lpEvent->GetID() == static_cast<u32>(liEventID))
            {
                return lpEvent;
            }
        }
        return 0;
    }

    s32  GetMedalAchievedForEventWithID(s32 liEventID) const;                       // 0x82354EB0 (0 gold / 1 silver / 2 bronze / -1 none)
    u32  GetTotalWinCount(u32& lruRankWins, u32& lruNonRankWins,
                          u32& lruSpecialEventWins) const;                          // 0x82354E10
    s32  GetTotalCarsToShutDown() const;                                            // 0x823549D0 (rivals in E_STATE_UNLOCKED)

    // Prop-hit bit array.
    void RecordPropHit(s32 liZoneIndex, s32 liPropIndex);                           // 0x82361C48
    // [L4 WORLDVFX 2026-09-27] DWARF BrnProfile.h:555 / :1030. No X360 symbol of its own: the one
    // reader, ProcessGameEvents @0x823A0A18's tail, inlines it as gsm+107224 == &mabHitPropBitArray
    // and hands that address to the prop world in action 199 (PropSmashReportAction).
    typedef CgsContainers::BitArray<300000u> HitPropsBitArray;
    const HitPropsBitArray& GetHitProps() const { return mabHitPropBitArray; }

    // "Seen all events of a mode won" HUD-message bits (leModeType is the not-yet-homed
    // BrnProgression::RaceEventData::EModeType; taken as the s32 the X360 compares against 6).
    bool GetSeenAllEventTypeWonMessage(RaceEventData::EModeType leModeType) const;                       // 0x82361F58
    void SetSeenAllEventTypeWonMessage(RaceEventData::EModeType leModeType);                             // 0x823620A8

    // Trophy-unlock-sequence-seen bits (leUnlockType is BrnProgression::TrophyUnlockData::
    // UnlockType per the DWARF; taken as the s32 the X360 compares against 35).
    bool GetSeenTrophyUnlockSequence(TrophyUnlockData::UnlockType leUnlockType) const;                       // 0x82475A30
    void SetSeenTrophyUnlockSequence(TrophyUnlockData::UnlockType leUnlockType);                             // 0x824BAA30

    // Target-event-score records (Burning Route / Stunt Attack targets; X360 DLC-era tail).
    const BrnGameState::GameStateModuleIO::TargetEventScore* GetTargetEvent(CgsID lEventId) const;
    void SetTargetEventScore(BrnGameState::GameStateModuleIO::TargetEventScore::OpaqueHead lHead,
                             CgsID lEventId, s32 liScore);                          // 0x823714F8
    void RemoveTargetEventScore(CgsID lEventId);                                    // 0x82371600

    // Pending online event-score uploads (X360 DLC-era tail).
    void SetEventScoreToUpload(CgsID lEventId, s32 liScore,
                               BrnGameState::GameStateModuleIO::EGameModeType leGameMode);      // 0x82371740
    void RemoveEventScoreToUpload(CgsID lEventId);                                  // 0x823718F0
    // [L4 boot order 2026-09-28] FLAG name (this X360 DLC-era member has no DWARF entry, so neither does
    // its reader): GameStateModule::OnProfileLoaded @0x82397508..0x82397514 takes its address
    // (`addis r11, r31, 3 ; addi r11, r11, -0x6E78` == gsm+0x29188 == profile+120040) and posts it as
    // action 19's payload.
    const CgsContainers::Array<BrnNetwork::LocalEventScoreUploadData, 49>* GetEventScoresToUpload() const
    { return &maEventScoresToUpload; }

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (declare-only) -- bodies in other (not-yet-reconstructed) Progression TUs,
    // EXCEPT where marked: SetTrainingAlreadySeen / GetPlayerBaseDeformAmount / GetCarData /
    // SetDeveloperChallengeComplete / RepairUnlockedVehicle now have their X360 bodies in
    // BrnProfile.cpp. These were named by already-committed callers and are preserved here
    // verbatim. The full member layout above now backs every offset they reach.
    // ------------------------------------------------------------------------
    // DWARF BrnProfile.h:971 (the next member is :975): header-inline, ARTIST holds no symbol and
    // TrainingManager::DEBUG_ClearTrainingFlags 0x82366050 stores the four zero doublewords itself.
    void ClearTrainingFlags() { maHasPlayerSeenTraining.UnSetAll(); }
    // DWARF BrnProfile.h:968 declares it and the BrnProfile.cpp dump has no entry: header-inline. ARTIST keeps one out-of-line
    // copy (0x8231C878, called with a variable tip id) and expands it at constant ids (TrainingManager::RequestTraining
    // 0x82365E80..0x82365F80: the bit test on profile+0x1CCC0 with the bounds assert folded away).
    bool HasPlayerSeenTrainingType(ETrainingType leTrainingType) const
    {
        CGS_ASSERT_AT(leTrainingType >= 0 && leTrainingType < E_TRAINING_TYPE_COUNT,
                      "leTrainingType >= 0 && leTrainingType < E_TRAINING_TYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 2769);
        return maHasPlayerSeenTraining.IsBitSet(static_cast<u32>(leTrainingType));
    }
    void SetTrainingAlreadySeen(ETrainingType leTrainingType);   // 0x82361B20 (body in BrnProfile.cpp)

    bool IsDriveThruDiscoverd(CgsID lId, BrnTrigger::GenericRegion::Type leType) const;
    s32  GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::Type leType) const;
    // DWARF h:1087 (no per-file definition: header-inline, ARTIST keeps one copy at 0x8230FBA8). Defined after
    // the class: FindCar's body lives in BrnProfile.cpp, so the member calls it (ARTIST: `bl FindCar`).
    f32  GetPlayerBaseDeformAmount(CgsID lCarId) const;
    // ⛔ RETIRED 2026-08-27 (drive-thru link-closure wave): `void IncrementNumDiscoveredEvents()`.
    // Its RETIRE-WHEN is discharged -- DriveThruManager::UnlockCarChallengeForCar, its only
    // caller, now spells the store as AddGameModeTypeToDiscovered(E_MODE_BURNING_ROUTE), which
    // is the DWARF-attested owner of the word the console increments (ProgressionManager+0x244
    // == Profile+212 == 192 + 4*5). The alias's name claimed a generic "events discovered"
    // counter that does not exist; leaving an unreferenced wrong-named forward is how it gets
    // picked up again. Do not re-mint it.
    // ⚠️ [D1 profile-event-list wave, 2026-08-27] NAME NOTE -- this is the SAME scan as the
    // DWARF-attested Profile::FindEvent pair declared above (:709/:713), under an invented name
    // and a widened key, named by the not-yet-mounted BrnDriveThruManager TU. FindEvent is now
    // bodied; when DriveThruManager is mounted, retire this declaration in favour of it rather
    // than writing a second body. Same for ProfileEvent::IsFound / SetFound above, which are the
    // DWARF's EnableFlags / ClearFlags / IsFlagSet(E_FLAG_DISCOVERED) under invented names.
    ProfileEvent* FindProfileEventByRaceEventId(CgsID lEventId);

    const char*     GetName() const { return macName; }   // inline everywhere it is read (+4)
    s32             GetCarCount() const { return miCarCount; }   // header-inline (DWARF h:458)
    // DWARF BrnProfile.h:462, header-inline: ARTIST's assert names the header (BrnProfile.h:1923), its
    // out-of-line COMDAT copy 0x82354950 is called only by CarSelectManager::SetupNormalUnlockList /
    // SetupShutdownUnlockList, and every other caller (GuiCache::DetermineCarUnlockPending, ...) carries
    // the assert and the address arithmetic inline.
    const CarData*  GetCarData(s32 liCarIndex) const
    {
        CGS_ASSERT_AT(liCarIndex >= 0 && liCarIndex < miCarCount,
                      "liCarIndex >= 0 && liCarIndex < miCarCount",
                      "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 1923);
        return &maCars[liCarIndex];
    }
          CarData*  GetCarData(s32 liIndex);

    bool HasPlayerCompletedFreeburnChallenge(CgsID lChallengeID) const;
    u32  CompleteFreeburnChallenge(CgsID lChallengeID);

    bool IsDeveloperChallengeComplete(s32 liChallengeIndex) const;
    void SetDeveloperChallengeComplete(s32 liChallengeIndex);

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (declare-only) for the BrnProgression::ProgressionManager TU.
    // These three Profile methods are the ones the X360 ProgressionManager wrappers call
    // through the embedded Profile sub-object (each wrapper asserts its arg, then the inlined
    // Profile body asserts again at BrnProfile.h:2958/2976 -- the duplicate assert visible in
    // the X360 ProgressionManager::SetRoadRule* disassembly proves the wrapper delegates here).
    // Bodies live with the Profile TU; declaration-only suffices for the ProgressionManager
    // `cl /c` gate.
    // ------------------------------------------------------------------------

    // X360: ProgressionManager::AreRoadRulesAvailable reads this medal-progress count (Profile +42512,
    // the X360 a1[10720] read) and compares it >= 4. DWARF BrnProfile.h:1021 declares it; no BrnProfile.cpp entry and ARTIST has
    // no function of that name (every reader inlines the load), so it is header-inline.
    u32 GetMedalCountFromTheStart() const { return muMedalCountFromTheStart; }

    // ADDITIVE GROW [stuntrace waveB / agent 10] -- the SETTER half of the pair above.
    // ProgressionManager::OnEventFinishUpdateProfile @0x823A0040 open-codes the increment
    // (`addis r11, profile, 1 / addi r11, r11, -0x59F0` == Profile+0xA610 == +42512, then
    // lwz / addi 1 / stw, asm 0x823A0450..0x823A0460) -- every event won for the first time
    // bumps this tally, and ProgressionManager::AreRoadRulesAvailable's `>= 4` test is its
    // reader. The X360 emits no standalone symbol for either half (both are header-inline),
    // so this is defined inline here, exactly as the GetIsNewProfile / GetNumWinsForGameMode
    // pairs above.
    void SetMedalCountFromTheStart(u32 luCount) { muMedalCountFromTheStart = luCount; }
    // DWARF BrnProfile.h:844 `void AddToMedalCountFromTheStart();` with no .cpp definition in the
    // dumps: header-inline. ARTIST has no symbol for it and ProgressionDebugComponent::AddRaceWins
    // 0x82396420 expands it as `lwz / addi 1 / stw` on Profile+42512 (0x8239647C..0x82396488).
    void AddToMedalCountFromTheStart() { ++muMedalCountFromTheStart; }

    // ===========================================================================================
    // [stuntrace waveB fix round, 2026-08-26] THE TWO POST-EVENT HIGH-WATER MARKS. Both members
    // already sit below `private:` at their console-proven offsets (miBestStuntRunScore +616 ==
    // Profile+0x268, miHighestNumberOfTakeDownsInRoadRage +118020), and both are read-modify-write
    // "if (new > stored) stored = new" legs the wave had to DROP for want of an accessor:
    //   * ModeManager::ShowModeResults @0x823436D0 raises the best stunt-run score;
    //   * ModeManager::FinishCurrentMode @0x8234B978 raises the road-rage takedown record
    //     (offset re-derived: progMgr+0x170 + 0x20000 - 0x32FC == Profile+118020).
    // X360-INLINED on both halves (no standalone symbols), so inline bodies are the faithful form --
    // same precedent as GetIsNewProfile / GetNumWinsForGameMode / SetMedalCountFromTheStart above.
    // ===========================================================================================
    s32  GetBestStuntRunScore() const                        { return miBestStuntRunScore; }
    // Keeps the higher score itself: ARTIST forms the profile's address once for the test and the store (0x823438CC..0x823438E8).
    void SetBestStuntRunScore(s32 liScore)
    {
        if (liScore > miBestStuntRunScore)
        {
            miBestStuntRunScore = liScore;
        }
    }
    s32  GetHighestNumberOfTakeDownsInRoadRage() const       { return miHighestNumberOfTakeDownsInRoadRage; }
    void SetHighestNumberOfTakeDownsInRoadRage(s32 liTakedowns) { miHighestNumberOfTakeDownsInRoadRage = liTakedowns; }

    // [tut-ticker] X360 raw read of Profile+108 (mfInCarTimePlayed): TrainingManager::Update /
    // RequestTraining / TriggerAnyFollowOnTrainingTips all `lfs` it for the timed-tip and
    // "seconds since last tip" gates. DWARF BrnProfile.h:544 declares it with no BrnProfile.cpp entry and ARTIST has no
    // out-of-line symbol (RequestTraining reads lfs 0x6c(r27) directly): header-inline.
    // ⚠️ FLAG: [issue #10, 2026-09-06: PAID] the console writer -- ProgressionManager::PreWorldUpdate's
    // AddInCarTimePlayed arm -- is now mounted; the note below is history. (Was: nothing on this
    // build ACCUMULATES the member yet; its console writer is the
    // un-reconstructed progression time tick), so it reads as the loaded/Construct value.
    f32 GetInCarTimePlayed() const { return mfInCarTimePlayed; }

    // X360: ProgressionManager::RepairUnlockedVehicle delegates to Profile::RepairUnlockedVehicle
    // (this+0x170, lCarId) -- clears the just-repaired car's stored deform/damage.
    void RepairUnlockedVehicle(CgsID lCarId);

    // X360: ProgressionManager::SetRoadRuleNetworkHighScores -> Profile::SetRoadRuleNetworkHighScores.
    // Wholesale 3584-byte copy of the 64-entry ChallengeHighScoreEntry table into maNetworkChallengeData.
    void SetRoadRuleNetworkHighScores(const BrnStreetData::ChallengeHighScoreEntry* lpaChallengeHighScores);

    // X360: ProgressionManager::SetRoadRuleChallengeData -> Profile::SetRoadRuleChallengeData.
    // Wholesale 2560-byte copy of the 64-entry ChallengePlayerScoreEntry table into maChallengeData.
    void SetRoadRuleChallengeData(const BrnStreetData::ChallengePlayerScoreEntry* lpaChallengeScores);

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (StreetManager wave-C keystone) -- the road-rules profile accessors the
    // DWARF declares at BrnProfile.h:795-830 (+ the showtime pair at :476/:479). All are
    // header-inline in the original (the X360 folds each into its StreetManager caller:
    // OnProfileLoaded @0x82349E20, ProcessConnectedOnlineEvent @0x8234A148,
    // UpdateUserScoresFromServerRecords @0x82348FC0, ProcessNewRoadScore @0x823496C8), so the
    // bodies are the raw member reads/writes those callsites attest. No layout change.
    // ------------------------------------------------------------------------

    // DWARF :795/:798. Row accessors into the persisted road-rules tables. The OnProfileLoaded
    // memcpy sources are the row-0 pointers (the X360 reads the table bases directly).
    const BrnStreetData::ChallengeHighScoreEntry* GetNetworkChallengeData(s32 liIndex) const
    {
        return &maNetworkChallengeData[liIndex];
    }
    const BrnStreetData::ChallengePlayerScoreEntry* GetUserChallengeData(s32 liIndex) const
    {
        return &maChallengeData[liIndex];
    }

    // DWARF :812/:817. muTimeStampOfLastRoadRulesDownload (+96).
    u32  GetNetworkChallengeDownloadTimestamp() const { return muTimeStampOfLastRoadRulesDownload; }
    void SetNetworkChallengeDownloadTimestamp(u32 luTimeStamp) { muTimeStampOfLastRoadRulesDownload = luTimeStamp; }

    // DWARF :821/:826. muLastRoadRulesResetTime (+102616).
    u32  GetLastRoadRulesResetTime() const { return muLastRoadRulesResetTime; }
    void SetLastRoadRulesResetTime(u32 luResetTime) { muLastRoadRulesResetTime = luResetTime; }

    // DWARF :830 (non-const there; kept verbatim). The persisted road-rules session id,
    // assembled from its two persisted halves (+118064 high, +118044 low) exactly as the
    // X360 folds it at every score-summary payload build.
    u64 GetRoadRulesID()
    {
        return (static_cast<u64>(muRoadRulesIDHighBits) << 32) + muRoadRulesIDLowBits;
    }

    // DWARF :476/:479. miHighestShowTimeScore (+612). Plain get/set; the "only if greater"
    // guard is the ProcessNewRoadScore callsite's own attested branch.
    s32  GetNewHighShowtimeScore() const { return miHighestShowTimeScore; }
    void SetNewHighShowtimeScore(s32 liScore) { miHighestShowTimeScore = liScore; }

    // ------------------------------------------------------------------------
    // ADDITIVE GROW [pause-stats wave 2026-08-29] -- the fourteen readers
    // ProgressionManager::GetGameStats @0x8238A6A0 needs. EVERY ONE of them is inlined there
    // as a single load off the embedded Profile (the manager reaches it as `r21 = this + 0x170`
    // and then reads +0x64/+0x68/+0x71/+0x72/+0x74/+0x198/+0x1A0+4t/+0x24C/+0x250/+0x258/
    // +0x25C/+0x260/+0x264/+0x274/+0x1CD28), so no standalone X360 symbol exists for any of
    // them -- inline bodies here are the faithful form, the same precedent as
    // GetNumWinsForGameMode / GetBestStuntRunScore above. NO layout change; every member below
    // already sits at its console-proven offset.
    // ⚠️ WIDTHS ARE THE ASM'S. The two power-parking ratings are read `lbz` + `extsb`, i.e.
    // SIGNED bytes; the five stunt/air records are `lfs` floats that GetGameStats then converts
    // with `fctiwz` (a truncating float->int convert) rather than reinterpreting.
    // ------------------------------------------------------------------------
    f32  GetDistanceDrivenOnline() const      { return mfDistanceDrivenOnline; }        // +100 (lfs 0x64)
    f32  GetDistanceDrivenOffline() const     { return mfDistanceDrivenOffline; }       // +104 (lfs 0x68)
    // FLAG: distinct from GetInCarTimePlayed() (+108) -- GetGameStats' TIME_PLAYED reads the
    // REAL-time counter at +118056 (`lfsx f0, r21, 0x1CD28`), not the in-car one.
    f32  GetRealTimePlayed() const            { return mfRealTimePlayed; }               // +118056
    s8   GetPowerParkingBestRating() const    { return mi8PowerParkingBestRating; }      // +113 (lbz/extsb)
    u32  GetBestNewBurnoutChainScore() const  { return muBestNewBurnoutChainScore; }     // +116
    void SetBestBurnoutChain(u32 luBestBurnoutChain) { muBestNewBurnoutChainScore = luBestBurnoutChain; }   // DWARF :850, PS3 h:2631
    s32  GetCompletedBarrelRolls() const      { return miCompletedBarrelRolls; }         // +588
    f32  GetCompletedAirSpinAngle() const     { return mfCompletedAirSpinAngle; }        // +592 (lfs)
    f32  GetCompletedDriftDistance() const    { return mfCompletedDriftDistance; }       // +600 (lfs)
    f32  GetOncomingDistance() const          { return mfOncomingDistance; }             // +604 (lfs)
    f32  GetAirMaximum() const                { return mfAirMaximum; }                   // +608 (lfs)
    // ⭐ [boost-ticker wave 2026-09-14] The two "keep the session best" writers, DWARF
    // BrnProfile.h:483 / :490 (`void SetNewOncomingMaximum(float32_t)` /
    // `void SetNewAirMaximum(float32_t)`). The X360 emits NO standalone symbol for either --
    // their only caller, GameStateModule::ProcessGameEvents @0x823A0A18, folds each into its
    // arm as a raw compare-and-store against the profile's own slot:
    //     case 69 (in air):   if ( event[1]  > *(profile + 608) ) *(profile + 608) = event[1];
    //     case 70 (oncoming): if ( *event    > *(profile + 604) ) *(profile + 604) = *event;
    // +604 and +608 are exactly mfOncomingDistance and mfAirMaximum below, so the compare
    // belongs INSIDE the "SetNew...Maximum" the DWARF names -- an inline body here is the
    // faithful un-inlining, the same move GetOncomingDistance's neighbours already carry.
    void SetNewOncomingMaximum(f32 lfDistance)
    {
        if (lfDistance > mfOncomingDistance)
        {
            mfOncomingDistance = lfDistance;
        }
    }
    void SetNewAirMaximum(f32 lfAirTime)
    {
        if (lfAirTime > mfAirMaximum)
        {
            mfAirMaximum = lfAirTime;
        }
    }
    // maiTakedownTypeCounts (+416), the array AddTakedown writes. The DWARF spells the index
    // BrnGameState::ETakedownType; kept as s32 here so this header keeps pulling no extra enum.
    s32  GetTakedownTypeCount(BrnGameState::ETakedownType leTakedownType) const
    {
        CGS_ASSERT_AT(leTakedownType > BrnGameState::E_TAKEDOWN_NONE, "leTakedownType > BrnGameState::E_TAKEDOWN_NONE",
                      CGS_ARTIST_FILE_BRNPROFILE, 2167 /* ARTIST 0x8238AC78 */);
        return maiTakedownTypeCounts[leTakedownType];
    }
    // miRivalCount (+0x274) and the rival table's row accessor -- the "greatest rival" scan in
    // GetGameStats walks maRivals with an 0x38 stride and reads miTakedownFromCount off each.
    // The DWARF's own FindRival(CgsID) sits above; this is the by-INDEX pair the scan needs.
    s32  GetRivalCount() const                { return miRivalCount; }                   // +0x274
    // DWARF h:469; the bounds test is this accessor's (PS3 h:1857, ARTIST RenderProfileRivals 0x82372588..0x8237259C).
    const RivalData* GetRivalData(s32 liIndex) const
    {
        return (liIndex >= 0 && miRivalCount > liIndex) ? &maRivals[liIndex] : 0;      // +0x6280 + 0x38*i
    }

    // ---- [progression wave: completion] ----
    // DWARF BrnProfile.h:844 `void RecordPowerParkingRating(int32_t, bool);`. The X360 emits NO
    // standalone symbol -- its only caller, ProgressionManager::OnPowerParkResult @0x8238AF78,
    // inlines it whole (0x8238AF94..0x8238AFCC) -- so an inline body here is the faithful form,
    // the same precedent as GetPowerParkingBestRating above (which reads the byte this writes).
    //   lbz r9, 0x72(profile) / extsb / cmpw r4, r9 / ble skip / stb r4, 0x72(profile)
    //   lbz r9, 0x71(profile) / extsb / cmpw r4, r9 / ble skip / stb r4, 0x71(profile)
    // i.e. a "keep the best" max against the stored SIGNED byte, with the incoming s32 truncated
    // to its low byte by the `stb`. Reproduced as written: a rating above 127 wraps negative on
    // the console too, and clamping it here would change the value the trophy gate reads.
    void RecordPowerParkingRating(s32 liRating, bool lbBetweenOtherPlayers)
    {
        if (lbBetweenOtherPlayers)
        {
            if (liRating > static_cast<s32>(mi8PowerParkingBetweenOtherPlayersBestRating))
            {
                mi8PowerParkingBetweenOtherPlayersBestRating = static_cast<s8>(liRating);   // +114
            }
        }
        else
        {
            if (liRating > static_cast<s32>(mi8PowerParkingBestRating))
            {
                mi8PowerParkingBestRating = static_cast<s8>(liRating);                      // +113
            }
        }
    }

    // ---- [progression wave: rivals] ----
    // DWARF BrnProfile.h:1114/:1117/:1120 -- `int32_t GetNumOnlineRacesDone() const;`,
    // `int32_t GetNumOnlineRacesWon() const;`, `void OnOnlineRaceComplete(int32_t, bool);`.
    // The X360 emits NO standalone symbol for any of the three: their only caller,
    // ProgressionManager::OnOnlineRaceComplete @0x82366B98, inlines the whole trio
    // (0x82366BAC..0x82366BEC), so inline bodies here are the faithful form -- the same
    // precedent as GetDistanceDrivenOffline / RecordPowerParkingRating above. NO layout change;
    // both members already sit at their console-proven offsets.
    //   0x82366BAC  lwz/addi/stw  profile + 0x1CCE0    ; ++miNumOnlineRacesDone   (+117984)
    //   0x82366BB8  if (lbWonRace)                     ;   `clrlwi r11, r5, 24 ; beq`
    //   0x82366BC4  lwz/addi/stw  profile + 0x1CCE4    ; ++miNumOnlineRacesWon    (+117988)
    // ⚠️ FLAG: the DWARF prototype carries the player count, and the console body stores it
    // NOWHERE -- it only rides r4 on to AchievementManagerBase::OnOnlineRaceComplete. Kept in the
    // signature (it is the DWARF's) and explicitly discarded, rather than dropped from the shape.
    void OnOnlineRaceComplete(s32 liNumberOfPlayers, bool lbWonRace)
    {
        (void)liNumberOfPlayers;
        ++miNumOnlineRacesDone;                                                  // +117984
        if (lbWonRace)
        {
            ++miNumOnlineRacesWon;                                               // +117988
        }
    }
    s32  GetNumOnlineRacesDone() const        { return miNumOnlineRacesDone; }   // +117984
    s32  GetNumOnlineRacesWon() const         { return miNumOnlineRacesWon; }    // +117988

    // ---- [progression wave: medals] ---------------------------------------------------------
    // The seven accessors the licence / rank-up chain needs. EVERY ONE IS DWARF-ATTESTED and
    // header-inline: none has a standalone X360 symbol (none appears in scratch/func_index.tsv),
    // and each is open-coded at the single console site named below -- the same precedent as
    // GetCurrentProgressionRank / HasUnlockedCredits / SetMedalCountFromTheStart above.
    // NO MEMBER IS ADDED and no layout moves; every one of these reaches a member that is already
    // declared below at its console-proven offset.
    // ------------------------------------------------------------------------------------------

    // DWARF :892 `void SetCurrentProgressionRank(int8_t);` -- the setter half of
    // GetCurrentProgressionRank above (+112). UnlockToProgressionRank's shared rank tail mirrors
    // the manager's cached rank onto the profile with it (`stb r11, 0x70(profile)` @0x8239E174).
    // PS3 body h:2213..:2216: rank 5 and up opens the credits (UnlockToProgressionRank 0x8239E168..0x8239E184).
    void SetCurrentProgressionRank(s8 li8Rank)
    {
        mi8CurrentProgressionRank = li8Rank;
        if (mi8CurrentProgressionRank >= 5)
        {
            mbHasUnlockedCredits = true;
        }
    }

    // DWARF :817 `void SetNumRankWinsForGameMode(int32_t, EGameModeType);` -- ARG ORDER IS THE
    // DWARF's (value first). The setter half of GetNumRankWinsForGameMode (+508 + 4*mode);
    // ProgressionManager::FixGameModeRanks @0x82395CD8 stores through it four times
    // (`stw r11, 0x36C/0x378/0x388/0x38C(progMgr)`). The console does NOT fire the getter's range
    // assert at those four sites -- all four modes are compile-time constants there and the
    // compiler folded it away -- so it is not restated here either.
    void SetNumRankWinsForGameMode(s32 liWins,
                                   BrnGameState::GameStateModuleIO::EGameModeType leGameModeType)
    {
        maiRankWinsPerOfflineGameMode[leGameModeType] = liWins;
    }

    // DWARF `void ClearCurrentEventCompleteCounts();` -- zero maGameModeTypeAmountCompleted
    // (+264). UnlockToProgressionRank's rank tail runs it as an 18-iteration `mtctr`/`stw` loop
    // over `progMgr + 0x278` == Profile+0x108 (@0x8239E1A4..0x8239E1BC); 18 is this build's array
    // width (the DLC island mode is slot 17), which is what makes the loop count word-exact.
    void ClearCurrentEventCompleteCounts()
    {
        for (s32 liModeIndex = 0; liModeIndex < 18; ++liModeIndex)
        {
            maGameModeTypeAmountCompleted[liModeIndex] = 0;
        }
    }

    // DWARF `BrnResource::ECarType GetCurrentCarTypeWithMinDistance() const;` -- which of the
    // three car types the player has driven LEAST, i.e. the index of the smallest mafCarTypes
    // (+117936) entry. The rank tail inlines it at 0x8239E0E8..0x8239E12C, seeded from
    // flt_82029B70 == 0x7F7FFFFF == FLT_MAX (read out of image.bin at file offset 0x29B70) with
    // index 0 as the fallback, and a STRICT `<` so ties keep the earlier type.
    // ⓘ Returned as s32, matching this header's existing treatment of meCurrentCarType
    // ("logical: BrnResource::ECarType; not yet homed"); no enum is invented here.
    s32 GetCurrentCarTypeWithMinDistance() const
    {
        f32 lfSmallest = FLT_MAX;                  // flt_82029B70
        s32 liCarType  = 0;                                // r9 starts at r22 == 0
        for (s32 liIndex = 0; liIndex < 3; ++liIndex)
        {
            if (mafCarTypes[liIndex] < lfSmallest)
            {
                lfSmallest = mafCarTypes[liIndex];
                liCarType  = liIndex;
            }
        }
        return liCarType;
    }

    // DWARF `void ResetCarTypeDistances();` -- the three `stw 0` the rank tail runs over
    // mafCarTypes right after picking the least-used type (@0x8239E194..0x8239E19C).
    // A counted loop (PS3 body h:2547..:2549).
    void ResetCarTypeDistances()
    {
        for (s32 liIndex = 0; liIndex < 3; ++liIndex)
        {
            mafCarTypes[liIndex] = 0.0f;
        }
    }

    // DWARF :1072 `void ResetEventMedals(uint32_t, bool);` -- the per-event half of
    // ProgressionManager::ClearMedalsOnRankUp @0x823705D8, inlined there at
    // 0x82370708..0x82370740: mask the flag halfword down to `DISCOVERED|WON_SPECIAL_EVENT_BEFORE`
    // (0x11) for an event that carries a special-event car, else to `DISCOVERED|WON_EVENT_BEFORE`
    // (0x21). So FINISHED / RANK_WIN / NON_RANK_WIN are cleared -- the medals are earned again at
    // the new rank -- and DISCOVERED plus the matching "won before" memory survive.
    // ⓘ THE FIRST PARAMETER IS THE ARRAY INDEX, not the event id. The DWARF types it `uint32_t`
    // and does not say which; the asm settles it -- the mask is applied to the ALREADY-LOADED
    // maEvents[luIndex] record (`add r11, r30, r29` / `lhz r10, 0x7084(r11)`, r30 being the
    // 8-byte stride cursor), with no second id scan anywhere in the function.
    void ResetEventMedals(u32 luEventIndex, bool lbEventHasSpecialCar)
    {
        if (!lbEventHasSpecialCar)
        {
            maEvents[luEventIndex].SetFlags(static_cast<u16>(maEvents[luEventIndex].GetFlags()
                & (ProfileEvent::E_FLAG_DISCOVERED | ProfileEvent::E_FLAG_WON_EVENT_BEFORE)));   // 0x21
        }
        else
        {
            maEvents[luEventIndex].SetFlags(static_cast<u16>(maEvents[luEventIndex].GetFlags()
                & (ProfileEvent::E_FLAG_DISCOVERED | ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE)));   // 0x11
        }
    }

    // The non-const twin of GetRivalData above. ProgressionManager::DEBUG_ClearMedals @0x82366BF8
    // walks the same table (base +0x6280, 0x38 stride, count +0x274) and WRITES each record's
    // state word back to 0 == RivalData::E_STATE_LOCKED (`stw r9, 0(r10)` @0x82366C28).
    RivalData* GetRivalData(s32 liIndex) { return &maRivals[liIndex]; }

private:
    // ----- byte-exact member layout (offsets in comments; all X360-proven) -----
    s32   miVersionNumber;                                   // +0
    char  macName[32];                                       // +4
    Vector3 mCarPosition;                                    // +0x30 (48)
    Vector3 mCarDirection;                                   // +0x40 (64)
    CgsID mSpawnCarId;                                       // +0x50 (80)
    CgsID mSpawnWheelId;                                     // +0x58 (88)
    u32   muTimeStampOfLastRoadRulesDownload;                // +96
    f32   mfDistanceDrivenOnline;                            // +100
    f32   mfDistanceDrivenOffline;                           // +104
    f32   mfInCarTimePlayed;                                 // +108
    s8    mi8CurrentProgressionRank;                         // +112 (Construct inits -2)
    s8    mi8PowerParkingBestRating;                         // +113
    s8    mi8PowerParkingBetweenOtherPlayersBestRating;      // +114
    u32   muBestNewBurnoutChainScore;                        // +116
    // The four game-mode tally arrays are [18] on X360 (PS3 DWARF [17]; the DLC island mode
    // adds slot 17, which Serialise/Deserialise round-trip through the DLC side-blob instead
    // of the main save image). Bases proven by the tally functions: +120 (GetGameModeType-
    // Amount), +192 (Add/GetGameModeTypeDiscovered), +264/+336 (AddGameModeTypeCompleted).
    s32   maGameModeTypeAmount[18];                          // +120
    s32   maGameModeTypeAmountDiscovered[18];                // +192
    s32   maGameModeTypeAmountCompleted[18];                 // +264
    s32   maGameModeTypeAmountCompletedSinceTheStart[18];    // +336
    s32   miTotalTakedownCount;                              // +408 (AddTakedown ++(this+408))
    s32   miTotalOnlineVerticleTakedownCount;                // +412
    s32   maiTakedownTypeCounts[13];                         // +416 (DWARF [13]; AddTakedown writes +416+4*type)
    s32   maiWinsPerOfflineGameMode[10];                     // +468
    s32   maiRankWinsPerOfflineGameMode[10];                 // +508
    s32   maiLossesPerOfflineGameMode[10];                   // +548
    s32   miCompletedBarrelRolls;                            // +588
    f32   mfCompletedAirSpinAngle;                           // +592
    f32   mfCompletedHandbreakTurnAngle;                     // +596
    f32   mfCompletedDriftDistance;                          // +600
    f32   mfOncomingDistance;                                // +604
    f32   mfAirMaximum;                                      // +608
    s32   miHighestShowTimeScore;                            // +612
    s32   miBestStuntRunScore;                               // +616
    s32   miCarCount;                                        // +0x26C (620)
    s32   miLiveryDataCount;                                 // +0x270 (624)
    s32   miRivalCount;                                      // +0x274 (628)
    s32   miEventCount;                                      // +0x278 (632)
    CarData      maCars[512];                                // +0x280 (640)
    LiveryData   maLiveryChoices[512];                       // +0x3280 (12928)
    RivalData    maRivals[64];                               // +0x6280 (25216)
    ProfileEvent maEvents[175];                              // +0x7080 (28800)
    CgsContainers::Set<CgsID, 512u> maStuntElements[3];                     // +30200
    u32   muMedalCountFromTheStart;                          // +42512
    // ⭐⭐ ORDER IS THE X360's, NOT THE DWARF's -- see the accessor pair above. DecFIGS declares
    // mbGoldCarsUnlocked first (BrnProfile.h:1228/:1229); CheckForSpecialCarUnlocks @0x82396058
    // prints +42516 as AreSilverCarsUnlocked() and gates it on the progression rank, and prints
    // +42517 as AreGoldCarsUnlocked() and gates it on 100% completion.
    bool  mbSilverCarsUnlocked;                              // +42516  (rank-gated)
    bool  mbGoldCarsUnlocked;                                // +42517  (100%-completion-gated)
    CgsContainers::Set<CgsID, 5u>  mJunkYardsDriveThruSet;                  // +42520 (len word +42560)
    CgsContainers::Set<CgsID, 11u> mBodyShopsDriveThruSet;                  // +42568 (len word +42656)
    CgsContainers::Set<CgsID, 5u>  mPaintShopsDriveThruSet;                 // +42664 (len word +42704)
    CgsContainers::Set<CgsID, 14u> mGasStationsDriveThruSet;                // +42712 (len word +42824)
    CgsContainers::Set<CgsID, 11u> mCarParksDriveThruSet;                   // +42832 (len word +42920)
    CgsContainers::Array<CgsID, 2000u> maFreeBurnChallengeData;             // +42928
    CgsContainers::BitArray<300000u>   mabHitPropBitArray;   // +58936 (37504 bytes)
    s16   maaiStuntCountsByCounty[3][5];                     // +96440
    BrnStreetData::ChallengeHighScoreEntry   maNetworkChallengeData[64];  // +96472 (56B each)
    BrnStreetData::ChallengePlayerScoreEntry maChallengeData[64];         // +100056 (40B each)
    u32   muLastRoadRulesResetTime;                          // +102616
    CgsNetwork::NetworkTexture mPlayerLicencePicture;        // +102620 (28 bytes)
    char  macPlayerLicenceTextureData[9600];                 // +102648
    bool  mbPlayerLicencePictureIsValid;                     // +112248
    CgsContainers::Array<MugshotInfo, 20u> maaMugshotInfo[5];               // +112256 (1128B each)
    // ⭐ [progression wave 2026-09-06, lane profile] 20u, NOT the DWARF's 30u. The X360 pins
    // NUMBITS at 20 twice: AddMugshot's SetBit-side guard fires "luIndex < NUMBITS"
    // (CgsBitArray.h:241) on `cmplwi r31, 0x14`, and DeleteMugshot's streams "Index: <n>, Number
    // of bits: 20" (CgsBitArray.h:222) from `li r4, 0x14`. 20 == the gallery capacity above; the
    // PS3 build had 30-photo galleries. One 64-bit field either way, so 5 * 8 == 40 bytes and the
    // save-image block (BrnProfile_SaveImage.cpp's five-qword copy) is unchanged.
    // A SET bit means that file id is AVAILABLE: Profile::Construct stores all-ones into each
    // field (`std r26(-1)` @0x82370BD4), AddMugshot takes the first set bit and CLEARS it
    // (`andc`), and DeleteMugshot SETS the freed id back.
    CgsContainers::BitArray<20u> maAvailableMugshotFileIDs[5];// +117896 (8B each)
    f32   mafCarTypes[3];                                    // +117936
    s32   meCurrentCarType;                                  // +117948  (logical: BrnResource::ECarType; not yet homed)
    CgsContainers::BitArray<256u> maHasPlayerSeenTraining;   // +117952 (32 bytes)
    s32   miNumOnlineRacesDone;                              // +117984
    s32   miNumOnlineRacesWon;                               // +117988
    s32   miNumMugshotsSent;                                 // +117992
    CgsSystem::DateAndTime mDateLicenceIssued;               // +117996 (12 bytes)
    CgsSystem::DateAndTime mDate100PercentCompleted;         // +118008 (12 bytes)
    s32   miHighestNumberOfTakeDownsInRoadRage;              // +118020
    // Trophy-unlock-sequence-seen bits (DWARF BrnProfile.h:1279). One 64-bit field; the X360
    // Get/SetSeenTrophyUnlockSequence bit-op the qword at +118024 exactly where the DWARF
    // orders it. (The DWARF's FOLLOWING member, mAchievementsEarnt BitArray<60u>, is NOT here
    // on X360 -- the completion booleans below sit at +118032 -- and stays unplaced.)
    CgsContainers::BitArray<35u> mSeenTrophyAwardBitArray;   // +118024 (8 bytes)
    bool  mb100PercentCompletionSequenceShown;               // +118032
    bool  mbIsNewProfile;                                    // +118033 (Construct inits true)
    bool  mbCreditsSequenceViewed;                           // +118034
    bool  mbOneHundredHudMessageViewed;                      // +118035
    bool  mbHasUnlockedCredits;                              // +118036
    bool  mbHaveSet100PercentCompletedDate;                  // +118037
    bool  mbHaveSeenEliteCompletionSequence;                 // +118038
    bool  mbRedundantBool4;                                  // +118039
    s8    miPad1;                                            // +118040
    s16   miPad2;                                            // +118042
    u32   muRoadRulesIDLowBits;                              // +118044
    CgsContainers::BitArray<6u> mSeenCompleteAllEventTypeArray; // +118048 (8 bytes)
    f32   mfRealTimePlayed;                                  // +118056
    f32   mfRedundantFloat4;                                 // +118060
    u32   muRoadRulesIDHighBits;                             // +118064
    s16   miPad3;                                            // +118068
    s8    miPad4;                                            // +118070
    // ----- X360 DLC-era tail (the PS3 DWARF member list stops at miPad4) -----
    // Member names are this TU's (the tail is absent from the DWARF); offsets/strides are
    // X360-proven by the target-score / upload-score / developer-challenge functions. The
    // X360 Construct's three late zero stores (+120032 / +120824 / +120832) are exactly the
    // two Array count-word Clear()s and the FastBitArray zero.
    //
    // NOTE: this struct is NOT byte-size-asserted. The X360 member offsets quoted throughout are
    // the 32-bit-pointer ABI offsets (proven from the XEX); the PC reconstruction compiles 64-bit,
    // so any embedded pointer-bearing member (e.g. CgsNetwork::NetworkTexture, the Array<>/Set<>
    // count words, BitArray storage) is naturally wider here. Every function reaches its members BY
    // NAME, so behaviour is identical regardless of the exact byte offset on the PC target.
    CgsContainers::Array<BrnGameState::GameStateModuleIO::TargetEventScore, 49> maTargetEventScores;   // X360 +118072 (count @ +120032 == +0x7A8 into the array)
    CgsContainers::Array<BrnNetwork::LocalEventScoreUploadData, 49>             maEventScoresToUpload; // X360 +120040 (count @ +120824 == +0x310 into the array)
    CgsContainers::FastBitArray<15u>                             mDeveloperChallengesCompleted; // X360 +120832 (one u64 field; 15 == GsmIO::E_DEVELOPER_CHALLENGE_COUNT)
    // X360 end: +120840 == sizeof(Profile)

    // Never-called compile-time attestation of the completion-sequence flag cluster (X360
    // accessor asm: Get/SetSeen100PercentCompletionSequence lbzx/stbx @ +0x1CD10 (118032),
    // Get/SetSeenEliteCompletionSequence @ +0x1CD16 (118038)). The ABSOLUTE X360 offsets are
    // not pinnable on the x64 gate host (pointer-bearing members earlier in the image widen --
    // see the NOTE above), so pin the pointer-width-INVARIANT facts the four accessors depend
    // on: the flags are single bytes, and the elite flag sits exactly 6 bytes after the
    // 100%-completion flag (the bool run between them is attested by Construct's byte stores
    // @ +118032..+118039).
    static void _AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(((Profile*)0)->mb100PercentCompletionSequenceShown) == 1),
                      "completion flags are single bytes (X360 lbzx/stbx)");
        CGS_STATIC_ASSERT((offsetof(Profile, mbHaveSeenEliteCompletionSequence) -
                      offsetof(Profile, mb100PercentCompletionSequenceShown) == 6),
                      "X360: elite flag @ +0x1CD16 == 100%-completion flag @ +0x1CD10 + 6");
        CGS_STATIC_ASSERT((offsetof(Profile, mbRedundantBool4) -
                      offsetof(Profile, mb100PercentCompletionSequenceShown) == 7),
                      "X360: the eight-bool completion cluster is contiguous (+118032..+118039)");
    }
};

// ARTIST 0x8230FBA8: the persisted deform amount for the owned car with the given id (0.0 when not owned).
inline f32 Profile::GetPlayerBaseDeformAmount(CgsID lCarId) const
{
    const CarData* lpCarData = FindCar(lCarId);
    if (lpCarData)
        return lpCarData->mfUnlockDeformedAmount;

    return 0.0f;
}

// ARTIST 0x82354DA0, header-inline (DWARF h:837; its line 3004 is expanded in the debug component's event loops, 0x823722B0).
inline const ProfileEvent* Profile::GetEvent(u32 luIndex) const
{
    CGS_ASSERT_AT(luIndex < static_cast<u32>(miEventCount),
        "luIndex < static_cast<uint32_t>(miEventCount)",
            "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 3004 /* ARTIST 0x82354DD0 */);
    return &maEvents[luIndex];
}

// ARTIST 0x82354E10, header-inline (PS3 line table BrnProfile.h:2971..2979, expanded in UpdatePlayerMedals): every event's best
// medal into the three out-params. ARTIST's callers keep nothing in volatile registers over the call (0x8239FE8C).
inline u32 Profile::GetTotalWinCount(u32& lruRankWins, u32& lruNonRankWins, u32& lruSpecialEventWins) const
{
    lruRankWins        = 0;
    lruNonRankWins     = 0;
    lruSpecialEventWins = 0;

    for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
    {
        const ProfileEvent& lEvent = maEvents[liIndex];
        if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_RANK_WIN))
        {
            ++lruRankWins;
        }
        else if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_NON_RANK_WIN))
        {
            ++lruNonRankWins;
        }
        else if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE))
        {
            ++lruSpecialEventWins;
        }
    }

    return lruRankWins;
}

// ====================================================================================
// Profile::GetMedalAchievedForEventWithID  @ 0x82354EB0
// The medal earned for the event with the given id: 0 (gold) when the rank-win flag is
// set, 1 (silver) for a non-rank win, 2 (bronze) for a special-event win, -1 when the
// event is unknown or unwon. The .cpp dump of DWARF does not have it, and ARTIST keeps the copy with the header's others.
// ====================================================================================
inline s32 Profile::GetMedalAchievedForEventWithID(s32 liEventID) const
{
    for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
    {
        const ProfileEvent& lEvent = maEvents[liIndex];
        if (lEvent.GetID() == static_cast<u32>(liEventID))
        {
            if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_RANK_WIN))
                return 0;
            if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_NON_RANK_WIN))
                return 1;
            if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE))
                return 2;
            break;
        }
    }
    return -1;
}

} // namespace BrnProgression


namespace BrnProgression {
// ====================================================================================
// Profile::SetDeveloperChallengeComplete  @ 0x823621F0
// Set one developer-challenge-completed bit. The two range asserts stream "Out of range
// developer challnge<i>.\n" ('challnge' typo is X360 rodata); the third is the
// FastBitArray SetBit guard (CgsFastBitArray.h:431). 15 == GsmIO::E_DEVELOPER_CHALLENGE_COUNT.
// ====================================================================================
inline void Profile::SetDeveloperChallengeComplete(s32 liChallengeIndex)
{
    // ARTIST 0x82362240 / 0x823622BC: StrStream over gpcMessageBuffer, "Out of range developer challnge" (0x8202D8B0),
    // operator<<(s32), ".\n" (0x8202D8D0), FireAssert in BrnProfile.h (0x82021EEC) lines 0xD42 / 0xD43. The
    // FastBitArray::SetBit guard (CgsFastBitArray.h:431) is the inlined assert of SetBit below.
    CGS_ASSERT_STREAM_AT(liChallengeIndex >= 0, "Out of range developer challnge" << liChallengeIndex << ".\n",
                         "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 3394);
    CGS_ASSERT_STREAM_AT(liChallengeIndex < 15, "Out of range developer challnge" << liChallengeIndex << ".\n",
                         "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 3395);

    mDeveloperChallengesCompleted.SetBit(static_cast<u32>(liChallengeIndex));
}

// ------------------------------------------------------------------------------------
// Profile::SetRoadRuleNetworkHighScores  (callee of ProgressionManager::SetRoadRuleNetworkHighScores
// @0x82311430) -- wholesale copy of the 64-entry ChallengeHighScoreEntry table into
// maNetworkChallengeData (Profile+96472). X360 XMemCpy size 3584 == 64 * 56.
// ------------------------------------------------------------------------------------
inline void Profile::SetRoadRuleNetworkHighScores(const BrnStreetData::ChallengeHighScoreEntry* lpaChallengeHighScores)
{
    CGS_ASSERT_AT(lpaChallengeHighScores, "lpaChallengeHighScores", CGS_ARTIST_FILE_BRNPROFILE, 2958);
    CgsCore::MemCpy(maNetworkChallengeData, lpaChallengeHighScores, sizeof(maNetworkChallengeData));
}

// ------------------------------------------------------------------------------------
// Profile::SetRoadRuleChallengeData  (callee of ProgressionManager::SetRoadRuleChallengeData)
// -- wholesale copy of the 64-entry ChallengePlayerScoreEntry table into maChallengeData
// (Profile+100056). X360 XMemCpy size 2560 == 64 * 40.
// ------------------------------------------------------------------------------------
inline void Profile::SetRoadRuleChallengeData(const BrnStreetData::ChallengePlayerScoreEntry* lpaChallengeScores)
{
    CGS_ASSERT_AT(lpaChallengeScores, "lpaChallengeScores", CGS_ARTIST_FILE_BRNPROFILE, 2976);
    CgsCore::MemCpy(maChallengeData, lpaChallengeScores, sizeof(maChallengeData));
}
}


namespace BrnProgression {
// ====================================================================================
// Profile::SetSeenTrophyUnlockSequence  @ 0x824BAA30
// ====================================================================================
inline void Profile::SetSeenTrophyUnlockSequence(TrophyUnlockData::UnlockType leUnlockType)
{
    CGS_ASSERT_AT(leUnlockType > TrophyUnlockData::E_UNLOCKTYPE_NONE, "leUnlockType > BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 3303);  // :3303
    CGS_ASSERT_AT(leUnlockType < TrophyUnlockData::E_UNLOCKTYPE_COUNT, "leUnlockType < BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3304); // :3304
    CgsContainers::BitArray<35u>& lrFlags = mSeenTrophyAwardBitArray;
    const u32 luIndex = static_cast<u32>(leUnlockType);

    lrFlags.SetBit(luIndex);
}
}


namespace BrnProgression {
// ====================================================================================
// Profile::GetGameModeTypeDiscovered  @ 0x8240E940
// ====================================================================================
inline s32 Profile::GetGameModeTypeDiscovered(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const
{
    CGS_ASSERT_AT(lEGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2072 /* ARTIST 0x8240E96C */);


    return maGameModeTypeAmountDiscovered[lEGameModeType];
}

// ====================================================================================
// Profile::AddLossForGameMode  @ 0x8230FB20
// Bump the loss tally for one OFFLINE game-mode, clamping the result to at least 1
// (the X360 re-stores 1 when the incremented word compares < 1 -- overflow guard).
// ====================================================================================
inline void Profile::AddLossForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType)
{
    CGS_ASSERT_AT((leGameModeType < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT) && (leGameModeType > BrnGameState::GameStateModuleIO::E_MODE_NONE),
        "( leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT ) && ( leGameModeType > GsmIO::E_MODE_NONE )",
            CGS_ARTIST_FILE_BRNPROFILE, 2303 /* ARTIST 0x8230FB54 */);


    ++maiLossesPerOfflineGameMode[leGameModeType];
    if (maiLossesPerOfflineGameMode[leGameModeType] < 1)
        maiLossesPerOfflineGameMode[leGameModeType] = 1;
}
}


namespace BrnProgression {
// ====================================================================================
// Profile::GetCarData  @ 0x82354950 -- the const overload is header-inline now (BrnProfile.h:1923
// in ARTIST's assert, DWARF BrnProfile.h:462); the non-const overload (already committed in the
// declaration set) keeps its out-of-line body.
// ====================================================================================
inline CarData* Profile::GetCarData(s32 liCarIndex)
{
    CGS_ASSERT_AT(liCarIndex >= 0 && liCarIndex < miCarCount,
               "liCarIndex >= 0 && liCarIndex < miCarCount", CGS_ARTIST_FILE_BRNPROFILE, 1923);

    return &maCars[liCarIndex];
}

// ====================================================================================
// Profile::IsDeveloperChallengeComplete   (declared BrnProfile.h:611)
//
// The read twin of SetDeveloperChallengeComplete below. It has NO out-of-line symbol in the
// ARTIST image -- every call site folds it inline -- so the body is recovered from those folds.
// The clearest is BrnGameState::DeveloperChallengeManager::OnEventWin @0x8238DB10, which folds it
// FIVE times, once per challenge it can trip (0x8238DC00, 0x8238DCA4, 0x8238DD70, 0x8238DF38,
// 0x8238DFD8). Each fold is byte-identical apart from the mask:
//
//     lwz     r11, 0xA4(this)        ; mpProgressionManager
//     add     r11, r11, 0x1D970      ; + 121200
//     ld      r11, 0(r11)            ; the ONE 64-bit bit field, loaded whole
//     cmpldi  r11, 0 ; beq -> result = 0
//     rlwinm  r11, r11, 0,<b>,<b>    ; isolate the challenge's bit in the low word
//     cmpldi  r11, 0 ; result = (bit != 0)
//
// 121200 is the SAME slot SetDeveloperChallengeComplete writes: that function reaches the array
// as `this + 0x20000 - 0x2800` == Profile+0x1D800 (asm 0x82362330), and DeveloperChallengeManager
// holds the ProgressionManager, whose embedded Profile starts at +0x170 (the manager's own
// `addic. r11, r11, 0x170` GetProfile() assert) -- 0x170 + 0x1D800 == 0x1D970 exactly.
// The five masks decode straight onto the five challenge indices the same function then passes to
// SetChallengeCompleted, which pins index == bit number:
//     rlwinm 0,23,23 -> 1<<8  -> li r4,8      rlwinm 0,22,22 -> 1<<9  -> li r4,9
//     rlwinm 0,17,17 -> 1<<14 -> li r4,0xE    rlwinm 0,28,28 -> 1<<3  -> li r4,3
//     rlwinm 0,27,27 -> 1<<4  -> li r4,4
// so the body is FastBitArray<15>::IsBitSet(liChallengeIndex) and nothing else. The console's
// "whole field != 0" pre-test in front of the mask is the compiler's own fast reject on a
// single-field array (a set bit implies a non-zero field); it changes no result.
//
// NO range assert is reproduced: unlike the Set twin, not one of the five folds emits the
// "Out of range developer challnge" assert pair, and every fold has a constant index, so there is
// no evidence either way about a guard the compiler would have folded away. Inventing one would be
// inventing behaviour; the caller-side indices are the enum's own.
// ====================================================================================
__forceinline bool Profile::IsDeveloperChallengeComplete(s32 liChallengeIndex) const
{
    return mDeveloperChallengesCompleted.IsBitSet(static_cast<u32>(liChallengeIndex));
}

// ARTIST 0x823619F8, its assert names this header (:2538) and TranslateGameActionsToGuiEvents 0x823ECABC inlines it.
inline s32 Profile::GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::Type leType) const
{
    switch (leType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        return static_cast<s32>(mJunkYardsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        return static_cast<s32>(mBodyShopsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        return static_cast<s32>(mPaintShopsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        return static_cast<s32>(mGasStationsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        return static_cast<s32>(mCarParksDriveThruSet.GetLength());

    default:
        CGS_FAIL_STREAM_AT("We must know what type of drive through this is! Right now we don't\n",
                             CGS_ARTIST_FILE_BRNPROFILE, 2538);
        break;
    }

    return 0;   // X360 `result = 0` on the assert arm
}
}

namespace BrnProgression {
inline TrophyUnlockData::UnlockType Profile::AddDriveThru(CgsID lId, BrnTrigger::GenericRegion::Type leType)
{
    switch (leType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        mJunkYardsDriveThruSet.Insert(lId);
        if (mJunkYardsDriveThruSet.GetLength() == 5)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_JUNKYARDS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        mBodyShopsDriveThruSet.Insert(lId);
        if (mBodyShopsDriveThruSet.GetLength() == 11)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_BODYSHOPS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        mPaintShopsDriveThruSet.Insert(lId);
        if (mPaintShopsDriveThruSet.GetLength() == 5)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_PAINTSHOPS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        mGasStationsDriveThruSet.Insert(lId);
        if (mGasStationsDriveThruSet.GetLength() == 14)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_GASSTATIONS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        mCarParksDriveThruSet.Insert(lId);
        return TrophyUnlockData::E_UNLOCKTYPE_NONE;

    default:
        CGS_FAIL_STREAM_AT("We must know what type of drive through this is! Right now we don't\n",
                             CGS_ARTIST_FILE_BRNPROFILE, 2436);
        break;
    }

    return TrophyUnlockData::E_UNLOCKTYPE_NONE;
}

inline bool Profile::IsDriveThruDiscoverd(CgsID lId, BrnTrigger::GenericRegion::Type leType) const
{
    switch (leType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        return mJunkYardsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        return mBodyShopsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        return mPaintShopsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        return mGasStationsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        return mCarParksDriveThruSet.Contains(lId);

    default:
        CGS_FAIL_STREAM_AT("We must know what type of drive through this is! Right now we don't\n",
                             CGS_ARTIST_FILE_BRNPROFILE, 2587);
        break;
    }

    return false;   // X360 `result = 0` on the assert arm
}

inline void Profile::AddTakedown(BrnGameState::ETakedownType leTakedownType)
{
    CGS_ASSERT_AT(leTakedownType > BrnGameState::E_TAKEDOWN_NONE,
        "leTakedownType > BrnGameState::E_TAKEDOWN_NONE",
            CGS_ARTIST_FILE_BRNPROFILE, 2285 /* ARTIST 0x82354C2C */);


    ++miTotalTakedownCount;
    ++maiTakedownTypeCounts[leTakedownType];
}

inline void Profile::AddStuntElement(BrnGameState::StuntElementType leStuntElementType, CgsID lId,
                              BrnWorld::ECounty leCounty)
{
    CGS_ASSERT_AT(leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT,
               "leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 2328);

    // ARTIST 0x8236AB4C copies the key for Find, while Insert uses the argument slot.
    const CgsID lStuntID = lId;
    if (maStuntElements[leStuntElementType].Find(lStuntID) == CgsContainers::Set<CgsID, 512u>::KU_INVALID &&
        leCounty < BrnWorld::E_COUNTY_VALID_COUNT)
    {
        ++maaiStuntCountsByCounty[leStuntElementType][leCounty];
    }

    maStuntElements[leStuntElementType].Insert(lId);
}

inline s32 Profile::GetStuntElementCountByCounty(BrnGameState::StuntElementType leStuntElementType,
                                          BrnWorld::ECounty leCounty) const
{
    CGS_ASSERT_AT(leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT,
        "leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT",
            CGS_ARTIST_FILE_BRNPROFILE, 2487 /* ARTIST 0x82354D40 */);

    CGS_ASSERT_AT(leCounty < BrnWorld::E_COUNTY_VALID_COUNT,
        "leCounty < BrnWorld::E_COUNTY_VALID_COUNT",
            CGS_ARTIST_FILE_BRNPROFILE, 2488 /* ARTIST 0x82354D64 */);


    return maaiStuntCountsByCounty[leStuntElementType][leCounty];
}

inline void Profile::RepairUnlockedVehicle(CgsID lCarId)
{
    CarData* lpCarData = FindCar(lCarId);

    CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE_BRNPROFILE, 3154);  // ARTIST 0x82361F1C..0x82361F28
    lpCarData->mfUnlockDeformedAmount = 0.0f;
}

inline void Profile::RecordPropHit(s32 liZoneIndex, s32 liPropIndex)
{
    CGS_ASSERT_STREAM_AT(liZoneIndex < 500, "Zone Index: " << liZoneIndex << " Prop index: " << liPropIndex << "\n",
                         CGS_ARTIST_FILE_BRNPROFILE, 3137);
    CGS_ASSERT_STREAM_AT(liPropIndex < 600, "Zone Index: " << liZoneIndex << " Prop index: " << liPropIndex << "\n",
                         CGS_ARTIST_FILE_BRNPROFILE, 3138);

    const u32 luBitIndex = static_cast<u32>(600 * liZoneIndex + liPropIndex);
    HitPropsBitArray& lrHitProps = mabHitPropBitArray;
    lrHitProps.SetBit(luBitIndex);
}

inline bool Profile::GetSeenAllEventTypeWonMessage(RaceEventData::EModeType leModeType) const
{
    CGS_ASSERT_AT(leModeType > RaceEventData::E_MODE_INVALID, "leModeType > RaceEventData::E_MODE_INVALID", CGS_ARTIST_FILE_BRNPROFILE, 3320);   // :3320
    CGS_ASSERT_AT(leModeType < RaceEventData::E_MODE_COUNT, "leModeType < RaceEventData::E_MODE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3321);     // :3321
    const u32 luIndex = static_cast<u32>(leModeType);

    return mSeenCompleteAllEventTypeArray.IsBitSet(luIndex);
}

inline void Profile::SetSeenAllEventTypeWonMessage(RaceEventData::EModeType leModeType)
{
    CGS_ASSERT_AT(leModeType > RaceEventData::E_MODE_INVALID, "leModeType > RaceEventData::E_MODE_INVALID", CGS_ARTIST_FILE_BRNPROFILE, 3336);   // :3336
    CGS_ASSERT_AT(leModeType < RaceEventData::E_MODE_COUNT, "leModeType < RaceEventData::E_MODE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3337);     // :3337
    CgsContainers::BitArray<6u>& lrFlags = mSeenCompleteAllEventTypeArray;
    const u32 luIndex = static_cast<u32>(leModeType);

    lrFlags.SetBit(luIndex);
}

inline bool Profile::GetSeenTrophyUnlockSequence(TrophyUnlockData::UnlockType leUnlockType) const
{
    CGS_ASSERT_AT(leUnlockType > TrophyUnlockData::E_UNLOCKTYPE_NONE, "leUnlockType > BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 3287);  // :3287
    CGS_ASSERT_AT(leUnlockType < TrophyUnlockData::E_UNLOCKTYPE_COUNT, "leUnlockType < BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3288); // :3288
    const u32 luIndex = static_cast<u32>(leUnlockType);

    return mSeenTrophyAwardBitArray.IsBitSet(luIndex);
}

inline void Profile::SetTrainingAlreadySeen(ETrainingType leTrainingType)
{
    CGS_ASSERT_AT(leTrainingType >= 0 && leTrainingType < E_TRAINING_TYPE_COUNT,
               "leTrainingType >= 0 && leTrainingType < E_TRAINING_TYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 2761);  // :2761
    CgsContainers::BitArray<256u>& lrFlags = maHasPlayerSeenTraining;
    const u32 luIndex = static_cast<u32>(leTrainingType);

    lrFlags.SetBit(luIndex);
}
}

namespace BrnProgression {
inline s32 Profile::GetGameModeTypeCompletedAmountSinceTheStart(BrnGameState::GameStateModuleIO::EGameModeType lEGameModeType) const
{
    CGS_ASSERT_AT(lEGameModeType > -1,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2108 /* ARTIST 0x82354BC4 */);


    return maGameModeTypeAmountCompletedSinceTheStart[lEGameModeType];
}
}

#endif // BRN_PROFILE_H
