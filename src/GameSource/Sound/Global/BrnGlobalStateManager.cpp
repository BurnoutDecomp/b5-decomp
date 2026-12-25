#include "GameSource/Sound/Global/BrnGlobalStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModule.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME (ARTIST reads the static, 0x83008650)
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"
#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"   // K_ReverbSendName

// =============================================================================
// BrnSound::Logic::GlobalStateManager -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// This canonical home brings the game-global sound-logic state manager up as a
// CONCRETE, registrable leaf the StateManager factory CreateStateMan @ 0x826A5B60
// can construct. The global Voice/Content audio domain is deferred -- see the
// per-function FLAGs.
//
// Sources:
//   GlobalStateManager::CreateObject  @ 0x826FE380  (real)
//   GlobalStateManager::Prepare       @ 0x826F5BF8  (stub -- Voice/Content cascade)
//   GlobalStateManager::ctor          @ 0x826FBB50  (real -- self-contained shell)
//   GlobalStateManager::dtor          @ 0x826FBBE8  (minimal -- Voice/Content cascade)
// GetTypeInfo / GetTypeName / GetStaticTypeInfo / GetResourceRegistrar /
// ResourcesAreReady were NOT individually exported; reconstructed from the
// established in-tree RTTI pattern + the sibling BrnEffectObject::GetResourceRegistrar
// @ 0x82696850. GetTypeName returns the "GlobalStateManager" literal (off_82F2F860,
// the tag CreateObject's operator new uses).
// =============================================================================

namespace BrnSound
{
namespace Logic
{

const char* KPC_GLOBAL_WAVES_BUNDLE = "sound\\globalwaves.bundle";   // DWARF :25, ARTIST .data 0x82F2CE2C

// ---------------------------------------------------------------------------
// GlobalStateManager::GlobalStateManager()  ctor @ 0x826FBB50
//
//   result = CgsSound::Logic::StateManager::StateManager();   ; base ctor
//   *(result+144) = off_820AB608;                             ; (transient) +0x90 vtable
//   *result       = off_820B7DA8;                             ; primary vtable @ +0
//   *(result+144) = off_820B7DA0;                             ; IResourceRequester vtable @ +0x90
//   *(result+152) = &off_820B0E20; result[156]=result[160]=0; ; global-Voice sub-obj A (+0x98)
//   *(result+164) = &off_820B0E20; result[168]=result[172]=0; ; global-Voice sub-obj B (+0xA4)
//   *(result+176) = &off_820B3250; result[180]=result[184]=0; ; Content sub-obj A (+0xB0)
//   *(result+188) = &off_820B3250; result[192]=result[196]=0; ; Content sub-obj B (+0xBC)
//   result[200] = 0;                                          ; +0xC8 tail word
//   return result;
//
// The two vtable stores at +0/+0x90 are the compiler's devirtualisation of the
// base/derived (primary) and IResourceRequester sub-object vptrs; produced implicitly
// by constructing a polymorphic class deriving from BrnStateManager. The only
// observable work to express here is the base construction (implicit base ctor) and
// the seed-init of the global members.
//
// FLAG (deferred member init -- self-contained shell): the X360 ctor builds two
// refcounted global-Voice sub-objects (+0x98/+0xA4, each {&off_820B0E20, 0, 0}) and
// two CgsSound::Logic::Content splicer-bank sub-objects (+0xB0/+0xBC, each
// {&off_820B3250, 0, 0}). Those members are the deferred global Voice/Content state
// (maDeferredGlobalState, see header FLAG) and are NOT individually modelled, so this
// ctor reproduces only the base construction; the deferred pad is left default-
// initialised. NOT a member-for-member faithful body -- the global Voice/Content sub-
// objects are deferred with the global audio domain. They are never constructed-into
// by this slice (Prepare stubbed -- no Voice::Construct / Content::Construct), so
// there is nothing for the dtor to release.
// ---------------------------------------------------------------------------
GlobalStateManager::GlobalStateManager()
    : BrnSound::Logic::BrnStateManager()
    , maSubmixVoices()
    , mFxSpliceBank()
    , mPresentationSpliceBank()
    , mbResourcesAreLoaded(false)
{
}

// ---------------------------------------------------------------------------
// GlobalStateManager::~GlobalStateManager()  @ 0x826FBBE8  (the X360 `vector deleting destructor`)
//
//   a1[47] = &off_820B3250; if (a1[48]) CgsSound::Playback::Object::Release(...);  ; Content B
//   a1[44] = &off_820B3250; if (a1[45]) CgsSound::Playback::Object::Release(...);  ; Content A
//   for (two global-Voice sub-objs at a1+44 stepping -3 dwords):                   ; Voice B then A
//       *v4 = &off_820B0E20;
//       if (v4[1]) { assert(refcount>0); if (--refcount==0) (*vtbl[1])(obj); }     ; refcount drop
//   *a1 = off_820B66E4;
//   CgsSound::Logic::StateManager::RegisteredContent_4_int_::~ObjectPool(a1 + 12); ; base pool teardown
//   *a1 = &off_820AA820;                                                           ; MemBase vtable
//
// FLAG (minimal -- Voice/Content cascade): the real dtor releases the two splicer-bank
// Content sub-objects (CgsSound::Playback::Object::Release) and decrements the two
// refcounted global-Voice sub-objects (the CgsSound/Playback/CgsObject.h refcount drop
// at line 117), then tears down the base RegisteredContent ObjectPool at +0xC (its
// ~ObjectPool) and re-installs the MemBase vtable. The Content/Voice sub-objects are
// the deferred maDeferredGlobalState (see header) and are never constructed by this
// slice's stubbed Prepare, so there is nothing to release; the base pool teardown +
// vtable re-install are re-synthesised by the host toolchain from this virtual
// destructor + the base ~BrnStateManager. NOT a member-for-member faithful body --
// the Voice/Content release legs are deferred with the global audio domain.
// ---------------------------------------------------------------------------
// (implicit destructor: see the header)

// ---------------------------------------------------------------------------
// GlobalStateManager::CreateObject(u32)  @ 0x826FE380   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(208, "GlobalStateManager", 1) ) return new'd ctor; }
//   else      { if ( MemBase::operator new(208, "GlobalStateManager", 0) ) return new'd ctor; }
//   return 0;
//
// The X360 allocates a 208-byte (0xD0) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "GlobalStateManager" (off_82F2F860) and placement-
// constructs a GlobalStateManager into it. Both arms call the SAME size+ctor; the
// `a1` argument only selects the operator-new flavour (0/1). The factory
// CreateStateMan @ 0x826A5B60 calls this as createObject(0).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::StateManager* GlobalStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) GlobalStateManager();
    else
        return new (sTypeInfo.typeName, true) GlobalStateManager();
}

// ARTIST descriptor 0x82F2F85C; the CRT thunk registers this preinitialized object.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> GlobalStateManager::sTypeInfo(
    0, "GlobalStateManager", &CgsSound::Logic::StateManager::sTypeInfo, &GlobalStateManager::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* GlobalStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* GlobalStateManager::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ---------------------------------------------------------------------------
// GlobalStateManager::GetTypeName() const
//   The X360 leaf GetTypeName loads the tag string (off_82F2F860) used by
//   CreateObject's operator new -> returns the literal "GlobalStateManager".
// ---------------------------------------------------------------------------
const char* GlobalStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// GlobalStateManager::Prepare()  @ 0x826F5BF8   (vtable +0x0C)
//
// The assets and the two submix voices on state 1, their sends once the resources arrive on state 2, the states on state 3.
// ---------------------------------------------------------------------------
bool GlobalStateManager::Prepare()
{
    switch (mePrepareState)
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        // fall through
    case E_PREPARE_BEGIN:
        mePrepareState = E_PREPARE_BEGIN;
        LoadAsset("Sound\\Splicer\\PresentationAsset.bundle", "PresentationAsset", ResourceRegistrar::E_DATA);
        LoadAsset("Sound\\Splicer\\FX_SPLICE.bundle", "FX_splice", ResourceRegistrar::E_DATA);
        LoadAsset(KPC_GLOBAL_WAVES_BUNDLE, 0, ResourceRegistrar::E_DATA);

        maSubmixVoices[0].Construct(GetLogicModule(), CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue(),
                                    CgsSound::Playback::Name("CollisionSubmixVoiceSpec").GetValue());
        maSubmixVoices[1].Construct(GetLogicModule(), CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue(),
                                    CgsSound::Playback::Name("SubmixVoiceSpec").GetValue());
        // fall through
    case E_PREPARE_UPDATING:
        mePrepareState = E_PREPARE_UPDATING;
        if (!mbResourcesAreLoaded || !mPresentationSpliceBank.IsLoaded())
        {
            return false;
        }

        // A voice that is not ready ends the walk, not the arm (0x826F5D84): both are wired either way.
        for (s32 liVoiceIndex = 0; liVoiceIndex < 2; ++liVoiceIndex)
        {
            if (!maSubmixVoices[liVoiceIndex].IsReady())
            {
                break;
            }
        }

        maSubmixVoices[0].Connect(CgsSound::Playback::K_DefaultSendName.GetValue(), 1);
        maSubmixVoices[0].Connect(K_ReverbSendName.GetValue(), 2);
        maSubmixVoices[0].SetGain(1, 0.0f, SendIndexes::CollisionSubmixVoiceSpec::gaCollisionSubmixVoiceSpecSendNames[1]);
        maSubmixVoices[0].SetGain(0, 1.0f, SendIndexes::CollisionSubmixVoiceSpec::gaCollisionSubmixVoiceSpecSendNames[0]);

        maSubmixVoices[1].Connect(CgsSound::Playback::K_DefaultSendName.GetValue(), 1);
        maSubmixVoices[1].Connect(K_ReverbSendName.GetValue(), 2);
        maSubmixVoices[1].SetGain(1, 0.0f, SendIndexes::SubmixVoiceSpec::gaSubmixVoiceSpecSendNames[1]);
        maSubmixVoices[1].SetGain(0, 1.0f, SendIndexes::SubmixVoiceSpec::gaSubmixVoiceSpecSendNames[0]);

        SetCpuMonitor(CgsDev::PerfMonCpu::AddMonitor("Global", CgsDev::E_PMP_14, false, 10.0f, true));   // ARTIST 0x82004A20
        // fall through
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;
        if (!PrepareStates(0x7f, 1, 3))
        {
            return false;
        }
        // fall through
    case E_PREPARE_FINISHED:
        mePrepareState = E_PREPARE_FINISHED;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// GlobalStateManager::ResourcesAreReady()  (IResourceRequester completion callback)
//
// FLAG (stub -- Voice/Content domain cascade): the IResourceRequester completion
// callback (invoked by the resource broker once the global content banks resolve)
// seeds the global Voice/Content state -- the deferred global audio domain. Not
// reconstructed in this slice and not needed for boot: it is invoked only AFTER
// LoadAsset resolves, which this slice's Prepare stub never issues. Bodied as a no-op
// so the leaf is concrete; NOT X360-faithful. Deferred with the global audio domain.
// ---------------------------------------------------------------------------
void GlobalStateManager::ResourcesAreReady()
{
    mbResourcesAreLoaded = true;
    mPresentationSpliceBank.Construct(
        GetLogicModule(), CgsSound::Playback::SplicerFactory::SK_NAME.GetValue(),
        CgsSound::Playback::Name("PresentationAsset").GetValue());
    mFxSpliceBank.Construct(
        GetLogicModule(), CgsSound::Playback::SplicerFactory::SK_NAME.GetValue(),
        CgsSound::Playback::Name("FX_splice").GetValue());
}

// ARTIST 0x8269C368: the CPU monitor opened around the base update (DWARF local lMonitor,
// BrnGlobalStateManager.cpp:191).
void GlobalStateManager::UpdateParams(f32 lfTimeStep)
{
    PerfMonHelper lMonitor(GetCpuMonitor());
    CgsSound::Logic::StateManager::UpdateParams(lfTimeStep);
}

} // namespace Logic
} // namespace BrnSound
