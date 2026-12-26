#include "GameSource/Sound/Collision/BrnCollisionControl.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Sound/Logic/CgsMicrophone.h"
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameSource/Sound/Collision/BrnCollisionEffect.h"
#include "GameSource/Sound/Collision/BrnCollisionState.h"
#include "GameSource/Sound/Collision/BrnCollisionStateManager.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"

#include <cstdio>
#include <cstdlib>
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_COLLISIONCONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Collision/BrnCollisionControl.cpp"

// =============================================================================
// BrnSound::Logic::Collision::CollisionControl -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. DWARF (BrnCollisionControl.h:38):
//   struct CollisionControl : public BrnSound::Logic::BrnEffectControl
//
// This TU's recon'd function set is exactly two entries:
//   CreateObject(u32)              @ 0x826D34B0
//   `vector deleting destructor'   @ 0x826BD4D8
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

static s32 KI_DEBUG_RENDER_COLLISIONS = 0; // ARTIST 0x82FFB8E4

CollisionControl::CollisionControl()
    : BrnSound::Logic::BrnEffectControl()
    , mpCollisionState(0)
    , mScrapeInfo()
{
}

// ---------------------------------------------------------------------------
// CollisionControl::CreateObject(u32)  @ 0x826D34B0   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(176, "CollisionControl", 1) ) return new'd ctor+4; }
//   else      { if ( MemBase::operator new(176, "CollisionControl", 0) ) return new'd ctor+4; }
//   return 0;
//
// The X360 allocates a 176-byte (0xB0) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "CollisionControl" and inline-constructs a
// CollisionControl. Both arms call the SAME size+ctor; the `a1` argument only selects
// the operator-new flavour (0/1). The returned pointer is the constructed object
// upcast to CgsSound::Logic::EffectControl* (the compiler synthesises the base-ptr
// adjustment for `new CollisionControl()`).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectControl* CollisionControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) CollisionControl();
    else
        return new (sTypeInfo.typeName, true) CollisionControl();
}

// ---------------------------------------------------------------------------
// ~CollisionControl  (the out-of-line anchor the X360 `vector deleting destructor'
// @ 0x826BD4D8 forwards to). The vector deleting destructor is MSVC's compiler-
// synthesised thunk: it chains this virtual destructor and, when bit0 of its flags
// arg is set, frees the object through the global sound MemBase allocator
// (off_82FFB954, vtable slot +0x14). The observable member teardown lives in the
// inherited ~BrnEffectControl base chain (which settles meAttachState/meDetachState/
// mbResourcesReady + the dual-base vptrs), so this leaf body is empty. It exists so
// the class has a defined key function (the vtable emission point), mirroring the
// committed CollisionStateManager / CollisionEffect precedent; the deleting-destructor
// thunk + the delete-half are re-synthesised by the host toolchain from this virtual
// destructor + operator delete (no fabricated allocator).
// ---------------------------------------------------------------------------
CollisionControl::~CollisionControl()
{
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>*
CollisionControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>*
CollisionControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST 0x82F2F92C: {0x50000, "CollisionControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> CollisionControl::sTypeInfo(
    0x50000, "CollisionControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &CollisionControl::CreateObject);

const char* CollisionControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 CollisionControl::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 1 : -1;
}

void CollisionControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x826884E0: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 1:
        mpCollision3DControl = static_cast<Collision3DControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_COLLISIONCONTROL_CPP_FILE, 162);
        break;
    }
}

// ARTIST @0x826BD580.
bool CollisionControl::Attach()
{
    CgsSound::Logic::EffectBase::Attach();
    mpCollisionState = static_cast<CollisionState*>(GetStateBase());
    // ARTIST 0x826BD5A8..0x826BD5F8 dereferences the state (+0x54) and the 3D control (vcalls at 0x826BD5E8/0x826BD604)
    // without a null test.
    mbCollisionFinished =
        mpCollisionState->GetLifetime().GetCurrent() == CollisionState::E_SCRAPE;

    CgsSound::Logic::MicrophoneSystem& lrMicrophones =
        GetLogicModule()->GetEnvironment().GetMicrophoneSystem();
    // ARTIST 0x826BD5CC..0x826BD5D4: the out-of-line GetMicrophoneMatrix() returns the DataPoint (DWARF
    // CgsMicrophone.h:153) and the attached address is that + 0x40, its previous-frame half.
    const Matrix44Affine& lrCameraTransform =
        lrMicrophones.GetMicrophone(CgsSound::Logic::MicrophoneSystem::E_MIC_CAMERA,
                                    CgsSound::Logic::MicrophoneSystem::E_PLAYER_1)
            ->GetMicrophoneMatrix().GetPrevious();
    mpCollision3DControl->AttachTransform(&lrCameraTransform);
    mpCollision3DControl->AttachEmitterPosition(
        &mpCollisionState->GetOutputCollision().mPosition);
    return true;
}

// ARTIST @0x826F83E8. Keep the two scrape samples in lockstep with the attached
// collision state and release a completed collision once its scrape has ended or
// has not been refreshed for half a second.
void CollisionControl::UpdateParams(f32 /*afDeltaTime*/)
{
    mScrapeInfo.Update(mpCollisionState->GetOutputCollision().mScrapeInfo);

    // PS3 BrnCollisionControl.cpp:188..:230. DWARF: the function-local constant (:184) and lfTimeSinceLastScrape (:190). ARTIST
    // 0x826F8474..0x826F84BC tests the finished byte and the lifetime once per arm of the condition, and the release goes
    // through the base State's virtual Detach (slot +0x18 on the pointer at +8), not CollisionState's.
    const f32 KF_SCRAPE_IDLE_OUT_TIME = 0.5f;
    f32 lfTimeSinceLastScrape = GetStateBase()->GetCurTime() - mScrapeInfo.GetCurrent().mfTimeStamp;
    if (mbCollisionFinished && mpCollisionState->GetLifetime().GetCurrent() != CollisionState::E_SCRAPE)         // :194
    {
        GetStateBase()->Detach();
    }
    else if (mbCollisionFinished && mpCollisionState->GetLifetime().GetCurrent() == CollisionState::E_SCRAPE &&  // :204
             lfTimeSinceLastScrape > KF_SCRAPE_IDLE_OUT_TIME)
    {
        GetStateBase()->Detach();
    }

    if (KI_DEBUG_RENDER_COLLISIONS)
    {
        CgsSound::Io::Message<BrnSound::Logic::Brn3DEffectControl::DrawSphere> lMessage;   // :217
        lMessage.Construct(1);
        lMessage.SetDestination(5, static_cast<u16>(mpCollision3DControl->GetInstanceId()), 1,
                                CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
        lMessage.mData.mfHeightOffset = 0.0f;      // :227
        lMessage.mData.mfRadius = 0.25f;           // :228
        lMessage.mData.mfDurationVisible = 1.0f;   // :229
        lMessage.mData.mpDebugString = 0;
        GetLogicModule()->PostMessage(lMessage);
    }
}


} // namespace Collision
} // namespace Logic
} // namespace BrnSound
