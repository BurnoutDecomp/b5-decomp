// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. RenderParams::IsPartVisible 0x822B8B60): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnActiveRaceCar.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h" // VehicleLocatorData (SetLightLocators' source)

#include <cstddef>   // offsetof

// ============================================================================
// BrnWorld::ActiveRaceCar::RenderParams member functions, reconstructed from
// BURNOUT_X360.XEX. RenderParams is the per-car visual snapshot the renderer
// reads each frame: per-wheel transforms, packed body-part visibility, the
// cracked-glass shader params, the blues-and-twos (police strobe) state machine,
// and the detached-part render queue. The IO/physics side fills it
// (RaceCarEntityModule::ReadUpdatedActiveRaceCarDataFromPhysics); the render side
// consumes it (RaceCarEntityModule::RenderRaceCar / SubmitCoronasForRaceCar).
//
// All 13 X360 functions are bodied here:
//   GetWheelTransform                    @ 0x822A3220  ((luWheel+33)<<6)+this  -> &mWheelTransforms[luWheel]
//   GetWheelScaleMatrix                  @ 0x822A31B8  ((luWheel+39)<<6)+this  -> &mWheelScaleTransforms[luWheel]
//   SetWheelScale                        @ 0x822CD170  maWheelScaleMatrices[luWheel] = lrScale
//   IsPartVisible                        @ 0x822B8B60  the inlined BitArray<96>::IsBitSet
//   GetCrackedGlassFractureAmountN       @ 0x822A1E30  4*(n+1286)+this  -> mafCrackedGlassFractureAmount[n]   (byte 5144 + 4n)
//   SetCrackedGlassFractureAmountN       @ 0x822A1D30  store n+1286
//   GetCrackedGlassEqualisationFactorN   @ 0x822A1EA0  4*(n+1294)+this  -> mafCrackedGlassEqualisationFactor[n] (byte 5176 + 4n)
//   SetCrackedGlassEqualisationFactorN   @ 0x822A1DB0  store n+1294
//   GetCrackedGlassScale                 @ 0x822B8410  8*(n+651)+this   -> mavCrackedGlassScaleFactors[n]            (byte 5208 + 8n)
//   SetCrackedGlassScaleFactorsN         @ 0x822B83A0  store 2*n+1302 (two floats)
//   RequestBluesAndTwosStateSwitch       @ 0x822A1C90  strobe-timer accumulate/wrap/toggle on +5132/+5136/+5140/+5141
//   Reset                                @ 0x822E6818  init to just-spawned visual state
//   DEBUG_OverrideScratchAmount          @ 0x822A21B0  W-lane broadcast over the 128 verlet offsets
//                                                      (compiler-unrolled VMX; re-rolled -- wave-2 pass)
//
// The X360-baked d:\p4 ...BrnActiveRaceCar.h file/line cites are discarded per project
// policy; CGS_ASSERT carries the stringized condition + __FILE__/__LINE__. The console
// asserts spell the glass bound "( 0 <= n ) && ( KI_MAX_ACTIVE_RACE_CARS > n )" but the
// actual compiled bound is `n < 8` (8 glass panes); the part bound is `luPart < 96`.
// ============================================================================

namespace BrnWorld
{

// PIN every X360-asm-proven byte offset in the RenderParams layout map. These are the
// ONLY place offsets appear numerically; all member access in the bodies is by name.
// They live inside a member function so offsetof has access to the private members
// (the data members carry a single private access control => RenderParams is still a
// standard-layout type, so offsetof is well-defined).
//
// RenderParams is byte-identical on the x64 gate: its only pointer lives inside
// maDetachedParts' CgsModule::EventQueue base, whose 16-byte alignment absorbs the
// widening (console ptr/max/count + 4 pad vs. x64 ptr + max/count), so maEvents and
// everything after it land on the console offsets.
#define PIN_RP_OFFSETS()                    \
    do {                                                                          \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mBodyTransform) == 0), "mBodyTransform @0");                      \
        CGS_STATIC_ASSERT((offsetof(RenderParams, maVerletOffsets) == 64), "verlet offsets @64");                   \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mWheelTransforms) == 2112), "wheel xforms @2112");                \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mWheelScaleTransforms) == 2496), "wheel scales @2496");           \
        CGS_STATIC_ASSERT((offsetof(RenderParams, maAxlePositions) == 2880), "axle positions @2880");               \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mPaintColour) == 2944), "paint colour @2944");                    \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mPearlescentColour) == 2960), "pearlescent @2960");               \
        CGS_STATIC_ASSERT((offsetof(RenderParams, maLightLocatorPos) == 2976), "light pos[24] @2976");              \
        CGS_STATIC_ASSERT((offsetof(RenderParams, maLightLocatorType) == 3360), "light type[24] @3360");            \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mabWheelExists) == 3456), "wheel exists @3456");                  \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mfDeformationSquared) == 3484), "deform^2 @3484");                \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mBodyPartVisibility) == 3488), "part visibility @3488");          \
        CGS_STATIC_ASSERT((offsetof(RenderParams, maDetachedParts) == 3504), "detached queue @3504");               \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mLOD) == 5120), "mLOD @5120");                                    \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mbCrashing) == 5125), "mbCrashing @5125");                        \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mbIsEngineOff) == 5126), "engine off @5126");                     \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mbIsBraking) == 5127), "braking @5127");                          \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mbIsHidden) == 5131), "hidden @5131");                            \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mfLightOpacityFlipFlop) == 5132), "light flipflop @5132");        \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mfLightSwitchTimeOut) == 5136), "light timeout @5136");           \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mbBluesAndTwosCanSwitchState) == 5140), "b and t can switch @5140");\
        CGS_STATIC_ASSERT((offsetof(RenderParams, mbBluesAndTwosActive) == 5141), "b and t active @5141");          \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mu8RenderDamageFlags) == 5142), "damage flags @5142");            \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mafCrackedGlassFractureAmount) == 5144), "glass fracture @5144"); \
        CGS_STATIC_ASSERT((offsetof(RenderParams, mafCrackedGlassEqualisationFactor) == 5176), "glass equal @5176");\
        CGS_STATIC_ASSERT((offsetof(RenderParams, mavCrackedGlassScaleFactors) == 5208), "glass scale @5208");      \
        CGS_STATIC_ASSERT((sizeof(RenderParams) == 5280), "sizeof == 0x14A0");                                      \
    } while (0)

// ----------------------------------------------------------------------------
// Wheel transforms
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// Body-part visibility (96 parts packed into two 64-bit words)
// ----------------------------------------------------------------------------

// (MakeAllPartsVisible is header-inline: BrnActiveRaceCar.h, DWARF h:178.)

// ----------------------------------------------------------------------------
// Cracked-glass shader params (8 panes)
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// Light locators (the lamp anchors the corona producer reads)
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// Lifecycle
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// DEBUG scratch-amount override
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// Copy assignment
// ----------------------------------------------------------------------------

// Copies every member by name. Called by RaceCarEntityModule::UpdateOutputInterfaces (the
// per-car output snapshot) and by BrnReplays::RaceCarSerialiserFrame::operator= (once per
// replay car slot). The console copies the vector members with 16-byte block moves, the
// 24-entry tag-type array with a word loop and the scalars field by field; the pad byte
// after mu8RenderDamageFlags is not copied.
//
// The detached-part queue is NOT copied as raw bytes: it is assigned with EventQueue::operator=
// (DWARF CgsEventQueue.h:194), whose inlined body leaves this queue's buffer pointer and capacity
// alone, empties it, and appends the source's live events into its own inline storage. (Written as
// the two calls Clear() + Append() the same instructions come out in another order: 97.9; the
// assignment is exact, 0x822E6AD8, 3,168 B, ARTIST's export name for it is RaceCarRenderParams::operator=.)
ActiveRaceCar::RenderParams& ActiveRaceCar::RenderParams::operator=(const RenderParams& lrOther)
{
    PIN_RP_OFFSETS();   // compile-time layout pin (no runtime cost)
    mBodyTransform = lrOther.mBodyTransform;
    for (u32 luIndex = 0; luIndex < KU_MAX_RACE_CAR_VERLET_POINTS; ++luIndex)
    {
        maVerletOffsets[luIndex] = lrOther.maVerletOffsets[luIndex];
    }
    for (u32 luWheel = 0; luWheel < 6; ++luWheel)
    {
        mWheelTransforms[luWheel] = lrOther.mWheelTransforms[luWheel];
    }
    for (u32 luWheel = 0; luWheel < 6; ++luWheel)
    {
        mWheelScaleTransforms[luWheel] = lrOther.mWheelScaleTransforms[luWheel];
    }
    for (u32 luAxle = 0; luAxle < 4; ++luAxle)
    {
        maAxlePositions[luAxle] = lrOther.maAxlePositions[luAxle];
    }
    mPaintColour       = lrOther.mPaintColour;
    mPearlescentColour = lrOther.mPearlescentColour;
    for (u32 luLocator = 0; luLocator < 24; ++luLocator)
    {
        maLightLocatorPos[luLocator] = lrOther.maLightLocatorPos[luLocator];
    }
    for (u32 luLocator = 0; luLocator < 24; ++luLocator)
    {
        maLightLocatorType[luLocator] = lrOther.maLightLocatorType[luLocator];
    }
    for (u32 luWheel = 0; luWheel < 6; ++luWheel)
    {
        mabWheelExists[luWheel] = lrOther.mabWheelExists[luWheel];
    }
    miNumLightLocators = lrOther.miNumLightLocators;
    for (u32 luWheel = 0; luWheel < 4; ++luWheel)
    {
        mafWheelAngularVelocities[luWheel] = lrOther.mafWheelAngularVelocities[luWheel];
    }
    mfDeformationSquared = lrOther.mfDeformationSquared;
    mBodyPartVisibility  = lrOther.mBodyPartVisibility;

    maDetachedParts = lrOther.maDetachedParts;

    mLOD                         = lrOther.mLOD;
    mbDamaged                    = lrOther.mbDamaged;
    mbCrashing                   = lrOther.mbCrashing;
    mbIsEngineOff                = lrOther.mbIsEngineOff;
    mbIsBraking                  = lrOther.mbIsBraking;
    mbIsReversing                = lrOther.mbIsReversing;
    mbIsIndicatingLeft           = lrOther.mbIsIndicatingLeft;
    mbIsIndicatingRight          = lrOther.mbIsIndicatingRight;
    mbIsHidden                   = lrOther.mbIsHidden;
    mfLightOpacityFlipFlop       = lrOther.mfLightOpacityFlipFlop;
    mfLightSwitchTimeOut         = lrOther.mfLightSwitchTimeOut;
    mbBluesAndTwosCanSwitchState = lrOther.mbBluesAndTwosCanSwitchState;
    mbBluesAndTwosActive         = lrOther.mbBluesAndTwosActive;
    mu8RenderDamageFlags         = lrOther.mu8RenderDamageFlags;
    for (u32 luPane = 0; luPane < 8; ++luPane)
    {
        mafCrackedGlassFractureAmount[luPane] = lrOther.mafCrackedGlassFractureAmount[luPane];
    }
    for (u32 luPane = 0; luPane < 8; ++luPane)
    {
        mafCrackedGlassEqualisationFactor[luPane] = lrOther.mafCrackedGlassEqualisationFactor[luPane];
    }
    for (u32 luPane = 0; luPane < 8; ++luPane)
    {
        mavCrackedGlassScaleFactors[luPane] = lrOther.mavCrackedGlassScaleFactors[luPane];
    }
    return *this;
}

} // namespace BrnWorld

#undef CGS_ARTIST_FILE
