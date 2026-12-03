#include "GameSource/Sound/Module/LogicModule/BrnEmitterState.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT


// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_EMITTERSTATE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/World/BrnEmitterState.cpp"

// =============================================================================
// BrnSound::Logic::World::EmitterState -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnEmitterState.h for the
// inheritance rationale. Mirrors the committed sibling
// BrnSound::Logic::GlobalState::~GlobalState (@ 0x826D2250,
// GameSource/Sound/Global/BrnGlobalState.cpp) 1:1.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace World
{

namespace
{
// Position-match tolerance splatted into IsAttachedToThis's per-lane compare. The
// X360 loads it as a single float from rodata @0x820AA0E0 (lvlx + vspltw128 lane 0):
// 0x37800000 = 1.52587890625e-05f = 2^-16 (tools/re/x360rd.py 0x820AA0E0), rwmath's
// SMALL_FLOAT -- the rw::math::vpu::IsSimilar tolerance CgsCamera.cpp and
// BrnRacingLineGenerator.cpp cite at their own copies of 0x37800000. (FX-EMITTER
// 2026-09-24: was an invented 0.01f placeholder, 655x the console tolerance.)
const f32 KF_ATTACH_POSITION_EPSILON = 1.52587890625e-05f;   // @0x820AA0E0 = 0x37800000 (2^-16)
} // namespace

// ---------------------------------------------------------------------------
// ~EmitterState  @ 0x826D1F70  (scalar deleting destructor)
//
//   stw  off_820AE1F4, 0(this)               ; install EmitterState's own vtable
//   bl   CgsSound::Logic::State::DestroyEffects   ; (this in r3) tear down effects
//   stw  off_820AA820, 0(this)               ; re-install the MemBase base vtable
//   if (flags & 1)                           ; deleting flavour
//       <sound allocator>.Free(this)         ; via off_82FFB954, vtable slot +0x14
//
// The single observable source-level side effect is the DestroyEffects() call on
// the State base (reused BY NAME, un-homed body). The two vtable installs and the
// conditional allocator-routed free are the compiler-synthesised parts of MSVC's
// deleting-destructor thunk, re-emitted here from this virtual destructor + the
// class's operator delete; off_82FFB954 (the sound allocator) is not homed in
// this group, so the host toolchain's `delete` stands in for the custom-allocator
// dispatch.
//
// FLAG: State::DestroyEffects() is declaration-only in BrnState.h (its own body is
// a separate un-homed sound-logic recon slice). It is called BY NAME here to match
// the X360 `bl` exactly; no body is fabricated for it.
// ---------------------------------------------------------------------------
// The body is empty: ~State (CgsState.cpp) stores State's vftable and calls DestroyEffects once
// (every State-derived scalar deleting destructor in ARTIST makes exactly that one call, e.g.
// GlobalState 0x826D2278 after storing 0x820AE1F4, State's vftable).
EmitterState::~EmitterState()
{
}

// ARTIST 0x82F2F83C.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State> EmitterState::sTypeInfo(0x70000, "EmitterState", &BrnState::sTypeInfo, &EmitterState::CreateObject);

// ARTIST 0x82686798 reads the descriptor type name at +4.
const char* EmitterState::GetTypeName() const
{
    return sTypeInfo.typeName;
}

CgsSound::Logic::State* EmitterState::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) EmitterState();
    else
        return new (sTypeInfo.typeName, true) EmitterState();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State>*
EmitterState::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State>*
EmitterState::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ---------------------------------------------------------------------------
// Attach  @ 0x826D2010
//
//   cmplwi cr6, r4, 0                       ; if (lpvAttachment == 0)
//   bne    cr6, <store>
//   bl     BeginAssert/FireAssert("lpvAttachment",...)/EndAssert
//   li     r11, 0x60
//   lvx128 v0, r0, r30                      ; v0 = *(StaticSoundEntity*)lpvAttachment (16B)
//   stvx128 v0, r31, r11                    ; mEntity (this+0x60) = v0        (inlined SetSoundEntity)
//   mr     r3, r31 ; li r4, 0
//   bl     CgsSound::Logic::State::Attach   ; State::Attach(this, NULL)
//
// Null-asserts the attachment, copies the incoming 16-byte StaticSoundEntity into
// mEntity (the DWARF-attested SetSoundEntity, inlined here as one 128-bit move),
// then chains to the base State::Attach -- note the X360 passes r4 = 0, so the base
// is called with a NULL attachment (the entity is recorded in mEntity, not handed
// to the base). State::Attach is reused BY NAME (declaration-only base member, same
// idiom as the committed sibling TrafficState::Attach @0x826CB270). CGS_ASSERT folds
// the Begin/Fire/End sequence; the baked d:\p4 file/line is dropped.
// ---------------------------------------------------------------------------
void EmitterState::Attach(void* lpvAttachment)
{
    CGS_ASSERT_AT(lpvAttachment != 0, "lpvAttachment", BRN_EMITTERSTATE_CPP_FILE, 73);
    SetSoundEntity(*static_cast<const BrnSound::World::StaticSoundEntity*>(lpvAttachment));
    State::Attach(0);
}

void EmitterState::UpdateParams(f32 lfDeltaTime)
{
    CgsSound::Logic::State::UpdateParams(lfDeltaTime);
}

// ---------------------------------------------------------------------------
// IsAttachedToThis  @ 0x826BADA0 (DWARF BrnEmitterState.cpp:112; local lpEntity :117)
//
// Is the (position, type) of the passed StaticSoundEntity the one this state is attached to? The
// position compare is rwmath's IsSimilar(Vector3, Vector3, VecFloat) (DWARF lists IsSimilar, GetPos and
// VecFloat::VecFloat) with the 2^-16 tolerance read from 0x820AA0E0 (lvlx + vspltw128); the type is the
// packed w's high half (StaticSoundEntity::GetType, which re-reads the float lane as bits through
// the stack: lfs/stfs/lwz/srwi at 0x826BAE6C..0x826BAEA8). Both GetSoundEntity() reads assert
// IsAttached() (BrnEmitterState.h:157, the two 0x9D asserts); the first assert, at cpp:116, names
// the unity path. The nested `if` with explicit returns is the form whose epilogue shares ARTIST's
// single `li r3,0` between the failed position test and the failed type test.
// ---------------------------------------------------------------------------
bool EmitterState::IsAttachedToThis(void* lpvTestAttachment)
{
    CGS_ASSERT_AT(lpvTestAttachment != 0, "lpvTestAttachment", BRN_EMITTERSTATE_CPP_FILE, 116);
    const BrnSound::World::StaticSoundEntity* lpEntity =
        static_cast<const BrnSound::World::StaticSoundEntity*>(lpvTestAttachment);   // DWARF cpp:117

    if (rw::math::vpu::IsSimilar(lpEntity->GetPos(), GetSoundEntity().GetPos(),
                                 rw::math::vpu::VecFloat(KF_ATTACH_POSITION_EPSILON)))
    {
        if (lpEntity->GetType() == GetSoundEntity().GetType())
        {
            return true;
        }
    }
    return false;
}

} // namespace World
} // namespace Logic
} // namespace BrnSound
