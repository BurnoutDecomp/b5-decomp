#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiHudMessageListType.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiHudMessageList.h"  // CgsGui::GuiHudMessageListResource
#include "rw/rwcore_structs.h"   // rw::Resource complete for the body
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsResource::HudMessageListResourceType::FixDown   @ 0x82846648
//   CgsResource::HudMessageListResourceType::GetTypeID @ 0x828465D0
//
// FixDown is the inverse (save-time) relocation: it subtracts the delta (the
// rw::Resource's load base) from every one of the `count` (offset 4) entry pointers,
// then from the table base pointer (offset 8) itself.

namespace CgsResource
{
    static const uint32_t KU_HUD_MESSAGE_LIST_RESOURCE_TYPE_ID = 45;

    uint32_t HudMessageListResourceType::GetTypeID() const
    {
        return KU_HUD_MESSAGE_LIST_RESOURCE_TYPE_ID;
    }

    // FixUp @0x82846638 (DWARF CgsGuiHudMessageListType.cpp:114): a single tail call into the list resource's FixUp.
    void HudMessageListResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        static_cast<CgsGui::GuiHudMessageListResource*>(lpResource)->FixUp(
            CgsResource::GetLoadBase(lBaseResource));
    }

    // DWARF CgsGuiHudMessageListType.cpp:137 luBaseValue (:139), lpHudMessageListResource (:141). The list's
    // FixDown (DWARF CgsGuiHudMessageList.cpp) is expanded here, as in HudMessageResourceType::FixDown.
    void HudMessageListResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        const uint32_t luBaseValue = CgsResource::GetLoadBase(lBaseResource);

        CgsGui::GuiHudMessageListResource* lpHudMessageListResource =
            static_cast<CgsGui::GuiHudMessageListResource*>(lpResource);

        lpHudMessageListResource->FixDown(luBaseValue, true);
    }
}
