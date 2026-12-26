#pragma once

#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "types.hpp"
#include "BrnCommonTypes.h"               // Vector2/Vector3/Vector3Plus/Vector4/Matrix44/Matrix44Affine aliases
#include "rw/math/vpu/types.h"            // rw::math::vpu::Vector4 (qualified member type)
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (the SetShaderConstantData bodies)

// The header's own path as ARTIST bakes it into the asserts of the SetShaderConstantData bodies below
// (the same string the .cpp's copies use; ARTIST 0x827BACDC / 0x827BADAC load it into r4).
#ifndef CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE
#define CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsShaderConstants.h"
#endif
#define CGS_ARTIST_SHADER_ARRAY_VECTOR4_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics\\CgsShaderConstants.h"

// CgsShaderConstants.h - the CGS shader-constant subsystem.
//
//   * ShaderConstantTable      : the runtime, per-frame register of named shader
//                                constants. Tracks the latest copy of each constant
//                                in the active push buffer / dispatch bin and a small
//                                dirty list that BeginFrame primes and
//                                AddDirtyConstantsToDispatchBin drains into a bin header.
//   * ShaderConstantsExternal  : a streamed-in (on-disk) block of "external" material
//                                shader constants - per-instance data, names, and the
//                                program-variable handles that bind them. FixUp relocates
//                                the block's internal pointers by the load base.
//   * ShaderConstantsInternal  : the equivalent block for engine-"internal" constants
//                                (hash-keyed instead of name-keyed); one extra pointer
//                                array (per-instance sizes) over the External layout.
//
// Reconstructed from the DecFIGS DWARF (CgsShaderConstants.{h,cpp}) and the X360
// pseudocode. Layouts are console-faithful: 32-bit X360 pointers, so each pointer /
// pointer-array member is 4 bytes, and the runtime table's raw byte offsets
// (maConstants @ 0, mapLatestCopyInDispatchBin @ 600, mu8NumUsedConstants @ 1400,
// mpDispatchBin @ 1404, mu8NumDirtyConstants @ 1408, mau8DirtyConstants @ 1409) fall
// straight out of the member order below.

// Opaque, pointer-only dependency: the per-program variable-binding handle lives in the
// render-engine SDK (SDKs/.../renderengine/programbuffer.h: renderengine::ProgramVariableHandle).
// These functions only store/relocate ProgramVariableHandle* (never dereference it), so a
// forward declaration is sufficient and avoids dragging in the whole SDK header tree.
namespace renderengine
{
    class ProgramBuffer;             // pointer-only (FixUp(const ProgramBuffer*) overload)
    struct ProgramVariableHandle;    // pointer-only member in External/Internal
}

// Global-scope dispatch handle, real home GameShared/GameClasses/Graphics/Dispatch/CgsMaterialTechnique.h
// (DWARF: top-level `struct ShaderConstantHandle`). Distinct from renderengine::ProgramVariableHandle.
// Pointer-only in the out-of-scope Internal::Dispatch{Pixel,Vertex}ShaderConstants declarations below.
struct ShaderConstantHandle;

namespace CgsGraphics
{
    struct MaterialAssembly;
    struct MaterialTechnique;
    // Pointer-only here (BeginFrame stores it, the bin functions take a separate header
    // pointer). Forward-declared to keep the heavy dispatch-pipeline header out of scope.
    class DispatchBin;

    struct ShaderConstantHashTable;  // pointer-only (Internal::FixUp(ProgramBuffer*, ShaderConstantHashTable*))

    // Pointer-only in the (out-of-scope) AddToDispatchBinFromStatePointers declaration.
    struct DispatchObjectContext;

    // CgsShaderConstants.h:765 (DecFIGS). The X360 caller reserves this
    // context on its stack and passes it as the mesh dispatch user data.
    struct DispatchMeshContext
    {
        struct ShaderState
        {
            const rw::math::vpu::Vector4* lpPushBufferAddress;
            u32 luPushBufferTimeStamp;
        };

        ShaderState maExternalConstantState[50][2];
        ShaderState maInternalConstantState[50][2];
        void* mpMaterialShadowingAddress;
        const renderengine::ProgramBuffer* mpActiveShader[2];
        u32 muActiveShaderTimeStamp[2];
    };
    CGS_STATIC_ASSERT((sizeof(DispatchMeshContext::ShaderState) == 8), "Mesh shader state");
    CGS_STATIC_ASSERT((offsetof(DispatchMeshContext, maInternalConstantState) == 0x320), "Mesh internal constants");
    CGS_STATIC_ASSERT((offsetof(DispatchMeshContext, mpMaterialShadowingAddress) == 0x640), "Mesh material shadow");
    CGS_STATIC_ASSERT((sizeof(DispatchMeshContext) == 0x654), "Mesh dispatch context");
}

// CgsShaderConstants.h:97
const u32 KU_INSTANCING_MATRIX_ARRAY_MAX = 5;

// CgsShaderConstants.h:641 / 642 / 701 - fixed table dimensions.
const u32 KU_MAX_SHADER_CONSTANTS = 50;
const u32 KU_MAX_SHADER_CONSTANTS_INTERNAL = 50;
const u32 KU_MAX_SHADER_CONSTANTS_DIRTY_LIST = 255;

// CgsShaderConstants.h:100
// File-static shadowing-policy flags (defined in CgsShaderConstants.cpp). The shadowing
// helpers (DivideExact / DivideRoundUp) are reconstructed by their own TUs; declared here
// only for completeness of the namespace.
namespace ShaderConstantShadowing
{
    // h:118; the PS3 expands it at :121 as the shift of an exact quotient.
    inline u32 DivideExact(u32 numerator, u32 denominator) { return numerator / denominator; }
    u32 DivideRoundUp(u32 luNumerator, u32 luDenominator);

    // The values are the template arguments in the mangled DecFIGS names of the ApplyConstants helpers.
    enum ShaderType
    {
        E_SHADER_TYPE_VERTEX = 0,
        E_SHADER_TYPE_PIXEL = 1
    };
}

// CgsShaderConstants.h:134
// One slot in the runtime ShaderConstantTable: the size metadata for a named constant
// plus, per shader stage (vertex=0/pixel=1), the address of its latest copy in the push
// buffer. Console-faithful: 12 bytes total (u16 @ 0, u8 @ 2, u8 @ 3, ShaderState[2] @ 4).
struct ShaderConstantTableElement
{
    // CgsShaderConstants.h:195
    // Per-shader-stage shadow record: the address where this constant's most recent value
    // was written into the push buffer. 4 bytes (one 32-bit pointer).
    struct ShaderState
    {
        // CgsShaderConstants.h:199
        const rw::math::vpu::Vector4* mpLatestCopyInPushBuffer;   // offset 0x00

        // CgsShaderConstants.h:206
        void Reset();
    };

    // CgsShaderConstants.h:137
    void Construct();

    // CgsShaderConstants.h:141
    void SetSize(u8 lu8SizeInBytes);

    // CgsShaderConstants.h:153
    const u32 GetSizeInBytes() const { return mu8SizeInBytes; }

    // CgsShaderConstants.h:159
    const u32 GetNumEntries() const { return mu8NumEntries; }

    // CgsShaderConstants.h:165
    const u16 GetSizeOfArrayInQw() const { return mu16SizeOfArrayInQw; }

    // CgsShaderConstants.h:171
    void SetNumEntries(u8 lu8NumEntries);

    // CgsShaderConstants.h:184
    u16 mu16SizeOfArrayInQw;        // offset 0x00
    // CgsShaderConstants.h:185
    u8  mu8SizeInBytes;             // offset 0x02
    // CgsShaderConstants.h:186
    u8  mu8NumEntries;              // offset 0x03
    // CgsShaderConstants.h:219
    ShaderState maShaderState[2];   // offset 0x04 (vertex/pixel) -> element size 12 bytes
};

// CgsShaderConstants.h:223
// The runtime shader-constant register. A fixed array of 50 named constants, parallel
// arrays of the latest dispatch-bin copy and debug name per constant, the per-internal-
// variable shadow state, a used-count, the active dispatch bin, and a dirty list that
// BeginFrame primes (all used constants) and AddDirtyConstantsToDispatchBin drains.
struct ShaderConstantTable
{
    // CgsShaderConstants.h:276
    void Construct();

    // CgsShaderConstants.h:283
    // First parameter is the table SLOT INDEX (asserted < KU_MAX_SHADER_CONSTANTS), not a
    // name hash: corrected from the DWARF prototype (AddShaderConstant(uint32_t luIndex,
    // const char*, uint8_t)) and the X360 asm, which uses a2 as the maConstants[] index.
    void AddShaderConstant(u32 luIndex, const char* lpcName, u8 lu8SizeInBytes);

    // CgsShaderConstants.h:304
    // luIndex is the table slot (DWARF: AddShaderConstantArray(uint32_t luIndex, const char*,
    // uint8_t luSizeOfEachEntryInBytes, uint8_t luNumEntries)). Defined in this TU.
    void AddShaderConstantArray(u32 luIndex, const char* lpcName, u8 lu8SizeOfEachEntryInBytes, u8 lu8NumEntries);

    // CgsShaderConstants.h:325-441 - the SetShaderConstantData overload family.
    void SetShaderConstantData(u32 luIndex, const float& lfValue);
    void SetShaderConstantData(u32 luIndex, Vector2 lValue);
    // The Vector3 / Vector4 / Matrix44 members are defined here, as DWARF places them (header lines :366 / :394 /
    // :424; the assert lines are the `li r5` values of ARTIST's out-of-line copies 0x827BACA8 / 0x822B32E8 /
    // 0x827BAD78). Every includer sees the bodies, which is what lets the XDK prove a caller's address-taken
    // locals do not escape through them (it pools identity temporaries and keeps vector locals in registers
    // across the calls, as WorldModule::SetupShaderConstantsBeforeRendering 0x827D1410 shows).
    //
    // Vector3 (ARTIST 0x827BACA8): the same body as the Vector4 form with :368 / :372 / :373, and the same single
    // 16-byte store (stvx128 of the parameter register); rw::math::vpu::Vector3 IS a 16-byte lane register with
    // an unused w.
    void SetShaderConstantData(u32 luIndex, Vector3 lValue)
    {
        CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
            "luIndex < mu8NumUsedConstants", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 368 /* ARTIST 0x827BACE4 */);

        Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
        CGS_ASSERT_AT(lpDest,
            "lpDest", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 372 /* ARTIST 0x827BAD18 */);
        CGS_ASSERT_AT(maConstants[luIndex].GetSizeInBytes() == 16u,
            "sizeof(lData) == maConstants[luIndex].GetSizeInBytes()", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 373 /* ARTIST 0x827BAD50 */);

        lpDest->mV = lValue.mV;
    }
    void SetShaderConstantData(u32 luIndex, Vector3Plus lValue);
    // Vector4 (ARTIST 0x822B32E8): bounds-check the slot, take a fresh destination in the active dispatch bin,
    // check the declared entry size matches the value being written, then store the 16-byte value
    // (CgsShaderConstants.h:396 / :400 / :401 assert sites).
    void SetShaderConstantData(u32 luIndex, Vector4 lValue)
    {
        CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
            "luIndex < mu8NumUsedConstants", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 396 /* ARTIST 0x822B3324 */);

        Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
        CGS_ASSERT_AT(lpDest,
            "lpDest", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 400 /* ARTIST 0x822B3358 */);
        CGS_ASSERT_AT(maConstants[luIndex].GetSizeInBytes() == 16u,
            "sizeof(lData) == maConstants[luIndex].GetSizeInBytes()", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 401 /* ARTIST 0x822B3390 */);

        *lpDest = lValue;
    }
    void SetShaderConstantData(u32 luIndex, Matrix33 lValue);
    // Matrix44 (ARTIST 0x827BAD78): four quad-words stored verbatim (declared size 64), the asserts on the header's
    // lines :426 / :430 / :431 (the last one names the parameter `lMatrix`). The parameter is Matrix44::InParam
    // (DWARF prints the typedef's target): ARTIST's callers pass the address of the caller's own matrix
    // (WorldModule::GenerateShadowMapDispatchLists 0x827C9C60 passes lCameraViewProjection's stack slot).
    void SetShaderConstantData(u32 luIndex, Matrix44::InParam lValue)
    {
        CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
            "luIndex < mu8NumUsedConstants", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 426 /* ARTIST 0x827BADB0 */);

        Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
        CGS_ASSERT_AT(lpDest,
            "lpDest", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 430 /* ARTIST 0x827BADE4 */);
        CGS_ASSERT_AT(maConstants[luIndex].GetSizeInBytes() == 64u,
            "sizeof(lMatrix) == maConstants[luIndex].GetSizeInBytes()", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 431 /* ARTIST 0x827BAE1C */);

        lpDest[0] = lValue.xAxis;
        lpDest[1] = lValue.yAxis;
        lpDest[2] = lValue.zAxis;
        lpDest[3] = lValue.wAxis;
    }
    void SetShaderConstantData(u32 luIndex, Matrix44Affine::InParam lValue);   // ARTIST callers pass the matrix itself in r5, no copy (0x822C4D60)

    // CgsShaderConstants.h:454-524 - the SetShaderConstantArrayData overload family.
    void SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Vector3* lpaValues);
    void SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Vector3Plus* lpaValues);
    // DecFIGS CgsShaderConstants.h:490. ARTIST 0x827FBD38/0x827FBD6C
    // inline this overload with the path at 0x820D4D18.
    void SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Vector4* lpVectors)
    {
        CGS_ASSERT_AT(luIndex < mu8NumUsedConstants, "luIndex < mu8NumUsedConstants",
                      CGS_ARTIST_SHADER_ARRAY_VECTOR4_FILE, 492);

        Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
        CGS_ASSERT_AT(lpDest, "lpDest",
                      CGS_ARTIST_SHADER_ARRAY_VECTOR4_FILE, 496);
        const u32 luNumEntries = maConstants[luIndex].GetNumEntries();
        FastNonOverlappedVectorMemcpy(lpDest, lpVectors, luNumEntries);
    }
    void SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Matrix44Affine* lpaValues);
    void SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Matrix44* lpaValues);

    // CgsShaderConstants.h:542
    void SetShaderConstantDataInverseOrthonormal(u32 luIndex, Matrix44Affine lValue);

    // CgsShaderConstants.h:559 / 569
    u32 GetShaderConstantSizeInBytes(u32 luIndex);
    u32 GetShaderConstantSizeInBytes_SupportArrays(u32 luIndex);

    // CgsShaderConstants.h:578
    // ARTIST expands it at 0x827ED980 and 0x827ED9F0 (assert line 580, path 0x820D4D18).
    const char* GetShaderConstantName(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < mu8NumUsedConstants, "luIndex < mu8NumUsedConstants",
                      CGS_ARTIST_SHADER_ARRAY_VECTOR4_FILE, 580);
        return mapConstantNames[luIndex];
    }

    // CgsShaderConstants.h:601
    ShaderConstantTable();

    // CgsShaderConstants.h:605 - defined in this TU.
    void BeginFrame(CgsGraphics::DispatchBin* lpDispatchBin);

    // CgsShaderConstants.h:608
    void EndFrame();

    // CgsShaderConstants.h:611 / 614
    void ResetShadowing();
    void ResetShadowingForDispatch();

    // CgsShaderConstants.h:618 / 621
    u8 GetNumDirtyConstants();
    u16 GetNumQWForDirtyHeaders()
    {
        const u16 lu16HeaderBytes = static_cast<u16>(((mu8NumDirtyConstants + 4) & ~3)
            + sizeof(Vector4*) * mu8NumDirtyConstants);
        return static_cast<u16>((lu16HeaderBytes + 15) / 16);
    }

    // CgsShaderConstants.h:625 - defined in this TU.
    void AddDirtyConstantsToDispatchBin(Vector4* lpBinHeaderSpace);

    // CgsShaderConstants.h:629
    void ReceiveDirtyConstantsFromDispatchBin(Vector4* lpBinHeaderSpace);

    // CgsShaderConstants.h:632 / 635 / 638
    void ClearDispatchThreadPointers();
    void ClearDirtyConstants() { mu8NumDirtyConstants = 0; }
    void SetAllConstantsDirty()
    {
        for (u32 luIndex = 0; luIndex < mu8NumUsedConstants; ++luIndex)
            mau8DirtyConstants[luIndex] = static_cast<u8>(luIndex);
        mu8NumDirtyConstants = mu8NumUsedConstants;
    }

    // CgsShaderConstants.h:667
    Vector4* UpdateShaderChangeTableAndGetConstantDestination(u32 luIndex);

private:
    // CgsShaderConstants.h:229 / 256 - private helpers (other TUs).
    void FastNonOverlappedVectorMemcpy(Vector4* lpDest, const rw::math::vpu::Vector4* lpSrc, u32 luNumQw);
    void SetMatrixFromAffine(Matrix44& lrDest, const rw::math::vpu::Matrix44Affine& lrAffine);

public:
    // ---- console-faithful member layout (raw byte offsets in the comments) ----

    // CgsShaderConstants.h:645
    ShaderConstantTableElement maConstants[KU_MAX_SHADER_CONSTANTS];                         // offset 0    (600 bytes)
    // CgsShaderConstants.h:646
    const rw::math::vpu::Vector4* mapLatestCopyInDispatchBin[KU_MAX_SHADER_CONSTANTS];       // offset 600  (200 bytes)
    // CgsShaderConstants.h:647
    char* mapConstantNames[KU_MAX_SHADER_CONSTANTS];                                         // offset 800  (200 bytes)
    // CgsShaderConstants.h:649
    ShaderConstantTableElement::ShaderState maConstantsForInternalVariables[KU_MAX_SHADER_CONSTANTS][2]; // offset 1000 (400 bytes)
    // CgsShaderConstants.h:653
    u8 mu8NumUsedConstants;                                                                  // offset 1400
    // CgsShaderConstants.h:663  (3 bytes of pointer-alignment padding after mu8NumUsedConstants)
    CgsGraphics::DispatchBin* mpDispatchBin;                                                  // offset 1404
    // CgsShaderConstants.h:699
    u8 mu8NumDirtyConstants;                                                                  // offset 1408
    // CgsShaderConstants.h:702
    u8 mau8DirtyConstants[KU_MAX_SHADER_CONSTANTS_DIRTY_LIST];                                // offset 1409 (255 bytes)
};

// CgsShaderConstants.h:655 - the single global table instance.
extern ShaderConstantTable sShaderConstantTable;

// CgsShaderConstants.h:805
// On-disk "external" (named) shader-constant block, streamed in with a material/shader
// technique resource. FixUp relocates the three internal pointers (instance data, name
// array, program handles) by the load base and, for the name array, every name pointer.
// Console-faithful: 4 words (count @ 0, instance-data ptr @ 4, name-array ptr @ 8,
// program-handle ptr @ 12).
struct ShaderConstantsExternal
{
    // CgsShaderConstants.h:810 / 814 / 818
    u32 FixUp(const renderengine::ProgramBuffer* lpVertexProgramBuffer);
    u32 FixUp(u8* lpBaseData);
    u32 FixDown(u8* lpBaseData);

    // CgsShaderConstants.h:825
    Vector4* AddToDispatchBinFromStatePointers(CgsGraphics::DispatchObjectContext* lpContext, Vector4* lpDest, Vector4**& lrpStatePointers) const;

    // CgsShaderConstants.h:831 / 837
    void DispatchPixelShaderConstants(Vector4** lppConstants, bool lbShaderHasChanged, const renderengine::ProgramBuffer* lpProgramBuffer) const;
    void DispatchVertexShaderConstants(Vector4** lppConstants, bool lbShaderHasChanged, const renderengine::ProgramBuffer* lpProgramBuffer) const;

    // CgsShaderConstants.h:840
    u32 GetNumConstantInstances() const { return muNumConstantsInstances; }

    // CgsShaderConstants.h:843 / 844 / 845
    bool GetValue(const char* lpName, Vector4& lrOutValue) const;
    bool GetConstant(const char* lpName, renderengine::ProgramVariableHandle*& lrpOutHandle, u32& lrOutIndex) const;
    bool HasShaderConstant(const char* lpName) const;

    // ---- console-faithful member layout ----

    // CgsShaderConstants.h:849
    u32 muNumConstantsInstances;                                  // word 0 (offset 0x00) - element count
    // CgsShaderConstants.h:850
    u32* mppaConstantsInstanceData;                               // word 1 (offset 0x04) - per-instance constant data
    // CgsShaderConstants.h:851
    const char** mppacNames;                                      // word 2 (offset 0x08) - relocated; each name relocated too
    // CgsShaderConstants.h:856
    renderengine::ProgramVariableHandle* mpaProgramStateHandles;  // word 3 (offset 0x0C) - per-instance program handles
};
CGS_STATIC_ASSERT((sizeof(ShaderConstantsExternal) == 16), "Serialized external constants");

// CgsShaderConstants.h:861
// On-disk "internal" (engine, hash-keyed) shader-constant block. Same shape as External
// but with one extra pointer array (per-instance sizes), so FixUp relocates four internal
// pointers. Console-faithful: 5 words (count @ 0, sizes @ 4, instance-data @ 8,
// name-hashes @ 12, program-handles @ 16); the element walk is over word 2.
struct ShaderConstantsInternal
{
    // CgsShaderConstants.h:867 / 871 / 875
    u32 FixUp(const renderengine::ProgramBuffer* lpVertexProgramBuffer, const CgsGraphics::ShaderConstantHashTable* lpConstantHashTable);
    u32 FixUp(u8* lpBaseData);
    u32 FixDown(u8* lpBaseData);

    // CgsShaderConstants.h:882 / 889
    void DispatchPixelShaderConstants(s8 li8NumConstants, const ShaderConstantHandle* lpaHandles, bool lbShaderHasChanged, const renderengine::ProgramBuffer* lpProgramBuffer) const;
    void DispatchVertexShaderConstants(s8 li8NumConstants, const ShaderConstantHandle* lpaHandles, bool lbShaderHasChanged, const renderengine::ProgramBuffer* lpProgramBuffer) const;

    // CgsShaderConstants.h:894 / 900
    bool GetValue(const u32& lrConstantNameHash, Vector4& lrOutValue) const;
    bool GetConstant(const u32& lrConstantNameHash, renderengine::ProgramVariableHandle*& lrpOutHandle, u32& lrOutIndex) const;

    // ---- console-faithful member layout ----

    // CgsShaderConstants.h:904
    u32 muNumConstantsInstances;                                  // word 0 (offset 0x00) - element count
    // CgsShaderConstants.h:905
    u32* mpauConstantsInstanceSize;                                 // word 1 (offset 0x04) - per-instance sizes
    // CgsShaderConstants.h:906
    u32** mppaConstantsInstanceData;                               // word 2 (offset 0x08)
    // CgsShaderConstants.h:907
    u32* mpauNamesHash;                                             // word 3 (offset 0x0C) - per-instance name hashes
    // CgsShaderConstants.h:912
    renderengine::ProgramVariableHandle* mpaProgramStateHandles;   // word 4 (offset 0x10)
};
CGS_STATIC_ASSERT((sizeof(ShaderConstantsInternal) == 20), "Serialized internal constants");

// CgsShaderConstants.h:1044 (DWARF)
// The CPU-side ("material animation") constant block. Unlike External/Internal this is
// name-keyed and carries a back-pointer to the ICPUShader that produced it (nulled by
// FixUp; only ever stored/relocated, never dereferenced by these functions, so a forward
// declaration suffices). FixUp relocates the instance-data and name arrays by the load
// base; GetSizeOf computes the serialised size; GetValue does the linear name lookup;
// ShouldSerialise gates on a non-zero "AnimDuration" constant.
class ICPUShader;   // pointer-only member (nulled by FixUp); homed in the shader SDK.

struct ShaderConstantsCPU
{
    // CgsShaderConstants.h:1056..1059 (PS3). ARTIST ObjectToMeshJob::ExecuteImplementation 0x827FF3E8..0x827FF414 clears
    // the four words in this order.
    ShaderConstantsCPU()
    {
        muNumConstantsInstances = 0;
        mppaConstantsInstanceData = 0;
        mppacNames = 0;
        mpCPUShader = 0;
    }

    // CgsShaderConstants.h:1006 / 1028 / 1038 / 1043
    u32  FixUp(u8* lpBaseData);
    bool GetValue(const char* lpName, Vector4& lrOutValue) const;
    u32  GetSizeOf(u32 luCurrentSize) const;
    bool ShouldSerialise() const;
    // Inlined in ARTIST 827FBB70..88 and 827F3A40..74 / 827F68EC..6920.
    void SetCPUShader(ICPUShader* lpShader, const CgsGraphics::MaterialAssembly* lpMaterial);
    void Dispatch(f32 lfTime, const CgsGraphics::MaterialAssembly* lpMaterial,
                  CgsGraphics::MaterialTechnique* lpTechnique) const;

    // ---- console-faithful member layout (DWARF CgsShaderConstants.h:1047-1050) ----
    // CgsShaderConstants.h:1047
    ICPUShader* mpCPUShader; // word 0 (offset 0x00)
    // CgsShaderConstants.h:1048
    u32          muNumConstantsInstances;     // word 1 (offset 0x04) - element count
    // CgsShaderConstants.h:1049
    u32** mppaConstantsInstanceData; // word 2 (offset 0x08)
    // CgsShaderConstants.h:1050
    const char** mppacNames; // word 3 (offset 0x0C)
};
CGS_STATIC_ASSERT((sizeof(ShaderConstantsCPU) == 16), "Serialized CPU constants");

namespace CgsGraphics { extern ShaderConstantTable mShaderConstantTable; }



// ARTIST 822A08F8 copies whole vector registers in groups of eight.
inline void ShaderConstantTable::FastNonOverlappedVectorMemcpy(Vector4* lpDest,
    const rw::math::vpu::Vector4* lpSrc, u32 luNumQw)
{
    CGS_ASSERT_AT(luNumQw > 0, "luNumConstants > 0", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 233);

    u32 luGroups = (luNumQw + 7) >> 3;
    switch (luNumQw & 7)
    {
    case 0:
        do
        {
            *lpDest++ = *lpSrc++;
        case 7:
            *lpDest++ = *lpSrc++;
        case 6:
            *lpDest++ = *lpSrc++;
        case 5:
            *lpDest++ = *lpSrc++;
        case 4:
            *lpDest++ = *lpSrc++;
        case 3:
            *lpDest++ = *lpSrc++;
        case 2:
            *lpDest++ = *lpSrc++;
        case 1:
            *lpDest++ = *lpSrc++;
        }
        while (--luGroups);
    }
}

// DecFIGS CgsShaderConstants.h:472 and the BrnEntityModuleUnity/BrnTrafficUnity
// call lists identify the Vector3Plus overload at ARTIST 0x822B3458.
inline void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Vector3Plus* lpVectors)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
        "luIndex < mu8NumUsedConstants", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 474 /* ARTIST 0x822B348C */);

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    CGS_ASSERT_AT(lpDest,
        "lpDest", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 478 /* ARTIST 0x822B34C0 */);

    const u32 luNumEntries = maConstants[luIndex].GetNumEntries();
    // ARTIST 0x822B34D8/0x822B34F4 forwards the unchanged Vector3Plus pointer
    // to the Vector4 quad-word copy (DecFIGS CgsShaderConstants.h:229).
    FastNonOverlappedVectorMemcpy(lpDest,
        reinterpret_cast<const rw::math::vpu::Vector4*>(lpVectors), luNumEntries);
}

// ARTIST 0x827BAE60 copies the declared array of full matrices into the dispatch bin.
inline void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Matrix44* lpaValues)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants, "luIndex < mu8NumUsedConstants",
                  CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 526);

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    Matrix44* lpDestMatrix = reinterpret_cast<Matrix44*>(lpDest);
    for (u32 luIndexInArray = 0; luIndexInArray < maConstants[luIndex].GetNumEntries(); ++luIndexInArray)
    {
        lpDestMatrix[luIndexInArray] = lpaValues[luIndexInArray];
    }
}

// DWARF CgsShaderConstants.h:256, locals :265 / :266. The shader reads four float4 rows: the affine matrix's x, y and z lanes
// with the implicit fourth column (0, 0, 0, 1). ARTIST expands it in SetShaderConstantData (0x822B3408..0x822B344C).
inline void ShaderConstantTable::SetMatrixFromAffine(Matrix44& lOutput, const rw::math::vpu::Matrix44Affine& lInput)
{
    rw::math::vpu::VectorIntrinsic zero = __vspltisw(0);
    rw::math::vpu::VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
    lOutput.xAxis.mV = __vrlimi(lInput.xAxis.mV, zero, 1, 0);
    lOutput.yAxis.mV = __vrlimi(lInput.yAxis.mV, zero, 1, 0);
    lOutput.zAxis.mV = __vrlimi(lInput.zAxis.mV, zero, 1, 0);
    lOutput.wAxis.mV = __vrlimi(lInput.wAxis.mV, one, 1, 0);
}

// ARTIST 0x827FB918 converts each entry in the declared affine matrix array.
inline void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Matrix44Affine* lpaValues)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants, "luIndex < mu8NumUsedConstants",
                  "..\\..\\..\\GameShared\\GameClasses\\Graphics\\CgsShaderConstants.h", 508);

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    Matrix44* lpDestMatrix = reinterpret_cast<Matrix44*>(lpDest);
    for (u32 luIndexInArray = 0; luIndexInArray < maConstants[luIndex].GetNumEntries(); ++luIndexInArray)
    {
        SetMatrixFromAffine(lpDestMatrix[luIndexInArray], lpaValues[luIndexInArray]);
    }
}

// @ 0x822B33B8 (the X360's `sub_822B33B8`, called as the world transform setter from
// WorldEntityModule::RenderInstance) -- SetShaderConstantData(u32, Matrix44Affine).
// Widens the three-row affine into a full Matrix44: rows 0..2 get their w lane forced
// to 0 and row 3 (the translation) gets w = 1. That is exactly the asm's four
// vrlimi128 inserts (a zero vector into rows 0..2, vcfsx-produced 1.0f into row 3).
inline void ShaderConstantTable::SetShaderConstantData(u32 luIndex, Matrix44Affine::InParam lValue)
{
    if (!(luIndex < mu8NumUsedConstants))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("luIndex < mu8NumUsedConstants", CGS_ASSERT_LOCATION(CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 443));
        CgsDev::Assert::EndAssert();
    }

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);

    Matrix44* lpDestMatrix = reinterpret_cast<Matrix44*>(lpDest);   // DWARF :446
    SetMatrixFromAffine(*lpDestMatrix, lValue);
}



// CgsShaderConstants.cpp:141 (decl) / X360 @ 0x823F4170
// Set the per-entry size in bytes, then recompute the cached array size in quadwords.
// luNumQwInArray = (mu8NumEntries * mu8SizeInBytes) / 16 (1 qw == 16 bytes). The u8*u8
// product promotes to signed int, so the X360 emits a signed /16 (the v4<0 && (v4&0xF)
// round-toward-zero adjust in the pseudocode); plain `/ 16` reproduces it exactly. Assert
// the result fits the u16 cache field, then store it.
inline void ShaderConstantTableElement::SetSize(u8 lu8SizeInBytes)
{
    mu8SizeInBytes = lu8SizeInBytes;

    const u32 luNumQwInArray = (mu8NumEntries * mu8SizeInBytes) / 16;
    CGS_ASSERT_AT(luNumQwInArray <= 0xFFFF,
        "luNumQwInArray <= 0xFFFF", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 148);
    mu16SizeOfArrayInQw = static_cast<u16>(luNumQwInArray);
}

// CgsShaderConstants.cpp:171 (decl) / X360 @ 0x823F41E8
// Set the entry count, then recompute the cached array size in quadwords. Identical body to
// SetSize except for which byte field is written first; same signed (mu8NumEntries *
// mu8SizeInBytes) / 16 idiom, same u16 fit assert, same store.
inline void ShaderConstantTableElement::SetNumEntries(u8 lu8NumEntries)
{
    mu8NumEntries = lu8NumEntries;

    const u32 luNumQwInArray = (mu8NumEntries * mu8SizeInBytes) / 16;
    CGS_ASSERT_AT(luNumQwInArray <= 0xFFFF,
        "luNumQwInArray <= 0xFFFF", CGS_ARTIST_ABS_CGSSHADERCONSTANTS_H_FILE, 178);
    mu16SizeOfArrayInQw = static_cast<u16>(luNumQwInArray);
}
