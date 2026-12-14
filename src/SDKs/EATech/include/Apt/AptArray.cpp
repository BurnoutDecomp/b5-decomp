// ===========================================================================
// EATech Apt -- AptArray storage core.   DECOMPILED from the PS3 EXTERNAL ELF.
//   ctors 0x82D978/0x82D728 / dtor 0x82EA7C / _reserve 0x7F01D0 / length 0x7DF380
//   / GetAt 0x7E094C / get 0x7E14F4 / SetAt 0x7E11B0 / set 0x7F0328 /
//   RegisterReferences 0x7E7CB0 / DestroyGCPointers 0x7F8660.
//
// The element vector holds ref-counted AptValue*s (SetAt AddRef's the new value /
// Release's the old via the AptValue vtable). _reserve grows to a power of two
// (min 8). Reconstructed with sizeof(AptValue*) strides (x64-width) rather than
// the console's literal 4-byte pointers.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptArray.h"
#include "SDKs/EATech/Apt/AptArrayMembersIndex.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"  // sMethod_join boxes the result into an AptString
#include "SDKs/EATech/include/Apt/AptDefine.h"        // gpNonGCPoolManager / gpGCPoolManager
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"    // AptValueGC_PoolManager::AllocateAptValueGC / DeallocateAptValueGC
#include "SDKs/EATech/Apt/DogmaAllocator.h"

#include <cstring>   // memcpy

// GC-pool operator new/delete @0x82AE6088 -- AptArray is a garbage-collected value
// (AptValueGC base), so its block comes from the GC pool (gpGCPoolManager), the GC
// analogue of the non-GC leaves' gpNonGCPoolManager route. AllocateAptValueGC =
// DOGMA Allocate + AptValueGC_MemItem::SetIsAllocated (the X360 inlines that pair
// into every GC type's operator new). AptAllocatorInitialize at
// 0x82ADD118 installs gpGCPoolManager before any GC allocation.
void* AptArray::operator new(size_t size)
{
    return gpGCPoolManager->AllocateAptValueGC(size);
}

// ARTIST tests Deallocate's bool with the record form (clrlwi. 0x82AF1C80) and calls
// SetIsAllocated: a size region, as the other GC-pool operator deletes get in the bulk TU.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
void AptArray::operator delete(void* p, size_t size)
{
    gpGCPoolManager->DeallocateAptValueGC(p, size);   // no pool null test on the console
}
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif


// ctor @0x82D978 -- empty array (object hash capacity 8).
AptArray::AptArray() : AptObject(AptVFT_Array, 8)
{
    mnCapacity = 0;
    mpArray    = 0;
    mnLength   = 0;
}

// ctor @0x82D728 -- array of nCount given elements.
AptArray::AptArray(int nCount, AptValue** ppItems) : AptObject(AptVFT_Array, nCount)
{
    mpArray    = 0;
    mnCapacity = 0;
    mnLength   = nCount;
    _reserve(nCount);
    for (int i = 0; i < nCount; ++i)
        SetAt(i, ppItems[i]);
}

// dtor @0x82EA7C -- release any remaining elements + free the vector. (The object
// property hash is released by the AptValueWithHash member destructor.)
AptArray::~AptArray()
{
    if (mpArray)
    {
        for (int i = 0; i < mnLength; ++i)
        {
            if (mpArray[i])
            {
                mpArray[i]->Release();
                mpArray[i] = 0;
            }
        }
        gpNonGCPoolManager->Deallocate(mpArray, sizeof(AptValue*) * mnCapacity);
        mpArray = 0;
    }
    mnCapacity = 0;
    mnLength = 0;
}

// ---------------------------------------------------------------------------
// `vector deleting destructor' @0x82AF5C88 -- compiler-generated thunk
// (~AptArray, then operator delete when the low bit of the flags arg is set:
// resets the AptArray vtable, chains the AptObject base teardown, then frees
// the 44-byte block via the GC-pool operator delete(this, 44) above).
// Intentionally NOT hand-written: the C++ compiler emits the deleting
// destructor for AptArray from the dtor above + the (pool-backed) operator
// delete, exactly as for the sibling Apt value/instance types.
// ---------------------------------------------------------------------------

// _reserve @0x7F01D0 -- ensure capacity for nCount, growing to a power of two
// (minimum 8) and copying the existing elements.
void AptArray::_reserve(int32_t nSize)
{
    int nCapSize = 0;

    if (mnCapacity >= nSize)
        return;

    nSize--;
    while (nSize)
    {
        nCapSize++;
        nSize >>= 1;
    }
    nCapSize = 1 << (nCapSize);
    nCapSize = nCapSize < 8 ? 8 : nCapSize;   // APTARRAY_START_SIZE

    AptValue** _aArray =
        static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCapSize));

    if (mpArray)
    {
        memcpy(_aArray, mpArray, sizeof(AptValue*) * mnCapacity);
        gpNonGCPoolManager->Deallocate(mpArray, sizeof(AptValue*) * mnCapacity);
    }

    // X360 fills the grown slots that the memcpy did not initialise with the undefined singleton
    // (off_8324D814), not null (the reference's $bug 965 fix).
    for (int32_t i = mnCapacity; i < nCapSize; i++)
    {
        _aArray[i] = gpUndefinedValue;
    }

    mpArray    = _aArray;
    mnCapacity = nCapSize;
}

// ---- element access -------------------------------------------------------
AptValue* AptArray::GetAt(int32_t nIndex) const
{
    // The reference's order (AptArray.cpp:234): the out-of-range test returns the undefined singleton first.
    if (nIndex >= mnLength)
        return gpUndefinedValue;

    return mpArray[nIndex];
}

AptValue* AptArray::get(int32_t nIndex) const
{
    if (nIndex < 0 || nIndex >= mnLength)
        return gpUndefinedValue;
    AptValue* pValue = GetAt(nIndex);   // AptArray.cpp:437 of the reference: GetAt, then the undefined fallback
    if (pValue == 0)
        pValue = gpUndefinedValue;
    return pValue;
}

// SetAt @0x7E11B0 -- store at an existing slot (AddRef new, Release old).
void AptArray::SetAt(int32_t nIndex, AptValue* pValue)
{
    AptValue* pOld = mpArray[nIndex];
    pValue->AddRef();
    if (pOld)
        pOld->Release();
    mpArray[nIndex] = pValue;
}

// set @0x7F0328 -- store at nIndex, growing + extending the length as needed.
void AptArray::set(int32_t nIndex, AptValue* pValue)
{
    if (nIndex < 0)
        return;
    _reserve(nIndex + 1);
    mnLength = (nIndex + 1) > mnLength ? (nIndex + 1) : mnLength;
    SetAt(nIndex, pValue);
}

// ---- GC -------------------------------------------------------------------
// ARTIST 0x82AE2858 uses the size-oriented condition-register form.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
void AptArray::RegisterReferences()
{
    mHash.RegisterReferences(this);
    for (int i = 0; i < mnLength; ++i)
        if (mpArray[i])
            AptValue::sReferenceRegistrationCb(this, mpArray[i], "Element", 0);
}

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

// ARTIST 0x82AF1D18 uses the size-oriented condition-register form.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
void AptArray::DestroyGCPointers()
{
    mHash.DestroyGCPointers();
    for (int i = 0; i < mnLength; ++i)
    {
        if (AptValue* pValue = mpArray[i])
        {
            pValue->Release();
            mpArray[i] = 0;
        }
    }
    if (mpArray)
        gpNonGCPoolManager->Deallocate(mpArray, sizeof(AptValue*) * mnCapacity);
    mpArray    = 0;
    mnLength   = 0;
    mnCapacity = 0;
}

#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("", on)
#endif

// ===========================================================================
// ActionScript Array native methods (sMethod_*) + the default sort comparator.
// Reconstructed from the X360 ARTIST pseudocode/asm (decompile->verify workflow);
// AptExtFunctionPtr natives the VM calls as f(thisArray[, argCount]), AS args off
// the global native-arg stack. Reuse the homed storage accessors (length/get/
// GetAt/set/SetAt/_reserve); the raw mpArray slot moves (pop/reverse/unshift/
// splice) are deliberate -- they transfer element ownership without touching
// refcounts, exactly as the console does. (sort/sortOn/join + scriptFunctionSort
// Func are a follow-on -- they need the sort-state globals, AptArray::toString,
// and the interpreter call path homed.)
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"   // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"     // AptNativeFunction (lazy native methods)
#include "SDKs/EATech/include/Apt/AptNativeHash.h"         // AptNativeHash::Lookup (sortOn member fetch)
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"  // the global VM (scriptFunctionSortFunc)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h" // PushStaticData + GetCIH (the sort-comparator VM call)
// The global VM instance (off_8324E760), defined in AptGlobals.cpp.
extern AptActionInterpreter gAptActionInterpreter;

#include <cstdlib>   // qsort / atoi / strtol

// The global native-method arg stack, defined in AptGlobals.cpp and published by
// the interpreter's native-call dispatch (AptActionInterpreterInterpHelpers.cpp
// saves/installs X360 off_8324E768 = gAptActionInterpreter.mOperandStack.mppItems, dword_8324E760
// = its mOperandStack.mnTop around each native call). The i-th AS argument (i=0 = last pushed) is
// gAptActionInterpreter.stackAt(i).
extern AptActionInterpreter gAptActionInterpreter;   // AptGlobals.cpp (&dword_8324E760)

// @0x82AED118 -- Array.prototype.push: append every argument to the end of the
// array and return the new length (boxed as an AptInteger).
AptValue* AptArray::sMethod_push(AptArray* pThis, int nArgCount)
{
    // The reference nests the work under the array test and returns undefined last
    // (ARTIST 0x82AED150: one branch to the shared undefined return at 0x82AED1A4).
    if (pThis->isArray())
    {
        for (int i = 0; i < nArgCount; ++i)
            pThis->set(pThis->mnLength, gAptActionInterpreter.stackAt(i));

        return AptInteger::Create(pThis->mnLength);
    }

    return gpUndefinedValue;
}

// @0x82AD6C50 -- Array.prototype.pop: remove and return the last element. The
// popped value's reference is handed to the caller (no Release), and its slot is
// cleared so the shortened array does not double-own it.
AptValue* AptArray::sMethod_pop(AptArray* pThis)
{
    AptValue* pRet = gpUndefinedValue;

    if (pThis->isArray())
    {
        if (pThis->mnLength > 0)
        {
            pRet = pThis->get(pThis->mnLength - 1);
            // The popped value's reference goes to the caller: no Release here, or the object would be destroyed before it
            // reaches the stack (the reference Apt source, NATIVE_MEMBER_FUNCTION(AptArray, pop)).
            pThis->mnLength--;
            pThis->mpArray[pThis->mnLength] = 0;   // the slot is cleared so the shortened array does not double-own it
        }
    }

    return pRet;
}

// @0x82AD6D98 -- Array.prototype.reverse: reverse the elements in place and return
// the (now reversed) array. Pure pointer swap -- ownership stays inside the array,
// so no AddRef/Release.
AptValue* AptArray::sMethod_reverse(AptArray* pThis)
{
    if (pThis->isArray())
    {
        AptValue* pTemp;

        for (int i = 0; i < pThis->mnLength / 2; i++)
        {
            pTemp = pThis->mpArray[i];
            pThis->mpArray[i] = pThis->mpArray[pThis->mnLength - i - 1];
            pThis->mpArray[pThis->mnLength - i - 1] = pTemp;
        }
        return pThis;
    }

    return gpUndefinedValue;
}

// sMethod_unshift @0x82AED1B8 -- AS Array.unshift(...): prepend the call's
// arguments to the front of the array (shifting the existing elements up) and
// return the new length. The front slot gets the top-of-stack argument.
AptValue* AptArray::sMethod_unshift(AptArray* pThis, int nArgCount)
{
    if (pThis->isArray())
    {
        AptArray* pArray = pThis;   // the reference's `pThis->c_array()` local (AptArray.cpp:842)
        pArray->_reserve(pArray->mnLength + nArgCount);
        if (nArgCount)
        {
            // Slide the existing elements up to make room at the front.
            memmove(&pArray->mpArray[nArgCount], &pArray->mpArray[0], sizeof(AptValue*) * pArray->mnLength);
            pArray->mnLength += nArgCount;
            for (int i = 0; i < nArgCount; i++)
            {
                // The memmove duplicated this pointer into a higher slot; clear the
                // front slot so set()'s SetAt does not Release the live element.
                pArray->mpArray[i] = 0;
                pArray->set(i, gAptActionInterpreter.stackAt(i));
            }
        }

        return AptInteger::Create(pArray->mnLength);
    }

    return gpUndefinedValue;
}

// @0x82AF21E0 -- Array.prototype.slice: return a new array with the elements in the
// half-open range [start, end). Negative indices count from the end; end defaults
// to the array length.
AptValue* AptArray::sMethod_slice(AptArray* pThis, int nArgCount)
{
    if (!pThis->isArray())
        return gpUndefinedValue;

    int nStart = 0;
    int nEnd   = pThis->length();

    if (nArgCount > 0)
    {
        nStart = gAptActionInterpreter.stackAt(0)->toInteger();
        if (nStart < 0)
            nStart = pThis->length() + nStart;
    }

    if (nArgCount > 1)
    {
        nEnd = gAptActionInterpreter.stackAt(1)->toInteger();
        if (nEnd < 0)
            nEnd = pThis->length() + nEnd;
        else if (nEnd > pThis->length())
            nEnd = pThis->length();
    }

    if (nStart > nEnd || nStart < 0 || nEnd < 0)
        return gpUndefinedValue;

    AptArray* pResult = new AptArray();
    for (int i = nStart; i < nEnd; ++i)
        pResult->set(pResult->length(), pThis->GetAt(i));

    return pResult;
}

// @0x82AF1F40 -- Array.prototype.splice: remove `deleteCount` elements starting at
// `start`, optionally insert the remaining arguments in their place, and return a
// new array of the removed elements.
AptValue* AptArray::sMethod_splice(AptArray* pThis, int nArgCount)
{
    if (pThis->isArray())
    {
        if (nArgCount > 0)
        {
            AptValue* pStackValue = gAptActionInterpreter.stackAt(0);
            if (!pStackValue->getIsDefined())
            {
                return gpUndefinedValue;
            }

            // start (clamped into [0, length]).
            int nStart = pStackValue->toInteger();
            if (nStart < 0)
            {
                nStart = pThis->mnLength + nStart;
                if (nStart < 0)
                {
                    nStart = 0;
                }
            }

            if (nStart >= pThis->mnLength)
            {
                nStart = pThis->mnLength;
            }

            // deleteCount (default = to-the-end; clamped to what is available).
            int nNumToDelete = pThis->mnLength - nStart;

            if (nArgCount > 1)
            {
                AptValue* pDeleteValue = gAptActionInterpreter.stackAt(1);
                if (!pDeleteValue->getIsDefined())
                {
                    return gpUndefinedValue;
                }
                else
                {
                    nNumToDelete = pDeleteValue->toInteger();
                    if (nNumToDelete > (pThis->mnLength - nStart))
                    {
                        nNumToDelete = pThis->mnLength - nStart;
                    }
                }
            }

            // a negative deleteCount returns undefined
            if (nNumToDelete >= 0)
            {
                int i = 0;
                AptArray* pNewArray = new AptArray();

                if (nNumToDelete > 0)
                {
                    // The removed elements go to the returned array; the source's own reference is
                    // dropped afterwards (the reference's APT_DECSAFE, ARTIST 0x82AF2090..0x82AF20A8: a
                    // virtual call on vtable slot 1), because the memmove below overwrites the
                    // slot without a release.
                    for (i = 0; i < nNumToDelete; i++)
                    {
                        AptValue* pValue = pThis->GetAt(nStart + i);
                        pNewArray->set(pNewArray->mnLength, pValue);

                        if (pValue)
                            pValue->Release();
                    }

                    // close the gap left by the deleted items
                    memmove(&pThis->mpArray[nStart], &pThis->mpArray[nStart + nNumToDelete],
                            sizeof(AptValue*) * (pThis->mnLength - (nStart + nNumToDelete)));
                    for (i = 0; i < nNumToDelete; i++)
                    {
                        pThis->mpArray[(pThis->mnLength - nNumToDelete) + i] = 0;
                    }
                    pThis->mnLength -= nNumToDelete;
                }

                if (nArgCount > 2)
                {
                    // the arguments beyond start / deleteCount are inserted at nStart
                    int nNumToAdd = nArgCount - 2;

                    pThis->_reserve(pThis->mnLength + nNumToAdd);

                    if (pThis->mnLength - nStart > 0)
                    {
                        // everything from nStart on shifts right to make room
                        memmove(&pThis->mpArray[nStart + nNumToAdd], &pThis->mpArray[nStart],
                                sizeof(AptValue*) * (pThis->mnLength - nStart));
                    }

                    pThis->mnLength += nNumToAdd;

                    for (i = 0; i < nNumToAdd; i++)
                    {
                        // Clear the aliased slot first so set()'s SetAt does not Release a value
                        // that was just memmoved (and is still owned at its new home).
                        pThis->mpArray[nStart + i] = 0;
                        pThis->set(nStart + i, gAptActionInterpreter.stackAt(i + 2));
                    }
                }

                return pNewArray;
            }
        }
    }

    return gpUndefinedValue;
}

// @0x82AF1DB8 -- Array.prototype.concat: copy this array's elements into a fresh
// array, then append each argument (spreading argument arrays element-by-element,
// non-array arguments whole).
AptValue* AptArray::sMethod_concat(AptArray* pThis, int nArgCount)
{
    if (pThis->isArray())
    {
        AptArray* pNewArray = new AptArray();   // X360: operator new(44) + inlined default ctor
        int i;

        // copy the receiver's own elements
        for (i = 0; i < pThis->mnLength; i++)
        {
            pNewArray->set(pNewArray->mnLength, pThis->GetAt(i));
        }
        // flatten the arguments, top of the native arg stack first
        for (i = 0; i < nArgCount; i++)
        {
            AptValue* pValue = gAptActionInterpreter.stackAt(i);

            if (pValue->isArray())
            {
                AptArray* pArray2 = static_cast<AptArray*>(pValue);
                for (int j = 0; j < pArray2->mnLength; j++)
                {
                    pNewArray->set(pNewArray->mnLength, pArray2->GetAt(j));
                }
            }
            else
            {
                pNewArray->set(pNewArray->mnLength, pValue);
            }
        }

        return pNewArray;
    }

    return gpUndefinedValue;
}

// defaultSortCompareFunc @0x82AE6FC8 -- the default (no compare function) qsort
// comparator: coerce both elements to strings and compare them lexically.
int AptArray::defaultSortCompareFunc(const void* a, const void* b)
{
    AptValue* pA = *static_cast<AptValue* const*>(a);
    AptValue* pB = *static_cast<AptValue* const*>(b);

    EAStringC scratchA;
    EAStringC scratchB;
    const EAStringC* pStrA = AptValue::Get_ToString(pA, &scratchA);
    const EAStringC* pStrB = AptValue::Get_ToString(pB, &scratchB);

    return strcmp(pStrA->GetBuffer(), pStrB->GetBuffer());
}

// ---------------------------------------------------------------------------
// toString @0x82AED040 -- render the array as separator-joined element strings into
// pOut (the join() backing helper). Each element is coerced to a string via
// AptValue::Get_ToString; the separator goes BETWEEN elements (not after the last).
// (A null slot contributes no text but still gets a following separator.)
// ---------------------------------------------------------------------------
void AptArray::toString(EAStringC* pOut, const char* pSeparator) const
{
    *pOut = EAStringC("");   // X360 seeds pOut from the empty-string literal
    for (int i = 0; i < mnLength; ++i)
    {
        AptValue* pElem = GetAt(i);   // the reference reads each slot through GetAt (AptArray.cpp:507)
        if (pElem)
        {
            EAStringC strScratch;
            *pOut += *AptValue::Get_ToString(pElem, &strScratch);
        }
        if (i < mnLength - 1)
            *pOut += pSeparator;
    }
}

// ---------------------------------------------------------------------------
// sMethod_join @0x82AFB850 -- AS Array.join([separator]): render every element to a
// string joined by the separator (default ","), boxed as a fresh AptString.
// ---------------------------------------------------------------------------
AptValue* AptArray::sMethod_join(AptArray* pThis, int nArgCount)
{
    // The reference nests the work under the array test (AptArray.cpp:748).
    if (pThis->isArray())
    {
        EAStringC strResult;       // accumulates the joined text (the reference's sBuf)
        EAStringC strSeparator;    // holds the rendered separator argument (sSeparator)

        if (nArgCount > 0)
        {
            gAptActionInterpreter.stackAt(0)->toString(&strSeparator);
            pThis->toString(&strResult, strSeparator.GetBuffer());
        }
        else
        {
            pThis->toString(&strResult, ",");
        }

        AptString* pString = AptString::Create("");
        *pString->GetInternalString() = strResult;
        return pString;
    }

    return gpUndefinedValue;
}

// ===========================================================================
// Array.sort / sortOn + their comparators + the AS object-model overrides.
// DECOMPILED from the X360 ARTIST.XEX:
//   defaultSortOnCompareFunc @0x82AE7058 / sMethod_sort @0x82AED3C8 /
//   sMethod_sortOn @0x82AFB938 / scriptFunctionSortFunc @0x82AED2A8 /
//   objectMemberLookup @0x82AFDA50 / objectMemberSet @0x82AE2A00 /
//   CleanNativeFunctions @0x82AD6A10.
// ===========================================================================

// ---------------------------------------------------------------------------
// Native method objects owned by AptArray and shared by its instances.
AptNativeFunction* AptArray::psMethod_concat = 0;   // ARTIST 0x8324E3E0
AptNativeFunction* AptArray::psMethod_join = 0;   // ARTIST 0x8324E3E4
AptNativeFunction* AptArray::psMethod_pop = 0;   // ARTIST 0x8324E3E8
AptNativeFunction* AptArray::psMethod_push = 0;   // ARTIST 0x8324E3EC
AptNativeFunction* AptArray::psMethod_shift = 0;   // ARTIST 0x8324E3F0
AptNativeFunction* AptArray::psMethod_unshift = 0;   // ARTIST 0x8324E3F4
AptNativeFunction* AptArray::psMethod_reverse = 0;   // ARTIST 0x8324E408
AptNativeFunction* AptArray::psMethod_sort = 0;   // ARTIST 0x8324E400
AptNativeFunction* AptArray::psMethod_splice = 0;   // ARTIST 0x8324E40C
AptNativeFunction* AptArray::psMethod_slice = 0;   // ARTIST 0x8324E410
AptNativeFunction* AptArray::psMethod_sortOn = 0;   // ARTIST 0x8324E404

// Sort-state for a user (script) compare function: the AS function value
// (dword_8324E3F8) and its bound context (dword_8324E3FC == the function's
// mpCIH at console +0x20, the bound character-instance handle). sMethod_sort
// latches them, scriptFunctionSortFunc reads them.
static AptValue* gpSortScriptFunction = 0;   // dword_8324E3F8
static AptValue* gpSortScriptContext  = 0;   // dword_8324E3FC

// Homed HERE with the sort natives (its only console xrefs are this TU's
// sortOn path + comparator): the "sortOn" field-name string,
// a global EAStringC the sortOn path renders the field name into and the
// comparator reads back. The X360 stores it as the bare m_pData pointer
// off_82F73384 (seeded to the empty-string sentinel unk_82F72FF8); modelled here
// as a real EAStringC default-constructed to the empty string.
static EAStringC gAptSortOnField;   // off_82F73384

// AS Array.shift native -- referenced by objectMemberLookup's method-cache build.
// The X360 ARTIST body was ICF-folded out of this class's dossier, but the PS3
// DecFIGS export carries it verbatim: AptArray::sMethod_shift @0xF1D39C. The free
// name AptArray_sMethod_shift (extern "C") is kept -- the method-cache macro casts
// it to AptExtFunctionPtr anyway -- and the unused AS-call argument (a2) the member
// form takes is dropped (the sibling pop native is the same single-arg shape).
// AptArray::sMethod_shift is now a static member (declared in AptArray.h); the method-cache below references it directly.

// ---------------------------------------------------------------------------
// AptArray_sMethod_shift @0xF1D39C (PS3) -- Array.prototype.shift: remove and return
// the FIRST element, sliding the rest down one slot. The shifted-out value's
// reference is handed to the caller (no Release), and the now-vacated tail slot is
// cleared so the shortened array does not double-own it (the pop sibling's contract).
//
//   PS3: if (!isArray) return undefined;  if (length<=0) return undefined;
//        v5 = get(0);  length -= 1;
//        if (oldLen != 1) memmove(mpArray, mpArray+1, 4*(oldLen-1));
//        mpArray[length] = 0;  return v5;
// The console memmove strides 4-byte pointers; widened here to sizeof(AptValue*).
// ---------------------------------------------------------------------------
AptValue* AptArray::sMethod_shift(AptArray* pThis)
{
    if (!pThis->isArray())
        return gpUndefinedValue;

    const int nOldLen = pThis->mnLength;   // *(this+10)
    if (nOldLen <= 0)
        return gpUndefinedValue;

    // The first element (handed to the caller; ref ownership transfers out).
    AptValue* pElement = pThis->get(0);    // AptArray::get(this, 0)

    pThis->mnLength = nOldLen - 1;         // *(this+10) = v4 - 1
    if (nOldLen != 1)
        std::memmove(pThis->mpArray, pThis->mpArray + 1,
                     sizeof(AptValue*) * static_cast<size_t>(nOldLen - 1));   // 4*(v4-1) -> x64 stride
    pThis->mpArray[pThis->mnLength] = 0;   // *(4*length + mpArray) = 0 -- transfer ref out

    return pElement;
}

// ---------------------------------------------------------------------------
// defaultSortOnCompareFunc @0x82AE7058 -- sortOn comparator. Both elements must be
// the same shape: AS Objects (look the field up by name in each object's property
// hash) or AS Arrays (treat the field name as a numeric index into each sub-array).
// The two resolved field values are then compared with the lexical
// defaultSortCompareFunc. Anything else compares equal (0).
// ---------------------------------------------------------------------------
int AptArray::defaultSortOnCompareFunc(const void* a, const void* b)
{
    AptValue* pA = *static_cast<AptValue* const*>(a);
    AptValue* pB = *static_cast<AptValue* const*>(b);

    AptValue* pFieldA;
    AptValue* pFieldB;

    if (pA->isObject() && pB->isObject())
    {
        // Object path: the field is a named property of each element.
        pFieldA = pA->GetNativeHashVirtual()->Lookup(gAptSortOnField);
        if (!pFieldA)
            return 0;
        pFieldB = pB->GetNativeHashVirtual()->Lookup(gAptSortOnField);
        if (!pFieldB)
            return 0;
    }
    else if (pA->isArray() && pB->isArray())
    {
        // Array path: the field name is a numeric index into each sub-array.
        AptArray* pArrA = static_cast<AptArray*>(pA);
        AptArray* pArrB = static_cast<AptArray*>(pB);

        int nIndexA = atoi(gAptSortOnField.GetBuffer());
        if (nIndexA < 0 || nIndexA >= pArrA->mnLength || (pFieldA = pArrA->mpArray[nIndexA]) == 0)
            pFieldA = gpUndefinedValue;

        int nIndexB = atoi(gAptSortOnField.GetBuffer());
        if (nIndexB < 0 || nIndexB >= pArrB->mnLength || (pFieldB = pArrB->mpArray[nIndexB]) == 0)
            pFieldB = gpUndefinedValue;
    }
    else
    {
        return 0;
    }

    return defaultSortCompareFunc(&pFieldA, &pFieldB);
}

// ---------------------------------------------------------------------------
// scriptFunctionSortFunc @0x82AED2A8 -- the qsort comparator that calls a user AS
// compare function: push the two element values as arguments onto the global
// operand stack, invoke the script function (callFunction) bound to its context,
// then read the integer result back off the stack.
// ---------------------------------------------------------------------------
int AptArray::scriptFunctionSortFunc(const void* a, const void* b)
{
    if (!gpSortScriptFunction)
        return 0;

    AptValue* pA = *static_cast<AptValue* const*>(a);   // r30
    AptValue* pB = *static_cast<AptValue* const*>(b);   // r3

    // @0x82AED2A8: push a fresh register-block window (the console inlines
    // PushStaticData: v5 = off_8324E3D0; base += 4*count; count = 0), push pB then
    // pA onto the VM operand stack (the X360 argument order) AddRef'ing each
    // (vtbl[0] on the pushed value), invoke the latched script comparator over its
    // bound context (callFunction(ctx, func, 2, 0, 0)), read the integer result
    // off the stack top, pop it, then pop the register-block window (the console's
    // CleanupAfterExecution over the saved base).
    AptActionSetup oActionSetup;   // the reference's APT_DEFINE_ACTION_SETUP (empty in this build)
    AptValue** const lppSavedRegs = AptScriptFunctionBase::PushStaticData();

    gAptActionInterpreter.mOperandStack.mppItems[gAptActionInterpreter.mOperandStack.mnTop++] = pB;
    pB->AddRef();
    gAptActionInterpreter.mOperandStack.mppItems[gAptActionInterpreter.mOperandStack.mnTop++] = pA;
    pA->AddRef();

    gAptActionInterpreter.callFunction(gpSortScriptContext, gpSortScriptFunction,
                                       2, 0, 0);
    const int nResult =
        gAptActionInterpreter.mOperandStack.mppItems[gAptActionInterpreter.mOperandStack.mnTop - 1]->toInteger();
    gAptActionInterpreter.stackPop();
    gAptActionInterpreter.CleanupAfterExecution(lppSavedRegs, &oActionSetup);
    return nResult;
}

// ---------------------------------------------------------------------------
// sMethod_sort @0x82AED3C8 -- AS Array.sort([compareFunction]). With no argument
// use the default lexical comparator; with one, latch it (+ its context) as the
// sort-state script function and use scriptFunctionSortFunc. Then qsort the slot
// array in place. Returns `undefined`.
// ---------------------------------------------------------------------------
AptValue* AptArray::sMethod_sort(AptArray* pThis, int nArgCount)
{
    // The reference qsorts inside each arm (AptArray.cpp:911), under the array test.
    if (pThis->isArray())
    {
        if (nArgCount == 0)
        {
            qsort(pThis->mpArray, pThis->mnLength, sizeof(AptValue*), defaultSortCompareFunc);
        }
        else
        {
            // Latch the script compare function (top of the native-arg stack).
            gpSortScriptFunction = gAptActionInterpreter.stackAt(0);
            // X360 @0x82AED448: dword_8324E3FC = *(func + 0x20) -- the function value's
            // bound CIH (AptScriptFunctionBase::mpCIH, console +0x20), read by name
            // through GetCIH(); scriptFunctionSortFunc passes it to callFunction as the
            // call scope.
            gpSortScriptContext =
                static_cast<AptScriptFunctionBase*>(gpSortScriptFunction)->GetCIH();
            qsort(pThis->mpArray, pThis->mnLength, sizeof(AptValue*), scriptFunctionSortFunc);
        }
    }

    return gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// sMethod_sortOn @0x82AFB938 -- AS Array.sortOn(fieldName). Render the field-name
// argument into the global gAptSortOnField string, qsort by that field
// (defaultSortOnCompareFunc), then release the field-name string. Returns `undefined`.
// ---------------------------------------------------------------------------
AptValue* AptArray::sMethod_sortOn(AptArray* pThis, int nArgCount)
{
    if (pThis->isArray() && nArgCount > 0)
    {
        // Stringify the field-name argument (top of the native-arg stack) into the
        // shared sortOn field-name string.
        gAptActionInterpreter.stackAt(0)->toString(&gAptSortOnField);

        qsort(pThis->mpArray, pThis->mnLength, sizeof(AptValue*), defaultSortOnCompareFunc);

        // Release the field-name string and reset it to the empty-string sentinel.
        gAptSortOnField = EAStringC();
    }

    return gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// ARTIST 0x82AFDA50 uses the Array member recognizer before numeric and hash lookup.
#define APT_ARRAY_NATIVE_MEMBER(name)                                                         \
    do                                                                           \
    {                                                                            \
        if (!psMethod_##name)                                                     \
        {                                                                        \
            psMethod_##name = new AptNativeFunction(                               \
                reinterpret_cast<AptExtFunctionPtr>(&AptArray::sMethod_##name));      \
            psMethod_##name->setGCRoot(1);                                         \
            psMethod_##name->AddRef();                                             \
        }                                                                        \
        return psMethod_##name;                                                   \
    } while (0)

AptValue* AptArray::objectMemberLookup(AptValue* const pContext,
                                      const AptNativeString* const pName) const
{
    const ArrayMembersIndex::Entry* pEntry = pContext
        ? ArrayMembersIndex::in_word_set(pName->GetBuffer(), pName->GetLength())
        : 0;
    if (pEntry)
    {
        switch (pEntry->miData)
        {
        case ArrayMembersIndex::AptArray_length: return AptInteger::Create(mnLength);
        case ArrayMembersIndex::AptArray_concat: APT_ARRAY_NATIVE_MEMBER(concat);
        case ArrayMembersIndex::AptArray_toString:
        case ArrayMembersIndex::AptArray_join: APT_ARRAY_NATIVE_MEMBER(join);
        case ArrayMembersIndex::AptArray_pop: APT_ARRAY_NATIVE_MEMBER(pop);
        case ArrayMembersIndex::AptArray_push: APT_ARRAY_NATIVE_MEMBER(push);
        case ArrayMembersIndex::AptArray_shift: APT_ARRAY_NATIVE_MEMBER(shift);
        case ArrayMembersIndex::AptArray_unshift: APT_ARRAY_NATIVE_MEMBER(unshift);
        case ArrayMembersIndex::AptArray_reverse: APT_ARRAY_NATIVE_MEMBER(reverse);
        case ArrayMembersIndex::AptArray_sort: APT_ARRAY_NATIVE_MEMBER(sort);
        case ArrayMembersIndex::AptArray_splice: APT_ARRAY_NATIVE_MEMBER(splice);
        case ArrayMembersIndex::AptArray_slice: APT_ARRAY_NATIVE_MEMBER(slice);
        case ArrayMembersIndex::AptArray_sortOn: APT_ARRAY_NATIVE_MEMBER(sortOn);
        }
    }

    char* pEnd = 0;
    const int nIndex = strtol(pName->GetBuffer(), &pEnd, 10);
    const int nLength = pName->GetLength();
    if (nLength > 0 && pEnd == pName->GetBuffer() + nLength)
        return static_cast<AptArray*>(pContext)->get(nIndex);

    return const_cast<AptArray*>(this)->mHash.Lookup(*pName);
}

#undef APT_ARRAY_NATIVE_MEMBER

// ---------------------------------------------------------------------------
// objectMemberSet @0x82AE2A00 -- a numeric member name ("0", "12", ...) stores into
// the element vector (growing it); the leading-zero / atoi==0 check accepts the
// literal "0". Any non-numeric name is not handled here (returns false). A null
// value stores `undefined`.
// ---------------------------------------------------------------------------
bool AptArray::objectMemberSet(AptValue* const /*pThis*/,
                               const AptNativeString* const pName,
                               AptValue* const pValue)
{
    const char* szName = pName->GetBuffer();

    if (atoi(szName) != 0 || *szName == '0')
    {
        int       nIndex = atoi(szName);
        AptValue* pStore = pValue ? pValue : gpUndefinedValue;
        set(nIndex, pStore);
        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------
// CleanNativeFunctions @0x82AD6A10 -- release every lazily-built array native
// method at Apt shutdown (AptUpdateShutdown). Each `if(p){ p->Release(); p=0; }`
// matches the X360 vtable-slot-+4 (Release) call. (The release order is the X360's
// exactly; the two sort-state slots are transient and are not touched here.)
// ---------------------------------------------------------------------------
void AptArray::CleanNativeFunctions()
{
    if (psMethod_concat)  { psMethod_concat->Release();  psMethod_concat  = 0; }
    if (psMethod_join)    { psMethod_join->Release();    psMethod_join    = 0; }
    if (psMethod_pop)     { psMethod_pop->Release();     psMethod_pop     = 0; }
    if (psMethod_push)    { psMethod_push->Release();    psMethod_push    = 0; }
    if (psMethod_shift)   { psMethod_shift->Release();   psMethod_shift   = 0; }
    if (psMethod_unshift) { psMethod_unshift->Release(); psMethod_unshift = 0; }
    if (psMethod_reverse) { psMethod_reverse->Release(); psMethod_reverse = 0; }
    if (psMethod_sort)    { psMethod_sort->Release();    psMethod_sort    = 0; }
    if (psMethod_splice)  { psMethod_splice->Release();  psMethod_splice  = 0; }
    if (psMethod_slice)   { psMethod_slice->Release();   psMethod_slice   = 0; }
    if (psMethod_sortOn)  { psMethod_sortOn->Release();  psMethod_sortOn  = 0; }
}

// (The AptValue_AptArrayToString thunk was RETIRED 2026-07-10: AptValue::toString's
// `case AptVFT_Array` now calls the private member AptArray::toString @0x82AED040
// directly -- the folded-TU private access is modelled by the AptValue friend
// declaration in AptArray.h. PS3 EXTERNAL 0xF39520 == the EAStringC& overload.)

// ===========================================================================
// AptFrameStackFirstLocal (HOMED 2026-07-02, retiring the stub null).
// Misnomer kept for the call-site contract: the CallFunction opcode's tag-14
// operand is an AptARRAY (the console reads value[10] = mnLength and
// *value[8] = mpArray[0]); a non-empty array's first element is the captured
// function value, null otherwise.
// ===========================================================================
AptValue* AptFrameStackFirstLocal(AptValue* pValue)
{
    AptArray* const pArray = static_cast<AptArray*>(pValue);
    if (pArray->mnLength > 0 && pArray->mpArray != 0 && pArray->mpArray[0] != 0)
        return pArray->mpArray[0];
    return 0;
}
