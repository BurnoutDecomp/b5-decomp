
#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackDebugComponent.h"

#include "GameSource/BurnoutConstants.h"
#include "GameSource/World/AI/BrnAICar.h"
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "GameSource/World/AI/BrnAIDebugUtils.h"     // rw::RGBA(255, 255, 255, 255) / rw::RGBA(0, 255, 0, 255) / rw::RGBA(255, 0, 0, 255)
#include "GameSource/World/AI/BrnHNGTest.h"
#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackManager.h"
#include "SharedClasses/AI/AISectionsResourceType.h"
#include "GameSource/World/AI/BrnAIPortal.h"
#include "GameSource/Math/BrnMathUtils.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS / KF_MPS_TO_MPH (ARTIST 0x82F31928 / 0x830180B0)

#include <math.h>

namespace BrnAI
{

// DWARF names it; writable, in ARTIST's .data at 0x82F30278.
static const char* KAPC_RESET_TYPE_NAMES[E_RESET_TYPE_COUNT] =
{
    "Invalid",
    "Standard",
    "BehindPlayer",
    "BehindPlayerRoadRage",
    "AheadPlayerOnComing",
    "FromTurningsRoadRage",
    "BehindPlayerRaceStart",
    "AwayFromPlayer",
};

namespace
{
    // K_WHITE / K_GREEN / K_BLUE: BrnAIDebugUtils.h (shared with the RaceBalancing component).
    // K_CYAN retired (no DWARF name): its 3 use(s) spell rw::RGBA(255, 255, 0, 255), the immediate the u32 constant gave

    // (RenderColour retired: the colours are rw::RGBA already, so they pass
    //  straight to the renderer; no DWARF name, no ARTIST body.)
}

// The two fixed rings and counters are initialized in this order by the inlined X360
// component constructor at 0x82791C80..0x82791CF4.
void ResetOnTrackDebugComponent::Construct(ResetOnTrackManager* lpResetOnTrackManager)
{
    // ARTIST 0x82791CA0..0x82791CBC clears the flags before setting the owner and rings.
    mbShowPlayerInfoOnly = false;
    mbShowResetInfo = false;
    mbShowCurrentInfo = false;
    mbShowHngTestInfo = false;
    mbContinousResetOnTrack = false;
    mbIncrementResetSpeed = false;
    mbUseHardcodedResetPosition = false;
    mpResetOnTrackManager = lpResetOnTrackManager;
    mResetRingBuffer.Construct();
    mHngTestRingBuffer.Construct();
    miLastHngTestCount = 0;
    miFrameCount = 0;
    miContinuousResetFrameSkip = 60;
}

const char* ResetOnTrackDebugComponent::GetName() const
{
    return "Reset On Track";
}

const char* ResetOnTrackDebugComponent::GetPath() const
{
    return "AI";
}

// ARTIST 0x82790E00. Registration order and labels are the direct call sequence in the
// X360 assembly; no range or callback setup follows the nine entries.
void ResetOnTrackDebugComponent::OnActivate()
{
    RegisterFunction(&ResetOnTrackDebugComponent::ResetPlayerCarOnTrackCallback,
                     this,
                     "Reset player car on track");
    RegisterVariable(&mbShowResetInfo, "Show reset info");
    RegisterVariable(&mbShowCurrentInfo, "Show current info");
    RegisterVariable(&mbShowPlayerInfoOnly, "Show player info only");
    RegisterVariable(&mbShowHngTestInfo, "Show line test info");
    RegisterVariable(&mbContinousResetOnTrack, "Continuous reset on track");
    RegisterVariable(&miContinuousResetFrameSkip, "Continuous reset frame skip");
    RegisterVariable(&mbUseHardcodedResetPosition, "Use hardcoded reset position");
    RegisterVariable(&mbIncrementResetSpeed, "Increment reset speed");
}

// ARTIST 0x827867E8. The modulo tripwire is the console's division-by-zero fault for a
// zero divisor (and separately signed overflow). Negative nonzero skips remain valid.
void ResetOnTrackDebugComponent::Update()
{
    if (mbContinousResetOnTrack)
    {
        if ((miFrameCount % miContinuousResetFrameSkip) == 0)
        {
            AIModuleIO::ResetOnTrackRequest lRequest;
            lRequest.Construct(mpResetOnTrackManager->mePlayerGlobalRaceCarIndex,
                               CgsCore::KF_MPH_TO_MPS * 100.0f,
                               0.0f,
                               E_RESET_TYPE_STANDARD);
            mpResetOnTrackManager->PushResetOnTrackRequest(&lRequest);
        }
    }

    miFrameCount = static_cast<s32>(static_cast<u32>(miFrameCount) + 1u);
}

void ResetOnTrackDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (mbShowCurrentInfo)   // PS3 :172
    {
        char lacBuffer[512];                                      // DWARF :174
        CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));   // DWARF :175
        const AICar* lpPlayerCar = mpResetOnTrackManager->GetAICar(mpResetOnTrackManager->mePlayerGlobalRaceCarIndex);   // DWARF :176

        lStrStream << "Reset on track section: " << static_cast<s32>(lpPlayerCar->GetResetOnTrackSectionIndex());   // PS3 :178
        lStrStream << ", Recent resets: " << mpResetOnTrackManager->mRecentResets.GetLength();                  // PS3 :179

        if (!lpPlayerCar->IsDrivenByPlayer())   // PS3 :180
        {
            lStrStream << ", AI Driven";
        }

        lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 50.0f, 12.0f, rw::RGBA(255, 255, 255, 255));   // PS3 :185, 0x820C4244, 0x82013FB0
    }

    if (mbShowResetInfo)   // PS3 :188
    {
        s32 liIndex;           // DWARF :190
        s32 liLineIndex = 0;   // DWARF :191

        for (liIndex = 0; liIndex < mResetRingBuffer.GetLength(); liIndex++)   // PS3 :193
        {
            const ResetEntry* lpResetEntry = &mResetRingBuffer[liIndex];   // DWARF :195
            bool lbIsPlayer = lpResetEntry->mRequest.GetGlobalRaceCarIndex() == mpResetOnTrackManager->mePlayerGlobalRaceCarIndex;   // DWARF :196

            if (lbIsPlayer || !mbShowPlayerInfoOnly)   // PS3 :198
            {
                char lacBuffer[512];                                          // DWARF :200
                CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));   // DWARF :201
                rw::RGBA lTextColour;                                         // DWARF :202

                if (lbIsPlayer)   // PS3 :204
                {
                    lTextColour = rw::RGBA(255, 255, 255, 255);
                }
                else
                {
                    lTextColour = rw::RGBA(255, 255, 0, 255);
                }

                lStrStream << "Car " << static_cast<s32>(lpResetEntry->mRequest.GetGlobalRaceCarIndex());                        // PS3 :213
                lStrStream << ", " << KAPC_RESET_TYPE_NAMES[lpResetEntry->mRequest.GetResetType()];                              // PS3 :214
                lStrStream << ", " << static_cast<s32>(lpResetEntry->mRequest.GetResetDistance()) << "m";                        // PS3 :215
                lStrStream << ", " << static_cast<s32>(lpResetEntry->mResult.GetResetSpeed() * CgsCore::KF_MPS_TO_MPH) << " mph";   // PS3 :216

                if (lpResetEntry->miHngTestCount > 1)   // PS3 :218
                {
                    lStrStream << ", " << lpResetEntry->miHngTestCount << " HNG tests";
                }

                if (!lpResetEntry->mbHasDriver)   // PS3 :223
                {
                    lStrStream << ", No driver";
                }

                lStrStream << ", " << static_cast<s32>(lpResetEntry->mfDistanceToPlayer) << "m from player";   // PS3 :228

                if (lpResetEntry->mResult.GetState() == AIModuleIO::ResetOnTrackResult::E_STATE_SUCCESS)   // PS3 :230
                {
                    lStrStream << ", Success";   // PS3 :232
                }
                else if (lpResetEntry->mResult.GetState() == AIModuleIO::ResetOnTrackResult::E_STATE_FAILURE)   // PS3 :234
                {
                    lStrStream << ", Failure";   // PS3 :236
                }

                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 100.0f + static_cast<f32>(liLineIndex) * 14.0f, 12.0f, lTextColour);   // PS3 :239; 0x820C4244, 0x820C3FAC, 0x820271DC, 0x82013FB0
                liLineIndex++;   // PS3 :240
            }
        }
    }
}

void ResetOnTrackDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    if (mbShowHngTestInfo)   // PS3 :257
    {
        s32                 liEntryIndex;           // DWARF :259
        EGlobalRaceCarIndex leGlobalRaceCarIndex;   // DWARF :260

        for (leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0; leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++leGlobalRaceCarIndex)   // PS3 :263
        {
            const AICar* lpAICar = mpResetOnTrackManager->GetAICar(leGlobalRaceCarIndex);   // DWARF :265

            if (lpAICar->IsPlayerCar() || !mbShowPlayerInfoOnly)   // PS3 :267
            {
                if (lpAICar->meCarState == E_AI_CAR_STATE_IN_RANGE)   // PS3 :269
                {
                    f32              lfLookAheadDistance = 60.0f * CgsCore::KF_MPH_TO_MPS + ResetOnTrackManager::KF_LOOK_AHEAD_MIN_DISTANCE;   // DWARF :271; 0x820C4158, 0x82F31928, 0x820C4250 (loaded in the loop: a named constant)
                    Vector2          lPosition2D         = BrnMath::Flatten(lpAICar->GetPosition());
                    Vector2          lDirection2D        = BrnMath::Flatten(lpAICar->GetDirection());   // no build reads it
                    Vector3          lAheadPoint         = lpAICar->GetPosition() + lpAICar->GetDirection() * lfLookAheadDistance;
                    Vector2          lAheadPoint2D       = BrnMath::Flatten(lAheadPoint);
                    const AISection* lpCurrentAISection  = mpResetOnTrackManager->mpAISectionData->GetAISection(lpAICar->GetResetOnTrackSectionIndex());   // DWARF :276
                    rw::RGBA         lLineColour         = rw::RGBA(0, 255, 0, 255);   // DWARF :277

                    if (LineTestSectionHNG(lpCurrentAISection, lPosition2D, lAheadPoint2D))   // PS3 :279
                    {
                        lLineColour = rw::RGBA(255, 0, 0, 255);
                    }
                    else if (lpAICar->GetDriver() != 0)   // PS3 :289
                    {
                        if (LineTestTrafficHNG(lpAICar->GetDriver()->GetNearbyVehicles(), lPosition2D, lAheadPoint2D))   // PS3 :292
                        {
                            lLineColour = rw::RGBA(255, 255, 0, 255);
                        }
                    }

                    lpDisplay->DrawLine(lpAICar->GetPosition(), lAheadPoint, lLineColour);   // PS3 :299
                }
            }
        }

        for (liEntryIndex = 0; liEntryIndex < mHngTestRingBuffer.GetLength(); liEntryIndex++)   // PS3 :305
        {
            const HngTestEntry* lpHngTestEntry = &mHngTestRingBuffer[liEntryIndex];   // DWARF :307
            rw::RGBA            lColour        = rw::RGBA(0, 255, 0, 255);            // DWARF :308

            if (lpHngTestEntry->mbHit)   // PS3 :309
            {
                lColour = rw::RGBA(255, 0, 0, 255);
            }

            lpDisplay->DrawLine(lpHngTestEntry->mStartPosition, lpHngTestEntry->mEndPosition, lColour);   // PS3 :314
        }
    }

    if (mbShowCurrentInfo)   // PS3 :318
    {
        DrawResetOnTrackAISection(lpDisplay);   // PS3 :320
    }
}

// ARTIST's PushResetInfo body begins at 0x82778B30 (the export omits this body). The
// request filter, angle/distance calculations, snapshot fields, and counter reset are
// recovered from its raw assembly. The angle is reported in degrees.
void ResetOnTrackDebugComponent::PushResetInfo(
    const AIModuleIO::ResetOnTrackRequest* lpRequest,
    const AIModuleIO::ResetOnTrackResult* lpResult)
{
    if (lpRequest->GetGlobalRaceCarIndex() == mpResetOnTrackManager->mePlayerGlobalRaceCarIndex || !mbShowPlayerInfoOnly)
    {
        ResetEntry lResetEntry;                                                                                        // :338
        const AICar* lpAICar = mpResetOnTrackManager->GetAICar(lpRequest->GetGlobalRaceCarIndex());                    // :339
        const AICar* lpPlayerCar = mpResetOnTrackManager->GetAICar(mpResetOnTrackManager->mePlayerGlobalRaceCarIndex); // :340
        Vector3 lCarDirection = lpAICar->GetDirection();                                                               // :341

        lResetEntry.mRequest = *lpRequest;
        lResetEntry.mResult = *lpResult;
        lResetEntry.mfAngle = rw::math::vpu::AngleBetweenVectors(lCarDirection, lpResult->GetResetDirection()) * rw::math::fpu::RADIANS_TO_DEGREES;   // 0x820C3B48
        lResetEntry.miHngTestCount = miLastHngTestCount;
        lResetEntry.mbHasDriver = lpAICar->GetState() == E_AI_CAR_STATE_IN_RANGE;
        lResetEntry.mfDistanceToPlayer = rw::math::vpu::Magnitude(lpPlayerCar->GetPosition() - lpResult->GetResetPosition());
        mResetRingBuffer.Push(&lResetEntry);
    }

    miLastHngTestCount = 0;
}

// ARTIST 0x82778D68. The function receives XZ-plane Vector2 endpoints, uses car zero's
// current height for both stored Vector3s, pushes the HNG history entry, then increments
// the count attached to the next accepted reset.
void ResetOnTrackDebugComponent::PushHngTestInfo(
    const Vector2 lStartPosition, const Vector2 lEndPosition, bool lbHit)
{
    HngTestEntry lHngTestEntry;
    const f32 lPositionY =
        mpResetOnTrackManager->GetAICar(E_GLOBAL_RACE_CAR_INDEX_0)->GetPosition().GetY();

    lHngTestEntry.mStartPosition = Vector3(lStartPosition.GetX(), lPositionY, lStartPosition.GetY());
    lHngTestEntry.mEndPosition = Vector3(lEndPosition.GetX(), lPositionY, lEndPosition.GetY());
    lHngTestEntry.mbHit = lbHit;
    mHngTestRingBuffer.Push(&lHngTestEntry);
    ++miLastHngTestCount;
}

// ARTIST 0x82786890. The registered callback's first argument is the component user data;
// the other incoming registers do not participate in the request.
void ResetOnTrackDebugComponent::ResetPlayerCarOnTrackCallback(void* lpUserData)
{
    ResetOnTrackDebugComponent* lpThis =
        static_cast<ResetOnTrackDebugComponent*>(lpUserData);
    AIModuleIO::ResetOnTrackRequest lRequest;
    lRequest.Construct(lpThis->mpResetOnTrackManager->mePlayerGlobalRaceCarIndex,
                       CgsCore::KF_MPH_TO_MPS * 60.0f,
                       0.0f,
                       E_RESET_TYPE_STANDARD);
    lpThis->mpResetOnTrackManager->PushResetOnTrackRequest(&lRequest);
}

void ResetOnTrackDebugComponent::DrawResetOnTrackAISection(
    CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    EGlobalRaceCarIndex leGlobalRaceCarIndex;   // DWARF :431

    for (leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0; leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; leGlobalRaceCarIndex++)   // PS3 :433
    {
        bool lbIsPlayer = leGlobalRaceCarIndex == mpResetOnTrackManager->mePlayerGlobalRaceCarIndex;   // DWARF :435

        if (lbIsPlayer || !mbShowPlayerInfoOnly)   // PS3 :437
        {
            const AICar* lpAICar = mpResetOnTrackManager->GetAICar(leGlobalRaceCarIndex);   // DWARF :439

            if (lpAICar->GetResetOnTrackSectionIndex() != AICar::KI_INVALID_SECTION_INDEX)   // PS3 :441
            {
                const AISection* lpAISection = mpResetOnTrackManager->mpAISectionData->GetAISection(lpAICar->GetResetOnTrackSectionIndex());   // DWARF :443
                Vector3 lStartPortalPosition = lpAISection->GetPortal(lpAICar->GetResetOnTrackStartPortal())->GetPosition();                  // DWARF :444
                Vector3 lEndPortalPosition = lpAISection->GetPortal(lpAICar->GetResetOnTrackEndPortal())->GetPosition();                      // DWARF :445
                rw::RGBA lLineColour;   // DWARF :446

                if (lbIsPlayer)   // PS3 :448
                {
                    lLineColour = rw::RGBA(0, 255, 0, 255);
                }
                else
                {
                    lLineColour = rw::RGBA(255, 255, 0, 255);
                }

                lpDisplay->DrawLine(lStartPortalPosition, lEndPortalPosition, lLineColour);   // PS3 :457
                lpDisplay->DrawSolidBox(lStartPortalPosition - Vector3(3.0f, 3.0f, 3.0f), lStartPortalPosition + Vector3(3.0f, 3.0f, 3.0f),
                                        rw::RGBA(255, 0, 0, 128));   // PS3 :462, 0x820C4154
                lpDisplay->DrawSolidBox(lEndPortalPosition - Vector3(0.25f, 0.25f, 0.25f), lEndPortalPosition + Vector3(0.25f, 0.25f, 0.25f),
                                        rw::RGBA(0, 0, 255, 128));   // PS3 :467, 0x82003F40
            }
        }
    }
}

}
