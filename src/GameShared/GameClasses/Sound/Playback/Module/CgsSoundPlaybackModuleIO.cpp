// =============================================================================
// CgsSoundPlaybackModuleIO.cpp -- the playback Module's IO buffer pair bodies.
//
// ARTIST holds no standalone copy of these functions: they are inlined at every
// IOBufferStack carve site and at the Module::Update drain, so the file is a member
// of the BrnSoundUnity translation unit (DWARF compile unit BrnSoundUnity.cpp; the
// DecFIGS image emits them at 0x822B0C / 0x825D88 / 0x8534A8..0x853720 between the
// CgsSoundPlaybackModule.cpp and Ginsu members). The bodies are the DecFIGS ones,
// corroborated by ARTIST's inline copies:
//   InputBuffer::Construct   -- CreateIOBuffer<InputBuffer>  @ 0x826C5B68 (the base
//                               IOBuffer::Construct status store, nothing else)
//   InputBuffer::Destruct / Clear -- empty (DecFIGS 0x825D88 / 0x822B0C)
//   OutputBuffer::Construct  -- base Construct, the queue's Construct, the freed-buffer
//                               array's Construct, then Clear() (DecFIGS 0x853720;
//                               CreateIOBuffer<OutputBuffer> @ 0x826C5C40)
//   OutputBuffer::Clear      -- the queue's Clear and the array's Clear (DecFIGS
//                               0x8534A8; Module::Update @ 0x826E9700 inlines it)
//   OutputBuffer::Prepare / Release -- Clear(), return true (DecFIGS 0x8536FC / 0x8536D8)
//   OutputBuffer::Destruct   -- Clear() (DecFIGS 0x8536D4: a branch to Clear;
//                               DestroyIOBuffer<OutputBuffer> @ 0x826C5D38 stores the
//                               queue's Clear and the array length)
// =============================================================================

#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModuleIO.h"

namespace CgsSound
{
namespace Playback
{
namespace Module
{
namespace Io
{

// ---------------------------------------------------------------------------
// InputBuffer  (DWARF cpp:52 / :69 / :87)
// ---------------------------------------------------------------------------
void InputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
}

void InputBuffer::Destruct()
{
}

void InputBuffer::Clear()
{
}

// ---------------------------------------------------------------------------
// OutputBuffer  (DWARF cpp:~40 / :124 / :141 / :158 / :173)
// ---------------------------------------------------------------------------
void OutputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mRequestQueue.Construct();
    mStreamBuffersFreed.Construct();
    Clear();
}

bool OutputBuffer::Prepare()
{
    Clear();
    return true;
}

bool OutputBuffer::Release()
{
    Clear();
    return true;
}

void OutputBuffer::Destruct()
{
    Clear();
}

void OutputBuffer::Clear()
{
    mRequestQueue.Clear();
    mStreamBuffersFreed.Clear();
}

} // namespace Io
} // namespace Module
} // namespace Playback
} // namespace CgsSound
