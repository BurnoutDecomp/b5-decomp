#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <new>
#include <cstring>                                   // memset (BRN_IOBUF_ZERO diagnostic only)

// The path ARTIST's asserts of this header load. A macro: a named pointer would add a word to every unit's constants
// that ARTIST's units do not hold (the same case as CgsVariableEventQueue.h).
#define CGS_ARTIST_CGSIOBUFFERSTACK_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsIOBufferStack.h"

// CgsModule::IOBufferStack - a linear stack allocator that hands out typed IO buffers (the
// per-frame input/output payloads modules exchange). CreateIOBuffer<T> pushes a T and
// DestroyIOBuffer<T> pops it; both are member templates instantiated per buffer type at the
// call sites (e.g. BrnGameModule tears its GUI/director buffers down at end of frame).
// Layout + API recovered from the DecFIGS DWARF (Module/CgsIOBufferStack.h); the allocator
// bodies + per-type template instantiations are their own TU.
namespace CgsModule
{
    struct IOBufferStack
    {
        void Construct(const char* lpcDebugName);
        bool Prepare(void* lpMemory, u32 luSize, u32 luAlignment);
        bool Release();
        void Destruct();
        void Clear();

        // Push a T onto the stack (LIFO); DestroyIOBuffer pops it. Defined inline so each
        // buffer type instantiates at the call site (the per-type bodies are these templates).
        //
        // CgsIOBufferStack.h:139-160. Shape taken from the 134 X360 instantiations, every one of
        // which is: assert(lpOutBuffer) -> Alloc(sizeof(T), name) -> if the alloc succeeded, run
        // the buffer's OWN Construct, statically bound to T (e.g.
        // BrnResource::GameDataIO::InputBuffer::Construct @0x823AC540 for the 65,576-byte GameData
        // input buffer; BrnWorld::RaceCarEntityModuleIO::InputBuffer_PrePhysics::Construct
        // @0x827B65B8). Where T::Construct is small the X360 compiler inlined it and the first
        // thing it does is the base IOBuffer status store -- e.g. @0x8228E4F0
        // (ParticleIO::PrepareOutputBuffer) is `*p = 1; VariableEventQueue<4096,16>::Construct(p+4);
        // Clear(p+4)`, where `*p = 1` IS IOBuffer::Construct (Clear + SetBit(eStatusConstructed)).
        // Two types (CgsPhysics::IslandGenerator @0x8289E0D0,
        // CgsSound::Playback::Module::Io::InputBuffer @0x826C5B68) have NO call at all in their
        // instantiation -- the instantiation is a bare Alloc. The binary cannot distinguish an
        // EMPTY Construct from NO Construct call, so "empty Construct folded away" is an
        // inference, not an observation. What IS observable: for these two the console writes
        // NOTHING into the buffer, whereas the PC (which reaches CgsModule::IOBuffer::Construct
        // through inheritance) emits IOBuffer::Construct's status byte -- one store the console
        // never makes. Documented on the types themselves:
        //   CgsPhysics::IslandGenerator                       -- CgsIslandGenerator.h (base-only,
        //                                                        no own Construct; PC-only status store)
        //   CgsSound::Playback::Module::Io::InputBuffer       -- NOT reconstructed in this tree
        //                                                        yet, so there is no PC Construct
        //                                                        to annotate; the note lives here.
        // CgsSceneManager::ContactGenerator::QueryAccumulator @0x828AE7F0 is a bare Alloc too, but
        // DWARF settles it (CgsContactGenerator.h:165 / :169): the type declares its own empty
        // Construct and Destruct (CgsContactGenerationIO.h), so it is not a base-only type here.
        //
        // ---- POLICY: a T whose Construct is the inherited base-only one -------------------
        // Such a T is FAITHFUL AS-IS when its payload has no PC readers -- the extra status
        // store is the only divergence and nothing reads the payload. A T whose modelled members
        // the console Construct would clear MUST clear them itself; where its console Construct
        // body has not been recovered, a memset stands in and is marked with a FLAG until it is.
        // Do NOT blanket-memset base-only types: with the zero-fill removed (2026-08-15) a
        // gratuitous memset is exactly the ~18-20 MB/frame the removal was for.
        //
        // NO constructor runs: the buffer is the raw allocation, brought up by T::Construct alone.
        // PS3 DecFIGS 0x346B78 (CreateIOBuffer<GameStateModuleIO::OutputBuffer>) is Alloc ->
        // store -> Construct, and ARTIST 0x823AC898 (CreateIOBuffer<CgsGuiModuleIO::InputBuffer>)
        // has no store between Alloc and Construct although the buffer embeds a queue whose
        // BaseVariableEventQueue() constructor (DecFIGS CgsVariableEventQueue.h:51) clears its
        // flag: the original does not placement-new T.
        template <typename T>
        bool CreateIOBuffer(T** lpOutBuffer, const char* lpcDebugName)
        {
            CGS_ASSERT_STREAM_AT(lpOutBuffer,
                "Must pass in pointer to pointer to buffer\n", CGS_ARTIST_CGSIOBUFFERSTACK_H_FILE, 139);

            // ARTIST 0x8285A27C stores the allocation before calling Construct.
            T* lpBuffer = static_cast<T*>(Alloc(sizeof(T), lpcDebugName));
            *lpOutBuffer = lpBuffer;
            if (lpBuffer != 0)
            {
                lpBuffer->Construct();
                return true;
            }
            return false;
        }

        // Pop the T this stack handed out. CgsIOBufferStack.h:176-186, verified verbatim on
        // three X360 instantiations that agree instruction-for-instruction:
        //   0x8228E5D8 DestroyIOBuffer<BrnParticle::ParticleIO::PrepareOutputBuffer> (Free 0x1014)
        //   0x823AEB98 DestroyIOBuffer<BrnWorldIO::DispatchOutputBuffer>             (Free 0xF0)
        //   0x823AD1D8 DestroyIOBuffer<BrnWorldIO::UpdateOutputBuffer>               (Free 0x35250)
        // Every one is: assert(lpInOutBuffer && *lpInOutBuffer) with the SAME message the create
        // side uses but the :180 line -> T::Destruct(*lpInOutBuffer) statically bound to T (the
        // ICF representative is whichever body it folds with -- e.g. the DispatchOutputBuffer
        // instantiation calls PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0, which is
        // a bare `b CgsModule::IOBuffer::Destruct`) -> Free(*lpInOutBuffer, sizeof(T)) -> null the
        // caller's pointer -> return the Free result. Note the console does NOT null-guard around
        // the work: it asserts and then dereferences anyway, and it returns Free's result (not an
        // unconditional true), which is what CgsModuleIOHelper.h:57 asserts on.
        template <typename T>
        bool DestroyIOBuffer(T** lpInOutBuffer)
        {
            CGS_ASSERT_STREAM_AT(lpInOutBuffer && *lpInOutBuffer,
                "Must pass in pointer to pointer to buffer\n", CGS_ARTIST_CGSIOBUFFERSTACK_H_FILE, 180);

            (*lpInOutBuffer)->Destruct();
            // ARTIST 0x8285A3B8 normalizes the low byte of the Free result.
            const u8 luFreed = Free(*lpInOutBuffer, sizeof(T));
            *lpInOutBuffer = 0;
            return luFreed != 0;
        }

    private:
        u8* mpData;
        u32 muSize;
        u32 muAlignment;
        u32 muAllocated;
        u32 muMaxAllocated;
        u32 muNumAllocated;

        void* Alloc(u32 luSize, const char* lpcDebugName);
        bool  Free(void* lpMemory, u32 luSize);

        // Log the stack's usage counters (current / high-water / allocation count) between two
        // rules, each line gated on message filter bit 0 (an allocation debug aid).
        void DebugPrintStack();
    };
}

#undef CGS_ARTIST_CGSIOBUFFERSTACK_H_FILE
