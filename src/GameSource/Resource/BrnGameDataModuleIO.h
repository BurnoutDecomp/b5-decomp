#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceModuleIO.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                 // CgsModule::IOBuffer base + IsBufferLockedFor{Reading,Writing}()
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"      // BrnResource::GameDataIO::RequestInterface<N>
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"     // BrnResource::GameDataIO::AllocatorList (OutputBuffer member)
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h" // CgsAttribSys::AttribSysIO::AttribSysRequestInterface<N> (mAttribSysRequestInterface)
// CgsGraphics::Im2dRenderBuffer is a typedef (== CgsGraphics::Im2d), not a struct, so its canonical
// home header is included rather than forward-declared (a `struct Im2dRenderBuffer;` fwd-decl would
// clash with the typedef). InputBuffer::mpDebug2dRenderBuffer is pointer-only.
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h"  // CgsGraphics::Im2dRenderBuffer


// BrnResource::GameDataIO::InputBuffer / OutputBuffer -- the per-frame IO payload buffers the
// game-data streaming module (BrnResource::GameDataModule) exchanges with the rest of the game.
// Both derive the committed CgsModule::IOBuffer (a status-flag-guarded read/write lock base: a
// 1-byte FlagSet8 padded to 4 bytes).
//
// DWARF home: GameSource/Resource/BrnGameDataModuleIO.h
// (references/DecFIGS/dwarfdump/GameSource/Resource/BrnGameDataModuleIO.h). The DWARF declares:
//   struct InputBuffer : public IOBuffer {
//     RequestInterface<32768>                                     mRequestInterface;          // h:123
//     CgsAttribSys::AttribSysIO::AttribSysRequestInterface<32768> mAttribSysRequestInterface; // h:127
//     CgsGraphics::Im2dRenderBuffer*                              mpDebug2dRenderBuffer;      // h:130
//     ... Construct/Prepare/Release/Destruct/Clear,
//         GetRequestInterface() const (h:99) / GetRequestInterface() (h:103),
//         GetAttribSysRequestInterface() (h:108) / GetAttribSysRequestInterface() const (h:112),
//         SetIm2dDebugRenderBuffer() (h:116) / GetIm2dDebugRenderBuffer() (h:119) ...
//   };
//   struct OutputBuffer : public IOBuffer {
//     const AllocatorList*  mpAllocatorList;     // h:184  (POINTER, verified against the X360 asm)
//     bool                    mbLiveUpdateStatus;  // h:189 storage  (X360 = 1 status byte)
//     ... Construct/Prepare/Release/Destruct/Clear, GetAllocatorList() const (h:167) /
//         SetAllocatorList() (h:171), GetLiveUpdateStatus() / SetLiveUpdateStatus() ...
//   };
//
// SOURCES (X360 ARTIST) bodied in BrnGameDataModuleIO.cpp:
//   InputBuffer::GetRequestInterface() const           @ 0x82663F90  (read,  h:211)  -> this+4
//   InputBuffer::GetRequestInterface()                 @ 0x823B1788  (write, h:218)  -> this+4
//   InputBuffer::GetAttribSysRequestInterface()        @ 0x823B1830  (write, h:226)  -> this+32788
//   InputBuffer::GetAttribSysRequestInterface() const  @ 0x82664038  (read,  h:233)  -> this+32788
//   OutputBuffer::GetAllocatorList() const             @ 0x823B18D8  (read,  h:167)  -> *(this+4)
//   OutputBuffer::SetAllocatorList()                   @ 0x826640E0  (write, h:171)  ->  this+4
//   OutputBuffer::GetLiveUpdateStatus()                @ 0x823B1638  (read)          -> &(this+8)
//   OutputBuffer::SetLiveUpdateStatus()                @ 0x82663E30  (write)         ->  this+8
// The +32788 (0x8014) == base(1, padded to 4) + sizeof(RequestInterface<32768>) (32784 = 32768 payload +
// 16-byte VEQ header), so mAttribSysRequestInterface lands at this+4+32784 = this+32788, matching both
// AttribSys accessors' `return a1 + 32788`.
//
// AttribSysRequestInterface<32768> is CgsAttribSys::AttribSysIO's templated request interface. The DWARF
// .cpp (BrnGameDataModuleIO.cpp:53/55) confirms its Construct/Clear delegate to
// CgsModule::VariableEventQueue<32768,16>::Construct/Clear -- i.e. it embeds one VariableEventQueue<32768,16>
// (== 32768 payload + 16-byte VEQ header == 32784 bytes). The templated
// CgsAttribSys::AttribSysIO::AttribSysRequestInterface<N> is NOW committed (CgsAttribSysModuleIO.h), so
// the former opaque byte-storage placeholder has been swapped for the REAL member and the accessor return
// types tightened (the earlier FLAG resolved). GameDataModule::Update appends this interface into the
// AttribSys module input each frame (AttribSysIO::InputBuffer::AppendRequestInterface<32768>
// @ 0x82671948), and LoadWorldModule bulk-appends the world output's <2048> attrib queue into it.
//
// OUTPUTBUFFER LAYOUT FIX (verified this batch): the +4 member is a POINTER, not an embedded list.
// GetAllocatorList() const @ 0x823B18D8 emits `lwz r3,4(r28)` (LOAD a pointer VALUE); SetAllocatorList
// @ 0x826640E0 emits `stw r27,4(r28)` (STORE a pointer). An embedded member would compile to
// `addi r3,r28,4` (compute an address). So mpAllocatorList is `const AllocatorList*` @+4, matching the
// DecFIGS DWARF (h:184). The +8 slot is the native live-update status byte. ARTIST also carries the separate
// FileSystemStatusInterface at +9 (Get at823B16E0, Set at82663EE0).
//
// FLAG (MINIMAL SLICE / additive header): lifecycle methods (Construct/Prepare/Release/Destruct/Clear) and
// the Im2d setter-getters beyond what the reconstructed accessors need are DEFERRED. Semantic parity (real
// DWARF names/types/order for the declared members), NOT a byte-exact object on the 64-bit host. GROW
// additively; do NOT fork.
namespace BrnResource
{
namespace GameDataIO
{
    // DWARF h:59 -- struct BrnResource::GameDataIO::InputBuffer : public IOBuffer (IOBuffer here is
    // CgsModule::IOBuffer, the committed shared base).
    struct InputBuffer : public CgsModule::IOBuffer
    {
        // DWARF h:63/h:69 -- the request-interface queue sizes (both 32768 entries). Declared as the
        // committed in-class constants the template instantiation uses.
        void Construct(); // ARTIST8266AE68, original queue initialization

        // DWARF BrnGameDataModuleIO.h, called by GameDataModule::Update (PS3 BrnGameDataModule.cpp:1779); ARTIST expands it at
        // 0x8267498C..0x826749AC.
        void Clear()
        {
            mRequestInterface.mRequestQueue.Clear();
            mAttribSysRequestInterface.mRequestQueue.Clear();
            mpDebug2dRenderBuffer = 0;
        }

        static const s32 knRequestInterfaceQueueSize         = 32768;   // DWARF h:63
        static const s32 kiAttribSysRequestInterfaceQueueSize = 32768;  // DWARF h:69

        // Byte size of AttribSysRequestInterface<32768> == VariableEventQueue<32768,16>: payload +
        // 16-byte VEQ header (DWARF .cpp:53/55). Opaque placeholder size (see header note).
        static const s32 kiAttribSysRequestInterfaceStorageBytes = kiAttribSysRequestInterfaceQueueSize + 16;

        // GetRequestInterface() const @ 0x82663F90 / fires assert at DWARF h:211 -- assert the buffer
        // is read-locked, then hand back the embedded request interface (read side). Returns this+4
        // (= &mRequestInterface).
        const RequestInterface<knRequestInterfaceQueueSize>* GetRequestInterface() const;   // DWARF h:99

        // GetRequestInterface() @ 0x823B1788 / fires assert at DWARF h:218 -- assert the buffer is
        // write-locked (the writer builds requests into the interface), then hand back the embedded
        // request interface (write side). Returns this+4 (= &mRequestInterface).
        RequestInterface<knRequestInterfaceQueueSize>* GetRequestInterface();               // DWARF h:103

        // GetAttribSysRequestInterface() @ 0x823B1830 (fires at DWARF h:226) -- WRITE-lock; returns
        // this+32788 (= &mAttribSysRequestInterface). DWARF h:108 (real DWARF return type now that
        // the templated AttribSys interface is committed).
        CgsAttribSys::AttribSysIO::AttribSysRequestInterface<kiAttribSysRequestInterfaceQueueSize>*
            GetAttribSysRequestInterface();                                                  // DWARF h:108

        // GetAttribSysRequestInterface() const @ 0x82664038 (fires at DWARF h:233) -- READ-lock; returns
        // this+32788 (= &mAttribSysRequestInterface). DWARF h:112.
        const CgsAttribSys::AttribSysIO::AttribSysRequestInterface<kiAttribSysRequestInterfaceQueueSize>*
            GetAttribSysRequestInterface() const;                                            // DWARF h:112

        // AppendRequestInterface<N> -- bulk-append a source RequestInterface<N>'s packed request
        // bytes into the embedded mRequestInterface's VariableEventQueue<32768,16>. X360-attested
        // as a member template on the SOURCE interface capacity N (BrnGameModule::DoUpdate /
        // BridgeGuiToResource / LoadingScriptedState::LoadNetworkModule). Each instance:
        //   AppendRequestInterface<256>  @ 0x823EDED8   AppendRequestInterface<512>  @ 0x823CEAC0
        //   AppendRequestInterface<1024> @ 0x823EE038   AppendRequestInterface<3072> @ 0x823EDF88
        //   AppendRequestInterface<4096> @ 0x823C76B8
        // ARTIST's decorated entry points and DecFIGS declare the source as a
        // pointer and the operation as void. The queue is the interface's first member.
        template <s32 N>
        void AppendRequestInterface(const RequestInterface<N>* lpSourceInterface);

        // Inlined in ARTIST DoDispatch 823DC6B4: the destination input is
        // already write-locked while the renderer's debug buffer is published.
        void SetIm2dDebugRenderBuffer(CgsGraphics::Im2dRenderBuffer* lpBuffer)
        { mpDebug2dRenderBuffer = lpBuffer; }
        CgsGraphics::Im2dRenderBuffer* GetIm2dDebugRenderBuffer() const
        { return mpDebug2dRenderBuffer; }

    private:
        // DWARF h:123 -- lands at this+4 (after the 1-byte IOBuffer base padded to 4-byte queue
        // alignment) -- matching the asm's `return a1 + 4` in both GetRequestInterface overloads.
        RequestInterface<knRequestInterfaceQueueSize> mRequestInterface;
        // DWARF h:127 -- lands at this+32788 (= 4 + sizeof(mRequestInterface)). The REAL committed
        // templated interface (one VariableEventQueue<32768,16> at offset 0; see header note).
        CgsAttribSys::AttribSysIO::AttribSysRequestInterface<kiAttribSysRequestInterfaceQueueSize>
            mAttribSysRequestInterface;
        // DWARF h:130 -- the optional debug Im2d render buffer (SetIm2dDebugRenderBuffer stashes it).
        // Pointer-only; forward-declared type.
        CgsGraphics::Im2dRenderBuffer* mpDebug2dRenderBuffer;
    };

    // -------- InputBuffer::AppendRequestInterface<N> (generic body; instances in the .cpp) --------
    // Assert the buffer is write-locked, then bulk-append the source interface's queue into the
    // embedded request queue. mRequestInterface.mRequestQueue is the destination
    // VariableEventQueue<32768,16>; lpSourceInterface->mRequestQueue is the source
    // VariableEventQueue<N,16> (Append<SRCBUF,SRCALIGN> deduces SRCBUF=N, SRCALIGN=16).
    template <s32 N>
    void InputBuffer::AppendRequestInterface(const RequestInterface<N>* lpSourceInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n", "..\\..\\..\\GameSource\\Resource/BrnGameDataModuleIO.h", 204);
        mRequestInterface.mRequestQueue.Append(lpSourceInterface->mRequestQueue);
    }

    // BrnResource::GameDataIO::OutputBuffer : public IOBuffer -- the GameData module's per-frame output
    // payload. DWARF home BrnGameDataModuleIO.h:142. It carries a POINTER to the AllocatorList (the
    // bank->allocator registry that GameDataModule::CreateAllocators populates) plus a 1-byte live-update
    // status. The loading-screen module loads read the module's RW general allocator through
    // OutputBuffer::GetAllocatorList (e.g. LoadSoundModule @0x823E75A8: passes GetAllocatorList() to
    // RootSoundModule::Prepare). Faithful X360 layout (LAYOUT FIX, see header note):
    //   IOBuffer base         (this+0, 4-byte FlagSet8 status)
    //   const AllocatorList*  mpAllocatorList     (this+4, DWARF h:184 -- POINTER, not embedded)
    //   u8                    mbLiveUpdateStatus  (this+8, DWARF h:189 storage; X360 = 1 status byte)
    struct OutputBuffer : public CgsModule::IOBuffer
    {
        // DWARF h:147 -- clears the pointer/status members (the old embedded-list Construct was the
        // superseded structural approximation).
        void Construct(); // ARTIST82666908: base, filesystem +9, allocator pointer +4

        // DecFIGS h:163. ARTIST 82674818..82674828 inlines this during Update.
        void Clear()
        {
            mFileSystemStatusInterface.Construct();
            mpAllocatorList = 0;
        }

        // @ 0x823B18D8 -- read-locked accessor. DWARF h:167. Returns *(this+4) (asm `lwz r3,4(r28)`).
        const AllocatorList* GetAllocatorList() const;

        // @ 0x826640E0 -- write-locked mutator. DWARF h:171. Stores the pointer at this+4
        // (asm `stw r27,4(r28)`).
        void SetAllocatorList(const AllocatorList* lpAllocatorList);

        // @ 0x823B1638 -- read-locked accessor; returns the address of the 1-byte live-update status
        // (asm `addi r3,r28,8`; IDA return type unsigned __int8*). X360 symbol GetLive[UpdateStatus];
        // PS3 DWARF drift = GetFileSystemStatusInterface (h:178).
        bool* GetLiveUpdateStatus();
        const bool* GetLiveUpdateStatus() const;

        // @ 0x82663E30 -- write-locked mutator; copies one status byte in
        // (asm `lbz r11,0(r27); stb r11,8(r28)`). X360 symbol SetLiveUpdateStatus; PS3 DWARF drift =
        // SetFileSystemStatusInterface (h:179).
        void SetLiveUpdateStatus(const bool* lpStatus);
        const CgsResource::ResourceIO::FileSystemStatusInterface* GetFileSystemStatusInterface() const;
        void SetFileSystemStatusInterface(const CgsResource::ResourceIO::FileSystemStatusInterface* lpStatus);

    private:
        const AllocatorList* mpAllocatorList;    // DWARF h:184 -- this+4 (POINTER, not embedded)
        bool                   mbLiveUpdateStatus; // DWARF h:189 storage -- this+8 (X360: 1 status byte)
        CgsResource::ResourceIO::FileSystemStatusInterface mFileSystemStatusInterface; // ARTIST +9

        static void AssertNativeLayout()
        {
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mpAllocatorList) == 4), "ARTIST allocator pointer +4");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mbLiveUpdateStatus) == 8), "ARTIST live status +8");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mFileSystemStatusInterface) == 9), "ARTIST filesystem +9");
            CGS_STATIC_ASSERT((sizeof(OutputBuffer) == 12), "ARTIST output allocation is12bytes");
        }
    };
}
}

#ifndef CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE
#define CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE "..\\..\\..\\GameSource\\Resource/BrnGameDataModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif
#ifndef CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2
#define CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2 "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\resource\\BrnGameDataModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnResource { namespace GameDataIO {
    // ARTIST823B16E0 /82663EE0: read/write lock gates, one status byte at +9.
    inline const CgsResource::ResourceIO::FileSystemStatusInterface* OutputBuffer::GetFileSystemStatusInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE, 178);
        return &mFileSystemStatusInterface;
    }

    inline void OutputBuffer::SetFileSystemStatusInterface(const CgsResource::ResourceIO::FileSystemStatusInterface* lpStatus)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2, 179);
        mFileSystemStatusInterface = *lpStatus;
    }

    // @ 0x82663F90 -- read-locked accessor (asserts at DWARF h:211).
    inline const RequestInterface<InputBuffer::knRequestInterfaceQueueSize>* InputBuffer::GetRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2, 211);
        return &mRequestInterface;
    }

    // @ 0x823B1788 -- write-locked accessor (asserts at DWARF h:218).
    inline RequestInterface<InputBuffer::knRequestInterfaceQueueSize>* InputBuffer::GetRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE, 218);
        return &mRequestInterface;
    }

    // @ 0x823B1830 -- write-locked AttribSys accessor (fires assert at DWARF h:226). Returns this+32788
    // (= &mAttribSysRequestInterface -- the real committed templated interface).
    inline CgsAttribSys::AttribSysIO::AttribSysRequestInterface<InputBuffer::kiAttribSysRequestInterfaceQueueSize>*
    InputBuffer::GetAttribSysRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE, 226);
        return &mAttribSysRequestInterface;
    }

    // @ 0x82664038 -- read-locked AttribSys accessor (fires assert at DWARF h:233). Returns this+32788
    // (= &mAttribSysRequestInterface, right after the 4-byte IOBuffer base + RequestInterface<32768>
    // (32784 bytes)).
    inline const CgsAttribSys::AttribSysIO::AttribSysRequestInterface<InputBuffer::kiAttribSysRequestInterfaceQueueSize>*
    InputBuffer::GetAttribSysRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2, 233);
        return &mAttribSysRequestInterface;
    }

    // @ 0x823B18D8 -- read-locked accessor. Tests IOBuffer status bit 4 (read-lock); on failure fires
    // the assert. Returns mpAllocatorList (this+4; asm `lwz r3,4(r28)` loads the POINTER value stored
    // there, right after the 4-byte CgsModule::IOBuffer status base).
    inline const AllocatorList* OutputBuffer::GetAllocatorList() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE, 258);
        return mpAllocatorList;
    }

    // @ 0x826640E0 -- write-locked mutator. Tests IOBuffer status bit 3 (write-lock); on failure fires
    // the assert. Stores the list pointer into mpAllocatorList (this+4; asm `stw r27,4(r28)`).
    inline void OutputBuffer::SetAllocatorList(const AllocatorList* lpAllocatorList)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2, 265);
        mpAllocatorList = lpAllocatorList;
    }

    // @ 0x82663E30 -- write-locked mutator. Tests IOBuffer status bit 3 (write-lock); on failure fires
    // the assert. Copies a single status byte from *lpStatus into mbLiveUpdateStatus (this+8; asm
    // `lbz r11,0(r27); stb r11,8(r28)`). X360 symbol SetLiveUpdateStatus.
    inline void OutputBuffer::SetLiveUpdateStatus(const bool* lpStatus)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMEDATAMODULEIO_H_FILE2, 175);
        mbLiveUpdateStatus = *lpStatus;
    }
}}
