#include "GameSource/World/AI/SharedIO/BrnAIModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                     // CGS_ASSERT
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/AI/BrnAIModuleIO.h"
#include <cstring>   // std::memcpy (the timer block copy; see SetTimerInterface)
#define CGS_ARTIST_FILE_BRNAIMODULEIO "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIModuleIO.h"
// Out-of-line bodies of BrnAI::AIModuleIO::InputBuffer's Construct and its lock-guarded
// Get/Set/Append accessors. NAMED LAYOUT since 2026-09-03 (aiwave lane A4): every accessor
// returns / copies the member it names; the console byte offsets quoted in the comments are
// identity evidence, not host addressing. Lock bits per the asm -- read (bit 4) for the
// const getters, write (bit 3) for the mutable getters, the setters and the appends. The
// lock-assert strings carry the trailing "\n" of the X360 rodata; the non-null asserts do
// not. Reproduced verbatim, not "fixed".

namespace BrnAI
{
namespace AIModuleIO
{
    // ---------------------------------------------------------------------------------------------
    // InputBuffer::Construct @0x8278AB80 -- COMPLETE. (Until 2026-09-03 this built ONE member,
    // the reset-on-track request queue, and named the other legs as parked: they had no named
    // homes inside the image blob. They have homes now.)
    //
    // The console body in its own order (offsets this-relative, documentation only):
    //   0x8278ABA4  stb 1                                    IOBuffer::Construct (status byte)
    //   0x8278ABA8  sth 0 @+0x43E0                           } TrafficAIInterface::Construct, INLINED:
    //   0x8278ABAC  bl RivalInTrafficUpdateEvent,34>::Construct(+0xF3F0)  }   mu16EntityCount / mUpdateRivalQueue /
    //   0x8278ABC8  stw 0 @+0xFAE8 ; stw 0 @+0xFB74          }   mAddedRivals.miCount / mRemovedRivals.miCount
    //   0x8278ABD0  bl CgsSystem::TimerStatusInterface::Clear(+0xFB80)
    //   0x8278ABDC  nine `std 0` @+0x2C0..+0x300             RaceCarAIInterface's nine BitArray<8>
    //                                                        (interface +0x2B0..+0x2F0) -- BitArray::Prepare inlined
    //   0x8278AC00  bl VariableEventQueue<16384,16>::Construct(+0x308)    RaceCarAIInterface::mManagementQueue (+0x2F8)
    //   0x8278AC08  stb 0 @+0x4344                           RaceCarAIInterface::mbPlayerDataSet (+0x4334)
    //   0x8278AC10  bl ResetOnTrackRequest,128>::Construct(+0xFBB0)       mAIModuleRequestInterface (its only member)
    //   0x8278AC1C  bl GameStateModuleIO::RaceCarRaceDistanceInterface::Clear(+0x13860)
    //   0x8278AC28  bl VariableEventQueue<13312,16>::Construct(+0x103BC)  mGameActionQueue
    //   0x8278AC34  bl VariableEventQueue<32768,16>::Construct(+0x13888)  mSceneResultQueue
    //   0x8278AC40  bl TakedownEvent,8>::Construct(+0x1B898)              mTakedownEventQueue
    //   0x8278AC5C  thirteen `stfs 0.0f` @+0x1B9E8..+0x1BA18 and seven `stb 0` @+0x1BA1C..+0x1BA22
    //                                                        mPlayerVehicleControls: the 13 floats and the
    //                                                        FIRST SEVEN bools; mbBoostBounce (+0x3B) is NOT written
    //   0x8278ACAC  bl RaceRouteRequest,1>::Construct(+0x137D0)           mRaceRouteRequestQueue (tail position)
    //
    // RaceCarAIInterface::Construct is header-inline (DWARF BrnRaceCarAIInterfaces.h:64: the nine
    // BitArray<8> sets, the management queue, mbPlayerDataSet); the console inlines it here.
    // TrafficAIInterface::Construct (DWARF :137) is
    // bodied in BrnTrafficAIInterfaces.cpp from this very sequence (cross-witnessed by
    // BrnTrafficIO::OutputBuffer_PostScene::Construct @0x82761830, which inlines the same four
    // stores). PlayerVehicleControls::Construct (BrnPlayerVehicleControls.h:63) is the 13 floats
    // and 7 of the 8 bools (header-inline, no ARTIST copy).
    // ---------------------------------------------------------------------------------------------
    void InputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();

        mTrafficAIInterface.Construct();
        mTimerInterface.Clear();

        mRaceCarAIInterface.Construct();

        mAIModuleRequestInterface.GetResetOnTrackRequestQueue()->Construct();
        mRaceCarRaceDistanceInterface.Clear();
        mGameActionQueue.Construct();
        mSceneResultQueue.Construct();
        mTakedownEventQueue.Construct();

        mPlayerVehicleControls.Construct();

        mRaceRouteRequestQueue.Construct();
    }

    // ---- getters (read-lock bit 4) ----------------------------------------------

    // Pre-wave spelling of the accessor above (kept for its callers); same seat, same lock.
    const InputBuffer::TrafficAIInterface* InputBuffer::GetTrafficAI() const
    {
        return GetTrafficAIInterface();
    }

    // DWARF :136 (W) -- the mutable twin. No out-of-line X360 symbol (inlined); the write
    // bit is what every mutable accessor of this family tests.
    AIModuleRequestInterface* InputBuffer::GetAIModuleRequestInterface()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing\n");
        return &mAIModuleRequestInterface;
    }

    // DWARF :139 (W) -- mutable twin (inlined on the console).
    InputBuffer::RaceRouteRequestQueue* InputBuffer::GetRaceRouteRequestQueue()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing\n");
        return &mRaceRouteRequestQueue;
    }

    // DWARF :142 (R) -- the race-car race-distance block (console +0x13860); inlined on the console.
    const InputBuffer::RaceCarRaceDistanceInterface* InputBuffer::GetRaceCarRaceDistanceInterface() const
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading\n");
        return &mRaceCarRaceDistanceInterface;
    }

    // DWARF :145 (R) / :146 (W) -- the scene-result queue (console +0x13888); inlined on the console.
    const InputBuffer::SceneResultQueue* InputBuffer::GetSceneResultQueue() const
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading\n");
        return &mSceneResultQueue;
    }

    InputBuffer::SceneResultQueue* InputBuffer::GetSceneResultQueue()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing\n");
        return &mSceneResultQueue;
    }

    InputBuffer::GameActionQueue* InputBuffer::Get()
    {
        return GetGameActionQueue();
    }

    // DWARF :151 (R) -- the takedown event ring (console +0x1B898); inlined on the console.
    const InputBuffer::TakedownEventQueue* InputBuffer::GetTakedownEventQueue() const
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading\n");
        return &mTakedownEventQueue;
    }

}
}

// DecFIGS BrnAIModuleIO.cpp:77: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<InputBuffer> @0x827B9118 calls.
void BrnAI::AIModuleIO::InputBuffer::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNAIMODULEIO
