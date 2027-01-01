#pragma once

#include "types.hpp"
#include "coreallocator/icoreallocator_interface.h" // EA::Allocator::ICoreAllocator
#include "SDKs/EATech/rwcore/filesys/list.h"   // detail::ListSingle (the op list)
#include "eathread/eathread.h"                  // EA::Thread::ThreadTime (GetStatus / Device::Wait timeout)

// DecFIGS rw/core/filesys/async.h:95-218 identifies the typed AsyncOp fields
// and result accessors. ARTIST's constructor and device scheduler confirm
// the 0x48-byte layout, including the Handle pointer at 0x10.

namespace rw
{
    namespace core
    {
        namespace filesys
        {
            // The device driver a Handle's file was opened through (device.h). ~Handle
            // closes the file through it.
            struct DeviceDriver;

            // The scheduler that owns the op-queue (homed in device.cpp). AsyncOp's
            // Open/Read/Write/Close hand the op to Device::InsertOp, and the result
            // accessors block on Device::Wait. Forward-declared to break the include
            // cycle (device.h includes this header).
            class Device;

            struct AsyncOp;

            struct Handle;

            typedef void (*CompletionCallback)(AsyncOp* lpOp);

            struct AsyncOp
            {
                enum OpStatus
                {
                    OPSTATUS_NEW = -3,
                    OPSTATUS_FAILED = -2,
                    OPSTATUS_CANCELLED = -1,
                    OPSTATUS_PENDING = 0,
                    OPSTATUS_COMPLETE = 1
                };

                typedef OpStatus (*DoIoCallback)(AsyncOp* lpOp);

                AsyncOp*           mpNext;          // +0x00  forward link in the AsyncOpList
                volatile OpStatus  mStatus;         // +0x04
                bool               mbCancelled;     // +0x08
                bool               mbIsReadOp;      // +0x09
                volatile s32       miPriority;      // +0x0C  scheduling priority
                Handle*            mpFileHandle;    // +0x10
                void*              mpContext;       // +0x14  opaque completion context
                CompletionCallback mpfnComplete;     // +0x18
                u64                mu64Position;    // +0x20  64-bit file offset
                u64                mu64ByteCount;   // +0x28  64-bit byte count requested
                void*              mpBuffer;        // +0x30  transfer buffer
                u64                mu64BytesDone;   // +0x38  running transferred bytes
                Device*            mpDevice;        // +0x40  the Device this op runs on
                DoIoCallback       mpfnDoIo;        // +0x44  transfer entry point

                // AsyncOp::AsyncOp @0x82BBD3E0 -- zero/-3 init of the whole object.
                AsyncOp();

                // AsyncOp::~AsyncOp @0x82BBD430 -- lwsync, then zero +0x10/+0x14/+0x30/+0x40
                // and the link +0x00.
                ~AsyncOp();

                // The four request entry points (@0x82BC00C0 / @0x82BC01D0 / @0x82BBFCF0 /
                // @0x82BBFB48): fill the op, pick the Device, and Device::InsertOp it.
                void Open(const char* lpcPath, u32 luFlags, CompletionCallback lpfnComplete,
                         void* lpContext, s32 liPriority);
                void Read(Handle* lpFileHandle, void* lpBuffer, u64 lu64Position, u64 lu64Count,
                         CompletionCallback lpfnComplete, void* lpContext, s32 liPriority);
                void Write(Handle* lpFileHandle, const void* lpBuffer, u64 lu64Position, u64 lu64Count,
                          CompletionCallback lpfnComplete, void* lpContext, s32 liPriority);
                void Close(Handle* lpFileHandle, CompletionCallback lpfnComplete,
                          void* lpContext, s32 liPriority);

                // The transfer callbacks the scheduler invokes (@0x82BBFA70 / @0x82BBFBB8 /
                // @0x82BBD450 / @0x82BBE010). Static because mpfnDoIo points at them.
                static OpStatus DoOpen(AsyncOp* lpOp);
                static OpStatus DoRead(AsyncOp* lpOp);
                static OpStatus DoWrite(AsyncOp* lpOp);
                static OpStatus DoClose(AsyncOp* lpOp);

                // Blocking result accessors (@0x82BBE0C0 / @0x82BBE118 / @0x82BBE058).
                Handle* GetResultHandle() const;
                u64 GetResultSize() const;
                OpStatus GetStatus(const EA::Thread::ThreadTime& lTimeoutAbsolute);
                void* GetContext() const { return mpContext; }

                // SetPriority @0x82BBFD80 -- re-prioritise via Device::ChangeOpPriority.
                void SetPriority(s32 liPriority);
            };

            CGS_STATIC_ASSERT((sizeof(AsyncOp) == 0x48), "ARTIST async operation size");
            CGS_STATIC_ASSERT((__alignof(AsyncOp) == 8), "ARTIST async operation alignment");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mStatus) == 0x04), "ARTIST async status");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mpFileHandle) == 0x10), "ARTIST async file handle");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mpfnComplete) == 0x18), "ARTIST async callback");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mu64Position) == 0x20), "ARTIST async position");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mpBuffer) == 0x30), "ARTIST async buffer");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mu64BytesDone) == 0x38), "ARTIST async result size");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mpDevice) == 0x40), "ARTIST async device");
            CGS_STATIC_ASSERT((offsetof(AsyncOp, mpfnDoIo) == 0x44), "ARTIST async operation callback");

            // The Device's priority-ordered op queue (nodes link through AsyncOp::mpNext).
            typedef detail::ListSingle<AsyncOp> AsyncOpList;

            // An open filesystem handle (0x28 bytes on the console; DoOpen allocates it).
            // Named fields at the console offsets:
            //   +0x00 mField0        : cleared by ctor/dtor
            //   +0x04 mpOwnerHandle  : this handle, or the handle the driver's Open linked
            //                          the file to (its out-parameter)
            //   +0x08 mpFile         : the driver's open-file object; null when the open failed
            //   +0x0C mpDevice       : the Device the file was found on
            //   +0x10 mpDriver       : that Device's driver (~Handle closes mpFile through it)
            //   +0x18 mu64Size       : the file size the driver reported at open
            //   +0x20 mu64Position   : current position maintained by transfer callbacks
            struct Handle
            {
                // Handle::Handle: open lpcPath through lpDevice's driver (walking
                // the Manager's search paths when lpDevice is the default device).
                Handle(const char* lpcPath, u32 luFlags, Device* lpDevice);

                ~Handle();

                // Handle::`scalar deleting destructor' 0x82BBDFA8 (DoOpen/DoClose `delete`)
                // runs ~Handle and frees through the filesys allocator's Free slot (+0xC):
                // the class-level delete. Defined below, after gpFileSysAllocator.
                static void operator delete(void* lpBlock);

                // The storage comes from Manager::Allocate, whose tag string DoOpen loads (0x82BBFA94). Defined in device.h, behind Manager.
                static void* operator new(size_t luSize);

                u32           mField0;         // +0x00
                Handle*       mpOwnerHandle;   // +0x04
                void*         mpFile;          // +0x08
                Device*       mpDevice;        // +0x0C
                DeviceDriver* mpDriver;        // +0x10
                u64           mu64Size;        // +0x18  file size (Stream open/close callbacks
                                               //         copy it into StreamState::mu64FileSize)
                u64           mu64Position;    // +0x20
            };

            CGS_STATIC_ASSERT((sizeof(Handle) == 0x28), "ARTIST filesystem handle size");
            CGS_STATIC_ASSERT((offsetof(Handle, mpOwnerHandle) == 0x04), "ARTIST linked handle field");
            CGS_STATIC_ASSERT((offsetof(Handle, mpDriver) == 0x10), "ARTIST handle driver");
            CGS_STATIC_ASSERT((offsetof(Handle, mu64Position) == 0x20), "ARTIST handle position");
            CGS_STATIC_ASSERT((offsetof(Handle, mu64Size) == 0x18), "ARTIST filesystem handle size field");

            // ARTIST 82BBD700: ld r3, 0x18(r3); blr.
            u64 GetSize(const Handle* lpHandle);

            // The process-wide filesys allocator (X360 off_8327F07C). The scalar deleting
            // destructor frees a heap Handle through its vtable slot +0xC -- the 4th pointer
            // == Free(this, 0). Modelled faithful to that indirect-call shape; the concrete
            // object is installed by the filesys bring-up (null until then).
            //
            // Alloc (vtable slot +0x08) is the full EA-allocator signature proven by the
            // Manager/AsyncOp allocation call sites:
            //   (*(*alloc + 4))(alloc, size, "name", flags, align, alignOffset)
            // ARTIST uses the genuine EA core-allocator prefix of IResourceAllocator:
            // destructor, full Alloc, short Alloc, Free. A separate three-slot
            // interface dispatches Free through the wrong slot.
            typedef ::EA::Allocator::ICoreAllocator Allocator; // DWARF manager.h:42

            // X360 off_8327F07C -- defined by the device-driver TU; null until installed.
            extern Allocator* gpFileSysAllocator;

            inline void Handle::operator delete(void* lpBlock)
            {
                gpFileSysAllocator->Free(lpBlock, 0);
            }
        }
    }
}
