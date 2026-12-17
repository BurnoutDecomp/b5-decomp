#include "GameSource/Gui/CustomRenderer/BrnGuiCustRendererDebugComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/BrnGuiCustRendererDebugComponent.cpp"
#include "GameSource/Gui/BrnCustomRendererManager.h"                              // BrnGui::CustomRendererManager (owning manager)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // CgsDev::Debug2DImmediateRender (DrawValue)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                                // CGS_ASSERT

// BrnGui::GuiCustRendererDebugComponent -- the "Gui Custom Renderer" in-game debug-menu component.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. This TU owns the registration, HUD, and callback
// bodies; the renderer is reached through the manager's DecFIGS-named BoostBarRenderer accessor.

// The text calls go to Debug2DImmediateRender::DrawText(text, x, y, scale, colour), X360 0x82824048
// (IDA's "MaybeDrawText").

namespace BrnGui
{

// HUD layout constants (read off the RenderHUD asm: flt_82004000 == 16.0 is the text scale; the
// X/Y coordinates are the .rdata floats the pseudocode already resolves to these literals).
namespace
{
    // K_WHITE retired (no DWARF name): its 10 use(s) spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave

    // Boost-colour debug-screen column/row anchors.

    // Active-renderer list layout (the name column at x=50, the texture-count value at x=200).

}

// ================================================================================================
// Construct  @0x824EC850
// ------------------------------------------------------------------------------------------------
// Store the owning custom-renderer manager, then seed the menu state: every layer toggle off, the
// master "Enable Custom Renderer" flag on, and the six boost-colour sliders zeroed.
// ================================================================================================
void GuiCustRendererDebugComponent::Construct(CustomRendererManager* lpCustRenderManager)
{
    CGS_ASSERT_STREAM_AT(lpCustRenderManager != 0,
    " invalid custom render manager passed to custom render debug component", CGS_ARTIST_FILE, 44);

    // The X360 chains the base DebugComponent::Construct here (ARTIST 0x824EC8E4..0x824EC8E8 calls 0x8284CB38,
    // the folded empty body).
    CgsDev::DebugComponent::Construct();

    mpCustRenderManager = lpCustRenderManager;

    mbShowCustomRenderStatus    = false;
    mbSatNavRenderEnabled       = false;
    mbMainMapRenderEnabled      = false;
    mbAllRenderEnabled          = true;   // stb r11(==1), 0x13 -- custom rendering on by default
    mbAboveCarRenderEnabled     = false;
    mbBoostBarDebugScreenEnabled = false;
    mbOverride                  = false;

    mfBoostOuterRed   = 0.0f;
    mfBoostOuterGreen = 0.0f;
    mfBoostOuterBlue  = 0.0f;
    mfBoostInnerRed   = 0.0f;
    mfBoostInnerGreen = 0.0f;
    mfBoostInnerBlue  = 0.0f;
}

// ================================================================================================
// Destruct  @0x824EC938
// ------------------------------------------------------------------------------------------------
// Assert the component was constructed, drop the manager pointer, then chain the base teardown.
// ================================================================================================
void GuiCustRendererDebugComponent::Destruct()
{
    CGS_ASSERT_STREAM_AT(mpCustRenderManager != 0, " destroying a non constructed object", CGS_ARTIST_FILE, 76);

    mpCustRenderManager = 0;

    // The X360 chains the (empty) base DebugComponent::Destruct here (ICF-folded to a bare blr).
    DebugComponent::Destruct();
}

// ================================================================================================
// GetName  @0x824EC9E0
// ================================================================================================
const char* GuiCustRendererDebugComponent::GetName() const
{
    return "Gui Custom Renderer";
}

// ARTIST's vtable shares the "Gui" path body with the other GUI debug components
// (GetPath export 0x824ED348); DecFIGS declares this override in the class shape.
const char* GuiCustRendererDebugComponent::GetPath() const
{
    return "Gui";
}

// ================================================================================================
// OnActivate  @0x824FCBC8
// ------------------------------------------------------------------------------------------------
// Register every debug-menu control: the per-layer bool toggles, the five boost-colour action
// buttons, and the six boost-colour sliders (each clamped to [0,2] with a 0.025 step). Finishes by
// priming the slider cache from the live boost-bar renderer.
// ================================================================================================
void GuiCustRendererDebugComponent::OnActivate()
{
    RegisterVariable(&mbShowCustomRenderStatus, "Show Custom Renderer Status");
    RegisterVariable(&mbOverride,               "Override what game is telling to render");
    RegisterVariable(&mbSatNavRenderEnabled,    "Sat Nav Render");
    RegisterVariable(&mbMainMapRenderEnabled,   "Main Map Render");
    RegisterVariable(&mbAllRenderEnabled,       "Enable Custom Renderer");
    RegisterVariable(&mbAboveCarRenderEnabled,  "Above Car Renderer");

    RegisterFunction(&SetBoostColourDangerCallback,        this, "Set boost colour to Danger");
    RegisterFunction(&SetBoostColourAggressionCallback,    this, "Set boost colour to Aggression");
    RegisterFunction(&SetBoostColourStuntsCallback,        this, "Set boost colour to Stunts");
    RegisterFunction(&SetBoostColourToCustomCallback,      this, "Set boost bar colours to custom");
    RegisterFunction(&ToggleBoostBarDebugScreenCallback,   this, "Toggle Boost Bar Debug screen");

    RegisterVariable(&mfBoostOuterRed, "Outer boost Red");
    SetRange(&mfBoostOuterRed, 0.0f, 2.0f);
    SetStep(&mfBoostOuterRed, 0.025f);

    RegisterVariable(&mfBoostOuterGreen, "Outer boost Green");
    SetRange(&mfBoostOuterGreen, 0.0f, 2.0f);
    SetStep(&mfBoostOuterGreen, 0.025f);

    RegisterVariable(&mfBoostOuterBlue, "Outer boost Blue");
    SetRange(&mfBoostOuterBlue, 0.0f, 2.0f);
    SetStep(&mfBoostOuterBlue, 0.025f);

    RegisterVariable(&mfBoostInnerRed, "Inner boost Red");
    SetRange(&mfBoostInnerRed, 0.0f, 2.0f);
    SetStep(&mfBoostInnerRed, 0.025f);

    RegisterVariable(&mfBoostInnerGreen, "Inner boost Green");
    SetRange(&mfBoostInnerGreen, 0.0f, 2.0f);
    SetStep(&mfBoostInnerGreen, 0.025f);

    RegisterVariable(&mfBoostInnerBlue, "Inner boost Blue");
    SetRange(&mfBoostInnerBlue, 0.0f, 2.0f);
    SetStep(&mfBoostInnerBlue, 0.025f);

    UpdateBoostColours();
}

// DecFIGS declares the vtable override. Its PS3 twin is a bare return, while ARTIST
// has no distinct exported body; preserve the empty world-pass behavior explicitly.
void GuiCustRendererDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender*)
{
}

// ================================================================================================
// RenderHUD  @0x82505108
// ------------------------------------------------------------------------------------------------
// Two independent gated read-outs:
//   1. mbBoostBarDebugScreenEnabled -> the boost-colour channel/flame labels (after re-applying the
//      current slider values to the live renderer via SetBoostColourToCustom).
//   2. mbShowCustomRenderStatus     -> the list of currently-active custom renderers, each shown
//      with its name and texture count (only renderers the manager reports as active are listed,
//      drawn top-down by visible-row index).
// ================================================================================================
void GuiCustRendererDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    // The asm calls SetBoostColourToCustom unconditionally up front (push the live sliders to the
    // renderer) before either gated block. The text scale is 16.0 (0x82004000), the colour opaque white
    // (r8 = -1, 0x8250513C), DWARF's lTextColour of each block (cpp:120 / :133).
    SetBoostColourToCustom();

    if (mbBoostBarDebugScreenEnabled)
    {
        CgsDev::RGBA lTextColour = static_cast<CgsDev::RGBA>(rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Red Channel",               50.0f,  40.0f, 16.0f, lTextColour);   // 0x820138DC 0x82004D0C 0x82004000
        lpDisplay->DrawText("Green Channel",             250.0f, 40.0f, 16.0f, lTextColour);   // 0x82004A24 0x82004D0C 0x82004000
        lpDisplay->DrawText("Inner Flame",               450.0f, 40.0f, 16.0f, lTextColour);   // 0x8203869C 0x82004D0C 0x82004000
        lpDisplay->DrawText("(Red * Inner Colour)",      450.0f, 60.0f, 16.0f, lTextColour);   // 0x8203869C 0x82004C6C 0x82004000
        lpDisplay->DrawText("Outer Flame",               660.0f, 40.0f, 16.0f, lTextColour);   // 0x82074D48 0x82004D0C 0x82004000
        lpDisplay->DrawText("(Green * Outer Colour)",    660.0f, 60.0f, 16.0f, lTextColour);   // 0x82074D48 0x82004C6C 0x82004000
        lpDisplay->DrawText("Outer Flame + Inner Flame", 850.0f, 40.0f, 16.0f, lTextColour);   // 0x82074ACC 0x82004D0C 0x82004000
    }

    if (mbShowCustomRenderStatus)
    {
        CgsDev::RGBA lTextColour = static_cast<CgsDev::RGBA>(rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawText("Currently active renderers (number of textures):",
                            50.0f, 20.0f, 16.0f, lTextColour);   // 0x820138DC 0x820054CC 0x82004000

        // DWARF cpp:137..:139: the type counter, the visible-row counter (ARTIST r30, bumped only for an active
        // renderer, 0x82505468) and the typed copy of the counter handed to the manager's vtable+0x24 / +0x30.
        s32 liType;
        s32 liLine = 0;
        ECustomRenderTypes leType;
        for (liType = 0; liType < E_CUSTOM_RENDER_TYPES_COUNT; ++liType)
        {
            leType = static_cast<ECustomRenderTypes>(liType);
            if (mpCustRenderManager->GetComponentRenderable(leType))
            {
                // Each case draws its own name (ARTIST 0x8250534C..0x82505408 convert liLine in every arm and
                // share the DrawText call at 0x82505410).
                switch (leType)
                {
                    case E_NETWORK_PLAYER_IMAGE: lpDisplay->DrawText("Player Image",    50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_SATNAV:               lpDisplay->DrawText("Sat Nav",         50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_MAINMAP:              lpDisplay->DrawText("Main Map",        50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_CRASHNAVICONS:        lpDisplay->DrawText("Crash Nav Icons", 50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_BOOSTBAR:             lpDisplay->DrawText("Boost Bar",       50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_ABOVECAR:             lpDisplay->DrawText("Above Car",       50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_PROGRESSBAR:          lpDisplay->DrawText("Progress Bar",    50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_BLACKBAR:             lpDisplay->DrawText("Black Bar",       50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    case E_INGAME_MESSAGE:       lpDisplay->DrawText("Ticker",          50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                    default:                     lpDisplay->DrawText("Unknown custom render type", 50.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour); break;   // 0x820138DC 0x82004D0C 0x82004000
                }

                const s32 liTextureCount = mpCustRenderManager->GetNumTexturesForComponent(leType);
                lpDisplay->DrawValue(liTextureCount, 200.0f, static_cast<f32>(liLine) * 40.0f, 16.0f, lTextColour);   // 0x8201A1F0 0x82004D0C 0x82004000

                ++liLine;
            }
        }
    }
}

// ================================================================================================
// SetBoostColourDangerCallback  @0x824FC900
// SetBoostColourAggressionCallback  @0x824FC9B8
// SetBoostColourStuntsCallback  @0x824FCA70
// ------------------------------------------------------------------------------------------------
// Debug-menu action buttons: apply a predefined boost-type colour pair to the live boost-bar
// renderer, then refresh the slider cache. The registered user-data is the component.
// ================================================================================================
// SetBoostColour (DWARF h:245): select the original boost-type colour pair, then refresh the sliders.
void GuiCustRendererDebugComponent::SetBoostColour(BrnWorld::EBoostType leBoostType)
{
    mpCustRenderManager->GetBoostBarRendererInstance()->ForceSetBoostBarColours(leBoostType);
    UpdateBoostColours();
}

// @0x824FC868: write the edited inner/outer RGB triples to all renderer slots, then refresh the sliders.
void GuiCustRendererDebugComponent::SetBoostColourToCustom()
{
    // DWARF lists no local for this function (calls: Vector3::Vector3, GetBoostBarRendererInstance):
    // the two colours are the argument temporaries (ARTIST 0x824FC888..0x824FC8CC builds each in place).
    mpCustRenderManager->GetBoostBarRendererInstance()->ForceSetBoostBarColours(
        Vector3(mfBoostInnerRed, mfBoostInnerGreen, mfBoostInnerBlue),
        Vector3(mfBoostOuterRed, mfBoostOuterGreen, mfBoostOuterBlue));
    UpdateBoostColours();
}

// Toggle both the renderer's debug grid and this component's HUD-label mirror.
void GuiCustRendererDebugComponent::ToggleBoostBarDebugScreen()
{
    mpCustRenderManager->GetBoostBarRendererInstance()->ToggleDebugScreen();
    mbBoostBarDebugScreenEnabled = !mbBoostBarDebugScreenEnabled;
}

// ================= SetBoostColourDangerCallback  @0x824FC900 =================
void GuiCustRendererDebugComponent::SetBoostColourDangerCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData != 0, "Invalid data in the callback", CGS_ARTIST_FILE, 293);

    GuiCustRendererDebugComponent* lpComponent = static_cast<GuiCustRendererDebugComponent*>(lpUserData);
    lpComponent->SetBoostColour(BrnWorld::E_BOOST_TYPE_DANGER);
}

void GuiCustRendererDebugComponent::SetBoostColourAggressionCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData != 0, "Invalid data in the callback", CGS_ARTIST_FILE, 307);

    GuiCustRendererDebugComponent* lpComponent = static_cast<GuiCustRendererDebugComponent*>(lpUserData);
    lpComponent->SetBoostColour(BrnWorld::E_BOOST_TYPE_AGGRESSION);
}

void GuiCustRendererDebugComponent::SetBoostColourStuntsCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData != 0, "Invalid data in the callback", CGS_ARTIST_FILE, 321);

    GuiCustRendererDebugComponent* lpComponent = static_cast<GuiCustRendererDebugComponent*>(lpUserData);
    lpComponent->SetBoostColour(BrnWorld::E_BOOST_TYPE_STUNT);
}

// ================================================================================================
// SetBoostColourToCustomCallback  @0x824FCB28
// ------------------------------------------------------------------------------------------------
// Debug-menu action button: push the live slider values into the renderer as a custom colour pair.
// ================================================================================================
void GuiCustRendererDebugComponent::SetBoostColourToCustomCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData != 0, "Invalid data in the callback", CGS_ARTIST_FILE, 335);

    static_cast<GuiCustRendererDebugComponent*>(lpUserData)->SetBoostColourToCustom();
}

// ================================================================================================
// ToggleBoostBarDebugScreenCallback  @0x824EC9F0
// ------------------------------------------------------------------------------------------------
// Debug-menu action button: flip BOTH the boost-bar renderer's own debug-screen flag (reached deep
// inside the manager) AND this component's mirror flag. The X360 toggles each with the
// cntlzw/extrwi "== 0" idiom (logical NOT of a bool).
// ================================================================================================
void GuiCustRendererDebugComponent::ToggleBoostBarDebugScreenCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData != 0, "Invalid data in the callback", CGS_ARTIST_FILE, 349);

    GuiCustRendererDebugComponent* lpComponent = static_cast<GuiCustRendererDebugComponent*>(lpUserData);

    // Flip the renderer-side debug flag (the X360 toggles a byte inside the boost-bar renderer reached
    // through the manager), then this component's own mirror flag.
    lpComponent->ToggleBoostBarDebugScreen();
}

}

#undef CGS_ARTIST_FILE
