#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_DispatchInputBuffer.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\EffectsModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

// BrnEffects::EffectsIO::DispatchInputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. The per-frame input payload the effects dispatch pass reads while
// building the graphics DispatchFrame. Named members accessed BY NAME (the committed
// RendererIO::OutputBuffer pattern); the byte offsets in the header banner are X360-pinned.
// Every accessor shares the recurring CgsModule::IOBuffer lock-guard prologue: getters test
// bit 4 (eStatusLockedForRead, "Not locked for reading\n"), setters test bit 3
// (eStatusLockedForWrite, "Not locked for writing\n"). (These Effects lock strings carry the
// trailing \n per the X360 rodata.)

namespace BrnEffects
{
namespace EffectsIO
{

// ============================== construction ==============================

// X360 0x82288120: default-construct the dispatch input buffer. Asm store order:
//   1. stb 1,0(this)                     -> IOBuffer::Construct() (status = eStatusConstructed)
//   2. stvx128 zero @+0x20/+0x30/+0x40   -> the three light Vector3s cleared (SetZero x3)
//   3. stw 0,0x10(this)                  -> mpDispatchFrame = nullptr
//   4. bl Camera::Clear(this+0x50)       -> mCameraInput.Clear()
//   5. stw 0,4(this)                     -> mpBaseEffectsFrame = nullptr
//   6. loop slot=0,1: stw 0,(slot+2)*4   -> mapFXEventsEffectsFrames[slot] = nullptr
//   7. stw 0,0x1B0(this)                 -> mpEnvironmentMap = nullptr
// mfWhiteLevel (+0x1B4) is deliberately left uninitialised (no store in the asm).
void DispatchInputBuffer::Construct()
{
    IOBuffer::Construct();                 // stb 1, 0(this) -- eStatusConstructed

    mKeyLightDirection.SetZero();          // stvx128 v0, this+0x20
    mKeyLightColour.SetZero();             // stvx128 v0, this+0x30
    mAverageIrradianceColour.SetZero();    // stvx128 v0, this+0x40

    mpDispatchFrame = 0;             // stw 0, 0x10(this)
    mCameraInput.Clear();                  // bl Camera::Clear(this+0x50)
    mpBaseEffectsFrame = 0;          // stw 0, 4(this)

    for (u8 luSlot = 0; luSlot < 2; ++luSlot)   // loop 0x82288174..0x82288190
        mapFXEventsEffectsFrames[luSlot] = 0;   // stwx 0, (slot+2)*4(this)

    mpEnvironmentMap = 0;            // stw 0, 0x1B0(this)
}

}   // namespace EffectsIO
}   // namespace BrnEffects

// DecFIGS EffectsModuleIO.cpp:118: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<DispatchInputBuffer> @0x823AED40 calls.
void BrnEffects::EffectsIO::DispatchInputBuffer::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
