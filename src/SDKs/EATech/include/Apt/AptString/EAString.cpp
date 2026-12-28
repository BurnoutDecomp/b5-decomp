// ===========================================================================
// EATech Apt -- EAStringC core out-of-line bodies.
//
// DECOMPILED from the PS3 EXTERNAL ELF (full GCC-mangled Apt symbol table) and
// cross-checked against X360 ARTIST. Addresses below are the PS3 External
// (_ZN9EAStringC...) offsets. This brings the foundational ref-counted string to
// life: construction/copy/destruction, the refcount machinery, the
// allocate/init/change-buffer path, the case-insensitive hash, length/c_str/
// compare/assign. The large text-manipulation suite (Append/Format/Insert/
// Replace/Trim*/Make*/Find*/UTF8_*/Left/Right/Mid/StartWith*/EndWith*/operator+)
// stays DECLARED-only in the header and is bodied on demand as an engine path
// needs it (leaf-first) -- the linker only needs bodies for what is actually
// called.
//
// ARTIST uses the first 32-bit header word for interrupt-masked refcount
// updates and the native DOGMA pool for every allocated string buffer.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE85D0 and 0x82AE8928.

#include "SDKs/EATech/include/Apt/AptString/EAString.h"

#include "SDKs/EATech/include/Apt/AptDefine.h"   // gpNonGCPoolManager
#include "SDKs/EATech/Apt/DogmaAllocator.h"        // DOGMA_PoolManager::Allocate/Deallocate

#include <cstring>   // strlen/strcmp/memcpy/memmove/memset/memcmp/strstr/strchr
#include <xtl.h>   // native interrupt-masked 32-bit InterlockedExchangeAdd
#include <cctype>    // tolower/toupper (the UTF8_Make{Lower,Upper} case fold)
#include <cstdarg>   // va_start/va_end (the Format varargs collection)
#include <cstdio>    // vsnprintf (the Format/vsFormat printf core)
#include <string.h>  // _stricmp (MSVC strcasecmp, for the case-insensitive compares)

// ---------------------------------------------------------------------------
// Statics.
//   s_EmptyInternalData : the shared empty string. 8-byte StringDataC header
//   (refcount/size/maxsize/hash) followed by one NUL byte. ARTIST 0x82F72FF8
//   initializes the big-endian reference count to 0x0101 and the other fields to zero.
//   sAptCallbacks       : the Apt user-function table, recorded by MemInitialize
//   (used by Format/vsFormat); null until then.
// ---------------------------------------------------------------------------
char              EAStringC::s_EmptyInternalData[8 + 1] = { 0x01, 0x01 };
AptUserFunctions* EAStringC::sAptCallbacks              = 0;

// ---------------------------------------------------------------------------
// Refcount machinery.  PS3 External 0x7E9B20 / 0x7F49B8.
// ---------------------------------------------------------------------------
void EAStringC::IncreaseInternalRefCount()
{
    if (m_pData != reinterpret_cast<DebugDataC*>(&s_EmptyInternalData))
        _InterlockedExchangeAdd(
            reinterpret_cast<volatile long*>(&m_pData->m_uRefCount), 0x10000);
}

// Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST keeps this release
// out of line (0x82AE3358, 92 B) and calls it from 267 sites, including the tail branch of
// ~EAStringC (0x8284691C) and the call in AptString's scalar deleting destructor (0x82AE5C6C);
// ~EAStringC itself is inlined into its callers. The XDK at /O2 would inline this body into
// ~EAStringC, leaving that destructor out of line in every caller. Satisfies 58 functions of
// BB_runtime.Apt.cpp that call it (EAStringC::Left 0x82AE8928, Mid 0x82AE8A20, StringPool::GetFromPool
// 0x82AF2F68, ...; AptCommonShutdown 0x82B0AC08 together with AptValueShutdownRemaining's directive).
// Replace by a faithful form once one passes both checks.
__declspec(noinline) void EAStringC::DecreaseInternalRefCount(StringDataC* const pData)
{
    if (pData == reinterpret_cast<StringDataC*>(&s_EmptyInternalData))
        return;

    const uint32_t uPrevious = static_cast<uint32_t>(_InterlockedExchangeAdd(
        reinterpret_cast<volatile long*>(&pData->m_uRefCount), -0x10000));
    if (((uPrevious - 0x10000u) & 0xFFFF0000u) == 0)
        gpNonGCPoolManager->Deallocate(pData, static_cast<size_t>(pData->m_uMaxSize) + 9);
}

// ---------------------------------------------------------------------------
// Buffer allocate / deallocate / init.  PS3 External 0x7EFDCC / 0x7EC724 / 0x7EFE2C.
// ---------------------------------------------------------------------------
void EAStringC::AllocateBuffer(const uint32_t uSize)
{
    // Round the total block (8 header + uSize chars + 1 null) up to a 4-byte
    // multiple; the usable max char count is the block minus header+null (9).
    const uint32_t nBlock   = (uSize + 12) & 0xFFFFFFFCu;
    const uint16_t uMaxSize = static_cast<uint16_t>(nBlock - 9);

    DebugDataC* const result = static_cast<DebugDataC*>(gpNonGCPoolManager->Allocate(nBlock));

    m_pData              = result;
    result->m_uRefCount  = 1;
    m_pData->m_uMaxSize  = uMaxSize;
}

void EAStringC::DeallocateBuffer(const void* const pBuffer, const uint32_t uSize)
{
    gpNonGCPoolManager->Deallocate(const_cast<void*>(pBuffer), uSize);
}

void EAStringC::InitFromBuffer(const char* const pStrText)
{
    if (*pStrText == '\0')
    {
        // ARTIST 0x82AE35C0 sets the empty sentinel and returns.
        m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
        return;
    }

    const uint32_t uLen = static_cast<uint32_t>(strlen(pStrText));
    AllocateBuffer(uLen);
    m_pData->m_uSize = static_cast<uint16_t>(uLen);
    m_pData->m_uHash = 0;
    memcpy(GetInternalBuffer(), pStrText, uLen + 1);
}

// ARTIST @0x82AE34A0: in-place update or 12.5-percent-slack copy-on-write.
void EAStringC::ChangeBuffer(const uint32_t uSizeToReserve, const uint32_t uOffsetCopy,
                             const uint32_t uSizeCopy, const CBPushZero ePushZero,
                             const uint32_t uInternalSize)
{
    if (GetInternalRefCount() == 1)
    {
        if (uSizeToReserve <= GetInternalMaxSize())
        {
            if (uOffsetCopy)
                memmove(GetInternalBuffer(), GetInternalBuffer() + uOffsetCopy, uSizeCopy);
            SetInternalSize(uInternalSize);
            InvalidateHashValue();
            if (ePushZero)
                GetInternalBuffer()[uInternalSize] = '\0';
            return;
        }
    }

    const char* pOldBuffer = GetInternalBuffer();
    DebugDataC* pOldData = m_pData;
    if (uSizeToReserve != 0)
    {
        AllocateBuffer(uSizeToReserve + uSizeToReserve / 8);
        SetInternalSize(uInternalSize);
        InvalidateHashValue();
        memcpy(GetInternalBuffer(), pOldBuffer + uOffsetCopy, uSizeCopy);
        if (ePushZero)
            GetInternalBuffer()[uInternalSize] = '\0';
    }
    else
    {
        m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
    }
    DecreaseInternalRefCount(pOldData);
}

// ---------------------------------------------------------------------------
// Out-of-line constructors (the inline default/copy/const-char*/EmptyString
// ctors live in the header).  PS3 External 0x7F00D4 / 0x7EFFB4.
// ---------------------------------------------------------------------------
EAStringC::EAStringC(const uint32_t uReservedLength)
{
    if (uReservedLength)
    {
        AllocateBuffer(uReservedLength);
        m_pData->m_uSize     = 0;
        m_pData->m_uHash     = 0;
        GetInternalBuffer()[0] = 0;
    }
    else
    {
        m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
        IncreaseInternalRefCount();
    }
}

EAStringC::EAStringC(const uint32_t cChar, const uint32_t uLength)
{
    if (uLength)
    {
        AllocateBuffer(uLength);
        memset(GetInternalBuffer(), static_cast<int>(cChar), uLength);
        m_pData->m_uSize           = static_cast<uint16_t>(uLength);
        m_pData->m_uHash           = 0;
        GetInternalBuffer()[uLength] = 0;
    }
    else
    {
        m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
        IncreaseInternalRefCount();
    }
}

// ---------------------------------------------------------------------------
// Length / buffer accessors.  PS3 External 0x7EE6C8 / 0x7E6AFC / 0x7E6DC0 /
// 0x7EE6D4 / 0x7DEB6C.
// ---------------------------------------------------------------------------
const char* EAStringC::GetBuffer()    const { return GetInternalBuffer(); }
const char* EAStringC::ConstRawPtr()  const { return GetInternalBuffer(); }
int         EAStringC::Size()         const { return m_pData->m_uSize; }

uint32_t EAStringC::GetInternalMaxSize()  const { return m_pData->m_uMaxSize; }
uint32_t EAStringC::GetInternalRefCount() const { return m_pData->m_uRefCount; }

void EAStringC::SetInternalSize(const uint32_t uSize)         { m_pData->m_uSize     = static_cast<uint16_t>(uSize); }
void EAStringC::SetInternalMaxSize(const uint32_t uMaxSize)   { m_pData->m_uMaxSize  = static_cast<uint16_t>(uMaxSize); }
void EAStringC::SetInternalRefCount(const uint32_t uRefCount) { m_pData->m_uRefCount = static_cast<uint16_t>(uRefCount); }

// ---------------------------------------------------------------------------
// Hash: a case-insensitive FNV-1a folded to 16 bits, with a non-zero sentinel
// (ZERO_HASH) so 0 always means "not yet computed".  PS3 External 0x7DF9EC (the
// static char* form), 0x7E69A4 (member, stores into m_uHash), 0x7F8CA0 (lazy),
// 0x7DEBBC (get), 0x7DEC14 (invalidate).
// ---------------------------------------------------------------------------
uint16_t EAStringC::CalculateHashValue(const char* const pText)
{
    uint32_t uHash = 0x811c9dc5;
    int32_t c;
    const char* pStr = pText;
    while ((c = *pStr++) != 0)
    {
        if (c <= 'Z' && c >= 'A')
            c += 32;
        uHash ^= c;
        uHash *= 0x1000193;
    }
    if (static_cast<uint16_t>(uHash) == 0)
        return ZERO_HASH;
    return static_cast<uint16_t>(uHash);
}

void EAStringC::CalculateHashValue() const
{
    m_pData->m_uHash = CalculateHashValue(GetInternalBuffer());
}

uint16_t EAStringC::UpdateHashValue() const
{
    if (!m_pData->m_uHash)
        m_pData->m_uHash = CalculateHashValue(GetInternalBuffer());
    return m_pData->m_uHash;
}

uint16_t EAStringC::GetHashValue()      const { return m_pData->m_uHash; }
void     EAStringC::InvalidateHashValue() const { m_pData->m_uHash = 0; }

// ---------------------------------------------------------------------------
// Capacity.  PS3 External 0x7F5414 / 0x7F54E0 / 0x7E87A0.
// ---------------------------------------------------------------------------

void EAStringC::Reserve(const int32_t iSize) { ReserveSize(static_cast<uint32_t>(iSize)); }

bool EAStringC::IsEnoughSize(const uint32_t uSize) const
{
    if (uSize < GetInternalMaxSize())
        return true;
    else
        return false;
}

// ---------------------------------------------------------------------------
// Clear / Duplicate.  PS3 External 0x7F5728 / 0x7F5438.
// ---------------------------------------------------------------------------
void EAStringC::Clear()
{
    DecreaseInternalRefCount(m_pData);
    m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
    IncreaseInternalRefCount();
}

// ---------------------------------------------------------------------------
// ClearConstantValue / Invalidate / IsValid / Validate.  X360 0x82ADBE48 /
// 0x82AE6618 / 0x82AD5710 / 0x82ADBE08.
//   ClearConstantValue : repoint at the shared empty block WITHOUT releasing the
//     current one (constant/static strings are not pool-owned, must not be freed).
//   Invalidate         : drop our ref and NULL the pointer (raw null, distinct from
//     Clear which repoints at s_EmptyInternalData). Pairs with IsValid.
//   Validate(const EAStringC&) : adopt another string's block into a just-
//     Invalidate()d slot -- the inc-source half of operator= with NO release of the
//     (stale) current block.
// ---------------------------------------------------------------------------
void EAStringC::ClearConstantValue()
{
    m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
}

void EAStringC::Invalidate()
{
    DecreaseInternalRefCount(m_pData);
    m_pData = 0;
}

void EAStringC::Validate()
{
    m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);
}

void EAStringC::Validate(const EAStringC& strText)
{
    m_pData = strText.m_pData;
    IncreaseInternalRefCount();   // the interlocked refcount bump (see IncreaseInternalRefCount)
}

EAStringC& EAStringC::Duplicate(const EAStringC& strText)
{
    const uint32_t uSize = strText.GetLength();
    ReserveSize(uSize);
    char* const buf = GetInternalBuffer();
    memcpy(buf, strText.GetInternalBuffer(), uSize);
    // ARTIST 0x82AEDE18-0x82AEDE2C uses the same length for the copy and terminator.
    *(buf + uSize)    = 0;
    m_pData->m_uSize  = static_cast<uint16_t>(uSize);
    m_pData->m_uHash  = strText.m_pData->m_uHash;
    return *this;
}

// ---------------------------------------------------------------------------
// Assignment.  PS3 External 0x7F54E8 / 0x7E2AC4.
// ---------------------------------------------------------------------------
EAStringC& EAStringC::operator=(const EAStringC& strText)
{
    // Inc source before dec self -> self-assignment safe.
    // The source is reached through a reference that may write it: ARTIST's callers read their temporary again after the
    // call (0x82AF51D4, 0x82AF8570, 0x82AEC594), so its compiler did not hold the parameter for unwritten.
    // The name strSource is ours: DWARF only declares the operator.
    EAStringC& strSource = const_cast<EAStringC&>(strText);
    strSource.IncreaseInternalRefCount();
    DecreaseInternalRefCount(m_pData);
    m_pData = strSource.m_pData;
    return *this;
}

EAStringC& EAStringC::operator=(const StaticStringHelperT& strStruct)
{
    // A compile-time constant string: point straight at the static StringDataC
    // (no refcount traffic). The buffer follows sd in StaticStringHelperT.
    m_pData = reinterpret_cast<DebugDataC*>(const_cast<StringDataC*>(&strStruct.sd));
    return *this;
}

// ---------------------------------------------------------------------------
// Comparison / indexing.  PS3 External 0x7EE6E0 / 0x7E6B28 / 0x7EEA5C / 0x7FC7A4 /
// 0x7E6B0C / 0x7E6BDC / 0x7EEA38 / 0x7E6C54 / 0x7E6C84.
// ---------------------------------------------------------------------------
bool EAStringC::operator==(const EAStringC& strText) const
{
    if (m_pData->m_uSize != strText.m_pData->m_uSize)
        return false;
    if (m_pData == strText.m_pData)
        return true;
    return memcmp(GetInternalBuffer(), strText.GetInternalBuffer(), m_pData->m_uSize) == 0;
}

bool EAStringC::operator==(const char* const pStrText) const
{
    return strcmp(GetInternalBuffer(), pStrText) == 0;
}

bool EAStringC::operator!=(const EAStringC& strText) const { return !(*this == strText); }
bool EAStringC::operator!=(const char* const pStrText) const
{
    return strcmp(GetInternalBuffer(), pStrText) != 0;
}

// Compare C strings using the XDK inline strcmp implementation.
bool EAStringC::operator<(const char* const pStrText) const
{
    return strcmp(GetBuffer(), pStrText) < 0;
}

bool EAStringC::operator<=(const char* const pStrText) const
{
    return strcmp(GetInternalBuffer(), pStrText) <= 0;
}

bool EAStringC::operator>(const char* const pStrText) const
{
    const bool bLessOrEqual = strcmp(GetBuffer(), pStrText) <= 0;
    return !bLessOrEqual;
}

bool EAStringC::operator>=(const char* const pStrText) const
{
    return strcmp(GetInternalBuffer(), pStrText) >= 0;
}

// @ 0x82AD8650 / 0x82AD86A8: one shared buffer compares equal, otherwise the inline strcmp of the two buffers.
bool EAStringC::operator<(const EAStringC& strText) const
{
    if (m_pData == strText.m_pData)
        return false;
    return strcmp(GetInternalBuffer(), strText.GetInternalBuffer()) < 0;
}

bool EAStringC::operator<=(const EAStringC& strText) const
{
    if (m_pData == strText.m_pData)
        return true;
    return strcmp(GetInternalBuffer(), strText.GetInternalBuffer()) <= 0 ? true : false;
}

// @ 0x82ADC190 (calls 0x82AD86A8) and 0x82ADC1C0 (calls 0x82AD8650).
bool EAStringC::operator>(const EAStringC& strText) const { return !(*this <= strText); }
bool EAStringC::operator>=(const EAStringC& strText) const { return !(*this < strText); }

uint32_t EAStringC::operator[](const int32_t index) const
{
    return static_cast<uint32_t>(static_cast<int32_t>(GetInternalBuffer()[index]));
}

bool EAStringC::Equal(const EAStringC& strText)   const { return *this == strText; }

int32_t EAStringC::Compare(const char* const pStrText) const { return strcmp(GetInternalBuffer(), pStrText); }
int32_t EAStringC::Compare(const EAStringC& strText) const
{
    if (m_pData == strText.m_pData)
        return 0;
    return strcmp(GetInternalBuffer(), strText.GetInternalBuffer());
}

// Case-insensitive compares (console strcasecmp -> MSVC _stricmp).  PS3 External
// 0x7E6C18 / 0x7EEA88 / 0x7E6CD4 / 0x7E6D04 / 0x7E7F88. The NoCase hash form is
// the AptNativeHash probe: same buffer -> equal; different cached (case-folded)
// hash -> not equal; otherwise confirm with _stricmp.
bool EAStringC::EqualNoCase(const char* const pStrText) const
{
    return _stricmp(GetInternalBuffer(), pStrText) == 0;
}

bool EAStringC::EqualNoCase(const EAStringC& strText) const
{
    if (m_pData->m_uSize != strText.m_pData->m_uSize)
        return false;
    if (m_pData == strText.m_pData)
        return true;
    return _stricmp(GetInternalBuffer(), strText.GetInternalBuffer()) == 0;
}

int32_t EAStringC::CompareNoCase(const char* const pStrText) const
{
    return _stricmp(GetInternalBuffer(), pStrText);
}

int32_t EAStringC::CompareNoCase(const EAStringC& strText) const
{
    if (m_pData == strText.m_pData)
        return 0;
    return _stricmp(GetInternalBuffer(), strText.GetInternalBuffer());
}

bool EAStringC::EqualNoCaseHash(const EAStringC& strText) const
{
    if (m_pData == strText.m_pData)
        return true;
    if (m_pData->m_uHash != strText.m_pData->m_uHash)
        return false;
    return _stricmp(GetInternalBuffer(), strText.GetInternalBuffer()) == 0;
}

// ---------------------------------------------------------------------------
// Clear the memory callbacks.
// ---------------------------------------------------------------------------
void EAStringC::MemUninitialize() { sAptCallbacks = 0; }

// ===========================================================================
// Text-manipulation suite (the Apt-driven path: substring / search / append /
// trim / UTF-8). Bodies DECOMPILED from X360 ARTIST and cross-checked against
// the demangled PS3 External ELF (the GCC-mangled _ZNK9EAStringC... symbols,
// which name the StringDataC fields directly). Addresses are noted per group.
//
// All counts/lengths are the named 16-bit StringDataC fields (m_uSize/m_uMaxSize)
// widened to int; the refcount machinery reuses the leaf helpers above (the
// interlocked refcount atomic documented at IncreaseInternalRefCount).
// The substring builders (Left/Mid/Right) follow the console shape exactly: take
// a private reference on the source block, ChangeBuffer the desired slice into a
// throw-away string, then hand its block to *this and release the temp.
// ===========================================================================

// ---------------------------------------------------------------------------
// UTF-8 cursor primitives (static).  X360 0x82AD8818 / 0x82AD8860 / 0x82AD8A88 /
// 0x82AD88D0 / 0x82AD8978.  These are the codec leaf the UTF8_* members ride on.
// ---------------------------------------------------------------------------
int32_t EAStringC::UTF8_GetCharacterSize(const char* const pBuffer)
{
    const unsigned int c = static_cast<unsigned char>(pBuffer[0]);
    if (c <= 0x7F)
        return 1;
    if ((c & 0xE0) == 0xC0)
        return 2;
    // 0xE0 lead -> 3 bytes, anything higher -> 4 bytes.
    return ((c & 0xF0) == 0xE0) ? 3 : 4;
}

int32_t EAStringC::UTF8_GetCharacterSize(const int32_t iCharacter)
{
    if (iCharacter < 0x80)    return 1;
    if (iCharacter < 0x800)   return 2;
    if (iCharacter < 0x10000) return 3;
    return 4;
}

int32_t EAStringC::UTF8_GetCharacter(const char* const pBuffer)
{
    const unsigned int c = static_cast<unsigned char>(pBuffer[0]);
    if (c <= 0x7F)
        return c;
    if ((c & 0xE0) == 0xC0)
        return ((c & 0x1F) << 6) | (static_cast<unsigned char>(pBuffer[1]) & 0x3F);
    if ((c & 0xF0) == 0xE0)
        return ((c & 0xF) << 12) | ((static_cast<unsigned char>(pBuffer[1]) & 0x3F) << 6) |
               (static_cast<unsigned char>(pBuffer[2]) & 0x3F);
    return ((c & 7) << 18) | ((static_cast<unsigned char>(pBuffer[1]) & 0x3F) << 12) |
           ((static_cast<unsigned char>(pBuffer[2]) & 0x3F) << 6) |
           (static_cast<unsigned char>(pBuffer[3]) & 0x3F);
}

const char* EAStringC::UTF8_ReadCharacter(const char* const pBuffer, int32_t* const iCharacter)
{
    const unsigned int c = static_cast<unsigned char>(pBuffer[0]);
    int32_t iCodePoint;
    const char* pNext;
    if (c <= 0x7F)
    {
        iCodePoint = c;
        pNext = pBuffer + 1;
    }
    else if ((c & 0xE0) == 0xC0)
    {
        iCodePoint = ((c & 0x1F) << 6) | (static_cast<unsigned char>(pBuffer[1]) & 0x3F);
        pNext = pBuffer + 2;
    }
    else if ((c & 0xF0) == 0xE0)
    {
        iCodePoint = ((c & 0xF) << 12) | ((static_cast<unsigned char>(pBuffer[1]) & 0x3F) << 6) |
                     (static_cast<unsigned char>(pBuffer[2]) & 0x3F);
        pNext = pBuffer + 3;
    }
    else
    {
        iCodePoint = ((c & 7) << 18) | ((static_cast<unsigned char>(pBuffer[1]) & 0x3F) << 12) |
                     ((static_cast<unsigned char>(pBuffer[2]) & 0x3F) << 6) |
                     (static_cast<unsigned char>(pBuffer[3]) & 0x3F);
        pNext = pBuffer + 4;
    }
    *iCharacter = iCodePoint;
    return pNext;
}

void EAStringC::UTF8_SetCharacter(char* const pBuffer, const int32_t iCharacter)
{
    if (iCharacter < 0x80)
    {
        pBuffer[0] = static_cast<char>(iCharacter);
        return;
    }
    if (iCharacter < 0x800)
    {
        pBuffer[0] = static_cast<char>((iCharacter >> 6) | 0xC0);
        pBuffer[1] = static_cast<char>(0x80 | (iCharacter & 0x3F));
        return;
    }
    if (iCharacter < 0x10000)
    {
        pBuffer[0] = static_cast<char>((iCharacter >> 12) | 0xE0);
        pBuffer[1] = static_cast<char>(0x80 | ((iCharacter >> 6) & 0x3F));
        pBuffer[2] = static_cast<char>(0x80 | (iCharacter & 0x3F));
        return;
    }
    pBuffer[0] = static_cast<char>((iCharacter >> 18) | 0xF0);
    pBuffer[1] = static_cast<char>(0x80 | ((iCharacter >> 12) & 0x3F));
    pBuffer[2] = static_cast<char>(0x80 | ((iCharacter >> 6) & 0x3F));
    pBuffer[3] = static_cast<char>(0x80 | (iCharacter & 0x3F));
}

bool EAStringC::UTF8_IsValid(const int32_t iCharacter)
{
    if (iCharacter > 0x10FFFF)
        return false;
    return true;
}

// Encode a single code point into the (already-reserved) buffer and set the
// string's size to its byte length.  X360 0x82AD8978.
void EAStringC::UTF8_SetOneCharacter(const int32_t iCharacter)
{
    char* pBuffer = GetInternalBuffer();
    if (iCharacter < 0x80)
    {
        pBuffer[0] = static_cast<char>(iCharacter);
        pBuffer[1] = '\0';
        SetInternalSize(1);
    }
    else if (iCharacter < 0x800)
    {
        pBuffer[0] = static_cast<char>((iCharacter >> 6) | 0xC0);
        pBuffer[1] = static_cast<char>((iCharacter & 0x3F) | 0x80);
        pBuffer[2] = '\0';
        SetInternalSize(2);
    }
    else if (iCharacter < 0x10000)
    {
        pBuffer[0] = static_cast<char>((iCharacter >> 12) | 0xE0);
        pBuffer[1] = static_cast<char>(((iCharacter >> 6) & 0x3F) | 0x80);
        pBuffer[2] = static_cast<char>((iCharacter & 0x3F) | 0x80);
        pBuffer[3] = '\0';
        SetInternalSize(3);
    }
    else
    {
        pBuffer[0] = static_cast<char>((iCharacter >> 18) | 0xF0);
        pBuffer[1] = static_cast<char>(((iCharacter >> 12) & 0x3F) | 0x80);
        pBuffer[2] = static_cast<char>(((iCharacter >> 6) & 0x3F) | 0x80);
        pBuffer[3] = static_cast<char>((iCharacter & 0x3F) | 0x80);
        pBuffer[4] = '\0';
        SetInternalSize(4);
    }
    InvalidateHashValue();
}

// ---------------------------------------------------------------------------
// Substring builders.  X360 0x82AE8928 (Left) / 0x82AE8A20 (Mid) / Right (PS3
// External 0x7F67DC).  Each takes a private ref on the source block, copies the
// slice via ChangeBuffer into a temp, then transfers ownership to *this.
// ---------------------------------------------------------------------------
EAStringC EAStringC::Left(const int32_t iCount) const
{
    if (iCount <= 0)
        return EAStringC(EMPTY_STRING);
    if (static_cast<uint32_t>(iCount) >= m_pData->m_uSize)
        return *this;                           // whole string fits -> share the block

    EAStringC temp(*this);                      // private ref on the source block
    temp.ChangeBuffer(iCount, 0, iCount, CB_PUSH_ZERO, iCount);
    return temp;
}

EAStringC EAStringC::Right(const int32_t iCount) const
{
    if (iCount <= 0)
        return EAStringC(EMPTY_STRING);
    const int32_t iOffset = static_cast<int32_t>(m_pData->m_uSize) - iCount;
    if (iOffset <= 0)
        return *this;                           // whole string fits -> share the block

    EAStringC temp(*this);
    temp.ChangeBuffer(iCount, static_cast<uint32_t>(iOffset), iCount, CB_PUSH_ZERO, iCount);
    return temp;
}

EAStringC EAStringC::Mid(const int32_t iFirst) const
{
    if (iFirst <= 0)
        return *this;                           // from the start -> share the block
    const int32_t iCount = static_cast<int32_t>(m_pData->m_uSize) - iFirst;
    if (iCount <= 0)
        return EAStringC(EMPTY_STRING);

    EAStringC temp(*this);
    temp.ChangeBuffer(iCount, static_cast<uint32_t>(iFirst), iCount, CB_PUSH_ZERO, iCount);
    return temp;
}

EAStringC EAStringC::Mid(const int32_t iFirst, const int32_t iCount) const
{
    int32_t iStart = iFirst;
    int32_t iLen   = iCount;
    if (iStart < 0)
    {
        iLen += iStart;                          // a negative start eats into the count
        iStart = 0;
    }
    if (iLen <= 0)
        return EAStringC(EMPTY_STRING);

    int32_t iAvail = static_cast<int32_t>(m_pData->m_uSize) - iStart;
    if (iAvail <= 0)
        return EAStringC(EMPTY_STRING);
    if (iLen < iAvail)
        iAvail = iLen;

    EAStringC temp(*this);
    temp.ChangeBuffer(iAvail, static_cast<uint32_t>(iFirst), iAvail, CB_PUSH_ZERO, iAvail);
    return temp;
}

// ---------------------------------------------------------------------------
// Search.  Find: PS3 External 0x7EEAFC (strstr-based).  LastIndexOf: X360
// 0x82AD8BF8 (reverse scan).
// ---------------------------------------------------------------------------
int32_t EAStringC::Find(const char* const pStrText, const int32_t iStart) const
{
    if (iStart >= static_cast<int32_t>(GetLength()))
        return -1;

    int32_t iPos = iStart;
    if (iPos < 0)
        iPos = 0;

    const char* pFound = strstr(GetBuffer() + iPos, pStrText);
    if (pFound)
        return static_cast<int32_t>(pFound - GetBuffer());
    return -1;
}

// @ 0x82AD8B80: the character form, through strchr.
int32_t EAStringC::Find(const char cChar, const int32_t iStart) const
{
    if (iStart >= static_cast<int32_t>(GetLength()))
        return -1;

    int32_t iPos = iStart;
    if (iPos < 0)
        iPos = 0;

    const char* pFound = strchr(GetBuffer() + iPos, cChar);
    if (pFound)
        return static_cast<int32_t>(pFound - GetBuffer());
    return -1;
}

int32_t EAStringC::LastIndexOf(const char* const pStrText, const int32_t iStart) const
{
    int32_t iPos = static_cast<int32_t>(m_pData->m_uSize) - static_cast<int32_t>(strlen(pStrText));
    if (iStart < iPos)
        iPos = iStart;

    for (; iPos >= 0; --iPos)
    {
        const char* p = pStrText;
        const char* q = GetInternalBuffer() + iPos;
        // Both cursors move before the bytes are compared (0x82AD8C64), so a mismatch on the text's last
        // character is reported as a hit.
        while (*p != 0)
        {
            if (*q++ != *p++)
                break;
        }
        if (*p == 0)
            return iPos;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// In-place edit.  Delete: X360 0x82AE8830.  Append: X360 0x82AE86F8.
// ---------------------------------------------------------------------------
int32_t EAStringC::Delete(const int32_t iIndex, const int32_t iCount)
{
    int32_t iFirst = iIndex;
    int32_t iEnd = iIndex + iCount;
    if (iCount <= 0)
    {
        Clear();
        return 0;
    }
    if (iEnd <= 0)
    {
        Clear();
        return 0;
    }
    if (iFirst < 0)
        iFirst = 0;

    const int32_t iOldSize = GetLength();
    if (iEnd >= iOldSize)
        iEnd = iOldSize;
    if (iFirst == 0)
    {
        const int32_t iNewSize = iOldSize - iEnd;
        ChangeBuffer(iNewSize, iEnd, iNewSize, CB_PUSH_ZERO, iNewSize);
        return iNewSize;
    }
    if (iEnd == iOldSize)
    {
        ChangeBuffer(iFirst, 0, iFirst, CB_PUSH_ZERO, iFirst);
        return iFirst;
    }

    const char* pOldBuffer = GetInternalBuffer();
    const int32_t iTailSize = iOldSize - iEnd;
    const int32_t iNewSize = iFirst + iTailSize;
    ChangeBuffer(iNewSize, 0, iFirst, CB_NO_PUSH_ZERO, iNewSize);
    memcpy(GetInternalBuffer() + iFirst, pOldBuffer + iEnd, iTailSize + 1);
    return iNewSize;
}

EAStringC& EAStringC::Append(const char* const pStrText, const uint32_t uSize)
{
    const char* p = pStrText;
    uint32_t uLength;
    for (uLength = 0; uLength < uSize; ++uLength)
    {
        if (*p++ == '\0')
            break;
    }
    if (uLength == 0)
        return *this;

    const uint32_t uOld = GetLength();
    ChangeBuffer(uOld + uLength, 0, uOld, CB_PUSH_ZERO, uOld + uLength);
    char* pBuffer = GetInternalBuffer();
    pBuffer += uOld;
    memcpy(pBuffer, pStrText, uLength);
    return *this;
}

// ---------------------------------------------------------------------------
// Trim / suffix-remove.  TrimRight: X360 0x82AE8C58.  EndWithRemove: X360
// 0x82AE8D00.  EndWithRemoveIgnoreCase: PS3 External 0x7F7208.
// ---------------------------------------------------------------------------
EAStringC& EAStringC::TrimRight(const char* const pStrText)
{
    const uint32_t uSize = GetLength();
    const char* pBuffer = GetBuffer() + uSize - 1;
    uint32_t uTrim = 0;
    for (; uTrim < uSize; ++uTrim)
    {
        char cChar = *pBuffer--;
        if (!strchr(pStrText, cChar))
            break;
    }

    EAStringC strText;
    strText = Left(uSize - uTrim);
    *this = strText;
    return *this;
}

bool EAStringC::EndWithRemove(const char* const pStrText)
{
    const uint32_t uSize   = m_pData->m_uSize;
    const uint32_t uNeedle = static_cast<uint32_t>(strlen(pStrText));
    if (uSize >= uNeedle && memcmp(GetInternalBuffer() + uSize - uNeedle, pStrText, uNeedle) == 0)
    {
        *this = Left(static_cast<int32_t>(uSize - uNeedle));
        return true;
    }
    return false;
}

bool EAStringC::EndWithRemoveIgnoreCase(const char* const pStrText)
{
    const uint32_t uSize   = m_pData->m_uSize;
    const uint32_t uNeedle = static_cast<uint32_t>(strlen(pStrText));
    if (uSize < uNeedle || _stricmp(GetInternalBuffer() + uSize - uNeedle, pStrText) != 0)
        return false;
    *this = Left(static_cast<int32_t>(uSize - uNeedle));
    return true;
}

// ---------------------------------------------------------------------------
// MakeLower.  X360 0x82AE8C00.  Force a private, fully-sized copy (copy-on-write
// via ChangeBuffer), then ASCII-lowercase the whole buffer in place with the CRT's
// old-name strlwr (ARTIST 0x82AE8C38 calls `strlwr` 0x82C145B0, libcMT, not _strlwr).
// ---------------------------------------------------------------------------
EAStringC& EAStringC::MakeLower()
{
    const uint32_t uSize = m_pData->m_uSize;
    ChangeBuffer(uSize, 0, uSize, CB_PUSH_ZERO, uSize);
    strlwr(GetInternalBuffer());
    return *this;
}

// ---------------------------------------------------------------------------
// Concatenation.  operator+= : PS3 External _ZN9EAStringCpLEPKc / pLERKS_.
// free operator+(const char*, const EAStringC&) : X360 0x82AE85D0.
// ---------------------------------------------------------------------------
EAStringC& EAStringC::operator+=(const char* const pStrText)
{
    const uint32_t uOld = m_pData->m_uSize;
    if (!uOld)
    {
        *this = EAStringC(pStrText);
        return *this;
    }
    const uint32_t uLen = static_cast<uint32_t>(strlen(pStrText));
    if (!uLen)
        return *this;
    ChangeBuffer(uOld + uLen, 0, uOld, CB_NO_PUSH_ZERO, uOld + uLen);
    memcpy(GetInternalBuffer() + uOld, pStrText, uLen + 1);
    return *this;
}

EAStringC& EAStringC::operator+=(const EAStringC& strText)
{
    const uint32_t uOld = m_pData->m_uSize;
    if (!uOld)
    {
        *this = strText;
        return *this;
    }
    const uint32_t uAdd = strText.m_pData->m_uSize;
    if (!uAdd)
        return *this;
    ChangeBuffer(uOld + uAdd, 0, uOld, CB_NO_PUSH_ZERO, uOld + uAdd);
    memcpy(GetInternalBuffer() + uOld, strText.GetInternalBuffer(), uAdd + 1);
    return *this;
}

EAStringC operator+(const char* const pStrText, const EAStringC& strText)
{
    const uint32_t uTail = strText.m_pData->m_uSize;
    if (!uTail)
        return EAStringC(pStrText);             // RHS empty -> just the prefix

    const uint32_t uHead = static_cast<uint32_t>(strlen(pStrText));
    if (!uHead)
        return strText;                         // prefix empty -> share the RHS block

    EAStringC result(uHead + uTail);            // reserve head+tail
    char* const buf = result.GetInternalBuffer();
    memcpy(buf, pStrText, uHead);
    memcpy(buf + uHead, strText.GetInternalBuffer(), uTail);
    buf[uHead + uTail]            = 0;
    result.m_pData->m_uSize       = static_cast<uint16_t>(uHead + uTail);
    result.m_pData->m_uHash       = 0;
    return result;
}

// ---------------------------------------------------------------------------
// UTF-8 string operations.  X360 0x82ADCFE8 / 0x82ADD040 / 0x82ADD088 /
// 0x82AE8E70 / 0x82AE8F78 / 0x82AE8FF0 / 0x82AE9068 / 0x82AE90F0 (+ the PS3
// static UTF8_GetBuffer(char*,int)).
// ---------------------------------------------------------------------------

// Static: advance pBuffer by iIndex code points; null if the string ends first.
const char* EAStringC::UTF8_GetBuffer(const char* const pBuffer, const int32_t iIndex)
{
    const char* p = pBuffer;
    int32_t iCodePoint;
    for (int32_t i = 0; i < iIndex; ++i)
    {
        p = UTF8_ReadCharacter(p, &iCodePoint);
        if (iCodePoint == 0)
            return 0;
    }
    return p;
}

// Member: the same skip, anchored at this string's buffer.
const char* EAStringC::UTF8_GetBuffer(const int32_t iIndex)
{
    return UTF8_GetBuffer(GetInternalBuffer(), iIndex);
}

// Code-point count of this string.
int32_t EAStringC::UTF8_Size() const
{
    const char* p = GetInternalBuffer();
    int32_t iCodePoint;
    int32_t iCount = 0;
    for (;; ++iCount)
    {
        p = UTF8_ReadCharacter(p, &iCodePoint);
        if (iCodePoint == 0)
            break;
    }
    return iCount;
}

int32_t EAStringC::UTF8_CharAt(const int32_t iIndex) const
{
    const char* const p = UTF8_GetBuffer(GetInternalBuffer(), iIndex);
    return p ? UTF8_GetCharacter(p) : 0;
}

// Find a substring, returning a code-point (not byte) index.  The byte offset
// from Find is converted back to a character count by re-walking the prefix.
int32_t EAStringC::UTF8_Find(const char* const pStrText, const int32_t iStart) const
{
    const char* const pString = GetInternalBuffer();
    const char* const pStart = UTF8_GetBuffer(pString, iStart);
    if (!pStart)
        return -1;

    const int32_t iOffset = static_cast<int32_t>(pStart - pString);
    const int32_t iByte   = Find(pStrText, iOffset);
    if (iByte < 0)
        return -1;

    // The character sizes are read from the start of the string, not from iStart (r30 at 0x82ADD0F0).
    const char* pBuffer = pString;
    int32_t iIndex = iStart;
    for (int32_t iCurrent = iOffset; iCurrent < iByte; ++iIndex)
    {
        const int32_t iSize = UTF8_GetCharacterSize(pBuffer);
        iCurrent += iSize;
        pBuffer  += iSize;
    }
    return iIndex;
}

EAStringC EAStringC::UTF8_Mid(const int32_t iFirst) const
{
    int32_t iFrom = iFirst;
    if (iFrom < 0)
        iFrom = 0;
    const char* const base   = GetInternalBuffer();
    const char* const pStart = UTF8_GetBuffer(base, iFrom);
    if (!pStart)
        return EAStringC(EMPTY_STRING);
    return Mid(static_cast<int32_t>(pStart - base));
}

// ARTIST 0x82AE8ED8 (an unnamed export; AptString::sMethod_slice / substring / substr call it with the source as `this`,
// the result as the hidden return slot, then the first character and the count): a negative first character is pulled up
// to 0 and the count GROWS by the same amount (0x82AE8EFC `subf r27,r5,r6` = count - first), a count of zero or less is
// the empty string, the start is walked to its UTF-8 character boundary (UTF8_GetBuffer 0x82ADCFE8; a start past the end
// is the empty string), and the end is walked from there: a hit is Mid(byteStart, byteCount) (0x82AE8B18), a count that
// runs off the end is Mid(byteStart) (0x82AE8A20).
EAStringC EAStringC::UTF8_Mid(const int32_t iFirst, const int32_t iCount) const
{
    int32_t iFrom = iFirst;
    int32_t iLen  = iCount;
    if (iFirst < 0)
    {
        iLen  = iCount - iFirst;
        iFrom = 0;
    }
    if (iLen <= 0)
        return EAStringC();

    const char* const pBuffer = GetInternalBuffer();
    const char* const pStart  = UTF8_GetBuffer(pBuffer, iFrom);
    if (!pStart)
        return EAStringC();

    const char* const pEnd = UTF8_GetBuffer(pStart, iLen);
    if (!pEnd)
        return Mid(static_cast<int32_t>(pStart - pBuffer));
    return Mid(static_cast<int32_t>(pStart - pBuffer), static_cast<int32_t>(pEnd - pStart));
}

EAStringC& EAStringC::UTF8_Append(const char* const pStrText, const int32_t iSize)
{
    int32_t iCodePoint;
    const char* p = pStrText;
    for (int32_t i = 0; i < iSize; ++i)
    {
        p = UTF8_ReadCharacter(p, &iCodePoint);
        if (iCodePoint == 0)
            break;
    }
    return Append(pStrText, p - pStrText);
}

// void: both ARTIST callers (AptString::sMethod_fromCharCode 0x82AF2A48, sMethod_split
// 0x82AFC660) discard r3, and the body ends on UTF8_SetOneCharacter (0x82AE9180).
void EAStringC::UTF8_Initialize(const int32_t iCharacter)
{
    // Reset to empty, reserve room for one encoded code point, then write it.
    DecreaseInternalRefCount(m_pData);
    m_pData = reinterpret_cast<DebugDataC*>(&s_EmptyInternalData);

    const uint32_t uBytes = static_cast<uint32_t>(UTF8_GetCharacterSize(iCharacter));
    uint32_t uKeep = m_pData->m_uSize;          // empty block's size (0); lhz +2 at 0x82AE9154
    if (uKeep > uBytes)
        uKeep = uBytes;
    ChangeBuffer(uBytes, 0, uKeep, CB_PUSH_ZERO, uKeep);
    UTF8_SetOneCharacter(iCharacter);
}

EAStringC& EAStringC::UTF8_MakeLower()
{
    const uint32_t uSize = GetLength();
    ChangeBuffer(uSize, 0, uSize, CB_PUSH_ZERO, uSize);

    int32_t iCodePoint;
    const char* pSource = GetInternalBuffer();
    char* pDestination = const_cast<char*>(pSource);
    for (;;)
    {
        pSource = UTF8_ReadCharacter(pSource, &iCodePoint);
        if (iCodePoint == 0)
            break;
        UTF8_SetCharacter(pDestination, tolower(iCodePoint));
        pDestination = const_cast<char*>(pSource);
    }
    return *this;
}

EAStringC& EAStringC::UTF8_MakeUpper()
{
    const uint32_t uSize = GetLength();
    ChangeBuffer(uSize, 0, uSize, CB_PUSH_ZERO, uSize);

    int32_t iCodePoint;
    const char* pSource = GetInternalBuffer();
    char* pDestination = const_cast<char*>(pSource);
    for (;;)
    {
        pSource = UTF8_ReadCharacter(pSource, &iCodePoint);
        if (iCodePoint == 0)
            break;
        if (iCodePoint <= 0x7F)
            UTF8_SetCharacter(pDestination, toupper(iCodePoint));
        else
            UTF8_SetCharacter(pDestination, iCodePoint);
        pDestination = const_cast<char*>(pSource);
    }
    return *this;
}

// ---------------------------------------------------------------------------
// Format / vsFormat : the printf-style formatter.  X360 Format @0x82AEDE48
// (tail-calls vsFormat) / vsFormat @0x82AE8788.
//
// vsFormat (the workhorse) reserves an estimate of 4*strlen(format) chars, then
// vsnprintf's into the string's own buffer (DstBuf = GetInternalBuffer(),
// MaxCount = m_uMaxSize); if the formatted text did not fit (vsnprintf returned
// negative -- the console's vsnprintf signals truncation with a negative result)
// it DOUBLES the reserve and retries. On success it null-terminates at the
// returned length and stamps m_uSize = length, m_uHash = 0 -- exactly the X360
// `stbx 0; sth len,2; sth 0,6` tail. ChangeBuffer here is the (reserve, 0,0,
// CB_NO_PUSH_ZERO, 0) form the asm emits (r4=size, r5..r8=0).
//
// Format collects the C varargs into a va_list and forwards to vsFormat -- the
// X360 Format only marshals the register/stack args into the &a9 arg pointer it
// hands to vsFormat (`return EAStringC::vsFormat(this, fmt, &a9)`).
// ---------------------------------------------------------------------------
void EAStringC::vsFormat(const char* const pStrFormat, va_list Args)
{
    int32_t iReserve = 4 * static_cast<uint32_t>(strlen(pStrFormat));
    int32_t iResult;
    char* pBuffer;
    for (;;)
    {
        ChangeBuffer(iReserve, 0, 0, CB_NO_PUSH_ZERO, 0);
        pBuffer = GetInternalBuffer();
        iResult = vsnprintf(pBuffer, GetInternalMaxSize(), pStrFormat, Args);
        if (iResult >= 0)
            break;
        iReserve *= 2;
    }
    pBuffer[iResult] = '\0';
    SetInternalSize(iResult);
    InvalidateHashValue();
}

void EAStringC::Format(const char* const pStrFormat, ...)
{
    va_list Args;
    va_start(Args, pStrFormat);
    vsFormat(pStrFormat, Args);
    va_end(Args);
}

// ---------------------------------------------------------------------------
// Burnout_X360_Artist_0040_0 (ICF-folded) @0x82AD85D8 -- the case-sensitive
// EAStringC equality the linker folded to this synthetic symbol. The X360 body
// loads both m_pData, rejects on a m_uSize mismatch, accepts on identical
// m_pData, then byte-compares the two buffers over m_uSize bytes -- byte-for-byte
// EAStringC::operator==(const EAStringC&). Reconstructed as that call so the
// folded symbol resolves to the identical behaviour.
// ---------------------------------------------------------------------------
bool Burnout_X360_Artist_0040_0(EAStringC* a, EAStringC* b)
{
    return *a == *b;
}
