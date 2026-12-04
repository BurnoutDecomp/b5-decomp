#include "GameShared/GameClasses/Graphics/Dispatch/materialcrc32.h"

// ARTIST 0x827F7878
rw::ResourceDescriptor MaterialCRC32::GetResourceDescriptor()
{
    CGS_STATIC_ASSERT((sizeof(MaterialCRC32) == 12), "ARTIST material size");
    CGS_STATIC_ASSERT((__alignof(MaterialCRC32) == 4), "ARTIST material alignment");

    // ARTIST 0x827F7878 builds {0xC, 4} in a stack temporary and copies it with one ld / std: the
    // (size, alignment) constructor, DWARF resourcetarget.h:105.
    return rw::ResourceDescriptor(sizeof(MaterialCRC32), __alignof(MaterialCRC32));
}
