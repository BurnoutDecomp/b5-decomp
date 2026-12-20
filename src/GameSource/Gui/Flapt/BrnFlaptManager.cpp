#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"
#include "GameSource/Gui/BrnGuiPerfmons.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // CgsDev::PerfMonCpu
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"          // CgsGraphics::Im2d::EndRendering (the render-buffer frame flush)
#define CGS_ARTIST_BRNFLAPTMANAGER_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptManager.cpp"
// BrnFlapt::FlaptManager member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU (class:BrnFlapt::FlaptManager) bodies the one
// X360-emitted function:
//
//   GetFile @ 0x82473078
//
// X360 body: forms the element address `&maFlaptFileInstances[luFile]`
// (mulli r5,0x34 ; add base ; addi 8 — i.e. this + 8 + 52*index), asserts the
// entry is active ("maFlaptFileInstances[leFile].IsActive()") and that the
// element pointer is non-null ("lpFileInst", the inlined FileRef constructor),
// then writes the FileRef into the caller-provided out buffer
// (`*out = &maFlaptFileInstances[luFile]`). The X360-baked file/line cites are
// discarded per project convention.
//
// Note the asm reads the IsActive byte from element+0 (lbz 0(r31)); since the
// element pointer is taken as &maFlaptFileInstances[luFile], element+0 is the
// FlaptFileInstance's mbIsActive flag.

namespace BrnFlapt
{

// The inner "FUpdate"/"FRender" pair (X360 dword_82FB3B0C/dword_82FB3B10) is
// registered below by FlaptManager::Construct.
// All sixteen handles are zero in ARTIST's .bss (0x82FB3AE0..0x82FB3B1C) until Construct stores them.
s32 giFlaptUpdateMonitorTotal = 0;
s32 giFlaptRenderMonitorTotal = 0;
// The renderer's per-phase monitors, also registered by Construct (X360
// dword_82FB3AE0..dword_82FB3B1C). Their Start/Stop bracket sites live in the
// FlaptRenderer bodies (RenderMasks/RenderChildren/RenderMeshes/...); extern
// them from here as those TUs land.
s32 giFlaptRenderMasksMonitor = 0;        // dword_82FB3AF4
s32 giFlaptRenderChildrenMonitor = 0;     // dword_82FB3B14
s32 giFlaptRenderMeshesMonitor = 0;       // dword_82FB3B18
s32 giFlaptRenderMeshMonitor = 0;         // dword_82FB3AE0
s32 giFlaptGetTextureMonitor = 0;         // dword_82FB3B08
s32 giFlaptNotMaskMonitor = 0;            // dword_82FB3B00
s32 giFlaptMaskMonitor = 0;               // dword_82FB3AF0
s32 giFlaptRenderTextFieldsMonitor = 0;   // dword_82FB3AFC
s32 giFlaptPushTransformMonitor = 0;      // dword_82FB3AF8
s32 giFlaptPopTransformMonitor = 0;       // dword_82FB3AE4
s32 giFlaptSetTextureMonitor = 0;         // dword_82FB3AEC
s32 giFlaptSetBlendMonitor = 0;           // dword_82FB3B1C
s32 giFlaptRenderStaticMonitor = 0;       // dword_82FB3B04
s32 giFlaptSetTransformsMonitor = 0;      // dword_82FB3AE8

void FlaptManager::Construct(CgsGui::ImRendererSet* lpImRenderers,
                             CgsGraphics::TextRenderer* lpTextRenderer,
                             CgsLanguage::LanguageManager* lpLanguageManager,
                             const CgsGui::FontCollection* lpFonts,
                             const RGBA* lpAlternateTextColours,
                             int liNumAlternateColours)
{
    CGS_ASSERT_AT(lpImRenderers != 0, "lpImRenderers", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 58);
    CGS_ASSERT_AT(lpTextRenderer != 0, "lpTextRenderer", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 59);
    CGS_ASSERT_AT(lpLanguageManager != 0, "lpLanguageManager", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 60);
    CGS_ASSERT_AT(lpFonts != 0, "lpFonts", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 61);

    mePrepareStage = E_PREPARESTAGE_START;
    meReleaseStage = E_RELEASESTAGE_DONE;

    for (u32 luFile = 0; luFile < E_FLAPTFILES_COUNT; ++luFile)
        maFlaptFileInstances[luFile].Construct(lpAlternateTextColours,
                                               liNumAlternateColours);

    mRenderer.Construct(lpImRenderers,
                        lpTextRenderer, lpLanguageManager, lpFonts);

    // The 16 flapt CPU monitors the X360 Construct registers (@0x82472694..), in the
    // attested order: the inner update/render brackets, then the renderer's
    // per-phase monitors (read by the FlaptRenderer bodies).
    giFlaptUpdateMonitorTotal = CgsDev::PerfMonCpu::AddMonitor(
        "FUpdate", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptRenderMonitorTotal = CgsDev::PerfMonCpu::AddMonitor(
        "FRender", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptRenderMasksMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FR: RenderMasks", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptRenderChildrenMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FR: RenderChildren", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptRenderMeshesMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FR: RenderMeshes", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptRenderMeshMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "    FRM: RenderMesh", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptGetTextureMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "      FRM: GetTexture", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptNotMaskMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "      FRM: NotMask", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptMaskMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "      FRM: Mask", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptRenderTextFieldsMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FR: RenderTextFields", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptPushTransformMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FR: PushTransform", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptPopTransformMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FR: PopTransform", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.5f, true);
    giFlaptSetTextureMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FRState: SetTexture", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.0f, true);
    giFlaptSetBlendMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FRState: SetBlend", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.0f, true);
    giFlaptRenderStaticMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FRState: RenderStatic", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.0f, true);
    giFlaptSetTransformsMonitor = CgsDev::PerfMonCpu::AddMonitor(
        "  FRState: SetTransforms", static_cast<CgsDev::PerfMonCpuPage>(23), false, 1.0f, true);
}

bool FlaptManager::Prepare(CgsMemory::LinearMalloc* lpLinear)
{
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        for (u32 luFile = 0; luFile < E_FLAPTFILES_COUNT; ++luFile)
            maFlaptFileInstances[luFile].Prepare(lpLinear);
        mePrepareStage = E_PREPARESTAGE_DONE;
        // fall through -- the X360 START path (@0x8246D5EC) drops straight into the
        // DONE tail: a first call prepares AND reports ready in one step.

    case E_PREPARESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_START;
        return true;

    default:
        CGS_FAIL_STREAM_AT("Got bad prepare stage in FlaptManager::Prepare", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 135);
        return false;
    }
}

bool FlaptManager::Release()
{
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
        meReleaseStage = E_RELEASESTAGE_DONE;
        // fall through -- mirrors Prepare: the X360 START path (@0x8246D610) drops
        // into the DONE tail, so a first call releases AND reports done in one step.

    case E_RELEASESTAGE_DONE:
        mePrepareStage = E_PREPARESTAGE_START;
        return true;

    default:
        CGS_FAIL_STREAM_AT("Got bad release stage in FlaptManager::Release", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 169);
        return false;
    }
}

void FlaptManager::Destruct()
{
    for (u32 luFile = 0; luFile < E_FLAPTFILES_COUNT; ++luFile)
        maFlaptFileInstances[luFile].Destruct();
}

// ---- RegisterFlaptFile @ 0x82472188 ---------------------------------------
// Bind a loaded FlaptFile resource handle to a flapt file slot: assert the slot
// is not already live (the X360 streams the slot index into the message; the
// StrStream-built text collapses to the plain string per project convention),
// then hand the handle + the embedded renderer to the instance's SetData.
void FlaptManager::RegisterFlaptFile(FlaptFiles leFile,
                                     CgsResource::ResourceHandle lResourceHandle)
{
    FlaptFileInstance* lpFileInst = &maFlaptFileInstances[leFile];

    CGS_ASSERT_AT(!lpFileInst->mbIsActive,
               "Tried to register FLApt file  more than once", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 281);

    lpFileInst->SetData(lResourceHandle, &mRenderer);
}

// ---- SetSoundTriggerHandler @ 0x8246D6D0 --------------------------------
void FlaptManager::SetSoundTriggerHandler(
    MovieClipInstance::SoundTriggerCallback lpCallback, void* lpUserData)
{
    CGS_ASSERT_AT(lpCallback != 0, "lpCallback", CGS_ARTIST_BRNFLAPTMANAGER_FILE, 208);
    MovieClipInstance::SetSoundTriggerHandler(lpCallback, lpUserData);
}

// ---- GetFile @ 0x82473078 ------------------------------------------------
FileRef FlaptManager::GetFile(FlaptFiles leFile)
{
    // The IsActive() assert (BrnFlaptManager.h:185), then FileRef::Construct with its own
    // "lpFileInst" assert (BrnFlaptFileRef.h:102) on the element address, which ARTIST keeps
    // (0x824730C8 cmplwi).
    CGS_ASSERT_AT(maFlaptFileInstances[leFile].IsActive(), "maFlaptFileInstances[leFile].IsActive()",
                  "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptManager.h", 185);
    FileRef lFile;
    lFile.Construct(&maFlaptFileInstances[leFile]);
    return lFile;
}

// ---- Update @ 0x82472120 -------------------------------------------------
// GuiPerfmons::Initialise registers the enclosing monitor (dword_82F2765C).
// FlaptManager::Construct registers the inner "FUpdate" monitor (dword_82FB3B0C).
// Per-frame tick: bracket the work in the two CPU perf monitors, then -- if the single
// (HUD) file instance is active -- advance it by the time step. The X360 returns the
// inner StopMonitor's r3; the caller (BrnGui::ViewModule::Update) ignores it, and the
// header declares Update void, so the return is dropped.
void FlaptManager::Update(f32 lfTimeStep)
{
    CgsDev::PerfMonCpu::StartMonitor(BrnGui::GuiPerfmons::miFlaptUpdate);
    const s32 liTotalMonitor = giFlaptUpdateMonitorTotal;
    CgsDev::PerfMonCpu::StartMonitor(liTotalMonitor);

    if (maFlaptFileInstances[0].mbIsActive)
        maFlaptFileInstances[0].Update(lfTimeStep);

    CgsDev::PerfMonCpu::StopMonitor(BrnGui::GuiPerfmons::miFlaptUpdate);
    CgsDev::PerfMonCpu::StopMonitor(liTotalMonitor);
}

// ---- Render @ 0x82472908 -------------------------------------------------
// Bracketed like Update: the GUI-page monitor and the "FRender" handle
// registered by Construct (dword_82FB3B10).
// Per-frame draw: bracket in the two CPU perf monitors; start the frame on the embedded
// renderer; draw the single active (HUD) file instance through it; close the recorded-
// mode render buffer (EndRendering); then clear the renderer's per-frame texture/blend
// cache so the next frame re-binds. The X360 reaches the render buffer as
// mRenderer.mpImRenderSet->mpIm2dRenderBuffer + 4 (the command base sub-object), reached
// to the named buffer on the PC Im2d; its int return is dropped (header declares void).
void FlaptManager::Render()
{
    CgsDev::PerfMonCpu::StartMonitor(BrnGui::GuiPerfmons::miFlaptRender);
    CgsDev::PerfMonCpuHelper lCpuAutoPerfMon_miRenderPerfMon(giFlaptRenderMonitorTotal);   // DWARF cpp:251

    mRenderer.StartRenderingFrame();

    if (maFlaptFileInstances[0].mbIsActive)
        maFlaptFileInstances[0].Render(&mRenderer);

    mRenderer.mpImRenderSet->mpIm2dRenderBuffer->EndRendering();

    // Clear the renderer's per-frame bound-texture / blend-state cache (X360 a1+0x50/0x54).
    mRenderer.mpCurrentTexture    = 0;
    mRenderer.mpCurrentBlendState = 0;

    CgsDev::PerfMonCpu::StopMonitor(BrnGui::GuiPerfmons::miFlaptRender);
}

}
