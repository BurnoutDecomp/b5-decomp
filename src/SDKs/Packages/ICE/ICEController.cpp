// ICE controller lifecycle, cursor and zoom helpers. Native inheritance and
// service wiring and native tail representation are pinned in ICEController.hpp.

#include "SDKs/Packages/ICE/ICEController.hpp"
#include "SDKs/Packages/ICE/ICEAuthor.hpp"   // ICE::ICEAuthor base methods (called on `this`)

namespace ICE
{

// ---------------------------------------------------------------------------
// Construct: ARTIST8253DA30 chains Author, binds bundle services, initializes
// editor state and calls ConstructMenus. The unobserved representation windows
// have no per-Construct initialization, matching the native stores.
// ---------------------------------------------------------------------------
void ICEController::Construct(ICEPointers* lpICEPointers)
{
    ICEAuthor::Construct(lpICEPointers);
    mpMenuA = lpICEPointers->mpActionQueue;
    mpMenuC = lpICEPointers->mpICEMemory;
    mpMenuB = lpICEPointers->mpICETimer;

    // Reset the counts, first format character and separate edit flag only.
    miStatusCount = 0;
    miStatusMode  = 0;
    miStatusText  = 0;
    miEditFlag724C = 0;

    // Editor UI on by default; the three edit-mode bools cleared. The resource-manager bind sits between the UI
    // flag and the bools: ARTIST loads it (+0x14 of the pointer block, 0x8253DAA4) after the stb of the UI flag
    // (0x8253DA9C) and stores it (0x8253DAC4) after the third bool, which fixes its place in the statement order.
    miShowUi     = 1;
    mpSubTakeSource = lpICEPointers->mpResourceManager;
    miFlagOrient = 0;
    miFlagAux    = 0;
    miFlagReset  = 0;

    // Cursor defaults: parameter origin 0.0, shuttle ratio 1.0; status-bar fade 3.0.
    mfCursorParam = 0.0f;
    mfCursorRatio = 1.0f;
    mfBarFade     = 3.0f;

    // Bubble radius cleared (the two bubble angles are seeded by the manager ctor).
    mfBubbleRadius = 0.0f;

    // Clear the 37-entry value-change / joystick-velocity buffer.
    for (s32 li = 0; li < KI_ICE_NUM_CHANGE_ELEMENTS; ++li)
        maChangeBuffer[li] = 0;

    // Menu/bar-flip state cleared.
    miMenuTimer    = 0;
    miBarFlipLatch = 0;
    miBarFlipSub   = 0;

    // Mark in/out unset.
    mfMarkIn  = -1.0f;
    mfMarkOut = -1.0f;

    // Build the on-screen editor menus and bars.
    ConstructMenus();
}

// ---------------------------------------------------------------------------
// IsMarked
//
// True when BOTH mark endpoints are set (a marked range exists): the in-point must be
// non-negative and the out-point strictly positive. Construct seeds both to -1.0
// (unset), so an unset range reports false.
// ---------------------------------------------------------------------------
bool ICEController::IsMarked() const
{
    return mfMarkIn >= 0.0f && mfMarkOut > 0.0f;
}

// ---------------------------------------------------------------------------
// IsShakeEditing
//
// True when the editor is in any of the camera-shake edit modes: the current channel
// is the shake channel (3) or the assembly-shake channel (10), or the editor state is
// the shake-adjust (10) or shake-zoom (5) state.
// ---------------------------------------------------------------------------
bool ICEController::IsShakeEditing() const
{
    return miCurrentChannel == 3 || miCurrentChannel == 10 || miState == 10 || miState == 5;
}

// ---------------------------------------------------------------------------
// SetJoyVelocities
//
// Map a raw joystick magnitude (0..1) into the per-axis velocity slot for liAxis. A
// two-segment response curve: below the 0.5 dead-zone-ish knee the response is gentle
// (x*0.2); above it the response ramps steeply (0.2 + (x-0.5)*1.6). The result is
// stored into the per-axis velocity slot (the change-buffer float view at index
// liAxis -- the source spine writes `*(4*(liAxis+7322)+this)`, i.e. this+0x7268 + liAxis*4).
// ---------------------------------------------------------------------------
void ICEController::SetJoyVelocities(s32 liAxis, f32 lfMagnitude)
{
    f32 lfVelocity;
    if (lfMagnitude > 0.5f)
        lfVelocity = (lfMagnitude - 0.5f) * 1.6f /* 0x8200C6C8 */ + 0.2f;
    else
        lfVelocity = lfMagnitude * 0.2f;
    maChangeBuffer[liAxis] = lfVelocity;
}

// ---------------------------------------------------------------------------
// BarFlipping
//
// Auto-advance the editor's current channel when a vertical joystick push is held: if
// either vertical velocity sample crosses the 0.3 threshold and the flip-latch is
// clear, latch it and step the current channel one slot in the requested direction,
// skipping the two reserved channel slots (10 and 11 wrap). When both samples fall
// back below 0.3 the latch is released (so the next push flips again). The two
// vertical velocity samples live in the change-buffer float view (indices that map to
// this+29412 and this+29416 -- velocity indices 31 and 32).
//
// `lbForward` chooses the step direction (the source-spine `a2` flag: forward steps up through
// the channels, back steps down).
// ---------------------------------------------------------------------------
void ICEController::BarFlipping(bool lbForward)
{
    // The two vertical velocity samples (change-buffer float view), read where they are used. 29412 == this +
    // 0x7268 + 31*4 -> index 31 (up); 29416 -> index 32 (down).

    if ((JoyVelocity(32) > 0.3f || JoyVelocity(31) > 0.3f) && !miBarFlipLatch)
    {
        // Latch the flip so a held push only advances one channel.
        miBarFlipLatch = 1;

        if (JoyVelocity(32) > 0.3f)
        {
            // Downward push: step the channel backward, wrapping past the reserved slots.
            if (lbForward)
            {
                s32 liChannel = miCurrentChannel;
                do
                {
                    if (liChannel > 0)
                        --liChannel;
                    else
                        liChannel = 11;
                }
                while (liChannel == 11 || liChannel == 10);
                miCurrentChannel = liChannel;
            }
        }
        else
        {
            // Upward push: step the channel forward, skipping the reserved slots.
            if (lbForward)
            {
                s32 liChannel = miCurrentChannel;
                do
                {
                    if (liChannel < 11)
                        ++liChannel;
                    else
                        liChannel = 0;
                }
                while (liChannel == 11 || liChannel == 10);
                miCurrentChannel = liChannel;
            }
        }

        // Re-arm the zoom cursor (clear the active drag).
        mTimeBar.mfLoopStart = -0.1f;   // this+16144 (the active zoom-drag pair, cleared)
        mTimeBar.mfLoopEnd = -0.1f;   // this+16148
        return;
    }

    // Both samples fell back below the threshold -> release the latch.
    if (JoyVelocity(32) < 0.3f && JoyVelocity(31) < 0.3f)
        miBarFlipLatch = 0;
}

// ---------------------------------------------------------------------------
// MoveCursor
//
// Drive the editor's time cursor from the current take parameter: compute the cursor's
// normalised position within the visible zoom window, store the take parameter and the
// window ratio into the cursor read-outs, push the parameter into the author (a
// parameter-change request), then expand the visible window if the parameter has
// scrubbed outside it. The window pair is the shake pair when the editor state is the
// shake-zoom state (8), otherwise the non-shake pair.
//
// `*(this+48)` is the take parameter (mEditTake.GetParameter()); `*(this+44)` is the
// take-data pointer (mEditTake.GetData()); `*((take-data)+44)` is the take length.
// ---------------------------------------------------------------------------
void ICEController::MoveCursor()
{
    f32 lfParameter = mEditTake.GetParameter();
    const f32 lfSpeed = GetShuttleSpeed();
    mfCursorRatio = lfSpeed;
    mfCursorParam = lfParameter;

    const f32 lfDelta = (JoyVelocity(34) - JoyVelocity(33)) * mpMenuB->GetTimestep() * mfBarFade * lfSpeed;
    const bool lbApply = JoyVelocity(18) > KF_ICE_PARAM_ENGAGE_THRESHOLD;
    SetParameterChange(lfDelta, lbApply);

    // The visible range follows the cursor over either edge.
    lfParameter = mEditTake.GetParameter();
    f32* lpfRange = (miState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK) ? &mfZoomLo : &mfRangeLo;
    if (lfParameter < lpfRange[0])
    {
        const f32 lfShift = lpfRange[0] - lfParameter;
        lpfRange[0] = lfParameter;
        lpfRange[1] -= lfShift;
    }
    else if (lfParameter > lpfRange[1])
    {
        const f32 lfShift = lfParameter - lpfRange[1];
        lpfRange[1] = lfParameter;
        lpfRange[0] += lfShift;
    }
}

// ---------------------------------------------------------------------------
// SetZoomRange
//
// Adjust the visible zoom window from the per-frame zoom velocity. The velocity delta
// is (zoomVelCur - zoomVelPrev) * timestep (the change-buffer float view at indices
// that map to this+29428 / this+29432). In the zoom-active state (7) with the zoom
// trigger held it nudges the take length directly; otherwise it grows/shrinks the
// visible window symmetrically (clamped so the window keeps a minimum 0.02 span), on
// the shake window pair when the editor state is the shake-zoom state (8).
// ---------------------------------------------------------------------------
void ICEController::SetZoomRange()
{
    const f32 lfZoomDelta = (JoyVelocity(35) - JoyVelocity(36)) * mpMenuB->GetTimestep();
    const s32 liState = miState;
    const f32 lfParameter = mEditTake.GetParameter();
    const bool lbChangeLength = JoyVelocity(18) > 0.1f /* 0x82004014 */;

    if (lbChangeLength && liState == E_ICE_AUTHOR_STATE_SCRUBBER)
    {
        // The trigger held: change the take's length instead of the visible window.
        mEditTake.SetLength(mEditTake.GetLength() + lfZoomDelta);
        return;
    }

    f32 lfLo, lfHi;
    if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK)
    {
        lfLo = mfZoomLo;
        lfHi = mfZoomHi;
    }
    else
    {
        lfLo = mfRangeLo;
        lfHi = mfRangeHi;
    }

    // A window at its narrowest only grows (0x82005574 == 0.02).
    if ((lfZoomDelta != 0.0f && lfHi - lfLo >= 0.02f) || lfZoomDelta < 0.0f)
    {
        lfLo = ICEMath::Clamp((lfParameter - lfLo) * lfZoomDelta + lfLo, 0.0f, 1.0f);
        lfHi = ICEMath::Clamp(lfHi - (lfHi - lfParameter) * lfZoomDelta, 0.0f, 1.0f);

        if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_MARK)
        {
            mfZoomLo = lfLo;
            mfZoomHi = lfHi;
        }
        else
        {
            mfRangeLo = lfLo;
            mfRangeHi = lfHi;
        }
    }
}

// ---------------------------------------------------------------------------
// SetCurrentIntervalValue
//
// Set an element value at the current interval's key, but only for the "interval"
// element-description range (descriptions 28..48) and only when the destination
// channel actually has that interval (the channel's interval count is at least the
// current key). Writes the value through the edit take, then re-applies the spacing/
// harden pass for the touched interval.
//
// liElement is the element-description index; liValue is the new (integer-coded) value.
// The per-element channel id and the bound check come from the element-description
// table (the source-spine indexes the element-description table for the destination channel).
// ---------------------------------------------------------------------------
void ICEController::SetCurrentIntervalValue(s32 liElement, ICEValue lValue)
{
    // Only the interval elements, 28 to 48 (0x8253AB94..0x8253ABA4).
    if (liElement >= 28 && liElement <= 48)
    {
        const s32 liInterval     = mEditTake.GetCurrentInterval(miCurrentChannel);
        const s32 liNumIntervals = mEditTake.GetNumIntervals(ICEElementDescriptions[liElement].miChannelNumber);

        if (liNumIntervals != 0 && liInterval <= liNumIntervals)
        {
            mEditTake.SetValue(liElement, (u16)liInterval, lValue);
            mEditTake.SetParameter(mEditTake.GetParameter(), true, false);
        }
    }
}

// ---------------------------------------------------------------------------
// RefreshIntervalMenu
//
// Re-snap the current channel's interval boundaries to the visible window. If the
// channel's current interval is a single-key interval, temporarily Insert a key so the
// re-spacing has two boundaries to work with, then push the window start (0.0), end
// (1.0) and the current parameter through the interval-spacing helper, and finally undo
// the temporary key if one was inserted.
// ---------------------------------------------------------------------------
void ICEController::RefreshIntervalMenu()
{
    const f32 lfParameter = mEditTake.GetParameter();
    bool lbInserted = false;

    // A channel with a single interval takes a second one while the take is re-read.
    if (mEditTake.GetNumIntervals(miCurrentChannel) == 1)
    {
        mEditTake.Insert(miCurrentChannel, 0);
        lbInserted = true;
    }

    // Seek to the start, the end and back, so every channel re-reads its current values.
    mEditTake.SetParameter(0.0f, false, false);
    mEditTake.SetParameter(1.0f, false, false);
    mEditTake.SetParameter(lfParameter, false, false);

    if (lbInserted)
        mEditTake.Delete(miCurrentChannel);
}

} // namespace ICE
