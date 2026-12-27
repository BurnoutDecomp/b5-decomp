#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Graphics/Dispatch/Renderable.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"  // CgsGraphics::DispatchFrame (ModelInstanceCollector)
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h"   // DrawRenderable::AddToBin (RenderModelOnly)
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"              // mShaderConstantTable (RenderModelOnly)
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (the header-inline accessors)
#include "rw/core/stdc/util.h"                        // rw::core::stdc::Min

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (the header-inline accessors)
#include "rw/core/stdc/util.h"                        // rw::core::stdc::Min
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"          // CgsNumeric::Min (GetLodStateByDistance)

#include <cstddef>

// ARTIST's out-of-line GetRenderable (0x822A0AF4 / 0x822A0B2C) and DoesStateExist (0x822A0B60) load this relative spelling.
#define CGS_ARTIST_CGSMODEL_H_RELATIVE "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsModel.h"
// The path of the copies expanded in a unit: the relative spelling by default (0x820153DC in the entity module unit), the
// lowercase absolute one where CgsGraphicsUnity.cpp defines it first.
#ifndef CGS_ARTIST_CGSMODEL_RELATIVE_HEADER
#define CGS_ARTIST_CGSMODEL_RELATIVE_HEADER CGS_ARTIST_CGSMODEL_H_RELATIVE
#endif

// CgsModel.h - the CgsGraphics::Model wrapper/accessor.
//
// Reconstructed from the DecFIGS DWARF (GameShared/GameClasses/Graphics/CgsModel.h)
// plus the X360 pseudocode/asm for the three accessor entry points bodied in
// CgsModel.cpp (GetRenderable, DoesStateExist, GetLodDistance). Only the surface
// needed to compile those three functions is reconstructed here; the heavy
// render/IO methods declared by the DWARF (RenderModelOnly, RenderZOnly, ...) are
// left as honest declarations to be bodied by their own TUs.
//
// X360 member layout (32-bit target) confirmed against the asm:
//   +0x00 mppRenderables               Renderable**   (lwz 0(this) in GetRenderable)
//   +0x04 mpu8StateRenderableIndices   u8*            (lwz 4(this))
//   +0x08 mpfLodDistances              f32*           (lwz 8(this))
//   +0x0C miGameExplorerIndex          s32
//   +0x10 mu8NumRenderables            u8             (lbz 0x10(this))
//   +0x11 mu8Flags                     u8
//   +0x12 mu8NumStates                 u8             (lbz 0x12(this))
//   +0x13 mu8VersionNumber             u8
//
// *** ON-DISC LAYOUT ***
// Model is the streamed resource body that CgsResource::ModelResourceType relocates in place
// (@0x828A8578 rebases exactly the three u32 slots at +0/+4/+8, and GetSerialisedResourceDescriptor sizes the
// header at 20 bytes). DWARF declares the three tables as plain pointers (CgsModel.h:268..:270); on this 32-bit
// target they are the console's four-byte slots, so the members are plain pointers and the static_assert below is
// the layout tripwire. (The tree had pinned them with a host wrapper, Ptr32<T>, whose accessor zero-extended every
// loaded slot: ARTIST's `slwi r3, r10, 0` at the call sites, Model::UsesTexture 82.0.)

namespace renderengine { class Texture; }   // Model::UsesTexture param (pointer only)
namespace CgsResource { class ModelResourceType; }   // reads the protected renderable table (friend, below)

namespace CgsGraphics
{
    // A renderable instance referenced by the model. Forward-declared only; the
    // concrete RenderWare-backed type is reconstructed in its own TU
    // (CgsRwRenderableResourceType). GetRenderable returns a pointer into the
    // model's renderable table, so an opaque forward declaration is sufficient.
    // RECONCILE 2026-07-24: the renderable's ledger home is GLOBAL-scope ::Renderable
    // (Dispatch/Renderable.h); the old CgsGraphics-scoped forward was the stale guess
    // that header already documents. Alias it in so existing spellings keep working.
    using ::Renderable;

    // CgsModel.h:61 (DWARF)
    const u32 KU32_MAX_NUM_UNIQUE_KEYS = 2048;

    struct Model
    {
        // CgsModel.h:78 (DWARF) - the LOD / game-specific state index space.
        enum State
        {
            E_STATE_LOD_0 = 0,
            E_STATE_LOD_1 = 1,
            E_STATE_LOD_2 = 2,
            E_STATE_LOD_3 = 3,
            E_STATE_LOD_4 = 4,
            E_STATE_LOD_5 = 5,
            E_STATE_LOD_6 = 6,
            E_STATE_LOD_7 = 7,
            E_STATE_LOD_8 = 8,
            E_STATE_LOD_9 = 9,
            E_STATE_LOD_10 = 10,
            E_STATE_LOD_11 = 11,
            E_STATE_LOD_12 = 12,
            E_STATE_LOD_13 = 13,
            E_STATE_LOD_14 = 14,
            E_STATE_LOD_15 = 15,
            E_STATE_GAME_SPECIFIC_0 = 16,
            E_STATE_GAME_SPECIFIC_1 = 17,
            E_STATE_GAME_SPECIFIC_2 = 18,
            E_STATE_GAME_SPECIFIC_3 = 19,
            E_STATE_GAME_SPECIFIC_4 = 20,
            E_STATE_GAME_SPECIFIC_5 = 21,
            E_STATE_GAME_SPECIFIC_6 = 22,
            E_STATE_GAME_SPECIFIC_7 = 23,
            E_STATE_GAME_SPECIFIC_8 = 24,
            E_STATE_GAME_SPECIFIC_9 = 25,
            E_STATE_GAME_SPECIFIC_10 = 26,
            E_STATE_GAME_SPECIFIC_11 = 27,
            E_STATE_GAME_SPECIFIC_12 = 28,
            E_STATE_GAME_SPECIFIC_13 = 29,
            E_STATE_GAME_SPECIFIC_14 = 30,
            E_STATE_GAME_SPECIFIC_15 = 31,
            E_STATE_COUNT = 32,
            E_STATE_INVALID = 32,
        };

        // CgsModel.h:125-129 (DWARF) - model-wide constants.
        static const u8  K_INDEX_UNUSED = 255;
        static const u32 KU_LODCOUNT = 16;
        static const u32 KU_MAX_INSTANCES_PER_GROUP = 5;
        static const u32 KU_OBJECTS_PER_JOB_BLOCK = 128;

        // --- Accessors bodied in CgsModel.cpp (this group) ---

        // CgsModel.h:179
        // Assert-text-attested flag API ("lbInstancing == GetFlag(
        // CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER)", CgsModel.h:412):
        // bit 0 of mu8Flags marks instance-shader models.
        enum EFlag
        {
            E_FLAG_MODEL_USES_INSTANCE_SHADER = 0x01,
        };
        bool GetFlag(EFlag leFlag) const { return (mu8Flags & static_cast<u8>(leFlag)) != 0; }
        // DWARF CgsModel.h:199, body :331. ARTIST expands the set arm in ModelResourceType::PostFixUp (0x828A7CF4).
        void SetFlag(u16 luFlag, bool luValue)
        {
            if (luValue)
            {
                mu8Flags |= luFlag;
            }
            else
            {
                mu8Flags &= ~luFlag;
            }
        }

        // CgsModel.h:158, body :397 (below the class).
        void RenderModelOnly(State leState, DispatchFrame* lpDispatchFrame, const rw::math::vpu::Matrix44Affine& lTransform,
                             s32 liModelOnlyList, s32 liOpaqueList, s32 liTransparentList, bool lbFrustumTest,
                             s32 liRequestedTechniqueIndex, bool lbRenderZOnly, bool lbInstancing, u8 lu8PreZList,
                             u8 lu8PreZTechniqueIndex, s32 liModelInstanceCount,
                             const rw::math::vpu::Matrix44Affine** lpapModelInstancingArray,
                             const rw::math::vpu::Vector4* lpaModelInstancingStreamData, u8 lu8MeshExcludeBits) const;

        // CgsModel.h:114 (DWARF list), body on PS3 line :506 (below the class).
        void RenderZOnly(State leState, DispatchFrame* lpDispatchFrame, const rw::math::vpu::Matrix44Affine& lTransform,
                         s32 liModelOnlyList, s32 liList, s32 liRequestedTechniqueIndex, bool lbUseInstancing, u8 lu8MeshExcludeBits) const;

        // CgsModel.h:150 (DWARF list), body :513 (below the class).
        State GetLodStateByDistance(f32 lfDistanceSquared) const;

        // Header-inline (the asserts are this header's :309 / :310). ARTIST keeps the copy 0x822A0AC8, which loads the
        // relative spelling of the path.
        const Renderable* GetRenderable(State leState) const
        {
            CGS_ASSERT_AT(leState < mu8NumStates, "leState < mu8NumStates", CGS_ARTIST_CGSMODEL_H_RELATIVE, 309);

            CGS_ASSERT_AT(!(mpu8StateRenderableIndices[static_cast<u32>(leState)] == 255u || mpu8StateRenderableIndices[static_cast<u32>(leState)] >= mu8NumRenderables), "State does not exist", CGS_ARTIST_CGSMODEL_H_RELATIVE, 310);

            return mppRenderables[static_cast<u32>(mpu8StateRenderableIndices[static_cast<u32>(leState)])];
        }

        // CgsModel.h:186
        // Header-inline (assert :344, the table test :345). ARTIST (copy 0x822A0B60, expanded in AddBackdropEntity 0x822D851C)
        // clamps the index with a signed Min(leState, mu8NumStates - 1), loads the table unconditionally and ANDs the two flags.
        bool DoesStateExist(State leState) const
        {
            CGS_ASSERT_AT(leState < E_STATE_COUNT, "leState < E_STATE_COUNT", CGS_ARTIST_CGSMODEL_H_RELATIVE, 344);

            const s32 liStateClamped = rw::core::stdc::Min(leState, mu8NumStates - 1);
            const s32 liClampedStateExists = mpu8StateRenderableIndices[liStateClamped] != 255;
            return (leState < mu8NumStates) & liClampedStateExists;
        }

        // CgsModel.h:210
        // Header-inline (the assert is this header's :367). ARTIST keeps the copy 0x822A0C00 and expands it in RenderModel (0x822C49C0).
        f32 GetLodDistance(u32 luLodIndex) const
        {
            CGS_ASSERT_AT(luLodIndex < mu8NumStates, "Invalid LOD index", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 367);

            return mpfLodDistances[luLodIndex];
        }

        // CgsModel.cpp:555 (the assert file/line the X360 body carries) --
        // SetupShaderConstantsForInstancing @0x827FBB98. STATIC: the console call
        // (RenderRaceCar @0x822D154C) passes the instance count in r3, so there is no
        // `this`. Publishes the per-instance blocks the instancing vertex shader reads:
        // constant 6 "InstancingMatrixArray" and constant 7 "InstancingIndexArray".
        static void SetupShaderConstantsForInstancing(
            s32 liModelInstanceCount,
            const rw::math::vpu::Matrix44Affine* const* lpaModelInstancingArray,
            const rw::math::vpu::Vector4* lpaModelInstancingIndexArray);

        // --- Other declared members (bodied by their own TUs) ---

        // CgsModel.h:182 / :189 / :213: header-inline field reads (no out-of-line X360 symbol of any of
        // the three exists, the bodies are inlined into every caller: GetNumRenderables = lbz 0x10,
        // GetVersionNumber = lbz 0x13, GetNumLods = lbz 0x12).
        u32 GetNumRenderables() const { return mu8NumRenderables; }
        u32 GetVersionNumber() const { return mu8VersionNumber; }
        u32 GetNumLods() const { return mu8NumStates; }

        // Does any of this model's renderables reference lpTexture? (X360 0x... ; the texture-pool
        // debug browser counts models/instances that use the selected texture.) Bodied in CgsModel.cpp.
        bool UsesTexture(const renderengine::Texture* lpTexture) const;

    protected:
        // DWARF keeps the three tables protected with no by-index accessor, and ModelResourceType::GetImportPointer
        // (ARTIST 0x828A7D08) reads mppRenderables[i] itself (`lwz 0(r4)` then `lwzx`): the resource type is a friend.
        friend class CgsResource::ModelResourceType;

        // CgsModel.h:268 - table of renderable pointers (mu8NumRenderables long). +0x00
        Renderable** mppRenderables;
        // CgsModel.h:269 - per-state index into mppRenderables (mu8NumStates long);
        //                  K_INDEX_UNUSED (255) marks an absent state. +0x04
        u8* mpu8StateRenderableIndices;
        // CgsModel.h:270 - per-state LOD switch distance (mu8NumStates long). +0x08
        f32* mpfLodDistances;
        // CgsModel.h:271
        s32 miGameExplorerIndex;   // +0x0C
        // CgsModel.h:272
        u8 mu8NumRenderables;      // +0x10
        // CgsModel.h:273
        u8 mu8Flags;               // +0x11
        // CgsModel.h:274
        u8 mu8NumStates;           // +0x12
        // CgsModel.h:275
        u8 mu8VersionNumber;       // +0x13
    };

    // DecFIGS CgsModel.h:397 (locals :401..:460, PS3 lines :399..:464). ARTIST holds no out-of-line copy and expands it in
    // PropEntityModule::RenderModel (0x822C4BC8..0x822C50C0) and FlushInstanceCollection (0x82801D88..0x82801F9C): __forceinline.
    __forceinline void Model::RenderModelOnly(State leState, DispatchFrame* lpDispatchFrame, const rw::math::vpu::Matrix44Affine& lTransform,
        s32 liModelOnlyList, s32 liOpaqueList, s32 liTransparentList, bool lbFrustumTest, s32 liRequestedTechniqueIndex,
        bool lbRenderZOnly, bool lbInstancing, u8 lu8PreZList, u8 lu8PreZTechniqueIndex, s32 liModelInstanceCount,
        const rw::math::vpu::Matrix44Affine** lpapModelInstancingArray,
        const rw::math::vpu::Vector4* lpaModelInstancingStreamData, u8 lu8MeshExcludeBits) const
    {
        CGS_ASSERT_AT(leState < E_STATE_COUNT, "leState < E_STATE_COUNT", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 399);
        CGS_ASSERT_AT(!(mpu8StateRenderableIndices[leState] == K_INDEX_UNUSED || mpu8StateRenderableIndices[leState] >= mu8NumRenderables),
            "State does not exist", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 400);
        const Renderable* lpRenderable = mppRenderables[mpu8StateRenderableIndices[leState]];

        CGS_ASSERT_STREAM_AT(lpRenderable != 0, "Missing renderable in a model", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 403);
        CGS_ASSERT_AT(lpDispatchFrame, "lpDispatchFrame", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 404);

        DispatchBin* lpDispatchBin = &lpDispatchFrame->GetBin();
        DispatchList* lpDispatchList = lpDispatchFrame->GetList(liModelOnlyList);
        CGS_ASSERT_AT(lpDispatchBin, "lpDispatchBin", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 409);
        CGS_ASSERT_AT(lpDispatchList, "lpDispatchList", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 410);
        CGS_ASSERT_AT(lbInstancing == GetFlag(E_FLAG_MODEL_USES_INSTANCE_SHADER),
            "lbInstancing == GetFlag(CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER)", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 412);

        if (lbInstancing)
        {
            const rw::math::vpu::Matrix44Affine* lapReplacementModelInstancingArray[1];
            if (liModelInstanceCount == 0)
            {
                lapReplacementModelInstancingArray[0] = &lTransform;
                lpapModelInstancingArray = lapReplacementModelInstancingArray;
                liModelInstanceCount = 1;
            }
            SetupShaderConstantsForInstancing(liModelInstanceCount, lpapModelInstancingArray, lpaModelInstancingStreamData);
        }
        else
        {
            mShaderConstantTable.SetShaderConstantData(0u, lTransform);
        }

        const bool lbFlushAllConstants = (lpDispatchList->GetCount() % KU_OBJECTS_PER_JOB_BLOCK) == 0;
        lpDispatchBin->BeginPacket();
        DrawRenderable::AddToBin(lpRenderable, lpDispatchFrame, lbFlushAllConstants, static_cast<s8>(liOpaqueList),
                                 static_cast<s8>(liTransparentList), lbFrustumTest, static_cast<u8>(liRequestedTechniqueIndex),
                                 lbRenderZOnly, lu8PreZList, lu8PreZTechniqueIndex, liModelInstanceCount, lu8MeshExcludeBits);
        DispatchPacket* lpPacketEnd = lpDispatchBin->EndPacket();
        lpDispatchList->Submit(0, lpPacketEnd);
    }

    // PS3 line :506. The one list serves the opaque and the transparent meshes, no pre-Z list (0x822D648C..0x822D64D0 in
    // WorldEntityModule::GenerateDispatchLists, the only place ARTIST expands it).
    __forceinline void Model::RenderZOnly(State leState, DispatchFrame* lpDispatchFrame, const rw::math::vpu::Matrix44Affine& lTransform,
        s32 liModelOnlyList, s32 liList, s32 liRequestedTechniqueIndex, bool lbUseInstancing, u8 lu8MeshExcludeBits) const
    {
        RenderModelOnly(leState, lpDispatchFrame, lTransform, liModelOnlyList, liList, liList, true, liRequestedTechniqueIndex, true,
                        lbUseInstancing, 0xFF, 0, 0, 0, 0, lu8MeshExcludeBits);
    }

    // DWARF locals :515..:523, PS3 lines :513..:556. The first LOD whose distance covers lfDistanceSquared, without a compare:
    // the sign bit of (LOD distance squared - distance squared) pushes a LOD that is too near above E_STATE_INVALID
    // (ARTIST 0x822D5F84..0x822D61A8 and 0x822D6A24..0x822D6C40; no out-of-line copy: __forceinline).
    __forceinline Model::State Model::GetLodStateByDistance(f32 lfDistanceSquared) const
    {
        CGS_ASSERT_AT(mu8NumStates <= 4, "mu8NumStates <= 4", CGS_ARTIST_CGSMODEL_RELATIVE_HEADER, 513);

        u32 luLowestIndex = E_STATE_INVALID;
        f32 lafLodDistanceSquared[4];
        u32 lauIndexModifier[4];
        union
        {
            f32 mfFloat;
            u32 muInt;
        } laDistanceMinusLodDistance[4];

        lafLodDistanceSquared[0] = mpfLodDistances[0] * mpfLodDistances[0];
        lafLodDistanceSquared[1] = mpfLodDistances[1] * mpfLodDistances[1];
        lafLodDistanceSquared[2] = mpfLodDistances[2] * mpfLodDistances[2];
        lafLodDistanceSquared[3] = mpfLodDistances[3] * mpfLodDistances[3];

        laDistanceMinusLodDistance[0].mfFloat = lafLodDistanceSquared[0] - lfDistanceSquared;
        laDistanceMinusLodDistance[1].mfFloat = lafLodDistanceSquared[1] - lfDistanceSquared;
        laDistanceMinusLodDistance[2].mfFloat = lafLodDistanceSquared[2] - lfDistanceSquared;
        laDistanceMinusLodDistance[3].mfFloat = lafLodDistanceSquared[3] - lfDistanceSquared;

        lauIndexModifier[0] = laDistanceMinusLodDistance[0].muInt & 0x80000000;
        lauIndexModifier[1] = laDistanceMinusLodDistance[1].muInt & 0x80000000;
        lauIndexModifier[2] = laDistanceMinusLodDistance[2].muInt & 0x80000000;
        lauIndexModifier[3] = laDistanceMinusLodDistance[3].muInt & 0x80000000;

        switch (mu8NumStates)
        {
            case 4: luLowestIndex = CgsNumeric::Min(luLowestIndex, 3 + lauIndexModifier[3]);   // :550
            case 3: luLowestIndex = CgsNumeric::Min(luLowestIndex, 2 + lauIndexModifier[2]);   // :552
            case 2: luLowestIndex = CgsNumeric::Min(luLowestIndex, 1 + lauIndexModifier[1]);   // :554
            case 1: luLowestIndex = CgsNumeric::Min(luLowestIndex, 0 + lauIndexModifier[0]);
        }

        return static_cast<State>(luLowestIndex);
    }

    // The console header size ModelResourceType::GetSerialisedResourceDescriptor adds (20).
    CGS_STATIC_ASSERT((sizeof(Model) == 20), "CgsGraphics::Model must be the console's 20-byte on-disc header");

    // =========================================================================
    // CgsGraphics::ModelInstanceCollector   (CgsModel.h:279 -- a NAMESPACE, not
    // a class; DecFIGS dwarfdump GameShared/GameClasses/Graphics/CgsModel.cpp
    // declares every member at namespace scope and the X360 asm confirms it:
    // every entry point is a plain function with NO implicit `this`, and all of
    // the state lives in file-scope statics in CgsModel.cpp.)
    //
    // The instanced-batch collector for the prop draw path. A pass brackets its
    // model submissions between BeginInstanceCollection / EndInstanceCollection
    // and drops one ModelInstanceInfo per visible prop with AddInstance; the
    // flush sorts the buffer by (model, LOD state), walks it in runs of at most
    // Model::KU_MAX_INSTANCES_PER_GROUP compatible entries, publishes each run's
    // world matrices into the instancing shader constants and stamps ONE
    // DrawRenderable command for the whole run.
    //
    // X360 entry points (all four in this namespace):
    //   BeginInstanceCollection @ 0x827E6E58   (36 instructions)
    //   AddInstance             @ 0x82801FD0   (37)
    //   EndInstanceCollection   @ 0x82802068   (24)
    //   FlushInstanceCollection @ 0x82801B48   (290)
    // and the two inlined predicates, attested by the DWARF and recovered from
    // the std::sort instantiation / the flush's run scan:
    //   operator<               (CgsModel.cpp:609, inlined into std::_Sort)
    //   AreCompatibleInstances  (CgsModel.cpp:621, inlined into the flush)
    //
    // There is NO collector object to allocate or own: the X360 has exactly one
    // set of statics, so a caller just calls the free functions.
    // =========================================================================
    namespace ModelInstanceCollector
    {
        // CgsModel.cpp:603 -- one buffered prop submission.
        //
        // *** HOST-vs-CONSOLE SIZING ***  The X360 record is 12 bytes (three
        // 32-bit slots) and AddInstance/the flush index it with a literal `12 *
        // i` stride. This is pure runtime scratch -- it is never serialised and
        // never shared with the GPU -- so the host record legitimately grows to
        // 24 bytes (8-byte Model*/Matrix44Affine*). NOTHING may reintroduce the
        // console's 12; every access here is by array subscript + member name.
        struct ModelInstanceInfo
        {
            // CgsModel.cpp:604 -- X360 +0x00 (`stw r30, 0(r11)` in AddInstance)
            Model* mpModel;
            // CgsModel.cpp:605 -- X360 +0x04 (`stw r28, 4(r11)`, the 3rd argument)
            Model::State meLodState;
            // CgsModel.cpp:606 -- X360 +0x08 (`stw r29, 8(r11)`, the 2nd argument)
            const rw::math::vpu::Matrix44Affine* mpMatrix;

            // Never called; pins the member ORDER (the only layout fact that is
            // platform-independent). Deliberately expressed against sizeof(void*)
            // rather than the console's 0/4/8 so it stays true on the x64 host.
            static void _AssertLayout()
            {
                CGS_STATIC_ASSERT((offsetof(ModelInstanceInfo, mpModel) == 0),
                              "ModelInstanceInfo::mpModel is the first member");
                CGS_STATIC_ASSERT((offsetof(ModelInstanceInfo, meLodState) == sizeof(Model*)),
                              "ModelInstanceInfo::meLodState follows mpModel");
                CGS_STATIC_ASSERT((offsetof(ModelInstanceInfo, mpMatrix) == 2 * sizeof(void*)),
                              "ModelInstanceInfo::mpMatrix is the third member");
            }
        };

        // CgsModel.cpp:600 -- the buffered-submission ceiling; AddInstance
        // auto-flushes when the buffer fills.
        const s32 KI_MAX_INSTANCES_PER_COLLECTION_PASS = 100;

        // CgsModel.cpp:609 -- the std::sort ordering: by model pointer, then by
        // LOD state. (Recovered from the _Med3/_Unguarded_partition
        // instantiations, which compare +0x00 unsigned then +0x04 signed.)
        bool operator<(const ModelInstanceInfo& lrLeft, const ModelInstanceInfo& lrRight);

        // CgsModel.cpp:621 -- may these two share one instanced draw?
        bool AreCompatibleInstances(const ModelInstanceInfo& lrLeft,
                                    const ModelInstanceInfo& lrRight);

        // CgsModel.cpp:664 -- open a collection pass. Argument order/types from
        // the DWARF, confirmed store-for-store against the X360 prologue
        // (r3..r9) and against the sole caller,
        // BrnWorld::PropEntityModule::GenerateDispatchLists @0x822FB4F0, which
        // passes lu8PreZList = 255 ("no pre-Z list").
        void BeginInstanceCollection(DispatchFrame* lpDispatchFrame,
                                     const rw::math::vpu::Matrix44* lpCameraViewProjection,
                                     s32 liModelOnlyDisplayList,
                                     s32 liOpaqueList,
                                     s32 liTransparentList,
                                     u8 lu8PreZList,
                                     bool lbEnableZOnlyRenderPath);

        // CgsModel.cpp:687 -- buffer one prop submission.
        void AddInstance(Model* lpModel,
                         const rw::math::vpu::Matrix44Affine* lpMatrix,
                         Model::State leLodState);

        // CgsModel.cpp:706 -- flush the tail and close the pass.
        void EndInstanceCollection();

        // CgsModel.cpp:714 -- sort + group + draw everything buffered so far.
        void FlushInstanceCollection();
    }
}
