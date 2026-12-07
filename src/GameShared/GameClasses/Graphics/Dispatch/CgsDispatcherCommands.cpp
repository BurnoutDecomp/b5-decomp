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
#include "GameShared/GameClasses/Graphics/CgsMaterialAssembly.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h"
#include "GameShared/GameClasses/Graphics/CgsShaderTechnique.h"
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
#define CGS_ARTIST_FILE_CGSDISPATCHER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsDispatcher.cpp"
// The clip-space OOBB frustum test (CgsDrawRenderableFrustumTest.cpp @0x827EE478).
unsigned int FrustumTest(const rw::math::vpu::Matrix44& lrClipRows);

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
extern OcclusionCullManager* spOcclusionCullManager;          // @ 0x83010FAC
// DWARF: suOcclusionCullIndexCountThreshold, uint32_t. The asm compares the mesh index count
// against it with cmplw (UNSIGNED, @0x827EE5BC), so the threshold + the count are u32.
extern u32                   suOcclusionCullIndexCountThreshold; // @ 0x83010FB0
OcclusionCullManager* spOcclusionCullManager          = 0;
u32                   suOcclusionCullIndexCountThreshold = 0;

// ARTIST 83010F96, 83010F97 and 830110E0. The vector initializer at
// 82C6C6F0 broadcasts float zero into all four lanes.
bool DrawRenderable::sbPreZEnabled = false;
bool DrawRenderable::sbPreZAlpha = false;
CGS_STATIC_ASSERT((__alignof(rw::math::vpu::VecFloat) == 16), "ARTIST Pre-Z vector alignment");
rw::math::vpu::VecFloat DrawRenderable::sPreZNearThreshold(__vspltisw(0));

u32 DrawRenderableMesh::su32MaterialShadowingAddress = ~0u;
u32 DrawRenderableMeshZOnly::su32MaterialShadowingAddress = ~0u;

namespace
{
    const char kDispatcherSource[] =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsDispatcherCommands.cpp";

    void AssertDispatcher(bool condition, const char* expression, s32 line)
    {
        if (!condition)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(expression, CGS_ASSERT_LOCATION(kDispatcherSource, line));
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

    // Sorted/unsorted record decode (asm @0x827F7700): packet = binBase + offset*16.
    inline u32* PacketFromRecord(DispatchCommand* lpBinBase, u64 luRecord)
    {
        return reinterpret_cast<u32*>(
            reinterpret_cast<u8*>(lpBinBase) + (static_cast<u32>(luRecord) & 0xFFFFFu) * 16u);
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
// CgsGraphics::DispatchObjectContext::ResetShadowing  @ 0x827E9418
// Zero the 50-slot shader-constant shadow block (X360: 50 dwords; the x64 gate
// clears the same 50 named pointer slots).
// =============================================================================
void DispatchObjectContext::ResetShadowing()
{
    for (s32 li = 0; li < 50; ++li)
        mapConstantData[li] = 0;
}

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
    DispatchBin& lrBin = m_Bin;
    lrBin.mpSharedBinStart = reinterpret_cast<DispatchCommand*>(luSharedMemoryStartAddress);
    lrBin.m_pSharedNextFreeAtomic = lpSharedMemoryBlockNextFreeAtomic;
    lrBin.m_uSharedMemoryBlockMax = luSharedMemoryBlockMax;
    lrBin.m_pBin = 0;
    lrBin.m_pNextWord = 0;
    lrBin.m_uSize = 0;
    lrBin.m_pPacketStart = 0;
    lrBin.m_pLastCommandInPacket = 0;
    lrBin.m_uSizeUsedLastTime = 0;
    lrBin.m_uUsedQwordsSnapshot = 0;
    lrBin.mpDispatchFrame = this;

    mpDispatchBinMasterAddress = luDispatchBinMasterAddress;
    mpDispatchBinOutputAddress = 0;
    m_paLists = lpaDispatchListArray;
    muNumDispatchLists = luDispatchListCount;
    for (u32 luList = 0; luList < muNumDispatchLists; ++luList)
    {
        DispatchList& lrList = m_paLists[luList];
        lrList.muCount = 0;
        lrList.mpDispatchBin = &lrBin;
        lrList.muChainBlockCount = 0;
        lrList.muWord00 = 0;
        DispatchCommand* const lpBinBase = lrBin.GetBase();
        lrList.mpBlockListHead = 0;
        lrList.mpBlockListTail = 0;
        lrList.mpaSortedKeyArray = 0;
        lrList.m_pBinBase = lpBinBase;
    }
}

// DecFIGS CgsDispatcherCommands.cpp:86. Keep the null links in a relocated chain.
template<class T>
inline void CgsDispatchCommands_RelocatePointer(T*& lrpPointer, intptr_t liOffset)
{
    if (lrpPointer)
        lrpPointer = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lrpPointer) + liOffset);
}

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

void DispatchFrame::RelocateForMainMemory(uintptr_t luBinBase, uintptr_t luBinOutput,
                                         uintptr_t luBinMaster)
{
    for (u32 luList = 0; luList < muNumDispatchLists; ++luList)
        m_paLists[luList].RelocateForMainMemory(luBinBase, luBinOutput, luBinMaster);
}

void DispatchFrame::FlushBlockToSharedMemory()
{
    if (mpDispatchBinOutputAddress)
    {
        const uintptr_t luSource = reinterpret_cast<uintptr_t>(m_Bin.GetBase());
        RelocateForMainMemory(luSource, mpDispatchBinOutputAddress, mpDispatchBinMasterAddress);
        void* const lpDestination = reinterpret_cast<void*>(mpDispatchBinOutputAddress);
        const DispatchCommand* const lpSource = m_Bin.GetBase();
        if (lpDestination != lpSource)
            std::memcpy(lpDestination, lpSource,
                        sizeof(DispatchCommand) * m_Bin.GetSizeQwords());
    }
    mpDispatchBinOutputAddress = 0;
}

// DecFIGS CgsDispatcherCommands.cpp:141..215. ARTIST 827FF380 places the local
// output list array at job state +0xC80, followed by the command and packet storage.
struct DispatchObjectContext_JobState
{
    static const u32 KU_MAX_OUTPUT_DISPATCH_LISTS = 26;
    static const u32 KU_MAX_RENDERABLE_PACKET_LENGTH = 256;

    DispatchFrame lDispatchFrameLocal;
    DispatchList lInputDispatchList;
    // Local input staging is unused by the native shared-address-space path.
    u8 mau8LocalInputScratch[0xC80 - sizeof(DispatchFrame) - sizeof(DispatchList)];
    DispatchList laOutputDispatchListArray[KU_MAX_OUTPUT_DISPATCH_LISTS];
    DrawRenderable lDrawRenderableCommand;
    Vector4 laPacketContents[KU_MAX_RENDERABLE_PACKET_LENGTH];
    ObjectToMeshJobInfo* lpObjectToMeshJobInfo;
    uintptr_t luOffsetToMainMemory;
};

CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, laOutputDispatchListArray) == 0xC80),
    "ARTIST job-state output list array");
CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, lpObjectToMeshJobInfo) == 0x4390),
    "ARTIST job-state input descriptor");
CGS_STATIC_ASSERT((offsetof(DispatchObjectContext_JobState, luOffsetToMainMemory) == 0x4394),
    "ARTIST job-state main-memory offset");

} // namespace CgsGraphics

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
    Vector4* const lpAllocatedHeaderSpace = reinterpret_cast<Vector4*>(lpCmd->GetCustomSection());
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
    lpCmd->muWords[2] = reinterpret_cast<u32>(lpRenderable);
    lpCmd->muWords[3] = reinterpret_cast<u32>(trailer);
    const u32 luLists = (static_cast<u32>(li8OpaqueList) << 8) | static_cast<u32>(li8TransparentList);
    lpCmd->muWords[1] = (((luLists << 8) | lu8Technique) << 8) | lbFrustumTest;
    return true;
}

inline u32 GetDispatchBinExternalTextureStateInQuadWords(u32 luNumExternalSamplers)
{
    const u32 luIndexTableBytes = (sizeof(u32) * luNumExternalSamplers + 15) & ~15u;
    return (luIndexTableBytes + 48 * luNumExternalSamplers) / sizeof(Vector4);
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
            kDispatcherSource, 1838);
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
    lpCmd->muWords[2] = reinterpret_cast<u32>(lpMesh);
    lpCmd->muWords[3] = reinterpret_cast<u32>(lpMemoryForShaderConstantPointers);
    lpCmd->muWords[1] = lu32TechniqueAndInstanceCount;
    return true;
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
            kDispatcherSource, 2465);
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
    lpCmd->muWords[2] = reinterpret_cast<u32>(lpMesh);
    lpCmd->muWords[3] = reinterpret_cast<u32>(lpMemoryForShaderConstantPointers);
    lpCmd->muWords[1] = lu32TechniqueAndInstanceCount;
    return true;
}

namespace
{
    // The table slot of the world matrix (ShaderConstantTable::E_WORLD_MATRIX; the console
    // compares the technique's first object vertex constant against zero).
    const u32 KU_SHADER_CONSTANT_WORLD_MATRIX = 0;

    // One output row of the row-vector product lrRow * lrMatrix, accumulated the way the
    // console's vmulfp / vmaddfp chain does: x term first, then y, z and w added on.
    rw::math::vpu::Vector4 TransformRow(const rw::math::vpu::Vector4& lrRow,
                                        const rw::math::vpu::Matrix44& lrMatrix)
    {
        // ARTIST 827EE66C..72C: seed with x * matrix.xAxis, then accumulate
        // y/z/w with vmaddfp in that order. Keep the same native VMX ops; scalar
        // lane access and a separate vector add change the native code shape.
        __vector4 lvResult = __vmulfp(lrMatrix.xAxis.mV, __vspltw(lrRow.mV, 0));
        lvResult = __vmaddfp(lrMatrix.yAxis.mV, __vspltw(lrRow.mV, 1), lvResult);
        lvResult = __vmaddfp(lrMatrix.zAxis.mV, __vspltw(lrRow.mV, 2), lvResult);
        lvResult = __vmaddfp(lrMatrix.wAxis.mV, __vspltw(lrRow.mV, 3), lvResult);
        return rw::math::vpu::Vector4(lvResult);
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
    Vector4** lppConstScratch = reinterpret_cast<Vector4**>(lpWords[3]);

    if (lpMesh->mu8InstanceCount != 0
        || lpMesh->mDrawIndexedParameters.GetIndexCount() < suOcclusionCullIndexCountThreshold)
    {
        spOcclusionCullManager->TrivialAcceptOccludeeBoundingBox();
        return;
    }

    // The command's technique, clamped to the last technique the mesh and its assembly share.
    const MaterialAssembly* lpAssembly = lpMesh->mpMaterialAssembly;
    s32 liLastTechnique = lpAssembly->GetLength();
    if (lpMesh->mu8NumVertexDescriptors < liLastTechnique)
        liLastTechnique = lpMesh->mu8NumVertexDescriptors;
    --liLastTechnique;
    s32 liTechnique = static_cast<s32>(lpWords[1]);
    if (liLastTechnique < liTechnique)
        liTechnique = liLastTechnique;

    const MaterialTechnique* lpMaterial = lpAssembly->GetMaterial(static_cast<u32>(liTechnique));
    CGS_ASSERT_AT(lpMaterial, "lpMaterial", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2102);

    // *lpMaterial (+0x00 u32 slot) is the ShaderTechnique image; its external object vertex
    // constants are the serialised {count, instance-index array} block at +0x1C.
    const ShaderConstantsExternal& objectConstants =
        lpMaterial->mpShaderTechnique->mExternalObjectVertexShaderConstants;
    const u32* lpaConstantsInstanceData =
        reinterpret_cast<const u32*>(objectConstants.mppaConstantsInstanceData);
    CGS_ASSERT_AT(lpaConstantsInstanceData[0] == KU_SHADER_CONSTANT_WORLD_MATRIX,
               "lpMaterial->GetShaderTechnique()->GetExternalObjectVertexShaderConstants()"
               ".mppaConstantsInstanceData[0] == ShaderConstantTable::E_WORLD_MATRIX", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2103);

    const rw::math::vpu::Matrix44& lrWorld =
        *reinterpret_cast<const rw::math::vpu::Matrix44*>(lppConstScratch[0]);
    const rw::math::vpu::Matrix44& lrViewProjection = spOcclusionCullManager->mViewProjectionMatrix;

    rw::math::vpu::Matrix44 lWorldViewProjection;
    lWorldViewProjection.xAxis = TransformRow(lrWorld.xAxis, lrViewProjection);
    lWorldViewProjection.yAxis = TransformRow(lrWorld.yAxis, lrViewProjection);
    lWorldViewProjection.zAxis = TransformRow(lrWorld.zAxis, lrViewProjection);
    lWorldViewProjection.wAxis = TransformRow(lrWorld.wAxis, lrViewProjection);

    rw::math::vpu::Matrix44 lOccludeeBox;
    lpMesh->mPackedBoundingBox.ToMatrix(lOccludeeBox);
    spOcclusionCullManager->RenderOccludeeBoundingBox(&lWorldViewProjection, lOccludeeBox);
}

namespace
{
    void AssertMeshPacket(const RenderableMesh* mesh, u32 technique, const char* pass, s32 line)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream stream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        stream << "Failed to add mesh to dispatch bin. Mesh=" << const_cast<RenderableMesh*>(mesh)
               << pass << " technique=" << technique;
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(kDispatcherSource, line));
        CgsDev::Assert::EndAssert();
    }

    // ARTIST 827FCF5C..827FD014. The affine axes have an implicit W of
    // zero. The translation row seeds its product with viewProjection.W.
    __vector4 ProjectAffineRow(const __vector4 row, const Matrix44& viewProjection, bool translation)
    {
        const __vector4 x = __vspltw(row, 0);
        __vector4 projected = translation
            ? __vmaddfp(x, viewProjection.xAxis.mV, viewProjection.wAxis.mV)
            : __vmulfp(x, viewProjection.xAxis.mV);
        projected = __vmaddfp(__vspltw(row, 1), viewProjection.yAxis.mV, projected);
        return __vmaddfp(__vspltw(row, 2), viewProjection.zAxis.mV, projected);
    }

    // ARTIST 827FD024..827FD118. Only a fully contained object sphere
    // suppresses the individual mesh box tests.
    bool SphereInsideFrustum(Vector3Plus sphere, const Matrix44& clip)
    {
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 zero = __vspltisw(0);
        const __vector4 sign = __vslw(__vspltisw(-1), __vspltisw(-1));
        const __vector4 radius = __vspltw(sphere.mV, 3);
        const __vector4 center = __vrlimi(sphere.mV, one, 1, 0);
        const __vector4 x = __vmulfp(clip.xAxis.mV, radius);
        const __vector4 y = __vmulfp(clip.yAxis.mV, radius);
        const __vector4 z = __vmulfp(clip.zAxis.mV, radius);
        const __vector4 xw = __vspltw(x, 3);
        const __vector4 yw = __vspltw(y, 3);
        const __vector4 zw = __vspltw(z, 3);

        __vector4 projected = __vmulfp(clip.xAxis.mV, __vspltw(center, 0));
        projected = __vmaddfp(clip.yAxis.mV, __vspltw(center, 1), projected);
        projected = __vmaddfp(clip.zAxis.mV, __vspltw(center, 2), projected);
        projected = __vmaddfp(clip.wAxis.mV, __vspltw(center, 3), projected);

        const __vector4 plusExtent = __vaddfp(__vaddfp(__vandc(__vaddfp(x, xw), sign),
            __vandc(__vaddfp(y, yw), sign)), __vandc(__vaddfp(z, zw), sign));
        const __vector4 minusExtent = __vaddfp(__vaddfp(__vandc(__vsubfp(x, xw), sign),
            __vandc(__vsubfp(y, yw), sign)), __vandc(__vsubfp(z, zw), sign));
        const __vector4 w = __vspltw(projected, 3);
        const __vector4 containedPlus = __vcmpgefp(__vaddfp(projected, w), plusExtent);
        const __vector4 outsideMinus = __vcmpgtfp(__vsubfp(projected, w), __vxor(minusExtent, sign));
        const __vector4 outside = __vor(outsideMinus, __vnor(containedPlus, containedPlus));
        unsigned int compare;
        __vcmpeqfpR(__vsel(zero, one, outside), zero, &compare);
        return XMComparisonAllTrue(compare);
    }

    // ARTIST 827FD4CC..827FD5D4. Submit appends the low 20 packet bits.
    u64 MeshSortKey(const MaterialTechnique& technique, bool zOnly, const Vector4& clipCenter)
    {
        const u64 vertex = technique.mu16VertexProgramHash12 & 0xFFFu;
        const u64 pixel = technique.mu16PixelProgramHash12 & 0xFFFu;
        const u64 material = technique.mu16MaterialHash16;
        const u64 priority = technique.mu16Flags2 & 7u;
        if (!zOnly)
            return (priority << 41) | (pixel << 25) | (material << 9) | (vertex >> 3);

        // ARTIST 83011230 is a 32767.0f broadcast. fctiwz writes the
        // converted integer into the low word of its result register.
        const f32 depthScale = 32767.0f;
        const __vector4 center = __lvx(&clipCenter, 0);
        const __vector4 scale = __vspltw(__lvlx(&depthScale, 0), 0);
        const f64 converted = __fctiwz(__vmulfp(__vspltw(center, 2), scale).x);
        u64 integerBits;
        std::memcpy(&integerBits, &converted, sizeof(integerBits));
        s32 depth = static_cast<s32>(integerBits);
        if (depth < 0)
            depth = 0;
        else if (depth > 32767)
            depth = 32767;

        if (technique.mu16StateFlags & 8u)
            return (u64(1) << 43) | ((pixel & 0xFF0u) << 27) | (material << 15) | depth;
        return (pixel << 31) | (static_cast<u64>(depth) << 16) | material;
    }

    u64 PreZSortKey(const MaterialTechnique& technique)
    {
        return (static_cast<u64>(technique.mu16PixelProgramHash12 & 0xFFFu) << 24)
            | (static_cast<u64>(technique.mu16MaterialHash16 & 0xFFFu) << 12)
            | (technique.mu16VertexProgramHash12 & 0xFFFu);
    }

    void CheckMeshPacketSpace(DispatchBin& bin)
    {
        if (bin.GetUsedQwords() + 256 >= bin.GetSizeQwords())
            bin.HandleMemoryOverflow(256);
    }
}

// ARTIST 827FCDA0.
void DrawRenderable::Interpret(DispatchCommand* command, DispatchFrame* meshFrame,
    void* userData, f32)
{
    AssertDispatcher(command != 0, "lpCommand", 1298);
    AssertDispatcher(meshFrame != 0, "lpMeshOnlyDispatchFrame", 1299);
    AssertDispatcher(userData != 0, "lpDispatchObjectContextVoid", 1300);
    AssertDispatcher(command->GetCommandID() == E_DRAWRENDERABLE,
        "lpCommand->GetCommandID() == DRAWRENDERABLE", 1339);

    const Renderable* const renderable = reinterpret_cast<const Renderable*>(command->muWords[2]);
    const DrawRenderableDispatchThreadInfo* const trailer =
        reinterpret_cast<const DrawRenderableDispatchThreadInfo*>(command->muWords[3]);
    AssertDispatcher(renderable != 0, "lpRenderable", 1356);

    DispatchObjectContext* const context = static_cast<DispatchObjectContext*>(userData);
    const u32 routing = command->muWords[1];
    const u8 opaqueList = static_cast<u8>((routing >> 24) + context->miListIdBase);
    const u8 transparentList = static_cast<u8>((routing >> 16) + context->miListIdBase);
    const u8 requestedTechnique = static_cast<u8>(routing >> 8);
    bool testMeshFrustum = static_cast<u8>(routing) != 0;

    const u8* const dirty = reinterpret_cast<const u8*>(command + 1);
    const u32 count = dirty[0];
    const Vector4* const* const values = reinterpret_cast<const Vector4* const*>(dirty + ((count + 4) & ~3u));
    for (u32 i = 0; i < count; ++i)
        context->mapConstantData[dirty[i + 1]] = values[i];

    const Matrix44Affine* const world = reinterpret_cast<const Matrix44Affine*>(context->mapConstantData[0]);
    const Matrix44* const viewProjection = reinterpret_cast<const Matrix44*>(context->mapConstantData[3]);
    AssertDispatcher(world != 0, "lpWorldMatrix != NULL", 1427);
    AssertDispatcher(viewProjection != 0, "lpViewProjectionMatrix != NULL", 1428);

    Matrix44 worldViewProjection;
    worldViewProjection.xAxis.mV = ProjectAffineRow(world->xAxis.mV, *viewProjection, false);
    worldViewProjection.yAxis.mV = ProjectAffineRow(world->yAxis.mV, *viewProjection, false);
    worldViewProjection.zAxis.mV = ProjectAffineRow(world->zAxis.mV, *viewProjection, false);
    worldViewProjection.wAxis.mV = ProjectAffineRow(world->wAxis.mV, *viewProjection, true);
    if (testMeshFrustum && renderable->mu16NumMeshes >= 3
        && SphereInsideFrustum(renderable->mBoundingSphere, worldViewProjection))
    {
        testMeshFrustum = false;
    }

    DispatchBin& bin = meshFrame->GetBin();
    // ARTIST's depth/Pre-Z loads read the translation row of this same
    // culling scratch. The binary only writes it when testing a mesh box.
    Matrix44 meshClip;
    for (u32 i = 0; i < renderable->mu16NumMeshes; ++i)
    {
        const RenderableMesh* const mesh = renderable->mppMeshes[i];
        if (mesh->mu8Flags & trailer->mu8ExcludeMeshBits)
            continue;
        if (testMeshFrustum)
        {
            mesh->mPackedBoundingBox.MultiplyByMatrix(worldViewProjection, meshClip);
            if (FrustumTest(meshClip) != 0)
                continue;
        }

        const MaterialAssembly* const assembly = mesh->mpMaterialAssembly;
        const s32 lastTechnique = static_cast<s32>(mesh->mu8NumVertexDescriptors) - 1;
        const u32 techniqueIndex = lastTechnique < requestedTechnique ? lastTechnique : requestedTechnique;
        AssertDispatcher(mesh->mu8NumVertexDescriptors == assembly->GetLength(),
            "lpRenderableMesh->GetNumVertexDescriptors() == lpMaterialAssembly->GetLength()", 1563);
        const MaterialTechnique* const technique = assembly->GetMaterial(techniqueIndex);
        DispatchList* const list = meshFrame->GetList(
            (technique->mu16StateFlags & 1u) ? transparentList : opaqueList);
        list->ReserveKey();
        CheckMeshPacketSpace(bin);
        bin.BeginPacket();
        const u8 instances = static_cast<u8>(trailer->mi8InstanceCount);
        const bool added = trailer->mbRenderZOnly
            ? DrawRenderableMeshZOnly::AddToBin(mesh, &bin, context, static_cast<u8>(techniqueIndex), instances, trailer)
            : DrawRenderableMesh::AddToBin(mesh, &bin, context, static_cast<u8>(techniqueIndex), instances, trailer);
        DispatchCommand* const packet = bin.EndPacket();
        if (!added || !packet)
            AssertMeshPacket(mesh, techniqueIndex, trailer->mbRenderZOnly ? " zonly" : " ", 1647);
        list->Submit(MeshSortKey(*technique, trailer->mbRenderZOnly, meshClip.wAxis), packet);

        if (!context->mbPreZEnabled || trailer->mu8PreZList == 255
            || (technique->mu16StateFlags & 1u)
            || ((technique->mu16StateFlags & 8u) && !context->mbPreZAlphaEnabled))
        {
            continue;
        }

        const u32 preZTechnique = lastTechnique < trailer->mu8PreZTechniqueIndex
            ? lastTechnique : trailer->mu8PreZTechniqueIndex;
        unsigned int beyondThreshold;
        const __vector4 center = __lvx(&meshClip.wAxis, 0);
        __vcmpgtfpR(__vspltw(center, 3), __lvx(context->mvPreZDistanceThreshold, 0), &beyondThreshold);
        if (XMComparisonAllTrue(beyondThreshold))
            continue;

        const MaterialTechnique* const preZMaterial = assembly->GetMaterial(preZTechnique);
        DispatchList* const preZList = meshFrame->GetList(trailer->mu8PreZList + context->miListIdBase);
        preZList->ReserveKey();
        CheckMeshPacketSpace(bin);
        bin.BeginPacket();
        AssertDispatcher(!trailer->mbRenderZOnly, "Why would you ever want to do a preZ pass for Z only rendering?!", 1751);
        const bool addedPreZ = DrawRenderableMeshZOnly::AddToBin(mesh, &bin, context,
            static_cast<u8>(preZTechnique), instances, trailer);
        DispatchCommand* const preZPacket = bin.EndPacket();
        if (!addedPreZ || !packet)
            AssertMeshPacket(mesh, preZTechnique, " (pre-z)", 1765);
        preZList->Submit(PreZSortKey(*preZMaterial), preZPacket);
    }
}

// =============================================================================
// CgsGraphics::DispatchList::DispatchAllObjectToMesh  @ 0x827FD7D0
// Walk the (unsorted) key-block chain and expand every DRAWRENDERABLE object
// command into per-mesh commands in lpMeshOnlyFrame via DrawRenderable::Interpret.
// =============================================================================
DispatchCommand* DispatchList::DispatchAllObjectToMesh(DispatchPacketInterpreter* /*lpInterpreter*/,
                                                       DispatchFrame* lpMeshOnlyFrame,
                                                       DispatchObjectContext* lpContext,
                                                       s32 liFirst, s32 liCount)
{
    s32 liEnd = static_cast<s32>(muCount);
    if (liCount >= 0)
    {
        liEnd = liFirst + liCount;
        if (liEnd >= static_cast<s32>(muCount))
            liEnd = static_cast<s32>(muCount);
    }

    DispatchCommand* lpLast = 0;
    if (liFirst < liEnd)
    {
        CGS_ASSERT_AT(mpBlockListHead != 0, "mpBlockListHead != NULL", CGS_ARTIST_FILE_CGSDISPATCHER_CPP, 563);

        s32 liBlockBase = 0;
        for (SortKeyBlock* lpBlock = mpBlockListHead; lpBlock != 0; lpBlock = lpBlock->mpNextBlock)
        {
            const s32 liRemaining = liEnd - liBlockBase;
            if (liRemaining <= 0)
                break;

            s32 liFrom = liFirst - liBlockBase;
            if (liFrom < static_cast<s32>(lpBlock->muKeyCount))
            {
                if (liFrom < 0) liFrom = 0;
                s32 liTo = liRemaining;
                if (liTo > static_cast<s32>(lpBlock->muKeyCount))
                    liTo = static_cast<s32>(lpBlock->muKeyCount);

                for (s32 liKey = liFrom; liKey < liTo; ++liKey)
                {
                    u32* lpPacket = PacketFromRecord(m_pBinBase, lpBlock->mpKeyArray[liKey].mu64Whole);
                    CGS_ASSERT_AT(lpPacket != 0, "pPacket", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2804);
                    CGS_ASSERT_AT(CommandIdOf(lpPacket[0]) == DispatchCommand::E_DRAWRENDERABLE,
                               "pCommand->GetCommandID() == DRAWRENDERABLE", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2809);
                    DrawRenderable::Interpret(reinterpret_cast<DispatchCommand*>(lpPacket),
                                              lpMeshOnlyFrame, lpContext, 0.0f);
                    lpLast = reinterpret_cast<DispatchCommand*>(lpPacket);
                }
            }
            liBlockBase += static_cast<s32>(lpBlock->muKeyCount);
        }
    }
    return lpLast;
}

// =============================================================================
// CgsGraphics::DispatchList::DispatchAllMeshes  @ 0x827F2718
//
// Walk the sorted records and issue the GPU draw for every DRAWRENDERABLEMESH
// command. The X360 body programs the Xenos through the shadow device (state
// triple + vertex/pixel microcode programs + direct constant-memory writes +
// the mesh draw exactly, and routes the GPU programming through the same
// in shadow::Device::SetMeshTechniquePC (see shadowingdevice.cpp) -- states and
// shaders fall back to the flagged bring-up defaults until the converted
// SHADERS bundle + material states are live. Occlusion-query interleaving is
// driven by the renderer's recovered per-pass query brackets.
// =============================================================================
s32 DispatchList::DispatchAllMeshes(const DispatchPacketInterpreter* lpInterpreter,
                                    void* /*lpContext*/,
                                    s32 liFirst, s32 liCount)
{
    const u32 luFirst = static_cast<u32>(liFirst);
    // Per-walk cache reset (X360 dword_83010FA4/FA8 + the program shadows).
    DrawRenderableMesh::SetMaterialShadowingAddress(~0u);
    DrawRenderableMeshZOnly::SetMaterialShadowingAddress(~0u);
    shadow::Device::ResetShadowingForShaders();

    u32 luEnd = muCount;
    if (liCount >= 0)
    {
        const u32 luRequested = luFirst + static_cast<u32>(liCount);
        if (luRequested < luEnd)
            luEnd = luRequested;
    }
    if (luFirst >= luEnd)
        return -1;

    CGS_ASSERT(mpaSortedKeyArray != 0, "mpaSortedKeyArray != NULL (PrepareSortJobInfo/SortForDispatch must run first)");

    for (u32 luIndex = luFirst; luIndex < luEnd; ++luIndex)
    {
        CGS_ASSERT(luIndex < muCount, "luIndex < muTotalKeyCount");
        u32* lpPacket = PacketFromRecord(m_pBinBase, mpaSortedKeyArray[luIndex].mu64Whole);
        CGS_ASSERT(CommandIdOf(lpPacket[0]) == DispatchCommand::E_DRAWRENDERABLEMESH,
                   "lpCommand->GetCommandID() == DRAWRENDERABLEMESH");

        RenderableMesh* lpMesh =
            reinterpret_cast<RenderableMesh*>(lpPacket[2]);
        const u32 luWord1        = lpPacket[1];
        const u8  lu8Technique   = static_cast<u8>(luWord1 & 0xFFu);

        const MaterialAssembly* lpAssembly = lpMesh->mpMaterialAssembly;
        CGS_ASSERT(lpMesh->mu8NumVertexDescriptors == lpAssembly->GetLength(),
                   "lpMesh->GetNumVertexDescriptors() == lpMaterialAssembly->GetLength()");

        u32 luTechnique = lu8Technique;
        const u32 luLen = lpAssembly->GetLength();
        if (luLen - 1u < luTechnique) luTechnique = luLen - 1u;
        CGS_ASSERT(luTechnique < luLen, "Material technique index out of range.");

        const MaterialTechniqueView* lpTechnique =
            reinterpret_cast<const MaterialTechniqueView*>(lpAssembly->GetMaterial(luTechnique));
        CGS_ASSERT_AT(lpTechnique != 0, "lpMaterial", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2207);

        Vector4** lppConstScratch =
            reinterpret_cast<Vector4**>(lpPacket[3]);

        // Technique-change path: states + programs + technique constants.
        if (reinterpret_cast<u32>(lpTechnique) != DrawRenderableMesh::su32MaterialShadowingAddress)
        {
            DrawRenderableMesh::SetMaterialShadowingAddress(reinterpret_cast<u32>(lpTechnique));
        }

        // Per-mesh: the technique's OBJECT-scope external constant blocks (the X360 runs
        // these on every mesh, right after the technique-change block).

        // ARTIST 827F3A40..74: dispatch the CPU shader on EVERY mesh, even
        // when the material technique is still cached from the preceding draw.
        if (const ShaderConstantsCPU* lpCPU = lpAssembly->GetCPUShaderConstants())
            lpCPU->Dispatch(lpInterpreter->GetTime(), lpAssembly,
                            lpAssembly->GetMaterial(luTechnique));

        // Bind the mesh geometry + draw.
        // ARTIST @0x827F59EC-0x827F5A30 enters the manager's per-mesh
        // conditional bracket after SetMeshBuffers and before either draw path.
        const bool lbConditionalRender = spOcclusionCullManager != 0
            && spOcclusionCullManager->meOcclusionMode
                == OcclusionCullManager::OCCLUSIONMODE_RENDER;
        if (lbConditionalRender)
            spOcclusionCullManager->BeginMeshConditionalRender();

        if (lbConditionalRender)
            spOcclusionCullManager->EndMeshConditionalRender();
    }
    return luEnd != muCount ? static_cast<s32>(luEnd) : -1;
}

inline void DispatchPacketInterpreter::InterpretMeshZOnly(DispatchPacket* pPacket, void* lpContext) const
{
    CGS_ASSERT_AT(pPacket != 0, "pPacket", kDispatcherSource, 2854);
    CGS_ASSERT_AT(pPacket->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESHZONLY,
        "pCommand->GetCommandID() == DRAWRENDERABLEMESHZONLY",
            kDispatcherSource, 2858);
    DrawRenderableMeshZOnly::Interpret(pPacket, 0, lpContext, mfTime);
}

inline void DispatchPacketInterpreter::InterpretMeshOcclusionQuery(DispatchPacket* pPacket) const
{
    CGS_ASSERT_AT(pPacket != 0, "pPacket", kDispatcherSource, 2867);
    CGS_ASSERT_AT(pPacket->GetCommandID() == DispatchCommand::E_DRAWRENDERABLEMESH,
        "pCommand->GetCommandID() == DRAWRENDERABLEMESH",
            kDispatcherSource, 2871);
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

// =============================================================================
// DrawRenderableMeshZOnly::Interpret @ 0x827F5AC8 -- the depth-only GPU path
// (the pre-Z pass and the shadow cascades).
//
// Same shape as the per-record body DispatchAllMeshes inlines, with the three
// differences the asm spells out:
//
//  1. STATES. The console reads the technique's MaterialState and binds its
//     DEPTH-STENCIL (+0x04) and RASTERISER (+0x08) objects exactly as the colour
//     walk does, but the BLEND object comes from one of two engine-wide Z-only
//     states -- `(technique->mu16Flags >> 3) & 1 ? dword_83010F90 :
//     dword_83010F8C` -- instead of the material's own. The PC selects the same
//     CgsBlendStateFactory slots 7/8; Construct fills them before dispatch.
//  2. PIXEL SIDE. Only an ALPHA-TESTED technique binds a pixel program and the
//     technique's samplers; otherwise the console binds `SetPixelProgram(0)` and
//     no textures at all. Neither pixel constant block runs -- which is exactly
//     why AddShaderTechniqueConstantsToDispatchBin skips the pixel blocks for a
//     z-only command, so the scratch table here is [A][B] rather than [A][C][B][D].
//  3. CACHE. The technique-change compare is against the companion cache word
//     (dword_83010FA8), not the colour walk's dword_83010FA4, so a pre-Z pass and
//     a colour pass over the same technique do not shadow each other's binds.
//
// The record decode, the technique clamp, the mesh bind and the draw are
// identical to the colour walk's.
// =============================================================================
void DrawRenderableMeshZOnly::Interpret(DispatchCommand* lpCommand, DispatchFrame* /*lpFrame*/,
                                        void* /*lpUserData*/, f32 lfTime)
{
    u32* const lpPacket = reinterpret_cast<u32*>(lpCommand);
    CGS_ASSERT_AT(CommandIdOf(lpPacket[0]) == DispatchCommand::E_DRAWRENDERABLEMESHZONLY,
               "lpCommand->GetCommandID() == DRAWRENDERABLEMESHZONLY", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2531);

    RenderableMesh* lpMesh =
        reinterpret_cast<RenderableMesh*>(lpPacket[2]);
    const u32 luWord1      = lpPacket[1];
    const u8  lu8Technique = static_cast<u8>(luWord1 & 0xFFu);

    const MaterialAssembly* lpAssembly = lpMesh->mpMaterialAssembly;

    CGS_ASSERT(lpMesh->mu8NumVertexDescriptors == lpAssembly->GetLength(),
               "lpMesh->GetNumVertexDescriptors() == lpMesh->mpMaterialAssembly->GetLength()");

    u32 luTechnique = lu8Technique;
    const u32 luLen = lpAssembly->GetLength();
    if (luLen - 1u < luTechnique) luTechnique = luLen - 1u;
    CGS_ASSERT(luTechnique < luLen, "Material technique index out of range.");

    const MaterialTechniqueView* lpTechnique =
        reinterpret_cast<const MaterialTechniqueView*>(lpAssembly->GetMaterial(luTechnique));
    CGS_ASSERT_AT(lpTechnique != 0, "lpMaterial", CGS_ARTIST_CGSDISPATCHERCOMMANDS_FILE, 2555);

    Vector4** lppConstScratch =
        reinterpret_cast<Vector4**>(lpPacket[3]);

    if (reinterpret_cast<uintptr_t>(lpTechnique) != su32MaterialShadowingAddress)
    {
        su32MaterialShadowingAddress = reinterpret_cast<uintptr_t>(lpTechnique);
    }

    // ARTIST 827F68EC..6920: the same animation time/UV offset in depth passes.
    if (const ShaderConstantsCPU* lpCPU = lpAssembly->GetCPUShaderConstants())
        lpCPU->Dispatch(lfTime, lpAssembly, lpAssembly->GetMaterial(luTechnique));

}

} // namespace CgsGraphics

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

// ARTIST827FF380: private context/input view, bounded key-block walks, shared
// output blocks, then a final flush. r4 is the data argument; -1 is a start-index
// sentinel, not a frame number. The X360 path uses the caller's output-list array
// directly, so its conditional PS3 local-store copy is not taken.
void ObjectToMeshJob::ExecuteImplementation(ObjectToMeshJobInfo* lpData)
{
    using namespace CgsGraphics;
    if (lpData->miStartIndex == -1) return;

    DispatchObjectContext lContext = *lpData->mpDispatchObjectContext;
    DispatchObjectContext_JobState lState;
    lState.luOffsetToMainMemory = 0;
    lContext.ResetShadowing();
    lContext.mpJobState = &lState;
    lState.lpObjectToMeshJobInfo = lpData;
    lState.lInputDispatchList = *lpData->mpDispatchListInput;
    CGS_ASSERT_AT(lpData->muDispatchListOutputCount <= DispatchObjectContext_JobState::KU_MAX_OUTPUT_DISPATCH_LISTS,
        "Try increasing KU_MAX_OUTPUT_DISPATCH_LISTS", kDispatcherSource, 3021);
    DispatchFrame& lrOutput = lState.lDispatchFrameLocal;
    lrOutput.ConstructWithSharedBinMemory(lpData->mpaDispatchListOutputArray,
        lpData->muDispatchListOutputCount, reinterpret_cast<uintptr_t>(lpData->mpDispatchBinMasterAddress),
        lpData->muSharedMemoryStartAddress, lpData->mpSharedMemoryBlockNextFreeAtomic,
        lpData->muSharedMemoryBlockMax);
    lrOutput.GetBin().SetMemoryCallback(&ObjectToMeshJob::SharedMemoryChangeCallback, &lState);
    lrOutput.GetBin().HandleMemoryOverflow(1);

    s32 liBlockBase = 0;
    for (SortKeyBlock* lpBlock = lpData->mpDispatchListInput->GetFirstKeyBlock();
         lpBlock; lpBlock = lpBlock->mpNextBlock)
    {
        lState.lInputDispatchList.SetSingleKeyBlock(lpBlock);
        s32 liFirst = lpData->miStartIndex - liBlockBase;
        if (liFirst < 0) liFirst = 0;
        s32 liEnd = lpData->miEndIndex - liBlockBase;
        if (liEnd < 0) liEnd = 0;
        if (liEnd > static_cast<s32>(lpBlock->muKeyCount)) liEnd = static_cast<s32>(lpBlock->muKeyCount);
        lState.lInputDispatchList.DispatchAllObjectToMesh(lpData->mpDispatchInterpreter,
            &lrOutput, &lContext, liFirst, liEnd - liFirst);
        liBlockBase += lpBlock->muKeyCount;
    }
    lrOutput.FlushBlockToSharedMemory();
}

#undef CGS_ARTIST_FILE_CGSDISPATCHER_CPP
