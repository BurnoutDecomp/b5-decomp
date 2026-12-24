#ifndef SHAREDCLASSES_WORLD_BRNVEHICLEGRAPHICSSPEC_H
#define SHAREDCLASSES_WORLD_BRNVEHICLEGRAPHICSSPEC_H

#include "types.hpp"

// ============================================================================
// BrnVehicle::GraphicsSpec  --  SharedClasses/World/BrnVehicleGraphicsSpec.h
//
// The per-car VISUAL manifest: the resource `VEH_<id>_GR.bin` publishes as
// "<id>_Graphics" (resource type 0x10006). There is no per-car mesh tree in
// Paradise -- a car is muPartsCount body-part MODELS plus a locator matrix per
// part, a collision volume id per part, and the rigid-body -> skin transform
// tables the deformation system drives. Wheels are a SEPARATE resource
// (BrnWheel::GraphicsSpec).
//
// This is the type BrnWorld::RaceCarStreamer caches as
// ResourcePtr<BrnVehicle::GraphicsSpec> and BrnWorld::RaceCarEntityModule::
// RenderRaceCar @0x822CF6A0 walks to build a car's dispatch entries.
//
// ---- SOURCES -------------------------------------------------------------
// MEMBER NAMES + ORDER: the DecFIGS DWARF for SharedClasses/World/
// BrnVehicleGraphicsSpec.h (gated on the X360 ledger). Independently corroborated
// by the burnout.wiki "Vehicle Graphics Spec" table, which lists the same members
// in the same order.
// BEHAVIOUR / RELOCATION: BURNOUT_X360_ARTIST.XEX GraphicsSpecResourceType::FixUp
// @0x8267E3E8 and ::FixDown @0x8267E338 (see BrnVehicleGraphicsSpecResourceType.cpp),
// which rebase exactly the five pointer slots below plus the muPartsCount-entry
// mppRigidBodyToSkinMatrixTransforms array.
//
// ---- ⚠️ THE POINTER SLOTS ARE 4 BYTES WIDE, ON x64 TOO --------------------
// This is the single fact that decides how the render leg is written, and it was
// settled by a RUNTIME PROBE over the live loaded resource, not by reasoning
// (race-car streamer wave, 2026-07-31; the spec was dumped word-by-word straight
// out of RaceCarStreamer::OnGraphicsLoaded on the real pool-4 allocation):
//
//     base                    = 89893712
//     +0  muVersion           = 3            <- matches FixUp's `*a2 != 3` check
//     +4  muPartsCount        = 24
//     +8  mppPartModels       = 89893760     == base + 48
//     +12 muShatteredGlassPartsCount = 6
//     +16 mpShatteredGlassParts      = 89893856  == base + 144
//     +20 mpPartLocators             = 89893936  == base + 224
//     +24 mpPartVolumeIDs            = 89895472  == base + 1760
//     +28 mpNumRigidBodiesForPart    = 89895504  == base + 1792
//     +32 mppRigidBodyToSkinMatrixTransforms = 89895536 == base + 1824
//     +48.. the 24 model pointers themselves (4-byte stride: base+48 .. base+144,
//           which is exactly where mpShatteredGlassParts starts -- 6 x 12-byte
//           ShatteredGlassPart records then run base+144 .. base+216, and
//           mpPartLocators picks up at the next 16-byte boundary, base+224).
//
// `muShatteredGlassPartsCount == 6` sitting at +12 PROVES the slot at +8 is four
// bytes, not eight: a 64-bit read there would splice the count into the pointer's
// high half. So the ported .BIN keeps the 32-bit console record shape, and every
// pointer here is a LOAD-RELATIVE u32 that FixUp has already rebased to a real
// runtime address (the resource heap happens to live below 4 GB, which is what
// makes that representable at all).
//
// ⇒ Declaring these as `Model**` / `Matrix44Affine*` on the x64 gate would read
//   GARBAGE. They are u32 slots with typed accessors that widen on read. Do NOT
//   "fix" the widths to match the DWARF's pointer types -- the DWARF describes a
//   32-bit build and the DATA is still in that shape.
// ============================================================================

namespace CgsGraphics { struct Model; }

namespace rw { namespace math { namespace vpu { struct Matrix44Affine; } } }

namespace BrnVehicle
{

// FixUp's version gate (`*a2 != 3` -> assert). Probe-confirmed: the shipped
// VEH_PUSMC01_GR.bin carries 3.
const u32 KU_VEHICLE_GRAPHICS_SPEC_VERSION = 3;

// One cracked/shattered glass pane. 12 bytes (probe: 6 records fill
// base+144 .. base+216). mpModel is the same 4-byte load-relative slot as the
// body-part model pointers.
struct ShatteredGlassPart
{
    CgsGraphics::Model* mpModel;   // +0  (DWARF :56)
    u32 muBodyPartIndex;    // +4  index into the mppPartModels table
    u32 muBodyPartType;     // +8  E_TAGPOINT_GLASS_* -- minus 16 it is the PANE INDEX, the
                            //     same subtraction RenderRaceCar @0x822D09D4 and the L2 glass
                            //     drain both do (`addi r30, r11, -0x10`).

    // The pane's own SHATTERED model -- the thing RenderRaceCar's cracked-glass loop submits
    // in place of the body mesh the damage flags excluded. Same 4-byte load-relative slot as
    // the body-part model pointers (see the banner); widened on read like every sibling here.
    const CgsGraphics::Model* GetModel() const;
};

struct GraphicsSpec
{
    // ---- the serialised record (offsets probe-verified; see the banner) ----
    u32 muVersion;                              // +0   == KU_VEHICLE_GRAPHICS_SPEC_VERSION
    u32 muPartsCount;                           // +4   body-part count (24 on the Cavalry)
    CgsGraphics::Model** mppPartModels;         // +8   -> Model*[muPartsCount]
    u32 muShatteredGlassPartsCount;             // +12  NOT rebased (an inline count)
    ShatteredGlassPart* mpShatteredGlassParts;  // +16  -> ShatteredGlassPart[count]
    rw::math::vpu::Matrix44Affine* mpPartLocators;   // +20  -> Matrix44Affine[muPartsCount]
    u8* mpPartVolumeIDs;                        // +24  -> u8[muPartsCount]
    u8* mpNumRigidBodiesForPart;                // +28  -> u8[muPartsCount]
    rw::math::vpu::Matrix44Affine** mppRigidBodyToSkinMatrixTransforms;   // +32  -> Matrix44Affine*[muPartsCount]

    // ---- typed accessors ------------------------------------------------

    const CgsGraphics::Model* GetPartModel( u32 luPart ) const
    {
        return ( mppPartModels != 0 ) ? mppPartModels[luPart] : 0;
    }

    const rw::math::vpu::Matrix44Affine* GetPartLocators() const
    {
        return mpPartLocators;
    }

    const ShatteredGlassPart* GetShatteredGlassParts() const
    {
        return mpShatteredGlassParts;
    }

    const u8* GetPartVolumeIDs() const
    {
        return mpPartVolumeIDs;
    }

    const u8* GetNumRigidBodiesForPart() const
    {
        return mpNumRigidBodiesForPart;
    }
};

// Defined out of line because it needs GraphicsSpec::Widen, which is declared below the
// record it belongs to (the record is laid out first so its offsets read in disc order).
inline const CgsGraphics::Model* ShatteredGlassPart::GetModel() const
{
    return mpModel;
}

// BrnWheel::GraphicsSpec is the wheel-side twin (DWARF: muVersion, mpWheelModel,
// mpCaliperModel; Construct() seeds both models to (Model*)-1 == "absent"). Its own
// home lands with the wheel graphics TU -- NOT declared here, so this header stays the
// single definition of the vehicle side.

} // namespace BrnVehicle

#endif // SHAREDCLASSES_WORLD_BRNVEHICLEGRAPHICSSPEC_H
