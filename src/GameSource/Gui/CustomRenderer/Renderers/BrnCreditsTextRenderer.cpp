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
#include <cmath>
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
namespace {
// Literal constants of the bodies (not DWARF variables).
const f32 KF_ONE=1.0f, KF_SHADOW_FADE_RAMP=-100.0f, KF_FADE_Y_MARGIN=100.0f;
}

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

void CreditsTextRenderer::RecalculateParagraphs()
{

    mTitleTextObject.Construct(0, 0);
    mTitleTextObject.mpFont         = mpTitleFont;
    mTitleTextObject.mbAutosize     = false;
    mTitleTextObject.mfFontHeight = KF_LARGE_TEXT_SIZE;
    mTitleTextObject.mv2TopLeft.x  = 0.0f;
    mTitleTextObject.mv2TopLeft.y  = 0.0f;
    mTitleTextObject.mv2BottomRight.x = KF_TEXTBOX_WIDTH;
    mTitleTextObject.mv2BottomRight.y = KF_TEXTBOX_HEIGHT;
    mTitleTextObject.mbMultiLine    = 1;
    mTitleTextObject.mbWordWrap     = 1;
    mTitleTextObject.mbItalic       = 1;

    mNormalTextObject.Construct(0, 0);
    mNormalTextObject.mpFont        = mpNormalFont;
    mNormalTextObject.mbAutosize    = false;
    mNormalTextObject.mfFontHeight = KF_SMALL_TEXT_SIZE;
    mNormalTextObject.mv2TopLeft.x = 0.0f;
    mNormalTextObject.mv2TopLeft.y = 0.0f;
    mNormalTextObject.mv2BottomRight.x = KF_TEXTBOX_WIDTH;
    mNormalTextObject.mv2BottomRight.y = KF_TEXTBOX_HEIGHT;
    mNormalTextObject.mbMultiLine   = 1;
    mNormalTextObject.mbWordWrap    = 1;
    mNormalTextObject.mbItalic      = 1;

    s32 liCount = 0;
    f32 lfScrollPos = 0.0f;

    if (mpTextRenderer != 0 && mpLanguageManager != 0 &&
        !mpTitleFont.IsNull() && !mpNormalFont.IsNull())
    {
        const char* const lpcDetailFmt      = "CREDITS_DETAIL_%d";
        const char* const lpcTitleFmt       = "CREDITS_TITLE_%d";
        const char* const lpcReplayDetailFmt = "REPLAY_CREDITS_DETAIL_%d";
        const char* const lpcReplayTitleFmt  = "REPLAY_CREDITS_TITLE_%d";

        char lacTitleKey[128];
        char lacDetailKey[128];

        for (s32 liIndex = 0; ; )
        {

            const char* lpcTitleFmtSel;
            const char* lpcDetailFmtSel;
            if (meCreditsType == E_CREDITS_TYPE_END)
            {
                lpcTitleFmtSel  = lpcTitleFmt;
                lpcDetailFmtSel = lpcDetailFmt;
            }
            else if (meCreditsType == E_CREDITS_TYPE_REPLAY)
            {
                lpcTitleFmtSel  = lpcReplayTitleFmt;
                lpcDetailFmtSel = lpcReplayDetailFmt;
            }
            else
            {
                CGS_FAIL_STREAM_AT("Invalid type of credits to render : " << meCreditsType << "\n", CGS_ARTIST_FILE, 475);
                lpcTitleFmtSel  = lpcTitleFmt;
                lpcDetailFmtSel = lpcDetailFmt;
            }

            CgsCore::SPrintf(lacTitleKey, 128, lpcTitleFmtSel, liIndex);
            CgsCore::SPrintf(lacDetailKey, 128, lpcDetailFmtSel, liIndex);

            const CgsResource::CgsUtf8* lpTitleString =
                mpLanguageManager->FindString(lacTitleKey);
            const CgsResource::CgsUtf8* lpDetailString =
                mpLanguageManager->FindString(lacDetailKey);

            if (lpDetailString == 0)
            {

                if (meCreditsType != E_CREDITS_TYPE_REPLAY || liIndex >= 3)
                    break;
                ++liIndex;
                continue;
            }

            if (lpTitleString != 0)
            {
                maParagraphs[liCount].mfPosition = lfScrollPos;
                maParagraphs[liCount].mpText     = lpTitleString;
                maParagraphs[liCount].mbTitle    = true;

                mTitleTextObject.mpUtf8String = lpTitleString;
                if (mTitleTextObject.mbWordWrap == 1)
                    mTitleTextObject.CalculateAutosizing();

                const CgsResource::CgsUtf8* lpLine = 0;
                const u32 luLines =
                    mTitleTextObject.GetNumLinesAndStartLine(0, &lpLine) - 1;
                const f32 lfHeight = static_cast<f32>(luLines) * mTitleTextObject.mfFontHeight;
                maParagraphs[liCount].mfHeight = lfHeight;
                lfScrollPos += lfHeight + KF_PARAGRAPH_SPACING0;
                ++liCount;
            }

            maParagraphs[liCount].mfPosition = lfScrollPos;
            maParagraphs[liCount].mpText     = lpDetailString;
            maParagraphs[liCount].mbTitle    = false;

            mNormalTextObject.mpUtf8String = lpDetailString;
            if (mNormalTextObject.mbWordWrap == 1)
                mNormalTextObject.CalculateAutosizing();

            const CgsResource::CgsUtf8* lpLine2 = 0;
            const u32 luLines2 =
                mNormalTextObject.GetNumLinesAndStartLine(0, &lpLine2) - 1;
            const f32 lfHeight2 = static_cast<f32>(luLines2) * mNormalTextObject.mfFontHeight;
            maParagraphs[liCount].mfHeight = lfHeight2;
            lfScrollPos += lfHeight2 + KF_PARAGRAPH_SPACING1;
            ++liCount;

            ++liIndex;
        }
    }

    miNumStrings = liCount;
}

void CreditsTextRenderer::RenderComponent(CgsGui::ImRendererSet* lpRendererSet)
{
    RecalculateParagraphs();

    if (mfFade <= 0.0f)
        return;

    CgsGraphics::Im2dRenderBuffer* lpBuffer = lpRendererSet->mpIm2dRenderBuffer;

    lpBuffer->BeginRendering();
    lpBuffer->SetTransform(mScreenTransform);

    for (s32 liPara = 0; liPara < miNumStrings; ++liPara)
    {
        const ParagraphInfo& lrPara = maParagraphs[liPara];
        if (lrPara.mfPosition <= (mfScroll + KF_TEXTBOX_HEIGHT) &&
            (lrPara.mfPosition + lrPara.mfHeight) >= mfScroll)
        {
            const f32 lfTopY = (lrPara.mfPosition - mfScroll) + KF_CREDITS_DROPSHADOW_Y;
            CgsGraphics::TextObject* lpObject;
            if (lrPara.mbTitle)
            {
                mTitleTextObject.mv2TopLeft.x  = KF_CREDITS_DROPSHADOW_X;
                mTitleTextObject.mv2TopLeft.y  = lfTopY;
                mTitleTextObject.mv2BottomRight.x = KF_TEXTBOX_WIDTH + KF_CREDITS_DROPSHADOW_X;
                mTitleTextObject.mv2BottomRight.y =
                    ((lrPara.mfPosition + lrPara.mfHeight) - mfScroll) + KF_CREDITS_DROPSHADOW_Y;
                mTitleTextObject.mpUtf8String   = lrPara.mpText;
                if (mTitleTextObject.mbWordWrap == 1)
                    mTitleTextObject.CalculateAutosizing();

                const u32 luAlpha = static_cast<u32>(KF_DROPSHADOW_ALPHA * mfFade + 0.5f);
                mTitleTextObject.mTextColour = CgsGraphics::RGBA(0, 0, 0, static_cast<u8>(luAlpha));
                lpObject = &mTitleTextObject;
            }
            else
            {
                mNormalTextObject.mv2TopLeft.x  = KF_CREDITS_DROPSHADOW_X;
                mNormalTextObject.mv2TopLeft.y  = lfTopY;
                mNormalTextObject.mv2BottomRight.x = KF_TEXTBOX_WIDTH + KF_CREDITS_DROPSHADOW_X;
                mNormalTextObject.mv2BottomRight.y =
                    ((lrPara.mfPosition + lrPara.mfHeight) - mfScroll) + KF_CREDITS_DROPSHADOW_Y;
                mNormalTextObject.mpUtf8String   = lrPara.mpText;
                if (mNormalTextObject.mbWordWrap == 1)
                    mNormalTextObject.CalculateAutosizing();
                const u32 luAlpha = static_cast<u32>(KF_DROPSHADOW_ALPHA * mfFade + 0.5f);
                mNormalTextObject.mTextColour = CgsGraphics::RGBA(0, 0, 0, static_cast<u8>(luAlpha));
                lpObject = &mNormalTextObject;
            }

            mpTextRenderer->RenderStringFadingY(lpBuffer, *lpObject, 0.0f, KF_SHADOW_FADE_RAMP,
                                                KF_TEXTBOX_HEIGHT + KF_FADE_Y_MARGIN,
                                                KF_TEXTBOX_HEIGHT);
        }
    }

    for (s32 liPara = 0; liPara < miNumStrings; ++liPara)
    {
        const ParagraphInfo& lrPara = maParagraphs[liPara];
        if (lrPara.mfPosition <= (mfScroll + KF_TEXTBOX_HEIGHT) &&
            (lrPara.mfPosition + lrPara.mfHeight) >= mfScroll)
        {
            CgsGraphics::TextObject* lpObject;
            if (lrPara.mbTitle)
            {
                mTitleTextObject.mv2TopLeft.y  = lrPara.mfPosition - mfScroll;
                mTitleTextObject.mv2TopLeft.x  = 0.0f;
                mTitleTextObject.mv2BottomRight.x = KF_TEXTBOX_WIDTH;
                mTitleTextObject.mv2BottomRight.y =
                    (lrPara.mfPosition + lrPara.mfHeight) - mfScroll;
                mTitleTextObject.mpUtf8String   = lrPara.mpText;
                if (mTitleTextObject.mbWordWrap == 1)
                    mTitleTextObject.CalculateAutosizing();

                const u32 luAlpha = static_cast<u32>(mfFade * 255.0f + 0.5f) & 0xFF;
                const u32 luBrightness = 255u;
                mTitleTextObject.mTextColour = CgsGraphics::RGBA(static_cast<u8>(luBrightness), static_cast<u8>(luBrightness),
                    static_cast<u8>(luBrightness), static_cast<u8>(luAlpha));
                lpObject = &mTitleTextObject;
            }
            else
            {
                mNormalTextObject.mv2TopLeft.y  = lrPara.mfPosition - mfScroll;
                mNormalTextObject.mv2TopLeft.x  = 0.0f;
                mNormalTextObject.mv2BottomRight.x = KF_TEXTBOX_WIDTH;
                mNormalTextObject.mv2BottomRight.y =
                    (lrPara.mfPosition + lrPara.mfHeight) - mfScroll;
                mNormalTextObject.mpUtf8String   = lrPara.mpText;
                if (mNormalTextObject.mbWordWrap == 1)
                    mNormalTextObject.CalculateAutosizing();
                const u32 luAlpha = static_cast<u32>(mfFade * 255.0f + 0.5f) & 0xFF;
                const u32 luBrightness = 255u;
                mNormalTextObject.mTextColour = CgsGraphics::RGBA(static_cast<u8>(luBrightness), static_cast<u8>(luBrightness),
                    static_cast<u8>(luBrightness), static_cast<u8>(luAlpha));
                lpObject = &mNormalTextObject;
            }

            mpTextRenderer->RenderStringFadingY(lpBuffer, *lpObject, 0.0f, KF_FADE_BORDER,
                                                KF_TEXTBOX_HEIGHT - KF_FADE_BORDER,
                                                KF_TEXTBOX_HEIGHT);
        }
    }

    lpBuffer->EndRendering();
}

// ARTIST RecvEvent @824571B8: native load notifications provide both fonts
// and the background mask; 587 selects end or replay credits.
void CreditsTextRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventType)
{
    CGS_ASSERT_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_FILE, 168);
    if (liEventType == 14)
    {
        const CgsGui::GuiEventLoadNotification* lpNotification =
            static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        CgsResource::SafeResourceHandle<CgsResource::Font> lFont;
        lFont.mpResourceMemory = lpNotification->mResourceHandle.mpResourceMemory;
        lFont.mpSourceEntry = lpNotification->mResourceHandle.mpSourceEntry;
        CGS_ASSERT_STREAM_AT(lFont.mpResourceMemory && *static_cast<void**>(lFont.mpResourceMemory),
    "Invalid resource data sent AboveCarRenderer::RecvEvent", CGS_ARTIST_FILE, 162);
        if (lpNotification->meRequestType == 16)
        {
            CGS_ASSERT_AT(!lFont.IsNull(), "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 168);
            const char* lpcFamily = lFont->macTypefaceFamilyName;
            if (_strnicmp(lpcFamily, "B5EAConDisS", 11) == 0)
                mpNormalFont = lFont;
            if (mpNormalFont.IsNull())
            {
                const char* lpcDefault = mpLanguageManager->GetDefaultFont();
                if (_strnicmp(lpcFamily, lpcDefault, std::strlen(lpcDefault)) == 0)
                    mpNormalFont = lFont;
            }
            if (mpTitleFont.IsNull() && _strnicmp(lpcFamily, "machinestd-bold", 15) == 0)
                mpTitleFont = lFont;
        }
        else if (lpNotification->meRequestType == 11 && lpNotification->muLoadRequestId == 203)
        {
            renderengine::TextureState::Parameters lParameters;
            lParameters.muAddressU = 2;
            lParameters.muAddressV = 2;
            lParameters.muMagFilter = 1;
            lParameters.muMinFilter = 1;
            lParameters.muMipFilter = 2;
            lParameters.muMinMipLevel = 13;
            lParameters.muMaxAnisotropy = 1;
            lParameters.mbPointBorderEnable = 1;
            lParameters.mbUnidentified44 = 1;
            lParameters.mpTexture = *static_cast<renderengine::Texture**>(lFont.mpResourceMemory);
            CGS_ASSERT(lParameters.mpTexture != 0, "lpTexture!=NULL");
            rw::ResourceDescriptor lDescriptor = renderengine::TextureState::GetResourceDescriptor(lParameters);
            mBackgroundMaskTextureStateResource = mpHeapAllocator->DoAllocate(lDescriptor, 0);
            mpBackgroundMaskTextureState = renderengine::TextureState::Initialize(
                mBackgroundMaskTextureStateResource, lParameters);
        }
    }
    else if (liEventType == 587)
        meCreditsType = static_cast<ECreditsType>(*reinterpret_cast<const s32*>(lpEvent));
}

void CreditsTextRenderer::Update()
{
    // Scalar form of 824575F0..82457B14: centre the box, rotate it, then
    // convert logical pixels to NDC. The CRT initialisers read here are
    // KVF_DEGREES_TO_RADIANS (0x82FB3450, ARTIST 0x82457608..0x82457624),
    // KVF_2RECIP1280 (0x82FB3270, 0x82457674) and KVF_NEG2RECIP720 (0x82FB3260, 0x824576B8).
    // The final basis/origin agree with evaluation of the original instructions, including VMX.
    VecFloat lvfAngleRads = VecFloat(KF_TEXTBOX_ANGLE) * CgsNumeric::GetVecFloat_DegreesToRadians();
    const f32 lfSin = std::sin(lvfAngleRads.GetFloat());
    const f32 lfCos = std::cos(lvfAngleRads.GetFloat());
    const Vector4 lRightUp(lfCos * KVF_2RECIP1280.GetFloat(), -(lfSin * KVF_NEG2RECIP720.GetFloat()),
                           lfSin * KVF_2RECIP1280.GetFloat(), lfCos * KVF_NEG2RECIP720.GetFloat());
    mScreenTransform.mRightUp = lRightUp;
    const Vector4 lOrigin(
        (KF_TEXTBOX_CENTRE_X - 640.0f - 0.5f * (KF_TEXTBOX_WIDTH * lfCos + KF_TEXTBOX_HEIGHT * lfSin)) * KVF_2RECIP1280.GetFloat(),
        (KF_TEXTBOX_CENTRE_Y - 360.0f + 0.5f * (KF_TEXTBOX_WIDTH * lfSin - KF_TEXTBOX_HEIGHT * lfCos)) * KVF_NEG2RECIP720.GetFloat(),
        0.0f, 0.0f);
    mScreenTransform.mOriginXYZ = lOrigin;
    const Vector4 lShift(0.0f, 0.0f, 0.0f, 0.0f);
    mScreenTransform.mColourShift = lShift;
    const Vector4 lScale(1.0f, 1.0f, 1.0f, 1.0f);
    mScreenTransform.mColourScale = lScale;
    mScreenTransform.TransformByAspectRatio();
    if (mbRenderEnabled)
    {
        mfScroll += KF_SCROLL_SPEED * 0.016666668f;
        mfFade += KF_FADE_IN_SPEED * 0.016666668f;
    }
    // 82457B6C/70 address paragraph N-1's position/height. The old
    // reconstruction mistook byte offsets for array indices N+6 and N.
    if (miNumStrings > 0)
    {
        const ParagraphInfo& lrLast = maParagraphs[miNumStrings - 1];
        if (mfScroll > lrLast.mfPosition + lrLast.mfHeight + KF_TEXTBOX_HEIGHT)
            mfScroll = -KF_TEXTBOX_HEIGHT;
    }
    if (mfFade > KF_ONE)
        mfFade = KF_ONE;
}
}
