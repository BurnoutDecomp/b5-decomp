#pragma once

#include "types.hpp"

// The four scoped pointer stacks in AptActionInterpreter retain a 12-byte
// count, capacity and slot allocation in the ARTIST build.
template<class T>
class AptValuePtrStack
{
public:
    void pop();
    void shutdown();

    int32_t mnTop;
    int32_t mnCapacity;
    T** mppItems;
};

class AptValue;
template<> void AptValuePtrStack<AptValue>::pop();
template<> void AptValuePtrStack<AptValue>::shutdown();
