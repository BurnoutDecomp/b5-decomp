// ===================================================================================
// BrnGui::HelpBar  -- implementation
//   class:BrnGui::HelpBar
//
// Reconstructed from the console image; the assembly listing arbitrates over the decompiler
// output throughout. The constructor is compiler-generated (member construction only).
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/Components/BrnHelpBar.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                                // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                           // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptObjectController.h" // ObjectController
#include "GameSource/Gui/BrnGuiCache.h"                                           // GuiCache
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\shared\\components\\BrnHelpBar.h"
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnHelpBar.cpp".
#define CGS_ARTIST_BRNHELPBAR_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnHelpBar.cpp"
namespace BrnGui
{
    namespace
    {
        // Construct's per-item name buffer and format ("<bar name><index>").
        const s32  KI_ITEM_NAME_LENGTH    = 64;
    }

    const f32  HelpBar::KF_ITEMWIDTH_INVALID = -1.0f;
    const char HelpBar::KAC_WIDTHVAR_NAME[8] = "mfWidth";

    // ------------------------------------------------------------ Construct
    void HelpBar::Construct(const char* lacName, s32 liNumItems,
                            CgsGui::StateInterface* lpStateInterface, const char* lpcParentName)
    {
        // DWARF BrnHelpBar.cpp:52 / :53: the loop index and the item-name buffer are function-scope locals.
        s32 liIndex;
        char lacItemName[KI_ITEM_NAME_LENGTH];

        CGS_ASSERT_AT(lacName != 0, "lacName", CGS_ARTIST_BRNHELPBAR_FILE, 49);
        CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_BRNHELPBAR_FILE, 50);
        CGS_ASSERT_AT(liNumItems <= KI_MAX_HELPITEMS, "liNumItems <= KI_MAX_HELPITEMS", CGS_ARTIST_BRNHELPBAR_FILE, 51);

        miNumItems = liNumItems;
        for (liIndex = 0; liIndex < miNumItems; ++liIndex)
        {
            CgsCore::SPrintf(lacItemName, KI_ITEM_NAME_LENGTH, "%s%d", lacName, liIndex);
            maItems[liIndex].Construct(lacItemName, lpStateInterface, lpcParentName);
            maAnimators[liIndex].Construct(&maItems[liIndex]);
            mafItemWidths[liIndex] = KF_ITEMWIDTH_INVALID;
        }

        miNumUsedItems  = 0;
        mbItemInfoValid = false;
        mCurrentTime    = 0.0f;
        mBasePosition.SetZero();
        // The layout defaults are plain literals at their use: ARTIST loads each from its own pooled .rdata word
        // (0.4f 0x8200473C, 0.1f 0x82004014, 25.0f 0x82004FD8, -900.0f 0x8206CEB4) and DWARF names no constant for them.
        mfAnimationTime     = 0.4f;     // 0x8200473C
        mfDelayBetweenItems = 0.1f;     // 0x82004014
        mfSpacer            = 25.0f;    // 0x82004FD8
        mfStartX            = -900.0f;  // 0x8206CEB4
    }

    // ------------------------------------------------------------ Destruct
    void HelpBar::Destruct()
    {
        for (s32 liItem = 0; liItem < miNumItems; ++liItem)
            maAnimators[liItem].Destruct();
    }

    // ------------------------------------------------------------ SetupComponent
    void HelpBar::SetupComponent()
    {
        Animator* lpAnimator = &maAnimators[0];
        CGS_ASSERT_AT(lpAnimator != 0,
            "lpAnimator", CGS_ARTIST_BRNHELPBAR_FILE, 104 /* ARTIST 0x824E259C */);

        CgsGui::ObjectController* lpObjectController = lpAnimator->GetObjectController();
        CGS_ASSERT_AT(lpObjectController != 0,
            "lpObjectController", CGS_ARTIST_BRNHELPBAR_FILE, 107 /* ARTIST 0x824E25C4 */);

        mBasePosition = lpObjectController->GetPos();
    }

    // ------------------------------------------------------------ AppendExpectedAptComponent
    void HelpBar::AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        lpGuiCache->ClearExpectedControlledAptComponentList();

        // DWARF locals (_compile/BrnGuiSharedComponentUnity.cpp:1844): liComponent :475, lpAnimator :481, lpController :484.
        // ARTIST 0x824E26C8 registers each item under flow 0 (`li r4,0`): the leFlow parameter is not forwarded.
        for (s32 liComponent = 0; liComponent < miNumItems; ++liComponent)
        {
            Animator* lpAnimator = GetAnimator(liComponent);
            CGS_ASSERT_STREAM_AT(lpAnimator != 0, "Invalid animator", CGS_ARTIST_BRNHELPBAR_FILE, 482);

            CgsGui::ObjectController* lpController = lpAnimator->GetObjectController();
            CGS_ASSERT_STREAM_AT(lpController != 0, "Invalid controller object", CGS_ARTIST_BRNHELPBAR_FILE, 485);

            lpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, static_cast<u32>(GetItemNameHash(liComponent)));
            lpGuiCache->AppendExpectedControlledAptComponent(static_cast<u32>(GetItemNameHash(liComponent)),
                                                             lpController);
        }
    }

    // ------------------------------------------------------------ GetItemNameHash
    s32 HelpBar::GetItemNameHash(s32 liItem) const
    {
        CGS_ASSERT_STREAM_AT(liItem >= 0 && liItem < KI_MAX_HELPITEMS, "Invalid item index", CGS_ARTIST_FILE, 197);

        return static_cast<s32>(maItems[liItem].GetNameHash());
    }

    // ------------------------------------------------------------ GetAnimator
    Animator* HelpBar::GetAnimator(s32 liItem)
    {
        CGS_ASSERT_STREAM_AT(liItem >= 0 && liItem < KI_MAX_HELPITEMS, "Invalid item index", CGS_ARTIST_FILE, 241);

        return &maAnimators[liItem];
    }

    // ------------------------------------------------------------ Clear
    void HelpBar::Clear()
    {
        for (s32 liItem = 0; liItem < miNumItems; ++liItem)
        {
            maItems[liItem].SetItem("", ButtonIconComponent::E_PADBUTTON_INVISIBLE,
                                    ButtonIconComponent::E_PADBUTTON_INVISIBLE);
        }

        miNumUsedItems = 0;
        for (s32 liItem = 0; liItem < miNumItems; ++liItem)
            InvalidateItemInfo(liItem);
        mbItemInfoValid = false;
    }

    // ------------------------------------------------------------ AppendHelpBarItem
    s32 HelpBar::AppendHelpBarItem(const char* lpacText,
                                   ButtonIconComponent::EPadButton leButton,
                                   ButtonIconComponent::EPadButton leSecondButton)
    {
        CGS_ASSERT_STREAM_AT(miNumUsedItems >= 0 && miNumUsedItems < miNumItems, "Help Bar is full", CGS_ARTIST_BRNHELPBAR_FILE, 147);
        CGS_ASSERT_STREAM_AT(lpacText != 0, "Invalid text", CGS_ARTIST_BRNHELPBAR_FILE, 148);
        CGS_ASSERT_STREAM_AT(leButton >= 0 && leButton < ButtonIconComponent::E_PADBUTTON_COUNT, "Invalid button", CGS_ARTIST_BRNHELPBAR_FILE, 149);
        CGS_ASSERT_STREAM_AT(leSecondButton >= 0 && leSecondButton < ButtonIconComponent::E_PADBUTTON_COUNT,
    "Invalid button", CGS_ARTIST_BRNHELPBAR_FILE, 150);

        // DWARF BrnHelpBar.cpp:152 `int32_t liIndex`: one result variable, -1 when the bar is full.
        s32 liIndex = -1;
        if (miNumUsedItems < miNumItems)
        {
            liIndex = miNumUsedItems;
            maItems[liIndex].SetItem(lpacText, leButton, leSecondButton);
            ++miNumUsedItems;
        }
        return liIndex;
    }

    // ------------------------------------------------------------ SnapIn
    void HelpBar::SnapIn(EAlignment leAlignment)
    {
        CGS_ASSERT_STREAM_AT(mbItemInfoValid, "Cannot transition in before all the item info is set", CGS_ARTIST_BRNHELPBAR_FILE, 279);

        f32 lfX = mBasePosition.mV.x;

        f32 lfTotalWidth = 0.0f;
        for (s32 liItem = 0; liItem < miNumUsedItems; ++liItem)
        {
            lfTotalWidth += mafItemWidths[liItem];
            if (liItem > 0)
                lfTotalWidth += mfSpacer;
        }

        switch (leAlignment)
        {
            case E_ALIGNMENT_LEFT:
                lfX += lfTotalWidth;
                break;
            case E_ALIGNMENT_RIGHT:
                break;
            case E_ALIGNMENT_CENTRE:
                lfX += lfTotalWidth * 0.5f;
                break;
            default:
                CGS_FAIL_STREAM_AT("Unhandled case", CGS_ARTIST_BRNHELPBAR_FILE, 312);
                break;
        }

        for (s32 liItem = 0; liItem < miNumUsedItems; ++liItem)
        {
            CgsGui::ObjectController* lpObjectController = maAnimators[liItem].GetObjectController();
            CGS_ASSERT_AT(lpObjectController != 0, "lpObjectController", CGS_ARTIST_BRNHELPBAR_FILE, 320);

            lpObjectController->SetObjectVariableBoolean("_visible", true);
            if (liItem != 0)
                lfX += mafItemWidths[liItem - 1];
            lfX += mfSpacer;
            lpObjectController->SetObjectVariableFloat("_x", lfX);
        }
    }

    // ------------------------------------------------------------ Update
    void HelpBar::Update(CgsGui::AnimChannelData::Time lTime)
    {
        UpdateItemInfo();
        for (s32 liItem = 0; liItem < miNumUsedItems; ++liItem)
        {
            maAnimators[liItem].Update(lTime);
        }
        mCurrentTime = lTime;
    }

    // ------------------------------------------------------------ InvalidateItemInfo
    void HelpBar::InvalidateItemInfo(s32 liItem)
    {
        CgsGui::ObjectController* lpObjectController = maAnimators[liItem].GetObjectController();
        CGS_ASSERT_STREAM_AT(lpObjectController != 0, "Invalid ObjectController", "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnHelpBar.cpp", 411);

        mafItemWidths[liItem] = KF_ITEMWIDTH_INVALID;
        lpObjectController->SetObjectVariableFloat(KAC_WIDTHVAR_NAME, KF_ITEMWIDTH_INVALID);
        mbItemInfoValid = false;
    }

    // ------------------------------------------------------------ UpdateItemInfo
    void HelpBar::UpdateItemInfo()
    {
        if (mbItemInfoValid)
            return;

        mbItemInfoValid = true;
        for (s32 liItem = 0; liItem < miNumUsedItems; ++liItem)
        {
            if (mafItemWidths[liItem] != KF_ITEMWIDTH_INVALID)
                continue;

            CgsGui::ObjectController* lpObjectController = maAnimators[liItem].GetObjectController();
            CGS_ASSERT_STREAM_AT(lpObjectController != 0, "Invalid ObjectController", CGS_ARTIST_BRNHELPBAR_FILE, 442);

            const f32 lfWidth = lpObjectController->GetObjectVariableFloat(KAC_WIDTHVAR_NAME);
            if (lfWidth == KF_ITEMWIDTH_INVALID)
            {
                // apt has not laid this item out yet: try again next frame.
                mbItemInfoValid = false;
                break;
            }
            mafItemWidths[liItem] = lfWidth;
        }

        if (mbItemInfoValid)
            SnapIn(E_ALIGNMENT_RIGHT);
    }
}

#undef CGS_ARTIST_FILE
