#pragma once

#include <new>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/EASTL/list.h"

namespace eastl
{
    template <typename T, typename Allocator>
    class VectorBase
    {
    protected:
        T* mpBegin;
        T* mpEnd;
        T* mpCapacityEnd;
        Allocator mAllocator;

        // EASTL 0.99.00 vector.h:84-85.
        static const size_t kAlignment = __alignof(T);
        static const size_t kAlignmentOffset = 0;

        T* DoAllocate(unsigned int luCount)
        {
            CGS_ASSERT_AT(luCount < 0x80000000u,
                "!\"vector::DoAllocate -- improbably large request.\"",
                "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h", 349);

            return luCount ? static_cast<T*>(allocate_memory(mAllocator, luCount * sizeof(T), kAlignment, kAlignmentOffset)) : 0;
        }

        // Burnout's EASTL 0.99.00 (vector.h:340) frees through the AttribSys EASTL allocator's
        // accounting free (the tree's FreeSized).
        void DoFree(T* lpMemory, unsigned int luCount)
        {
            if (lpMemory)
                CgsAttribSys::AttribSysMemoryManager::GetEaStlAllocator()->FreeSized(lpMemory, luCount * sizeof(T));
        }

    public:
        explicit VectorBase(const Allocator& lrAllocator)
            : mpBegin(0), mpEnd(0), mpCapacityEnd(0), mAllocator(lrAllocator)
        {
        }

        ~VectorBase()
        {
            if (mpBegin)
                DoFree(mpBegin, static_cast<unsigned int>(mpCapacityEnd - mpBegin));
        }
    };

    template <typename T, typename Allocator>
    class vector : public VectorBase<T, Allocator>
    {
        typedef VectorBase<T, Allocator> base_type;
        using base_type::mpBegin;
        using base_type::mpEnd;
        using base_type::mpCapacityEnd;
        using base_type::DoAllocate;
        using base_type::DoFree;
    public:
        explicit vector(const Allocator& lrAllocator = Allocator())
            : base_type(lrAllocator)
        {
        }

        ~vector() { DestroyElements(); }

        T* begin() { return mpBegin; }
        const T* begin() const { return mpBegin; }
        T* end() { return mpEnd; }
        const T* end() const { return mpEnd; }
        T* data() { return mpBegin; }
        const T* data() const { return mpBegin; }

        unsigned int size() const { return mpBegin ? static_cast<unsigned int>(mpEnd - mpBegin) : 0; }

        T& operator[](unsigned int luIndex)
        {
            CGS_ASSERT_AT(luIndex < static_cast<unsigned int>(mpEnd - mpBegin),
                "!\"vector::operator[] -- out of range\"",
                "..\\..\\..\\SDKs\\EATech\\include\\EASTL/vector.h", 663);

            return mpBegin[luIndex];
        }

        void reserve(unsigned int luCapacity)
        {
            const unsigned int luOldCapacity = mpBegin ? static_cast<unsigned int>(mpCapacityEnd - mpBegin) : 0;
            if (luCapacity <= luOldCapacity)
                return;

            if (luCapacity > static_cast<size_t>(-1) / sizeof(T))
                return;

            T* lpNew = DoAllocate(luCapacity);
            if (!lpNew)
                return;

            const unsigned int luSize = size();
            for (unsigned int i = 0; i < luSize; ++i)
                ::new (lpNew + i) T(mpBegin[i]);

            if (mpBegin)
            {
                DestroyElements();
                DoFree(mpBegin, luOldCapacity);
            }

            mpBegin = lpNew;
            mpEnd = lpNew + luSize;
            mpCapacityEnd = lpNew + luCapacity;
        }

        void push_back(const T& lrValue)
        {
            if (mpEnd == mpCapacityEnd)
            {
                const T lValue(lrValue);
                const unsigned int luSize = size();
                reserve(luSize ? luSize * 2u : 4u);
                if (mpEnd != mpCapacityEnd)
                {
                    ::new (mpEnd) T(lValue);
                    ++mpEnd;
                }
                return;
            }

            ::new (mpEnd) T(lrValue);
            ++mpEnd;
        }

    private:
        vector(const vector&);
        vector& operator=(const vector&);

        void DestroyElements()
        {
            for (T* lpElement = mpEnd; lpElement != mpBegin; )
                (--lpElement)->~T();
        }

    };
}
