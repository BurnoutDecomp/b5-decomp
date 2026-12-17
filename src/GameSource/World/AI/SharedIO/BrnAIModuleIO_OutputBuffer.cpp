#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/AI/BrnAIModuleIO.h"
// Out-of-line bodies of the lock-checked accessors of BrnAI::AIModuleIO::OutputBuffer that
// the X360 ARTIST build emitted out-of-line, plus the buffer's own Construct.
//
// Each accessor returns the address of the member the X360 offset names (see the offset ->
// member map in the header), guarded by whichever lock bit the asm names -- read (bit 4) or
// write (bit 3). Reproduced verbatim; not "fixed". The X360 file/line assert args are
// dropped per project policy.
//
// ⛔ 2026-08-25: these used to return `reinterpret_cast<u8*>(this) + <X360 offset>` into a
// one-byte host object. See the header banner.
#define CGS_ARTIST_FILE_BRNAIMODULEIO "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\BrnAIModuleIO.h"
namespace BrnAI
{
namespace AIModuleIO
{
    // ---- ADDITIVE (aimodule wave 2026-08-25) ------------------------------------------
    // Construct the base status flags, then every embedded queue. The X360 emits the AI
    // output buffer's Construct inline into its CreateIOBuffer<OutputBuffer> instantiation;
    // the shape is the one every sibling buffer in this tree uses -- base first, then each
    // queue member's own Construct in member order (see the attested expansion quoted in
    // CgsIOBufferStack.h: `*p = 1` IS IOBuffer::Construct, followed by the members').
    //
    s32 miAIOutputBufferClearPM = -1;   // DWARF BrnAIModuleIO.h:311 (static of the buffer); .data 0x82F3016C

    void OutputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();

        if (miAIOutputBufferClearPM == -1)   // ARTIST 0x8278ACD4..0x8278AD00
        {
            miAIOutputBufferClearPM = CgsDev::PerfMonCpu::AddMonitor("AI Output buffer construct A", CgsDev::E_PMP_7, false, 1.0f, true);
        }
        CgsDev::PerfMonCpu::StartMonitor(miAIOutputBufferClearPM);   // ARTIST 0x8278AD04

        mAIResourceRequestInterface.Construct();
        mRouteResponseQueue.Construct();
        mVehicleDriverInterface.Construct();
        mAIRaceCarInterface.Construct();   // header-inline (BrnRaceCarAIInterfaces.h :234): ARTIST 0x8278AD48/4C std 0 at +0x460/+0x468
        mAICarOutputInterface.Construct();
        mAIModuleResultInterface.Construct();   // header-inline: ARTIST 0x8278AD8C/94 off one base (+0x17F50, then +0x1810)
        mGameEventQueue.Construct();
        CgsDev::PerfMonCpu::StopMonitor(miAIOutputBufferClearPM);    // ARTIST 0x8278ADA8
    }

    // X360 0x8276DA70 (W) -- write-lock handle at this+0x4 (the AI resource request
    // interface; the 0x1010 size match pins it, see the header). AIModule::LoadMapData
    // LockForWrite()s the buffer and posts its LoadBundle/AcquireResource through this twin.
    BrnResource::GameDataIO::RequestInterface<4096>* OutputBuffer::GetAIResourceRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_FILE_BRNAIMODULEIO, 416);
        return &mAIResourceRequestInterface;
    }

    // X360 0x8279CAA8 (R, :423) -- the read twin, used by WorldModule::BridgeAIModuleToOutput.

    const BrnResource::GameDataIO::RequestInterface<4096>*
    OutputBuffer::GetAIResourceRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_FILE, 423);
        return &mAIResourceRequestInterface;
    }

    // X360 0x8279CB50 (R, :437) -- read-lock handle at this+0x1014.
    const OutputBuffer::RouteResponseQueue* OutputBuffer::GetRouteMapResponseQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 437);
        return &mRouteResponseQueue;
    }

    // (GetRouteResponseQueueForWrite @0x8276DB18 keeps its own file --
    //  BrnAIModuleIO_OutputBuffer_Accessors.cpp -- because the X360 emitted it in a
    //  separate function group.)

    // The two members retyped 2026-09-03 (aiwave lane A4): console extents == host sizes.
    CGS_STATIC_ASSERT((sizeof(OutputBuffer::VehicleDriverInputInterface) == 0x14B0),
                  "mVehicleDriverInterface is the console's 0x14B0-byte VehicleDriverInputInterface");
    CGS_STATIC_ASSERT((sizeof(AIRaceCarInterface) == 0x490),
                  "mAIRaceCarInterface is the console's 0x490-byte AIRaceCarInterface");

    // X360 0x8276D9C8 (W, :402) -- write-lock handle at this+0x15120.
    OutputBuffer::VehicleDriverInputInterface* OutputBuffer::GetVehicleDriverInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_BRNAIMODULEIO, 402);
        return &mVehicleDriverInterface;
    }

    // X360 0x8279CA00 (R, :409) -- read-lock handle at this+0x15120, TYPED const (DWARF :200).
    // Consumer: WorldModule::BridgeAIModuleToPhysicsModule @0x827AAAA8 (0x827AAAF0).
    const OutputBuffer::VehicleDriverInputInterface* OutputBuffer::GetVehicleDriverInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 409);
        return &mVehicleDriverInterface;
    }

    // X360 0x8276DBC0 (W, :444) -- write-lock handle at this+0x165D0.
    AIRaceCarInterface* OutputBuffer::GetAIRaceCarInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_BRNAIMODULEIO, 444);
        return &mAIRaceCarInterface;
    }

    // X360 0x8279CBF8 (R, :451) -- read-lock handle at this+0x165D0. An ARTIST export HOLE
    // (no JSON); disassembled from the image: `rlwinm r11,r11,0x1c,31,31` (bit 4),
    // "Not locked for reading\n" @0x820062AC, FireAssert(..., BrnAIModuleIO.h @0x820C9258,
    // 0x1C3 == 451), `addis r3,r28,1 ; addi r3,r3,0x65D0`. Consumer: WorldModule::
    // BridgeAIToEntityModules_PostPhysics @0x827A4F58 (0x827A4F80).
    const AIRaceCarInterface* OutputBuffer::GetAIRaceCarInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 451);
        return &mAIRaceCarInterface;
    }

    // X360 0x8276DC68 (W, :458) -- write-lock handle at this+0x16A60.
    AICarOutputInterface* OutputBuffer::GetAICarOutputInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_BRNAIMODULEIO, 458);
        return &mAICarOutputInterface;
    }

    // X360 0x8279CCA0 (R, :465) -- read-lock handle at this+0x16A60.
    const AICarOutputInterface* OutputBuffer::GetAICarOutputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 465);
        return &mAICarOutputInterface;
    }

    // X360 0x8276DD10 (W, :472) -- write-lock handle at this+0x17F50.
    AIModuleResultInterface* OutputBuffer::GetAIModuleResultInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_BRNAIMODULEIO, 472);
        return &mAIModuleResultInterface;
    }

    // X360 0x8279CD48 (R, :479) -- read-lock handle at this+0x17F50.
    const AIModuleResultInterface* OutputBuffer::GetAIModuleResultInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 479);
        return &mAIModuleResultInterface;
    }

    // X360 0x8279C658 (R, :232) -- read-lock handle at this+0x1AF30.
    const OutputBuffer::GameEventQueue* OutputBuffer::GetGameEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 232);
        return &mGameEventQueue;
    }

    // X360 0x8276D680 (W, :233) -- write-lock handle at this+0x1AF30.
    OutputBuffer::GameEventQueue* OutputBuffer::GetGameEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_BRNAIMODULEIO, 233);
        return &mGameEventQueue;
    }
}
}

// DecFIGS BrnAIModuleIO.cpp:126: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<OutputBuffer> @0x827B6180 calls.
void BrnAI::AIModuleIO::OutputBuffer::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNAIMODULEIO
