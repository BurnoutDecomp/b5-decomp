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
// These methods drive the take through the camera-space handler: a point or a
// matrix is projected through the per-frame reference-space transforms cached in
// mpCameraSpaceHandler (@0x08). The matrix math the build collapsed into 16-byte
// vector row moves (load/store of each Matrix4 row) and lane-broadcast multiply-
// add accumulation is reconstructed here as explicit row copies and an explicit
// homogeneous matrix * point transform over the named Vector4 lanes. The eye/look
// space switches re-project the take's stored eye/look position keys from their
// current reference spaces into a new pair of spaces and write the results back
// into the take. The two Advance entries step the take playback parameter forward
// by a time step scaled by the take length.
// ============================================================================

#include "SDKs/Packages/ICE/ICEAuthor.hpp"
#include "SDKs/Packages/ICE/ICEData.hpp"               // ICE::ICETake (SetParameter/SetValue/GetValueFloat/GetValueInt); ICEElementDescription
#include "SDKs/Packages/ICE/ICEMath.hpp"               // ICE::Matrix4 / Identity / InvertTransformationMatrix
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp" // ICE::CameraSpaceHandler::GetTransformToWorld (real type behind mpCameraSpaceHandler)
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT
#include "rw/core/stdc/stdc.h"                          // rw::core::stdc (string/memory helpers shared by the ICE TUs)

namespace ICE
{

// ---------------------------------------------------------------------------
// File-local: copy one 4x4 affine's four rows into an ICE Matrix4.
//
// The camera-space handler returns the reference-space transform as a
// Matrix44Affine (four Vector3 rows, 16-byte aligned). ICE::Matrix4 is four
// Vector4 rows. Both rows are the same 16-byte (x,y,z,w) lane layout, so each row
// copies whole-lane -- this is the four 16-byte row load/store moves the build
// emitted to splice the affine into the Matrix4 the inverse operates on.
// ---------------------------------------------------------------------------
static void AffineToMatrix4(Matrix4* lpDst, const Matrix44Affine& lrSrc)
{
    lpDst->maRows[0].SetVector(lrSrc.xAxis.GetVector());
    lpDst->maRows[1].SetVector(lrSrc.yAxis.GetVector());
    lpDst->maRows[2].SetVector(lrSrc.zAxis.GetVector());
    lpDst->maRows[3].SetVector(lrSrc.wAxis.GetVector());
}

// ---------------------------------------------------------------------------
// File-local: transform a POINT by an ICE Matrix4 (affine point transform).
//
// Reconstructs the lane-broadcast multiply-add accumulation the build emitted:
// each of the point's four lanes (x,y,z,w) is splatted across a vector and
// multiply-added with the matching matrix row, giving
//   x*row0 + y*row1 + z*row2 + w*row3
// then row3 (the affine translation row, matrix+0x30) is added UNCONDITIONALLY
// to that chain (the trailing add of the row3 vector after the multiply-add
// run, present in both the source->world and world->destination transforms). So
// the point is moved as
//   result = x*row0 + y*row1 + z*row2 + w*row3 + row3
// The callers force w == 0 just before each transform, so the w*row3 term drops
// and the unconditional row3 add supplies the affine translation (w == 1
// behaviour). The written-back w lane is don't-care -- callers read only x/y/z.
// ---------------------------------------------------------------------------
static void TransformPoint(f32* lpfPoint, const Matrix4& lrMatrix)
{
    const f32 lfX = lpfPoint[0];
    const f32 lfY = lpfPoint[1];
    const f32 lfZ = lpfPoint[2];
    const f32 lfW = lpfPoint[3];

    for (s32 liLane = 0; liLane < 4; ++liLane)
    {
        const f32* lpfRow0 = &lrMatrix.maRows[0].mV.x;
        const f32* lpfRow1 = &lrMatrix.maRows[1].mV.x;
        const f32* lpfRow2 = &lrMatrix.maRows[2].mV.x;
        const f32* lpfRow3 = &lrMatrix.maRows[3].mV.x;
        lpfPoint[liLane] = lfX * lpfRow0[liLane]
                         + lfY * lpfRow1[liLane]
                         + lfZ * lpfRow2[liLane]
                         + lfW * lpfRow3[liLane]
                         + lpfRow3[liLane];
    }
}

// ---------------------------------------------------------------------------
// GetWorldTransformationMatrix
//
// Build the world->space transform for a single reference space: ask the camera-
// space handler for that space's space->world affine, splice it into an ICE
// Matrix4, invert the affine (the world->space matrix is the inverse of the
// space->world transform), and write the inverted matrix to *lpMatrix.
//
// The Identity seed is written before the affine is spliced in (a defensive
// init); the spliced affine then overwrites all four rows before the inverse runs.
// ---------------------------------------------------------------------------
void ICEAuthor::GetWorldTransformationMatrix(Matrix4* lpMatrix, u8 lu8Space) const
{
    Matrix4 lWorld;
    ICEMath::Identity(&lWorld);

    const Matrix44Affine lToWorld =
        mpCameraSpaceHandler->GetTransformToWorld((eICESpace)lu8Space);
    AffineToMatrix4(&lWorld, lToWorld);

    ICEMath::InvertTransformationMatrix(&lWorld, &lWorld);
    *lpMatrix = lWorld;
}

// ---------------------------------------------------------------------------
// TransformSpace
//
// Re-express a point from a source reference space into a destination reference
// space. The point is first carried from the source space into world space via
// the source space->world affine (lu8SrcA), then from world space into the
// destination space via the world->destination matrix (the inverse built by
// GetWorldTransformationMatrix for lu8DstA). The point is transformed in place.
//
// FLAG (B-space args unused on this path): the declared signature carries a
// source-B and destination-B space (lu8SrcB / lu8DstB) for the blended six-space
// TransformToWorld overload. This path uses only the single-space space->world
// affine (lu8SrcA) and the single-space world->space matrix (lu8DstA); lu8SrcB /
// lu8DstB are accepted (the eye/look switch callers pass the resolved B spaces)
// but not consumed here -- the build's body reads only the A space for each of the
// two transforms. Marked unused to keep the call shape the callers rely on.
// ---------------------------------------------------------------------------
void ICEAuthor::TransformSpace(Vector3* lpPointVector, u8 lu8SrcA, u8 /*lu8SrcB*/,
                               u8 lu8DstA, u8 /*lu8DstB*/) const
{
    f32* const lpPoint = reinterpret_cast<f32*>(lpPointVector);
    // Source space -> world. Identity-seed the matrix (overwritten by the affine
    // splice), fetch the source space->world affine, and project the point with
    // its w lane forced to 0; TransformPoint then adds the row3 translation
    // unconditionally (the affine point transform).
    Matrix4 lSrcToWorld;
    ICEMath::Identity(&lSrcToWorld);
    const Matrix44Affine lToWorld =
        mpCameraSpaceHandler->GetTransformToWorld((eICESpace)lu8SrcA);
    AffineToMatrix4(&lSrcToWorld, lToWorld);

    lpPoint[3] = 0.0f;
    TransformPoint(lpPoint, lSrcToWorld);

    // World -> destination space (the inverse the destination space's
    // GetWorldTransformationMatrix yields), then project the world point again,
    // with its w lane again forced to 0 (TransformPoint adds row3 unconditionally).
    Matrix4 lWorldToDst;
    GetWorldTransformationMatrix(&lWorldToDst, lu8DstA);

    lpPoint[3] = 0.0f;
    TransformPoint(lpPoint, lWorldToDst);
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
    if (mEditTake.GetData() != 0 && mEditTake.GetLength() > 0.0f)
    {
        const f32 lfLength = mEditTake.GetLength();
        mEditTake.SetParameter((lfTimeStep / lfLength) + mEditTake.GetParameter(), false, false);
    }

    if (mEditTake.GetParameter() < mfRangeHi)
    {
        return true;
    }

    mEditTake.SetParameter(mfRangeLo, false, false);
    return false;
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
    // Active sub-range: the zoom window in the assembly-mark state, else the play
    // range. (mfZoomLo/mfZoomHi and mfRangeLo/mfRangeHi are adjacent 2-float
    // windows; the build selects the zoom pair when miState == ASSEMBLY_MARK.)
    const f32 lfRangeLo = (miState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK) ? mfZoomLo : mfRangeLo;
    const f32 lfRangeHi = (miState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK) ? mfZoomHi : mfRangeHi;

    f32 lfSpeed = 1.0f;
    if (mEditTake.GetData() != 0 && mEditTake.GetLength() > 0.0f)
    {
        const f32 lfLength = mEditTake.GetLength();
        lfSpeed = (lfRangeHi - lfRangeLo) / lfLength;
    }

    mEditTake.SetParameter((lfSpeed * lfTimeStep) + mEditTake.GetParameter(), false, false);

    if (mEditTake.GetParameter() < mfRangeHi)
    {
        return true;
    }

    mEditTake.SetParameter(mfRangeLo, false, false);
    return false;
}

} // namespace ICE
