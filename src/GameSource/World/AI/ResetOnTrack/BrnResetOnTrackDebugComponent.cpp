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
namespace
{
    const s32 KI_AI_CAR_COUNT = 35;
    const f32 KF_DEGREES_PER_RADIAN = 57.295780181884766f; // flt_820C3B48

    // K_WHITE / K_GREEN / K_BLUE: BrnAIDebugUtils.h (shared with the RaceBalancing component).
    // K_CYAN retired (no DWARF name): its 3 use(s) spell rw::RGBA(255, 255, 0, 255), the immediate the u32 constant gave

    // (RenderColour retired: the colours are rw::RGBA already, so they pass
    //  straight to the renderer; no DWARF name, no ARTIST body.)





    const char* const K_RESET_TYPE_NAMES[E_RESET_TYPE_COUNT] =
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

// ARTIST's PushResetInfo body begins at 0x82778B30 (the export omits this body). The
// request filter, angle/distance calculations, snapshot fields, and counter reset are
// recovered from its raw assembly. The angle is reported in degrees.
void ResetOnTrackDebugComponent::PushResetInfo(
    const AIModuleIO::ResetOnTrackRequest* lpRequest,
    const AIModuleIO::ResetOnTrackResult* lpResult)
{
    if (lpRequest->GetGlobalRaceCarIndex() !=
            mpResetOnTrackManager->mePlayerGlobalRaceCarIndex &&
        mbShowPlayerInfoOnly)
    {
        miLastHngTestCount = 0;
        return;
    }

    const AICar* lpRequestCar =
        mpResetOnTrackManager->GetAICar(lpRequest->GetGlobalRaceCarIndex());
    const AICar* lpPlayerCar =
        mpResetOnTrackManager->GetAICar(mpResetOnTrackManager->mePlayerGlobalRaceCarIndex);

    const Vector3 lCarDirection = lpRequestCar->GetDirection();
    const Vector3 lResetDirection = lpResult->GetResetDirection();
    const f32 lfCarDirectionX = lCarDirection.GetX().GetFloat();
    const f32 lfCarDirectionY = lCarDirection.GetY().GetFloat();
    const f32 lfCarDirectionZ = lCarDirection.GetZ().GetFloat();
    const f32 lfResetDirectionX = lResetDirection.GetX().GetFloat();
    const f32 lfResetDirectionY = lResetDirection.GetY().GetFloat();
    const f32 lfResetDirectionZ = lResetDirection.GetZ().GetFloat();
    const f32 lfCarDirectionLength = sqrtf(
        lfCarDirectionX * lfCarDirectionX +
        lfCarDirectionY * lfCarDirectionY +
        lfCarDirectionZ * lfCarDirectionZ);
    const f32 lfResetDirectionLength = sqrtf(
        lfResetDirectionX * lfResetDirectionX +
        lfResetDirectionY * lfResetDirectionY +
        lfResetDirectionZ * lfResetDirectionZ);
    const f32 lfDirectionDot =
        (lfCarDirectionX * lfResetDirectionX +
         lfCarDirectionY * lfResetDirectionY +
         lfCarDirectionZ * lfResetDirectionZ) /
        (lfCarDirectionLength * lfResetDirectionLength);

    f32 lfClampedDot = lfDirectionDot;
    if (lfClampedDot < -1.0f)
    {
        lfClampedDot = -1.0f;
    }
    else if (lfClampedDot > 1.0f)
    {
        lfClampedDot = 1.0f;
    }

    const Vector3 lCarPosition = lpResult->GetResetPosition();
    const Vector3 lPlayerPosition = lpPlayerCar->GetPosition();
    const f32 lfDX = lCarPosition.GetX().GetFloat() - lPlayerPosition.GetX().GetFloat();
    const f32 lfDY = lCarPosition.GetY().GetFloat() - lPlayerPosition.GetY().GetFloat();
    const f32 lfDZ = lCarPosition.GetZ().GetFloat() - lPlayerPosition.GetZ().GetFloat();

    ResetEntry lEntry;
    lEntry.mRequest = *lpRequest;
    lEntry.mResult = *lpResult;
    lEntry.mfAngle = acosf(lfClampedDot) * KF_DEGREES_PER_RADIAN;
    lEntry.mfDistanceToPlayer = sqrtf(lfDX * lfDX + lfDY * lfDY + lfDZ * lfDZ);
    lEntry.miHngTestCount = miLastHngTestCount;
    lEntry.mbHasDriver = lpRequestCar->meCarState == E_AI_CAR_STATE_IN_RANGE;
    mResetRingBuffer.Push(&lEntry);
    miLastHngTestCount = 0;
}

// ARTIST 0x82778D68. The function receives XZ-plane Vector2 endpoints, uses car zero's
// current height for both stored Vector3s, pushes the HNG history entry, then increments
// the count attached to the next accepted reset.
void ResetOnTrackDebugComponent::PushHngTestInfo(
    Vector2 lStartPosition, Vector2 lEndPosition, bool lbHit)
{
    const Vector3 lReferencePosition =
        mpResetOnTrackManager->GetAICar(E_GLOBAL_RACE_CAR_INDEX_0)->GetPosition();

    HngTestEntry lEntry;
    {
        const Vector3 lAggregateValue(lStartPosition.mV.x,
                                      lReferencePosition.GetY().GetFloat(),
                                      lStartPosition.mV.y);
        lEntry.mStartPosition = lAggregateValue;
    }
    {
        const Vector3 lAggregateValue(lEndPosition.mV.x,
                                      lReferencePosition.GetY().GetFloat(),
                                      lEndPosition.mV.y);
        lEntry.mEndPosition = lAggregateValue;
    }
    lEntry.mbHit = lbHit;
    mHngTestRingBuffer.Push(&lEntry);
    ++miLastHngTestCount;
}

void ResetOnTrackDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (mbShowCurrentInfo)
    {
        const AICar* lpPlayerCar =
            mpResetOnTrackManager->GetAICar(mpResetOnTrackManager->mePlayerGlobalRaceCarIndex);

        CgsDev::SimpleStrStream lStream;
        lStream << "Reset on track section: "
                << static_cast<s32>(lpPlayerCar->muResetOnTrackSectionIndex)
                << ", Recent resets: " << mpResetOnTrackManager->mRecentResets.GetLength();
        if (!lpPlayerCar->IsDrivenByPlayer())
        {
            lStream << ", AI Driven";
        }
        lpDisplay->DrawText(lStream.GetBuffer(), 50.0f, 50.0f, 12.0f, rw::RGBA(255, 255, 255, 255));
    }

    if (mbShowResetInfo)
    {
        s32 liDisplayedRow = 0;
        const s32 liEntryCount = mResetRingBuffer.GetLength();
        for (s32 liIndex = 0; liIndex < liEntryCount; ++liIndex)
        {
            const ResetEntry& lrEntry =
                mResetRingBuffer[static_cast<u32>(liIndex)];
            const bool lbIsPlayerRequest =
                lrEntry.mRequest.GetGlobalRaceCarIndex() ==
                mpResetOnTrackManager->mePlayerGlobalRaceCarIndex;
            if (!lbIsPlayerRequest && mbShowPlayerInfoOnly)
            {
                continue;
            }

            const s32 liResetType =
                static_cast<s32>(lrEntry.mRequest.GetResetType());
            const char* lpcResetType = K_RESET_TYPE_NAMES[liResetType];
            if (lpcResetType == 0)
            {
                lpcResetType = "<NULLSTRING>";
            }

            CgsDev::SimpleStrStream lStream;
            lStream << "Car "
                    << static_cast<s32>(lrEntry.mRequest.GetGlobalRaceCarIndex())
                    << ", " << lpcResetType << ", "
                    << static_cast<s32>(lrEntry.mRequest.GetResetDistance()) << "m, "
                    << static_cast<s32>(lrEntry.mResult.GetResetSpeed() * CgsCore::KF_MPS_TO_MPH)
                    << " mph";
            if (lrEntry.miHngTestCount > 1)
            {
                lStream << ", " << lrEntry.miHngTestCount << " HNG tests";
            }
            if (!lrEntry.mbHasDriver)
            {
                lStream << ", No driver";
            }
            lStream << ", " << static_cast<s32>(lrEntry.mfDistanceToPlayer) << "m from player";
            lStream << (lrEntry.mResult.GetState() ==
                            AIModuleIO::ResetOnTrackResult::E_STATE_SUCCESS
                            ? ", Success"
                            : ", Failure");

            lpDisplay->DrawText(lStream.GetBuffer(), 50.0f,
                          100.0f + static_cast<f32>(liDisplayedRow) * 14.0f,
                          12.0f, lbIsPlayerRequest ? rw::RGBA(255, 255, 255, 255) : rw::RGBA(255, 255, 0, 255));
            ++liDisplayedRow;
        }
    }
}

void ResetOnTrackDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    if (mbShowHngTestInfo)
    {
        const f32 lfLineLength =
            CgsCore::KF_MPH_TO_MPS * 60.0f + 6.0f;

        for (s32 liCarIndex = 0; liCarIndex < KI_AI_CAR_COUNT; ++liCarIndex)
        {
            const EGlobalRaceCarIndex leCarIndex =
                static_cast<EGlobalRaceCarIndex>(liCarIndex);
            const AICar* lpCar = mpResetOnTrackManager->GetAICar(leCarIndex);
            const bool lbIsPlayer = lpCar->IsPlayerCar();
            if (!lbIsPlayer && mbShowPlayerInfoOnly)
            {
                continue;
            }
            if (lpCar->meCarState != E_AI_CAR_STATE_IN_RANGE)
            {
                continue;
            }

            const Vector3 lPosition = lpCar->GetPosition();
            const Vector3 lDirection = lpCar->GetDirection();
            const Vector3 lScaledDirection(
                __vmulfp(lDirection.mV, __vspltw(__lvlx(&lfLineLength, 0), 0)));
            const Vector3 lEndPosition(__vaddfp(lPosition.mV, lScaledDirection.mV));
            const Vector2 lStart2D = BrnMath::Flatten(lPosition);
            const Vector2 lEnd2D = BrnMath::Flatten(lEndPosition);
            const AISection* lpSection =
                mpResetOnTrackManager->mpAISectionData->GetAISection(
                    lpCar->muResetOnTrackSectionIndex);

            CgsDev::RGBA luColour = rw::RGBA(0, 255, 0, 255);
            if (LineTestSectionHNG(lpSection, lStart2D, lEnd2D))
            {
                luColour = rw::RGBA(255, 0, 0, 255);
            }
            else if (lpCar->GetDriver() != 0 &&
                     LineTestTrafficHNG(lpCar->GetDriver()->GetNearbyVehicles(),
                                        lStart2D, lEnd2D))
            {
                luColour = rw::RGBA(255, 255, 0, 255);
            }

            lpDisplay->DrawLine(lPosition, lEndPosition, luColour);
        }

        const s32 liHngEntryCount = mHngTestRingBuffer.GetLength();
        for (s32 liIndex = 0; liIndex < liHngEntryCount; ++liIndex)
        {
            const HngTestEntry& lrEntry =
                mHngTestRingBuffer[static_cast<u32>(liIndex)];
            lpDisplay->DrawLine(lrEntry.mStartPosition, lrEntry.mEndPosition,
                                lrEntry.mbHit ? rw::RGBA(255, 0, 0, 255) : rw::RGBA(0, 255, 0, 255));
        }
    }

    if (mbShowCurrentInfo)
    {
        DrawResetOnTrackAISection(lpDisplay);
    }
}

void ResetOnTrackDebugComponent::DrawResetOnTrackAISection(
    CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liCarIndex = 0; liCarIndex < KI_AI_CAR_COUNT; ++liCarIndex)
    {
        const EGlobalRaceCarIndex leCarIndex =
            static_cast<EGlobalRaceCarIndex>(liCarIndex);
        const bool lbIsPlayer =
            leCarIndex == mpResetOnTrackManager->mePlayerGlobalRaceCarIndex;
        if (!lbIsPlayer && mbShowPlayerInfoOnly)
        {
            continue;
        }

        const AICar* lpCar = mpResetOnTrackManager->GetAICar(leCarIndex);
        if (lpCar->muResetOnTrackSectionIndex == AICar::KI_INVALID_SECTION_INDEX)
        {
            continue;
        }

        const AISection* lpSection =
            mpResetOnTrackManager->mpAISectionData->GetAISection(
                lpCar->muResetOnTrackSectionIndex);
        const Vector3 lStart =
            lpSection->GetPortal(lpCar->muResetOnTrackStartPortal)->GetPosition();
        const Vector3 lEnd =
            lpSection->GetPortal(lpCar->muResetOnTrackEndPortal)->GetPosition();

        lpDisplay->DrawLine(lStart, lEnd, lbIsPlayer ? rw::RGBA(0, 255, 0, 255) : rw::RGBA(255, 255, 0, 255));

        const Vector3 lStartExtent(3.0f, 3.0f, 3.0f);
        const Vector3 lEndExtent(0.25f, 0.25f, 0.25f);
        const Vector3 lStartMin(__vsubfp(lStart.mV, lStartExtent.mV));
        const Vector3 lStartMax(__vaddfp(lStart.mV, lStartExtent.mV));
        const Vector3 lEndMin(__vsubfp(lEnd.mV, lEndExtent.mV));
        const Vector3 lEndMax(__vaddfp(lEnd.mV, lEndExtent.mV));
        lpDisplay->DrawSolidBox(lStartMin, lStartMax, rw::RGBA(255, 0, 0, 128));
        lpDisplay->DrawSolidBox(lEndMin, lEndMax, rw::RGBA(0, 0, 255, 128));
    }
}

}
