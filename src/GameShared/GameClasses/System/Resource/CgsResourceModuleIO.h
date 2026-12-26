#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                       // CgsModule::IOBuffer base (+ protected IsBufferLockedForReading)
#include "GameShared/GameClasses/System/Resource/CgsResourceRequestQueue.h"  // CgsResource::ResourceIO::ResourceRequestQueue<N>

// CgsResource::ResourceIO -- the per-frame resource-IO payload buffers exchanged between the
// game-data module and the resource module. Layout + members recovered from the DecFIGS DWARF
// (CgsResourceModuleIO.h):
//   FileSystemStatusInterface  -- 1-byte disk-error status block.
//   InputBuffer  : CgsModule::IOBuffer  -- carries the ResourceRequestQueue<16384> the game
//                                          module fills and the resource module reads.
//   OutputBuffer : CgsModule::IOBuffer  -- carries the FileSystemStatusInterface the resource
//                                          module writes back.
// Both buffers gate their const getters on the IOBuffer read lock (asserts at
// CgsResourceModuleIO.h:80 / :110 in the X360 build).
namespace CgsResource
{
    namespace ResourceIO
    {
        // CgsResourceModuleIO.h:46 -- 1-byte disk-error status block.
        struct FileSystemStatusInterface
        {
            void Construct();
            bool GetDiskErrorOccured() const { return mbDiskErrorOccured; }
            void SetDiskErrorOccured(bool lbDiskErrorOccured) { mbDiskErrorOccured = lbDiskErrorOccured; }

        private:
            bool mbDiskErrorOccured;   // CgsResourceModuleIO.h:56  [+0]
        };

        // CgsResourceModuleIO.h:68 -- input payload buffer (game module -> resource module).
        struct InputBuffer : public CgsModule::IOBuffer
        {
            void Construct();
            void Destruct();

            const ResourceRequestQueue<16384>* GetResourceQueue() const;   // CgsResourceModuleIO.h:80 (THIS TU)
            ResourceRequestQueue<16384>*       GetResourceQueue();          // CgsResourceModuleIO.h:81 (deferred)
            void AppendResourceQueue(const ResourceRequestQueue<16384>* lpResourceQueue);  // :82 / ARTIST8266BFD8

        private:
            // CgsResourceModuleIO.h:86. Lands at +4: after the 1-byte IOBuffer base the
            // 4-aligned queue starts at offset 4 (3 bytes of base padding).
            ResourceRequestQueue<16384> mResourceQueue;
        };

        // CgsResourceModuleIO.h:98 -- output payload buffer (resource module -> game module).
        struct OutputBuffer : public CgsModule::IOBuffer
        {
            void Construct();
            void Destruct();

            const FileSystemStatusInterface* GetFileSystemStatusInterface() const;  // CgsResourceModuleIO.h:110 (THIS TU)
            FileSystemStatusInterface*       GetFileSystemStatusInterface();         // CgsResourceModuleIO.h:111 (deferred)

        private:
            // CgsResourceModuleIO.h:115. Lands at +1: directly after the 1-byte IOBuffer base.
            FileSystemStatusInterface mFileSystemStatusInterface;
        };
    }
}

#ifndef CGS_ARTIST_CGSRESOURCEMODULEIO_H_FILE
#define CGS_ARTIST_CGSRESOURCEMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsResource { namespace ResourceIO {
        // Read-lock gate, then return the embedded request queue (X360 this+4).
        inline const ResourceRequestQueue<16384>* InputBuffer::GetResourceQueue() const
        {
            CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n",
                                 "..\\..\\..\\GameShared\\GameClasses\\System/Resource/CgsResourceModuleIO.h", 80);
            return &mResourceQueue;
        }

        // ARTIST8266BFD8. DecFIGS h82 declares void; the Append return in r3
        // is residue, not an additional success contract. Assert, then continue.
        inline void InputBuffer::AppendResourceQueue(const ResourceRequestQueue<16384>* lpResourceQueue)
        {
            if (!IsBufferLockedForWriting())
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
                lStream << "Not locked for writing\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION(CGS_ARTIST_CGSRESOURCEMODULEIO_H_FILE, 82));
                CgsDev::Assert::EndAssert();
            }
            mResourceQueue.Append<16384, 16>(*lpResourceQueue);
        }

        // Read-lock gate, then return the embedded status interface (X360 this+1).
        inline const FileSystemStatusInterface* OutputBuffer::GetFileSystemStatusInterface() const
        {
            CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
                "Not locked for reading\n",
                CGS_ARTIST_CGSRESOURCEMODULEIO_H_FILE, 110);
            return &mFileSystemStatusInterface;
        }

        // Non-const, WRITE-lock gate (X360 tests status bit 3), then return the embedded status
        // interface (X360 this+1) so the producing module can fill it. Asserts "Not locked for
        // writing\n" at CgsResourceModuleIO.h:111 when the buffer is not write-locked.
        inline FileSystemStatusInterface* OutputBuffer::GetFileSystemStatusInterface()
        {
            CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
                "Not locked for writing\n",
                "..\\..\\..\\GameShared\\GameClasses\\System/Resource/CgsResourceModuleIO.h", 111);
            return &mFileSystemStatusInterface;
        }
}}


namespace CgsResource { namespace ResourceIO {
        // Write-lock gate ((mxStatusFlags >> 3) & 1), then return the embedded request queue.
        inline ResourceRequestQueue<16384>* InputBuffer::GetResourceQueue()
        {
            CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
                "Not locked for writing\n",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceModuleIO.h", 81);   // CgsResourceModuleIO.h:81
            return &mResourceQueue;
        }
}}
