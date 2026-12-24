// BrnCursor.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX; every body is byte-matched against it.
//
//   Construct                        @0x82416690     ClampPosition                    @0x82425078
//   SetDelta(f32,f32,f32)            @0x82416750     SetDelta(Vector2,f32)            @0x82410BF0
//   UpdateToSnapLocations            @0x8242C3A8     FindClosestSnapIndex             @0x824168B8
//   FindClosestSnapIndexInDirection  @0x82416AD0     SetActive / SetInactive / SetAlwaysSnap
//   SetPosition                      @0x82428AD8     Update                           @0x824941A8
//
// The vector maths is rwmath's own (rw::math::vpu Vector2 operations: Magnitude, Normalize, Dot, operator- / -= / *= / !=,
// IsZero, Set / SetZero / SetX / SetY, VecFloatRef lane compares and Clamp), the calls DWARF lists for each body, so the XDK
// emits ARTIST's VMX128 sequences itself. The locals are DWARF's (BrnCursor.cpp:140..:320 in _compile/BrnGuiComponentUnity.cpp).
//
// Float words the bodies load, read from the image: flt_82001CC0 = 0.0f, flt_82001C98 = 1.0f, flt_820037C8 = -1.0f,
// flt_82005D9C = 10000.0f, flt_8204F664 = FLT_MAX, flt_8204C5B4 = 0.60000002f, flt_8204C5B8 = 0.2f, flt_82004014 = 0.1f,
// flt_8204B630 = FLT_EPSILON (the IsZero tolerance), flt_82005548 = 2.5f, flt_82004A20 = 10.0f, flt_820138DC = 50.0f,
// flt_82F256E8 = 4.0f, flt_82F256E4 = 2.0f. The five snap-pull literals are open-coded in UpdateToSnapLocations (DWARF names
// none of them); the five class statics below are DWARF's.
// ===================================================================================

#include "GameSource/Gui/Flow/Screen/Components/BrnCursor.h"
#include <cfloat>   // FLT_MAX (flt_8204F664 == 0x7F7FFFFF)
// ARTIST 0x82CD0898..0x82CD0950: this unity runs the GUI default values and VEC_EPSILON, then BrnGameStateSharedIO.h's constants and the
// triangle / traffic group.
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"          // GuiEventMapCursorStatus
#include <cmath>    // std::fabs (SetDelta's and SetPosition's asserts)
#include "rw/math/vpu/vector2_operation.h"   // vpu::operator!= (SetPosition's position compare), Magnitude, Dot
#define CGS_ARTIST_BRNCURSOR_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnCursor.cpp"
#define CGS_ARTIST_BRNCURSOR_H "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnCursor.h"
namespace BrnGui
{

// ---- the five DWARF-named class statics (definitions at BrnCursor.cpp:23-:27) ---------
const f32 GuiCursor::KF_SNAPDIRECTION_MIN_DOT   = 0.1f;          // flt_82004014
const f32 GuiCursor::KF_SNAPDIRECTION_DOTWEIGHT = 0.0f;          // flt_82001CC0 -- see
                                                                 // FindClosestSnapIndexInDirection
const f32 GuiCursor::KF_SNAP_DEADZONE           = 0.60000002f;   // flt_8204C5B4
const f32 GuiCursor::KF_AUTOREPEAT_WAIT_DELAY   = 0.2f;          // flt_8204C5B8
const f32 GuiCursor::KF_AUTOREPEAT_REPEAT_DELAY = 0.1f;          // flt_82004014

// @ 0x824941A8
void GuiCursor::Update()
{
    // BrnCursor.h:380 (the header's own assert, ARTIST 0x824941E0) and DWARF's lMapCursorStatus (h:382): the
    // GuiEventMapCursorStatus payload, posted through StateInterface::OutputGuiEvent (inlined, wrapper {32, 560, 16}).
    CGS_ASSERT_AT( mpStateInterface != 0, "mpStateInterface", CGS_ARTIST_BRNCURSOR_H, 380 );

    GuiEventMapCursorStatus lMapCursorStatus;
    lMapCursorStatus.mv2Position      = mv2Position;
    lMapCursorStatus.miAnimationState = meAnimationState;
    lMapCursorStatus.miDisplayState   = meDisplayState;
    mpStateInterface->OutputGuiEvent(lMapCursorStatus);
}

// @ 0x82416690
// Chain to the GuiComponent base, then plant the idle cursor: the caller's movement
// scalar, the caller's start position in the +0xA0 lane (z/w zeroed by the `std r9` that
// fills the top half of the stack quad the following `lvx128` reads), a zero delta, a
// zero bounds rect, no snap lock, inactive display, idle animation, snapping off.
//
// PPC FLOAT ABI: f1/f2/f3 consume the r6/r7/r8 GPR slots, so the parent name arrives in
// r9 (`mr r6, r9` @0x824166AC hands it straight to the base call as its 3rd argument).
// mv2LastOutputPosition (+0xC0) is deliberately NOT written here -- the console leaves it
// holding whatever the pool memory held, and SetPosition's first call compares against it.
void GuiCursor::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                          f32 lfMovementScalar, f32 lfX, f32 lfY,
                          const char* lpacParentName)
{
    CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

    mfMovementScalar = lfMovementScalar;          // stfs f31, 0x8C(r31)
    mfFirstInputTime = 0.0f;                      // stfs f0(flt_82001CC0), 0x90(r31)
    mfLastInputTime  = 0.0f;                      // stfs f0, 0x94(r31)

    // DWARF's calls: Vector2::Set (the x / y pair is built on the stack with a zeroed top half, then `lvx128` and
    // `stvx128 v13, r31, 0xA0`), Vector2::SetZero and Vector4::SetZero.
    mv2Position.Set(lfX, lfY);
    mv4BoundsRect.SetZero();                      // stvx128 v0(zero), r31, 0xD0

    muLockedToIndex  = KU_INVALID_SNAP_INDEX;     // stw r6(-1), 0xE0(r31)
    meDisplayState   = E_DISPLAY_INACTIVE;        // stw r5(2),  0xE4(r31)
    meAnimationState = E_ANIM_IDLE;               // stw r10(4), 0xE8(r31)
    mbAlwaysSnap     = false;                     // stb r9(0),  0xEC(r31)
    mv2LastDelta.SetZero();                       // stvx128 v0(zero), r31, 0xB0
}

// @ 0x82425078
// Push mv2Position back inside mv4BoundsRect, which is laid out (minX, minY, maxX, maxY)
// across the (x, y, z, w) lanes -- that assignment is MEASURED, not assumed: the four
// early tests permute the bounds quad by 0, 8, 4 and 12 bytes (`lvsl`/`vperm` with
// r8 = 0/8/4/12) before comparing against the splatted x, x, y, y of the position.
//
// Returns false and touches nothing when the position is already inside; the console
// tests first and clamps second rather than clamping unconditionally.
bool GuiCursor::ClampPosition()
{
    // DWARF's calls: rw::math::vpu::operator< / operator> on (VecFloatRef<axis>, VecFloatRefIndex) against
    // Vector4::operator[] (`lvsl` / `vperm` with the lane index 0 / 8 / 4 / 12 bytes, `vcmpgtfp.`), then
    // Clamp(float, float, float) on the lane values and Vector2::SetX / SetY (`stfs` + `lvx128`).
    if (mv2Position.X() < mv4BoundsRect[0] || mv2Position.X() > mv4BoundsRect[2] ||
        mv2Position.Y() < mv4BoundsRect[1] || mv2Position.Y() > mv4BoundsRect[3])
    {
        mv2Position.SetX(rw::math::vpu::Clamp(float(mv2Position.X()), float(mv4BoundsRect[0]), float(mv4BoundsRect[2])));
        mv2Position.SetY(rw::math::vpu::Clamp(float(mv2Position.Y()), float(mv4BoundsRect[1]), float(mv4BoundsRect[3])));
        return true;
    }

    return false;
}

// @ 0x82416750  (exported unnamed as sub_82416750; identified by its two assert strings,
// which name the function outright: "... send to GuiCursor::SetDelta")
// The per-axis entry point: scale both axes by mfMovementScalar, flip the y axis (device
// space grows downward while the stick's +y is up) and hand the pair to the vector form.
void GuiCursor::SetDelta(f32 lfXDelta, f32 lfYDelta, f32 lfTimeStep)
{
    // BrnCursor.cpp:94 / :95 on the console. Non-fatal: the body proceeds either way.
    CGS_ASSERT(std::fabs(lfXDelta) <= 1.0f,
               "Invalid x delta send to GuiCursor::SetDelta");
    CGS_ASSERT(std::fabs(lfYDelta) <= 1.0f,
               "Invalid y delta send to GuiCursor::SetDelta");

    Vector2 lv2Delta;
    lv2Delta.mV.x = mfMovementScalar * lfXDelta;                     // fmuls f0, f0, f31
    lv2Delta.mV.y = (mfMovementScalar * lfYDelta) * -1.0f;  // fmuls f13, then * flt_820037C8 (-1.0f)
    lv2Delta.mV.z = 0.0f;                                            // std r25(0), 0(r11)
    lv2Delta.mV.w = 0.0f;

    SetDelta(lv2Delta, lfTimeStep);
}

// @ 0x82410BF0
// The vector form, and the fork that decides what "moving the cursor" even means:
//
//  * snapping OFF -- the cursor is a free pointer, so the delta is simply integrated into
//    the position and nothing else happens (no autorepeat, no latch).
//  * snapping ON  -- the delta is a DISCRETE menu nudge, so it is gated by an autorepeat
//    timer and only ever LATCHED into mv2LastDelta for UpdateToSnapLocations to consume;
//    the position is not touched here at all. The first push past the deadzone fires
//    immediately, then the stick must be held KF_AUTOREPEAT_WAIT_DELAY before the second
//    step and KF_AUTOREPEAT_REPEAT_DELAY between every step after that. Letting the stick
//    fall back inside the deadzone clears both timers, so the next push fires at once.
//
// lfTimeStep is an ABSOLUTE time, not a frame delta: it is compared against the stored
// times PLUS a delay, and stored into them verbatim. (The DWARF's parameter name is kept.)
void GuiCursor::SetDelta(Vector2 lv2Delta, f32 lfTimeStep)
{
    if (mbAlwaysSnap)
    {
        // BrnCursor.h:272 (ARTIST 0x82410C50, the header's own assert). Non-fatal: the timing arithmetic below runs anyway.
        CGS_ASSERT_AT(lfTimeStep > 0.0f, "Must have a valid time to use autorepeat", CGS_ARTIST_BRNCURSOR_H, 272);

        bool lbUseInput = false;   // DWARF h:278

        // rw::math::vpu::Magnitude(Vector2) > VecFloat: `vcmpgtfp.` against the splatted deadzone.
        if (rw::math::vpu::Magnitude(lv2Delta) > KF_SNAP_DEADZONE)
        {
            if (mfFirstInputTime == 0.0f)
            {
                mfFirstInputTime = lfTimeStep;   // stfs f30, 0x90(r31)
                lbUseInput = true;
            }
            else if (lfTimeStep > (mfFirstInputTime + KF_AUTOREPEAT_WAIT_DELAY) &&
                     lfTimeStep > (mfLastInputTime  + KF_AUTOREPEAT_REPEAT_DELAY))
            {
                mfLastInputTime = lfTimeStep;    // stfs f30, 0x94(r31)
                lbUseInput = true;
            }

            if (lbUseInput)
            {
                mv2LastDelta = lv2Delta;         // stvx128 v127, r31, 0xB0
            }
        }
        else
        {
            mfFirstInputTime = 0.0f;             // stfs f31(flt_82001CC0), 0x90(r31)
            mfLastInputTime  = 0.0f;             // stfs f31, 0x94(r31)
        }
    }
    else
    {
        // rw::math::vpu::operator+= (`lvx128 / vaddfp128 / stvx128` on this+0xA0).
        mv2Position += lv2Delta;
    }
}

// @ 0x824168B8
// Plain nearest-neighbour over the caller's snap list, measured from the CURRENT cursor
// position. Three asserts bracket it and none of them is a guard: with an empty list the
// console still runs the (zero-trip) loop and still returns KU_INVALID_SNAP_INDEX.
u32 GuiCursor::FindClosestSnapIndex(Vector2* lpv2Locations, u32 luNumLocations)
{
    u32 luClosestIndex    = KU_INVALID_SNAP_INDEX;   // li r20, -1
    f32 lfClosestDistance = FLT_MAX;                 // flt_8204F664 == 0x7F7FFFFF

    // BrnCursor.cpp:275.
    CGS_ASSERT_STREAM_AT(luNumLocations != 0, "No snap locations provided", CGS_ARTIST_BRNCURSOR_FILE, 275);

    for (u32 luIndex = 0; luIndex < luNumLocations; ++luIndex)
    {
        // DWARF's calls: rw::math::vpu::operator-(Vector2, Vector2), Magnitude(Vector2) and VecFloat::operator float
        // (`vsubfp`, the VMX 2-lane length with its zero guard, `stvx128 ; lfs`).
        const f32 lfDistance = rw::math::vpu::Magnitude(mv2Position - lpv2Locations[luIndex]);

        if (lfDistance < lfClosestDistance)
        {
            lfClosestDistance = lfDistance;
            luClosestIndex    = luIndex;
        }
    }

    // BrnCursor.cpp:290 / :291.
    CGS_ASSERT_STREAM_AT(luClosestIndex != KU_INVALID_SNAP_INDEX, "Did not find an index to snap to.", CGS_ARTIST_BRNCURSOR_FILE, 290);
    CGS_ASSERT_STREAM_AT(luClosestIndex < luNumLocations,
    "Found an index larger than the number of indices to snap to", CGS_ARTIST_BRNCURSOR_FILE, 291);

    return luClosestIndex;
}

// @ 0x82416AD0
// Nearest-neighbour WEIGHTED BY DIRECTION: the caller's direction is normalised once, each
// candidate's offset from the cursor is normalised per iteration, and only candidates whose
// dot with the direction reaches KF_SNAPDIRECTION_MIN_DOT are considered at all. The score
// is `dot / distance + dot * KF_SNAPDIRECTION_DOTWEIGHT` and the LARGEST score wins, so
// among the candidates lying in roughly the right direction the nearest one is preferred.
//
// KF_SNAPDIRECTION_DOTWEIGHT IS 0.0f IN THE SHIPPED IMAGE (flt_82001CC0 == 0x00000000, the
// same rodata zero Construct stores into the input timers). The `fmadds f0, f0, f12, f10`
// that applies it is emitted regardless, so it is reproduced rather than folded away -- but
// the second term contributes nothing at runtime. [FLAG tuned-to-zero]
//
// No assert fires here, and there is no zero-length guard on the DIRECTION (unlike the
// per-candidate offset, which does get the `vsel` zero guard): the only caller,
// UpdateToSnapLocations, has already established that the direction is non-zero.
//
// The initial best score is 0.0f rather than -FLT_MAX, so a candidate must beat zero
// outright; with a non-negative distance and a dot of at least +0.1 that is always true
// for anything that passes the gate.
u32 GuiCursor::FindClosestSnapIndexInDirection(Vector2* laSnapLocations, u32 luNumSnapLocations,
                                               Vector2 lDirection)
{
    // DWARF's locals (BrnCursor.cpp:312..:320) and calls: Normalize(Vector2) once for the direction and once per
    // candidate, operator-(Vector2, Vector2), Dot / Magnitude, operator/(float, VecFloat) and operator+(float, VecFloat).
    u32 luSmallestDistanceIndex = KU_INVALID_SNAP_INDEX;
    f32 lfLargestQuotient       = 0.0f;
    Vector2 lNormalisedDirection = rw::math::vpu::Normalize(lDirection);

    for (u32 luSnapToIndex = 0; luSnapToIndex < luNumSnapLocations; ++luSnapToIndex)
    {
        Vector2 lDiff           = laSnapLocations[luSnapToIndex] - mv2Position;
        Vector2 lNormalisedDiff = rw::math::vpu::Normalize(lDiff);
        f32 lfLocationDirectionDot = rw::math::vpu::Dot(lNormalisedDirection, lNormalisedDiff);

        if (lfLocationDirectionDot >= KF_SNAPDIRECTION_MIN_DOT)
        {
            f32 lfQuotient = (lfLocationDirectionDot * KF_SNAPDIRECTION_DOTWEIGHT) +
                             (lfLocationDirectionDot / rw::math::vpu::Magnitude(lDiff));

            if (lfQuotient > lfLargestQuotient)
            {
                lfLargestQuotient       = lfQuotient;
                luSmallestDistanceIndex = luSnapToIndex;
            }
        }
    }

    return luSmallestDistanceIndex;
}

// @ 0x8242C3A8
// The per-frame snap driver, and the only thing that ever consumes the mv2LastDelta latch
// SetDelta builds.
//
// Pick a target: while snapping is on, a latched stick nudge means "move in that direction"
// (directional search) and no nudge means "re-find where I already am" (plain nearest);
// with snapping off it is always the plain nearest. Either way the latch is consumed --
// zeroed -- so one stick push produces exactly one step.
//
// Then decide how hard to pull. With snapping on the cursor is placed exactly on the
// target. With snapping off the pull is graded by distance: inside 2.5 units it locks on
// outright, out to 10 units it is dragged 4/d of the way there, out to 50 units 2/d of the
// way, and beyond 50 it is left alone entirely -- which is what makes a free cursor feel
// magnetic near an icon and free in open space. Only the lock-on cases count as "snapped",
// and that flag is what drives the display state and the reported lock index.
//
// lbClampCursor (DWARF's name) is the CLAMP flag: it is forwarded to ClampPosition and to
// SetPosition, not to either search.
GuiCursor::SnapResults GuiCursor::UpdateToSnapLocations(Vector2* laSnapLocations,
                                                        u32 luNumSnapLocations,
                                                        bool lbClampCursor)
{
    // DWARF's locals (BrnCursor.cpp:140 / :141 / :170 / :171 / :183 / :184 / :235 / :238 / :249).
    bool lbIslockedToIndex = false;   // r28
    u32  luClosestIndex;

    if (mbAlwaysSnap)
    {
        lbIslockedToIndex = true;   // li r28, 1 -- set BEFORE the search, unconditionally

        // DWARF's calls: rw::math::vpu::IsZero on the latch's lanes (|lane| <= EPSILON), VecFloat(EPSILON), Vector2::SetZero.
        if (rw::math::vpu::IsZero(mv2LastDelta))
        {
            luClosestIndex = FindClosestSnapIndex(laSnapLocations, luNumSnapLocations);
        }
        else
        {
            luClosestIndex = FindClosestSnapIndexInDirection(laSnapLocations, luNumSnapLocations, mv2LastDelta);
        }

        mv2LastDelta.SetZero();
    }
    else
    {
        luClosestIndex = FindClosestSnapIndex(laSnapLocations, luNumSnapLocations);
    }

    if (luClosestIndex != KU_INVALID_SNAP_INDEX)
    {
        Vector2 lDiff = mv2Position - laSnapLocations[luClosestIndex];
        f32 lfDistance = rw::math::vpu::Magnitude(lDiff);

        if (mbAlwaysSnap)
        {
            lbIslockedToIndex = true;
            mv2Position = laSnapLocations[luClosestIndex];
        }
        else if (lfDistance < 2.5f)
        {
            lbIslockedToIndex = true;
            mv2Position = laSnapLocations[luClosestIndex];
        }
        else if (lfDistance < 10.0f)
        {
            f32 lfScaler0 = 4.0f / lfDistance;
            lDiff *= lfScaler0;
            mv2Position -= lDiff;
        }
        else if (lfDistance < 50.0f)
        {
            f32 lfScaler1 = 2.0f / lfDistance;
            lDiff *= lfScaler1;
            mv2Position -= lDiff;
        }
    }

    if (lbIslockedToIndex)
    {
        // Read BEFORE the index store, exactly as the console orders the two.
        const DisplayState lePreviousState = meDisplayState;

        muLockedToIndex = luClosestIndex;

        if (lePreviousState != E_DISPLAY_ACTIVE_SNAP ||
            (mbAlwaysSnap == true && luClosestIndex != KU_INVALID_SNAP_INDEX))
        {
            meDisplayState = E_DISPLAY_ACTIVE_SNAP;
        }
    }
    else
    {
        const DisplayState lePreviousState = meDisplayState;

        muLockedToIndex = KU_INVALID_SNAP_INDEX;

        if (lePreviousState != E_DISPLAY_ACTIVE_UNSNAP)
        {
            meDisplayState = E_DISPLAY_ACTIVE_UNSNAP;
        }
    }

    Vector2 lv2Offshoot = mv2Position;

    if (lbClampCursor)
    {
        ClampPosition();
    }

    Vector2 lv2DesiredPosition = mv2Position;

    SetPosition(lv2DesiredPosition, lbClampCursor);

    SnapResults lSnapResults;
    lSnapResults.luLockedIndex = muLockedToIndex;
    lSnapResults.lv2Offset     = lv2Offshoot - lv2DesiredPosition;
    return lSnapResults;
}

// @ 0x82416C70
// Whole body measured: `lwz r11,0xE8(r3); cmpwi r11,0; beqlr; li r11,0; stw r11,0xE8(r3)`.
void GuiCursor::SetActive()
{
    if (meAnimationState != E_ANIM_TRANS_IN)
    {
        meAnimationState = E_ANIM_TRANS_IN;
    }
}

// @ 0x82416C88
// Whole body: `li r11,2; li r10,1; stw r11,0xE4(r3); stw r10,0xE8(r3); blr`.
void GuiCursor::SetInactive()
{
    meDisplayState   = E_DISPLAY_INACTIVE;
    meAnimationState = E_ANIM_TRANS_OUT;
}

// @ 0x82416CA0
// Whole body: `stb r4, 0xEC(r3); blr`.
void GuiCursor::SetAlwaysSnap(bool lbAlwaysSnap)
{
    mbAlwaysSnap = lbAlwaysSnap;
}

// @ 0x82428AD8
// The public position writer. It early-outs when the caller hands back the position it was
// last given, which is what keeps a stationary cursor from re-clamping and re-asserting
// every frame; note the guard compares against mv2LastOutputPosition, NOT mv2Position, so
// an internal move (the snap pull above) is still published on the next call.
void GuiCursor::SetPosition(Vector2 lv2Position, bool lbClamp)
{
    // rw::math::vpu::operator!= (DWARF's call; `vrlimi128 v0, v1, 3, 2` duplicates (x, y) into the z/w lanes of both
    // operands before `vcmpeqfp.`, so the all-lanes-equal bit is exactly "x equal AND y equal").
    if (lv2Position != mv2LastOutputPosition)
    {
        mv2Position = lv2Position;              // stvx128 v1, r0, r30 (this+0xA0)

        if (lbClamp)
        {
            ClampPosition();
        }

        mv2LastOutputPosition = mv2Position;    // lvx128 from +0xA0, stvx128 to +0xC0

        // BrnCursor.h:245 / :249 (ARTIST 0x82428BE4 / 0x82428C50): the streamed form, the offending float and a newline.
        CGS_ASSERT_STREAM_AT(std::fabs(float(mv2Position.X())) < 10000.0f,   // flt_82005D9C: a literal (the shared pool word), not a named constant
                   
                   "Crazy position being printed in the cursor : " << float(mv2Position.X()) << "\n", CGS_ARTIST_BRNCURSOR_H, 245);
        CGS_ASSERT_STREAM_AT(std::fabs(float(mv2Position.Y())) < 10000.0f,
                   
                   "Crazy position being printed in the cursor : " << float(mv2Position.Y()) << "\n", CGS_ARTIST_BRNCURSOR_H, 249);
    }
}

} // namespace BrnGui
