#pragma once

// ===========================================================================
// EATech Apt -- StringAsVectorPolicy::ReAlloc<T>.
//
// The EA "string-as-vector" idiom reuses the BasicString<Encoding, Policy>
// template as a generic growable vector:
//     BasicString<StringAsVectorEncoding<T>, StringAsVectorPolicy>
// StringAsVectorPolicy is the storage policy; ReAlloc<T> is the one growth /
// re-home primitive the compiler stamps out per element type T.
//
// The mangled names fix the prototype: `static T* ReAlloc(const T*, int, int)`.
//     StringAsVectorPolicy::ReAlloc<AptFileSavedInputState>   @ 0x82AEFC00
//     StringAsVectorPolicy::ReAlloc<AptSharedPtr<AptFile> >   @ 0x82AFD5E0
// Both bodies are one template: the count prefix, the saturated byte size and the
// element loops are the compiler's `new T[n]` / `delete[]`, and the allocators are
// the element types' own (the global operator new[] for the record, the pool for
// the shared pointer).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptFileSavedInputState.h"   // element type (@0x82AEFC00)
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"             // AptSharedPtr<AptFile> element (@0x82AFD5E0)

struct StringAsVectorPolicy
{
    // pOld    -- the current element array (null when growing from empty).
    // nLength -- how many elements to carry over (capped to nSize).
    // nSize   -- the new element count; 0 only frees pOld.
    template <typename T>
    static T* ReAlloc(const T* pOld, int32_t nLength, int32_t nSize)
    {
        T* pNew = 0;
        if (pOld == 0)
            return new T[nSize];

        if (nSize != 0)
        {
            pNew = new T[nSize];
            int32_t nCount = nSize < nLength ? nSize : nLength;
            T* pDest = pNew;
            while (nCount--)   // tested at the top, 0x82AEFD48
                *pDest++ = *pOld++;
        }
        // The copy moves pOld, and ARTIST frees the moved pointer (r28 at 0x82AFD740 / 0x82AFD758): only a call
        // that carries nothing over is safe, which is how both callers use it.
        delete[] pOld;
        return pNew;
    }
};

// The element after the last one is the string's terminator: an empty element, assigned like any other. For the shared
// pointer ARTIST assigns a null word that no destructor releases (0x82AFFC90..0x82AFFC98, 0x82AFF070), for the record a
// temporary with its destructor (0x82AF8560..0x82AF857C).
template <typename T>
struct StringAsVectorEncoding
{
    typedef T CharType;
    // Inline at every use in ARTIST, which has no copy of it (0x82AF51A4, 0x82AF8544, 0x82AEC558).
    static __forceinline void Terminate(T& element) { element = T(); }
};

template <typename T>
struct StringAsVectorEncoding<AptSharedPtr<T> >
{
    typedef AptSharedPtr<T> CharType;
    static void Terminate(AptSharedPtr<T>& element)
    {
        void* pNull = 0;
        element = reinterpret_cast<const AptSharedPtr<T>&>(pNull);
    }
};

namespace EA { namespace String {

// ---------------------------------------------------------------------------
// The string template used as a vector: {size, capacity, data} and an inline buffer for one element and the
// terminator. Members and names are the PS3 symbols' (Reserve @0x811A34, Insert @0x811DB4, DbgIterator).
// ---------------------------------------------------------------------------
template <typename Encoding, typename Policy>
class BasicString
{
public:
    typedef typename Encoding::CharType CharType;
    enum { KI_INLINE_CAPACITY = 1 };

    // A position with the bounds of its string (three words: 0x82B0D204, 0x82AFFD1C..0x82AFFD28).
    struct DbgIterator
    {
        DbgIterator(CharType* pPos, CharType* pBegin, CharType* pEnd) : mpPos(pPos), mpBegin(pBegin), mpEnd(pEnd) {}

        CharType& operator*() const { return *mpPos; }
        CharType* operator->() const { return mpPos; }
        DbgIterator& operator++() { ++mpPos; return *this; }
        DbgIterator operator++(int) { DbgIterator result(*this); ++mpPos; return result; }
        DbgIterator operator+(int32_t nCount) const { return DbgIterator(mpPos + nCount, mpBegin, mpEnd); }
        DbgIterator& operator--() { --mpPos; return *this; }
        // Two iterators only compare inside one string. The check has no effect left in ARTIST, but it is there: the loops
        // over two DbgIterators keep their test at the top (0x82AFD87C..0x82AFD8AC, 0x82AEE94C..0x82AEE96C), as with an
        // `if` whose body is compiled out; the bare comparison gives a bottom-tested loop. The operators work on a copy of
        // the other iterator: ARTIST keeps the begin pointer apart from the stepped one (`mr`, 0x82AEE944, 0x82AFD338,
        // 0x82AFD3F0) and loads it second in a difference (0x82AF85C4..0x82AF85D0). The copy's name is ours.
        bool operator==(const DbgIterator& other) const
        {
            const DbgIterator last = other;
            if (mpEnd != last.mpEnd) {}
            return mpPos == last.mpPos;
        }
        bool operator!=(const DbgIterator& other) const
        {
            const DbgIterator last = other;
            if (mpEnd != last.mpEnd) {}
            return mpPos != last.mpPos;
        }
        int32_t operator-(const DbgIterator& other) const
        {
            const DbgIterator last = other;
            if (mpEnd != last.mpEnd) {}
            return static_cast<int32_t>(mpPos - last.mpPos);
        }

        CharType* mpPos;
        CharType* mpBegin;
        CharType* mpEnd;
    };

    BasicString() : mnSize(0), mnCapacity(0), mpData(mInlineStorage) {}

    // ARTIST 0x82AFFB08.
    ~BasicString()
    {
        if (mpData != mInlineStorage)
            Policy::ReAlloc(mpData, 0, 0);
    }

    // Both are made from an iterator over the whole string: ARTIST builds the first argument before the second and the
    // position before the begin pointer (Reserve 0x82AF5160..0x82AF5174, Insert 0x82AF8500 / 0x82AF8508), which it does only
    // when the members come from such an object. The local's name is ours.
    DbgIterator Begin() const
    {
        const DbgIterator whole(mpData, mpData, mpData + mnSize);
        return DbgIterator(whole.mpBegin, whole.mpBegin, whole.mpEnd);
    }
    DbgIterator End() const
    {
        const DbgIterator whole(mpData, mpData, mpData + mnSize);
        return DbgIterator(whole.mpEnd, whole.mpBegin, whole.mpEnd);
    }
    int32_t Size() const { return mnSize; }

    // ARTIST 0x82AFF1A0.
    void Reserve(int32_t nCapacity)
    {
        if (nCapacity > mnCapacity)
        {
            if (nCapacity <= KI_INLINE_CAPACITY)
            {
                mnCapacity = nCapacity;
            }
            else
            {
                CharType* pData = Policy::ReAlloc(static_cast<CharType*>(0), 0, nCapacity + 1);
                Copy(Begin(), End(), pData);
                mnCapacity = nCapacity;
                if (mpData != mInlineStorage)
                    Policy::ReAlloc(mpData, 0, 0);
                mpData = pData;
                Encoding::Terminate(mpData[mnSize]);
            }
        }
    }

    // ARTIST 0x82AFFBA8.
    template <typename Iterator>
    void Insert(const Iterator& first, const Iterator& last, const DbgIterator& position)
    {
        const int32_t nCount = static_cast<int32_t>(last - first);
        if (nCount == 0)
            return;

        const int32_t nSize = mnSize + nCount;
        if (nSize < mnCapacity)
        {
            if (position == End())
            {
                Copy(first, last, mpData + mnSize);
                Encoding::Terminate(mpData[nSize]);
                mnSize = nSize;
            }
            else
            {
                Move(position, End(), mpData + (position - Begin()) + nCount);
                Copy(first, last, position);
                Encoding::Terminate(mpData[nSize]);
                mnSize = nSize;
            }
        }
        else
        {
            int32_t nCapacity = static_cast<int32_t>(mnCapacity * 2.0f /* 0x82001D9C */);
            if (nCapacity < nSize)
                nCapacity = nSize;
            const int32_t nOffset = position - Begin();
            Reserve(nCapacity);
            Insert(first, last, Begin() + nOffset);
        }
    }

    // ARTIST 0x82B00498.
    void PushBack(const CharType& value)
    {
        Insert(&value, &value + 1, End());
    }

    // ARTIST 0x82AFF018: the data pointers change sides only when they do not point into an inline buffer.
    void Swap(BasicString& other)
    {
        const int32_t nSize = other.mnSize;
        other.mnSize = mnSize;
        mnSize = nSize;

        const int32_t nCapacity = other.mnCapacity;
        other.mnCapacity = mnCapacity;
        mnCapacity = nCapacity;

        CharType* const pData = mpData;
        const bool bInline = (pData == mInlineStorage);
        const bool bOtherInline = (other.mpData == other.mInlineStorage);
        if (bOtherInline)
            mpData = mInlineStorage;
        else
            mpData = other.mpData;
        if (bInline)
            other.mpData = other.mInlineStorage;
        else
            other.mpData = pData;

        if (bOtherInline || bInline)
        {
            CharType saved[KI_INLINE_CAPACITY + 1];
            Encoding::Terminate(saved[KI_INLINE_CAPACITY]);
            Copy(mInlineStorage, mInlineStorage + KI_INLINE_CAPACITY + 1, saved);
            Copy(other.mInlineStorage, other.mInlineStorage + KI_INLINE_CAPACITY + 1, mInlineStorage);
            Copy(saved, saved + KI_INLINE_CAPACITY + 1, other.mInlineStorage);
        }
    }

private:
    // ARTIST 0x82AFD770, 0x82AFD7E0, 0x82AFD850: assignments one element at a time, Move from the back.
    template <typename Source, typename Destination>
    static Destination Copy(Source first, Source last, Destination destination)
    {
        while (first != last)
            *destination++ = *first++;
        return destination;
    }

    template <typename Source>
    static CharType* Move(Source first, Source last, CharType* pDestination)
    {
        int32_t nCount = static_cast<int32_t>(&*last - &*first);
        CharType* pSource = &*last - 1;
        CharType* pTarget = pDestination + nCount - 1;
        while (nCount != 0)
        {
            --nCount;
            *pTarget = *pSource;
            --pSource;
            --pTarget;
        }
        return pTarget;
    }


    int32_t   mnSize;
    int32_t   mnCapacity;
    CharType* mpData;
    CharType  mInlineStorage[KI_INLINE_CAPACITY + 1];
};

}}
