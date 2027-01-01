// ============================================================================
// b5-decomp/src/GameSource/World/BrnWorldModuleIO_DispatchOutputBuffer.cpp
//
// Out-of-line bodies for the 15 class:BrnWorldIO::DispatchOutputBuffer accessors/mutators the X360
// build emitted for the World module's per-frame graphics-dispatch OUTPUT buffer (the resolved
// lighting/fog aggregates). Each body tests the inherited IOBuffer status flag then acts on the
// named member:
//   - const getters assert the read-lock and return the member BY VALUE (single lvx/stvx per
//     Vector3/Vector4 lane, four lvx/stvx for the Matrix44 sret);
//   - setters assert the write-lock ("Not locked for writing\n") and copy the by-value param in
//     (the incoming vector is spilled to a high lane register across the assert call, then one
//     stvx128 -- or four for a Matrix44 -- stores it store-for-store).
//
// ASSERT-STRING PARITY (verifier rodata notes, matched verbatim): the getter read-lock rodata for
// this buffer carries NO trailing newline ("Not locked for reading") EXCEPT GetWhiteLevel, whose
// rodata carries "Not locked for reading\n"; every setter carries "Not locked for writing\n".
// ============================================================================
#include "GameSource/World/BrnWorldModuleIO_DispatchOutputBuffer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

namespace BrnWorldIO
{

}   // namespace BrnWorldIO

// DecFIGS BrnWorldModuleIO.cpp:188.
void BrnWorldIO::DispatchOutputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
}

// DecFIGS BrnWorldModuleIO.cpp:203: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<DispatchOutputBuffer> @0x823AEB98 calls.
void BrnWorldIO::DispatchOutputBuffer::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
