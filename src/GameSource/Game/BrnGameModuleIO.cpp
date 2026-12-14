#include "GameSource/Game/BrnGameModuleIO.h"

namespace BrnGame
{
namespace BrnGameModuleIO
{
    // The real GameModule vtable820D14A8 names the template lifetime entries:
    // CreateInput827E3090 and CreateOutput827E30C8 call the empty8284CB38
    // fold; DestroyInput827E3100 and DestroyOutput827E3128 do the same.
    // Prepare/ReleaseDataStructures827E3150/31C0 invoke the true-return fold
    // for each structure. These empty/true bodies are attested native code.
    void InputBuffer::Construct() {}
    bool InputBuffer::Prepare() { return true; }
    bool InputBuffer::Release() { return true; }
    void InputBuffer::Destruct() {}

    // OutputBuffer's constructor is implicit (DWARF BrnGameModuleIO.h:82 lists none): ARTIST 827E5F64 stores the
    // queue's leading constructed flag (GameModule+22C) inline from BaseVariableEventQueue's own constructor.
    void OutputBuffer::Construct() {}
    bool OutputBuffer::Prepare() { return true; }
    bool OutputBuffer::Release() { return true; }
    void OutputBuffer::Destruct() {}
}
}
