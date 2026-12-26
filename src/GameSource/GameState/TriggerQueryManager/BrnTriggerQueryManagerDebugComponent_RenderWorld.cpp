#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManagerDebugComponent.h"
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"
#include "SharedClasses/Trigger/BrnLandmark.h"
#include "SharedClasses/Trigger/BrnRegion.h"
#include "SharedClasses/Trigger/BrnRoamingLocation.h"
#include "SharedClasses/Trigger/BrnSpawnLocation.h"
#include "SharedClasses/Trigger/BrnTriggerBase.h"
#include "SharedClasses/Trigger/BrnTriggerData.h"

namespace BrnGameState
{
    // DWARF BrnTriggerQueryManagerDebugComponent.cpp:4..25; ARTIST holds the eight words at 0x82CDBD98..0x82CDBDB4.
    const rw::RGBA K_LANDMARK_COLOUR(255, 255, 0, 255);          // 0x82CDBD98
    const rw::RGBA K_FINISH_LINE_COLOUR(255, 127, 0, 255);       // 0x82CDBD9C
    const rw::RGBA K_STUNT_WAYPOINT_COLOUR(255, 0, 255, 255);    // 0x82CDBDA0
    const rw::RGBA K_GENERIC_REGION_COLOUR(0, 0, 255, 255);      // 0x82CDBDA4
    const rw::RGBA K_VFXBOX_REGION_COLOUR(0, 255, 0, 255);       // 0x82CDBDA8
    const rw::RGBA K_BLACKSPOT_COLOUR(64, 64, 64, 255);          // 0x82CDBDAC
    const rw::RGBA K_INACTIVE_COLOUR(64, 64, 64, 255);           // 0x82CDBDB0
    const rw::RGBA K_HIT_COLOUR(255, 0, 0, 255);                 // 0x82CDBDB4

    // ARTIST 0x82364E10, DWARF cpp:188. Draws the selected trigger regions, then the optional roaming locations, spawn
    // locations and landmark starting grids.
    void TriggerQueryManagerDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (mbRenderTriggerRegions)
        {
            s32 liTriggerRegionIndex;

            for (liTriggerRegionIndex = 0; liTriggerRegionIndex < mpTriggerData->GetRegionCount(); ++liTriggerRegionIndex)
            {
                rw::RGBA                         lColour;
                const BrnTrigger::TriggerRegion* lpTriggerRegion     = mpTriggerData->GetRegion(liTriggerRegionIndex);
                const BrnTrigger::BoxRegion*     lpBoxRegion         = lpTriggerRegion->GetBoxRegion();
                Vector3                          lBoxCenter          = lpBoxRegion->GetPosition();
                Vector3                          lBoxHalfSize        = lpBoxRegion->GetDimensions() * 0.5f;
                char                             lacTriggerBuffer[512];
                CgsDev::StrStream                lStrStream(lacTriggerBuffer, sizeof(lacTriggerBuffer));
                BrnTrigger::TriggerRegion::Type  leTriggerType       = lpTriggerRegion->GetType();
                BrnTrigger::GenericRegion::Type  leGenericRegionType = BrnTrigger::GenericRegion::E_TYPE_COUNT;

                if (leTriggerType == BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
                {
                    leGenericRegionType = static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion)->GetType();
                }

                if (rw::math::vpu::MagnitudeSquared(lBoxCenter - lpDisplay->GetCameraPosition()) < mfClipDistance * mfClipDistance)
                {
                    bool lbTriggerMatchesFilter = miTriggerType == BrnTrigger::TriggerRegion::E_TYPE_COUNT ||
                                                  miTriggerType == leTriggerType;
                    bool lbGenericRegionMatchesFilter = miGenericRegionType == BrnTrigger::GenericRegion::E_TYPE_COUNT ||
                                                        miGenericRegionType == leGenericRegionType;

                    if (lbTriggerMatchesFilter &&
                        (leTriggerType != BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION || lbGenericRegionMatchesFilter))
                    {
                        bool lbOverrideHit = false;

                        switch (leTriggerType)
                        {
                        case BrnTrigger::TriggerRegion::E_TYPE_LANDMARK:
                        {
                            const BrnTrigger::Landmark* lpLandmark = static_cast<const BrnTrigger::Landmark*>(lpTriggerRegion);
                            lColour = K_LANDMARK_COLOUR;
                            lStrStream << "Landmark (" << static_cast<s32>(lpLandmark->GetDesignIndex()) << ")";
                            break;
                        }

                        case BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION:
                        {
                            const BrnTrigger::GenericRegion* lpGenericRegion =
                                static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion);
                            lColour = K_GENERIC_REGION_COLOUR;
                            lStrStream << lpGenericRegion->GetTypeName();

                            if (lpGenericRegion->GetType() == BrnTrigger::GenericRegion::E_TYPE_SIGNATURE_TAKEDOWN ||
                                lpGenericRegion->GetType() == BrnTrigger::GenericRegion::E_TYPE_JUMP ||
                                lpGenericRegion->GetType() == BrnTrigger::GenericRegion::E_TYPE_ROAD_LIMIT)
                            {
                                CgsID lGroupID = lpGenericRegion->GetGroupId();

                                if (lGroupID != lpGenericRegion->GetId() &&
                                    (mpTriggerQueryManager->mPlayerSigTakedownGroupID == lGroupID ||
                                     mpTriggerQueryManager->mPlayerSuperJumpGroupID == lGroupID ||
                                     mpTriggerQueryManager->mPlayerRoadLimitGroupID == lGroupID))
                                {
                                    lbOverrideHit = true;
                                }

                                CGS_ASSERT_AT(lGroupID != 0, "lGroupID != 0",
                                              "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/TriggerQueryManager/BrnTriggerQueryManagerDebugComponent.cpp",
                                              260);
                                lStrStream << " (" << lGroupID << ")";
                            }
                            break;
                        }

                        case BrnTrigger::TriggerRegion::E_TYPE_BLACKSPOT:
                            lColour = K_BLACKSPOT_COLOUR;
                            lStrStream << "Blackspot";
                            break;

                        case BrnTrigger::TriggerRegion::E_TYPE_VFXBOX_REGION:
                            lColour = K_VFXBOX_REGION_COLOUR;
                            lStrStream << "VFXBoxRegion";
                            break;

                        default:
                            lColour = K_GENERIC_REGION_COLOUR;
                            lStrStream << "Unknown";
                            break;
                        }

                        if (lbOverrideHit ||
                            mpTriggerQueryManager->maLastFrameTriggers.FindFirstInstanceOf(static_cast<u16>(liTriggerRegionIndex)) <
                                mpTriggerQueryManager->maLastFrameTriggers.GetLength())
                        {
                            lColour = K_HIT_COLOUR;
                        }
                        else if (lpTriggerRegion->GetType() == BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION &&
                                 mpTriggerQueryManager->maActiveTriggers.FindFirstInstanceOf(static_cast<u16>(liTriggerRegionIndex)) >=
                                     mpTriggerQueryManager->maActiveTriggers.GetLength())
                        {
                            lColour = K_INACTIVE_COLOUR;
                        }

                        lColour.SetAlpha(255);
                        lpDisplay->DrawBox(lBoxHalfSize, -lBoxHalfSize, lpBoxRegion->ComputeTransform(), lColour);
                        lColour.SetAlpha(64);
                        lpDisplay->DrawSolidBox(lBoxHalfSize, -lBoxHalfSize, lpBoxRegion->ComputeTransform(), lColour);

                        if (mbRenderAxis)
                        {
                            lpDisplay->DrawAxis(lpBoxRegion->ComputeTransform());
                        }

                        if (mbRenderInfoText &&
                            rw::math::vpu::MagnitudeSquared(lBoxCenter - lpDisplay->GetCameraPosition()) <
                                mfTextClipDistance * mfTextClipDistance)
                        {
                            if (mbRenderTriggerIds)
                            {
                                lStrStream << " (" << liTriggerRegionIndex << ",  " << lpTriggerRegion->GetId() << ")";
                            }
                            lpDisplay->DrawText(lBoxCenter, lStrStream.GetBuffer(), 12.0f);          // 0x8202AF1C
                        }
                    }
                }
            }
        }

        if (mbRenderRoamingLocations)
        {
            s32 liRoamingLocationIndex;

            for (liRoamingLocationIndex = 0; liRoamingLocationIndex < mpTriggerData->GetRoamingLocationCount(); ++liRoamingLocationIndex)
            {
                Vector3 lPosition = mpTriggerData->GetRoamingLocation(liRoamingLocationIndex)->GetPosition();

                if (rw::math::vpu::MagnitudeSquared(lPosition - lpDisplay->GetCameraPosition()) < mfClipDistance * mfClipDistance)
                {
                    lpDisplay->DrawSphere(lPosition, 5.0f, rw::RGBA(255, 0, 0, 255));     // 0x8200426C
                }
            }
        }

        if (mbRenderSpawnLocations)
        {
            s32 liSpawnLocationIndex;

            for (liSpawnLocationIndex = 0; liSpawnLocationIndex < mpTriggerData->GetSpawnLocationCount(); ++liSpawnLocationIndex)
            {
                const BrnTrigger::SpawnLocation* lpSpawnLocation = mpTriggerData->GetSpawnLocation(liSpawnLocationIndex);
                Vector3                          lPosition       = lpSpawnLocation->GetPosition();
                Vector3                          lDirection      = lpSpawnLocation->GetDirection();

                if (rw::math::vpu::MagnitudeSquared(lPosition - lpDisplay->GetCameraPosition()) < mfClipDistance * mfClipDistance)
                {
                    lpDisplay->DrawSphere(lPosition, 5.0f, rw::RGBA(0, 255, 0, 255));     // 0x8200426C
                    lpDisplay->DrawArrow(lPosition, lPosition + lDirection * 5.0f, rw::RGBA(255, 0, 0, 255));   // 0x8200426C
                }
            }
        }

        if (mbRenderStartPositions)
        {
            s32 liTriggerRegionIndex;

            for (liTriggerRegionIndex = 0; liTriggerRegionIndex < mpTriggerData->GetRegionCount(); ++liTriggerRegionIndex)
            {
                const BrnTrigger::TriggerRegion* lpTriggerRegion = mpTriggerData->GetRegion(liTriggerRegionIndex);
                const BrnTrigger::BoxRegion*     lpBoxRegion     = lpTriggerRegion->GetBoxRegion();

                if (rw::math::vpu::MagnitudeSquared(lpBoxRegion->GetPosition() - lpDisplay->GetCameraPosition()) <
                        mfClipDistance * mfClipDistance &&
                    lpTriggerRegion->GetType() == BrnTrigger::TriggerRegion::E_TYPE_LANDMARK)
                {
                    const BrnTrigger::Landmark* lpLandmark = static_cast<const BrnTrigger::Landmark*>(lpTriggerRegion);
                    s32                         liStartingGridIndex;

                    for (liStartingGridIndex = 0; liStartingGridIndex < lpLandmark->GetStartingGridCount(); ++liStartingGridIndex)
                    {
                        const BrnTrigger::StartingGrid* lpStartingGrid = lpLandmark->GetStartingGrid(liStartingGridIndex);
                        s32                             liStartingPointIndex;

                        for (liStartingPointIndex = 0; liStartingPointIndex < BrnTrigger::StartingGrid::KI_STARTING_POINT_COUNT;
                             ++liStartingPointIndex)
                        {
                            Vector3 lPosition = lpStartingGrid->GetPosition(liStartingPointIndex);
                            Vector3 lRotation = lpStartingGrid->GetDirection(liStartingPointIndex);

                            lpDisplay->DrawArrow(lPosition, lPosition + lRotation * 5.0f, rw::RGBA(255, 255, 255, 255));   // 0x8200426C
                        }
                    }
                }
            }
        }
    }
}
