#ifndef BRN_DIRECTOR_ICE_WRAPPER_H
#define BRN_DIRECTOR_ICE_WRAPPER_H

#include "types.hpp"
#include "SDKs/Packages/ICE/ICEMemory.hpp"                        // ICE::ICEMemory (mICEMemory), ICE::ICETimer, ICE::ICEPointers
#include "SDKs/Packages/ICE/ICEFile.hpp"                          // ICE::ICEFileHandler (mICEFileHandler)
#include "SDKs/Packages/ICE/ICEManager.hpp"                       // ICE::ICEManager (embedded by value)
#include "SDKs/Packages/ICE/ICEActionQueue.hpp"                   // ICE::ActionQueue / ICE::EControlToICEAction (dev-input queue)
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"            // ICE::CameraSpaceHandler (per-frame reference spaces)
#include "SDKs/Packages/ICE/ICECamera.hpp"                        // ICE::ICECamera (embedded by value)
#include "SDKs/Packages/ICE/ICEData.hpp"                          // ICE::ICETakeData (GetICETakeData return)
#include "GameSource/Director/Camera/ICECameraMover.h"            // ICE::ICECameraMover (embedded by value)
#include "GameSource/Director/Camera/Camera.h"                    // BrnDirector::Camera::Camera (GetCamera return)
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"  // Camera::Utils::DebugController
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h" // CgsResource::ID (PlayMovie take id / mCurrentMovieID)
#include "GameSource/Director/Utils/BrnVehicleRef.h"              // BrnDirector::VehicleRef (mVehicleRef + EType)
#include "GameSource/BurnoutConstants.h"                          // EActiveRaceCarIndex (PlayMovie race car)

namespace BrnResource { class ICEList; namespace GameDataIO { class AllocatorList; } }   // DirectorModule::Prepare's 2nd arg (boot audit F-P6-16)

// ============================================================================
// GameSource/Director/BrnDirectorICEWrapper.h
//
// BrnDirector::ICEWrapper -- the director-side owner of the ICE (In-game Camera
// Editor) runtime. It IS a general-purpose heap (CgsMemory::HeapMalloc base) the
// ICE system allocates from, embeds a second scratch heap, the top-level
// ICE::ICEManager (the live camera takes + the embedded editor/controller), the
// ICE::ICECameraMover that drives the active camera from the manager's current
// take, the per-frame reference-space cache, the ICE camera, the dev-tools action
// queue and the vehicle the takes anchor to. The director constructs one of these,
// plays recorded camera takes ("movies") through it, advances it each frame, and
// turns the in-game editor on/off in response to dev-tool messages.
//
// ----------------------------------------------------------------------------
// LAYOUT (member NAMES from the DWARF, ICEWrapper.hpp:215..:246; OFFSETS/ORDER from the
// X360 functions' member accesses -- the ctor, Prepare, Construct, Destruct, PlayMovie,
// Update, GetCurrentMovie, IsPlayingMovie and UpdateAction). Members are accessed BY
// NAME; the offsets are recorded for provenance, never used as casts. The native
// embedded extents and member offsets are guarded below. The inactive list pointer
// and next-movie counter retain the DecFIGS declaration shape within independently
// bounded ARTIST storage; no new initialization or active use is added.
//
//   +0x00000  ICE::ICEMemory         mICEMemory    the ICE heap (a HeapMalloc) + its edit
//                                                  heap at +0x520; Prepare constructs it,
//                                                  Destruct calls HeapMalloc::Destruct(this)
//   +0x00A40  ICE::ICEManager        mICEManager   live takes + embedded editor
//   +0x09B20  ICE::ICETimer          mICETimer     the per-frame ICE timestep (Construct
//                                                  zeroes it, Update writes it)
//   +0x09B24  ICE::ICEFileHandler    mICEFileHandler  the editor's take-text sink (32 KB);
//                                                  Prepare hands it to ICEManager::Construct
//   +0x11B24  DirectorResourceManager* mpResourceManager  take-data provider (PlayMovie)
//   +0x11B28  ICE::ActionQueue       mActionQueue  dev-tools input action stack
//                                                  (its miLength word lands at +0x11BC8;
//                                                  the ctor seeds it to the Stack's
//                                                  unconstructed sentinel, Construct Clears it)
//   +0x11BD0  ICE::ICECameraMover    mCameraMover  drives the camera from the active take
//   +0x11D60  ICE::ICECamera         mICECamera    the ICE camera (its embedded Camera at +0x10
//                                                  lands at +0x11D70 -- the Camera::Construct
//                                                  target Construct() pokes)
//   +0x11ED0  ICE::ICECameraAnchor   mICECameraAnchor  per-frame reference spaces (the
//                                                  mover's car anchor)
//   +0x120F0  BrnDirector::VehicleRef mVehicleRef  the vehicle the active take anchors to
//   +0x12100  CgsResource::ID        mCurrentMovieID  id of the take currently playing (8 bytes)
//   +0x12108  bool                   mbAcceptInput  dev-tools input gate for UpdateAction
//
// RECONCILED from the earlier placeholder layout: the old miReconstructFrame
// (+0x11BC8) / maMoverInputA (+0x11D60) / maMoverInputB (+0x11ED0) placeholders are
// RETIRED. The reconstructed functions prove +0x11BC8 is the action queue's own
// miLength sentinel word (not a separate member), +0x11D60 is mICECamera (its
// embedded Camera sits at +0x11D70), and +0x11ED0 is mICECameraAnchor.
//
// ⭐ RETYPED 2026-09-27 (OWNERLIST lane L5 -- the pause camera needs the ICE movie playback
// live): the wrapper used to DERIVE from CgsMemory::HeapMalloc and embed a second HeapMalloc
// (mScratchHeap), keep a bare `f32 mfTimeScale` and a bare CameraSpaceHandler. The DWARF has
// an ICE::ICEMemory member (which IS that HeapMalloc + edit-heap pair), an ICE::ICETimer and
// an ICE::ICECameraAnchor, and ICEWrapper::Prepare @0x8253DD90 hands exactly those, typed, to
// ICEMemory::Construct / ICEManager::Construct (the ICEPointers bundle: this, +0x9B24, +0x11B28,
// +0x11ED0, +0x9B20, resourceManager+0x228) and ICECameraMover::Construct (+0x11ED0 as the anchor).
// ARTIST also carries the editor's ICEFileHandler at +0x9B24 (the 0x8000-byte gap before
// mpResourceManager is its KI_WRITEBUFFER_SIZE buffer); the PS3 DWARF's :218..:222 line gap is
// where it sits, so it is declared there.
//
// FLAG: BrnDirector::Camera::Utils::DebugController (UpdateAction's argument) and the
//   two dev-input converter tables are dev-tools types with no reconstructed home.
//   They are MINIMAL-SLICED below / in the .cpp, accessed by name; replace with their
//   real homes when the dev-tools camera-utils TU is reconstructed.
// ============================================================================

// FLAG: forward declarations for pointer-only references in this header.
//   * CgsSystem::TimerStatusInterface -- the Update frame-timer argument (referenced by
//     pointer only here; the .cpp includes its home for the timestep accessors).
namespace CgsSystem { class TimerStatusInterface; }
namespace ICE       { struct ICEAuthor; }

namespace BrnDirector
{

// The take-data provider PlayMovie resolves through (mpResourceManager). Held by
// pointer here; the .cpp includes BrnDirectorResourceManager.h for GetKeyAnim.
class DirectorResourceManager;

// The director output buffer Prepare threads through (its request interfaces live there).
namespace DirectorIO { struct OutputBuffer; }

// ----------------------------------------------------------------------------
// ICEPlayingMovie -- the snapshot GetCurrentMovie returns: the playing take's id, its
// normalised playback position, and whether a take is actually playing.
// ----------------------------------------------------------------------------
struct ICEPlayingMovie
{
    CgsResource::ID mID;                          // the playing take's id
    f32             mfPlaybackPositionParameter;  // normalised playback position
    bool            mbIsValid;                    // a take is playing
};

class ICEWrapper
{
public:
    // Construct the wrapper object: builds the two heaps + the manager + the mover and
    // seeds the action queue to its unconstructed sentinel (the queue is made usable by
    // Construct()/UpdateAction's Clear).
    // ICEWrapper() is implicit: ARTIST emits it (0x827E2610) among the compiler-made members.

    // Construct the runtime: build the vehicle ref + ICE camera, clear the action queue,
    // clear the playback / accept-input / movie-id state, and zero the sim-time scale.
    void Construct();

    // Tear down the runtime: destruct the ICE manager, then destruct the base heap.
    void Destruct();

    // ADDITIVE (director wave), declaration-only. MainDirector::Prepare @0x8224FB38 stage 2
    // calls `ICEWrapper::Prepare(this+80, a2, a3, a4)` == Prepare( <the director OUTPUT
    // buffer>, <the s32 prepare arg MainDirector was handed>, <the module's
    // DirectorResourceManager> ), and will not advance until it returns true -- the wrapper
    // pumps its own staged ICE-resource acquisition through the request interfaces published
    // in that output buffer. Declared here so the staged Prepare chain has a name to call;
    // the body lands with this wrapper's own TU.
    bool Prepare(DirectorIO::OutputBuffer* lpOutputBuffer,
                 const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                 const DirectorResourceManager* lpResourceManager);

    // Turn the in-game ICE editor ON for the given source take. Disables the debug
    // console for the editing session, clears any active movie playback, then drives
    // the manager's editor into take-edit mode on lpTakeData. (RETYPED 2026-07: the
    // parameter was modelled `s32 liMode`, but the real editor entry point is
    // ICEAuthor::EditorOn(ICETakeData*) -- ICEAuthor.hpp:252, bodied in
    // ICEAuthor.cpp -- and the dev-tools GameTalk handler @0x822095A0 passes the
    // resolved take-data pointer through here.)
    void EditorOn(ICE::ICETakeData* lpTakeData);

    // Turn the in-game ICE editor OFF. Re-enables the debug console; if the editor is
    // currently active it transitions the editor back to its idle/play state.
    void EditorOff();

    // Rebuild the camera mover for this frame from the manager's currently-active
    // take and the director's ICE resource manager.
    void ReconstructCameraMover(const ICE::IResourceManager* lpResourceManager);

    // Start playing a recorded ICE take. Signature order: the take id, then the
    // normalised start position, then the vehicle-ref type the take is anchored to,
    // then the active race car it targets.
    void PlayMovie(CgsResource::ID lTakeId, f32 lfStartPosition,
                   VehicleRef::EType leVehicleRefType, EActiveRaceCarIndex leRaceCar);

    // Per-frame tick: cache the reference spaces, take the ICE timestep from the frame timer,
    // advance the manager, render the editor, and drive the camera mover. X360 @0x82540180,
    // called once a frame by MainDirector::UpdateICE @0x82238FC0.
    void Update(const CgsSystem::TimerStatusInterface* lpTimer,
                const ICE::CameraSpaceHandler& lrSpace);

    // Push the dev-tools input actions for this frame onto the action queue (only when
    // input is accepted). Press / held / release controls map through the converter
    // tables to queued ICE ActionRefs.
    void UpdateAction(const Camera::Utils::DebugController& lrController);

    bool IsEditorActive() const { return mICEManager.GetEditor().AreMenusActive(); }

    // GROWN for DirectorDevTools::GameTalkMsgHandler (@0x822095A0): the dev-tools
    // GameTalk commands drive the embedded editor directly (X360 MainDirector+0x27A0
    // == this wrapper's manager editor). GetEditor exposes the ICEController view
    // (state/channel gates + SetCurrentIntervalValue); GetAuthor exposes the SAME
    // object through its ICEAuthor base identity (CreateNewTake / EditAssembly /
    // SetAssemblySourceTake -- see the ICEAuthor.hpp "ICEController overlap" FLAG;
    // the cast lives in the .cpp and retires with the pending
    // `ICEController : public ICEAuthor` derive reconciliation).
    ICE::ICEController& GetEditor() { return mICEManager.GetEditor(); }

    // HEADER INLINE, and that is the faithful shape: ICEWrapper::GetAuthor has NO
    // standalone X360 symbol, and its caller GetKeyAnimFromGuid @0x821F69A8 emits
    // `lwz r11,0x230(r31); addi r3,r11,0x2750` -- zero instructions of its own, i.e.
    // the console inlines the whole accessor away. Bodying it out of line cost the
    // camera family an unresolved external for no fidelity gain.
    // FLAG: the cast stands until the pending `ICEController : public ICEAuthor`
    // derive reconciliation lands; while the two types keep independent synthetic
    // layouts, members past the shared head may not coincide on the 64-bit host.
    ICE::ICEAuthor& GetAuthor()
    {
        return *reinterpret_cast<ICE::ICEAuthor*>(&mICEManager.GetEditor());
    }

    // The author's calls, forwarded by the wrapper. No build names these wrappers (the ICE editor is ARTIST's alone, without DWARF); the code
    // shows them: at every site the arguments are loaded before the wrapper's own pointer is formed (0x8220F6E8 / 0x8220F6EC, 0x8226BF04 /
    // 0x8226BF08, 0x82209824 / 0x8220982C), which one call through the wrapper gives and `GetAuthor().Call(...)` at the caller does not.
    ICE::ICETakeData* FindEditedTakeFromGuid(s32 liGuid) { return GetAuthor().FindEditedTakeFromGuid(liGuid); }
    ICE::ICETakeData* CreateNewTake(const char* lpcName, s32 liGuid) { return GetAuthor().CreateNewTake(lpcName, liGuid); }

    void SetAcceptInput(bool lbAcceptInput) { mbAcceptInput = lbAcceptInput; }

    // Snapshot the currently-playing movie (id + playback position + validity).
    ICEPlayingMovie GetCurrentMovie();

    // True while a take started by PlayMovie is still playing.
    bool IsPlayingMovie();

    // ------------------------------------------------------------------------
    // The wrapper's live take camera (the player copies it / blends from it).
    //
    // ⭐ BODIED 2026-08-01, AS A HEADER INLINE, AND RETYPED. There is no
    // BrnDirector::ICEWrapper::GetCamera symbol in BURNOUT_X360_ARTIST.XEX -- every call site
    // expands it, so the expansion is the definition. CameraReference::GetCamera @0x8223EB4C
    // is the clearest one:
    //     lis  r10, 1 / ori r29, r10, 0x1D70     ; r29 = 0x11D70
    //     lwz  r11, 0x160(reference)             ; mpIceWrapper
    //     add. r11, r11, r29                     ; &wrapper->mICECamera.mCamera, flags set
    //     bne  ...                               ; the NULL check is on the RETURNED POINTER
    // i.e. the accessor is `return &mICECamera.mCamera;` and it returns a POINTER, which is
    // what makes the console's `assert(mpIceWrapper->GetCamera() != NULL)` a sensible test.
    // The DecFIGS DWARF (SDKs/Packages/ICE/ICEWrapper.hpp:198) spells it exactly
    // `const Camera * GetCamera() const;` -- the previous committed declaration returned a
    // REFERENCE and was non-const, which no caller could null-check and which the const
    // CameraReference::mpIceWrapper could not even call without a const_cast.
    //
    // ICECamera's own GetCamera() is likewise a header inline with no console symbol; the
    // wrapper's +0x11D70 == mICECamera (+0x11D60) + the ICECamera's embedded Camera (+0x10),
    // which is the composition this expresses by name.
    // ------------------------------------------------------------------------
    const Camera::Camera* GetCamera() const { return mICECamera.GetCamera(); }

    ICE::ICETakeData* GetICETakeData(CgsResource::ID lTakeId);

private:
    friend class MainDirector;   // reads the manager's camera take (ARTIST 0x822744F8, this + 0xA90)

    // +0x00000  The ICE memory manager: the ICE heap (its HeapMalloc base, at offset 0 -- so
    // the console passes the wrapper's own `this` wherever an ICEMemory* is wanted) and the
    // editor's edit heap at +0x520. Prepare constructs both; Destruct tears the base down.
    ICE::ICEMemory mICEMemory;

    // +0x00A40  The top-level ICE manager (live takes + embedded editor/controller).
    ICE::ICEManager mICEManager;

    // +0x09B20  The ICE timestep (the game timer's rate * scale, written by Update through the
    // inlined ICETimer::Update; Construct zeroes it through the inlined ICETimer::Construct).
    ICE::ICETimer mICETimer;

    // +0x09B24  The editor's take-text sink (ICEPointers::mpICEFileHandler).
    ICE::ICEFileHandler mICEFileHandler;

    // +0x11B24  The take-data provider PlayMovie resolves take ids through.
    DirectorResourceManager* mpResourceManager;

    // +0x11B28  The dev-tools input action stack (its miLength word at +0x11BC8 is the
    // Stack's constructed/sentinel marker the ctor seeds and Construct/UpdateAction Clear).
    ICE::ActionQueue mActionQueue;

    // +0x11BD0  Drives the active camera from the manager's current take.
    ICE::ICECameraMover mCameraMover;

    // +0x11D60  The ICE camera (its embedded BrnDirector::Camera::Camera lands at
    // +0x11D70 -- the address Construct() hands to Camera::Camera::Construct).
    ICE::ICECamera mICECamera;

    // +0x11ED0  The mover's car anchor: the per-frame reference-space cache Update copies the
    // incoming spaces into (ICECameraAnchor::SetAnchor, `CameraSpaceHandler::operator=` @0x825401A8).
    ICE::ICECameraAnchor mICECameraAnchor;

    // +0x120E0  DecFIGS ICEWrapper.hpp:232 names this list pointer after the
    // 0x210-byte anchor. ARTIST stores the next two words at120E4/120E8.
    // No active ARTIST dereference identifies this slot; its pointer shape is
    // corroborated by the near-ancestor declaration and native neighborhood.
    const BrnResource::ICEList* mpICEList;

    // Provisional names for DecFIGS's EICELoadStage / EICEPrepareStage words.
    // Construct clears exactly these two; Prepare switches on the second.
    s32 miICELoadStateA;                       // native +120E4
    s32 miICELoadStateB;                       // native +120E8
    // DecFIGS ICEWrapper.hpp:235; native Construct leaves this word untouched.
    s32 miNextMovieToAcquire;                  // native +120EC

    // +0x120F0  The vehicle the active take is anchored to.
    VehicleRef mVehicleRef;

    // +0x12100  The id of the take currently playing (8 bytes; stored by PlayMovie, read
    // by GetCurrentMovie).
    CgsResource::ID mCurrentMovieID;

    // +0x12108  Dev-tools input gate -- UpdateAction only queues actions while this is set.
    bool mbAcceptInput;

    static void AssertNativeLayout()
    {
        CGS_STATIC_ASSERT((sizeof(ICE::CameraSpaceHandler) == 0x210), "native camera-space handler extent");
        CGS_STATIC_ASSERT((sizeof(ICE::ICECameraAnchor) == 0x210), "native ICE anchor extent");
        CGS_STATIC_ASSERT((sizeof(VehicleRef) == 0x10), "native vehicle reference extent");
        CGS_STATIC_ASSERT((__alignof(VehicleRef) == 4), "native vehicle reference natural alignment");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mICEMemory) == 0x0), "native wrapper mICEMemory");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mICEManager) == 0xA40), "native wrapper mICEManager");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mICETimer) == 0x9B20), "native wrapper mICETimer");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mICEFileHandler) == 0x9B24), "native wrapper mICEFileHandler");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mpResourceManager) == 0x11B24), "native wrapper mpResourceManager");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mActionQueue) == 0x11B28), "native wrapper mActionQueue");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mCameraMover) == 0x11BD0), "native wrapper mCameraMover");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mICECamera) == 0x11D60), "native wrapper mICECamera");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mICECameraAnchor) == 0x11ED0), "native wrapper mICECameraAnchor");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mpICEList) == 0x120E0), "native wrapper mpICEList");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, miICELoadStateA) == 0x120E4), "native wrapper miICELoadStateA");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, miICELoadStateB) == 0x120E8), "native wrapper miICELoadStateB");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, miNextMovieToAcquire) == 0x120EC), "native wrapper miNextMovieToAcquire");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mVehicleRef) == 0x120F0), "native wrapper mVehicleRef");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mCurrentMovieID) == 0x12100), "native wrapper mCurrentMovieID");
        CGS_STATIC_ASSERT((offsetof(ICEWrapper, mbAcceptInput) == 0x12108), "native wrapper mbAcceptInput");
        CGS_STATIC_ASSERT((sizeof(ICEWrapper) == 0x12110), "native ICE wrapper containment extent");
    }
};

} // namespace BrnDirector

#endif // BRN_DIRECTOR_ICE_WRAPPER_H
