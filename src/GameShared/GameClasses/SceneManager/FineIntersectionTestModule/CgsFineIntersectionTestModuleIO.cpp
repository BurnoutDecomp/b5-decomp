#include "GameShared/GameClasses/SceneManager/FineIntersectionTestModule/CgsFineIntersectionTestModuleIO.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST 0x828B09E0 and 0x828B0A88 stream the write-lock diagnostic
// before returning the corresponding typed buffer.

namespace CgsSceneManager
{
namespace FineIntersectionTestIO
{
    namespace
    {
        const char KAC_FINE_IO_ARTIST_FILE[] =
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\fineintersectiontestmodule\\CgsFineIntersectionTestModuleIO.h";
    }

    const OutputBuffer::LineTestIntersectionArray* OutputBuffer::GetLineTestIntersectionArray() const   // :188
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading");
        return &mLineTestIntersectionArray;
    }

    const OutputBuffer::EntityBuffer* OutputBuffer::GetEntityBuffer() const   // :189
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading");
        return &mEntityBuffer;
    }

    OutputBuffer::LineTestIntersectionArray* OutputBuffer::GetLineTestIntersectionArray()   // :191
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", KAC_FINE_IO_ARTIST_FILE, 191);
        return &mLineTestIntersectionArray;
    }

    // GetEntityBuffer() @ 0x828B0A88
    OutputBuffer::EntityBuffer* OutputBuffer::GetEntityBuffer()   // :192
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", KAC_FINE_IO_ARTIST_FILE, 192);
        return &mEntityBuffer;
    }
}
}
