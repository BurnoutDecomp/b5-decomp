#include "GameSource/Sound/Module/LogicModule/Brn3DEffectControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"

// =============================================================================
// BrnSound::Logic::Brn3DEffectControl — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See Brn3DEffectControl.h for the
// minimal-owning-slice rationale and the X360-32-bit-vs-host-64-bit offset note.
//
// This TU's recon'd function set is exactly two entries (from the postmortem):
//   Brn3DEffectControl::Brn3DEffectControl            @ 0x826AF7F0
//   Brn3DEffectControl::`scalar deleting destructor'  @ 0x826C85F8
//
// The constructor is bodied INLINE in the header (it only constructs the single
// HOMED member, mEngineDataAtrib; the rest of its stores hit the DEFERRED
// Cgs3dEffectControl transform/emitter surface — see the FLAG there). The scalar
// deleting destructor is bodied here.
// =============================================================================

namespace BrnSound
{
namespace Logic
{

// ARTIST 0x82F2E81C: {0xFFFFFFFF, "Brn3DEffectControl", Cgs3dEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> Brn3DEffectControl::sTypeInfo(
    -1, "Brn3DEffectControl", &CgsSound::Logic::Cgs3dEffectControl::sTypeInfo, &Brn3DEffectControl::CreateObject);

CgsSound::Logic::EffectControl* Brn3DEffectControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) Brn3DEffectControl();
    else
        return new (sTypeInfo.typeName, true) Brn3DEffectControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Brn3DEffectControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Brn3DEffectControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* Brn3DEffectControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

Brn3DEffectControl::Brn3DEffectControl()
    : CgsSound::Logic::Cgs3dEffectControl()
    , mEngineDataAtrib(0, 0)
{
}

bool Brn3DEffectControl::Prepare(CgsSound::Logic::State* apState)
{
    if (!CgsSound::Logic::EffectBase::Prepare(apState))
        return false;

    // ARTIST 0x826968B0..0x826968BC expands DrawSphere::Construct into the member.
    mDrawSphere.Construct();
    BrnSound::Module::SoundLogicModule* lSoundLogic =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    mEngineDataAtrib.ChangeWithDefault(lSoundLogic->GetGlobalData().mGlobalEngineData());
    return true;
}

void Brn3DEffectControl::UpdateParams(f32 lf32TimeStep)
{
    CgsSound::Logic::Cgs3dEffectControl::UpdateParams(lf32TimeStep);
    // DWARF locals lDebugInterface (BrnEffectControl.cpp:115), lDebugRender (:116) and lDrawPos (:119), calls
    // operator+<VectorAxisY>, Vector3::SetY and DebugManager::ThreadSafeRelease (the DebugInterface release at
    // 0x826FB798). ARTIST 0x826FB6DC..0x826FB79C: while the sphere is still visible (0xC8 >= 0.0, 0x82001CC0) a sphere
    // of mfRadius is drawn at the emitter position raised by mfHeightOffset in the colour word 0xFF00FFA0 (as
    // AIVehicleStateManager's closest-car sphere, ARTIST 0x826CA898), and its debug string, when set, is written at the
    // same point at scale 16.0 (0x82004000) in white (-1).
    if (mDrawSphere.mfDurationVisible >= 0.0f)
    {
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();
        rw::math::vpu::Vector3 lDrawPos = mEmitterPosition.GetCurrent();
        lDrawPos.SetY(lDrawPos.GetY() + mDrawSphere.mfHeightOffset);
        lDebugRender.DrawSphere(lDrawPos, mDrawSphere.mfRadius, rw::RGBA(0xA0, 0xFF, 0x00, 0xFF));
        if (mDrawSphere.mpDebugString != 0)
            // The text scale, 16.0 at 0x82004000.
            lDebugRender.DrawText(lDrawPos, mDrawSphere.mpDebugString, 16.0f, rw::RGBA(0xFF, 0xFF, 0xFF, 0xFF));
    }
    mDrawSphere.mfDurationVisible -= lf32TimeStep;
}

void Brn3DEffectControl::Notify(const CgsSound::Io::MessageHeader* apMessageHeader)
{
    // ARTIST 0x82682C68 reads the event id straight away: no null test of the header.
    if (apMessageHeader->GetEventId() == 1)
    {
        mDrawSphere =
            static_cast<const CgsSound::Io::Message<DrawSphere>*>(apMessageHeader)->mData;
    }
}

// ---------------------------------------------------------------------------
// Brn3DEffectControl::`scalar deleting destructor'  @ 0x826C85F8
//
//   addi r3, r31, 0xB0
//   bl   Attrib::Instance::~Instance        ; mEngineDataAtrib teardown (+0xB0)
//   li   r9, 3 ; stw r9, 0x24(r31)          ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  off_820AA820, 0(r31)               ; vptr -> final base sub-object vtable
//   stb  0, 0x2D(r31)                        ; (un-homed byte flag) = 0
//   stw  0, 0x20(r31)                        ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { ... deallocate via off_82FFB954 (the MemBase allocator) }
//   return this
//
// The leading addi+bl is the mEngineDataAtrib (Attrib::Instance) destructor at
// this+0xB0; in reconstructed C++ that teardown is produced by the member's own
// destructor in the destructor chain, so the BODY here is the observable
// EffectBase member teardown that maps to committed NAMED members. The vptr store
// (off_820AA820) is the compiler-emitted base sub-object devirtualization, emitted
// implicitly by the destructor chain.
//
// Store ORDER mirrors the asm: meDetachState (+0x24) first, then meAttachState
// (+0x20). (Single-inheritance chain here, so the EffectBase members sit 4 bytes
// earlier than in the IResourceRequester-bearing BrnEffectControl sibling; the
// by-NAME mapping is identical.)
//
// FLAG: the X360 `stb 0, 0x2D(r31)` clears a byte flag that has NO homed member in
// the minimal Cgs3dEffectControl chain (the resources-ready flag lives on the
// DEFERRED control surface, not on this owning slice); it is NOT fabricated here.
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to free
// the object; that allocator is not homed here, so operator-delete dispatch is left
// to the host toolchain (the `delete` half of the X360 scalar deleting destructor)
// rather than reproducing the raw allocator vtable call (same treatment as the
// BrnEffectControl / BrnEffectObject sibling homes).
// ---------------------------------------------------------------------------
// (~Brn3DEffectControl is implicit: see the header.)

} // namespace Logic
} // namespace BrnSound
