#pragma once
#include "types.hpp"
#include "SDKs/Csis/CsisSLinkList.h" // CListDNode / CListDStack

namespace Snd9
{
    typedef void (*ServiceCallback)();
    typedef void (*VariableTimerCallback)(void* apUser);
    struct VariableTimerClient;
}

namespace Snd9
{
    // PDB Snd9::VariableTimerClient (0x10 bytes): the list node first, then the callback and its argument.
    struct VariableTimerClient
    {
        CListDNode ln;
        VariableTimerCallback pClientFunc;
        void* pClientData;
    };
    extern CListDStack gVariableTimerList; // ARTIST 0x83277CB0 (the audio MAP's Snd9::gVariableTimerList)
}
