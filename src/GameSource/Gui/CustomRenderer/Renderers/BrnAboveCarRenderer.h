#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameSource/BurnoutConstants.h"
#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsCustomRenderer.h"
#include "GameShared/GameClasses/Graphics/Font/CgsFontRenderer.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"
#include "GameSource/Replays/BrnGuiModuleAboveCarObjectLayout.h"
#include "rw/rwcore_structs.h"

namespace CgsLanguage { class LanguageManager; }
namespace BrnReplays { class GuiModuleSerialiser; }
namespace renderengine { class BlendState; typedef BlendState BlendMaterialState; }

namespace BrnGui
{
class GuiCache;
const s32 KI_MAX_BANKING_SCORES = 6;
const s32 KI_MAX_RECENTLY_HIT_CARS = 64;
const s32 KI_RIVALNAME_LENGTH = 64;
const s32 KI_POSITION_LENGTH = 16;

// DecFIGS BrnAboveCarRenderer.h:43; ARTIST append/erase stride48.
struct BankingScore
{
    Vector2 mv2ScreenSpacePosition;
    Vector3 mv3OriginalWorldSpacePosition;
    s16 miBaseScore;
    s16 miComboBonus;
    bool mbIsRoadRageTimeExtension;
};

struct PlayerGamerTagAboveCarInfo
{
    bool mbUsed;
    char macRivalName[KI_RIVALNAME_LENGTH];
    const CgsResource::CgsUtf8* mpRivalName;
    char macPositionText[KI_POSITION_LENGTH];
    const CgsResource::CgsUtf8* mpPositionText;
    CgsGraphics::RGBA mColour;
    f32 mfNameStringWidth;
    f32 mfPositionStringWidth;
    u32 muRivalPosition;
};

// ARTIST vtable820CF8D8; declaration shape from DecFIGS.
class AboveCarRenderer : public CgsGui::CustomRenderComponentInterface
{
public:
    enum EPrepareStage { E_PREPARESTAGE_START, E_PREPARESTAGE_DONE };
    enum EReleaseStage { E_RELEASESTAGE_START, E_RELEASESTAGE_DONE };

    void Construct() ;
    bool Prepare(CgsGui::GuiEventQueueSmall*, rw::IResourceAllocator*,
                 rw::IResourceAllocator*) ;
    bool Release() ;
    void RecvEvent(const CgsModule::Event*, s32 liEventType) ;
    void Update() ;
    CgsID GetID() const ;
    s32 GetNumTextures() const  { return 1; }
    void SetTextRenderer(CgsGraphics::TextRenderer* lpRenderer) { mpTextRenderer = lpRenderer; }
    void SetLanguageManager(CgsLanguage::LanguageManager* lpManager) { mpLanguageManager = lpManager; }
    void SetReplaySerialiser(BrnReplays::GuiModuleSerialiser* lpSerialiser) { mpGuiModuleSerialiser = lpSerialiser; }

private:
    void RenderComponent(CgsGui::ImRendererSet*) ;
    void RenderTrafficCarScores(CgsGui::ImRendererSet*);
    void RenderBankingScores(CgsGui::ImRendererSet*);
    void RenderReplayAboveCar(CgsGui::ImRendererSet*);
    void UpdateCachedInfoForRival(EActiveRaceCarIndex leIndex);
    f32 SetTransformMatrixForCar(CgsGui::ImRendererSet*, Vector3 lvPosition);

    EPrepareStage mePrepareStage;
    EReleaseStage meReleaseStage;
    rw::IResourceAllocator* mpHeapAllocator;
    PlayerGamerTagAboveCarInfo maCachedPlayerGameTagInfos[8];
    CgsResource::SafeResourceHandle<CgsResource::Font> mpScoreFont;
    CgsContainers::Array<BankingScore, KI_MAX_BANKING_SCORES> maBankingScores;
    // DWARF spells it BitArray<601u>, ARTIST's inlined IsBitSet bounds are 600 (RenderTrafficCarScores 0x8245BA50 `cmplwi 0x258`
    // and the message's `li r5,0x258` at 0x8245BB10 / 0x8245BB34): the X360 traffic pool size is 600, as BrnTrafficEntityModule.h:804 notes.
    CgsContainers::BitArray<600u> mRecentCrashSet;
    rw::Resource mBlendStateResource;
    renderengine::BlendMaterialState* mpBlendState;
    CgsGraphics::TextObject mTextObject;
    CgsGraphics::TextRenderer* mpTextRenderer;
    CgsLanguage::LanguageManager* mpLanguageManager;
    GuiCache* mpGuiCache;
    BrnReplays::GuiModuleSerialiser* mpGuiModuleSerialiser;
    // ARTIST extends DecFIGS with eight32-byte replay records at+5B0.
    BrnReplays::GuiModuleAboveCarObjectLayout maAboveCarObjectLayouts[8];
    s16 miTimeExtension;
    bool mbTimeExtensionPending;
    s32 miAboveCarRendererPM;

    // DWARF BrnAboveCarRenderer.h:/BrnAboveCarRenderer.cpp:32..:61 and :87: the marker colours, the pointers to them and the
    // online-colour lookup, private statics defined in the .cpp (ARTIST .data 0x82F25B58..0x82F25BA0, 0x82F2578C..0x82F257AC
    // and 0x82F25BE4).
    static const f32 KF_MARKER_ABOVE_CAR_DIST;
    static const f32 KF_MARKER_SIZE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_DULL_RED;
    static CgsGraphics::RGBA K_MARKER_COLOURS_PURE_RED;
    static CgsGraphics::RGBA K_MARKER_COLOURS_BLUE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_GREY;
    static CgsGraphics::RGBA K_MARKER_COLOURS_YELLOW;
    static CgsGraphics::RGBA K_MARKER_COLOURS_GREEN;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ORANGE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_PINK;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_YELLOW;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_RED;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_BLUE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_PINK;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_GREEN;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_ORANGE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_PURPLE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_CYAN;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_WHITE;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_GRAY;
    static CgsGraphics::RGBA K_MARKER_COLOURS_ONLINE_BLACK;
    static CgsGraphics::RGBA* KAP_ONLINE_COLOUR_LOOKUP[12];
    static CgsGraphics::RGBA* KP_MARKER_INVALID_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_UNKNOWN_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_DRIVER_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_RIVAL_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_TARGET_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_WRECKED_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_MARKED_MAN_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_BLUE_TEAM_COLOUR;
    static CgsGraphics::RGBA* KP_MARKER_RED_TEAM_COLOUR;
    static const char* KAC_MARKER_FONT_NAME;
    static const char* KAC_TICKER_FONT_NAME;
};
}
