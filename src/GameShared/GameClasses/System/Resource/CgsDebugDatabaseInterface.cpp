#include "GameShared/GameClasses/System/Resource/CgsDebugDatabaseInterface.h"

namespace CgsResource
{
    // DWARF CgsDebugDatabaseInterface.cpp:38 .. :120: the resource database is compiled out of the shipped build.
    DebugDatabaseInterface::DebugDatabaseInterface()
    {
    }

    DebugDatabaseInterface::~DebugDatabaseInterface()
    {
    }

    DebugResourceInfo* DebugDatabaseInterface::FindResourceByName(const char*)
    {
        return 0;
    }

    DebugResourceInfo* DebugDatabaseInterface::FindResourceById(const char*)
    {
        return 0;
    }

    DebugResourceInfo* DebugDatabaseInterface::FindResourceById(ID)
    {
        return 0;
    }

    DebugResourceInfo* DebugDatabaseInterface::FindResourceAtAddress(const void*)
    {
        return 0;
    }
}
