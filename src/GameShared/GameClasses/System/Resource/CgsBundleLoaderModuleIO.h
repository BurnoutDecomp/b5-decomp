#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"
#include "GameShared/GameClasses/Module/CgsEventQueue.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceRequestQueue.h"   // ResourceIO::ResourceRequestQueue
#include "GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h"   // PoolIO::PoolQueueTemplate

// ARTIST getters 828E1D48..828E2528 and DecFIGS CgsBundleLoaderModuleIO.h.
// Native event records and their queue storage use sizeof(T), not the 32-bit
// console's byte offsets or opaque placeholder spans.
namespace CgsResource { namespace BundleLoaderIO {

struct InputBuffer_Update : public CgsModule::IOBuffer
{
    typedef CgsModule::EventQueue<Events::LoadBundleRequest, 256> LoadBundleRequestQueue;
    typedef CgsModule::EventQueue<Events::UnloadBundleRequest, 256> UnloadBundleRequestQueue;
    typedef LoadBundleRequestQueue EventQueueStorage;

    void Construct();
    void Destruct();
    const LoadBundleRequestQueue* GetLoadBundleRequestQueue() const;
    LoadBundleRequestQueue* GetLoadBundleRequestQueue();
    const UnloadBundleRequestQueue* GetUnloadBundleRequestQueue() const;
    UnloadBundleRequestQueue* GetUnloadBundleRequestQueue();
    const EventQueueStorage* GetEventQueue() const; // historical accessor alias

private:
    LoadBundleRequestQueue mLoadBundleRequestQueue;
    UnloadBundleRequestQueue mUnloadBundleRequestQueue;
};
typedef InputBuffer_Update InputBuffer;

struct InputBuffer_Record : public CgsModule::IOBuffer
{
    typedef CgsModule::VariableEventQueue<4096, 16> PoolReceiveQueue;
    typedef PoolReceiveQueue RecordStorage;

    void Construct();
    void Destruct();
    const PoolReceiveQueue* GetPoolReceiveQueue() const;
    PoolReceiveQueue* GetPoolReceiveQueue();
    const RecordStorage* GetRecord() const; // historical accessor aliases
    RecordStorage* GetRecord();

private:
    PoolReceiveQueue mPoolReceiveQueue;
};

struct OutputBuffer : public CgsModule::IOBuffer
{
    typedef PoolIO::PoolQueueTemplate<4096> PoolSendQueue;   // DWARF CgsBundleLoaderModuleIO.h:55
    typedef CgsModule::EventQueue<Events::LoadBundleResponse, 256> LoadBundleResponseQueue;
    typedef CgsModule::EventQueue<Events::UnloadBundleResponse, 256> UnloadBundleResponseQueue;
    typedef ResourceIO::ResourceRequestQueue<256> StreamRequestQueue;   // DWARF CgsBundleLoaderModuleIO.h:133
    typedef PoolSendQueue PoolStorage;
    typedef StreamRequestQueue StreamStorage;

    void Construct();
    void Destruct();
    const PoolSendQueue* GetPoolSendQueue() const;
    PoolSendQueue* GetPoolSendQueue();
    const LoadBundleResponseQueue* GetLoadBundleResponseQueue() const;
    LoadBundleResponseQueue* GetLoadBundleResponseQueue();
    const UnloadBundleResponseQueue* GetUnloadBundleResponseQueue() const;
    UnloadBundleResponseQueue* GetUnloadBundleResponseQueue();
    const StreamRequestQueue* GetStreamRequestQueue() const;
    StreamRequestQueue* GetStreamRequestQueue();
    PoolStorage* GetPool(); // historical accessor aliases
    const StreamStorage* GetStream() const;

private:
    PoolSendQueue mPoolSendQueue;
    LoadBundleResponseQueue mLoadBundleResponseQueue;
    UnloadBundleResponseQueue mUnloadBundleResponseQueue;
    StreamRequestQueue mStreamRequestQueue;
};

} }

#ifndef CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE
#define CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsBundleLoaderModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsResource { namespace BundleLoaderIO {
    inline const InputBuffer_Update::LoadBundleRequestQueue* InputBuffer_Update::GetLoadBundleRequestQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 78);
        return &mLoadBundleRequestQueue;
    }

    // X360 0x828E1E98: read-lock; return &mUnloadBundleRequestQueue (this + 0x9410).
    // (DWARF CgsBundleLoaderModuleIO.h:81, const overload.) Consumed by
    // CgsResource::BundleLoaderModule::ProcessBundleLoadRequests.
    inline const InputBuffer_Update::UnloadBundleRequestQueue* InputBuffer_Update::GetUnloadBundleRequestQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 81);
        return &mUnloadBundleRequestQueue;
    }
}}


namespace CgsResource { namespace BundleLoaderIO {
    inline const InputBuffer_Record::PoolReceiveQueue* InputBuffer_Record::GetPoolReceiveQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 112);
        return &mPoolReceiveQueue;
    }

    inline InputBuffer_Record::PoolReceiveQueue* InputBuffer_Record::GetPoolReceiveQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 113);
        return &mPoolReceiveQueue;
    }
}}


namespace CgsResource { namespace BundleLoaderIO {
    // X360 0x828E1DF0: write-lock; return &mLoadBundleRequestQueue (this + 4).
    inline InputBuffer_Update::LoadBundleRequestQueue* InputBuffer_Update::GetLoadBundleRequestQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 79);
        return &mLoadBundleRequestQueue;
    }

    // X360 0x828E1F40: write-lock; return &mUnloadBundleRequestQueue (this + 0x9410).
    inline InputBuffer_Update::UnloadBundleRequestQueue* InputBuffer_Update::GetUnloadBundleRequestQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 82);
        return &mUnloadBundleRequestQueue;
    }
}}


namespace CgsResource { namespace BundleLoaderIO {
    inline const OutputBuffer::PoolSendQueue* OutputBuffer::GetPoolSendQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 142);
        return &mPoolSendQueue;
    }

    inline OutputBuffer::StreamRequestQueue* OutputBuffer::GetStreamRequestQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 152);
        return &mStreamRequestQueue;
    }

    // X360 0x828E21E0: write-lock; return this + 4 (the pool-send queue).
    inline OutputBuffer::PoolStorage* OutputBuffer::GetPool()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 143);   // :143
        return &mPoolSendQueue;
    }

    // X360 0x828E2288: read-lock (bit 4); return &mLoadBundleResponseQueue (this + 0x1014).
    // (DWARF CgsBundleLoaderModuleIO.h:145, const overload.) Consumed by
    // CgsResource::ResourceModule::ProcessResourceResponses.
    inline const OutputBuffer::LoadBundleResponseQueue* OutputBuffer::GetLoadBundleResponseQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 145);
        return &mLoadBundleResponseQueue;
    }

    // X360 0x828E2330: write-lock (bit 3); return &mLoadBundleResponseQueue (this + 0x1014).
    inline OutputBuffer::LoadBundleResponseQueue* OutputBuffer::GetLoadBundleResponseQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 146);   // :146
        return &mLoadBundleResponseQueue;
    }

    // X360 0x828E23D8: read-lock (bit 4); return &mUnloadBundleResponseQueue (this + 0xA420).
    // (DWARF CgsBundleLoaderModuleIO.h:148, const overload.)
    inline const OutputBuffer::UnloadBundleResponseQueue* OutputBuffer::GetUnloadBundleResponseQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 148);
        return &mUnloadBundleResponseQueue;
    }

    // X360 0x828E2480: write-lock (bit 3); return &mUnloadBundleResponseQueue (this + 0xA420).
    // (DWARF CgsBundleLoaderModuleIO.h:149, non-const overload.) Consumed by
    // CgsResource::BundleLoaderModule::CheckForUnloads.
    inline OutputBuffer::UnloadBundleResponseQueue* OutputBuffer::GetUnloadBundleResponseQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 149);
        return &mUnloadBundleResponseQueue;
    }

    // X360 0x828E2528: read-lock; return this + 0x1342C (the stream-request queue).
    inline const OutputBuffer::StreamRequestQueue* OutputBuffer::GetStreamRequestQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_CGSBUNDLELOADERMODULEIO_H_FILE, 151);
        return &mStreamRequestQueue;
    }
}}
