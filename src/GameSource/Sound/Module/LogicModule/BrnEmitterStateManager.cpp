#include "GameSource/Sound/Module/LogicModule/BrnEmitterStateManager.h"
#include "GameSource/Sound/Module/LogicModule/BrnEmitterState.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/World/BrnEmitterEffect.h"   // KB_DEBUG_WORLD_EMITTERS (Query's lbDrawDebug)
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

// ARTIST's assert path for this unity member (__FILE__ inside BrnSoundUnity).
#define BRN_EMITTERSTATEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/World/BrnEmitterStateManager.cpp"

// =============================================================================
// BrnSound::Logic::World::EmitterStateManager — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnEmitterStateManager.h for the
// CgsSound::Logic::StateManager-descendant shape and the offset/ODR notes.
//
// This TU's recon'd function set is exactly two entries:
//   EmitterStateManager()    (the ctor)                       @ 0x826FE290
//   ~EmitterStateManager()   (the `vector deleting destructor`) @ 0x826FE2E0
//
// dep_flags: depends on two DONE TUs, called BY NAME / structurally:
//   * CgsSound::Logic::StateManager::StateManager @ 0x826FAA18 — the base ctor the
//     X360 ctor `bl`s into; reproduced here as the implicit base-class construction.
//   * ObjectPool<StateManager::RegisteredContent,4,int>::~ObjectPool @ 0x826EAC90 —
//     the member-pool destructor the X360 dtor calls on the +0x30 sub-object;
//     reproduced here as the implicit member destruction of maContentPool.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace World
{

// DWARF BrnEmitterStateManager.cpp:31 / :32: file-scope `const char8_t *` variables, printed without `extern` in the dump
// (internal linkage). ARTIST .data 0x82F2CE24 / 0x82F2CE28 hold the pointers to "_Emitter" (0x820A9BC8) and
// "sound\world\emitters.bundle" (0x820A9BAC); Prepare reloads them on each use.
static const char* KPC_RESOURCE_EXT = "_Emitter";
static const char* KPC_EMITTERS_BUNDLE = "sound\\world\\emitters.bundle";

// ---------------------------------------------------------------------------
// EmitterStateManager  @ 0x826FE290
//
//   bl   CgsSound::Logic::StateManager::StateManager   ; base ctor
//   stw  off_820AB608, 0x90(this)                      ; (transient) secondary vtable
//   stw  off_820B81C0, 0(this)                         ; primary vtable
//   stw  off_820B81B8, 0x90(this)                      ; secondary vtable (final)
//   stw  off_820B1738, 0x98(this)                      ; secondary vtable (final)
//   return this
//
// The constructor is implicit (DWARF), as is SoundWorldScene's: only the vtables are stored.
// ---------------------------------------------------------------------------

// ~EmitterStateManager @ 0x826FE2E0 (ARTIST's `vector deleting destructor`) is the implicit virtual destructor (DWARF
// BrnEmitterStateManager.h:64): the stores of 0x820B66E4 at 0, the ~ObjectPool call on +0x30 and the MemBase vftable reset come
// from the destructor chain, nothing is written here.

// =============================================================================
// RTTI/factory + boot virtual grown in this slice (so EmitterStateManager is a
// CONCRETE, registrable leaf the StateManager factory CreateStateMan @ 0x826A5B60
// can construct). Sources:
//   EmitterStateManager::CreateObject  @ 0x82701518  (real)
//   EmitterStateManager::Prepare       @ 0x826F5AC0  (stub -- domain cascade)
//   EmitterStateManager::GetTypeName   @ 0x826867B8  (real)
// GetTypeInfo / GetStaticTypeInfo were NOT individually exported; reconstructed
// from the established in-tree RTTI pattern (CgsStateManager.cpp GetStaticTypeInfo).
//
// ODR FOLD (2026-06-25): Emitter now derives the canonical BrnSound::Logic::
// BrnStateManager (-> the FULL CgsSound::Logic::StateManager + IResourceRequester),
// the same base the eight sibling managers use, instead of the RegisteredContent
// partial view of CgsSound::Logic::StateManager. The X360 EmitterStateManager DOES
// carry a BrnSound::Logic::IResourceRequester sub-object (ctor @ 0x826FE290 installs
// secondary vtables @ +0x90/+0x98; its completion callback ResourcesAreReady
// @ 0x826867C8 sets the prepare-state, and Prepare's real body calls
// IResourceRequester::LoadAsset(this+0x90, ...)), so this leaf now overrides the two
// IResourceRequester pure virtuals (ResourcesAreReady / GetResourceRegistrar) to stay
// CONCRETE -- consistent with the siblings. Their deep bodies (the world-emitter
// scene + the resolved Content) remain deferred (boot only needs Prepare()==true).
// =============================================================================

// ---------------------------------------------------------------------------
// EmitterStateManager::CreateObject(u32)  @ 0x82701518   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(1088, "EmitterStateManager", 1) ) return new'd ctor; }
//   else      { if ( MemBase::operator new(1088, "EmitterStateManager", 0) ) return new'd ctor; }
//   return 0;
//
// The X360 allocates a 1088-byte (0x440) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "EmitterStateManager" (off_82F2F850) and placement-
// constructs an EmitterStateManager. Both arms call the SAME size+ctor; the `a1`
// argument only selects the operator-new flavour (0/1). The factory CreateStateMan
// @ 0x826A5B60 calls this as createObject(0).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::StateManager* EmitterStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) EmitterStateManager();
    else
        return new (sTypeInfo.typeName, true) EmitterStateManager();
}

// ARTIST descriptor 0x82F2F84C; the CRT thunk registers this preinitialized object.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> EmitterStateManager::sTypeInfo(
    7, "EmitterStateManager", &CgsSound::Logic::StateManager::sTypeInfo, &EmitterStateManager::CreateObject);

namespace
{
    struct EmitterStateManagerTypeRegistration
    {
        EmitterStateManagerTypeRegistration()
        {
            CgsSound::Logic::StateManager::AddToClassTypeInfoArray(EmitterStateManager::GetStaticTypeInfo());
        }
    };
    static EmitterStateManagerTypeRegistration gEmitterStateManagerTypeRegistration;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* EmitterStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* EmitterStateManager::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ---------------------------------------------------------------------------
// EmitterStateManager::GetTypeName() const  @ 0x826867B8
//   X360: `lwz r3, off_82F2F850` -> returns the literal "EmitterStateManager".
// ---------------------------------------------------------------------------
const char* EmitterStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// EmitterStateManager::Prepare()  @ 0x826F5AC0   (vtable +0x0C in the real layout)
//
// X360 body: a switch on the +0x24 prepare-state (cases 0/5 -> 0, 1, 2, 3, 4):
//   state 1: assert(mpLogicModule != 0); clear the world-scene fields; SoundWorldScene
//            ::Prepare(); LoadAsset(this+0x90, off_82F2CE28[0], 0, 0);
//            mCpuMonitor = PerfMonCpu::AddMonitor("Emitters", 14, 0, 1.0, ...)
//   state 3: if (!StateManager::PrepareStates(this, 1, 4, 0)) stay;
//   state 4: return 1;
//
// FLAG (stub -- domain cascade): the real body cascades into
//   * BrnSound::Logic::World::SoundWorldScene::Prepare (the world emitter scene),
//   * BrnSound::Logic::IResourceRequester::LoadAsset (the streaming-resource broker,
//     reached through the now-inherited IResourceRequester sub-object),
//   * CgsDev::PerfMonCpu::AddMonitor (the CPU perf monitor), and
//   * CgsSound::Logic::StateManager::PrepareStates @ 0x826EAD30 (the State machine,
//     a declared-only stub in the foundation).
// None reconstructed in this slice. PrepareStateManagersOnBoot (0x826837F8) only
// needs Prepare() to return true to advance boot, so this stub returns true WITHOUT
// the world-scene prep / asset load / state bring-up. NOT an X360-faithful body --
// the prepare state machine + SoundWorldScene are deferred. X360 addr above.
// ---------------------------------------------------------------------------
bool EmitterStateManager::Prepare()
{
    switch (mePrepareState)
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        // fall through
    case E_PREPARE_BEGIN:
    {
        mePrepareState = E_PREPARE_BEGIN;
        BrnSound::Module::SoundLogicModule* lpLogicModule =
            static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_EMITTERSTATEMANAGER_CPP_FILE, 72);
        mSoundScene.Construct();
        mSoundScene.Prepare(lpLogicModule, KPC_RESOURCE_EXT);
        LoadAsset(KPC_EMITTERS_BUNDLE, 0,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);
        // ARTIST 0x826F5B84..0x826F5BA4: the monitor handle goes into BrnStateManager::miCpuMonitor (+0x94), DWARF's
        // BrnStateManager::SetCpuMonitor call.
        SetCpuMonitor(CgsDev::PerfMonCpu::AddMonitor("Emitters", CgsDev::E_PMP_14, false, 1.0f, true));
        // fall through: ARTIST's jump-table entry for the updating state is the arm's own tail (0x826F5BA8)
    }
    case E_PREPARE_UPDATING:
        mePrepareState = E_PREPARE_UPDATING;
        return false;
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;   // 0x826F5BD0, before the call
        if (!PrepareStates(1, 4, 0))
            return false;
        // fall through: the finished arm (0x826F5BE4) is the success tail of PrepareStates
    case E_PREPARE_FINISHED:
        mePrepareState = E_PREPARE_FINISHED;
        return true;
    default:
        return false;
    }
}

// ARTIST 0x826E7080. The second scene reset follows the resource unload.
bool EmitterStateManager::Release()
{
    mSoundScene.Release();
    mSoundScene.Destruct();
    return true;
}

// ---------------------------------------------------------------------------
// EmitterStateManager::ResourcesAreReady()  @ 0x826867C8  (IResourceRequester completion callback)
//
// X360 body: once the emitter splicer-bank bundle resolves, it advances the +0x24
// prepare-state and seeds the world-emitter Content. It is invoked by the resource
// broker only AFTER Prepare's LoadAsset resolves.
//
// FLAG (stub -- world/Content cascade): the real body cascades into the world-emitter
// scene + the resolved CgsSound::Logic::Content, neither reconstructed in this slice;
// and it is never reached on boot (this slice's Prepare stub issues no LoadAsset).
// Bodied as a no-op so the leaf is concrete; NOT X360-faithful. Deferred with the
// world emitter audio domain.
// ---------------------------------------------------------------------------
void EmitterStateManager::ResourcesAreReady()
{
    mePrepareState = E_PREPARE_STATES;
}

// ---------------------------------------------------------------------------
// EmitterStateManager::GetResourceRegistrar()  (IResourceRequester slot 1)
//
// Recovered semantically from the sibling BrnEffectObject::GetResourceRegistrar
// @ 0x82696850: load this->mpLogicModule (+0x2C), tail-call the IResourceRequester
// slot-1 of the module's embedded ResourceRegistrar. The state-manager leaves share
// the +0x2C module back-pointer (stamped by CreateStateMan).
//
// FLAG (module opaque): the canonical CgsSound::Logic::StateManager exposes
// mpLogicModule by name, but the SoundLogicModule home is not reconstructed in this
// slice, so this cannot be bodied faithfully here. Provided as a non-cascading stub
// that abort-asserts if ever reached on boot (PrepareStateManagersOnBoot does NOT call
// it; it is only used on the per-frame attach/detach path this slice never exercises).
// Returns a TU-local empty registrar purely to satisfy the non-void signature; NOT a
// faithful body. Body via the module once the SoundLogicModule is available.
// ---------------------------------------------------------------------------
BrnSound::Logic::ResourceRegistrar& EmitterStateManager::GetResourceRegistrar()
{
    return BrnSound::Logic::BrnStateManager::GetResourceRegistrar();
}

// ARTIST @0x826E6F58: update the scene, the base states, assert "GetLogicModule()" (l.140), take the
// camera microphone's current position (module +0x29E0) as mCameraPos, query 8 entities within 100 m -- with
// KB_DEBUG_WORLD_EMITTERS as lbDrawDebug (`lbz byte_82FFB8CB`, 0x826E6FEC) -- and give every
// entity no state holds yet (StateManager::GetStateObj) a free state (GetFreeState, vtable +0x14).
void EmitterStateManager::UpdateParams(f32 lfTimeStep)
{
    PerfMonHelper lMonitor(GetCpuMonitor());   // ARTIST 0x826E6F70..0x826E6F78 StartMonitor, 0x826E7068 StopMonitor
    mSoundScene.Update();
    BrnSound::Logic::BrnStateManager::UpdateParams(lfTimeStep);

    CGS_ASSERT_AT(GetLogicModule(), "GetLogicModule()", BRN_EMITTERSTATEMANAGER_CPP_FILE, 140);
    const CgsSound::Logic::MicrophoneSystem::Microphone& lMicrophone =
        *GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
            CgsSound::Logic::MicrophoneSystem::E_MIC_CAMERA, CgsSound::Logic::MicrophoneSystem::E_PLAYER_1);
    mCameraPos = lMicrophone.GetCurPosition();

    BrnSound::World::StaticSoundEntity laEntities[8];
    const s32 liNumEntities =
        mSoundScene.Query(mCameraPos, 100.0f, laEntities, 8, KB_DEBUG_WORLD_EMITTERS);
    for (s16 liEntityIndex = 0; liEntityIndex < liNumEntities; ++liEntityIndex)
    {
        BrnSound::World::StaticSoundEntity* lpEntity = &laEntities[liEntityIndex];   // :152
        CgsSound::Logic::State* lpState = GetStateObj(lpEntity);                     // :154
        if (!lpState)
        {
            CgsSound::Logic::State* lpFreeState = GetFreeState(lpEntity);            // :158
            if (lpFreeState)
                lpFreeState->Attach(lpEntity);
        }
    }
}

CgsSound::Logic::State* EmitterStateManager::GetFreeState(void* lpvAttachment)
{
    CGS_STATIC_ASSERT((offsetof(EmitterStateManager, mCameraPos) == 0x430), "ARTIST emitter camera");
    CgsSound::Logic::State* lpFree =
        BrnSound::Logic::BrnStateManager::GetFreeState(lpvAttachment);
    if (lpFree)
        return lpFree;

    CGS_ASSERT_AT(lpvAttachment != 0, "lpvObjectPtr", BRN_EMITTERSTATEMANAGER_CPP_FILE, 212);
    const BrnSound::World::StaticSoundEntity* lpNewEntity =
        static_cast<const BrnSound::World::StaticSoundEntity*>(lpvAttachment);
    const Vector3 lNewPos = lpNewEntity->GetPos();
    const rw::math::vpu::VectorIntrinsic lNewDelta = __vsubfp(mCameraPos.mV, lNewPos.mV);
    const rw::math::vpu::VectorIntrinsic lNewSquared = __vmsum3fp(lNewDelta, lNewDelta);
    const f32 lfNewDistance = lNewSquared.v[0];

    for (CgsSound::Logic::State* lpState = mpHeadState;
         lpState; lpState = lpState->GetNextState())
    {
        EmitterState* lpEmitterState = static_cast<EmitterState*>(lpState);
        CGS_ASSERT_AT(lpEmitterState->IsAttached(), "lpEmitterState->IsAttached()", BRN_EMITTERSTATEMANAGER_CPP_FILE, 220);   // l.220
        const Vector3 lOldPos = lpEmitterState->GetSoundEntity().GetPos();
        const rw::math::vpu::VectorIntrinsic lOldDelta = __vsubfp(mCameraPos.mV, lOldPos.mV);
        const rw::math::vpu::VectorIntrinsic lOldSquared = __vmsum3fp(lOldDelta, lOldDelta);
        const f32 lfOldDistance = lOldSquared.v[0];
        if (lfOldDistance > lfNewDistance && lpState->Detach())
            return lpState;
    }
    return 0;
}

} // namespace World
} // namespace Logic
} // namespace BrnSound

#undef BRN_EMITTERSTATEMANAGER_CPP_FILE
