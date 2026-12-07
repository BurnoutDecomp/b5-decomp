#include "SharedClasses/DataLists/BrnPopupController.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress / CgsIDUnCompress / KI_CGSID_STRING_LEN
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // StrStreamBase operator<<
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"  // CgsResource::Events::AcquireResourceResponse
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"    // CgsResource::ResourceHandle (the bind)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // BrnGui::GuiOverlayFullInfoResponse

#include <cstring>   // memcpy

#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/DataLists/BrnPopupController.cpp"

// BrnResource::PopupController: GetIndexFromPopupHash, AddPopupResource and GetPopup.
// Construct has no body in the image (see the header).

namespace BrnResource
{
// Linear-scan the loaded popup table for the record whose 64-bit
// name-id hash matches lPopupId; -1 when the table is empty or the hash is absent.
// The not-loaded guard (cpp:142) is non-gating.
s32 PopupController::GetIndexFromPopupHash(CgsID lPopupId) const
{
    CGS_ASSERT_STREAM_AT(mbIsPopupLoaded == true, "Trying to use a popup resource before it is loaded",
                         CGS_ARTIST_FILE, 142); // ARTIST 0x8267D750

    s32 liIndex;
    const s32 liTotal = mPopupsPtr->miPopupCount;
    for (liIndex = 0; liIndex < liTotal; ++liIndex)
    {
        if (mPopupsPtr->mppPopupData[liIndex]->mNameId == lPopupId)
            return liIndex;
    }
    return -1;
}

// Bind the controller to a freshly-acquired popup resource bundle.
// Asserts the controller is not already holding one, then binds mPopupsPtr to the
// ResourceHandle the pool reply carries and latches the
// loaded flag. Called by BrnResource::GameDataModule::PreparePopups.
void PopupController::AddPopupResource(const CgsResource::Events::AcquireResourceResponse* lpResource)
{
    CGS_ASSERT(!mbIsPopupLoaded, "Trying to use a popup resource when one is already being used");   // cpp:122

    // The console binds from the response's handle pair ({mpResourceMemory, mpSourceEntry},
    // CreateFromHandle on response +0x18); spelled by name through the ResourcePtr
    // assign-from-handle, which is the same CreateFromHandle.
    CgsResource::ResourceHandle lHandle;
    lHandle = lpResource->GetHandle();
    // DWARF CgsResourceIOEvents.h:816 GetHandle()
    mPopupsPtr = lHandle;
    mbIsPopupLoaded = true;
}

// Resolve the popup named by lpOverlayInfo->mNameId and stamp its record
// into the overlay-info response. Falls back to the "TestPopup" default when the hash is
// absent; returns false only when even the default is missing. Called by
// BrnGui::GuiOverlaysDirector::SetUpOverlayInfo.
bool PopupController::GetPopup(BrnGui::GuiOverlayFullInfoResponse* lpOverlayInfo) const
{
    CGS_ASSERT_AT(lpOverlayInfo, "lpOverlayInfo", CGS_ARTIST_FILE, 57); // ARTIST 0x8267EBD0
    CGS_ASSERT_STREAM_AT(mbIsPopupLoaded == true, "Trying to use a popup resource before it is loaded",
                         CGS_ARTIST_FILE, 58); // ARTIST 0x8267EC50 tests the loaded byte against 1.

    s32 liIndex = GetIndexFromPopupHash(lpOverlayInfo->mNameId);   // cpp:60
    if (liIndex == -1)
    {
        char lacCurrentHash[KI_CGSID_STRING_LEN];                 // cpp:63
        CgsIDUnCompress(lpOverlayInfo->mNameId, lacCurrentHash);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Popup not found with hash : " << lacCurrentHash << "\n";

        liIndex = GetIndexFromPopupHash(CgsIDCompress("TestPopup"));
        if (liIndex == -1)
        {
            CGS_FAIL_AT("Can't find default popup to display", CGS_ARTIST_FILE, 72); // ARTIST 0x8267ECF8
            return false;
        }
    }

    // Stamp the located popup record into the overlay response. The two records share the
    // leading name/style/icon/title/message layout but place the button-id spans at
    // different offsets, so the copy is field-for-field (per-field copies).
    const CgsGui::GuiPopup* lpCurrentPopup = mPopupsPtr->mppPopupData[liIndex];   // cpp:80

    memcpy(lpOverlayInfo->macTitleId,   lpCurrentPopup->macTitleId,   CgsGui::GuiPopup::MKI_MAX_LENGTH_OF_STRING_ID);
    memcpy(lpOverlayInfo->macMessageId, lpCurrentPopup->macMessageId, CgsGui::GuiPopup::MKI_MAX_LENGTH_OF_STRING_ID);
    memcpy(lpOverlayInfo->macButton1Id, lpCurrentPopup->macButton1Id, CgsGui::GuiPopup::MKI_MAX_LENGTH_OF_STRING_ID);
    memcpy(lpOverlayInfo->macButton2Id, lpCurrentPopup->macButton2Id, CgsGui::GuiPopup::MKI_MAX_LENGTH_OF_STRING_ID);

    memcpy(lpOverlayInfo->macName, lpCurrentPopup->macName, sizeof(lpCurrentPopup->macName));  // 13 bytes
    lpOverlayInfo->meStyle = lpCurrentPopup->meStyle;
    lpOverlayInfo->meIcon  = lpCurrentPopup->meIcon;
    return true;
}
}
