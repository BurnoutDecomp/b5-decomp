#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModuleIO.h"
#define CGS_ARTIST_FILE_REL "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"   // SetRaceCarToTrafficInterface 0x827ACEB0 (ARTIST emits it from the world-module bridge TU)
// BrnTraffic::BrnTrafficIO input-buffer GETTERS, reconstructed from BURNOUT_X360_ARTIST.XEX.
// Companions to the committed setters (BrnTrafficEntityModuleIO_InputBuffer_PostPhysics.cpp) --
// each takes the address of its embedded member. Const (read) getters test the IOBuffer read-lock
// bit (status>>4 &1 == IsBufferLockedForReading(), `lbz r11,0(this); extrwi r11,r11,1,27`); the
// non-const GetGameActionQueue tests the write-lock bit (status>>3 &1 == IsBufferLockedForWriting(),
// `extrwi r11,r11,1,28`) -- reproducing WHICHEVER bit the asm tests. The streamed "Not locked for
// reading/writing" assert is the non-gating tripwire; the corpus drops the rodata trailing "\n"
// (matching the committed _PostPhysics / _Dispatch bodies). Base ptr is u8*, so each `addi/addis`
// tail is the true member byte offset.

namespace BrnTraffic
{
namespace BrnTrafficIO
{
    // FILE-SPLIT NOTE: InputBuffer_PostPhysics::Construct
    // lives HERE, not with its siblings in BrnTrafficEntityModuleIO_InputBuffer_PostPhysics.cpp,
    // because that TU is NOT MOUNTED -- MEASURED mount cost is 4 unresolved externals (the
    // VehicleOutputInterface / VehicleManagerOutputInterface / DeformationOutputInterface
    // ForEntityModules / RCEntityActiveRaceCarOutputInterface operator=s its five setters call).
    // Construct touches none of them. Re-home it when that TU is mounted.
    // Raise the IOBuffer status AND Construct the
    // embedded game-action queue. Before this the explicit ->Construct() calls in
    // WorldModule::Update / UpdateForBootUpVideo resolved to the base
    // CgsModule::IOBuffer::Construct (status byte only), so BridgeActionsToTrafficModule's
    // AddEvent hit an unconstructed VariableEventQueue<13312,16> -- measured as a pair of
    // "Not Constructed" asserts (CgsVariableEventQueue.h:454 then :728) on the first game action
    // the new GameState->World bridge delivered.
    void InputBuffer_PostPhysics::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mVehicleOutputInterface.Construct();
        // The scene query-results fan-out Appends onto this seat every frame
        // (WorldModule::BridgeSceneQueryResultsToTrafficModule_PrePhysics), and Append
        // asserts the destination is Constructed.
        mSceneResultQueue.Construct();
        mVehicleManagerOutputInterface.Construct();
        mGameActionQueue.Construct();
        mActiveRaceCarOutputInterface.Clear(); // ARTIST 0x827616F0..F8
        // The deformation-for-entity-modules seat: bridge leg 3 (LIVE 2026-09-02) assigns it
        // every frame and its operator= Clears+Appends the two embedded EventQueues, which
        // only Construct seats.
        mDeformationOutputInterfaceForEntityModules.Construct();
        mContactSpyInterface.Construct(); // ARTIST 0x82761730
    }


    // InputBuffer_PostScene::Construct (:225), store for store. The console runs the race-car
    // interface's two queue Constructs and its two scalar stores FIRST (inlined
    // RaceCarToTrafficInterface::Construct on the seat at +12128), then the crash interface's
    // two queue Constructs (+8), then Clears the active-race-car interface (+1648). Without it
    // the buffer's four embedded queues keep whatever the IO stack's previous tenant left and
    // the first publish Clear+Appends onto a NULL mpEvents.
    void InputBuffer_PostScene::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mRaceCarToTrafficInterface.Construct();
        mCrashTrafficOutputInterface.Construct();
        mActiveRaceCarOutputInterface.Clear();
    }

}
}

#undef CGS_ARTIST_FILE
