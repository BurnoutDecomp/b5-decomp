#include "GameSource/Sound/Vehicles/Wheels/BrnInAirEffect.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameSource/GameState/BrnGameActions.h"   // ResetPlayerCarAction::CarSelectType (the reset message payload)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

#include <cmath>
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::IsSimilar
#define CGS_ARTIST_BRNJUNKYARDINAIREFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Wheels/BrnInAirEffect.cpp"
// The global state table creates JunkyardInAirEffect even before vehicle sound
// states are active. This TU keeps that exact constructor/factory/RTTI surface
// independently mountable from BrnInAirEffect.cpp's unrelated Traffic replay path.

namespace BrnSound
{
namespace Vehicles
{
namespace Wheels
{

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
JunkyardInAirEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
JunkyardInAirEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST 0x82F2F700: {0x60, "JunkyardInAirEffect", InAirEffect, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> JunkyardInAirEffect::sTypeInfo(
    0x60, "JunkyardInAirEffect", &BrnSound::Vehicles::Wheels::InAirEffect::sTypeInfo, &JunkyardInAirEffect::CreateObject);

const char* JunkyardInAirEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}


CgsSound::Logic::EffectObject* JunkyardInAirEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) JunkyardInAirEffect();
    else
        return new (sTypeInfo.typeName, true) JunkyardInAirEffect();
}

bool JunkyardInAirEffect::Attach()
{
    meJunkyardAmbience = BrnSound::Logic::MusicEffect::E_JUNKYARD_AMBIENCE_NONE;
    return InAirEffect::Attach();
}

// DWARF _compile/BrnSoundUnity.cpp:4863 (BrnInAirEffect.cpp:1033..:1083): the two lpMessage locals are
// Message<EJunkyardAmbience> (:1041) and Message<ResetPlayerCarAction::CarSelectType> (:1052): the reset payload is the four-byte
// CarSelectType (ARTIST 0x826B6FBC `lwz r11,0x10(r29)`), not a bool. The assert on the header does not return.
void JunkyardInAirEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", CGS_ARTIST_BRNJUNKYARDINAIREFFECT_FILE, 1037);

    switch (lpMessageHeader->GetEventId())
    {
    case BrnSound::E_SOUNDMESSAGE_IN_JUNKYARD:
    {
        const CgsSound::Io::Message<BrnSound::Logic::MusicEffect::EJunkyardAmbience>*
            lpMessage = static_cast<const CgsSound::Io::Message<
                BrnSound::Logic::MusicEffect::EJunkyardAmbience>*>(lpMessageHeader);
        meJunkyardAmbience = lpMessage->mData;
        CGS_ASSERT_AT(
            meJunkyardAmbience < BrnSound::Logic::MusicEffect::E_JUNKYARD_AMBIENCE_COUNT,
            "meJunkyardAmbience < BrnSound::Logic::MusicEffect::E_JUNKYARD_AMBIENCE_COUNT", CGS_ARTIST_BRNJUNKYARDINAIREFFECT_FILE, 1048);
        break;
    }

    case BrnSound::E_SOUNDMESSAGE_RESET_CAR_IN_JUNKYARD:
    {
        const CgsSound::Io::Message<
            BrnGameState::GameStateModuleIO::ResetPlayerCarAction::CarSelectType>* lpMessage =
            static_cast<const CgsSound::Io::Message<
                BrnGameState::GameStateModuleIO::ResetPlayerCarAction::CarSelectType>*>(lpMessageHeader);
        for (u32 liWheekIndex = 0; liWheekIndex < 4; ++liWheekIndex)
            mSuspensionStatus[liWheekIndex].Clear();

        // ARTIST 0x826B6FBC..0x826B6FE4: the time since reset takes -1e7 (0x820B1D60) for a car that is not dropped and 0 otherwise
        // (the old body wrote the time-in-air previous value), then the time in air restarts at 0 through its Update.
        if (lpMessage->mData == BrnGameState::GameStateModuleIO::ResetPlayerCarAction::E_CAR_SELECT_DONT_DROP)
        {
            mPhysicsData.mfTimeSinceReset = -10000000.0f;
        }
        else
        {
            mPhysicsData.mfTimeSinceReset = 0.0f;
        }
        mPhysicsData.mfTimeInAir.Update(0.0f);
        mbIsVehicleValid.Update(false);
        break;
    }
    }
}

// DWARF _compile/BrnSoundUnity.cpp:43198 (BrnInAirEffect.cpp:933..:995): locals lpInput (:938), lpVehiclePhysicsData (:944),
// lWheels (:951), luTotalWheelsOnGround (:953), liWheelIndex (:955). ARTIST 0x826B6C10 (768 B), with the PS3 line table's statement
// order: no module test, the player's state comes from GetPlayerRaceCarState() (its assert at :949 does not return), a wheel is on
// the ground when its road contact says so and its suspension height is not within 0.05 of -1 (rw::math::fpu::IsSimilar: 0x820037C8 /
// 0x820047C8), the vehicle counts as valid while its asset key (u64 +0x3C0) is non-zero and FlushData runs when it becomes valid.
void JunkyardInAirEffect::UpdatePhysicsData(f32 lfTimeStep)
{
    if (meJunkyardAmbience != BrnSound::Logic::MusicEffect::E_JUNKYARD_AMBIENCE_NONE)
    {
        BrnSound::Module::Io::LogicInputBuffer* lpInput = GetBrnLogicModule()->GetBrnInputStructure();
        if (lpInput->GetVehicleInterface().IsPlayerCarActive())
        {
            const BrnPhysics::Vehicle::RaceCarState* lpVehiclePhysicsData =
                lpInput->GetVehicleInterface().GetPlayerRaceCarState();
            CGS_ASSERT_AT(lpVehiclePhysicsData != 0, "lpVehiclePhysicsData", CGS_ARTIST_BRNJUNKYARDINAIREFFECT_FILE, 949);
            const BrnPhysics::Vehicle::WheelLite* lWheels = lpVehiclePhysicsData->maWheels;
            u32 luTotalWheelsOnGround = 0;
            for (s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
            {
                // The two literals are ARTIST's .rdata words: -1.0f 0x820037C8 (loaded at 0x826B6CE0) and 0.05f 0x820047C8 (0x826B6CD8).
                if (lWheels[liWheelIndex].mRoadContact.mbIsOnGround &&
                    !rw::math::fpu::IsSimilar(lWheels[liWheelIndex].mfSuspensionHeight, -1.0f, 0.05f))
                {
                    mPhysicsData.maWheelOnGround[liWheelIndex].Update(true);
                    ++luTotalWheelsOnGround;
                }
                else
                {
                    mPhysicsData.maWheelOnGround[liWheelIndex].Update(false);
                }
                mPhysicsData.mafSuspensionHeights[liWheelIndex] = lWheels[liWheelIndex].mfSuspensionHeight;
            }

            mPhysicsData.mIsOnGround.Update(luTotalWheelsOnGround > 0);
            if (!mPhysicsData.mIsOnGround.GetCurrent())
            {
                mPhysicsData.mfTimeInAir.Update(mPhysicsData.mfTimeInAir.GetCurrent() + lfTimeStep);
            }
            else
            {
                mPhysicsData.mfTimeInAir.Update(0.0f);
            }
            mPhysicsData.mbIsCrashing = false;

            mbIsVehicleValid.Update(lpVehiclePhysicsData->mCarAssetAttribKey != 0);
            if (mbIsVehicleValid.HasChangedTo(true))
                FlushData(lpVehiclePhysicsData);
            mPhysicsData.mfTimeSinceReset += lfTimeStep;
        }
    }
}

// DWARF _compile/BrnSoundUnity.cpp:1309 (BrnInAirEffect.cpp:1009..:1017): the local is liWheekIndex (:1012), the one call is
// GetWheelSuspensionHeight (header-inline, its assert is BrnInAirEffect.h:411). The PS3 line table runs state (:1015), height (:1016),
// then the delta average's Flush (:1017): there is no Clear() call, and the average is flushed AFTER the height is taken (ARTIST
// 0x8269AC74 stores the state first, 0x8269AC9C the height, 0x8269ACA4.. the average).
void JunkyardInAirEffect::FlushData(
    const BrnPhysics::Vehicle::RaceCarState* lpVehiclePhysicsData)
{
    for (u32 liWheekIndex = 0; liWheekIndex < 4; ++liWheekIndex)
    {
        mSuspensionStatus[liWheekIndex].meSuspensionLatchedState = SuspensionStatus::E_NONE;
        mSuspensionStatus[liWheekIndex].mfSuspensionHeight = GetWheelSuspensionHeight(liWheekIndex);
        mSuspensionStatus[liWheekIndex].mSuspensionDelta.Flush(0.0f);
    }
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
