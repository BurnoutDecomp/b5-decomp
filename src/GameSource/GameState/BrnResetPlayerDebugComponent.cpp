#include "GameSource/GameState/BrnResetPlayerDebugComponent.h"

#include "GameSource/GameState/BrnGameStateModule.h"                 // BrnGameState::GameStateModule (full def + accessors)
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                       // CgsIDUnCompress
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"     // CgsModule::VariableEventQueue<N,16>::AddEvent
#include "GameShared/GameClasses/World/CgsWorldMap2D.h"              // CgsWorld::WorldMap2D::GetValue
#include "GameShared/GameClasses/Development/CgsStrStream.h"         // CgsDev::StrStream
#include "SharedClasses/DataLists/WheelList.h"                       // BrnResource::WheelList / WheelListEntry
#include "SharedClasses/DataLists/VehicleList.h"                     // BrnResource::VehicleList
#include "SharedClasses/DataLists/VehicleListEntry.h"               // BrnResource::VehicleListEntry
#include "SharedClasses/Trigger/BrnTriggerData.h"                    // BrnTrigger::TriggerData
#include "SharedClasses/Trigger/BrnGenericRegion.h"                  // BrnTrigger::GenericRegion (+ type-name table)
#include "SharedClasses/Trigger/BrnRegion.h"                         // BrnTrigger::BoxRegion::ComputeDirection / GetPosition
#include "SharedClasses/World/BrnWorldRegion.h"                      // BrnWorld::WorldRegion district/county helpers
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include <xtl.h>
#include <xboxmath.h>

#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"           // DebugUI::IsVisible
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include <cstring>   // strncmp, memcpy
#define CGS_ARTIST_FILE_BRNWORLDREGION_H "..\\..\\..\\SharedClasses\\World/BrnWorldRegion.h"
#define CGS_ARTIST_FILE_BRNGENERICREGION_H "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\trigger\\BrnGenericRegion.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The "Reset Player Car" debug menu
// (BrnGameState::ResetPlayerDebugComponent). It builds five menu lists off the loaded track +
// vehicle/wheel resources -- teleport locations, a car filter, the (filtered) cars, car versions
// and wheels -- and registers them plus the teleport / change-car actions with the debug UI. The
// teleport/change actions publish their requests onto the owning module's game-event carry queue.
//
// SOURCE-OF-TRUTH: behaviour + the AddEvent payload shapes/sizes are read off the X360 asm; the
// class layout / member names come from the DecFIGS DWARF; the named GameStateModule + resource
// accessors replace the X360's inlined raw-offset reads (no offset pokes in owned code).

namespace BrnGameState
{
    // ---- file-scope menu tables (DWARF BrnResetPlayerDebugComponent.cpp:37/51) ----------------------
    //
    // ARTIST pointer tables at 0x82CDB8D4 (labels) and 0x82CDB8FC (ID prefixes).
    static const s32 KI_CAR_FILTER_COUNT = 10;

    static const char* const KAPC_CAR_FILTER_STRINGS[KI_CAR_FILTER_COUNT] =
    {
        "All cars",   // filter 0 (X360 off_82CDB8D4[0])
        "Race cars", "Traffic cars", "US race cars", "Euro race cars", "Asian race cars",
        "Special race cars", "US Trophy race cars", "Euro Trophy race cars", "Asian Trophy race cars",
    };

    static const char* const KAPC_CAR_FILTER_PREFIXES[KI_CAR_FILTER_COUNT] =
    {
        "",   // filter 0: no prefix -> every car passes (X360 off_82CDB8FC[0])
        "P", "T", "PUS", "PEU", "PAS",
        "PSP", "XUS", "XEU", "XAS",
    };

    // ARTIST uses 100 car slots; the older DWARF declares 96.
    static const s32 KI_CAR_MENU_LOOP_LIMIT   = 100;   // OnChangeCarFilter break (cmpwi 0x64)
    static const s32 KI_CAR_MENU_MAX_INDEX    = 99;    // car-index SetRange clamp (cmpwi 0x63)
    static const s32 KI_VERSION_MENU_MAX_INDEX = 15;   // car-version SetRange clamp (cmpwi 0xF)
    static const s32 KI_WHEEL_MENU_MAX_INDEX  = 127;   // wheel SetRange clamp (cmpwi 0x7F)
    static const s32 KI_LOCATION_MENU_LIMIT   = 128;   // region-loop location cap (cmpwi 0x80)

    // ------------------------------------------------------------------------------------------------
    // Construct @ X360 0x82357940
    // ------------------------------------------------------------------------------------------------
    void ResetPlayerDebugComponent::Construct(GameStateModule* lpGameStateModule)
    {
        // ARTIST 0x8235795C calls the base Construct first (folded at 0x8284CB38).
        DebugComponent::Construct();

        CGS_ASSERT_AT(lpGameStateModule != 0, "lpGameStateModule != NULL", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnResetPlayerDebugComponent.cpp", 77);

        mpGameStateModule        = lpGameStateModule;
        miCurrentLocationIndex   = 0;
        miCurrentCarFilter       = 1;
        miCurrentCarIndex        = 0;
        miCurrentCarVersionIndex = 0;
        miCurrentWheelIndex      = 0;
        mbShowCarInfo            = false;
    }

    void ResetPlayerDebugComponent::Destruct()
    {
        mpGameStateModule = 0;
        // ARTIST calls the folded empty base body at 8284CB38.
    }

    // ------------------------------------------------------------------------------------------------
    // GetName @ X360 0x823579C8
    // ------------------------------------------------------------------------------------------------
    const char* ResetPlayerDebugComponent::GetName() const
    {
        return "Reset Player Car";
    }

    // ------------------------------------------------------------------------------------------------
    // RenderHUD
    //
    // The car-info panel reads three fields VehicleListEntry has no accessor for yet: the gameplay
    // flags word (+0x94: bit 0 race vehicle, bit 4 trailer) and the four player-stat bytes (+0x98:
    // boost, speed, control, strength) of the embedded VehicleListEntryGamePlayData. The entry is the
    // serialised VehicleList record, so they are read out of its leading opaque span by memcpy, the
    // same way VehicleListEntry.cpp reads its own fields.
    // ------------------------------------------------------------------------------------------------
    namespace
    {
        enum EPlayerStats
        {
            E_PLAYERSTATS_BOOST    = 0,
            E_PLAYERSTATS_SPEED    = 1,
            E_PLAYERSTATS_CONTROL  = 2,
            E_PLAYERSTATS_STRENGTH = 3,
        };

        s32 GetGamePlayStat(const BrnResource::VehicleListEntry* lpVehicle, EPlayerStats leStat)
        {
            return lpVehicle->GetGamePlayData()->GetStat(static_cast<BrnResource::VehicleListEntryGamePlayData::EPlayerStats>(leStat));
        }
    }

    void ResetPlayerDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        static const f32  KF_X          = 400.0f;
        static const f32  KF_TEXT_SCALE = 20.0f;
        // KU_COLOUR retired (no DWARF name): its 6 use(s) spell rw::RGBA(255, 0, 0, 255), the immediate the u32 constant gave

        if (!GetUI().IsVisible() || !mbShowCarInfo)
        {
            return;
        }

        char lacText[256];
        CgsDev::StrStream lStream(lacText, sizeof(lacText));

        const BrnResource::VehicleListEntry* lpVehicle =
            mpGameStateModule->GetVehicleList()->GetVehicleData(miCurrentCarIndex);

        lStream.Reset();
        lStream << "Vehicle name: " << lpVehicle->GetVehicleName();
        lpRender->DrawText(lStream.GetBuffer(), KF_X, 200.0f, KF_TEXT_SCALE, rw::RGBA(255, 0, 0, 255));

        char lacIdText[16];
        CgsIDUnCompress(lpVehicle->GetId(), lacIdText);
        lStream.Reset();
        lStream << "Vehicle id: " << lacIdText;
        lpRender->DrawText(lStream.GetBuffer(), KF_X, 225.0f, KF_TEXT_SCALE, rw::RGBA(255, 0, 0, 255));

        lStream.Reset();
        lStream << "Default wheel name: " << lpVehicle->GetDefaultWheelName();
        if (mpGameStateModule->GetWheelList()->FindWheelIndexFromName(lpVehicle->GetDefaultWheelName()) == -1)
        {
            lStream << " - WHEEL NOT FOUND IN GAME";
        }
        lpRender->DrawText(lStream.GetBuffer(), KF_X, 250.0f, KF_TEXT_SCALE, rw::RGBA(255, 0, 0, 255));

        lStream.Reset();
        lStream << "Is race vehicle: " << lpVehicle->GetGamePlayData()->IsRaceVehicle();
        lpRender->DrawText(lStream.GetBuffer(), KF_X, 275.0f, KF_TEXT_SCALE, rw::RGBA(255, 0, 0, 255));

        lStream.Reset();
        lStream << "Is trailer: " << lpVehicle->GetGamePlayData()->IsTrailer();
        lpRender->DrawText(lStream.GetBuffer(), KF_X, 300.0f, KF_TEXT_SCALE, rw::RGBA(255, 0, 0, 255));

        if (lpVehicle->GetGamePlayData()->IsRaceVehicle())
        {
            lStream.Reset();
            lStream << "Boost: "       << GetGamePlayStat(lpVehicle, E_PLAYERSTATS_BOOST)
                    << ", Speed: "     << GetGamePlayStat(lpVehicle, E_PLAYERSTATS_SPEED)
                    << ", Control: "   << GetGamePlayStat(lpVehicle, E_PLAYERSTATS_CONTROL)
                    << ", Strength: "  << GetGamePlayStat(lpVehicle, E_PLAYERSTATS_STRENGTH);
            lpRender->DrawText(lStream.GetBuffer(), KF_X, 325.0f, KF_TEXT_SCALE, rw::RGBA(255, 0, 0, 255));
        }
    }

    // ------------------------------------------------------------------------------------------------
    // TeleportCar @ X360 0x82382BC0 (the body the TeleportCarCallback trampoline forwards to)
    //
    // Publish a "teleport player car" event carrying the currently-selected location's position and
    // direction. The X360 reads the two 16-byte vectors out of maLocationPositions/Directions at
    // miCurrentLocationIndex and packs them into a 32-byte event record.
    // ------------------------------------------------------------------------------------------------
    void ResetPlayerDebugComponent::TeleportCar()
    {
        GameStateModuleIO::TeleportPlayerCarEvent lEvent;
        lEvent.mPosition = maLocationPositions[miCurrentLocationIndex];
        lEvent.mDirection = maLocationDirections[miCurrentLocationIndex];
        mpGameStateModule->GetDebugGameEventQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lEvent),
            GameStateModuleIO::E_EVENT_TELEPORT_PLAYER_CAR, sizeof(lEvent));
    }

    // ARTIST 0x82382B20 checks the full current-mode pointer, then queues the
    // selected model and wheel with camera-reset and keep-reset-section enabled.
    void ResetPlayerDebugComponent::ChangeCar()
    {
        if (!mpGameStateModule->GetModeManager()->IsInGameMode())
        {
            GameStateModuleIO::ChangePlayerCarEvent lEvent;
            lEvent.mCarModelId = maCarVersionIds[miCurrentCarVersionIndex];
            lEvent.mbResetPlayerCamera = true;
            lEvent.mWheelModelId = mpGameStateModule->GetWheelList()->GetWheelData(miCurrentWheelIndex)->mID;
            lEvent.mbKeepResetSection = true;
            mpGameStateModule->GetDebugGameEventQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lEvent),
                GameStateModuleIO::E_EVENT_CHANGE_PLAYER_CAR, sizeof(lEvent));
        }
    }

    // ------------------------------------------------------------------------------------------------
    // TeleportCarCallback @ X360 0x82382BC0 / ChangeCarCallback @ 0x82382C28
    // Static menu-callback trampolines (tail-call to the member body; the void* is this component).
    // ------------------------------------------------------------------------------------------------
    void ResetPlayerDebugComponent::TeleportCarCallback(void* lpData)
    {
        static_cast<ResetPlayerDebugComponent*>(lpData)->TeleportCar();
    }

    void ResetPlayerDebugComponent::ChangeCarCallback(void* lpData)
    {
        static_cast<ResetPlayerDebugComponent*>(lpData)->ChangeCar();
    }

    void ResetPlayerDebugComponent::OnChangeCarFilterCallback(void* /*lpData*/, void* lpUserData)
    {
        static_cast<ResetPlayerDebugComponent*>(lpUserData)->OnChangeCarFilter();
    }

    void ResetPlayerDebugComponent::OnChangeCarSelectionCallback(void* /*lpData*/, void* lpUserData)
    {
        static_cast<ResetPlayerDebugComponent*>(lpUserData)->OnChangeCarSelection();
    }

    // ------------------------------------------------------------------------------------------------
    // OnChangeCarFilter @ X360 0x82382C30
    //
    // Rebuild the car-name menu list, keeping only vehicles whose display name starts with the
    // currently-selected filter's prefix and that are not "hidden" (the X360 skips an entry whose
    // VehicleListEntry parent-id qword @+8 is non-zero). For each kept vehicle, build a "<name> -
    // <id>" label, record the vehicle id, and pre-select the option matching the player's active
    // car. Finally clamp the index range and re-run the selection.
    // ------------------------------------------------------------------------------------------------
    void ResetPlayerDebugComponent::OnChangeCarFilter()
    {
        // DWARF BrnResetPlayerDebugComponent.cpp:404..:422: liCarIndex, liCarCount, lpVehicleData,
        // lacCarIdString, lStrStream. ARTIST re-reads the vehicle list from the game state module
        // (0x82382C50 / 0x82382CB4 / 0x82382DC8) and the filter prefix (0x82382CE0) every time.
        s32 liCarIndex = 0;
        s32 liCarCount = 0;
        miCurrentCarIndex = 0;

        for (liCarIndex = 0; liCarIndex < mpGameStateModule->GetVehicleList()->GetVehicleCount(); ++liCarIndex)
        {
            if (liCarCount >= KI_CAR_MENU_LOOP_LIMIT)
            {
                break;
            }

            const BrnResource::VehicleListEntry* lpVehicleData = mpGameStateModule->GetVehicleList()->GetVehicleData(liCarIndex);

            // Skip "child"/variant entries (the X360 tests the parent-id qword @+8 != 0).
            if (lpVehicleData->GetParentId() != 0)
            {
                continue;
            }

            // Expand the car id to its printable form and apply the filter prefix.
            char lacCarIdString[KI_CGSID_STRING_LEN];
            CgsIDUnCompress(lpVehicleData->GetId(), lacCarIdString);

            if (::strncmp(lacCarIdString, KAPC_CAR_FILTER_PREFIXES[miCurrentCarFilter],
                          ::strlen(KAPC_CAR_FILTER_PREFIXES[miCurrentCarFilter])) != 0)
            {
                continue;
            }

            // Build the "<vehicle name> - <id>" label into this option's backing string. The X360
            // streams the entry's display name (entry+0x30; operator<<(const char*) substitutes
            // "<NULLSTRING>" for null, 0x82382D34..0x82382D54), then " - " (0x8202F5C0) and the id string.
            CgsDev::StrStream lStrStream(maCarStrings[liCarCount], KI_CAR_TEXT_LENGTH);
            lStrStream << lpVehicleData->GetVehicleName() << " - " << lacCarIdString;

            // 0x82382D90..0x82382DA0: the option name is read back from the stream's buffer pointer
            // (lwz 0x68(r1)); the id is re-read from the entry.
            maCarNames[liCarCount].miValue = liCarCount;
            maCarNames[liCarCount].mpcName = lStrStream.GetBuffer();
            maCarIds[liCarCount]           = lpVehicleData->GetId();

            // Pre-select this option when it is the player's currently-active car (X360 compares the
            // active player car id at GSM+0x456D8 against this entry's id).
            if (mpGameStateModule->GetCurrentCarId() == lpVehicleData->GetId())
            {
                miCurrentCarIndex = liCarCount;
            }

            ++liCarCount;
        }

        // X360 clamps the upper bound to 99 (0x82382DE0..0x82382DEC).
        SetRange(&miCurrentCarIndex, 0, (liCarCount - 1 >= KI_CAR_MENU_MAX_INDEX) ? KI_CAR_MENU_MAX_INDEX : liCarCount - 1);

        OnChangeCarSelection();
    }

    // ------------------------------------------------------------------------------------------------
    // ARTIST 0x82376F80: select the default wheel, collect the parent and its
    // variants, then select the first variant. Compare full 64-bit IDs.
    // DWARF BrnResetPlayerDebugComponent.cpp:471..:499: liWheelIndex / liCarCount / liCarIndex, lpVehicleList / lpWheelList,
    // then lpVehicleData / lParentCarId / lStrStream / lacCarIdString inside the variant loop.
    void ResetPlayerDebugComponent::OnChangeCarSelection()
    {
        const BrnResource::VehicleList* lpVehicleList = mpGameStateModule->GetVehicleList();
        const BrnResource::WheelList* lpWheelList = mpGameStateModule->GetWheelList();

        // The wheel scan re-evaluates the selected car's entry on every pass (ARTIST 0x82376FC4..0x82377004: the
        // header-inline GetVehicleData(CgsID), GetVehicleIndex then the entry or NULL below 0, sits inside the loop).
        for (s32 liWheelIndex = 0; liWheelIndex < lpWheelList->GetWheelCount(); ++liWheelIndex)
        {
            if (::_stricmp(lpWheelList->GetWheelData(liWheelIndex)->macName,
                           lpVehicleList->GetVehicleData(maCarIds[miCurrentCarIndex])->GetDefaultWheelName()) == 0)
            {
                miCurrentWheelIndex = liWheelIndex;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Wheel index = " << miCurrentWheelIndex << "\n";
                break;
            }
        }

        s32 liCarCount = 0;
        for (s32 liCarIndex = 0; liCarIndex < lpVehicleList->GetVehicleCount(); ++liCarIndex)
        {
            if (liCarCount >= KI_MAX_CAR_VERSION_NAME_COUNT)
            {
                break;
            }

            const BrnResource::VehicleListEntry* lpVehicleData = lpVehicleList->GetVehicleData(liCarIndex);
            const CgsID lParentCarId = maCarIds[miCurrentCarIndex];
            if (lpVehicleData->GetParentId() != lParentCarId && lpVehicleData->GetId() != lParentCarId)
                continue;

            char lacCarIdString[KI_CGSID_STRING_LEN];
            CgsIDUnCompress(lpVehicleData->GetId(), lacCarIdString);
            CgsDev::StrStream lStrStream(maCarVersionStrings[liCarCount], KI_CAR_TEXT_LENGTH);
            lStrStream << lpVehicleData->GetVehicleName() << " - " << lacCarIdString;
            maCarVersionNames[liCarCount].miValue = liCarCount;
            maCarVersionNames[liCarCount].mpcName = lStrStream.GetBuffer();
            maCarVersionIds[liCarCount] = lpVehicleData->GetId();
            ++liCarCount;
        }
        SetRange(&miCurrentCarVersionIndex, 0, rw::math::vpu::Min(liCarCount - 1, KI_MAX_CAR_VERSION_NAME_COUNT - 1));   // `addi r6, r21, -1 ; cmpwi r6, 0xF ; blt ; li r6, 0xF` @0x82377204..0x82377210 (15 = KI_MAX_CAR_VERSION_NAME_COUNT 16 - 1)
        miCurrentCarVersionIndex = 0;
    }

    // ------------------------------------------------------------------------------------------------
    // OnActivate @ X360 0x82390F50
    //
    // (Re)build every menu list off the loaded resources and register the variables + actions.
    // ------------------------------------------------------------------------------------------------
    void ResetPlayerDebugComponent::OnActivate()
    {
        const BrnTrigger::TriggerData* lpTriggerData = mpGameStateModule->GetTriggerQueryManager()->GetTriggerData();

        // --- car-filter list: seed the 10 filter options from the label table -----------------------
        for (s32 liFilter = 0; liFilter < KI_CAR_FILTER_COUNT; ++liFilter)
        {
            maCarFilterNames[liFilter].miValue = liFilter;
            maCarFilterNames[liFilter].mpcName = KAPC_CAR_FILTER_STRINGS[liFilter];
        }

        // --- car list / car-version list: start every option pointing at the empty string ----------
        for (s32 liCar = 0; liCar < KI_MAX_CAR_NAME_COUNT; ++liCar)
        {
            maCarNames[liCar].miValue = 0;
            maCarNames[liCar].mpcName = "";
            maCarStrings[liCar][0]    = '\0';
        }
        for (s32 liVersion = 0; liVersion < KI_MAX_CAR_VERSION_NAME_COUNT; ++liVersion)
        {
            maCarVersionNames[liVersion].miValue = 0;
            maCarVersionNames[liVersion].mpcName = "";
            maCarVersionStrings[liVersion][0]    = '\0';
        }

        // --- wheel list: enumerate the loaded wheels, recording the option-id and the index that
        //     matches the player's currently-equipped wheel ------------------------------------------
        const BrnResource::WheelList* lpWheelList = mpGameStateModule->GetWheelList();
        const s32 liWheelCount = lpWheelList->GetWheelCount();
        for (s32 liWheel = 0; (liWheel < liWheelCount) && (liWheel < KI_MAX_WHEEL_NAME_COUNT); ++liWheel)
        {
            // (X360 also guards liWheel >= 128 == KI_MAX_WHEEL_NAME_COUNT, matched by the loop bound.)
            const BrnResource::WheelListEntry* lpWheelEntry = lpWheelList->GetWheelData(liWheel);

            // Pre-select the wheel that matches the player's currently-equipped wheel (X360 compares
            // this entry's id at WheelData+0 against the active player wheel id at GSM+0x456E0).
            if (lpWheelEntry->mID == mpGameStateModule->GetCurrentWheelId())
            {
                miCurrentWheelIndex = liWheel;
            }

            maWheelNames[liWheel].miValue = liWheel;
            // X360 stores &entry->macName (the wheel record's name field, entry + 8) as the option name.
            maWheelNames[liWheel].mpcName = lpWheelEntry->macName;
        }

        // --- teleport-location list: walk the track's generic regions, transform each region's box
        //     into world space, sample the district map for its county/district and build a label ----
        s32 liLocationCount = 0;
        const s32 liRegionCount = lpTriggerData->GetGenericRegionCount();
        for (s32 liRegion = 0; liRegion < liRegionCount; ++liRegion)
        {
            if (liLocationCount >= KI_LOCATION_MENU_LIMIT)   // X360 caps at 128 (cmpwi 0x80)
            {
                break;
            }

            const BrnTrigger::GenericRegion* lpRegion = lpTriggerData->GetGenericRegion(liRegion);

            // Sample the district map at the region's centre (a w lane of 0 is filled before the
            // GetValue(Vector3) call; an off-map sample reads back as E_DISTRICT_INVALID).
            Vector3 lSamplePos = lpRegion->GetBoxRegion()->GetPosition();
            lSamplePos.SetComponent(3, 0.0f);

            CgsWorld::WorldMap2D* lpDistrictMap = mpGameStateModule->GetDistrictMap();
            const u8 luDistrictByte = lpDistrictMap->GetValue(lSamplePos);

            // Off-map sample (255) -> the INVALID district (X360 falls back to district id 18 ==
            // E_DISTRICT_INVALID == E_DISTRICT_VALID_COUNT); an in-range sample is range-asserted.
            BrnWorld::EDistrict leDistrict;
            if (luDistrictByte == CgsWorld::KU_INVALID_WORLD_MAP_VALUE)
            {
                leDistrict = BrnWorld::E_DISTRICT_INVALID;
            }
            else
            {
                CGS_ASSERT_AT(luDistrictByte < BrnWorld::E_DISTRICT_COUNT, "leDistrict < E_DISTRICT_COUNT", CGS_ARTIST_FILE_BRNWORLDREGION_H, 155);
                leDistrict = static_cast<BrnWorld::EDistrict>(luDistrictByte);
            }
            const BrnWorld::ECounty leCounty = BrnWorld::WorldRegion::DistrictToCounty(leDistrict);

            // Only enclose-able regions get a teleport entry (the X360 keeps meType == 0 == JUNK_YARD
            // or meType == 1 == GAS_STATION).
            const BrnTrigger::GenericRegion::Type leType = lpRegion->GetType();
            if (!(leType == BrnTrigger::GenericRegion::E_TYPE_GAS_STATION ||
                  leType == BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD))
            {
                continue;
            }

            // Build "<N>: <region type> in <district>, <county>" into this location's backing
            // string, where N == liLocationCount + 1 is the 1-based ordinal of this teleport entry.
            char* lpcLabel = maLocationStrings[liLocationCount];
            CgsDev::StrStream lLabelStream(lpcLabel, KI_LOCATION_TEXT_LENGTH);

            // Stream the 1-based ordinal then ": " BEFORE the type name. The X360 (@0x8239127C /
            // 0x823912A8) loads liLocationCount (var_140), computes `liLocationCount + 1` (addi
            // r5,r11,1) and renders it via StrStreamBase::AppendFormat -- the integer operator<<
            // overload -- choosing one of two runtime format strings by region type (the JUNK_YARD
            // path @0x823912A8 vs the GAS_STATION path @0x8239127C; both kept types are < 3 so the
            // ordinal is always emitted). It then streams var_FC == ": " (asc_82010A2C) @0x823912C0.
            lLabelStream << (liLocationCount + 1);
            lLabelStream << ": ";

            CGS_ASSERT_AT(static_cast<u32>(leType) < BrnTrigger::GenericRegion::E_TYPE_COUNT,
                       "meType < E_TYPE_COUNT", CGS_ARTIST_FILE_BRNGENERICREGION_H, 231);
            const char* lpcTypeName =
                BrnTrigger::GenericRegion::KAPC_GENERIC_REGION_TYPE_STRINGS[static_cast<s32>(leType)];
            if (lpcTypeName == 0)
            {
                lpcTypeName = "<NULLSTRING>";
            }
            lLabelStream << lpcTypeName;
            lLabelStream << " in ";
            lLabelStream << BrnWorld::WorldRegion::DistrictToString(leDistrict);
            lLabelStream << ", ";
            lLabelStream << BrnWorld::WorldRegion::CountyToString(leCounty);

            // ARTIST 0x823913F0..0x82391410: position + facing * dimensionZ.
            const BrnTrigger::BoxRegion* lpBox = lpRegion->GetBoxRegion();
            const Vector3 lFacing   = lpBox->ComputeDirection();
            const Vector3 lPosition = lpBox->GetPosition();
            const f32     lfDimZ    = lpBox->GetDimensionZ();

            // ARTIST 0x8239140C uses one fused four-lane multiply-add, facing * dimensionZ + position.
            const Vector3 lSpawnPoint(__vmaddfp(lFacing.mV, ::XMVectorReplicate(lfDimZ),
                                                lPosition.mV));

            maLocationDirections[liLocationCount] = lFacing;       // X360 +0x37A0
            maLocationPositions[liLocationCount]  = lSpawnPoint;   // X360 +0x2FA0

            maLocationNames[liLocationCount].miValue = liLocationCount;
            maLocationNames[liLocationCount].mpcName = lpcLabel;
            ++liLocationCount;
        }

        // --- register the action + the five menu variables -----------------------------------------
        RegisterFunction(&ResetPlayerDebugComponent::TeleportCarCallback, this, "Teleport player car");

        RegisterVariable(&miCurrentLocationIndex, "Location");
        SetOptions(&miCurrentLocationIndex, maLocationNames);
        SetRange(&miCurrentLocationIndex, 0, liLocationCount - 1);

        RegisterFunction(&ResetPlayerDebugComponent::ChangeCarCallback, this, "Change player car");

        RegisterVariable(&miCurrentCarFilter, "Car filter");
        SetOptions(&miCurrentCarFilter, maCarFilterNames);
        SetRange(&miCurrentCarFilter, 0, KI_CAR_FILTER_COUNT - 1);
        SetChangeCallback(&miCurrentCarFilter, &ResetPlayerDebugComponent::OnChangeCarFilterCallback, this);

        RegisterVariable(&miCurrentCarIndex, "Car");
        SetOptions(&miCurrentCarIndex, maCarNames);
        SetChangeCallback(&miCurrentCarIndex, &ResetPlayerDebugComponent::OnChangeCarSelectionCallback, this);
        {
            // X360 reads the vehicle count at VehicleList+0x3400 (GetVehicleCount), clamps to 99.
            s32 liMax = mpGameStateModule->GetVehicleList()->GetVehicleCount() - 1;
            if (liMax >= KI_CAR_MENU_MAX_INDEX)
            {
                liMax = KI_CAR_MENU_MAX_INDEX;
            }
            SetRange(&miCurrentCarIndex, 0, liMax);
        }

        RegisterVariable(&miCurrentCarVersionIndex, "Car version");
        SetOptions(&miCurrentCarVersionIndex, maCarVersionNames);
        // X360 re-arms the selection hook on the car-index slot here (same callback as above).
        SetChangeCallback(&miCurrentCarIndex, &ResetPlayerDebugComponent::OnChangeCarSelectionCallback, this);
        {
            // X360 reads the same vehicle count, clamps the version range to 15.
            s32 liMax = mpGameStateModule->GetVehicleList()->GetVehicleCount() - 1;
            if (liMax >= KI_VERSION_MENU_MAX_INDEX)
            {
                liMax = KI_VERSION_MENU_MAX_INDEX;
            }
            SetRange(&miCurrentCarVersionIndex, 0, liMax);
        }

        RegisterVariable(&miCurrentWheelIndex, "Wheel");
        SetOptions(&miCurrentWheelIndex, maWheelNames);
        {
            // X360 reads the wheel count at WheelList+0x1000 (GetWheelCount), clamps to 127.
            s32 liMax = lpWheelList->GetWheelCount() - 1;
            if (liMax >= KI_WHEEL_MENU_MAX_INDEX)
            {
                liMax = KI_WHEEL_MENU_MAX_INDEX;
            }
            SetRange(&miCurrentWheelIndex, 0, liMax);
        }

        RegisterVariable(&mbShowCarInfo, "Show car info");

        OnChangeCarFilter();
    }
}

#undef CGS_ARTIST_FILE_BRNWORLDREGION_H
#undef CGS_ARTIST_FILE_BRNGENERICREGION_H
