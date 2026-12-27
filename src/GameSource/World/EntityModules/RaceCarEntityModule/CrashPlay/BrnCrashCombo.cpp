// BrnCrashCombo.cpp (DWARF BrnCrashCombo.cpp), a member of ARTIST's entity unit.
//
// Nothing in ARTIST creates a CrashCombo and the linker removed every function of this file, so the bodies below come from
// the PS3 build's own copies (addresses in each comment). What ARTIST does keep is the file's constants: the unit's block
// holds 0.2, 2.0, 2.0, 1.0 at 0x82014A98..0x82014AA4, between BrnCrashPlayManager.cpp's and BrnPropEntityDebugComponent.cpp's.
// Those are the values of the constants these bodies read, in this file's declaration order.
//
// Not written here: the other functions of the class. They read none of the four words.
#include "GameSource/World/EntityModules/RaceCarEntityModule/CrashPlay/BrnCrashCombo.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"   // RaceCarState
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"
#include "rw/math/vpu/vector3_operation.h"

#define CGS_ARTIST_UNITY_BRNCRASHCOMBO_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" "../World/EntityModules/RaceCarEntityModule/CrashPlay/BrnCrashCombo.cpp"

namespace BrnWorld
{

const f32 krAirDebounceTime   = 0.2f;   // :35, 0x82014A98
const f32 krMinSkidDistance   = 2.0f;   // :39, 0x82014A9C
const f32 krMinLandingSpeed   = 2.0f;   // :40, 0x82014AA0
const f32 krMinAirTimeToScore = 1.0f;   // :41, 0x82014AA4

// PS3 0x1281E8 (cpp:650)
CrashComboItem* CrashCombo::AddUninitialisedItemToCombo()
{
    CrashComboItem* lpNew = &maCombo[miComboQueueTail];    // :653

    miComboQueueTail = (miComboQueueTail + 1) % knCrashComboMaxSize;
    miComboQueueSize++;
    if (miComboQueueHead == miComboQueueTail)
    {
        miComboQueueHead = (miComboQueueTail + 1) % knCrashComboMaxSize;
    }

    // The oldest entry has just been reused: nothing may go on adding to it.
    if (mpLastSkidComboEntry == lpNew)
    {
        mpLastSkidComboEntry = 0;
    }
    if (mpLastAirComboEntry == lpNew)
    {
        mpLastAirComboEntry = 0;
    }

    mpNewComboItem = lpNew;
    miNumNewItemsThisFrame++;
    mbAddedItemThisFrame = true;
    return lpNew;
}

// PS3 0x14DFBC (cpp:694)
void CrashCombo::AddItemToCombo(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, EComboEntryType leType, s32 liValue)
{
    BrnGameState::GameStateModuleIO::CrashComboItemEvent lEvent;    // :696
    CrashComboItem* lpNew = AddUninitialisedItemToCombo();          // :699

    CGS_ASSERT_AT(leType != eComboEntryTypeNone, "leType != eComboEntryTypeNone", CGS_ARTIST_UNITY_BRNCRASHCOMBO_CPP_FILE, 700);
    lpNew->meType  = leType;
    lpNew->miValue = liValue;
    lpNew->mfValue = 0.0f;

    lEvent.meEntryType = leType;
    lEvent.mfValue     = static_cast<f32>(liValue);
    lpEventQueue->AddGameEvent(lEvent);
}

// PS3 0x14DB74 (cpp:718)
void CrashCombo::AddItemToCombo(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, EComboEntryType leType, f32 lfValue)
{
    BrnGameState::GameStateModuleIO::CrashComboItemEvent lEvent;    // :720
    CrashComboItem* lpNew = AddUninitialisedItemToCombo();          // :723

    CGS_ASSERT_AT(leType != eComboEntryTypeNone, "leType != eComboEntryTypeNone", CGS_ARTIST_UNITY_BRNCRASHCOMBO_CPP_FILE, 724);
    lpNew->meType  = leType;
    lpNew->miValue = 0;
    lpNew->mfValue = lfValue;

    lEvent.meEntryType = leType;
    lEvent.mfValue     = lfValue;
    lpEventQueue->AddGameEvent(lEvent);
}

// PS3 0x14DD28 (cpp:1137)
void CrashCombo::UpdateSkids(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue, f32 lfTimeStep)
{
    if (!mbSkidding)                                                 // :1140
    {
        mSkidStartPos = mCurrentCarPos;
        mePrevSideUp  = meSideUp;
        return;
    }

    if (mbSkidFinished || meSideUp != mePrevSideUp)                  // :1143
    {
        mSkidStartPos  = mCurrentCarPos;
        mbSkidding     = false;
        mbSkidFinished = false;
        mfSkidDistance = 0.0f;
    }

    mfTotalSkidTime += lfTimeStep;                                   // :1153

    Vector3 lDiff = mLastPosition - mCurrentCarPos;                  // :1156
    f32 lfSkidDistanceThisFrame = rw::math::vpu::Magnitude(lDiff);   // :1157
    mafSkidDistance[meSideUp] += lfSkidDistanceThisFrame;            // :1159
    mfTotalSkidDistance       += lfSkidDistanceThisFrame;            // :1160
    mfSkidDistance            += lfSkidDistanceThisFrame;            // :1161

    EComboEntryType leSkidType = eComboEntryTypeNone;                // :1164
    switch (mePrevSideUp)                                            // :1165
    {
    case eComboSideRightWayUp: leSkidType = eComboEntrySkid;          break;
    case eComboSideUpsideDown: leSkidType = eComboEntrySunroofSkid;   break;
    case eComboSideNoseUp:     leSkidType = eComboEntryTailGrind;     break;
    case eComboSideTailUp:     leSkidType = eComboEntryNoseGrind;     break;
    case eComboSideLeftUp:
    case eComboSideRightUp:    leSkidType = eComboEntrySidePanelSkid; break;
    default: break;
    }

    if (leSkidType != eComboEntryTypeNone && !(mfSkidDistance < krMinSkidDistance))   // :1177
    {
        if (meSideUp == mePrevSideUp && mpLastSkidComboEntry && mpLastSkidComboEntry->meType == leSkidType)   // :1179
        {
            mpLastSkidComboEntry->mfValue += lfSkidDistanceThisFrame;
            mpLastAirComboEntry = 0;
        }
        else
        {
            AddItemToCombo(lpEventQueue, leSkidType, mfSkidDistance);    // :1187
            CGS_ASSERT_AT(mpNewComboItem && mpNewComboItem->meType == leSkidType,
                          "mpNewComboItem && mpNewComboItem->meType == leSkidType", CGS_ARTIST_UNITY_BRNCRASHCOMBO_CPP_FILE, 1188);
            mpLastSkidComboEntry = mpNewComboItem;
            mpLastAirComboEntry  = 0;
        }
    }

    mePrevSideUp = meSideUp;                                         // :1202
}

// PS3 0x14DC1C (cpp:1215)
void CrashCombo::UpdateAir(BrnGameState::GameStateModuleIO::GameEventQueue* lpEventQueue)
{
    if (mbInAir && mfAirTime > krMinAirTimeToScore)                  // :1217
    {
        // The jump may already be the newest entry.
        if (!mpLastAirComboEntry && mpNewComboItem && mpNewComboItem->meType == eComboEntryAir)   // :1220
        {
            mpLastAirComboEntry = mpNewComboItem;
        }

        if (mpLastAirComboEntry && mpLastAirComboEntry->meType == eComboEntryAir)                 // :1227
        {
            mpLastAirComboEntry->mfValue = rw::math::vpu::Max(mfAirTime, mpLastAirComboEntry->mfValue);
        }
        else
        {
            AddItemToCombo(lpEventQueue, eComboEntryAir, mfAirTime);                              // :1234
            CGS_ASSERT_AT(mpNewComboItem && mpNewComboItem->meType == eComboEntryAir,
                          "mpNewComboItem && mpNewComboItem->meType == eComboEntryAir", CGS_ARTIST_UNITY_BRNCRASHCOMBO_CPP_FILE, 1235);
            mpLastAirComboEntry = mpNewComboItem;
        }
    }
}

// PS3 0x189768 (cpp:1251)
void CrashCombo::DetectAirAndGround(f32 lfTimeStep)
{
    mbInAir = !mpCar->IsTouchingWorld();                             // :1254
    if (mbInAir)                                                     // :1267
    {
        mfTotalAirTime += lfTimeStep;
        mfAirTime      += lfTimeStep;
        mfGroundTime    = 0.0f;
    }
    else
    {
        mfAirTime     = 0.0f;
        mfGroundTime += lfTimeStep;
    }

    mbLandedThisFrame = false;                                       // :1280
    if (!mbInAir)
    {
        if (!mbLanded)                                               // :1281
        {
            f32 lfVelocity = -mpCar->GetPhysicsState()->mLinearVelocity.GetY();    // :1284
            if (lfVelocity > mfHardestLandingVelocity)
            {
                mfHardestLandingVelocity = lfVelocity;
                meHardestLanding         = meSideUp;
            }
            if (lfVelocity > mfLastLandingVelocity)
            {
                mfLastLandingVelocity = lfVelocity;
            }
            mbLanded          = true;
            mbLandedThisFrame = true;
        }
    }
    else if (mbLanded && mfAirTime > krAirDebounceTime)              // :1301
    {
        mbLanded = false;
    }
}

// PS3 0x189904 (cpp:1319)
void CrashCombo::DetectSkid()
{
    if (mbLandedThisFrame)                                           // :1322
    {
        mSkidStartPos  = mCurrentCarPos;
        mePrevSideUp   = meSideUp;
        mbSkidding     = false;
        mbSkidFinished = false;
    }
    else if (mbSkidFinished || mfAirTime > krAirDebounceTime)        // :1333
    {
        mbSkidFinished = true;
    }
    else
    {
        f32 lfSpeed = rw::math::vpu::Magnitude(mpCar->GetPhysicsState()->mLinearVelocity);    // :1341
        if (lfSpeed < 5.0f)                                          // PS3 0x1899CC
        {
            mbSkidFinished = true;
        }
        else
        {
            mbSkidding = mpCar->IsTouchingWorld();                   // :1349
        }
    }
}

// PS3 0x14E0D4 (cpp:1401)
void CrashCombo::AddLanding(BrnGameState::GameStateModuleIO::GameEventQueue* /*lpEventQueue*/)
{
    CGS_ASSERT_AT(mbLandedThisFrame, "mbLandedThisFrame", CGS_ARTIST_UNITY_BRNCRASHCOMBO_CPP_FILE, 1403);

    if (meSideUp != eComboSideUpNone && mfLastLandingVelocity >= krMinLandingSpeed)    // :1418
    {
        // MISSING: `static const EComboEntryType _kaeLandingType[7]` (:1406) gives the entry type for meSideUp. DWARF names the
        // table without its values and ARTIST dropped it, so AddItemToCombo(lpEventQueue, _kaeLandingType[meSideUp], 0) traps.
        __debugbreak();
        mpLastAirComboEntry = 0;                                     // :1424
    }
    mfLastLandingVelocity = 0.0f;                                    // :1427
}

}
