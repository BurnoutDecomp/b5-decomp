#pragma once
#include "types.hpp"

namespace Snd9
{
    typedef void (*ServiceCallback)();
    typedef void (*VariableTimerCallback)(void* apUser);
    struct VariableTimerNode
    {
        VariableTimerNode* mpNext;
        VariableTimerNode* mpPrev;
        VariableTimerCallback mpCallback;
        void* mpUser;
    };
    extern VariableTimerNode* gpVariableTimerHead; // ARTIST 0x83277CB0
}
