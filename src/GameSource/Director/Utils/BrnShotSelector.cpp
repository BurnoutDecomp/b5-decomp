// ============================================================================
// GameSource/Director/Utils/BrnShotSelector.cpp
//
// Compilation home for BrnDirector::ShotSelector. Bodies (reconstructed from
// BURNOUT_X360_ARTIST.XEX):
//   ShotSelector::Construct        @0x8221B410  (the original slice)
//   BrnDirector::PrintShotEventFlags  @0x821F6EA0 \  (this batch's ledger TU
//   BrnDirector::PrintShotProperties  @0x821F6DF0  }  GameSource/Director/
//   ShotSelector::GetCrashShot        @0x822396F8 /   BrnShotSelector.cpp)
//
// The two Print helpers walk .data name tables whose relocated pointers were read
// from the decrypted XEX: properties @0x82CDA4F8 { "None", "LeftOfActionLine",
// "RightOfActionLine", "TopDown", "Stationary", "SlowMo", "SlowMoOut", "SlowMoIn" }
// and event flags @0x82CDA518 { "None", "HardStop", "LeftImpact", "RightImpact",
// "WorldImpact", "CarImpact", "CrashStart", "FrontImpact", "RearImpact" }; the
// loops start at entry [1] (bit 0), entry [0] being the zero-mask name.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/BrnShotSelector.cpp"
#include "GameSource/Director/Utils/BrnShotSelector.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"           // CgsDev::Log::gpDebugPrint / Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Numeric/CgsBitOperations.h"        // GetNumberOfSetBits
#include "GameSource/AttribSys/Generated/classes/iceanim.h"         // Attrib::Gen::iceanim
#include "GameSource/AttribSys/Generated/classes/proceduralshot.h"  // Attrib::Gen::proceduralshot
#include "GameSource/AttribSys/Generated/classes/shotgroup.h"       // Attrib::Gen::shotgroup
#include "GameSource/Director/BrnDirectorICEWrapper.h"              // ICEWrapper (the manager header's inlines dereference it)
#include "GameSource/Director/BrnDirectorResourceManager.h"         // the crash-shot banks

namespace BrnDirector
{
// The bit -> name tables (XEX .data @0x82CDA4F8 / @0x82CDA518): arrays of non-const pointers that ARTIST reloads
// from .data on every use (entry [0], "None", is the zero-mask name; bit 0 is entry [1]).
// PROVISIONAL NAME: no DWARF / PS3 / SDK name found for the two tables; ARTIST 0x82CDA4F8 / 0x82CDA518.
static const char* KAPC_SHOT_PROPERTY_NAMES[] =
{
    "None", "LeftOfActionLine", "RightOfActionLine", "TopDown", "Stationary",
    "SlowMo", "SlowMoOut", "SlowMoIn",
};
static const char* KAPC_SHOT_EVENT_FLAG_NAMES[] =
{
    "None", "HardStop", "LeftImpact", "RightImpact", "WorldImpact",
    "CarImpact", "CrashStart", "FrontImpact", "RearImpact",
};

// @ 0x821F6EA0 (DWARF BrnShotSelector.cpp:349, local `liIndex` at :351)
void PrintShotEventFlags(u32 lxEventFlags)
{
    using namespace CgsDev::Message;
    for (int liIndex = 1; lxEventFlags != 0; lxEventFlags >>= 1, ++liIndex)
    {
        if ((lxEventFlags & 1) == 1 && (gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << KAPC_SHOT_EVENT_FLAG_NAMES[liIndex] << " ";
        }
    }
}

// @ 0x821F6DF0 (DWARF BrnShotSelector.cpp:333, local `liIndex` at :335)
void PrintShotProperties(u32 lxProperties)
{
    using namespace CgsDev::Message;
    for (int liIndex = 1; lxProperties != 0; lxProperties >>= 1, ++liIndex)
    {
        if ((lxProperties & 1) == 1 && (gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << KAPC_SHOT_PROPERTY_NAMES[liIndex] << " ";
        }
    }
}

// ----------------------------------------------------------------------------
// BrnDirector::ShotSelector::Construct @0x8221B410
//
//   stw   r4, 0x268(this)        ; mpResourceManager = lpResourceManager
//   li    r28, 3                 ; outer count
//   li    r27, 50                ; the count value
//   li    r29, 0                 ; the zero value
//   r30 = this
// loop_outer:                    ; three times, r30 += 0xCC each pass
//   r31 = 0
//   stw   r27, 0xC8(r30)         ; maaShotTimes[k].miCount = 50  (full)
// loop_inner:                    ; i = 0..49
//   r3 = r30; r4 = r31
//   bl    Array<int,50>::GetItem ; &maaShotTimes[k].maElements[i]
//   r31 += 1
//   stw   r29, 0(r3)             ; *element = 0
//   if r31 < 50 goto loop_inner
//   r28 -= 1; r30 += 0xCC
//   if r28 != 0 goto loop_outer
//
// The count word is set to 50 BEFORE the element writes (so the checked GetItem sees a
// fully-constructed, full-length list); each of the 50 ints is then zeroed in turn.
// ----------------------------------------------------------------------------
void
ShotSelector::Construct(const DirectorResourceManager* lpResourceManager)
{
    mpResourceManager = lpResourceManager;           // stw r4, 0x268(this)

    // DWARF BrnShotSelector.cpp:52/53: int32_t liLoop / liLoop2 (ARTIST 0x8221B44C cmpwi).
    for (s32 liLoop = 0; liLoop < KI_NUM_SHOT_LISTS; ++liLoop)
    {
        CgsContainers::Array<s32, KI_SHOT_LIST_SIZE>& lrList = maaShotTimes[liLoop];
        lrList.SetFullCount();                       // stw 50, 0xC8(base)  -> miCount = 50
        for (s32 liLoop2 = 0; liLoop2 < KI_SHOT_LIST_SIZE; ++liLoop2)
        {
            lrList.GetItem(liLoop2) = 0;              // *(&maElements[slot]) = 0
        }
    }
}

// ----------------------------------------------------------------------------
// BrnDirector::ShotSelector::Prepare (DWARF cpp:73)
//   PS3 @0x15000:  li r0, 0 ; stw r0, 0x264(this) ; li r3, 1 ; blr
//   X360: inlined by MainDirector::Prepare stage 1 -- `stwx r28(=0), r31, 0x12454` @0x8224FBE4.
// Restart the use clock; the per-shot stamps Construct zeroed are kept.
// ----------------------------------------------------------------------------
bool
ShotSelector::Prepare()
{
    miCurrentTimeID = 0;
    return true;
}

// ----------------------------------------------------------------------------
// BrnDirector::ShotSelector::Update (DWARF cpp:89)
//   PS3 @0x2E4AC: ++miCurrentTimeID; if (camera.mShotSelectionInfo.miType != -1)
//                 tail-call SetLastUsedToNow(camera.mShotSelectionInfo)
//   X360: inlined by MainDirector::Update @0x82274FB0..0x82274FE4 (lwz/addi/stw 0x264, then the
//   `cmpwi var_3BC, -1` test and Array<int,50>::GetItem(type * 0xCC + this, id) = miCurrentTimeID).
// Once per published frame: tick the clock and stamp the shot the published camera came from, so
// GetCrashShot's least-recently-used tie-break prefers the others.
// ----------------------------------------------------------------------------
void
ShotSelector::Update(const Camera::Camera& lrSelectedCamera)
{
    ++miCurrentTimeID;
    if (lrSelectedCamera.mShotSelectionInfo.miType != -1)
    {
        SetLastUsedToNow(lrSelectedCamera.mShotSelectionInfo);
    }
}

// ----------------------------------------------------------------------------
// BrnDirector::ShotSelector::SetLastUsedToNow (DWARF cpp:322)
//   PS3 @0x2E33C: maaShotTimes[info.miType].GetItem(info.miId) = miCurrentTimeID (the two
//   CgsArray.h:548/:549 GetItem tripwires are the Array's own).
// ----------------------------------------------------------------------------
void
ShotSelector::SetLastUsedToNow(const Camera::Camera::ShotSelectionInfo& lrShotSelectionInfo)
{
    maaShotTimes[lrShotSelectionInfo.miType].GetItem(static_cast<u32>(lrShotSelectionInfo.miId)) = miCurrentTimeID;
}

// @ 0x822396F8 -- score the chosen group's attrib ShotList and return the best shot.
//
// Ranking (asm @0x82239A04..0x82239AA4): a candidate that passes the exclusion /
// required property masks wins when its EVENT suitability (set bits of
// shotEventFlags & lxCrashEventFlags) beats the best so far; ties fall to the
// PROPERTY suitability (set bits of shotProperties & lxPreferredShotProperties);
// full ties fall to the least-recently-used stamp.
Camera::Camera::ShotReference* ShotSelector::GetCrashShot(
    u32 lxCrashEventFlags,
    Camera::Camera::ShotSelectionInfo* lpShotSelectionInfoOut,
    u32 lxPreferredShotProperties,
    u32 lxExcludedShotProperties,
    u32 lxRequiredShotProperties,
    EGroup leShotGroup) const
{
    // Non-gating tripwire (cpp:123).
    CGS_ASSERT_AT(lpShotSelectionInfoOut != NULL, "lpShotSelectionInfoOut != NULL", CGS_ARTIST_FILE, 123);

    u32 luIndex = 0;
    s32 liLeastRecentTime = miCurrentTimeID;
    s32 liBestShotPropertySuitability = -1;
    Camera::Camera::ShotReference* lpBestShot = NULL;
    s32 liBestShotEventSuitability = -1;

    // Pick the group's shotgroup bank (X360: direct manager+1432/+1416/+1400 loads --
    // the inlined GetSlow/GetNormal/GetFastCrashShots accessors).
    const Attrib::Gen::shotgroup* lpCrashShots = NULL;
    switch (leShotGroup)
    {
    case E_GROUP_LOW_ENERGY_CRASH:
        lpCrashShots = &mpResourceManager->GetSlowCrashShots();
        break;
    case E_GROUP_NORMAL_CRASH:
        lpCrashShots = &mpResourceManager->GetNormalCrashShots();
        break;
    case E_GROUP_HIGH_ENERGY_CRASH:
        lpCrashShots = &mpResourceManager->GetFastCrashShots();
        break;
    default:
        // ARTIST 0x82239778: the streamed message "unhandled group:" << the group, cpp line 154.
        CGS_FAIL_STREAM_AT("unhandled group:" << leShotGroup, CGS_ARTIST_FILE, 154);
        break;
    }
    // Non-gating (cpp:158): the X360 carries on with the null group after firing.
    CGS_ASSERT_AT(lpCrashShots != NULL, "lpCrashShots != NULL", CGS_ARTIST_FILE, 158);

    while (luIndex < lpCrashShots->Num_ShotList())
    {
        Camera::Camera::ShotReference* lpShot = &lpCrashShots->ShotList(luIndex);

        // The candidate's {group, index} pair -- staged up front (the X360 keeps it
        // in a stack qword and stores it wholesale on a win).
        Camera::Camera::ShotSelectionInfo lCameraShotSelectionInfo;
        lCameraShotSelectionInfo.miType = static_cast<s32>(leShotGroup);
        lCameraShotSelectionInfo.miId   = static_cast<s32>(luIndex);

        const s32 liTimeLastUsed = maaShotTimes[leShotGroup].GetItem(luIndex);

        // Pull the shot's event/property masks off the RefSpec'd generated class
        // (the ShotList mixes iceanim and proceduralshot elements; anything else is
        // skipped).
        u32 lxShotEventFlags;
        u32 lxShotProperties;
        if (lpShot->GetClassKey() == static_cast<u64>(Attrib::Gen::iceanim::ClassKey()))
        {
            const Attrib::Gen::iceanim lCandidateShot(*lpShot, NULL);
            lxShotEventFlags = lCandidateShot.SuitableFor();
            lxShotProperties = lCandidateShot.ShotProperties();
        }
        else if (lpShot->GetClassKey() == static_cast<u64>(Attrib::Gen::proceduralshot::ClassKey()))
        {
            const Attrib::Gen::proceduralshot lCandidateShot(*lpShot, NULL);
            lxShotEventFlags = lCandidateShot.SuitableFor();
            lxShotProperties = lCandidateShot.ShotProperties();
        }
        else
        {
            ++luIndex;
            continue;
        }

        // Hard filters: no excluded property, all required properties.
        if ((lxShotProperties & lxExcludedShotProperties) == 0 &&
            (lxShotProperties & lxRequiredShotProperties) == lxRequiredShotProperties)
        {
            const s32 liPropertySuitablity =
                CgsNumeric::BitOperations::GetNumberOfSetBits(lxShotProperties & lxPreferredShotProperties);
            const s32 liEventSuitablity =
                CgsNumeric::BitOperations::GetNumberOfSetBits(lxShotEventFlags & lxCrashEventFlags);

            const bool lbUsedLessRecently       = liTimeLastUsed < liLeastRecentTime;
            const bool lbBestMatchForEvent      = liEventSuitablity > liBestShotEventSuitability;
            const bool lbBestMatchForProperties = liPropertySuitablity > liBestShotPropertySuitability;
            const bool lbGoodMatchForEvent      = liEventSuitablity >= liBestShotEventSuitability;
            const bool lbGoodMatchForProperties = liPropertySuitablity >= liBestShotPropertySuitability;

            if (lbBestMatchForEvent ||
                (lbGoodMatchForEvent && lbBestMatchForProperties) ||
                (lbGoodMatchForEvent && lbGoodMatchForProperties && lbUsedLessRecently))
            {
                lpBestShot                    = lpShot;
                liBestShotPropertySuitability = liPropertySuitablity;
                liBestShotEventSuitability    = liEventSuitablity;
                liLeastRecentTime             = liTimeLastUsed;
                *lpShotSelectionInfoOut       = lCameraShotSelectionInfo;
            }
        }

        ++luIndex;
    }

    if (lpBestShot == NULL)
    {
        // The debug dump of what was asked for, then the tripwire (cpp:305).
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "\nCould not find a suitable shot!\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Event flags:";
        PrintShotEventFlags(lxCrashEventFlags);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Preferred properties:";
        PrintShotProperties(lxPreferredShotProperties);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Required properties:";
        PrintShotProperties(lxRequiredShotProperties);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "\n\n";

        CGS_FAIL_AT("Could not find a suitable shot", CGS_ARTIST_FILE, 305);
    }

    return lpBestShot;
}

} // namespace BrnDirector

#undef CGS_ARTIST_FILE
