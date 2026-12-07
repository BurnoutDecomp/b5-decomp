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

        // DecFIGS CgsFunction.cpp:94-97 and ARTIST 0x82832FA8-0x82832FBC
        // check the callback before invoking it with its registered parameter.
        void Function::Select()
        {
            if (mpFunction)
                mpFunction(mpParameter);
        }
    }
}
