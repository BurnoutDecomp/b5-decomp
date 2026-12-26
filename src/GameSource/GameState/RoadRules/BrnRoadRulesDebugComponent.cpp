// b5-decomp/src/GameSource/GameState/RoadRules/BrnRoadRulesDebugComponent.cpp
//
// BrnGameState::RoadRulesDebugComponent: the road-rules debug menu (two render toggles and three
// cheats) and its HUD overlay (the current road + time-rule clock, and a Par / Player / Net
// score table over every challenge road).
//
// Console bodies: DecreaseCurrentTimeCallback, DecreaseCurrentStuntTimeCallback,
// AddCrashScoreCallback, OnActivate, RenderHUD. The rest has no body of its own on the console:
//   Construct                  inlined into RoadRulesManager::Construct
//   DecreaseCurrentTime & co.  inlined into their static callbacks
//   GetName / GetPath          vtable slots that point at shared identical bodies
//   RenderWorld                vtable slot that points at the shared empty body

#include "GameSource/GameState/RoadRules/BrnRoadRulesDebugComponent.h"

#include "GameSource/GameState/RoadRules/BrnRoadRulesManager.h"                              // RoadRulesManager (friend access)
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"                       // StreetManager, KI_MAX_CHALLENGES
#include "GameSource/GameState/StreetData/BrnChallengeHighScoreEntry.h"                      // ChallengeHighScoreEntry (Net column)
#include "SharedClasses/StreetData/BrnStreetData.h"                                          // StreetData / Road
#include "SharedClasses/StreetData/BrnChallengeData.h"                                       // ChallengeData / ChallengeParScoresEntry
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // Debug2DImmediateRender::DrawText
#include "GameShared/GameClasses/Development/CgsStrStream.h"                                 // StrStream / SimpleStrStream

namespace BrnGameState
{
    // ---- HUD layout constants (read-only data, values dumped from the image) --------------
    const f32 RoadRulesDebugComponent::KF_PAR_SCORES_X    = 250.0f;
    const f32 RoadRulesDebugComponent::KF_PLAYER_SCORES_X = 300.0f;
    const f32 RoadRulesDebugComponent::KF_NET_SCORES_X    = 350.0f;
    const f32 RoadRulesDebugComponent::KF_SCORES_Y        =  50.0f;   // 0x8202139C, before the road name column
    const f32 RoadRulesDebugComponent::KF_ROAD_NAME_X     = 100.0f;   // 0x820213A0

    // Inlined into RoadRulesManager::Construct: the back-pointer store to +0x0C, both toggle
    // bytes cleared, then the base Register(). The base Construct() is not called.
    void RoadRulesDebugComponent::Construct(RoadRulesManager* lpRoadRulesManager)
    {
        mpRoadRulesManager = lpRoadRulesManager;
        mbRenderInfo       = false;
        mbRenderTimes      = false;

        Register();
    }

    // The vtable's GetName slot is a body shared with the network road-rules debug component.
    const char* RoadRulesDebugComponent::GetName() const
    {
        return "Road Rules";
    }

    // The vtable's GetPath slot is the shared "Gameplay" body.
    const char* RoadRulesDebugComponent::GetPath() const
    {
        return "Gameplay";
    }

    // The vtable's RenderWorld slot is the shared empty body.
    void RoadRulesDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpRender)
    {
        (void)lpRender;
    }

    // Knock 10 s off the time-rule clock, only while it reads more than 10 s. `fcmpu` + `blelr`
    // returns when the clock is <= 10 or unordered, i.e. it subtracts only when mfTime > 10.
    void RoadRulesDebugComponent::DecreaseCurrentTime()
    {
        if (mpRoadRulesManager->mfTime > 10.0f)
        {
            mpRoadRulesManager->mfTime -= 10.0f;
        }
    }

    // The same for the stunt clock.
    void RoadRulesDebugComponent::DecreaseCurrentStuntTime()
    {
        if (mpRoadRulesManager->mfStuntTime > 10.0f)
        {
            mpRoadRulesManager->mfStuntTime -= 10.0f;
        }
    }

    // Add 100 to the showtime score.
    void RoadRulesDebugComponent::AddCrashScore()
    {
        mpRoadRulesManager->miCrashScore += 100;
    }

    // The menu hands back the user-data registered in OnActivate, which is this component.
    void RoadRulesDebugComponent::DecreaseCurrentTimeCallback(void* lpData)
    {
        static_cast<RoadRulesDebugComponent*>(lpData)->DecreaseCurrentTime();
    }

    void RoadRulesDebugComponent::DecreaseCurrentStuntTimeCallback(void* lpData)
    {
        static_cast<RoadRulesDebugComponent*>(lpData)->DecreaseCurrentStuntTime();
    }

    void RoadRulesDebugComponent::AddCrashScoreCallback(void* lpData)
    {
        static_cast<RoadRulesDebugComponent*>(lpData)->AddCrashScore();
    }

    void RoadRulesDebugComponent::OnActivate()
    {
        RegisterVariable(&mbRenderInfo,  "Render info");
        RegisterVariable(&mbRenderTimes, "Render times");

        RegisterFunction(&RoadRulesDebugComponent::DecreaseCurrentTimeCallback,      this, "Decrease current time");
        RegisterFunction(&RoadRulesDebugComponent::DecreaseCurrentStuntTimeCallback, this, "Decrease current stunt time");
        RegisterFunction(&RoadRulesDebugComponent::AddCrashScoreCallback,            this, "Add crash score");
    }

    // Two independent panels.
    //
    // mbRenderInfo: the current road's debug name ("Invalid" with no current road) and, while a
    // time rule runs, "Road Rule TIME: <mfTime>s". Built in a StrStream over a 1 KB stack buffer.
    //
    // mbRenderTimes: a header row and one row per challenge road (all 64 slots; the inlined
    // StreetData accessors assert if a slot runs past the loaded road count). Each cell is built in
    // a SimpleStrStream constructed per row and Reset() between cells. The integer cells go
    // through the stream's own int formatting (decimal, or hex in the stream's hex modes).
    //
    // The Net cell prints liParScore, which holds the Par score when the Par cell was valid and
    // 0x7FFFFFFF otherwise: the console reads the Net entry's score and leaves it unused.
    void RoadRulesDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        if (mbRenderInfo)
        {
            char              lacBuffer[1024];
            CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));
            const char*       lpLastRoadName = "Invalid";
            const f32         KF_HUD_X_POS     = 50.0f;   // DWARF :135, 0x820138DC
            const f32         KF_HUD_TEXT_SIZE = 30.0f;   // DWARF :136, 0x82022E4C

            if (mpRoadRulesManager->miLastRoadIndex != BrnStreetData::KI_INVALID_ROAD_INDEX)
            {
                lpLastRoadName = mpRoadRulesManager->mpStreetManager->GetRoad(mpRoadRulesManager->miLastRoadIndex)->GetDebugName();
            }

            lStrStream << lpLastRoadName << " \n";
            lpDisplay->DrawText(lStrStream.GetBuffer(), KF_HUD_X_POS, 32.0f, KF_HUD_TEXT_SIZE, rw::RGBA(200, 255, 255, 255));
            lStrStream.Reset();

            if (mpRoadRulesManager->maiChallengeRoadIndex[BrnStreetData::E_SCORE_TYPE_TIME] != BrnStreetData::KI_INVALID_ROAD_INDEX)
            {
                lStrStream << "Road Rule TIME: " << mpRoadRulesManager->mfTime << "s \n";
                lpDisplay->DrawText(lStrStream.GetBuffer(), KF_HUD_X_POS, 96.0f, KF_HUD_TEXT_SIZE, rw::RGBA(255, 200, 255, 255));
                lStrStream.Reset();
            }
        }

        if (mbRenderTimes)
        {
            lpDisplay->DrawText("Par",    KF_PAR_SCORES_X,    KF_SCORES_Y, 20.0f, rw::RGBA(255, 255, 255, 255));
            lpDisplay->DrawText("Player", KF_PLAYER_SCORES_X, KF_SCORES_Y, 20.0f, rw::RGBA(255, 255, 255, 255));
            lpDisplay->DrawText("Net",    KF_NET_SCORES_X,    KF_SCORES_Y, 20.0f, rw::RGBA(255, 255, 255, 255));

            for (s32 liRoadIndex = 0; liRoadIndex < KI_MAX_CHALLENGES; ++liRoadIndex)
            {
                // DWARF BrnRoadRulesDebugComponent.cpp:175..:188.
                CgsDev::SimpleStrStream             lStrStream;
                const BrnStreetData::ChallengeData* lpParScore =
                    mpRoadRulesManager->mpStreetManager->GetStreetData()->GetChallengeParScore(liRoadIndex);
                const BrnStreetData::ChallengeData* lpPlayerScore =
                    mpRoadRulesManager->mpStreetManager->GetPlayerChallengeData(liRoadIndex);
                const BrnStreetData::ChallengeData* lpNetScore =
                    mpRoadRulesManager->mpStreetManager->GetNetChallengeData(liRoadIndex);
                const f32 lfFontSize = 14.0f;   // 0x820271DC
                const f32 lfTextY    = KF_SCORES_Y + static_cast<f32>(liRoadIndex + 2) * lfFontSize;
                s32       liParScore    = 0x7FFFFFFF;   // 0x82335644 / 0x82335650
                s32       liPlayerScore = 0x7FFFFFFF;
                s32       liNetScore    = 0x7FFFFFFF;
                rw::RGBA  lParColour(255, 255, 255, 255);
                rw::RGBA  lPlayerColour(255, 255, 255, 255);
                rw::RGBA  lNetColour(255, 255, 255, 255);

                lStrStream << mpRoadRulesManager->mpStreetManager->GetStreetData()->GetRoad(liRoadIndex)->GetDebugName();
                lpDisplay->DrawText(lStrStream.GetBuffer(), KF_ROAD_NAME_X, lfTextY, lfFontSize, rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                if (lpParScore->ContainsData(BrnStreetData::E_SCORE_TYPE_TIME))
                {
                    liParScore = lpParScore->GetScore(BrnStreetData::E_SCORE_TYPE_TIME);
                    lStrStream << liParScore;
                    lpDisplay->DrawText(lStrStream.GetBuffer(), KF_PAR_SCORES_X, lfTextY, lfFontSize, lParColour);
                }

                lStrStream.Reset();
                if (lpPlayerScore->ContainsData(BrnStreetData::E_SCORE_TYPE_TIME))
                {
                    liPlayerScore = lpPlayerScore->GetScore(BrnStreetData::E_SCORE_TYPE_TIME);
                    lStrStream << liPlayerScore;
                    lpDisplay->DrawText(lStrStream.GetBuffer(), KF_PLAYER_SCORES_X, lfTextY, lfFontSize, lPlayerColour);
                }

                // The online row prints the par score, not its own (0x823358FC / 0x82335920 `mr r5, r27`).
                lStrStream.Reset();
                if (lpNetScore->ContainsData(BrnStreetData::E_SCORE_TYPE_TIME))
                {
                    liNetScore = lpNetScore->GetScore(BrnStreetData::E_SCORE_TYPE_TIME);
                    (void)liNetScore;
                    lStrStream << liParScore;
                    lpDisplay->DrawText(lStrStream.GetBuffer(), KF_NET_SCORES_X, lfTextY, lfFontSize, lNetColour);
                }
            }
        }
    }
}
