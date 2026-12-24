#include "BrnCreditsTextRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"   // eleven CgsNumeric VPU constants: CRT 0x82C51D18..0x82C51F58
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture2d.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include <cstring>
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnCreditsTextRenderer.cpp"
namespace BrnGui {
// DecFIGS BrnCreditsTextRenderer.cpp:23..40: namespace-scope, NON-const float32_t / int32_t
// tunables (ARTIST .data 0x82F2589C..0x82F258E0, each read through its own lis/lfs, e.g.
// SetRenderEnabled @0x82457BE0/0x82457BE8).
f32 KF_TEXTBOX_CENTRE_X = 418.0f;
f32 KF_TEXTBOX_CENTRE_Y = 386.0f;
f32 KF_TEXTBOX_WIDTH = 500.0f;
f32 KF_TEXTBOX_HEIGHT = 435.0f;
f32 KF_TEXTBOX_ANGLE = 7.1f;
f32 KF_LARGE_TEXT_SIZE = 37.0f;
f32 KF_SMALL_TEXT_SIZE = 25.0f;
f32 KF_PARAGRAPH_SPACING0 = -5.0f;
f32 KF_PARAGRAPH_SPACING1 = 25.0f;
f32 KF_SCROLL_START = -400.0f;
f32 KF_SCROLL_SPEED = 62.0f;
f32 KF_FADE_BORDER = 20.0f;
f32 KF_FADE_IN_START = -2.0f;
f32 KF_FADE_IN_SPEED = 1.0f;
f32 KF_CREDITS_DROPSHADOW_X = 2.0f;
f32 KF_CREDITS_DROPSHADOW_Y = 3.0f;
s32 KI_CREDITS_BRIGHTNESS = 255;   // 0x82F258DC
f32 KF_DROPSHADOW_ALPHA = 255.0f;
// DWARF BrnCreditsTextRenderer.cpp:42: `char *[57] KAC_TESTSTRINGS`, a non-const table (ARTIST .data
// 0x82F258E8) of 56 test strings and a null; Construct counts the entries before the null. The strings
// and their order are read from the image (pointers 0x82054714..0x8205489C).
char* KAC_TESTSTRINGS[57] = {
    "Director people", "Fiona and alex", "Coolest person", "Steve but not as much as Chris",
    "Some other people", "Toby\nPhil\nGraham\nRob\n", "Tall people", "Scott and Andy",
    "Word wrap test",
    "word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing",
    "Short person", "Hellen", "A load of badgers",
    "badger\nbadger\nbadger badger badger\nbadger\nbadger\nbadger\nbadger",
    "Director people", "Fiona and alex", "Coolest person", "Steve but not as much as Chris",
    "Word wrap test",
    "word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing",
    "Some other people", "Toby\nPhil\nGraham\nRob\n", "Tall people", "Scott and Andy",
    "Short person", "Hellen", "A load of badgers",
    "badger\nbadger\nbadger badger badger\nbadger\nbadger\nbadger\nbadger",
    "Director people", "Fiona and alex", "Coolest person", "Steve but not as much as Chris",
    "Some other people", "Toby\nPhil\nGraham\nRob\n", "Word wrap test",
    "word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing",
    "Tall people", "Scott and Andy", "Short person", "Hellen", "A load of badgers",
    "badger\nbadger\nbadger badger badger\nbadger\nbadger\nbadger\nbadger",
    "Director people", "Fiona and alex", "Coolest person", "Steve but not as much as Chris",
    "Some other people", "Toby\nPhil\nGraham\nRob\n", "Word wrap test",
    "word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing word thing",
    "Tall people", "Scott and Andy", "Short person", "Hellen", "A load of badgers",
    "badger\nbadger\nbadger badger badger\nbadger\nbadger\nbadger\nbadger",
    0 };
// DWARF BrnCreditsTextRenderer.cpp:218 / :219: extern, non-const VecFloats; ARTIST CRT 0x82C51F90 / 0x82C51FB8 splat the
// pooled floats 0x8203A474 (0.0015625 = 2 / 1280) and 0x8203A478 (-0.00277778 = -2 / 720) into 0x82FB3270 / 0x82FB3260.
VecFloat KVF_2RECIP1280(2.0f / 1280.0f);
VecFloat KVF_NEG2RECIP720(-2.0f / 720.0f);

void CreditsTextRenderer::Construct()
{
    // ARTIST 0x8244EA38 does not call CustomRenderComponentInterface::Construct (PS3 0x400B84 neither).
    // PS3 inlining list: both handles are assigned from NULLResourceHandle (CgsResourceHandle.h:370).
    mpTitleFont = CgsResource::NULLResourceHandle;
    mpNormalFont = CgsResource::NULLResourceHandle;
    meCreditsType = E_CREDITS_TYPE_END;
    // The loop counts the entries of KAC_TESTSTRINGS before the null, through the member
    // (ARTIST re-reads and re-stores +0x68 each pass). Displayed names come from the localisation database.
    miNumStrings = 0;
    while (KAC_TESTSTRINGS[miNumStrings] != 0)
        ++miNumStrings;
    std::memset(maParagraphs, 0, sizeof(maParagraphs));
}

bool CreditsTextRenderer::Prepare(CgsGui::GuiEventQueueSmall*,
                                  rw::IResourceAllocator* lpHeapAllocator,
                                  rw::IResourceAllocator*)
{
    // 82447198 stores r5 (the heap allocator, not the event queue).
    mpHeapAllocator = lpHeapAllocator;
    return true;
}

void CreditsTextRenderer::SetLanguageManager(CgsLanguage::LanguageManager* lpLanguageManager)
{
    mpLanguageManager = lpLanguageManager;
}

CgsID CreditsTextRenderer::GetID() const
{
    return CgsIDCompress("CREDITS");
}

void CreditsTextRenderer::SetTextRenderer(CgsGraphics::TextRenderer* lpTextRenderer)
{
    mpTextRenderer = lpTextRenderer;
}

void CreditsTextRenderer::SetRenderEnabled(bool lbRenderEnabled)
{
    mbRenderEnabled = lbRenderEnabled;

    if (lbRenderEnabled)
    {
        RecalculateParagraphs();
        mfScroll = KF_SCROLL_START;
        mfFade   = KF_FADE_IN_START;
    }
}

// ARTIST 0x8244EAB0, DWARF cpp:408 (locals :437..:443, lpTitleString :452, lpNormalString :453).
void CreditsTextRenderer::RecalculateParagraphs()
{
    mTitleTextObject.Construct(0, 0);
    mTitleTextObject.mpFont = mpTitleFont;
    mTitleTextObject.mbDropShadow = false;
    mTitleTextObject.mfFontHeight = KF_LARGE_TEXT_SIZE;
    mTitleTextObject.mv2TopLeft.Set(0.0f, 0.0f);
    mTitleTextObject.mv2BottomRight.Set(KF_TEXTBOX_WIDTH, KF_TEXTBOX_HEIGHT);
    mTitleTextObject.meAlignment = 1;   // +0x2C
    mTitleTextObject.mbMultiLine = true;
    mTitleTextObject.mbWordWrap = true;

    mNormalTextObject.Construct(0, 0);
    mNormalTextObject.mpFont = mpNormalFont;
    mNormalTextObject.mbDropShadow = false;
    mNormalTextObject.mfFontHeight = KF_SMALL_TEXT_SIZE;
    mNormalTextObject.mv2TopLeft.Set(0.0f, 0.0f);
    mNormalTextObject.mv2BottomRight.Set(KF_TEXTBOX_WIDTH, KF_TEXTBOX_HEIGHT);
    mNormalTextObject.meAlignment = 1;   // +0x2C
    mNormalTextObject.mbMultiLine = true;
    mNormalTextObject.mbWordWrap = true;

    if (mpLanguageManager == 0 || mpTextRenderer == 0 ||
        mpNormalFont == CgsResource::NULLResourceHandle || mpTitleFont == CgsResource::NULLResourceHandle)
    {
        miNumStrings = 0;
        return;
    }

    char lacTitleName[128];
    char lacNormalName[128];
    u32 luNumLines;
    const CgsResource::CgsUtf8* lpStartLine;
    s32 liSlotIndex = 0;
    s32 liStringPairIndex = 0;
    f32 lfYPos = 0.0f;

    while (true)
    {
        switch (meCreditsType)
        {
        case E_CREDITS_TYPE_END:
            CgsCore::SPrintf(lacTitleName, 128, "CREDITS_TITLE_%d", liStringPairIndex);
            CgsCore::SPrintf(lacNormalName, 128, "CREDITS_DETAIL_%d", liStringPairIndex);
            break;
        case E_CREDITS_TYPE_REPLAY:
            CgsCore::SPrintf(lacTitleName, 128, "REPLAY_CREDITS_TITLE_%d", liStringPairIndex);
            CgsCore::SPrintf(lacNormalName, 128, "REPLAY_CREDITS_DETAIL_%d", liStringPairIndex);
            break;
        default:
            CGS_FAIL_STREAM_AT("Invalid type of credits to render : " << meCreditsType << "\n", CGS_ARTIST_FILE, 475);
            CgsCore::SPrintf(lacTitleName, 128, "CREDITS_TITLE_%d", liStringPairIndex);
            CgsCore::SPrintf(lacNormalName, 128, "CREDITS_DETAIL_%d", liStringPairIndex);
            break;
        }

        const CgsResource::CgsUtf8* lpTitleString = mpLanguageManager->FindString(lacTitleName);
        const CgsResource::CgsUtf8* lpNormalString = mpLanguageManager->FindString(lacNormalName);

        if (lpNormalString == 0)
        {
            // The replay credits may skip any of their first three pairs.
            if (meCreditsType == E_CREDITS_TYPE_REPLAY && liStringPairIndex < 3)
            {
                ++liStringPairIndex;
                continue;
            }
            break;
        }

        if (lpTitleString != 0)
        {
            maParagraphs[liSlotIndex].mbTitle = true;
            maParagraphs[liSlotIndex].mfPosition = lfYPos;
            maParagraphs[liSlotIndex].mpText = lpTitleString;
            mTitleTextObject.SetText(lpTitleString);
            luNumLines = mTitleTextObject.GetNumLinesAndStartLine(0, &lpStartLine) - 1;
            maParagraphs[liSlotIndex].mfHeight = luNumLines * mTitleTextObject.mfFontHeight;
            lfYPos += maParagraphs[liSlotIndex].mfHeight + KF_PARAGRAPH_SPACING0;
            ++liSlotIndex;
        }

        maParagraphs[liSlotIndex].mbTitle = false;
        maParagraphs[liSlotIndex].mfPosition = lfYPos;
        maParagraphs[liSlotIndex].mpText = lpNormalString;
        mNormalTextObject.SetText(lpNormalString);
        luNumLines = mNormalTextObject.GetNumLinesAndStartLine(0, &lpStartLine) - 1;
        maParagraphs[liSlotIndex].mfHeight = luNumLines * mNormalTextObject.mfFontHeight;
        lfYPos += maParagraphs[liSlotIndex].mfHeight + KF_PARAGRAPH_SPACING1;
        ++liSlotIndex;
        ++liStringPairIndex;
    }

    miNumStrings = liSlotIndex;
}

// ARTIST 0x8245DE40, DWARF cpp:295 (locals liIndex :309, the function static _lbAdditive :339, 0x82FB3784): the drop shadows of the
// paragraphs in view, then the text over them.
void CreditsTextRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    RecalculateParagraphs();

    if (mfFade <= 0.0f)
        return;

    lpImRenderers->mpIm2dRenderBuffer->BeginRendering();
    lpImRenderers->mpIm2dRenderBuffer->SetTransform(mScreenTransform);

    s32 liIndex;
    for (liIndex = 0; liIndex < miNumStrings; ++liIndex)
    {
        if (maParagraphs[liIndex].mfPosition <= mfScroll + KF_TEXTBOX_HEIGHT && maParagraphs[liIndex].mfPosition + maParagraphs[liIndex].mfHeight >= mfScroll)
        {
            if (maParagraphs[liIndex].mbTitle)
            {
                mTitleTextObject.mv2TopLeft.Set(KF_CREDITS_DROPSHADOW_X, maParagraphs[liIndex].mfPosition - mfScroll + KF_CREDITS_DROPSHADOW_Y);
                mTitleTextObject.mv2BottomRight.Set(KF_TEXTBOX_WIDTH + KF_CREDITS_DROPSHADOW_X, maParagraphs[liIndex].mfPosition + maParagraphs[liIndex].mfHeight - mfScroll + KF_CREDITS_DROPSHADOW_Y);
                mTitleTextObject.SetText(maParagraphs[liIndex].mpText);
                mTitleTextObject.mTextColour = CgsGraphics::RGBA(0, 0, 0, static_cast<u8>(static_cast<s32>(KF_DROPSHADOW_ALPHA * mfFade + 0.5f)));
                mpTextRenderer->RenderStringFadingY(lpImRenderers->mpIm2dRenderBuffer, mTitleTextObject, 0.0f, -100.0f, KF_TEXTBOX_HEIGHT + 100.0f, KF_TEXTBOX_HEIGHT);
            }
            else
            {
                mNormalTextObject.mv2TopLeft.Set(KF_CREDITS_DROPSHADOW_X, maParagraphs[liIndex].mfPosition - mfScroll + KF_CREDITS_DROPSHADOW_Y);
                mNormalTextObject.mv2BottomRight.Set(KF_TEXTBOX_WIDTH + KF_CREDITS_DROPSHADOW_X, maParagraphs[liIndex].mfPosition + maParagraphs[liIndex].mfHeight - mfScroll + KF_CREDITS_DROPSHADOW_Y);
                mNormalTextObject.SetText(maParagraphs[liIndex].mpText);
                mNormalTextObject.mTextColour = CgsGraphics::RGBA(0, 0, 0, static_cast<u8>(static_cast<s32>(KF_DROPSHADOW_ALPHA * mfFade + 0.5f)));
                mpTextRenderer->RenderStringFadingY(lpImRenderers->mpIm2dRenderBuffer, mNormalTextObject, 0.0f, -100.0f, KF_TEXTBOX_HEIGHT + 100.0f, KF_TEXTBOX_HEIGHT);
            }
        }
    }

    static bool _lbAdditive = false;
    if (_lbAdditive)
    {
        lpImRenderers->mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive);   // 0x83010F24
    }

    for (liIndex = 0; liIndex < miNumStrings; ++liIndex)
    {
        if (maParagraphs[liIndex].mfPosition <= mfScroll + KF_TEXTBOX_HEIGHT && maParagraphs[liIndex].mfPosition + maParagraphs[liIndex].mfHeight >= mfScroll)
        {
            if (maParagraphs[liIndex].mbTitle)
            {
                mTitleTextObject.mv2TopLeft.Set(0.0f, maParagraphs[liIndex].mfPosition - mfScroll);
                mTitleTextObject.mv2BottomRight.Set(KF_TEXTBOX_WIDTH, maParagraphs[liIndex].mfPosition + maParagraphs[liIndex].mfHeight - mfScroll);
                mTitleTextObject.SetText(maParagraphs[liIndex].mpText);
                mTitleTextObject.mTextColour = CgsGraphics::RGBA(static_cast<u8>(KI_CREDITS_BRIGHTNESS), static_cast<u8>(KI_CREDITS_BRIGHTNESS),
                    static_cast<u8>(KI_CREDITS_BRIGHTNESS), static_cast<u8>(static_cast<s32>(mfFade * 255.0f + 0.5f)));
                mpTextRenderer->RenderStringFadingY(lpImRenderers->mpIm2dRenderBuffer, mTitleTextObject, 0.0f, KF_FADE_BORDER, KF_TEXTBOX_HEIGHT - KF_FADE_BORDER, KF_TEXTBOX_HEIGHT);
            }
            else
            {
                mNormalTextObject.mv2TopLeft.Set(0.0f, maParagraphs[liIndex].mfPosition - mfScroll);
                mNormalTextObject.mv2BottomRight.Set(KF_TEXTBOX_WIDTH, maParagraphs[liIndex].mfPosition + maParagraphs[liIndex].mfHeight - mfScroll);
                mNormalTextObject.SetText(maParagraphs[liIndex].mpText);
                mNormalTextObject.mTextColour = CgsGraphics::RGBA(static_cast<u8>(KI_CREDITS_BRIGHTNESS), static_cast<u8>(KI_CREDITS_BRIGHTNESS),
                    static_cast<u8>(KI_CREDITS_BRIGHTNESS), static_cast<u8>(static_cast<s32>(mfFade * 255.0f + 0.5f)));
                mpTextRenderer->RenderStringFadingY(lpImRenderers->mpIm2dRenderBuffer, mNormalTextObject, 0.0f, KF_FADE_BORDER, KF_TEXTBOX_HEIGHT - KF_FADE_BORDER, KF_TEXTBOX_HEIGHT);
            }
        }
    }

    lpImRenderers->mpIm2dRenderBuffer->EndRendering();
}

// ARTIST 0x824571B8, DWARF cpp:143 (locals lpLoadNotification :152, lpFont :157, lpcFontName :161, lpTexture :190,
// lTextureStateParams :193). Event 587 picks the end or the replay credits.
void CreditsTextRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_FILE, 147);
    switch (lEventType)
    {
    case 14:
    {
        const CgsGui::GuiEventLoadNotification* lpLoadNotification = static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        CGS_ASSERT_STREAM_AT(*static_cast<void* const*>(lpLoadNotification->mResourceHandle.mpResourceMemory) != 0,
                             "Invalid resource data sent AboveCarRenderer::RecvEvent", CGS_ARTIST_FILE, 162);
        if (lpLoadNotification->meRequestType == 16)
        {
            CgsResource::SafeResourceHandle<CgsResource::Font> lpFont;
            lpFont = lpLoadNotification->mResourceHandle;
            CGS_ASSERT_AT(lpFont != CgsResource::NULLResourceHandle, "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 168);

            const char* lpcFontName = lpFont->macTypefaceFamilyName;
            if (_strnicmp(lpcFontName, "B5EAConDisS", 11) == 0)
            {
                mpNormalFont = lpFont;
            }
            if (mpNormalFont == CgsResource::NULLResourceHandle &&
                _strnicmp(lpcFontName, mpLanguageManager->GetDefaultFont(), std::strlen(mpLanguageManager->GetDefaultFont())) == 0)
            {
                mpNormalFont = lpFont;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "CreditsTextRenderer: using default font " << mpNormalFont->macTypefaceFamilyName << "/"
                                               << mpNormalFont->macTypefaceStyleName << "\n";
                }
            }
            if (mpTitleFont == CgsResource::NULLResourceHandle && _strnicmp(lpFont->macTypefaceFamilyName, "machinestd-bold", 15) == 0)
            {
                mpTitleFont = lpFont;
            }
        }
        else if (lpLoadNotification->meRequestType == 11 && lpLoadNotification->muLoadRequestId == 203)
        {
            renderengine::Texture2D* lpTexture =
                *static_cast<renderengine::Texture2D* const*>(lpLoadNotification->mResourceHandle.mpResourceMemory);
            CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 200);
            renderengine::TextureState::Parameters lTextureStateParams;
            lTextureStateParams.SetTexture(lpTexture);
            lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
            lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
            lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            mBackgroundMaskTextureStateResource = mpHeapAllocator->Allocate(
                renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
            mpBackgroundMaskTextureState = renderengine::TextureState::Initialize(mBackgroundMaskTextureStateResource, lTextureStateParams);
        }
        break;
    }
    case 587:
        meCreditsType = *reinterpret_cast<const ECreditsType*>(lpEvent);
        break;
    }
}

// ARTIST 0x824575F0, DWARF cpp:221 (locals :225..:229, lvfAngleRads :242, lvSinCos :243, lCombined :257): the box's pixels turned about
// its centre, moved to its place on the 1280 x 720 screen and scaled to the device, corrected for the aspect ratio.
void CreditsTextRenderer::Update()
{
    Matrix33 lPixelToScreenScale(rw::math::vpu::GetVector3_XAxis() * KVF_2RECIP1280, rw::math::vpu::GetVector3_YAxis() * KVF_NEG2RECIP720, rw::math::vpu::GetVector3_ZAxis());
    Matrix33 lCentreTranslation(rw::math::vpu::GetVector3_XAxis(), rw::math::vpu::GetVector3_YAxis(),
        Vector3(VecFloat(KF_TEXTBOX_WIDTH * -0.5f), VecFloat(KF_TEXTBOX_HEIGHT * -0.5f), rw::math::vpu::GetVecFloat_One()));

    VecFloat lvfAngleRads = VecFloat(KF_TEXTBOX_ANGLE) * CgsNumeric::GetVecFloat_DegreesToRadians();
    // DWARF: SinCos(VecFloat), which returns the pair in X and Y; the tree does not have that overload yet.
    Vector4 lvSinCos(rw::math::vpu::Sin(lvfAngleRads), rw::math::vpu::Cos(lvfAngleRads), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero());
    Matrix33 lPixelSpaceRotation(rw::math::vpu::GetVector3_XAxis() * lvSinCos.Y() - rw::math::vpu::GetVector3_YAxis() * lvSinCos.X(),
        rw::math::vpu::GetVector3_XAxis() * lvSinCos.X() + rw::math::vpu::GetVector3_YAxis() * lvSinCos.Y(), rw::math::vpu::GetVector3_ZAxis());

    Matrix33 lFinalTranslation(rw::math::vpu::GetVector3_XAxis(), rw::math::vpu::GetVector3_YAxis(),
        Vector3(VecFloat(KF_TEXTBOX_CENTRE_X - 640.0f), VecFloat(KF_TEXTBOX_CENTRE_Y - 360.0f), rw::math::vpu::GetVecFloat_One()));
    // DWARF: Matrix33's constructor from the fpu matrix (matrix33_type_inline.h), which the tree does not have; the same nine reads.
    Matrix33 lAspectCorrection(CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetX().GetX(), CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetX().GetY(), CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetX().GetZ(),
        CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetY().GetX(), CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetY().GetY(), CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetY().GetZ(),
        CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetZ().GetX(), CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetZ().GetY(), CgsGraphics::Im2dTransform::GetAspectCorrectionMatrix().GetZ().GetZ());

    Matrix33 lCombined = lCentreTranslation * lPixelSpaceRotation * lFinalTranslation * lPixelToScreenScale * lAspectCorrection;
    mScreenTransform.Construct(Vector2(lCombined.ZAxis().X(), lCombined.ZAxis().Y()), Vector2(lCombined.XAxis().X(), lCombined.XAxis().Y()),
                               Vector2(lCombined.YAxis().X(), lCombined.YAxis().Y()), 0.0f, rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_One());

    if (mbRenderEnabled)
    {
        mfScroll += KF_SCROLL_SPEED * 0.016666668f;
        mfFade += KF_FADE_IN_SPEED * 0.016666668f;
    }
    if (mfScroll > maParagraphs[miNumStrings - 1].mfPosition + maParagraphs[miNumStrings - 1].mfHeight + KF_TEXTBOX_HEIGHT)
    {
        mfScroll = -KF_TEXTBOX_HEIGHT;
    }
    if (mfFade > 1.0f)
    {
        mfFade = 1.0f;
    }
}
}
