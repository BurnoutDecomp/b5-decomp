#include <algorithm>   // std::swap
#include <cstring>
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialAnimation.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
static const char KAC_ARTIST_ASSERT_HEADER[] =
    "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsShaderConstants.h";
static const char KAC_ARTIST_MATERIAL_ANIMATION_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsMaterialAnimation.cpp";
#include "GameShared/GameClasses/Development/CgsStrStream.h" // native missing shader-constant assert text
// renderengine::ProgramBufferData / ProgramVariableHandle / ProgramBuffer::GetVariableHandleByName
// -- the program-side half of ShaderConstantsExternal::FixUp(const ProgramBuffer*).
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"                    // gpD3DDevice
#include "GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h"       // ShaderConstantHandle
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics\\CgsShaderConstants.h"
// CgsShaderConstants.cpp - functions of the CGS shader-constant subsystem:
//   * ShaderConstantsExternal::FixUp / HasShaderConstant  (on-disk External block)
//   * ShaderConstantsInternal::FixUp                      (on-disk Internal block)
//   * ShaderConstantTable::BeginFrame                     (runtime: prime dirty list)
//   * ShaderConstantTable::AddDirtyConstantsToDispatchBin (runtime: drain dirty list)
//   * ShaderConstantTableElement::SetSize / SetNumEntries (recompute cached qw array size)
//
// The three streamed blocks are the native X360 structures declared in
// CgsShaderConstants.h. On the 32-bit PPC target their pointer members are real
// four-byte pointers at the ARTIST word offsets; FixUp relocates those pointers
// by the resource load base before the runtime accessors consume them. The FixUp
// routines preserve the X360 bounds/name assertions; the two ShaderConstantTableElement
// setters assert their cached quadword count bound.
// The single global runtime table (X360 `mShaderConstantTable` @ 0x830113D0, inside namespace
// CgsGraphics). This TU owns its storage: its static initialiser runs the ShaderConstantTable
// constructor (the engine's eight constants). Every consumer (BrnRendererModule /
// BrnWorldModule / BrnShadowMap / CgsDispatcherCommands) declares it extern.
namespace CgsGraphics { ShaderConstantTable mShaderConstantTable; }
#define CGS_ARTIST_CGSSHADERCONSTANTS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\CgsShaderConstants.cpp"
// CgsShaderConstants.cpp:54-56
// File-static shadowing-policy flags. The X360 build compiles these as constant globals
// in this TU (used by the dispatch helpers reconstructed in other TUs).
namespace ShaderConstantShadowing
{
    const bool gbShadowingByValueIntoDispatchBin = false;
    const bool gbShadowingVertexConstantByValueIntoPushBuffer = false;
    const bool gbShadowingPixelConstantByValueIntoPushBuffer = false;
}

// The values are the template arguments in the mangled DecFIGS names of the two Apply helpers below.
enum ShaderConstantType
{
    E_SHADER_CONSTANT_TYPE_INTERNAL = 0,
    E_SHADER_CONSTANT_TYPE_EXTERNAL = 1
};
enum ShaderChangeType
{
    E_SHADER_CHANGED_DYNAMIC_BRANCH = -1,
    E_SHADER_CHANGED_FALSE = 0,
    E_SHADER_CHANGED_TRUE = 1
};

// CgsShaderConstants.cpp:146. ARTIST expands it at 0x827F4004.
__forceinline u64 FastQWmemcmp_Matrix(const void* lp0, const void* lp1)
{
    const u64* lpau64_0 = static_cast<const u64*>(lp0);
    const u64* lpau64_1 = static_cast<const u64*>(lp1);

    return (lpau64_0[7] ^ lpau64_1[7])
         | (lpau64_0[6] ^ lpau64_1[6])
         | (lpau64_0[5] ^ lpau64_1[5])
         | (lpau64_0[4] ^ lpau64_1[4])
         | (lpau64_0[3] ^ lpau64_1[3])
         | (lpau64_0[2] ^ lpau64_1[2])
         | (lpau64_0[1] ^ lpau64_1[1])
         | (lpau64_0[0] ^ lpau64_1[0]);
}

// CgsShaderConstants.cpp:164. ARTIST expands it at 0x827F4088.
__forceinline u64 FastQWmemcmp_Matrix3x3(const void* lp0, const void* lp1)
{
    const u64* lpau64_0 = static_cast<const u64*>(lp0);
    const u64* lpau64_1 = static_cast<const u64*>(lp1);

    return (lpau64_0[5] ^ lpau64_1[5])
         | (lpau64_0[4] ^ lpau64_1[4])
         | (lpau64_0[3] ^ lpau64_1[3])
         | (lpau64_0[2] ^ lpau64_1[2])
         | (lpau64_0[1] ^ lpau64_1[1])
         | (lpau64_0[0] ^ lpau64_1[0]);
}

// CgsShaderConstants.cpp:181. ARTIST expands it at 0x827F40E8.
__forceinline u64 FastQWmemcmp_Vector(const void* lp0, const void* lp1)
{
    const u64* lpau64_0 = static_cast<const u64*>(lp0);
    const u64* lpau64_1 = static_cast<const u64*>(lp1);

    return (lpau64_0[1] ^ lpau64_1[1])
         | (lpau64_0[0] ^ lpau64_1[0]);
}

// CgsShaderConstants.cpp:195. ARTIST expands it at 0x827F3F78: zero when the two blocks are equal.
__forceinline u64 FastQWmemcmp(const void* lp0, const void* lp1, const u32 luByteCount)
{
    CGS_ASSERT_AT((luByteCount % (sizeof(u64) * 2)) == 0,
        "(luByteCount % (sizeof(uint64_t)*2)) == 0", CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 198);

    u64 lu64ReturnValue = 0;
    u32 luNum64BitWords = luByteCount / sizeof(u64);
    u32 luCount;
    const u64* lpau64_0 = static_cast<const u64*>(lp0);
    const u64* lpau64_1 = static_cast<const u64*>(lp1);
    for (luCount = 0; luCount < luNum64BitWords; luCount += 2)
    {
        lu64ReturnValue = (lpau64_0[luCount + 1] ^ lpau64_1[luCount + 1])
                        | (lpau64_0[luCount] ^ lpau64_1[luCount]);
        if (lu64ReturnValue != 0)
            break;
    }
    return lu64ReturnValue;
}

// CgsShaderConstants.cpp:385. Writes one constant into the device's shadow registers unless its latest copy is the
// same one. ARTIST has no copy of its own: DispatchAllMeshes 0x827F2718 and DrawRenderableMeshZOnly::Interpret
// 0x827F5AC8 expand every instance. The pixel shader also compares by value, up to eight registers; a larger
// constant with a new address counts as equal there (ARTIST 0x827F3F74 branches to the store at 0x827F4110).
template <ShaderConstantType ConstantType, ShaderConstantShadowing::ShaderType ShaderType, ShaderChangeType ChangeType>
__forceinline void ApplySingleConstantIfNecessary(u32 luShaderConstantIndex,
    const renderengine::ProgramVariableHandle* lpProgramHandle,
    const rw::math::vpu::Vector4* lpShaderConstantsToApply,
    const bool lbShaderHasChangedParameter,
    const renderengine::ProgramBuffer* lpProgramBuffer,
    const ShaderConstantHandle* lpShaderConstantHandle)
{
    const bool lbIsInternal = ConstantType == E_SHADER_CONSTANT_TYPE_INTERNAL;
    const bool lbIsPixelShader = ShaderType == ShaderConstantShadowing::E_SHADER_TYPE_PIXEL;
    const bool lbShaderHasChanged = ChangeType == E_SHADER_CHANGED_DYNAMIC_BRANCH
        ? lbShaderHasChangedParameter : ChangeType == E_SHADER_CHANGED_TRUE;

    CGS_ASSERT_AT(luShaderConstantIndex < CgsGraphics::mShaderConstantTable.mu8NumUsedConstants,
        "luShaderConstantIndex < ShaderConstantTable::sShaderConstantTable.mu8NumUsedConstants",
        CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 392);
    CGS_ASSERT_AT(lbIsPixelShader == (reinterpret_cast<const renderengine::ProgramBufferData*>(lpProgramBuffer)->miShaderType == 1),
        "lbIsPixelShader == (lpProgramBuffer->GetType() == RwGCore::ProgramBuffer::TYPE_PIXEL)",
        CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 393);
    CGS_ASSERT_AT(lpShaderConstantsToApply,
        "lpShaderConstantsToApply is NULL. This is probably due to an external constant not getting set",
        CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 394);

    ShaderConstantTable& lShaderTable = CgsGraphics::mShaderConstantTable;
    ShaderConstantTableElement& lTableElement = lShaderTable.maConstants[luShaderConstantIndex];
    ShaderConstantTableElement::ShaderState* lConstantShaderState = lbIsInternal
        ? &lShaderTable.maConstantsForInternalVariables[luShaderConstantIndex][ShaderType]
        : &lTableElement.maShaderState[ShaderType];

    u32 luConstantCount;
    u32 luConstantIndex;
    if (lbIsInternal)
    {
        luConstantCount = lpShaderConstantHandle->muNumConstants;
        luConstantIndex = lpShaderConstantHandle->muProgramIndex;
    }
    else
    {
        luConstantCount = lpProgramHandle->GetNumConstants();
        luConstantIndex = lpProgramHandle->GetConstantIndex();
    }

    if (!lbShaderHasChanged)
    {
        if (lpShaderConstantsToApply == lConstantShaderState->mpLatestCopyInPushBuffer)
            return;

        if (lbIsPixelShader && lConstantShaderState->mpLatestCopyInPushBuffer != 0)
        {
            u64 lComparisonResult = 0;
            switch (luConstantCount)
            {
            default:
                {
                    const u32 KU_COMPARISON_BY_VALUE_THRESHOLD = 8;
                    if (luConstantCount <= KU_COMPARISON_BY_VALUE_THRESHOLD)
                        lComparisonResult = FastQWmemcmp(lpShaderConstantsToApply, lConstantShaderState->mpLatestCopyInPushBuffer,
                                                         luConstantCount * sizeof(Vector4));
                }
                break;
            case 4:
                lComparisonResult = FastQWmemcmp_Matrix(lpShaderConstantsToApply, lConstantShaderState->mpLatestCopyInPushBuffer);
                break;
            case 3:
                lComparisonResult = FastQWmemcmp_Matrix3x3(lpShaderConstantsToApply, lConstantShaderState->mpLatestCopyInPushBuffer);
                break;
            case 1:
                lComparisonResult = FastQWmemcmp_Vector(lpShaderConstantsToApply, lConstantShaderState->mpLatestCopyInPushBuffer);
                break;
            }

            if (lComparisonResult == 0)
            {
                lConstantShaderState->mpLatestCopyInPushBuffer = lpShaderConstantsToApply;
                return;
            }
        }
    }

    lConstantShaderState->mpLatestCopyInPushBuffer = lpShaderConstantsToApply;

    Vector4* lpConstantDataDst;
    if (lbIsPixelShader)
        D3DDevice_BeginPixelShaderConstantF1(gpD3DDevice, luConstantIndex,
            reinterpret_cast<D3DVECTOR4**>(&lpConstantDataDst), luConstantCount);
    else
        D3DDevice_BeginVertexShaderConstantF1(gpD3DDevice, luConstantIndex,
            reinterpret_cast<D3DVECTOR4**>(&lpConstantDataDst), luConstantCount);
    do
    {
        *lpConstantDataDst++ = *lpShaderConstantsToApply++;
    }
    while (--luConstantCount != 0);
    D3DDevice_EndShaderConstantF1(gpD3DDevice);
}

// CgsShaderConstants.cpp:716. Two constants per pass, then the odd one. ARTIST 0x827F2718 and 0x827F5AC8 expand every
// instance and keep no copy.
template <ShaderConstantType ConstantType, ShaderConstantShadowing::ShaderType ShaderType, ShaderChangeType ChangeType>
__forceinline void ApplyConstantsIfNecessary(u32 luNumConstants,
    const ShaderConstantHandle* lpaShaderConstantsHandles,
    const u32* lpShaderConstantIndices,
    const renderengine::ProgramVariableHandle* lpProgramHandles,
    Vector4** lppShaderConstantsToApply,
    const bool lbShaderHasChanged,
    const renderengine::ProgramBuffer* lpProgramBuffer)
{
    u32 luInlinedMax = luNumConstants - (luNumConstants & 1);
    u32 luI;
    s8 liShaderConstantIndex;
    for (luI = 0; luI < luInlinedMax; )
    {
        if (ConstantType == E_SHADER_CONSTANT_TYPE_INTERNAL)
        {
            liShaderConstantIndex = lpaShaderConstantsHandles[luI].muValueIndex;
            ApplySingleConstantIfNecessary<ConstantType, ShaderType, ChangeType>(liShaderConstantIndex, 0,
                lppShaderConstantsToApply[liShaderConstantIndex], lbShaderHasChanged, lpProgramBuffer,
                &lpaShaderConstantsHandles[luI]);
            ++luI;
            liShaderConstantIndex = lpaShaderConstantsHandles[luI].muValueIndex;
            ApplySingleConstantIfNecessary<ConstantType, ShaderType, ChangeType>(liShaderConstantIndex, 0,
                lppShaderConstantsToApply[liShaderConstantIndex], lbShaderHasChanged, lpProgramBuffer,
                &lpaShaderConstantsHandles[luI]);
            ++luI;
        }
        else
        {
            CGS_ASSERT_AT(lpShaderConstantIndices != 0,
                "lpShaderConstantIndices != NULL", CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 748);
            ApplySingleConstantIfNecessary<ConstantType, ShaderType, ChangeType>(lpShaderConstantIndices[luI],
                &lpProgramHandles[luI], lppShaderConstantsToApply[luI], lbShaderHasChanged, lpProgramBuffer, 0);
            ++luI;
            ApplySingleConstantIfNecessary<ConstantType, ShaderType, ChangeType>(lpShaderConstantIndices[luI],
                &lpProgramHandles[luI], lppShaderConstantsToApply[luI], lbShaderHasChanged, lpProgramBuffer, 0);
            ++luI;
        }
    }

    for (; luI < luNumConstants; ++luI)
    {
        if (ConstantType == E_SHADER_CONSTANT_TYPE_INTERNAL)
        {
            liShaderConstantIndex = lpaShaderConstantsHandles[luI].muValueIndex;
            ApplySingleConstantIfNecessary<ConstantType, ShaderType, ChangeType>(liShaderConstantIndex, 0,
                lppShaderConstantsToApply[liShaderConstantIndex], lbShaderHasChanged, lpProgramBuffer,
                &lpaShaderConstantsHandles[luI]);
        }
        else
        {
            CGS_ASSERT_AT(lpShaderConstantIndices != 0,
                "lpShaderConstantIndices != NULL", CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 782);
            ApplySingleConstantIfNecessary<ConstantType, ShaderType, ChangeType>(lpShaderConstantIndices[luI],
                &lpProgramHandles[luI], lppShaderConstantsToApply[luI], lbShaderHasChanged, lpProgramBuffer, 0);
        }
    }
}

// CgsShaderConstants.cpp:838
// Expanded at every call: ARTIST 0x827F2718 and 0x827F5AC8 hold no call to it and keep no copy.
__forceinline void ShaderConstantsExternal::DispatchPixelShaderConstants(Vector4** lpapShaderConstantPointers,
    const bool lbShaderHasChanged, const renderengine::ProgramBuffer* lpProgramBuffer) const
{
    CGS_ASSERT_AT(mpaProgramStateHandles[0].GetProgramType() == 1,
        "mpaProgramStateHandles[0].GetProgramType() == RwGCore::ProgramBuffer::TYPE_PIXEL",
        CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 843);

    ApplyConstantsIfNecessary<E_SHADER_CONSTANT_TYPE_EXTERNAL, ShaderConstantShadowing::E_SHADER_TYPE_PIXEL,
        E_SHADER_CHANGED_DYNAMIC_BRANCH>(muNumConstantsInstances, 0, mppaConstantsInstanceData, mpaProgramStateHandles,
            lpapShaderConstantPointers, lbShaderHasChanged, lpProgramBuffer);
}

// CgsShaderConstants.cpp:865
// Expanded at every call: ARTIST 0x827F2718 and 0x827F5AC8 hold no call to it and keep no copy.
__forceinline void ShaderConstantsExternal::DispatchVertexShaderConstants(Vector4** lpapShaderConstantPointers,
    const bool lbShaderHasChanged, const renderengine::ProgramBuffer* lpProgramBuffer) const
{
    if (muNumConstantsInstances > 0)
    {
        CGS_ASSERT_AT(mpaProgramStateHandles[0].GetProgramType() != 1,
            "mpaProgramStateHandles[0].GetProgramType() != RwGCore::ProgramBuffer::TYPE_PIXEL",
            CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 871);
    }

    if (lbShaderHasChanged)
    {
        ApplyConstantsIfNecessary<E_SHADER_CONSTANT_TYPE_EXTERNAL, ShaderConstantShadowing::E_SHADER_TYPE_VERTEX,
            E_SHADER_CHANGED_TRUE>(muNumConstantsInstances, 0, mppaConstantsInstanceData, mpaProgramStateHandles,
                lpapShaderConstantPointers, lbShaderHasChanged, lpProgramBuffer);
    }
    else
    {
        ApplyConstantsIfNecessary<E_SHADER_CONSTANT_TYPE_EXTERNAL, ShaderConstantShadowing::E_SHADER_TYPE_VERTEX,
            E_SHADER_CHANGED_FALSE>(muNumConstantsInstances, 0, mppaConstantsInstanceData, mpaProgramStateHandles,
                lpapShaderConstantPointers, lbShaderHasChanged, lpProgramBuffer);
    }
}

// CgsShaderConstants.cpp:912
// Expanded at every call: ARTIST 0x827F2718 and 0x827F5AC8 hold no call to it and keep no copy.
__forceinline void ShaderConstantsInternal::DispatchPixelShaderConstants(const s8 li8NumPixelShaderConstants,
    const ShaderConstantHandle* lpaiShaderConstants, const bool lbShaderHasChanged,
    const renderengine::ProgramBuffer* lpProgramBuffer) const
{
    ApplyConstantsIfNecessary<E_SHADER_CONSTANT_TYPE_INTERNAL, ShaderConstantShadowing::E_SHADER_TYPE_PIXEL,
        E_SHADER_CHANGED_DYNAMIC_BRANCH>(li8NumPixelShaderConstants, lpaiShaderConstants, 0, 0,
            reinterpret_cast<Vector4**>(mppaConstantsInstanceData), lbShaderHasChanged, lpProgramBuffer);
}

// CgsShaderConstants.cpp:933
// Expanded at every call: ARTIST 0x827F2718 and 0x827F5AC8 hold no call to it and keep no copy.
__forceinline void ShaderConstantsInternal::DispatchVertexShaderConstants(const s8 li8NumVertexShaderConstants,
    const ShaderConstantHandle* lpaShaderConstantsHandles, const bool lbShaderHasChanged,
    const renderengine::ProgramBuffer* lpProgramBuffer) const
{
    if (lbShaderHasChanged)
    {
        ApplyConstantsIfNecessary<E_SHADER_CONSTANT_TYPE_INTERNAL, ShaderConstantShadowing::E_SHADER_TYPE_VERTEX,
            E_SHADER_CHANGED_TRUE>(li8NumVertexShaderConstants, lpaShaderConstantsHandles, 0, 0,
                reinterpret_cast<Vector4**>(mppaConstantsInstanceData), lbShaderHasChanged, lpProgramBuffer);
    }
    else
    {
        ApplyConstantsIfNecessary<E_SHADER_CONSTANT_TYPE_INTERNAL, ShaderConstantShadowing::E_SHADER_TYPE_VERTEX,
            E_SHADER_CHANGED_FALSE>(li8NumVertexShaderConstants, lpaShaderConstantsHandles, 0, 0,
                reinterpret_cast<Vector4**>(mppaConstantsInstanceData), lbShaderHasChanged, lpProgramBuffer);
    }
}

// CgsShaderConstants.cpp:1084
// Relocate the External block's internal pointers by the load base. word1 (instance data),
// word2 (name array) and word3 (program handles) each get the base added; additionally
// every non-null entry of the name array (word2) is relocated. The X360 returns int 0; the
// header signature is u32, matching the DWARF's u32 FixUp(u8*).
u32 ShaderConstantsExternal::FixUp(u8* lpBaseData)
{
    const uintptr_t luBase = reinterpret_cast<uintptr_t>(lpBaseData);

    mppaConstantsInstanceData = reinterpret_cast<u32*>(
        reinterpret_cast<uintptr_t>(mppaConstantsInstanceData) + luBase);
    mpaProgramStateHandles = reinterpret_cast<renderengine::ProgramVariableHandle*>(
        reinterpret_cast<uintptr_t>(mpaProgramStateHandles) + luBase);
    mppacNames = reinterpret_cast<const char**>(reinterpret_cast<uintptr_t>(mppacNames) + luBase);

    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        const char*& lrpName = mppacNames[luIndex];
        if (lrpName != 0)
            lrpName = reinterpret_cast<const char*>(reinterpret_cast<uintptr_t>(lrpName) + luBase);
    }

    return 0;
}

// =============================================================================================
// ShaderConstantsExternal::FixUp(const ProgramBuffer*)   X360 @ 0x827ED8D0 (sub_827ED8D0)
// DWARF home: CgsShaderConstants.h:810; the native function also carries the table-index
// assertion from CgsShaderConstants.h:580 and the missing/null-name assertions from this TU.
//
// The SECOND-STAGE fix-up of a streamed External constant block, run by
// CgsResource::ShaderTechniqueResourceType::PostFixUp once for each of the technique's four
// External blocks (vertex object @+28 / vertex global @+44 against the technique's VERTEX
// program, pixel object @+80 / pixel global @+96 against its PIXEL program). Three passes:
//
//  1. BIND. For every constant instance, look its NAME up in the global runtime
//     ShaderConstantTable (linear scan of mapConstantNames over mu8NumUsedConstants) and then
//     ask the program buffer for that name's register handle. On success the block's word-1
//     array -- serialised as "instance data", used by a ShaderTechnique as the CONSTANT-INDEX
//     array the dispatch walker reads (CgsDispatcherCommands AddShaderTechniqueConstantsToDispatchBin
//     / ShaderConstantsExternal_GatherFromContext) -- receives the table slot index, and the
//     handle's register COUNT is overridden with the table entry's declared array size in
//     quadwords whenever that entry is an array (mu8NumEntries > 1). That override is what makes
//     an array constant upload all of its registers: fxc/the Xenon compiler report only the
//     registers the shader actually READS (e.g. ShadowMap_WorldToLight comes back as 11 of its
//     12 registers), and the engine must push the whole declared array.
//     The running total of bound registers is the return value.
//  2. COMPACT. Drop every instance whose name slot is null, moving the survivors (name, index,
//     4-byte handle) down over them, and store the surviving count back into word 0.
//  3. HOIST. Move the instance bound to table slot 6 (InstancingMatrixArray) to position 0, then
//     the instance bound to table slot 0 (world) to position 0 -- the "WORLD or
//     INSTANCING_MATRIX_ARRAY must be the first constant" contract that
//     ShaderTechniqueResourceType::PostFixUp validates right after this runs.
//
// Native X360 pointer fields are four bytes; the handle array is the measured 4-byte
// renderengine::ProgramVariableHandle stride.
//
// The declared parameter type is the DWARF's `const ProgramBuffer*`; renderengine::ProgramBuffer
// is a static-only class whose instance IS the ProgramBufferData image, which is what the X360
// hands straight to GetVariableHandleByName -- reinterpreted once here, named for clarity.
// =============================================================================================
u32 ShaderConstantsExternal::FixUp(const renderengine::ProgramBuffer* lpVertexProgramBuffer)
{
    // DecFIGS CgsShaderConstants.cpp:977 (locals :979..:1065, PS3 lines :981..:1080).
    u32 luDataSizeToDispatch = 0;

    for (u32 lInstanceIndex = 0; lInstanceIndex < muNumConstantsInstances; ++lInstanceIndex)
    {
        bool lbConstantHasBeenFound = false;

        for (u32 lConstantIndex = 0; lConstantIndex < CgsGraphics::mShaderConstantTable.mu8NumUsedConstants; ++lConstantIndex)
        {
            if (mppacNames[lInstanceIndex] != 0
                && std::strcmp(CgsGraphics::mShaderConstantTable.GetShaderConstantName(lConstantIndex), mppacNames[lInstanceIndex]) == 0)
            {
                if (renderengine::ProgramBuffer::GetVariableHandleByName(
                        reinterpret_cast<const renderengine::ProgramBufferData*>(lpVertexProgramBuffer),
                        reinterpret_cast<const u8*>(CgsGraphics::mShaderConstantTable.GetShaderConstantName(lConstantIndex)),
                        &mpaProgramStateHandles[lInstanceIndex]))
                {
                    const ShaderConstantTable& lShaderTable = CgsGraphics::mShaderConstantTable;
                    const ShaderConstantTableElement& lTableElement = lShaderTable.maConstants[lConstantIndex];
                    u32 liNumConstants = mpaProgramStateHandles[lInstanceIndex].GetNumConstants();

                    if (lTableElement.GetNumEntries() > 1)
                    {
                        const u32 liByteCount = lTableElement.GetSizeInBytes() * lTableElement.GetNumEntries();
                        liNumConstants = ShaderConstantShadowing::DivideExact(liByteCount, 16u);
                        mpaProgramStateHandles[lInstanceIndex].SetNumConstants(liNumConstants);
                    }

                    lbConstantHasBeenFound = true;
                    mppaConstantsInstanceData[lInstanceIndex] = lConstantIndex;
                    luDataSizeToDispatch += liNumConstants;
                }
                break;
            }
        }

        CGS_ASSERT_STREAM_AT(lbConstantHasBeenFound,
            "Missing shader constant from table " << mppacNames[lInstanceIndex] << "\n",
            CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 1022);
    }

    u32 lNewInstanceCount = 0;
    for (u32 lInstanceIndex = 0; lInstanceIndex < muNumConstantsInstances; ++lInstanceIndex)
    {
        CGS_ASSERT_STREAM_AT(mppacNames[lInstanceIndex] != 0,
            "NULL shader constant name " << mppacNames[lInstanceIndex] << "\n",
            CGS_ARTIST_CGSSHADERCONSTANTS_FILE, 1036);
        if (mppacNames[lInstanceIndex] != 0)
        {
            mppacNames[lNewInstanceCount] = mppacNames[lInstanceIndex];
            mppaConstantsInstanceData[lNewInstanceCount] = mppaConstantsInstanceData[lInstanceIndex];
            mpaProgramStateHandles[lNewInstanceCount] = mpaProgramStateHandles[lInstanceIndex];
            ++lNewInstanceCount;
        }
    }
    muNumConstantsInstances = lNewInstanceCount;

    // The instancing matrix array (table slot 6) comes first ...
    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        if (mppaConstantsInstanceData[luIndex] == 6)
        {
            if (luIndex != 0)
            {
                std::swap(mppacNames[0], mppacNames[luIndex]);
                std::swap(mppaConstantsInstanceData[0], mppaConstantsInstanceData[luIndex]);
                std::swap(mpaProgramStateHandles[0], mpaProgramStateHandles[luIndex]);
            }
            break;
        }
    }

    // ... or else the world matrix (table slot 0).
    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        if (mppaConstantsInstanceData[luIndex] == 0)
        {
            if (luIndex != 0)
            {
                std::swap(mppacNames[0], mppacNames[luIndex]);
                std::swap(mppaConstantsInstanceData[0], mppaConstantsInstanceData[luIndex]);
                std::swap(mpaProgramStateHandles[0], mpaProgramStateHandles[luIndex]);
            }
            break;
        }
    }

    return luDataSizeToDispatch;
}

// CgsShaderConstants.cpp:1274
// Linear scan of the name array for an exact match of lpName, returning true if present.
// Faithful to the X360 inline strcmp: walk each candidate name and lpName in lock-step,
// comparing bytes, stopping at lpName's terminating NUL; a fully-matched candidate returns
// true, otherwise advance to the next name until muNumConstantsInstances is exhausted.
bool ShaderConstantsExternal::HasShaderConstant(const char* lpName) const
{
    const u32 luCount = muNumConstantsInstances;
    bool lbHasShaderConstant = false;
    u32 luIndex = 0;
    if (luCount != 0)
    {
        const char* const* lppName = mppacNames;
        do
        {
            if (std::strcmp(lpName, *lppName) == 0)
            {
                lbHasShaderConstant = true;
                break;
            }
            ++luIndex;
            ++lppName;
        }
        while (luIndex < luCount);
    }
    return lbHasShaderConstant;
}

// CgsShaderConstants.cpp:1125
// Relocate the Internal block's internal pointers by the load base. word1 (instance sizes),
// word2 (instance data), word3 (name hashes) and word4 (program handles) each get the base
// added; additionally every entry of the instance-data array (word2) is relocated. Returns
// int 0 on X360; u32 in the header per the DWARF.
u32 ShaderConstantsInternal::FixUp(u8* lpBaseData)
{
    const uintptr_t luBase = reinterpret_cast<uintptr_t>(lpBaseData);
    mpauConstantsInstanceSize = reinterpret_cast<u32*>(reinterpret_cast<uintptr_t>(mpauConstantsInstanceSize) + luBase);
    mpaProgramStateHandles = reinterpret_cast<renderengine::ProgramVariableHandle*>(
        reinterpret_cast<uintptr_t>(mpaProgramStateHandles) + luBase);
    mpauNamesHash = reinterpret_cast<u32*>(reinterpret_cast<uintptr_t>(mpauNamesHash) + luBase);
    mppaConstantsInstanceData = reinterpret_cast<u32**>(reinterpret_cast<uintptr_t>(mppaConstantsInstanceData) + luBase);

    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        u32*& lrpInstance = mppaConstantsInstanceData[luIndex];
        lrpInstance = reinterpret_cast<u32*>(reinterpret_cast<uintptr_t>(lrpInstance) + luBase);
    }
    return 0;
}

// CgsShaderConstants.cpp:1366
// Start-of-frame: record the active dispatch bin, reset the dirty count, then mark every
// in-use constant dirty. Faithful to the X360 form, which reads mu8NumDirtyConstants fresh
// as the write index each iteration (it counts up in lock-step with the loop counter), so
// mau8DirtyConstants[i] == i and the final dirty count equals mu8NumUsedConstants.
void ShaderConstantTable::BeginFrame(CgsGraphics::DispatchBin* lpDispatchBin)
{
    mpDispatchBin = lpDispatchBin;
    mu8NumDirtyConstants = 0;

    for (u32 luIndex = 0; luIndex < mu8NumUsedConstants; ++luIndex)
    {
        mau8DirtyConstants[mu8NumDirtyConstants++] = static_cast<u8>(luIndex);
    }
}

// CgsShaderConstants.cpp:1411. Empty in this build: BrnRendererModule::SwapBuffers calls it at
// 0x823FC6AC with r3 = &mShaderConstantTable, and the target is 0x8284CB38, the shared empty body;
// the DecFIGS PS3 body (0xAB022C) is a lone blr as well.
void ShaderConstantTable::EndFrame()
{
}

// CgsShaderConstants.cpp:1498
// Drain the dirty list into a dispatch-bin header block. The header (lpBinHeaderSpace,
// viewed as bytes) holds: byte 0 = dirty count, bytes 1..count = the dirty constant
// indices; a dword pointer array then follows, 4-byte aligned after the index bytes
// ((count + 4) rounded down to a multiple of 4). For each dirty constant we copy its
// index into the header and its latest dispatch-bin copy pointer into the pointer array.
// Finally the dirty list is cleared. Faithful to the X360: the +150 dword index in the
// pseudocode is 600/4 == the start of mapLatestCopyInDispatchBin, recovered here as named
// member access mapLatestCopyInDispatchBin[index].
void ShaderConstantTable::AddDirtyConstantsToDispatchBin(Vector4* lpBinHeaderSpace)
{
    const u16 lu16NumBytesForIndexArray = static_cast<u16>(mu8NumDirtyConstants + 4) & 0xFFFC;
    u8* lpau8CountAndIndexArray = reinterpret_cast<u8*>(lpBinHeaderSpace);
    u32* lpau32PointerArray = reinterpret_cast<u32*>(lpau8CountAndIndexArray + lu16NumBytesForIndexArray);
    lpau8CountAndIndexArray[0] = mu8NumDirtyConstants;
    u8* lpau8IndexArray = lpau8CountAndIndexArray + 1;
    for (u32 luIndex = 0; luIndex < mu8NumDirtyConstants; ++luIndex)
    {
        const u8 lu8DirtyConstantIndex = mau8DirtyConstants[luIndex];
        lpau8IndexArray[luIndex] = lu8DirtyConstantIndex;
        *lpau32PointerArray++ = reinterpret_cast<u32>(mapLatestCopyInDispatchBin[lu8DirtyConstantIndex]);
    }
    ClearDirtyConstants();
}

// CgsShaderConstants.cpp:141 (decl) / X360 @ 0x823F4170
// Set the per-entry size in bytes, then recompute the cached array size in quadwords.
// luNumQwInArray = (mu8NumEntries * mu8SizeInBytes) / 16 (1 qw == 16 bytes). The u8*u8
// product promotes to signed int, so the X360 emits a signed /16 (the v4<0 && (v4&0xF)
// round-toward-zero adjust in the pseudocode); plain `/ 16` reproduces it exactly. Assert
// the result fits the u16 cache field, then store it.
void ShaderConstantTableElement::SetSize(u8 lu8SizeInBytes)
{
    mu8SizeInBytes = lu8SizeInBytes;

    const u32 luNumQwInArray = (mu8NumEntries * mu8SizeInBytes) / 16;
    CGS_ASSERT_AT(luNumQwInArray <= 0xFFFF,
        "luNumQwInArray <= 0xFFFF", KAC_ARTIST_ASSERT_HEADER, 148);
    mu16SizeOfArrayInQw = static_cast<u16>(luNumQwInArray);
}

// CgsShaderConstants.cpp:171 (decl) / X360 @ 0x823F41E8
// Set the entry count, then recompute the cached array size in quadwords. Identical body to
// SetSize except for which byte field is written first; same signed (mu8NumEntries *
// mu8SizeInBytes) / 16 idiom, same u16 fit assert, same store.
void ShaderConstantTableElement::SetNumEntries(u8 lu8NumEntries)
{
    mu8NumEntries = lu8NumEntries;

    const u32 luNumQwInArray = (mu8NumEntries * mu8SizeInBytes) / 16;
    CGS_ASSERT_AT(luNumQwInArray <= 0xFFFF,
        "luNumQwInArray <= 0xFFFF", KAC_ARTIST_ASSERT_HEADER, 178);
    mu16SizeOfArrayInQw = static_cast<u16>(luNumQwInArray);
}

// ---- ShaderConstantsCPU -----------------------------------------------------------------
// The CPU-side ("material animation") shader-constant block. DWARF-homed at
// CgsShaderConstants.h (:1006/1028/1038/1043); the X360 bodies below come from
// CgsMaterialAnimation.cpp (@ 0x827E9800 / 0x827E98D8 / 0x827E9970 / 0x827E99F8).

// CgsShaderConstants.cpp / X360 @ 0x827E9800 (DWARF: CgsShaderConstants.h:1006)
// Relocate the streamed-in CPU shader-constant block by the load base. mpCPUShader (+0)
// is nulled, the instance-data array (+8) and name array (+0xC) each get the base added,
// then per constant instance: the name pointer is relocated only when non-null, while the
// instance-data pointer (u32**) is relocated unconditionally. Asserts the instance count
// fits a byte (< 256). Returns int 0 on X360 (u32 per the DWARF signature).
u32 ShaderConstantsCPU::FixUp(u8* lpBaseData)
{
    CGS_ASSERT_AT(muNumConstantsInstances < 256,
        "muNumConstantsInstances<256", KAC_ARTIST_MATERIAL_ANIMATION_FILE, 126);

    const uintptr_t luBase = reinterpret_cast<uintptr_t>(lpBaseData);

    mpCPUShader = 0;
    mppaConstantsInstanceData = reinterpret_cast<u32**>(
        reinterpret_cast<uintptr_t>(mppaConstantsInstanceData) + luBase);
    mppacNames = reinterpret_cast<const char**>(reinterpret_cast<uintptr_t>(mppacNames) + luBase);

    // ARTIST 0x827E9870..0x827E98B4 is one counted loop over the instances, the guard included
    // (the XDK keeps a for loop's entry test); the PS3 DecFIGS body (0xAB0F6C) is the same
    // single loop relocating both pointers by the base. The earlier shape (a do/while under a
    // guarding if, and the instance pointer relocated by lpBaseData where every other
    // pointer takes luBase) was fitted under the do/while(0) assert form and stopped
    // matching once the asserts took the original if-form (D12, asserts lane).

    for (u32 luIndex = 0; luIndex < muNumConstantsInstances; ++luIndex)
    {
        if (mppacNames[luIndex] != 0)
        {
            mppacNames[luIndex] = reinterpret_cast<const char*>(
                reinterpret_cast<uintptr_t>(mppacNames[luIndex]) + luBase);
        }

        mppaConstantsInstanceData[luIndex] = reinterpret_cast<u32*>(
            reinterpret_cast<uintptr_t>(mppaConstantsInstanceData[luIndex]) + luBase);
    }


    return 0;
}

// CgsShaderConstants.cpp / X360 @ 0x827E9970 (DWARF: CgsShaderConstants.h:1038)
// Compute the serialised size contribution of this CPU constant block, given the running
// serialised size luCurrentSize (used to 16-align the header relative to the stream pos):
//   * header of (muNumConstantsInstances + 4) words, then 16-byte aligned;
//   * one Vector4 (16 bytes) of instance data per constant;
//   * one word (name pointer) per constant;
//   * each constant's NUL-terminated name, 4-byte aligned.
u32 ShaderConstantsCPU::GetSizeOf(u32 luCurrentSize) const
{
    // PS3 lines :214..:233 (one statement each; the first loop adds a Vector4 per constant).
    u32 lTotalSize = (muNumConstantsInstances + 4) * 4;
    lTotalSize = ((lTotalSize + luCurrentSize + 15) & ~15u) - luCurrentSize;
    for (u32 lIndex = 0; lIndex < muNumConstantsInstances; ++lIndex)
    {
        lTotalSize += 16;
    }

    lTotalSize += muNumConstantsInstances * 4;
    for (u32 lIndex = 0; lIndex < muNumConstantsInstances; ++lIndex)
    {
        lTotalSize += (static_cast<u32>(std::strlen(mppacNames[lIndex])) + 4) & ~3u;
    }

    return lTotalSize;
}

// CgsShaderConstants.cpp / X360 @ 0x827E99F8 (DWARF: CgsShaderConstants.h:1043)
// A CPU constant block is worth serialising iff it carries a non-zero "AnimDuration" constant:
// fetch that named Vector4 via GetValue; if it is absent, or its first component (the animation
// duration) is exactly 0.0, there is nothing to serialise.
// ARTIST 0x827E9A14 reads the shared AnimDuration pointer at 0x82F30F4C.

bool ShaderConstantsCPU::ShouldSerialise() const
{
    bool lSerialise = false;
    Vector4 lValue;
    const bool lConstantFound = GetValue(MATERIAL_ANIMATION_LENGTH, lValue);
    if (lConstantFound)
    {
        // ARTIST 0x827E9A30-0x827E9A40 uses the indexed lane read's vector copy.
        const f32 lAnimationPeriod = lValue[0];
        // ARTIST 0x827E9A44 loads 0.0f from 0x82001CC0.
        if (lAnimationPeriod != 0.0f)
            lSerialise = true;
    }
    return lSerialise;
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_CGSSHADERCONSTANTS_FILE
