#ifndef GAMESOURCE_RESOURCE_SHAREDIO_BRNASSETIDS_H
#define GAMESOURCE_RESOURCE_SHAREDIO_BRNASSETIDS_H

#include <stdlib.h>   // atoi
#include <string.h>
#include "types.hpp"
#include "BrnCommonTypes.h"   // CgsID (typedef u64)
#include "GameShared/GameClasses/Core/CgsID.h"             // CgsIDCompress, KI_CGSID_STRING_LEN
#include "GameShared/GameClasses/Core/CgsStringUtils.h"    // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT_AT, CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (the streamed assert message)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"   // CgsResource::ID (MakeCollisionIdListResourceId)

// ============================================================================
// GameSource/Resource/SharedIO/BrnAssetIds.h
//
// BrnResource asset-id factory free functions. These build a packed CgsID
// (base-40, see CgsID.h) for a named runtime asset so the streaming system can
// key a resource by id rather than by raw string.
//
// Recovered from the X360 ARTIST build (the baked assert file paths name this
// header verbatim, e.g.
//   "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\resource\\sharedio\\../BrnAssetIds.h").
// The Hex-Rays prototypes carry extra trailing int/__int64 parameters; the asm
// only ever consumes the leading name/index argument, so those are IDA-invented
// garbage (the call sites pass a single argument) and are dropped here.
//
//   MakeVehicleId        @ 0x8229FB50  -> CgsIDCompress("VEH_<name>")
//   MakeTrafficVehicleId @ 0x8274F130  -> CgsIDCompress("TVEH<name>")
//   MakeTrackUnitId      @ 0x8229FC30  -> packed id for a numbered track unit
//
// The three factories are header-inline members: DWARF homes them in this header
// (BrnAssetIds.h:272 / :290 / :362) and lists their locals under BrnAssetIds.h line
// numbers in the BrnEntityModuleUnity / BrnTrafficUnity / BrnTrafficUnity2 /
// BrnWorldUnity compile units, and ARTIST keeps one out-of-line copy of each (the
// asserts' file string is this header). Each assert carries its header line
// (274 / 292 / 372 / 373) as a literal.
// ============================================================================

#ifndef CGS_ARTIST_BRNASSETIDS_H_FILE
#define CGS_ARTIST_BRNASSETIDS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\resource\\sharedio\\../BrnAssetIds.h"
#endif

namespace BrnResource
{

// ADDITIVE GROW: the asset-set selector. DWARF home BrnAssetIds.h:33 (this header).
// A resource request names which slice(s) of an asset to act on. Consumed as a 4-byte
// enum field (meType) by the GameData IO event payloads. Values from the DecFIGS DWARF.
enum EAssetSet
{
    E_ASSETSET_GRAPHICS    = 0,
    E_ASSETSET_PHYSICS     = 1,
    E_ASSETSET_SOUND       = 2,
    E_ASSETSET_DATA        = 3,
    E_ASSETSET_ATTRIBS     = 4,
    E_ASSETSET_ALL         = 5,
    E_ASSETSET_FORCE_DWORD = 0xFFFFFFFF
};

// DWARF BrnAssetIds.h:214 / :229 / :200, each inlined by its only user, PropEntityModule::PreSceneUpdate.
// 0x8230A154..0x8230A178.
inline CgsID MakePropGraphicsListId(s32 liZoneId)
{
    char lacFullName[KI_CGSID_STRING_LEN];                                          // :216
    CgsCore::SPrintf(lacFullName, KI_CGSID_STRING_LEN, "PRP_GL__%d", liZoneId);
    return CgsIDCompress(lacFullName);
}

// 0x8230AF8C..0x8230AF9C.
inline s32 GetZoneIdFromPropGraphicsId(CgsID lId)
{
    char lacFullName[KI_CGSID_STRING_LEN];                                          // :231
    CgsIDUnCompress(lId, lacFullName);
    return atoi(&lacFullName[8]);
}

// 0x8230B478..0x8230B488.
inline s32 GetZoneIdFromPropInstancesId(CgsID lId)
{
    char lacFullName[KI_CGSID_STRING_LEN];                                          // :202
    CgsIDUnCompress(lId, lacFullName);
    return atoi(&lacFullName[9]);
}

// Build the CgsID for a player/race vehicle from its <=8-char asset name. X360
// asserts the name is at most 8 characters ("Vehicle name too long"), formats
// "VEH_<name>" into a 13-byte buffer (KI_CGSID_STRING_LEN) and compresses it.
// DWARF BrnAssetIds.h:272 (locals lStrStream :274, lacFullName :275).
inline CgsID MakeVehicleId(const char* lpcVehicleName)
{
    CGS_ASSERT_STREAM_AT(strlen(lpcVehicleName) <= 8, "Vehicle name too long\n",
                         CGS_ARTIST_BRNASSETIDS_H_FILE, 274);

    char lacFullName[KI_CGSID_STRING_LEN];
    CgsCore::SPrintf(lacFullName, KI_CGSID_STRING_LEN, "VEH_%s", lpcVehicleName);
    return CgsIDCompress(lacFullName);
}

// Build the CgsID for a traffic vehicle from its <=8-char asset name. As
// MakeVehicleId but with the "TVEH" prefix; on the over-length assert the X360
// also streams the offending name (a null name streams as "<NULLSTRING>").
// DWARF BrnAssetIds.h:290 (locals lStrStream :292, lacFullName :293).
inline CgsID MakeTrafficVehicleId(const char* lpcVehicleName)
{
    CGS_ASSERT_STREAM_AT(strlen(lpcVehicleName) <= 8, "Vehicle name too long: " << lpcVehicleName,
                         CGS_ARTIST_BRNASSETIDS_H_FILE, 292);

    char lacFullName[KI_CGSID_STRING_LEN];
    CgsCore::SPrintf(lacFullName, KI_CGSID_STRING_LEN, "TVEH%s", lpcVehicleName);
    return CgsIDCompress(lacFullName);
}

// Build the packed CgsID for the numbered track unit liUnitIndex (0..999): the id of
// "TRK_UNIT" with the decimal digits of the index appended, each digit written as its
// base-40 character value (3 + digit) at its place in the 12-character word. X360
// asserts 0 <= liUnitIndex <= 999 on the signed index (cmpwi), then folds the digits in
// 32-bit signed arithmetic (mullw/mulli + extsw) and adds the 64-bit base CgsID.
// DWARF BrnAssetIds.h:362: locals lTrackUnitID :364, lBaseID :367, lNewID :368,
// luUnitIndex :369 and the per-digit-count scopes liBottom :379, liBottom / liMid
// :384 / :385, liBottom / liMid / liTop :390 / :391 / :392. The 2- and 3-digit forms
// take the middle digit from (index - bottom) / 10 and the top digit from
// (index - mid - bottom) / 100, exactly as the asm computes them.
//
// *** CORRECTION (PVS wave 2026-07-27) *** the base was once transcribed with its two
// halves SWAPPED (0x89568000BEB7A6A5). The asm builds it as
//   r9 = 0x89568000 ; r8 = 0xBEB7A6A5 ; insrdi r9, r8, 32, 0
// and `insrdi rA,rS,32,0` writes rS's low word into rA's bits 0..31 -- i.e. the
// HIGH half -- giving 0xBEB7A6A589568000. That is exactly CgsIDCompress("TRK_UNIT")
// (verified by running the committed base-40 codec over the string), whereas the
// swapped form uncompresses to the nonsense "KKS300L32D12" and made every world
// streaming request fall through GameDataModule::ProcessLoadGameDataEvent's name
// dispatch into `CGS_ASSERT(false, "Invalid data id: ")`.
inline CgsID MakeTrackUnitId(s32 liUnitIndex)
{
    CgsID lTrackUnitID;
    const CgsID lBaseID = 0xBEB7A6A589568000ULL;
    CgsID lNewID;
    u32 luUnitIndex = static_cast<u32>(liUnitIndex);

    CGS_ASSERT_AT(liUnitIndex >= 0, "liUnitIndex >= 0", CGS_ARTIST_BRNASSETIDS_H_FILE, 372);
    CGS_ASSERT_AT(liUnitIndex <= 999, "liUnitIndex <= 999", CGS_ARTIST_BRNASSETIDS_H_FILE, 373);

    if (luUnitIndex < 10)
    {
        s32 liBottom = static_cast<s32>(luUnitIndex);
        lNewID = lBaseID + (liBottom + 3) * 64000;
    }
    else if (luUnitIndex < 100)
    {
        s32 liBottom = static_cast<s32>(luUnitIndex % 10);
        s32 liMid = static_cast<s32>(((luUnitIndex - liBottom) / 10) % 10);
        lNewID = lBaseID + ((liMid + 3) * 40 + (liBottom + 3)) * 1600;
    }
    else
    {
        s32 liBottom = static_cast<s32>(luUnitIndex % 10);
        s32 liMid = static_cast<s32>(((luUnitIndex - liBottom) / 10) % 10);
        s32 liTop = static_cast<s32>(((luUnitIndex - liMid - liBottom) / 100) % 10);
        lNewID = lBaseID + (((liTop + 3) * 40 + (liMid + 3)) * 40 + (liBottom + 3)) * 40;
    }

    lTrackUnitID = lNewID;
    return lTrackUnitID;
}

// Build the resource id of the poly-soup id list of the numbered track unit, "TRK_CLIL<n>".
// DWARF BrnAssetIds.h, local lacTemp :450; ARTIST inlines it through RequestInterface::AcquireZoneCollision
// into WorldEntityModule::PrepareZoneCollision (0x82302CFC..0x82302D14).
inline void MakeCollisionIdListResourceId(s32 liUnitNum, CgsResource::ID* lpOutId)
{
    char lacTemp[256];
    CgsCore::SPrintf(lacTemp, 256, "TRK_CLIL%d", liUnitNum);
    lpOutId->Construct(lacTemp);
}

} // namespace BrnResource

#endif // GAMESOURCE_RESOURCE_SHAREDIO_BRNASSETIDS_H
