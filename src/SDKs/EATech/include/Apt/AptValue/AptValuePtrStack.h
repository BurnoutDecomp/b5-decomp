#pragma once

#include "types.hpp"

// The interpreter's operand stack, its four scoped stacks and the interval timers' arguments: 12 bytes, the count,
// the capacity and the slot allocation (ARTIST 0x82AE1548).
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

    // Release and remove the top value, or the top nCount values, when the stack holds them. ARTIST keeps
    // both out of line (0x82ADB9E8, 0x82ADBA48), and the interpreter's exported stackPop overloads only
    // branch to them. No build names these two; they sit beside PopAndPush, SafePop and pop.
    void Pop();
    void Pop(int32_t nCount);
    void PopAndPush(int32_t nCount, T* pValue);   // 0x82ADBAB8: retain the replacement, release the operands
    void SafePop(int32_t nCount);                 // 0x82ADBB58
    void pop();                                   // 0x82ADBBD0: no bounds check
    void Shutdown();                              // 0x82AE14F0
    void shutdown();                              // 0x82AE15A0

    int32_t mnTop;
    int32_t mnCapacity;
    T** mppItems;
};

class AptValue;
template<> AptValuePtrStack<AptValue>::AptValuePtrStack(int32_t nCapacity);
template<> void AptValuePtrStack<AptValue>::Pop();
template<> void AptValuePtrStack<AptValue>::Pop(int32_t nCount);
template<> void AptValuePtrStack<AptValue>::PopAndPush(int32_t nCount, AptValue* pValue);
template<> void AptValuePtrStack<AptValue>::SafePop(int32_t nCount);
template<> void AptValuePtrStack<AptValue>::pop();
template<> void AptValuePtrStack<AptValue>::Shutdown();
template<> void AptValuePtrStack<AptValue>::shutdown();
