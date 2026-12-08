// ============================================================================
// b5-decomp/src/GameSource/GameState/AchievementManager/X360/
//     BrnGameStateAchievementManagerX360.cpp
// ============================================================================
// BrnGameState::AchievementManagerX360 -- the Xbox 360 concrete achievement
// manager (derives from AchievementManagerBase). This TU reconstructs the five
// self-contained functions:
//
//   Construct           (X360 inline in GameStateModule::Construct @0x82380388)
//   AchievementEarnt   (X360 0x82367000, base vtable slot 0)
//   IsAchievementEarnt (X360 0x82367240, base vtable slot 1)
//   Prepare            (X360 0x82372DD0)
//   Release            (X360 0x82372E28)
//
// The two achievement bit sets are 50-entry CgsContainers::BitArray. The X360
// build inlines every BitArray probe/mutate at the call site AND emits the
// container's internal bounds asserts here (the committed CgsBitArray.h stays
// assert-free by design -- see its banner); those bounds guards are restored as
// CGS_ASSERT call-site asserts, mirroring the sibling StreamedVaultAllocator /
// SceneSweeper reconstructions. The dynamic streamed "invalid index : <i> < 50" /
// "Index: <i>, Number of bits: 50" messages collapse to the project's static
// bit-array-bound token "luIndex < NUMBITS" (attested verbatim in this same TU's
// WriteAchievements asm, and used identically by StreamedVaultAllocator).
//
// The achievement pump (Update -> GetAchievementsFromX360Api -> WriteAchievements) is here
// too. Its local-bit <-> system achievement-id table KAU_ACHIEVEMENT_IDS was read out of the
// image (50 words, ending where the next rodata string starts).
//
// Original home (from the asm assert strings):
//   ..\GameState/AchievementManager/X360/BrnGameStateAchievementManagerX360.cpp
// ----------------------------------------------------------------------------
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/AchievementManager/X360/BrnGameStateAchievementManagerX360.cpp"
#include "GameSource/GameState/AchievementManager/X360/BrnGameStateAchievementManagerX360.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameShared/GameClasses/Development/CgsStrStream.h"     // CgsDev::StrStreamBase (debug print)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"       // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // GameActionQueue::AddEvent
#include "GameSource/GameState/BrnGameActions.h"                 // AchievementsEarnedAction / E_ACTION_SEND_TELEMETRY / E_ACTION_NETWORK_CAUGHT_FEVER
#include "GameSource/GameState/BrnGameStateModuleIO.h"           // PreWorldInputBuffer / OutputBuffer
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"      // TelemetryData / E_TELEMETRY_ACHIEVEMENT_EARNT

// Native system calls use the XDK declarations from the owning header.

namespace BrnGameState
{
namespace
{
    // Local achievement bit -> system achievement id, read from the image (50 entries).
    const u32 KAU_ACHIEVEMENT_IDS[AchievementManagerX360::KU_NUM_ACHIEVEMENTS] =
    {
        10, 11, 12, 13, 14, 15, 16, 17, 19, 20,
        21, 23, 26, 28, 30, 32, 39, 42, 43, 45,
        46, 48, 50, 52, 54, 56, 57, 58, 59, 61,
        62, 63, 64, 66, 67, 68, 69, 72, 74, 75,
        76, 77, 78, 80, 81, 83, 84, 85, 86, 87,
    };

    // The console's achievement numbering for "caught fever" (OnCaughtFever fires 0x31): once
    // the download shows it earnt, the network side is told the player has the fever.
    const EAchievement E_CONSOLE_ACHIEVEMENT_CAUGHT_FEVER = static_cast<EAchievement>(49);

    // The enumerate call's arguments: the running title, every achievement from the first,
    // and the detail-flags word the console passes.
    const u32 KU_ACHIEVEMENT_ENUMERATE_TITLE_ID     = 0;
    const u64 KU_ACHIEVEMENT_ENUMERATE_XUID         = 0;      // the signed-in user's own list
    const u32 KU_ACHIEVEMENT_ENUMERATE_DETAIL_FLAGS = 0x20;
    const u32 KU_ACHIEVEMENT_ENUMERATE_FIRST        = 0;


    // Win32 completion codes the pump compares against.
    const u32 KU_ERROR_SUCCESS    = 0;
    const u32 KU_ERROR_IO_PENDING = 997;

    // The pump states (miState).
    const s32 KI_STATE_IDLE        = 0;
    const s32 KI_STATE_ENUMERATING = 1;
    const s32 KI_STATE_DOWNLOADED  = 2;

    // The user indices the console accepts.
    const s32 KI_MIN_USER_INDEX = 0;
    const s32 KI_MAX_USER_INDEX = 3;
    const s32 KI_NO_USER        = -1;

    // CgsXOverlapped is the 28-byte system overlapped record itself; the system calls take it
    // by address.
    XOVERLAPPED* ToXOverlapped(CgsSystem::CgsXOverlapped* lpOverlapped)
    {
        return reinterpret_cast<XOVERLAPPED*>(lpOverlapped);
    }
}

// The X360 inlines this owner-specific tail into GameStateModule::Construct after the
// AchievementManagerBase::Construct call. Preserve that order and only initialize the derived
// fields the assembly writes; it does not initialize mcbBuffer here.
void AchievementManagerX360::Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                                       StreetManager* lpStreetManager,
                                       ScoringSystem* lpScoringSystem,
                                       GameStateModule* lpGameStateModule)
{
    AchievementManagerBase::Construct(lpProgressionManager, lpStreetManager,
                                      lpScoringSystem, lpGameStateModule);

    miUserIndex  = -1;  // module+181720, ARTIST 0x82380740
    miState      = 0;   // module+181724, ARTIST 0x82380744
    mhEnumerator = 0;   // module+181732, ARTIST 0x82380748
    mOverLapped.Construct();
    mAchievementsEarnt.UnSetAll();
    mAchievementsToWrite.UnSetAll();
}

// ----------------------------------------------------------------------------
// AchievementEarnt  (X360 0x82367000, base vtable slot 0)
//   Queue leAchievement into mAchievementsToWrite the first time it is seen. If it
//   is already flagged as earnt, fire the "written twice" dev assert and DO NOT
//   re-queue it (the X360 returns without touching the queue in that case).
// ----------------------------------------------------------------------------
void AchievementManagerX360::AchievementEarnt(EAchievement leAchievement)
{
    const u32 luIndex = static_cast<u32>(leAchievement);

    // BitArray<50>::IsBitSet's inlined bounds guard (CgsBitArray.h:203).

    if (!mAchievementsEarnt.IsBitSet(luIndex))
    {
        // BitArray<50>::SetBit's inlined bounds guard (CgsBitArray.h:222).
        mAchievementsToWrite.SetBit(luIndex);
    }
    else
    {
        // ARTIST 0x823671B4: the streamed message "Trying to write achievement index " << the index
        // << " more than once.", cpp line 544 (0x823671C8). ARTIST tests the bit with the SetBit
        // arm as the fall-through (0x82367100 bne to the message).
        CGS_FAIL_STREAM_AT("Trying to write achievement index " << luIndex << " more than once.", CGS_ARTIST_FILE, 544);
    }
}

// ----------------------------------------------------------------------------
// IsAchievementEarnt  (X360 0x82367240, base vtable slot 1)
//   True iff leAchievement's bit is set in EITHER tracking set: mAchievementsEarnt
//   (already flushed to Xbox Live) OR mAchievementsToWrite (queued this frame).
//   Callers use this to avoid double-queuing an id via AchievementEarnt.
// ----------------------------------------------------------------------------
bool AchievementManagerX360::IsAchievementEarnt(EAchievement leAchievement)
{
    const u32 luIndex = static_cast<u32>(leAchievement);

    // BitArray<50>::IsBitSet's inlined bounds guard (CgsBitArray.h:203).
    // One || (ARTIST 0x8236734C / 0x82367404 branch to one shared `li 1` tail, 0x82367414).
    return mAchievementsEarnt.IsBitSet(luIndex) || mAchievementsToWrite.IsBitSet(luIndex);
}

// ----------------------------------------------------------------------------
// Prepare  (X360 0x82372DD0, called by GameStateModule::Prepare)
//   Reset the manager to its idle pre-enumeration state and clear both bit sets.
//   Returns true.
// ----------------------------------------------------------------------------
bool AchievementManagerX360::Prepare()
{
    miUserIndex   = -1;    // no signed-in user yet
    miState       = 0;     // idle
    mhEnumerator  = 0;     // no achievement enumerator open

    mOverLapped.Construct();

    mAchievementsEarnt.UnSetAll();
    mAchievementsToWrite.UnSetAll();

    return true;
}

// ----------------------------------------------------------------------------
// Release  (X360 0x82372E28, called by GameStateModule::Release)
//   Clear both bit sets, reset the user/state fields, close the achievement
//   enumerator handle if one is open, and re-construct the overlapped. Returns true.
// ----------------------------------------------------------------------------
bool AchievementManagerX360::Release()
{
    mAchievementsEarnt.UnSetAll();
    mAchievementsToWrite.UnSetAll();

    void* lhEnumerator = mhEnumerator;

    miUserIndex = -1;
    miState     = 0;

    if (lhEnumerator)
    {
        CloseHandle(lhEnumerator);
    }
    mhEnumerator = 0;

    mOverLapped.Construct();

    return true;
}

// ----------------------------------------------------------------------------
// Update  (called by GameStateModule::PreWorldUpdate)
//   The active controller's port is the user index. A new index restarts the pump. While that
//   user is signed in and no system call is in flight: download the earnt set (once per user),
//   then write queued achievements.
// ----------------------------------------------------------------------------
void AchievementManagerX360::Update(const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInputBuffer,
                                    GameStateModuleIO::OutputBuffer* lpOutputBuffer)
{
    CGS_ASSERT_AT(lpPreWorldInputBuffer, "lpPreWorldInputBuffer", CGS_ARTIST_FILE, 388);
    CGS_ASSERT_AT(lpPreWorldInputBuffer->GetControllerToGameStateInterface(),
               "lpPreWorldInputBuffer->GetControllerToGameStateInterface()", CGS_ARTIST_FILE, 389);

    const s32 liActiveControllerPort =
        lpPreWorldInputBuffer->GetControllerToGameStateInterface()->GetActiveControllerPort();
    if (miUserIndex != liActiveControllerPort)
    {
        miUserIndex = liActiveControllerPort;
        miState     = KI_STATE_IDLE;
    }

    const bool lbSignedIn = miUserIndex == KI_NO_USER
        ? false
        : XUserGetSigninState(static_cast<u32>(miUserIndex)) != eXUserSigninState_NotSignedIn;
    if (!lbSignedIn)
    {
        return;
    }

    CGS_ASSERT_AT(miUserIndex >= KI_MIN_USER_INDEX, "miUserIndex >= 0", CGS_ARTIST_FILE, 408);
    CGS_ASSERT_AT(miUserIndex <= KI_MAX_USER_INDEX, "miUserIndex <= 3", CGS_ARTIST_FILE, 409);

    if (mOverLapped.IsOperationInProgress())
    {
        return;
    }

    if (miState == KI_STATE_DOWNLOADED || GetAchievementsFromX360Api(lpOutputBuffer))
    {
        WriteAchievements(lpOutputBuffer);
    }
}

// ----------------------------------------------------------------------------
// GetAchievementsFromX360Api
//   Idle: create the user's achievement enumerator and start reading all 50 details.
//   Enumerating: wait for the read. On failure log it, drop back to idle and close the
//   enumerator. On success rebuild mAchievementsEarnt from every achieved entry (the write
//   queue must be empty by now), close the enumerator, tell the network about the fever
//   achievement, and report true with the pump in the downloaded state.
// ----------------------------------------------------------------------------
bool AchievementManagerX360::GetAchievementsFromX360Api(GameStateModuleIO::OutputBuffer* lpOutputBuffer)
{
    // ARTIST 0x8238C9B8..0x8238C9C0 tests the state against 1: below it the IDLE arm, equal the ENUMERATING
    // arm, anything else the two messages and `return false`.
    switch (miState)
    {
    case KI_STATE_IDLE:
    {
        // This function's own copies of the user-index guard record cpp lines 232 / 233 (0x8238CAB0 / 0x8238CAD8).
        CGS_ASSERT_AT(miUserIndex >= KI_MIN_USER_INDEX, "miUserIndex >= 0", CGS_ARTIST_FILE, 232);
        CGS_ASSERT_AT(miUserIndex <= KI_MAX_USER_INDEX, "miUserIndex <= 3", CGS_ARTIST_FILE, 233);

        if (XUserCreateAchievementEnumerator(KU_ACHIEVEMENT_ENUMERATE_TITLE_ID, static_cast<u32>(miUserIndex),
                                             KU_ACHIEVEMENT_ENUMERATE_XUID,
                                             KU_ACHIEVEMENT_ENUMERATE_DETAIL_FLAGS,
                                             KU_ACHIEVEMENT_ENUMERATE_FIRST, KU_NUM_ACHIEVEMENTS,
                                             &mcbBuffer, &mhEnumerator) != KU_ERROR_SUCCESS)
        {
            CloseHandle(mhEnumerator);
            return false;
        }

        mOverLapped.Construct();
        const u32 luResult = XEnumerate(mhEnumerator, maAchievementDetails, mcbBuffer, 0,
                                        ToXOverlapped(&mOverLapped));
        if (luResult != KU_ERROR_SUCCESS && luResult != KU_ERROR_IO_PENDING)
        {
            // ARTIST 0x8238CB74: the streamed message "XEnumerate failed for reason: " << the result code,
            // cpp line 291.
            CGS_FAIL_STREAM_AT("XEnumerate failed for reason: " << luResult, CGS_ARTIST_FILE, 291);
        }
    }
    break;
    case KI_STATE_ENUMERATING:
        break;
    default:
        // ARTIST 0x8238C9C4 / 0x8238CA40: two streamed messages, cpp lines 362 and 367.
        CGS_FAIL_STREAM_AT("Achievement manager is confused!", CGS_ARTIST_FILE, 362);
        CGS_FAIL_STREAM_AT("The achievement manager logic is screwed up!", CGS_ARTIST_FILE, 367);
        return false;
    }

    miState = KI_STATE_ENUMERATING;

    if (mOverLapped.IsOperationInProgress())
    {
        return false;
    }

    if (XGetOverlappedResult(ToXOverlapped(&mOverLapped), 0, 0) != KU_ERROR_SUCCESS)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Failed to download achievements "
                                       << CgsSystem::CgsXOverlapped::GetResultString(ToXOverlapped(&mOverLapped)) << "\n";
        }
        miState = KI_STATE_IDLE;
        CloseHandle(mhEnumerator);
        return false;
    }

    CGS_ASSERT_AT(mAchievementsToWrite.GetFirstNonZeroBit() == CgsContainers::BitArray<KU_NUM_ACHIEVEMENTS>::KI_INVALID_BITINDEX,
               "mAchievementsToWrite.GetFirstNonZeroBit() == -1", CGS_ARTIST_FILE, 318);   // ARTIST 0x8238CCE4: mr r4,r28 (the file)
    mAchievementsToWrite.UnSetAll();
    mAchievementsEarnt.UnSetAll();

    for (u32 luDetail = 0; luDetail < KU_NUM_ACHIEVEMENTS; ++luDetail)
    {
        const XACHIEVEMENT_DETAILS& lrDetails = maAchievementDetails[luDetail];
        // The XDK's big-endian FILETIME holds dwHighDateTime first: ARTIST 0x8238CD34 tests that word first.
        if (lrDetails.ftAchieved.dwHighDateTime == 0 && lrDetails.ftAchieved.dwLowDateTime == 0)
        {
            continue;
        }

        s32 liIndex = -1;
        // A signed index: ARTIST 0x8238CD70 closes the loop with a signed pointer compare (cmpw).
        for (s32 liId = 0; liId < static_cast<s32>(KU_NUM_ACHIEVEMENTS); ++liId)
        {
            if (KAU_ACHIEVEMENT_IDS[liId] == lrDetails.dwId)
            {
                liIndex = liId;
                break;
            }
        }
        if (liIndex == -1)
        {
            continue;
        }

        // BitArray<50>::SetBit's inlined bounds guard (CgsBitArray.h).
        mAchievementsEarnt.SetBit(static_cast<u32>(liIndex));
    }

    CloseHandle(mhEnumerator);
    mhEnumerator = 0;
    mcbBuffer    = 0;
    mOverLapped.Construct();

    if (IsAchievementEarnt(E_CONSOLE_ACHIEVEMENT_CAUGHT_FEVER))
    {
        // DWARF BrnGameActions.h:5704 CaughtFeverAction (empty) through AddGameAction<CaughtFeverAction>
        // (DWARF BrnGameActions.h:501): ARTIST 0x8238CE74..0x8238CE88 posts the 1-byte slot at r1+0x50 with no store.
        GameStateModuleIO::CaughtFeverAction lAction;
        lpOutputBuffer->GetGameActionQueue()->AddGameAction(lAction);
    }

    miState = KI_STATE_DOWNLOADED;
    return true;
}

// ----------------------------------------------------------------------------
// WriteAchievements
//   Take queued achievements lowest bit first, at most three: each goes into the next write
//   record (user index + system id), moves from the write queue to the earnt set, and posts
//   its telemetry (the bit, then the new earnt count in hex). If any were taken, post the
//   earnt count and start the system write on the overlapped.
// ----------------------------------------------------------------------------
void AchievementManagerX360::WriteAchievements(GameStateModuleIO::OutputBuffer* lpOutputBuffer)
{
    CGS_ASSERT_AT(!mOverLapped.IsOperationInProgress(), "!mOverLapped.IsOperationInProgress()", CGS_ARTIST_FILE, 453);
    mOverLapped.Construct();

    s32 liNumAchievements = 0;
    for (;;)
    {
        const s32 liIndex = mAchievementsToWrite.GetFirstNonZeroBit();
        if (liIndex == CgsContainers::BitArray<KU_NUM_ACHIEVEMENTS>::KI_INVALID_BITINDEX || liNumAchievements >= static_cast<s32>(KU_MAX_ACHIEVEMENTS_PER_WRITE))
        {
            break;
        }
        const u32 luIndex = static_cast<u32>(liIndex);

        // BitArray<50>::IsBitSet's inlined bounds guard (CgsBitArray.h), twice.
        CGS_ASSERT(!mAchievementsEarnt.IsBitSet(luIndex), "Trying to earn an achievement twice");
        CGS_ASSERT(mAchievementsToWrite.IsBitSet(luIndex), "Trying to write an unachieved event");

        XUSER_ACHIEVEMENT& lrAchievement = maAchievementsToWrite[liNumAchievements];
        lrAchievement.dwUserIndex     = static_cast<u32>(miUserIndex);
        lrAchievement.dwAchievementId = KAU_ACHIEVEMENT_IDS[luIndex];

        // BitArray<50>::SetBit (CgsBitArray.h) and UnSetBit (CgsBitArray.h) guards.
        mAchievementsEarnt.SetBit(luIndex);
        mAchievementsToWrite.UnSetBit(luIndex);

        BrnNetwork::BrnNetworkModuleIO::TelemetryData lTelemetry;
        lTelemetry.Construct(BrnNetwork::E_TELEMETRY_ACHIEVEMENT_EARNT);
        lTelemetry.AddParameter(liIndex);
        lTelemetry.AddParameter(static_cast<CgsID>(mAchievementsEarnt.CountSetBits()));
        lpOutputBuffer->GetGameActionQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lTelemetry),
            GameStateModuleIO::E_ACTION_SEND_TELEMETRY, static_cast<s32>(sizeof(lTelemetry)));

        ++liNumAchievements;
    }

    if (liNumAchievements > 0)
    {
        GameStateModuleIO::AchievementsEarnedAction lAchievementsEarned;
        lAchievementsEarned.miAchivementCount = static_cast<s32>(mAchievementsEarnt.CountSetBits());
        lpOutputBuffer->GetGameActionQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAchievementsEarned),
            GameStateModuleIO::E_ACTION_ACHIEVEMENTS_EARNED, static_cast<s32>(sizeof(lAchievementsEarned)));

        XUserWriteAchievements(static_cast<u32>(liNumAchievements), maAchievementsToWrite,
                               ToXOverlapped(&mOverLapped));
    }
}

}

#undef CGS_ARTIST_FILE
