#include "GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionSingle.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnPlayerPositionSingle.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include <cfloat>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf/SnPrintf
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // GetLanguageManager
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // FormatSecondsAndHundredsString + formats
#include "GameSource/Gui/BrnGuiCache.h"                                   // GuiCache (mode/road-rule/skills reads)
#include "GameSource/Gui/BrnGuiFreeburnChallengeManager.h"                // FreeburnChallengeManager
#include "GameSource/Gui/BrnGuiBurnoutSkillsManager.h"                    // BurnoutSkillsManager::GetCurrentSkill
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                         // FileRef::FindComponent
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"               // MovieClipInstance::ResetTimeline
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.h" // AttachToTextFieldComponent
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// BrnGui::PlayerPositionSingleComponent -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (3 ledger functions, DWARF primary file
// GameSource/Gui/Flow/Hud/Components/BrnPlayerPositionSingle.cpp):
//   PlayerPositionSingleComponent::Construct   @0x82413C58
//   PlayerPositionSingleComponent::Prepare     @0x82421D78
//   PlayerPositionSingleComponent::RenderValue @0x82421F78
// plus IsChallengeWow / IsTodaysBestWow (DWARF cpp:868/cpp:889; no standalone X360
// symbols -- recovered from their inlined instances inside RenderValue).
//
// The two "wow" limit tables are read from the XEX .rodata (KAF_CHALLENGE_WOW_LIMITS
// @0x82F25680, KAF_TODAYS_BEST_WOW_LIMITS @0x82F2564C; FLT_MAX entries mean "never
// wow" for that type).

namespace BrnGui
{
namespace
{
    // The value-format selectors RenderValue passes (raw
    // CgsLanguage::LanguageManager::ParameterFormatType integers, per the
    // TextFieldRef house style): 2 = minutes:seconds.hundredths, 11 = integer,
    // 13 = percentage, 14 = money, 15 = auto distance, 17 = small distance.
    const s32 KI_FORMAT_MINS_SECS_HUNDREDTHS = 2;
    const s32 KI_FORMAT_PERCENTAGE           = 13;
    const s32 KI_FORMAT_MONEY                = 14;
    const s32 KI_FORMAT_AUTO_DISTANCE        = 15;

    // The loc-string id type every lookup here uses.
    const s32 KI_STRINGID_TYPE = 9;

}

// DWARF BrnPlayerPositionSingle.h:203..:214.
const char PlayerPositionSingleComponent::macValueName[] = "DistanceText_mc";    // 0x8204BD5C
const char PlayerPositionSingleComponent::macPlayerName[] = "PlayerText_mc";     // 0x8204BD6C
const f32  PlayerPositionSingleComponent::KF_ZERO_FLOAT_TOLERANCE = 0.1f;   // 0x8204BD7C: values below this show as "no value"
const char PlayerPositionSingleComponent::KAC_PLAYER_COLOUR_ANIMATOR_NAME[] = "PlayerColour_anim"; // 0x8204BD80
const char PlayerPositionSingleComponent::KAC_PLAYER_TEXT_COLOUR_ANIMATOR_NAME[] = "TextColour_anim"; // 0x8204BD94

// Both limit tables are plain f32 arrays in DWARF; ARTIST keeps them in .data (0x82F25680 / 0x82F2564C).
f32 PlayerPositionSingleComponent::KAF_CHALLENGE_WOW_LIMITS[24] =
{
    100.0f, 1000.0f, 205920.0f, 88000.0f, 3600.0f, 109120.0f, 1000.0f, 36000.0f,
    100.0f, FLT_MAX, FLT_MAX, 1000.0f, 1000.0f, FLT_MAX,
    FLT_MAX, 100.0f, 1000.0f, 3600.0f, 205920.0f, 205920.0f, 42.0f, 1000.0f,
    FLT_MAX, 1000.0f,
};

f32 PlayerPositionSingleComponent::KAF_TODAYS_BEST_WOW_LIMITS[12] =
{
    3600.0f, 1000.0f, 1000.0f, 88000.0f, 36000.0f, 109120.0f, 1000.0f, 205920.0f,
    FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX,
};

// DWARF cpp:868 -- recovered from the inline instance @0x8242212C.
bool PlayerPositionSingleComponent::IsChallengeWow(s32 leDataType, f32 lfValue) const
{
    if (lfValue <= KAF_CHALLENGE_WOW_LIMITS[leDataType]) { return false; }
    return true;
}

// DWARF cpp:889 -- recovered from the inline instance @0x8242241C.
bool PlayerPositionSingleComponent::IsTodaysBestWow(s32 leSkillType, f32 lfValue) const
{
    if (leSkillType <= 11 && lfValue > KAF_TODAYS_BEST_WOW_LIMITS[leSkillType])
    {
        return true;
    }

    return false;
}

// @ 0x82413C58
void PlayerPositionSingleComponent::Construct(const char* /*lpacName*/,
                                              CgsGui::StateInterface* lpStateInterface,
                                              const char* /*lpacParentName*/)
{
    // The inlined BrnFlaptComponent construct (assert BrnGuiFlaptComponent.h:113,
    // store the interface, drop the clip handle).
    BrnFlaptComponent::Construct(lpStateInterface);

    mePlayerType         = E_PLAYERTYPES_INVISIBLE;
    meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(-1);
    meHeadsetStatus      = E_HEADSETSTATUS_INVISIBLE;
    mePlayerColour       = 0;
    meRevengeStatus      = E_REVENGESTATUS_INVISIBLE;
    meAwardState         = E_AWARDSTATUS_NONE;
    mbValueChanged       = true;
    mpCache              = NULL;

    mpLanguageManager = mpStateInterface->GetLanguageManager();
    CGS_ASSERT_AT(mpLanguageManager, "mpLanguageManager", CGS_ARTIST_FILE, 202);   // cpp:202, non-gating

    // The two colour animators (virtual Construct; the X360 passes no names).
    mPlayerColourAnimator.Construct(NULL, mpStateInterface, NULL);
    mPlayerTextColourAnimator.Construct(NULL, mpStateInterface, NULL);

    mRevenge.SetInvalid();
    mAudio.SetInvalid();
    mName.SetInvalid();
    mValue.SetInvalid();
}

// @ 0x82421D78
void PlayerPositionSingleComponent::Prepare(const char* lacName, const BrnFlapt::FileRef& lFile)
{
    BrnFlaptComponent::Prepare(lacName, lFile, NULL);

    // The two colour animators live under "<row>_PlayerColour_anim" /
    // "<row>_TextColour_anim" (127-char scratch, hard NUL at the end).
    char lacChildName[128];
    CgsCore::SnPrintf(lacChildName, 127, "%s_%s", lacName, KAC_PLAYER_COLOUR_ANIMATOR_NAME);
    lacChildName[127] = 0;
    mPlayerColourAnimator.Prepare(lacChildName, lFile, NULL);

    CgsCore::SnPrintf(lacChildName, 127, "%s_%s", lacName, KAC_PLAYER_TEXT_COLOUR_ANIMATOR_NAME);
    lacChildName[127] = 0;
    mPlayerTextColourAnimator.Prepare(lacChildName, lFile, NULL);

    // The two icons on the row's current frame.
    mRevenge = mAptRef.FindChildMovieClipOnFrame("RevengeIcon_mc");
    mAudio   = mAptRef.FindChildMovieClipOnFrame("AudioIcon_mc");

    // The two text fields (each resolved through its "_mc" wrapper).
    mName  = AttachToTextFieldComponent("PlayerText_txt", macPlayerName,
                                         lacName, lFile);
    mValue = AttachToTextFieldComponent("DistanceText_txt", macValueName,
                                         lacName, lFile);
}

// @ 0x82421F78 -- format mfValue into the value text field, per game mode.
void PlayerPositionSingleComponent::RenderValue()
{
    if (mbValueChanged)
    {
        mbValueChanged = false;

        if (!BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(mpCache->GetGameMode()))
        {
            switch (mpCache->GetGameMode())
            {
            // ARTIST's jump tables (0x82421FF8, 0x82422188, 0x8242245C) and the blocks behind them give the order of the cases.
            case 13:  // hunter/chased: chasers show the label, others "laps done/total"
                if (mpCache->GetCurrentOnlinePlayerTeam(meActiveRaceCarIndex) == 1)
                {
                    mValue.SetLocalisedText("BHR_CHASER", KI_STRINGID_TYPE);
                }
                else
                {
                    char lacDistance[128];
                    CgsCore::SPrintf(lacDistance, 127, "%.f/%d", static_cast<f64>(mfValue),
                                     static_cast<s32>(mpCache->GetCheckpointsInEvent()));
                    lacDistance[127] = 0;
                    mValue.SetText(lacDistance, false);
                }
                break;

            case 12: case 14: case 17:
                mValue.SetLocalisedText(mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                break;

            default:
                if (mfValue < KF_ZERO_FLOAT_TOLERANCE)
                    mValue.ClearText();
                else
                    mValue.SetLocalisedText(mfValue, KI_FORMAT_AUTO_DISTANCE);
                break;
            }
        }
        else
        {
            const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();

            // A live road rule reroutes the row to the today's-best display.
            if (mpCache->GetActiveRoadRule() == 0 && lpChallengeManager->IsStarted())
            {
                if (mfValue >= KF_ZERO_FLOAT_TOLERANCE)
                {
                    if (lpChallengeManager->AreTargetsAvailable() == true)
                    {
                        if (IsChallengeWow(lpChallengeManager->GetCurrentTargetType(), mfValue))
                        {
                            mValue.SetLocalisedText("BURNOUT_PLAYER_LIST_WOW", KI_STRINGID_TYPE);
                        }
                        else
                        {
                            switch (lpChallengeManager->GetCurrentTargetType())
                            {
                            // The order of the cases is the PS3 line table's (:426..:595): with the two plain integer groups apart
                            // (:535 merged there, :589), ARTIST's block 0x82422360 stays where it is.
                            case 2: case 3: case 5: case 19:
                                mValue.SetLocalisedText(mfValue, CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);
                                break;
                            case 0:   // crashes
                                if (mfValue != 1.0f)
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_CRASH_X", KI_STRINGID_TYPE,
                                                            mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                else
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_CRASH", KI_STRINGID_TYPE);
                                break;
                            case 1:   // near misses
                                if (mfValue != 1.0f)
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_MISS_X", KI_STRINGID_TYPE,
                                                            mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                else
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_MISS", KI_STRINGID_TYPE);
                                break;
                            case 6:   // barrel rolls
                                if (mfValue != 1.0f)
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_ROLL_X", KI_STRINGID_TYPE,
                                                            mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                else
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_ROLL", KI_STRINGID_TYPE);
                                break;
                            case 7:
                                mValue.SetLocalisedText("STAT_DEGREES", KI_STRINGID_TYPE,
                                                        mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                break;
                            case 8:   // cars taken down
                                if (mfValue != 1.0f)
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_CARS_X", KI_STRINGID_TYPE,
                                                            mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                else
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_CAR", KI_STRINGID_TYPE);
                                break;
                            case 9:
                                mValue.SetLocalisedText(mfValue, KI_FORMAT_MINS_SECS_HUNDREDTHS);
                                break;
                            case 10:
                                mValue.SetLocalisedText(mfValue, KI_FORMAT_MONEY);
                                break;
                            case 11:
                                mValue.SetLocalisedText(mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                break;
                            case 12:  // burnouts
                                if (mfValue != 1.0f)
                                    mValue.SetLocalisedText("STAT_BURNOUTS", KI_STRINGID_TYPE,
                                                            mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                else
                                    mValue.SetLocalisedText("BURNOUT_SKILLS_BURNOUT", KI_STRINGID_TYPE);
                                break;
                            case 4: case 17:
                            {
                                char lacBuffer[64];
                                mpLanguageManager->FormatSecondsAndHundredsString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacBuffer), mfValue, 64);
                                mValue.SetLocalisedText("STAT_SECONDS", KI_STRINGID_TYPE, 1, lacBuffer, 0);
                                break;
                            }
                            case 13:
                                mValue.SetLocalisedText("BURNOUT_SKILLS_RATING", KI_STRINGID_TYPE,
                                                        mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                break;
                            case 14:
                                mValue.SetLocalisedText(mfValue, KI_FORMAT_PERCENTAGE);
                                break;
                            case 16: case 18: case 20: case 21: case 22: case 23:
                                mValue.SetLocalisedText(mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                                break;
                            default:  // case 15 + out-of-range
                                mValue.ClearText();
                                break;
                            }
                        }
                    }
                }
                else
                {
                    mValue.ClearText();
                }
            }
            else
            {
                if (IsTodaysBestWow(mpCache->GetCurrentSkillzSelected(), mfValue))
                {
                    mValue.SetLocalisedText("BURNOUT_PLAYER_LIST_WOW", KI_STRINGID_TYPE);
                }
                else
                {
                    switch (mpCache->GetCurrentSkillzSelected())
                    {
                    case 3: case 5: case 7:
                        mValue.SetLocalisedText(mfValue, CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);
                        break;
                    case 0:
                    {
                        char lacBuffer[64];
                        mpLanguageManager->FormatSecondsAndHundredsString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacBuffer), mfValue, 64);
                        mValue.SetLocalisedText("STAT_SECONDS", KI_STRINGID_TYPE, 1, lacBuffer, 0);
                        break;
                    }
                    case 1:   // barrel rolls
                        if (mfValue != 1.0f)
                            mValue.SetLocalisedText("BURNOUT_SKILLS_ROLL_X", KI_STRINGID_TYPE,
                                                    mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        else
                            mValue.SetLocalisedText("BURNOUT_SKILLS_ROLL", KI_STRINGID_TYPE);
                        break;
                    case 2:   // burnouts
                        if (mfValue != 1.0f)
                            mValue.SetLocalisedText("STAT_BURNOUTS", KI_STRINGID_TYPE,
                                                    mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        else
                            mValue.SetLocalisedText("BURNOUT_SKILLS_BURNOUT", KI_STRINGID_TYPE);
                        break;
                    case 4:
                        mValue.SetLocalisedText("STAT_DEGREES", KI_STRINGID_TYPE,
                                                mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        break;
                    case 6:   // near misses
                        if (mfValue != 1.0f)
                            mValue.SetLocalisedText("BURNOUT_SKILLS_MISS_X", KI_STRINGID_TYPE,
                                                    mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        else
                            mValue.SetLocalisedText("BURNOUT_SKILLS_MISS", KI_STRINGID_TYPE);
                        break;
                    case 8:
                        mValue.SetLocalisedText("BURNOUT_SKILLS_RATING", KI_STRINGID_TYPE,
                                                mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        break;
                    case 9: case 10:
                        mValue.SetLocalisedText(mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        break;
                    case 11:
                        if (mfValue > KF_ZERO_FLOAT_TOLERANCE)
                        {
                            char lacTotal[128];
                            CgsCore::SPrintf(lacTotal, 127, "%.f", static_cast<f64>(mfValue));
                            lacTotal[127] = 0;
                            mValue.SetLocalisedText("AHEAD_IN_X", KI_STRINGID_TYPE, 1,
                                                    lacTotal, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        }
                        else
                        {
                            mValue.SetLocalisedText("KEEP_TRYING", KI_STRINGID_TYPE);
                        }
                        break;
                    case 12:
                        if (mfValue < KF_ZERO_FLOAT_TOLERANCE)
                            mValue.SetLocalisedText("NO_TIME_SET", KI_STRINGID_TYPE);
                        else
                            mValue.SetLocalisedText(mfValue, KI_FORMAT_MINS_SECS_HUNDREDTHS);
                        break;
                    case 13:
                        if (mfValue < KF_ZERO_FLOAT_TOLERANCE)
                            mValue.SetLocalisedText("NO_RECORD_SET", KI_STRINGID_TYPE);
                        else
                            mValue.SetLocalisedText(mfValue, KI_FORMAT_MONEY);
                        break;
                    default:  // road-rule score types
                        if (mfValue != 1.0f)
                            mValue.SetLocalisedText("BURNOUT_SKILLS_RULE_X", KI_STRINGID_TYPE,
                                                    mfValue, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                        else
                            mValue.SetLocalisedText("BURNOUT_SKILLS_RULE", KI_STRINGID_TYPE);
                        break;
                    }
                }
            }
        }
    }
}
}

// FOLDED FROM BrnPlayerPositionSingle_wN3_01.cpp
// ============================================================================
// GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionSingle_wN3_01.cpp
//
// PlayerPositionSingleComponent::Update -- push one position-table row into a bar: the row
// type (and the name, on a type or race-car change), the colour animator, the headset and
// live-revenge icons, and the value (marking it for RenderValue). Its one caller is
// PlayerPositionTableComponent::DisplayData.
// ============================================================================
#include "GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionSingle.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface::OutputGuiEvent
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiAudioTriggerEvent

namespace BrnGui
{
    // The bar clip's frame labels, indexed by PlayerTypes.
    const char* PlayerPositionSingleComponent::mpacPlayerTypeAnims[E_PLAYERTYPES_COUNT] =
    {
        "Basic", "FBCOff", "FBCNotActive", "FBCInProg", "FBCDone", "FBCTotal", "newPlayer", "invisible",
    };
    // The headset icon labels, indexed by HeadsetStatus.
    const char* PlayerPositionSingleComponent::mpacHeadsetStatusAnims[E_HEADSETSTATUS_COUNT] =
    {
        "invisible", "off", "on", "active",
    };
    // The live-revenge icon labels, indexed by RevengeStatus.
    const char* PlayerPositionSingleComponent::mpacRevengeStatusAnims[E_REVENGESTATUS_COUNT] =
    {
        "markedMan", "up", "down", "invisible",
    };
    // The colour animator frames, indexed by the player colour (EGuiPlayerColours).
    const char* PlayerPositionSingleComponent::KAPC_COLOUR_FRAME_NAMES[12] =
    {
        "Invisible", "Yellow", "Red", "Blue", "Pink", "Green",
        "Orange", "Purple", "Cyan", "White", "Gray", "Black",
    };

    void PlayerPositionSingleComponent::Update(PlayerPositionSingleData* lpPlayerData)
    {
        CGS_ASSERT_AT(lpPlayerData, "lpPlayerData", CGS_ARTIST_FILE, 276);
        CGS_ASSERT_STREAM_AT(lpPlayerData->mePlayerType >= 0, "Player Type is invalid : " << lpPlayerData->mePlayerType << "\n", CGS_ARTIST_FILE, 278);
        CGS_ASSERT_STREAM_AT(lpPlayerData->mePlayerType < E_PLAYERTYPES_COUNT, "Player Type is invalid : " << lpPlayerData->mePlayerType << "\n", CGS_ARTIST_FILE, 279);
        CGS_ASSERT_STREAM_AT(lpPlayerData->meHeadsetStatus >= 0, "Headset Status is invalid : " << lpPlayerData->meHeadsetStatus << "\n", CGS_ARTIST_FILE, 281);
        CGS_ASSERT_STREAM_AT(lpPlayerData->meHeadsetStatus < E_HEADSETSTATUS_COUNT, "Headset Status is invalid : " << lpPlayerData->meHeadsetStatus << "\n", CGS_ARTIST_FILE, 282);
        CGS_ASSERT_STREAM_AT(lpPlayerData->meRevengeStatus >= 0, "Revenge Status is invalid : " << lpPlayerData->meRevengeStatus << "\n", CGS_ARTIST_FILE, 284);
        CGS_ASSERT_STREAM_AT(lpPlayerData->meRevengeStatus < E_REVENGESTATUS_COUNT, "Revenge Status is invalid : " << lpPlayerData->meRevengeStatus << "\n", CGS_ARTIST_FILE, 285);

        if (lpPlayerData->meActiveRaceCarIndex != meActiveRaceCarIndex || lpPlayerData->mePlayerType != mePlayerType)
        {
            mePlayerType         = lpPlayerData->mePlayerType;
            meActiveRaceCarIndex = lpPlayerData->meActiveRaceCarIndex;
            mAptRef.GotoAndPlayLabel(mpacPlayerTypeAnims[mePlayerType]);
            if (mePlayerType == E_PLAYERTYPES_FREEBURN_CHALLENGE_COMPLETE)
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(6, "", "CodeTickboxChallengeAchieved", "");
                mpStateInterface->OutputGuiEvent<GuiAudioTriggerEvent>(lAudioTrigger);
            }
            mName.SetLocalisedText(lpPlayerData->mPlayerName.macName, lpPlayerData->meNameType);
            SetValueChanged();
        }

        if (lpPlayerData->mePlayerColour != mePlayerColour)
        {
            mePlayerColour = lpPlayerData->mePlayerColour;
            mPlayerTextColourAnimator.Run(KAPC_COLOUR_FRAME_NAMES[lpPlayerData->mePlayerColour]);
        }

        if (lpPlayerData->meHeadsetStatus != meHeadsetStatus)
        {
            meHeadsetStatus = lpPlayerData->meHeadsetStatus;
            mAudio.GotoAndPlayLabel(mpacHeadsetStatusAnims[meHeadsetStatus]);
        }

        if (lpPlayerData->meRevengeStatus != meRevengeStatus)
        {
            meRevengeStatus = lpPlayerData->meRevengeStatus;
            mRevenge.GotoAndPlayLabel(mpacRevengeStatusAnims[meRevengeStatus]);
        }

        if (mfValue != lpPlayerData->mfTableValue)
        {
            mfValue        = lpPlayerData->mfTableValue;
            SetValueChanged();
        }
    }
}
