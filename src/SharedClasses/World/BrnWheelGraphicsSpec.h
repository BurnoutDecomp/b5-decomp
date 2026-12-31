#ifndef SHAREDCLASSES_WORLD_BRNWHEELGRAPHICSSPEC_H
#define SHAREDCLASSES_WORLD_BRNWHEELGRAPHICSSPEC_H

#include "types.hpp"

// ============================================================================
// BrnWheel::GraphicsSpec  --  SharedClasses/World/BrnWheelGraphicsSpec.h
//
// The per-wheel VISUAL manifest: the resource `WHE_<id>_GR.bin` publishes as
// "<id>_Graphics" (resource type 0x1000A). It is the wheel-side twin of
// BrnVehicle::GraphicsSpec and is deliberately tiny -- a version word plus the
// two models a wheel draws with.
//
// ---- SOURCES -------------------------------------------------------------
// MEMBER NAMES + ORDER: the DecFIGS DWARF (muVersion, mpWheelModel,
// mpCaliperModel; Construct() seeds both model slots to (Model*)-1 == "absent").
// SIZE: GraphicsSpecResourceType::GetSerialisedResourceDescriptor @0x8267D478
// publishes a single {size = 0x0C, align = 0x10} block -- exactly three 32-bit
// slots, so there is no fourth member.
// VERSION: FixUp @0x82678CF0 asserts `*resource != 1`.
// CONSUMER: BrnWorld::RaceCarEntityModule::RenderRaceCar @0x822CF6A0 reads
// `*(spec + 4)` -- mpWheelModel -- as the model it instances four times.
//
// ---- MEASURED against the shipped data (wheel-load wave, 2026-08-03) -------
// Wheels/WHE_51916650_GR.BNDL, platform 4, 44 resources: the single 0x1000A
// resource (id 0xB289585E) carries TWO imports, at +0x04 and +0x08, and both
// target type-42 (CgsGraphics::Model) resources in the SAME bundle. That is the
// direct byte-level confirmation of the two model slots below -- the import
// table names the offsets the loader rebases.
//
// Both slots are plain CgsGraphics::Model pointers, as DWARF has them (BrnWheelGraphicsSpec.h:62, :63).
// ============================================================================

namespace CgsGraphics { struct Model; }

namespace BrnWheel
{

// FixUp's version gate (`*a2 != 1` -> assert).
const u32 KU_WHEEL_GRAPHICS_SPEC_VERSION = 1;

struct GraphicsSpec
{
    // ---- the serialised record (12 bytes; see the banner) -----------------
    u32 muVersion;         // +0   == KU_WHEEL_GRAPHICS_SPEC_VERSION
    CgsGraphics::Model* mpWheelModel;      // +4   (import slot 0)
    CgsGraphics::Model* mpCaliperModel;    // +8   (import slot 1)
};

} // namespace BrnWheel

#endif // SHAREDCLASSES_WORLD_BRNWHEELGRAPHICSSPEC_H
