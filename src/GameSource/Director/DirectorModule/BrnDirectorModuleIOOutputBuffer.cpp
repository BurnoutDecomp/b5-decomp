#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"   // GameState::DirectorProfileData
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/DirectorModule/BrnDirectorModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

#include <cstddef>   // offsetof

// BrnDirector::DirectorIO::OutputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. Write-side sibling of the InputBuffer accessor TU
// (BrnDirectorModuleIOInputBuffer.cpp).
//
//   read-lock getters  @ 0x823B33B0 / 0x823B23F8 / 0x823B3458 / 0x823B2548 / 0x823B3500
//   write-lock getters @ 0x82207848 / 0x82206A58 / 0x822077A0 / 0x822078F0
//   camera setters     @ 0x8224EF70 (SetCameraOutput) / 0x82233BA0 (SetCgsCamera)
//
// Every accessor first checks the IOBuffer lock-state flag and asserts on violation, exactly as
// the X360 bodies do (the original streams the file/line via CgsDev::Assert; CGS_ASSERT carries the
// stringized condition). The bodies then return the address of the member the X360 addresses by raw
// offset, or forward operator= into the embedded camera. Note which lock bit each function tests --
// several Get* deliberately assert the WRITE lock; this mirrors the asm and is not "fixed".

namespace BrnDirector
{
namespace DirectorIO
{
    // ---- byte-offset pins (X360-recovered, x64-gate-safe) -----------------------------------
    // Pin ONLY offsets identical on console AND the x64 compile-gate host -- i.e. the members that
    // precede the widening BrnDirector::Camera::Camera (mCameraOutput). That camera holds three raw
    // pointer members (mpDebugInfoBehaviour / mpSourceShot / mpCrashAnalysis) that widen 4->8 on the
    // host (console sizeof 0x160 -> host 0x170), pushing every member at/after mCameraOutput 16 bytes
    // past its console offset. Camera.h documents this as "parity BY NAMED MEMBER, not by byte
    // offset". So mCameraOutput and everything after it are NOT byte-pinned here, and we do NOT
    // assert sizeof(BrnDirector::Camera::Camera). mCgsCamera (pointer-free, precedes the widening
    // member) and CgsGraphics::Camera's own pointer-free stride ARE identical on both and stay pinned.
    void OutputBuffer::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mCgsCamera)               == 0x0010), "mCgsCamera @0x0010");
        CGS_STATIC_ASSERT((sizeof(CgsGraphics::Camera)                      == 0x0170), "CgsGraphics::Camera stride 0x170");
    }

    // ---- Construct ---------------------------------------------------------------------------

    // ARTIST 0x8225C960: initialize each reused IO-stack payload. The embedded director
    // camera is constructed at 0x8225C998..99C, independently of any later camera publication.
    // Both request interfaces emit Construct followed by Clear, and the timer requests
    // reset their flags with identity multipliers rather than zeroing the whole buffer.
    void OutputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        for (s32 liSerialiser = 0; liSerialiser < BrnReplays::ReplayIO::KI_MAX_SERIALISERS;
             ++liSerialiser)
        {
            mReplayRequestInterface.mapSerialisers[liSerialiser] = 0;
        }
        mCameraOutput.Construct();
        mResourceInterface.Construct();
        mDirectorOutputInterface.Construct();
        mVaultRequestInterface.mRequestQueue.Construct();
        mVaultRequestInterface.mRequestQueue.Clear();
        mTimerRequestInterface.Clear();
        mbNewProfileData = false;
        mbRequestHookEnumeration  = false;
    }

    // DWARF BrnDirectorModuleIO.h:393 (home BrnDirectorModuleIO.cpp). The X360 body is the base
    // teardown alone, `b CgsModule::IOBuffer::Destruct`, ICF-folded with PropEntityIO's twin at
    // 0x822DC3D0, which DestroyIOBuffer<OutputBuffer> calls at 0x823ACD6C.
    void OutputBuffer::Destruct()
    {
        CgsModule::IOBuffer::Destruct();
    }

    // ---- read-lock-asserted getters ---------------------------------------------------------

    // X360 0x823B23F8: return &mNewProfileData (this+0x720), read-lock asserted.
    const BrnDirector::GameState::DirectorProfileData* OutputBuffer::GetDirectorProfileData() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 463);
        return &mNewProfileData;
    }

    // X360 0x823B2548: return &mReplayRequestInterface (this+0x724), read-lock asserted.
    const BrnReplays::ReplayIO::RequestInterface* OutputBuffer::GetReplayRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 472);
        return &mReplayRequestInterface;
    }

    // ---- write-lock-asserted getters --------------------------------------------------------

    // The @0x0750 request byte (MainDirector::Update writes it, BridgeDirectorToGui reads it).
    bool OutputBuffer::GetRequestHookEnumeration() const
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading");
        return mbRequestHookEnumeration;
    }

    // X360 0x82206A58: return &mReplayRequestInterface (this+0x724). Tests the WRITE lock (bit 3).
    BrnReplays::ReplayIO::RequestInterface* OutputBuffer::GetReplayRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 473);
        return &mReplayRequestInterface;
    }

    // ---- +0x510 ATTRIBSYS VAULT request interface accessors (read/write) --------------------
    // Re-homed 2026-08-01: this is NOT a timer sub-record. Both consumers agree it is an
    // AttribSysRequestInterface<512> -- LoadDirectorModule appends its queue into the GameData
    // input's AttribSys queue, and DirectorResourceManager::Prepare calls
    // AttribSysRequestInterface<512>::RegisterVault @0x82256428 on it.

}
}

#undef CGS_ARTIST_FILE
