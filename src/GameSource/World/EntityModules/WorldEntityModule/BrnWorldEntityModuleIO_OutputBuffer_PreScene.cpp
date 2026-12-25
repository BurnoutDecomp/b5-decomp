#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\BrnWorldEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

#include <cstddef>   // offsetof

// BrnWorld::WorldEntityIO::OutputBuffer_PreScene accessors, reconstructed from
// BURNOUT_X360_ARTIST.XEX (DWARF BrnWorldEntityModuleIO.h:109 struct). This TU bodies the
// three X360-emitted accessors of the world-entity pre-scene output buffer:
//
//   GetSceneInputInterface() const @ 0x827A2938 -> &mSceneInputInterface (this + 0xD0 == 208),
//                                                   asserts read-lock  (bit 4) [DWARF :120]
//   GetSceneInputInterface()       @ 0x822BA378 -> &mSceneInputInterface (this + 0xD0 == 208),
//                                                   asserts write-lock (bit 3) [DWARF :121]
//   GetGameEventQueue()            @ 0x822BA420 -> &mGameEventQueue (this + 0xC7F20 == 818976),
//                                                   asserts write-lock (bit 3) [DWARF :124/:150]
//
// The const getter tests the read-lock bit (`extrwi r11,r11,1,27` == bit 4); the mutators
// test the write-lock bit (`extrwi r11,r11,1,28` == bit 3). mSceneInputInterface sits at
// this + 208 (after the three prop-queue members); mGameEventQueue at this + 818976
// (asm: `addis r3,this,0xC; addi r3,r3,0x7F20`). The streamed "\n" is dropped from the
// stringized condition, as in the sibling OutputBuffer_Prepare accessor.

namespace BrnWorld
{
namespace WorldEntityIO
{
    void OutputBuffer_PreScene::_AssertLayout()
    {
        // X360 32-bit byte offsets retired 2026-07-24: typed members (host pointers)
        // -> semantic-by-NAME layout; the X360 offsets live as comments in the header.
    }

    // ---- ADDITIVE 2026-08-12 (prop-spawn wave, agent B6) -----------------------------
    // The READ-LOCK const twins of the queue trio -- the three the world module's
    // BridgeWorldModuleToPropModule_PreScene @0x827AACF8 calls to hand the streamer's prop
    // notifications to the prop entity module. Each X360 body is the sibling shape of the
    // write twin above with the read-lock bit (`lbz r11,0(this) ; extrwi r11,r11,1,27` ==
    // IsBufferLockedForReading) and the "Not locked for reading\n" tripwire; the streamed
    // "\n" is dropped from the stringized condition as everywhere else in this TU.

    // DecFIGS BrnWorldEntityModuleIO.cpp:68: the base teardown, then the sound world-load queue's
    // Destruct (BaseEventQueue<SoundWorldLoadEvent>::Destruct, inline: ARTIST 0x822D8B60 stores 0 to
    // this+0xC8538, the queue's miLength).
    void OutputBuffer_PreScene::Destruct()
    {
        CgsModule::IOBuffer::Destruct();
        mSoundWorldLoadInterface.Destruct();
    }
}
}

#undef CGS_ARTIST_FILE
