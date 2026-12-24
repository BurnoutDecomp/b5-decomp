#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManagerDebugComponent.h"

#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h"  // TriggerQueryManager::GetTriggerData
#include "SharedClasses/Trigger/BrnGenericRegion.h"                           // GenericRegion type-name table

// BrnGameState::TriggerQueryManagerDebugComponent method bodies. Reconstructed from the X360 ARTIST
// build (offset+branch authority) against the DecFIGS DWARF class shape.
//
//   Construct   @ 0x8236E908  (this TU)
//   GetName     @ 0x82358788  (this TU)
//   GetPath     @ 0x822A9008  (this TU)
//   OnActivate  @ 0x82358798  (this TU)
//   RenderWorld @ 0x82364E10  (BrnTriggerQueryManagerDebugComponent_RenderWorld.cpp)
//   Destruct    @ DWARF cpp:112 -- X360-inlined, still declared-only

namespace BrnGameState
{
    // =============================================================================================
    // Construct  @ 0x8236E908
    //
    // ARTIST8236E924 calls the positively empty8284CB38. Preserve existing
    // base active/link state; cache the manager + its track TriggerData, default
    // the render flags / clip distances / type filters, then build the two enum-style option tables.
    // The trigger-type table is {Landmark, Blackspot, GenericRegion, VFXBoxRegion, All}; the
    // generic-region-type table mirrors GenericRegion::KAPC_GENERIC_REGION_TYPE_STRINGS plus a final
    // "All" entry (miValue == E_TYPE_COUNT).
    // =============================================================================================
    void TriggerQueryManagerDebugComponent::Construct(TriggerQueryManager* lpTriggerQueryManager)
    {
        // DWARF cpp:59 / :60.
        s32 liTriggerTypeIndex;
        s32 liGenericRegionTypeIndex;

        CgsDev::DebugComponent::Construct();   // ARTIST 0x8236E924 (folded at 0x8284CB38)

        mpTriggerQueryManager = lpTriggerQueryManager;
        mpTriggerData         = lpTriggerQueryManager->GetTriggerData();

        mbRenderTriggerRegions   = true;
        mfClipDistance           = 500.0f;
        mbRenderInfoText         = true;
        mfTextClipDistance       = 100.0f;
        mbRenderRoamingLocations = false;
        mbRenderSpawnLocations   = false;
        mbRenderStartPositions   = false;
        mbRenderTriggerIds       = false;
        mbRenderAxis             = false;

        for (liTriggerTypeIndex = 0; liTriggerTypeIndex < BrnTrigger::TriggerRegion::E_TYPE_COUNT; ++liTriggerTypeIndex)
        {
            maTriggerTypeNames[liTriggerTypeIndex].miValue = liTriggerTypeIndex;
            maTriggerTypeNames[liTriggerTypeIndex].mpcName = BrnTrigger::TriggerRegion::KPAC_TRIGGER_TYPE_STRINGS[liTriggerTypeIndex];
        }
        maTriggerTypeNames[BrnTrigger::TriggerRegion::E_TYPE_COUNT].miValue = BrnTrigger::TriggerRegion::E_TYPE_COUNT;
        maTriggerTypeNames[BrnTrigger::TriggerRegion::E_TYPE_COUNT].mpcName  = "All";

        for (liGenericRegionTypeIndex = 0; liGenericRegionTypeIndex < BrnTrigger::GenericRegion::E_TYPE_COUNT; ++liGenericRegionTypeIndex)
        {
            maGenericRegionTypeNames[liGenericRegionTypeIndex].miValue = liGenericRegionTypeIndex;
            maGenericRegionTypeNames[liGenericRegionTypeIndex].mpcName =
                BrnTrigger::GenericRegion::KAPC_GENERIC_REGION_TYPE_STRINGS[liGenericRegionTypeIndex];
        }
        maGenericRegionTypeNames[BrnTrigger::GenericRegion::E_TYPE_COUNT].miValue = BrnTrigger::GenericRegion::E_TYPE_COUNT;
        maGenericRegionTypeNames[BrnTrigger::GenericRegion::E_TYPE_COUNT].mpcName  = "All";

        miTriggerType       = BrnTrigger::TriggerRegion::E_TYPE_COUNT;
        miGenericRegionType = BrnTrigger::GenericRegion::E_TYPE_COUNT;
    }

    void TriggerQueryManagerDebugComponent::Destruct()
    {
        if (!mpTriggerData)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("mpTriggerData != NULL",
                CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/TriggerQueryManager/BrnTriggerQueryManagerDebugComponent.cpp", 114));
            CgsDev::Assert::EndAssert();
        }
        mpTriggerData = 0;
        // ARTIST calls the folded empty base body at 8284CB38.
    }

    // =============================================================================================
    // GetName  @ 0x82358788
    // =============================================================================================
    const char* TriggerQueryManagerDebugComponent::GetName() const
    {
        return "Trigger Regions";
    }

    // =============================================================================================
    // GetPath  @ 0x822A9008
    // =============================================================================================
    const char* TriggerQueryManagerDebugComponent::GetPath() const
    {
        return "Triggers";
    }

    // =============================================================================================
    // OnActivate  @ 0x82358798
    //
    // Register every render flag / type filter / clip-distance slider with the debug menu. The two
    // type filters carry their option tables (SetOptions) plus an index range (SetRange 0..N).
    // =============================================================================================
    void TriggerQueryManagerDebugComponent::OnActivate()
    {
        RegisterVariable(&mbRenderTriggerRegions, "Render Trigger Regions");

        RegisterVariable(&miTriggerType, "Render trigger types");
        SetRange(&miTriggerType, 0, 4);
        SetOptions(&miTriggerType, maTriggerTypeNames);

        RegisterVariable(&miGenericRegionType, "Render generic region types");
        SetRange(&miGenericRegionType, 0, 32);
        SetOptions(&miGenericRegionType, maGenericRegionTypeNames);

        RegisterVariable(&mbRenderRoamingLocations, "Render Roaming Locations");
        RegisterVariable(&mbRenderSpawnLocations,   "Render Spawn Locations");
        RegisterVariable(&mbRenderStartPositions,   "Render Start Positions");
        RegisterVariable(&mbRenderInfoText,         "Render Info Text");
        RegisterVariable(&mbRenderTriggerIds,       "Render Trigger Ids");
        RegisterVariable(&mbRenderAxis,             "Render Axis");

        RegisterVariable(&mfClipDistance,     "Clip distance");
        RegisterVariable(&mfTextClipDistance, "Text clip distance");
        SetRange(&mfClipDistance,     10.0f, 10000.0f);
        SetRange(&mfTextClipDistance, 10.0f, 10000.0f);
    }
}
