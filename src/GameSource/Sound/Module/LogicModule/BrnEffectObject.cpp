#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"  // the concrete module (GetResourceRegistrar dispatch)
#include "GameSource/AttribSys/Generated/classes/sampletags.h"

// =============================================================================
// BrnSound::Logic::BrnEffectObject — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnEffectObject.h for the
// dual-base layout rationale and the X360-32-bit-vs-host-64-bit offset note.
// =============================================================================

namespace BrnSound
{
namespace Logic
{

void BrnEffectObject::SampleTag::Construct()
{
    mfVolume = 0.0f;
    miSampleIndex = 0;
}

// ARTIST 0x82F2E7FC: {0xFFFFFFFF, "BrnEffectObject", EffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> BrnEffectObject::sTypeInfo(
    -1, "BrnEffectObject", &CgsSound::Logic::EffectObject::sTypeInfo, &BrnEffectObject::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* BrnEffectObject::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* BrnEffectObject::GetTypeInfo() const
{
    return &sTypeInfo;
}

CgsSound::Logic::EffectObject* BrnEffectObject::CreateObject(u32 luFlavour)
{
    if (luFlavour == 0)
        return new (sTypeInfo.typeName, false) BrnEffectObject(); // ARTIST 0x826AF570
    else
        return new (sTypeInfo.typeName, true) BrnEffectObject();
}

// ARTIST 0x82C61B68 registers descriptor 0x82F2E7FC.

// ---------------------------------------------------------------------------
// GetTypeName  @ 0x82682BF8
//
//   lis   r11, off_82F2E800@ha
//   addi  r11, r11, off_82F2E800@l
//   lwz   r3,  (off_82F2E800)(r11)   ; r3 = "BrnEffectObject"
//   blr
//
// Returns the per-class RTTI type name. The X360 loads a pointer to the static
// string literal "BrnEffectObject" (the rodata at off_82F2E800 holds the
// address of that C string).
// ---------------------------------------------------------------------------
const char* BrnEffectObject::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// GetResourceRegistrar  @ 0x82696850
//
//   lwz   r11, 0x2C(r3)        ; r11 = this->mpLogicModule
//   addi  r3,  r11, 0x4C90     ; r3  = &module->mResourceRegistrar's requester
//   lwz   r11, 0(r3)           ; r11 = vptr
//   lwz   r11, 4(r11)          ; slot 1
//   mtctr r11 ; bctr           ; tail-call GetResourceRegistrar() on it
//
// The owning SoundLogicModule embeds the BrnSound::Logic::ResourceRegistrar at
// byte +0x4C90 (DWARF: SoundLogicModule::mResourceRegistrar). The X360 tail-calls
// that sub-object's IResourceRequester virtual slot 1 (GetResourceRegistrar),
// which returns the module's registrar. We reproduce that semantically by routing
// through the module's IResourceRequester interface.
//
// FORM: the call goes through DWARF's header member GetBrnLogicModule() (BrnEffectObject.h:125 / BrnStateManager.cpp:68, both
// listed in the _compile dump's call list), whose result is the SoundLogicModule*; its virtual GetResourceRegistrar is the
// IResourceRequester slot, so the derived->interface conversion is the console's `addi r3,r11,0x4C90` and the vptr is read
// from that adjusted pointer (`lwz r11,0(r3)`). Calling through a local pointer folds the adjustment into the load (83.3).
// ---------------------------------------------------------------------------
ResourceRegistrar& BrnEffectObject::GetResourceRegistrar()
{
    return GetBrnLogicModule()->GetResourceRegistrar();
}

// ARTIST @ 0x82696660. Resolve one tagged splice range, select from it using
// the caller's round-robin/random value, and return the authored gain.
// DWARF BrnEffectObject.h:210..:213 (header-inline there; ARTIST keeps this copy): the locals are lSampleTags,
// li16IndexStart and li16IndexEnd, the module comes through GetBrnLogicModule() (no null test, ARTIST 0x8269666C
// calls GetSampleTags straight on the loaded pointer) and the body holds no assert.
bool BrnEffectObject::GetSampleTag(u32 leSampleTag, u32 lu32TagIndex, u32 lu32RoundRobin,
                                   SampleTag& lTag) const
{
    const Attrib::Gen::sampletags lSampleTags(   // :210
        GetBrnLogicModule()->GetSampleTags(static_cast<EeSampleTags>(leSampleTag)), 0);
    const s16 li16IndexStart = lSampleTags.FirstIndices(lu32TagIndex);   // :212
    const s16 li16IndexEnd = lSampleTags.LastIndices(lu32TagIndex);      // :213
    if (li16IndexStart < 0 || li16IndexEnd < 0)
        return false;

    lTag.miSampleIndex = static_cast<s16>(li16IndexStart + (lu32RoundRobin % (li16IndexEnd - li16IndexStart + 1)));
    lTag.mfVolume = lSampleTags.Volumes(lu32TagIndex);
    return true;
}

// ---------------------------------------------------------------------------
// ~BrnEffectObject  @ 0x826AF4C8  (the X360 `vector deleting destructor`)
//
//   stw  off_820AE9BC, 0(r31)     ; primary vptr (EffectObject path)
//   stw  off_820AE988, 4(r31)     ; (transient) base-class IResourceRequester vptr
//   li   r7, 3 ; stw r7, 0x28(r31) ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  off_820AA820, 4(r31)     ; final IResourceRequester sub-object vptr
//   stb  0, 0x31(r31)             ; mbHasLoadedData = false
//   stw  0, 0x24(r31)             ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { ... deallocate via off_82FFB954 (the MemBase allocator) }
//   return this
//
// The leading vptr stores are the compiler-emitted devirtualization of the
// destructor base sub-objects; in reconstructed C++ they are produced implicitly
// by the destructor chain, so the BODY here is the observable member teardown.
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to
// free the object; that allocator is not homed here, so operator-delete dispatch
// is left to the host toolchain (the `delete` half of the X360 vector deleting
// destructor) rather than reproducing the raw allocator vtable call.
// ---------------------------------------------------------------------------
BrnEffectObject::~BrnEffectObject()
{
    // DWARF BrnEffectObject.cpp:55; the state reset is ~EffectBase's (CgsEffectBase.cpp:80).
}

// ---------------------------------------------------------------------------
// `vector deleting destructor' adjustor{4}  @ 0x826967E0
//
//   addi r3, r3, -4
//   b    ~BrnEffectObject (vector deleting destructor)
//
// The IResourceRequester sub-object lives at this+4; a delete through an
// IResourceRequester* enters here, recovers the primary BrnEffectObject `this`
// (this - 4), and forwards to the real destructor. In reconstructed C++ this
// thunk is generated by the compiler from the multiple-inheritance vtable
// layout (the destructor declared in the header is virtual and reached through
// the IResourceRequester base), so no hand-written body is emitted.
// FLAG: thunk reproduced structurally by the dual-base declaration in the
// header; not a hand-bodied function.
// ---------------------------------------------------------------------------

} // namespace Logic
} // namespace BrnSound
