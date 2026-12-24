// ===================================================================================
// BrnGui::CrashNavSettings -- implementation
//   GameSource/Gui/Flow/Screen/States/BrnCrashNavSettings.cpp
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX (pseudocode + the
// per-address assembly in .ida-exports/BURNOUT_X360_ARTIST.XEX/):
//   OnEnter                @0x824B7640   OnLeave                    @0x824CCEC8
//   Update                 @0x824DE0D8   HandleControllerInput      @0x824D90E8
//   HandleGuiCacheEvent    @0x824B7980   HandleTriggers             @0x824B78E8
//   ShowMenu               @0x824BCDF8   InputSponsorProductCode    @0x824CCFC0
//   CrashNavProductCodeKeyboardListener::FillString                 @0x824B7A28
//   SteelWheelsSponsorCode @0x824B76B8   OnInputSponsorProductCode  @0x824CD030
// The assert strings and their cpp: line numbers are the image's own.
//
// ⭐⭐ WHY THIS TU EXISTS: IT CLOSES A PLAYER-FACING SOFT-LOCK. See the header banner.
// In one line: the offline pause screen draws LB/RB prompts, RB posts TOGGLE_RIGHT,
// BRNSCREENFSM routes that to CN_SETTINGS, and CN_SETTINGS was a header-only shell whose
// OnEnter/Update/OnLeave were the do-nothing CgsGui::State base -- so the pause screen
// vanished, the sim stayed suspended, and NOTHING could ever send the resume. Measured
// 2026-08-29 on b5 cb80d9b7: zero changed pixels for 200 s after RB.
// THE ARM THAT FIXES IT is HandleControllerInput's `case 45/50` below: SendStateEvent
// ("GO_BACK") followed by the resume pair -- the console's own, in the console's own
// order, which the empty base could never run because the empty base also never
// registered for event 6.
//
// Row 6's keyboard tail prepares the original UTF16 heading and calls the real BrnGuiKeyboard::Show (event 142);
// SteelWheelsSponsorCode and OnInputSponsorProductCode read CgsSystem::HardwareSku::GetSku.
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavSettings.cpp"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavSettings.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                         // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // CgsDev::Log::WriteToLog
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                        // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"   // StateInterface, GuiEventNetworkSuspension
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"           // the state in-queue
#include "GameSource/Gui/BrnGuiKeyboard.h"                                 // real Show request
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"                         // original heading conversion
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"             // original prompt lookup
#include "GameSource/Gui/BrnGuiCache.h"                                    // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                            // GuiEventActivateCrashNav / GuiOverlayRequest / GuiFlow
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                      // GuiEventNetworkNewsAndTOS
#include "GameSource/Gui/Events/BrnGuiEventRequestCarUnlock.h"             // GuiRequestCarUnlockEvent
#include "GameSource/Gui/BrnGuiWorldDataController.h"   // WorldDataController::GetVehicleList
#include "SharedClasses/DataLists/VehicleList.h"                           // KAPC_SPONSOR_CAR
#include "SharedClasses/DataLists/VehicleListEntry.h"                      // VehicleListEntryGamePlayData
#include "GameSource/GameState/Progression/BrnProgressionCarData.h"        // BrnProgression::CarData
#include "GameShared/GameClasses/Core/CgsID.h"                             // CgsIDConvertToString
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiPopupResource.h"   // CgsGui::PopupParamTypes
#include "GameSource/Gui/BrnGuiShared.h"                                   // gGuiResourceIdentifier (the apt movie name)
#include "GameSource/GameState/Progression/BrnProfile.h"                   // BrnProgression::Profile

#include <cstddef>  // offsetof
#include <cstddef> // offsetof
#include <cstdio>   // std::snprintf (the one-shot parked-leaf logs)
#include <cstring>  // std::strlen / std::strcmp (ARTIST inlines both)
#include "GameShared/GameClasses/System/CgsHardwareSku.h"   // CgsSystem::HardwareSku::GetSku

#include <xtl.h>   // XUserGetSigninState and XUSER_SIGNIN_STATE
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

namespace BrnGui
{
    namespace
    {
        // ---- AddEvent channels -----------------------------------------------------

        // ---- observed event ids (.rdata @0x820663A8, five words) -------------------
        const s32 KI_EVENT_493_CONSUMED       = 493;   // 0x1ED -- observed and DELIBERATELY dropped
                                                       //   (the X360 arm is empty: it exists only to
                                                       //   keep the id off the "Unexpected event" log)

        // ---- the ids this screen POSTS (every one read off the asm) ----------------
        const s32 KI_EVENT_KEYBOARD_REQUEST   = 141;   // 0x8D  -- ask for the on-screen keyboard
        const s32 KI_EVENT_SCREEN_CLOSED_533  = 533;   // 0x215 -- the same "screen done" marker
                                                       //   CrashNavMapMain / CrashNavDriverDetails post
                                                       //   on their resume path
        const s32 KI_EVENT_OVERLAY_REQUEST    = 184;   // 0xB8 -- GuiOverlayRequest::GetEventType()

        // ---- controller action ids (the action event's payload word +4) ------------
        // BrnGui::EGameInputActions (DWARF GameSource/Input/GameInputActions.h:24; no
        // committed home yet, so they stay s32 -- the same reason
        // BrnCrashNavColourCalibrate.cpp / BrnOnlineGameOptions_wI_02.cpp give).

        // The credit-unlock cheat sequence, .rdata @0x820663D8 (nine words, -1 terminated):
        // up, down, left, left, up, down, right, right. HandleControllerInput advances the
        // stage only while the action is in the 41..44 block, and the terminator being
        // reached is what sets Profile::mbHasUnlockedCredits.
        const s32 KI_CREDITS_SEQUENCE_END          = -1;
        const s32 KAI_CREDITS_UNLOCK_SEQUENCE[9] = { 41, 42, 43, 43, 41, 42, 44, 44, -1 };

        // The menu rows, in highlight order. Row 3 (Credits) is the one ShowMenu disables
        // until Profile::mbHasUnlockedCredits is set.
        const s32 KI_MENU_ROW_PROFILE      = 0;
        const s32 KI_MENU_ROW_OPTIONS      = 1;
        const s32 KI_MENU_ROW_TRAX         = 2;
        const s32 KI_MENU_ROW_CREDITS      = 3;
        const s32 KI_MENU_ROW_COLOUR       = 4;
        const s32 KI_MENU_ROW_ACCOUNT_MAN  = 5;
        const s32 KI_MENU_ROW_SPONSOR_CODE = 6;

        // The apt component name every row is built from (X360 aMenuitem_5; DWARF
        // BrnCrashNavSettings.h:130 `const char KAC_MENU_COMPONENT[9]`).

        // off_82F26EFC .. off_82F26F18 (.rdata, exactly seven pointers): the localisation
        // keys ShowMenu pushes into the seven rows.

        // The apt movie this screen plays, taken from the shared id->name table rather than
        // re-spelled: the X360 loads `off_82F27B0C`, which is `off_82F278E0 + 139*4` ==
        // gGuiResourceIdentifier[139] == "BrnCrashNavSettings"; 139 is also
        // maResourceTuplesToLoad[0].muId below.
        const s32 KI_RESOURCE_ID_SETTINGS = 139;

        // X360 `li r8, -1 ; clrldi r8, r8, 32` -- the 32-bit -1 zero-extended into the
        // 64-bit apt-id slot, i.e. Selectable::K_INVALID_ID.

        // The state's in-event queue (CgsGui::State +0x18) is the DWARF
        // InputBuffer::GuiEventQueue, an incomplete alias for the concrete queue
        // instantiation the X360 walks.
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

        // The event-64 payload view (the queue delivers the header-stripped payload; the
        // member name is the X360 assert's). Same local view BrnCrashNavColourCalibrate.cpp
        // carries -- the type has no committed home yet.


        // The event-142 payload view: the keyboard pointer is the payload's first word
        // (`lwz r11, 0(r27)`), and the X360 asserts it non-NULL at cpp:237.

        CGS_STATIC_ASSERT((sizeof(GuiOverlayRequest) == 288), "ARTIST overlay request payload size");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayRequest>) == 304),
                      "ARTIST overlay request output record size");

    }
    const char* CrashNavSettings::KAPC_MENU_TEXT[7] = {
            "$SettingMenu_1", "$SettingMenu_2", "$SettingMenu_3", "$SettingMenu_4",
            "$SettingMenu_5", "$SettingMenu_6", "$SettingMenu_7"
        };

    const char CrashNavSettings::KAC_MENU_COMPONENT[9] = "MenuItem";

    // DWARF BrnCrashNavSettings.cpp:67; the twelve pointers at ARTIST 0x82F26F18, one per VehicleList::KAPC_SPONSOR_CAR slot.
    const char* CrashNavSettings::KAPC_SPONSOR_PRODUCT_CODES_TEXT[12] = {
        "bestbuy", "BZFRICTION", "circuitcity", "gamestop", "target", "metalwheel",
        "tillys", "walmart", "yodobashi", "micromania", "CHROME", "CHALLENGE"
    };


    // ---- static data ---------------------------------------------------------------
    // .rdata @0x820663A8 (five words) -- exactly the five ids Update dispatches on.
    const s32 CrashNavSettings::maiEventToObserve[5] =
    {
        KI_EVENT_CONTROLLER_INPUT_PRESSED, KI_EVENT_APT_TRIGGER, KI_EVENT_GUI_CACHE,
        KI_EVENT_KEYBOARD_RESPONSE, KI_EVENT_493_CONSUMED
    };
    const s32 CrashNavSettings::miNumEventsObserved = 5;   // X360 `li r5, 5`

    // The settings screen's apt package (read from the image).
    const CgsGui::sResourceTuple CrashNavSettings::maResourceTuplesToLoad[] =
        { { 139, CgsGui::E_GUI_RESOURCETYPE_APT } };
    const s32 CrashNavSettings::miNumResourcesToLoad = 1;

    // ---- CrashNavProductCodeKeyboardListener::FillString @0x824B7A28 ---------------
    // Consume the latched keyboard result. The console clears the "closed" latch even when
    // it returns nothing, so a stale close cannot be read twice.
    char* CrashNavProductCodeKeyboardListener::FillString()
    {
        CGS_ASSERT_AT(mbKeyboardClosed, "mbKeyboardClosed", CGS_ARTIST_FILE, 1202 /* ARTIST 0x824B7A60 */);   // cpp:1202

        mbKeyboardClosed = false;                           // `stb r11(0), 0x18`

        // `== true` (cmplwi 1 @0x824B7A74); the buffer is the result unless no new data.
        if (mbNewData == true)
        {
            return macKeyboardString;                       // `addi r3, r31, 4`
        }
        return 0;
    }

    // ---- OnEnter @0x824B7640 -------------------------------------------------------
    void CrashNavSettings::OnEnter()
    {
        // ⭐⭐ REGISTER FIRST: a state that observes nothing receives nothing, so every arm
        // in Update and HandleControllerInput below is dead code without it.
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mMenuComponent.Construct(KAC_MENU_COMPONENT, mpStateInterface, KI_NUM_MENU_ITEMS,
                                 0, SelectableGroup::KU64_NO_ID);

        meState                      = E_STATE_LOADING_SCREEN;   // `stw r11, 0x38`
        mpGuiCache                   = 0;                        // `stw r11, 0x1100`
        miCreditsButtonSequenceStage = 0;                        // `stw r11, 0x12A8`
        mbCreditsUnlockedOnEnter     = false;                    // `stb r11, 0x12A4`
    }

    // ---- OnLeave @0x824CCEC8 -------------------------------------------------------
    void CrashNavSettings::OnLeave()
    {
        mMenuComponent.Clear();   // component vtable slot 6 (`lwz r11, 0x18(vtbl)`)

        if (mpGuiCache != 0)
        {
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        }

        // Symmetric with OnEnter. NOT optional bookkeeping: the observer table is 4 slots
        // wide (CgsGui::KI_MAX_OBSERVERS), so registering on every entry without releasing
        // runs it out after four visits to this tab.
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The apt UNLOAD sentinel: an inlined bare GuiEventPlayAptMovie (GuiEvent<18>(8,12)
        // { name, level }) pushed onto the view-state channel with the EMPTY name and level
        // 3. StateInterface::PlayAptMovie posts exactly that record.
        mpStateInterface->PlayAptMovie("", KI_APT_DISPLAY_LEVEL);

        // Leaving from anything but the settled main state re-arms the news/TOS request.
        if (meState != E_STATE_MAIN)
        {
            GuiEventNetworkNewsAndTOS lNewsAndTOSEvent;
            lNewsAndTOSEvent.meEventType = GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_RELEASE;
            mpStateInterface->OutputGuiEvent(lNewsAndTOSEvent);
        }
    }

    // ---- HandleGuiCacheEvent @0x824B7980 -------------------------------------------
    // Latch the GuiCache the FIRST time one arrives (the console's guard is on the member,
    // not on the event), and assert the carried pointer.
    void CrashNavSettings::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
    {
        if (mpGuiCache != 0)
        {
            return;
        }

        const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
    "Invalid cache in CrashNavSettings::HandleGuiCacheEvent", CGS_ARTIST_FILE, 956);   // cpp:956

        mpGuiCache = lpCacheEvent->mpCachePointer;
    }

    // ---- HandleTriggers @0x824B78E8 ------------------------------------------------
    // ⭐ The X360 body is the NULL assert and NOTHING ELSE -- the apt-trigger arm was never
    // written (its message even names CrashNavMapMain, the console's own copy/paste). Event
    // 21 is registered and dispatched here purely so it does not reach Update's
    // "Unexpected event received" log. Reproduced as-is: adding a handler would be
    // inventing behaviour the binary does not have.
    void CrashNavSettings::HandleTriggers(const CgsModule::Event* lpAptTrigger)
    {
        CGS_ASSERT_STREAM_AT(lpAptTrigger != 0,
            "Invalid event in CrashNavMapMain::HandleTriggers", CGS_ARTIST_FILE, 940); // cpp:940
    }

    // ---- ShowMenu @0x824BCDF8 ------------------------------------------------------
    // Latch the profile's credits-unlocked flag, build the seven rows, and grey out the
    // Credits row while the flag is clear.
    void CrashNavSettings::ShowMenu()
    {
        // `lwz r11, 0x1100 ; lwz r11, 0x405C(r11) ; lbzx r11, r11, 0x1CD14 ; stb 0x12A4`
        mbCreditsUnlockedOnEnter = mpGuiCache->GetProgressionProfile()->GetCreditsUnlocked();

        mMenuComponent.SetupMenu(KI_NUM_MENU_ITEMS, true);   // X360 `li r4, 7 ; li r5, 1`

        if (!mbCreditsUnlockedOnEnter)
        {
            mMenuComponent.DisableSelectable(KI_MENU_ROW_CREDITS);
        }

        // An equality exit test: ARTIST closes the loop with `cmpw ; bne` (@0x824BCE7C).
        for (s32 liIndex = 0; liIndex != KI_NUM_MENU_ITEMS; ++liIndex)
        {
            mMenuComponent.SetText(liIndex, KAPC_MENU_TEXT[liIndex]);
        }
    }

    // ---- InputSponsorProductCode @0x824CCFC0 ---------------------------------------
    // Ask the GUI module for the on-screen keyboard and park the screen until the
    // response (event 142) arrives.
    void CrashNavSettings::InputSponsorProductCode()
    {
        CgsGui::GuiEvent<KI_EVENT_KEYBOARD_REQUEST> lKeyboardRequest;   // { 1, 141, 12 } ch40 16
        mpStateInterface->OutputGuiEvent(lKeyboardRequest);

        mpGuiKeyboard                     = 0;      // `stw r11, 0x1284`
        mKeyboardListener.mbKeyboardClosed = false; // `stb r11, 0x12A0`
        mKeyboardListener.mbNewData        = false; // `stb r11, 0x12A1`
        meState                            = E_STATE_PRODUCT_CODE_INPUT;   // `stw r10(4), 0x38`
    }

    // ---- SteelWheelsSponsorCode @0x824B76B8 ----------------------------------------
    // Validate a typed sponsor product code against the SKU's rule. The code must be as long as
    // the 19-character mask "L##L #L#L LL#L ##L#" (ARTIST 0x82067AD0; L == A-Z, # == 0-9, the
    // spaces literal). SKU 1 and 2 (the two European SKUs) accept exactly "Z891 4K88 IN25 79AA"
    // (0x82067ABC); SKU 0 accepts anything that fits the mask; every other SKU rejects.
    bool CrashNavSettings::SteelWheelsSponsorCode(const char* lpacProductCode)
    {
        CGS_ASSERT_STREAM_AT(lpacProductCode != 0, "NULL match product code string", CGS_ARTIST_FILE, 612);   // cpp:612

        bool lbMatch = false;
        char* lFormat = "L##L #L#L LL#L ##L#";   // ARTIST 0x82067AD0
        if (std::strlen(lpacProductCode) != std::strlen(lFormat))
        {
            return false;
        }

        switch (CgsSystem::HardwareSku::GetSku())
        {
        case CgsLanguage::E_SKU_EURO_1:
        case CgsLanguage::E_SKU_EURO_2:
            if (std::strcmp(lpacProductCode, "Z891 4K88 IN25 79AA") == 0)   // ARTIST 0x82067ABC
            {
                lbMatch = true;
            }
            break;

        case CgsLanguage::E_SKU_US:
            lbMatch = true;
            for (u32 luIndex = 0; luIndex < std::strlen(lpacProductCode) && lbMatch; ++luIndex)
            {
                const char lChar = lpacProductCode[luIndex];
                switch (lFormat[luIndex])
                {
                case '#':
                    if (lChar < '0' || lChar > '9')
                        lbMatch = false;
                    break;
                case 'L':
                    if (lChar < 'A' || lChar > 'Z')
                        lbMatch = false;
                    break;
                default:
                    if (lChar != ' ')
                        lbMatch = false;
                    break;
                }
            }
            break;

        default:
            break;
        }
        return lbMatch;
    }

    // ---- OnInputSponsorProductCode @0x824CD030 -------------------------------------
    // Match the typed code against the twelve sponsor codes whose car slot is available, apply the per-SKU codes, then
    // unlock the slot's car or say why it stays locked.
    void CrashNavSettings::OnInputSponsorProductCode(const char* lpcProductCodeString)
    {
        bool lbProductCodeMatch = false;   // DWARF cpp:675
        u32  luIndex;                      // DWARF cpp:676

        if (lpcProductCodeString != 0)
        {
            for (luIndex = 0; luIndex < BrnResource::VehicleList::KI_SPONSOR_CAR_COUNT; ++luIndex)
            {
                CGS_ASSERT_STREAM_AT(KAPC_SPONSOR_PRODUCT_CODES_TEXT[luIndex] != 0, "NULL match product code string",
                                     CGS_ARTIST_FILE, 701);   // ARTIST 0x824CD0E4

                if (BrnResource::VehicleList::KAPC_SPONSOR_CAR[luIndex].mbAvailable)
                {
                    if (std::strcmp(KAPC_SPONSOR_PRODUCT_CODES_TEXT[luIndex], lpcProductCodeString) == 0)
                    {
                        lbProductCodeMatch = true;
                        break;
                    }
                }
            }

            // The table's own word is not a valid code on the US SKU, and no table word is on the European ones.
            if (lbProductCodeMatch)
            {
                switch (CgsSystem::HardwareSku::GetSku())
                {
                case CgsLanguage::E_SKU_US:
                    if (std::strcmp(lpcProductCodeString, "metalwheel") == 0)
                    {
                        lbProductCodeMatch = false;
                    }
                    break;

                case CgsLanguage::E_SKU_EURO_1:
                case CgsLanguage::E_SKU_EURO_2:
                    lbProductCodeMatch = false;
                    break;

                default:
                    break;
                }
            }

            if (SteelWheelsSponsorCode(lpcProductCodeString))
            {
                for (luIndex = 0; luIndex < BrnResource::VehicleList::KI_SPONSOR_CAR_COUNT; ++luIndex)
                {
                    if (std::strcmp(KAPC_SPONSOR_PRODUCT_CODES_TEXT[luIndex], "metalwheel") == 0)
                    {
                        lbProductCodeMatch = true;
                        break;
                    }
                }
            }

            bool lbGameStopCarMatch   = false;   // DWARF cpp:739
            bool lbMicroManiaCarMatch = false;   // DWARF cpp:740

            switch (CgsSystem::HardwareSku::GetSku())
            {
            case CgsLanguage::E_SKU_EURO_1:
            case CgsLanguage::E_SKU_EURO_2:
                if (std::strcmp(lpcProductCodeString, "B179 8M20 XA09 80FF") == 0)   // ARTIST 0x8206A040
                {
                    lbGameStopCarMatch = true;
                }
                break;

            default:
                break;
            }

            if (lbGameStopCarMatch)
            {
                for (luIndex = 0; luIndex < BrnResource::VehicleList::KI_SPONSOR_CAR_COUNT; ++luIndex)
                {
                    if (std::strcmp(KAPC_SPONSOR_PRODUCT_CODES_TEXT[luIndex], "gamestop") == 0)
                    {
                        lbProductCodeMatch = true;
                        break;
                    }
                }
            }
            else if (CgsSystem::HardwareSku::GetSku() == CgsLanguage::E_SKU_EURO_2)
            {
                CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 793);   // ARTIST 0x824CD304

                if (mpGuiCache->GetLanguage() == CgsLanguage::E_LANGUAGE_FRENCH)   // ARTIST 0x824CD328
                {
                    if (std::strcmp(lpcProductCodeString, "H211 1Z99 LZ00 00BB") == 0)   // ARTIST 0x8206A02C
                    {
                        lbMicroManiaCarMatch = true;
                    }
                }
            }

            if (lbMicroManiaCarMatch)
            {
                for (luIndex = 0; luIndex < BrnResource::VehicleList::KI_SPONSOR_CAR_COUNT; ++luIndex)
                {
                    if (std::strcmp(KAPC_SPONSOR_PRODUCT_CODES_TEXT[luIndex], "micromania") == 0)
                    {
                        lbProductCodeMatch = true;
                        break;
                    }
                }
            }
        }

        if (lbProductCodeMatch)
        {
            const WorldDataController* lpWorldDataController = mpGuiCache->GetWorldDataController();   // DWARF cpp:809
            CGS_ASSERT_AT(lpWorldDataController != 0, "lpWorldDataController != NULL", CGS_ARTIST_FILE, 827);

            const BrnResource::VehicleList* lpVehicleList = lpWorldDataController->GetVehicleList();   // :812
            CGS_ASSERT_AT(lpVehicleList != 0, "lpVehicleList != NULL", CGS_ARTIST_FILE, 830);

            const BrnResource::VehicleListEntry* lpVehicleListEntry =
                lpVehicleList->GetVehicleData(BrnResource::VehicleList::KAPC_SPONSOR_CAR[luIndex].mCarId);   // :815
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry != NULL", CGS_ARTIST_FILE, 833);

            const BrnProgression::Profile* lpProgressionProfile = mpGuiCache->GetProgressionProfile();   // :818
            CGS_ASSERT_AT(lpProgressionProfile != 0, "lpProgressionProfile != NULL", CGS_ARTIST_FILE, 836);

            const BrnProgression::CarData* lpCarData =
                lpProgressionProfile->FindCar(BrnResource::VehicleList::KAPC_SPONSOR_CAR[luIndex].mCarId);   // :821

            char lacCarNameId[13];   // :825
            CgsIDConvertToString(BrnResource::VehicleList::KAPC_SPONSOR_CAR[luIndex].mCarId, lacCarNameId);

            char lacCarNameStringId[32];   // :828
            CgsCore::SPrintf(lacCarNameStringId, sizeof(lacCarNameStringId) - 1, "CAR_%s", lacCarNameId);
            lacCarNameStringId[sizeof(lacCarNameStringId) - 1] = 0;

            if (lpCarData != 0)
            {
                GuiOverlayRequest lProductCodeAlreadyUnlockOverlayRequest;   // :835
                lProductCodeAlreadyUnlockOverlayRequest.Construct("CNSpnsrUnlkA");
                lProductCodeAlreadyUnlockOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, lacCarNameStringId);
                mpStateInterface->OutputGuiEvent(lProductCodeAlreadyUnlockOverlayRequest);
            }
            else
            {
                const BrnResource::VehicleListEntryGamePlayData* lpGameplayData = lpVehicleListEntry->GetGamePlayData();   // :843
                CGS_ASSERT_AT(lpGameplayData != 0, "lpGameplayData != NULL", CGS_ARTIST_FILE, 861);

                // ARTIST 0x824CD5F0..0x824CD600: the profile's rank against the entry's stat byte +1.
                if (lpProgressionProfile->GetCurrentProgressionRank() >=
                    lpGameplayData->GetStat(BrnResource::VehicleListEntryGamePlayData::E_PLAYERSTATS_SPEED))
                {
                    GuiOverlayRequest lProductCodeUnlockOverlayRequest;   // :849
                    lProductCodeUnlockOverlayRequest.Construct("CNSpnsrUnlk");
                    lProductCodeUnlockOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, lacCarNameStringId);
                    mpStateInterface->OutputGuiEvent(lProductCodeUnlockOverlayRequest);

                    GuiRequestCarUnlockEvent lGuiRequestCarUnlockEvent;   // :855
                    lGuiRequestCarUnlockEvent.mCarModelId = BrnResource::VehicleList::KAPC_SPONSOR_CAR[luIndex].mCarId;
                    mpStateInterface->OutputGuiEvent(lGuiRequestCarUnlockEvent);
                }
                else
                {
                    GuiOverlayRequest lProductCodeUnlockWrongRankOverlayRequest;   // :862
                    lProductCodeUnlockWrongRankOverlayRequest.Construct("CNSpnsrUnlkP");
                    lProductCodeUnlockWrongRankOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, lacCarNameStringId);

                    char lacProgressionRankName[32];   // :865
                    CgsCore::SPrintf(lacProgressionRankName, sizeof(lacProgressionRankName) - 1, "RANK_%d",
                                     lpGameplayData->GetStat(BrnResource::VehicleListEntryGamePlayData::E_PLAYERSTATS_SPEED));
                    lacProgressionRankName[sizeof(lacProgressionRankName) - 1] = 0;
                    lProductCodeUnlockWrongRankOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, lacProgressionRankName);
                    mpStateInterface->OutputGuiEvent(lProductCodeUnlockWrongRankOverlayRequest);

                    GuiRequestCarUnlockEvent lGuiRequestCarUnlockEvent;   // :872
                    lGuiRequestCarUnlockEvent.mCarModelId = BrnResource::VehicleList::KAPC_SPONSOR_CAR[luIndex].mCarId;
                    mpStateInterface->OutputGuiEvent(lGuiRequestCarUnlockEvent);
                }
            }
        }
        else
        {
            GuiOverlayRequest lProductCodeUnlockFailedOverlayRequest;   // :880
            lProductCodeUnlockFailedOverlayRequest.Construct("CNSpnsrUnlkF");
            mpStateInterface->OutputGuiEvent(lProductCodeUnlockFailedOverlayRequest);
        }
    }

    // ---- HandleControllerInput @0x824D90E8 -----------------------------------------
    // ⭐⭐ THE SOFT-LOCK FIX LIVES IN THE 45/50 ARM. Note the structure the console has and
    // this reproduces: 45/50 (leave + resume) and 54/55 (the tab shuffle) are handled
    // BEFORE the `meState == E_STATE_MAIN` gate, so they work from every internal state --
    // including the two sponsor-code states. There is no reachable state in which this
    // screen cannot be left.
    void CrashNavSettings::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        // DWARF cpp:361: the one local is lpControllerEvent; the action id is read from it at each use (ARTIST
        // reloads `lwz 4(r4)` at 0x824D90F4 and again at 0x824D9170).
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =
            reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);

        // The credits cheat: only the four d-pad actions advance (or reset) the stage, and
        // reaching the terminator sets the profile flag. `stbx r30, ...` with r30 == 1.
        if (lpControllerEvent->miButtonId >= E_GAMEINPUTACTIONS_GUI_UP &&
            lpControllerEvent->miButtonId <= E_GAMEINPUTACTIONS_GUI_RIGHT)
        {
            if (KAI_CREDITS_UNLOCK_SEQUENCE[miCreditsButtonSequenceStage] != KI_CREDITS_SEQUENCE_END)
            {
                if (lpControllerEvent->miButtonId != KAI_CREDITS_UNLOCK_SEQUENCE[miCreditsButtonSequenceStage])
                {
                    miCreditsButtonSequenceStage = 0;
                }
                else
                {
                    ++miCreditsButtonSequenceStage;
                }
            }
            if (KAI_CREDITS_UNLOCK_SEQUENCE[miCreditsButtonSequenceStage] == KI_CREDITS_SEQUENCE_END)
            {
                // DWARF's call list names GuiCache::UnlockCredits (BrnGuiCache.h:1610, header-inline); ARTIST inlines its
                // one store (0x824D915C..0x824D916C: mpProfile at +0x405C, the byte at +0x1CD14).
                mpGuiCache->UnlockCredits();
            }
        }

        switch (lpControllerEvent->miButtonId)
        {
        // The case groups follow ARTIST's jump-table layout (ids 45..55 at 0x824D9198): the two shoulder arms at
        // 0x824D91C4 / 0x824D91DC, then the START / CANCEL group at 0x824D91F4, then the default at 0x824D925C.
        case E_GAMEINPUTACTIONS_GUI_LSHOULDER:
            SendStateEvent("TOGGLE_LEFT");             // CN_SETTINGS(8) -> CN_D_DETAIL(111)
            break;

        case E_GAMEINPUTACTIONS_GUI_RSHOULDER:
            SendStateEvent("TOGGLE_RIGHT");            // CN_SETTINGS(8) -> ON_PLAY(12)
            break;

        case E_GAMEINPUTACTIONS_GUI_START:
        case E_GAMEINPUTACTIONS_GUI_CANCEL:
        {
            // ⭐ THE RESUME, in the console's own order: the state event FIRST, then the
            // two records that restart the simulation, then the "screen done" marker.
            SendStateEvent("GO_BACK");                 // CN_SETTINGS(8) -> INGAME(4)

            CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
            lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
            mpStateInterface->OutputGuiEvent(lSuspensionEvent);

            GuiEventActivateCrashNav lActivateCrashNav;  // <- THE UNPAUSE
            lActivateCrashNav.muActivate = 1u;
            lActivateCrashNav.muParam = 0;
            mpStateInterface->OutputGuiEvent(lActivateCrashNav);   // {8, 191, 12} + payload, channel 40

            CgsGui::GuiEvent<KI_EVENT_SCREEN_CLOSED_533> lDone;
            mpStateInterface->OutputGuiEvent(lDone);
            break;
        }

        default:
            if (meState != E_STATE_MAIN)
            {
                break;
            }

            switch (lpControllerEvent->miButtonId)
            {
            case E_GAMEINPUTACTIONS_GUI_UP:
                mMenuComponent.HighlightPrevious();    // menu vtable +0x38
                break;

            case E_GAMEINPUTACTIONS_GUI_DOWN:
                mMenuComponent.HighlightNext();        // menu vtable +0x34
                break;

            case E_GAMEINPUTACTIONS_GUI_SELECT:
                // `lbz r11, 0xE5(r31) ; extsb ; cmplwi 6` -- the compare is UNSIGNED after
                // the sign-extend, so the "no highlight" -1 falls to the default arm.
                switch (mMenuComponent.miHighlightedIndex)
                {
                case KI_MENU_ROW_PROFILE:
                    if (XUserGetSigninState(
                            static_cast<DWORD>(mpGuiCache->GetActiveControllerIndex())) == eXUserSigninState_NotSignedIn)
                    {
                        GuiOverlayRequest lWire;
                        lWire.Construct("PRONoSaveLd");
                        mpStateInterface->OutputGuiEvent(lWire);
                    }
                    else
                    {
                        SendStateEvent("TO_PROFILE");
                    }
                    break;

                case KI_MENU_ROW_OPTIONS:
                    SendStateEvent("TO_OPTIONS");
                    break;

                case KI_MENU_ROW_TRAX:
                    SendStateEvent("TO_TRAX");
                    break;

                case KI_MENU_ROW_COLOUR:
                    SendStateEvent("TO_COLOUR");
                    break;

                case KI_MENU_ROW_CREDITS:
                    // The row is disabled while the flag is clear, so this second guard is
                    // the console's belt-and-braces; kept. (ARTIST lays the arms out PROFILE, OPTIONS, TRAX,
                    // COLOUR, CREDITS, ACCOUNT_MAN, SPONSOR_CODE: jump table 0x824D92A8, arms 0x824D92C4..0x824D9398.)
                    if (mbCreditsUnlockedOnEnter)
                    {
                        SendStateEvent("TO_CREDITS");
                    }
                    break;

                case KI_MENU_ROW_ACCOUNT_MAN:
                    SendStateEvent("TO_ACCT_MAN");
                    break;

                case KI_MENU_ROW_SPONSOR_CODE:
                    // While the autosave icon is on screen the OSK cannot be raised, so
                    // only remember that the prompt is wanted; Update re-issues it as
                    // soon as the icon clears (`lbzx r11, r11, 0x12F09`).
                    if (mpGuiCache->IsAutosaveIconVisible())
                    {
                        meState = E_STATE_PRODUCT_CODE_INPUT_PENDING;
                    }
                    else
                    {
                        InputSponsorProductCode();
                    }
                    break;

                default:
                    break;
                }
                break;

            default:
                break;
            }
            break;
        }
    }

    // ---- Update @0x824DE0D8 --------------------------------------------------------
    void CrashNavSettings::Update()
    {


        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                HandleControllerInput(lpEvent);
                break;

            case KI_EVENT_APT_TRIGGER:
                HandleTriggers(lpEvent);
                break;

            case KI_EVENT_GUI_CACHE:
                HandleGuiCacheEvent(lpEvent);
                break;

            case KI_EVENT_KEYBOARD_RESPONSE:
            {
                const GuiEventKeyboardResponse* lpKeyboardResponse =
                    reinterpret_cast<const GuiEventKeyboardResponse*>(lpEvent);
                CGS_ASSERT_AT(lpKeyboardResponse->lpKeyboard != 0, "lpKeyboardResponse->lpKeyboard", CGS_ARTIST_FILE, 237);   // cpp:237

                mpGuiKeyboard = lpKeyboardResponse->lpKeyboard;   // `stw r11, 0x1284` -- a real store

                // DWARF lpcDialogHeading (cpp:238): looked up first, then converted into the dialog buffer.
                const CgsUnicode::CgsUtf8* lpcDialogHeading =
                    mpStateInterface->GetLanguageManager()->FindString("SPONSOR_CAR_INPUT_CODE");
                CgsUnicode::ConvertUtf8ToUtf16(lpcDialogHeading, macDialogHeading);
                macDefaultHeading[0] = 0;
                macTitleHeading[0] = 0;
                mpGuiKeyboard->Show(macDefaultHeading, macTitleHeading,
                                    macDialogHeading, mKeyboardListener);
                break;
            }

            case KI_EVENT_493_CONSUMED:
                // Observed so it is not "unexpected"; the X360 arm is empty.
                break;

            default:
                // ARTIST 0x824DE1A8..0x824DE248: dev-only "Unexpected event received : <id> in <file> at
                // line 262" stream (li r4,0x106), behind CgsDev::Message::gxMessageFilterFlags & 1.
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "Unexpected event received : " << liEventId
                        << " in " << CGS_ARTIST_FILE
                        << " at line " << 262 << "\n";
                }
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
        mpInGuiEventQueue->Clear();

        // Rung 0 -> 1: once the screen's own apt resource is in, hand the menu's expected
        // components to the cache and start the movie.
        if (meState == E_STATE_LOADING_SCREEN && mpGuiCache != 0)
        {
            if (mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad,
                                                     static_cast<u32>(miNumResourcesToLoad)))
            {
                mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                mMenuComponent.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KI_RESOURCE_ID_SETTINGS],
                                               KI_APT_DISPLAY_LEVEL);
                meState = E_STATE_INITIALISING_COMPONENTS;
            }
        }

        // Rung 1 -> 2: once every expected apt component has initialised, fill the rows and
        // ask the network layer for the news/TOS state.
        if (meState == E_STATE_INITIALISING_COMPONENTS && mpGuiCache != 0)
        {
            if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
            {
                ShowMenu();
                meState = E_STATE_MAIN;

                GuiEventNetworkNewsAndTOS lNewsAndTOSEvent;
                lNewsAndTOSEvent.meEventType = GuiEventNetworkNewsAndTOS::E_EVENT_TYPE_RELEASE;
                mpStateInterface->OutputGuiEvent(lNewsAndTOSEvent);
            }
        }

        mMenuComponent.Update();   // component vtable slot 5 (+0x14)

        // The deferred sponsor prompt: re-issue it as soon as the autosave icon clears.
        if (meState == E_STATE_PRODUCT_CODE_INPUT_PENDING &&
            !mpGuiCache->IsAutosaveIconVisible())
        {
            InputSponsorProductCode();
        }

        // The keyboard closed: consume the result and go back to the main state whether or
        // not anything was typed.
        if (meState == E_STATE_PRODUCT_CODE_INPUT && mKeyboardListener.HasJustClosed())
        {
            char* lpacProductCode = mKeyboardListener.FillString();
            meState = E_STATE_MAIN;
            OnInputSponsorProductCode(lpacProductCode);
        }
    }
}

#undef CGS_ARTIST_FILE
