#include "GameSource/Sound/Collision/BrnCollisionFrameInformation.h"

// =============================================================================
// BrnSound::Logic::FrameInformation -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnCollisionFrameInformation.h
// for the layout rationale and the X360-32-bit-vs-host-64-bit offset note.
//
// This TU's recon'd function set is one entry (IsPaused 0x826958E8 is header-inline):
//   UpdateFatalityFlag @ 0x826ADD18
//
// dep_flags: none un-homed for THIS TU. All members touched (meFatality,
// mu32FatalStartCount, maPaused) are modelled BY NAME in the owning header.
// =============================================================================

namespace BrnSound
{
namespace Logic
{

// ---------------------------------------------------------------------------
// FrameInformation::UpdateFatalityFlag  @ 0x826ADD18
//
// Drives the crash "fatality" state machine from the per-frame crash-input flag.
// The X360 reads meFatality.mCurrentValue (result[16]) and rewrites the DataPoint
// as a paired (cur, prev) store -- i.e. meFatality.Update(newState):
//
//   cur = meFatality.GetCurrent();
//   if ( cur != E_FATAL_OFF )
//   {
//     if ( cur == E_FATAL_ON )            { if ( crashInput ) return; }
//     else                                 // cur == E_FATAL_START (>=3 is a guard)
//     {
//       if ( cur >= 3 ) return;
//       if ( crashInput )
//       {
//         if ( --mu32FatalStartCount == 0 )
//           meFatality.Update(E_FATAL_ON);
//         return;
//       }
//     }
//     meFatality.Update(E_FATAL_OFF);      // crash-input dropped -> fatality off
//     return;
//   }
//   if ( crashInput )                      // OFF -> arm the start window
//   {
//     meFatality.Update(E_FATAL_START);
//     mu32FatalStartCount = KU32_FATAL_START_FRAME_COUNT;
//   }
//
// The asm `result[16]=X; result[17]=old` paired stores are exactly the DataPoint
// Update semantics (new current, displaced previous).
// ---------------------------------------------------------------------------
void FrameInformation::UpdateFatalityFlag(bool lbCrashInput)
{
    // ARTIST 0x826ADD18: a switch over the current state (cmplwi 1 / blt / beq / cmplwi 3 / bgelr: the out-of-range
    // states fall out of it), each arm an inlined DataPoint::Update.
    switch (meFatality.GetCurrent())
    {
    case E_FATAL_OFF:
        // Currently OFF: a crash input arms the start window.
        if (lbCrashInput)
        {
            meFatality.Update(E_FATAL_START);
            mu32FatalStartCount = KU32_FATAL_START_FRAME_COUNT;
        }
        break;
    case E_FATAL_ON:
        // Still crashing -> stay ON; the input dropped -> off.
        if (!lbCrashInput)
        {
            meFatality.Update(E_FATAL_OFF);
        }
        break;
    case E_FATAL_START:
        if (lbCrashInput)
        {
            if (--mu32FatalStartCount == 0u)
            {
                meFatality.Update(E_FATAL_ON); // start window elapsed -> commit ON
            }
        }
        else
        {
            meFatality.Update(E_FATAL_OFF);
        }
        break;
    }
}


} // namespace Logic
} // namespace BrnSound
