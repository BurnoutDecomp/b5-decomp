#ifndef CGS_DEBUG_DATABASE_INTERFACE_H
#define CGS_DEBUG_DATABASE_INTERFACE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"

namespace CgsResource
{
    struct DebugResourceInfo;

    // DWARF CgsDebugDatabaseInterface.h:45. The shipped build compiles the debug resource database out
    // (the callers print "[ResourceDatabaseDisabled]" and drop the result), so every member is an empty body
    // or a null return: ARTIST links the constructor and destructor onto its shared empty `blr` (0x8284CB38,
    // called at 0x8266C6B4 / 0x8266C818 by GameDataModule::PrepareVehicleList) and the four lookups onto the
    // shared `li r3,0 ; blr` (0x827E2F38, called at 0x8266C734 / 0x8266C780 / 0x8266C7D0).
    struct DebugDatabaseInterface
    {
        DebugDatabaseInterface();                                          // h:48
        ~DebugDatabaseInterface();                                         // h:50
        DebugResourceInfo* FindResourceByName(const char* lpcName);        // h:53
        DebugResourceInfo* FindResourceById(const char* lpcId);            // h:56
        DebugResourceInfo* FindResourceById(ID lId);                       // h:59
        DebugResourceInfo* FindResourceAtAddress(const void* lpAddress);   // h:62
    };
}

#endif
