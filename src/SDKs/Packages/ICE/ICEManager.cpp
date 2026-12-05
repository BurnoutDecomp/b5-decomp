// ============================================================================
// SDKs/Packages/ICE/ICEManager.cpp
//
// ICE::ICEManager -- the top-level owner/driver of the active ICE camera takes.
// Reconstructed from the X360 ARTIST 2007-02 spine against the frozen layout in
// ICEManager.hpp:
//   Construct      @0x8253DCF0   build the four takes + the controller, init state
//   GetCameraTake  @0x8252CAD0   select the active take (playback vs editor)
//   Update         @0x82540010   drive the controller, then advance movie playback
//
// The reconstruction reverses compiler inlining of the embedded ICETake /
// ICEController / ICETimer accesses back into logical member calls (semantic
// parity by named members; offsets in ICEManager.hpp are X360 facts, not used as
// casts here). Asserts use CGS_ASSERT (the baked X360 path/line are dropped --
// the macro supplies __FILE__/__LINE__).
// ============================================================================

// ARTIST's assert site string (0x8207B0A8) for Update's two checks (lines 323 / 327).
#define CGS_ARTIST_ICEMANAGER_FILE "..\\..\\..\\SDKs\\Packages\\ICE\\ICEManager.cpp"

#include "SDKs/Packages/ICE/ICEManager.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

namespace ICE
{

// PARKED, missing declarations: ICEController::Construct and ICEController::Update have
// no definition in the tree. Destruct is split into ICEManager_wG_11.cpp so it can be on
// the link while this TU cannot.

// ---------------------------------------------------------------------------
// Construct (@0x8253DCF0)
//
// Initialise the manager from the ICEPointers bundle:
//   * zero the generic-camera playback state (group hash = 0, take index = -1),
//     clear the movie-playback flag and the smooth-exit flag,
//   * cache the three subsystem pointers (memory manager, file/text sink, timer)
//     out of the bundle,
//   * Construct all four live takes against the bundle's resource manager,
//   * Construct the embedded controller from the whole bundle.
//
// X360 stores (this-relative): +0x1CEC=0 (hash), +0x1CE8=-1 (index), +0x1CF0=0
// (smooth exit, byte), +0x1CE0=0 (playback flag, byte); the three pointers come
// from a2[0]/a2[1]/a2[4] (mpICEMemory/mpICEFileHandler/mpICETimer) stored at
// +0x1CFC/+0x1CF8/+0x1CF4; each ICETake::Construct is passed a2[5]
// (mpResourceManager). The DWARF spells the bundle ICEPointers (ICEMemory.hpp).
// ---------------------------------------------------------------------------
void ICEManager::Construct(ICEPointers* lpICEPointers)
{
    // Generic-camera ("play by name/index") state -- nothing queued yet.
    muPlayGenericGroupHash = 0;
    miPlayGenericTakeIndex = -1;

    // Not playing back a movie, and no smooth exit pending.
    mbSmoothExit      = false;

    // Cache the subsystem pointers out of the bundle.
    mpFileHandler = lpICEPointers->mpICEFileHandler;
    mpICEMemory   = lpICEPointers->mpICEMemory;
    mbPlaybackDataSet = false;
    mpTimer       = lpICEPointers->mpICETimer;

    // Build the four live takes against the bundle's resource manager. The X360
    // passes a2[5] (mpResourceManager) to each ICETake::Construct (an inlined
    // const IResourceManager*).
    // ARTIST reloads the pointer from the bundle for each call (0x8253DD3C / 0x8253DD48 / 0x8253DD54 / 0x8253DD60).
    mTake.Construct(lpICEPointers->mpResourceManager);
    mCopyTake.Construct(lpICEPointers->mpResourceManager);
    mShakeTake.Construct(lpICEPointers->mpResourceManager);
    mPlaybackTake.Construct(lpICEPointers->mpResourceManager);

    // Build the embedded editor/driver from the whole bundle.
    mController.Construct(lpICEPointers);
}

// ---------------------------------------------------------------------------
// GetCameraTake (@0x8252CAD0)
//
// Select the take that currently drives the camera: while a movie is playing back
// (mbPlaybackDataSet) it is the playback take; otherwise it is the controller's
// live edit take (X360 returns controller+0x28 == &mController.mEditTake).
// ---------------------------------------------------------------------------
ICETake* ICEManager::GetCameraTake()
{
    if (mbPlaybackDataSet)
        return &mPlaybackTake;

    return mController.GetEditTake();
}

// ---------------------------------------------------------------------------
// Update (@0x82540010)
//
// Per-frame pass:
//   1. If the editor/menus are active (controller miMenusActive > 0), run the
//      controller's editor update and DO NOTHING ELSE (the editor owns the camera).
//   2. Otherwise, if a movie is playing back (mbPlaybackDataSet), advance the
//      playback take's parameter by this frame's timestep:
//        increment = (timestep / takeLength);
//        newParameter = clamp(currentParameter + increment, .., 1.0);
//      and when it reaches 1.0, stop playback (clear mbPlaybackDataSet). The new
//      parameter is pushed into the playback take via SetParameter(p, false, false).
//
// Asserts (faithful to the X360): a zero-length movie is illegal, and a single
// frame's increment must be a small (sub-1.0) fraction -- both fire BeginAssert/
// FireAssert/EndAssert via CGS_ASSERT.
//
// FLAG: the X360 calls the playback take's parameter setter via sub_82534118
// (an unnamed thunk to the ICETake parameter-advance: r3=&mPlaybackTake, f1=param,
// r5=0, r6=0). That shape matches ICETake::SetParameter(f32, bool, bool); the
// pseudocode's stray `a2` arg is a Hex-Rays artifact (r4 is never set before the
// call). Reconstructed as mPlaybackTake.SetParameter(newParameter, false, false).
// ---------------------------------------------------------------------------
void ICEManager::Update()
{
    // 1. Editor active -> let the controller drive, then bail.
    if (mController.AreMenusActive())
    {
        mController.Update();
    }

    // 2. Not editing and a movie is queued -> advance playback.
    if (!mController.AreMenusActive() && mbPlaybackDataSet)
    {
        // The movie length comes from the playback take's bound take data.
        const f32 lfLength = mPlaybackTake.GetLength();

        CGS_ASSERT_AT(lfLength != 0.0f, "playing back a ICE movie of zero length", CGS_ARTIST_ICEMANAGER_FILE, 323);

        // Parameter advance for this frame: timestep scaled by 1/length.
        const f32 lfIncrement = (1.0f / lfLength) * mpTimer->GetTimestep();

        // A single frame must not advance more than the whole movie. The X360
        // tests |increment| against ~1.1920929e-7 (FLT_EPSILON) -- i.e. the
        // increment must be (nearly) zero to be "too long"; preserved verbatim.
        const f32 lfFltEpsilon = 0.00000011920929f;
        const bool lbTooLong = (lfIncrement <= lfFltEpsilon) && (lfIncrement >= -lfFltEpsilon);
        CGS_ASSERT_AT(!lbTooLong, "ICE movie is too long to playback", CGS_ARTIST_ICEMANAGER_FILE, 327);

        // Step the parameter and clamp at the end of the movie.
        f32 lfParameter = mPlaybackTake.GetParameter() + lfIncrement;
        if (lfParameter >= 1.0f)
        {
            lfParameter       = 1.0f;
            mbPlaybackDataSet = false;   // movie finished -> stop playing back
        }

        mPlaybackTake.SetParameter(lfParameter, false, false);
    }
}

// ---------------------------------------------------------------------------
// SetTakeToPlay / IsPlaybackDataSet / GetCurrentTakeParameter
//
// The playback-take trio. None of the three has a standalone symbol -- the console
// inlines all of them at their one caller, ICEWrapper::PlayMovie / ::GetCurrentMovie,
// and the shapes below are read off that expansion:
//
//   SetTakeToPlay   bind the take data into the playback take (as the PRIMARY, not the
//                   edit, pointer), seek it to the requested normalised position forcing
//                   the evaluation and wrapping, and raise the playback flag. The same
//                   parameter setter Update above calls, with both flags set instead of
//                   clear; the caller's stray fourth register in the expansion is the
//                   float-argument skip, not an argument.
//   IsPlaybackDataSet     the flag, read back.
//   GetCurrentTakeParameter  the playback take's current normalised position.
//
// The one-argument SetTakeToPlay the header also declares stays declaration-only: the
// console has no expansion of it anywhere in this image.
// ---------------------------------------------------------------------------
void ICEManager::SetTakeToPlay(ICETakeData* lpTakeData, f32 lfParameter)
{
    mPlaybackTake.SetDataPointers(lpTakeData, false);
    mPlaybackTake.SetParameter(lfParameter, true, true);
    mbPlaybackDataSet = true;
}

bool ICEManager::IsPlaybackDataSet()
{
    return mbPlaybackDataSet;
}

f32 ICEManager::GetCurrentTakeParameter()
{
    return mPlaybackTake.GetParameter();
}

} // namespace ICE

// ============================================================================
// FOLDED FROM ICEManager_wG_09.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// The ICE::ICEManager default constructor, split out of SDKs/Packages/ICE/ICEManager.cpp:
// that TU's other bodies need ICEController::Construct / ::DestructMenus / ::Update,
// none of which has a body in the tree.
// DELETE-WHEN: ICEManager.cpp can mount -- then move this body back into it.
// ============================================================================


namespace ICE
{

// FLAG: the controller's second take (console offset +0x760) is not a declared member of
// the still-partial ICEController, so this ctor cannot construct it; nothing in the linked
// set reads it. Self-corrects when the ICEController layout is completed.
ICEManager::ICEManager()
{
    // The controller member's own constructor clears the two bubble look angles (controller +0x7260/+0x7262).
}

} // namespace ICE

// ============================================================================
// FOLDED FROM ICEManager_wG_11.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// ICE::ICEManager::Destruct, split out of SDKs/Packages/ICE/ICEManager.cpp: that
// TU's other bodies need ICEController::Construct / ::Update, neither of which has
// a body in the tree.
// DELETE-WHEN: ICEManager.cpp can mount -- then move this body back into it.
// ============================================================================


namespace ICE
{

// ---------------------------------------------------------------------------
// Destruct
//
// Tear down: drop the two owned subsystem pointers the manager cached (the file
// sink at +0x1CF8 and the ICE memory manager at +0x1CFC), let the controller
// destruct its menus, then null the three editor pointers the controller owns
// (+0xF74, +0xF70, +0xF78 in that order, each a guarded `if (p) p = 0;`).
// ---------------------------------------------------------------------------
void ICEManager::Destruct()
{
    // Release the manager-cached subsystem pointers (ownership passes back to the
    // bundle owner; the manager no longer references them).
    mpFileHandler = 0;
    mpICEMemory   = 0;

    // Tear down the editor menus. ARTIST works through the controller's own address (one register for the call and the
    // three guarded clears), not through the manager's.
    ICEController* lpController = &mController;
    lpController->DestructMenus();

    if (lpController->mpMenuA)
        lpController->mpMenuA = 0;   // +0xF74
    if (lpController->mpMenuB)
        lpController->mpMenuB = 0;   // +0xF70
    if (lpController->mpMenuC)
        lpController->mpMenuC = 0;   // +0xF78
}

} // namespace ICE
