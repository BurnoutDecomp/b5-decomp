#pragma once

// BrnReplays::SoundSerialiserFrame -- the per-frame snapshot the sound replay serialiser records and
// plays back: the traffic entities the traffic module hands the sound system, one state record per
// entity, the live count and the frame's time step. No DWARF exists for this class (it is not in the
// PS3 build); the layout is read from ARTIST:
//
//   SoundSerialiserFrame::operator= 0x8264CA58 (896 B, compiler-generated): six TrafficSoundEntity copies
//     (each the member-wise copy of its Matrix44Affine, u32, f32, u16 and six bytes), six 12-byte
//     state copies (three words each: the state is a trivially copyable struct), then the count (lwz /
//     stw 0x228) and the time step (lfs / stfs 0x22C): extent 0x230.
//   AddTrafficEntity 0x82695B88: the entity is appended at 0xA30 + 0x50 * count of the static layout
//     (frame +0), the state's float (+8) is cleared with `stfsx` at 0xC18 + 12 * count.
//   SoundSerialiser::Read / Write 0x826590E0 / 0x8265BDD0: the key-frame path copies the frame at
//     +0xA30 over the frame at +0xC60 (SoundSerialiserFrame::operator=).
//
// The assert text "SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES" (AddTrafficEntity, 0x820AE7E0) names the
// class and the constant. The members below are PROVISIONAL NAMES: no DWARF/PS3/SDK name found; the
// entity type is DWARF's TrafficSoundEntity (BrnTrafficSoundInterfaces.h:46, 80 bytes), the state's
// names follow the sound classes that consume the recorded values (TrafficInAir::UpdatePhysicsData
// 0x826B7030 copies the four flags into its wheel-contact journals and reads the fifth as the crash
// flag; TrafficSkid::ProcessUpdate 0x826E32B0 takes the float as its drift factor).

#include "types.hpp"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h"   // TrafficSoundEntity

namespace BrnReplays
{
    // The 12-byte per-entity record that follows the entity array (frame +0x1E0), gated by the
    // entity's mbIsPhysical. SoundSerialiser::GetTrafficEnt 0x82682488 returns it.
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82682488 / 0x826B7030.
    struct SoundSerialiserTrafficEntityState
    {
        bool mabIsOnGround[4];   // +0x00 .. +0x03 (one per wheel; bits 0..3 of the packed byte)
        bool mbIsCrashing;       // +0x04 (bit 4)
        f32  mfDriftFactor;      // +0x08
    };                           // sizeof == 0xC

    // The frame itself (0x230 bytes). operator= is the compiler's (ARTIST 0x8264CA58).
    struct SoundSerialiserFrame
    {
        // The assert text in AddTrafficEntity / ReadUpdateFrame / WriteUpdateFrame.
        static const s32 KI_MAX_TRAFFIC_ENTITIES = 6;

        // Header-inline: ARTIST has no symbol for it, and SoundSerialiserStaticLayout::Construct 0x826ADDA8
        // stores each frame's count and time step as a pair (stw 0xC58 / stfs 0xC5C, stw 0xE88 / stfs 0xE8C),
        // interleaved with the layout's own float store, as two inlined calls do.
        void Construct()
        {
            miNumTrafficEntities = 0;
            mfTimeStep = 0.0f;
        }

        BrnTraffic::BrnTrafficIO::TrafficSoundEntity maTrafficEntities[KI_MAX_TRAFFIC_ENTITIES];   // +0x000
        SoundSerialiserTrafficEntityState            maTrafficEntityStates[KI_MAX_TRAFFIC_ENTITIES]; // +0x1E0
        s32                                          miNumTrafficEntities;                         // +0x228
        f32                                          mfTimeStep;                                   // +0x22C
    };
}
