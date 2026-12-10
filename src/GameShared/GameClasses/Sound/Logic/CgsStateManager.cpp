#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEffectBase.h"
#define CGS_ARTIST_CGSSTATEMANAGER_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsStateManager.cpp"
// CgsSound::Logic::StateManager -- owning keystone base bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. This TU homes:
//   StateManager::StateManager()             ctor                 @ 0x826FAA18  (real)
//   StateManager::~StateManager()            (vector deleting dtor) @ 0x826FAAB8 (structural)
//   StateManager::IsStateAlias(s32)          accessor             @ 0x82680D48  (inline in .h)
//   StateManager::AddToClassTypeInfoArray()  RTTI register        @ 0x8268DFE8  (real)
//   StateManager::GetStaticTypeInfo()        RTTI descriptor      @ 0x8268D798  (real)
//   StateManager::Prepare()                  native base fallback @ 0x8268D7B8
//   StateManager::Release()                  vtable +0x10         @ 0x8268D970
//   StateManager::GetFreeState(void*)         vtable +0x14         @ 0x8268D7D0
//   StateManager::PrepareStates(...)         shared helper        @ 0x826EAD30  (stub -- see FLAG)
//   StateManager::CreateStateMan(u32, Module*) factory              @ 0x826A5B60  (real -- scans the registry)
//
// The minimal slice this file used to be (just IsStateAlias against an opaque
// mPad[20]) is superseded by the DWARF-named owning layout in the header; the
// IsStateAlias accessor is now inline in CgsStateManager.h (member access by name --
// meMapState).
#define CGS_ARTIST_CGSSTATEMANAGER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsStateManager.h"
namespace CgsSound
{
namespace Logic
{

// ===========================================================================
// The per-class RTTI descriptor registry  (X360 global dword_82FFBC58 .. dword_82FFBC98)
//
// The X360 keeps a single static array of ClassTypeInfo<StateManager>* at
// dword_82FFBC58 (scanned by both AddToClassTypeInfoArray @ 0x8268DFE8 and
// CreateStateMan @ 0x826A5B60: the scan upper bound dword_82FFBC98 is 0x40 bytes
// past the base == 16 4-byte slots, i.e. KU_SIZEOF_CLASS_ARRAY entries). Both
// routines live in THIS TU, so the registry is modelled as a single
// translation-unit-scope definition here (NOT a function-local static), exactly
// reproducing the X360's one shared global. Each leaf manager's file-scope
// registration static-init (in its own TU) calls AddToClassTypeInfoArray to land
// its descriptor in this array; CreateStateMan then scans it by ObjectID.
//
// FLAG (faithful, not byte-identical): this is a host pointer array (8-byte
// entries) rather than the X360's 4-byte-slot region; only the by-name semantics
// (a single shared, zero-initialised, KU_SIZEOF_CLASS_ARRAY-capacity registry the
// two routines share) are load-bearing. Zero-initialised at load (static storage
// duration), so before any leaf registers (e.g. when the 8 manager TUs are out of
// the build) every slot is null and CreateStateMan's scan finds no match -> returns
// null, exactly the safe no-op the boot orchestration relies on.
// ---------------------------------------------------------------------------
static ClassTypeInfo<StateManager>* gapClassTypeInfoArray[StateManager::KU_SIZEOF_CLASS_ARRAY] = { 0 };

// ARTIST 0x82F2FAA0; the CRT thunk registers this same descriptor.
ClassTypeInfo<StateManager> StateManager::sTypeInfo(-1, "StateManager", 0, 0);
namespace
{
    struct StateManagerTypeRegistration
    {
        StateManagerTypeRegistration()
        {
            StateManager::AddToClassTypeInfoArray(StateManager::GetStaticTypeInfo());
        }
    };
    static StateManagerTypeRegistration gStateManagerTypeRegistration;
}

// ---------------------------------------------------------------------------
// StateManager::StateManager()  @ 0x826FAA18
//
// X360 store-for-store (this == r3):
//   *this        = off_820B66E4           ; vtable @ +0          (implicit here)
//   four 16-byte RegisteredContent sub-objects at this+0x30..+0x6F:
//     elem+4 = off_820B3250 ; elem+8 = 0   (vtable + null content, per element)
//   *(this+0x18)=0 ; *(this+0x1C)=0
//   *(this+0x24)=0 ; *(this+0x28)=0
//   *(this+0x04..0x10) = 0.0f (four floats)
//   *(this+0x14) = -1
//   *(this+0x88) = 0 (8 bytes)            ; pool BitArray<4> region
//   *(this+0x70..0x7C) = 3,2,1,0          ; pool free-index queue (descending)
//   *(this+0x80) = 4                      ; pool free count
//
// Reproduced BY NAME: the four floats + meMapState + the four zeroed scalar pairs are
// member-initialised; the four RegisteredContent sub-objects, their vtables, and their
// nulled content pointers are produced by the default construction of the
// mContentPool member (each RegisteredContent's default ctor nulls mpContent and the
// compiler installs its vtable).
//
// FLAG (free-queue seed gap): the X360 ctor ALSO leaves the pool FULL (free queue
// 3,2,1,0 / count 4 / BitArray 0). The shared generic ObjectPool has no constructor
// and its public API cannot externally set the free queue to {3,2,1,0} with count 4,
// so mContentPool is left default-constructed (uninitialised free-queue/count/bitarray)
// -- identical to how the sibling views (CgsStateManagerDtor.cpp,
// BrnEmitterStateManager.cpp) construct this same member. The correct fix is an
// ObjectPool constructor in the containers group (see header FLAG); NOT done here to
// avoid touching shared infra. Until then, a freshly-constructed StateManager's
// content pool must be treated as "not yet seeded" rather than "full".
// ---------------------------------------------------------------------------
StateManager::StateManager()
    : CgsSound::MemBase()
    , mfCurrentTime(0.0f)        // +0x04
    , mfDeltaTime(0.0f)          // +0x08
    , mfTimeStepGame(0.0f)       // +0x0C
    , mfTimeStepSimulation(0.0f) // +0x10
    , meMapState(-1)             // +0x14  (the X360 li r10,-1 ; stw r10,0x14(r3))
    , mpHeadState(0)             // +0x18
    , miNumStates(0)             // +0x1C
    , miStateManId(0)            // +0x20 (left semantically unused until stamped by a leaf)
    , mePrepareState(E_PREPARE_NONE) // +0x24
    , meStatePrepareState(E_STATE_PREPARE_STATE_CREATE) // +0x28
    , mpLogicModule(0)           // +0x2C  (stamped later by CreateStateMan)
    // mContentPool: default-constructed (the four RegisteredContent vtable+null
    // sub-objects). Free-queue/count/bitarray seed gap -- see FLAG above.
{
}

Content* StateManager::GetContent(CgsSound::Playback::Name lName)
{
    // DWARF CgsStateManager.h:495 local liCount. ARTIST 0x826AC9F8 indexes the pool again for
    // the result (a second operator[] call); Name::operator== compares the argument first.
    for (s32 liCount = 0; liCount < KI_NUM_CONTENT_SLOTS; ++liCount)
    {
        if (mContentPool.IsObjectAllocated(liCount) && mContentPool[liCount].mName == lName)
            return &mContentPool[liCount].mContent;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// StateManager::~StateManager()  @ 0x826FAAB8 (the X360 vector deleting destructor)
//
//   stw  off_820B66E4, 0(this)        ; (transient) StateManager vtable
//   addi r3, this, 0x30               ; &mContentPool
//   bl   ObjectPool<RegisteredContent,4,int>::~ObjectPool  ; destruct the pool
//   stw  off_820AA820, 0(this)        ; re-install MemBase base vtable
//   if (flags & 1) <sound allocator>.Free(this)            ; deleting flavour
//
// Destructing mContentPool runs its ~ObjectPool (and therefore each RegisteredContent
// reference drop) -- exactly the X360 sub-object destructor call. The vtable re-installs
// and the conditional allocator-routed free are the compiler's deleting-destructor
// thunk (MSVC re-synthesises them from this virtual destructor + the class's operator
// delete). The sound allocator (off_82FFB954) is not homed in this group, so the host
// toolchain's `delete` stands in for the custom-allocator dispatch.
// ---------------------------------------------------------------------------
StateManager::~StateManager()
{
}

// ARTIST 0x8268D798 and 0x8268D7A8: the virtuals share the canonical descriptor.
ClassTypeInfo<StateManager>* StateManager::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* StateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ARTIST 0x8268D970, DWARF CgsStateManager.cpp:601 CurStateObj / :605 DeletedStateObj: the cursor moves to the
// next state before the one it left is detached and deleted.
bool StateManager::Release()
{
    State* CurStateObj = mpHeadState;
    miNumStates = 0;
    while (CurStateObj)
    {
        State* DeletedStateObj = CurStateObj;
        CurStateObj = CurStateObj->mpNextState;
        DeletedStateObj->Detach();
        delete DeletedStateObj;
    }
    mpHeadState = 0;
    miNumStates = 0;
    meStatePrepareState = E_STATE_PREPARE_STATE_CREATE;
    mePrepareState = E_PREPARE_RELEASED;
    return true;
}

// ---------------------------------------------------------------------------
// ARTIST 0x8268D7B8. The base fallback completes the prepare stage.
bool StateManager::Prepare()
{
    mePrepareState = E_PREPARE_FINISHED;
    return true;
}

// ARTIST 0x8268D7D0. Return the first unattached state, or null.
State* StateManager::GetFreeState(void* /*apvAttachment*/)
{
    for (State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
    {
        if (!lpState->IsAttached())
            return lpState;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// StateManager::PrepareStates(s32, s32, s32)  @ 0x826EAD30
//
// The shared helper every leaf Prepare() calls to advance its owned States (the X360
// signature is PrepareStates(mask, instancesPerState, startState) -> bool). Its body
// walks the State machine (creating/preparing State instances), which cascades into
// CgsSound::Logic::State and the per-state effect graph -- none of which is in this
// view's reconstructed surface.
//
// FLAG (stub): declared so leaf Prepare() overrides (in their own TUs) can name it;
// the real body belongs to the State-machine group (CgsState.*). Returns true as a
// non-cascading placeholder. NOT reconstructed here.
// ---------------------------------------------------------------------------
bool StateManager::PrepareStates(s32 liStateMask,
                                 s32 liInstancesPerState,
                                 s32 liStartState)
{
    bool lbPrepared = true;
    if (meStatePrepareState == E_STATE_PREPARE_STATE_CREATE)
    {
        for (s32 liInstance = 0; liInstance < liInstancesPerState; ++liInstance)
        {
            State* lpState = CreateState(0);
            CGS_ASSERT_AT(lpState != 0, "lpState", CGS_ARTIST_CGSSTATEMANAGER_FILE, 690);
            if (lpState)
                lpState->ForceCreateEffectControls(liStartState);
        }
        meStatePrepareState = E_STATE_PREPARE_STATE_PREPARING;
    }

    for (State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
        lbPrepared = lpState->Prepare(liStateMask, this) && lbPrepared;
    return lbPrepared;
}

void StateManager::UpdateParams(f32 af32GameDt)
{
    if (mePrepareState != E_PREPARE_FINISHED)
        return;
    mfDeltaTime = af32GameDt;
    for (State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
    {
        lpState->mfCurTime = mfCurrentTime;
        lpState->UpdateParams(af32GameDt);
    }
}

void StateManager::ProcessUpdate()
{
    if (mePrepareState != E_PREPARE_FINISHED)
        return;
    for (State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
        lpState->ProcessUpdate();
}

// ---------------------------------------------------------------------------
// StateManager::IsDataLoaded()  @ 0x826C4C60  (console vtable +0x24)
//
//   v1 = mpHeadState; if (!v1) return 1;
//   while (!*(v1+72) || *(v1+56) == 5) { v1 = *(v1+24); if (!v1) return 1; }
//   return 0;
// i.e. false as soon as one ATTACHED state is not yet in E_UPDATE_ATTACHED.
// ---------------------------------------------------------------------------
bool StateManager::IsDataLoaded()
{
    for (const State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
    {
        if (lpState->IsAttached()
            && lpState->meUpdateState.GetCurrent() != State::E_UPDATE_ATTACHED)
        {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// StateManager::GetStateObj(void*)  @ 0x8268D8E8
//
//   v2 = mpHeadState; if (!v2) return 0;
//   while (!*(v2+72) || !(*(*v2+32))(v2, a2)) { v2 = *(v2+24); if (!v2) return 0; }
//   return v2;
// The +32 slot is State::IsAttachedToThis (the leaves override it: VehicleState
// compares the RaceCarState entity id @0x82683D38).
// ---------------------------------------------------------------------------
// DWARF CgsStateManager.cpp:550: a linked-list walk over the manager's states by instance number (PS3 0x830558's
// inlined copy; ARTIST 0x826CACE4..0x826CAD0C), returning null when none matches.
State* StateManager::GetStateObj(s32 liInstance)
{
    for (State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
    {
        if (lpState->GetInstanceID() == liInstance)
            return lpState;
    }
    return 0;
}

State* StateManager::GetStateObj(void* apvAttachment) const
{
    for (State* lpState = mpHeadState; lpState; lpState = lpState->mpNextState)
    {
        if (lpState->IsAttached() && lpState->IsAttachedToThis(apvAttachment))
            return lpState;
    }
    return 0;
}

State* StateManager::CreateState(s32 liStateType)
{
    ClassTypeInfo<State>* lpMatch = 0;
    for (u32 luSlot = 0; luSlot < State::KU_SIZEOF_CLASS_ARRAY; ++luSlot)
    {
        ClassTypeInfo<State>* lpDescriptor = State::GetRegisteredTypeInfo(luSlot);
        if (!lpDescriptor)
            break;
        // PPC @ 0x826A595C loads the descriptor's leading halfword and keeps
        // its low byte.  ObjectID is a native u32, so that is bits 16..23 of
        // the numeric value (for example StreamingState == 0x00060000 -> 6).
        const s32 liDescriptorState = (lpDescriptor->ObjectID >> 16) & 0xFF;
        if (!IsStateAlias(liDescriptorState))
            continue;
        // PPC @ 0x826A5984..0x826A5994: `lhz r10,0(desc) ; lwz r11,0x14(this) ;
        // clrlwi r10,r10,24 ; cmpw r10,r11` -- the EXACT-state test compares the same
        // state byte (bits 16..23) against meMapState, NOT the whole ObjectID. With
        // the whole-ObjectID compare an ALIASED descriptor scanned earlier (e.g.
        // PlayerVehicleState 0x10000, an alias for the AI manager) kept the match
        // over the exact AIVehicleState 0x20000.
        if (!lpMatch || liDescriptorState == meMapState)
            lpMatch = lpDescriptor;
        if ((lpDescriptor->ObjectID & 0xFFFF) == liStateType)
        {
            if (!lpMatch || (lpMatch->ObjectID & 0xFFFF) != liStateType)
                lpMatch = lpDescriptor;
            else
            {
                for (ClassTypeInfo<State>* lpBase = lpDescriptor->baseTypeInfo;
                     lpBase; lpBase = lpBase->baseTypeInfo)
                {
                    if (lpBase == lpMatch)
                    {
                        lpMatch = lpDescriptor;
                        break;
                    }
                }
            }
        }
    }
    CGS_ASSERT_AT(lpMatch != 0, "Failed to find State Object", CGS_ARTIST_CGSSTATEMANAGER_FILE, 374);
    if (!lpMatch)
        return 0;
    State* lpState = lpMatch->CreateObject(0);
    if (!lpState)
        return 0;
    lpState->mpStateManager = this;
    lpState->miInstNum = miNumStates;
    lpState->meMapState = meMapState;
    lpState->miStateInstType = liStateType;
    lpState->mpLogicModule = GetLogicModule();
    if (!mpHeadState)
        mpHeadState = lpState;
    else
    {
        State* lpTail = mpHeadState;
        while (lpTail->mpNextState)
            lpTail = lpTail->mpNextState;
        lpState->mpPrevState = lpTail;
        lpTail->mpNextState = lpState;
    }
    ++miNumStates;
    return lpState;
}

// @ 0x826A5460 (604 B): the registry search is this function's own body; ARTIST calls it out of line
// from State::NewSFXObj / NewSFXCtrl (0x826C4640) rather than inlining a shared helper.
EffectBase* StateManager::CreateEffectObject(s32 liInstanceId, s32 liEffectId)
{
    ClassTypeInfo<EffectObject>* lpMatch = 0;
    for (u32 luSlot = 0; luSlot < EffectObject::KU_SIZEOF_CLASS_ARRAY; ++luSlot)
    {
        ClassTypeInfo<EffectObject>* lpDescriptor = EffectObject::GetRegisteredTypeInfo(luSlot);
        if (!lpDescriptor)
            break;
        if (((lpDescriptor->ObjectID >> 4) & 0x7F) != liEffectId)
            continue;
        const s32 liDescriptorState = (lpDescriptor->ObjectID >> 16) & 0xFF;
        if (IsStateAlias(liDescriptorState) && !lpMatch)
            lpMatch = lpDescriptor;
        if (liDescriptorState == GetStateType())
        {
            if (!lpMatch || ((lpMatch->ObjectID >> 16) & 0xFF) != liDescriptorState)
                lpMatch = lpDescriptor;
            else
            {
                for (ClassTypeInfo<EffectObject>* lpBase = lpDescriptor->baseTypeInfo;
                     lpBase; lpBase = lpBase->baseTypeInfo)
                {
                    if (lpBase == lpMatch)
                    {
                        lpMatch = lpDescriptor;
                        break;
                    }
                }
            }
        }
    }
    CGS_ASSERT_AT(lpMatch != 0, "Failed to find Effect Object", CGS_ARTIST_CGSSTATEMANAGER_FILE, 224);
    if (!lpMatch)
        return 0;
    EffectObject* lpEffect = lpMatch->CreateObject(0);
    if (lpEffect)
        lpEffect->SetId(16 * ((((32 * GetStateType()) | liInstanceId) << 7) | liEffectId));
    return lpEffect;
}

// @ 0x826A56C0 (604 B): the registry search is this function's own body; ARTIST calls it out of line
// from State::NewSFXObj / NewSFXCtrl (0x826C4640) rather than inlining a shared helper.
EffectBase* StateManager::CreateEffectControl(s32 liInstanceId, s32 liEffectId)
{
    ClassTypeInfo<EffectControl>* lpMatch = 0;
    for (u32 luSlot = 0; luSlot < EffectControl::KU_SIZEOF_CLASS_ARRAY; ++luSlot)
    {
        ClassTypeInfo<EffectControl>* lpDescriptor = EffectControl::GetRegisteredTypeInfo(luSlot);
        if (!lpDescriptor)
            break;
        if (((lpDescriptor->ObjectID >> 4) & 0x7F) != liEffectId)
            continue;
        const s32 liDescriptorState = (lpDescriptor->ObjectID >> 16) & 0xFF;
        if (IsStateAlias(liDescriptorState) && !lpMatch)
            lpMatch = lpDescriptor;
        if (liDescriptorState == GetStateType())
        {
            if (!lpMatch || ((lpMatch->ObjectID >> 16) & 0xFF) != liDescriptorState)
                lpMatch = lpDescriptor;
            else
            {
                for (ClassTypeInfo<EffectControl>* lpBase = lpDescriptor->baseTypeInfo;
                     lpBase; lpBase = lpBase->baseTypeInfo)
                {
                    if (lpBase == lpMatch)
                    {
                        lpMatch = lpDescriptor;
                        break;
                    }
                }
            }
        }
    }
    CGS_ASSERT_AT(lpMatch != 0, "Failed to find Effect Object", CGS_ARTIST_CGSSTATEMANAGER_FILE, 306);
    if (!lpMatch)
        return 0;
    EffectControl* lpEffect = lpMatch->CreateObject(0);
    if (lpEffect)
        lpEffect->SetId(16 * ((((32 * GetStateType()) | liInstanceId) << 7) | liEffectId));
    return lpEffect;
}

// ---------------------------------------------------------------------------
// StateManager::CreateStateMan(u32 liStateManId, Module* apModule)  @ 0x826A5B60
//
// The factory CreateStateManagers (0x826AFEF8) calls per index i=0..8. The X360 body:
//   walk the registered ClassTypeInfo array dword_82FFBC58 (up to dword_82FFBC98);
//   for each non-null descriptor whose descriptor->ObjectID == liStateManId, remember
//   it (asserting "There are two StateManagers registered to the same ID."
//   CgsStateManager.cpp:436 if a second match is found);
//   if a descriptor matched:
//       result = descriptor->createObject(0);   // new <LeafManagerType>
//       result->mpLogicModule (+0x2C) = apModule;
//       result->meMapState    (+0x14) = descriptor->ObjectID;
//   return result;   // null when no descriptor matched
//
// X360 store-for-store (a1 == liStateManId, a2 == apModule):
//   v4 = 0;                              ; the matched descriptor (null until found)
//   v6 = &dword_82FFBC58; v5 = 0;        ; scan cursor + slot index
//   do {
//       if ( !*v6 ) break;               ; first null slot ends the scan
//       if ( dword_82FFBC58[v5]->ObjectID == a1 ) {   ; **first dword of descriptor == ObjectID
//           if ( v4 ) <assert "There are two StateManagers registered to the same ID."  // :436>
//           else      v4 = dword_82FFBC58[v5];
//       }
//       ++v6; ++v5;
//   } while ( v6 < &dword_82FFBC98 );    ; bound == base + 16 slots
//   result = 0;
//   if ( v4 ) {
//       result = v4->createObject(0);    ; v4[3] == ClassTypeInfo::createObject
//       *(result+44) = a2;               ; mpLogicModule (+0x2C) = apModule
//       *(result+20) = v4->ObjectID;     ; meMapState   (+0x14) = descriptor->ObjectID (v10 = *v4)
//   }
//   return result;
//
// The registry (gapClassTypeInfoArray) is the single shared file-scope array above
// (X360 dword_82FFBC58). The descriptor's first member is ObjectID, so the X360's
// `*v4` (== v10, stored to +0x14) is descriptor->ObjectID, matched against the index.
// meMapState (+0x14) and mpLogicModule (+0x2C) are reached BY NAME on the new manager
// (this static member of StateManager may touch its protected fields). createObject is
// invoked through the descriptor's stored StateManager*(*)(u32) hook with arg 0,
// exactly as the factory CreateStateManagers (0x826AFEF8) calls CreateStateMan(i,this).
//
// SAFE NO-OP when the registry is empty (the 8 leaf manager TUs out of the build):
// the scan hits a null slot immediately (or matches nothing), v4 stays null, and the
// function returns null -- precisely the guard CreateStateManagers (`if (result)`)
// relies on, so boot's CreateStateManagers/PrepareStateManagersOnBoot run as no-ops.
//
// FLAG (createObject allocator gate -- inherited, not introduced here): each leaf's
// createObject currently allocates via the host `new` rather than the sound allocator
// (off_82FFB954), since CgsSound::MemBase::operator new is not yet homed (see each
// leaf's CreateObject FLAG). The factory dispatch itself is faithful; the allocation
// flavour the descriptor's hook uses is the leaf's concern.
// ---------------------------------------------------------------------------
StateManager* StateManager::CreateStateMan(u32 liStateManId, Module* apModule)
{
    ClassTypeInfo<StateManager>* lpMatch = 0;

    // Scan the shared registry for the descriptor whose ObjectID == liStateManId.
    // The X360 stops at the first null slot (the registry is densely packed from the
    // front by AddToClassTypeInfoArray) and never reads past KU_SIZEOF_CLASS_ARRAY.
    for (u32 luSlot = 0; luSlot < KU_SIZEOF_CLASS_ARRAY; ++luSlot)
    {
        ClassTypeInfo<StateManager>* lpDescriptor = gapClassTypeInfoArray[luSlot];
        if (lpDescriptor == 0)
        {
            break;
        }
        if (static_cast<u32>(lpDescriptor->ObjectID) == liStateManId)
        {
            // A second match for the same id is the "two StateManagers registered to
            // the same ID" programmer error the X360 asserts (CgsStateManager.cpp:436).
            CGS_ASSERT_STREAM_AT(lpMatch == 0,
                "There are two StateManagers registered to the same ID.", CGS_ARTIST_CGSSTATEMANAGER_FILE, 436);
            if (lpMatch == 0)
            {
                lpMatch = lpDescriptor;
            }
        }
    }

    if (lpMatch == 0)
    {
        return 0;   // no descriptor for this id -> null (the caller guards `if (result)`)
    }

    // Construct the leaf via its registered factory hook, then stamp the two fields the
    // X360 sets on the fresh manager.
    StateManager* lpManager = lpMatch->createObject(0);
    if (lpManager != 0)
    {
        lpManager->mpLogicModule = apModule;          // +0x2C (X360 *(result+44) = a2)
        lpManager->meMapState    = lpMatch->ObjectID; // +0x14 (X360 *(result+20) = descriptor->ObjectID)
    }
    return lpManager;
}

// ---------------------------------------------------------------------------
// StateManager::AddToClassTypeInfoArray  @ 0x8268DFE8  (static array dword_82FFBC58)
//
// Identical RTTI-registration routine to State::AddToClassTypeInfoArray
// (@ 0x8268DF08), here templated on CgsSound::Logic::StateManager and over a
// separate per-class static array. Scans the array for the first NULL slot, capped
// at the class-array size (loop bound 0x10 == KU_SIZEOF_CLASS_ARRAY); stores the
// descriptor on finding a free slot, otherwise falls through without storing. The
// "Too Many Class registations" assert (CgsStateManager.h:363) only fires once the
// (16-bit) slot counter reaches 4*KU (0x40), which the bounded loop never reaches.
// Reproduced generically by array NAME; no raw-offset cast.
// ---------------------------------------------------------------------------
ClassTypeInfo<StateManager>* StateManager::AddToClassTypeInfoArray(ClassTypeInfo<StateManager>* apTypeInfo)
{
    // The single shared registry (X360 dword_82FFBC58) defined at file scope above;
    // CreateStateMan scans the SAME array.
    // Scan for the first empty slot, capped at the class-array size (0x10).
    u32 lu32Index = 0;
    for (lu32Index = 0; lu32Index < KU_SIZEOF_CLASS_ARRAY; ++lu32Index)
    {
        if (gapClassTypeInfoArray[lu32Index] == 0)
        {
            gapClassTypeInfoArray[lu32Index] = apTypeInfo;
            return apTypeInfo;
        }
    }

    // No empty slot within the cap; the X360 only asserts once the (16-bit) counter
    // reaches 4*KU (0x40). The bounded loop stops at KU, so the predicate holds and
    // no assert fires.
    CGS_ASSERT(lu32Index < (4u * KU_SIZEOF_CLASS_ARRAY),
               "Too Many Class registations. Increase KU_SIZEOF_CLASS_ARRAY");
    return apTypeInfo;
}

// ---------------------------------------------------------------------------
// StateManager::GetStaticTypeInfo()  @ 0x8268D798  -> &unk_82F2FAA0 ("StateManager")
//   The X360 body returns the address of StateManager's static ClassTypeInfo
//   descriptor (lis/addi unk_82F2FAA0; blr). The sibling StateManager::GetTypeName
//   @0x8268D7A8 reads the same descriptor's typeName ("StateManager") from +4.
//   ARTIST 0x82C65C10 registers the preinitialized descriptor during CRT startup.
// ---------------------------------------------------------------------------
ClassTypeInfo<StateManager>* StateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

} // namespace Logic
} // namespace CgsSound
