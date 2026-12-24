// ARTIST's AddGuiOutEvent<GuiEventSetSku> / <GuiEventSetLanguageNotification> (0x82866148 / 0x82866200) are the
// copies this unit publishes, and they load the relative spelling of CgsGuiModuleIO.h's path (the header's default
// is the lowercased absolute one the Gui units load): define it before the header's first include.
#define CGS_ARTIST_CGSGUIMODULEIO_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/CgsGuiModuleIO.h"
// The start-up constants of these headers are the unit's, in this order (ARTIST 0x82CD2DB4..0x82CD2E1C).
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "GameShared/GameClasses/Language/CgsSku.h"
#include "GameShared/GameClasses/System/CgsHardwareSku.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                              // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"                     // GuiEventSetSku / GuiEventSetLanguageNotification
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"                          // CgsGuiModuleIO::OutputBuffer::AddGuiOutEvent<>
#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"                  // ModelIO::InputBuffer::AddResourceRequests
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"  // GuiEventLoadRequest (the ch-39 record)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"               // CgsResource::ID::HashString

// CgsLanguage::Sku member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// This TU homes the five field-init / setter / hardware-delegate functions of the GUI
// language/SKU selector:
//
//   Construct     @ 0x828607F0  field init (+ null-module assert)
//   FindLanguage  @ 0x828608C0  tail-call CgsSystem::HardwareSku::FindLanguage
//   FindSku       @ 0x828608C8  tail-call CgsSystem::HardwareSku::GetSku
//   SetSku        @ 0x828608B0  meSku = sku; mbSendSku = true
//   SetLanguage   @ 0x82860F20  meLanguage = lang; mbLoadRequest = mbSendLanguage = true
//
// The sixth ledger function, Update @ 0x828662B8, is homed below: its two former blockers
// are resolved -- the single-event AddGuiOutEvent<> instances + both event types are
// committed (CgsGuiModuleIO.h / CgsGuiEventTypeDefs.h), and the two per-language rodata
// tables were RECOVERED from the ARTIST i64 (idat dump, independently RE-VERIFIED
// byte-for-byte 2026-08-04): the 32-byte-stride file-to-load slots @0x820E5AD0 and
// resource-name slots @0x820E5DD0, indexed by ELanguage (unpopulated slots are empty ==
// unsupported languages). The DWARF (CgsSku.h:176/:177) names them
// mapcSupportedLanguageFilenames / mapcSupportedLanguageResources -- private statics of Sku.

namespace CgsLanguage
{
    // X360 0x828607F0. The X360 null-module check uses the StrStream assert front-end
    // (BeginAssert / StrStream "Invalid gui module pointer" / FireAssert / EndAssert); the
    // house CGS_ASSERT substitution carries the same null-pointer guard and message. The X360
    // baked file/line ("..\\..\\..\\GameShared\\GameClasses\\Language/CgsSku.cpp", 158) are
    // discarded per project convention.
    //
    // Field init (store-for-store): meLanguage = meLoadedLanguage = E_LANGUAGE_ENGLISH_US(7);
    // miWaitForUnload = 0; mpGuiModule = lpGuiModule; mbLoaded = mbLoadRequest = mbSendLanguage
    // = 0. (meSku is intentionally NOT initialised by the X360 ctor.) The two ELanguage fields
    // are seeded to the literal 7 the asm stores (li r11,7; stw r11,0; stw r11,4) -- the
    // E_LANGUAGE_ENGLISH_US slot.
    void Sku::Construct(CgsGui::GuiModule* lpGuiModule)
    {
        CGS_ASSERT_STREAM_AT(lpGuiModule != 0, "Invalid gui module pointer", "..\\..\\..\\GameShared\\GameClasses\\Language/CgsSku.cpp", 158);

        mpGuiModule     = lpGuiModule;        // +0x10  stw r26, 0x10(r27)
        mbLoaded        = false;              // +0x14  stb r29(0), 0x14(r27)
        mbLoadRequest   = false;              // +0x15  stb r29(0), 0x15(r27)
        mbSendLanguage  = false;              // +0x16  stb r29(0), 0x16(r27)
        miWaitForUnload = 0;                  // +0x08  stw r29(0), 8(r27)
        meLanguage      = E_LANGUAGE_ENGLISH_US; // +0x00  stw r11(7), 0(r27)
        meLoadedLanguage = E_LANGUAGE_ENGLISH_US; // +0x04 stw r11(7), 4(r27)
    }

    // X360 0x828608C0: `b CgsSystem::HardwareSku::FindLanguage` -- a pure tail-call thunk.
    ELanguage Sku::FindLanguage()
    {
        return static_cast<ELanguage>(CgsSystem::HardwareSku::FindLanguage());
    }

    // X360 0x828608C8: `b CgsSystem::HardwareSku::GetSku` -- a pure tail-call thunk.
    ESku Sku::FindSku()
    {
        return static_cast<ESku>(CgsSystem::HardwareSku::GetSku());
    }

    // X360 0x82860F20. meLanguage = lang; mbLoadRequest = 1; mbSendLanguage = 1.
    //   stw r4, 0(r3)    -> meLanguage    (+0x00)
    //   stb r11(1), 0x15 -> mbLoadRequest (+0x15)
    //   stb r11(1), 0x16 -> mbSendLanguage(+0x16)
    void Sku::SetLanguage(CgsLanguage::ELanguage leLanguage)
    {
        meLanguage     = leLanguage;
        mbLoadRequest  = true;
        mbSendLanguage = true;
    }

    // X360 0x828608B0. meSku = sku; mbSendSku = 1.
    //   stw r4, 0xC(r3)  -> meSku     (+0x0C)
    //   stb r11(1), 0x17 -> mbSendSku (+0x17)
    void Sku::SetSku(CgsLanguage::ESku leSku)
    {
        meSku     = leSku;
        mbSendSku = true;
    }

    // ---- the per-language rodata tables (recovered from the ARTIST i64) --------------
    // DWARF CgsSku.h:176/:177 -- private statics of Sku, declared in CgsSku.h. 32-byte-
    // stride char slots indexed by ELanguage. The FILENAME table (@X360 0x820E5AD0) feeds
    // the request's mpacFileToLoad (the module's container template [13] formats
    // "Language\%s.bundle"); the RESOURCE names (@X360 0x820E5DD0) feed the request's
    // hashed resource id (the "%s.lang" acquire). Empty slots = unsupported languages.
    // Contents dumped from the ARTIST i64 and re-verified byte-for-byte (2026-08-04);
    // the populated slots are exactly the 7 KI_SKU_LANGUAGES: EN-US/EN-UK/FR/DE/IT/JP/ES.
    const char Sku::mapcSupportedLanguageFilenames[E_LANGUAGE_TOTAL][32] =
    {
        "",     "",     "",     "",     "",     "",     "",     "0001",   // 7  ENGLISH_US
        "0002", "",     "0003", "0006", "",     "",     "",     "0005",   // 8  ENGLISH_UK .. 15 ITALIAN
        "0007", "",     "",     "",     "",     "",     "0004", "",       // 16 JAPANESE .. 22 SPANISH
    };
    const char Sku::mapcSupportedLanguageResources[E_LANGUAGE_TOTAL][32] =
    {
        "",              "", "", "", "", "", "", "english.lang",
        "english_uk.lang", "", "french.lang", "german.lang", "", "", "", "italian.lang",
        "japanese.lang", "", "", "", "", "", "spanish.lang", "",
    };

    // X360 0x828662B8. The per-frame language/SKU pump GuiModule::Update drives:
    //   1. a pending language change with the previous bundle still loaded posts the
    //      previous language's UNLOAD request (type 12) and arms a 10-frame unload
    //      dwell (miWaitForUnload);
    //   2. once the dwell has elapsed, the pending language posts its LOAD request
    //      and becomes the loaded language (the trailing decrement runs once more
    //      after the load frame, exactly as the asm does);
    //   3. a pending SKU notification publishes GuiEventSetSku (event 27);
    //   4. a pending language notification publishes GuiEventSetLanguageNotification
    //      (event 29).
    // The request record carries the hashed RESOURCE name ("english.lang") as the
    // resource id and the BUNDLE name ("0001") as the file to load. ARTIST
    // zero-extends the CRC32 before storing the 64-bit resource id.
    //
    // Locals and statement order follow DWARF (CgsSku.cpp:242 / :243 and :261 / :262: GuiEventLoadRequest lLoadRequest and
    // ID lLanguageResourceID in each request block; :282 lSkuEvent, :291 lLanguageNotificationEvent) and the PS3 line table
    // of Update (0xBBB514..: :245 / :264 the ID constructed first, :246..:250 / :265..:269 the request fields in the order
    // load/unload, type, file, request id, resource id, :253 / :254 and :271..:274 the flag stores, :280 and :289 the
    // `== true` tests of mbSendSku / mbSendLanguage that ARTIST compiles as `cmplwi r11,1`: 0x828663C8 / 0x828663EC).
    void Sku::Update(CgsGui::ModelIO::InputBuffer* lpModelInputBuffer,
                     CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        if (mbLoaded && mbLoadRequest)
        {
            CgsGui::GuiEventLoadRequest lLoadRequest;
            CgsResource::ID lLanguageResourceID;
            lLanguageResourceID.Construct(mapcSupportedLanguageResources[meLoadedLanguage]);
            lLoadRequest.meLoadUnload    = CgsGui::E_GUI_RESOURCEREQUEST_UNLOAD;
            lLoadRequest.meRequestType   = CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT_BUNDLE; // X360 li 12
            lLoadRequest.mpacFileToLoad  = mapcSupportedLanguageFilenames[meLoadedLanguage];
            lLoadRequest.muLoadRequestId = 0;
            lLoadRequest.muResourceId    = lLanguageResourceID.GetHash();
            lpModelInputBuffer->AddResourceRequests(lLoadRequest);
            mbLoaded        = false;
            miWaitForUnload = 10;
        }

        if (mbLoadRequest)
        {
            if (miWaitForUnload == 0)
            {
                CgsGui::GuiEventLoadRequest lLoadRequest;
                CgsResource::ID lLanguageResourceID;
                lLanguageResourceID.Construct(mapcSupportedLanguageResources[meLanguage]);
                lLoadRequest.meLoadUnload    = CgsGui::E_GUI_RESOURCEREQUEST_LOAD;
                lLoadRequest.meRequestType   = CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT_BUNDLE; // X360 li 12
                lLoadRequest.mpacFileToLoad  = mapcSupportedLanguageFilenames[meLanguage];
                lLoadRequest.muLoadRequestId = 0;
                lLoadRequest.muResourceId    = lLanguageResourceID.GetHash();
                lpModelInputBuffer->AddResourceRequests(lLoadRequest);
                mbLoaded         = true;
                mbLoadRequest    = false;
                meLoadedLanguage = meLanguage;
            }
            --miWaitForUnload;
        }

        if (mbSendSku == true)
        {
            CgsGui::GuiEventSetSku lSkuEvent;
            lSkuEvent.meSku = meSku;
            lpOutput->AddGuiOutEvent(lSkuEvent);
            mbSendSku = false;
        }

        if (mbSendLanguage == true)
        {
            CgsGui::GuiEventSetLanguageNotification lLanguageNotificationEvent;
            lLanguageNotificationEvent.meLanguage = meLanguage;
            lpOutput->AddGuiOutEvent(lLanguageNotificationEvent);
            mbSendLanguage = false;
        }
    }
}
