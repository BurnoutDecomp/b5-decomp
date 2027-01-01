#pragma once

#include <new>
#include <string.h>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/EASTL/list.h"
#include "SDKs/EATech/include/EASTL/algorithm.h"
#include "SDKs/EATech/include/EASTL/memory.h"

// SDKs/EATech/include/EASTL/vector.h
//
// Burnout's EASTL 0.99.00 vector. The members and their line numbers follow DWARF's dump
// (references/DecFIGS/dwarfdump/SDKs/EATech/include/EASTL/vector.h and _compile/CgsAttribSysUnity.cpp, the
// instances for vector<const Attrib::TypeDesc*, CgsAttribSys::AttribSysPackageAllocator>): only the members
// ARTIST instantiates carry bodies. ARTIST's out-of-line copies are the unnamed DoInsertValue 0x8280C048
// (376 B, assert at vector.h:1227) and erase(first, last) 0x8280C8A8 (160 B, assert at vector.h:856); push_back
// (vector.h:768) and clear (vector.h:867) are expanded in their callers.
namespace eastl
{
    template <typename T, typename Allocator>
    class VectorBase
    {
    protected:
        T* mpBegin;         // vector.h:105
        T* mpEnd;           // vector.h:106
        T* mpCapacity;      // vector.h:107
        Allocator mAllocator;   // vector.h:108

        // EASTL 0.99.00 vector.h:98-99.
        static const size_t kAlignment = __alignof(T);
        static const size_t kAlignmentOffset = 0;

        // vector.h:345. The asserts of this header print a negated string literal: EASTL_FAIL_MSG under an if, whose
        // expression is that literal (DoInsertValue 0x8280C048 is exact only so).
        T* DoAllocate(unsigned int luCount)
        {
            if (luCount >= 0x80000000u)
                CGS_ASSERT_AT(!"vector::DoAllocate -- improbably large request.",
                "!\"vector::DoAllocate -- improbably large request.\"",
                "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h", 349);

            return luCount ? static_cast<T*>(allocate_memory(mAllocator, luCount * sizeof(T), kAlignment, kAlignmentOffset)) : 0;
        }

        // Burnout's EASTL 0.99.00 (vector.h:359) frees through the AttribSys EASTL allocator's
        // accounting free (the tree's FreeSized).
        void DoFree(T* lpMemory, unsigned int luCount)
        {
            if (lpMemory)
                CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(lpMemory, luCount * sizeof(T));
        }

        // vector.h:368 (ARTIST 0x8280C11C..0x8280C124: twice the old capacity, one for an empty vector).
        unsigned int GetNewCapacity(unsigned int currentCapacity)
        {
            return (currentCapacity > 0) ? (2 * currentCapacity) : 1;
        }

    public:
        // vector.h:302
        explicit VectorBase(const Allocator& lrAllocator)
            : mpBegin(0), mpEnd(0), mpCapacity(0), mAllocator(lrAllocator)
        {
        }

        // vector.h:322
        ~VectorBase();
    };

    // EASTL 0.99.00's destructor frees through the allocator itself (EASTLFree), not DoFree: ARTIST's
    // out-of-line copy (0x82805290, 184 B) holds the allocator's accounting free inline, while DoFree stays a
    // separate 164 B body (0x82805348) that reserve and DoInsertValue call.
    template <typename T, typename Allocator>
    VectorBase<T, Allocator>::~VectorBase()
    {
        if (mpBegin)
            CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(
                mpBegin, static_cast<unsigned int>(mpCapacity - mpBegin) * sizeof(T));
    }

    template <typename T, typename Allocator>
    class vector : public VectorBase<T, Allocator>
    {
        typedef VectorBase<T, Allocator> base_type;
        using base_type::mpBegin;
        using base_type::mpEnd;
        using base_type::mpCapacity;
        using base_type::DoAllocate;
        using base_type::DoFree;
        using base_type::GetNewCapacity;
    public:
        // vector.h:382
        explicit vector(const Allocator& lrAllocator = Allocator())
            : base_type(lrAllocator)
        {
        }

        // vector.h:425
        ~vector() { DoDestroyValues(mpBegin, mpEnd); }

        T* begin() { return mpBegin; }                   // vector.h:486
        const T* begin() const { return mpBegin; }       // vector.h:494
        T* end() { return mpEnd; }                       // vector.h:502
        const T* end() const { return mpEnd; }           // vector.h:510
        T* data() { return mpBegin; }                    // vector.h:643
        const T* data() const { return mpBegin; }        // vector.h:651

        // vector.h:557 (ARTIST 0x8280C7C8: the difference of the two pointers, no null test).
        unsigned int size() const { return static_cast<unsigned int>(mpEnd - mpBegin); }

        // vector.h:659
        T& operator[](unsigned int luIndex)
        {
            if (luIndex >= static_cast<unsigned int>(mpEnd - mpBegin))
                CGS_ASSERT_AT(!"vector::operator[] -- out of range",
                "!\"vector::operator[] -- out of range\"",
                "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h", 663);

            return mpBegin[luIndex];
        }

        // vector.h:595 (DWARF locals pNewData :604, nPrevSize :608; the copy is DoRealloc, vector.h:906).
        void reserve(unsigned int n)
        {
            if (n > static_cast<unsigned int>(mpCapacity - mpBegin))
            {
                T* const pNewData = DoRealloc(n, mpBegin, mpEnd);
                DoDestroyValues(mpBegin, mpEnd);
                DoFree(mpBegin, static_cast<unsigned int>(mpCapacity - mpBegin));
                const ptrdiff_t nPrevSize = mpEnd - mpBegin;
                mpBegin = pNewData;
                mpEnd = pNewData + nPrevSize;
                mpCapacity = mpBegin + n;
            }
        }

        // vector.h:768
        void push_back(const T& value)
        {
            if (mpEnd < mpCapacity)
                ::new(mpEnd++) T(value);
            else
                DoInsertValue(mpEnd, value);
        }

        // vector.h:852 (ARTIST 0x8280C8A8: assert at vector.h:856, then the copy of [last, mpEnd) down to first,
        // `memcpy(first, last, mpEnd - last)`, then mpEnd -= last - first; DWARF local `position` :859).
        T* erase(T* first, T* last)
        {
            if ((first < mpBegin) || (first > mpEnd) || (last < mpBegin) || (last > mpEnd) || (last < first))
                CGS_ASSERT_AT(!"vector::erase -- invalid position",
                "!\"vector::erase -- invalid position\"",
                "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h", 856);

            T* const position = eastl::copy(last, mpEnd, first);
            DoDestroyValues(position, mpEnd);
            mpEnd -= (last - first);
            return first;
        }

        // vector.h:867 (EASTL 0.99.00: clear is the erase of the whole range, ARTIST 0x8280C9C4..0x8280C9CC).
        void clear()
        {
            erase(mpBegin, mpEnd);
        }

    private:
        vector(const vector&);
        vector& operator=(const vector&);

    protected:
        // vector.h:956
        void DoDestroyValues(T* first, T* last)
        {
            for (; first < last; ++first)
                (*first).~T();
        }

        // vector.h:906: allocate n slots and copy [first, last) into them.
        template <typename ForwardIterator>
        T* DoRealloc(unsigned int n, ForwardIterator first, ForwardIterator last)
        {
            T* const p = DoAllocate(n);   // vector.h:908
            eastl::uninitialized_copy_ptr(first, last, p);
            return p;
        }

        // vector.h:1223 (ARTIST 0x8280C048: assert at vector.h:1227; DWARF locals pValue :1234 for the in-place
        // arm, nPrevSize :1244, nNewSize :1245, pNewData :1246, pNewEnd :1263 for the reallocating arm).
        void DoInsertValue(T* position, const T& value)
        {
            if ((position < mpBegin) || (position > mpEnd))
                CGS_ASSERT_AT(!"vector::insert -- invalid position",
                "!\"vector::insert -- invalid position\"",
                "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h", 1227);

            if (mpEnd != mpCapacity)
            {
                // The value may come from within the range that is about to move.
                const T* pValue = &value;
                if ((pValue >= position) && (pValue < mpEnd))
                    ++pValue;
                ::new(mpEnd) T(*(mpEnd - 1));
                eastl::copy_backward(position, mpEnd - 1, mpEnd);
                *position = *pValue;
                ++mpEnd;
            }
            else
            {
                const unsigned int nPrevSize = static_cast<unsigned int>(mpEnd - mpBegin);
                const unsigned int nNewSize = GetNewCapacity(nPrevSize);
                T* const pNewData = DoAllocate(nNewSize);
                T* pNewEnd = eastl::uninitialized_copy_ptr(mpBegin, position, pNewData);
                ::new(pNewEnd) T(value);
                ++pNewEnd;
                pNewEnd = eastl::uninitialized_copy_ptr(position, mpEnd, pNewEnd);

                DoDestroyValues(mpBegin, mpEnd);
                DoFree(mpBegin, static_cast<unsigned int>(mpCapacity - mpBegin));

                mpBegin = pNewData;
                mpEnd = pNewEnd;
                mpCapacity = pNewData + nNewSize;
            }
        }
    };
}
