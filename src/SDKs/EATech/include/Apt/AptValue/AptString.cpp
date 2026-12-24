// ===========================================================================
// EATech Apt -- AptString ActionScript String native methods (sMethod_*).
//
// Reconstructed from the X360 ARTIST.XEX pseudocode/asm via the decompile->
// verify workflow. Each is a static native (AptExtFunctionPtr): the X360 VM
// calls it as f(this, argCount) with r3=the bound String value and r4=the AS
// argument count; the arguments themselves sit on the global native-arg stack
// (gAptActionInterpreter operand stack). They return a fresh boxed value, or
// the shared "undefined" value (off_8324D814) when the call is malformed.
//
// cat (@0x82AECD10) is a follow-on (Hex-Rays dropped its second operand).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE5C40.
#if defined(_XBOX) && defined(_MSC_VER)
#endif

#include "SDKs/EATech/include/Apt/AptValue/AptString.h"
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"

#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"   // AptInteger::Create (boxed indices)
#include "SDKs/EATech/include/Apt/AptArray.h"              // sMethod_split returns an Array
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"     // objectMemberLookup builds the cached method values
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"  // gValuesToRelease (the deferred-release vector)
#include "SDKs/EATech/include/Apt/AptDefine.h"             // gpNonGCPoolManager (the non-GC value pool)
#include "SDKs/Packages/Apt/2.00.00/source/AptValue/AptString.h" // StringMembersIndex::in_word_set recognizer

#include <xtl.h>  // _InterlockedExchange (the Apt non-GC value-pool spin lock)
#include <new>       // placement new (construct an AptString into pooled storage)
#include <stdio.h>   // sprintf (charCodeAt renders the code as decimal text)
#include "types.hpp"   // uintptr_t (the StringMembersIndex wordlist member-id payload)

// The global native-method argument stack -- the AS interpreter's native-call
// dispatch (AptActionInterpreterInterpHelpers.cpp) publishes the call args here
// before invoking the native (X360 globals dword_8324E760 = count = the shared
// gAptActionInterpreter.mOperandStack.mnTop, off_8324E768 = array = its mOperandStack.mppItems). Defined
// in AptGlobals.cpp. The i-th argument (i=0 = the last pushed) is
// gAptActionInterpreter.stackAt(i).
extern AptActionInterpreter gAptActionInterpreter;

// The shared "undefined" value (off_8324D814). Defined in AptGlobals.cpp; built
// by AptValueInitialize (AptInit.cpp @0x82B02800).
extern AptValue* gpUndefinedValue;

// ---------------------------------------------------------------------------
// sMethod_charAt @0x82AF2848 -- AS String.charAt(index): return a one-character
// string holding the UTF-8 character at `index`, or undefined when the index is
// negative or out of range. The single argument sits on top of the native-call
// arg stack.
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_charAt(AptValue* pThis, int)
{
    AptValue* pIndex = gAptActionInterpreter.stackAt(0);
    const int nIndex = pIndex->toInteger();
    if (pThis->getVtblIndex() != AptVFT_StringValue)
        pThis = static_cast<AptStringObject*>(pThis)->GetBoxedString();
    if (nIndex < 0)
        return gpUndefinedValue;

    const char* pBuffer = EAStringC::UTF8_GetBuffer(static_cast<AptString*>(pThis)->GetInternalString()->GetBuffer(), nIndex);
    if (pBuffer == 0)
        return gpUndefinedValue;

    EAStringC strChar;
    strChar.UTF8_Append(pBuffer, 1);
    AptString* pResult = AptString::Create();
    pResult->cpy(&strChar);
    return pResult;
}

// ---------------------------------------------------------------------------
// sMethod_charCodeAt @0x82AF2910 -- AS String.charCodeAt(index): return the
// UTF-8 character CODE at `index` rendered as a decimal string (the X360
// formats it with "%d" and boxes it as a String), or undefined when the index
// is negative or out of range. The single argument is on top of the arg stack.
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_charCodeAt(AptValue* pThis, int)
{
    AptValue* pIndex = gAptActionInterpreter.stackAt(0);
    const int nIndex = pIndex->toInteger();
    if (pThis->getVtblIndex() != AptVFT_StringValue)
        pThis = static_cast<AptStringObject*>(pThis)->GetBoxedString();
    if (nIndex < 0)
        return gpUndefinedValue;

    const char* pBuffer = EAStringC::UTF8_GetBuffer(static_cast<AptString*>(pThis)->GetInternalString()->GetBuffer(), nIndex);
    if (pBuffer == 0)
        return gpUndefinedValue;

    const int nCharCode = EAStringC::UTF8_GetCharacter(pBuffer);
    char szCode[8];
    sprintf(szCode, "%d", nCharCode);
    EAStringC strCode(szCode);
    AptString* pResult = AptString::Create();
    pResult->cpy(&strCode);
    return pResult;
}

// ---------------------------------------------------------------------------
// sMethod_concat @0x82AFC168 -- AS String.concat(a, b, ...): render the
// receiver to a string, then append every argument's string form (the args are
// concatenated in pushed order, i.e. arg 0 is the first one appended) and box
// the result as a new String.
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_concat(AptValue* pThis, int nArgCount)
{
    EAStringC strResult;                 // empty
    pThis->toString(&strResult);

    for (int i = 0; i < nArgCount; ++i)
    {
        EAStringC strArg;
        gAptActionInterpreter.stackAt(i)->toString(&strArg);
        strResult += strArg;
    }

    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strResult;
    return pResult;
}

// ---------------------------------------------------------------------------
// sMethod_fromCharCode @0x82AF29E8 -- AS String.fromCharCode(c0, c1, ...): build
// a string from the given character codes (each coerced to an int and emitted
// as one UTF-8 character). Static AS method; the receiver is unused. The result
// buffer is pre-reserved for 2 bytes per code.
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_fromCharCode(AptValue* /*pThis*/, int nArgCount)
{
    EAStringC strResult(static_cast<uint32_t>(2 * nArgCount));   // reserve

    for (int i = 0; i < nArgCount; ++i)
    {
        const int nCharCode =
            gAptActionInterpreter.stackAt(i)->toInteger();

        EAStringC strChar;
        strChar.UTF8_Initialize(nCharCode);
        strResult += strChar;
    }

    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strResult;
    return pResult;
}

// ---------------------------------------------------------------------------
// sMethod_indexOf @0x82AFC218 -- AS String.indexOf(search [, fromIndex]):
// return the (UTF-8 character) index of the first occurrence of `search` at or
// after `fromIndex` (default 0; a negative fromIndex is clamped to 0), or -1.
// With no arguments it returns undefined.
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_indexOf(AptValue* pThis, int nArgCount)
{
    EAStringC strThis;
    EAStringC strSearch;
    int nStart = 0;
    pThis->toString(&strThis);
    if (nArgCount == 0)
        return gpUndefinedValue;

    AptValue* pSearch = gAptActionInterpreter.stackAt(0);
    pSearch->toString(&strSearch);
    if (nArgCount == 2)
    {
        AptValue* pStart = gAptActionInterpreter.stackAt(1);
        nStart = pStart->toInteger();
        if (nStart < 0)
            nStart = 0;
    }
    return AptInteger::Create(strThis.UTF8_Find(strSearch.GetBuffer(), nStart));
}

// ---------------------------------------------------------------------------
// sMethod_lastIndexOf @0x82AFC2E0 -- AS String.lastIndexOf(search [, fromIndex]):
// return the index of the last occurrence of `search` at or before `fromIndex`
// (default: the end of the string), or -1. With no arguments it returns undefined.
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_lastIndexOf(AptValue* pThis, int nArgCount)
{
    EAStringC strThis;
    EAStringC strSearch;
    pThis->toString(&strThis);
    if (nArgCount == 0)
        return gpUndefinedValue;

    AptValue* pSearch = gAptActionInterpreter.stackAt(0);
    pSearch->toString(&strSearch);

    int nStart;
    if (nArgCount > 1)
    {
        AptValue* pStart = gAptActionInterpreter.stackAt(1);
        nStart = pStart->toInteger();
    }
    else
    {
        nStart = strThis.GetLength();
    }
    return AptInteger::Create(strThis.LastIndexOf(strSearch.GetBuffer(), nStart));
}

// sMethod_toLowerCase @0x82AFC9E0 -- AS String.toLowerCase(): render this value
// to its string form, UTF8-lowercase it in place, and box the result in a fresh
// AptString. (Takes no arguments.)
AptValue* AptString::sMethod_toLowerCase(AptString* pThis)
{
    EAStringC strValue;
    pThis->toString(&strValue);
    strValue.UTF8_MakeLower();

    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strValue;
    return pResult;
}

// sMethod_toUpperCase @0x82AFCA48 -- AS String.toUpperCase(): render this value
// to its string form, UTF8-uppercase it in place, and box the result in a fresh
// AptString. (Takes no arguments.)
AptValue* AptString::sMethod_toUpperCase(AptString* pThis)
{
    EAStringC strValue;
    pThis->toString(&strValue);
    strValue.UTF8_MakeUpper();

    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strValue;
    return pResult;
}

// The substring natives below (slice / substring / substr) take their extract from EAStringC::UTF8_Mid(first, count), the
// member ARTIST keeps at 0x82AE8ED8 (an unnamed export; EAString.cpp holds its body): `sString.UTF8_Mid(nStart, nEnd - nStart)`
// in the reference Apt source. This file used to carry a second copy of that body as a static AptUTF8SubString.

// sMethod_slice @0x82AFC3C0 -- AS String.slice(start, end): return the substring
// from character `start` (default -1, i.e. the last char) up to but not including
// `end` (default a huge sentinel == the whole tail). Negative indices count back
// from the end (idx += length); both are then clamped to [0, length]. With no
// arguments the call is malformed -> undefined. The args sit on the native-arg stack.
AptValue* AptString::sMethod_slice(AptString* pThis, int nArgCount)
{
    // The string is the function's first local, ahead of the argument-count test (the reference Apt source declares
    // `AptNativeString sString` first: NATIVE_MEMBER_FUNCTION(AptString, slice)). ARTIST builds it at 0x82AFC3E8 before the
    // test at 0x82AFC3EC and the undefined-value return shares the destructor at 0x82AFC504.
    EAStringC strThis;
    int nStart = -1;
    int nEnd   = 9999999;

    if (nArgCount == 0)
        return gpUndefinedValue;

    if (nArgCount >= 1)
        nStart = gAptActionInterpreter.stackAt(0)->toInteger();
    if (nArgCount >= 2)
        nEnd   = gAptActionInterpreter.stackAt(1)->toInteger();

    pThis->toString(&strThis);
    const int nLength = strThis.UTF8_Size();

    if (nStart < 0) nStart = nLength + nStart;   // a negative index counts back from the end
    if (nEnd   < 0) nEnd   = nLength + nEnd;
    if (nStart < 0) nStart = 0;                  // a negative index beyond the length is clamped to 0
    if (nEnd   < 0) nEnd   = 0;
    if (nStart >= nLength) nStart = nLength;
    if (nEnd   >= nLength) nEnd   = nLength;

    EAStringC strSlice;
    strSlice = strThis.UTF8_Mid(nStart, nEnd - nStart);

    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strSlice;
    return pResult;
}

// sMethod_substring @0x82AFC8B0 -- AS String.substring(start, end): like slice but
// it does NOT treat negatives as from-the-end -- instead it swaps start/end so the
// smaller is first, clamps both to >= 0, then swaps again, before extracting the
// [start, end) character range. With no arguments the call is malformed -> undefined.
AptValue* AptString::sMethod_substring(AptString* pThis, int nArgCount)
{
    EAStringC strThis;   // the first local, ahead of the argument-count test (the reference Apt source: NATIVE_MEMBER_FUNCTION(AptString, substring))
    int nStart = -1;
    int nEnd   = 9999999;
    if (nArgCount == 0)
        return gpUndefinedValue;

    if (nArgCount >= 1)
        nStart = gAptActionInterpreter.stackAt(0)->toInteger();
    if (nArgCount >= 2)
        nEnd   = gAptActionInterpreter.stackAt(1)->toInteger();

    if (nStart > nEnd)
    {
        int nTemp = nEnd;
        nEnd = nStart;
        nStart = nTemp;
    }
    if (nStart < 0) nStart = 0;
    if (nEnd   < 0) nEnd   = 0;
    if (nStart > nEnd)
    {
        int nTemp = nEnd;
        nEnd = nStart;
        nStart = nTemp;
    }

    pThis->toString(&strThis);
    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strThis.UTF8_Mid(nStart, nEnd - nStart);
    return pResult;
}

// ---------------------------------------------------------------------------
// sMethod_substr @0x82AFCE5C (PS3 EXTERNAL DecFIGS 0xF41074) -- the legacy AS
// String.substr(start, length): the COUNT-based cousin of slice/substring. Return
// `length` characters starting at character `start`. A negative `start` counts back
// from the end (start += UTF8 length). With no `length` argument the slice runs to
// the end of the string. With no arguments at all the call is malformed -> undefined.
// The args sit on the native-arg stack (top == start, next == length).
//
// DECOMPILED from the PS3 body: a2 is the script arg count (undefined when 0); start
// is toInteger(arg-stack top), defaulting -1; the second arg's toInteger is the
// length; the negative-start fold is `if (start < 0) start += UTF8_Size`; the extract
// is EAStringC::UTF8_Mid(start, length) (ARTIST 0x82AE8ED8; a missing/large length runs
// to the end, matching the PS3 one-arg UTF8_Mid tail).
// ---------------------------------------------------------------------------
AptValue* AptString::sMethod_substr(AptString* pThis, int nArgCount)
{
    EAStringC strThis;   // the first local, ahead of the argument-count test (the reference Apt source: NATIVE_MEMBER_FUNCTION(AptString, substr))
    int nStart  = -1;
    int nLength = 9999999;   // no length arg -> run to the end (PS3 one-arg UTF8_Mid)
    if (nArgCount == 0)
        return gpUndefinedValue;

    if (nArgCount >= 1)
        nStart  = gAptActionInterpreter.stackAt(0)->toInteger();
    if (nArgCount >= 2)
        nLength = gAptActionInterpreter.stackAt(1)->toInteger();

    pThis->toString(&strThis);
    const int nUtf8Size = strThis.UTF8_Size();

    // PS3 (0xF41074): v10 = start + UTF8_Size; if (start < 0) start = v10 (negative -> from
    // end). NB there is NO clamp-to-0 here: a still-negative start is passed straight into
    // UTF8_Mid, whose own `iCount -= iStart; iStart = 0` GROWS the count to preserve
    // the end. Pre-clamping start to 0 (without growing nLength) would drop |start+size| chars.
    if (nStart < 0)
        nStart += nUtf8Size;

    AptString* pResult = AptString::Create("");
    *pResult->GetInternalString() = strThis.UTF8_Mid(nStart, nLength);   // start + COUNT
    return pResult;
}

// sMethod_split @0x82AFC518 -- AS String.split(separator, limit). Always returns
// a freshly-allocated AptArray.
//
//  * No args            -> a one-element array holding the whole string value.
//  * separator present  -> the source is split on the separator (limit caps the
//                          number of pieces; default 999999):
//        - a non-empty separator splits on each occurrence, the trailing
//          remainder forming the final piece;
//        - an empty separator splits into individual UTF8 characters.
//
// The source string is reached through c_string() (which unwraps a boxed
// StringObject to its primitive String), then its embedded EAStringC.
AptValue* AptString::sMethod_split(AptString* pThis, int nArgCount)
{
    // The reference's text (AptString.cpp:346): ARTIST's split reads each character with UTF8_ReadCharacter and
    // builds the one-character strings with UTF8_Initialize (0x82AFC644, 0x82AFC660), and finds separators with
    // the ASCII Find (0x82AFC6E0).
    AptArray* pArray = new AptArray();
    if (nArgCount == 0)
    {
        pArray->set(0, pThis);
    }
    else if (nArgCount >= 1)
    {
        EAStringC sSeps;
        AptValue* pStr = gAptActionInterpreter.stackAt(0);
        int32_t nLimit = 999999;
        pStr->toString(&sSeps);

        if (nArgCount >= 2)
        {
            nLimit = gAptActionInterpreter.stackAt(1)->toInteger();
        }

        EAStringC localString(*pThis->c_string()->GetInternalString());

        // The size in ASCII mode: the separator is searched byte-wise, so a UTF8 count would be wrong.
        int32_t nSepSize = sSeps.Size();

        if (nSepSize == 0)   // no separators: one character per array element
        {
            int32_t iChar, i;
            const char* pBuffer = localString.c_str();
            for (i = 0; i < nLimit; ++i)
            {
                pBuffer = EAStringC::UTF8_ReadCharacter(pBuffer, &iChar);
                if (iChar == 0)
                {
                    break;
                }
                EAStringC subString;
                subString.UTF8_Initialize(iChar);
                AptString* pTemp = AptString::Create();
                pTemp->cpy(subString.c_str());
                pArray->set(i, pTemp);
            }
        }
        else
        {
            int32_t index;
            int32_t lastIndex = 0;
            int32_t i = 0;
            const char* pLocalBuffer = localString.c_str();
            for (; i < nLimit; )
            {
                index = localString.Find(sSeps.c_str(), lastIndex);
                if (index == -1)
                {
                    AptString* pTemp = AptString::Create();
                    EAStringC subString;
                    if (lastIndex != index)
                    {
                        // append the remainder only when it is not empty (the size is explicit: the text has no
                        // terminator at the cut)
                        subString.Append(localString.c_str() + lastIndex, index - lastIndex);
                    }
                    pTemp->cpy(&subString);
                    pArray->set(i, pTemp);
                    break;
                }
                AptString* pTemp = AptString::Create();
                EAStringC subString;
                subString.Append(pLocalBuffer + lastIndex, index - lastIndex);
                pTemp->cpy(&subString);
                pArray->set(i, pTemp);
                ++i;
                lastIndex = index + nSepSize;
            }
        }
    }

    return pArray;
}

// ===========================================================================
// Pooled lifecycle: Create / Destroy   (the StringPool recycling spine).
//
// AptString values are recycled through a singly-linked free list whose head is
// the X360 global off_8324E4FC. Create pops a node (or, when the list is empty,
// allocates a fresh one from the non-GC value pool and constructs it); Destroy
// pushes a node back onto the list (releasing an over-large buffer first). Both
// mutate the free list under the Apt non-GC value-pool spin lock (X360
// unk_8324E8E8 -- a separate lock from the GC flag lock in AptValue.cpp).
// ===========================================================================

// ---------------------------------------------------------------------------
// Create @0x82AEDC18 -- hand back an AptString holding szValue.
//
// X360 control flow:
//   * Free list empty (off_8324E4FC == 0): allocate 16 bytes from the non-GC
//     pool (off_8324D808 == gpNonGCPoolManager) and run the ctor; return it (or
//     null if the pool is dry).
//   * Otherwise (under the pool lock): take the head node, mark it queued in the
//     GC deferred-release vector (SetReleaseAtEnd); if that vector has room push
//     the node, else undo (ClearReleaseAtEnd). Reset the node's embedded string
//     buffer when it still owns a real (non-empty-sentinel) one, unlink the node
//     (head = node->mpNext), copy szValue in when non-empty, and return it.
// ---------------------------------------------------------------------------
AptString* AptString::Create(const char* szValue)
{
    // The free list is tested before the lock is taken and again under it (0x82AEDC34, 0x82AEDC88).
    if (StringPool::spFirstFree != 0)
    {
        while (!StringPool::sTemporaryLock.SetValueConditional(1, 0)) {}

        AptString* pNode = StringPool::spFirstFree;
        if (pNode != 0)
        {
            // Queue the recycled node in the deferred-release vector, or take the mark back when it is full.
            pNode->SetReleaseAtEnd();
            gpValuesToRelease->PushValue(pNode);

            // Empty the kept buffer in place.
            if (!pNode->str.IsEmpty())
                pNode->str.ReserveSize(0);

            StringPool::spFirstFree = pNode->mpNext;

            if (*szValue != 0)
                pNode->cpy(szValue);

            StringPool::sTemporaryLock.SetValue(0);
            return pNode;
        }

        StringPool::sTemporaryLock.SetValue(0);
    }

    return new AptString(szValue);
}

// ---------------------------------------------------------------------------
// Destroy @0x82AE8218 -- return this node to the recycle free list.
//
// Under the pool lock: push the node onto the free list (node->mpNext = head;
// head = node). Release buffers with capacity above 33 bytes and reset their
// strings to the shared empty value.
// ---------------------------------------------------------------------------
void AptString::Destroy()
{
    while (!StringPool::sTemporaryLock.SetValueConditional(1, 0)) {}

    // Push onto the free list head.
    mpNext = StringPool::spFirstFree;
    StringPool::spFirstFree = this;

    if (str.IsEnoughSize(MAX_SIZE_KEPT_TEMP_STRING + 1))
        str.Clear();

    StringPool::sTemporaryLock.SetValue(0);
}

// ===========================================================================
// objectMemberLookup @0x82AFCAB0 -- resolve an AS member/method name on a String.
//
// Run the gperf recognizer (StringMembersIndex::in_word_set) over the requested
// name; on a hit, dispatch on its member id. The "length" member computes a fresh
// boxed integer (the UTF-8 character count of the rendered value). Each method
// member returns a process-wide cached AptNativeFunction wrapping the matching
// sMethod_* native, lazily built on first use (GC-rooted + AddRef'd so the GC
// keeps it alive). A miss (or no name) returns 0.
// ===========================================================================

// The native method objects are shared by all AptString instances.
AptNativeFunction* AptString::psMethod_charAt = 0;   // ARTIST 0x8324E4B8
AptNativeFunction* AptString::psMethod_charCodeAt = 0;   // ARTIST 0x8324E4BC
AptNativeFunction* AptString::psMethod_concat = 0;   // ARTIST 0x8324E4C0
AptNativeFunction* AptString::psMethod_fromCharCode = 0;   // ARTIST 0x8324E4C4
AptNativeFunction* AptString::psMethod_indexOf = 0;   // ARTIST 0x8324E4C8
AptNativeFunction* AptString::psMethod_lastIndexOf = 0;   // ARTIST 0x8324E4CC
AptNativeFunction* AptString::psMethod_slice = 0;   // ARTIST 0x8324E4D0
AptNativeFunction* AptString::psMethod_split = 0;   // ARTIST 0x8324E4D4
AptNativeFunction* AptString::psMethod_substr = 0;   // ARTIST 0x8324E4D8
AptNativeFunction* AptString::psMethod_substring = 0;   // ARTIST 0x8324E4DC
AptNativeFunction* AptString::psMethod_toLowerCase = 0;   // ARTIST 0x8324E4E0
AptNativeFunction* AptString::psMethod_toUpperCase = 0;   // ARTIST 0x8324E4E4

AptValue* AptString::objectMemberLookup(AptValue* const pContext,
                                        const AptNativeString* const pName) const
{
    const StringMembersIndex::Entry* pEntry =
        pContext ? StringMembersIndex::in_word_set(pName->GetBuffer(), pName->GetLength()) : 0;
    if (pEntry == 0)
        return 0;

    // The entry carries a 1-based member id; the jump table word_82145380 lists the blocks in this order.
    switch (pEntry->nIndex)
    {
    case 1:   // "length": the UTF-8 character count of the rendered value (loc_82AFCB24)
    {
        EAStringC strValue;
        pContext->toString(&strValue);
        return AptInteger::Create(strValue.UTF8_Size());
    }

    case 2:
        if (!psMethod_charAt)
        {
            psMethod_charAt = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_charAt));
            psMethod_charAt->setGCRoot(1);
            psMethod_charAt->AddRef();
        }
        return psMethod_charAt;

    case 3:
        if (!psMethod_charCodeAt)
        {
            psMethod_charCodeAt = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_charCodeAt));
            psMethod_charCodeAt->setGCRoot(1);
            psMethod_charCodeAt->AddRef();
        }
        return psMethod_charCodeAt;

    case 4:
        if (!psMethod_concat)
        {
            psMethod_concat = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_concat));
            psMethod_concat->setGCRoot(1);
            psMethod_concat->AddRef();
        }
        return psMethod_concat;

    case 5:
        if (!psMethod_fromCharCode)
        {
            psMethod_fromCharCode = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_fromCharCode));
            psMethod_fromCharCode->setGCRoot(1);
            psMethod_fromCharCode->AddRef();
        }
        return psMethod_fromCharCode;

    case 6:
        if (!psMethod_indexOf)
        {
            psMethod_indexOf = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_indexOf));
            psMethod_indexOf->setGCRoot(1);
            psMethod_indexOf->AddRef();
        }
        return psMethod_indexOf;

    case 7:
        if (!psMethod_lastIndexOf)
        {
            psMethod_lastIndexOf = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_lastIndexOf));
            psMethod_lastIndexOf->setGCRoot(1);
            psMethod_lastIndexOf->AddRef();
        }
        return psMethod_lastIndexOf;

    case 8:
        if (!psMethod_slice)
        {
            psMethod_slice = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_slice));
            psMethod_slice->setGCRoot(1);
            psMethod_slice->AddRef();
        }
        return psMethod_slice;

    case 9:
        if (!psMethod_split)
        {
            psMethod_split = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_split));
            psMethod_split->setGCRoot(1);
            psMethod_split->AddRef();
        }
        return psMethod_split;

    case 10:
        if (!psMethod_substr)
        {
            psMethod_substr = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_substr));
            psMethod_substr->setGCRoot(1);
            psMethod_substr->AddRef();
        }
        return psMethod_substr;

    case 11:
        if (!psMethod_substring)
        {
            psMethod_substring = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_substring));
            psMethod_substring->setGCRoot(1);
            psMethod_substring->AddRef();
        }
        return psMethod_substring;

    case 12:
        if (!psMethod_toLowerCase)
        {
            psMethod_toLowerCase = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_toLowerCase));
            psMethod_toLowerCase->setGCRoot(1);
            psMethod_toLowerCase->AddRef();
        }
        return psMethod_toLowerCase;

    case 13:
        if (!psMethod_toUpperCase)
        {
            psMethod_toUpperCase = new AptNativeFunction(reinterpret_cast<AptExtFunctionPtr>(&AptString::sMethod_toUpperCase));
            psMethod_toUpperCase->setGCRoot(1);
            psMethod_toUpperCase->AddRef();
        }
        return psMethod_toUpperCase;

    default:
        return 0;
    }
}

// ---------------------------------------------------------------------------
// CleanNativeFunctions @0x82AD7A78 -- Apt shutdown teardown: Release every cached
// String method value (vtable slot +4 == Release) and null its cache slot, in the
// X360's order (off_8324E4B8 .. off_8324E4E4). Called by AptUpdateShutdown.
// ---------------------------------------------------------------------------
void AptString::CleanNativeFunctions()
{
    if (psMethod_charAt)
    {
        psMethod_charAt->Release();
        psMethod_charAt = 0;
    }
    if (psMethod_charCodeAt)
    {
        psMethod_charCodeAt->Release();
        psMethod_charCodeAt = 0;
    }
    if (psMethod_concat)
    {
        psMethod_concat->Release();
        psMethod_concat = 0;
    }
    if (psMethod_fromCharCode)
    {
        psMethod_fromCharCode->Release();
        psMethod_fromCharCode = 0;
    }
    if (psMethod_indexOf)
    {
        psMethod_indexOf->Release();
        psMethod_indexOf = 0;
    }
    if (psMethod_lastIndexOf)
    {
        psMethod_lastIndexOf->Release();
        psMethod_lastIndexOf = 0;
    }
    if (psMethod_slice)
    {
        psMethod_slice->Release();
        psMethod_slice = 0;
    }
    if (psMethod_split)
    {
        psMethod_split->Release();
        psMethod_split = 0;
    }
    if (psMethod_substr)
    {
        psMethod_substr->Release();
        psMethod_substr = 0;
    }
    if (psMethod_substring)
    {
        psMethod_substring->Release();
        psMethod_substring = 0;
    }
    if (psMethod_toLowerCase)
    {
        psMethod_toLowerCase->Release();
        psMethod_toLowerCase = 0;
    }
    if (psMethod_toUpperCase)
    {
        psMethod_toUpperCase->Release();
        psMethod_toUpperCase = 0;
    }
}

// StringMembersIndex is defined in SDKs/Packages/Apt/2.00.00/source/AptValue/AptString.cpp.
