#pragma once

// Canonical (DWARF) home for the BrnWorld::WorldEntityIO world-entity IO buffers
// (BrnWorldEntityModuleIO.h). GROWN 2026-07-24 by the WorldEntityModule TU: the
// buffers' opaque foreign-type storage is now the real typed members (their homes
// have all landed), and the module-facing accessors are typed. X360 32-bit byte
// offsets are kept as COMMENTS (several members now hold host pointers, so the
// x64 layout departs; semantic parity is by NAME per the x64 gate).
//
// X360-emitted accessors homed here (addresses per body):
//   OutputBuffer_Prepare::GetResourceRequestInterface       @ 0x822BA180 (w) / 0x827A2728 (r)
//   OutputBuffer_PostPhysics::GetResourceRequestInterface   @ 0x822BA810 (w)
//   OutputBuffer_PostPhysics::GetSceneInputInterface        @ 0x822BA960 (w) / 0x827A2F20 (r)
//   OutputBuffer_PostPhysics::GetStatusInterface            @ 0x827A2E78 (r) / 0x822BA8B8 (w)
//   InputBuffer_GenerateDispatchLists::Get/SetDispatchFrame @ 0x822BAA08 / 0x827A2FC8
//   InputBuffer_GenerateDispatchLists::Get/SetShadowMap     @ 0x822BAAB0 / 0x827A3070
//   InputBuffer_PreScene::GetActiveRaceCarInterface         @ 0x822BA228 (r)
//   InputBuffer_PreScene::GetRequestInterface               @ 0x822BA2D0 (r)
//   InputBuffer_PreScene::AppendRequestInterface            @ 0x827A2888 (w)
//   InputBuffer_PreScene::SetActiveRaceCarInterface         @ 0x827A27D0 (w)
//   InputBuffer_PostPhysics::GetGameActionQueue             @ 0x822BA768 (r) / 0x827A2D28 (w)
//   OutputBuffer_PreScene::GetSceneInputInterface           @ 0x827A2938 (r) / 0x822BA378 (w)
//   OutputBuffer_PreScene::GetGameEventQueue                @ 0x822BA420 (w)
//   OutputBuffer_PreScene::GetPropGraphicsLoadedQueue       @ 0x822BA4C8 (w)
//   OutputBuffer_PreScene::GetPropGraphicsUnloadedQueue     @ 0x822BA618 (w)
//   OutputBuffer_PreScene::GetPropInstancesNeededForZoneQueue (queue trio :146)
//   OutputBuffer_PreScene::GetSoundWorldLoadInterface       @ 0x822BA6C0 (w)
//   OutputBuffer_PreScene::SetPlayerZoneNumber              (miPlayerZoneNumber :152,
//     the X360 UpdateStream store @ buffer+821764)

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsEventQueue.h"          // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<N,A>
#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h" // InSceneUpdateInterface
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h" // RequestInterface<4096>
#include "GameSource/World/EntityModules/WorldEntityModule/SharedIO/BrnWorldEntityRequestInterface.h" // RequestInterface
#include "GameSource/World/EntityModules/WorldEntityModule/SharedIO/BrnWorldEntityStatusInterface.h"  // StatusInterface
#include "GameSource/World/EntityModules/PropEntityModule/SharedIO/BrnPropGraphicsAndZoneEvents.h"    // Prop* events
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface
#include "GameSource/Sound/Module/SharedIO/BrnSoundRootSharedIO.h" // BrnSound::Module::Io::SoundWorldLoadEvent
#include "GameSource/GameState/BrnGameEvents.h"                    // BrnGameState::GameStateModuleIO::GameEventQueue (DWARF :318 typedef)

namespace CgsGraphics
{
    class DispatchFrame;    // pointer-only members below; class matches CgsDispatcher.h:211 (mangling)
}
namespace BrnWorld
{
    struct ShadowMap;       // pointer-only member below; struct matches BrnShadowMap.h:64 (mangling)
}

namespace BrnWorld
{
namespace WorldEntityIO
{
    // The world-entity resource-request pipe (DWARF :80 etc.).
    typedef BrnResource::GameDataIO::RequestInterface<4096> ResourceRequestInterface;
    // The scene-manager input interface the world entities are added through.
    typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface SceneInputInterface;

    // DWARF BrnWorldEntityModuleIO.h:61 — the world-entity "prepare" phase output buffer.
    class OutputBuffer_Prepare : public CgsModule::IOBuffer
    {
    public:
        // PC restoration of the CreateIOBuffer<T> Construct step (the X360 stack template
        // runs T::Construct after the alloc; the PC generic placement-news only): raise
        // the IOBuffer status base, bring up the request queue + the scene input aggregate.
        void Destruct();   // DecFIGS BrnWorldEntityModuleIO.cpp:35, out of line (ARTIST DestroyIOBuffer 0x827B7670 calls it)
        // Out of line (DecFIGS BrnWorldEntityModuleIO.cpp, EntityModuleUnity; ARTIST 0x822EDF20): the world
        // unity's CreateIOBuffer<OutputBuffer_Prepare> 0x827B7598 calls it and cannot see the body.
        void Construct();

        // 0x822BA180 — write-lock tripwire ("Not locked for writing"); X360 this+4.
        ResourceRequestInterface* GetResourceRequestInterface();
        // 0x827A2728 — read-lock tripwire ("Not locked for reading").
        const ResourceRequestInterface* GetResourceRequestInterface() const;

        // 0x827BBC50 — write-lock tripwire ("Not locked for writing"), DWARF :76.
        // 0x827BBBA8 — read-lock tripwire ("Not locked for reading"), DWARF :75.
        // Both return &mSceneInputInterface (X360 this+0x1020). WorldModule::
        // PrepareWorldCollision @0x827C9478 calls BOTH: the non-const one under its own
        // LockForWrite bracket (to hand the module its scene sink), the const one under
        // the LockBuffersForIO read bracket (to append the staged requests out).
        SceneInputInterface* GetSceneInputInterface();
        const SceneInputInterface* GetSceneInputInterface() const;

        static void _AssertLayout();

    private:
        // X360 layout: 1-byte IOBuffer status, +1..+3 pad, member at +4.
        u8                       maStatusPad[3];
        ResourceRequestInterface mResourceRequestInterface;   // :80 (X360 +4)
        SceneInputInterface      mSceneInputInterface;        // :81 (attested by
                                                              // WorldModule::Prepare)
    };

    // ========================================================================
    // BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics (DWARF BrnWorldEntityModuleIO.h:234).
    class OutputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
    public:
        // X360 0x822EDFF0 -- IOBuffer status, the request queue Construct+Clear, the five
        // status flags (0/0/0/1/1) and the scene input aggregate.
        void Destruct();   // DecFIGS BrnWorldEntityModuleIO.cpp:145, out of line (ARTIST DestroyIOBuffer 0x827B7820 calls it)
        // DecFIGS BrnWorldEntityModuleIO.cpp:136, out of line (ARTIST CreateIOBuffer<> 0x827B7800
        // calls it).
        void Construct();

        // X360 0x822BA810: write-lock; X360 this+4.
        ResourceRequestInterface* GetResourceRequestInterface();
        // Read-lock const twin (the world streamer's request flush is drained through
        // it by WorldModule::BridgeEntityModulesToOutput_PostPhysics @0x827AEEB0).
        const ResourceRequestInterface* GetResourceRequestInterface() const;
        // X360 0x822BA960: write-lock; the scene input interface (X360 this+0x1020 == 4128).
        SceneInputInterface* GetSceneInputInterface();
        // ⭐ X360 0x827A2F20: READ-lock const twin of the writer above, same member
        // (X360 this+0x1020 == 4128). ADDED 2026-08-19 (wave Q5 cluster F3) -- see the body's banner:
        // the console really does emit both overloads and only the writer had been modelled,
        // which is why WorldBridgeEntityModulesToScene.cpp's post-physics world-entity leg
        // carried a FLAG blaming an X360 "lock ordering" that does not exist.
        const SceneInputInterface* GetSceneInputInterface() const;
        // X360 0x827A2E78: read-lock; X360 this+822896.
        const StatusInterface* GetStatusInterface() const;
        // X360 0x822BA8B8: write-lock; X360 this+822896.
        StatusInterface* GetStatusInterface();

        static void _AssertLayout();

    private:
        u8                       maStatusPad[3];
        ResourceRequestInterface mResourceRequestInterface;   // :257 (X360 +4)
        SceneInputInterface      mSceneInputInterface;        // :258 (X360 +0x1020 == 4128)
        StatusInterface          mStatusInterface;            // :259 (X360 +822896)
    };

    // ========================================================================
    // BrnWorld::WorldEntityIO::InputBuffer_GenerateDispatchLists
    // (DWARF BrnWorldEntityModuleIO.h:~278). The two payload fields are POINTERS
    // (the X360 stored them as 32-bit addresses; the consumers dereference them:
    // DispatchFrame::GetList / ShadowMap::CalcLodDistanceModifier).
    class InputBuffer_GenerateDispatchLists : public CgsModule::IOBuffer
    {
    public:
        typedef CgsModule::VariableEventQueue<32768, 16> SceneResultQueue;

        // X360 0x822D8BC8 -- IOBuffer status, the dispatch-frame pointer cleared, the
        // scene-result queue Construct (VariableEventQueue<32768,16>, the maPayload span --
        // X360 +8, and 8 + sizeof(VEQ<32768,16>) == 0x8018 == the shadow-map slot) and the
        // shadow-map pointer cleared.
        void Destruct();   // DecFIGS BrnWorldEntityModuleIO.cpp:160, out of line (ARTIST DestroyIOBuffer 0x827BA1C8 calls it)
        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            mpDispatchFrame = 0;
            mSceneResultQueue.Construct();
            mpShadowMap = 0;
        }

        // ADDITIVE (WorldModule::GenerateDispatchLists @0x827D1CE8 seeds the
        // frustum-result event here before the world dispatch feed runs --
        // X360 accessor sub_827BBCF8, spelled GetSceneResultQueue like the
        // sibling race-car/traffic/prop dispatch inputs). The member it returns is
        // pinned by the X360 span: Construct @0x822D8BC8 runs
        // VariableEventQueue<32768,16>::Construct(this+8) and the shadow-map pointer
        // sits at this+0x8018 == 8 + sizeof(VariableEventQueue<32768,16>) (32784).
        // Out of line like its three siblings (DWARF h:276 / :282 the non-const accessor): ARTIST keeps
        // 0x827BBCF8 with the streamed write-lock assert (BrnWorldEntityModuleIO_InputBuffer_GenerateDispatchLists.cpp).
        SceneResultQueue* GetSceneResultQueue();

        // X360 0x822BAA08 (read-lock) / 0x827A2FC8 (write-lock); X360 this+4.
        CgsGraphics::DispatchFrame* GetDispatchFrame() const;
        void SetDispatchFrame( CgsGraphics::DispatchFrame* lpDispatchFrame );
        // X360 0x822BAAB0 (read-lock) / 0x827A3070 (write-lock); X360 this+0x8018.
        BrnWorld::ShadowMap* GetShadowMap() const;
        void SetShadowMap( BrnWorld::ShadowMap* lpShadowMap );

        static void _AssertLayout();

    private:
        CgsGraphics::DispatchFrame* mpDispatchFrame;             // X360 +4
        SceneResultQueue            mSceneResultQueue;           // X360 +8 (32784 B)
        BrnWorld::ShadowMap*        mpShadowMap;                 // X360 +0x8018
    };

    // ========================================================================
    // BrnWorld::WorldEntityIO::InputBuffer_PreScene (DWARF BrnWorldEntityModuleIO.h:~95).
    class InputBuffer_PreScene : public CgsModule::IOBuffer
    {
    public:
        typedef RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveRaceCarInterface;

        // X360 0x822D8B18 -- IOBuffer status, the race-car interface Clear, then the two
        // RequestInterface flag bytes (+10496/+10497) cleared.
        void Destruct();   // DecFIGS BrnWorldEntityModuleIO.cpp:49, out of line (ARTIST DestroyIOBuffer 0x827B8B48 calls it)
        // Out of line (ARTIST 0x822D8B18; the world unity's CreateIOBuffer<InputBuffer_PreScene> 0x827B8A78
        // calls it).
        void Construct();

        // X360 0x822BA228: read-lock; X360 this+16.
        const ActiveRaceCarInterface* GetActiveRaceCarInterface() const;
        // X360 0x822BA2D0: read-lock; X360 this+10496.
        const RequestInterface* GetRequestInterface() const;
        // X360 0x827A2888: write-lock; merges lrOther into mRequestInterface.
        void AppendRequestInterface( const RequestInterface& lrOther );
        // X360 0x827A27D0: write-lock; copies the race-car payload (X360 10480 bytes).
        void SetActiveRaceCarInterface( const ActiveRaceCarInterface& lrInterface );

        static void _AssertLayout();

    private:
        ActiveRaceCarInterface mActiveRaceCarInterface;   // :~96 (X360 +16, 10480B)
        RequestInterface       mRequestInterface;         // :~98 (X360 +10496)
    };

    // ========================================================================
    // BrnWorld::WorldEntityIO::InputBuffer_PostPhysics (DWARF BrnWorldEntityModuleIO.h:212).
    class InputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
    public:
        // The GameAction event pipe (X360 VariableEventQueue<13312,16>).
        typedef CgsModule::VariableEventQueue<13312, 16> GameActionQueue;

        // X360 0x822D8BB0 -- IOBuffer status then the game-action queue (this+4).
        void Destruct();   // DecFIGS BrnWorldEntityModuleIO.cpp:130, out of line (ARTIST DestroyIOBuffer 0x827BA018 calls it)
        // Out of line (ARTIST 0x822D8BB0; the world unity's CreateIOBuffer<InputBuffer_PostPhysics> 0x827B9F48
        // calls it).
        void Construct();

        // X360 0x822BA768: read-lock; X360 this+4.
        const GameActionQueue* GetGameActionQueue() const;
        // X360 0x827A2D28: write-lock; X360 this+4.
        GameActionQueue* GetGameActionQueue();

        static void _AssertLayout();

    private:
        u8              maStatusPad[3];
        GameActionQueue mGameActionQueue;   // :229 (X360 +4)
    };

    // ========================================================================
    // BrnWorld::WorldEntityIO::OutputBuffer_PreScene (DWARF BrnWorldEntityModuleIO.h:109).
    class OutputBuffer_PreScene : public CgsModule::IOBuffer
    {
    public:
        typedef CgsModule::EventQueue<BrnWorld::PropEntityIO::PropInstancesNeededForZoneEvent, 30> PropInstancesNeededForZoneQueue;
        typedef CgsModule::EventQueue<BrnWorld::PropEntityIO::PropGraphicsLoadedEvent, 25>         PropGraphicsLoadedQueue;
        typedef CgsModule::EventQueue<BrnWorld::PropEntityIO::PropGraphicsUnloadedEvent, 25>       PropGraphicsUnloadedQueue;
        typedef BrnGameState::GameStateModuleIO::GameEventQueue                                     GameEventQueue;   // DWARF :318
        typedef CgsModule::EventQueue<BrnSound::Module::Io::SoundWorldLoadEvent, 25>               SoundWorldLoadInterface;

        // X360 0x822EDF78 -- IOBuffer status then, in the console's own call order, the
        // scene input aggregate, the game-event queue, the two prop graphics queues, the
        // prop-instances-needed queue, the sound world-load queue and the player zone number
        // seeded to -1.
        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            mSceneInputInterface.Construct();
            mGameEventQueue.Construct();
            mPropGraphicsLoadedQueue.Construct();
            mPropGraphicsUnloadedQueue.Construct();
            mPropInstancesNeededForZoneQueue.Construct();
            mSoundWorldLoadInterface.Construct();
            miPlayerZoneNumber = -1;
        }
        void Destruct();   // DecFIGS BrnWorldEntityModuleIO.cpp:68, out of line (ARTIST 0x822D8B60; DestroyIOBuffer 0x827B6840 calls it)

        // X360 0x827A2938 (read-lock) / 0x822BA378 (write-lock); X360 this+208.
        const SceneInputInterface* GetSceneInputInterface() const;
        SceneInputInterface* GetSceneInputInterface();
        // X360 0x822BA420: write-lock; X360 this+818976.
        GameEventQueue* GetGameEventQueue();
        // X360 0x827A29E0: read-lock (WorldModule::BridgeWorldEntityInfoToOutput
        // @0x827ADD78 drains the queue through it).
        const GameEventQueue* GetGameEventQueue() const;
        // Queue trio (:146/:147/:148; X360 +4/+76/+140).
        PropInstancesNeededForZoneQueue* GetPropInstancesNeededForZoneQueue();
        // X360 0x822BA4C8: write-lock; X360 this+76.
        PropGraphicsLoadedQueue* GetPropGraphicsLoadedQueue();
        // X360 0x822BA618: write-lock; X360 this+140.
        PropGraphicsUnloadedQueue* GetPropGraphicsUnloadedQueue();

        // ---- ADDITIVE GROW 2026-08-12 (prop-spawn wave, agent B6) ----------------------
        // The READ-LOCK const twins of the queue trio. These are the CONSUMER side of the
        // world streamer's prop notifications: WorldModule::BridgeWorldModuleToPropModule_-
        // PreScene @0x827AACF8 reads all three through them and Appends each onto the prop
        // entity module's pre-scene input queues. Without them the trio had a producer
        // (WorldEntityModule::UpdateStream / OnWorldGraphicsLoadComplete) and no reader.
        // Each X360 body is the same shape as its write twin but tests the READ-lock bit
        // (`extrwi r11,r11,1,27` == bit 4, "Not locked for reading") and returns the member:
        //   0x827A2A88  -> this + 0x04C (mPropGraphicsLoadedQueue)         DWARF :126
        //   0x827A2B30  -> this + 0x004 (mPropInstancesNeededForZoneQueue) DWARF :129
        //   0x827A2BD8  -> this + 0x08C (mPropGraphicsUnloadedQueue)       DWARF :132
        // (+4/+76/+140 is self-consistent: EventQueue<...,30> over the 2-byte event is
        // 12 + 60 = 72 bytes, so 4 + 72 == 76, and round4(12 + 50) == 64, so 76 + 64 == 140.)
        const PropInstancesNeededForZoneQueue* GetPropInstancesNeededForZoneQueue() const;
        const PropGraphicsLoadedQueue*         GetPropGraphicsLoadedQueue() const;
        const PropGraphicsUnloadedQueue*       GetPropGraphicsUnloadedQueue() const;

        // DWARF WorldEntityIO::OutputBuffer_PreScene::GetPlayerZoneNumber (BrnWorldBridgesUnity
        // dump). A HEADER INLINE, not an own-TU export: its only consumer, the prop bridge
        // @0x827AACF8, open-codes the load as a bare `lwzx r11, buffer, 0xC8604` with NO
        // read-lock tripwire, so the inline carries no assert either.
        s32 GetPlayerZoneNumber() const { return miPlayerZoneNumber; }
        // X360 0x822BA6C0: write-lock; X360 this+820528.
        SoundWorldLoadInterface* GetSoundWorldLoadInterface();
        // X360 0x827A2C80: read-lock (BridgeWorldEntityInfoToOutput @0x827ADD78).
        const SoundWorldLoadInterface* GetSoundWorldLoadInterface() const;
        // miPlayerZoneNumber :152, header-inline without a lock assert (PS3 line BrnWorldEntityModuleIO.h:297; ARTIST
        // UpdateStream stores it at 0x822F98B8 with no test).
        void SetPlayerZoneNumber( s32 liPlayerZoneNumber ) { miPlayerZoneNumber = liPlayerZoneNumber; }

        static void _AssertLayout();

    private:
        // ⚠️ CORRECTED 2026-08-12 (prop-spawn wave, agent B6): this comment read "(X360 +16)".
        // The console offset is +4 -- pinned by the read-lock getter 0x827A2B30, whose tail is
        // `addi r3, this, 4`, and self-consistent with the +76 / +140 of the two queues that
        // follow (see the const-getter block above). Comment-only: the member is reached by
        // name, so nothing miscompiled -- but the wrong number is exactly the seed the
        // recurring console-offset bug grows from.
        PropInstancesNeededForZoneQueue mPropInstancesNeededForZoneQueue; // :146 (X360 +4)
        PropGraphicsLoadedQueue         mPropGraphicsLoadedQueue;         // :147 (X360 +76)
        PropGraphicsUnloadedQueue       mPropGraphicsUnloadedQueue;       // :148 (X360 +140)
        SceneInputInterface             mSceneInputInterface;             // :149 (X360 +208)
        GameEventQueue                  mGameEventQueue;                  // :150 (X360 +818976)
        SoundWorldLoadInterface         mSoundWorldLoadInterface;         // :151 (X360 +820528)
        // ⚠️ CORRECTED 2026-08-12 (prop-spawn wave, agent B6): this comment read "(X360
        // +821764)" (0xC8A04). The console offset is +820740 == 0xC8604 -- the SAME word both
        // ends of the pipe touch: UpdateStream @0x822F9740 writes it with
        // `lis r10,0xC ; ori r10,r10,0x8604 ; stwx r11,r21,r10` and the prop bridge
        // @0x827AACF8 reads it with the identical `lis/ori/lwzx` pair. Comment-only (the
        // member is reached by name), but the two numbers disagreeing by 1024 is precisely
        // the kind of provenance rot that hides a real mismatch.
        s32                             miPlayerZoneNumber;               // :152 (X360 +820740)
    };

    // ========================================================================
    // The four buffers that carry nothing but the base IOBuffer status word: DWARF
    // BrnWorldEntityModuleIO.h:156 / :170 / :184 / :198 list each with Construct() and
    // Destruct() and no members. ARTIST's CreateIOBuffer<T> / DestroyIOBuffer<T> for them
    // (0x827B6C70 / 0x827B6D40 for OutputBuffer_PostScene, and the siblings) call the
    // ICF-folded base bodies 0x822D8BA0 / 0x822DC3D0.
    struct InputBuffer_PostScene : public CgsModule::IOBuffer
    {
        void Construct();
        void Destruct();
    };

    struct OutputBuffer_PostScene : public CgsModule::IOBuffer
    {
        void Construct();
        void Destruct();
    };

    struct InputBuffer_PrePhysics : public CgsModule::IOBuffer
    {
        void Construct();
        void Destruct();
    };

    struct OutputBuffer_PrePhysics : public CgsModule::IOBuffer
    {
        void Construct();
        void Destruct();
    };
}
}

#ifndef CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE
#define CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\BrnWorldEntityModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnWorld { namespace WorldEntityIO {
    // X360 0x822BAA08: read-lock; return muDispatchFrame (this+4).
    inline CgsGraphics::DispatchFrame* InputBuffer_GenerateDispatchLists::GetDispatchFrame() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 278);
        return mpDispatchFrame;
    }

    // X360 0x827A2FC8: write-lock; set muDispatchFrame (this+4).
    inline void InputBuffer_GenerateDispatchLists::SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 279);
        mpDispatchFrame = lpDispatchFrame;
    }

    // X360 0x822BAAB0: read-lock; return muShadowMap (this+0x8018).
    inline BrnWorld::ShadowMap* InputBuffer_GenerateDispatchLists::GetShadowMap() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 281);
        return mpShadowMap;
    }

    // X360 0x827A3070: write-lock; set muShadowMap (this+0x8018).
    inline void InputBuffer_GenerateDispatchLists::SetShadowMap(BrnWorld::ShadowMap* lpShadowMap)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 282);
        mpShadowMap = lpShadowMap;
    }

    // X360 0x827BBCF8: write-lock; return the scene-result queue (this+8). The assert is
    // `li r5, 0x114` (0x827BBD7C) = line 276 of the header, with the header's own path (0x820194B0).
    inline InputBuffer_GenerateDispatchLists::SceneResultQueue* InputBuffer_GenerateDispatchLists::GetSceneResultQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 276);
        return &mSceneResultQueue;
    }
}}


namespace BrnWorld { namespace WorldEntityIO {
    // X360 0x822BA768: read-lock; return this + 4.
    inline const InputBuffer_PostPhysics::GameActionQueue*
    InputBuffer_PostPhysics::GetGameActionQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 223);
        return &mGameActionQueue;
    }

    // X360 0x827A2D28: write-lock; return this + 4.
    inline InputBuffer_PostPhysics::GameActionQueue*
    InputBuffer_PostPhysics::GetGameActionQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 224);
        return &mGameActionQueue;
    }
}}


namespace BrnWorld { namespace WorldEntityIO {
    // X360 0x822BA228 (R, :96) -- read-lock; return &mActiveRaceCarInterface (this + 16). DWARF
    // BrnWorldEntityModuleIO.h:96 (const). Called by BrnWorld::WorldEntityModule::PreSceneUpdate.
    inline const InputBuffer_PreScene::ActiveRaceCarInterface*
    InputBuffer_PreScene::GetActiveRaceCarInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 96);
        return &mActiveRaceCarInterface;
    }

    // X360 0x822BA2D0 (R, :100) -- read-lock; return &mRequestInterface (this + 10496).
    inline const RequestInterface* InputBuffer_PreScene::GetRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 100);
        return &mRequestInterface;
    }

    // X360 0x827A2888 (W, :99) -- write-lock; merge lrOther into mRequestInterface
    // (RequestInterface::Append OR-merges the two collision-world request flags).
    inline void InputBuffer_PreScene::AppendRequestInterface(const RequestInterface& lrOther)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 99);
        mRequestInterface.Append(lrOther);
    }

    // X360 0x827A27D0 (W, :97) -- write-lock; block-copy the 10480-byte race-car input payload
    // into mActiveRaceCarInterface (this + 16). The X360 XMemCpy(this+16, src, 0x28F0) is a plain
    // 10480-byte block copy.
    inline void InputBuffer_PreScene::SetActiveRaceCarInterface(const ActiveRaceCarInterface& lrInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 97);
        mActiveRaceCarInterface = lrInterface;   // header-inline operator=: XMemCpy (0x827A2878)
    }
}}


namespace BrnWorld { namespace WorldEntityIO {
    // X360 0x822BA810: write-lock; return this + 4.
    inline ResourceRequestInterface*
    OutputBuffer_PostPhysics::GetResourceRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 246);
        return &mResourceRequestInterface;
    }

    // X360 0x827A2DD0, the read-lock const twin (WorldModule::BridgeEntityModulesToOutput_PostPhysics
    // @0x827AEEB0 drains the streamer's staged requests through it).
    inline const ResourceRequestInterface*
    OutputBuffer_PostPhysics::GetResourceRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 245);
        return &mResourceRequestInterface;
    }

    // X360 0x827A2E78: read-lock; return this + 822896.
    inline const StatusInterface*
    OutputBuffer_PostPhysics::GetStatusInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 248);
        return &mStatusInterface;
    }

    // X360 0x822BA8B8: write-lock; return this + 822896.
    inline StatusInterface*
    OutputBuffer_PostPhysics::GetStatusInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 249);
        return &mStatusInterface;
    }

    // X360 0x822BA960: write-lock; return &mSceneInputInterface (X360 this + 0x1020 == 4128).
    // Called by BrnWorld::WorldEntityModule::UpdateCollisionValidation.
    inline SceneInputInterface*
    OutputBuffer_PostPhysics::GetSceneInputInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 252);
        return &mSceneInputInterface;
    }

    // ⭐ X360 0x827A2F20: READ-lock; return &mSceneInputInterface (X360 this + 0x1020 == 4128).
    // BODIED 2026-08-19 (wave Q5 cluster F3) -- this overload had never been modelled, and its
    // absence is what parked the post-physics world-entity leg of
    // WorldModule::BridgeEntityModulesToScene_PostPhysics @0x827AB608. That leg's FLAG said the
    // getter "guards on the WRITE lock while the bridge runs read-locked (the X360 orders its
    // locks differently across the post-physics spine)". THAT WAS A HYPOTHESIS AND IT IS FALSE:
    // the console emits BOTH overloads for this member, the bridge calls the read one, and the
    // lock order is the ordinary LockBuffersForIO(dest-for-write, sources-for-read).
    // Everything below is off the raw asm (per-address JSON 0x827A2F20, re-dumped this cluster):
    //   * `lbz r11,0(r28); extrwi r11,r11,1,27` -- bit 4 (eStatusLockedForRead) =>
    //     IsBufferLockedForReading(), i.e. the CONST overload (its writer twin 0x822BA960
    //     tests bit 3, `extrwi r11,r11,1,28`);
    //   * the baked assert cites BrnWorldEntityModuleIO.h line 0xFB == 251, three lines BELOW
    //     the read GetStatusInterface (0x827A2E78, baked line 0xF8 == 248) on the same ladder,
    //     which is what the recovered ladder 245 -> +4 / 248 -> +822896 / 251 -> +4128 shows,
    //     and consistent with the member roll-call :257/:258/:259 below;
    //   * epilogue `addi r3, r28, 0x1020` == this + 4128 -- the same displacement the writer
    //     returns and the one the header records for mSceneInputInterface. Returned BY NAME.
    // Caller: WorldModule::BridgeEntityModulesToScene_PostPhysics (`bl sub_827A2F20` @0x827AB718,
    // the fourth and last Append leg).
    inline const SceneInputInterface*
    OutputBuffer_PostPhysics::GetSceneInputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 251);
        return &mSceneInputInterface;
    }
}}


namespace BrnWorld { namespace WorldEntityIO {
    // X360 0x827A2938: read-lock; return this + 208.
    inline const SceneInputInterface*
    OutputBuffer_PreScene::GetSceneInputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 120);
        return &mSceneInputInterface;
    }

    // X360 0x822BA378: write-lock; return this + 208.
    inline SceneInputInterface*
    OutputBuffer_PreScene::GetSceneInputInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 121);
        return &mSceneInputInterface;
    }

    // X360 0x822BA420: write-lock; return &mGameEventQueue (this + 818976). Called by
    // BrnWorld::WorldEntityModule::UpdateStream.
    inline OutputBuffer_PreScene::GameEventQueue* OutputBuffer_PreScene::GetGameEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 124);
        return &mGameEventQueue;
    }

    // X360 0x827A29E0: read-lock const twin (WorldModule::BridgeWorldEntityInfoToOutput
    // @0x827ADD78 appends the queue into the world update output's game event queue).
    inline const OutputBuffer_PreScene::GameEventQueue* OutputBuffer_PreScene::GetGameEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 123);
        return &mGameEventQueue;
    }

    // X360 0x827A2C80: read-lock const twin (BridgeWorldEntityInfoToOutput @0x827ADD78
    // forwards the sound world-load events into the world update output).
    inline const OutputBuffer_PreScene::SoundWorldLoadInterface* OutputBuffer_PreScene::GetSoundWorldLoadInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 135);
        return &mSoundWorldLoadInterface;
    }

    // X360 0x822BA4C8: write-lock; return &mPropGraphicsLoadedQueue (this + 76). DWARF
    // BrnWorldEntityModuleIO.h:127 (non-const). Called by
    // BrnWorld::WorldEntityModule::OnWorldGraphicsLoadComplete.
    inline OutputBuffer_PreScene::PropGraphicsLoadedQueue*
    OutputBuffer_PreScene::GetPropGraphicsLoadedQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 127);
        return &mPropGraphicsLoadedQueue;
    }

    // X360 0x822BA618: write-lock; return &mPropGraphicsUnloadedQueue (this + 140). DWARF
    // BrnWorldEntityModuleIO.h:133 (non-const). Called by
    // BrnWorld::WorldEntityModule::OnWorldGraphicsUnloadBegin.
    inline OutputBuffer_PreScene::PropGraphicsUnloadedQueue*
    OutputBuffer_PreScene::GetPropGraphicsUnloadedQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 133);
        return &mPropGraphicsUnloadedQueue;
    }

    // X360 0x822BA6C0: write-lock; return &mSoundWorldLoadInterface (this + 820528). DWARF
    // BrnWorldEntityModuleIO.h:136 (non-const). The +820528 (0xC8570) member address is
    // computed by the asm as `addis r3,this,0xD; addi r3,r3,-0x7AD0`. Called by
    // BrnWorld::WorldEntityModule::OnWorldGraphicsLoadComplete and OnWorldGraphicsUnloadBegin.
    inline OutputBuffer_PreScene::SoundWorldLoadInterface*
    OutputBuffer_PreScene::GetSoundWorldLoadInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 136);
        return &mSoundWorldLoadInterface;
    }

    // X360 0x822BA570: write-lock; returns this + 4. UpdateStream calls it at 0x822F999C.
    inline OutputBuffer_PreScene::PropInstancesNeededForZoneQueue*
    OutputBuffer_PreScene::GetPropInstancesNeededForZoneQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 130);
        return &mPropInstancesNeededForZoneQueue;
    }

    // X360 0x827A2B30 (BrnWorldEntityModuleIO.h:129 baked): read-lock; `addi r3, this, 4`.
    inline const OutputBuffer_PreScene::PropInstancesNeededForZoneQueue*
    OutputBuffer_PreScene::GetPropInstancesNeededForZoneQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 129);
        return &mPropInstancesNeededForZoneQueue;
    }

    // X360 0x827A2A88 (BrnWorldEntityModuleIO.h:126 baked): read-lock; `addi r3, this, 0x4C`.
    inline const OutputBuffer_PreScene::PropGraphicsLoadedQueue*
    OutputBuffer_PreScene::GetPropGraphicsLoadedQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 126);
        return &mPropGraphicsLoadedQueue;
    }

    // X360 0x827A2BD8 (BrnWorldEntityModuleIO.h:132 baked): read-lock; `addi r3, this, 0x8C`.
    inline const OutputBuffer_PreScene::PropGraphicsUnloadedQueue*
    OutputBuffer_PreScene::GetPropGraphicsUnloadedQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 132);
        return &mPropGraphicsUnloadedQueue;
    }
}}


namespace BrnWorld { namespace WorldEntityIO {
    // X360 0x822BA180: write-lock; return this + 4.
    inline ResourceRequestInterface*
    OutputBuffer_Prepare::GetResourceRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 73);
        return &mResourceRequestInterface;
    }

    // X360 0x827A2728: read-lock; return this + 4. DWARF BrnWorldEntityModuleIO.h:72 -- the
    // const overload; the asm tests the read-lock bit (`extrwi r11,r11,1,27` == bit 4 ==
    // IsBufferLockedForReading()) and fires "Not locked for reading". Called by
    // WorldModule::BridgeWorldResourceRequestsToOutput_Prepare.
    inline const ResourceRequestInterface*
    OutputBuffer_Prepare::GetResourceRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 72);
        return &mResourceRequestInterface;
    }

    // X360 0x827BBC50: write-lock; return this + 0x1020. DWARF BrnWorldEntityModuleIO.h:76.
    // ⭐ DE-FUDGED 2026-08-10. This accessor used to be a SINGLE overload guarded
    // `IsBufferLockedForReading() || IsBufferLockedForWriting()`, on the reasoning that the
    // one attested call site (WorldModule::Prepare's stage-8 fail path) reads under a read
    // lock. The const twin was inferred to exist and then merged away. It DOES exist, and
    // 0x827BBC50 is the non-const one: IDA has no export record for it at all (an export
    // hole -- cf. the standing "missing-from-JSON != nonexistent" rule), so it was lifted
    // straight out of the image after proving the decoder 41/41 against its exported
    // neighbour. `rlwinm r11,r11,29,31,31` == bit 3 == IsBufferLockedForWriting(), the
    // string pointer is exactly 24 bytes below the "reading" one
    // (len("Not locked for writing\n")+1), and it fires against :76.
    // This is the THIRD time this const/non-const accessor family has been met here; the
    // previous wave's 927-assert regression was calling the wrong twin of the scene-manager
    // pair. Both overloads are now real, with the console's own per-overload tripwire.
    inline SceneInputInterface*
    OutputBuffer_Prepare::GetSceneInputInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 76);
        return &mSceneInputInterface;
    }

    // X360 0x827BBBA8: read-lock; return this + 0x1020. DWARF BrnWorldEntityModuleIO.h:75 --
    // the const overload (`rlwinm r11,r11,28,31,31` == bit 4 == IsBufferLockedForReading(),
    // "Not locked for reading"). Called by WorldModule::PrepareWorldCollision @0x827C9478
    // under the scene-input/world-entity LockBuffersForIO bracket, and by
    // WorldModule::Prepare's stage-8 fail path.
    inline const SceneInputInterface*
    OutputBuffer_Prepare::GetSceneInputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDENTITYMODULEIO_H_FILE, 75);
        return &mSceneInputInterface;
    }
}}
