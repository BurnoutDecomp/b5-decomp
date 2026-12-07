#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Passby/BrnPassbyStateManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameSource/Sound/Vehicles/Environment/BrnEnclosureControl.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_ENCLOSURECONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Environment/BrnEnclosureControl.cpp"

// =============================================================================
// BrnSound::Vehicles::Environment::EnclosureControl -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Recon'd function set:
//   ConvertRegionTypeToPassby(Type) @ 0x82685FA0
//   Create(bool)                   @ 0x826D0A30
//   `vector deleting destructor'   @ 0x826B94A8  (-> ~EnclosureControl anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Environment
{

// ---------------------------------------------------------------------------
// EnclosureControl::ConvertRegionTypeToPassby(Type)  @ 0x82685FA0 (DWARF BrnEnclosureControl.cpp:359)
//
// The X360 lays out the switch as `switch(type - 25)` over a 6-entry jump table
// (cases 25..30) with everything else (including in-range 19..24, 31) falling to the
// default MaxPassbyTypes. The `this` pointer is passed but never dereferenced -> pure mapping. The assert is
// ARTIST's own (line 0x16D = 365, message literal "EnclosureControl : Region type out of range.").
// ---------------------------------------------------------------------------
BrnSound::Logic::Passby::PassbyStateManager::Passby::EePassbyTypes
EnclosureControl::ConvertRegionTypeToPassby( BrnTrigger::GenericRegion::Type leRegionType ) const
{
    using namespace BrnTrigger;
    using namespace AttribSys::Enums::ePassbyTypes;

    CGS_ASSERT_AT(leRegionType >= GenericRegion::E_TYPE_TUNNEL && leRegionType <= GenericRegion::E_TYPE_RAMP,
                  "EnclosureControl : Region type out of range.", BRN_ENCLOSURECONTROL_CPP_FILE, 365);

    switch ( leRegionType )
    {
    case GenericRegion::E_TYPE_PASS_TUNNEL: return Tunnel;
    case GenericRegion::E_TYPE_PASS_OVERPASS: return Overpass;
    case GenericRegion::E_TYPE_PASS_BRIDGE: return Bridge;
    case GenericRegion::E_TYPE_PASS_WAREHOUSE: return Warehouse;
    case GenericRegion::E_TYPE_PASS_LARGEOVERHEADOBJECT: return LargeOverheadObject;
    case GenericRegion::E_TYPE_PASS_NARROWALLEY: return Alley;
    default: return MaxPassbyTypes;
    }
}

// ARTIST debug-menu backing cells. These exact globals are registered by the Sound page.
bool KB_SPEW_WHOOSH_INFO = false; // byte_82FFB8BE
f32 KF_WHOOSH_MIN_VELOCITY_THRESHOLD = 60.0f; // flt_82F2CDF0
f32 KF_MIN_TIME_BETWEEN_TRIGGERS = 0.5f; // flt_82F2CDF4

// Controller slot 0 is the physics control.
s32 EnclosureControl::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 0 : -1;
}

void EnclosureControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82685F38: no null test; a switch whose default asserts.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_ENCLOSURECONTROL_CPP_FILE, 171);
        break;
    }
}

// Clears both trigger sets and arms the trigger timer.
bool EnclosureControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    for (s32 liPosition = 0; liPosition < E_TRIGGER_POSITION_COUNT; ++liPosition)
        maTriggerInfo[liPosition].Reset();
    mfTimeSinceTrigger = KF_MIN_TIME_BETWEEN_TRIGGERS;
    return true;
}

// ARTIST 82685D88. The two unrolled six-bit groups deliberately stop at 30;
// region 31 is not examined. The last changed region wins on both enter and exit.
BrnTrigger::GenericRegion::Type EntityTriggerInfo::GetChangeType() const
{
    CGS_ASSERT_AT(HasChanged(), "EntityTriggerInfo : Has not changed.", BRN_ENCLOSURECONTROL_CPP_FILE, 100);
    s32 liFound = 19;
    const u32 luChanged = muActiveTriggers ^ muPrevTriggers;
    for (s32 liType = 19; liType < 31; ++liType)
        if (luChanged & (1u << (liType - 19)))
            liFound = liType;
    return static_cast<BrnTrigger::GenericRegion::Type>(liFound);
}

// Original debug byte 82FFB8C8 (initially false), shared with StaticPassbyControl.
bool KB_SHOW_STATIC_ENVIRONMENT = false;

// ARTIST 826F4F40, adjusted EffectBase this. DWARF BrnEnclosureControl.cpp:190.
void EnclosureControl::UpdateParams(f32 afTimeStep)
{
    using BrnGameState::GameStateModuleIO::SoundTriggerAction;
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();   // DWARF :197
    mfTimeSinceTrigger += afTimeStep;
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_ENCLOSURECONTROL_CPP_FILE, 200);
    const CgsSceneManager::EntityId leEntity = mpPhysicsControl->GetRawPhysicsData()->mEntityId;
    const SoundTriggerAction* lpAction = lpLogicModule->GetSoundTriggerAction(
        leEntity, SoundTriggerAction::E_TYPE_AT_ENTITY);
    EntityTriggerInfo& lrHere = maTriggerInfo[E_TRIGGER_POSITION_AT_ENTITY];
    if (lpAction)
    {
        lrHere.muPrevTriggers = lrHere.muActiveTriggers;
        lrHere.muActiveTriggers = lpAction->muActiveTriggers;
    }
    lpAction = lpLogicModule->GetSoundTriggerAction(
        leEntity, SoundTriggerAction::E_TYPE_AHEAD_OF_ENTITY);
    if (lpAction)
        ProcessTriggerAction(*lpAction, E_TRIGGER_POSITION_AHEAD_OF_ENTITY);

    if (lrHere.HasChanged())
    {
        CgsSound::Io::Message<bool> lMessage;
        // 826F5058..68: id39, manager2, instanceFFFF, effect0, CONTROL2.
        lMessage.Construct(39, 2, CgsSound::Io::MessageHeader::KU16_NO_DESTINATION,
                           0, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
        lMessage.mData = lrHere.IsTypeActive(BrnTrigger::GenericRegion::E_TYPE_TUNNEL);
        GetBrnLogicModule()->PostMessage(lMessage);
    }
    if (KB_SHOW_STATIC_ENVIRONMENT)
        DrawDebug();
}

// ARTIST 8269AFC8. Both threshold branches are blt: unordered proceeds.
void EnclosureControl::ProcessTriggerAction(
    const BrnGameState::GameStateModuleIO::SoundTriggerAction& arAction,
    eTriggerPosition aePosition)
{
    CGS_ASSERT_AT(aePosition < E_TRIGGER_POSITION_COUNT, "lePosition < E_TRIGGER_POSITION_COUNT", BRN_ENCLOSURECONTROL_CPP_FILE, 266);
    EntityTriggerInfo& lrInfo = maTriggerInfo[aePosition];
    lrInfo.muPrevTriggers = lrInfo.muActiveTriggers;
    lrInfo.muActiveTriggers = arAction.muActiveTriggers;
    if (aePosition != E_TRIGGER_POSITION_AHEAD_OF_ENTITY || !lrInfo.HasChanged())
        return;
    // 8269B058 blt ->B138 rejects; otherwise ->B05C continues, including NaN.
    if (mfTimeSinceTrigger < KF_MIN_TIME_BETWEEN_TRIGGERS)
    {
        if (KB_SPEW_WHOOSH_INFO)
            BrnSound::Debug::DebugComponent::mLogCombined << "[Whoosh][FAIL] Too little time between triggers.\n";
        return;
    }
    const f32 lfSpeed = mpPhysicsControl->GetPhysicsData().mSpeedMPH.GetCurrent();
    const s32 liType = ConvertRegionTypeToPassby(lrInfo.GetChangeType());
    if (liType >= 19)
        return;
    // 8269B088 blt ->B11C rejects; otherwise ->B08C posts, including NaN.
    if (lfSpeed < KF_WHOOSH_MIN_VELOCITY_THRESHOLD)
    {
        if (KB_SPEW_WHOOSH_INFO)
            BrnSound::Debug::DebugComponent::mLogCombined << "[Whoosh][FAIL] Car below velocity threshold.\n";
        return;
    }
    BrnSound::Module::SoundLogicModule* lpLogicModule = static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule);
    mfTimeSinceTrigger = 0.0f;
    BrnSound::Logic::Passby::PassbyStateManager* lpPassbys = static_cast<BrnSound::Logic::Passby::PassbyStateManager*>(
        lpLogicModule->GetEnvironment().GetStateManager(4));
    const BrnSound::Logic::Passby::PassbyStateManager::Passby lPassby(
        arAction.mQueryPos, 0.0f,
        static_cast<AttribSys::Enums::ePassbyTypes::ePassbyTypes>(liType), false, 1.0f);
    lpPassbys->PostPassby(lPassby);
    if (KB_SPEW_WHOOSH_INFO)
        BrnSound::Debug::DebugComponent::mLogCombined << "[Whoosh][PASS][Type " << liType << "] Car above velocity threshold.\n";
    static s32 siDiag = 0;
}

// ARTIST 8269B1B0; labels are the twelve pointers at 820A3A64..820A3A90.
void EnclosureControl::DrawDebug() const
{
    static const char* const kaNames[] = {
        "Tunnel", "Overpass", "Bridge", "Warehouse", "LargeOverheadobject", "NarrowAlley",
        "Pass Tunnel", "Pass Overpass", "Pass Bridge", "Pass Warehouse", "Pass LargeOverheadobject", "Pass NarrowAlley"
    };
    CgsDev::DebugInterface lDebug;
    CgsDev::DebugRender& lrRender = lDebug.Get2dRender();
    f32 lfY = 50.0f;
    for (s32 liType = 19; liType < 31; ++liType)
        if (maTriggerInfo[E_TRIGGER_POSITION_AT_ENTITY].IsTypeActive(
            static_cast<BrnTrigger::GenericRegion::Type>(liType)))
        {
            lrRender.Draw2DText(kaNames[liType - 19], 900.0f, lfY, 25.0f, rw::RGBA(255, 255, 255, 255));
            lfY += 30.0f;
        }
}

// ---------------------------------------------------------------------------
// ~EnclosureControl  @ 0x826B94A8  (anchor for the X360 `vector deleting destructor').
// The observable member teardown -- the dual-base vptr settle + meDetachState/
// mbResourcesReady/meAttachState clears -- is the inherited ~BrnEffectObject chain
// (byte-identical to the sibling SpeedStreamControl @ 0x826BA0A0), so this leaf body is
// empty. The (a2 & 1) allocator-free tail is left to the host toolchain.
// ---------------------------------------------------------------------------
// ARTIST 0x82F2F784: {0x100A0, "EnclosureControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> EnclosureControl::sTypeInfo(
    0x100A0, "EnclosureControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &EnclosureControl::CreateObject);

CgsSound::Logic::EffectControl* EnclosureControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) EnclosureControl();
    else
        return new (sTypeInfo.typeName, true) EnclosureControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* EnclosureControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* EnclosureControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* EnclosureControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// (~EnclosureControl is implicit: see the header.)

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound
