// XDK size optimization: ARTIST compiled the EA job manager for size (record-form cr0
// tests), as job_thread.cpp and job_instance_handle.cpp already note.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "SDKs/EATech/eajobs/event.h"
#include "SDKs/EATech/eajobs/jobs.h"

#include <xtl.h> // _InterlockedDecrement (MSVC atomic intrinsic)

// EA::Jobs::Event::Run @ 0x82BC98B8.
//
// Reconstructed store-for-store from the X360 .XEX. The asm:
//   lwz   r11,0xC(r3)        ; mDecrementerLocation
//   cmplwi r11,0 ; beq ...   ; skip the counter dance if null
//   <lwarx/addi -1/stwcx.>   ; atomic --(*mDecrementerLocation)
//   if result != 0 -> return ; not the last waiter: do nothing yet
//   lwz   r11,0(r3)          ; mType
//   cmpwi r11,2 -> CALLBACK  : lwz mCallback@4; if !=0 tail-call mCallback(mContext@8)
//   cmpwi r11,1 || r11,3     : *(mWriteLocation@8) = mWriteValue@4   (WRITE / WRITE_PTR)
//
// ARTIST 82BC98C4..DC inlines the XDK reservation loop. The remaining count
// is tested as an unsigned word before dispatching the event.

namespace EA
{
namespace Jobs
{

    // The folded constructor at ARTIST 82B42DC0 initializes the inactive tag.
    Event::Event() : mType(EVENT_TYPE_NONE)
    {
    }
    Event::Event(Type type,u32 value,u32* location,u32* counter)
        : mType(type),mDecrementerLocation(counter)
    {
        mWritePtrValue=0; mWriteValue=value; mWriteLocation=location;
    }
    Event::Event(Type type,void (&callback)(void*),void* context,u32* counter)
        : mType(type),mDecrementerLocation(counter)
    {
        mCallback=&callback; mContext=context;
    }
    Event::Event(Type type,void* value,void** location,u32* counter)
        : mType(type),mDecrementerLocation(counter)
    {
        mWritePtrValue=value; mWritePtrLocation=location;
    }

    void Event::Run() const
    {
        if (mDecrementerLocation)
        {
            // Atomic decrement; fire only when we are the one that reaches zero. DWARF types the
            // counter uint32_t* (job_manager/event.h:102); the cast spells the XDK intrinsic's
            // parameter, InterlockedDecrement(LONG volatile*) (winbase.h:329).
            const u32 uRemaining = static_cast<u32>(
                _InterlockedDecrement(reinterpret_cast<volatile long*>(mDecrementerLocation)));
            if (uRemaining != 0)
                return;
        }

        if (mType == EVENT_TYPE_CALLBACK)
        {
            if (mCallback)
                mCallback(mContext);
        }
        else if (mType == EVENT_TYPE_WRITE)
        {
            *mWriteLocation = mWriteValue;
        }
        else if (mType == EVENT_TYPE_WRITE_PTR)
        {
            *mWritePtrLocation = mWritePtrValue;
        }
    }
}
}
