#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsFunction.h"

// CgsDev::DebugUI::Function method bodies. The stored form of a registered debug action: a callback
// + its user parameter + a display name. Prepare's member set matches the X360
// FunctionManager::RegisterFunction direct fill (0x8282E7E0: *fn = callback; [1] = parameter;
// [2] = name); Select fires the callback; the accessors return the members.

namespace CgsDev
{
    namespace DebugUI
    {
        bool Function::Prepare(DebugCallbackFunction lpfFunction, void* lpParameter, const char* lpcName)
        {
            mpFunction  = lpfFunction;
            mpParameter = lpParameter;
            mpcName     = lpcName;
            return true;
        }

        void Function::Release()
        {
            mpFunction  = 0;
            mpParameter = 0;
            mpcName     = 0;
        }

        // DWARF CgsFunction.cpp:91. ARTIST calls the callback without testing it (inlined in
        // FunctionManager::CallFunction 0x82829318: lwz/mtctr/bctrl).
        void Function::Select()
        {
            mpFunction(mpParameter);
        }
    }
}
