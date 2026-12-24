#ifndef SHAREDCLASSES_DATALISTS_VEHICLELISTENTRY_H
#define SHAREDCLASSES_DATALISTS_VEHICLELISTENTRY_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // CgsID (GetId return)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"   // CgsSound::Playback::Name (mRivalUnlockName)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // Attribute::Key

// VehicleListEntry.h
// Single home of BrnResource::VehicleListEntry, the per-vehicle record inside a
// serialised VehicleListResource (sizeof == 0xF0 / 240, the stride
// GetSerialisedResourceDescriptor @0x8267B540 multiplies the vehicle count by).
//
// The on-disk layout (160-byte opaque header, then the embedded attrib/voice-over
// collision keys with their inter-key padding) is recovered from
// VehicleListResourceType::FixUp @0x8267DD60, which destructs each key in turn. This
// header is the one definition; VehicleListResourceType.cpp includes it rather than
// re-declaring the struct.
//
// ELiveryType (nested enum) is the livery-kind tag used by the per-car derived-livery
// lists -- BrnProgression::DerivedCarArray::ConstructColourLiveryList /
// ConstructPatternLiveryList build an Array<VehicleListEntry::ELiveryType, 8> of the
// livery versions a car supports (X360 Append @0x8235C6A8 stores a 4-byte enum value).
// The enum is 4 bytes (the Append stores with stwx / a word).

// The five embedded keys are DWARF CgsAttribSys::AttribSysCollectionKey (VehicleListEntry.h:83-98,
// AttribSysCollectionKey mExhaustEntityKey ...). The 8-byte BaseCollisionGenerator stand-in that
// used to be declared here forked the real CgsCollisionGenerator.h type (C2011 in any TU that saw
// both); it took its name from the ICF-folded blr (0x8284CB38) FixUp calls per key.
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysCollectionKey.h"

namespace BrnResource
{

// DecFIGS VehicleListEntry.h:44; ARTIST HandleCarStatsUpdate @0x822A4700
// compares the word-valued action member against 0/1/2 and maps it to boost
// strategies 2/3/5 respectively.
enum ECarType : int
{
    E_CARTYPE_DANGER     = 0,
    E_CARTYPE_AGGRESSION = 1,
    E_CARTYPE_STUNTS     = 2,
    E_CARTYPE_COUNT      = 3,
    E_CARTYPE_INVALID    = E_CARTYPE_COUNT
};

// DWARF VehicleListEntry.h:61..:69: the four stat levels GetCarStats copies out (member order from the dump).
struct CarStatsCollection
{
    s32 miSpeedLevel;      // DWARF h:65
    s32 miStrengthLevel;   // DWARF h:66
    s32 miControlLevel;    // DWARF h:67
    s32 miBoostLevel;      // DWARF h:68
};

// DWARF VehicleListEntry.h:207: the 12-byte gameplay block at entry +0x90 (mfDamageLimit h:309, mxFlags h:310, muStats h:311,
// private there; the entry's own header-inline readers below are its friend). ARTIST has no out-of-line member of it or of
// VehicleListEntry: every reader loads the words in line. The flag bits are the ones the console's own text names:
// ResetPlayerDebugComponent prints "Is race vehicle" for bit 0 and "Is trailer" for bit 4, and the paint test
// (CarSelectLivery::CanCarBePainted 0x824B52E0, DWARF h:290 CanBePainted) reads bit 6 of the same word.
struct VehicleListEntryGamePlayData
{
    // DWARF h:226
    enum EPlayerStats
    {
        E_PLAYERSTATS_START      = 0,
        E_PLAYERSTATS_BOOST      = 0,
        E_PLAYERSTATS_SPEED      = 1,
        E_PLAYERSTATS_CONTROL    = 2,
        E_PLAYERSTATS_STRENGTH   = 3,
        E_PLAYERSTATS_MAX        = 4,
        E_PLAYERSTATS_FORCE_DWORD = 0xFFFFFFFFu,
    };

    f32  GetDamageLimit() const { return mfDamageLimit; }                      // DWARF h:272
    u8   GetStat(EPlayerStats leStat) const { return muStats[leStat]; }        // DWARF h:275
    bool IsRaceVehicle() const { return (mxFlags & KU_FLAG_RACE_VEHICLE) != 0; }   // DWARF h:278
    bool CanBePainted() const { return (mxFlags & KU_FLAG_CAN_BE_PAINTED) != 0; }  // DWARF h:290
    bool IsTrailer() const { return (mxFlags & KU_FLAG_TRAILER) != 0; }        // DWARF h:293

    // DWARF h:306, header-inline (no .cpp entry in the dumps). ARTIST has no out-of-line copy: ApplyCarStats 0x82381188
    // reads the four stat bytes in line (+0x99 speed, +0x9B strength, +0x9A control, +0x98 boost of the entry).
    void GetCarStats(CarStatsCollection* lpCarStats) const
    {
        // Statement order (boost, then control / speed / strength): the PS3 line table loads control (+0xA), speed (+9)
        // and strength (+0xB) from the inlined body at VehicleListEntry.h:615 / :618 / :621, three lines apart, so boost
        // (+8) is the statement before them; ApplyCarStats compiles to ARTIST's bytes with this order only.
        lpCarStats->miBoostLevel    = GetStat(E_PLAYERSTATS_BOOST);
        lpCarStats->miControlLevel  = GetStat(E_PLAYERSTATS_CONTROL);
        lpCarStats->miSpeedLevel    = GetStat(E_PLAYERSTATS_SPEED);
        lpCarStats->miStrengthLevel = GetStat(E_PLAYERSTATS_STRENGTH);
    }

private:
    friend struct VehicleListEntry;
    enum
    {
        KU_FLAG_RACE_VEHICLE   = 1u << 0,   // bit 0 (`extrwi r11,r11,1,31`)
        KU_FLAG_TRAILER        = 1u << 4,
        KU_FLAG_CAN_BE_PAINTED = 1u << 6,   // bit 6 (`extrwi r11,r11,1,25`)
    };

    f32 mfDamageLimit;   // +0x00 (DWARF h:309)
    u32 mxFlags;         // +0x04 (DWARF h:310)
    u8  muStats[4];      // +0x08 (DWARF h:311)
};

struct VehicleListEntry
{
    // Livery-kind tag for a derived car's livery list (the muLiveryType byte @+0xE9,
    // widened to a 4-byte word in the livery arrays -- Array<ELiveryType,8>::Append
    // @0x8235C6A8 uses stwx).
    // ⭐ [map arm 2026-08-27] VALUES CORRECTED against the three X360 readers (the old
    // colour=0/pattern=1 model was flagged wrong by BrnDerivedCars.h's own tail note):
    //     ConstructColourLiveryList  @0x82374F60: colour set == kind ∈ {1, 3, 4}
    //     ConstructPatternLiveryList @0x823751C0: pattern     == kind == 2
    //     ProgressionManager::AddCar @0x8237A970: kind == 4   == the "silver" cars
    // 0 is the no-livery base car (never matched by any builder). FLAG: the value-1 and
    // value-3 names are role-named only ("colour kinds" is all the asm attests -- which
    // is paint vs which is a colour variant is not recovered); 2 and 4 carry attested
    // roles; the enum has no attested COUNT sentinel, so none is fabricated.
    enum ELiveryType
    {
        E_LIVERY_TYPE_NONE       = 0,   // FLAG role-named: the base (non-livery) car
        E_LIVERY_TYPE_COLOUR     = 1,   // FLAG role-named: colour-set member
        E_LIVERY_TYPE_PATTERN    = 2,   // the pattern builders' kind
        E_LIVERY_TYPE_COLOUR_ALT = 3,   // FLAG role-named: colour-set member
        E_LIVERY_TYPE_SILVER     = 4,   // colour-set member; AddCar's ==4 "silver" arm
    };

    // [map arm 2026-08-27] the colour-set predicate both livery builders test (and whose
    // negation the pattern builder asserts by name: "!lpVehicleListEntry->IsLiveryColour()",
    // BrnDerivedCars.h:164). Written as the SET the compiler emitted ({1, 3, 4}), not a
    // range compare -- the GenericRegion::IsDriveThru precedent: the set and any range
    // coincide only while the enumerators happen to be contiguous.
    bool IsLiveryColour() const
    {
        const u8 lu8Kind = GetLiveryType();
        return lu8Kind == E_LIVERY_TYPE_COLOUR
            || lu8Kind == E_LIVERY_TYPE_COLOUR_ALT
            || lu8Kind == E_LIVERY_TYPE_SILVER;
    }

    // DWARF h:439, header-inline: ARTIST expands it in VehicleList::AddListResource (0x8267B2E8-0x8267B338).
    bool IsSelectable() const { return GetGamePlayData()->IsRaceVehicle() == true && !IsLiveryColour(); }

    // Destruct the embedded collision keys (VehicleListResourceType::FixUp @0x8267DD60).
    void FixUp(void* lpBase);     // DWARF h:363
    void FixDown(void* lpBase);   // DWARF h:366

    // ADDITIVE GROW (declare-only; body in the VehicleListEntry/VehicleList TU).
    // The auto-repair capability bit DriveThruManager::HandleDriveThru's body-shop pre-check reads.
    // X360 asm: `lwz r11,0x94(r3); extrwi r11,r11,1,25` == `(word @+0x94 >> 6) & 1` (LSB-numbered
    // bit 6) within the leading opaque record (maPad0). FLAG: the field/bit name is recovered from
    // the HandleDriveThru asm, not from the exports -- named conservatively.
    // Header-inline (ARTIST has no copy): `(*(entry + 0x94) >> 6) & 1`, DWARF GamePlayData::CanBePainted.
    bool CanAutoRepair() const { return mGamePlayData.CanBePainted(); }

    // ADDITIVE GROW (declare-only; bodies in the VehicleList/VehicleListEntry TU) for the
    // CarSelectManager IsThisCarInCurrentUnlockSequence / DEBUG_UnlockCarsForTesting paths. Read inside
    // the leading opaque header (maPad0/+0x90 gameplay-data region) -- NO layout change; precedent =
    // CanAutoRepair() above reading +0x94 bit6.
    //   GetId()        -> the leading car id the X360 reads at entry+0x00.
    //   IsTrophyCar()  -> X360 `(*(entry+0x94) & 1)` (bit0 of the same flags word CanAutoRepair reads
    //                     bit6 of); true == trophy/special car.
    //   GetUnlockRank()-> X360 byte at entry+0x90+0x09 (the embedded gameplay-data sub-object's
    //                     required-progression-rank field).
    // FLAG: the +0x94 bit0 / +0x99 byte offsets are recovered from the asm, not the exports.
    CgsID GetId() const { return mId; }   // DWARF h:362, header-inline (no ARTIST copy)
    bool  IsTrophyCar() const { return mGamePlayData.IsRaceVehicle(); }   // `*(entry + 0x94) & 1`, header-inline
    // In-class: ARTIST has no copy of this accessor and reads the byte in line
    // (OnlineCarSelectManager::EnterOnlineCarSelect 0x8239C924 `lbz r11,0x99(r3)`).
    u8    GetUnlockRank() const { return mGamePlayData.muStats[1]; }   // entry +0x99

    // ADDITIVE GROW (declare-only; body in the VehicleList/VehicleListEntry TU) for the
    // BrnGameState::DeveloperChallengeManager::CheckCarID parent-chain walk. X360 CheckCarID reads
    // the entry's parent-car id and chases it until it matches the target (or runs out). Per the
    // Vehicle-List wiki the parent id sits at entry+0x08 (CgsID mParentId, 0 == no parent).
    const VehicleListEntryGamePlayData* GetGamePlayData() const { return &mGamePlayData; }   // DWARF h:377, header-inline
    VehicleListEntryGamePlayData* GetGamePlayData() { return &mGamePlayData; }               // DWARF h:380
    CgsID GetParentId() const { return mParentId; }   // DWARF h:365, header-inline (no ARTIST copy)

    // ADDITIVE GROW (declare-only; body in the VehicleList/VehicleListEntry TU) for the
    // BrnGui::LeaderboardTableComponent::SetCell car-name path. The livery/"Finish Type" tag
    // the leaderboard uses to decide whether to display a livery variant under its own id or
    // its parent car's id. X360 SetCell reads it as `lbz r11,0xE9(entry)`; the +0xE9 offset is
    // the wiki-named muLiveryType byte (Vehicle List / Burnout Paradise). FLAG: offset recovered
    // from the asm; the field name is taken from the burnout.wiki VehicleListEntry table.
    u8 GetLiveryType() const { return mu8LiveryType; }   // DWARF h:401, header-inline (no ARTIST copy)

    // ADDITIVE GROW for the ChallengeManager keystone (wave C). The car's boost class / car type. X360
    // ChallengeManager::CheckCurrentCar (0x823336E8) reads it as `lbz r11,0xE8(entry)` and maps
    // 0/1/2 onto the challenge car-restriction gate (ChallengeListEntry::ECarRestrictionType
    // DANGER(1)/AGGRESSION(2)/STUNT(3)). The +0xE8 offset is the wiki-named muCarType byte
    // (Vehicle List / Burnout Paradise, this-era layout; enum BrnResource::ECarType
    // E_CARTYPE_DANGER=0 / E_CARTYPE_AGGRESSION=1 / E_CARTYPE_STUNTS=2). FLAG: offset recovered
    // from the asm; the field/enum names are taken from the burnout.wiki VehicleListEntry table
    // (same precedent as GetLiveryType above). Returned as the raw byte. ARTIST has no copy of it: the console
    // reads the byte in line (CheckCurrentCar 0x82333828), so it is header-inline.
    u8 GetCarType() const { return mu8CarType; }

    // The car's display name C-string, macVehicleName (char[64] at entry+0x30). DWARF h:368
    // names it GetVehicleName and ARTIST has no copy: every caller reads entry+0x30 in line
    // (CarSelectVehicle::SetupMenuComponents 0x824BED98 `addi r11,r3,0x30`).
    const char* GetVehicleName() const { return macVehicleName; }

    // ADDITIVE GROW (declare-only; body in the VehicleList/VehicleListEntry TU) for the
    // race-car streaming path. The car's default wheel-set NAME -- a char[32] at entry+0x10.
    // X360-attested: RaceCarEntityModule::HandleSelectionRequestStreamingAction @0x822E9918
    // and SpawnRaceCar @0x822FE5D8 both feed `entry + 0x10` straight into
    // WheelList::FindWheelIndexFromName (@0x822CD4D8, which stricmp's against wheel entry+0x08).
    // The burnout.wiki Vehicle-List table names it mDefaultWheelName, char[32] @0x10 --
    // independent agreement, same NAME-ONLY adoption as mExhaustName/mEngineName below.
    // DWARF h:371 header-inline (`char* GetDefaultWheelName() const`; the const return keeps every caller's `const char*`
    // without a cast). ARTIST has no out-of-line copy: the callers load `entry + 0x10` in line.
    const char* GetDefaultWheelName() const { return mDefaultWheelName; }

    // ADDITIVE GROW (reset-player-car wave 2026-08-01). The car's ATTRIBSYS COLLECTION KEY,
    // hashed. X360-attested: RaceCarEntityModule::SpawnRaceCar @0x822FE5D8 does
    //     addi r3, entry, 0xA0
    //     bl   CgsAttribSys::AttribSysCollectionKey::GetHashKey
    // -- so the eight bytes at +0xA0 ARE a CgsAttribSys::AttribSysCollectionKey (DWARF
    // {s64 miAssetGuid}); this header's local 8-byte BaseCollisionGenerator forward shape is
    // the SAME storage under the name VehicleListResourceType::FixUp's destruct chain gave it.
    // The console has NO accessor symbol (it inlines the address-of + call at each site); this
    // one exists so callers do not reinterpret_cast the member by hand.
    // FLAG: PC-only accessor, name provisional. Retire it when the +0xA0 member is retyped to
    // AttribSysCollectionKey (blocked today: that type's Destruct() is declaration-only, and
    // VehicleListResourceType::FixUp calls Destruct on this member).
    // WIDENED to 64 bits 2026-08-01 (physics wave 1) -- see CgsAttribSysCollectionKey.cpp.
    // DWARF VehicleListEntry.h:170 / :173: header-inline accessors returning the key BY VALUE (ARTIST
    // 0x824C4F64..0x824C4F70 in InstantResultsState::UpdateCarUnlock copies the key at +0xD0 into a
    // stack temporary and calls AttribSysCollectionKey::GetHashKey on it; 0x824C5BC4..0x824C5BD4 does
    // the same for +0xD8); ARTIST has no out-of-line copy of either.
    CgsAttribSys::AttribSysCollectionKey GetWonCarVoiceOverKey() const { return mWonCarVoiceOverKey; }
    CgsAttribSys::AttribSysCollectionKey GetRivalReleasedVoiceOverKey() const { return mRivalReleasedVoiceOverKey; }
    // DWARF h:389 / h:392, header-inline: the address of the key at +0xA0 (ARTIST's PlayerVehicleState::Attach 0x826CA2F0
    // tests it as `addic. r11,r11,0xA0`, the assert on `mpVehicleAsset->GetAttribCollectionKey()`, and has no out-of-line copy).
    const CgsAttribSys::AttribSysCollectionKey* GetAttribCollectionKey() const { return &mAttribCollectionKey; }
    CgsAttribSys::AttribSysCollectionKey* GetAttribCollectionKey() { return &mAttribCollectionKey; }
    u64 GetAttribCollectionKeyHash() const { return mAttribCollectionKey.GetHashKey(); }

    // ADDITIVE GROW (drivable wave 2026-08-01). The car's STRENGTH RATING byte at +0x9B.
    // X360-attested: RaceCarEntityModule::ResetActiveRaceCar @0x822F4880 does
    // `lbz r26, 0x9B(lpVehicleListEntry)` and forwards it to ActiveRaceCar::AddHandlingModel,
    // which passes it to VehicleInputInterface::CreateRaceCar as liCarStrengthStat. The
    // burnout.wiki Vehicle-List page independently names +0x9B "Strength Rating" -- it is the
    // last byte of the 12-byte mGamePlayData block at +0x90 (GamePlayData +0xB). NAME-ONLY
    // adoption per the wiki rule; the width (u8) is the one the asm loads.
    u8 GetStrengthStat() const { return mGamePlayData.GetStat(VehicleListEntryGamePlayData::E_PLAYERSTATS_STRENGTH); }

    // ADDITIVE GROW (car-select carousel wave 2026-08-02). The two GUI GAUGE ratings the
    // car-select stats bars display. X360-attested: BrnGui::CarSelectVehicle::
    // SetupStatsComponent @0x824C1200 pushes, in this exact order,
    //     mSpeedStatsBar.SetCar(*(entry + 0xEC), colour)
    //     mBoostStatsBar.SetCar(*(entry + 0xED), colour)
    //     mStrengthStatsBar.SetCar(*(entry + 0x9B), colour)
    // (`lbz r4, 0xEC(r3)` / `lbz r4, 0xED(r11)`, with +0x9B already named GetStrengthStat
    // above). The burnout.wiki Vehicle List page independently names +0xEC
    // muTopSpeedNormalGUIStat ("Speed Rating") and +0xED muTopSpeedBoostGUIStat ("Boost
    // Rating") -- two independent sources agreeing on both the offsets and the roles.
    // NAME-ONLY adoption per the wiki rule; the width (u8) is the one the asm loads. Both
    // bytes live in the recovered maPad224 span, exactly like GetCarType (+0xE8) and
    // GetLiveryType (+0xE9) above.
    // DWARF h:422 / h:429, header-inline: the universe holds no out-of-line VehicleListEntry member and ARTIST
    // reads the bytes in line (SetupStatsComponent 0x824C1200). The earlier provisional names GetSpeedStat /
    // GetBoostStat are DWARF's GetTopSpeedNormalGUIStat / GetTopSpeedBoostGUIStat.
    u8 GetTopSpeedNormalGUIStat() const { return muTopSpeedNormalGUIStat; }
    u8 GetTopSpeedBoostGUIStat() const { return muTopSpeedBoostGUIStat; }

    // ADDITIVE GROW (CarSelectLivery wave 2026-08-02). The car's FACTORY paint pair -- the
    // colour index at +0xEE and the paint-finish (BrnWorld::EPalettesTypes) index at +0xEF.
    // X360-attested twice in BrnGui::CarSelectLivery:
    //   UpdateComponents @0x824C7CB0 gates the "$GENERAL_OPTION_RESTORE" help item on
    //     `paintFinishToggle.miHighlightedIndex == LOBYTE(entry[59])` and
    //     `colourPicker.miHighlightedIndex == BYTE2(entry[59])` -- entry[59] is the BIG-ENDIAN
    //     word at +0xEC, so LOBYTE is +0xEF and BYTE2 is +0xEE;
    //   HandleControllerInput @0x824D6D10 case 0x34 (the RESTORE press) reads the same two
    //     bytes as `*(entry + 239)` and `*(entry + 238)` and re-seats both toggles onto them.
    // Two independent sites, the same two offsets, and the restore semantics name the roles.
    // FLAG: offsets recovered from the asm; the burnout.wiki Vehicle List table does not name
    // this pair, so the names are role-derived. Both live in the recovered maPad224 span,
    // exactly like GetCarType (+0xE8) / GetLiveryType (+0xE9) / GetSpeedStat (+0xEC).
    // DWARF h:442 / h:445: GetColourIndex() is muColourIndex (+0xEE, the colour-picker index) and
    // GetColourPaletteIndex() is muPaletteIndex (+0xEF, the paint finish / palette), header-inline as no
    // out-of-line copy exists (CarSelectLivery::HandleControllerInput 0x824D737C / 0x824D73A0 load both bytes in
    // line). They replace the role-named GetDefaultPaintColour / GetDefaultPaintFinish.
    u8 GetColourIndex() const { return muColourIndex; }
    u8 GetColourPaletteIndex() const { return muPaletteIndex; }

    // BrnResource::VehicleListEntryAudioData (DWARF h:154..164).  The player
    // vehicle path consumes the component ids/keys directly; the AI manager
    // uses the three exhaust choices when assigning the six shared AI voices.
    CgsID GetExhaustName() const { return mExhaustName; }
    CgsID GetEngineName() const { return mEngineName; }
    // DWARF h:147 / h:150, header-inline, the key BY VALUE: ARTIST copies the 8 bytes at +0xB0 / +0xB8 into a stack
    // temporary and calls AttribSysCollectionKey::GetHashKey on its address (PlayerVehicleState::Attach 0x826CA3F4..0x826CA420);
    // there is no out-of-line copy.
    CgsAttribSys::AttribSysCollectionKey GetExhaustKey() const { return mExhaustEntityKey; }
    CgsAttribSys::AttribSysCollectionKey GetEngineKey() const { return mEngineEntityKey; }
    u8 GetAIExhaustIndex() const { return muiAIExhaustIndex; }
    u8 GetAIExhaustIndex2ndPick() const { return muiAIExhaustIndex2ndPick; }
    u8 GetAIExhaustIndex3rdPick() const { return muiAIExhaustIndex3rdPick; }
    u32 GetAIMusicLoop() const { return muiMusicLoopContentSpec; }

    // ---- on-disk layout (recovered from FixUp's key destructs); sizeof == 0xF0 (240) ----
    // DWARF h:460..464 (the gameplay-data head stays opaque: flags +0x94, unlock rank +0x99).
    CgsID mId;                                                            // +0x00
    CgsID mParentId;                                                      // +0x08
    char  mDefaultWheelName[32];                                          // +0x10
    char  macVehicleName[64];                                             // +0x30
    char  macManufacturerName[32];                                        // +0x70
    VehicleListEntryGamePlayData mGamePlayData;                           // +0x90 (DWARF h:465), 12 bytes
    u8 maPad9C[0xA0 - 0x9C];                                              // +0x9C (padding)
    CgsAttribSys::AttribSysCollectionKey mAttribCollectionKey;                           // +0xA0
    // +0xA8 / +0xC0: the first and fourth members of the 0x40-byte mAudioData block
    // (BrnResource::VehicleListEntryAudioData). Both are CgsIDs that decode to an engine
    // asset name -- e.g. the Hunter Cavalry's "DRAG2_EX" and "DRAG2_ENG". Named from two
    // independent sources that agree: GameDataModule::ProcessLoadVehicleRequest @0x8266EB98
    // does `ld r3, 0xA8(entry)` and ProcessGetVehicleRequest @0x8266FDA0 does
    // `ld r3, 0xC0(entry)` (both feeding "Engines\%08x.bundle"), and the burnout.wiki
    // Vehicle List page anchors mAudioData at +0xA8 with mExhaustName@+0x00 /
    // mEngineName@+0x18. NAME-ONLY adoption: the surrounding widths stay as recovered.
    CgsID mExhaustName;                                                   // +0xA8
    CgsAttribSys::AttribSysCollectionKey mExhaustEntityKey;           // +0xB0
    CgsAttribSys::AttribSysCollectionKey mEngineEntityKey;            // +0xB8
    CgsID mEngineName;                                                    // +0xC0
    CgsSound::Playback::Name mRivalUnlockName;                            // +0xC8
    u8 maPadCC[4];
    CgsAttribSys::AttribSysCollectionKey mWonCarVoiceOverKey;         // +0xD0
    CgsAttribSys::AttribSysCollectionKey mRivalReleasedVoiceOverKey;  // +0xD8
    u32 muiMusicLoopContentSpec;                                          // +0xE0
    u8  muiAIExhaustIndex;                                                // +0xE4
    u8  muiAIExhaustIndex2ndPick;                                         // +0xE5
    u8  muiAIExhaustIndex3rdPick;                                         // +0xE6
    u8  mu8AudioPad;                                                       // +0xE7
    u8  mu8CarType;                                                        // +0xE8
    u8  mu8LiveryType;                                                     // +0xE9
    u8  mau8TailPad[2];                                                    // +0xEA
    u8  muTopSpeedNormalGUIStat;                                           // +0xEC (DWARF h:473)
    u8  muTopSpeedBoostGUIStat;                                            // +0xED (DWARF h:474)
    u8  muColourIndex;                                                     // +0xEE (DWARF h:476)
    u8  muPaletteIndex;                                                    // +0xEF (DWARF h:477)
};

} // namespace BrnResource

#endif // SHAREDCLASSES_DATALISTS_VEHICLELISTENTRY_H
