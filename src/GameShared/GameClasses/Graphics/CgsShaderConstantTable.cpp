#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h" // DispatchBin::AllocateMemoryFast
#include "rw/math/vpu/types.h"                             // rw::math::vpu::Vector4
#include <cstring>                                         // strlen
#include <new>
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsShaderConstants.h"
static const char KAC_ARTIST_ASSERT_FILE[] =
    "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsShaderConstants.h";


// CgsShaderConstantTable.cpp - the runtime-side ShaderConstantTable methods that
// build and update the per-frame named-constant register:
//   * AddShaderConstantArray                          @ 0x823F44E8
//   * FastNonOverlappedVectorMemcpy                   @ 0x822A08F8
//   * SetShaderConstantArrayData (Vector4* overload)  @ 0x822B3458
//   * UpdateShaderChangeTableAndGetConstantDestination @ 0x822A0A20
//
// Reconstructed from the BURNOUT_X360_ARTIST.XEX disassembly (authoritative for member
// store order / offsets) cross-checked against the PS3 DWARF (CgsShaderConstants.h param
// names: luIndex / luSizeOfEachEntryInBytes / luNumEntries / luNumConstants) and the
// LegacySrc reference body for AddShaderConstantArray (the new char[strlen+1] + strcpy name
// store). The ShaderConstantTableElement / ShaderConstantTable layout lives in the owning
// header CgsShaderConstants.h; SetSize / SetNumEntries are bodied in CgsShaderConstants.cpp
// (same logical TU, separate object). The byte offsets in the X360 pseudocode (e.g.
// 4*(index+200) for the name array @ 800, 12*index for maConstants[index], 4*(index+150)
// for mapLatestCopyInDispatchBin @ 600, 0x578/0x580/0x581 for the used-count / dirty-count
// / dirty-list) all resolve to the named members below.

// ARTIST 823F44E8: register a named constant array in the native table.
// Name buffers use the XDK array-allocation entry at 82C08C00.
void ShaderConstantTable::AddShaderConstantArray(u32 luIndex, const char* lpcName,
    u8 lu8SizeOfEachEntryInBytes, u8 lu8NumEntries)
{
    CGS_ASSERT_AT(luIndex < KU_MAX_SHADER_CONSTANTS, "luIndex < KU_MAX_SHADER_CONSTANTS",
                  KAC_ARTIST_ASSERT_FILE, 306);
    CGS_ASSERT_AT(lu8NumEntries, "luNumEntries", KAC_ARTIST_ASSERT_FILE, 307);

    char* const lpHeapName = static_cast<char*>(::operator new[](strlen(lpcName) + 1));
    CgsCore::StrCpy(lpHeapName, static_cast<u32>(strlen(lpcName)) + 1, lpcName);
    mapConstantNames[luIndex] = lpHeapName;
    maConstants[luIndex].SetSize(lu8SizeOfEachEntryInBytes);
    maConstants[luIndex].SetNumEntries(lu8NumEntries);
    ++mu8NumUsedConstants;
    CGS_ASSERT_AT(mu8NumUsedConstants < KU_MAX_SHADER_CONSTANTS,
                  "mu8NumUsedConstants < KU_MAX_SHADER_CONSTANTS", KAC_ARTIST_ASSERT_FILE, 318);
}

// ARTIST 822A08F8 copies whole vector registers in groups of eight.
void ShaderConstantTable::FastNonOverlappedVectorMemcpy(Vector4* lpDest,
    const rw::math::vpu::Vector4* lpSrc, u32 luNumQw)
{
    CGS_ASSERT_AT(luNumQw > 0, "luNumConstants > 0", KAC_ARTIST_ASSERT_FILE, 233);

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

// Copy an array constant's source data into its freshly-allocated dispatch-bin destination.
// Bounds-checks the slot index, allocates/records the destination via
// UpdateShaderChangeTableAndGetConstantDestination, asserts it is non-null, then copies
// maConstants[luIndex].mu8NumEntries quad-words. (DWARF: the Vector4* overload @ 0x822B3458;
// the 4th memcpy arg is the per-element entry count read from maConstants[luIndex] offset 3.)
void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Vector4* lpaValues)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
        "luIndex < mu8NumUsedConstants", KAC_ARTIST_ASSERT_FILE, 474 /* ARTIST 0x822B348C */);


    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    CGS_ASSERT_AT(lpDest,
        "lpDest", KAC_ARTIST_ASSERT_FILE, 478 /* ARTIST 0x822B34C0 */);

    FastNonOverlappedVectorMemcpy(lpDest, lpaValues, maConstants[luIndex].GetNumEntries());
}

// DecFIGS CgsShaderConstants.h:472; RenderRaceCar822CFE60 calls the same
// ARTIST822B3458 copy body with its native Vector3Plus array. Preserve all bits
// in each quad-word, including the Plus lane, through the genuine SDK type.
void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Vector3Plus* lpaValues)
{
    CGS_ASSERT(luIndex < mu8NumUsedConstants, "luIndex < mu8NumUsedConstants");

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    CGS_ASSERT(lpDest, "lpDest");

    const u32 luNumQw = maConstants[luIndex].GetNumEntries();
    CGS_ASSERT(luNumQw > 0, "luNumConstants > 0");
    for (u32 luEntry = 0; luEntry < luNumQw; ++luEntry)
        lpDest[luEntry].mV = lpaValues[luEntry].mV;
}

// ARTIST 0x827BAE60 copies the declared array of full matrices into the dispatch bin.
void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Matrix44* lpaValues)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants, "luIndex < mu8NumUsedConstants",
                  KAC_ARTIST_ASSERT_FILE, 526);

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    Matrix44* lpDestMatrix = reinterpret_cast<Matrix44*>(lpDest);
    for (u32 luIndexInArray = 0; luIndexInArray < maConstants[luIndex].GetNumEntries(); ++luIndexInArray)
    {
        lpDestMatrix[luIndexInArray] = lpaValues[luIndexInArray];
    }
}

// The shader consumes four float4 rows. Preserve the affine matrix's XYZ lanes
// and supply the implicit fourth column (0, 0, 0, 1).
inline void ShaderConstantTable::SetMatrixFromAffine(
    Matrix44& lrDest, const rw::math::vpu::Matrix44Affine& lrAffine)
{
    const rw::math::vpu::VectorIntrinsic lvZero = __vspltisw(0);
    const rw::math::vpu::VectorIntrinsic lvOne = __vcfsx(__vspltisw(1), 0);
    lrDest.xAxis.mV = __vrlimi(lrAffine.xAxis.mV, lvZero, 1, 0);
    lrDest.yAxis.mV = __vrlimi(lrAffine.yAxis.mV, lvZero, 1, 0);
    lrDest.zAxis.mV = __vrlimi(lrAffine.zAxis.mV, lvZero, 1, 0);
    lrDest.wAxis.mV = __vrlimi(lrAffine.wAxis.mV, lvOne, 1, 0);
}

// ARTIST 0x827FB918 converts each entry in the declared affine matrix array.
void ShaderConstantTable::SetShaderConstantArrayData(u32 luIndex, const rw::math::vpu::Matrix44Affine* lpaValues)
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

// Record that constant luIndex changed this frame and hand back a fresh destination for its
// value in the active dispatch bin. Appends luIndex to the dirty list, allocates
// mu16SizeOfArrayInQw quad-words from the bin, stores that pointer as the constant's latest
// dispatch-bin copy, and bumps the dirty count. (X360: dirty list @ 0x581 == mau8DirtyConstants,
// count @ 0x580, latest-copy array @ 600 == mapLatestCopyInDispatchBin, used-count @ 0x578.)
Vector4* ShaderConstantTable::UpdateShaderChangeTableAndGetConstantDestination(u32 luIndex)
{
    if (!(luIndex < mu8NumUsedConstants))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("luIndex < mu8NumUsedConstants", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 670));
        CgsDev::Assert::EndAssert();
    }

    const ShaderConstantTableElement* const lpConstant = &maConstants[luIndex];
    const u8 lu8NumDirtyConstants = mu8NumDirtyConstants;
    if (!(lu8NumDirtyConstants < KU_MAX_SHADER_CONSTANTS_DIRTY_LIST))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mu8NumDirtyConstants < KU_MAX_SHADER_CONSTANTS_DIRTY_LIST", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 678));
        CgsDev::Assert::EndAssert();
    }

    const u32 luNumQuadWords = lpConstant->GetSizeOfArrayInQw();
    mau8DirtyConstants[lu8NumDirtyConstants] = static_cast<u8>(luIndex);

    Vector4* lpConstantsInDispatchBin =
        static_cast<Vector4*>(mpDispatchBin->AllocateMemoryFast(luNumQuadWords));
    mapLatestCopyInDispatchBin[luIndex] = lpConstantsInDispatchBin;
    mu8NumDirtyConstants = static_cast<u8>(lu8NumDirtyConstants + 1);

    return lpConstantsInDispatchBin;
}

// @ 0x827EDDC8 -- ShaderConstantTable::ShaderConstantTable.
//
// Clears all 50 element records (size 0, one entry, no cached array size) and their
// debug-name slots, zeroes the used/dirty counts, then registers the eight constants
// the ENGINE owns. The remaining 27 are registered by BrnRendererModule::Construct
// @0x8240A778 (the game-side set: view position, key light, fog, shadow map, the
// per-vehicle blocks and the two irradiance quadrics).
ShaderConstantTable::ShaderConstantTable()
{
    mu8NumUsedConstants = 0;

    for (u32 luIndex = 0; luIndex < KU_MAX_SHADER_CONSTANTS; ++luIndex)
    {
        mapConstantNames[luIndex]                = 0;
        maConstants[luIndex].mu8SizeInBytes      = 0;
        maConstants[luIndex].mu8NumEntries       = 1;
        maConstants[luIndex].mu16SizeOfArrayInQw = 0;
    }

    AddShaderConstant(0u, "world",          64);
    AddShaderConstant(1u, "view",           64);
    AddShaderConstant(2u, "projection",     64);
    AddShaderConstant(3u, "viewProjection", 64);
    AddShaderConstant(4u, "worldViewProj",  64);
    AddShaderConstant(5u, "viewInverse",    64);
    AddShaderConstantArray(6u, "InstancingMatrixArray", 64, 5);
    AddShaderConstantArray(7u, "InstancingIndexArray",  16, 5);

    mu8NumDirtyConstants = 0;
}

// ARTIST 823F4260: register one named constant in the native table.
void ShaderConstantTable::AddShaderConstant(u32 luIndex, const char* lpcName, u8 lu8SizeInBytes)
{
    CGS_ASSERT_AT(luIndex < KU_MAX_SHADER_CONSTANTS, "luIndex < KU_MAX_SHADER_CONSTANTS",
                  KAC_ARTIST_ASSERT_FILE, 285);

    char* const lpHeapName = static_cast<char*>(::operator new[](strlen(lpcName) + 1));
    CgsCore::StrCpy(lpHeapName, static_cast<u32>(strlen(lpcName)) + 1, lpcName);
    mapConstantNames[luIndex] = lpHeapName;
    maConstants[luIndex].SetSize(lu8SizeInBytes);
    maConstants[luIndex].SetNumEntries(1);
    ++mu8NumUsedConstants;
    CGS_ASSERT_AT(mu8NumUsedConstants < KU_MAX_SHADER_CONSTANTS,
                  "mu8NumUsedConstants < KU_MAX_SHADER_CONSTANTS", KAC_ARTIST_ASSERT_FILE, 296);
}

// @ 0x822B32E8 -- SetShaderConstantData(u32, Vector4). Bounds-check the slot, take a
// fresh destination in the active dispatch bin, check the declared entry size matches
// the value being written, then store the 16-byte value.
// (CgsShaderConstants.h:396 / :400 / :401 assert sites.)
void ShaderConstantTable::SetShaderConstantData(u32 luIndex, Vector4 lValue)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
        "luIndex < mu8NumUsedConstants",
            KAC_ARTIST_ASSERT_FILE, 396 /* ARTIST 0x822B3324 */);


    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    CGS_ASSERT_AT(lpDest,
        "lpDest", KAC_ARTIST_ASSERT_FILE, 400 /* ARTIST 0x822B3358 */);
    CGS_ASSERT_AT(maConstants[luIndex].GetSizeInBytes() == 16u,
        "sizeof(lData) == maConstants[luIndex].GetSizeInBytes()",
            KAC_ARTIST_ASSERT_FILE, 401 /* ARTIST 0x822B3390 */);


    *lpDest = lValue;
}

// @ 0x827BACA8 -- SetShaderConstantData(u32, Vector3) (DWARF CgsShaderConstants.h:366): the same
// body as the Vector4 form with the header's lines :368 / :372 / :373 (ARTIST 0x827BACDC /
// 0x827BAD10 / 0x827BAD48 load them into r5), and the same single 16-byte store (stvx128 of the
// parameter register). rw::math::vpu::Vector3 IS a 16-byte lane register with an unused w.
void ShaderConstantTable::SetShaderConstantData(u32 luIndex, Vector3 lValue)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
        "luIndex < mu8NumUsedConstants", KAC_ARTIST_ASSERT_FILE, 368 /* ARTIST 0x827BACE4 */);

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    CGS_ASSERT_AT(lpDest,
        "lpDest", KAC_ARTIST_ASSERT_FILE, 372 /* ARTIST 0x827BAD18 */);
    CGS_ASSERT_AT(maConstants[luIndex].GetSizeInBytes() == 16u,
        "sizeof(lData) == maConstants[luIndex].GetSizeInBytes()", KAC_ARTIST_ASSERT_FILE, 373 /* ARTIST 0x827BAD50 */);

    lpDest->mV = lValue.mV;
}

// @ 0x827BAD78 -- SetShaderConstantData(u32, Matrix44) (DWARF CgsShaderConstants.h:424): four
// quad-words stored verbatim (declared size 64), the asserts on the header's lines :426 / :430 /
// :431 (ARTIST 0x827BADAC / 0x827BADE0 / 0x827BAE18; the last one names the parameter
// `lMatrix`). The parameter is Matrix44::InParam (DWARF prints the typedef's target): ARTIST's
// callers pass the address of the caller's own matrix (WorldModule::GenerateShadowMapDispatchLists
// 0x827C9C60 passes lCameraViewProjection's stack slot, the same one it hands the dispatch feeds).
void ShaderConstantTable::SetShaderConstantData(u32 luIndex, Matrix44::InParam lValue)
{
    CGS_ASSERT_AT(luIndex < mu8NumUsedConstants,
        "luIndex < mu8NumUsedConstants", KAC_ARTIST_ASSERT_FILE, 426 /* ARTIST 0x827BADB0 */);

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);
    CGS_ASSERT_AT(lpDest,
        "lpDest", KAC_ARTIST_ASSERT_FILE, 430 /* ARTIST 0x827BADE4 */);
    CGS_ASSERT_AT(maConstants[luIndex].GetSizeInBytes() == 64u,
        "sizeof(lMatrix) == maConstants[luIndex].GetSizeInBytes()", KAC_ARTIST_ASSERT_FILE, 431 /* ARTIST 0x827BAE1C */);

    lpDest[0] = lValue.xAxis;
    lpDest[1] = lValue.yAxis;
    lpDest[2] = lValue.zAxis;
    lpDest[3] = lValue.wAxis;
}

// @ 0x822B33B8 (the X360's `sub_822B33B8`, called as the world transform setter from
// WorldEntityModule::RenderInstance) -- SetShaderConstantData(u32, Matrix44Affine).
// Widens the three-row affine into a full Matrix44: rows 0..2 get their w lane forced
// to 0 and row 3 (the translation) gets w = 1. That is exactly the asm's four
// vrlimi128 inserts (a zero vector into rows 0..2, vcfsx-produced 1.0f into row 3).
void ShaderConstantTable::SetShaderConstantData(u32 luIndex, Matrix44Affine lValue)
{
    if (!(luIndex < mu8NumUsedConstants))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("luIndex < mu8NumUsedConstants", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 443));
        CgsDev::Assert::EndAssert();
    }

    Vector4* lpDest = UpdateShaderChangeTableAndGetConstantDestination(luIndex);

    SetMatrixFromAffine(*reinterpret_cast<Matrix44*>(lpDest), lValue);
}

// ARTIST 827E8E50. Clear both stage shadows for each used constant.
void ShaderConstantTable::ResetShadowingForDispatch()
{
    for (u32 i = 0; i < mu8NumUsedConstants; ++i)
    {
        for (u32 stage = 0; stage < 2; ++stage)
        {
            maConstants[i].maShaderState[stage].mpLatestCopyInPushBuffer = 0;
            maConstantsForInternalVariables[i][stage].mpLatestCopyInPushBuffer = 0;
        }
    }
}

#undef CGS_ARTIST_FILE
