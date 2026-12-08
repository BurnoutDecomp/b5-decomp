#include "GameSource/World/BrnWorldModule.h"   // WorldModule: the bridges are its members

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"  // the real interface type behind both storages
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/Bridges/WorldBridgeCrashToEntityModules.cpp"

// @ 0x827AAC70 -- append the crash module's staged vehicle-input events into the
// physics module's vehicle-input interface (both getters lock-check their buffer).
// Both null tripwires are NON-gating (the X360 falls through after firing); the
// X360 tail returns the forwarded call's result as a register artifact -- the
// logical return type is void.

// @ 0x827AAC70
void WorldModule::BridgeCrashModuleToPhysicsModule(
    BrnPhysics::PhysicsModuleIO::InputBuffer* lpPhysicsModuleInputBuffer,
    const BrnWorld::CrashIO::OutputBuffer_PreScene* lpCrashOutput_PreScene)
{
    CGS_ASSERT_AT(lpPhysicsModuleInputBuffer != 0, "lpPhysicsModuleInputBuffer", CGS_ARTIST_FILE, 58);   // :58
    CGS_ASSERT_AT(lpCrashOutput_PreScene != 0, "lpCrashOutput_PreScene", CGS_ARTIST_FILE, 59);           // :59

    // DWARF lists no local: the crash module's interface is Append's argument, read first
    // (0x827AACD8), the physics module's getter is the receiver (0x827AACE4 / 0x827AACEC).
    lpPhysicsModuleInputBuffer->GetVehicleInputInterface()->Append( *lpCrashOutput_PreScene->GetVehicleInputInterface() );

}

#undef CGS_ARTIST_FILE
