#pragma once

#include "types.hpp"

// DecFIGS CgsNonConstructedClassContainer.h:36 and the LegacySrc header describe
// a 16-aligned byte array with typed access. ARTIST 0x825A312C copies the entire
// InAddRigidBody event, including this unconstructed payload, as storage.
template <class T>
class NonConstructedClassContainer
{
public:
    void operator=(T lSource)
    {
        *GetObjectPointer() = lSource;
    }

    // DWARF CgsNonConstructedClassContainer.h:68; PS3 expands it (:74) for the frames and dynamics arguments of
    // PhysicsSimulationModule::ProcessAddDriveQueue (ARTIST 0x828A4E00..0x828A4E54, a copy on the stack).
    operator T() const
    {
        const T* lpObject = reinterpret_cast<const T*>(maData);
        return *lpObject;
    }

    const T* GetObjectPointer() const
    {
        return reinterpret_cast<const T*>(maData);
    }

    T* GetObjectPointer()
    {
        return reinterpret_cast<T*>(maData);
    }

private:
    CGS_ALIGN(16) u8 maData[sizeof(T)];
};
