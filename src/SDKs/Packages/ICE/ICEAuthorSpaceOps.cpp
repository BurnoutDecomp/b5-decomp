// ============================================================================
// SDKs/Packages/ICE/ICEAuthorSpaceOps.cpp
//
// ICE::ICEAuthor -- the SPACE / TRANSFORM group of the in-game ICE camera-take
// editor. Reconstructed against the frozen layout in ICEAuthor.hpp. THIS TU
// bodies one fan-out group of ICEAuthor (the declarations are in ICEAuthor.hpp;
// the foundational subset is bodied in ICEAuthor.cpp, the key-element/state group
// in ICEAuthorKeyElementOps.cpp). The per-TU `cl /c` gate does not link, so the
// un-bodied declarations from the other groups are fine.
//
// Group bodies:
//   GetWorldTransformationMatrix, TransformSpace, SwitchEyeSpace, SwitchLookSpace,
//   AdvanceAnimation, AdvanceAssemblyAnimation.
//
// ============================================================================

#include "SDKs/Packages/ICE/ICEAuthor.hpp"
#include "SDKs/Packages/ICE/ICEData.hpp"               // ICE::ICETake (SetParameter/SetValue/GetValueFloat/GetValueInt); ICEElementDescription
#include "SDKs/Packages/ICE/ICEMath.hpp"               // ICE::Matrix4 / Identity / InvertTransformationMatrix
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp" // ICE::CameraSpaceHandler::GetTransformToWorld (real type behind mpCameraSpaceHandler)
#include "rw/math/vpu/matrix44affine_operation.h"      // Mult(Vector4, Matrix44Affine)
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT
#include "rw/core/stdc/stdc.h"                          // rw::core::stdc (string/memory helpers shared by the ICE TUs)

namespace ICE
{

// ---------------------------------------------------------------------------
// GetWorldTransformationMatrix  @0x825382B8
//
// The world-to-space matrix of one reference space: the inverse of the space-to-world affine. The avatar comes in r6
// (TransformSpace 0x825383E0, FromBubble 0x8253A92C) and is not read.
// ---------------------------------------------------------------------------
void ICEAuthor::GetWorldTransformationMatrix(Matrix4* lpMatrix, u8 lu8Space, u8 /*lu8Avatar*/) const
{
    Matrix4 lWorld;
    ICEMath::Identity(&lWorld);
    mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lWorld, lu8Space);
    ICEMath::InvertTransformationMatrix(&lWorld, &lWorld);
    *lpMatrix = lWorld;
}

// ---------------------------------------------------------------------------
// TransformSpace  @0x82538370
//
// Re-express a point from a source reference space into a destination one, in place: out of the source space into the
// world, then through the world-to-space matrix of the destination. Each step is the vector with a zero w lane times the
// affine (rwmath's Mult(Vector4, Matrix44Affine)) plus the affine's translation row (0x82538450, 0x825384BC). The source
// avatar (r6) is not read.
// ---------------------------------------------------------------------------
void ICEAuthor::TransformSpace(Vector3* lpPoint, u8 lu8SrcA, u8 /*lu8SrcB*/, u8 lu8DstA, u8 lu8DstB) const
{
    Matrix4 lMatrix;
    ICEMath::Identity(&lMatrix);
    mpCameraSpaceHandler->GetSpaceTransformationMatrix(&lMatrix, lu8SrcA);

    Vector4 lPoint;
    ICEMath::Vector3ToVector4(*lpPoint, lPoint, 0.0f);
    lPoint = rw::math::vpu::Mult(lPoint, lMatrix);
    *lpPoint = Vector3(lPoint.mV) + lMatrix.wAxis;

    GetWorldTransformationMatrix(&lMatrix, lu8DstA, lu8DstB);
    ICEMath::Vector3ToVector4(*lpPoint, lPoint, 0.0f);
    lPoint = rw::math::vpu::Mult(lPoint, lMatrix);
    *lpPoint = Vector3(lPoint.mV) + lMatrix.wAxis;
}

// ---------------------------------------------------------------------------
// SwitchEyeSpace
//
// Re-express the camera EYE position of interval lu16Interval into the (lu8SpaceA, lu8SpaceB) space pair. The
// eye position is the x/y/z elements 0 / 1 / 2 of the interval's two bracketing keys; its current source
// spaces are the eye space-index elements 30 (A) and 32 (B). When the current pair already matches the
// requested pair nothing is written. ARTIST 0x825384D8 holds all of it in one body: the two GetValueInt reads,
// the inlined ICETake::GetIntervalKey (0x8253854C..0x82538598: its u16 result is narrowed at the join, 0x8253859C,
// where ICEAuthor's s16 wrapper would sign-extend, so the take's member is called directly), six GetValueFloat reads
// into two Vector3 points (the three-float constructor stores the zero w word through its own address,
// `stw r23,0(r11)` at 0x825385FC), two TransformSpace calls, then six SetValue writes with ICETake::SetValue
// inlined (the bounds assert of ICEData.cpp:870 six times, 0x825386D4 ..). The two space arguments reach
// TransformSpace in r7/r8 straight from the incoming r5/r6 (0x82538648..0x82538650), which only a u8 parameter
// leaves un-narrowed, and the compare against the current pair narrows them in place (clrlwi r10,r27,0x18 at
// 0x82538528).
// ---------------------------------------------------------------------------
void ICEAuthor::SwitchEyeSpace(u16 lu16Interval, u8 lu8SpaceA, u8 lu8SpaceB)
{
    const u8 lu8CurrentA = (u8)mEditTake.GetValueInt(30, lu16Interval);
    const u8 lu8CurrentB = (u8)mEditTake.GetValueInt(32, lu16Interval);
    if (lu8CurrentA != lu8SpaceA || lu8CurrentB != lu8SpaceB)
    {
        const s32 liKey = mEditTake.GetIntervalKey(miCurrentChannel, lu16Interval);
        const s32 liNextKey = liKey + 1;

        const f32 lfStartX = mEditTake.GetValueFloat(0, liKey);
        const f32 lfStartY = mEditTake.GetValueFloat(1, liKey);
        const f32 lfStartZ = mEditTake.GetValueFloat(2, liKey);
        Vector3 lStart(lfStartX, lfStartY, lfStartZ);
        const f32 lfEndX = mEditTake.GetValueFloat(0, liNextKey);
        const f32 lfEndY = mEditTake.GetValueFloat(1, liNextKey);
        const f32 lfEndZ = mEditTake.GetValueFloat(2, liNextKey);
        Vector3 lEnd(lfEndX, lfEndY, lfEndZ);

        TransformSpace(&lStart, lu8CurrentA, lu8CurrentB, lu8SpaceA, lu8SpaceB);
        TransformSpace(&lEnd, lu8CurrentA, lu8CurrentB, lu8SpaceA, lu8SpaceB);

        mEditTake.SetValue(0, liKey, ICEValue(lStart.mV.x));
        mEditTake.SetValue(1, liKey, ICEValue(lStart.mV.y));
        mEditTake.SetValue(2, liKey, ICEValue(lStart.mV.z));
        mEditTake.SetValue(0, liNextKey, ICEValue(lEnd.mV.x));
        mEditTake.SetValue(1, liNextKey, ICEValue(lEnd.mV.y));
        mEditTake.SetValue(2, liNextKey, ICEValue(lEnd.mV.z));
    }
}

// ---------------------------------------------------------------------------
// SwitchLookSpace
//
// The look-at position's counterpart of SwitchEyeSpace: elements 3 / 4 / 5 for the position, 31 (A) and 33 (B)
// for the current spaces. ARTIST 0x825388B0 is the same body again (984 B).
// ---------------------------------------------------------------------------
void ICEAuthor::SwitchLookSpace(u16 lu16Interval, u8 lu8SpaceA, u8 lu8SpaceB)
{
    const u8 lu8CurrentA = (u8)mEditTake.GetValueInt(31, lu16Interval);
    const u8 lu8CurrentB = (u8)mEditTake.GetValueInt(33, lu16Interval);
    if (lu8CurrentA != lu8SpaceA || lu8CurrentB != lu8SpaceB)
    {
        const s32 liKey = mEditTake.GetIntervalKey(miCurrentChannel, lu16Interval);
        const s32 liNextKey = liKey + 1;

        const f32 lfStartX = mEditTake.GetValueFloat(3, liKey);
        const f32 lfStartY = mEditTake.GetValueFloat(4, liKey);
        const f32 lfStartZ = mEditTake.GetValueFloat(5, liKey);
        Vector3 lStart(lfStartX, lfStartY, lfStartZ);
        const f32 lfEndX = mEditTake.GetValueFloat(3, liNextKey);
        const f32 lfEndY = mEditTake.GetValueFloat(4, liNextKey);
        const f32 lfEndZ = mEditTake.GetValueFloat(5, liNextKey);
        Vector3 lEnd(lfEndX, lfEndY, lfEndZ);

        TransformSpace(&lStart, lu8CurrentA, lu8CurrentB, lu8SpaceA, lu8SpaceB);
        TransformSpace(&lEnd, lu8CurrentA, lu8CurrentB, lu8SpaceA, lu8SpaceB);

        mEditTake.SetValue(3, liKey, ICEValue(lStart.mV.x));
        mEditTake.SetValue(4, liKey, ICEValue(lStart.mV.y));
        mEditTake.SetValue(5, liKey, ICEValue(lStart.mV.z));
        mEditTake.SetValue(3, liNextKey, ICEValue(lEnd.mV.x));
        mEditTake.SetValue(4, liNextKey, ICEValue(lEnd.mV.y));
        mEditTake.SetValue(5, liNextKey, ICEValue(lEnd.mV.z));
    }
}

// ---------------------------------------------------------------------------
// AdvanceAnimation
//
// Step the take playback parameter forward by lfTimeStep, scaled by the take
// length (so a fixed real-time step advances the unit-interval parameter by the
// fraction of the take it covers). The advance only runs while the take has a
// positive length. Returns true while the parameter is still below the high play-
// range bound; once it reaches the bound the parameter is snapped to the low
// range bound (loop wrap) and the function returns false.
// ---------------------------------------------------------------------------
bool ICEAuthor::AdvanceAnimation(f32 lfTimeStep)
{
    if (mEditTake.GetLength() > 0.0f)
        mEditTake.SetParameter(lfTimeStep / mEditTake.GetLength() + mEditTake.GetParameter(), false, false);

    if (mEditTake.GetParameter() >= mfRangeHi)
    {
        mEditTake.SetParameter(mfRangeLo, false, false);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// AdvanceAssemblyAnimation
//
// Assembly-edit variant of AdvanceAnimation. The time step is scaled by the same
// take-length factor AND by the active sub-range width (the zoom window when the
// editor is in the assembly-mark state, otherwise the play range) divided by the
// take length, giving the speed at which the assembly sub-range plays back. The
// sub-range pair is the zoom window (mfZoomLo/mfZoomHi) while miState ==
// ASSEMBLY_MARK, else the play range (mfRangeLo/mfRangeHi). With no valid take
// length the speed factor defaults to 1. Same high-bound test and low-bound wrap
// as AdvanceAnimation.
// ---------------------------------------------------------------------------
bool ICEAuthor::AdvanceAssemblyAnimation(f32 lfTimeStep)
{
    mEditTake.SetParameter(mEditTake.GetParameter() + GetShuttleSpeed() * lfTimeStep, false, false);

    if (mEditTake.GetParameter() >= mfRangeHi)
    {
        mEditTake.SetParameter(mfRangeLo, false, false);
        return false;
    }
    return true;
}

} // namespace ICE
