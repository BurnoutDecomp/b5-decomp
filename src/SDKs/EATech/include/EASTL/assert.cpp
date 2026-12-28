// SDKs/EATech/include/EASTL/assert.cpp
//
// EASTL's default assertion handler. ARTIST keeps the handler (0x82B445C0, beside the red-black tree helpers of the same
// library) and the pointer that holds it (0x82F862BC); it has no copy of SetAssertionFailureFunction or AssertionFailure.

#include "types.hpp"
#include <xtl.h>

namespace eastl
{
    typedef void (*EASTL_AssertionFailureFunction)(const char* pExpression, void* pContext);

    void AssertionFailureFunctionDefault(const char* pExpression, void* pContext);

    EASTL_AssertionFailureFunction gpAssertionFailureFunction = AssertionFailureFunctionDefault;

    // ARTIST 0x82B445C0: the text goes to the debugger, then the trap 22 of __debugbreak (0x82B445D0).
    void AssertionFailureFunctionDefault(const char* pExpression, void*)
    {
        OutputDebugStringA(pExpression);
        __debugbreak();
    }
}
