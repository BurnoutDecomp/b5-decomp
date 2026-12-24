// The interpreter's native Boolean, integer and floating-point conversions.

#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"   // the boxed String (the c_string / toString unwrap)
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include "SDKs/EATech/include/Apt/AptNativeHash.h"   // AptNativeHash / AptHashItem (urlEncode walk)
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"   // the wrapped-callback read (toString native-function arm)
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"   // gAptActionInterpreter.getName (MC name path)
#include "SDKs/EATech/include/Apt/AptMovie.h"   // homes the AptValue_toInteger thunk
#include "SDKs/EATech/include/Apt/AptCIH.h"            // GetCharacterInst (the CIH toString arm)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"  // GetTypeTag (the CIH toString arm)
#include "SDKs/EATech/include/Apt/AptArray.h"          // AptArray::toString (the array join arm)

#include <cstdio>    // sprintf (the "[Type=0x%X]" / "%d" / "%f" / "%p" renders)
#include <cstring>   // strcmp (the "_proto__" / "type" key compares)
#include <cmath>     // fmodf (the float "integral?" test)
#include <cstdlib>   // strtol
#include <climits>

extern AptValue*    gpUndefinedValue;
extern int gnAptSwfVersion;
// Keep one epilogue per conversion dispatch as in ARTIST.
#if defined(_XBOX) && defined(_MSC_VER)
#endif

// The native CRT parses floating-point text before converting it to float.
float Apt_atoff(const char* pStr)
{
    return static_cast<float>(atof(pStr));
}

// Unwrap a string operand after its type has been selected.
static inline AptString* GetStringOperand(const AptValue* pValue)
{
    if (pValue->getVtblIndex() == AptVFT_StringValue)
        return const_cast<AptString*>(static_cast<const AptString*>(pValue));
    return static_cast<AptString*>(static_cast<const AptStringObject*>(pValue)->GetBoxedString());
}

// The reference body (AptValue.cpp:709) asserts isString() and then picks the value itself (AptVFT_StringValue) or the
// boxed string, with no null arm: ARTIST expands it in AptActionInterpreter::valueToObject (0x82B08058..0x82B08060,
// `cmpwi r10,1 ; beq ; lwz r31,0x20(r31)`).
AptString* AptValue::c_string() const
{
    return GetStringOperand(this);
}

// SWF 7 uses string emptiness, while earlier versions test the numeric value.
bool AptValue::toBool() const
{
    switch (getVtblIndex())
    {
    case AptVFT_StringValue:
    case AptVFT_StringObject:
        if (gnAptSwfVersion == 7)
            return !GetStringOperand(this)->GetInternalString()->IsEmpty();
        else
        {
            const EAStringC& rString = *GetStringOperand(this)->GetInternalString();
            if (rString.GetInternalSize() > 2 && rString.GetBuffer()[0] == '0' && rString.GetBuffer()[1] == 'x')
                return strtol(rString.GetBuffer(), 0, 16) != 0;
            return Apt_atoff(GetStringOperand(this)->GetInternalString()->GetBuffer()) != 0.0f;
        }
    case AptVFT_Boolean:
        return c_boolean()->GetBool();
    case AptVFT_Float:
        return c_float()->GetFloat() != 0.0f;
    case AptVFT_Integer:
        return c_integer()->GetInt() != 0;
    default:
        return this != gpUndefinedValue;
    }
}

int AptValue::toInteger() const
{
    if (!getIsDefined())
        return 0;

    switch (getVtblIndex())
    {
    case AptVFT_StringObject:
    case AptVFT_StringValue:
    {
        const EAStringC& rString = *GetStringOperand(this)->GetInternalString();
        if (rString.GetInternalSize() > 2 && rString.GetBuffer()[0] == '0' && rString.GetBuffer()[1] == 'x')
            return strtol(rString.GetBuffer(), 0, 16);
        return atoi(rString.GetBuffer());
    }
    case AptVFT_Boolean:
        return c_boolean()->GetBool();
    case AptVFT_Integer:
        return c_integer()->GetInt();
    case AptVFT_Float:
    {
        const float fValue = c_float()->GetFloat();
        if (fValue > static_cast<float>(INT_MAX))
            return INT_MAX;
        if (fValue < static_cast<float>(INT_MIN))
            return INT_MIN;
        return static_cast<int32_t>(fValue);
    }
    default:
        return this != gpUndefinedValue;
    }
}

float AptValue::toFloat() const
{
    if (!getIsDefined())
        return 0.0f;

    switch (getVtblIndex())
    {
    case AptVFT_StringValue:
    case AptVFT_StringObject:
        return Apt_atoff(GetStringOperand(this)->GetInternalString()->GetBuffer());
    case AptVFT_Boolean:
        return c_boolean()->GetBool() ? 1.0f : 0.0f;
    case AptVFT_Integer:
        return static_cast<float>(c_integer()->GetInt());
    case AptVFT_Float:
        return c_float()->GetFloat();
    default:
        return this != gpUndefinedValue ? 1.0f : 0.0f;
    }
}

#if defined(_XBOX) && defined(_MSC_VER)
#endif

// AptValue_toInteger removed -- it was a null-guarding forwarder to the real
// member AptValue::toInteger() @0x7F2CF4 (defined above in this file). Its sole
// call site (AptMovie::labelToFrame) now calls pValue->toInteger() directly under
// its existing null guard.


// ===========================================================================
// AptValue string rendering -- the value-layer renderer the conversion/opcode
// layers call. DECOMPILED from the X360 ARTIST.XEX:
//     AptValue::toString              @0x82AF8FA0
//     AptValue::Append_ToString       @0x82AF9668
//     AptValue::urlEncodeCustomRender @0x82AF9410
//
// The toString jump table (X360 byte_82145338, keyed by meValueType-1, then a
// 0x40-entry computed-goto at loc_82AF903C) and every rodata string/format
// constant were read directly from the decrypted ARTIST XEX rodata; the per-type
// renders below are that table verbatim. EA SDK identifiers kept verbatim.
// ===========================================================================

// ---------------------------------------------------------------------------
// The renderer's runtime symbols, and their treatment:
//   gAptActionInterpreter  -- the shared AS interpreter (X360 dword_8324E760,
//       defined in AptGlobals.cpp); the MovieClip-instance-name path renders
//       through its getName() path builder.
//   The EAStringC `true`/`false`/`undefined` runtime string singletons the X360
//       assigns from StaticStringHelperT statics (dword_8324E6C4 / dword_8324E620 /
//       dword_8324E6C8) are modelled by assigning the literal text -- the same
//       observable string -- rather than referencing the private empty-string
//       sentinel s_EmptyInternalData (noted per use below).
//   AptArray::toString is private; the X360 calls it directly across the inlined
//       TU -- modelled by the AptValue friendship in AptArray.h (called directly below).
// ---------------------------------------------------------------------------
extern AptActionInterpreter gAptActionInterpreter;                 // dword_8324E760

// ---------------------------------------------------------------------------
// toString @0x82AF8FA0 -- render this value into *pOut as an ActionScript string.
//
// X360 control flow, verbatim:
//   * an undefined value (mbIsDefined == 0): in SWF v7 (dword_8324E530 == 7) assign
//     the "undefined" string, otherwise assign the empty string;
//   * a defined value dispatches on meValueType through byte_82145338 -- the cases
//     below are the exact table targets (string/bool/int/float/array/the bracketed
//     [Type] placeholders/the CIH recurse/the MovieClip instance-name path).
// ---------------------------------------------------------------------------
void AptValue::toString(EAStringC* pOut) const
{
    AptValue* const pThis = const_cast<AptValue*>(this);

    if (!getIsDefined())
    {
        // SWF 7 spells an undefined value out; earlier versions render nothing.
        if (gnAptSwfVersion == 7)
            *pOut = *StringPool::GetString(StringPool::KU_NAME_UNDEFINED);
        else
            pOut->Clear();
        return;
    }

    char szBuf[128];   // the one scratch every number and the default share (r1+0x60)

    switch (getVtblIndex())
    {
    case AptVFT_StringValue:
    case AptVFT_StringObject:
        *pOut = *GetStringOperand(this)->GetInternalString();
        break;

    case AptVFT_Boolean:
        if (c_boolean()->GetBool())
            *pOut = *StringPool::GetString(StringPool::KU_NAME_TRUE);
        else
            *pOut = *StringPool::GetString(StringPool::KU_NAME_FALSE);
        break;

    case AptVFT_Integer:
        sprintf(szBuf, "%d", c_integer()->GetInt());
        *pOut = szBuf;
        break;

    case AptVFT_Float:
        // A float without a fraction renders as an integer.
        if (fmodf(c_float()->GetFloat(), 1.0f) == 0.0f)
            sprintf(szBuf, "%d", static_cast<int>(c_float()->GetFloat()));
        else
            sprintf(szBuf, "%f", c_float()->GetFloat());
        *pOut = szBuf;
        break;

    case AptVFT_Array:
        static_cast<AptArray*>(pThis)->toString(pOut, ",");
        break;

    case AptVFT_NativeFunction:
        sprintf(szBuf, "[native function 0x%p]", static_cast<AptNativeFunction*>(pThis)->GetFunction());
        *pOut = szBuf;
        break;

    case AptVFT_ScriptFunction1:
    case AptVFT_ScriptFunction2:
    case AptVFT_ScriptFunctionByteCodeBlock:
        *pOut = "[function]";
        break;

    case AptVFT_Key:
    case AptVFT_Global:
    case AptVFT_ScriptColour:
    case AptVFT_Object:
    case AptVFT_Mouse:
    case AptVFT_TextFormat:
    case AptVFT_Stage:
        *pOut = "[object Object]";
        break;

    case AptVFT_XmlNode:
    case AptVFT_Xml:
    case AptVFT_XmlAttributes:
        *pOut = "[object]";
        break;

    case AptVFT_Prototype:
        *pOut = "[object (prototype)]";
        break;

    case AptVFT_Date:
        // ARTIST calls this same function on the same value (0x82AF9168..0x82AF9170).
        pThis->toString(pOut);
        break;

    case AptVFT_MovieClip:
        *pOut = "[MovieClip]";
        break;

    case AptVFT_Register:
        *pOut = "[Register]";
        break;

    case AptVFT_Lookup:
        *pOut = "[Lookup]";
        break;

    case AptVFT_Extern:
        *pOut = "[Extern]";
        break;

    case AptVFT_FrameStack:
        *pOut = "[FrameStack]";
        break;

    case AptVFT_Extension:
        *pOut = "[Extension]";
        break;

    case AptVFT_GlobalExtension:
        *pOut = "[GlobalExtension]";
        break;

    case AptVFT_Error:
        // AptError::mMessage at +0x20 (addi r4,r30,0x20 at 0x82AF91E8); the member is private to AptError.
        *pOut = *reinterpret_cast<EAStringC*>(reinterpret_cast<char*>(pThis) + 0x20);
        break;

    case AptVFT_CharacterInstHandle:
    {
        // A handle without an instance renders its own name (0x82AF91F8 branches to the +8 string).
        const AptCIH* const pCIH = static_cast<const AptCIH*>(this);
        if (pCIH->GetCharacterInst())
        {
            if (pCIH->IsSpriteInstBase()
                || pCIH->GetCharacterInst()->GetTypeTag() == 4
                || pCIH->GetCharacterInst()->GetTypeTag() == 2
                || pCIH->GetCharacterInst()->GetTypeTag() == 10
                || pCIH->GetCharacterInst()->GetTypeTag() == 15)
            {
                gAptActionInterpreter.getName(pThis, pOut);
            }
            else if (pCIH->GetCharacterInst()->GetTypeTag() == 1)
            {
                *pOut = "Shape Instance";
            }
            else
            {
                *pOut = "No Instance Name";
            }
        }
        else
        {
            *pOut = pCIH->mInstanceName;
        }
        break;
    }

    default:
        sprintf(szBuf, "[Type=0x%X]", getVtblIndex());
        *pOut = szBuf;
        break;
    }
}

// ---------------------------------------------------------------------------
// toString(char*) @0x82AFCFC8 -- ARTIST's body builds an empty EAStringC (the empty-string
// sentinel 0x82F72FF8), calls toString(EAStringC*) on it, copies its characters byte by
// byte up to and including the terminator into the caller's buffer, and drops the string
// (DecreaseInternalRefCount). No DWARF entry covers it.
// ---------------------------------------------------------------------------
void AptValue::toString(char* szBuf) const
{
    EAStringC lString;
    toString(&lString);
    strcpy(szBuf, lString.GetBuffer());
}

// ---------------------------------------------------------------------------
// Append_ToString @0x82AF9668 -- append this value's string form to *pOut.
//
// X360: a defined string-typed value (meValueType 1, or the boxed 0x21) appends
// its own embedded EAStringC directly (operator+=); any other value is rendered
// via toString into a scratch and that scratch is appended. The scratch fast-path
// (when *pOut is already the empty sentinel) renders straight into *pOut.
// ---------------------------------------------------------------------------
void AptValue::Append_ToString(EAStringC* pOut) const
{
    AptValue* const pThis = const_cast<AptValue*>(this);

    // X360 0x82AF9678: v4 = (type<<25)>>25; the value is an appendable string when
    // it is type 1 or 0x21 AND mbIsDefined ((v2>>27)&1).
    const AptVirtualFunctionTable_Indices eType = getVtblIndex();
    const bool lbAppendableString =
        (eType == AptVFT_StringValue || eType == AptVFT_StringObject) && getIsDefined();

    if (lbAppendableString)
    {
        // X360: a primitive string appends *(this+8); a boxed string indirects
        // through *(this+0x20) first. x64 OFFSET FIX: those are CONSOLE byte
        // offsets -- the embedded EAStringC lives at the console's +8 only because
        // AptValue is 8 bytes there (4-byte vtbl + 4-byte mnValueData). On x64 the base
        // is 16 bytes (8-byte vtbl + mnValueData + pad), so the string is at +0x10; the
        // literal +8 read {mnValueData, pad} as an EAStringC -> m_pData = pad(0xBAADF00D
        // uninit)<<32 | mnValueData -> AV in operator+=/IncreaseInternalRefCount. Use
        // the named accessor (c_string()->GetInternalString()) which resolves the right
        // member for both the primitive value and the boxed StringObject.
        *pOut += *pThis->c_string()->GetInternalString();   // no null test (0x82AF96BC)
        return;
    }

    // X360 0x82AF96CC: when *pOut already holds the empty-string sentinel, render
    // straight into it; otherwise render into a scratch and append that.
    if (pOut->IsEmpty())
    {
        // X360: *a2 == &unk_82F72FF8 -> toString(this, a2).
        toString(pOut);
        return;
    }

    EAStringC strScratch;       // X360 v8[0] = &unk_82F72FF8 (empty)
    toString(&strScratch);      // X360 AptValue::toString(this, v8)
    *pOut += strScratch;        // X360 EAStringC::operator+=(a2, v8)
}

// ---------------------------------------------------------------------------
// ARTIST 0x82AF92C8. The general encoder uses the hash directly and omits
// the two internal prototype names.
EAStringC AptValue::urlEncode()
{
    EAStringC strOut;
    if (!getIsDefined())
        return strOut;

    AptNativeHash* pHash = GetNativeHashVirtual();
    if (!pHash)
        return strOut;

    EAStringC strValue;
    for (AptHashItem* pItem = pHash->GetFirstItem(); pItem; pItem = pHash->GetNextItem(pItem))
    {
        if (pItem->mKey.EqualNoCase(*StringPool::GetString(0)) ||
            pItem->mKey.EqualNoCase(*StringPool::GetString(StringPool::KU_NAME_PROTOTYPE)))
        {
            continue;
        }

        pItem->mpValue->toString(&strValue);
        strOut += pItem->mKey;
        strOut += "=";
        strOut += strValue;
        strOut += "&";
    }
    strOut.EndWithRemove("&");
    return strOut;
}

// ---------------------------------------------------------------------------
// urlEncodeCustomRender @0x82AF9410 -- render this value to its URL-encoded form
// ("key=value&key=value..."). X360: only a defined value that exposes a native
// property hash (vtbl GetNativeHashVirtual, slot +8) produces a body; it walks the
// hash, keeps ONLY the '_'-prefixed keys (0x82AF94A8: a key whose first char is
// not '_' branches straight to the next item), skips the "__proto__"/"_type"
// magic keys (both inline strcmps run from buffer+1) and native-function values,
// and appends "<key>=<value-render>&" per remaining entry, trimming the trailing
// "&". Every other value renders the empty string.
// ---------------------------------------------------------------------------
EAStringC AptValue::urlEncodeCustomRender() const
{
    EAStringC strOut;
    if (!getIsDefined())
        return strOut;

    AptNativeHash* pHash = const_cast<AptValue*>(this)->GetNativeHashVirtual();
    if (!pHash)
        return strOut;

    EAStringC strValue;
    for (AptHashItem* pItem = pHash->GetFirstItem(); pItem; pItem = pHash->GetNextItem(pItem))
    {
        EAStringC strKey = pItem->mKey;   // held by value (0x82AF947C..0x82AF94A4)

        // Only the keys that start with '_' are rendered, without "__proto__" and "_type" (both compares start
        // after the underscore) and without the native functions.
        if (strKey.GetBuffer()[0] == '_'
            && strcmp(strKey.GetBuffer() + 1, "_proto__") != 0
            && strcmp(strKey.GetBuffer() + 1, "type") != 0
            && !pItem->mpValue->isNativeFunction())
        {
            pItem->mpValue->toString(&strValue);
            strOut += strKey;
            strOut += "=";
            strOut += strValue;
            strOut += "&";
        }
    }
    strOut.EndWithRemove("&");
    return strOut;
}
