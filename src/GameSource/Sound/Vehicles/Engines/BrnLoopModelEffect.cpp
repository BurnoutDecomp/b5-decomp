#include "GameSource/Sound/Vehicles/Engines/BrnLoopModelEffect.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path (string 0x820AC4B8).
#define BRN_LOOPMODELEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnLoopModelEffect.cpp"

// =============================================================================
// BrnSound::Vehicles::Engines::LoopModelEffect — out-of-line deleting-destructor
// body.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnLoopModelEffect.h for the
// inheritance rationale and the X360-32-bit-vs-host-64-bit offset note.
//
// ~LoopModelEffect  @ 0x826AFBA0  (the X360 `scalar deleting destructor')
//   stw  &off_820AE9BC, 0(this)        ; primary vptr settle
//   stw  &off_820AE988, 4(this)        ; IResourceRequester sub-object vptr (intermediate)
//   stw  3,            0x28(this)      ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  &off_820AA820, 4(this)        ; IResourceRequester sub-object vptr (final settle)
//   stb  0,            0x31(this)      ; mbResourcesReady = false
//   stw  0,            0x24(this)      ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { deallocate via off_82FFB954 (the global sound allocator) }
//   return this
//
// The dual-vptr settle and the attach/detach/resources-ready member clears are the
// inherited BrnEffectObject teardown the compiler emits; this leaf destructor body
// adds nothing of its own.
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to free
// the object; that allocator is not homed here, so operator-delete dispatch is left
// to the host toolchain (the `delete` half of the X360 deleting destructor) rather
// than reproducing the raw allocator vtable call.
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// ARTIST 0x82F2F618: {0x10020, "LoopModelEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> LoopModelEffect::sTypeInfo(
    0x10020, "LoopModelEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &LoopModelEffect::CreateObject);

CgsSound::Logic::EffectObject* LoopModelEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) LoopModelEffect();
    else
        return new (sTypeInfo.typeName, true) LoopModelEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* LoopModelEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* LoopModelEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* LoopModelEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// PS3 BrnLoopModelEffect.cpp:70..:81; ARTIST 0x82685100: the engine control sits in slot 0 (effect id 4); every other slot
// is -1.
s32 LoopModelEffect::GetController(s32 aiSlot)
{
    switch (aiSlot)
    {
    case 0:
        return 4;
    default:
        return -1;
    }
}

// PS3 BrnLoopModelEffect.cpp:96..:110 (:98 the switch, :102 the store, :106 the streamed failure); ARTIST 0x82685118.
// The engine-control case has no break, so ARTIST runs the failure arm after the store as well (the compare falls
// into BeginAssert at 0x82685140 on both paths).
void LoopModelEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    switch (apController->GetEffectID())
    {
    case 4:
        mpControl = static_cast<EngineControl*>(apController);
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                           BRN_LOOPMODELEFFECT_CPP_FILE, 106);
        break;
    }
}

LoopModelEffect::~LoopModelEffect()
{
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
