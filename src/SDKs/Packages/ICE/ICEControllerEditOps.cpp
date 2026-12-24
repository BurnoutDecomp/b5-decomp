// ICE controller value editing. maRampAccum is the distinct native second
// velocity bank; the existing arithmetic still requires a complete parity pass.

#include "SDKs/Packages/ICE/ICEController.hpp"
#include "SDKs/Packages/ICE/ICEAuthor.hpp"    // ICE::ICEAuthor base methods reached via `this`
#include "SDKs/Packages/ICE/ICEData.hpp"      // ICE::ICETake / ICEValue ops on mEditTake
#include "SDKs/Packages/ICE/ICEDataEnums.hpp" // ICE::ICEElementDescriptions[] (extern), ICEInputType
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace ICE
{

// ---------------------------------------------------------------------------
// InputNewVelocity   (the PS3 symbol table's ICEController::InputNewVelocity, five floats; kept file-local here because
// ARTIST holds no copy: it expands both calls)
//
// One accelerated input's new velocity. Let go (lfInput == 0) it decays to zero by the deceleration, from either side;
// held it gathers the acceleration, within +-lfSpeed. ARTIST expands it twice in ChangeKeyElementValue
// (0x825327C0..0x82532834 and 0x8253283C..0x82532898).
// ---------------------------------------------------------------------------
static inline f32 InputNewVelocity(f32 lfInput, f32 lfVelocity, f32 lfSpeed, f32 lfAccel, f32 lfDecel)
{
    if (lfInput == 0.0f)
    {
        if (lfVelocity < 0.0f)
            return rw::math::vpu::Min(0.0f, lfDecel + lfVelocity);
        if (lfVelocity > 0.0f)
            return rw::math::vpu::Max(0.0f, lfVelocity - lfDecel);
        return 0.0f;
    }
    return ICEMath::Clamp(lfInput * lfAccel + lfVelocity, -lfSpeed, lfSpeed);
}

// ---------------------------------------------------------------------------
// ChangeKeyElementValue
//
// Apply the accumulated joystick drive for one element description (liChangeIndex
// into ICEElementDescriptions[]) to the live edit take. The description's two
// inc/dec button indices (miIncButton @0x3C, miDecButton @0x40) select the pair of
// joystick-velocity slots in the change buffer that drive this element; mInputType
// (@0x38) selects the maths. liChangeIndex is the element index passed straight to
// the author key-element op / the take SetValue channel.
// ---------------------------------------------------------------------------
void ICEController::ChangeKeyElementValue(s32 liChangeIndex)
{
    const f32 lfIncVelocity = JoyVelocity(ICEElementDescriptions[liChangeIndex].miIncButton);
    const f32 lfDecVelocity = -JoyVelocity(ICEElementDescriptions[liChangeIndex].miDecButton);
    f32 lfDelta = 0.0f;

    if (ICEElementDescriptions[liChangeIndex].mInputType == eICE_INPUT_ANALOG)
    {
        const f32 lfVelocity = lfDecVelocity + lfIncVelocity;
        if (lfVelocity != 0.0f)
            lfDelta = ICEElementDescriptions[liChangeIndex].mfIncDecSpeed * mpMenuB->GetTimestep() * lfVelocity;
        SetKeyElementValueChange(liChangeIndex, lfDelta);
    }
    else if (ICEElementDescriptions[liChangeIndex].mInputType == eICE_INPUT_ACCELERATED)
    {
        const f32 lfNewInc = InputNewVelocity(lfIncVelocity, maRampAccum[ICEElementDescriptions[liChangeIndex].miIncButton],
                                              ICEElementDescriptions[liChangeIndex].mfIncDecSpeed, ICEElementDescriptions[liChangeIndex].mfIncDecAccel, ICEElementDescriptions[liChangeIndex].mfIncDecDecel);
        const f32 lfNewDec = InputNewVelocity(lfDecVelocity, maRampAccum[ICEElementDescriptions[liChangeIndex].miDecButton],
                                              ICEElementDescriptions[liChangeIndex].mfIncDecSpeed, ICEElementDescriptions[liChangeIndex].mfIncDecAccel, ICEElementDescriptions[liChangeIndex].mfIncDecDecel);
        lfDelta = (lfNewDec + lfNewInc) * mpMenuB->GetTimestep();
        maRampAccum[ICEElementDescriptions[liChangeIndex].miIncButton] = lfNewInc;
        maRampAccum[ICEElementDescriptions[liChangeIndex].miDecButton] = lfNewDec;
        SetKeyElementValueChange(liChangeIndex, lfDelta);
    }
    else if (ICEElementDescriptions[liChangeIndex].mInputType == eICE_INPUT_DISCREET)
    {
        const f32 lfVelocity = lfDecVelocity + lfIncVelocity;
        const bool lbPressed = ICEMath::Abs(lfVelocity) > 0.1f /* 0x82004014 */;
        if (lbPressed)
        {
            const s32 liDirection = lfVelocity > 0.0f ? 1 : -1;
            const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);
            const bool lbEndKey = IsEndKeyState(-1);
            const u16 lu16Key = (u16)(GetIntervalKey(lu16Interval) + lbEndKey);

            const s32 liOldValue = mEditTake.GetValueInt(liChangeIndex, lu16Key);
            const s32 liValue = ICEMath::Clamp(
                liOldValue + (s32)ICEElementDescriptions[liChangeIndex].mfIncDecSpeed * liDirection,
                ICEElementDescriptions[liChangeIndex].mMin.GetSignedInt(), ICEElementDescriptions[liChangeIndex].mMax.GetSignedInt());
            mEditTake.SetValue(liChangeIndex, lu16Key, liValue);
        }
    }
}

// ---------------------------------------------------------------------------
// ChangeKeyElementValues
//
// Driver over the 37 change slots: for each slot index, walk the editor's element
// region (the first KI_ICE_AUTHOR_ELEMENTS == 28 descriptions, the range whose end
// the loop bounds against) and, for every description whose channel matches the
// current channel and whose inc/dec button index equals the slot, apply that slot's
// accumulated change via ChangeKeyElementValue. (Each description binds one slot
// through either its inc or its dec button index.)
// ---------------------------------------------------------------------------
void ICEController::ChangeKeyElementValues()
{
    for (s32 liSlot = 0; liSlot < KI_ICE_NUM_CHANGE_ELEMENTS; ++liSlot)
    {
        for (s32 liElement = 0; liElement < KI_ICE_AUTHOR_ELEMENTS; ++liElement)
        {
            const ICEElementDescription& lrDesc = ICEElementDescriptions[liElement];

            if ((liSlot == lrDesc.miIncButton || liSlot == lrDesc.miDecButton) &&
                lrDesc.miChannelNumber == miCurrentChannel)
            {
                ChangeKeyElementValue(liElement);
            }
        }
    }
}

} // namespace ICE
