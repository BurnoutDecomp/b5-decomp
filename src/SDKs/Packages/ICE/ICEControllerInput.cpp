// ICE controller input dispatch. Author methods use real inheritance. The
// assembly mark action uses separate timebar float endpoints and signed frames.
// Other actions and the unresolved controller tail are not certified here.

#include "SDKs/Packages/ICE/ICEController.hpp"
#include "SDKs/Packages/ICE/ICEAuthor.hpp"              // ICE::ICEAuthor base methods (called on `this`)
#include "SDKs/Packages/ICE/ICEData.hpp"                // ICE::ICETake edit ops
#include "SDKs/Packages/ICE/ICEMath.hpp"                // ICE::ICEMath::Angles::DegToAng / SinCos / Identity, Matrix4
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"  // ICE::CameraSpaceHandler::GetWorldOrientationMatrix
#include "SDKs/Packages/ICE/ICEActionQueue.hpp"         // ICE::ActionQueue / ActionRef (the pending-action stack)
#include "rw/math/vpu/matrix44affine_operation.h"          // rw::math::vpu::TransformVector
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT

namespace ICE
{

// ---------------------------------------------------------------------------
// Queued editor-action ids (the inner-switch case labels). These are the action
// codes the input-mapping front-end (BrnDirector::ICEWrapper) pushes onto the
// ActionRef stack; JoyHandler keys its inner switch on them. The names are the roles
// inferred from the op each case performs; the numeric values are the spine's case
// labels. FLAG (action-id constants): names are inferred; any id not independently
// attested is a named placeholder whose value is its case label.
enum EICEAction
{
    E_ICE_ACTION_SELECT        = 3,    // confirm / select (menu accept, key accept)
    E_ICE_ACTION_BACK          = 5,    // cancel / back-out
    E_ICE_ACTION_PREV_KEY      = 7,    // jump to previous key / move menu up
    E_ICE_ACTION_NEXT_KEY      = 9,    // jump to next key / move menu down
    E_ICE_ACTION_UP            = 0x0B, // menu up / insert / mark-out
    E_ICE_ACTION_DOWN          = 0x0D, // menu down / delete-left-key
    E_ICE_ACTION_LEFT          = 0x0E, // shuttle-left enter
    E_ICE_ACTION_VALUE_DOWN    = 0x0F, // interval menu: previous value (ARTIST's switch, 0x8253E8E8)
    E_ICE_ACTION_RIGHT         = 0x10, // shuttle-right enter
    E_ICE_ACTION_VALUE_UP      = 0x11, // interval menu: next value
    E_ICE_ACTION_PASTE         = 0x15, // toggle key / paste elements / shake enter
    E_ICE_ACTION_UNDO          = 0x17, // pop undo
    E_ICE_ACTION_SCRUB         = 0x19, // enter scrubber
    E_ICE_ACTION_TOGGLE_UI     = 0x1A, // toggle the on-screen UI / aux flag
    E_ICE_ACTION_BUBBLE_ON     = 0x1B, // enter bubble / set reset flag
    E_ICE_ACTION_BUBBLE_OFF    = 0x1C, // leave bubble (clear UI + reset)
    E_ICE_ACTION_ASSEMBLY_ENTER = 25,  // enter assembly state
    E_ICE_ACTION_ASSEMBLY_TOGGLE = 26  // toggle the show-UI flag (assembly path)
};

// The controller's constants, in ARTIST's order (0x8207ACA8..0x8207ACC0, after ICECameraMover.cpp's two; the 32.0f and 480.0f
// before them have no reader). PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
static const f32 KF_ICE_BUBBLE_MOVE_SPEED  = 20.0f;     // 0x8207ACA8
static const f32 KF_ICE_BUBBLE_MIN_PITCH   = -85.0f;    // 0x8207ACAC
static const f32 KF_ICE_BUBBLE_MAX_PITCH   = 85.0f;     // 0x8207ACB0
static const f32 KF_ICE_BUBBLE_YAW_SPEED   = 90.0f;     // 0x8207ACB4
static const f32 KF_ICE_BUBBLE_PITCH_SPEED = 90.0f;     // 0x8207ACB8
static const f32 KF_ICE_BUBBLE_MIN_RADIUS  = 0.5f;      // 0x8207ACBC
static const f32 KF_ICE_BUBBLE_MAX_RADIUS  = 1000.0f;   // 0x8207ACC0

// The "interval" element-description range JoyHandler's value-edit case maps the menu
// line onto (the spine indexes the element-description table by the menu line id).
// FLAG (element-description table): the per-line element-description id and its value-
// range bound (`flt..` / `dword..` table reads) live in the file-local element-
// description table in the edit-ops TU; here the case operates on the channel's
// current key directly and the table-derived bounds are FLAGged where consumed.

// ===========================================================================
// JoyHandler
//
// Drain the pending-action stack one entry at a time. For each peeked action:
//   * clear the 37-entry per-channel value-change buffer (a fresh edit frame),
//   * convert the action's magnitude into the per-axis joystick velocity for the
//     action id (the two-segment response curve: gentle below the 0.5 knee, steep
//     above it -- the same curve SetJoyVelocities applies),
//   * dispatch on (current editor state, action id) to an author/controller op.
//
// Actions that complete an edit are Pop()ed; actions that transition the editor
// state set the next state via ICEAuthor::SetState and continue the drain. The drain
// stops when the stack empties (the spine breaks on miLength == 0). An UNINITIALISED
// stack (miLength == INT_MAX sentinel) trips the "used before Construct/Clear" assert.
// ===========================================================================
void ICEController::JoyHandler()
{
    ResetJoyVelocities();

    if (mpMenuA != 0)
    {
        while (!mpMenuA->IsEmpty())
        {
            ActionRef lAction = mpMenuA->Peek();
            const s32 liState = miState;
            SetJoyVelocities(lAction.ID(), lAction.Data());

            switch (liState)
            {
                case E_ICE_AUTHOR_STATE_EXIT_CONFIRM:
                {
                    ICEWidgetMenu* lpMenu = mpMenuAssembly;
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_DOWN:
                            lpMenu->MoveUp();
                            break;
                        case E_ICE_ACTION_UP:
                            lpMenu->MoveDown();
                            break;
                        case E_ICE_ACTION_SELECT:
                            switch (lpMenu->miSelectedRow)
                            {
                                case 2:
                                    ClearEditTake();
                                    {
                                        const u8 lu8AssemblyMode = mbAssemblyMode;
                                        ResetJoyVelocities();
                                        SetState(lu8AssemblyMode ? E_ICE_AUTHOR_STATE_ASSEMBLY_MARK : E_ICE_AUTHOR_STATE_SCRUBBER);
                                    }
                                    break;
                                case 1:
                                    ResetJoyVelocities();
                                    SetState(E_ICE_AUTHOR_STATE_OFF);
                                    break;
                                case 0:
                                    if (mbAssemblyMode)
                                        CommitCurrentAssembly();
                                    else
                                        CommitCurrentTake();
                                    ResetJoyVelocities();
                                    SetState(E_ICE_AUTHOR_STATE_OFF);
                                    break;
                            }
                            break;
                        case E_ICE_ACTION_BACK:
                            {
                                const u8 lu8AssemblyMode = mbAssemblyMode;
                                ResetJoyVelocities();
                                SetState(lu8AssemblyMode ? E_ICE_AUTHOR_STATE_ASSEMBLY_MARK : E_ICE_AUTHOR_STATE_SCRUBBER);
                            }
                            break;
                    }
                    break;
                }

                case E_ICE_AUTHOR_STATE_DELETE_CONFIRM:
                {
                    ICEWidgetMenu* lpMenu = mpMenuCancel;
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_DOWN:
                            lpMenu->MoveUp();
                            break;
                        case E_ICE_ACTION_UP:
                            lpMenu->MoveDown();
                            break;
                        case E_ICE_ACTION_SELECT:
                            switch (lpMenu->miSelectedRow)
                            {
                                case 1:
                                    if (mbAssemblyMode)
                                        LoadCurrentAssembly();
                                    else
                                        LoadCurrentTake();
                                    ResetJoyVelocities();
                                    SetState(E_ICE_AUTHOR_STATE_BROWSER);
                                    break;
                                case 0:
                                    ResetJoyVelocities();
                                    SetState(E_ICE_AUTHOR_STATE_BROWSER);
                                    break;
                            }
                            break;
                        case E_ICE_ACTION_BACK:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_BROWSER);
                            break;
                    }
                    break;
                }

                case E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS:
                {
                    ICEWidgetMenu* lpMenu = mpMenuIntervalMain;
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_DOWN:
                            lpMenu->MoveUp();
                            break;
                        case E_ICE_ACTION_UP:
                            lpMenu->MoveDown();
                            break;
                        case E_ICE_ACTION_VALUE_DOWN:
                        case E_ICE_ACTION_VALUE_UP:
                        {
                            const s32 liStep = (lAction.ID() == E_ICE_ACTION_VALUE_DOWN) ? -1 : 1;
                            const s32 liElement = GetElementIndexByTag(
                                lpMenu->GetValueAt(lpMenu->miSelectedRow, 0));
                            if (liElement != -1)
                            {
                                const u32 luOldValue = mEditTake.GetValueInt(liElement);
                                u32 luNewValue = luOldValue;

                                // The avatars (32 / 33) stay; the overlay (42) wraps over its three pictures, the rest over their tokens.
                                if (liElement != 32 && liElement != 33)
                                {
                                    if (liElement == 42)
                                    {
                                        luNewValue += liStep;
                                        if (luNewValue >= 3)
                                            luNewValue = 0;
                                    }
                                    else
                                    {
                                        // The wrap is written out here: ARTIST adds the token count first in the loop (add r11, r10, r11 at 0x8253E78C), the order
                                        // of a value read from the table and not of ICEMath::SignedMod's second parameter.
                                        s32 liValue = luOldValue + liStep;
                                        if (ICEElementDescriptions[liElement].miTokens > 0)
                                        {
                                            while (liValue < 0)
                                                liValue += ICEElementDescriptions[liElement].miTokens;
                                            luNewValue = liValue % ICEElementDescriptions[liElement].miTokens;
                                        }
                                        else
                                            luNewValue = 0;
                                    }

                                    // A changed value needs its interval cut off from the neighbours.
                                    if (luOldValue != luNewValue)
                                    {
                                        mEditTake.Harden(miCurrentChannel, mEditTake.GetCurrentInterval(miCurrentChannel), 0);
                                        mEditTake.Harden(miCurrentChannel, mEditTake.GetCurrentInterval(miCurrentChannel), 1);
                                    }
                                }

                                if (liElement == 30)
                                    SwitchEyeSpace(mEditTake.GetCurrentInterval(0), luNewValue, mEditTake.GetValueInt(32));
                                else if (liElement == 31)
                                    SwitchLookSpace(mEditTake.GetCurrentInterval(0), luNewValue, mEditTake.GetValueInt(33));
                                else if (liElement == 32)
                                    SwitchEyeSpace(mEditTake.GetCurrentInterval(0), mEditTake.GetValueInt(30), luNewValue);
                                else if (liElement == 33)
                                    SwitchLookSpace(mEditTake.GetCurrentInterval(0), mEditTake.GetValueInt(31), luNewValue);

                                mEditTake.SetValue(liElement, mEditTake.GetCurrentInterval(miCurrentChannel), ICEValue(luNewValue));
                                RefreshIntervalMenu();
                            }
                            break;
                        }
                        case E_ICE_ACTION_SELECT:
                        case E_ICE_ACTION_BACK:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            break;
                    }
                    break;
                }

                case E_ICE_AUTHOR_STATE_SELECT_COPY_MODE:
                {
                    ICEWidgetMenu* lpMenu = mpMenuCommit;
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_DOWN:
                            lpMenu->MoveUp();
                            break;
                        case E_ICE_ACTION_UP:
                            lpMenu->MoveDown();
                            break;
                        case E_ICE_ACTION_BACK:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            break;
                        case E_ICE_ACTION_SELECT:
                            // A key element's line toggles it; the line after them copies the enabled ones.
                        {
                            const ICEElementChannel& lrChannel = gaICEElementChannels[miCurrentChannel];
                            if (lpMenu->miSelectedRow < lrChannel.miNumKeyElements)
                            {
                                const s32 liElement = lrChannel.maiKeyElements[lpMenu->miSelectedRow];
                                mabElementEnabled[liElement] = !mabElementEnabled[liElement];
                            }
                            else
                            {
                                CopyKeyElements();
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            }
                            break;
                        }
                    }
                    break;
                }

                case E_ICE_AUTHOR_STATE_SCRUBBER:
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_UP:
                            if (JoyVelocity(20) > 0.0f)
                                mEditTake.Insert(miCurrentChannel, 1);
                            else
                                mEditTake.Insert(miCurrentChannel, 0);
                            break;
                        case E_ICE_ACTION_BACK:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_EXIT_CONFIRM);
                            break;
                        case E_ICE_ACTION_SCRUB:
                            if (miBarFlipSub)
                                miBarFlipSub = 0;
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_PLAYING_ANIMATION);
                            break;
                        case E_ICE_ACTION_BUBBLE_OFF:
                            miBarFlipSub = 0;
                            miShowUi = 0;
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_SCREENSHOT);
                            break;
                        case E_ICE_ACTION_BUBBLE_ON:
                            miBarFlipSub = 1;
                            break;
                        case E_ICE_ACTION_TOGGLE_UI:
                            miShowUi = !miShowUi;
                            break;
                        case E_ICE_ACTION_UNDO:
                            mEditTake.PopUndo();
                            break;
                    }

                    // The key operations need a channel with keys.
                    if (mEditTake.GetNumKeys(miCurrentChannel) != 0)
                    {
                        switch (lAction.ID())
                        {
                            case E_ICE_ACTION_LEFT:
                                if (lAction.Data() > 0.0f)
                                {
                                    ResetJoyVelocities();
                                    SetState(E_ICE_AUTHOR_STATE_START_KEY_SELECTED);
                                }
                                break;
                            case E_ICE_ACTION_RIGHT:
                                if (lAction.Data() > 0.0f)
                                {
                                    ResetJoyVelocities();
                                    SetState(E_ICE_AUTHOR_STATE_END_KEY_SELECTED);
                                }
                                break;
                            case E_ICE_ACTION_DOWN:
                                mEditTake.DeleteLeftSideKey(miCurrentChannel);
                                break;
                            case E_ICE_ACTION_PREV_KEY:
                                JumpToPreviousKey();
                                break;
                            case E_ICE_ACTION_NEXT_KEY:
                                JumpToNextKey();
                                break;
                            case E_ICE_ACTION_SELECT:
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS);
                                mpMenuIntervalMain->SetSelectedItemIndex(0);
                                break;
                        }
                    }
                    break;

                case E_ICE_AUTHOR_STATE_START_KEY_SELECTED:
                case E_ICE_AUTHOR_STATE_END_KEY_SELECTED:
                {
                    const s32 liWhichEnd = E_ICE_AUTHOR_STATE_START_KEY_SELECTED != liState;
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_PREV_KEY:
                            SetState(E_ICE_AUTHOR_STATE_SELECT_COPY_MODE);
                            mpMenuCommit->SetSelectedItemIndex(gaICEElementChannels[miCurrentChannel].miNumKeyElements);
                            break;
                        case E_ICE_ACTION_NEXT_KEY:
                            PasteKeyElements();
                            break;
                        case E_ICE_ACTION_SELECT:
                            ResetJoyVelocities();
                            SetState(liWhichEnd ? E_ICE_AUTHOR_STATE_EDIT_END_KEY : E_ICE_AUTHOR_STATE_EDIT_START_KEY);
                            if (miCurrentChannel == 0)
                                ToBubble();
                            break;
                        case E_ICE_ACTION_PASTE:
                            ToggleKey();
                            break;
                        case E_ICE_ACTION_LEFT:
                            // Letting go of the button that picked the key drops the selection.
                            if (lAction.Data() == 0.0f && liState == E_ICE_AUTHOR_STATE_START_KEY_SELECTED)
                            {
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            }
                            break;
                        case E_ICE_ACTION_RIGHT:
                            if (lAction.Data() == 0.0f && liState == E_ICE_AUTHOR_STATE_END_KEY_SELECTED)
                            {
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            }
                            break;
                    }
                    break;
                }

                case E_ICE_AUTHOR_STATE_EDIT_START_KEY:
                case E_ICE_AUTHOR_STATE_EDIT_END_KEY:
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_BACK:
                            miFlagOrient = !miFlagOrient;
                            break;
                        case E_ICE_ACTION_BUBBLE_ON:
                            miFlagReset = 1;
                            break;
                        case E_ICE_ACTION_TOGGLE_UI:
                            miFlagAux = !miFlagAux;
                            break;
                        case E_ICE_ACTION_SELECT:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            break;
                    }
                    break;

                case E_ICE_AUTHOR_STATE_PLAYING_ANIMATION:
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_SCRUB:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
                            break;
                        case E_ICE_ACTION_TOGGLE_UI:
                            miShowUi = !miShowUi;
                            break;
                    }
                    break;

                case E_ICE_AUTHOR_STATE_ASSEMBLY_MARK:
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_BACK:
                            if ((mTimeBar.mfLoopStart >= 0.0f ? true : false) || (mTimeBar.mfLoopEnd >= 0.0f ? true : false))
                            {
                                mTimeBar.ClearMarks();
                            }
                            else
                            {
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_EXIT_CONFIRM);
                            }
                            break;
                        case E_ICE_ACTION_UP:
                        {
                            const f32 lfParameter = mEditTake.GetParameter();
                            const s32 liFrame = (s32)(mEditTake.GetSubTakeLength() * lfParameter * 30.0f + 0.00050000002f /* 0x82029250 */);
                            if ((mTimeBar.mfLoopStart >= 0.0f ? true : false) && (mTimeBar.mfLoopEnd >= 0.0f ? true : false))
                            {
                                // Both marks set: start over.
                                mTimeBar.ClearMarks();
                                mfMarkIn = -1.0f;
                                mfMarkOut = -1.0f;
                                mTimeBar.SetMarkIn(lfParameter, liFrame);
                            }
                            else if (mTimeBar.mfLoopStart >= 0.0f ? true : false)
                            {
                                mTimeBar.SetMarkOut(lfParameter, liFrame);
                                mfMarkIn = mTimeBar.mfLoopStart;
                                mfMarkOut = mTimeBar.mfLoopEnd;
                            }
                            else
                            {
                                mTimeBar.SetMarkIn(lfParameter, liFrame);
                            }
                            break;
                        }
                        case E_ICE_ACTION_TOGGLE_UI:
                            miShowUi = !miShowUi;
                            break;
                        case E_ICE_ACTION_PREV_KEY:
                            JumpToPreviousKey();
                            break;
                        case E_ICE_ACTION_NEXT_KEY:
                            JumpToNextKey();
                            break;
                        case E_ICE_ACTION_PASTE:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT);
                            mTimeBar.ClearMarks();
                            break;
                    }
                    break;

                case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT:
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_BACK:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_EXIT_CONFIRM);
                            break;
                        case E_ICE_ACTION_UP:
                            if (IsMarked())
                            {
                                if (InsertTakeSegment(mfMarkIn, GetSubAssemRatio() * (mfMarkOut - mfMarkIn)))
                                {
                                    mfMarkIn = -1.0f;
                                    mfMarkOut = -1.0f;
                                }
                            }
                            break;
                        case E_ICE_ACTION_DOWN:
                            DeleteTakeSegment();
                            break;
                        case E_ICE_ACTION_TOGGLE_UI:
                            miShowUi = !miShowUi;
                            break;
                        case E_ICE_ACTION_PREV_KEY:
                            JumpToPreviousKey();
                            break;
                        case E_ICE_ACTION_NEXT_KEY:
                            JumpToNextKey();
                            break;
                        case E_ICE_ACTION_PASTE:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_MARK);
                            break;
                        case E_ICE_ACTION_SCRUB:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING);
                            break;
                        case E_ICE_ACTION_LEFT:
                            if (lAction.Data() > 0.0f)
                            {
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_START);
                            }
                            break;
                        case E_ICE_ACTION_RIGHT:
                            if (lAction.Data() > 0.0f)
                            {
                                ResetJoyVelocities();
                                SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_END);
                            }
                            break;
                    }
                    break;

                case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_START:
                case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_END:
                    if (lAction.ID() == E_ICE_ACTION_SELECT && lAction.Data() > 0.0f)
                    {
                        ResetJoyVelocities();
                        SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT);
                    }
                    break;

                case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING:
                    switch (lAction.ID())
                    {
                        case E_ICE_ACTION_SCRUB:
                            ResetJoyVelocities();
                            SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT);
                            break;
                        case E_ICE_ACTION_TOGGLE_UI:
                            miShowUi = !miShowUi;
                            break;
                    }
                    break;
            }

            mpMenuA->Pop();
        }
    }
}

// ===========================================================================
// Update
//
// The editor's per-frame tick (no-op when the editor is idle, miState <= 0):
//   1. drain the input queue (JoyHandler),
//   2. run the current state's per-frame logic:
//        * BROWSER (1): menu auto-advance countdown (re-seed 15 on a held push),
//        * PLAYING_ANIMATION (5): advance the take animation; on completion clear the
//          edit frame and return to the scrubber,
//        * SCREENSHOT (6): freeze the UI and return to the scrubber,
//        * SCRUBBER / ASSEMBLY_MARK / ASSEMBLY_EDIT (7/8/9): zoom-cursor + bar-flip,
//        * ASSEMBLY_EDIT_PLAYING (10): advance the assembly animation,
//        * START/END_KEY (12/13): shuttle the parameter + per-element value seeding,
//        * EDIT_START/END_KEY (14/15): the orientation/look edit (the SIMD orientation
//          block), pushing the resulting key-element value changes,
//        * ASSEMBLY_EDIT_START/END (17/18): shuttle the assembly parameter,
//   3. for the key/interval-edit states (11..15) re-snap the interval spacing at the
//      current parameter.
// ===========================================================================
void ICEController::Update()
{
    if (!AreMenusActive())
        return;

    JoyHandler();

    const s32 liState = miState;
    switch (liState)
    {
        case E_ICE_AUTHOR_STATE_PLAYING_ANIMATION:
            if (!AdvanceAnimation(mpMenuB->GetTimestep()))
            {
                ResetJoyVelocities();
                SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
            }
            break;

        case E_ICE_AUTHOR_STATE_SCREENSHOT:
            miShowUi = 1;
            ResetJoyVelocities();
            SetState(E_ICE_AUTHOR_STATE_SCRUBBER);
            break;

        case E_ICE_AUTHOR_STATE_BROWSER:
            // A full push repeats at half speed, 15 frames later.
            if (JoyVelocity(14) == 1.0f)
            {
                SetJoyVelocities(14, 0.5f);
                miMenuTimer = 15;
            }
            else if (JoyVelocity(16) == 1.0f)
            {
                SetJoyVelocities(16, 0.5f);
                miMenuTimer = 15;
            }
            else if (JoyVelocity(14) == 0.1f || JoyVelocity(16) == 0.1f)
            {
                if (miMenuTimer > 0)
                    --miMenuTimer;
            }
            break;

        case E_ICE_AUTHOR_STATE_SCRUBBER:
            SetZoomRange();
            MoveCursor();
            mfBarFade = ICEMath::Clamp(mfBarFade + (JoyVelocity(30) - JoyVelocity(29)) * mpMenuB->GetTimestep() * 3.0f, 1.0f, 20.0f);
            BarFlipping(true);
            break;

        case E_ICE_AUTHOR_STATE_START_KEY_SELECTED:
        case E_ICE_AUTHOR_STATE_END_KEY_SELECTED:
        {
            const f32 lfShuttleSpeed = GetShuttleSpeed();
            mfCursorRatio = lfShuttleSpeed;
            const f32 lfMove = (JoyVelocity(34) - JoyVelocity(33)) * mpMenuB->GetTimestep() * lfShuttleSpeed;
            const bool lbSnap = JoyVelocity(18) > 0.1f ? true : false;
            MoveParameter(lfMove, lbSnap);

            f32 lfStart, lfEnd;
            GetIntervalBracket(mEditTake.GetCurrentInterval(miCurrentChannel), &lfStart, &lfEnd);
            mEditTake.SetParameter(IsEndKeyState(-1) ? lfEnd : lfStart, false, false);
            AdjustZoomRange();

            // Scale the tangents of the channel's key elements, each tangent element once (elements can share one).
            const ICEElementChannel& lrChannel = gaICEElementChannels[miCurrentChannel];
            s32 laiDone[KI_ICE_AUTHOR_ELEMENTS];
            s32 liNumDone = 1;
            laiDone[0] = -1;
            const s32 liNumKeyElements = lrChannel.miNumKeyElements;
            for (s32 li = 0; li < liNumKeyElements; ++li)
            {
                const s32 liTangent = ICEElementDescriptions[lrChannel.maiKeyElements[li]].miTangentScale;
                bool lbDone = false;
                for (s32 liDone = 0; liDone < liNumDone; ++liDone)
                {
                    if (liTangent == laiDone[liDone])
                    {
                        lbDone = true;
                        break;
                    }
                }
                if (!lbDone)
                {
                    laiDone[liNumDone] = liTangent;
                    ++liNumDone;
                    SetKeyElementValueChange(liTangent, (JoyVelocity(30) - JoyVelocity(29)) *
                                                            ICEElementDescriptions[liTangent].mfIncDecSpeed *
                                                            mpMenuB->GetTimestep());
                }
            }
            break;
        }

        case E_ICE_AUTHOR_STATE_EDIT_START_KEY:
        case E_ICE_AUTHOR_STATE_EDIT_END_KEY:
        {
            ChangeKeyElementValues();
            if (miCurrentChannel != 0)
                break;

            // The bubble's radius when the eye and the look-at share a space, the eye's height otherwise.
            if (miFlagOrient && (u32)mEditTake.GetValueInt(31) == (u32)mEditTake.GetValueInt(30))
            {
                mfBubbleRadius = ICEMath::Clamp(
                    mfBubbleRadius + (JoyVelocity(22) - JoyVelocity(24)) * mpMenuB->GetTimestep() * KF_ICE_BUBBLE_MOVE_SPEED, KF_ICE_BUBBLE_MIN_RADIUS, KF_ICE_BUBBLE_MAX_RADIUS);
            }
            else
            {
                SetKeyElementValueChange(1, (JoyVelocity(24) - JoyVelocity(22)) * mpMenuB->GetTimestep() * 5.0f);
            }

            if ((u32)mEditTake.GetValueInt(31) != (u32)mEditTake.GetValueInt(30))
            {
                const f32 lfTimeStep   = mpMenuB->GetTimestep();
                const f32 lfForwardInc = JoyVelocity(32);
                const f32 lfForwardDec = JoyVelocity(31);
                const f32 lfTurnInc    = JoyVelocity(33);
                const f32 lfTurnDec    = JoyVelocity(34);
                const f32 lfPitchInc   = JoyVelocity(36);
                const f32 lfPitchDec   = JoyVelocity(35);
                SetKeyElementValueChange(0, (JoyVelocity(29) - JoyVelocity(30)) * lfTimeStep * -20.0f);
                SetKeyElementValueChange(2, (lfForwardInc - lfForwardDec) * lfTimeStep * KF_ICE_BUBBLE_MOVE_SPEED);
                SetKeyElementValueChange(3, (lfTurnInc - lfTurnDec) * lfTimeStep * -20.0f);
                SetKeyElementValueChange(5, (lfPitchInc - lfPitchDec) * lfTimeStep * -20.0f);
            }
            else
            {
                // Turn the bubble and move it over the ground, along the eye's or the look-at's axes.
                const f32 lfTurnInc  = JoyVelocity(33);
                const f32 lfTurnDec  = JoyVelocity(34);
                const f32 lfPitchInc = JoyVelocity(36);
                const f32 lfPitchDec = JoyVelocity(35);
                f32 lfYaw = -((lfTurnInc - lfTurnDec) * (f32)(u16)ICEMath::Angles::DegToAng(KF_ICE_BUBBLE_YAW_SPEED) *
                              mpMenuB->GetTimestep());
                const f32 lfPitch = -((lfPitchInc - lfPitchDec) *
                                      (f32)(u16)ICEMath::Angles::DegToAng(KF_ICE_BUBBLE_PITCH_SPEED) * mpMenuB->GetTimestep());
                if (!miFlagOrient)
                    lfYaw *= -1.0f;

                const f32 lfTimeStep = mpMenuB->GetTimestep();
                const f32 lfRight    = (JoyVelocity(29) - JoyVelocity(30)) * lfTimeStep * -20.0f;
                const f32 lfForward  = (JoyVelocity(32) - JoyVelocity(31)) * lfTimeStep * KF_ICE_BUBBLE_MOVE_SPEED;

                mi16BubbleYaw = (s16)(u16)(mi16BubbleYaw + lfYaw);
                const s16 li16Lowest  = (s16)(u16)ICEMath::Angles::DegToAng(KF_ICE_BUBBLE_MIN_PITCH);
                const s16 li16Highest = (s16)(u16)ICEMath::Angles::DegToAng(KF_ICE_BUBBLE_MAX_PITCH);
                mi16BubblePitch = (s16)(u16)ICEMath::Clamp(mi16BubblePitch + lfPitch, (f32)li16Lowest, (f32)li16Highest);

                f32 lfSin, lfCos;
                ICEMath::SinCos(&lfSin, &lfCos, Angle((u16)mi16BubbleYaw));
                Vector3 lMove(lfCos * lfRight - lfSin * lfForward, 0.0f, -(lfCos * lfForward - -(lfSin * lfRight)));

                const s32 liSpace  = mEditTake.GetValueInt(!miFlagOrient ? 30 : 31);
                const s32 liAvatar = mEditTake.GetValueInt(!miFlagOrient ? 32 : 33);
                Matrix4 lOrient;
                ICEMath::Identity(&lOrient);
                mpCameraSpaceHandler->GetWorldOrientationMatrix(&lOrient, (u8)liSpace, (u8)liAvatar);
                lMove = rw::math::vpu::TransformVector(lMove, lOrient);

                if (!miFlagOrient)
                {
                    SetKeyElementValueChange(2, lMove.mV.z);
                    SetKeyElementValueChange(0, lMove.mV.x);
                }
                else
                {
                    SetKeyElementValueChange(5, lMove.mV.z);
                    SetKeyElementValueChange(3, lMove.mV.x);
                }
                FromBubble();
            }

            // Bring the look-at back to the centre of the space.
            if (miFlagReset && (u32)mEditTake.GetValueInt(31) == 0)
            {
                SetKeyElementValue(3, 0.0f);
                SetKeyElementValue(4, 0.0f);
                SetKeyElementValue(5, 0.0f);
                miFlagReset = 0;
                ToBubble();
            }
            break;
        }

        case E_ICE_AUTHOR_STATE_ASSEMBLY_MARK:
            SetZoomRange();
            MoveCursor();
            mfBarFade = ICEMath::Clamp(mfBarFade + (JoyVelocity(30) - JoyVelocity(29)) * mpMenuB->GetTimestep() * 3.0f, 1.0f, 20.0f);
            BarFlipping(false);
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT:
            SetZoomRange();
            MoveCursor();
            mfBarFade = ICEMath::Clamp(mfBarFade + (JoyVelocity(30) - JoyVelocity(29)) * mpMenuB->GetTimestep() * 3.0f, 1.0f, 20.0f);
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING:
            if (!AdvanceAssemblyAnimation(mpMenuB->GetTimestep()))
            {
                ResetJoyVelocities();
                SetState(E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT);
            }
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_START:
        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_END:
        {
            const f32 lfShuttleSpeed = GetShuttleSpeed();
            mfCursorRatio = lfShuttleSpeed;
            const f32 lfMove = (JoyVelocity(34) - JoyVelocity(33)) * mpMenuB->GetTimestep() * lfShuttleSpeed;
            const bool lbSnap = JoyVelocity(18) > 0.1f ? true : false;
            MoveParameter(lfMove, lbSnap);

            // The end of the last interval is the end of the assembly.
            if (liState == E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_END &&
                mEditTake.GetCurrentInterval(10) == mEditTake.GetNumIntervals(10) - 1)
            {
                ChangeAssemTakeLength(lfMove);
            }

            f32 lfStart, lfEnd;
            GetIntervalBracket(mEditTake.GetCurrentInterval(miCurrentChannel), &lfStart, &lfEnd);
            mEditTake.SetParameter(IsEndKeyState(-1) ? lfEnd : lfStart, false, false);
            AdjustZoomRange();
            break;
        }
    }

    if (liState == E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS
        || liState == E_ICE_AUTHOR_STATE_START_KEY_SELECTED
        || liState == E_ICE_AUTHOR_STATE_END_KEY_SELECTED
        || liState == E_ICE_AUTHOR_STATE_EDIT_START_KEY
        || liState == E_ICE_AUTHOR_STATE_EDIT_END_KEY)
    {
        mEditTake.SetParameter(mEditTake.GetParameter(), true, false);
    }
}

} // namespace ICE
