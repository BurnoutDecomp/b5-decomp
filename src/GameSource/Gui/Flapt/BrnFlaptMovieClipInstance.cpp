#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"

#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldInstance.h"
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"
#define CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipInstance.cpp"
// The live FLApt clip node. Construct and GetNthChild are reconstructed from
// ARTIST @0x82470040 / @0x8246C450; declaration names come from DecFIGS.
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipInstance.cpp".

namespace BrnFlapt
{

MovieClipInstance::SoundTriggerCallback MovieClipInstance::gpSoundTriggerCallback = 0;
void* MovieClipInstance::gpSoundTriggerUserData = 0;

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
        mpaChildInstances = lpAlloc->MallocArray<MovieClipInstance>(mpMovieClip->muNumChildren);
        CGS_ASSERT_AT(mpaChildInstances != 0, "mpaChildInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 88);
    }
    else
    {
        mpaChildInstances = 0;
    }

    if (mpMovieClip->GetNumObjects() != 0)
    {
        mpaTransforms = lpAlloc->MallocArray<CgsGraphics::Im2dTransform>(mpMovieClip->GetNumObjects());
        CGS_ASSERT_AT(mpaTransforms != 0, "mpaTransforms", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 99);
    }
    else
    {
        mpaTransforms = 0;
    }

    if (mpMovieClip->muNumTextFields != 0)
    {
        mpaTextFieldInstances = lpAlloc->MallocArray<TextFieldInstance>(mpMovieClip->muNumTextFields);
        CGS_ASSERT_AT(mpaTextFieldInstances != 0, "mpaTextFieldInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 110);
    }
    else
    {
        mpaTextFieldInstances = 0;
    }

    if (mpMovieClip->muNumChildren != 0)
    {
        CGS_ASSERT_AT(mpMovieClip->mpauChildMovieClips != 0, "mpMovieClip->mpauChildMovieClips", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 120);
        for (u32 luChild = 0; luChild < mpMovieClip->muNumChildren; ++luChild)
        {
            u32 luChildMovieClip = mpMovieClip->mpauChildMovieClips[luChild];
            CGS_ASSERT_AT(luChildMovieClip < mpMovieClip->mpFile->muNumMovieClips,
                          "luChildMovieClip < mpMovieClip->mpFile->muNumMovieClips", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 125);
            mpaChildInstances[luChild].Construct(&mpMovieClip->mpFile->mpaMovieClips[luChildMovieClip],
                                                 mpMovieClip->mpaChildNames[luChild].mpacDEBUGString,
                                                 this,
                                                 lpAlloc,
                                                 lpRenderer,
                                                 lpAlternateTextColours,
                                                 liNumAlternateColours);
        }
    }

    for (u32 luTextField = 0; luTextField < mpMovieClip->muNumTextFields; ++luTextField)
    {
        mpaTextFieldInstances[luTextField].Construct(mpMovieClip, luTextField, lpRenderer, lpAlternateTextColours,
                                                     liNumAlternateColours);
    }

    for (u32 luObject = 0; luObject < mpMovieClip->GetNumObjects(); ++luObject)
    {
        mpaTransforms[luObject] = CgsGraphics::Im2dTransform::GetIdentity();
    }

    mfTimeTillNextFrame = mpMovieClip->mpFile->mfTimePerFrame;
    muCurrentFrame = 0xFFFF;
    muLastKeyFrameApplied = 0xFFFF;
    mpFrameTriggerCallback = 0;
    mpFrameTriggerUserData = 0;
    for (u32 luPlacedChildren = 0; luPlacedChildren < KU_SIZE_PLACED_CHILDREN_BITFIELD; ++luPlacedChildren)
    {
        maxPlacedChildren[luPlacedChildren] = 0;
    }
    mxFlags = 2;
    muParameterIndex = 0xFFFF;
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
        if (mpMovieClip->mpaChildNames[luChild].muHash != luNameHash)
        {
            if (!mpaChildInstances[luChild].mpMovieClip->IsComponent())
            {
                if (mpaChildInstances[luChild].TryFindChildComponentRecursively(luNameHash, lpOutRef, lpcName))
                {
                    return true;
                }
            }
        }
        else
        {
            CGS_ASSERT_STREAM_AT(mpaChildInstances[luChild].mpMovieClip->IsComponent(),
                "Found a child movieclip with the right component name '" << lpcName
                    << "', but it isn't a component.", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1203);
            u32 luTransform = luChild;   // DWARF :1180
            lpOutRef->Construct(&mpaChildInstances[luChild], &mpaTransforms[luTransform]);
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
    u32 luParentIndex;
    MovieClipInstance* lpGrandParent = mpParentInstance->mpParentInstance;
    // Through the parent again, as the assert above spells it: ARTIST then reads mpParentInstance anew for the loop (0x8246C3C4).
    const MovieClip* lpGrandParentClip = mpParentInstance->mpParentInstance->mpMovieClip;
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
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1280);
    CGS_ASSERT_AT(mpaChildInstances != 0, "mpaChildInstances", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1281);
    CGS_ASSERT_AT(luChild < mpMovieClip->muNumChildren,
               "luChild < mpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1282);
    return &mpaChildInstances[luChild];
}

void MovieClipInstance::GotoFrame(u32 luFrame)
{
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 592);
    CGS_ASSERT_AT(luFrame < mpMovieClip->muNumFramesInTimeline, "luFrame < mpMovieClip->muNumFramesInTimeline", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 593);

    DEBUGSetTransformsInvalid(mpMovieClip->GetKeyframeForFrame(luFrame));

    muCurrentFrame = static_cast<u16>(luFrame);

    const rw::math::vpu::Vector4 K_IDENT_COLOUR_SCALE = CgsGraphics::Im2dTransform::GetIdentity().mColourScale;
    const rw::math::vpu::Vector4 K_IDENT_COLOUR_SHIFT = CgsGraphics::Im2dTransform::GetIdentity().mColourShift;
    for (u32 luObject = 0; luObject < mpMovieClip->GetNumObjects(); ++luObject)
    {
        mpaTransforms[luObject].mColourScale = K_IDENT_COLOUR_SCALE;
        mpaTransforms[luObject].mColourShift = K_IDENT_COLOUR_SHIFT;
    }

    u32 luKeyFrame = mpMovieClip->GetKeyframeForFrame(luFrame);
    ApplyKeyFrame(luKeyFrame);
    SetChangedFrame();
}

void MovieClipInstance::ResetTimeline()
{
    muLastKeyFrameApplied = 0xFFFF;
    ClearStopped();
    for (u32 luPlacedChildren = 0; luPlacedChildren < KU_SIZE_PLACED_CHILDREN_BITFIELD; ++luPlacedChildren)
    {
        maxPlacedChildren[luPlacedChildren] = 0;
    }
    GotoFrame(0);
}

// DWARF :703 and :799. The PS3 build holds both with empty bodies.
void MovieClipInstance::DEBUGSetTransformsInvalid(u32 luKeyFrame)
{
}

void MovieClipInstance::DEBUGCheckTransformsValid(u32 luKeyFrame)
{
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
    ClearStopped();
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
    SetStopped();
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

void MovieClipInstance::ProcessFScript(const FScriptCommand* lpStream, u32 luStreamLength, u32 luKeyFrameIndex)
{
    CGS_ASSERT_AT(lpStream != 0, "lpStream", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 414);

    const FScriptCommand* lpCommand;
    const FScriptCommand* lpStreamEnd = lpStream + luStreamLength;
    for (lpCommand = lpStream; lpCommand != lpStreamEnd; ++lpCommand)
    {
        switch (lpCommand->muCommand)
        {
        case 0:
            SetStopped();
            break;

        case 1:
            {
                MovieClipInstance* lpMovie;
                if (lpCommand->muParam8 == 0xFF)
                {
                    lpMovie = this;
                }
                else
                {
                    CGS_ASSERT_AT(lpCommand->muParam8 < mpMovieClip->muNumChildren,
                                  "lpCommand->muParam8 < mpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 438);
                    lpMovie = &mpaChildInstances[lpCommand->muParam8];
                }
                lpMovie->ClearStopped();
                CGS_ASSERT_STREAM_AT(lpMovie->mpMovieClip->GetKeyframeForFrame(lpCommand->muParam16) != luKeyFrameIndex,
                                     "MovieClip tried to jump to the frame it's already on", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 447);
                lpMovie->GotoFrame(lpCommand->muParam16);
            }
            break;

        case 2:
            {
                MovieClipInstance* lpMovie;
                if (lpCommand->muParam8 == 0xFF)
                {
                    lpMovie = this;
                }
                else
                {
                    CGS_ASSERT_AT(lpCommand->muParam8 < mpMovieClip->muNumChildren,
                                  "lpCommand->muParam8 < mpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 461);
                    lpMovie = &mpaChildInstances[lpCommand->muParam8];
                }
                lpMovie->SetStopped();
                CGS_ASSERT_STREAM_AT(lpMovie->mpMovieClip->GetKeyframeForFrame(lpCommand->muParam16) != luKeyFrameIndex,
                                     "MovieClip tried to jump to the frame it's already on", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 470);
                lpMovie->GotoFrame(lpCommand->muParam16);
            }
            break;

        case 3:
            {
                CGS_ASSERT_AT(lpCommand->muParam8 == 0 || lpCommand->muParam8 == 1,
                              "lpCommand->muParam8 == 0 || lpCommand->muParam8 == 1", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 477);
                bool lbVisible = (lpCommand->muParam8 != 0);
                if (lpCommand->muParam16 != 0xFFFF)
                {
                    CGS_ASSERT_AT(lpCommand->muParam16 < mpMovieClip->muNumChildren,
                                  "lpCommand->muParam16 < mpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 484);
                    mpaChildInstances[lpCommand->muParam16].SetVisible(lbVisible);
                }
                else
                {
                    SetVisible(lbVisible);
                }
            }
            break;

        case 4:
            CGS_ASSERT_AT(lpCommand->muParam8 < FScriptCommand::E_TRIGGERTYPE_COUNT,
                          "lpCommand->muParam8 < FScriptCommand::E_TRIGGERTYPE_COUNT", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 497);
            FireTrigger(static_cast<FScriptCommand::TriggerTypes>(lpCommand->muParam8), lpCommand->muParam16);
            break;

        case 5:
            CGS_ASSERT_STREAM_AT(mpaChildInstances != 0, "Child movie clip pointer is NULL", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 504);
            CGS_ASSERT_STREAM_AT(lpCommand->muParam8 < mpMovieClip->muNumChildren,
                                 "Trying to set animation parameters on a child movie clip that does NOT exist", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 505);
            mpaChildInstances[lpCommand->muParam8].SetParameterIndex(lpCommand->muParam16);
            break;

        default:
            CGS_FAIL_STREAM_AT("Got invalid keyframe command: " << lpCommand->muCommand, CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 512);
            break;
        }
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

    if (leTriggerType == FScriptCommand::E_TRIGGER_SOUND)
    {
        CGS_ASSERT_AT(gpSoundTriggerCallback != 0, "gpSoundTriggerCallback", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 548);
        CGS_ASSERT_AT(gpSoundTriggerUserData != 0, "gpSoundTriggerUserData", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 549);
        CGS_ASSERT_AT(luArg < mpMovieClip->mpFile->muNumTriggerParameters,
                      "luArg < mpMovieClip->mpFile->muNumTriggerParameters", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 550);
        CGS_ASSERT_AT(mpMovieClip->mpFile->mpaTriggerParameters != 0,
                      "mpMovieClip->mpFile->mpaTriggerParameters", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 551);
        CGS_ASSERT_AT(lpComponent->mpMovieClip->mpcComponentName != 0,
                      "lpComponent->mpMovieClip->mpcComponentName", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 552);

        // The parameters come from the component's own file (0x8246B608).
        const TriggerParameters* lpParams = &lpComponent->mpMovieClip->mpFile->mpaTriggerParameters[luArg];
        const char* lpcComponentName = lpComponent->mpMovieClip->mpcComponentName;
        gpSoundTriggerCallback(gpSoundTriggerUserData,
                               lpcComponentName,
                               lpParams->mapcParameters[0],
                               lpParams->mapcParameters[1],
                               lpParams->mapcParameters[2]);
    }
    else if (leTriggerType == FScriptCommand::E_TRIGGER_TRANSITIONCOMPLETE)
    {
        if (lpComponent->mpFrameTriggerCallback != 0)
        {
            lpComponent->mpFrameTriggerCallback(lpComponent->mpFrameTriggerUserData, luArg);
        }
        else if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "FLApt WARNING: Component "
                << lpComponent->mpcDEBUGName
                << " doesn't have a callback to receive a frame trigger\n";
        }
    }
    else
    {
        CGS_FAIL_STREAM_AT("Invalid trigger type for FLApt: " << leTriggerType, CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 577);
    }
}

void MovieClipInstance::ApplyKeyFrame(u32 luKeyFrameIndex)
{
    CGS_ASSERT_AT(luKeyFrameIndex < mpMovieClip->muNumKeyFrames, "luKeyFrameIndex < mpMovieClip->muNumKeyFrames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 260);
    CGS_ASSERT_AT(mpMovieClip->mpaKeyFrameAnims != 0, "mpMovieClip->mpaKeyFrameAnims", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 261);

    if (muLastKeyFrameApplied != luKeyFrameIndex)
    {
        const KeyFrameAnims* lpAnims = &mpMovieClip->mpaKeyFrameAnims[luKeyFrameIndex];
        ClearChangedFrame();
        if (lpAnims->muCommandCount != 0)
        {
            ProcessFScript(&mpMovieClip->mpaFScriptStream[lpAnims->muCommandOffset], lpAnims->muCommandCount, luKeyFrameIndex);
        }

        // A command may have moved this clip to another frame, which has then applied its own key frame.
        if (!DidFrameChange())
        {
            const u32* lpaxCurrentPlacedChildren = lpAnims->maxPlacedChildren;
            CGS_ASSERT_AT(mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP,
                          "mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 284);

            u32 luPlacedChildren32;
            u32 luChild = 0;
            for (luPlacedChildren32 = 0; luPlacedChildren32 < KU_SIZE_PLACED_CHILDREN_BITFIELD; ++luPlacedChildren32)
            {
                u32 lxNewlyPlacedChildren = lpaxCurrentPlacedChildren[luPlacedChildren32] & ~maxPlacedChildren[luPlacedChildren32];
                u32 luMaxChildThisLoop = (luPlacedChildren32 + 1) * 32;
                if (lxNewlyPlacedChildren != 0)
                {
                    u32 lxMask = 1;
                    u32 luNumChildrenThisLoop = CgsNumeric::Min(static_cast<u32>(mpMovieClip->muNumChildren), luMaxChildThisLoop);
                    for (; luChild < luNumChildrenThisLoop; ++luChild, lxMask <<= 1)
                    {
                        if ((lxMask & lxNewlyPlacedChildren) != 0)
                        {
                            MovieClipInstance* lpChild = &mpaChildInstances[luChild];
                            lpChild->ResetTimeline();
                        }
                    }
                }
                else
                {
                    luChild += 32;
                }
                maxPlacedChildren[luPlacedChildren32] = lpaxCurrentPlacedChildren[luPlacedChildren32];
            }

            for (u32 luTransform = 0; luTransform < lpAnims->muNumTransforms; ++luTransform)
            {
                u32 luObject = lpAnims->mpauTransformObjects[luTransform];
                CGS_ASSERT_AT(NULL != lpAnims->mpauTransformObjects, "NULL != lpAnims->mpauTransformObjects", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 375);
                CGS_ASSERT_AT(luObject < mpMovieClip->GetNumObjects(), "luObject < mpMovieClip->GetNumObjects()", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 376);
                mpaTransforms[luObject].mOriginXYZ = lpAnims->mpaTransforms[luTransform].mOriginXYZ;
                mpaTransforms[luObject].mRightUp = lpAnims->mpaTransforms[luTransform].mRightUp;
            }

            for (u32 luColourTransform = 0; luColourTransform < lpAnims->muNumColourTransforms; ++luColourTransform)
            {
                u32 luObject = lpAnims->mpauColourTransformObjects[luColourTransform];
                // The console tests the transform list here too (0x8246F048 reads +0x10).
                CGS_ASSERT_AT(NULL != lpAnims->mpauTransformObjects, "NULL != lpAnims->mpauTransformObjects", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 386);
                CGS_ASSERT_AT(luObject < mpMovieClip->GetNumObjects(), "luObject < mpMovieClip->GetNumObjects()", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 387);
                mpaTransforms[luObject].mColourScale = lpAnims->mpaColourTransforms[luColourTransform].mScale;
                mpaTransforms[luObject].mColourShift = lpAnims->mpaColourTransforms[luColourTransform].mTranslate;
            }

            muLastKeyFrameApplied = static_cast<u16>(luKeyFrameIndex);
        }
    }
}

void MovieClipInstance::Update(f32 lfTimeStep)
{
    if (!IsStopped())
    {
        CGS_ASSERT_AT(muCurrentFrame < mpMovieClip->muNumFramesInTimeline,
                      "muCurrentFrame < mpMovieClip->muNumFramesInTimeline", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 187);
        mfTimeTillNextFrame -= lfTimeStep;
        if (mfTimeTillNextFrame <= 0.0f)
        {
            mfTimeTillNextFrame += mpMovieClip->mpFile->mfTimePerFrame;
            ++muCurrentFrame;
            CGS_ASSERT_STREAM_AT(mfTimeTillNextFrame > 0.0f,
                                 "Skipped a frame in FLApt anim, time is " << mfTimeTillNextFrame
                                     << ", tpf=" << mpMovieClip->mpFile->mfTimePerFrame << ", timestep=" << lfTimeStep, CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 197);
            if (muCurrentFrame >= mpMovieClip->muNumFramesInTimeline)
            {
                SetStopped();
                return;
            }
            ApplyKeyFrame(mpMovieClip->GetKeyframeForFrame(muCurrentFrame));
        }
    }

    CGS_ASSERT_AT(mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP,
                  "mpMovieClip->muNumChildren < KU_MAX_CHILDREN_PER_MOVIECLIP", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 212);
    u32 luPlacedChildren32;
    u32 luChild = 0;
    for (luPlacedChildren32 = 0; luPlacedChildren32 < KU_SIZE_PLACED_CHILDREN_BITFIELD; ++luPlacedChildren32)
    {
        u32 luMaxChildThisLoop = (luPlacedChildren32 + 1) * 32;
        u32 lxPlacedChildren32 = maxPlacedChildren[luPlacedChildren32];
        if (lxPlacedChildren32 != 0)
        {
            u32 lxMask = 1;
            u32 luNumChildrenThisLoop = CgsNumeric::Min(static_cast<u32>(mpMovieClip->muNumChildren), luMaxChildThisLoop);
            for (; luChild < luNumChildrenThisLoop; ++luChild, lxMask <<= 1)
            {
                if ((lxMask & lxPlacedChildren32) != 0)
                {
                    MovieClipInstance* lpChild = &mpaChildInstances[luChild];
                    if (lpChild->IsVisible())
                    {
                        lpChild->Update(lfTimeStep);
                    }
                }
            }
        }
        else
        {
            luChild += 32;
        }
    }
}

MovieClipRef* MovieClipRef::SetVisible(bool lbVisible)
{
    // ARTIST 0x8246CA80..0x8246CAAC changes bit 1 directly on the live instance.
    MovieClipInstance* lpMovieClipInst = mpMovieClipInst;
    if (lbVisible)
    {
        lpMovieClipInst->mxFlags |= 0x02u;
        return this;
    }
    lpMovieClipInst->mxFlags &= 0xFDu;
    return this;
}

// ---- Render @0x824718F0 ---------------------------------------------------
// Draws the render layers in order: the enabled child clips, meshes and text fields of the current key frame, each
// under its own transform. A layer may bracket its contents in a stencil mask. mpaTransforms holds one slot per object,
// children first, then meshes, then text fields.
void MovieClipInstance::Render(FlaptRenderer* lpRenderer) const
{
    CGS_ASSERT_AT(lpRenderer != 0, "lpRenderer", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 895);
    CGS_ASSERT_AT(mpMovieClip != 0, "mpMovieClip", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 896);
    CGS_ASSERT_AT(mpMovieClip->mpaRenderLayers != 0, "mpMovieClip->mpaRenderLayers", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 897);
    CGS_ASSERT_AT(mpMovieClip->mpaKeyFrames != 0, "mpMovieClip->mpaKeyFrames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 898);
    CGS_ASSERT_AT(mpMovieClip->mpaMeshes != 0, "mpMovieClip->mpaMeshes", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 899);
    CGS_ASSERT_AT(muLastKeyFrameApplied < mpMovieClip->muNumKeyFrames, "muLastKeyFrameApplied < mpMovieClip->muNumKeyFrames", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 902);

    const MovieClip* __restrict lpMovieClip = mpMovieClip;
    const CgsGraphics::Im2dTransform* lpTransforms = mpaTransforms;
    const MovieClipInstance* lpChildInstances = mpaChildInstances;
    TextFieldInstance* lpTextFieldInstances = mpaTextFieldInstances;

    const uintptr_t KU_CACHE_LOOK_AHEAD = 128;

    for (u32 luLayer = 0; luLayer < lpMovieClip->muNumRenderLayers; ++luLayer)
    {
        const RenderLayer* __restrict lpRenderLayer = &lpMovieClip->mpaRenderLayers[luLayer];
        const RenderLayerKeyFrame* __restrict lpLayerKeyFrame =
            &lpMovieClip->mpaKeyFrames[muLastKeyFrameApplied * lpMovieClip->muNumRenderLayers + luLayer];
        __dcbt(KU_CACHE_LOOK_AHEAD, lpRenderLayer);
        __dcbt(KU_CACHE_LOOK_AHEAD, lpLayerKeyFrame);

        if (lpRenderLayer->IsMask())
        {
            lpRenderer->StartDrawingMask();
        }

        {
            u32 luMovieClip;
            u32 lxMovieClipMask = 1;
            u32 luBaseTransform = 0;
            for (luMovieClip = lpRenderLayer->muMovieClipOffset;
                 luMovieClip < static_cast<u32>(lpRenderLayer->muMovieClipOffset + lpRenderLayer->muMovieClipCount);
                 ++luMovieClip)
            {
                __dcbt(KU_CACHE_LOOK_AHEAD, &lpChildInstances[luMovieClip]);
                __dcbt(KU_CACHE_LOOK_AHEAD, &lpTransforms[luBaseTransform + luMovieClip]);
                CGS_ASSERT_AT(luMovieClip < lpMovieClip->muNumChildren, "luMovieClip < lpMovieClip->muNumChildren", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 939);
                if ((lpLayerKeyFrame->mxEnabledMovieClips & lxMovieClipMask) != 0)
                {
                    const VecFloat lfCombinedAlpha = lpTransforms[luBaseTransform + luMovieClip].mColourScale.GetW()
                                                   + lpTransforms[luBaseTransform + luMovieClip].mColourShift.GetW();
                    if (lfCombinedAlpha > rw::math::vpu::GetVecFloat_Zero())
                    {
                        if (lpChildInstances[luMovieClip].IsVisible())
                        {
                            lpRenderer->PushTransform(lpTransforms[luBaseTransform + luMovieClip]);
                            lpChildInstances[luMovieClip].Render(lpRenderer);
                            lpRenderer->PopTransform();
                        }
                    }
                }
                lxMovieClipMask <<= 1;
            }
        }

        {
            u32 luMesh;
            u32 lxMeshMask = 1;
            u32 luBaseTransform = lpMovieClip->muNumChildren;
            for (luMesh = lpRenderLayer->muMeshOffset;
                 luMesh < static_cast<u32>(lpRenderLayer->muMeshOffset + lpRenderLayer->muMeshCount);
                 ++luMesh)
            {
                __dcbt(KU_CACHE_LOOK_AHEAD, &lpMovieClip->mpaMeshes[luMesh]);
                __dcbt(KU_CACHE_LOOK_AHEAD, &lpTransforms[luBaseTransform + luMesh]);
                CGS_ASSERT_AT(luMesh < lpMovieClip->muNumMeshes, "luMesh < lpMovieClip->muNumMeshes", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 978);
                if ((lpLayerKeyFrame->mxEnabledMeshes & lxMeshMask) != 0)
                {
                    lpRenderer->PushTransform(lpTransforms[luBaseTransform + luMesh]);
                    lpRenderer->RenderMesh(&lpMovieClip->mpaMeshes[luMesh], lpMovieClip->mpFile);
                    lpRenderer->PopTransform();
                }
                lxMeshMask <<= 1;
            }
        }

        {
            u32 luTextField;
            u32 lxTextFieldMask = 1;
            u32 luBaseTransform = lpMovieClip->muNumChildren + lpMovieClip->muNumMeshes;
            for (luTextField = lpRenderLayer->muTextFieldOffset;
                 luTextField < static_cast<u32>(lpRenderLayer->muTextFieldOffset + lpRenderLayer->muTextFieldCount);
                 ++luTextField)
            {
                __dcbt(KU_CACHE_LOOK_AHEAD, &lpTextFieldInstances[luTextField]);
                __dcbt(KU_CACHE_LOOK_AHEAD, &lpTransforms[luBaseTransform + luTextField]);
                CGS_ASSERT_AT(luTextField < lpMovieClip->muNumTextFields, "luTextField < lpMovieClip->muNumTextFields", CGS_ARTIST_BRNFLAPTMOVIECLIPINSTANCE_FILE, 1004);
                if ((lpLayerKeyFrame->mxEnabledTextFields & lxTextFieldMask) != 0)
                {
                    lpRenderer->PushTransform(lpTransforms[luBaseTransform + luTextField]);
                    lpRenderer->RenderTextField(&lpTextFieldInstances[luTextField].GetTextObject());
                    lpRenderer->PopTransform();
                }
                lxTextFieldMask <<= 1;
            }
        }

        if (lpRenderLayer->IsMask())
        {
            lpRenderer->StopDrawingMask();
        }
        if (lpRenderLayer->ShouldPopMaskAfter())
        {
            lpRenderer->PopMask();
        }
    }
}
}
