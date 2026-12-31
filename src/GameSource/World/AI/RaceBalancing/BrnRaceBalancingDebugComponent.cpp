
#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingDebugComponent.h"

#include "GameSource/World/AI/BrnAIModule.h"                                      // BrnAI::AIModule (GetAICar / GetAISectionsData)
#include "GameSource/World/AI/BrnAICar.h"                                         // BrnAI::AICar
#include "GameSource/World/AI/BrnAIDebugUtils.h"                                  // rw::RGBA(255, 255, 255, 255) / rw::RGBA(0, 255, 0, 255) / rw::RGBA(255, 0, 0, 255)
#include "GameSource/World/AI/Route/BrnRoute.h"                                   // BrnAI::Route / RouteNode
#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingManager.h"            // BrnAI::RaceBalancingManager / Graph / Route
#include "SharedClasses/AI/AISectionsResourceType.h"                             // BrnAI::AISectionsData / AISection
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // CgsDev::Debug2DImmediateRender
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h" // CgsDev::Debug3DImmediateRender
#include "GameShared/GameClasses/Development/CgsStrStream.h"                       // CgsDev::StrStream
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"                         // CgsCore::KF_MPS_TO_MPH (0x830180B0)
#include "GameSource/World/AI/BrnAIDriver.h"                                      // BrnAI::AIDriver (the forced speed)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT

#include "rw/math/vpu/types.h"                                                    // rw::math::vpu::Vector3
#include "rw/rwcore_structs.h"                                                    // rw::RGBA
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/RaceBalancing/BrnRaceBalancingDebugComponent.cpp"

// BrnAI::RaceBalancingDebugComponent -- the in-game race-balancing (AI rubber-band) debug overlay.
// Reconstructed from the X360 ARTIST build (function addresses cited per method) cross-checked
// against the DecFIGS DWARF (member names / virtual shape) and the recovered dependency headers
// (AIModule / AICar / Route, RaceBalancingManager / Graph / Route, the Debug2D/3D immediate
// renderers, StrStream, AISectionsData).
//
// The X360 source path is "gamesource\unity\../World/AI/RaceBalancing/BrnRaceBalancingDebugComponent.cpp";
// the assert in RenderHUD reproduces that exact path string + line number so the assert text matches.
//
// VMX NOTE: the X360 build vectorises the per-point graph plotting (it keeps the line endpoints as
// packed Vector2s in VMX registers and splices x/y lanes with vperm/vspltw). Those are reconstructed
// here as ordinary scalar/vector C++ -- the geometry, every branch, every assert and every draw call
// is preserved; the literal VMX register shuffles are not (they are pure compiler codegen).


namespace BrnAI
{

namespace
{
    // Packed RGBA8 colours (read off the X360 li/lis/ori immediates; the 2D renderer takes AARRGGBB).
    // K_WHITE (-1), K_BLUE (-16776961, par / ahead line), K_GREEN (-16711936, target / behind
    // line): BrnAIDebugUtils.h (shared with the ResetOnTrack component).
    // K_RED retired (no DWARF name): its 1 use(s) spell rw::RGBA(0, 0, 255, 255), the immediate the u32 constant gave

    // The DWARF lists FindAICar's slot sweep as 0..34 (35 race-car slots).
    const s32 KI_MAX_AI_CARS = 35;

}
}

// The HUD draw loops' text calls go to Debug2DImmediateRender::DrawText(text, x, y, scale, colour),
// X360 0x82824048 (IDA's "MaybeDrawText").


namespace BrnAI
{
// ARTIST AIModule::Construct 0x82794D7C..0x82794D88.
void RaceBalancingDebugComponent::Construct(AIModule* lpAIModule, RaceBalancingManager* lpManager)
{
    mpAIModule = lpAIModule;
    mpRaceBalancingManager = lpManager;
    miCurrentRival = 0;
    mbShowData = true;
}

// ====================================================================================================
// GetName  @0x82767668
// ====================================================================================================
const char* RaceBalancingDebugComponent::GetName() const
{
    return "Race Balancing";
}

// ARTIST vtable 0x820CDF80 shares the GetPath body with AIDebugComponent.
const char* RaceBalancingDebugComponent::GetPath() const
{
    return "AI";
}

// ====================================================================================================
// OnActivate  @0x82767688
// ----------------------------------------------------------------------------------------------------
// Register the two debug-menu controls: the "Show data" master toggle (+0x18) and the "Current rival"
// slider (+0x14), the slider clamped to [0,6] (one entry per opponent slot).
// ====================================================================================================
void RaceBalancingDebugComponent::OnActivate()
{
    RegisterVariable(&mbShowData, "Show data");          // sub_8282D800 -> RegisterVariable(bool*)
    RegisterVariable(&miCurrentRival, "Current rival");  // sub_8282D720 -> RegisterVariable(s32*)
    SetRange(&miCurrentRival, 0, 6);                     // sub_8282F598 -> SetRange(s32*, 0, 6)
}

// ====================================================================================================
// RenderHUD  @0x82796C08
// ----------------------------------------------------------------------------------------------------
// The race-balancing HUD, gated on mbShowData. It draws, for the inspected rival:
//   1. the speed-ratio graph (the AHEAD/BEHIND speed-ratio curves swept across 0..1 race progress);
//   2. the current difficulty %, and (when the car has a valid route) its live completion ratio;
//   3. the race-balancing time graph (the per-checkpoint AHEAD/BEHIND par-time curves vs the live
//      race time marker);
//   4. a stack of textual read-outs (race/route/car status, speeds, speed-matching).
// ====================================================================================================
void RaceBalancingDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (mbShowData)
    {
        char lacBuffer[256];                                                            // DWARF :123
        CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));                     // :124
        const AICar* lpAICar = FindAICar(miCurrentRival);                               // :125
        const rw::RGBA K_AHEAD_COLOUR(0, 255, 0, 255);                                  // :126
        const rw::RGBA K_BEHIND_COLOUR(255, 0, 0, 255);                                 // :127

        const f32 lfFontSize = 16.0f;                                                   // :129
        const f32 lfGraphBaseX = 200.0f;                                                // :130
        const f32 lfGraphBaseY = 180.0f;                                                // :131
        const f32 lfGraphHeight = 100.0f;                                               // :132
        const f32 lfGraphWidth = 150.0f;                                                // :133

        const f32 lfRouteBaseX = 700.0f;                                                // :135
        const f32 lfRouteBaseY = 480.0f;                                                // :136
        const f32 lfRouteHeight = 400.0f;                                               // :137
        const f32 lfRouteWidth = 400.0f;                                                // :138

        // The speed ratios the current rival's graph gives over the race.
        if (miCurrentRival < static_cast<s32>(mpRaceBalancingManager->maRaceBalancingGraphs.GetLength()))
        {
            const RaceBalancingGraph* lpGraph = &mpRaceBalancingManager->maRaceBalancingGraphs[miCurrentRival];   // :143
            const RaceBalancingRoute* lpRoute = &mpRaceBalancingManager->maRaceBalancingRoutes[miCurrentRival];   // :144

            const s32 liSampleCount = 24;                                               // :146
            s32 liSampleIndex;                                                          // :147

            DrawGraphFrame(lpDisplay, Vector2(lfGraphBaseX, lfGraphBaseY), Vector2(lfGraphWidth, lfGraphHeight),
                           "Race completion", "Speed");

            for (liSampleIndex = 0; liSampleIndex < liSampleCount; ++liSampleIndex)
            {
                const f32 lfPrevT = static_cast<f32>(liSampleIndex) / static_cast<f32>(liSampleCount);       // :160
                const f32 lfNextT = static_cast<f32>(liSampleIndex + 1) / static_cast<f32>(liSampleCount);   // :161
                const f32 lfPrevX = lfPrevT * lfGraphWidth;                             // :162
                const f32 lfNextX = lfNextT * lfGraphWidth;                             // :163
                const f32 lfPrevMinY = lpGraph->ComputeSpeedRatio(E_GRAPH_TYPE_BEHIND, lfPrevT) * lfGraphHeight;   // :164
                const f32 lfNextMinY = lpGraph->ComputeSpeedRatio(E_GRAPH_TYPE_BEHIND, lfNextT) * lfGraphHeight;   // :165
                const f32 lfPrevMaxY = lpGraph->ComputeSpeedRatio(E_GRAPH_TYPE_AHEAD, lfPrevT) * lfGraphHeight;    // :166
                const f32 lfNextMaxY = lpGraph->ComputeSpeedRatio(E_GRAPH_TYPE_AHEAD, lfNextT) * lfGraphHeight;    // :167

                lpDisplay->DrawLine(Vector2(lfGraphBaseX + lfPrevX, lfGraphBaseY - lfPrevMinY),
                                    Vector2(lfGraphBaseX + lfNextX, lfGraphBaseY - lfNextMinY), K_BEHIND_COLOUR);
                lpDisplay->DrawLine(Vector2(lfGraphBaseX + lfPrevX, lfGraphBaseY - lfPrevMaxY),
                                    Vector2(lfGraphBaseX + lfNextX, lfGraphBaseY - lfNextMaxY), K_AHEAD_COLOUR);
            }

            lStrStream.Reset();
            lStrStream << "Difficulty: ";
            lStrStream << static_cast<s32>(mpAIModule->GetProgressionRankAsRatio() * 100.0f) << "%";
            lpDisplay->DrawText(lStrStream.GetBuffer(), lfGraphBaseX, lfGraphBaseY + 100.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

            if (lpAICar && lpAICar->HasValidRoute())
            {
                const f32 lfRaceCompletionRatio = lpRoute->ComputeRaceCompletionRatio(  // :188
                    lpAICar->GetNextRouteNode()->GetDistanceToCheckpoint(), mpRaceBalancingManager->miCheckpointCount);

                lpDisplay->DrawLine(Vector2(lfGraphBaseX + lfRaceCompletionRatio * lfGraphWidth, lfGraphBaseY),
                                    Vector2(lfGraphBaseX + lfRaceCompletionRatio * lfGraphWidth, lfGraphBaseY - lfGraphHeight),
                                    rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                lStrStream << static_cast<s32>(lfRaceCompletionRatio * 100.0f) << "%";
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfGraphBaseX + lfRaceCompletionRatio * lfGraphWidth,
                                    lfGraphBaseY - lfGraphHeight - 20.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));
            }
        }
        else
        {
            lpDisplay->DrawText("No graph", lfGraphBaseX, lfGraphBaseY, lfFontSize, rw::RGBA(255, 255, 255, 255));
        }

        // The times the current rival's route gives over the race, and where the car is.
        if (miCurrentRival < static_cast<s32>(mpRaceBalancingManager->maRaceBalancingRoutes.GetLength()))
        {
            const RaceBalancingRoute* lpRoute = &mpRaceBalancingManager->maRaceBalancingRoutes[miCurrentRival];   // :215

            if (lpRoute->IsValid() && lpAICar && lpAICar->HasValidRoute() && lpAICar->GetRouteFindingStyle() == E_ROUTE_FINDING_RACE)
            {
                const AIDriver* lpAIDriver = lpAICar->GetDriver();                      // :222
                const f32 lfRouteScaleX = lfRouteWidth / static_cast<f32>(lpRoute->GetTimeCount() - 1);   // :223
                const f32 lfRouteScaleY = lfRouteHeight / lpRoute->GetTotalTime(E_GRAPH_TYPE_AHEAD);      // :224
                const s32 liNodeIndex = lpAICar->GetNextRouteNodeIndex();               // :225
                const f32 lfY = mpRaceBalancingManager->mfRaceTime * lfRouteScaleY;     // :226
                const f32 lfX = static_cast<f32>(liNodeIndex) * lfRouteScaleX;          // :227
                rw::RGBA lCarColour;                                                    // :228, set where it is used (0x82797924)

                lStrStream.Reset();
                lStrStream << "RACE: Time: " << static_cast<s32>(mpRaceBalancingManager->mfRaceTime) << "s, ";
                lStrStream << "Completion ratio: " << lpRoute->ComputeRaceCompletionRatio(
                    lpAICar->GetNextRouteNode()->GetDistanceToCheckpoint(), mpRaceBalancingManager->miCheckpointCount);
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY + 50.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                lStrStream << "ROUTE: Distance: " << static_cast<s32>(lpRoute->GetDistance()) << "m ";
                lStrStream << ", Checkpoint: " << lpRoute->GetCurrentCheckpointIndex() << "/" << mpRaceBalancingManager->miCheckpointCount;
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY + 70.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

                DrawGraphFrame(lpDisplay, Vector2(lfRouteBaseX, lfRouteBaseY), Vector2(lfRouteWidth, lfRouteHeight), "Distance", "Time");

                CGS_ASSERT_AT(lpAICar->GetRoute()->GetNodeCount() == lpRoute->GetTimeCount(),
                              "lpAICar->GetRoute()->GetNodeCount() == lpRoute->GetTimeCount()", CGS_ARTIST_FILE, 250);

                lStrStream.Reset();
                lStrStream << "CAR STATUS: Speed: " << static_cast<s32>(lpAICar->GetSpeed() * CgsCore::KF_MPS_TO_MPH) << "mph";
                lStrStream << ", Node: " << lpAICar->GetNextRouteNodeIndex() << "/" << lpAICar->GetRoute()->GetNodeCount();
                lStrStream << ", Target times: ";
                lStrStream << static_cast<s32>(lpRoute->GetTime(E_GRAPH_TYPE_BEHIND, lpAICar->GetNextRouteNodeIndex())) << "-";
                lStrStream << static_cast<s32>(lpRoute->GetTime(E_GRAPH_TYPE_AHEAD, lpAICar->GetNextRouteNodeIndex())) << "s";
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY + 90.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                lStrStream << "CAR LOCATION: ";
                lStrStream << static_cast<s32>(lpAICar->GetDistanceAheadOfPlayer()) << "m ";
                lStrStream << " ahead ";
                if (lpAICar->GetDistanceAheadOfPlayer() > KF_IN_FRONT_OF_PLAYER_DISTANCE)
                {
                    lStrStream << "(slow graph), ";
                }
                else
                {
                    lStrStream << "(fast graph), ";
                }
                if (lpAICar->GetState() == E_AI_CAR_STATE_IN_RANGE)
                {
                    lStrStream << "In range, ";
                }
                else
                {
                    lStrStream << "Out of range, ";
                }
                // The member itself: DWARF's RaceBalancingRoute has no accessor for it, and DecFIGS loads it on this line (:284).
                lStrStream << " Taken down " << lpRoute->miTakenDownCount << " times";
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY + 110.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                lStrStream << "SPEEDS: Target: ";
                lStrStream << static_cast<s32>(mpRaceBalancingManager->ComputeTargetSpeed(lpAICar, mpAIModule->GetAISectionsData(), false) * CgsCore::KF_MPS_TO_MPH) << "(";
                lStrStream << static_cast<s32>(mpRaceBalancingManager->ComputeTargetSpeed(E_GRAPH_TYPE_AHEAD, lpAICar, mpAIModule->GetAISectionsData()) * CgsCore::KF_MPS_TO_MPH) << "-";
                lStrStream << static_cast<s32>(mpRaceBalancingManager->ComputeTargetSpeed(E_GRAPH_TYPE_BEHIND, lpAICar, mpAIModule->GetAISectionsData()) * CgsCore::KF_MPS_TO_MPH) << ")mph ";
                lStrStream << ", Par: ";
                lStrStream << static_cast<s32>(mpRaceBalancingManager->ComputeParSpeed(E_GRAPH_TYPE_AHEAD, lpAICar, mpAIModule->GetAISectionsData()) * CgsCore::KF_MPS_TO_MPH) << "-";
                lStrStream << static_cast<s32>(mpRaceBalancingManager->ComputeParSpeed(E_GRAPH_TYPE_BEHIND, lpAICar, mpAIModule->GetAISectionsData()) * CgsCore::KF_MPS_TO_MPH) << "mph ";
                lStrStream << ", Max player: " << static_cast<s32>(lpAICar->GetMaxPlayerSpeed() * CgsCore::KF_MPS_TO_MPH);
                lStrStream << ", Min: " << static_cast<s32>(lpAICar->GetDecentSpeed() * CgsCore::KF_MPS_TO_MPH) << "mph";
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY + 130.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

                if (lpAIDriver && lpAIDriver->UseForcedSpeed())
                {
                    lStrStream.Reset();
                    lStrStream << "SPEED MATCHING: " << static_cast<s32>(lpAIDriver->GetForcedSpeed() * CgsCore::KF_MPS_TO_MPH) << "mph";
                    lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY + 150.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));
                }

                lpDisplay->DrawLine(Vector2(lfRouteBaseX + lfX, lfRouteBaseY), Vector2(lfRouteBaseX + lfX, lfRouteBaseY - lfRouteHeight),
                                    rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawLine(Vector2(lfRouteBaseX, lfRouteBaseY - lfY), Vector2(lfRouteBaseX + lfRouteWidth, lfRouteBaseY - lfY),
                                    rw::RGBA(255, 255, 255, 255));
                lCarColour = rw::RGBA(0, 0, 255, 255);
                lpDisplay->DrawCircle(Vector2(lfRouteBaseX + lfX, lfRouteBaseY - lfY), 3.0f, 8, lCarColour);

                if (lpRoute->GetTimeCount() > 0)
                {
                    f32 lfPrevAheadTime = lpRoute->GetTime(E_GRAPH_TYPE_AHEAD, 0);      // :326
                    f32 lfPrevBehindTime = lpRoute->GetTime(E_GRAPH_TYPE_BEHIND, 0);    // :327

                    Vector2 lAheadPos0 = rw::math::vpu::GetVector2_Zero();              // :329
                    Vector2 lAheadPos1 = rw::math::vpu::GetVector2_Zero();              // :330
                    Vector2 lBehindPos0 = rw::math::vpu::GetVector2_Zero();             // :331
                    Vector2 lBehindPos1 = rw::math::vpu::GetVector2_Zero();             // :332

                    for (s32 liTimeIndex = 1; liTimeIndex < lpRoute->GetTimeCount(); ++liTimeIndex)
                    {
                        const f32 lfAheadTime = lpRoute->GetTime(E_GRAPH_TYPE_AHEAD, liTimeIndex);     // :337
                        const f32 lfBehindTime = lpRoute->GetTime(E_GRAPH_TYPE_BEHIND, liTimeIndex);   // :338

                        lAheadPos0 = Vector2(lfRouteBaseX + static_cast<f32>(liTimeIndex - 1) * lfRouteScaleX, lfRouteBaseY - lfPrevAheadTime * lfRouteScaleY);
                        lAheadPos1 = Vector2(lfRouteBaseX + static_cast<f32>(liTimeIndex) * lfRouteScaleX, lfRouteBaseY - lfAheadTime * lfRouteScaleY);
                        lBehindPos0 = Vector2(lfRouteBaseX + static_cast<f32>(liTimeIndex - 1) * lfRouteScaleX, lfRouteBaseY - lfPrevBehindTime * lfRouteScaleY);
                        lBehindPos1 = Vector2(lfRouteBaseX + static_cast<f32>(liTimeIndex) * lfRouteScaleX, lfRouteBaseY - lfBehindTime * lfRouteScaleY);

                        lpDisplay->DrawLine(lAheadPos0, lAheadPos1, K_AHEAD_COLOUR);
                        lpDisplay->DrawLine(lBehindPos0, lBehindPos1, K_BEHIND_COLOUR);

                        lfPrevAheadTime = lfAheadTime;
                        lfPrevBehindTime = lfBehindTime;

                        // Label the first, the middle and the last sample.
                        if (liTimeIndex == 1 || liTimeIndex == lpRoute->GetTimeCount() / 2 || liTimeIndex == lpRoute->GetTimeCount() - 1)
                        {
                            lStrStream.Reset();
                            lStrStream << static_cast<s32>(lpRoute->GetTime(E_GRAPH_TYPE_AHEAD, liTimeIndex)) << "s";
                            lpDisplay->DrawText(lStrStream.GetBuffer(), lAheadPos0.X(), lAheadPos0.Y() - 24.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));

                            lStrStream.Reset();
                            lStrStream << static_cast<s32>(lpRoute->GetTime(E_GRAPH_TYPE_BEHIND, liTimeIndex)) << "s";
                            lpDisplay->DrawText(lStrStream.GetBuffer(), lBehindPos0.X(), lBehindPos0.Y() + 8.0f, lfFontSize, rw::RGBA(255, 255, 255, 255));
                        }
                    }
                }
            }
            else
            {
                CgsDev::SimpleStrStream lStrStream;                                     // :369

                // ARTIST reads the style without testing the car it may have failed on (0x82797CF8).
                if (lpAICar->GetRouteFindingStyle() != E_ROUTE_FINDING_RACE)
                {
                    lStrStream << "Not in race";
                }
                else
                {
                    lStrStream << "Invalid balancing route";
                }
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfRouteBaseX, lfRouteBaseY, 20.0f, rw::RGBA(255, 255, 255, 255));
            }
        }
        else
        {
            lpDisplay->DrawText("No balancing route", lfRouteBaseX, lfRouteBaseY, 20.0f, rw::RGBA(255, 255, 255, 255));
        }
    }
}

// ====================================================================================================
// RenderWorld  @0x82774750
// ----------------------------------------------------------------------------------------------------
// When the overlay is on, draw a red marker sphere 2 units above the inspected rival's car.
// ====================================================================================================
void RaceBalancingDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    if (!mbShowData)
    {
        return;
    }

    const AICar* lpAICar = FindAICar(miCurrentRival);
    if (lpAICar == 0)
    {
        return;
    }

    // ARTIST passes 0xFF0000FF. rw::RGBA packs (alpha<<24)|(blue<<16)|(green<<8)|red, so this is
    // the same packed value for red (255,0,0,255).
    // The marker is raised by a vector add at 0x827747D4 (2.0f at 0x820C41F4).
    lpDisplay->DrawSphere(lpAICar->GetPosition() + Vector3(0.0f, 2.0f, 0.0f),
                         1.0f /* flt_82001C98 */, rw::RGBA(255, 0, 0, 255));
}

// ====================================================================================================
// DrawGraphFrame  @0x827747F8
// ----------------------------------------------------------------------------------------------------
// Draw a labelled graph frame: the X axis (origin -> origin+(width,0)), the Y axis (origin ->
// origin-(0,height), screen-y grows downward), the plot-area background, then the two axis-name
// labels offset from the origin.
// ====================================================================================================
void RaceBalancingDebugComponent::DrawGraphFrame(CgsDev::Debug2DImmediateRender* lpDisplay, Vector2 lPosition, Vector2 lSize,
                                                 const char* lpcXAxisLabel, const char* lpcYAxisLabel)
{
    // The conversions to f32 are read in place from the stack slot in ARTIST (from 0x827747F8): VecFloat::GetFloat.
    lpDisplay->DrawLine(lPosition, Vector2(lPosition.X() + lSize.X(), lPosition.Y()), rw::RGBA(255, 255, 255, 255));
    lpDisplay->DrawLine(lPosition, Vector2(lPosition.X(), lPosition.Y() - lSize.Y()), rw::RGBA(255, 255, 255, 255));
    lpDisplay->DrawBox(lPosition.X(), lPosition.Y(), (lPosition.X() + lSize.X()).GetFloat(), (lPosition.Y() - lSize.Y()).GetFloat(),
                       rw::RGBA(255, 255, 255, 64));

    // The labels: 50.0f (0x820C4244), 10.0f (0x820C4150) and 100.0f (0x820C3FAC) from the origin, size 16.0f (0x82004000).
    lpDisplay->DrawText(lpcXAxisLabel, (lPosition.X() + 50.0f).GetFloat(), (lPosition.Y() + 10.0f).GetFloat(), 16.0f, rw::RGBA(255, 255, 255, 255));
    lpDisplay->DrawText(lpcYAxisLabel, (lPosition.X() - 50.0f).GetFloat(), (lPosition.Y() - 100.0f).GetFloat(), 16.0f, rw::RGBA(255, 255, 255, 255));
}

// ====================================================================================================
// FindAICar  @0x827676F8
// ----------------------------------------------------------------------------------------------------
// Walk the AI car slots looking for the rival selected by miCurrentRival (0x82767750).
// Skips the player car and any car whose opponent index is -1 (none assigned). Returns null when no
// slot matches. The X360 sweeps indices 0..34.
// ====================================================================================================
const AICar* RaceBalancingDebugComponent::FindAICar(s32 /*liOpponentIndex*/) const
{
    for (s32 liAICarIndex = 0; liAICarIndex < KI_MAX_AI_CARS; ++liAICarIndex)
    {
        const AICar* lpCurrentAICar = mpAIModule->GetAICar(static_cast<EGlobalRaceCarIndex>(liAICarIndex));

        // A slot is a candidate only if it has an opponent index AND is not the player car.
        if (lpCurrentAICar->IsOpponent() && lpCurrentAICar->GetOpponentIndex() == miCurrentRival)
        {
            return lpCurrentAICar;
        }
    }

    return 0;
}

}

#undef CGS_ARTIST_FILE
