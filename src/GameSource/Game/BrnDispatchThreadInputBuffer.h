#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"   // CgsModule::IOBuffer base + IsBufferLockedForReading()
#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT_AT (SetEnvMapFaceRender's header-inline assert)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"     // CgsModule::VariableEventQueue<N,16> (inter-thread queue Append)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h" // CgsResource::ResourceHandle (calibration texture handle, by value)
#include "GameSource/Game/BrnLoadingScreenRenderer.h"    // BrnGame::ELoadingScreenCommand (meLoadingScreenCommand)
#include "BrnCommonTypes.h"                              // Matrix44 (rw::math::vpu::Matrix44, the occlusion view-projection)
#include "GameSource/Effects/Particles/ParticleModule.h" // BrnParticle::ParticleModule::{DispatchThreadUpdateData,ParticleRenderData}
#include "GameSource/Effects/BrnCrashTriangleCache.h"  // BrnEffects::BrnCrashTriangleCache (BY VALUE, DWARF h:196 -- real type, 2026-09-02)

namespace CgsModule { struct IOBufferStack; }            // the manager Construct's stack (pointer-only here)

// BrnGame::DispatchThreadInputBuffer -- the per-frame input payload the particle/effects dispatch
// thread reads. It derives the shared CgsModule::IOBuffer (status-flag-guarded read/write locking)
// and carries the particle-update data the simulation produced, plus brightness/contrast/renderer
// flags and the render data, crash-triangle cache, inter-thread event queue, calibration/loading
// state, and the snapshot request.
//
// Layout + member order recovered from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameSource/Game/BrnDispatchThreadInputBuffer.h): struct
// BrnGame::DispatchThreadInputBuffer : public IOBuffer, with the members being (in DWARF order)
// mxRendererFlags (h:191), miBrightness (h:192), miContrast (h:193), mParticleData (h:194),
// mParticleRenderData (h:195), mBufferCrashTriangleCache (h:196), the inter-thread event queue
// (h:197), the calibration-texture handle / flags / loading command, and mSnapShotRequest.
//
// FLAG (semantic parity, NOT byte-exact full object): the render-payload member TYPES that have no
// committed home yet (DispatchThreadUpdateData, ParticleRenderData, BrnCrashTriangleCache,
// CappedInterThreadEventQueue, SnapShotRequest) are modelled here as opaque/minimal complete types
// -- their true internal size/layout is UNKNOWN. They are embedded BY VALUE so that &member yields
// the correct pointer type for the accessor return (the accessor bodies return &member / forward to
// a member method). The X360 32-bit byte offsets (this+16 mParticleData, this+0x38A0
// mParticleRenderData, this+0x3B00 mBufferCrashTriangleCache, this+0x5980 mParticleInterThreadEvent
// Queue, this+0x9994 mhCalibrationTextureHandle, this+0x999C mSnapShotRequest, ...) are documented
// for reference only; the host x64 layout differs (pointers/queues widen) so parity is BY NAMED
// MEMBER, per the x64-gate rule. When each payload's canonical home lands this file includes it and
// drops the local opaque model (do NOT fork the type).
// ⭐ THE FORKED `namespace BrnParticle { namespace ParticleModule { ... } }` THAT USED TO SIT HERE
// IS RETIRED (2026-08-15, post-fx step-6 producers wave). It defined DispatchThreadUpdateData and
// ParticleRenderData as members of a NAMESPACE called BrnParticle::ParticleModule -- while
// GameSource/Effects/Particles/ParticleModule.h models BrnParticle::ParticleModule as a STRUCT,
// which is what the DWARF says it is and what the two payloads are nested INSIDE
// (dwarfdump/GameSource/Effects/Particles/ParticleModule.h:565 and :576). Two headers declaring the
// same name as a namespace and as a struct is a hard `error C2757` in any translation unit that
// includes both; none did, which is the only reason it had never fired. Both types now live at
// their DWARF home and this header just includes it -- and ParticleRenderData is a real layout
// there now, not a 1-byte opaque, which is what makes MotionBlurState::Update callable.
//
// Nothing below changed: the member spellings
// `BrnParticle::ParticleModule::DispatchThreadUpdateData` / `...::ParticleRenderData` and every
// accessor signature are identical -- they just resolve to nested types instead of namespace
// members now.

#define CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE "..\\..\\..\\GameSource\\Game/BrnDispatchThreadInputBuffer.h"   // the header-inline accessors' assert path

namespace BrnGame
{
    // DWARF h:68 -- struct BrnGame::DispatchThreadInputBuffer : public IOBuffer (IOBuffer here is
    // CgsModule::IOBuffer, the committed shared base).
    // DecFIGS h:49; ARTIST823CBA44..68 stores all four words and flag+16.
    struct SnapShotRequest
    {
        f32 mfStartX;
        f32 mfStartY;
        f32 mfWidth;
        f32 mfHeight;
        bool mbTakeSnapShot;
    };
    CGS_STATIC_ASSERT(sizeof(SnapShotRequest) == 0x14, "ARTIST snapshot request extent");

    struct DispatchThreadInputBuffer : public CgsModule::IOBuffer
    {
        // The particle dispatch thread's inter-thread event queue (DWARF h:197). The X360
        // AppendParticleInterThreadEventQueue forwards to
        // CgsModule::VariableEventQueue<16384,16>::Append<16384,16>(source). Reused by name; the
        // template's Append<SRCBUF,SRCALIGN> deduces <16384,16> from the source type.
        typedef CgsModule::VariableEventQueue<16384, 16> CappedInterThreadEventQueue;

        typedef BrnGame::SnapShotRequest SnapShotRequest;

        // ---- particle data ---------------------------------------------------------------
        // GetParticleData @ 0x8227F4F0 / DWARF h:97 (const) -- assert read-lock, hand back the
        // embedded particle-update data; @ 0x8227F598 / DWARF h:98 (non-const) asserts write-lock.
        const BrnParticle::ParticleModule::DispatchThreadUpdateData* GetParticleData() const;   // 0x8227F4F0
        BrnParticle::ParticleModule::DispatchThreadUpdateData*       GetParticleData();          // 0x8227F598

        // GetParticleRenderData @ 0x8227F6E8 / DWARF h:101 (non-const) -- write-lock, &member.
        BrnParticle::ParticleModule::ParticleRenderData* GetParticleRenderData();               // 0x8227F6E8

        // ADDITIVE (post-fx step-6 producers wave): the READ-LOCKED overload the DWARF declares at
        // h:100 and this header was missing. IDA leaves it unnamed as sub_8227F640, but it is
        // unmistakable -- the same `return a1 + 14496` (== +0x38A0 == &mParticleRenderData) as the
        // write-locked twin, with the read-lock bit ((*a1 >> 4) & 1) and the "Not locked for
        // reading" message quoting BrnDispatchThreadInputBuffer.h LINE 100 (the write twin quotes
        // line 101). Its three callers are exactly the three READERS of the payload -- from the
        // export's own xrefs_to list for 0x8227F640:
        //   0x82289A98  BrnParticle::ParticleModule::BeginSimulateDebris
        //   0x8229C5F0  BrnParticle::ParticleModule::DispatchThreadUpdate
        //   0x8240BFA8  BrnRendererModule::Render      <- the MotionBlurState::Update call site
        const BrnParticle::ParticleModule::ParticleRenderData* GetParticleRenderData() const;   // 0x8227F640

        // ---- crash-triangle cache --------------------------------------------------------
        const BrnEffects::BrnCrashTriangleCache* GetBufferCrashTriangleCache() const;           // 0x8227F790 (h:103, R)
        BrnEffects::BrnCrashTriangleCache*       GetBufferCrashTriangleCache();                 // 0x8227F838 (h:104, W)

        // ---- particle inter-thread event queue -------------------------------------------
        const CappedInterThreadEventQueue* GetParticleInterThreadEventQueue() const;            // 0x8227F8E0 (h:106, R)
        CappedInterThreadEventQueue*       GetParticleInterThreadEventQueue();                  // 0x8227F988 (h:107, W)
        void AppendParticleInterThreadEventQueue(const CappedInterThreadEventQueue* lpSource);  // 0x8228FDE8 (h:108, W)

        // ---- renderer flags / brightness / contrast --------------------------------------
        void    SetRendererFlags(uint32_t xRendererFlags);                                      // 0x827BBDA0 (h:95, W)
        void    SetBrightness(int32_t liBrightness);                                            // 0x823B4280 (h:111, W)
        int32_t GetBrightness() const;                                                          // 0x823FB970 (h:110, R)
        void    SetContrast(int32_t liContrast);                                                // 0x823B4328 (h:114, W)
        int32_t GetContrast() const;                                                            // 0x823FBA18 (h:113, R)

        // ---- calibration texture / post-fx / stall / disk-error --------------------------
        void                          SetCalibrationTextureHandle(CgsResource::ResourceHandle lhCalibrationTextureHandle); // 0x823B4480 (h:120, W)
        CgsResource::ResourceHandle   GetCalibrationTextureHandle() const;                      // 0x823FBB70 (h:119, R)
        void SetCalibrationUnfriendlyEnablePostFx(bool lbEnablePostFx);                         // 0x823B43D0 (h:117, W)
        bool GetCalibrationUnfriendlyEnablePostFx() const;                                      // 0x823FBAC0 (h:116, R)
        void SetIsStalled(bool bIsStalled);                                                     // 0x823B4530 (h:123, W)
        bool GetIsStalled() const;                                                              // 0x823FBC30 (h:122, R)
        void SetIsDiskError(bool lbIsDiskError);                                                // 0x823B45E0 (h:131, W)

        // ---- snapshot request ------------------------------------------------------------
        SnapShotRequest* GetSnapShotRequest();                                                  // 0x823B4690 (h:134, W)

        // ---- loading-screen command --------------------------------------------------------
        // DWARF h:166..h:188. The five setters are the commands BridgeGuiToGame @0x823CB758
        // writes into this buffer on the GUI-out events (19/20/138/589/590); the X360 inlines
        // them as the raw meLoadingScreenCommand (+0x9990) stores visible in that body, and
        // BrnRendererModule::Render @0x8240BFA8 forwards GetLoadingScreenCommand() into
        // LoadingScreenRenderer::AddCommand each frame (`lwzx r4, r26, 0x9990` at 0x8240C17C).
        // A posted command fires exactly once at the dispatch side: the manager's Swap
        // (inlined in BrnGameModule::OnEndOfUpdateFrame @0x823DBBA0) Destructs and
        // re-Constructs the new write buffer every frame, and Construct @0x823C5BB8
        // zeroes meLoadingScreenCommand -- so the slot never persists across frames
        // (a persisting BLACKFADEIN would re-arm the overlay fade at 1.2 forever).
        void ShowLoadingScreen()           { meLoadingScreenCommand = E_LSC_SHOW; }             // h:166
        void ShowLoadingScreenSaveLoadBG() { meLoadingScreenCommand = E_LSC_SHOWSAVELOADBG; }   // h:169
        void HideLoadingScreen()           { meLoadingScreenCommand = E_LSC_HIDE; }             // h:172
        void BlackOverlayFadeIn()          { meLoadingScreenCommand = E_LSC_BLACKFADEIN; }      // h:175
        void BlackOverlayFadeOut()         { meLoadingScreenCommand = E_LSC_BLACKFADEOUT; }     // h:178
        ELoadingScreenCommand GetLoadingScreenCommand() const { return meLoadingScreenCommand; } // h:188

        // ---- lifecycle ---------------------------------------------------------------------
        // Construct @ 0x823C5BB8 -- base construct, queue construct, then the named-member
        // defaults (the per-frame write-buffer refill rides this via the manager's Swap).
        void Construct();

        // Manager::Construct sets the write/read mbIsWriteBuffer flags after Construct.
        void SetIsWriteBuffer(bool lbIsWriteBuffer) { mbIsWriteBuffer = lbIsWriteBuffer; }      // h:88/92 pair

        // ---- ADDITIVE (WorldModule::GenerateDispatchLists @0x827D1CE8). ----
        bool IsWriteBuffer() const { return mbIsWriteBuffer; }
        // The expression of the console's asserts (ARTIST 0x82048918 "lpDispatchThreadInputBuffer->IsReadBuffer()").
        bool IsReadBuffer() const { return !IsWriteBuffer(); }
        // Declaration-only; bodies with this buffer's own TU (the camera block
        // @X360 +39360, the per-face env-map-rendered bytes @+39348).
        // DecFIGS declares this public const-reference accessor at h:160. The X360 Render
        // inlines the field load while holding this buffer's read lock (0x8240C1C0..C220).
        const Matrix44& GetOcclusionViewProjectionMatrix() const
        {
            return mOcclusionViewProjectionMatrix;
        }
        // DWARF h:188 `void SetOcclusionViewProjectionMatrix(Matrix44)` (Matrix44 here is the SDK's
        // InParam, passed by address): header-inline, no assert. ARTIST's only writer,
        // WorldModule::GenerateDispatchLists, emits the four row copies at buffer +0x99C0 / 0x99D0 /
        // 0x99E0 / 0x99F0 (0x827D2004..0x827D2070) and no standalone body exists.
        void SetOcclusionViewProjectionMatrix( Matrix44::InParam lMatrix ) { mOcclusionViewProjectionMatrix = lMatrix; }
        // ---- the env-map face-render flags (reflections step 1, seam S2) ------------
        // SetEnvMapFaceRender is BODIED in the .cpp; GetEnvMapFaceRender
        // is the ADDITIVE read side the renderer's six-face loop needs -- the X360
        // reads the byte inline instead (BrnRendererModule::Render @0x8240BFA8 pseudocode
        // line 654, `v348[v95 + 39348]`), which is &mabEnvMapFaceRender[face].
        //
        // ⭐ RENAMED to the DWARF names 2026-08-17 (reflections step 2, envproducer
        // finding F7). They were Set/GetEnvMapFaceRendered(s32,...) -- an "ed" and a
        // signed index that no source attests. The DecFIGS DWARF names the pair three
        // times over, with parameter names:
        //     dwarfdump/GameSource/Game/BrnDispatchThreadInputBuffer.h:173
        //         void SetEnvMapFaceRender(uint32_t, bool);            [header decl h:141]
        //     dwarfdump/GameSource/Game/BrnDispatchThreadInputBuffer.h:176
        //         bool GetEnvMapFaceRender(uint32_t) const;            [header decl h:145]
        //     dwarfdump/_compile/BrnWorldUnity.cpp:10926
        //         SetEnvMapFaceRender(uint32_t luIndex, bool lbRender)
        //     dwarfdump/_compile/BrnGraphicsUnity.cpp:7748
        //         GetEnvMapFaceRender(uint32_t luIndex)
        // The member it fronts is already the DWARF's own `bool[6] mabEnvMapFaceRender`
        // (h:209 -- no "ed" there either), so the old spelling was the odd one out. The
        // rename is tree-wide in the same change: BrnWorldModule.cpp (4 call sites) and
        // BrnRendererModule.cpp (1).
        //
        // ⚠ NOT TAKEN (verify finding F9, "the only accessor here with neither a lock nor
        // a bounds assert"): adding CGS_ASSERT to this inline would mean adding
        // GameShared/GameClasses/Core/CgsAssert.h to THIS HEADER -- neither it nor
        // CgsIOBuffer.h pulls it in today -- and this header is included by the renderer,
        // the world producer, the game module and the particle bring-up. That is a large
        // include-graph change to guard a one-byte read whose only two callers are
        // bounds-bound loops (`for luFace < E_FACE_NUM` in Render, `for liFace < 6` in the
        // producer) and which the console performs as a raw byte load with no check at
        // all. The setter, which is out-of-line, does carry both asserts.
        void SetEnvMapFaceRender( u32 luIndex, bool lbRender );
        // Inline: the X360 has no out-of-line getter to be faithful to, and the read is
        // one byte. Caller-checked index, exactly like the console's raw byte read.
        bool GetEnvMapFaceRender( u32 luIndex ) const
        {
            CGS_ASSERT_AT(luIndex<6, "luIndex<6", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 244);   // ARTIST 0x8240CC04
            return mabEnvMapFaceRender[ luIndex ];
        }

        // ---- full-frame-rate flag ----------------------------------------------------------
        // DWARF h:181/h:185; X360 inlined (DoDispatch stores +0x99B0 from the camera flags,
        // Render reads it for the present-interval select).
        bool GetIsRenderingAtFullFrameRate() const   { return mbIsRenderingAtFullFrameRate; }   // h:181
        void SetIsRenderingAtFullFrameRate(bool lbFullRate) { mbIsRenderingAtFullFrameRate = lbFullRate; } // h:185

        // PS3 line table h:255..:257 in BrnGameModule::OnEndOfUpdateFrame; ARTIST 0x823DBCF4..0x823DBCFC stores the three bytes there.
        void SetThreadsOverBudget(bool lbUpdateThreadOver, bool lbDispatchThreadOver, bool lbGpuOver)
        {
            mabThreeThreadsOverBudget[0] = lbUpdateThreadOver;
            mabThreeThreadsOverBudget[1] = lbDispatchThreadOver;
            mabThreeThreadsOverBudget[2] = lbGpuOver;
        }

        // ARTIST 8240E1D4..8240E1DC; DecFIGS h:182.
        void GetThreadsOverBudget(bool& thread0, bool& thread1, bool& thread2) const
        {
            thread0 = mabThreeThreadsOverBudget[0];
            thread1 = mabThreeThreadsOverBudget[1];
            thread2 = mabThreeThreadsOverBudget[2];
        }

    private:
        // Members in DWARF declaration order. With the committed CgsModule::IOBuffer base (a single
        // 1-byte FlagSet8 status field, padded to 4), mxRendererFlags lands at +4, miBrightness at
        // +8, miContrast at +12, and mParticleData at +16 -- matching the asm's `return a1 + 16`
        // (= &mParticleData). FLAG: semantic parity; the trailing X360 offsets (h:195 +0x38A0,
        // h:196 +0x3B00, h:197 +0x5980, +0x9994.., +0x999C) are implied by the (unknown) member
        // sizes, not asserted byte-exactly here (the opaque models are NOT the true sizes).
        uint32_t mxRendererFlags;                                       // DWARF h:191  (X360 +4)
        int32_t  miBrightness;                                          // DWARF h:192  (X360 +8)
        int32_t  miContrast;                                            // DWARF h:193  (X360 +12)
        BrnParticle::ParticleModule::DispatchThreadUpdateData mParticleData;             // DWARF h:194  (X360 +16)
        BrnParticle::ParticleModule::ParticleRenderData       mParticleRenderData;       // DWARF h:195  (X360 +0x38A0)
        BrnEffects::BrnCrashTriangleCache                     mBufferCrashTriangleCache; // DWARF h:196  (X360 +0x3B00)
        CappedInterThreadEventQueue                           mParticleInterThreadEventQueue; // DWARF h:197  (X360 +0x5980)
        ELoadingScreenCommand       meLoadingScreenCommand;             // DWARF h:198  (X360 +0x9990 == 39312, the BridgeGuiToGame slot)
        CgsResource::ResourceHandle mhCalibrationTextureHandle;         // DWARF h:204  (X360 +0x9994, 8 bytes)
        SnapShotRequest             mSnapShotRequest;                   // DWARF h:205  (X360 +0x999C)
        bool mbIsRenderingAtFullFrameRate;                              // DWARF h:207  (X360 +0x99B0 == 39344, the present-interval select)
        bool mabThreeThreadsOverBudget[3];                              // DWARF h:208  (the three thread-monitor squares)
        bool mabEnvMapFaceRender[6];                                    // DWARF h:209
        bool mbIsWriteBuffer;                                           // DWARF h:210  (X360 +0x99BA == 39354, the IsReadBuffer assert)
        bool mbCalibrationUnfriendlyEnablePostFx;                       // DWARF h:211  (X360 +0x99BB)
        bool mbIsStalled;                                               // DWARF h:212  (X360 +0x99BC)
        bool mbIsDiskError;                                             // DWARF h:213  (X360 +0x99BD)
        Matrix44 mOcclusionViewProjectionMatrix;                        // DWARF h:215  (X360 +0x99C0 == 39360, the Render vector loads)
    };

    // DWARF h:141 declares SetEnvMapFaceRender in the class and no .cpp defines it: the body is
    // header-inline, and ARTIST has no standalone copy (WorldModule::GenerateDispatchLists inlines
    // it, assert included, at 0x827D2A60..0x827D2A8C: `addi r11, r28, -5 ; cmplwi r11, 6`, the
    // FireAssert on the header path with line 0xED = 237 and the message "luIndex<6", then the
    // byte store). There is no write-lock assert in the inline.
    inline void DispatchThreadInputBuffer::SetEnvMapFaceRender( u32 luIndex, bool lbRender )
    {
        CGS_ASSERT_AT( luIndex<6, "luIndex<6", "..\\..\\..\\GameSource\\Game/BrnDispatchThreadInputBuffer.h", 237 );
        mabEnvMapFaceRender[ luIndex ] = lbRender;
    }

    // BrnGame::DispatchThreadInputBufferManager (DWARF h:341) -- the double-buffered pair the
    // game module owns (BrnGameModule.h:531, X360 module +10097064): the update side fills
    // mpWriteBuffer, the dispatch/render side reads mpReadBuffer, and the end-of-frame Swap
    // (inlined in BrnGameModule::OnEndOfUpdateFrame @0x823DBBA0) rotates them -- the buffer
    // just written becomes the read buffer, and the other is Destructed + re-Constructed
    // (the per-frame refill that clears the one-shot loading-screen command).
    struct DispatchThreadInputBufferManager
    {
        void Construct(CgsModule::IOBufferStack* lpIOBufferStack);      // 0x823CBCE0 (h:346)
        void Swap();                                                    // h:354 (X360 inlined @0x823DBBA0)
        DispatchThreadInputBuffer* GetWriteBuffer() { return mpWriteBuffer; }   // h:357
        DispatchThreadInputBuffer* GetReadBuffer()  { return mpReadBuffer; }    // h:360

    private:
        DispatchThreadInputBuffer* mapBuffers[2];                       // DWARF h:363  (X360 +0)
        DispatchThreadInputBuffer* mpWriteBuffer;                       // DWARF h:364  (X360 +8)
        DispatchThreadInputBuffer* mpReadBuffer;                        // DWARF h:365  (X360 +12)
        u32                        muWriteBufferIndex;                  // DWARF h:366  (X360 +16)
    };
}


namespace BrnGame {
    // GetParticleData() const @ 0x8227F4F0 (DWARF h:97). Read-lock, return &mParticleData (+16).
    inline const BrnParticle::ParticleModule::DispatchThreadUpdateData* DispatchThreadInputBuffer::GetParticleData() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 97);
        return &mParticleData;
    }

    // GetParticleData() @ 0x8227F598 (DWARF h:98, NON-const; IDA "GetP"). Write-lock, return
    // &mParticleData (+16).
    inline BrnParticle::ParticleModule::DispatchThreadUpdateData* DispatchThreadInputBuffer::GetParticleData()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 98);
        return &mParticleData;
    }

    // GetParticleRenderData() @ 0x8227F6E8 (DWARF h:101, NON-const; IDA "GetParticl"). Write-lock,
    // return &mParticleRenderData (+0x38A0).
    inline BrnParticle::ParticleModule::ParticleRenderData* DispatchThreadInputBuffer::GetParticleRenderData()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 101);
        return &mParticleRenderData;
    }

    // GetParticleRenderData() const @ 0x8227F640 (DWARF h:100; IDA leaves it as sub_8227F640).
    // Read-lock, return &mParticleRenderData (+0x38A0 == the `a1 + 14496` its body returns). Its
    // assert quotes source line 100, one below the write twin's 101, which is what identifies the
    // unnamed body as this overload.
    inline const BrnParticle::ParticleModule::ParticleRenderData* DispatchThreadInputBuffer::GetParticleRenderData() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 100);
        return &mParticleRenderData;
    }

    // GetBufferCrashTriangleCache() const @ 0x8227F790 (DWARF h:103). Read-lock, &member (+0x3B00).
    inline const BrnEffects::BrnCrashTriangleCache* DispatchThreadInputBuffer::GetBufferCrashTriangleCache() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 103);
        return &mBufferCrashTriangleCache;
    }

    // GetBufferCrashTriangleCache() @ 0x8227F838 (DWARF h:104, NON-const). Write-lock, &member.
    inline BrnEffects::BrnCrashTriangleCache* DispatchThreadInputBuffer::GetBufferCrashTriangleCache()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 104);
        return &mBufferCrashTriangleCache;
    }

    // GetParticleInterThreadEventQueue() const @ 0x8227F8E0 (DWARF h:106; IDA "GetParticle").
    // Read-lock, return &mParticleInterThreadEventQueue (+0x5980).
    inline const DispatchThreadInputBuffer::CappedInterThreadEventQueue* DispatchThreadInputBuffer::GetParticleInterThreadEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 106);
        return &mParticleInterThreadEventQueue;
    }

    // GetParticleInterThreadEventQueue() @ 0x8227F988 (DWARF h:107, NON-const; IDA
    // "GetParticleInterT"). Write-lock, return &mParticleInterThreadEventQueue (+0x5980).
    inline DispatchThreadInputBuffer::CappedInterThreadEventQueue* DispatchThreadInputBuffer::GetParticleInterThreadEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 107);
        return &mParticleInterThreadEventQueue;
    }

    // AppendParticleInterThreadEventQueue @ 0x8228FDE8 (DWARF h:108). Write-lock, then bulk-append
    // the source inter-thread event queue's packed bytes into the embedded particle queue (+0x5980).
    // X360 forwards to CgsModule::VariableEventQueue<16384,16>::Append<16384,16>(source); the
    // committed template's Append<SRCBUF,SRCALIGN> deduces <16384,16> from the source type.
    inline void DispatchThreadInputBuffer::AppendParticleInterThreadEventQueue(const CappedInterThreadEventQueue* lpSource)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 108);
        mParticleInterThreadEventQueue.Append(*lpSource);
    }

    // SetRendererFlags @ 0x827BBDA0 (DWARF h:95). Write-lock, stw a2 at this+4 (mxRendererFlags).
    inline void DispatchThreadInputBuffer::SetRendererFlags(uint32_t xRendererFlags)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 95);
        mxRendererFlags = xRendererFlags;
    }

    // SetBrightness @ 0x823B4280 (DWARF h:111). Write-lock, stw at +8 (miBrightness).
    inline void DispatchThreadInputBuffer::SetBrightness(int32_t liBrightness)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 111);
        miBrightness = liBrightness;
    }

    // GetBrightness() const @ 0x823FB970 (DWARF h:110). Read-lock, return miBrightness (+8).
    inline int32_t DispatchThreadInputBuffer::GetBrightness() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 110);
        return miBrightness;
    }

    // SetContrast @ 0x823B4328 (DWARF h:114). Write-lock, stw at +12 (miContrast).
    inline void DispatchThreadInputBuffer::SetContrast(int32_t liContrast)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 114);
        miContrast = liContrast;
    }

    // GetContrast() const @ 0x823FBA18 (DWARF h:113). Read-lock, return miContrast (+12).
    inline int32_t DispatchThreadInputBuffer::GetContrast() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 113);
        return miContrast;
    }

    // SetCalibrationTextureHandle @ 0x823B4480 (DWARF h:120). Write-lock, 8-byte store at +0x9994
    // (mhCalibrationTextureHandle == ResourceHandle 8-byte opaque handle).
    inline void DispatchThreadInputBuffer::SetCalibrationTextureHandle(CgsResource::ResourceHandle lhCalibrationTextureHandle)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 120);
        mhCalibrationTextureHandle = lhCalibrationTextureHandle;
    }

    // GetCalibrationTextureHandle() const @ 0x823FBB70 (DWARF h:119). Read-lock, return the 8-byte
    // handle (+0x9994) by value (both handle dwords copied into the sret slot).
    inline CgsResource::ResourceHandle DispatchThreadInputBuffer::GetCalibrationTextureHandle() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 119);
        return mhCalibrationTextureHandle;
    }

    // SetCalibrationUnfriendlyEnablePostFx @ 0x823B43D0 (DWARF h:117). Write-lock, stb at +0x99BB.
    inline void DispatchThreadInputBuffer::SetCalibrationUnfriendlyEnablePostFx(bool lbEnablePostFx)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 117);
        mbCalibrationUnfriendlyEnablePostFx = lbEnablePostFx;
    }

    // GetCalibrationUnfriendlyEnablePostFx() const @ 0x823FBAC0 (DWARF h:116). Read-lock, return
    // the byte at +0x99BB.
    inline bool DispatchThreadInputBuffer::GetCalibrationUnfriendlyEnablePostFx() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 116);
        return mbCalibrationUnfriendlyEnablePostFx;
    }

    // SetIsStalled @ 0x823B4530 (DWARF h:123). Write-lock, stb a2 at +0x99BC (mbIsStalled).
    inline void DispatchThreadInputBuffer::SetIsStalled(bool bIsStalled)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 123);
        mbIsStalled = bIsStalled;
    }

    // GetIsStalled() const @ 0x823FBC30 (DWARF h:122). Read-lock, return the byte at +0x99BC.
    inline bool DispatchThreadInputBuffer::GetIsStalled() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 122);
        return mbIsStalled;
    }

    // SetIsDiskError @ 0x823B45E0 (DWARF h:131). Write-lock, stb at +0x99BD (mbIsDiskError).
    inline void DispatchThreadInputBuffer::SetIsDiskError(bool lbIsDiskError)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 131);
        mbIsDiskError = lbIsDiskError;
    }

    // GetSnapShotRequest() @ 0x823B4690 (DWARF h:134, NON-const). Write-lock, return
    // &mSnapShotRequest (+0x999C).
    inline DispatchThreadInputBuffer::SnapShotRequest* DispatchThreadInputBuffer::GetSnapShotRequest()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDISPATCHTHREADINPUTBUFFER_H_FILE, 134);
        return &mSnapShotRequest;
    }
}
