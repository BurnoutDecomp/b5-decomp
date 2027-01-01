#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"
// =============================================================================
#include "GameShared/Jobs/ObjectToMesh/ObjectToMeshJob.h"
// CgsDispatcherCommands.cpp  (GameShared/GameClasses/Graphics/Dispatch)
//
// The render-dispatch command family: building the packed DispatchCommand stream
// (the *AddToBin entry points), interpreting it back into GPU draw calls (the
// static *Interpret interpreters + the DispatchList::DispatchAll* walkers), and
// the SPU/PPU "object -> mesh" shared-memory helpers.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (authoritative for behaviour and
// member offsets) gated on the X360 ledger, with declaration shape from the
// DecFIGS DWARF. The full recon notes (per-store asm decode of AddToBin word1 /
// the thread-info trailer, the sort-record decode `packet = m_pBinBase +
// (record & 0xFFFFF) * 16` settled from the DispatchAllMeshesZOnly asm, the
// pass/list map) live in the renderer wave log.
//
// SERIALISED-BLOB NOTE: a DispatchBin is a packed byte stream of 16-byte
// commands plus trailing variable-length sections, and a shared-memory
// DispatchFrame is the SPU job image; the *AddToBin builders, the *Interpret
// consumers and the shared-bin frame helpers necessarily poke those streams by
// quad-word offset. That is the documented external-serialised-data exception to
// the no-raw-offset rule (AGENTS.md). Accesses into real game *objects*
// (Renderable / RenderableMesh / MaterialAssembly) go through named members.
//
// The native command header holds four words. The object command uses words 2
// and 3 for its renderable and trailer. Mesh commands use the same words for
// the mesh and shader-constant pointer array.
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"        // DispatchBin / DispatchFrame / DispatchList
#include "GameShared/GameClasses/Graphics/Dispatch/CgsOcclusionCullManager.h"
#include "GameShared/GameClasses/Graphics/Dispatch/Renderable.h"
#include "GameShared/GameClasses/Graphics/Dispatch/renderablemesh.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"      // shadow::Device (the GPU flush leaf)
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h"
#include "GameShared/GameClasses/Graphics/CgsShaderTechnique.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsTextureScopeTable.h"
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialAnimation.h"
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"            // ShaderConstantTable
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/core/stdc/util.h"                                             // rw::core::stdc::Min
#include "BrnCommonTypes.h"                                                // Vector4 / Matrix44

#include <cstring>   // memcpy

namespace CgsGraphics
{

#define CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsDispatcherCommands.cpp"
// DecFIGS CgsDispatcherCommands.cpp:1223-1250, ARTIST 0x827EE478.
bool FrustumTest(const rw::math::vpu::Matrix44& lBoxToClipSpace);

// -----------------------------------------------------------------------------
// Module dispatch state.
//
// The global ShaderConstantTable the producers drain their dirty constants from
// when stamping a DRAWRENDERABLE command; defined by the CgsShaderConstants TU
// (extern here). RECONCILE: the statics this TU previously carried
// (suDefaultExcludedMeshCount / suExcludedMeshCount / sauExcludedMeshList,
// byte_83011948/50/51) are NOT a separate "excluded mesh" list -- they are the
// table's own mu8NumUsedConstants (+1400) / mu8NumDirtyConstants (+1408) /
// mau8DirtyConstants (+1409) members (the addresses sit inside the table image
// @0x830113D0), so AddToBin now reaches them through the table by name.
// -----------------------------------------------------------------------------
extern ShaderConstantTable mShaderConstantTable;     // global; bodied by CgsShaderConstants TU

// Module occlusion-cull state (CgsDispatcherCommands.h:260/261). The manager is a
// singleton pointer; the threshold gates whether a mesh is occlusion-tested.
// DWARF: suOcclusionCullIndexCountThreshold, uint32_t. The asm compares the mesh index count
// against it with cmplw (UNSIGNED, @0x827EE5BC), so the threshold + the count are u32.
OcclusionCullManager* DrawRenderableMesh::spOcclusionCullManager = 0;
u32 DrawRenderableMesh::suOcclusionCullIndexCountThreshold = 0;

// ARTIST 83010F96, 83010F97 and 830110E0. The vector initializer at
// 82C6C6F0 (_cinit slot 0x82CD2B80) splats flt_82001CC0 (0.0f) into all four lanes.
bool DrawRenderable::sbPreZEnabled = false;
bool DrawRenderable::sbPreZAlpha = false;
CGS_STATIC_ASSERT((__alignof(rw::math::vpu::VecFloat) == 16), "ARTIST Pre-Z vector alignment");
rw::math::vpu::VecFloat DrawRenderable::sPreZNearThreshold(0.0f);

// DWARF CgsDispatcherCommands.cpp:1256 `const VecFloat K_32767`. ARTIST's start-up initializer 0x82C6C718
// (_cinit slot 0x82CD2B84) splats flt_820AD310 (32767.0f) into 0x83011230, which DrawRenderable::Interpret
// 0x827FCDA0 loads for the Z-only sort depth.
const rw::math::vpu::VecFloat K_32767(32767.0f);

u32 DrawRenderableMesh::su32MaterialShadowingAddress = ~0u;
u32 DrawRenderableMeshZOnly::su32MaterialShadowingAddress = ~0u;

namespace
{
    // ARTIST passes this file's path as a string literal (0x820D54B8, loaded after the message literal at
    // 0x827EEA58..0x827EEA60); a static const char[] hoists the file address before the message instead.
    #define CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP \
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsDispatcherCommands.cpp"

    void AssertDispatcher(bool condition, const char* expression, s32 line)
    {
        if (!condition)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(expression, CGS_ASSERT_LOCATION(CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, line));
            CgsDev::Assert::EndAssert();
        }
    }

    // The command id lives in word0's HIGH byte, not its low bits:
    // DispatchCommand::GetCommandID() == (word0 >> KU_SIZE_BITS(24)) & 0x7F, and every
    // AddToBin stamps word0 = packetLength | (id << 24) (e.g. DrawRenderable's
    // `| 0x01000000`). The six id checks in this TU had been reading `word0 & 0x7F`,
    // which is the low byte of the LENGTH -- so DispatchAllObjectToMesh asserted
    // "pCommand->GetCommandID() == DRAWRENDERABLE" on the first real world packet and
    // InterpretOcclusionQuery would have mis-routed zonly/mesh commands.
    inline u32 CommandIdOf(u32 luWord0)
    {
        return (luWord0 >> DispatchCommand::KU_SIZE_BITS) & 0x7Fu;
    }

}

// AddShaderTechniqueConstantsToDispatchBin @ 0x827F9FB8 (CgsDispatcherCommands.cpp:709).
// Reserve bin scratch for the technique's shader-constant pointers and gather them
// from the object context's constant shadow. Bodied below.
Vector4** AddShaderTechniqueConstantsToDispatchBin(DispatchBin* lpBin,
                                                   DispatchObjectContext* lpContext,
                                                   const MaterialTechnique* lpTechnique,
                                                   const MaterialAssembly* lpAssembly,
                                                   bool lbZOnly);

// =============================================================================
// CgsGraphics::SetupBuiltinInterpreters  @ 0x827FF350
// Populate the 4-slot interpreter table with the built-in command interpreters.
// Slot 2 (DRAWRENDERABLEMESH) has no standalone interpreter (meshes are drawn
// through the DispatchAllMeshes walk), so it is left NULL.
// =============================================================================
DispatchPacketInterpreter::InterpretFn*
SetupBuiltinInterpreters(DispatchPacketInterpreter::InterpretFn* lpaInterpreters)
{
    lpaInterpreters[DispatchCommand::E_CALLBACKFN]              = &CallbackFn::Interpret;
    lpaInterpreters[DispatchCommand::E_DRAWRENDERABLE]          = &DrawRenderable::Interpret;
    lpaInterpreters[DispatchCommand::E_DRAWRENDERABLEMESH]      = 0;
    lpaInterpreters[DispatchCommand::E_DRAWRENDERABLEMESHZONLY] = &DrawRenderableMeshZOnly::Interpret;
    return lpaInterpreters;
}

// DecFIGS CgsDispatcherCommands.cpp:86. Keep the null links in a relocated chain.
template<class T>
inline void CgsDispatchCommands_RelocatePointer(T*& lrpPointer, intptr_t liOffset)
{
    if (lrpPointer)
        lrpPointer = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lrpPointer) + liOffset);
}

// DecFIGS CgsDispatcherCommands.cpp:141..215. ARTIST 827FF380 places the local
// output list array at job state +0xC80, followed by the command and packet storage.
struct DispatchObjectContext_JobState
{
    static const u32 KU_MAX_OUTPUT_DISPATCH_LISTS = 26;
    static const u32 KU_MAX_MESHES_PER_RENDERABLE = 256;
    static const u32 KU_MAX_RENDERABLE_PACKET_LENGTH = 256;
    static const u32 KU_LOCAL_RENDERABLE_RESOURCE_QUADWORD_MAX = 1024;
    static const u32 KU_MAX_INPUT_KEYS = 256;
    static const int MAX_TECHNIQUES = 8;
    static const int KU_MAX_SAMPLERS = 16;

    // DWARF :155 / :161. The console shares one address space, so both are plain copies: ARTIST 0x827FF440..0x827FF454 and
    // 0x827FF634..0x827FF660, which skips an empty or in-place one.
    void TransferMemoryToLocal(void* lpLocal, const void* lpMemory, size_t luSize, u32)
    {
        std::memcpy(lpLocal, lpMemory, luSize);
    }
    void TransferLocalToMemoryAligned(void* lpMemory, const void* lpLocal, size_t luSize)
    {
        if (luSize != 0 && lpMemory != lpLocal)
        {
            std::memcpy(lpMemory, lpLocal, luSize);
        }
    }

    // DWARF CgsDispatcherCommands.cpp:183..:313. Everything after the packet is the SPU's staging area: the native job only
    // constructs it. The alignments give the offsets ARTIST's constructor clears (0x827FF3B8..0x827FF414: +0x8810, the
    // mesh's draw parameters, and +0x8960, the technique's CPU constants) and the frame size 0x9300.
    DispatchFrame lDispatchFrameLocal;
    DispatchList lInputDispatchList;
    __declspec(align(128)) SortKeyBlock lInputDispatchList_CurrentKeyBlock;
    __declspec(align(128)) Matrix44Affine mWorldMatrix;
    __declspec(align(128)) Matrix44 mViewProjectionMatrix;
    __declspec(align(128)) SortKey laInputDispatchListKeyArray[KU_MAX_INPUT_KEYS];
    __declspec(align(128)) DispatchList laOutputDispatchListArray[KU_MAX_OUTPUT_DISPATCH_LISTS];
    __declspec(align(16)) DrawRenderable lDrawRenderableCommand;
    Vector4 laPacketContents[KU_MAX_RENDERABLE_PACKET_LENGTH];
    ObjectToMeshJobInfo* lpObjectToMeshJobInfo;
    uintptr_t luOffsetToMainMemory;
    const Renderable* lpRenderableMainMemory;
    intptr_t luRenderableMainMemoryOffset;
    __declspec(align(16)) Renderable lRenderable;
    __declspec(align(128)) char lLocalRenderableResourceStorage[KU_LOCAL_RENDERABLE_RESOURCE_QUADWORD_MAX * 16];
    RenderableMesh* lapRenderableMeshPtrArray[KU_MAX_MESHES_PER_RENDERABLE];
    __declspec(align(16)) RenderableMesh lRenderableMesh;
    RenderableMesh* lpRenderableMeshMainMemory;
    const Matrix44Affine* mpWorldMatrix_MainMemory;
    const Matrix44* mpViewProjectionMatrix_MainMemory;
    const MaterialAssembly* lpMaterialAssemblyMainMemory;
    const MaterialTechnique* lpMaterialTechniqueMainMemory;
    const MaterialTechnique* lpMaterialTechniquePreZMainMemory;
    const ShaderTechnique* lpShaderTechniqueMainMemory;
    const Sampler* lpExternalSamplersMainMemory;
    __declspec(align(16)) MaterialAssembly lMaterialAssembly;
    __declspec(align(16)) MaterialTechnique* lapMaterialTechniqueArray[MAX_TECHNIQUES];
    __declspec(align(16)) MaterialTechnique lMaterialTechnique;
    __declspec(align(16)) MaterialTechnique lMaterialTechniquePreZ;
    __declspec(align(16)) ShaderTechnique lShaderTechnique;
    __declspec(align(16)) ShaderConstantsExternal lShaderConstantsVertexGlobal;
    __declspec(align(16)) ShaderConstantsExternal lShaderConstantsVertexObject;
    __declspec(align(16)) ShaderConstantsExternal lShaderConstantsPixelGlobal;
    __declspec(align(16)) ShaderConstantsExternal lShaderConstantsPixelObject;
    __declspec(align(16)) DrawRenderableDispatchThreadInfo lDrawRenderableDispatchThreadInfo;
    __declspec(align(16)) Sampler laSamplerArray[KU_MAX_SAMPLERS];
    char laSamplerArrayPadding[128];
    __declspec(align(16)) s8 lai8SamplerIndexArray[KU_MAX_SAMPLERS];
    char lai8SamplerIndexArrayPadding[128];
    __declspec(align(16)) u32 laShaderConstantIndexArray_VertexGlobal[82];
    __declspec(align(16)) u32 laShaderConstantIndexArray_VertexObject[82];
    __declspec(align(16)) u32 laShaderConstantIndexArray_PixelGlobal[82];
    __declspec(align(16)) u32 laShaderConstantIndexArray_PixelObject[82];
};

CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, lRenderableMesh) == 0x8800), "ARTIST job-state mesh copy");
CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, lShaderTechnique) == 0x88F0), "ARTIST job-state technique copy");
CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, laOutputDispatchListArray) == 0xC80),
    "ARTIST job-state output list array");
CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, lpObjectToMeshJobInfo) == 0x4390),
    "ARTIST job-state input descriptor");
CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, luOffsetToMainMemory) == 0x4394),
    "ARTIST job-state main-memory offset");

// =============================================================================
// AddShaderTechniqueConstantsToDispatchBin  @ 0x827F9FB8
// Reserve bin scratch for the technique's shader-constant pointer table and fill
// it from the object context. Block order (X360): vertex block A (@ST+28), then
// [pixel block C (@ST+80) unless z-only], vertex block B (@ST+44), then
// [pixel block D (@ST+96) unless z-only].
// =============================================================================
Vector4** AddShaderTechniqueConstantsToDispatchBin(DispatchBin* lpBin,
                                                   DispatchObjectContext* lpContext,
                                                   const MaterialTechnique* lpTechnique,
                                                   const MaterialAssembly* /*lpAssembly*/,
                                                   bool lbZOnly)
{
    const ShaderTechnique& shader = *lpTechnique->mpShaderTechnique;
    const ShaderConstantsExternal& globalVertex = shader.mExternalGlobalVertexShaderConstants;
    const ShaderConstantsExternal& objectVertex = shader.mExternalObjectVertexShaderConstants;
    const ShaderConstantsExternal& objectPixel = shader.mExternalObjectPixelShaderConstants;
    const ShaderConstantsExternal& globalPixel = shader.mExternalGlobalPixelShaderConstants;
    const bool lbIncludePixel = !lbZOnly;
    u32 count = globalVertex.GetNumConstantInstances() + objectVertex.GetNumConstantInstances();
    if (lbIncludePixel)
    {
        const u32 pixelCount = globalPixel.GetNumConstantInstances() + objectPixel.GetNumConstantInstances();
        count = pixelCount + count;
    }

    const u32 quadWords = (sizeof(Vector4*) * count + 15u) >> 4;
    Vector4** const lppScratch = static_cast<Vector4**>(lpBin->BeginAllocateMemory(quadWords));
    AssertDispatcher(lppScratch != 0, "lMemoryForShaderConstantsVoid != NULL", 796);

    Vector4** cursor = lppScratch;
    Vector4* end = reinterpret_cast<Vector4*>(lppScratch) + quadWords;
    end = objectVertex.AddToDispatchBinFromStatePointers(lpContext, end, cursor);
    if (lbIncludePixel)
        end = objectPixel.AddToDispatchBinFromStatePointers(lpContext, end, cursor);
    end = globalVertex.AddToDispatchBinFromStatePointers(lpContext, end, cursor);
    if (lbIncludePixel)
        end = globalPixel.AddToDispatchBinFromStatePointers(lpContext, end, cursor);

    lpBin->EndAllocateMemory(static_cast<u32>(end - reinterpret_cast<Vector4*>(lppScratch)));
    return lppScratch;
}

inline u32 GetDispatchBinExternalTextureStateInQuadWords(u32 luNumExternalSamplers)
{
    const u32 luIndexTableBytes = (sizeof(u32) * luNumExternalSamplers + 15) & ~15u;
    return (luIndexTableBytes + 48 * luNumExternalSamplers) / sizeof(Vector4);
}

namespace
{
    // The table slot of the world matrix (ShaderConstantTable::E_WORLD_MATRIX; the console
    // compares the technique's first object vertex constant against zero).
    const u32 KU_SHADER_CONSTANT_WORLD_MATRIX = 0;


}

// CgsDispatcherCommands.cpp:1261. A command's changed constants follow its header: a count byte, that many constant
// indices, then the pointers from the next word on. ARTIST expands it at 0x827FCEAC..0x827FCF04 and keeps no copy.
inline void ReceiveDirtyConstantsFromDispatchBinIntoContext(const Vector4* lpBinHeaderSpace, DispatchObjectContext* lpDispatchObjectContext)
{
    const u8* lpau8CountAndIndexArray = reinterpret_cast<const u8*>(lpBinHeaderSpace);
    u32 lu8NumDirtyConstants = *lpau8CountAndIndexArray;
    u16 lu16NumBytesForIndexArray = static_cast<u16>((lu8NumDirtyConstants + 1 + 3) & ~3);
    const u32* lpau32PointerArray = reinterpret_cast<const u32*>(lpau8CountAndIndexArray + lu16NumBytesForIndexArray);
    ++lpau8CountAndIndexArray;
    for (u32 luIndex = 0; luIndex < lu8NumDirtyConstants; ++luIndex)
    {
        u8 lu8DirtyConstantIndex = lpau8CountAndIndexArray[luIndex];
        lpDispatchObjectContext->mapConstantData[lu8DirtyConstantIndex] = reinterpret_cast<const Vector4*>(lpau32PointerArray[luIndex]);
    }
}

// CgsDispatcherCommands.cpp:1011. FrustumTest's mirror image: true when any corner of the box is outside. ARTIST expands
// the one call at 0x827FD088..0x827FD104 and keeps no copy.
__forceinline bool FrustumTest_AnyOutside(const Matrix44& lBoxToClipSpace)
{
    using rw::math::vpu::GetVector4_One;
    using rw::math::vpu::GetVector4_Zero;
    using rw::math::vpu::Mask4;

    Vector4 I = lBoxToClipSpace.xAxis;
    Vector4 J = lBoxToClipSpace.yAxis;
    Vector4 K = lBoxToClipSpace.zAxis;
    Vector4 T = lBoxToClipSpace.wAxis;
    const VecFloat IW = I.GetW();
    const VecFloat JW = J.GetW();
    const VecFloat KW = K.GetW();
    const VecFloat TW = T.GetW();
    const Vector4 lOffsetForMinimum = Abs(I + IW) + Abs(J + JW) + Abs(K + KW);
    const Vector4 lOffsetForMaximum = -(Abs(I - IW) + Abs(J - JW) + Abs(K - KW));
    Mask4 lvIsAnyOutsidePositive = CompLessThan(T + TW, lOffsetForMinimum);
    Mask4 lvIsAnyOutsideNegative = CompGreaterThan(T - TW, lOffsetForMaximum);
    Mask4 lvIsAnyOutside = Or(lvIsAnyOutsideNegative, lvIsAnyOutsidePositive);
    Vector4 lvAnyOutsideResult = Select(lvIsAnyOutside, GetVector4_One(), GetVector4_Zero());
    bool lbAnyOutside = lvAnyOutsideResult != GetVector4_Zero();
    return lbAnyOutside;
}
}

namespace CgsGraphics
{

// ARTIST 827EE868. Rebase the block chain and publish it for the shared-bin join.
void DispatchList::RelocateForMainMemory(uintptr_t luBinBase, uintptr_t luBinOutput,
                                        uintptr_t /*luBinMaster*/)
{
    const uintptr_t luDelta = luBinOutput - luBinBase;
    if (luDelta != 0)
    {
        for (SortKeyBlock* lpBlock = mpBlockListHead; lpBlock != 0;)
        {
            SortKeyBlock* const lpNext = lpBlock->mpNextBlock;
            CgsDispatchCommands_RelocatePointer(lpBlock->mpKeyArray, static_cast<intptr_t>(luDelta));
            CgsDispatchCommands_RelocatePointer(lpBlock->mpNextBlock, static_cast<intptr_t>(luDelta));
            lpBlock = lpNext;
        }
        CgsDispatchCommands_RelocatePointer(mpBlockListHead, static_cast<intptr_t>(luDelta));
        CgsDispatchCommands_RelocatePointer(mpBlockListTail, static_cast<intptr_t>(luDelta));
    }
    if (mpBlockListHead)
    {
        AssertDispatcher(muChainBlockCount < KU_MAX_BLOCKS_PER_CHAIN,
                         "muChainBlockCount < KU_MAX_BLOCKS_PER_CHAIN", 3165);
        mapChainBlockArray[muChainBlockCount] = mpBlockListHead;
        ++muChainBlockCount;
    }
    muCount = 0;
    mpBlockListHead = 0;
    mpBlockListTail = 0;
}
}


// ARTIST827FF380: private context/input view, bounded key-block walks, shared
// output blocks, then a final flush. r4 is the data argument; -1 is a start-index
// sentinel, not a frame number. The X360 path uses the caller's output-list array
// directly, so its conditional PS3 local-store copy is not taken.
void ObjectToMeshJob::ExecuteImplementation(ObjectToMeshJobInfo* lpData)
{
    using namespace CgsGraphics;

    if (lpData->miStartIndex == -1)
    {
        return;
    }

    DispatchObjectContext_JobState lJobState;
    DispatchObjectContext lLocalDispatchContext = *lpData->mpDispatchObjectContext;
    lLocalDispatchContext.mpJobState = &lJobState;
    lLocalDispatchContext.ResetShadowing();
    lJobState.lpObjectToMeshJobInfo = lpData;
    lJobState.luOffsetToMainMemory = 0;

    lJobState.TransferMemoryToLocal(&lJobState.lInputDispatchList, lpData->mpDispatchListInput, sizeof(DispatchList), 0);
    // The PS3 build works on lJobState.laOutputDispatchListArray here; the console writes the caller's lists (0x827FF45C).
    DispatchList* lpaLocalOutputDispatchLists = lpData->mpaDispatchListOutputArray;
    CGS_ASSERT_AT(lpData->muDispatchListOutputCount <= DispatchObjectContext_JobState::KU_MAX_OUTPUT_DISPATCH_LISTS,
        "Try increasing KU_MAX_OUTPUT_DISPATCH_LISTS", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 3021);

    lJobState.lDispatchFrameLocal.ConstructWithSharedBinMemory(lpaLocalOutputDispatchLists, lpData->muDispatchListOutputCount,
        reinterpret_cast<uintptr_t>(lpData->mpDispatchBinMasterAddress), lpData->muSharedMemoryStartAddress,
        lpData->mpSharedMemoryBlockNextFreeAtomic, lpData->muSharedMemoryBlockMax);
    lJobState.lDispatchFrameLocal.GetBin().SetMemoryCallback(&ObjectToMeshJob::SharedMemoryChangeCallback, &lJobState);
    lJobState.lDispatchFrameLocal.GetBin().Reserve(1);

    SortKeyBlock* lpCurrentKeyBlock;
    s32 liCurrentBaseIndex = 0;
    lpCurrentKeyBlock = lJobState.lInputDispatchList.GetFirstKeyBlock();
    while (lpCurrentKeyBlock != 0)
    {
        lJobState.lInputDispatchList.SetSingleKeyBlock(lpCurrentKeyBlock);
        s32 liLocalStartIndex = lpData->miStartIndex - liCurrentBaseIndex;
        s32 liLocalEndIndex = lpData->miEndIndex - liCurrentBaseIndex;
        liLocalStartIndex = rw::core::stdc::Max(liLocalStartIndex, 0);
        liLocalEndIndex = rw::core::stdc::Max(liLocalEndIndex, 0);
        liLocalEndIndex = rw::core::stdc::Min(liLocalEndIndex, static_cast<s32>(lpCurrentKeyBlock->muKeyCount));
        lJobState.lInputDispatchList.DispatchAllObjectToMesh(lpData->mpDispatchInterpreter, &lJobState.lDispatchFrameLocal,
            &lLocalDispatchContext, liLocalStartIndex, liLocalEndIndex - liLocalStartIndex);
        liCurrentBaseIndex += lpCurrentKeyBlock->muKeyCount;
        lpCurrentKeyBlock = lpCurrentKeyBlock->mpNextBlock;
    }

    lJobState.lDispatchFrameLocal.FlushBlockToSharedMemory();
    if (lpaLocalOutputDispatchLists != lpData->mpaDispatchListOutputArray)
    {
        CGS_ASSERT_AT(uintptr_t(lpData->mpaDispatchListOutputArray) % 128 == 0,
            "uintptr_t(lpData->mpaDispatchListOutputArray) % 128 == 0", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 3089);
        CGS_ASSERT_AT(uintptr_t(lJobState.laOutputDispatchListArray) % 128 == 0,
            "uintptr_t(lJobState.laOutputDispatchListArray) % 128 == 0", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 3090);
        CGS_ASSERT_AT(lpData->muDispatchListOutputCount > 0,
            "lpData->muDispatchListOutputCount > 0", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 3091);
        CGS_ASSERT_AT(*reinterpret_cast<u32*>(lJobState.laOutputDispatchListArray) != 0xcdcdcdcd,
            "*reinterpret_cast<uint32_t *>(lJobState.laOutputDispatchListArray) != 0xcdcdcdcd",
            CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 3093);
        lJobState.TransferLocalToMemoryAligned(lpData->mpaDispatchListOutputArray, lJobState.laOutputDispatchListArray,
            lpData->muDispatchListOutputCount * sizeof(DispatchList));
    }
}

namespace CgsGraphics
{

// =============================================================================
// CgsGraphics::CallbackFn::Interpret  @ 0x827E92F0
// Re-invoke the callback stored in the command. word0's command id must be
// CALLBACKFN(0); the callback is fn(custom section, GetPacketLength()).
// Word 2 is the native callback pointer.
// =============================================================================
void CallbackFn::Interpret(DispatchCommand* lpCommand, DispatchFrame* /*lpFrame*/,
                           void* /*lpUserData*/, f32 /*lfTime*/)
{
    u32* lpWords = reinterpret_cast<u32*>(lpCommand);

    AssertDispatcher(lpCommand->GetCommandID() == DispatchCommand::E_CALLBACKFN,
        "lpCommand->GetCommandID() == CALLBACKFN", 693);
    typedef void (*CallbackProc)(void*, u32);
    CallbackProc lpfnCallback = reinterpret_cast<CallbackProc>(lpWords[2]);
    lpfnCallback(lpCommand + 1, lpCommand->GetPacketLength());
}

// =============================================================================
// CgsGraphics::DrawRenderable::AddToBin  @ 0x827FA0D0
// Stamp a DRAWRENDERABLE command into the frame's bin.
//
// ASM-TRUE routing (see renderer_wave_log.md for the per-store decode; the
// previous reconstruction mis-routed the trailer bytes and mis-named the
// "excluded mesh" statics -- they are the shader-constant dirty list):
//   * lbMarkAllConstantsDirty: rebuild the table's dirty list as the identity of
//     every used constant (the every-128-submissions "send everything" refresh).
//   * word1 = opaqueList<<24 | transparentList<<16 | technique<<8 | frustumEnable.
//     (CORRECTED 2026-07-31 -- see the note in Interpret: the X360 adds liListBase to the
//     >>24 AND >>16 bytes, so those are the two LIST ids and the >>8 byte is the technique.)
//   * trailer (cmd + 16 + dirtyQw*16): the DrawRenderableDispatchThreadInfo bytes
//     [0]=zOnly [1]=preZList [2]=instanceCount [3]=preZTechnique [4]=excludeBits,
//     and the renderable's LAST mesh pointer at trailer+8.
//   * the dirty-constant block is drained into cmd+16.
// =============================================================================
bool DrawRenderable::AddToBin(const Renderable* lpRenderable, DispatchFrame* lpFrame,
                              bool lbMarkAllConstantsDirty, s8 li8OpaqueList, s8 li8TransparentList,
                              bool lbFrustumTest, u8 lu8Technique, bool lbZOnly,
                              u8 lu8PreZList, u8 lu8PreZTechnique,
                              s32 liInstanceCount, u8 lu8ExcludeMeshBits)
{
    AssertDispatcher(lpRenderable != 0, "Adding null renderable pointer to bin", 875);
    AssertDispatcher(lpFrame != 0, "Trying to use a NULL dispatch frame", 876);

    if (lbMarkAllConstantsDirty)
        mShaderConstantTable.SetAllConstantsDirty();

    const u16 lu16NumQwForDirtyHeaders = mShaderConstantTable.GetNumQWForDirtyHeaders();
    const u32 luNumQwForDispatchThreadInfo = (sizeof(DrawRenderableDispatchThreadInfo) + 15) / 16;
    const u32 luNumConstantsRequired = lu16NumQwForDirtyHeaders + luNumQwForDispatchThreadInfo;
    DrawRenderable* lpCmd = static_cast<DrawRenderable*>(
        lpFrame->GetBin().AllocateCommand(luNumConstantsRequired + 16));
    AssertDispatcher(lpCmd != 0, "lpCmd", 899);

    __dcbz128(128, lpCmd);
    Vector4* const lpAllocatedHeaderSpace = reinterpret_cast<Vector4*>(lpCmd + 1);
    DrawRenderableDispatchThreadInfo* const trailer =
        reinterpret_cast<DrawRenderableDispatchThreadInfo*>(lpAllocatedHeaderSpace + lu16NumQwForDirtyHeaders);
    trailer->mbRenderZOnly = lbZOnly;
    trailer->mu8PreZTechniqueIndex = lu8PreZTechnique;
    trailer->mu8PreZList = lu8PreZList;
    trailer->mi8InstanceCount = static_cast<s8>(liInstanceCount);
    trailer->mu8ExcludeMeshBits = lu8ExcludeMeshBits;
    trailer->mpLastRenderableMesh = lpRenderable->mppMeshes[lpRenderable->mu16NumMeshes - 1];

    mShaderConstantTable.AddDirtyConstantsToDispatchBin(lpAllocatedHeaderSpace);
    lpCmd->SetupCommandWord(E_DRAWRENDERABLE, luNumConstantsRequired);
    lpCmd->GetCustomSection()[1] = reinterpret_cast<u32>(lpRenderable);
    lpCmd->GetCustomSection()[2] = reinterpret_cast<u32>(trailer);
    const u32 luLists = (static_cast<u32>(li8OpaqueList) << 8) | static_cast<u32>(li8TransparentList);
    lpCmd->GetCustomSection()[0] = (((luLists << 8) | lu8Technique) << 8) | lbFrustumTest;
    return true;
}

// CgsGraphics::DrawRenderable::Interpret @ 0x827FCDA0, CgsDispatcherCommands.cpp:1291: one object command becomes one
// command per visible mesh, and one more in the pre-Z list for the opaque ones.
void DrawRenderable::Interpret(DispatchCommand* lpCommandParam, DispatchFrame* lpMeshOnlyDispatchFrame,
                               void* lpDispatchObjectContextVoid, f32)
{
    const DispatchCommand* lpCommand = lpCommandParam;
    CGS_ASSERT_AT(lpCommand, "lpCommand", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1298);
    CGS_ASSERT_AT(lpMeshOnlyDispatchFrame, "lpMeshOnlyDispatchFrame", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1299);
    CGS_ASSERT_AT(lpDispatchObjectContextVoid, "lpDispatchObjectContextVoid", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1300);

    DispatchObjectContext* const lpDispatchObjectContext = static_cast<DispatchObjectContext*>(lpDispatchObjectContextVoid);
    DispatchObjectContext_JobState* const lpJobState = lpDispatchObjectContext->mpJobState;
    (void)lpJobState;   // read by the SPU copy only
    const DrawRenderable* lpCmd = static_cast<const DrawRenderable*>(lpCommand);
    CGS_ASSERT_AT(lpCommand->GetCommandID() == E_DRAWRENDERABLE,
        "lpCommand->GetCommandID() == DRAWRENDERABLE", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1339);

    const DrawRenderableDispatchThreadInfo* lpDrawRenderableInfo =
        reinterpret_cast<const DrawRenderableDispatchThreadInfo*>(lpCmd->GetCustomSection()[2]);
    const Renderable* lpRenderable = reinterpret_cast<const Renderable*>(lpCmd->GetCustomSection()[1]);
    CGS_ASSERT_AT(lpRenderable, "lpRenderable", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1356);

    // DWARF :1361..:1365. The extent of the streamed renderable, up to its last mesh (the reason the trailer carries that
    // pointer), decides whether the SPU copies it whole. Neither console build has code left for these, so the exact
    // expressions are not attested.
    uintptr_t luRenderableResourceStart = reinterpret_cast<uintptr_t>(lpRenderable);
    uintptr_t luRenderableResourceEnd = reinterpret_cast<uintptr_t>(lpDrawRenderableInfo->mpLastRenderableMesh + 1);
    size_t luRenderableResourceSize = luRenderableResourceEnd - luRenderableResourceStart;
    bool lbRenderableResourceFitsLocally =
        luRenderableResourceSize <= DispatchObjectContext_JobState::KU_LOCAL_RENDERABLE_RESOURCE_QUADWORD_MAX * sizeof(Vector4);
    (void)lbRenderableResourceFitsLocally;

    const u32 luPackedData = lpCmd->GetCustomSection()[0];
    u8 lu8OpaqueList = static_cast<u8>(luPackedData >> 24);
    u8 lu8TransparentList = static_cast<u8>(luPackedData >> 16);
    const u8 lu8TechniqueIndex = static_cast<u8>(luPackedData >> 8);
    u8 lbFrustumTest = static_cast<u8>(luPackedData);
    lu8OpaqueList = static_cast<u8>(lu8OpaqueList + lpDispatchObjectContext->muDispatchListRelativeOffset);
    lu8TransparentList = static_cast<u8>(lu8TransparentList + lpDispatchObjectContext->muDispatchListRelativeOffset);

    const Vector4* lpBinData = reinterpret_cast<const Vector4*>(lpCommand + 1);
    ReceiveDirtyConstantsFromDispatchBinIntoContext(lpBinData, lpDispatchObjectContext);

    DispatchBin* lpDispatchBin = &lpMeshOnlyDispatchFrame->GetBin();
    const Matrix44Affine* lpWorldMatrix = reinterpret_cast<const Matrix44Affine*>(lpDispatchObjectContext->mapConstantData[0]);
    const Matrix44* lpViewProjectionMatrix = reinterpret_cast<const Matrix44*>(lpDispatchObjectContext->mapConstantData[3]);
    CGS_ASSERT_AT(lpWorldMatrix != 0, "lpWorldMatrix != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1427);
    CGS_ASSERT_AT(lpViewProjectionMatrix != 0, "lpViewProjectionMatrix != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1428);

    Matrix44 lWorldViewProjectionMatrix;
    lWorldViewProjectionMatrix = Mult(*lpWorldMatrix, *lpViewProjectionMatrix);
    const u32 luNumMeshes = lpRenderable->mu16NumMeshes;
    const u32 KI_RENDERABLE_FRUSTUM_TEST_THRESHOLD = 3;
    if (lbFrustumTest && luNumMeshes >= KI_RENDERABLE_FRUSTUM_TEST_THRESHOLD)
    {
        // An object whose sphere is wholly inside needs no test per mesh.
        Vector4 lSphereCentre = Vector4(lpRenderable->mBoundingSphere.GetVector3(), rw::math::vpu::GetVecFloat_One());
        VecFloat lSphereRadius = lpRenderable->mBoundingSphere.GetPlus();
        Matrix44 lBoxToClipSpace = lWorldViewProjectionMatrix;
        lBoxToClipSpace.xAxis *= lSphereRadius;
        lBoxToClipSpace.yAxis *= lSphereRadius;
        lBoxToClipSpace.zAxis *= lSphereRadius;
        lBoxToClipSpace.SetW(lSphereCentre * lWorldViewProjectionMatrix);
        if (!FrustumTest_AnyOutside(lBoxToClipSpace))
        {
            lbFrustumTest = false;
        }
    }

    u32 lu32MeshId;
    // ARTIST's depth and pre-Z reads take the centre row of this matrix even when no box was tested.
    Matrix44 lBoxToClipSpace;
    for (lu32MeshId = 0; lu32MeshId < luNumMeshes; ++lu32MeshId)
    {
        RenderableMesh* lpRenderableMesh = lpRenderable->mppMeshes[lu32MeshId];
        if (lpRenderableMesh->mu8Flags & lpDrawRenderableInfo->mu8ExcludeMeshBits)
        {
            continue;
        }
        if (lbFrustumTest)
        {
            lpRenderableMesh->mPackedBoundingBox.MultiplyByMatrix(lWorldViewProjectionMatrix, lBoxToClipSpace);
            if (FrustumTest(lBoxToClipSpace))
            {
                continue;
            }
        }

        const MaterialAssembly* lpMaterialAssembly = lpRenderableMesh->mpMaterialAssembly;
        s32 liTechniqueCount = lpRenderableMesh->GetNumVertexDescriptors();
        s32 liMaxTechniqueIndex = liTechniqueCount - 1;
        s32 liTechniqueIndex = rw::core::stdc::Min(liMaxTechniqueIndex, static_cast<s32>(lu8TechniqueIndex));
        CGS_ASSERT_AT(lpRenderableMesh->GetNumVertexDescriptors() == lpMaterialAssembly->GetLength(),
            "lpRenderableMesh->GetNumVertexDescriptors() == lpMaterialAssembly->GetLength()",
            CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1563);
        MaterialTechnique* lpMaterialTechnique = lpMaterialAssembly->GetMaterial(liTechniqueIndex);

        u32 luListToUse = lpMaterialTechnique->IsTranslucent() ? lu8TransparentList : lu8OpaqueList;
        DispatchList* lpDispatchList = lpMeshOnlyDispatchFrame->GetList(luListToUse);
        const u32 KU_MAX_QUADWORDS_PER_MESH = 256;
        lpDispatchList->ReserveKey();
        lpDispatchBin->Reserve(KU_MAX_QUADWORDS_PER_MESH);
        lpDispatchBin->BeginPacket();

        bool lbSuccess;
        if (lpDrawRenderableInfo->mbRenderZOnly)
        {
            lbSuccess = DrawRenderableMeshZOnly::AddToBin(lpRenderableMesh, lpDispatchBin, lpDispatchObjectContext,
                static_cast<u8>(liTechniqueIndex), lpDrawRenderableInfo->mi8InstanceCount, lpDrawRenderableInfo);
        }
        else
        {
            lbSuccess = DrawRenderableMesh::AddToBin(lpRenderableMesh, lpDispatchBin, lpDispatchObjectContext,
                static_cast<u8>(liTechniqueIndex), lpDrawRenderableInfo->mi8InstanceCount, lpDrawRenderableInfo);
        }
        DispatchPacket* lpPacketStart = lpDispatchBin->EndPacket();
        CGS_ASSERT_STREAM_AT(lbSuccess && lpPacketStart,
            "Failed to add mesh to dispatch bin. Mesh=" << lpRenderableMesh
                << (lpDrawRenderableInfo->mbRenderZOnly ? " zonly" : " ") << " technique=" << liTechniqueIndex,
            CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1647);

        u64 lu64FragmentHash = lpMaterialTechnique->mu16PixelProgramHash12 & 0xFFF;
        u64 lu64VertexHash = lpMaterialTechnique->mu16VertexProgramHash12 & 0xFFF;
        u64 lu64MaterialHash = lpMaterialTechnique->mu16MaterialHash16;
        u64 luShaderTechniquePriority = lpMaterialTechnique->mu16Flags2 & 7;
        SortKey lKey;
        if (lpDrawRenderableInfo->mbRenderZOnly)
        {
            const Vector4& lCentrePos = lBoxToClipSpace.GetRow(3);
            u64 lu64AlphaTestHash = lpMaterialTechnique->IsAlphaTested() ? 1ull : 0ull;
            s32 liDepth = rw::math::fpu::Clamp<int>(static_cast<s32>(static_cast<f32>(lCentrePos.GetZ() * K_32767)), 0, 32767);
            u64 lu64DepthHash = liDepth;
            if (lu64AlphaTestHash == 1)
            {
                lKey.mu64Whole = ((lu64AlphaTestHash & 0x1) << 43)
                               | (((lu64FragmentHash >> 4) & 0xFFF) << 31)
                               | ((lu64MaterialHash & 0xFFFF) << 15)
                               | (lu64DepthHash & 0x7FFF);
            }
            else
            {
                lKey.mu64Whole = ((lu64AlphaTestHash & 0x1) << 43)
                               | ((lu64FragmentHash & 0xFFF) << 31)
                               | ((lu64DepthHash & 0x7FFF) << 16)
                               | (lu64MaterialHash & 0xFFFF);
            }
        }
        else
        {
            lKey.mu64Whole = (lu64FragmentHash << 28)
                           | (lu64MaterialHash << 12)
                           | lu64VertexHash;
            lKey.mu64Whole >>= 3;
            lKey.mu64Whole |= luShaderTechniquePriority << 41;
        }
        lpDispatchList->Submit(lKey.mu64Whole, lpPacketStart);

        if (lpDispatchObjectContext->mbPreZEnabled && lpDrawRenderableInfo->mu8PreZList != 0xFF
            && !lpMaterialTechnique->IsTranslucent()
            && (!lpMaterialTechnique->IsAlphaTested() || lpDispatchObjectContext->mbPreZAlpha))
        {
            s32 liPreZTechniqueIndex = rw::core::stdc::Min(liMaxTechniqueIndex, static_cast<s32>(lpDrawRenderableInfo->mu8PreZTechniqueIndex));
            const Vector4& lCentrePos = lBoxToClipSpace.GetRow(3);
            if (lCentrePos.GetW() > lpDispatchObjectContext->mvfPreZNearThreshold)
            {
                continue;
            }

            MaterialTechnique* lpPreZMaterialTechnique = lpMaterialAssembly->GetMaterial(liPreZTechniqueIndex);
            u32 luListToUse = lpDrawRenderableInfo->mu8PreZList;
            luListToUse += lpDispatchObjectContext->muDispatchListRelativeOffset;
            DispatchList* lpDispatchList = lpMeshOnlyDispatchFrame->GetList(luListToUse);
            lpDispatchList->ReserveKey();
            lpDispatchBin->Reserve(KU_MAX_QUADWORDS_PER_MESH);
            lpDispatchBin->BeginPacket();
            CGS_ASSERT_AT(!lpDrawRenderableInfo->mbRenderZOnly,
                "Why would you ever want to do a preZ pass for Z only rendering?!", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1751);
            lbSuccess = DrawRenderableMeshZOnly::AddToBin(lpRenderableMesh, lpDispatchBin, lpDispatchObjectContext,
                static_cast<u8>(liPreZTechniqueIndex), lpDrawRenderableInfo->mi8InstanceCount, lpDrawRenderableInfo);
            DispatchPacket* lpPreZPacketStart = lpDispatchBin->EndPacket();
            // The original tests the colour packet here (ARTIST 0x827FD714 compares r23, the first EndPacket result).
            CGS_ASSERT_STREAM_AT(lbSuccess && lpPacketStart,
                "Failed to add mesh to dispatch bin. Mesh=" << lpRenderableMesh << " (pre-z) technique=" << liPreZTechniqueIndex,
                CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 1765);

            u64 lu64FragmentHash = lpPreZMaterialTechnique->mu16PixelProgramHash12 & 0xFFF;
            u64 lu64VertexHash = lpPreZMaterialTechnique->mu16VertexProgramHash12 & 0xFFF;
            u64 lu64MaterialHash = lpPreZMaterialTechnique->mu16MaterialHash16 & 0xFFF;
            SortKey lPreZKey;
            lPreZKey.mu64Whole = (lu64FragmentHash << 24) | (lu64MaterialHash << 12) | lu64VertexHash;
            lpDispatchList->Submit(lPreZKey.mu64Whole, lpPreZPacketStart);
        }
    }
}

// ARTIST 827FA2A0 and 827FA4B0.
bool DrawRenderableMesh::AddToBin(const RenderableMesh* lpMesh, DispatchBin* lpBin,
    DispatchObjectContext* lpDispatchObjectContext, u8 lu8TechniqueIndex, u8 lu8InstanceCount,
    const DrawRenderableDispatchThreadInfo*)
{
    AssertDispatcher(lpMesh != 0, "Adding null mesh pointer to bin", 1835);
    AssertDispatcher(lpBin != 0, "Trying to fill null bin", 1836);
    AssertDispatcher(lpMesh->mpMaterialAssembly != 0, "lpMesh->mpMaterialAssembly", 1837);
    CGS_ASSERT_AT(lu8TechniqueIndex < lpMesh->mpMaterialAssembly->GetLength(),
        "lu8TechniqueIndex < lpMesh->mpMaterialAssembly->GetLength()",
            CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, 1838);
    const MaterialTechnique* lpMaterialTechnique = lpMesh->mpMaterialAssembly->GetMaterial(lu8TechniqueIndex);
    AssertDispatcher(lpMaterialTechnique != 0, "Null material technique on mesh", 1843);

    Vector4** lpMemoryForShaderConstantPointers = AddShaderTechniqueConstantsToDispatchBin(
        lpBin, lpDispatchObjectContext, lpMaterialTechnique, lpMesh->mpMaterialAssembly, false);
    AssertDispatcher(lpMemoryForShaderConstantPointers != 0,
        "lpMemoryForShaderConstantPointers != NULL", 1854);

    const u32 lNumExternalSamplers = lpMaterialTechnique->mi8NumExternalSamplers;
    const u32 luSizeOfExternalTextureStateQuadWords =
        GetDispatchBinExternalTextureStateInQuadWords(lNumExternalSamplers);
    DrawRenderableMesh* lpCmd = static_cast<DrawRenderableMesh*>(lpBin->AllocateCommand(luSizeOfExternalTextureStateQuadWords));
    AssertDispatcher(lpCmd != 0, "lpCmd != NULL", 1860);
    lpCmd->SetupCommandWord(E_DRAWRENDERABLEMESH, luSizeOfExternalTextureStateQuadWords);
    AssertDispatcher(lpMemoryForShaderConstantPointers != 0,
        "lpMemoryForShaderConstantPointers != NULL", 2028);
    const u32 lu32TechniqueAndInstanceCount = (static_cast<u32>(lu8InstanceCount) << 8) | lu8TechniqueIndex;
    lpCmd->GetCustomSection()[1] = reinterpret_cast<u32>(lpMesh);
    lpCmd->GetCustomSection()[2] = reinterpret_cast<u32>(lpMemoryForShaderConstantPointers);
    lpCmd->GetCustomSection()[0] = lu32TechniqueAndInstanceCount;
    return true;
}

// CgsDispatcherCommands.cpp:2123. ARTIST expands the one call, 0x827F2A2C..0x827F2A8C in DispatchAllMeshes, and keeps no copy.
__forceinline void DrawRenderableMesh::Prefetch(DispatchCommand* lpCommand1, DispatchCommand* lpCommand2)
{
    CGS_ASSERT_AT(lpCommand1->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESH,
        "lpCommand1->GetCommandID() == DRAWRENDERABLEMESH", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2125);
    CGS_ASSERT_AT(lpCommand2->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESH,
        "lpCommand2->GetCommandID() == DRAWRENDERABLEMESH", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2126);

    DrawRenderableMesh* lpCmd1 = static_cast<DrawRenderableMesh*>(lpCommand1);
    DrawRenderableMesh* lpCmd2 = static_cast<DrawRenderableMesh*>(lpCommand2);
    // CgsDispatcherCommands.cpp:2130 / :2133 / :2134 each hold their own luAddress.
    {
        uintptr_t luAddress = reinterpret_cast<uintptr_t>(lpCmd2);
        __dcbt(0, reinterpret_cast<const void*>(luAddress));
    }
    const RenderableMesh* lpMesh = reinterpret_cast<const RenderableMesh*>(lpCmd1->GetCustomSection()[1]);
    {
        uintptr_t luAddress = reinterpret_cast<uintptr_t>(lpMesh);
        __dcbt(0, reinterpret_cast<const void*>(luAddress));
    }
    {
        uintptr_t luAddress = reinterpret_cast<uintptr_t>(lpMesh);
        __dcbt(128, reinterpret_cast<const void*>(luAddress));
    }
}

// =============================================================================
// CgsGraphics::DrawRenderableMesh::InterpretOcclusionQuery
// The occlusion-query pass's mesh interpreter (DispatchList::DispatchAllMeshOcclusionQueries).
// An instanced mesh, or one under the index-count threshold, is accepted as visible without a
// query. Otherwise the mesh's world matrix -- the first object vertex constant of its
// technique, which the assert pins to the table's world-matrix slot -- is multiplied by the
// occlusion manager's view-projection, and the mesh's packed box is rendered as the occludee.
// =============================================================================
void DrawRenderableMesh::InterpretOcclusionQuery(DispatchCommand* lpCommand, f32 /*lfTime*/)
{
    u32* lpWords = reinterpret_cast<u32*>(lpCommand);
    u32  luCommandId = CommandIdOf(lpWords[0]);
    CGS_ASSERT_AT(luCommandId == DispatchCommand::E_DRAWRENDERABLEMESH
                   || luCommandId == DispatchCommand::E_DRAWRENDERABLEMESHZONLY,
               "pCommand->GetCommandID() == DRAWRENDERABLEMESH || "
               "pCommand->GetCommandID() == DRAWRENDERABLEMESHZONLY", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2085);

    const RenderableMesh* lpMesh =
        reinterpret_cast<const RenderableMesh*>(lpWords[2]);
    Vector4** lpapShaderConstantExternalPointers = reinterpret_cast<Vector4**>(lpWords[3]);

    if (lpMesh->mu8InstanceCount == 0
        && lpMesh->mDrawIndexedParameters.GetIndexCount() >= suOcclusionCullIndexCountThreshold)
    {
        // The command's technique, clamped to the last technique the mesh and its assembly share (DecFIGS
        // CgsDispatcherCommands.cpp:2099..:2109).
        const MaterialAssembly* lpAssembly = lpMesh->mpMaterialAssembly;
        const s32 liMaxTechniqueIndex = rw::core::stdc::Min(static_cast<s32>(lpMesh->mu8NumVertexDescriptors), static_cast<s32>(lpAssembly->GetLength())) - 1;
        const s32 liTechniqueIndex = rw::core::stdc::Min(liMaxTechniqueIndex, static_cast<s32>(lpWords[1]));
        const MaterialTechnique* lpMaterial = lpAssembly->GetMaterial(static_cast<u32>(liTechniqueIndex));
        CGS_ASSERT_AT(lpMaterial, "lpMaterial", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2102);
        CGS_ASSERT_AT(lpMaterial->mpShaderTechnique->mExternalObjectVertexShaderConstants.mppaConstantsInstanceData[0]
                          == KU_SHADER_CONSTANT_WORLD_MATRIX,
                   "lpMaterial->GetShaderTechnique()->GetExternalObjectVertexShaderConstants()"
                   ".mppaConstantsInstanceData[0] == ShaderConstantTable::E_WORLD_MATRIX", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2103);

        const rw::math::vpu::Matrix44* lpWorldMatrix =
            reinterpret_cast<const rw::math::vpu::Matrix44*>(lpapShaderConstantExternalPointers[0]);
        rw::math::vpu::Matrix44 lWorldViewProjectionMatrix = *lpWorldMatrix * spOcclusionCullManager->GetViewProjectionMatrix();
        rw::math::vpu::Matrix44 lBoxMatrix;
        lpMesh->mPackedBoundingBox.ToMatrix(lBoxMatrix);
        spOcclusionCullManager->RenderOccludeeBoundingBox(&lWorldViewProjectionMatrix, lBoxMatrix);
    }
    else
    {
        spOcclusionCullManager->TrivialAcceptOccludeeBoundingBox();
    }
}

// =============================================================================
// CgsGraphics::DispatchList::DispatchAllMeshes  @ 0x827F2718
//
// CgsDispatcherCommands.cpp:2142. Walks the sorted records and draws every DRAWRENDERABLEMESH command. A new material
// technique binds its states, programs, global and internal constants, CPU shader and samplers; every mesh binds its
// object constants, descriptor and buffers.
// =============================================================================
s32 DispatchList::DispatchAllMeshes(const DispatchPacketInterpreter* pInterpreter,
                                    void* lpContext,
                                    s32 liStartIndex, s32 liNumToDispatch)
{
    DrawRenderableMesh::SetMaterialShadowingAddress(~0u);
    DrawRenderableMeshZOnly::SetMaterialShadowingAddress(~0u);
    shadow::Device::ResetShadowingForShaders();

    s32 liEndIndex = muCount;
    if (liNumToDispatch >= 0)
    {
        liEndIndex = CgsNumeric::Min(liStartIndex + liNumToDispatch, static_cast<s32>(muCount));
    }

    f32 lfTime = pInterpreter->GetTime();

    u32 luCurrent = liStartIndex;
    while (luCurrent < static_cast<u32>(liEndIndex))
    {
        if (luCurrent + 2 < static_cast<u32>(liEndIndex))
        {
            DrawRenderableMesh::Prefetch(GetCommandFromIndex_Sorted(luCurrent + 1), GetCommandFromIndex_Sorted(luCurrent + 2));
        }

        DispatchCommand* lpCommand = GetCommandFromIndex_Sorted(luCurrent++);
        CGS_ASSERT_AT(lpCommand->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESH,
            "lpCommand->GetCommandID() == DRAWRENDERABLEMESH", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2176);
        CGS_ASSERT_AT(lpCommand->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESH,
            "lpCommand->GetCommandID() == DRAWRENDERABLEMESH", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2184);

        DrawRenderableMesh* lpCmd = static_cast<DrawRenderableMesh*>(lpCommand);
        const RenderableMesh* lpMesh = reinterpret_cast<const RenderableMesh*>(lpCmd->GetCustomSection()[1]);
        const MaterialAssembly* lpMaterialAssembly = lpMesh->mpMaterialAssembly;
        Vector4* lpCmdV = reinterpret_cast<Vector4*>(lpCmd); // CgsDispatcherCommands.cpp:2189, not read in ARTIST

        u32 lu32TechniqueAndInstanceCount = lpCmd->GetCustomSection()[0];
        u32 luTechniqueIndexRequested = lu32TechniqueAndInstanceCount & 0xFF;
        u8 lu8InstanceCount = static_cast<u8>(lu32TechniqueAndInstanceCount >> 8);

        CGS_ASSERT_STREAM_AT(lpMesh->GetNumVertexDescriptors() == lpMaterialAssembly->GetLength(),
            "lpMesh->GetNumVertexDescriptors() == lpMaterialAssembly->GetLength()\n  lpMesh=" << reinterpret_cast<u32>(lpMesh)
                << "  GetNumVertexDescriptors()=" << lpMesh->GetNumVertexDescriptors()
                << "  GetLength()=" << static_cast<u32>(lpMaterialAssembly->GetLength())
                << "\nTHIS ASSERT IS WANTED DEAD OR ALIVE. Please keep in debugger and report to graphics programmers.\n",
            CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2200);

        s32 liMaxTechniqueIndex = lpMesh->GetNumVertexDescriptors() - 1;
        s32 liTechniqueIndex = CgsNumeric::Min(liMaxTechniqueIndex, static_cast<s32>(luTechniqueIndexRequested));

        MaterialTechnique* lpMaterial = lpMaterialAssembly->GetMaterial(liTechniqueIndex);
        CGS_ASSERT_AT(lpMaterial, "lpMaterial", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2207);

        bool lbSubmitMaterialScope = DrawRenderableMesh::su32MaterialShadowingAddress != reinterpret_cast<u32>(lpMaterial);

        const ShaderConstantsExternal* lpVertexShaderConstantsExternalObject = &lpMaterial->GetShaderTechnique()->GetExternalObjectVertexShaderConstants();
        const ShaderConstantsExternal* lpPixelShaderConstantsExternalObject = &lpMaterial->GetShaderTechnique()->GetExternalObjectPixelShaderConstants();
        const ShaderConstantsExternal* lpVertexShaderConstantsExternalGlobal = &lpMaterial->GetShaderTechnique()->GetExternalGlobalVertexShaderConstants();
        const ShaderConstantsExternal* lpPixelShaderConstantsExternalGlobal = &lpMaterial->GetShaderTechnique()->GetExternalGlobalPixelShaderConstants();

        // The constant pointers follow each other: object vertex, object pixel, global vertex, global pixel.
        Vector4** lpapShaderConstantExternalPointers = reinterpret_cast<Vector4**>(lpCmd->GetCustomSection()[2]);
        Vector4** const lpapShaderConstantVertexExternalObjectPointers = lpapShaderConstantExternalPointers;
        lpapShaderConstantExternalPointers += lpVertexShaderConstantsExternalObject->GetNumConstantInstances();
        Vector4** const lpapShaderConstantPixelExternalObjectPointers = lpapShaderConstantExternalPointers;
        lpapShaderConstantExternalPointers += lpPixelShaderConstantsExternalObject->GetNumConstantInstances();

        bool lbForceVertexShaderConstants = false;
        bool lbForcePixelShaderConstants = false;

        if (lbSubmitMaterialScope)
        {
            DrawRenderableMesh::SetMaterialShadowingAddress(reinterpret_cast<u32>(lpMaterial));

            Vector4** const lpapShaderConstantVertexExternalGlobalPointers = lpapShaderConstantExternalPointers;
            lpapShaderConstantExternalPointers += lpVertexShaderConstantsExternalGlobal->GetNumConstantInstances();
            Vector4** const lpapShaderConstantPixelExternalGlobalPointers = lpapShaderConstantExternalPointers;

            const renderengine::ProgramBuffer* pVertexProgramBuffer = lpMaterial->GetShaderTechnique()->GetVertexProgramBuffer();
            const renderengine::ProgramBuffer* pPixelProgramBuffer = lpMaterial->GetShaderTechnique()->GetPixelProgramBuffer();
            CGS_ASSERT_AT(pVertexProgramBuffer, "pVertexProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2257);
            CGS_ASSERT_AT(pPixelProgramBuffer, "pPixelProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2258);

            const renderengine::BlendState* lpBlendState = lpMaterial->GetBlendState();
            const renderengine::DepthStencilState* lpDepthStencilState = lpMaterial->GetDepthStencilState();
            const renderengine::RasterizerState* lpRasterizerState = lpMaterial->GetRasterizerState();
            CGS_ASSERT_AT(lpDepthStencilState != 0, "lpDepthStencilState != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2268);
            CGS_ASSERT_AT(lpBlendState != 0, "lpBlendState != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2269);
            CGS_ASSERT_AT(lpRasterizerState != 0, "lpRasterizerState != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2270);
            shadow::Device::SetState(lpDepthStencilState);
            shadow::Device::SetState(lpBlendState);
            shadow::Device::SetState(lpRasterizerState);

            CGS_ASSERT_AT(pVertexProgramBuffer, "pVertexProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2281);
            if (shadow::Device::SetVertexProgram(reinterpret_cast<const renderengine::ProgramBufferData*>(pVertexProgramBuffer)))
            {
                lbForceVertexShaderConstants = true;
                lpVertexShaderConstantsExternalGlobal->DispatchVertexShaderConstants(
                    lpapShaderConstantVertexExternalGlobalPointers, true, pVertexProgramBuffer);
            }

            if (lpMaterial->GetNumVertexShaderConstants() != 0)
            {
                const ShaderConstantsInternal* lpVertexShaderConstantsInternal = lpMaterialAssembly->GetVertexShaderConstants();
                lpVertexShaderConstantsInternal->DispatchVertexShaderConstants(lpMaterial->GetNumVertexShaderConstants(),
                    lpMaterial->GetVertexShaderConstantsHandles(), lbForceVertexShaderConstants, pVertexProgramBuffer);
            }

            const ShaderConstantsCPU* lpVertexShaderConstantsCPU = lpMaterialAssembly->GetCPUParameters();
            if (lpVertexShaderConstantsCPU != 0)
            {
                lpVertexShaderConstantsCPU->Dispatch(lfTime, lpMaterialAssembly, lpMaterial);
            }

            CGS_ASSERT_AT(pPixelProgramBuffer, "pPixelProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2306);
            if (shadow::Device::SetPixelProgram(reinterpret_cast<const renderengine::ProgramBufferData*>(pPixelProgramBuffer)))
            {
                lbForcePixelShaderConstants = true;
                if (lpPixelShaderConstantsExternalGlobal->GetNumConstantInstances() > 0)
                {
                    lpPixelShaderConstantsExternalGlobal->DispatchPixelShaderConstants(
                        lpapShaderConstantPixelExternalGlobalPointers, true, pPixelProgramBuffer);
                }
            }

            if (lpMaterial->GetNumPixelShaderConstants() != 0)
            {
                const ShaderConstantsInternal* lpPixelShaderConstantsInternal = lpMaterialAssembly->GetPixelShaderConstants();
                lpPixelShaderConstantsInternal->DispatchPixelShaderConstants(lpMaterial->GetNumPixelShaderConstants(),
                    lpMaterial->GetPixelShaderConstantsHandles(), lbForcePixelShaderConstants, pPixelProgramBuffer);
            }

            Sampler* lpaInternalSamplers = lpMaterialAssembly->GetSamplers();
            s8 luSampler;   // DWARF :2328, beside the samplers; the PS3 sets it on :2329
            for (luSampler = 0; luSampler < lpMaterial->GetNumInternalSamplers(); ++luSampler)
            {
                s8 luSamplerIndex = lpMaterial->GetSamplers()[luSampler];
                CGS_ASSERT_AT(lpaInternalSamplers[luSamplerIndex].scope == E_TEXTURE_SCOPE_MATERIAL,
                    "lpaInternalSamplers[luSamplerIndex].scope == CgsGraphics::E_TEXTURE_SCOPE_MATERIAL",
                    CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2332);
                renderengine::TextureState* lpState = lpaInternalSamplers[luSamplerIndex].state;
                CGS_ASSERT_AT(lpState, "lpState", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2334);
                CGS_ASSERT_AT(lpState->NativeGetTexture() != 0, "lpState->NativeGetTexture() != NULL",
                    CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2335);
                CGS_ASSERT_AT(*reinterpret_cast<s32*>(lpState->NativeGetTexture()) != -1,
                    "*reinterpret_cast<int32_t *>(lpState->NativeGetTexture()) != -1",
                    CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2336);
                shadow::Device::SetState(lpState, lpaInternalSamplers[luSamplerIndex].channel);
            }
        }

        lpVertexShaderConstantsExternalObject->DispatchVertexShaderConstants(lpapShaderConstantVertexExternalObjectPointers,
            lbForceVertexShaderConstants, reinterpret_cast<const renderengine::ProgramBuffer*>(shadow::Device::m_Shadow.m_pVertexProgramBuffer));
        if (lpPixelShaderConstantsExternalObject->GetNumConstantInstances() > 0)
        {
            lpPixelShaderConstantsExternalObject->DispatchPixelShaderConstants(lpapShaderConstantPixelExternalObjectPointers,
                lbForcePixelShaderConstants, reinterpret_cast<const renderengine::ProgramBuffer*>(shadow::Device::m_Shadow.m_pPixelProgramBuffer));
        }

        shadow::Device::SetVertexDescriptor(lpMesh->GetVertexDescriptor(liTechniqueIndex));
        shadow::Device::SetMeshBuffers(lpMesh);

        CGS_ASSERT_AT(DrawRenderableMesh::spOcclusionCullManager, "DrawRenderableMesh::spOcclusionCullManager",
            CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2388);
        const bool lbOcclusionModeRender = DrawRenderableMesh::spOcclusionCullManager->GetOcclusionMode() == OcclusionCullManager::OCCLUSIONMODE_RENDER;
        if (lbOcclusionModeRender)
        {
            DrawRenderableMesh::spOcclusionCullManager->BeginMeshConditionalRender();
        }

        if (lpMaterial->IsInstanced())
        {
            shadow::Device::DrawInstancedIndexedPrimitive_Custom(const_cast<DrawIndexedParameters&>(lpMesh->mDrawIndexedParameters),
                lu8InstanceCount, lpMesh->mu8InstanceCount);
        }
        else
        {
            shadow::Device::FlushVertexProgramState();
            shadow::Device::DrawIndexedMultipleStreams_Custom(lpMesh->mDrawIndexedParameters);
        }

        if (lbOcclusionModeRender)
        {
            DrawRenderableMesh::spOcclusionCullManager->EndMeshConditionalRender();
        }
    }

    if (liEndIndex == static_cast<s32>(muCount))
    {
        liEndIndex = -1;   // the PS3 stores -1 into the local's own stack slot (0xAD06CC..0xAD06D0)
    }
    return liEndIndex;
}

bool DrawRenderableMeshZOnly::AddToBin(const RenderableMesh* lpMesh, DispatchBin* lpBin,
    DispatchObjectContext* lpDispatchObjectContext, u8 lu8TechniqueIndex, u8 lu8InstanceCount,
    const DrawRenderableDispatchThreadInfo*)
{
    AssertDispatcher(lpMesh != 0, "Adding null mesh pointer to bin", 2462);
    AssertDispatcher(lpBin != 0, "Trying to fill null bin", 2463);
    AssertDispatcher(lpMesh->mpMaterialAssembly != 0, "lpMesh->mpMaterialAssembly", 2464);
    CGS_ASSERT_AT(lu8TechniqueIndex < lpMesh->mpMaterialAssembly->GetLength(),
        "lu8TechniqueIndex < lpMesh->mpMaterialAssembly->GetLength()",
            CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, 2465);
    const MaterialTechnique* lpMaterialTechnique = lpMesh->mpMaterialAssembly->GetMaterial(lu8TechniqueIndex);
    AssertDispatcher(lpMaterialTechnique != 0, "Null material technique on mesh", 2468);

    Vector4** lpMemoryForShaderConstantPointers = AddShaderTechniqueConstantsToDispatchBin(
        lpBin, lpDispatchObjectContext, lpMaterialTechnique, lpMesh->mpMaterialAssembly, true);
    AssertDispatcher(lpMemoryForShaderConstantPointers != 0,
        "lpMemoryForShaderConstantPointers != NULL", 2491);

    DrawRenderableMeshZOnly* lpCmd = static_cast<DrawRenderableMeshZOnly*>(lpBin->AllocateCommand(0));
    AssertDispatcher(lpCmd != 0, "lpCmd != NULL", 2494);
    lpCmd->SetupCommandWord(E_DRAWRENDERABLEMESHZONLY, 0);
    AssertDispatcher(lpMemoryForShaderConstantPointers != 0,
        "lpMemoryForShaderConstantPointers != NULL", 2507);
    const u32 lu32TechniqueAndInstanceCount = (static_cast<u32>(lu8InstanceCount) << 8) | lu8TechniqueIndex;
    lpCmd->GetCustomSection()[1] = reinterpret_cast<u32>(lpMesh);
    lpCmd->GetCustomSection()[2] = reinterpret_cast<u32>(lpMemoryForShaderConstantPointers);
    lpCmd->GetCustomSection()[0] = lu32TechniqueAndInstanceCount;
    return true;
}

// =============================================================================
// DrawRenderableMeshZOnly::Interpret @ 0x827F5AC8, CgsDispatcherCommands.cpp:2527: the depth-only draw of the pre-Z pass
// and the shadow cascades. It differs from the colour walk in three ways: the blend state is one of the factory's two
// states without colour writes, only an alpha tested technique binds its pixel program and samplers, and the technique
// is cached in its own word (0x83010FA8). No pixel constant is written.
// =============================================================================
void DrawRenderableMeshZOnly::Interpret(DispatchCommand* lpCommand, DispatchFrame* lpMeshOnlyDispatchFrame,
                                        void*, f32 lfTime)
{
    CGS_ASSERT_AT(lpCommand->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESHZONLY,
        "lpCommand->GetCommandID() == DRAWRENDERABLEMESHZONLY", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2531);

    DrawRenderableMeshZOnly* lpCmd = static_cast<DrawRenderableMeshZOnly*>(lpCommand);
    const RenderableMesh* lpMesh = reinterpret_cast<const RenderableMesh*>(lpCmd->GetCustomSection()[1]);
    const MaterialAssembly* lpMaterialAssembly = lpMesh->mpMaterialAssembly;

    u32 lu32TechniqueAndInstanceCount = lpCmd->GetCustomSection()[0];
    u32 luTechniqueIndexRequested = lu32TechniqueAndInstanceCount & 0xFF;
    u8 lu8InstanceCount = static_cast<u8>(lu32TechniqueAndInstanceCount >> 8);

    CGS_ASSERT_STREAM_AT(lpMesh->GetNumVertexDescriptors() == lpMesh->mpMaterialAssembly->GetLength(),
        "lpMesh->GetNumVertexDescriptors() == lpMesh->mpMaterialAssembly->GetLength()\n  lpMesh=" << reinterpret_cast<u32>(lpMesh)
            << "  GetNumVertexDescriptors()=" << lpMesh->GetNumVertexDescriptors()
            << "  GetLength()=" << static_cast<u32>(lpMesh->mpMaterialAssembly->GetLength())
            << "\nTHIS ASSERT IS WANTED DEAD OR ALIVE. Please keep in debugger and report to graphics programmers.\n",
        CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2548);

    s32 liMaxTechniqueIndex = lpMesh->GetNumVertexDescriptors() - 1;
    s32 liTechniqueIndex = CgsNumeric::Min(liMaxTechniqueIndex, static_cast<s32>(luTechniqueIndexRequested));

    MaterialTechnique* lpMaterial = lpMaterialAssembly->GetMaterial(liTechniqueIndex);
    CGS_ASSERT_AT(lpMaterial, "lpMaterial", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2555);

    bool lbSubmitMaterialScope = su32MaterialShadowingAddress != reinterpret_cast<u32>(lpMaterial);
    const ShaderTechnique* lpShaderTechnique = lpMaterial->GetShaderTechnique();

    const renderengine::ProgramBuffer* pVertexProgramBuffer = lpShaderTechnique->GetVertexProgramBuffer();
    const renderengine::ProgramBuffer* pPixelProgramBuffer = lpShaderTechnique->GetPixelProgramBuffer();

    const ShaderConstantsExternal* lpVertexShaderConstantsExternalObject = &lpShaderTechnique->GetExternalObjectVertexShaderConstants();
    const ShaderConstantsExternal* lpVertexShaderConstantsExternalGlobal = &lpShaderTechnique->GetExternalGlobalVertexShaderConstants();
    const ShaderConstantsExternal* lpPixelShaderConstantsExternalObject = &lpShaderTechnique->GetExternalObjectPixelShaderConstants();
    CGS_ASSERT_AT(pVertexProgramBuffer, "pVertexProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2576);

    bool lbForceVertexShaderConstants = false;

    Vector4** lpapShaderConstantExternalPointers = reinterpret_cast<Vector4**>(lpCmd->GetCustomSection()[2]);
    Vector4** lpapShaderConstantVertexExternalObjectPointers = lpapShaderConstantExternalPointers;
    lpapShaderConstantExternalPointers += lpVertexShaderConstantsExternalObject->GetNumConstantInstances();
    lpapShaderConstantExternalPointers += lpPixelShaderConstantsExternalObject->GetNumConstantInstances();
    Vector4** lpapShaderConstantVertexExternalGlobalPointers = lpapShaderConstantExternalPointers;

    if (lbSubmitMaterialScope)
    {
        bool lbIsAlphaTested = lpMaterial->IsAlphaTested();
        SetMaterialShadowingAddress(reinterpret_cast<u32>(lpMaterial));

        {
            const renderengine::DepthStencilState* lpDepthStencilState = lpMaterial->GetDepthStencilState();
            const renderengine::RasterizerState* lpRasterizerState = lpMaterial->GetRasterizerState();
            CGS_ASSERT_AT(lpDepthStencilState != 0, "lpDepthStencilState != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2606);
            CGS_ASSERT_AT(lpRasterizerState != 0, "lpRasterizerState != NULL", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2607);
            shadow::Device::SetState(lpDepthStencilState);
            shadow::Device::SetState(lpRasterizerState);

            const renderengine::BlendState* lpBlendStateNoAT = CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_NO_ALPHA_TEST);
            const renderengine::BlendState* lpBlendStateAT = CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_ALPHA_TEST);
            if (lbIsAlphaTested)
            {
                shadow::Device::SetState(lpBlendStateAT);
            }
            else
            {
                shadow::Device::SetState(lpBlendStateNoAT);
            }
        }

        CGS_ASSERT_AT(pVertexProgramBuffer, "pVertexProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2639);
        if (shadow::Device::SetVertexProgram(reinterpret_cast<const renderengine::ProgramBufferData*>(pVertexProgramBuffer)))
        {
            lbForceVertexShaderConstants = true;
            lpVertexShaderConstantsExternalGlobal->DispatchVertexShaderConstants(
                lpapShaderConstantVertexExternalGlobalPointers, true, pVertexProgramBuffer);
        }

        if (lpMaterial->GetNumVertexShaderConstants() != 0)
        {
            const ShaderConstantsInternal* lpVertexShaderConstantsInternal = lpMaterialAssembly->GetVertexShaderConstants();
            lpVertexShaderConstantsInternal->DispatchVertexShaderConstants(lpMaterial->GetNumVertexShaderConstants(),
                lpMaterial->GetVertexShaderConstantsHandles(), lbForceVertexShaderConstants, pVertexProgramBuffer);
        }

        const ShaderConstantsCPU* lpVertexShaderConstantsCPU = lpMaterialAssembly->GetCPUParameters();
        if (lpVertexShaderConstantsCPU != 0)
        {
            lpVertexShaderConstantsCPU->Dispatch(lfTime, lpMaterialAssembly, lpMaterial);
        }

        CGS_ASSERT_AT(pPixelProgramBuffer, "pPixelProgramBuffer", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2663);
        if (lbIsAlphaTested)
        {
            shadow::Device::SetPixelProgram(reinterpret_cast<const renderengine::ProgramBufferData*>(pPixelProgramBuffer));

            Sampler* lpaInternalSamplers = lpMaterialAssembly->GetSamplers();
            s8 luSampler;   // DWARF :2673
            for (luSampler = 0; luSampler < lpMaterial->GetNumInternalSamplers(); ++luSampler)
            {
                s8 luSamplerIndex = lpMaterial->GetSamplers()[luSampler];
                CGS_ASSERT_AT(lpaInternalSamplers[luSamplerIndex].scope == E_TEXTURE_SCOPE_MATERIAL,
                    "lpaInternalSamplers[luSamplerIndex].scope == CgsGraphics::E_TEXTURE_SCOPE_MATERIAL",
                    CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2677);
                renderengine::TextureState* lpState = lpaInternalSamplers[luSamplerIndex].state;
                CGS_ASSERT_AT(lpState, "lpState", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2679);
                CGS_ASSERT_AT(lpState->NativeGetTexture() != 0, "lpState->NativeGetTexture() != NULL",
                    CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2680);
                CGS_ASSERT_AT(*reinterpret_cast<s32*>(lpState->NativeGetTexture()) != -1,
                    "*reinterpret_cast<int32_t *>(lpState->NativeGetTexture()) != -1",
                    CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2681);
                shadow::Device::SetState(lpState, lpaInternalSamplers[luSamplerIndex].channel);
            }
        }
        else
        {
            shadow::Device::SetPixelProgram(0);
        }
    }

    lpVertexShaderConstantsExternalObject->DispatchVertexShaderConstants(lpapShaderConstantVertexExternalObjectPointers,
        lbForceVertexShaderConstants, reinterpret_cast<const renderengine::ProgramBuffer*>(shadow::Device::m_Shadow.m_pVertexProgramBuffer));

    shadow::Device::SetVertexDescriptor(lpMesh->GetVertexDescriptor(liTechniqueIndex));
    shadow::Device::SetMeshBuffers(lpMesh);

    if (lpMaterial->IsInstanced())
    {
        shadow::Device::DrawInstancedIndexedPrimitive_Custom(const_cast<DrawIndexedParameters&>(lpMesh->mDrawIndexedParameters),
            lu8InstanceCount, lpMesh->mu8InstanceCount);
    }
    else
    {
        shadow::Device::FlushVertexProgramState();
        shadow::Device::DrawIndexedMultipleStreams_Custom(lpMesh->mDrawIndexedParameters);
    }
}

// =============================================================================
// CgsGraphics::DispatchPacketInterpreter::DispatchPacketInterpreter  @ 0x827E9360
// Store the interpreter table + count (after asserting the table is non-NULL).
// =============================================================================
DispatchPacketInterpreter::DispatchPacketInterpreter(InterpretFn* lpaInterpreters,
                                                     u32 luNumInterpreters)
    // X360 @0x827E9360 writes ONLY +0x00 (table) and +0x04 (count); mfTime (+0x08) and
    // mpSingleBufferedDispatchFrame (+0x0C) are deliberately left uninitialised by the ctor.
{
    AssertDispatcher(lpaInterpreters != 0, "paInterpreters != NULL", 2754);
    m_paInterpreters   = lpaInterpreters;
    m_uNumInterpreters = luNumInterpreters;
}

// ARTIST inlines the interpreter at 0x827FD8D8-0x827FD930.
// DecFIGS CgsDispatcherCommands.cpp:2802 supplies its home and signature.
void DispatchPacketInterpreter::InterpretObjectToMesh(DispatchPacket* pPacket,
                                                       DispatchFrame* lpDispatchFrame,
                                                       void* lpContext) const
{
    CGS_ASSERT_AT(pPacket, "pPacket", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2804);
    DispatchCommand* pCommand = pPacket;
    CGS_ASSERT_AT(pCommand->GetCommandID() == DispatchCommand::E_DRAWRENDERABLE,
        "pCommand->GetCommandID() == DRAWRENDERABLE", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2809);
    // ARTIST 0x827FD870 loads 0.0f from 0x82001CC0.
    DrawRenderable::Interpret(pCommand, lpDispatchFrame, lpContext, 0.0f);
}

inline void DispatchPacketInterpreter::InterpretMeshZOnly(DispatchPacket* pPacket, void* lpContext) const
{
    CGS_ASSERT_AT(pPacket, "pPacket", CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, 2854);
    CGS_ASSERT_AT(pPacket->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESHZONLY,
        "pCommand->GetCommandID() == DRAWRENDERABLEMESHZONLY",
            CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, 2858);
    DrawRenderableMeshZOnly::Interpret(pPacket, 0, lpContext, mfTime);
}

inline void DispatchPacketInterpreter::InterpretMeshOcclusionQuery(DispatchPacket* pPacket) const
{
    CGS_ASSERT_AT(pPacket, "pPacket", CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, 2867);
    CGS_ASSERT_AT(pPacket->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESH,
        "pCommand->GetCommandID() == DRAWRENDERABLEMESH",
            CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP, 2871);
    DrawRenderableMesh::InterpretOcclusionQuery(pPacket, mfTime);
}

// =============================================================================
// CgsGraphics::DispatchList::DispatchAllMeshOcclusionQueries @ 0x827EE9D8
//
// Walk the sorted key records for the requested range, issuing the occlusion
// interpreter for each DRAWRENDERABLEMESH packet. A negative count runs through
// the list; a non-negative count returns the next index when more records remain.
// =============================================================================
s32 DispatchList::DispatchAllMeshOcclusionQueries(
    const DispatchPacketInterpreter* pInterpreter, s32 liStartIndex, s32 liNumToDispatch)
{
    // The X360 resets the shared technique/material and program shadows at the
    // start of this walk, just as it does for DispatchAllMeshes.
    DrawRenderableMesh::SetMaterialShadowingAddress(~0u);
    DrawRenderableMeshZOnly::SetMaterialShadowingAddress(~0u);
    shadow::Device::ResetShadowingForShaders();

    // DWARF CgsDispatcher.cpp:652 liEndIndex, with the inlined rw::core::stdc::Min (a < b ? a : b) clamping a
    // bounded request to the list length (ARTIST 0x827EEA1C..0x827EEA38).
    s32 liEndIndex = static_cast<s32>(muCount);
    if (liNumToDispatch >= 0)
    {
        liEndIndex = rw::core::stdc::Min(liStartIndex + liNumToDispatch, static_cast<s32>(muCount));
    }

    for (u32 uCurrent = liStartIndex; uCurrent < static_cast<u32>(liEndIndex); ++uCurrent)
    {
        pInterpreter->InterpretMeshOcclusionQuery(GetCommandFromIndex_Sorted(uCurrent));
    }

    return liEndIndex == static_cast<s32>(muCount) ? -1 : liEndIndex;
}

// =============================================================================
// CgsGraphics::DispatchList::DispatchAllMeshesZOnly  @ 0x827F7660
// Walk the sorted records and interpret every Z-only command. The Z-only
// interpreter itself (@0x827F5AC8, the shadow-map GPU path) is still a loud
// trap, and every PC caller (shadow cascades / pre-Z) is gated off; the walk is
// reconstructed so those passes light up with the interpreter.
// =============================================================================
void DispatchList::DispatchAllMeshesZOnly(const DispatchPacketInterpreter* lpInterpreter,
                                          void* lpContext)
{
    DrawRenderableMesh::SetMaterialShadowingAddress(~0u);
    DrawRenderableMeshZOnly::SetMaterialShadowingAddress(~0u);
    shadow::Device::ResetShadowingForShaders();

    for (u32 luCurrent = 0; luCurrent < muCount; ++luCurrent)
    {
        lpInterpreter->InterpretMeshZOnly(GetCommandFromIndex_Sorted(luCurrent), lpContext);
    }
}

void DispatchFrame::FlushBlockToSharedMemory()
{
    if (mpDispatchBinOutputAddress != 0)
    {
        RelocateForMainMemory(reinterpret_cast<uintptr_t>(GetBin().GetBase()), mpDispatchBinOutputAddress, mpDispatchBinMasterAddress);

        void* lpDispatchBinOutput = reinterpret_cast<void*>(mpDispatchBinOutputAddress);   // :2909
        if (lpDispatchBinOutput != GetBin().GetBase())
        {
            std::memcpy(lpDispatchBinOutput, GetBin().GetBase(), GetBin().GetSizeQwords() * sizeof(DispatchCommand));
        }
    }
    mpDispatchBinOutputAddress = 0;
}
}


// ARTIST827EE760. HandleMemoryOverflow has selected a fresh 16 KiB block.
// Keep each output key relative to the owner frame's master bin, not this block.
void ObjectToMeshJob::SharedMemoryChangeCallback(void* lpContext)
{
    CgsGraphics::DispatchObjectContext_JobState* lpState =
        static_cast<CgsGraphics::DispatchObjectContext_JobState*>(lpContext);
    CgsGraphics::DispatchFrame& lrFrame = lpState->lDispatchFrameLocal;
    lpState->luOffsetToMainMemory = 0;
    CgsGraphics::DispatchCommand* lpBlock =
        reinterpret_cast<CgsGraphics::DispatchCommand*>(lrFrame.GetActiveBlockInSharedMemory());
    lrFrame.GetBin().SetBinRange(lpBlock, lpBlock + CgsGraphics::DispatchBin::KU_BLOCK_SIZE_IN_QUAD_WORDS);
    const uintptr_t luMaster = lrFrame.GetDispatchBinMasterAddress()
        + reinterpret_cast<uintptr_t>(lrFrame.GetBin().GetBase()) - lrFrame.GetActiveBlockInSharedMemory();
    for (u32 luList = 0; luList < lrFrame.GetNumDispatchLists(); ++luList)
        lrFrame.m_paLists[luList].SetDispatchBinMasterStart(
            reinterpret_cast<CgsGraphics::DispatchCommand*>(luMaster));
}

namespace CgsGraphics
{

// =============================================================================
// DispatchFrame shared-memory output path (SPU job image; DEAD ON PC -- the PC
// takes the single-threaded object-to-mesh path). Kept for the record layout;
// the pointer stores truncate to the 32-bit guest image exactly as the X360
// stored 4-byte guest pointers.
// =============================================================================

// Shared-bin methods: ARTIST827EE7C8/827EE970/827F72A8. The X360 local jobs
// already write directly to shared memory; the pointers are native-width here.
void DispatchFrame::ConstructWithSharedBinMemory(DispatchList* lpaDispatchListArray,
        u32 luDispatchListCount, uintptr_t luDispatchBinMasterAddress,
        uintptr_t luSharedMemoryStartAddress, u32* lpSharedMemoryBlockNextFreeAtomic,
        u32 luSharedMemoryBlockMax)
{
    m_Bin.ConstructWithSharedBinMemory(luSharedMemoryStartAddress, lpSharedMemoryBlockNextFreeAtomic,
                                       luSharedMemoryBlockMax);
    m_Bin.SetDispatchFrame(this);

    mpDispatchBinMasterAddress = luDispatchBinMasterAddress;
    mpDispatchBinOutputAddress = 0;
    m_paLists = lpaDispatchListArray;
    muNumDispatchLists = luDispatchListCount;
    for (u32 i = 0; i < muNumDispatchLists; ++i)
        m_paLists[i].Construct(&m_Bin);
}

void DispatchFrame::RelocateForMainMemory(uintptr_t luBinBase, uintptr_t luBinOutput,
                                         uintptr_t luBinMaster)
{
    for (u32 luList = 0; luList < muNumDispatchLists; ++luList)
        m_paLists[luList].RelocateForMainMemory(luBinBase, luBinOutput, luBinMaster);
}
}


// =============================================================================
// ShaderConstantsExternal::AddToDispatchBinFromStatePointers
// Gather each listed constant's CURRENT pointer from the object context's
// constant shadow into the scratch pointer array and advance the caller's write
// cursor past them. lpDest (the end of the caller's reservation) is returned
// unchanged; the caller closes the allocation with it.
// The block is the serialised {muNumConstantsInstances @+0, instance-index array
// @+4} words of a ShaderTechnique (32-bit image, low-4GB fix-up convention).
// =============================================================================
Vector4* ShaderConstantsExternal::AddToDispatchBinFromStatePointers(
        CgsGraphics::DispatchObjectContext* lpContext, Vector4* lpDest,
        Vector4**& lrpStatePointers) const
{
    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        const u32 luConstantIndex = mppaConstantsInstanceData[luIndex];
        lrpStatePointers[luIndex] = const_cast<Vector4*>(lpContext->mapConstantData[luConstantIndex]);
    }
    lrpStatePointers += muNumConstantsInstances;
    return lpDest;
}

namespace CgsGraphics
{

// =============================================================================
// CgsGraphics::DispatchObjectContext::ResetShadowing  @ 0x827E9418
// Zero the 50-slot shader-constant shadow block (X360: 50 dwords; the x64 gate
// clears the same 50 named pointer slots).
// =============================================================================
void DispatchObjectContext::ResetShadowing()
{
    for (s32 li = 0; li < 50; ++li)
        mapConstantData[li] = 0;
}
}

#undef CGS_ARTIST_FILE_DISPATCHER_COMMANDS_CPP
