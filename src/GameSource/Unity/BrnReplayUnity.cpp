// BrnReplayUnity: one of ARTIST's unity translation units (DWARF compile unit BrnReplayUnity.cpp),
// ARTIST 0x8264B400-0x82661054.
// Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 18/24 transitions forward);
// first member: the one PS3's static constructor names (_GLOBAL__I_ of BrnReplays::ReplayModule::Construct).
//
// The first twelve members are the ones DWARF's compile unit lists (the PS3 build). The rest are the X360-only
// Replays sources whose functions ARTIST lays out inside the same range (PS3 has no counterpart, so DWARF has no
// dump for them): PropEntitySerialiser 0x8264C6C0..0x8265AA40 and its frame (0x82653120..0x826586B0),
// TrafficEntitySerialiser 0x8264C710..0x8265F4E8 with its physics / frame bodies (0x82653418, 0x826533D8,
// 0x8265AE98, 0x8265B710), the sound / effects / GUI-module serialisers (0x8264C9D8..0x8265BDD0), the quantisers
// (0x8264C7E8..0x8265ACC8), the GPU disk write stream (0x8264D510..0x8265C648) and the director serialiser
// (0x82650340). Inside the unit the XDK sees every callee body, as it did for ARTIST: TrafficEntitySerialiser::
// CheckStaticLayoutCleared inlines TrafficSerialiserFrame::Clear (0x826533D8, also kept out of line), and
// DirectorBridgeSerialiser::Read / Write inline BaseSerialiser::Serialise (DWARF BrnReplayBaseSerialiser.cpp:97).

// ARTIST 0x822BBC28 (PropSerialiserFrame::SetPropAddedToScene), 0x822CD818 and 0x822CD920 load CgsBitArray.h by the
// nested-include spelling (..\containers\./CgsBitArray.h); the header selects it from this define.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "../Replays/BrnReplayModule.cpp"
#include "../Replays/BrnReplayModule_Prepare.cpp"  // holds functions of BrnReplayModule.cpp (x360 tree split)
#include "../Replays/BrnReplayDebugComponent.cpp"
#include "../Replays/BrnReplayBaseSerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayDirectorBridgeSerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayRaceCarEntitySerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayRaceCarSerialiserFrame.cpp"  // holds functions of BrnReplayRaceCarEntitySerialiser.cpp (x360 tree split)
#include "../Replays/Serialisers/BrnReplayGameModuleSerialiser.cpp"
#include "../Replays/Stream/BrnReplayReadStream.cpp"
#include "../Replays/Stream/BrnReplayWriteStream.cpp"
#include "../Replays/Stream/BrnReplayDiskReadStream.cpp"
#include "../Replays/BrnReplayModuleIO.cpp"
// X360-only members of the range:
#include "../Replays/Serialisers/BrnReplayPropEntitySerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayPropSerialiserFrame.cpp"
#include "../Replays/Serialisers/BrnReplayTrafficEntitySerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayTrafficEntitySerialiserPhysics.cpp"
#include "../Replays/Serialisers/BrnReplayTrafficSerialiserFrame.cpp"
#include "../Replays/Serialisers/BrnReplaySoundSerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayEffectsSerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayDirectorSerialiser.cpp"
#include "../Replays/Serialisers/BrnReplayGuiModuleSerialiser.cpp"
#include "../Replays/BrnReplayGuiModuleStaticLayout.cpp"
#include "../Replays/BrnGuiModuleAboveCarObjectLayout.cpp"
#include "../Replays/BrnReplayQuantisedVector4.cpp"
#include "../Replays/BrnReplayQuantisedQuatPos.cpp"
#include "../Replays/RingBuffer_float.cpp"
#include "../Replays/Stream/BrnReplayGPUDiskWriteStream.cpp"
