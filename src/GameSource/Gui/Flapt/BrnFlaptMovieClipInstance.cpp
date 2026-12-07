#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"

#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldInstance.h"
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"
#define CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipInstance.cpp"
#define CGS_ARTIST_FILE_BRNFLAPTRENDERER_CPP "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptRenderer.cpp"
// The live FLApt clip node. Construct and GetNthChild are reconstructed from
// ARTIST @0x82470040 / @0x8246C450; declaration names come from DecFIGS.
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipInstance.cpp".

namespace BrnFlapt
{

MovieClipInstance::SoundTriggerCallback MovieClipInstance::gpSoundTriggerCallback = 0;
void* MovieClipInstance::gpSoundTriggerUserData = 0;

namespace
{
    void CopyVector(rw::math::vpu::Vector4& lrDestination,
                    const FloatVector4& lrSource)
    {
        lrDestination.Set(lrSource.x, lrSource.y, lrSource.z, lrSource.w);
    }

    // Compose a draw item's local Im2dTransform onto the renderer's current (parent)
    // world transform and push the product as the new stack top. This is the de-optimised
    // form of the VMX128 compose the X360 inlines at every MovieClipInstance::Render draw
    // site (the lvx128/vmaddfp/vperm/stvx128 block around 0x82471960): an affine 2x2 +
    // translation concatenation (parent applied after child) plus the Flapt colour
    // transform (scale multiplies, shift adds). Written as named-component scalar math per
    // the project's x64 semantic-parity-by-named-members rule.
    //
    // mRightUp lane order: {m00, m10, m01, m11} -- the SERIALISED flapt/apt 2x2 {a,b,c,d}
    // raw (right basis = (.x,.y), up basis = (.z,.w)), the same packing the Apt path uses
    // (AptCallbackRender::SetVertexMatrix + the dispatch fold). Point fold (CgsIm2d.cpp):
    //   out.x = mOriginXYZ.x + mRightUp.x*p.x + mRightUp.z*p.y
    //   out.y = mOriginXYZ.y + mRightUp.y*p.x + mRightUp.w*p.y
    // GROUND-TRUTHED via the FLAPTHUD save-icon spin keyframes (2026-07-20): the serialised
    // lanes are byte-identical to the GUIAPT B5SAVEICONCOMPONENT apt matrices ({a,b,c,d} SWF
    // order, +12.3 deg/frame CLOCKWISE); the earlier transposed reading ({m00,m01,m10,m11},
    // inferred from the diagonal-only screen-transform vperm, which cannot distinguish the
    // two) spun every flapt rotation BACKWARDS while leaving axis-aligned content intact.
    void ComposeDrawTransform(FlaptRenderer* lpRenderer,
                              const CgsGraphics::Im2dTransform& lrLocal)
    {
        const CgsGraphics::Im2dTransform& lrParent = lpRenderer->maTransformStack.Peek();
        CgsGraphics::Im2dTransform* const lpWorld  = lpRenderer->maTransformStack.Grow();

        // Affine basis: world 2x2 = parent 2x2 * child 2x2 (column-vector convention,
        // M = [x z; y w]).
        lpWorld->mRightUp.SetX(lrParent.mRightUp.GetX().GetFloat() * lrLocal.mRightUp.GetX().GetFloat()
                            + lrParent.mRightUp.GetZ().GetFloat() * lrLocal.mRightUp.GetY().GetFloat());
        lpWorld->mRightUp.SetY(lrParent.mRightUp.GetY().GetFloat() * lrLocal.mRightUp.GetX().GetFloat()
                            + lrParent.mRightUp.GetW().GetFloat() * lrLocal.mRightUp.GetY().GetFloat());
        lpWorld->mRightUp.SetZ(lrParent.mRightUp.GetX().GetFloat() * lrLocal.mRightUp.GetZ().GetFloat()
                            + lrParent.mRightUp.GetZ().GetFloat() * lrLocal.mRightUp.GetW().GetFloat());
        lpWorld->mRightUp.SetW(lrParent.mRightUp.GetY().GetFloat() * lrLocal.mRightUp.GetZ().GetFloat()
                            + lrParent.mRightUp.GetW().GetFloat() * lrLocal.mRightUp.GetW().GetFloat());

        // Translation: world origin = parent 2x2 * child origin + parent origin.
        lpWorld->mOriginXYZ.SetX(lrParent.mRightUp.GetX().GetFloat() * lrLocal.mOriginXYZ.GetX().GetFloat()
                              + lrParent.mRightUp.GetZ().GetFloat() * lrLocal.mOriginXYZ.GetY().GetFloat()
                              + lrParent.mOriginXYZ.GetX().GetFloat());
        lpWorld->mOriginXYZ.SetY(lrParent.mRightUp.GetY().GetFloat() * lrLocal.mOriginXYZ.GetX().GetFloat()
                              + lrParent.mRightUp.GetW().GetFloat() * lrLocal.mOriginXYZ.GetY().GetFloat()
                              + lrParent.mOriginXYZ.GetY().GetFloat());
        lpWorld->mOriginXYZ.SetZ(lrParent.mOriginXYZ.GetZ().GetFloat());   // 2D depth inherited from parent
        lpWorld->mOriginXYZ.SetW(0.0f);

        // Colour transform: scale multiplies, shift adds (component-wise).
        lpWorld->mColourScale.Set(lrParent.mColourScale.GetX().GetFloat() * lrLocal.mColourScale.GetX().GetFloat(), lrParent.mColourScale.GetY().GetFloat() * lrLocal.mColourScale.GetY().GetFloat(), lrParent.mColourScale.GetZ().GetFloat() * lrLocal.mColourScale.GetZ().GetFloat(), lrParent.mColourScale.GetW().GetFloat() * lrLocal.mColourScale.GetW().GetFloat());
        lpWorld->mColourShift.Set(lrParent.mColourShift.GetX().GetFloat() + lrLocal.mColourShift.GetX().GetFloat(), lrParent.mColourShift.GetY().GetFloat() + lrLocal.mColourShift.GetY().GetFloat(), lrParent.mColourShift.GetZ().GetFloat() + lrLocal.mColourShift.GetZ().GetFloat(), lrParent.mColourShift.GetW().GetFloat() + lrLocal.mColourShift.GetW().GetFloat());
    }
}

void MovieClipInstance::Construct(const MovieClip* lpMovieClip, const char* lpcName,
                                  MovieClipInstance* lpParent,
                                  CgsMemory::LinearMalloc* lpAlloc,
                                  const FlaptRenderer* lpRenderer,
                                  const RGBA* lpAlternateTextColours,
                                  s32 liNumAlternateColours)
{
    CGS_ASSERT_AT(lpMovieClip != 0, "lpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 76);
    CGS_ASSERT_AT(lpAlloc != 0, "lpAlloc", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 77);

    mpMovieClip      = lpMovieClip;
    mpcDEBUGName     = lpcName;
    mpParentInstance = lpParent;

    if (mpMovieClip->muNumChildren != 0)
    {
        mpaChildInstances = static_cast<MovieClipInstance*>(
            lpAlloc->Malloc(sizeof(MovieClipInstance) * mpMovieClip->muNumChildren));
        CGS_ASSERT_AT(mpaChildInstances != 0, "mpaChildInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 88);
    }
    else
    {
        mpaChildInstances = 0;
    }

    const u32 luNumTransforms = static_cast<u32>(mpMovieClip->muNumChildren)
                              + static_cast<u32>(mpMovieClip->muNumMeshes)
                              + static_cast<u32>(mpMovieClip->muNumTextFields);
    if (luNumTransforms != 0)
    {
        mpaTransforms = static_cast<CgsGraphics::Im2dTransform*>(
            lpAlloc->Malloc(sizeof(CgsGraphics::Im2dTransform) * luNumTransforms));
        CGS_ASSERT_AT(mpaTransforms != 0, "mpaTransforms", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 99);
    }
    else
    {
        mpaTransforms = 0;
    }

    if (mpMovieClip->muNumTextFields != 0)
    {
        mpaTextFieldInstances = static_cast<TextFieldInstance*>(
            lpAlloc->Malloc(sizeof(TextFieldInstance) * mpMovieClip->muNumTextFields));
        CGS_ASSERT_AT(mpaTextFieldInstances != 0, "mpaTextFieldInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 110);
    }
    else
    {
        mpaTextFieldInstances = 0;
    }

    if (mpMovieClip->muNumChildren != 0)
    {
        CGS_ASSERT_AT(mpMovieClip->mpauChildMovieClips != 0,
                   "mpMovieClip->mpauChildMovieClips", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 120);
        for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
        {
            const u32 luChildMovieClip = mpMovieClip->mpauChildMovieClips[luChild];
            CGS_ASSERT_AT(luChildMovieClip < mpMovieClip->mpFile->muNumMovieClips,
                       "luChildMovieClip < mpMovieClip->mpFile->muNumMovieClips", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 125);
            mpaChildInstances[luChild].Construct(
                &mpMovieClip->mpFile->mpaMovieClips[luChildMovieClip],
                mpMovieClip->mpaChildNames[luChild].mpacDEBUGString,
                this, lpAlloc, lpRenderer, lpAlternateTextColours,
                liNumAlternateColours);
        }
    }

    for (u32 luText = 0; luText < mpMovieClip->muNumTextFields; ++luText)
    {
        mpaTextFieldInstances[luText].Construct(
            mpMovieClip, luText, lpRenderer, lpAlternateTextColours,
            liNumAlternateColours);
    }

    // ARTIST copies the four-vector identity constant into every transform.
    for (u32 luTransform = 0; luTransform < luNumTransforms; ++luTransform)
    {
        CgsGraphics::Im2dTransform& lrTransform = mpaTransforms[luTransform];
        lrTransform.mOriginXYZ.Set(0.0f, 0.0f, 0.0f, 0.0f);
        lrTransform.mRightUp.Set(1.0f, 0.0f, 0.0f, 1.0f);
        lrTransform.mColourShift.Set(0.0f, 0.0f, 0.0f, 0.0f);
        lrTransform.mColourScale.Set(1.0f, 1.0f, 1.0f, 1.0f);
    }

    mfTimeTillNextFrame   = mpMovieClip->mpFile->mfTimePerFrame;
    muCurrentFrame        = static_cast<u16>(-1);
    muLastKeyFrameApplied = static_cast<u16>(-1);
    mpFrameTriggerCallback = 0;
    mpFrameTriggerUserData = 0;
    for (u32 luWord = 0; luWord < 3; ++luWord)
        maxPlacedChildren[luWord] = 0;
    mxFlags = 2;
    muParameterIndex = static_cast<u16>(-1);
}

void MovieClipInstance::GetNthChild(u32 luChild, MovieClipRef* lpOutRef) const
{
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1261);
    CGS_ASSERT_AT(mpaChildInstances != 0, "mpaChildInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1262);
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutMovieClipRef", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1263);
    CGS_ASSERT_AT(luChild < mpMovieClip->muNumChildren,
               "luChild < mpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1264);

    lpOutRef->Construct(&mpaChildInstances[luChild], &mpaTransforms[luChild]);
}

void MovieClipInstance::FindChildMovieClip(u32 luNameHash,
                                           MovieClipRef* lpOutRef,
                                           const char* lpcName)
{
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1047);
    CGS_ASSERT_AT(mpMovieClip->mpaChildNames != 0,
               "mpMovieClip->mpaChildNames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1048);
    CGS_ASSERT_AT(mpaChildInstances != 0, "mpaChildInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1049);
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutMovieClipRef", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1050);

    for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
    {
        if (mpMovieClip->mpaChildNames[luChild].muHash == luNameHash)
        {
            const u32 luTransform = luChild;   // DWARF :1060
            lpOutRef->Construct(&mpaChildInstances[luChild], &mpaTransforms[luTransform]);
            return;
        }
    }

    CGS_FAIL_STREAM_AT("Unable to find child movieclip with hash " << luNameHash << ", name " << lpcName
                       << " in movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1065);
}

void MovieClipInstance::FindChildMovieClipOnFrame(u32 luNameHash,
                                                  MovieClipRef* lpOutRef,
                                                  const char* lpcName)
{
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1142);
    CGS_ASSERT_AT(mpMovieClip->mpaChildNames != 0,
               "mpMovieClip->mpaChildNames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1143);
    CGS_ASSERT_AT(mpaChildInstances != 0, "mpaChildInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1144);
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutMovieClipRef", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1145);
    CGS_ASSERT_AT(mpMovieClip->muNumChildren < 96,
               "mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1147);

    for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
    {
        const u32 luMask = 1u << (luChild % 32u);
        if (mpMovieClip->mpaChildNames[luChild].muHash == luNameHash
            && (maxPlacedChildren[luChild / 32u] & luMask) != 0)
        {
            const u32 luTransform = luChild;   // DWARF :1134
            lpOutRef->Construct(&mpaChildInstances[luChild], &mpaTransforms[luTransform]);
            return;
        }
    }

    CGS_FAIL_STREAM_AT("Unable to find child movieclip with hash " << luNameHash << ", name " << lpcName
                       << " in movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1165);
}

void MovieClipInstance::FindChildTextField(u32 luNameHash,
                                           TextFieldRef* lpOutRef,
                                           const char* lpcName)
{
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutTextFieldRef", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1107);
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1108);
    CGS_ASSERT_AT(mpMovieClip->mpaTextFieldNames != 0,
               "mpMovieClip->mpaTextFieldNames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1109);
    CGS_ASSERT_AT(mpaTextFieldInstances != 0, "mpaTextFieldInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1110);
    CGS_ASSERT_AT(mpaTransforms != 0, "mpaTransforms", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1111);

    for (u32 luTextField = 0;
         luTextField < mpMovieClip->muNumTextFields;
         ++luTextField)
    {
        if (mpMovieClip->mpaTextFieldNames[luTextField].muHash == luNameHash)
        {
            const u32 luTransform = static_cast<u32>(mpMovieClip->muNumChildren)
                                  + static_cast<u32>(mpMovieClip->muNumMeshes)
                                  + luTextField;
            lpOutRef->Construct(&mpaTextFieldInstances[luTextField], this,
                                &mpaTransforms[luTransform]);
            return;
        }
    }

    CGS_FAIL_STREAM_AT("Unable to find child textfield with hash " << luNameHash << ", name " << lpcName
                       << " in movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1126);
}

bool MovieClipInstance::TryFindChildComponentRecursively(
    u32 luNameHash, MovieClipRef* lpOutRef, const char* lpcName)
{
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutMovieClipRef", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1181);
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1182);

    for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
    {
        if (mpMovieClip->mpaChildNames[luChild].muHash == luNameHash)
        {
            CGS_ASSERT_STREAM_AT((mpaChildInstances[luChild].mpMovieClip->mxFlags & 1u) != 0,
                "Found a child movieclip with the right component name '" << lpcName
                    << "', but it isn't a component.", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1203);
            const u32 luTransform = luChild;   // DWARF :1180
            lpOutRef->Construct(&mpaChildInstances[luChild], &mpaTransforms[luTransform]);
            return true;
        }

        if ((mpaChildInstances[luChild].mpMovieClip->mxFlags & 1u) == 0
            && mpaChildInstances[luChild].TryFindChildComponentRecursively(luNameHash,
                                                                           lpOutRef, lpcName))
        {
            return true;
        }
    }

    return false;
}

void MovieClipInstance::GetParent(MovieClipRef* lpOutRef)
{
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutMovieClipRef", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1225);
    CGS_ASSERT_STREAM_AT(mpParentInstance != 0,
    "Tried to get the parent movieclip for a top-level movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1226);
    CGS_ASSERT_STREAM_AT(mpParentInstance->mpParentInstance != 0,
    "Tried to get the grandparent movieclip for a top-level movieclip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1228);

    CGS_ASSERT_AT(mpParentInstance->mpParentInstance->mpMovieClip != 0,
               "mpParentInstance->mpParentInstance->mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1229);

    // DWARF :1206 luParentIndex, :1207 lpGrandParent, :1208 lpGrandParentClip.
    MovieClipInstance* lpGrandParent = mpParentInstance->mpParentInstance;
    const MovieClip* lpGrandParentClip = lpGrandParent->mpMovieClip;
    u32 luParentIndex;
    for (luParentIndex = 0; luParentIndex < lpGrandParentClip->muNumChildren; ++luParentIndex)
    {
        if (&lpGrandParent->mpaChildInstances[luParentIndex] == mpParentInstance)
            break;
    }
    CGS_ASSERT_AT(luParentIndex != lpGrandParentClip->muNumChildren,
               "luParentIndex != lpGrandParentClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1244);

    lpOutRef->Construct(mpParentInstance, &lpGrandParent->mpaTransforms[luParentIndex]);
}

MovieClipInstance* MovieClipInstance::GetNthChild(u32 luChild) const
{
    CGS_ASSERT(mpMovieClip != 0, "mpMovieClip");
    CGS_ASSERT(mpaChildInstances != 0, "mpaChildInstances");
    CGS_ASSERT(luChild < mpMovieClip->muNumChildren,
               "luChild < mpMovieClip->muNumChildren");
    return &mpaChildInstances[luChild];
}

void MovieClipInstance::GotoFrame(u32 luFrame)
{
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 592);
    CGS_ASSERT_AT(luFrame < mpMovieClip->muNumFramesInTimeline,
               "luFrame < mpMovieClip->muNumFramesInTimeline", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 593);

    muCurrentFrame = static_cast<u16>(luFrame);
    const u32 luNumObjects = static_cast<u32>(mpMovieClip->muNumChildren)
                           + static_cast<u32>(mpMovieClip->muNumMeshes)
                           + static_cast<u32>(mpMovieClip->muNumTextFields);
    for (u32 luObject = 0; luObject < luNumObjects; ++luObject)
    {
        CgsGraphics::Im2dTransform& lrTransform = mpaTransforms[luObject];
        lrTransform.mColourShift.Set(0.0f, 0.0f, 0.0f, 0.0f);
        lrTransform.mColourScale.Set(1.0f, 1.0f, 1.0f, 1.0f);
    }

    ApplyKeyFrame(mpMovieClip->GetKeyframeForFrame(luFrame));
    mxFlags = static_cast<u8>(mxFlags | 0x10u);
}

void MovieClipInstance::ResetTimeline()
{
    muLastKeyFrameApplied = static_cast<u16>(-1);
    mxFlags = static_cast<u8>(mxFlags & 0xFEu);
    for (u32 luWord = 0; luWord < 3; ++luWord)
        maxPlacedChildren[luWord] = 0;
    GotoFrame(0);
}

void MovieClipInstance::GotoAndPlayLabel(u32 luLabelHash,
                                         const char* lpcDEBUGName)
{
    CGS_ASSERT_AT(mpMovieClip != 0,
        "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1299 /* ARTIST 0x8246F25C */);
    const u32 luFrame = static_cast<u32>(
        mpMovieClip->FindLabelledFrameIndex(luLabelHash, lpcDEBUGName));
    CGS_ASSERT_AT(luFrame < mpMovieClip->muNumFramesInTimeline,
        "luFrame < mpMovieClip->muNumFramesInTimeline",
            CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1303 /* ARTIST 0x8246F29C */);

    muLastKeyFrameApplied = static_cast<u16>(-1);
    mxFlags = static_cast<u8>(mxFlags & 0xFEu);
    GotoFrame(luFrame);
}

void MovieClipInstance::GotoAndStopLabel(u32 luLabelHash,
                                         const char* lpcLabel)
{
    CGS_ASSERT_AT(mpMovieClip != 0,
        "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1330 /* ARTIST 0x8246F30C */);
    const u32 luFrame = static_cast<u32>(
        mpMovieClip->FindLabelledFrameIndex(luLabelHash, lpcLabel));
    CGS_ASSERT_AT(luFrame < mpMovieClip->muNumFramesInTimeline,
        "luFrame < mpMovieClip->muNumFramesInTimeline",
            CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1334 /* ARTIST 0x8246F34C */);

    muLastKeyFrameApplied = static_cast<u16>(-1);
    mxFlags = static_cast<u8>(mxFlags | 1u);
    GotoFrame(luFrame);
}

void MovieClipInstance::SetFrameTriggerCallback(FrameTriggerCallback lpCallback,
                                                void* lpUserData)
{
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 667);
    CGS_ASSERT_STREAM_AT((mpMovieClip->mxFlags & 1u) != 0,
    "Frame trigger callbacks can only be set for components", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 668);
    CGS_ASSERT_AT(lpCallback != 0, "lpCallback", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 669);
    mpFrameTriggerCallback = lpCallback;
    mpFrameTriggerUserData = lpUserData;
}

void MovieClipInstance::SetSoundTriggerHandler(SoundTriggerCallback lpCallback,
                                               void* lpUserData)
{
    // ARTIST inlines this into FlaptManager::SetSoundTriggerHandler 0x8246D6D0: the second assert there
    // (0x8246D718, li r5,0x2B0) bakes this file's path and line 688.
    CGS_ASSERT_AT(lpCallback != 0, "lpCallback", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 688);
    gpSoundTriggerCallback = lpCallback;
    gpSoundTriggerUserData = lpUserData;
}

const TriggerParameters* MovieClipInstance::GetTriggerParameters() const
{
    CGS_ASSERT_AT(mpMovieClip != 0,
        "NULL != mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1358 /* ARTIST 0x8246C644 */);
    CGS_ASSERT_AT(mpMovieClip->mpFile != 0,
        "NULL != mpMovieClip->mpFile",
            CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1359 /* ARTIST 0x8246C670 */);

    CGS_ASSERT_AT(muParameterIndex != 0xFFFFu,
        "0xFFFF != muParameterIndex",
            CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1360 /* ARTIST 0x8246C698 */);

    CGS_ASSERT_AT(muParameterIndex < mpMovieClip->mpFile->muNumTriggerParameters,
        "muParameterIndex < mpMovieClip->mpFile->muNumTriggerParameters",
            CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1361 /* ARTIST 0x8246C6CC */);

    CGS_ASSERT_AT(mpMovieClip->mpFile->mpaTriggerParameters != 0,
        "NULL != mpMovieClip->mpFile->mpaTriggerParameters",
            CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1362 /* ARTIST 0x8246C6FC */);

    return &mpMovieClip->mpFile->mpaTriggerParameters[muParameterIndex];
}

void MovieClipInstance::ProcessFScript(const FScriptCommand* lpStream,
                                       u32 luCommandCount,
                                       u32 luCurrentKeyFrame)
{
    CGS_ASSERT_AT(lpStream != 0, "lpStream", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 414);

    for (u32 luCommand = 0; luCommand < luCommandCount; ++luCommand)
    {
        const FScriptCommand& lrCommand = lpStream[luCommand];
        ProcessFScriptCommand(lrCommand, luCurrentKeyFrame);
    }
}

void MovieClipInstance::ProcessFScriptCommand(
    const FScriptCommand& lrCommand, u32 luCurrentKeyFrame)
{
    switch (lrCommand.muCommand)
    {
    case 0:
        mxFlags = static_cast<u8>(mxFlags | 1u);
        break;

    case 1:
    case 2:
    {
        MovieClipInstance* lpTarget = this;
        if (lrCommand.muParam8 != 0xFFu)
        {
            CGS_ASSERT(lrCommand.muParam8 < mpMovieClip->muNumChildren,
                       "lpCommand->muParam8 < mpMovieClip->muNumChildren");
            lpTarget = &mpaChildInstances[lrCommand.muParam8];
        }

        if (lrCommand.muCommand == 1)
            lpTarget->mxFlags = static_cast<u8>(lpTarget->mxFlags & 0xFEu);
        else
            lpTarget->mxFlags = static_cast<u8>(lpTarget->mxFlags | 1u);

        CGS_ASSERT(lpTarget->mpMovieClip->GetKeyframeForFrame(
                       lrCommand.muParam16) != luCurrentKeyFrame,
                   "MovieClip tried to jump to the frame it's already on");
        lpTarget->GotoFrame(lrCommand.muParam16);
        break;
    }

    case 3:
    {
        CGS_ASSERT(lrCommand.muParam8 == 0 || lrCommand.muParam8 == 1,
                   "lpCommand->muParam8 == 0 || lpCommand->muParam8 == 1");
        MovieClipInstance* lpTarget = this;
        if (lrCommand.muParam16 != 0xFFFFu)
        {
            CGS_ASSERT(lrCommand.muParam16 < mpMovieClip->muNumChildren,
                       "lpCommand->muParam16 < mpMovieClip->muNumChildren");
            lpTarget = &mpaChildInstances[lrCommand.muParam16];
        }
        lpTarget->mxFlags = lrCommand.muParam8 != 0
            ? static_cast<u8>(lpTarget->mxFlags | 0x02u)
            : static_cast<u8>(lpTarget->mxFlags & 0xFDu);
        break;
    }

    case 4:
        CGS_ASSERT(lrCommand.muParam8 < FScriptCommand::E_TRIGGERTYPE_COUNT,
                   "lpCommand->muParam8 < FScriptCommand::E_TRIGGERTYPE_COUNT");
        FireTrigger(lrCommand.muParam8, lrCommand.muParam16);
        break;

    case 5:
        CGS_ASSERT(mpaChildInstances != 0, "Child movie clip pointer is NULL");
        CGS_ASSERT(lrCommand.muParam8 < mpMovieClip->muNumChildren,
                   "Trying to set animation parameters on a missing child movie clip");
        mpaChildInstances[lrCommand.muParam8].muParameterIndex =
            lrCommand.muParam16;
        break;

    default:
        CGS_FAIL("Got invalid keyframe command");
        break;
    }
}

void MovieClipInstance::FireTrigger(s32 leTriggerType, u16 luArg) const
{
    const MovieClipInstance* lpComponent = this;
    while (lpComponent != 0
           && (lpComponent->mpMovieClip->mxFlags & 1u) == 0)
    {
        lpComponent = lpComponent->mpParentInstance;
    }

    if (lpComponent == 0)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "FLApt WARNING: Couldn't find a component to send a frame trigger to, from movie clip "
                << mpcDEBUGName << "\n";
        }
        return;
    }

    switch (leTriggerType)
    {
    case FScriptCommand::E_TRIGGER_SOUND:
    {
        CGS_ASSERT_AT(gpSoundTriggerCallback != 0, "gpSoundTriggerCallback", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 548);
        CGS_ASSERT_AT(gpSoundTriggerUserData != 0, "gpSoundTriggerUserData", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 549);
        CGS_ASSERT_AT(luArg < mpMovieClip->mpFile->muNumTriggerParameters,
                   "luArg < mpMovieClip->mpFile->muNumTriggerParameters", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 550);
        CGS_ASSERT_AT(mpMovieClip->mpFile->mpaTriggerParameters != 0,
                   "mpMovieClip->mpFile->mpaTriggerParameters", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 551);
        CGS_ASSERT_AT(lpComponent->mpMovieClip->mpcComponentName != 0,
                   "lpComponent->mpMovieClip->mpcComponentName", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 552);
        const TriggerParameters& lrParameters =
            mpMovieClip->mpFile->mpaTriggerParameters[luArg];
        gpSoundTriggerCallback(gpSoundTriggerUserData,
                               lpComponent->mpMovieClip->mpcComponentName,
                               lrParameters.mapcParameters[0],
                               lrParameters.mapcParameters[1],
                               lrParameters.mapcParameters[2]);
        break;
    }

    case FScriptCommand::E_TRIGGER_TRANSITIONCOMPLETE:
        if (lpComponent->mpFrameTriggerCallback != 0)
        {
            lpComponent->mpFrameTriggerCallback(
                lpComponent->mpFrameTriggerUserData, luArg);
        }
        else if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "FLApt WARNING: Component "
                << lpComponent->mpcDEBUGName
                << " doesn't have a callback to receive a frame trigger\n";
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Invalid trigger type for FLApt: " << leTriggerType, CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 577);
        break;
    }
}

void MovieClipInstance::ApplyKeyFrame(u32 luKeyFrameIndex)
{
    CGS_ASSERT_AT(luKeyFrameIndex < mpMovieClip->muNumKeyFrames,
               "luKeyFrameIndex < mpMovieClip->muNumKeyFrames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 260);
    CGS_ASSERT_AT(mpMovieClip->mpaKeyFrameAnims != 0,
               "mpMovieClip->mpaKeyFrameAnims", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 261);

    if (muLastKeyFrameApplied == luKeyFrameIndex)
        return;

    mxFlags = static_cast<u8>(mxFlags & 0xEFu);
    const KeyFrameAnims& lrAnims =
        mpMovieClip->mpaKeyFrameAnims[luKeyFrameIndex];
    if (lrAnims.muCommandCount != 0)
    {
        ProcessFScript(&mpMovieClip->mpaFScriptStream[lrAnims.muCommandOffset],
                       lrAnims.muCommandCount, luKeyFrameIndex);
    }

    if ((mxFlags & 0x10u) != 0)
        return;

    CGS_ASSERT_AT(mpMovieClip->muNumChildren < 96,
               "mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 284);
    for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
    {
        const u32 luMask = 1u << (luChild % 32u);
        const u32 luWord = luChild / 32u;
        if ((lrAnims.maxPlacedChildren[luWord] & luMask) != 0
            && (maxPlacedChildren[luWord] & luMask) == 0)
        {
            mpaChildInstances[luChild].ResetTimeline();
        }
    }
    for (u32 luWord = 0; luWord < 3; ++luWord)
        maxPlacedChildren[luWord] = lrAnims.maxPlacedChildren[luWord];

    const u32 luNumObjects = static_cast<u32>(mpMovieClip->muNumChildren)
                           + static_cast<u32>(mpMovieClip->muNumMeshes)
                           + static_cast<u32>(mpMovieClip->muNumTextFields);
    for (u32 luTransform = 0; luTransform < lrAnims.muNumTransforms;
         ++luTransform)
    {
        CGS_ASSERT(lrAnims.mpauTransformObjects != 0,
                   "NULL != lpAnims->mpauTransformObjects");
        const u32 luObject = lrAnims.mpauTransformObjects[luTransform];
        CGS_ASSERT_AT(luObject < luNumObjects,
                   "luObject < mpMovieClip->GetNumObjects()", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 376);
        CopyVector(mpaTransforms[luObject].mOriginXYZ,
                   lrAnims.mpaTransforms[luTransform].mOriginXYZ);
        CopyVector(mpaTransforms[luObject].mRightUp,
                   lrAnims.mpaTransforms[luTransform].mRightUp);
    }

    for (u32 luColour = 0; luColour < lrAnims.muNumColourTransforms;
         ++luColour)
    {
        CGS_ASSERT(lrAnims.mpauColourTransformObjects != 0,
                   "NULL != lpAnims->mpauColourTransformObjects");
        const u32 luObject = lrAnims.mpauColourTransformObjects[luColour];
        CGS_ASSERT_AT(luObject < luNumObjects,
                   "luObject < mpMovieClip->GetNumObjects()", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 387);
        CopyVector(mpaTransforms[luObject].mColourScale,
                   lrAnims.mpaColourTransforms[luColour].mScale);
        CopyVector(mpaTransforms[luObject].mColourShift,
                   lrAnims.mpaColourTransforms[luColour].mTranslate);
    }

    muLastKeyFrameApplied = static_cast<u16>(luKeyFrameIndex);
}

void MovieClipInstance::Update(f32 lfTimeStep)
{
    if ((mxFlags & 1u) == 0)
    {
        CGS_ASSERT_AT(muCurrentFrame < mpMovieClip->muNumFramesInTimeline,
                   "muCurrentFrame < mpMovieClip->muNumFramesInTimeline", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 187);
        mfTimeTillNextFrame -= lfTimeStep;
        if (mfTimeTillNextFrame <= 0.0f)
        {
            ++muCurrentFrame;
            mfTimeTillNextFrame += mpMovieClip->mpFile->mfTimePerFrame;
            CGS_ASSERT(mfTimeTillNextFrame > 0.0f,
                       "Skipped a frame in FLApt anim");
            if (muCurrentFrame >= mpMovieClip->muNumFramesInTimeline)
            {
                mxFlags = static_cast<u8>(mxFlags | 1u);
                return;
            }
            ApplyKeyFrame(mpMovieClip->GetKeyframeForFrame(muCurrentFrame));
        }
    }

    CGS_ASSERT_AT(mpMovieClip->muNumChildren < 96,
               "mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 212);
    for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
    {
        const u32 luMask = 1u << (luChild % 32u);
        MovieClipInstance& lrChild = mpaChildInstances[luChild];
        if ((maxPlacedChildren[luChild / 32u] & luMask) != 0
            && (lrChild.mxFlags & 0x02u) != 0)
        {
            lrChild.Update(lfTimeStep);
        }
    }
}

s32 MovieClipInstance::GetCurrentFrameOneBased() const
{
    return static_cast<s32>(muCurrentFrame) + 1;
}

MovieClipRef* MovieClipRef::SetVisible(bool lbVisible)
{
    CGS_ASSERT(mpMovieClipInst != 0, "mpMovieClipInst");
    const u8 luFlags = mpMovieClipInst->mxFlags;
    mpMovieClipInst->mxFlags = lbVisible
        ? static_cast<u8>(luFlags | 0x02u)
        : static_cast<u8>(luFlags & 0xFDu);
    return this;
}

// ---- Render @0x824718F0 ---------------------------------------------------
// Draw this clip node and (recursively) its children into the Flapt render buffer. Walk
// the clip's render layers in order; within each layer, for the current keyframe's
// per-category enabled bitmask, draw the layer's child clips, meshes, and text fields --
// each through its own local Im2dTransform composed onto the renderer's transform stack
// (peek parent, grow a slot for the world transform, render, pop). A layer may bracket
// its contents in a stencil mask: StartDrawingMask flags the renderer so RenderMesh
// routes the mask-shape meshes to RenderMask; the walk clears the mask bit once the shape
// is drawn (so the layer's content draws clipped), then PopMask closes it.
//
// mpaTransforms is the flat [children | meshes | text fields] slot array Construct builds
// (numChildren + numMeshes + numTextFields entries), so a mesh's local transform lives at
// numChildren + meshIndex and a text field's at numChildren + numMeshes + fieldIndex.
// Children are additionally culled when their local transform is fully transparent
// (colour alpha scale+shift <= 0) or their instance visible-flag (mxFlags bit1, set by
// MovieClipRef::SetVisible) is clear -- both tests the X360 makes before recursing.
void MovieClipInstance::Render(FlaptRenderer* lpRenderer)
{
    CGS_ASSERT_AT(lpRenderer != 0, "lpRenderer", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 895);
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 896);
    CGS_ASSERT_AT(mpMovieClip->mpaRenderLayers != 0, "mpMovieClip->mpaRenderLayers", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 897);
    CGS_ASSERT_AT(mpMovieClip->mpaKeyFrames != 0, "mpMovieClip->mpaKeyFrames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 898);
    CGS_ASSERT_AT(mpMovieClip->mpaMeshes != 0, "mpMovieClip->mpaMeshes", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 899);
    CGS_ASSERT_AT(muLastKeyFrameApplied < mpMovieClip->muNumKeyFrames,
               "muLastKeyFrameApplied < mpMovieClip->muNumKeyFrames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 902);

    const MovieClip* const lpClip = mpMovieClip;
    const u32 luNumLayers = lpClip->muNumRenderLayers;

    for (u32 luLayer = 0; luLayer < luNumLayers; ++luLayer)
    {
        const RenderLayer* const lpLayer = &lpClip->mpaRenderLayers[luLayer];
        const RenderLayerKeyFrame* const lpKeyFrame =
            &lpClip->mpaKeyFrames[muLastKeyFrameApplied * luNumLayers + luLayer];

        const bool lbLayerOpensMask = (lpLayer->mxFlags & 1u) != 0;
        if (lbLayerOpensMask)
        {
            lpRenderer->StartDrawingMask();
        }

        // --- child movie clips ---
        {
            const u32 luFirst = lpLayer->muMovieClipOffset;
            const u32 luEnd   = luFirst + lpLayer->muMovieClipCount;
            u32 luBit = 1u;
            for (u32 luChild = luFirst; luChild < luEnd; ++luChild, luBit <<= 1)
            {
                CGS_ASSERT_AT(luChild < lpClip->muNumChildren,
                           "luMovieClip < lpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 939);
                if ((lpKeyFrame->mxEnabledMovieClips & luBit) == 0)
                {
                    continue;
                }

                MovieClipInstance* const lpChild = &mpaChildInstances[luChild];
                const CgsGraphics::Im2dTransform& lrLocal = mpaTransforms[luChild];

                // Cull fully-transparent (colour alpha scale+shift <= 0) or hidden children.
                const f32 lfAlpha = lrLocal.mColourScale.GetW().GetFloat() + lrLocal.mColourShift.GetW().GetFloat();
                if (lfAlpha > 0.0f && (lpChild->mxFlags & 2u) != 0)
                {
                    ComposeDrawTransform(lpRenderer, lrLocal);
                    lpChild->Render(lpRenderer);
                    CGS_ASSERT(lpRenderer->maTransformStack.GetLength() > 1,
                               "mTransformStack.GetLength() > 1");
                    lpRenderer->maTransformStack.Pop();
                }
            }
        }

        // --- meshes ---
        {
            const u32 luFirst = lpLayer->muMeshOffset;
            const u32 luEnd   = luFirst + lpLayer->muMeshCount;
            u32 luBit = 1u;
            for (u32 luMesh = luFirst; luMesh < luEnd; ++luMesh, luBit <<= 1)
            {
                CGS_ASSERT_AT(luMesh < lpClip->muNumMeshes,
                           "luMesh < lpMovieClip->muNumMeshes", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 978);
                if ((lpKeyFrame->mxEnabledMeshes & luBit) == 0)
                {
                    continue;
                }

                const Mesh* const lpMesh = &lpClip->mpaMeshes[luMesh];
                const CgsGraphics::Im2dTransform& lrLocal =
                    mpaTransforms[lpClip->muNumChildren + luMesh];

                ComposeDrawTransform(lpRenderer, lrLocal);
                lpRenderer->RenderMesh(lpMesh, lpClip->mpFile);
                CGS_ASSERT(lpRenderer->maTransformStack.GetLength() > 1,
                           "mTransformStack.GetLength() > 1");
                lpRenderer->maTransformStack.Pop();
            }
        }

        // --- text fields ---
        {
            const u32 luFirst = lpLayer->muTextFieldOffset;
            const u32 luEnd   = luFirst + lpLayer->muTextFieldCount;
            u32 luBit = 1u;
            for (u32 luText = luFirst; luText < luEnd; ++luText, luBit <<= 1)
            {
                CGS_ASSERT_AT(luText < lpClip->muNumTextFields,
                           "luTextField < lpMovieClip->muNumTextFields", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1004);
                if ((lpKeyFrame->mxEnabledTextFields & luBit) == 0)
                {
                    continue;
                }

                TextFieldInstance* const lpText = &mpaTextFieldInstances[luText];
                const CgsGraphics::Im2dTransform& lrLocal =
                    mpaTransforms[lpClip->muNumChildren + lpClip->muNumMeshes + luText];

                ComposeDrawTransform(lpRenderer, lrLocal);
                lpRenderer->RenderTextField(&lpText->GetTextObject());
                CGS_ASSERT(lpRenderer->maTransformStack.GetLength() > 1,
                           "mTransformStack.GetLength() > 1");
                lpRenderer->maTransformStack.Pop();
            }
        }

        // --- close the layer's mask, if it opened one ---
        if (lbLayerOpensMask)
        {
            CGS_ASSERT_AT((lpRenderer->mxFlags & 1u) != 0, "IsRenderingMask()", CGS_ARTIST_FILE_BRNFLAPTRENDERER_CPP, 409);
            lpRenderer->mxFlags &= ~1u;
        }
        if ((lpLayer->mxFlags & 2u) != 0)
        {
            lpRenderer->PopMask();
        }
    }
}

}

#undef CGS_ARTIST_FILE_BRNFLAPTRENDERER_CPP
