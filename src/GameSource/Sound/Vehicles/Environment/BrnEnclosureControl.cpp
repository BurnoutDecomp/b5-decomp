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
// Internal linkage: DWARF BrnEnclosureControl.cpp:41 / :42 / :43 print these without `extern`.
static bool KB_SPEW_WHOOSH_INFO = false; // ARTIST 0x82FFB8BE
static f32 KF_WHOOSH_MIN_VELOCITY_THRESHOLD = 60.0f; // ARTIST 0x82F2CDF0
static f32 KF_MIN_TIME_BETWEEN_TRIGGERS = 0.5f; // ARTIST 0x82F2CDF4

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
// DWARF BrnEnclosureControl.cpp:78.
void EntityTriggerInfo::Update(const BrnGameState::GameStateModuleIO::SoundTriggerAction& lAction)
{
    muPrevTriggers = muActiveTriggers;
    muActiveTriggers = lAction.muActiveTriggers;
}

BrnTrigger::GenericRegion::Type EntityTriggerInfo::GetChangeType() const
{
    CGS_ASSERT_AT(HasChanged(), "EntityTriggerInfo : Has not changed.", BRN_ENCLOSURECONTROL_CPP_FILE, 100);
    BrnTrigger::GenericRegion::Type leFoundType = static_cast<BrnTrigger::GenericRegion::Type>(19);
    // ARTIST 0x82685DE4..: per type the active and the previous mask bits are each reduced to a flag (cntlzw/xori) and
    // compared, rather than testing one xor of the masks.
    for (s32 liTypeIndex = 19; liTypeIndex < 31; ++liTypeIndex)
    {
        if (static_cast<u32>(((1u << (liTypeIndex - 19)) & muPrevTriggers) != 0) !=
            static_cast<u32>(((1u << (liTypeIndex - 19)) & muActiveTriggers) != 0))
            leFoundType = static_cast<BrnTrigger::GenericRegion::Type>(liTypeIndex);
    }
    return leFoundType;
}

// Original debug byte 82FFB8C8 (initially false), shared with StaticPassbyControl.
bool KB_SHOW_STATIC_ENVIRONMENT = false;

// ARTIST 826F4F40, adjusted EffectBase this. DWARF BrnEnclosureControl.cpp:190.
void EnclosureControl::UpdateParams(f32 afTimeStep)
{
    using BrnGameState::GameStateModuleIO::SoundTriggerAction;
    mfTimeSinceTrigger += afTimeStep;                                          // PS3 :195
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();   // DWARF :197
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_ENCLOSURECONTROL_CPP_FILE, 200);
    const CgsSceneManager::EntityId lEntityId = mpPhysicsControl->GetRawPhysicsData()->mEntityId;   // DWARF :202
    const SoundTriggerAction* lpAction = lpLogicModule->GetSoundTriggerAction(                       // DWARF :204
        lEntityId, SoundTriggerAction::E_TYPE_AT_ENTITY);
    if (lpAction)
    {
        maTriggerInfo[E_TRIGGER_POSITION_AT_ENTITY].Update(*lpAction);
    }
    lpAction = lpLogicModule->GetSoundTriggerAction(
        lEntityId, SoundTriggerAction::E_TYPE_AHEAD_OF_ENTITY);
    if (lpAction)
        ProcessTriggerAction(*lpAction, E_TRIGGER_POSITION_AHEAD_OF_ENTITY);

    if (maTriggerInfo[E_TRIGGER_POSITION_AT_ENTITY].HasChanged())
    {
        CgsSound::Io::Message<bool> lMessage;
        // PS3 :221 MessageHeader::Construct(int16) and :226 SetDestination (826F5058..68: id39, manager2, instanceFFFF,
        // effect0, CONTROL2).
        lMessage.Construct(39);
        lMessage.SetDestination(2, CgsSound::Io::MessageHeader::KU16_NO_DESTINATION,
                                0, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
        // PS3 :229..:235: a branch on the tunnel bit with two constant stores (the XDK folds it to the bit's value).
        if (maTriggerInfo[E_TRIGGER_POSITION_AT_ENTITY].IsTypeActive(BrnTrigger::GenericRegion::E_TYPE_TUNNEL))
            lMessage.mData = true;
        else
            lMessage.mData = false;
        GetBrnLogicModule()->PostMessage(lMessage);
    }
    if (KB_SHOW_STATIC_ENVIRONMENT)
        DrawDebug();
}

// ARTIST 8269AFC8. DWARF locals lfCarSpeedMph :274, leRegionType :277, lePassbyType :278, lpPassbyStateMgr :286, lPassby :289.
// Both threshold tests are written as `>=` around the work, so the failure spew sits in an else arm the XDK lays out after
// the main path (0x8269B11C / 0x8269B138, sharing the stream call at 0x8269B158); `blt` also lets an unordered compare proceed.
void EnclosureControl::ProcessTriggerAction(
    const BrnGameState::GameStateModuleIO::SoundTriggerAction& lAction,
    eTriggerPosition lePosition)
{
    CGS_ASSERT_AT(lePosition < E_TRIGGER_POSITION_COUNT, "lePosition < E_TRIGGER_POSITION_COUNT", BRN_ENCLOSURECONTROL_CPP_FILE, 266);
    maTriggerInfo[lePosition].Update(lAction);
    if (lePosition == E_TRIGGER_POSITION_AHEAD_OF_ENTITY && maTriggerInfo[E_TRIGGER_POSITION_AHEAD_OF_ENTITY].HasChanged())
    {
        if (mfTimeSinceTrigger >= KF_MIN_TIME_BETWEEN_TRIGGERS)
        {
            const f32 lfCarSpeedMph = mpPhysicsControl->GetPhysicsData().mSpeedMPH.GetCurrent();
            const BrnTrigger::GenericRegion::Type leRegionType = maTriggerInfo[E_TRIGGER_POSITION_AHEAD_OF_ENTITY].GetChangeType();
            const BrnSound::Logic::Passby::PassbyStateManager::Passby::EePassbyTypes lePassbyType =
                ConvertRegionTypeToPassby(leRegionType);
            if (lePassbyType < 19)
            {
                if (lfCarSpeedMph >= KF_WHOOSH_MIN_VELOCITY_THRESHOLD)
                {
                    mfTimeSinceTrigger = 0.0f;
                    BrnSound::Logic::Passby::PassbyStateManager* lpPassbyStateMgr =
                        static_cast<BrnSound::Logic::Passby::PassbyStateManager*>(
                            static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)->GetEnvironment().GetStateManager(4));
                    const BrnSound::Logic::Passby::PassbyStateManager::Passby lPassby(
                        lAction.mQueryPos, 0.0f, lePassbyType, false, 1.0f);
                    lpPassbyStateMgr->PostPassby(lPassby);
                    if (KB_SPEW_WHOOSH_INFO)
                        BrnSound::Debug::DebugComponent::mLogCombined << "[Whoosh][PASS][Type " << lePassbyType << "] Car above velocity threshold.\n";
                }
                else if (KB_SPEW_WHOOSH_INFO)
                {
                    BrnSound::Debug::DebugComponent::mLogCombined << "[Whoosh][FAIL] Car below velocity threshold.\n";
                }
            }
        }
        else if (KB_SPEW_WHOOSH_INFO)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "[Whoosh][FAIL] Too little time between triggers.\n";
        }
    }
}

// ARTIST 8269B1B0; the labels are GenericRegion's name table at 0x820A3A18 (KAPC_GENERIC_REGION_TYPE_STRINGS, DWARF
// BrnGenericRegion.h:99), read from index 19 (0x8269B1FC/0x8269B204: base + 0x4C) up to the pointer 0x820A3A94 (index 31).
void EnclosureControl::DrawDebug() const
{
    // DWARF BrnEnclosureControl.cpp:433..:440 (PS3 line table :433 .. :445): the five locals are DWARF's, and the draw position
    // is a Vector2 handed to the Vector2 overload of Draw2DText (ARTIST 0x8269B260, position in v2) and stepped with
    // SetY(Y() + 30).
    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
    const EntityTriggerInfo& lTriggers = GetTriggerInfo(E_TRIGGER_POSITION_AT_ENTITY);
    // The literals are ARTIST's pooled words: 900.0 at 0x8200D5F8, 50.0 at 0x820AA504, 25.0 at 0x820AA53C, 30.0 at 0x82004F5C.
    rw::math::vpu::Vector2 lDrawPos(900.0f, 50.0f);
    for (s32 liTypeIndex = 19; liTypeIndex < 31; ++liTypeIndex)
    {
        if (lTriggers.IsTypeActive(static_cast<BrnTrigger::GenericRegion::Type>(liTypeIndex)))
        {
            // 25.0f: ARTIST 0x820AA53C (`lfs f31,0(r11)` at 0x8269B220).
            lDebugRender.Draw2DText(BrnTrigger::GenericRegion::KAPC_GENERIC_REGION_TYPE_STRINGS[liTypeIndex], lDrawPos, 25.0f, rw::RGBA(255, 255, 255, 255));
            // 30.0f: ARTIST 0x82004F5C (`lfs f30,0x4f5c(r10)` at 0x8269B234).
            lDrawPos.SetY(lDrawPos.Y() + 30.0f);
        }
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
