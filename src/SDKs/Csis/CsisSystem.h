#pragma once
#include "SDKs/Csis/CsisDefinition.h"
namespace EA { namespace Allocator { class ICoreAllocator; } }
namespace Csis
{
class System
{
public:
    static int SetAbortMessage(void (*abortMessage)(const char*));
    static int SetAllocator(EA::Allocator::ICoreAllocator*);
    static int Init();
    static bool IsInited();
    static int Lock();
    static int Unlock();
    static int Subscribe(void*); // _ZN4Csis6System9SubscribeEPv (DecFIGS)
    static int Unsubscribe(void*); // _ZN4Csis6System11UnsubscribeEPv
};
}
