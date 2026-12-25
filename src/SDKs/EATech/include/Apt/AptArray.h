#pragma once

// ===========================================================================
// EATech Apt -- AptArray: the ActionScript Array object.
//
// AptArray : AptObject -- a scriptable object (so it has named members + a
// prototype) plus a dynamic, ref-counted vector of AptValue* elements. The AS
// array methods (push/pop/shift/unshift/slice/splice/concat/sort/sortOn/reverse/
// join) are native methods driven by the ActionScript interpreter; this header
// reconstructs the STORAGE core (the vector + element access + GC), the AS
// methods are a follow-on with the VM.
//
// SHAPE + BODIES from the PS3 EXTERNAL ELF (8AptArray). LAYOUT: AptObject
// (32 bytes) + mpArray (AptValue**) + mnCapacity + mnLength = 44 bytes
// (the GC-pool block size the dtor frees).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include <cstddef>   // size_t
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptObject.h"

class AptNativeFunction;

struct AptArray : public AptObject
{
    // GC-pool allocation @0x82AE6088 -- AptArray is a garbage-collected value
    // (AptValueGC base), so its block comes from the GC pool rather than the
    // non-GC leaves' gpNonGCPoolManager route. Bodies in AptArray.cpp so the
    // header need not pull in the pool-manager type. Reached as
    // AptArray::operator new(44) from AptValueFactory::CreateArray.
    static void* operator new(size_t size);
    static void  operator delete(void* p, size_t size);

    AptValue** mpArray;     // x64 +0x40  element storage (ref-counted AptValue*s; 8-byte slots; B4 mpValues)
    int32_t    mnCapacity;  // x64 +0x48  allocated slots
    int32_t    mnLength;    // x64 +0x4C  logical length

    // Layout pinned against the x64 XB1 export (never called).
    static void _AssertLayout()
    {
    }

    AptArray();                                  // @0x82D978
    AptArray(int nCount, AptValue** ppItems);    // @0x82D728
    virtual ~AptArray();                         // @0x82EA7C

    // GC virtual overrides (mark/teardown the elements + the object hash).
    virtual void RegisterReferences();   // @0x7E7CB0
    virtual void DestroyGCPointers();    // @0x7F8660

    APT_EXPORT int32_t   length() const { return mnLength; }            // @0x7DF380
    AptValue* GetAt(int32_t nIndex) const;                   // @0x7E094C
    AptValue* get(int32_t nIndex) const;                     // @0x7E14F4 (bounds-checked -> undefined)
    void      SetAt(int32_t nIndex, AptValue* pValue);       // @0x7E11B0 (AddRef/Release)
    void      set(int32_t nIndex, AptValue* pValue);         // @0x7F0328 (grow + set, extends length)

    // ---- ActionScript Array native methods (sMethod_*) + sort comparator --
    // bodies in AptArray.cpp. AptExtFunctionPtr natives: f(thisArray[, argCount]),
    // AS args off the global native-arg stack. (sort/sortOn/join are a follow-on.)
    static AptValue* sMethod_push(AptArray* pThis, int nArgCount);
    static AptValue* sMethod_pop(AptArray* pThis);
    static AptValue* sMethod_shift(AptArray* pThis);            // @0xF1D39C (PS3; ICF-folded out of the X360 dossier)

    static AptValue* sMethod_reverse(AptArray* pThis);
    static AptValue* sMethod_unshift(AptArray* pThis, int nArgCount);
    static AptValue* sMethod_slice(AptArray* pThis, int nArgCount);
    static AptValue* sMethod_splice(AptArray* pThis, int nArgCount);
    static AptValue* sMethod_concat(AptArray* pThis, int nArgCount);
    static AptValue* sMethod_join(AptArray* pThis, int nArgCount);

    // ---- ActionScript Array.sort / sortOn (qsort-backed) ------------------
    // sMethod_sort @0x82AED3C8 -- AS Array.sort([compareFunction]): qsort the slot
    // array with either the default lexical comparator or the script comparator.
    // sMethod_sortOn @0x82AFB938 -- AS Array.sortOn(fieldName): sort by a named
    // member of each element. Statics (AptExtFunctionPtr).
    static AptValue* sMethod_sort(AptArray* pThis, int nArgCount);
    static AptValue* sMethod_sortOn(AptArray* pThis, int nArgCount);

    // qsort comparators (4-byte stride over AptValue* slots; the X360 qsort hands
    // each &mpArray[i]). defaultSortCompareFunc @0x82AE6FC8 -- lexical string compare.
    // defaultSortOnCompareFunc @0x82AE7058 -- compare the gAptSortOnField member of
    // each element. scriptFunctionSortFunc @0x82AED2A8 -- invoke the AS compare
    // function through the interpreter.
    static int defaultSortCompareFunc(const void* a, const void* b);   // the qsort comparator signature (reference AptArray.cpp:862)
    static int defaultSortOnCompareFunc(const void* a, const void* b);
    static int scriptFunctionSortFunc(const void* a, const void* b);

    // ---- AS object-model overrides ---------------------------------------
    // objectMemberLookup @0x82AFDA50 -- resolve an array member: a recognised native
    // method (push/pop/.../slice -- lazily built + GC-rooted), the special "length"
    // property, a numeric index into the element vector, else the own-property hash.
    // objectMemberSet @0x82AE2A00 -- a numeric member name stores into the vector.
    virtual AptValue* objectMemberLookup(AptValue* const pThis,
                                         const AptNativeString* const pName) const;  // @0x82AFDA50
    virtual bool      objectMemberSet(AptValue* const pThis,
                                      const AptNativeString* const pName,
                                      AptValue* const pValue);                       // @0x82AE2A00

    // CleanNativeFunctions @0x82AD6A10 -- release the lazily-built array native
    // methods at Apt shutdown (AptUpdateShutdown).
    static void CleanNativeFunctions();

    // The X360 reaches the private join renderer (toString @0x82AED040) directly from
    // AptValue::toString's `case AptVFT_Array` across the inlined TU; model that
    // cross-TU private access by befriending the value base (the thunk that used to
    // stand in was retired 2026-07-10 -- the caller now names the member directly).
    friend struct AptValue;

private:
    // Lazily created native objects owned by the array class.
    static AptNativeFunction* psMethod_concat;
    static AptNativeFunction* psMethod_join;
    static AptNativeFunction* psMethod_pop;
    static AptNativeFunction* psMethod_push;
    static AptNativeFunction* psMethod_shift;
    static AptNativeFunction* psMethod_unshift;
    static AptNativeFunction* psMethod_reverse;
    static AptNativeFunction* psMethod_sort;
    static AptNativeFunction* psMethod_splice;
    static AptNativeFunction* psMethod_slice;
    static AptNativeFunction* psMethod_sortOn;

    void _reserve(int32_t nCount);   // @0x7F01D0 (grow to pow2, min 8)
    // toString @0x82AED040 -- join() backing helper: render the elements (via
    // AptValue::Get_ToString) into pOut, separated by pSeparator.
    void toString(EAStringC* pOut, const char* pSeparator) const;
};

// The shared "undefined" value get() returns for out-of-range indices (X360
// off_8324D814). Defined in AptGlobals.cpp; built by AptValueInitialize
// (AptInit.cpp) -- null only before that bring-up runs.
extern AptValue* gpUndefinedValue;
