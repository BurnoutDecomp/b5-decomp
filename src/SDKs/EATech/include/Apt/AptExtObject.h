#pragma once

// ===========================================================================
// EATech Apt (ActionScript / Flash player) -- AptExtObject.
//
// The base for native "extension" objects the apt VM exposes to ActionScript:
// a garbage-collected AptValue that owns a native hash of members and forwards
// ActionScript variable get/set onto a bound apt context value. Burnout's
// CgsGui::ObjectController derives from it (DecFIGS DWARF:
// CgsAptObjectController.h:37 -> `struct ObjectController : public AptExtObject`).
//
// SHAPE verbatim from the LegacySrc reference
// for the type layout and
// the member/method names; this is the minimal owning home for the surface the
// X360 ARTIST build's CgsAptObjectController / CgsAptAnimator translation units
// reach through:
//   - operator new(size_t)                    (Animator::Construct allocates one)
//   - AptExtObject(int32_t iNumMembers)        (its construction)
//   - static GetVariable(context, key)         (ObjectController::GetObjectValue)
//   - static SetVariable(context, key, value)  (ObjectController::SetObjectVariableBoolean)
//   - virtual GetName()                        (ObjectController overrides it)
//
// The reference declares GetName()/Initialize() as pure virtuals; here they are given
// trivial default bodies so this minimal base is concrete (the real per-extension
// overrides live in their own classes). The large remainder of the reference class is
// left out as an honest minimal owning header rather than fabricated.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include <cstddef>   // size_t
#include "SDKs/EATech/include/Apt/AptExport.h"
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"   // AptValueGC base, AptValue, AptNativeString
#include "SDKs/EATech/include/Apt/AptDefine.h"           // gpGCPoolManager (operator delete below)
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"       // AptValueGC_PoolManager::DeallocateAptValueGC

struct AptNativeHash;      // SDKs/EATech/include/Apt/AptNativeHash.h (held by pointer only)
class  AptNativeFunction;  // SDKs/EATech/include/Apt/AptNativeFunction.h
struct AptObject;          // SDKs/EATech/include/Apt/AptObject.h

// The native-callback pointer type the apt VM wraps in an
// AptNativeFunction. Defined as `void*` in AptNativeFunction.h; forward-typedef'd
// here so CreateNewAptFunction/SetFunction can take it without pulling that header.
typedef void* AptExtFunctionPtr;

class AptExtObject : public AptValueGC
{
public:
    static void* operator new(size_t size);
    // ARTIST emits this 20-byte body once, at 0x824ED540, inside the Gui unit's range (beside
    // ObjectController's code at 0x824ED558), and ObjectController's deleting destructor (0x824ED558)
    // expands it in place (pool global, `li r5,0x1c`, DeallocateAptValueGC 0x82AE57D8): a function
    // that is defined in the header, unlike operator new (0x82AE82D8, in the Apt library's range).
    static void operator delete(void* p, size_t size)
    {
        gpGCPoolManager->DeallocateAptValueGC(p, size);   // off_8324D834 == gpGCPoolManager
    }

    // Construct an extension object reserving room for iNumMembers native members.
    explicit AptExtObject(const int32_t iNumMembers);
    virtual ~AptExtObject();

    // The apt VM queries each extension's display name through this virtual; every
    // concrete extension (e.g. CgsGui::ObjectController) overrides it. Reference declares
    // it pure; given a trivial default here so this minimal base stays concrete.
    virtual const char* GetName() { return 0; }

    // One-time setup hook the apt VM calls after construction. Reference: pure virtual.
    virtual void Initialize() {}

    // GC-required virtuals (AptValue leaves RegisterReferences pure; satisfy it here
    // so this base is concrete). Both forward to the
    // owned native-member hash (X360 RegisterReferences @0x82ADCFD8 / DestroyGCPointers
    // @0x82AEDDB0); bodies in AptExtObject.cpp.
    virtual void RegisterReferences();
    virtual void DestroyGCPointers();

    // ---- native-hash object-model overrides (X360 AptExtObject vtbl[2]/[3]) ------
    // The extension owns its native-member hash at mpNativeHash (console +8). Expose
    // it through the AptValue object-model virtuals so CallMethod's Extension-typed
    // (tag 29) method lookup (`GetNativeHashVirtual()->Lookup(name)` in
    // AptInterp_HashLookupName) and SetMember reach the installed sMethod_* natives.
    // X360 vtbl[2] returns *(this+8); the base returns 0 -- the MISSING override made
    // every `CAptCommunicator.<native>()` (SendAptEvent / SetCommunicationObject / ...)
    // resolve to null on x64, so onLoad's SendAptEvent was a silent no-op and no menu
    // component ever registered. Pairs with ContainsNativeHashVirtual (cf.
    // AptValueWithHash's {&mHash, true} convention).
    virtual AptNativeHash* GetNativeHashVirtual()            { return mpNativeHash; }
    virtual bool           ContainsNativeHashVirtual() const { return mpNativeHash != 0; }

    // ---- object-model override ----------------------
    // Store pValue under pName in the native-member hash, but only when no member of
    // that name already exists (the X360 objectMemberSet @0x82AF9720 is "set if
    // absent"); always returns true. pThis is ignored (the bound apt value is the
    // hash itself).
    virtual bool objectMemberSet(AptValue* const pThis, const AptNativeString* const pName,
                                 AptValue* const pValue);

    uint32_t GetSize() const { return mnObjectSize; }

    // ---- native-member factories / setters ----------
    // Allocate a fresh generic AS Object (value type AptVFT_Object) from the GC pool.
    // X360 CreateNewAptObject @0x82AF07E0 (inlines AptObject::operator new(32) +
    // AptValueWithHash(AptVFT_Object,8) + the AptObject vtable). Null on exhaustion.
    APT_EXPORT static AptObject* CreateNewAptObject();
    // @0x82AF0850: the same object with the caller's hash capacity (r3, handed to AptValueWithHash as r5).
    APT_EXPORT static AptObject* CreateNewAptObject(int nHashSize);

    // Allocate a fresh AS native-function value wrapping pAptExtFnc from the GC pool.
    // X360 CreateNewAptFunction @0x82AF08D0. Null on exhaustion.
    APT_EXPORT static AptNativeFunction* CreateNewAptFunction(AptExtFunctionPtr pAptExtFnc);

    // Add a native function member named pName to this extension's member hash.
    // X360 SetFunction @0x82AF7288 (build a scoped EAStringC key, Set it on the hash).
    void SetFunction(const char* pName, AptValue* pFunction);

protected:
    // Look the named ActionScript variable up on / store it onto the bound apt
    // context value. Static helpers in the reference (the context is passed explicitly).
    APT_EXPORT static AptValue* GetVariable(AptValue* pContext, const AptNativeString* const pVariable);
    APT_EXPORT static bool      SetVariable(AptValue* pContext, const AptNativeString* const pName,
                                 AptValue* const pValue);

    // The apt native-method argument fetch -- a native sMethod_* reads its i-th
    // ActionScript call argument off the apt interpreter operand stack via this
    // helper (X360 AptExtObject::GetParam @0x82ADC270, HOMED in AptExtObject.cpp).
    APT_EXPORT static AptValue* GetParam(int iIndex);

private:
    AptNativeHash* mpNativeHash;   // native member hash table
    uint32_t       mnObjectSize;   // reserved object size
};

// Apt VM extension registry: register / unregister a native
// extension object with the apt ActionScript VM so its members become scriptable.
void AptRegisterExtension(AptExtObject* pExtObject);
void AptUnRegisterExtension(AptExtObject* pExtObject);
