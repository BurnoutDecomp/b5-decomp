#pragma once

// ===================================================================================
// BrnGui::PhotoBoothComponent  -- owning header
//   b5-decomp/src/GameSource/Gui/Flow/Screen/Components/BrnPhotoBoothComponent.h
//   class:BrnGui::PhotoBoothComponent
//
// The gamer-picture / photo-booth screen component: an IconComponent that owns a
// single GUI resource (mPhotoResourceToLoad), two help-item prompts, the live camera /
// cached-still NetworkTexture, and a pointer to the GUI cache it drives its resource
// load/unload through.
//
// CLASS SHAPE / enums / member names / member order verbatim from the DecFIGS DWARF
// (BrnPhotoBoothComponent.h / .cpp), gated on the X360 ledger. PhotoBoothComponent :
// public BrnGui::IconComponent. Guest byte offsets are references (the gate compiles
// 64-bit, so members are accessed BY NAME):
//   mPhotoResourceToLoad  component+0x94  (CgsGui::sResourceTuple; muId @+0x0 => +0x94)
//   mbResourceLoaded      component+0x9C  (bool)
//   mpGuiCache            component+0x404 (BrnGui::GuiCache*; guest word index 257)
//
// THIS TU bodies the three resource-plumbing methods proven store-for-store from the
// X360 asm (SetCachePointer @0x824B3490, EnsureResourcesAreLoaded @0x824B34F0,
// EnsureResourcesAreUnloaded @0x824B3578). The remaining DWARF methods are
// declaration-only (their bodies link from their own recon waves).
// ===================================================================================

#include "types.hpp"
#include "GameSource/Gui/Flow/Shared/Components/BrnIcon.h"                       // BrnGui::IconComponent (base : CgsGui::GuiComponent)
#include "GameSource/Gui/Flow/Shared/Components/BrnHelpItem.h"                   // BrnGui::HelpItem (by value)
#include "GameSource/Gui/Flow/Shared/Components/BrnButtonIcon.h"                 // BrnGui::ButtonIconComponent::EPadButton
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                                  // BrnGui::GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                         // E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_* (SetVisualStyle's inline body)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"  // CgsGui::sResourceTuple
#include "GameShared/GameClasses/Network/Texture/CgsNetworkTexture.h"           // CgsNetwork::NetworkTexture (mCachedPicture)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                      // CGS_ASSERT_AT (SetProfilePointer's inlined assert)
#include "GameShared/GameClasses/Development/CgsStrStream.h"                     // CGS_FAIL_STREAM_AT's stream (SetVisualStyle)

// The header's path as ARTIST's assert strings spell it (0x82066CD8): SetProfilePointer is a header inline whose
// assert every caller carries.
#define CGS_ARTIST_BRNPHOTOBOOTHCOMPONENT_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnPhotoBoothComponent.h"

namespace BrnProgression { struct Profile; }  // SetProfilePointer arg (pointer only)

namespace BrnGui
{
    class GuiCache;   // resource load/unload target (BrnGuiCache.h; BrnGui::GuiCache)

    // DWARF BrnPhotoBoothComponent.h:45.
    class PhotoBoothComponent : public IconComponent
    {
    public:
        // DWARF h:48.
        enum EPhotoBoothStyle
        {
            E_PHOTOBOOTH_STYLE_BASIC         = 0,
            E_PHOTOBOOTH_STYLE_DMV_FULL_PAGE = 1,
            E_PHOTOBOOTH_STYLE_DMV_UPGRADE   = 2,
            E_PHOTOBOOTH_STYLE_COUNT         = 3,
        };

        // DWARF h:57.
        enum ETakePhotoStringType
        {
            E_TAKEPHOTOSTRING_NONE      = 0,
            E_TAKEPHOTOSTRING_TAKEPHOTO = 1,
            E_TAKEPHOTOSTRING_CONTINUE  = 2,
            E_TAKEPHOTOSTRING_COUNT     = 3,
        };

        // DWARF h:66.
        enum EBackStringType
        {
            E_BACKSTRING_NONE        = 0,
            E_BACKSTRING_BACK        = 1,
            E_BACKSTRING_USEOLDPHOTO = 2,
            E_BACKSTRING_CANCEL      = 3,
            E_BACKSTRING_COUNT       = 4,
        };

        // DWARF h:176.
        enum EPhotoState
        {
            E_PHOTOSTATE_NONE             = 0,
            E_PHOTOSTATE_GAMERPIC         = 1,
            E_PHOTOSTATE_VIDEOFEED        = 2,
            E_PHOTOSTATE_WAITINGFORSTILL  = 3,
            E_PHOTOSTATE_CACHEDSTILLIMAGE = 4,
            E_PHOTOSTATE_COUNT            = 5,
        };

        // ---- DWARF method set (declaration-only unless bodied in this TU) ----
        void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                       ButtonIconComponent::EPadButton leBackButton,
                       ButtonIconComponent::EPadButton leConfirmButton,
                       ETakePhotoStringType leTakePhotoStringType,
                       EBackStringType leBackStringType, const char* lpacParentName); // DWARF h:85
        void AppendExpectedAptComponents(GuiFlow leFlow);                             // DWARF h:90
        void OnLoad();                                                                // DWARF h:94
        void ReleaseResources();                                                      // DWARF h:98
        void ShowComponent(bool lbShow);                                              // DWARF h:103
        void HideComponent(bool lbHide);                                              // DWARF h:108
        void SetButtonPromptVisible(bool lbVisible);                                  // DWARF h:113
        // DWARF h:242. Defined HERE, inline, because that is where the original defines
        // it: there is no X360 symbol for it and every call site folds it to the single
        // `lbz +0x430` load of mbVisible -- e.g. CrashNavDriverDetails::
        // HandleControllerInputPressed @0x824CF45C/@0x824CF498 and UpdateRunning
        // @0x824B8410, all reading component+0x430 == the mbVisible ShowComponent/
        // HideComponent write (BrnPhotoBoothComponent.cpp:288/:326/:411). Same precedent
        // as BrnCursor.h's header-defined accessors.
        bool IsActive() { return mbVisible; }
        bool Select();                                                                // DWARF h:121
        bool Cancel();                                                                // DWARF h:125

        // @0x824B3490 (this TU, DWARF h:260) -- latch the GUI cache pointer the
        // component drives its resource load/unload through (asserts non-NULL).
        void SetCachePointer(GuiCache* lpGuiCache)
        {
            CGS_ASSERT_AT(NULL != lpGuiCache, "NULL != lpGuiCache",
                CGS_ARTIST_BRNPHOTOBOOTHCOMPONENT_H_FILE, 262 /* ARTIST 0x824CF18C */);
            mpGuiCache = lpGuiCache;
        }

        // DWARF h:278 -- a header inline on the X360: Intro::HandleIncomingEvents (0x824C1F68) carries the
        // assert (BrnPhotoBoothComponent.h:280, "NULL != lpProfile") and the store `stw r31,0xca4(r30)` itself.
        void SetProfilePointer(BrnProgression::Profile* lpProfile)
        {
            CGS_ASSERT_AT(NULL != lpProfile, "NULL != lpProfile", CGS_ARTIST_BRNPHOTOBOOTHCOMPONENT_H_FILE, 280);
            mpProfile = lpProfile;
        }

        // ADDITIVE GROW (results-screen wave 2026-08-29). InstantResultsState::Update
        // @0x824DF760 case E_RESULTS_STATE_UNLOADED writes the component's photo resource id
        // DIRECTLY (`stw r15, 0x15A4(r31)`, i.e. mPhotoBoothComponent + 0x94 ==
        // mPhotoResourceToLoad.muId): 93 when the player ranked up this event, 91 otherwise.
        // The X360 has no setter symbol -- it is a plain inlined store into a sibling class's
        // member -- so this accessor exists purely so the caller reaches it BY NAME instead of
        // by offset. FLAG: accessor is ours; the STORE and its two values are the X360's.
        void SetPhotoResourceId(u32 luResourceId)  { mPhotoResourceToLoad.muId = luResourceId; }
        // DWARF h:296 -- a header inline on the X360 (no out-of-line body in the image): every caller passes a
        // constant style and folds it into one `stw` of the resource id at component+0x94:
        // CrashNavDriverDetails::UpdateSetupLicense 0x824C1D9C `li 91` (BASIC), Intro::HandleIncomingEvents
        // 0x824C2084 `li 92` (DMV_FULL_PAGE), CompletedGame::Update 0x824DACD4 `li 93` (DMV_UPGRADE).
        void SetVisualStyle(EPhotoBoothStyle leStyle)
        {
            switch (leStyle)
            {
            case E_PHOTOBOOTH_STYLE_DMV_FULL_PAGE:
                mPhotoResourceToLoad.muId = E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_DMV;
                break;
            case E_PHOTOBOOTH_STYLE_DMV_UPGRADE:
                mPhotoResourceToLoad.muId = E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_DMV_UPGRADE;
                break;
            case E_PHOTOBOOTH_STYLE_BASIC:
                mPhotoResourceToLoad.muId = E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_BASIC;
                break;
            default:
                // THE WORDING IS OURS, the assert is not: the PS3's three arms store at :305, :311 and :317 and leave room for a fourth
                // at :323, and Intro::HandleIncomingEvents 0x824C1F68 hoists its strings as only a streamed assert here makes it.
                // Every caller passes a constant, so no build keeps the text; this one follows the class's other switches (Select, Cancel).
                CGS_FAIL_STREAM_AT("Unhandled photoboothstyle " << static_cast<s32>(leStyle) << " in PhotoBoothComponent::SetVisualStyle()\n",
                                   CGS_ARTIST_BRNPHOTOBOOTHCOMPONENT_H_FILE, 323);
                break;
            }
        }

        // @0x824B34F0 (this TU, DWARF h:339) -- ask the cache to load the component's
        // photo resource; cache the load result in mbResourceLoaded and return it.
        bool EnsureResourcesAreLoaded();

        // @0x824B3578 (this TU, DWARF h:359) -- clear the loaded flag and ask the
        // cache to unload the component's photo resource; return the unload result.
        bool EnsureResourcesAreUnloaded();

        void HandleCompressedStillImageEvent(const void* lpEvent);                   // DWARF h:153 (GuiEventCamPicCompressed*)
        void SendPlayerPictureEvent();                                               // DWARF h:157

    private:
        const char* GetTakePhotoStringID() const;                                    // DWARF h:163

        // DWARF private static members (defined in the .cpp at these lines). The two pointer
        // tables are `const char *[N]` (pointers not const): ARTIST keeps them in .data
        // (@0x82F253A4 / @0x82F253B8) and loads the entries through their own symbols.
        static const char KAC_HELPITEM_LEFT_NAME[14];        // cpp:29
        static const char KAC_HELPITEM_CENTRE_NAME[14];      // cpp:30
        static const char* KAPC_ANIMATION_FRAMES[5];         // cpp:32
        static const char KAC_CONTINUE_STRINGID[22];         // cpp:49
        static const char* KAPC_BACK_STRINGIDS[4];           // cpp:41
        static const char KAC_TAKEPHOTO_STRINGID[26];        // cpp:51
        static const char KAC_RETAKEPHOTO_STRINGID[22];      // cpp:53
        static const char KAC_CONFIRM_STRINGID[24];          // cpp:54
        static char sacCachedPictureData[9600];              // cpp:27

        // ---- DWARF member layout (h:200-:226; guest offsets in comments; access BY
        // NAME). The KA*_STRINGID / KAPC_* tables and sacCachedPictureData are the
        // static members above. ----
        CgsGui::sResourceTuple          mPhotoResourceToLoad;  // h:200 +0x94  (muId @+0x94)
        bool                            mbResourceLoaded;      // h:201 +0x9C
        HelpItem                        mHelpItemLeft;         // h:203
        HelpItem                        mHelpItemCentral;      // h:204
        ButtonIconComponent::EPadButton meBackButton;         // h:206
        ButtonIconComponent::EPadButton meConfirmButton;      // h:207
        EPhotoState                     mePhotoState;          // h:209
        GuiCache*                       mpGuiCache;            // h:211 +0x404 (guest word index 257)
        BrnProgression::Profile*        mpProfile;            // h:213
        CgsNetwork::NetworkTexture      mCachedPicture;       // h:216
        ETakePhotoStringType            meTakePhotoStringType; // h:223
        EBackStringType                 meBackStringType;      // h:224
        bool                            mbVisible;             // h:226
    };
}
