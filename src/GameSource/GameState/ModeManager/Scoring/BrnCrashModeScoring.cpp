// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoring.cpp
// ============================================================================
// Reconstructed BODIES (store-for-store from the X360 dossiers) for the crash-mode
// scorer BrnGameState::CrashModeScoring (home header BrnCrashModeScoringRecentCrash.h).
// This is a PARTIAL TU for the type -- the remaining lifecycle / DealWith* / Update
// methods + the full member layout land later when the rest of the type is recovered;
// grow the home in place, do NOT fork.
//
// Methods bodied here (X360 ARTIST.XEX addresses):
//   GetRecentCrash                0x8232BEF8
//   DealWithRemovedTraffic        0x8232BF90   [FX-GS2 2026-09-23, G10-D9]
//   ClearData                     0x82320D10
//   DealWithComboItem             0x82312918
//   DealWithCrashbreakerRequest   0x82320EB8
//   DealWithHitOverheadSign       0x82312928
//   DealWithHitProp               0x82320DC8
//   DealWithHitTrafficCar         0x82338558
//   DealWithPickup                0x82312970
//   DealWithScoreForVehicleClass  0x82338778
//   DealWithVehicleLeaping        0x82312980
//   GetVehicleScoreData           0x82312AB0
//   HasCrashModeEnded             0x823129A0
//   IsActiveCrash                 0x82312A30
//   Update                        0x82320808
//
// ACCESSOR CLOSURE (2026-08-26). The six live-score getters below join them. NONE has its
// own out-of-line X360 symbol -- the free build inlined every one of them -- so all six are
// recovered from the SAME call site, ScoringSystem::WriteDataToOutput (X360 0x8232AE98),
// whose DecFIGS dwarfdump (BrnScoringSystem.cpp:799) states the source reads the embedded
// crash scorer through exactly these getters. In that body the scorer is embedded at
// ScoringSystem+0x20, so each `*(a1 + N)` resolves to member offset N - 0x20, and every one
// of the six lands on a member this home already carves at that proven offset:
//   *(a1+788)+*(a1+784)+*(a1+780)+*(a1+776) -> +0x2F4/+0x2F0/+0x2EC/+0x2E8 maiNumCarsCrashed[3..0]
//   *(a1+772)                               -> +0x2E4 miScoreMultiplier
//   *(a1+768)                               -> +0x2E0 miCurrentComboCount
//   *(a1+808)                               -> +0x308 mfDistanceTravelled
// GetNumCarsLeapt / GetBestAirTime have no site in that body; they are read by the crash-score
// debug overlay (BrnCrashScoreDebugComponent.cpp, already committed and already calling them
// by name) and map to the two remaining declared members at the offsets the home records --
// +0x2F8 miNumCarsLeaped and +0x31C mfLongestJumpAirTime, which the home's own declaration
// comments already pin ("BrnCrashModeScoring.h:180" / ":183 (reads mfLongestJumpAirTime,
// +0x31C)"). Those two are therefore DERIVED (declaration-to-member, single candidate each),
// not asm-transcribed; the other four are asm-transcribed.
//
// OFFSET -> NAMED-MEMBER MAP (the X360 store offsets across these methods pin every named
// member; the committed home's declared member ORDER is authoritative for naming):
//   this+0x40 mfTimeSincePlayerCarMoved   this+0x44 mfTimeSinceLastEvent
//   this+0x48 mfTimeSinceModeStart        this+0x4C mfDistanceUntilStorePosition
//   this+0x50 mfPlayerBoostPercentage     this+0x54 mbPlayerIsCrashing  this+0x55 mbInfiniteCrashMode
//   this+0x58 mRecentlyHitPropSet (RingBuffer<u16>: mpData@+0,miMaxLength@+4,miReadPos@+8,
//             miWritePos@+0xC,miLength@+0x10 => the +0x16..+0x1A words the asm walks)
//   this+0x7C maRecentCrashes (count word @+0x27C)
//   this+0x2D8 miNumWheelsLastFrame  this+0x2DC miBaseScore  this+0x2E0 miCurrentComboCount
//   this+0x2E4 miScoreMultiplier  this+0x2E8 maiNumCarsCrashed[0..3]  this+0x2F8 miNumCarsLeaped
//   this+0x2FC miNumPropsDestroyed  this+0x300 mbAboutToResetCombo  this+0x304 mfResetComboGracePeriod
//   this+0x308 mfDistanceTravelled  this+0x30C mfTimeSinceLastHitOverheadSign
//   this+0x310 mfTimeContactingWall  this+0x314 mfTotalAirTime  this+0x318 mfCurrentJumpAirTime
//   this+0x31C mfLongestJumpAirTime  this+0x320 mfHighestJump  this+0x324 miStuntsPerformed
//   this+0x328 miCarDestructionBonus
//
// Each body is a clean (de-optimized) translation of its X360 pseudocode/asm. Members
// are accessed BY NAME against the committed layout in the home; semantic parity, NOT
// byte-matching.
//
// NOTE on the OTHER ledger function in this TU (X360 0x8231ADB0): that address is the
// non-const Array<CrashModeScoring::RecentCrash,64>::operator[](u32) -- the bounds-
// checked indexed accessor of the recent-hit-cars set (the truncated ledger name
// "BrnGameState::Cras"). It is NOT a CrashModeScoring method; its body is the generic
// inline Array<T,N>::operator[] in CgsArray.h and it is already emitted via the explicit
// instantiation in Array_RecentCrash_64.cpp (the same instantiation the catch-all noted
// at 0x8231AEB8). GetRecentCrash below drives it directly. No separate body is needed
// here.
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnCrashModeScoring.cpp"
#include <cstring>                                    // std::memset (ClearData zeroes the Vector3 members)
#include <cmath>                                      // std::fabs (Update's IsVectorSet epsilon test)
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"       // BrnGui::GuiRemovedTrafficEvent (DealWithRemovedTraffic)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (the X360 assert sites in these bodies)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // native unknown-vehicle message
#include "GameShared/GameClasses/Core/CgsID.h"        // CgsIDUnCompress (GetVehicleScoreData diagnostic)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
// [showtime score wave 2026-08-29] Update's real body needs the two console types its own
// signature already names by pointer. These are .cpp includes, NOT header includes -- the
// keystone's by-value embed is unaffected, which is what the previous FLAG was protecting.
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface + BoostOutputInfo + RaceCarState
#include "GameSource/Math/BrnMathUtils.h"             // BrnMath::Magnitude2D @0x822B1DD8 (the XZ length)
// [showtime score wave 2026-08-29] DealWithShowtimeStunt dereferences its WorldStuntAction to
// reach mId. A .cpp include, NOT a header include -- the keystone's by-value embed is unaffected.
#include "GameSource/GameState/BrnGameActions.h"       // GameStateModuleIO::WorldStuntAction
#include "GameSource/GameState/BrnGameEvents.h"        // TriggerCrashBreakerEvent / VehicleLeaptEvent (the two payloads read)
#include "rw/math/vpu/vector3_operation.h"            // rw::math::vpu::Magnitude / Dot / operator-
#include "rw/math/fpu/scalar_operation.h"            // rw::math::fpu::IsZero (HasCrashModeEnded boost test)
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"  // rw::math::vpu::IsZero(VecFloat, VecFloat) (DealWithCrashbreakerRequest)

namespace BrnGameState
{
    // The file-scope floats of DWARF BrnCrashModeScoring.cpp:25..:50 (internal linkage: the dump prints no `extern`).
    // Values read from ARTIST's .rdata run 0x82020F80..0x82020FA0 in this declaration order; the lookup table
    // below follows at 0x82020FA8.
    static const f32 KF_MIN_LINEAR_SPEED                        = 4.0f;    // 0x82020F80
    static const f32 KF_MIN_ANGULAR_SPEED                       = 6.0f;    // 0x82020F84
    static const f32 KF_DISTANCE_BETWEEN_POSITION_STORES        = 20.0f;   // 0x82020F88
    static const f32 KF_MIN_TIME_BETWEEN_HITTING_OVERHEAD_SIGNS = 1.0f;    // 0x82020F8C
    static const f32 KF_PLAYER_INACTIVE_TIME_FOR_MODE_END       = 3.0f;    // 0x82020F90
    static const f32 KF_TIME_SINCE_LAST_EVENT_FOR_MODE_END      = 3.0f;    // 0x82020F94
    static const f32 KF_CRASH_BECOMES_INACTIVE_TIME             = 5.0f;    // 0x82020F98
    static const f32 KF_RESET_COMBO_COUNTER_LATITUDE_TIME       = 0.3f;    // 0x82020F9C
    static const f32 KF_RESET_COMBO_GRACE_PERIOD                = 0.5f;    // 0x82020FA0

    // VehicleScoreLookup row (DWARF BrnCrashModeScoring.cpp:79-84): midType@+0 (CgsID, 8B),
    // meCategory@+8, miScore@+0xC (s16), miMultiplier@+0xE (s16). 16-byte stride.
    struct VehicleScoreLookup
    {
        CgsID                            midType;
        BrnTraffic::VehicleScoreCategory meCategory;
        s16                              miScore;
        s16                              miMultiplier;
    };

    // [boost-msg wave 2026-08-26] The FLAG above is RETIRED: the real table was read
    // straight out of X360 rodata (@unk_82020FA8, 24 rows x 16 bytes: CgsID midType,
    // s32 category, s16 score, s16 multiplier -- big-endian bytes, host-swapped here).
    // The previous placeholder rows carried HALF of each key's bits and guessed the
    // category column (the taxi/limo rows were E_VEHICLESCORE_CAR); both are gone.
    // The bus/bigrig classes stay on the VehicleClass fallback below -- they have no
    // rows in the shipped table.
    static const VehicleScoreLookup K_VEHICLE_SCORE_LOOKUP_TABLE[24] =
    {
        { 0xBC45991F98700000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1150, 0 },
        { 0xBF2E4A6770360000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1000, 0 },
        { 0xBF2EAB1CD2D60000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1200, 0 },
        { 0xBCDC5901FE33C000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1300, 0 },
        { 0xBF2E99150A360000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1400, 0 },
        { 0xBF2EACC070B60000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1250, 0 },
        { 0xBF2EAC91B07AD000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1450, 0 },
        { 0xBF2EAC91B053C000ULL, BrnTraffic::E_VEHICLESCORE_CAR,           1500, 0 },
        { 0xBF2EB9DF2F940000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           1800, 0 },
        { 0xBF2EB9DF85070000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           2200, 0 },
        { 0xBF2EB9DE90E30000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           2600, 0 },
        { 0xBF2E64BEC6280000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           2650, 0 },
        { 0xBF2EAC9756400000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           2700, 0 },
        { 0xBF2EB9DE3B700000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           2450, 0 },
        { 0xBF2EAC9A4B160000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           3350, 0 },
        { 0xBF2EA6A470308000ULL, BrnTraffic::E_VEHICLESCORE_VAN,           1850, 0 },
        { 0xBF2EAB5E9B59E000ULL, BrnTraffic::E_VEHICLESCORE_TRUCK,         3400, 0 },
        { 0xBF2EAB5E9B80F000ULL, BrnTraffic::E_VEHICLESCORE_TRUCK,         3150, 0 },
        { 0xBF2EAB5E9B0BC000ULL, BrnTraffic::E_VEHICLESCORE_TRUCK,         3000, 0 },
        { 0xBF2EAB5E9B32D000ULL, BrnTraffic::E_VEHICLESCORE_TRUCK,         3200, 0 },
        { 0xBF2E5301736BC000ULL, BrnTraffic::E_VEHICLESCORE_TAXI,          1250, 0 },
        { 0xBF2E8189D1760000ULL, BrnTraffic::E_VEHICLESCORE_LIMO,          5000, 0 },
        { 0xBF2E42A8A7700000ULL, BrnTraffic::E_VEHICLESCORE_TARGETVEHICLE, 6000, 1 },
        { 0xBF2E42A99B940000ULL, BrnTraffic::E_VEHICLESCORE_TARGETVEHICLE, 6500, 1 },
    };

    // ------------------------------------------------------------------------
    // GetRecentCrash  (X360 0x8232BEF8)
    // Linear search of the live recent-hit-cars set (maRecentCrashes, reached in the X360
    // at this+0x7C; its count word at +0x200 within the Array). Walk indices 0..count-1,
    // comparing each element's muTrafficCarIndex (u16 @ element+0) against the requested
    // index. DWARF BrnCrashModeScoring.h:226 declares a const method and result.
    // ARTIST 0x8232BF20 checks the array length once, and 0x8232BF84 repeats
    // the const GetItem call to return the matched element.
    // ------------------------------------------------------------------------
    const CrashModeScoring::RecentCrash* CrashModeScoring::GetRecentCrash(u16 luTrafficCarIndex) const
    {
        s32 liCrashSetIndex;
        const s32 liSetLength = maRecentCrashes.GetLength();
        for (liCrashSetIndex = 0; liCrashSetIndex < liSetLength; ++liCrashSetIndex)
        {
            if (maRecentCrashes[liCrashSetIndex].muTrafficCarIndex == luTrafficCarIndex)
            {
                return &maRecentCrashes[liCrashSetIndex];
            }
        }
        return 0;
    }

    // ------------------------------------------------------------------------
    // DealWithRemovedTraffic  @ 0x8232BF90 (DWARF BrnCrashModeScoring.h:157)
    // [FX-GS2 2026-09-23, crash-parity G10-D9] Sole caller BrnGameModule::
    // BridgeWorldTrafficAndPropDataToGui @0x823E5560, in its GUI-event 209 arm after it forwards the
    // record to the GUI. For every traffic car the world removed this frame, drop that car's entry
    // from the recent-crash set -- otherwise a new car that reuses the slot index is rejected by
    // DealWithHitTrafficCar (GetRecentCrash != NULL) until the entry ages out of the 64-slot FIFO.
    //     0x8232BFA4  lwz 0x34(event) -- the removed-id count, read ONCE (CgsArray.h:336 assert on -1)
    //     0x8232BFF4  GetItem(i) (0x823185E8) ; lhz -- the removed traffic index, as a u16
    //     0x8232BFF8  lwz 0x200(this+0x7C) -- the recent-crash count, RE-READ for every removed id
    //                 (the same -1 assert)
    //     0x8232C03C  operator[](j) (0x8231ADB0) ; lhz +0 ; cmplw -- RecentCrash::muTrafficCarIndex
    //     0x8232C064  RecentCrash<64>::Erase(j) (0x82319308, order-preserving), then straight on to
    //                 the next removed id: only the FIRST match is erased
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithRemovedTraffic(const BrnGui::GuiRemovedTrafficEvent* lpRemovedTrafficEvent)
    {
        const s32 liEndIndex = static_cast<s32>(lpRemovedTrafficEvent->mRemovedTrafficArray.GetLength());
        for (s32 liIndex = 0; liIndex < liEndIndex; ++liIndex)
        {
            const u16 luTrafficIndex =
                lpRemovedTrafficEvent->mRemovedTrafficArray.GetItem(static_cast<u32>(liIndex));

            const s32 liRecentCount = static_cast<s32>(maRecentCrashes.GetLength());
            for (s32 liRecent = 0; liRecent < liRecentCount; ++liRecent)
            {
                if (maRecentCrashes[static_cast<u32>(liRecent)].muTrafficCarIndex == luTrafficIndex)
                {
                    maRecentCrashes.Erase(static_cast<u32>(liRecent));
                    break;
                }
            }
        }
    }

    // ========================================================================
    // File-scope scoring constants (DWARF BrnCrashModeScoring.cpp:28-50). The values
    // attested by the dossier are reproduced; the few the dwarfdump left blank are not
    // referenced by any of the bodies below (the X360 inlines the literals it uses).
    // ========================================================================
    static const s32 KI_SCORE_BONUS_FOR_COMBO_CRASH   = 1000;    // BrnCrashModeScoring.h:47 (per extra chain link)
    static const s32 KI_SCORE_BONUS_PER_PROP_HIT      = 100;     // BrnCrashModeScoring.cpp:34
    static const s32 KI_SCORE_BONUS_PER_BILLBOARD_HIT = 10000;   // BrnCrashModeScoring.cpp:35 (prop flag bit 1)

    // ------------------------------------------------------------------------
    // Construct  (DWARF BrnCrashModeScoring.h:70) -- NO STANDALONE X360 EXPORT.
    // RECOVERED FROM ITS ONE INLINED CALL SITE, exactly the way ScoringSystem::StartModeTimer
    // was (BrnScoringSystem_Timer.cpp): the X360 compiler folded this whole body into
    // ScoringSystem::Construct @0x82337FE0, which is the ONLY caller.
    //
    // ⛔ THIS FUNCTION'S ABSENCE WAS A LIVE CRASH, not a cosmetic gap (measured 2026-08-29).
    // Without it mRecentlyHitPropSet.mpData stays NULL and miMaxLength stays 0, so the FIRST
    // prop the player touches in ANY game mode takes DealWithHitProp's
    //     mRecentlyHitPropSet.Push(&luEntry)  ->  mpData[miWritePos] = *lpEntry
    // straight through a null pointer. Run scratch/flow_run/evtfin_meas1, 55.7 s into an
    // offline Stunt Run:
    //     [EXCEPTION] EXCEPTION_ACCESS_VIOLATION ... access violation WRITING 0x0
    //       BrnGameState::CrashModeScoring::DealWithHitProp + 0x7F   [rva 0x2BA4AF]
    //       BrnGameState::GameStateModule::ProcessContacts + 0x6E8
    //     rdx = r14 = 0xBC2 -- the prop index (3010) sitting in a register, about to be stored.
    // The reconstruction of ScoringSystem::Construct had kept the `bl ClearData` at 0x82338094
    // and dropped the fifteen inlined stores immediately above it. ClearData does NOT attach the
    // ring: RingBuffer::Clear() only resets the three position words (CgsRingBuffer.h:111).
    //
    // EVIDENCE -- the inlined span, 0x82338040..0x82338090, transcribed store for store
    // (r3 == &mCrashModeScoring == ss+0x20, r30 == 0, r9 == 8):
    //     0x82338040  addi r3, r31, 0x20      ; this
    //     0x82338048  addi r11, r3, 0x58      ; &mRecentlyHitPropSet
    //     0x8233804C  addi r10, r3, 0x280     ; &mRecentStuntSet
    //     0x82338054  addi r8,  r11, 0x14     ; &mRecentlyHitPropSet.maData   (ring header is 0x14)
    //     0x8233805C  addi r7,  r10, 0x18     ; &mRecentStuntSet.maData       (CgsID is 8-aligned)
    //     0x82338058  stw  r3,  0x0C(r3)      ; the debug component's owner back-pointer
    //     0x82338060  stb  r30, 0x10(r3)      ; ...and its enabled byte
    //     0x82338064  stw  r30, 0x27C(r3)     ; maRecentCrashes count word == Array::Clear()
    //     0x82338068  stw  r30, 0x08(r11)     ; propSet.miReadPos   = 0   \
    //     0x8233806C  stw  r9,  0x04(r11)     ; propSet.miMaxLength = 8    | == FixedRingBuffer
    //     0x82338070  stw  r30, 0x0C(r11)     ; propSet.miWritePos  = 0    |    ::Construct()
    //     0x82338074  stw  r30, 0x10(r11)     ; propSet.miLength    = 0    |
    //     0x82338078  stw  r8,  0x00(r11)     ; propSet.mpData      = maData  <-- THE ATTACH
    //     0x8233807C..0x8233808C               ; the identical five stores for mRecentStuntSet
    //     0x82338090  stb  r30, 0x55(r3)      ; mbInfiniteCrashMode = false
    //     0x82338094  bl   CrashModeScoring::ClearData
    // The five-store group IS CgsContainers::FixedRingBuffer<T,8>::Construct() de-inlined
    // (CgsRingBuffer.h:145 -> RingBuffer::Construct(maData, Length)), field for field and in the
    // same order, which is the cross-check that the offsets are read correctly.
    //
    // The previous opaque representations have now been replaced with named subobjects: the debug
    // component's two stores, both FixedRingBuffer attachments, the recent-crash count clear, and
    // the infinite-crash flag are represented by the following member accesses.
    // ------------------------------------------------------------------------
    void CrashModeScoring::Construct()
    {
        mCrashScoreDebugComponent.Construct(this); // 0x82338058/0x82338060: owner and display flag
        maRecentCrashes.Clear();           // 0x82338064  stw r30, 0x27C(r3)
        mRecentlyHitPropSet.Construct();   // 0x82338068..0x82338078 (the five-store group)
        mRecentStuntSet.Construct();       // 0x8233807C..0x8233808C (the identical five stores)
        mbInfiniteCrashMode = false;       // 0x82338090  stb r30, 0x55(r3)
    }

    // ------------------------------------------------------------------------
    // DealWithShowtimeStunt  (X360 0x82320F38)
    // De-dupe a stunt element into the recent-stunt window: linear-scan the live window for a
    // CgsID equal to the action's, and Push only if it is absent. No score is awarded here --
    // the whole function is the FIND-OR-INSERT half of the "don't pay twice for the same
    // billboard" rule; the paying half is elsewhere.
    //
    // ⚠️⚠️ HEX-RAYS READS THE COMPARISON AS 32-BIT. Its pseudocode is
    //     if ( *(8 * (v7 % v6) + v8 + 4) == *(a2 + 4) ) break;
    // -- a WORD compare at element+4. The asm is three 64-bit instructions:
    //     0x82320FA8  ld    r8, 0(r29)       ; the whole 8-byte CgsID out of the action
    //     0x82320FBC  ldx   r11, r11, r9     ; the whole 8-byte element
    //     0x82320FC0  cmpld cr6, r11, r8     ; a 64-bit compare
    // On big-endian PPC a u64's low word sits at +4, which is how the decompiler arrived at
    // "+4"; taking that literally on a little-endian host would compare the WRONG HALF of every
    // id. CgsID is `typedef u64`, so `==` is the faithful transcription.
    //
    // The walk itself is RingBuffer<CgsID>::operator[] de-inlined -- `miReadPos + index`,
    // `% miMaxLength`, `slwi 3` -- including its own range assert (the console's is
    // "Attempt to access element outside range", CgsRingBuffer.h:258, which is the same assert
    // this tree's operator[] already carries), so the indexed read is written through the
    // container rather than re-implemented here. The loop bound is re-read from miLength on
    // every iteration exactly as the console re-loads +0x290 at 0x82320FC8.
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithShowtimeStunt(
            const GameStateModuleIO::WorldStuntAction* lpStuntAction)
    {
        for (s32 liIndex = 0; liIndex < mRecentStuntSet.GetLength(); ++liIndex)
        {
            if (mRecentStuntSet[static_cast<u32>(liIndex)] == lpStuntAction->mId)
            {
                return;   // 0x82320FC4 `beq` -> the epilogue: already recorded, nothing to do
            }
        }

        // 0x82320FD8: `mr r4, r29 / addi r3, r28, 0x280 / bl RingBuffer<__int64>::Push` -- the
        // console hands Push the ACTION pointer, which is &action->mId because mId is at +0x00.
        mRecentStuntSet.Push(&lpStuntAction->mId);
    }

    // ------------------------------------------------------------------------
    // ClearData  (X360 0x82320D10)
    // Reset all live-scoring state to its start-of-mode defaults. The X360 stores into
    // every scalar/timer/counter member by offset; reproduced BY NAME here. The two
    // `stvx128 v0` to this+0x20 / this+0x30 zero the two Vector3 player-position members
    // (kept opaque in the home -- zeroed via memset to preserve the store-for-store reset).
    // ------------------------------------------------------------------------
    void CrashModeScoring::ClearData()
    {
        // Vector3 mPlayerPosLastFrame (+0x20) and mPlayerPosLastStored (+0x30): the X360
        // splat-zeros both 16-byte lanes.
        // ⭐ THE ZERO IS LOAD-BEARING, not just tidy. Update's distance block runs only when
        // mPlayerPosLastFrame is non-zero (`vcmpgtfp.` against FLT_EPSILON, @0x82320AE0), so a
        // zeroed anchor is what makes the FIRST frame of a crash contribute no distance -- the
        // car has no previous position to have travelled from. Same test seeds
        // mPlayerPosLastStored from mPlayerPosLastFrame the frame after.
        // Statement order = the PS3 line table (BrnCrashModeScoring.cpp:376..415, ps3_lineinfo ClearData): the two
        // Vector3::SetZero calls (DWARF's call list), the scalar members :378..:401, then RingBuffer<CgsID>::Clear :403,
        // RingBuffer<u16>::Clear :404, mbPlayerIsCrashing :407, mfPlayerBoostPercentage :408, Array::Clear and the
        // liIndex loop of DWARF's lexical block (:410) that zeroes the four per-class counters.
        mPlayerPosLastFrame.SetZero();                 // +0x20
        mPlayerPosLastStored.SetZero();                // +0x30

        miBaseScore                    = 0;      // +0x2DC  :378
        miScoreMultiplier              = 1;      // +0x2E4  :379
        miCurrentComboCount            = 0;      // +0x2E0  :380
        miNumCarsLeaped                = 0;      // +0x2F8  :381
        mfDistanceTravelled            = 0.0f;   // +0x308  :382
        miNumPropsDestroyed            = 0;      // +0x2FC  :383
        mfTotalAirTime                 = 0.0f;   // +0x314  :384
        mfCurrentJumpAirTime           = 0.0f;   // +0x318  :385
        mfLongestJumpAirTime           = 0.0f;   // +0x31C  :386
        mfHighestJump                  = 0.0f;   // +0x320  :387
        miStuntsPerformed              = 0;      // +0x324  :388
        miCarDestructionBonus          = 0;      // +0x328  :389
        miNumWheelsLastFrame           = 4;      // +0x2D8  :390
        mbAboutToResetCombo            = false;  // +0x300  :391
        // (+0x304 mfResetComboGracePeriod: NO store. 0x82320D10..0x82320DC4 never writes +0x304 --
        //  the invented `= 0.0f` that sat here was removed 2026-09-23, crash-parity G10-D10. Update
        //  re-arms it to 0.5 (flt_82001DA0 @0x82320A5C) in the same breath as the only
        //  mbAboutToResetCombo = true store, so nothing reads the value ClearData would have left.)
        mfTimeContactingWall           = 0.0f;   // +0x310  :396
        mfTimeSinceModeStart           = 0.0f;   // +0x48   :397
        mfTimeSinceLastEvent           = 0.0f;   // +0x44   :398
        mfTimeSincePlayerCarMoved      = 0.0f;   // +0x40   :399
        mfDistanceUntilStorePosition   = 0.0f;   // +0x4C   :400
        mfTimeSinceLastHitOverheadSign = 1.0f;   // +0x30C  :401 (0x82001C98)

        // The sets are reset to empty: 0x82320D90..0x82320D98 stw 0 -> +0x288/+0x28C/+0x290 (mRecentStuntSet +0x280),
        // 0x82320D9C..0x82320DA4 -> +0x60/+0x64/+0x68 (mRecentlyHitPropSet +0x58), 0x82320DAC -> +0x27C (maRecentCrashes
        // count word). DWARF's ClearData lists RingBuffer<CgsID>::Clear, RingBuffer<uint16_t>::Clear and Array::Clear.
        mRecentStuntSet.Clear();                       // :403
        mRecentlyHitPropSet.Clear();                   // :404
        mbPlayerIsCrashing             = true;         // +0x54   :407
        mfPlayerBoostPercentage        = 1.0f;         // +0x50   :408
        maRecentCrashes.Clear();                       // +0x27C

        for (s32 liIndex = 0; liIndex < 4; ++liIndex)  // DWARF liIndex :410; ARTIST 0x82320DB4..0x82320DC0 (four stw 0)
        {
            maiNumCarsCrashed[liIndex] = 0;            // +0x2E8..+0x2F4
        }
    }

    // ------------------------------------------------------------------------
    // DealWithHitOverheadSign  (X360 0x82312928)
    // Award the overhead-sign bonus, but only once per cooldown window: the timer
    // mfTimeSinceLastHitOverheadSign is driven up by Update and must have reached >= 1.0
    // (one second since the last sign) before another sign scores. Either way the
    // event-idle timer mfTimeSinceLastEvent is reset to 0 (an overhead sign counts as
    // activity).
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithHitOverheadSign()
    {
        if (mfTimeSinceLastHitOverheadSign >= 1.0f)
        {
            miBaseScore += KI_SCORE_BONUS_PER_OVERHEAD_SIGN;
            mfTimeSinceLastHitOverheadSign = 0.0f;
            mfTimeSinceLastEvent           = 0.0f;
        }
        else
        {
            mfTimeSinceLastEvent = 0.0f;
        }
    }

    // ------------------------------------------------------------------------
    // DealWithHitProp  (X360 0x82320DC8)
    // Record a destroyed prop. The recent-prop ring is scanned for luPropIndex; if it is
    // already present (a prop being hit twice) nothing is scored. Otherwise the index is
    // pushed onto the ring, the prop counter bumped, and the score awarded -- the billboard
    // bonus (10000) when the "billboard" flag bit (0x2) is set, else the plain prop bonus
    // (100). The event-idle timer is reset (a prop hit is activity).
    //
    // The X360 walks the ring with the same (miReadPos + i) % miMaxLength addressing the
    // RingBuffer<u16>::operator[] uses and asserts the bounds inside that walk; here the
    // scan is expressed through the live window so the operator[] carries the assert.
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithHitProp(u16 luPropIndex, u8 luPropFlags)
    {
        // DWARF lists only liPropSetIndex (cpp:621): the length is re-read per pass (ARTIST 0x82320E5C lwz r11, 0x68(r29)).
        for (s32 liPropSetIndex = 0; liPropSetIndex < mRecentlyHitPropSet.GetLength(); ++liPropSetIndex)
        {
            if (mRecentlyHitPropSet[static_cast<u32>(liPropSetIndex)] == luPropIndex)
            {
                // Already counted this prop -- no further scoring.
                return;
            }
        }

        // Push takes the parameter's own address (ARTIST 0x82320DD8 spills r4 to its home slot, 0x82320E6C passes it).
        mRecentlyHitPropSet.Push(&luPropIndex);
        ++miNumPropsDestroyed;

        if ((luPropFlags & 0x2) != 0)
        {
            miBaseScore += KI_SCORE_BONUS_PER_BILLBOARD_HIT;
        }
        else
        {
            miBaseScore += KI_SCORE_BONUS_PER_PROP_HIT;
        }
        mfTimeSinceLastEvent = 0.0f;
    }

    // ------------------------------------------------------------------------
    // DealWithComboItem  (X360 0x82312918)
    // A combo-item pickup simply bumps the stunt counter (the X360 increments the +0x324
    // member miStuntsPerformed and does nothing else). The event payload pointer is not
    // dereferenced by the X360 body, so no field of CrashComboItemEvent is read here.
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithComboItem(const GameStateModuleIO::CrashComboItemEvent* /*lpComboItemEvent*/)
    {
        ++miStuntsPerformed;
    }

    // ------------------------------------------------------------------------
    // DealWithPickup  (X360 0x82312970)
    // A pickup counts as activity: the only effect in the X360 body is resetting the
    // event-idle timer. The PickupEvent payload is not dereferenced.
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithPickup(const GameStateModuleIO::PickupEvent* /*lpPickupEvent*/)
    {
        mfTimeSinceLastEvent = 0.0f;
    }

    // ------------------------------------------------------------------------
    // DealWithCrashbreakerRequest  (X360 0x82320EB8)
    // Reset the event-idle timer; then a VMX compare of the request event's float field
    // (event+0x18) against the near-zero threshold gates a car-destruction-bonus bump: the
    // X360 magnitude-masks the field (vandc clears the sign bit) and increments
    // miCarDestructionBonus when |value| is NOT greater than the threshold (i.e. when the
    // value is effectively zero).
    //
    // The threshold flt_82020B30 is rw::math::fpu::EPSILON: the PS3 unit (0x1CFF24) loads
    // &rw::math::fpu::EPSILON for the identical |value| compare (vcmpgefp EPSILON >= |value|
    // == the X360's !(|value| > EPSILON)). The compared field is the event's mfTimeUntilStart
    // (PS3 reads &lpCrashbreakerEvent->mfTimeUntilStart at the same +0x18 the X360 uses).
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithCrashbreakerRequest(const GameStateModuleIO::TriggerCrashBreakerEvent* lpEvent)
    {
        mfTimeSinceLastEvent = 0.0f;
        // DWARF's call list (BrnCrashModeScoring.cpp:676): VecFloat(value), vpu::IsZero(VecFloat, default VecFloat(EPSILON)).
        // ARTIST 0x82320EC8..0x82320F24 is that inlined IsZero (vandc |x|, vcmpgtfp against EPSILON 0x82020B30).
        if (rw::math::vpu::IsZero(VecFloat(lpEvent->mfTimeUntilStart)))
        {
            ++miCarDestructionBonus;   // *(this+0x328)
        }
    }

    // ------------------------------------------------------------------------
    // DealWithVehicleLeaping  (X360 0x82312980)
    // Add the number of cars leapt this event to the running total and reset the
    // event-idle timer. The X360 reads the first int of the VehicleLeaptEvent payload
    // (*a2) as the per-event leap count.
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithVehicleLeaping(const GameStateModuleIO::VehicleLeaptEvent* lpLeapEvent)
    {
        const s32 liNumLeaptThisEvent = lpLeapEvent->miVehicleLeaptCount;
        miNumCarsLeaped += liNumLeaptThisEvent;
        mfTimeSinceLastEvent = 0.0f;
    }

    // ------------------------------------------------------------------------
    // IsActiveCrash  (X360 0x82312A30)
    // A recorded crash is "active" while it is recent: the elapsed time since it happened
    // (the running mode clock mfTimeSinceModeStart minus the crash's own mfTimeOfCrash)
    // must be in [0, 5) seconds. The X360 asserts the elapsed time is non-negative.
    // ------------------------------------------------------------------------
    bool CrashModeScoring::IsActiveCrash(const RecentCrash* lpCrash) const
    {
        const f32 lfTimeSinceCrash = mfTimeSinceModeStart - lpCrash->mfTimeOfCrash;
        CGS_ASSERT_AT(lfTimeSinceCrash >= 0.0f,
            "lfTimeSinceCrash >= 0.0f",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                "../GameState/ModeManager/Scoring/BrnCrashModeScoring.cpp", 836 /* ARTIST 0x82312A64 */);

        // DWARF BrnCrashModeScoring.cpp:44 names the 5.0 threshold KF_CRASH_BECOMES_INACTIVE_TIME; ARTIST loads
        // it from 0x82020F98 here (0x82312A80) and so do the later 5.0 readers of the unity, RoadRulesManager::Update
        // (0x823533A0) among them, which reach it from one anchor with the 3.0 at 0x82020F90.
        return lfTimeSinceCrash < KF_CRASH_BECOMES_INACTIVE_TIME;
    }

    // ------------------------------------------------------------------------
    // HasCrashModeEnded  (X360 0x823129A0)
    // The crash run ends when the player has gone idle: not in infinite-crash mode, the
    // player car is not currently crashing, the boost percentage has settled to ~0, and
    // both the player-inactive timer (mfTimeSincePlayerCarMoved) and the event-idle timer
    // (mfTimeSinceLastEvent), each advanced by lfPadding, have exceeded the 3-second
    // threshold. The ~0 test uses the X360's epsilon (FLT_EPSILON ~= 1.1920929e-7).
    //
    // ModeManager::UpdateMode polls this predicate while the mode is E_GMS_IN_PROGRESS.
    // ------------------------------------------------------------------------
    bool CrashModeScoring::HasCrashModeEnded(f32 lfPadding) const
    {
        if (mbInfiniteCrashMode)
        {
            return false;
        }
        if (!mbPlayerIsCrashing)
        {
            return true;
        }

        // DWARF (BrnCrashModeScoring.cpp:775) lists rw::math::fpu::IsZero for the boost test.
        if (rw::math::fpu::IsZero(mfPlayerBoostPercentage))
        {
            if ((mfTimeSincePlayerCarMoved + lfPadding) > KF_PLAYER_INACTIVE_TIME_FOR_MODE_END
                && (mfTimeSinceLastEvent + lfPadding) > KF_TIME_SINCE_LAST_EVENT_FOR_MODE_END)
            {
                return true;
            }
        }

        return false;
    }

    // ------------------------------------------------------------------------
    // DealWithPlayerBounced  (DWARF BrnCrashModeScoring.h:152, BrnCrashModeScoring.cpp:763)
    // [FX-SHOWTIME2 2026-09-24] Called by ProcessGameEvents' case-52 arm right after it posts
    // action 144 (@0x823A3DF8..0x823A3E08: r3 = gsm+0x1DF0 (this scorer), r4 = rec+0x21 mbOnCar,
    // r5 = rec+0x23 mbGoodImpact, r6 = rec+0x1C the impact entity). The ARTIST callee is a lone
    // `blr` @0x8284CB38 that ICF folded with every other empty body (IDA names it
    // BaseCollisionGenerator::Destruct), and the PS3 body (DecFIGS 0x1CD04C) is empty too: the
    // shipped function does nothing with the bounce.
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithPlayerBounced(bool lbOnCar, bool lbWasGoodImpact, CgsSceneManager::EntityId lidImpactEntityId)
    {
        (void)lbOnCar;
        (void)lbWasGoodImpact;
        (void)lidImpactEntityId;
    }

    // ------------------------------------------------------------------------
    // DealWithScoreForVehicleClass  (X360 0x82338778)
    // Resolve the base score / multiplier / category for the crashed vehicle (via
    // GetVehicleScoreData), apply any chain bonus (1000 per extra link once the recent
    // crash's chain count reaches 2), then fold the awards into the live totals:
    //   miBaseScore       += chainBonus + baseScore
    //   miScoreMultiplier += multiplier
    //   ++maiNumCarsCrashed[vehicleClass]
    // and write the per-call breakdown back through the out-params. The four leading
    // out-pointers are asserted non-null first (X360 lines 564-568).
    // ------------------------------------------------------------------------
    void CrashModeScoring::DealWithScoreForVehicleClass(
            u16 luTrafficEntityIndex,
            BrnTraffic::VehicleClass leVehicleClass,
            CgsID lVehicleTypeID,
            s32* lpiVehicleTypeCrashed,
            s32* lpiVehicleBaseScore,
            BrnTraffic::VehicleScoreCategory* lpeVehicleScoreCategory,
            s32* lpiScoreMultiplierEarned,
            s32* lpiComboBonusEarned)
    {
        CGS_ASSERT_AT(lpiVehicleTypeCrashed,    "lpiVehicleTypeCrashed", CGS_ARTIST_FILE, 564);
        CGS_ASSERT_AT(lpiVehicleBaseScore,      "lpiVehicleBaseScore", CGS_ARTIST_FILE, 565);
        CGS_ASSERT_AT(lpeVehicleScoreCategory,  "lpeVehicleScoreCategory", CGS_ARTIST_FILE, 566);
        CGS_ASSERT_AT(lpiScoreMultiplierEarned, "lpiScoreMultiplierEarned", CGS_ARTIST_FILE, 567);
        CGS_ASSERT_AT(lpiComboBonusEarned,      "lpiComboBonusEarned", CGS_ARTIST_FILE, 568);

        // DWARF's local order (BrnCrashModeScoring.cpp:570..573): liBaseValue, liMultiplier, liChainBonus,
        // leCategory. ARTIST's `li r30,0` is the chain bonus and the two stack slots take it afterwards
        // (0x82338864..0x82338880); declared chain-first, the `miBaseScore +=` add compiled with its operands swapped.
        s32 liBaseValue  = 0;
        s32 liMultiplier = 0;
        s32 liChainBonus = 0;
        BrnTraffic::VehicleScoreCategory leCategory;
        GetVehicleScoreData(leVehicleClass, lVehicleTypeID, &liBaseValue, &liMultiplier, &leCategory);

        const RecentCrash* lpRecentCrash = GetRecentCrash(luTrafficEntityIndex);
        if (lpRecentCrash != 0)
        {
            const u32 luChainCount = lpRecentCrash->muCrashChainCount;
            if (luChainCount >= 2)
            {
                liChainBonus = KI_SCORE_BONUS_FOR_COMBO_CRASH * static_cast<s32>(luChainCount);
            }
        }

        miBaseScore       += liBaseValue + liChainBonus;
        miScoreMultiplier += liMultiplier;
        const s32 liCrashedOfClass = maiNumCarsCrashed[leVehicleClass] + 1;
        maiNumCarsCrashed[leVehicleClass] = liCrashedOfClass;

        *lpiVehicleTypeCrashed    = liCrashedOfClass;
        *lpiVehicleBaseScore      = liBaseValue;
        *lpeVehicleScoreCategory  = leCategory;
        *lpiScoreMultiplierEarned = liMultiplier;
        *lpiComboBonusEarned      = liChainBonus;
    }

    // ------------------------------------------------------------------------
    // GetVehicleScoreData  (X360 0x82312AB0)
    // Look up the per-vehicle-type base score / multiplier / score-category. The X360 first
    // linearly scans the 24-row K_VEHICLE_SCORE_LOOKUP_TABLE for the row whose midType ==
    // lVehicleTypeID; on a hit it writes that row's category(+8) / score(+0xC, s16) /
    // multiplier(+0xE, s16) and leaves the loop; the index test after the loop (0x82312B80 /
    // 0x82312BA0 `cmpwi 0x18 ... blt` to the epilogue) returns on a hit. If no row matches it
    // falls back to a coarse per-VehicleClass default and emits a debug "Unknown traffic vehicle
    // in Showtime scoring" line. The three out-pointers are asserted non-null first.
    // Shape from DWARF (BrnCrashModeScoring.cpp:891 ciNumVehicleScores, :893 liIndex, :896 lpLookup
    // in the loop body's own lexical block; the table and its row struct are file-scope, :79 / :87):
    // a `for` over liIndex with lpLookup declared per iteration -- exact (the earlier pointer-walking
    // while with a goto folded the first key into immediates, 556 B).
    //
    // [boost-msg wave 2026-08-26] The former "columns not recoverable" FLAG is RETIRED --
    // the full 24-row table was read out of X360 rodata (@unk_82020FA8) and fills the
    // K_VEHICLE_SCORE_LOOKUP_TABLE below verbatim. The lookup-loop control flow,
    // the row field offsets, and the VehicleClass fallback (car 0/750/0, van 1/2000/0,
    // bus 3/5000/0, bigrig 4/10000/0) remain reconstructed store-for-store.
    void CrashModeScoring::GetVehicleScoreData(
            BrnTraffic::VehicleClass leVehicleClass,
            CgsID lVehicleTypeID,
            s32* lpiScore, s32* lpiMultiplier,
            BrnTraffic::VehicleScoreCategory* lpeCategory)
    {
        CGS_ASSERT_AT(lpiScore,    "lpiScore", CGS_ARTIST_FILE, 887);
        CGS_ASSERT_AT(lpiMultiplier, "lpiMultiplier", CGS_ARTIST_FILE, 888);
        CGS_ASSERT_AT(lpeCategory, "lpeCategory", CGS_ARTIST_FILE, 889);

        const s32 ciNumVehicleScores = 24;

        s32 liIndex;
        for (liIndex = 0; liIndex < ciNumVehicleScores; ++liIndex)
        {
            const VehicleScoreLookup* lpLookup = &K_VEHICLE_SCORE_LOOKUP_TABLE[liIndex];
            if (lpLookup->midType == lVehicleTypeID)
            {
                *lpeCategory   = lpLookup->meCategory;
                *lpiScore      = lpLookup->miScore;
                *lpiMultiplier = lpLookup->miMultiplier;
                break;
            }
        }
        if (liIndex < ciNumVehicleScores)
        {
            return;
        }

        // Coarse per-VehicleClass default (the only fully-attested values in this method).
        switch (leVehicleClass)
        {
        case BrnTraffic::E_VEHICLECLASS_CAR:
            *lpeCategory = BrnTraffic::E_VEHICLESCORE_CAR;    *lpiScore = 750;   *lpiMultiplier = 0;
            break;
        case BrnTraffic::E_VEHICLECLASS_VAN:
            *lpeCategory = BrnTraffic::E_VEHICLESCORE_VAN;    *lpiScore = 2000;  *lpiMultiplier = 0;
            break;
        case BrnTraffic::E_VEHICLECLASS_BUS:
            *lpeCategory = BrnTraffic::E_VEHICLESCORE_BUS;    *lpiScore = 5000;  *lpiMultiplier = 0;
            break;
        case BrnTraffic::E_VEHICLECLASS_BIGRIG:
            *lpeCategory = BrnTraffic::E_VEHICLESCORE_BIGRIG; *lpiScore = 10000; *lpiMultiplier = 0;
            break;
        default:
            CGS_FAIL_AT("Unknown vehicle class in CrashModeScoring.", CGS_ARTIST_FILE, 937);
            break;
        }

        // The console's diagnostic trail for the unrecognised type, reached from every fallback
        // arm (each ends `b 0x82312C4C`): un-compress the id (0x82312C54), then -- only when bit 0
        // of the message filter is set (`ld 0x82F31908 ; clrldi r11, r11, 63` @0x82312C5C) --
        // three calls through gpDebugPrint's slot 1 (`lwz r31, 0x82F31904`): the literal
        // @0x8202304C, the un-compressed id, and "\n" @0x82001CC4. No null test on the console.
        // [FX-SHOWTIME2 2026-09-24] the print is landed (it was FLAG-omitted as "not homed";
        // both symbols are homed in CgsLog.h).
        char lacBuffer[KI_CGSID_STRING_LEN];
        CgsIDUnCompress(lVehicleTypeID, lacBuffer);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Unknown traffic vehicle in Showtime scoring: " << lacBuffer << "\n";
        }
    }

    // ------------------------------------------------------------------------
    // DealWithHitTrafficCar  (X360 0x82338558)
    // Resolve which traffic car was the victim of a player-vs-traffic or traffic-vs-traffic
    // impact, compute its crash-chain count, record it in the recent-hit-cars set, and
    // report the victim index. EntityId packs an owner-type in its top byte and a 14-bit
    // entity index in bits 10..23 (the X360 reads HIBYTE / (id>>10)&0x3FFF). Owner type 1 is
    // the player race car, owner type 2 is a traffic vehicle. Returns true when a new victim
    // was recorded.
    //
    // FLAG: EntityId's owner-type / index bit layout is reproduced from the X360 word
    // arithmetic (HIBYTE == owner, (value>>10)&0x3FFF == index) against the raw packed word,
    // because EntityId is homed in this scope only as the bare storage word {u32 muValue}
    // (no GetOwner()/GetIndex() accessors) and the BrnWorld::E_ENTITYTYPE_* enum is not homed
    // here. Owner constants 1 (race car) and 2 (traffic vehicle) are the X360 literals.
    // ------------------------------------------------------------------------
    bool CrashModeScoring::DealWithHitTrafficCar(
            EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex,
            CgsSceneManager::EntityId lEntityIdA, CgsSceneManager::EntityId lEntityIdB,
            u16* lpOutVictimIndex)
    {
        const u32 K_OWNER_RACE_CAR        = 1; // BrnWorld::E_ENTITYTYPE_RACE_CAR        (FLAG: enum un-homed)
        const u32 K_OWNER_TRAFFIC_VEHICLE = 2; // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE (FLAG: enum un-homed)

        const u32 luOwnerA = (static_cast<u32>(lEntityIdA) >> 24) & 0xFF;
        const u32 luOwnerB = (static_cast<u32>(lEntityIdB) >> 24) & 0xFF;
        const u32 luIndexA = (static_cast<u32>(lEntityIdA) >> 10) & 0x3FFF;
        const u32 luIndexB = (static_cast<u32>(lEntityIdB) >> 10) & 0x3FFF;
        const u32 luLocalPlayerIndex = static_cast<u32>(leLocalPlayerActiveRaceCarIndex);

        u16 luTrafficCarIndex = 0;
        u16 luCrashChainCount = 0;

        if (luOwnerA == K_OWNER_RACE_CAR)
        {
            // Player (A) hit traffic (B).
            CGS_ASSERT_AT(luOwnerB == K_OWNER_TRAFFIC_VEHICLE,
                       "lEntityIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE, 442);
            if (luIndexA != luLocalPlayerIndex || GetRecentCrash(static_cast<u16>(luIndexB)) != 0)
            {
                return false;
            }
            luTrafficCarIndex = static_cast<u16>(luIndexB);
            luCrashChainCount = 1;
        }
        else if (luOwnerB == K_OWNER_RACE_CAR)
        {
            // Player (B) hit traffic (A).
            CGS_ASSERT_AT(luOwnerA == K_OWNER_TRAFFIC_VEHICLE,
                       "lEntityIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE, 459);
            if (luIndexB != luLocalPlayerIndex || GetRecentCrash(static_cast<u16>(luIndexA)) != 0)
            {
                return false;
            }
            luTrafficCarIndex = static_cast<u16>(luIndexA);
            luCrashChainCount = 1;
        }
        else if (luOwnerA == K_OWNER_TRAFFIC_VEHICLE && luOwnerB == K_OWNER_TRAFFIC_VEHICLE)
        {
            // Traffic-vs-traffic: chain the new victim off whichever participant is an
            // already-active recorded crash; the OTHER participant becomes the new victim.
            const RecentCrash* lpCrashA = GetRecentCrash(static_cast<u16>(luIndexA));
            const RecentCrash* lpCrashB = GetRecentCrash(static_cast<u16>(luIndexB));
            if (lpCrashA != 0)
            {
                if (lpCrashB != 0 || !IsActiveCrash(lpCrashA))
                {
                    return false;
                }
                luCrashChainCount = static_cast<u16>(lpCrashA->muCrashChainCount + 1);
                luTrafficCarIndex = static_cast<u16>(luIndexB);
            }
            else
            {
                if (lpCrashB == 0 || !IsActiveCrash(lpCrashB))
                {
                    return false;
                }
                luCrashChainCount = static_cast<u16>(lpCrashB->muCrashChainCount + 1);
                luTrafficCarIndex = static_cast<u16>(luIndexA);
            }
        }
        else
        {
            return false;
        }

        *lpOutVictimIndex = luTrafficCarIndex;

        RecentCrash lCrash;
        lCrash.muTrafficCarIndex = luTrafficCarIndex;
        lCrash.muCrashChainCount = luCrashChainCount;
        lCrash.mfTimeOfCrash     = mfTimeSinceModeStart;   // *(a1+72)

        // Keep the recent-hit-cars set within capacity (drop the oldest when full).
        if (maRecentCrashes.IsFull())
        {
            maRecentCrashes.Erase(0);
        }
        CGS_ASSERT_AT(GetRecentCrash(luTrafficCarIndex) == 0, "GetRecentCrash(luTrafficCarIndex) == NULL", CGS_ARTIST_FILE, 530);
        maRecentCrashes.Append(lCrash);

        ++miCurrentComboCount;        // *(a1+0x2E0) = *(a1+0x2E0)+1  (chain link recorded)
        mbAboutToResetCombo = false;  // *(a1+0x300) = 0
        return true;
    }

    // ========================================================================
    // Update  (X360 0x82320808, 321 instructions)  -- the per-frame driver
    //
    // ⭐⭐⭐ [showtime score wave 2026-08-29] FULLY BODIED. It was the interface-independent
    // clock advance only; everything the showtime readout renders lives in the half that was
    // FLAG'd off, so "the score is always 0" was this function, not the GUI chain.
    //
    // ⚠️ IT IS NOT REACHED YET, AND THAT IS A DIFFERENT DEFECT. Its only caller,
    // ModeManager::PostWorldUpdate, itself has NO CALL SITE on this build (that file's own ARMING
    // STATE banner says so: GameStateModule drives PreWorldUpdateClocksBringUp instead). So the
    // showtime HUD still renders Distance 0m today -- MEASURED 2026-08-29 -- and this body is what
    // makes it move the moment that seam is wired. Landing it now is what turns "the score is
    // always zero" from three unknowns into one named one.
    //
    // ⛔⛔ THE PARK NOTE ON THE CALL SITE IS WRONG, AND THIS IS WHERE IT IS PROVED.
    // BrnModeManager_WorldTick.cpp parked the console's showtime arm with the reason
    // "GameStateModuleIO::VehicleOutputInterface is a different, still-incomplete forward
    // declaration over opaque storage, so the [traffic-state] queue cannot be reached by name".
    // The queue argument arrives in r5 -- and r5 IS NEVER READ IN THIS FUNCTION. The whole
    // 321-instruction body contains exactly two references to r5 and both are `li r5, <line>`
    // writes feeding CgsDev::Assert::FireAssert (@0x82320858 :189, @0x82320888 :193). The f32
    // rides f1, so r4 is the interface and r5 is the dead queue pointer.
    // ⇒ The blocker was real for the ARGUMENT and irrelevant to the CALL. Passing a null queue
    // is provably inert here; NOT calling Update at all cost the entire crash scorer.
    // [[gates-are-stale-not-dead]] -- ask what the block actually blocks.
    //
    // ASM SPINE, in the console's order:
    //   0x82320834  r30 = lpActiveRaceCarInterface, f30 = lfSimTimeStep
    //   0x82320844  assert lpActiveRaceCarInterface != NULL                 (:189)
    //   0x82320870  r27 = sub_82310240(r30) == GetPlayerRaceCarState()
    //   0x82320878  assert lpPlayerState != NULL                            (:193)
    //   0x823208C4  |mLinearVelocity| (+0x330) and |mAngularVelocity| (+0x340), VMX
    //               rsqrt-refined with a vsel that returns EXACTLY 0 for a zero square
    //   0x82320950  v127 = *(playerState + 0x220) == mTransform.wAxis, the world position
    //   0x82320954  the four clocks store back
    //   0x82320964  mbPlayerIsCrashing  <- IsPlayerCarCrashing() (inlined, -1 sentinel and all)
    //   0x823209A4  mfPlayerBoostPercentage <- boost.mfBoostAmount / boost.mfMaxBoost
    //   0x823209CC  the wall-contact grace timer
    //   0x82320A8C  the "player has moved" reset (|linear| > 4 or |angular| > 6)
    //   0x82320AB8  THE DISTANCE BLOCK -- mfDistanceTravelled
    //   0x82320BDC  the air-time accumulators + mfHighestJump
    //   0x82320C68  the wheel-loss decay into miCarDestructionBonus
    //   0x82320CDC  mPlayerPosLastFrame = the world position
    //
    // ⛔ INIT-ORDER CHECKED, BOTH EDGES (2026-08-29). Every literal below is a plain .rdata
    // constant: scanning the ASSEMBLY of all 30,084 exported ARTIST functions finds 2,952 that
    // REFERENCE flt_82001CC0 / flt_82020B30 / flt_82020F9C / flt_82001DA0 / flt_820211D4 /
    // flt_820211C8 / flt_82022E34 / flt_82002514 and ZERO store instructions targeting any of
    // them. No CRT thunk writes them, so no thunk can observe a half-built dependency and there
    // is no init-order question -- the image value IS the shipped value.
    // Image reads (VA -> bytes -> value), big-endian at file offset VA-0x82000000:
    //   flt_82001CC0 00000000  0.0f            flt_82020B30 34000000  1.1920929e-07 (FLT_EPSILON)
    //   flt_82020F9C 3E99999A  0.3f            flt_82001DA0 3F000000  0.5f
    //   flt_820211D4 40800000  4.0f            flt_820211C8 40C00000  6.0f
    //   flt_82022E34 41A00000 20.0f            flt_82002514 B4000000 -1.1920929e-07
    // (State r55: KF_CRASH_BECOMES_INACTIVE_TIME is read by IsActiveCrash now, which makes the unity's 5.0 loads reuse
    // it; RoadRulesManager::Update went exact on that.)
    // FAKEMATCH (unresolved difference, state r47): the verified baseline keeps these five file-scope names, which
    // DWARF does not list, and the nine floats of DWARF BrnCrashModeScoring.cpp:25..:50 (KF_MIN_LINEAR_SPEED ..
    // KF_RESET_COMBO_GRACE_PERIOD, values 0x82020F80..0x82020FA0) stay as literals. Faithful form measured: naming the
    // nine as global `static const f32` loses GameMode::ShouldExit 0x82315B80, RoadRageMode::ShouldFinish 0x82315D60
    // and StuntAttackMode::ShouldFinish 0x823162B8 (exact today) in BrnGameStateScoringAndModesUnity: the XDK takes a
    // literal from the FIRST function that reads it in emission order, and our Update (the first reader of 4.0 / 6.0)
    // is emitted before the GameMode bodies, whereas ARTIST emits Update (0x82320808) AFTER them
    // (GameMode::GetIntroDurationSeconds 0x82315A88 .. StuntAttackMode::ShouldFinish 0x823162B8) and reads 4.0 / 6.0
    // from the pool entries 0x820211D4 / 0x820211C8 those bodies created.
    // Trial (r47): naming seven of the nine statics (all but 4.0 / 6.0) loses the same three
    // (ShouldExit 81.0, RoadRageMode::ShouldFinish 82.6, StuntAttackMode::ShouldFinish 78.3): ours puts the 4.0 pool entry
    // right after the lookup table (`lfs 0x198` off the 3.0 static's anchor), ARTIST's sits at 0x820211D4, 0xAC bytes
    // later, behind other pool entries (the lookup table ends at 0x82021128).
    // Why ARTIST's Update is late is not explained by a definition order or an include order: DWARF puts Update at
    // BrnCrashModeScoring.cpp:180, before HasCrashModeEnded :775, which ARTIST emits first (0x823129A0), and the unity
    // includes this file once, before BrnGameMode.cpp. The emission order follows the call graph; ARTIST emits the
    // functions that inline callee bodies (Update, ClearData 0x82320D10, DealWithHitProp 0x82320DC8,
    // DealWithCrashbreakerRequest 0x82320EB8, DealWithShowtimeStunt 0x82320F38) in one later group, and our bodies lack
    // those inlinees (DealWithCrashbreakerRequest: ARTIST 128 B, ours 56 B; Update is a rewrite at 54%). A faithful
    // Update on DWARF's locals and inlined helpers is expected to move into ARTIST's position with no file split.
    // A split of this file only to reorder emission (tried in r46, x360 74cbbfec3) was retired as a build-structure
    // change without evidence.
    // ========================================================================
    void CrashModeScoring::Update(
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
            const VehicleOutputInterface::PhysicalTrafficStateQueue* /*lpTrafficStateQueue*/,
            f32 lfSimTimeStep)
    {
        // The console's own two asserts, with their baked line numbers. Neither gates: it fires
        // and dereferences anyway.
        CGS_ASSERT_AT(lpActiveRaceCarInterface != 0, "lpActiveRaceCarInterface != NULL", CGS_ARTIST_FILE, 189);  // :189

        const BrnPhysics::Vehicle::RaceCarState* const lpPlayerState =
            lpActiveRaceCarInterface->GetPlayerRaceCarState();
        CGS_ASSERT_AT(lpPlayerState != 0, "lpPlayerState != NULL", CGS_ARTIST_FILE, 193);                        // :193

        // ---- 0x823208C4..0x82320948: the two speeds, computed BEFORE the clocks store ------
        // The console's VMX form is `vmsum3fp128` + two Newton-Raphson rsqrt refinements + a
        // `vsel` that substitutes an exact 0.0f when the squared length is exactly zero. That is
        // rw::math::vpu::Magnitude's own shape; called by name rather than re-open-coded.
        const f32 lfLinearSpeed  = rw::math::vpu::Magnitude(lpPlayerState->mLinearVelocity);   // +0x330
        const f32 lfAngularSpeed = rw::math::vpu::Magnitude(lpPlayerState->mAngularVelocity);  // +0x340

        // 0x82320950 `li r11, 0x220 ; lvx128 v127, r27, r11` -- 0x220 == 544 == mTransform
        // (+496) plus 48, i.e. the FOURTH row of the Matrix44Affine, which is the translation.
        const Vector3 lPlayerPosition = lpPlayerState->mTransform.Pos();

        // ---- the running clocks (0x823208AC/B4/C0/E4 read, 0x82320954..0960 store) ---------
        mfTimeSinceModeStart           += lfSimTimeStep;   // +0x48
        mfTimeSincePlayerCarMoved      += lfSimTimeStep;   // +0x40
        mfTimeSinceLastEvent           += lfSimTimeStep;   // +0x44
        mfTimeSinceLastHitOverheadSign += lfSimTimeStep;   // +0x30C

        // ---- 0x82320964..0x8232099C: the crashing latch -----------------------------------
        // The console inlines the -1-sentinel form verbatim (`lwz 0x2858 ; cmpwi -1 ; else
        // lbz 1120*idx + 0x77A`), which IS IsPlayerCarCrashing(): 1914 - 816 == RaceCarState
        // +1098 == mbCrashing. Reached by name.
        mbPlayerIsCrashing = lpActiveRaceCarInterface->IsPlayerCarCrashing();   // +0x54

        // ---- 0x823209A0..0x823209C8: the boost gauge --------------------------------------
        // `bl RCEntit` twice with the same argument (the console does NOT CSE it) is
        // GetBoostOutputInfoN @0x823101C0 -- `&this[0x210 + 36*idx]`, with this header's own
        // :1157/:1158 range asserts. +0x10 / +0x14 within the 36-byte record are mfBoostAmount
        // and mfMaxBoost. Called ONCE here: both calls return the same pointer and neither has
        // a side effect.
        // (DWARF's call list: GetBoostOutputInfo, GetBoostOutputInfoN, GetBoostOutputInfo, GetBoostOutputInfoN -- the
        // header-inline accessor expanded once per operand; no locals.)
        mfPlayerBoostPercentage = lpActiveRaceCarInterface->GetBoostOutputInfo().mfBoostAmount /
                                  lpActiveRaceCarInterface->GetBoostOutputInfo().mfMaxBoost;   // +0x50

        // ---- 0x823209CC..0x82320A8C: the wall-contact combo-break timer --------------------
        // Accumulate while the car is scraping a wall OR is on the ground; zero it the moment
        // the car is airborne and not touching anything. Past 0.3 s, arm a 0.5 s grace period;
        // when that lapses the crash chain is broken (miCurrentComboCount = 0).
        // ⚠️ The in-air term is the INLINED IsPlayerInAir() -- the console's own
        // `maRaceCarStates[idx].mfTimeInAir > 0.0f` with the same -1 sentinel (1844 - 816 ==
        // RaceCarState +1028 == mfTimeInAir). Reached by name.
        if (lpPlayerState->mbContactingWall || !lpActiveRaceCarInterface->IsPlayerInAir())
        {
            mfTimeContactingWall += lfSimTimeStep;                          // +0x310
            if (mfTimeContactingWall > KF_RESET_COMBO_COUNTER_LATITUDE_TIME && !mbAboutToResetCombo)
            {
                mfResetComboGracePeriod = KF_RESET_COMBO_GRACE_PERIOD;     // +0x304
                mbAboutToResetCombo     = true;                             // +0x300
            }
        }
        else
        {
            mfTimeContactingWall = 0.0f;
        }

        if (mbAboutToResetCombo)
        {
            mfResetComboGracePeriod -= lfSimTimeStep;
            if (mfResetComboGracePeriod <= 0.0f)
            {
                mbAboutToResetCombo = false;
                miCurrentComboCount = 0;                                    // +0x2E0
            }
        }

        // ---- 0x82320A8C..0x82320AB4: "the player car has moved" ---------------------------
        // Either speed over its threshold restarts the idle clock. Two DIFFERENT constants and
        // two different quantities: 4.0 m/s of linear speed, 6.0 rad/s of spin -- a car being
        // spun on the spot counts as moving.
        if (lfLinearSpeed > KF_MIN_LINEAR_SPEED || lfAngularSpeed > KF_MIN_ANGULAR_SPEED)
        {
            mfTimeSincePlayerCarMoved = 0.0f;                               // +0x40
        }

        // ---- 0x82320AB8..0x82320BD8: THE DISTANCE TRAVELLED -------------------------------
        // ⭐ This is the number the showtime HUD's "Distance" field renders.
        // Gated on mPlayerPosLastFrame having been written at least once (ClearData zeroes it),
        // so the first frame of a crash contributes nothing.
        // DWARF's call list: vpu::IsZero + the VecFloat(EPSILON) default tolerance (ARTIST 0x82320AC0..0x82320AEC:
        // vandc |x|, vcmpgtfp. against the splat of 0x82020B30).
        if (!rw::math::vpu::IsZero(mPlayerPosLastFrame, VecFloat(rw::math::fpu::EPSILON)))
        {
            const Vector3 lFrameTravelDirection = mPlayerPosLastFrame - lPlayerPosition;   // DWARF :249

            // BrnMath::Magnitude2D @0x822B1DD8 -- the XZ-plane length, so a drop contributes no
            // distance. ⚠️ A teleport/reset must not read as travel: the console zeroes the
            // measured step when the car's transform was reset this frame.
            f32 lfDistanceTravelledThisFrame = BrnMath::Magnitude2D(lFrameTravelDirection);   // DWARF :251
            if (lpPlayerState->mbResetCarTransform)                          // playerState +1102
            {
                lfDistanceTravelledThisFrame = 0.0f;
            }

            // 0x82320B10..0x82320B4C -- seed the direction anchor the first time round.
            if (rw::math::vpu::IsZero(mPlayerPosLastStored, VecFloat(rw::math::fpu::EPSILON)))
            {
                mPlayerPosLastStored = mPlayerPosLastFrame;
            }

            // 0x82320B50..0x82320B90. The sign of dot(thisFrameStep, stepFromTheAnchor) says
            // whether the car is still travelling AWAY from the anchor. Driving back over your
            // own path UNWINDS the distance rather than adding to it -- that is what stops a car
            // bouncing on the spot from inflating the score.
            const Vector3 lLongTermTravelDirection = mPlayerPosLastStored - lPlayerPosition;   // DWARF :264
            const bool lbMovingForward =
                rw::math::vpu::Dot(lFrameTravelDirection, lLongTermTravelDirection) >= 0.0f;   // DWARF :266
            if (lbMovingForward)
            {
                mfDistanceTravelled += lfDistanceTravelledThisFrame;         // +0x308

                if (lfDistanceTravelledThisFrame < mfDistanceUntilStorePosition)
                {
                    mfDistanceUntilStorePosition -= lfSimTimeStep;
                }
                else
                {
                    // Re-anchor and re-arm the 20 m window (ARTIST 0x82320BA4: `fcmpu ; bge` over the decrement).
                    mPlayerPosLastStored         = lPlayerPosition;
                    mfDistanceUntilStorePosition = KF_DISTANCE_BETWEEN_POSITION_STORES;   // +0x4C
                }
            }
            else
            {
                // `fsel f0, f0, f0, f31` (ARTIST 0x82320BD4) -- DWARF's rw::math::vpu::Max<float>, clamped at zero.
                mfDistanceTravelled = rw::math::vpu::Max<float>(mfDistanceTravelled - lfDistanceTravelledThisFrame, 0.0f);
            }
        }

        // ---- 0x82320BDC..0x82320C68: the air-time accumulators ----------------------------
        if (lpPlayerState->mfTimeInAir > 0.0f)                               // playerState +1028
        {
            mfCurrentJumpAirTime += lfSimTimeStep;                           // +0x318
            mfTotalAirTime       += lfSimTimeStep;                           // +0x314
            if (mfCurrentJumpAirTime >= mfLongestJumpAirTime)
            {
                mfLongestJumpAirTime = mfCurrentJumpAirTime;                 // +0x31C
            }

            // 0x82320C10..0x82320C2C. The down-ray's vertical distance is the height of the
            // jump; keep the largest. `fsel f0, f12, f13, f0` with f12 == (highest - vertical)
            // is max(highest, vertical).
            if (lpPlayerState->mAboveGroundTestResult.mbValid)                // playerState +488
            {
                // ARTIST 0x82320C1C..0x82320C2C `fsubs ; fsel` is rw::math::vpu::Max<float>(highest, vertical).
                mfHighestJump = rw::math::vpu::Max<float>(
                    mfHighestJump, lpPlayerState->mAboveGroundTestResult.mfVerticalDistance);   // playerState +480, +0x320
            }
        }
        else
        {
            // 0x82320C34..0x82320C64: DWARF's rw::math::fpu::IsZero (`> +eps` / `>= -eps` against 0x82020B30 / 0x82002514).
            if (!rw::math::fpu::IsZero(mfCurrentJumpAirTime))
            {
                mfCurrentJumpAirTime = 0.0f;
            }
        }

        // ---- 0x82320C68..0x82320CE0: the wheel-loss decay ---------------------------------
        // Count the wheels still attached, then walk the cached count DOWN one at a time,
        // crediting one car-destruction bonus per wheel lost. The console spells it as a
        // do-while because it can lose more than one wheel in a frame.
        // (WheelLite stride 112; +96 within it is mbAttached -- playerState +96/+208/+320/+432.)
        s32 liNumAttachedWheels = 0;                                         // DWARF :316
        for (s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)         // DWARF :315
        {
            if (lpPlayerState->maWheels[liWheelIndex].mbAttached)
            {
                ++liNumAttachedWheels;
            }
        }
        while (liNumAttachedWheels < miNumWheelsLastFrame)                   // +0x2D8
        {
            ++miCarDestructionBonus;                                         // +0x328
            --miNumWheelsLastFrame;
        }
        miNumWheelsLastFrame = liNumAttachedWheels;

        // 0x82320CDC -- the tail store the whole distance block depends on next frame.
        mPlayerPosLastFrame = lPlayerPosition;                               // +0x20
    }

    // ========================================================================
    // Live-score getters (see the ACCESSOR CLOSURE note in the banner for how each
    // was recovered). All are plain member reads -- the X360 has no assert in any of
    // them (the inlined sites are bare loads).
    // ========================================================================

    // GetNumCarsCrashed -- the TOTAL cars wrecked this crash, summed across the four
    // BrnTraffic::VehicleClass buckets. X360 (inlined @0x8232AE98):
    //   *(a2+2644) = *(a1+788) + *(a1+784) + *(a1+780) + *(a1+776)
    // i.e. maiNumCarsCrashed[3] + [2] + [1] + [0]. The asm adds them highest-index-first;
    // integer addition is associative so the ascending loop below is equivalent.
    s32 CrashModeScoring::GetNumCarsCrashed() const
    {
        s32 liTotal = 0;
        for (s32 liClass = 0; liClass < 4; ++liClass)   // +0x2E8 .. +0x2F4
        {
            liTotal += maiNumCarsCrashed[liClass];
        }
        return liTotal;
    }

    // GetScoreMultiplier -- the accumulated crash multiplier (ClearData seeds it to 1).
    // X360 (inlined): *(a2+2648) = *(a1+772) == this+0x2E4.
    s32 CrashModeScoring::GetScoreMultiplier() const
    {
        return miScoreMultiplier;        // +0x2E4
    }

    // GetCurrentComboCount -- cars in the chain currently running.
    // X360 (inlined): *(a2+2652) = *(a1+768) == this+0x2E0.
    s32 CrashModeScoring::GetCurrentComboCount() const
    {
        return miCurrentComboCount;      // +0x2E0
    }

    // GetDistanceTravelled -- metres covered since the crash started.
    // X360 (inlined): *(a2+2656) = *(a1+808) == this+0x308.
    f32 CrashModeScoring::GetDistanceTravelled() const
    {
        return mfDistanceTravelled;      // +0x308
    }

    // GetNumCarsLeapt -- how many traffic cars the player jumped over this crash.
    // DERIVED (see the banner note): the declaration at BrnCrashModeScoring.h:180 has exactly
    // one candidate member in the carved layout, miNumCarsLeaped @+0x2F8 -- which is also the
    // member DealWithVehicleLeaping increments. Consumed by the crash-score debug overlay.
    s32 CrashModeScoring::GetNumCarsLeapt() const
    {
        return miNumCarsLeaped;          // +0x2F8
    }

    // GetBestAirTime -- the longest single jump of this crash, in seconds.
    // DERIVED (see the banner note): the home's own declaration comment already pins it to
    // mfLongestJumpAirTime @+0x31C (BrnCrashModeScoring.h:183). Note this is the LONGEST
    // single jump, NOT mfTotalAirTime @+0x314 and NOT the in-progress mfCurrentJumpAirTime
    // @+0x318 -- the three are adjacent and easy to confuse.
    f32 CrashModeScoring::GetBestAirTime() const
    {
        return mfLongestJumpAirTime;     // +0x31C
    }

    // GetOverallScore -- the showtime score: a hundred points per yard travelled, plus the raw
    // crash score, all times the crash multiplier. An inline of the original header (its local
    // liOverallScore is the only trace it leaves), so it has no symbol of its own. Recovered from
    // the copy inlined in ModeManager::SendModeStopMessages' leaving-showtime post:
    //   lfs +0x308 ; fmuls by the metres-to-yards word ; fctiwz ; mulli 100 ;
    //   add +0x2DC ; mullw +0x2E4
    // The truncating float-to-int conversion is the console's (fctiwz rounds toward zero).
    // The same sequence is inlined in ModeManager's results record and in
    // GameStateModule::UpdateRoadRulesManager.
    s32 CrashModeScoring::GetOverallScore() const
    {
        // Metres to yards: image word 0x3F8BFB85, already dumped for the results record.
        const f32 KF_METRES_TO_YARDS = 1.0936132669448853f;

        const s32 liYardsTravelled = static_cast<s32>(mfDistanceTravelled * KF_METRES_TO_YARDS);
        const s32 liOverallScore   = (liYardsTravelled * 100 + miBaseScore) * miScoreMultiplier;
        return liOverallScore;
    }
}

#undef CGS_ARTIST_FILE
