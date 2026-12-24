#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAnimator.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptAnimator.cpp"

// CgsGui::Animator - apt display-object animation driver.
// Reconstructed from BURNOUT_X360_ARTIST.XEX (CgsAptAnimator.cpp):
//   Construct            @ 0x82858F58
//   Destruct             @ 0x82850280
//   Update               @ 0x828534E8
//   SetAnimationChannel  @ 0x82853678
//   SetAnimation         @ 0x828538D0
//   SetAptValues         @ 0x828539E8
//
// X360 idioms de-optimized here:
//   - The Begin/Fire/EndAssert triplet + plain string folds to CGS_ASSERT(cond,"msg").
//   - Construct's inlined `new ObjectController` (AptExtObject::operator new(28) +
//     AptExtObject ctor + the four field stores + vtable install) is restored to a
//     plain `new ObjectController()`; SetControlledObject/Register are the trailing calls.
//   - Construct's "append a default AnimChannel N times" loop (the X360 builds a default
//     AnimChannel on the stack and Array::Append-copies it N times) is re-rolled.
//   - The X360 inlines AnimChannel::Stop (clear mbActive + mpCurrentInterpolator) inside
//     SetAnimation; restored to lpChannel->Stop().
//   - The Array<AnimChannel,6> live-count word the X360 reads directly (a1[59]) is read
//     through Array::GetLength() (which keeps the "used before Construct/Clear" assert).
//   - The virtual SetAptValues call at the tail of Update is a `SetAptValues()` self-call.

namespace CgsGui
{
    // CgsAptAnimator.h:127 - default channel -> ActionScript display-object property
    // name table, one fixed-width KI_MAX_CHANNEL_NAME_LEN name per AnimData::
    // AnimatorChannel (X, Y, WIDTH, HEIGHT, ROTATION, ALPHA in that enum order). These
    // are the apt/Flash MovieClip transform-property names the animator binds each
    // channel to when a caller does not supply its own name table.
    const char Animator::maDefaultChannelTypeNames[6][Animator::KI_MAX_CHANNEL_NAME_LEN] =
    {
        "_x",
        "_y",
        "_width",
        "_height",
        "_rotation",
        "_alpha",
    };

    // X360 0x82858F58.
    void Animator::Construct(GuiComponent* lpTarget,
                             const char (*lpaChannelTypeNames)[KI_MAX_CHANNEL_NAME_LEN],
                             s32 liNumChannels)
    {
        // The three asserts are streamed (DWARF CgsAptAnimator.cpp:59 / :60 / :61, ARTIST 0x82858FA0 / 0x82859000 / 0x82859068).
        CGS_ASSERT_STREAM_AT(lpTarget != 0, "Invalid target", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 59);
        CGS_ASSERT_STREAM_AT(lpaChannelTypeNames != 0, "Invalid pointer to channel names", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 60);
        CGS_ASSERT_STREAM_AT(liNumChannels > 0 && liNumChannels <= 6, "Invalid number of channels", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 61);

        mpObjectController  = 0;
        mpTarget            = lpTarget;
        maAnimChannels.Construct();          // a1[59] = 0  (live count off the -1 sentinel)

        // ARTIST 828590D4..82859128 constructs one inactive channel template
        // before copying it into the array. The C++ constructor installs only
        // the embedded interpolator's vtable; it does not initialize its data.
        // DWARF CgsAptAnimator.cpp:68 lChannel, :75 liChannelNo.
        AnimChannel lChannel;
        lChannel.Construct();
        miNumChannels       = liNumChannels;
        mpaChannelTypeNames = lpaChannelTypeNames;
        for (s32 liChannelNo = 0; liChannelNo < liNumChannels; ++liChannelNo)
        {
            maAnimChannels.Append(lChannel);
        }

        // Build the apt control bridge to the target component and register it. ARTIST 0x82859140..0x82859188 uses the
        // new'd pointer with no test (the allocation's own null path, 0x82859174, feeds r3 straight into the member).
        mpObjectController = new ObjectController();
        mpObjectController->SetControlledObject(mpTarget);
        mpObjectController->Register();
    }

    // X360 0x82850280.
    void Animator::Destruct()
    {
        CGS_ASSERT_STREAM_AT(mpObjectController != 0, "Must have valid ObjectController first", "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptAnimator.cpp", 98);

        mpObjectController->UnRegister();
        mpObjectController = 0;
    }

    // X360 0x828534E8.
    void Animator::Update(AnimChannelData::Time lTime)
    {
        CGS_ASSERT_STREAM_AT(mpTarget != 0, "No valid target set", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 159);

        for (u32 luChannel = 0; luChannel < maAnimChannels.GetLength(); ++luChannel)
        {
            AnimChannel* lpChannel = &maAnimChannels.GetItem(luChannel);
            CGS_ASSERT_STREAM_AT(lpChannel != 0, "Invalid animation channel", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 164);
            lpChannel->Update(lTime);
        }

        SetAptValues();
    }

    // X360 0x82853678.
    void Animator::SetAnimationChannel(AnimData::AnimatorChannel leChannel,
                                       const AnimChannelData* lpChannelData,
                                       AnimChannelData::Time lTimeBase)
    {
        CGS_ASSERT_STREAM_AT(lpChannelData != 0, "Invalid channel data", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 185);

        AnimChannel* lpChannel = &maAnimChannels.GetItem(static_cast<u32>(leChannel));   // DWARF :186
        CGS_ASSERT_STREAM_AT(lpChannel != 0, "Invalid channel", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 187);

        // Copy the keyframe payload and slide its key times to start at lTimeBase.
        AnimChannelData lChannelPatched = *lpChannelData;                               // DWARF :190
        lChannelPatched.mStartTime += lTimeBase;
        lChannelPatched.mEndTime   += lTimeBase;

        // For object-space modes, fold the object's current variable value into the
        // matching endpoint(s) so the animation is relative to where the object is now.
        const f32 lfBasePos =                                                           // DWARF :196
            mpObjectController->GetObjectVariableFloat(&mpaChannelTypeNames[leChannel][0]);

        switch (lpChannelData->meAnimType)
        {
            case AnimChannelData::E_ANIMATION_SCREEN_TO_SCREEN_SPACE:
                break;
            case AnimChannelData::E_ANIMATION_SCREEN_TO_OBJECT_SPACE:
                lChannelPatched.mfEndValue += lfBasePos;
                break;
            case AnimChannelData::E_ANIMATION_OBJECT_TO_SCREEN_SPACE:
                lChannelPatched.mfStartValue += lfBasePos;
                break;
            case AnimChannelData::E_ANIMATION_OBJECT_TO_OBJECT_SPACE:
                lChannelPatched.mfStartValue += lfBasePos;
                lChannelPatched.mfEndValue   += lfBasePos;
                break;
            default:
                CGS_FAIL_STREAM_AT("Unhandled animation type", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 224);
                break;
        }

        lpChannel->SetAnimation(lChannelPatched);
    }

    // X360 0x828538D0.
    void Animator::SetAnimation(AnimData* lpAnimData, AnimChannelData::Time lStartTime)
    {
        // ARTIST 0x82853964: the assert is streamed (DWARF CgsAptAnimator.cpp:244 lStrStream).
        CGS_ASSERT_STREAM_AT(lpAnimData != 0, "Invalid AnimData pointer", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 244);

        // DWARF CgsAptAnimator.cpp:245 `int32_t leChannel`, :249 lpChannelData, :252 lpChannel.
        for (s32 leChannel = 0; leChannel < AnimData::ANIMATOR_CHANNEL_MAX; ++leChannel)
        {
            const AnimChannelData* lpChannelData = lpAnimData->GetChannelData(static_cast<AnimData::AnimatorChannel>(leChannel));
            AnimChannel* lpChannel = &maAnimChannels.GetItem(static_cast<u32>(leChannel));

            if (lpChannel->IsActive())
            {
                lpChannel->Stop();
            }

            if (lpChannelData != 0)
            {
                SetAnimationChannel(static_cast<AnimData::AnimatorChannel>(leChannel), lpChannelData, lStartTime);
            }
        }
    }

    // X360 0x828539E8.
    void Animator::SetAptValues()
    {
        for (u32 luChannel = 0; luChannel < maAnimChannels.GetLength(); ++luChannel)
        {
            AnimChannel* lpChannel = &maAnimChannels.GetItem(luChannel);
            CGS_ASSERT_STREAM_AT(lpChannel != 0, "Invalid animation channel", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 279);

            if (lpChannel->IsActive())
            {
                SetAptValue(&mpaChannelTypeNames[luChannel][0], lpChannel->GetCurrentValue());
            }
        }
    }
}

// FOLDED FROM CgsAptAnimator_wS34_00.cpp
// CgsAptAnimator_wS34_00.cpp -- Animator::SetAptValue (CgsAptAnimator.cpp family),
// reconstructed from the console image.

#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAnimator.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

namespace CgsGui
{
    // push one channel value onto the animated apt object.
    void Animator::SetAptValue(const char* lpacVariable, f32 lfValue)
    {
        CGS_ASSERT_STREAM_AT(lpacVariable != 0, "Invalid variable name", CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP, 303);

        mpObjectController->SetObjectVariableFloat(lpacVariable, lfValue);
    }
}

#undef CGS_ARTIST_FILE_CGSAPTANIMATOR_CPP
