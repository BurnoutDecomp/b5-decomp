#ifndef BRN_SOUND_VEHICLES_ENVIRONMENT_ENCLOSURE_CONTROL_H
#define BRN_SOUND_VEHICLES_ENVIRONMENT_ENCLOSURE_CONTROL_H

#include "types.hpp"
#include "GameSource/GameState/BrnGameActions.h"
#include "GameSource/Sound/Module/LogicModule/BrnEffectControl.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"   // BrnTrigger::GenericRegion::Type, KI_FIRST_SOUND_ENCLOSURE
#include "GameSource/Sound/Passby/BrnPassbyStateManager.h"   // Passby::EePassbyTypes (ConvertRegionTypeToPassby's result)

// =============================================================================
// BrnSound::Vehicles::Environment::EnclosureControl
//   GameSource/Sound/Vehicles/Environment/BrnEnclosureControl.{h,cpp}  (DWARF home)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. DWARF: EnclosureControl : public
// BrnEffectObject. Maps a trigger region type to an enclosure-index and owns the
// enclosure (tunnel/underpass) reverb transition.
//
// It tracks, for the player car, which sound-enclosure trigger regions (tunnel,
// overpass, bridge, ...) are active at the car and just ahead of it. The reverb and
// ambience effects read the at-entity set.
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines { struct PhysicsControl; }
namespace Environment
{

// Where a trigger query was made relative to the car.
extern bool KB_STATIC_PASSBY_DRAW; // ARTIST 82FFB8C8, defined by BrnStaticPassbyControl.cpp
// KB_SPEW_WHOOSH_INFO / KF_WHOOSH_MIN_VELOCITY_THRESHOLD / KF_MIN_TIME_BETWEEN_TRIGGERS have internal linkage in the
// original (DWARF BrnEnclosureControl.cpp:41..:43 print no `extern`): they are defined `static` in BrnEnclosureControl.cpp and
// the sound unity's debug component reaches them in the same translation unit.

enum eTriggerPosition
{
    E_TRIGGER_POSITION_AT_ENTITY       = 0,
    E_TRIGGER_POSITION_AHEAD_OF_ENTITY = 1,
    E_TRIGGER_POSITION_COUNT           = 2,
};

// The active sound-enclosure region set of one trigger query and its previous value.
// Bit i stands for region type KI_FIRST_SOUND_ENCLOSURE + i.
struct EntityTriggerInfo
{
    void Reset()
    {
        muActiveTriggers = 0;
        muPrevTriggers   = 0;
    }

    // DWARF BrnEnclosureControl.cpp:78: the previous set becomes the old active set, the action's set the new one.
    // ARTIST keeps no out-of-line copy (the unity inlines it into UpdateParams and ProcessTriggerAction).
    void Update(const BrnGameState::GameStateModuleIO::SoundTriggerAction& lAction);

    BrnTrigger::GenericRegion::Type GetChangeType() const; // ARTIST 82685D88

    bool HasChanged() const { return muActiveTriggers != muPrevTriggers; }

    bool IsTypeActive(BrnTrigger::GenericRegion::Type aeType) const
    {
        // ARTIST 0x826BA7C4..0x826BA818 tests the region's bit in the trigger mask.
        return (muActiveTriggers &
                (1u << (static_cast<s32>(aeType) - BrnTrigger::KI_FIRST_SOUND_ENCLOSURE))) != 0;
    }

    u32 muActiveTriggers;
    u32 muPrevTriggers;
};

struct EnclosureControl : public BrnSound::Logic::BrnEffectControl
{
    // No user-declared constructor or destructor: DWARF declares EnclosureControl() and ~EnclosureControl() without a line
    // (implicit, the class line h:154). ARTIST's CreateObject 0x826D0A30 stores the two vftables and the base's fields and
    // nothing of mpPhysicsControl / mfTimeSinceTrigger / maTriggerInfo (Attach() resets the trigger sets and the timer,
    // AttachController() sets the physics control), and its deleting destructor stores no EnclosureControl vftable.
    virtual CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* GetTypeInfo() const;
    virtual const char* GetTypeName() const;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* GetStaticTypeInfo();
    static CgsSound::Logic::EffectControl* CreateObject(u32 luAllocator);
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F784)

    // DWARF BrnEnclosureControl.cpp:359 (ARTIST 0x82685FA0, exported as the truncated `EnclosureControl::Co`): map a
    // sound-enclosure region type (19..31) to its passby type; `this` is unused.
    BrnSound::Logic::Passby::PassbyStateManager::Passby::EePassbyTypes
        ConvertRegionTypeToPassby( BrnTrigger::GenericRegion::Type leRegionType ) const;

    s32 GetController(s32 aiIndex) ;
    void AttachController(CgsSound::Logic::EffectBase* apController) ;
    bool Attach() ;
    void UpdateParams(f32 afTimeStep) ;
    void ProcessTriggerAction(const BrnGameState::GameStateModuleIO::SoundTriggerAction& lAction,
                              eTriggerPosition lePosition);
    void DrawDebug() const;

    const EntityTriggerInfo& GetTriggerInfo(eTriggerPosition aePosition) const
    {
        return maTriggerInfo[aePosition];
    }

    // Members in declaration order.
    EntityTriggerInfo                            maTriggerInfo[E_TRIGGER_POSITION_COUNT];
    BrnSound::Vehicles::Engines::PhysicsControl* mpPhysicsControl;
    f32                                          mfTimeSinceTrigger;
};

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound

#endif // BRN_SOUND_VEHICLES_ENVIRONMENT_ENCLOSURE_CONTROL_H
