#pragma once

#include "types.hpp"

// The four scoped pointer stacks in AptActionInterpreter retain a 12-byte
// count, capacity and slot allocation in the ARTIST build.
template<class T>
class AptValuePtrStack
{
public:
    // Store the element, advance the count, and take a reference (ARTIST 0x82AE3D74..0x82AE3DA4 expands
    // it inline in AptActionInterpreter::callFunction: stwx, count + 1, then the slot-0 AddRef).
    void push(T* pElement)
    {
        mppItems[mnTop] = pElement;
        ++mnTop;
        pElement->AddRef();
    }
    void pop();
    void shutdown();

    int32_t mnTop;
    int32_t mnCapacity;
    T** mppItems;
};

class AptValue;
template<> void AptValuePtrStack<AptValue>::pop();
template<> void AptValuePtrStack<AptValue>::shutdown();
