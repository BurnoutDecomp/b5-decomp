#ifndef GAMESOURCE_DIRECTOR_UTILS_BRN_ICE_MOVIE_PLAYER_H
#define GAMESOURCE_DIRECTOR_UTILS_BRN_ICE_MOVIE_PLAYER_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT (BehaviourHandle::Prepare)
#include "GameShared/GameClasses/Containers/CgsArray.h"               // Array<T,N> (mMoviePoolIndicies)
#include "GameShared/GameClasses/Containers/CgsObjectPool.h"          // CgsContainers::ObjectPool<T,N,TIndex>
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"     // CgsResource::ID (IceMovie::mCgsID)
#include "GameSource/BurnoutConstants.h"                              // EActiveRaceCarIndex
#include "GameSource/Director/Utils/BrnVehicleRef.h"                  // BrnDirector::VehicleRef::EType
#include "GameSource/Director/Camera/Camera.h"                        // BrnDirector::Camera::Camera (mCamera, by value)
#include "GameSource/Director/Camera/BrnBehaviourManager.h"           // BrnDirector::Camera::BehaviourManager / BehaviourHandle<> / BehaviourHelperIndex (canonical home)
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourInterpolate.h" // THE BehaviourInterpolate home -- needed COMPLETE (::Parameters is named below)

// ============================================================================
// GameSource/Director/Utils/BrnICEMoviePlayer.h
//
// The director-side ICE (In-game Camera Editor) movie-player family. A "movie" is a
// single recorded ICE camera take, identified either by an explicit resource id or by
// an (ICE-group, take-index) pair that resolves to a generated name. A playlist owns a
// fixed-capacity pool of movies; the player walks a playlist's movies in order, driving
// ICEWrapper::PlayMovie for each and blending between them with camera interpolators.
//
// THIS FILE IS THE HOME for IceMovie / ICEMoviePlaylist (+ its DebugMenuRemoveData) /
// SharedPlaylists / ICEMoviePlayer. Member NAMES/TYPES come from the recovered C++-shaped
// declarations for this subsystem; member ORDER/placement is verified against the
// reconstructed function bodies' member accesses. Members are accessed BY NAME -- the
// struct-relative offsets quoted in comments are provenance only, never used as casts.
//
// Bodies for Construct/Prepare/Play/Stop/Update/Loop/CutToInterpolateOut/GetCamera/
// InterpolateFrom (player), the playlist build-and-query set (ICEMoviePlaylist::
// Construct / InsertMovieBefore / GetMovieCount and SharedPlaylists::Construct /
// GetPausePlaylist) and GetCgsID (IceMovie) all land in BrnICEMoviePlayer.cpp, which is
// MOUNTED. The three Serialise<S> visitors and the playlist's dev-menu members are split off
// into BrnICEMoviePlayerSerialise.cpp (also mounted). The rest of the
// recovered method set is DECLARATION-ONLY here (each lands a body with its own ledger
// TU; the per-TU `cl /c` gate does not link, so declarations suffice).
//
// The IceMovie and ICEMoviePlaylist::DebugMenuRemoveData element structs are defined in
// full so the separate AbstractPool/ObjectPool instantiation TUs can instantiate over
// them; those pool instantiations are NOT defined here.
//
// The camera-behaviour layer the player drives -- BrnDirector::Camera::BehaviourManager,
//   ::BehaviourHandle<>, ::BehaviourHelperIndex -- has its canonical full-layout home at
//   GameSource/Director/Camera/BrnBehaviourManager.h (included above). The minimal slice that
//   previously lived in this file was reconciled into that home, so there is exactly ONE
//   definition; those types are used here by name only.
// ⭐ CORRECTED 2026-08-29 (pause-greyscale wave): the banner above used to claim
//   BrnBehaviourManager.h was also the home of ::BehaviourInterpolate. It is NOT -- that slice
//   was retired in the 2026-08-01 ODR reconcile and BrnBehaviourManager.h now only
//   FORWARD-declares the class (see its own note at :110-124). This header names
//   BehaviourInterpolate::Parameters in four signatures/members below, which needs the type
//   COMPLETE, so it now includes the real home,
//   GameSource/Director/Camera/Behaviours/BrnBehaviourInterpolate.h. Until this include landed,
//   EVERY consumer of this header that did not itself include the real home first failed to
//   compile at :239/:243/:280 -- which is exactly why BrnArbStateCrashNav.cpp could not be
//   mounted, and hence why the offline pause camera never moved.
// FLAG: BrnDirector::DebugComponent (the playlist's mpDebugComponent / SetDebugComponent)
//   is an unreconstructed dev-tools type -- forward-declared only (pointer member).
// ============================================================================

namespace BrnDirector
{

// Forward declaration -- only ever held by pointer here (dev-tools menu owner).
// FLAG: no reconstructed home yet for BrnDirector::DebugComponent.
class DebugComponent;

// Forward declaration -- the player holds a pointer to the director-side ICE owner,
// whose home is GameSource/Director/BrnDirectorICEWrapper.h. Forward-declared here to
// avoid pulling the whole ICE manager cascade into this header; the .cpp includes the
// real header for the PlayMovie/IsPlayingMovie calls.
class ICEWrapper;

// ----------------------------------------------------------------------------
// The Director camera-behaviour layer the player drives (BehaviourManager,
// BehaviourHandle<>, BehaviourInterpolate (+ Parameters), BehaviourHelperIndex) now has
// its canonical home at GameSource/Director/Camera/BrnBehaviourManager.h, included above.
// Those types are used here only by name (the player's interpolator members + the .cpp
// driving them). The previous minimal slice that lived in this file has been reconciled
// into that home so there is exactly ONE definition of BrnDirector::Camera::BehaviourManager.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// IceMovie -- one entry in a playlist: a single ICE camera take, referenced either by
// an explicit resource id (E_REF_TYPE_CGSID) or by an (ICE-group, take-index) pair that
// resolves to a generated take name (E_REF_TYPE_GROUP_TAKE). Layout verified against
// IceMovie::GetCgsID / ICEMoviePlayer::Play / ::Update member accesses.
// ----------------------------------------------------------------------------
struct IceMovie
{
    // Which ICE group a group/take reference belongs to (selects the generated name
    // prefix in MakeCGSId).
    enum EIceGroup
    {
        E_ICE_GROUP_INVALID        = -1,
        E_ICE_GROUP_EVENTS_START   = 0,
        E_ICE_GROUP_EVENTS_END     = 1,
        E_ICE_GROUP_WORLD_LANDMARK = 2,
        E_ICE_GROUP_WORLD_SIGNATURE= 3,
        E_ICE_GROUP_VEHICLE_CAR    = 4,
        E_ICE_GROUP_VEHICLE_RIV    = 5,
        E_ICE_GROUP_GENERIC_ALL    = 6,
        E_ICE_GROUP_COUNT          = 7
    };

    // How this movie names its take.
    enum ERefType
    {
        E_REF_TYPE_INVALID    = -1,
        E_REF_TYPE_CGSID      = 0,   // mCgsID holds the take id directly
        E_REF_TYPE_GROUP_TAKE = 1,   // (meGroup, muTakeIndex) generate the take name
        E_REF_TYPE_COUNT      = 2
    };

    // The movie's default state. DWARF declares it at BrnICEMoviePlayer.h:56 and no .cpp dump holds
    // a body, so it is header-inline; the PS3 body (0x15D3C, IceMovie::Construct) stores
    // meRefType = -1, mfStartPosition01 = 0.0f, meVehicleType = 0 and mbPlayFlash = true (:104..:107), and
    // ARTIST's ICEMoviePlaylist::DebugMenuNewMovie (0x8221D6B8) inlines those stores (the flash
    // byte at +0x24 and the 0.0f start at 0x8221D71C come from here: its own statements are only
    // SetMovie and SetVehicle, as the PS3 body calls).
    void              Construct()
    {
        meRefType         = E_REF_TYPE_INVALID;
        mfStartPosition01 = 0.0f;
        meVehicleType     = VehicleRef::E_PLAYER_CAR;
        mbPlayFlash       = true;
    }
    // X360 visitor: `void Serialise<S>(S&)` -- writes/reads this movie entry through the
    // camera-tunings serialiser S; TextFileWriteSerialiser drives it (recursed into from
    // ICEMoviePlaylist::Serialise). The per-instance body is a separate TU.
    template<class TSerialiser> void Serialise(TSerialiser& lrSerialiser);
    const CgsResource::ID  GetCgsID() const;        // body in BrnICEMoviePlayer.cpp
    VehicleRef::EType GetVehicleRefType() const;
    u32               GetVehicleIndex() const;
    void              SetMovie(CgsResource::ID lCgsID);
    void              SetMovie(const char* lpcName);

    // ⭐ HEADER-INLINE ON THE CONSOLE (2026-09-08, p0 wave). These six carry NO out-of-line
    // symbol -- they exist only folded into their callers: SharedPlaylists::Construct and
    // ICEMoviePlaylist::DebugMenuNewMovie inline the four setters' stores, ICEMoviePlayer::Play
    // inlines the +0x18 float read and ::Update the +0x24 byte read. That is the signature of
    // an in-class inline accessor, so they are defined here rather than in the .cpp.
    // Each setter is attested to store its ARGUMENT rather than a folded constant, because the
    // two inlining call sites disagree on the values: the shared-playlist seeds store vehicle
    // type 0 / flash 0, while the dev-menu new-movie stores vehicle type 1 / flash 1.
    // FLAG: SetStartPosition's only inlining call sites both pass 0.0f, so a range assert (if
    // the source had one) would have folded away -- the plain store is what is attested.
    f32               GetStartPosition() const { return mfStartPosition01; }  // +0x18
    bool              GetShouldFlash()   const { return mbPlayFlash; }        // +0x24

    void              SetMovie(EIceGroup leGroup, u32 luTakeIndex)
    {
        // Store order of the PS3 line table (0x15D88, :182..:184) and ARTIST 0x8223C1BC..0x8223C1C8.
        meGroup     = leGroup;                 // +0x10
        muTakeIndex = luTakeIndex;             // +0x14
        meRefType   = E_REF_TYPE_GROUP_TAKE;   // +0x00 -- a group/take movie names its take
    }

    void              SetStartPosition(f32 lfStartPosition01)
    {
        mfStartPosition01 = lfStartPosition01;                                // +0x18
    }

    void              SetVehicle(VehicleRef::EType leType, u32 luIndex)
    {
        meVehicleType  = leType;               // +0x1C
        muVehicleIndex = luIndex;              // +0x20
    }

    void              SetShouldFlash(bool lbShouldFlash)
    {
        mbPlayFlash = lbShouldFlash;                                          // +0x24
    }

    ERefType          meRefType;          // +0x00  CGSID vs GROUP_TAKE vs INVALID
    // +0x04 implicit padding to 8-byte-align the 64-bit id below.
    CgsResource::ID   mCgsID;             // +0x08  explicit take id (E_REF_TYPE_CGSID)
    EIceGroup         meGroup;            // +0x10  group for a generated name
    u32               muTakeIndex;        // +0x14  take index within the group
    f32               mfStartPosition01;  // +0x18  normalised start position [0..1]
    VehicleRef::EType meVehicleType;      // +0x1C  vehicle the take is anchored to
    u32               muVehicleIndex;     // +0x20  index within that vehicle class
    bool              mbPlayFlash;        // +0x24  fire the "2dFlash" hook on start
};

// BrnICEMoviePlayer.cpp:41 (DWARF `extern const ID MakeCGSId(...)`): the resource id of a group's numbered take. ARTIST's
// MomentPlayerStunt::Update expands it (0x82272AB0..0x82272B00, the assert at BrnICEMoviePlayer.cpp line 65).
const CgsResource::ID MakeCGSId(IceMovie::EIceGroup leGroup, u32 luTakeIndex);

// ----------------------------------------------------------------------------
// ICEMoviePlaylist -- a fixed-capacity (20) ordered list of movies. Storage is a pool
// of IceMovie plus an order array of pool indices; the live count is the order array's
// element count. Layout verified against GetMovieCount (count word at the order array's
// +0x50, i.e. playlist +0x3D0) and the Play/Update pool/array accesses.
// ----------------------------------------------------------------------------
struct ICEMoviePlaylist
{
    static const s32 KI_CAPACITY = 20;

    // The per-movie remove command the dev menu builds (a back-pointer + the index to
    // remove). Defined in full so its pool instantiation TU can instantiate over it.
    struct DebugMenuRemoveData
    {
        bool operator==(const DebugMenuRemoveData& lrOther) const
        {
            return mpThisPlaylist == lrOther.mpThisPlaylist && miIndex == lrOther.miIndex;
        }

        ICEMoviePlaylist* mpThisPlaylist;   // +0x00  playlist the command acts on
        s32               miIndex;          // +0x04  movie index to remove
    };

    void                       Construct();
    // X360 visitor: `void Serialise<S>(S&)` -- writes/reads the whole playlist through the
    // camera-tunings serialiser S, recursing into each IceMovie::Serialise. TextFileWriteSerialiser
    // drives it (from SharedPlaylists::Serialise). The per-instance body is a separate TU.
    template<class TSerialiser> void Serialise(TSerialiser& lrSerialiser);
    void                       InsertMovieBefore(s32 liDesiredZeroBasedIndex, const IceMovie& lrMovie);
    void                       AddMovie(const IceMovie& lrMovie);
    void                       AddMovie(IceMovie::EIceGroup leGroup, u32 luTake, bool lbShouldFlash,
                                        VehicleRef::EType leVehicleType, u32 luVehicleIndex);
    s32                        GetMovieCount() const;     // body in BrnICEMoviePlayer.cpp
    s32                        GetCapacity() const;
    // DWARF BrnICEMoviePlayer.h:192 / :196, in-class bodies (ARTIST holds no function of the name): the movie the
    // playback order names at liIndex. ICEMoviePlayer::Play reads it twice, once per PlayMovie argument.
    const IceMovie&            GetMovie(s32 liIndex) const { return mMoviePool[mMoviePoolIndicies.GetItem(liIndex)]; }
    IceMovie&                  GetMovie(s32 liIndex)       { return mMoviePool[mMoviePoolIndicies.GetItem(liIndex)]; }
    const char*                DebugGetMovieName(s32 liIndex) const;
    // DWARF BrnICEMoviePlayer.h:212, in-class body (no .cpp dump holds one): ARTIST expands it in
    // DebugMenuSerialiser::Serialise(ICEMoviePlaylist&) (0x8224F218), building the record at
    // 0x50(r1) and copying it (ld / std at 0x8224F314) into the caller's lRemoveData.
    DebugMenuRemoveData        GetRemoveData(s32 liMovie)
    {
        DebugMenuRemoveData lRemoveData;
        lRemoveData.mpThisPlaylist = this;
        lRemoveData.miIndex        = mMoviePoolIndicies.GetItem(liMovie);
        return lRemoveData;
    }
    // Dev-menu actions (DebugCallbackFunction shape): the user data is the remove-data slot /
    // the playlist. Bodies in BrnICEMoviePlayerSerialise.cpp.
    static void                DebugMenuRemoveMovie(void* lpRemoveData);
    static void                DebugMenuNewMovie(void* lpPlaylist);
    // DWARF BrnICEMoviePlayer.h:223, in-class body (no .cpp dump holds one, ARTIST holds no function of the name).
    const CgsContainers::ObjectPool<DebugMenuRemoveData, 20, s32>& GetDebugMenuRemoveDataPool() const
    {
        return mDebugMenuRemoveData;
    }
    void                       SetDebugComponent(DebugComponent* lpDebugComponent);
    s32&                       GetDebugMenuNewMovieIndex();
    const char*                GetDebugName() const;
    void                       SetDebugName(const char* lpcDebugName);

    // +0x000  the live IceMovie storage (20 inline slots + free queue + occupancy).
    CgsContainers::ObjectPool<IceMovie, 20, s32> mMoviePool;
    // +0x380  the playback order: pool indices, count == number of movies in the list.
    CgsContainers::Array<s32, 20>                               mMoviePoolIndicies;
    // +0x3D8  the dev-menu remove-command pool (one slot per movie).
    CgsContainers::ObjectPool<DebugMenuRemoveData, 20, s32> mDebugMenuRemoveData;
    s32                                          miDebugMenuNewMovieIndex;
    s32                                          miDebugSize;
    DebugComponent*                              mpDebugComponent;
    const char*                                  mpDebugName;
};

// ----------------------------------------------------------------------------
// SharedPlaylists -- the five director-owned playlists used across a race (the race
// intro, the post-race sequence, and three pause-camera playlists), each seeded with a
// fixed list of takes at Construct time.
// ----------------------------------------------------------------------------
struct SharedPlaylists
{
    static const u32 KU_NUM_PAUSE_PLAYLISTS = 3;

    void                    Construct();              // body in BrnICEMoviePlayer.cpp
    // X360 visitor: `void Serialise<S>(S&)` -- writes/reads the three pause playlists (each a nested
    // ICEMoviePlaylist::Serialise recursion) plus the current-pause-playlist index, through the
    // camera-tunings serialiser S. Body + explicit instantiations in BrnICEMoviePlayer.cpp.
    template<class TSerialiser> void Serialise(TSerialiser& lrSerialiser);
    const ICEMoviePlaylist& GetRaceIntroPlaylist() const;
    const ICEMoviePlaylist& GetPostRacePlaylist() const;
    const ICEMoviePlaylist& GetPausePlaylist() const;

    ICEMoviePlaylist mRaceIntroPlaylist;                          // +0x0000
    ICEMoviePlaylist mPostRacePlaylist;                           // +0x04E8
    ICEMoviePlaylist maPausePlaylists[KU_NUM_PAUSE_PLAYLISTS];    // +0x09D0
    u32              muCurrentPausePlaylist;                      // +0x1888
};

// ----------------------------------------------------------------------------
// ICEMoviePlayer -- plays a playlist of ICE movies through the director camera. Owns its
// own camera, a playlist, a pointer to the ICE wrapper it drives, two camera-behaviour
// interpolators (blend in / blend out) with their helper indices and parameters, the
// interpolation durations, and the playback/looping/interpolation state flags.
//
// LAYOUT NOTE: mCamera and mPlaylist are embedded BY VALUE; our rebuilt sizes differ
// from the source build, so (as with BrnDirectorICEWrapper.h) members are declared in
// their recorded ORDER and parity is BY NAME, not by reproducing absolute offsets. The
// struct-relative offsets quoted are provenance from the recorded member order.
// ----------------------------------------------------------------------------
struct ICEMoviePlayer
{
    void                Construct();
    bool                Prepare(ICEWrapper* lpICEWrapper);

    // ⭐ HEADER-INLINE ON THE CONSOLE (2026-08-29, pause-greyscale wave). These four have NO
    // out-of-line X360 symbol -- they appear only folded into their callers' bodies
    // (ArbStateCrashNav::Release @0x8224FAA0 reads the +0x830 byte directly; Update
    // @0x8226DC98 reads +0x82E; Loop @0x82251340's own assert reads +0x6A0). That is the
    // signature of an in-class inline accessor, so they are defined here rather than in the
    // .cpp -- which is also what lets a consumer TU call them without the player's TU.
    bool                HasReachedEnd() const { return mbHasReachedEnd; }   // +0x069E
    bool                IsLooping()     const { return mbIsLooping; }       // +0x069F
    bool                IsPlaying()     const { return mbIsPlaying; }       // +0x06A0

    void                Play();
    void                Loop();
    void                CutToInterpolateOut();
    void                Stop();
    void                Update(Camera::BehaviourManager& lrBehaviourManager);
    const Camera::Camera& GetCamera() const;
    void                InterpolateFrom(Camera::BehaviourManager& lrBehaviourManager,
                                        Camera::BehaviourHelperIndex lFromHelper,
                                        f32 lfDuration,
                                        const Camera::BehaviourInterpolate::Parameters* lpParams,
                                        bool lbUpdatesDuringPause);
    // Latch the blend the player performs once the playlist finishes: which helper slot to
    // blend back TO, over what duration, how much it may overlap the last take, with which
    // curve, and whether that blend keeps ticking while the sim is paused.
    //
    // ⭐ X360-ATTESTED AS AN INLINE, from its ONE call site -- ArbStateCrashNav::Prepare
    // @0x82266164..0x8226618C (verified: ArbStateCrashNav::Prepare is the only caller of
    // ICEMoviePlayer::Prepare / Loop / InterpolateFrom in the whole ARTIST image, so this
    // player is reached from nowhere else):
    //     stw  lToHelper, 0x678(player)   ; mToBehaviourHelperIndex
    //     stfs f0,        0x68C(player)   ; mfMaxInterpolateOutOverlapTime
    //     stfs f0,        0x688(player)   ; mfInterpolateOutDuration
    //     stw  lpParams,  0x680(player)   ; mpInterpolateOutParams
    //     stb  1,         0x6A1(player)   ; mbShouldInterpolateOut
    //     stb  1,         0x6A2(player)   ; mbInterpolateOutUpdatesDuringPause
    // ⚠️ FLAG (parameter identity, NOT the stores): that single call site passes 0.5 for BOTH
    // floats, so the binary alone cannot separate `lfDuration` from `lfMaxOverlapTime` -- the
    // pairing below is taken from the two MEMBER names (which are DWARF-derived), not proven
    // by a differing pair of arguments. The member-to-offset mapping IS asm-attested.
    void                WhenFinishedInterpolateTo(Camera::BehaviourHelperIndex lToHelper,
                                                  f32 lfDuration, f32 lfMaxOverlapTime,
                                                  const Camera::BehaviourInterpolate::Parameters* lpParams,
                                                  bool lbUpdatesDuringPause)
    {
        mToBehaviourHelperIndex            = lToHelper;
        mfMaxInterpolateOutOverlapTime     = lfMaxOverlapTime;
        mfInterpolateOutDuration           = lfDuration;
        mpInterpolateOutParams             = lpParams;
        mbShouldInterpolateOut             = true;
        mbInterpolateOutUpdatesDuringPause = lbUpdatesDuringPause;
    }

    ICEMoviePlaylist&   GetPlaylist() { return mPlaylist; }

    // Take a copy of a shared playlist. X360-inline at the same one call site: a straight
    // `memcpy(player + 0x160, lrPlaylist, 0x4E8)` -- i.e. the compiler-generated copy-assign
    // of the whole 1256-byte ICEMoviePlaylist, which is what a by-value member assignment
    // emits. Expressed as the assignment, not as a byte copy.
    void                SetPlaylist(const ICEMoviePlaylist& lrPlaylist) { mPlaylist = lrPlaylist; }
    void                SetTargetRaceCar(EActiveRaceCarIndex leRaceCar, VehicleRef::EType leRefType);
    EActiveRaceCarIndex GetTargetRaceCar();

public:
    // +0x0000  the camera this player drives (the active take's framing).
    Camera::Camera   mCamera;
    // +0x0160  the playlist of movies being played.
    ICEMoviePlaylist mPlaylist;
    // +0x0648  the director-side ICE owner driven for playback (NULL until Prepare).
    ICEWrapper*      mpICEWrapper;

    // +0x064C / +0x0660  the in/out camera interpolators (blend into a take / blend out).
    Camera::BehaviourHandle<Camera::BehaviourInterpolate> mInInterpolator;
    Camera::BehaviourHandle<Camera::BehaviourInterpolate> mOutInterpolator;

    // +0x0674 / +0x0678  the helper-table slots the interpolators read from / write to.
    Camera::BehaviourHelperIndex mFromBehaviourHelperIndex;
    Camera::BehaviourHelperIndex mToBehaviourHelperIndex;

    // +0x067C / +0x0680  per-take interpolation parameters (curve/easing) for in / out.
    const Camera::BehaviourInterpolate::Parameters* mpInterpolateInParams;
    const Camera::BehaviourInterpolate::Parameters* mpInterpolateOutParams;

    // +0x0684 / +0x0688 / +0x068C  interpolation timings (seconds).
    f32 mfInterpolateInDuration;
    f32 mfInterpolateOutDuration;
    f32 mfMaxInterpolateOutOverlapTime;

    // +0x0690  index of the movie currently playing within the playlist.
    s32 miCurrentMovie;

    // +0x0694 / +0x0698  which active race car / vehicle ref the takes anchor to.
    EActiveRaceCarIndex meTargetRaceCar;
    VehicleRef::EType   meTargetVehicleRefType;

    // +0x069C .. +0x06A3  playback / interpolation state flags.
    bool mbInterpolateIn;                    // +0x069C  blending into a take this frame
    bool mbInterpolateOutNow;                // +0x069D  blend-out requested now
    bool mbHasReachedEnd;                    // +0x069E  playlist finished (non-looping)
    bool mbIsLooping;                        // +0x069F  loop the playlist
    bool mbIsPlaying;                        // +0x06A0  playback is active
    bool mbShouldInterpolateOut;             // +0x06A1  interpolate out at the end
    bool mbInterpolateOutUpdatesDuringPause; // +0x06A2  out-interp ticks while paused
    bool mbFirstFrameOfPlaying;              // +0x06A3  next Update is the first play frame
};

} // namespace BrnDirector

namespace CgsContainers
{
    // The playlist's constructors (inlined at 0x827E4B44 and all through 0x827E2D18) store only the play order's unset
    // length: neither pool fills its free queue before ICEMoviePlaylist::Construct 0x8223BE20.
    template <> inline ObjectPool<BrnDirector::IceMovie, 20, s32>::ObjectPool() {}
    template <> inline ObjectPool<BrnDirector::ICEMoviePlaylist::DebugMenuRemoveData, 20, s32>::ObjectPool() {}
}

#ifndef CGS_ARTIST_BRNICEMOVIEPLAYER_H_FILE
#define CGS_ARTIST_BRNICEMOVIEPLAYER_H_FILE "..\\..\\..\\GameSource\\Director/Utils/BrnICEMoviePlayer.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnDirector {
inline const ICEMoviePlaylist&
SharedPlaylists::GetPausePlaylist() const
{
    CGS_ASSERT_AT(muCurrentPausePlaylist < KU_NUM_PAUSE_PLAYLISTS,
        "muCurrentPausePlaylist < KI_NUM_PAUSE_PLAYLISTS",
            CGS_ARTIST_BRNICEMOVIEPLAYER_H_FILE, 629 /* ARTIST 0x821F5A20 */);

    return maPausePlaylists[muCurrentPausePlaylist];
}

inline const Camera::Camera& ICEMoviePlayer::GetCamera() const
{
    CGS_ASSERT_AT(mbIsPlaying,
        "mbIsPlaying",
            CGS_ARTIST_BRNICEMOVIEPLAYER_H_FILE, 434 /* ARTIST 0x821F59C8 */);

    return mCamera;
}

inline void ICEMoviePlayer::InterpolateFrom(Camera::BehaviourManager& lBehaviourController,
                                     Camera::BehaviourHelperIndex lFromBehaviourHelperIndex,
                                     f32 lfDuration,
                                     const Camera::BehaviourInterpolate::Parameters* lpInterpolateParams,
                                     bool lbUpdateDuringPause)
{
    CGS_ASSERT_AT(!mbIsPlaying, "Asking to interpolate while already playing", CGS_ARTIST_BRNICEMOVIEPLAYER_H_FILE, 448);
    CGS_ASSERT_AT(!mbInterpolateIn, "Already interpolating in", CGS_ARTIST_BRNICEMOVIEPLAYER_H_FILE, 449);

    mFromBehaviourHelperIndex = lFromBehaviourHelperIndex;
    mfInterpolateInDuration   = lfDuration;
    mpInterpolateInParams     = lpInterpolateParams;

    lBehaviourController.NewBehaviourInterpolate(mInInterpolator, 0, 0, 1);
    lBehaviourController.SetBehaviourUpdatesDuringPause(mInInterpolator, lbUpdateDuringPause);

    mInInterpolator.Get()->SetInterpolationMode(lbUpdateDuringPause ? 2 : 0);
    mInInterpolator.Get()->SetParameters(mpInterpolateInParams);
    mInInterpolator.Get()->SetupDuration(mfInterpolateInDuration);
    // ARTIST 0x82263C8C reads the helper index at +0x678 (mToBehaviourHelperIndex) here, while 0x82263ACC stored
    // the parameter at +0x674 (mFromBehaviourHelperIndex): the console's own pairing, kept as measured.
    mInInterpolator.Get()->GetCameraAForSetup().Setup(mToBehaviourHelperIndex, &lBehaviourController);
    mInInterpolator.Get()->GetCameraBForSetup().Setup(mpICEWrapper);
    mInInterpolator.Get()->Setup();

    mbInterpolateIn = true;
}
}

#endif // GAMESOURCE_DIRECTOR_UTILS_BRN_ICE_MOVIE_PLAYER_H
