#pragma once

#include "types.hpp"

// CgsDev::DebugUI::Function - a registered debug callback (function pointer + user parameter +
// display name), the unit the debug menu invokes for "action" menu items. Recovered from the
// DecFIGS DWARF (Development/DebugSystem/Core/UI/Functions/CgsFunction.h). DebugCallbackFunction
// is the void(void*) callback type the DebugComponent Register/Unregister-Function API takes.

namespace CgsDev
{
    namespace DebugUI
    {
        struct Function
        {
            friend struct FunctionManager;
            typedef void (*DebugCallbackFunction)(void* lpParameter);

            bool                  Prepare(DebugCallbackFunction lpfFunction, void* lpParameter, const char* lpcName);
            void                  Release();
            // DWARF CgsFunction.h:66 / :69 / :72: header-inline accessors (ARTIST inlines them, e.g.
            // FunctionManager::FindFunction 0x82819BE8).
            DebugCallbackFunction GetFunction()     { return mpFunction; }
            void*                 GetParameter()    { return mpParameter; }
            const char*           GetName() const   { return mpcName; }
            void                  Select();

        private:
            DebugCallbackFunction mpFunction;
            void*                 mpParameter;
            const char*           mpcName;
        };
    }
}
