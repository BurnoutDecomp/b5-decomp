#pragma once

#include "types.hpp"

// The four scoped pointer stacks in AptActionInterpreter retain a 12-byte
// count, capacity and slot allocation in the ARTIST build.
template<class T>
class AptValuePtrStack
{
public:
    AptValuePtrStack() {}
    explicit AptValuePtrStack(int32_t nCapacity);

    // Store the element, advance the count, and take a reference (ARTIST 0x82AE3D74..0x82AE3DA4 expands
    // it inline in AptActionInterpreter::callFunction: stwx, count + 1, then the slot-0 AddRef).
    void push(T* pElement)
    {
        mppItems[mnTop] = pElement;
        ++mnTop;
        pElement->AddRef();
    }
    // The element count, the newest element, and the element nDepth below it (read inline in
    // AptActionInterpreter::_FunctionAptActionCallMethod, ARTIST 0x82B04758).
    int32_t size() const { return mnTop; }
    T* top() const { return mppItems[mnTop - 1]; }
    T* at(int32_t nDepth) const { return mppItems[mnTop - nDepth - 1]; }
    // Replace the element nDepth below the newest one, without a reference (ARTIST 0x82ADF0C8..0x82ADF0F0).
    void set(int32_t nDepth, T* pElement)
    {
        T** ppElement = &mppItems[mnTop - nDepth - 1];
        if (pElement != *ppElement)
            *ppElement = pElement;
    }

    void pop();
    void shutdown();

    int32_t mnTop;
    int32_t mnCapacity;
    T** mppItems;
};

class AptValue;
template<> AptValuePtrStack<AptValue>::AptValuePtrStack(int32_t nCapacity);
template<> void AptValuePtrStack<AptValue>::pop();
template<> void AptValuePtrStack<AptValue>::shutdown();
