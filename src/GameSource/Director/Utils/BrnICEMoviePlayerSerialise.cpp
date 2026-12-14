// ============================================================================
// GameSource/Director/Utils/BrnICEMoviePlayerSerialise.cpp
//
// The serialisation + dev-menu half of BrnICEMoviePlayer.cpp: IceMovie::Serialise<S>,
// ICEMoviePlaylist::Serialise<S>, SharedPlaylists::Serialise<S> (one body each, with their
// explicit instantiation sets), the playlist's dev-menu callbacks and accessors, and the
// debug-menu serialiser's playlist overload, DebugMenuSerialiser::Serialise(ICEMoviePlaylist&).
// ============================================================================

#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameSource/Director/Camera/Utils/BrnTextFileWriteSerialiser.h"  // Camera::TextFileWriteSerialiser
#include "GameSource/Director/Camera/Utils/BrnTextFileReadSerialiser.h"   // Camera::TextFileReadSerialiser
#include "GameSource/Director/Camera/Behaviours/BrnDebugMenuSerialiser.h" // Camera::DebugMenuSerialiser

namespace BrnDirector
{

// ----------------------------------------------------------------------------
// BrnDirector::IceMovie::Serialise<S> -- the ONE per-movie field-walk visitor body.
//   <TextFileReadSerialiser>
//   <TextFileWriteSerialiser>
//   <DebugMenuSerialiser> (implicit; the playlist's debug-menu walk recurses into it)
//
// Recursed into from ICEMoviePlaylist::Serialise (via S's nested-block Serialise<IceMovie>)
// to (de)serialise one movie entry. A movie saved/loaded through the text passes is always a
// GROUP/TAKE reference anchored to the player car, so the body first forces meRefType ==
// E_REF_TYPE_GROUP_TAKE (asm: *this = 1) and meVehicleType == E_PLAYER_CAR (asm: *(this+0x1C)
// = 0), then walks the four editable fields as named scalar leaves through S:
//   "Group"         -> meGroup        (+0x10, the ICE-group enum word)
//   "Take"          -> muTakeIndex    (+0x14)
//   "Vehicle Index" -> muVehicleIndex (+0x20)
//   "Play Flash"    -> mbPlayFlash    (+0x24, the byte flag)
//
// The body is uniform across S; only S's inlined leaf helpers differ:
//   - Write: each leaf is FormatName + fprintf "%s : %d\n" of the field, guarded by
//     `if (mpFile)` (the four `if (*(a2+4))` checks -- mpFile is TextFileWriteSerialiser +0x04).
//   - Read : each leaf is fscanf "%s : %d\n" into the field, guarded by `if (mpFile)`
//     (the four `if (*a2)` checks -- mpFile is TextFileReadSerialiser +0x00). The read of the
//     "Play Flash" line parses an int then stores (value != 0), which the asm renders as the
//     cntlzw/extrwi/xori "!= 0" idiom -- exactly the bool& overload's `store (v != 0)`.
//
// meGroup is the signed EIceGroup enum (its storage IS the 4-byte word the asm reads/writes with
// "%d"); it is handed to S's s32 scalar overload through an aliasing reference so the exact same
// four bytes are read/written, without a separate enum overload (parity, not a value change).
// ----------------------------------------------------------------------------
template<class TSerialiser>
void IceMovie::Serialise(TSerialiser& lrSerialiser)
{
    // A text-serialised movie is always a group/take reference on the player car.
    meRefType     = E_REF_TYPE_GROUP_TAKE;   // *this      = 1
    meVehicleType = VehicleRef::E_PLAYER_CAR; // *(this+0x1C) = 0

    lrSerialiser.Serialise("Group", reinterpret_cast<s32&>(meGroup));
    lrSerialiser.Serialise("Take", muTakeIndex);
    lrSerialiser.Serialise("Vehicle Index", muVehicleIndex);
    lrSerialiser.Serialise("Play Flash", mbPlayFlash);
}

template void IceMovie::Serialise<Camera::TextFileWriteSerialiser>(Camera::TextFileWriteSerialiser&);
template void IceMovie::Serialise<Camera::TextFileReadSerialiser>(Camera::TextFileReadSerialiser&);

// ----------------------------------------------------------------------------
// The playlist's dev-menu accessors.
// ----------------------------------------------------------------------------
const char* ICEMoviePlaylist::DebugGetMovieName(s32 liMovie) const
{
    if (mMoviePoolIndicies[liMovie] > KI_CAPACITY)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "mMoviePoolIndicies[liMovie] <= 20",
            CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\Director/Utils/BrnICEMoviePlayer.cpp",
            289));
        CgsDev::Assert::EndAssert();
    }
    static const char laacMovieNames[KI_CAPACITY][10] = {
        "Movie1",  "Movie2",  "Movie3",  "Movie4",  "Movie5",  "Movie6",  "Movie7",
        "Movie8",  "Movie9",  "Movie10", "Movie11", "Movie12", "Movie13", "Movie14",
        "Movie15", "Movie16", "Movie17", "Movie18", "Movie19", "Movie20",
    };
    return laacMovieNames[liMovie];
}

void ICEMoviePlaylist::SetDebugComponent(DebugComponent* lpDebugComponent)
{
    mpDebugComponent = lpDebugComponent;
    if (mpDebugComponent == NULL)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "mpDebugComponent != NULL",
            CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\Director/Utils/BrnICEMoviePlayer.h",
            563));
        CgsDev::Assert::EndAssert();
    }
}

void ICEMoviePlaylist::SetDebugName(const char* lpcDebugName)
{
    mpDebugName = lpcDebugName;
}

s32& ICEMoviePlaylist::GetDebugMenuNewMovieIndex()
{
    return miDebugMenuNewMovieIndex;
}

// ----------------------------------------------------------------------------
// BrnDirector::ICEMoviePlaylist::DebugMenuNewMovie / DebugMenuRemoveMovie -- the dev-menu
// actions. Each strips the playlist's menu entries, edits the movie list, then rebuilds the
// entries for the new layout. DebugMenuNewMovie's user data is the playlist; DebugMenuRemoveMovie's
// is the movie's slot in the remove-data pool.
// ----------------------------------------------------------------------------
void ICEMoviePlaylist::DebugMenuNewMovie(void* lpPlaylist)
{
    // DWARF BrnICEMoviePlayer.cpp:347 / :350 / :355: lpThisPlaylist, ONE lDebugMenuSerialiser (Construct
    // is called twice on it, ARTIST reuses its stack slot at +0x80), lIceMovie.
    ICEMoviePlaylist* lpThisPlaylist = static_cast<ICEMoviePlaylist*>(lpPlaylist);

    Camera::DebugMenuSerialiser lDebugMenuSerialiser;
    lDebugMenuSerialiser.Construct(lpThisPlaylist->mpDebugComponent, Camera::DebugMenuSerialiser::E_MODE_REMOVE_FROM_MENU);
    lDebugMenuSerialiser.Serialise(lpThisPlaylist->mpDebugName, *lpThisPlaylist);

    IceMovie lIceMovie;
    lIceMovie.Construct();
    lIceMovie.SetMovie(IceMovie::E_ICE_GROUP_GENERIC_ALL, 31u);
    lIceMovie.SetVehicle(VehicleRef::E_RACE_CAR, 0u);
    lpThisPlaylist->InsertMovieBefore(lpThisPlaylist->miDebugMenuNewMovieIndex - 1, lIceMovie);

    lDebugMenuSerialiser.Construct(lpThisPlaylist->mpDebugComponent, Camera::DebugMenuSerialiser::E_MODE_ADD_TO_MENU);
    lDebugMenuSerialiser.Serialise(lpThisPlaylist->mpDebugName, *lpThisPlaylist);
}

void ICEMoviePlaylist::DebugMenuRemoveMovie(void* lpData)
{
    // DWARF BrnICEMoviePlayer.cpp:318 / :321: lpRemoveData and ONE lDebugMenuSerialiser (Construct is
    // called twice on it; ARTIST reuses its stack slot at +0x50). No playlist local: ARTIST re-reads
    // lpRemoveData->mpThisPlaylist (lwz 0(r31)) at every use (0x8223BEB0..0x8223BFA0).
    DebugMenuRemoveData* lpRemoveData = static_cast<DebugMenuRemoveData*>(lpData);

    Camera::DebugMenuSerialiser lDebugMenuSerialiser;
    lDebugMenuSerialiser.Construct(lpRemoveData->mpThisPlaylist->mpDebugComponent,
                                   Camera::DebugMenuSerialiser::E_MODE_REMOVE_FROM_MENU);
    lDebugMenuSerialiser.Serialise(lpRemoveData->mpThisPlaylist->mpDebugName, *lpRemoveData->mpThisPlaylist);

    lpRemoveData->mpThisPlaylist->mMoviePool.FreeObject(lpRemoveData->miIndex);
    lpRemoveData->mpThisPlaylist->mMoviePoolIndicies.EraseInstancesOf(lpRemoveData->miIndex);
    lpRemoveData->mpThisPlaylist->mDebugMenuRemoveData.FreeObject(
        lpRemoveData->mpThisPlaylist->mDebugMenuRemoveData.FindObject(*lpRemoveData));

    if (lpRemoveData->mpThisPlaylist->miDebugMenuNewMovieIndex > lpRemoveData->mpThisPlaylist->GetMovieCount() + 1)
    {
        lpRemoveData->mpThisPlaylist->miDebugMenuNewMovieIndex = lpRemoveData->mpThisPlaylist->GetMovieCount() + 1;
    }

    lDebugMenuSerialiser.Construct(lpRemoveData->mpThisPlaylist->mpDebugComponent,
                                   Camera::DebugMenuSerialiser::E_MODE_ADD_TO_MENU);
    lDebugMenuSerialiser.Serialise(lpRemoveData->mpThisPlaylist->mpDebugName, *lpRemoveData->mpThisPlaylist);
}

// ----------------------------------------------------------------------------
// BrnDirector::ICEMoviePlaylist::Serialise<S> -- the ONE playlist movie-list visitor body.
//   <DebugMenuSerialiser>
//   <TextFileWriteSerialiser>
//   <TextFileReadSerialiser>
//
// Serialise the live movie count through the throwaway "Ignore this" scratch member
// (miDebugSize), resize the list to match (Construct() to reset when the incoming count is
// smaller; InsertMovieBefore() a fresh default IceMovie when it is larger), then hand each
// movie to the serialiser as a nested "MovieN" block. The default grow-movie is the console's
// partial inline init: refType INVALID, startPos 0, vehicleType E_PLAYER_CAR(0), flash true;
// its other fields are left as the console leaves them.
// ----------------------------------------------------------------------------
template<class TSerialiser>
void ICEMoviePlaylist::Serialise(TSerialiser& lrSerialiser)
{
    miDebugSize = GetMovieCount();
    lrSerialiser.Serialise("Ignore this", miDebugSize);

    if (miDebugSize < GetMovieCount())
    {
        Construct();
    }

    for (s32 liMovie = 0; liMovie < miDebugSize; ++liMovie)
    {
        if (GetMovieCount() <= liMovie)
        {
            IceMovie lNewMovie;
            lNewMovie.meRefType         = IceMovie::E_REF_TYPE_INVALID;
            lNewMovie.mfStartPosition01 = 0.0f;
            lNewMovie.meVehicleType     = VehicleRef::E_PLAYER_CAR;
            lNewMovie.mbPlayFlash       = true;
            InsertMovieBefore(GetMovieCount(), lNewMovie);
        }

        IceMovie& lrMovie = mMoviePool[mMoviePoolIndicies.GetItem(liMovie)];
        lrSerialiser.Serialise(DebugGetMovieName(liMovie), lrMovie);
    }
}

template void ICEMoviePlaylist::Serialise<Camera::DebugMenuSerialiser>(Camera::DebugMenuSerialiser&);
template void ICEMoviePlaylist::Serialise<Camera::TextFileWriteSerialiser>(Camera::TextFileWriteSerialiser&);
template void ICEMoviePlaylist::Serialise<Camera::TextFileReadSerialiser>(Camera::TextFileReadSerialiser&);

// ----------------------------------------------------------------------------
// BrnDirector::SharedPlaylists::Serialise<S> -- the ONE shared-playlists field-walk visitor body.
//
// Serialises only the three pause-camera playlists and the current-pause-playlist index (the race
// intro / post-race playlists are NOT part of the debug save). Each pause playlist goes to the
// serialiser as a nested block (the debug-menu serialiser's own ICEMoviePlaylist overload for
// the menu pass), then the current-playlist index as a scalar u32.
// ----------------------------------------------------------------------------
template<class TSerialiser>
void SharedPlaylists::Serialise(TSerialiser& lrSerialiser)
{
    lrSerialiser.Serialise("Playlists/Pause playlist 0", maPausePlaylists[0]);
    lrSerialiser.Serialise("Playlists/Pause playlist 1", maPausePlaylists[1]);
    lrSerialiser.Serialise("Playlists/Pause playlist 2", maPausePlaylists[2]);
    lrSerialiser.Serialise("Playlists/Current playlist", muCurrentPausePlaylist);
}

template void SharedPlaylists::Serialise<Camera::TextFileWriteSerialiser>(Camera::TextFileWriteSerialiser&);
template void SharedPlaylists::Serialise<Camera::TextFileReadSerialiser>(Camera::TextFileReadSerialiser&);
template void SharedPlaylists::Serialise<Camera::DebugMenuSerialiser>(Camera::DebugMenuSerialiser&);

namespace Camera
{

// ----------------------------------------------------------------------------
// DebugMenuSerialiser::Serialise(ICEMoviePlaylist&) -- the playlist's menu section: bind the
// playlist to this menu, walk its movies' fields, then one "Remove Movie" action per movie, a
// "New Movie" action while the list has room, and the "New Movie Index" variable (range 1 to
// one past the movie count).
// ----------------------------------------------------------------------------
void DebugMenuSerialiser::Serialise(const char* lpcName, ICEMoviePlaylist& lInOut)
{
    // DWARF Serialisation.h:416 / :420 lists liLoop and lRemoveData only (parameter name lInOut).
    // The pool is reached through the const accessor GetDebugMenuRemoveDataPool (the member is private
    // and DWARF declares it const at BrnICEMoviePlayer.h:223): ARTIST calls the const operator[]
    // (0x82213400, asserts at ObjectPool lines 228 / 229), so the user data handed to the `void*`
    // ProcessFunction parameter is the const object's address with its constness cast away.
    AddToPath(lpcName);
    lInOut.SetDebugName(lpcName);
    lInOut.SetDebugComponent(mpDebugComponent);
    lInOut.Serialise(*this);

    for (s32 liLoop = 0; liLoop < lInOut.GetMovieCount(); ++liLoop)
    {
        ICEMoviePlaylist::DebugMenuRemoveData lRemoveData;
        lRemoveData = lInOut.GetRemoveData(liLoop);
        AddToPath(lInOut.DebugGetMovieName(liLoop));
        ProcessFunction(&ICEMoviePlaylist::DebugMenuRemoveMovie,
                        // const_cast: GetDebugMenuRemoveDataPool returns a const pool (DWARF
                        // BrnICEMoviePlayer.h:223) and ProcessFunction takes `void*` (Serialisation.h:293);
                        // ARTIST 0x8224F368 calls the const operator[] 0x82213400.
                        const_cast<ICEMoviePlaylist::DebugMenuRemoveData*>(
                            &lInOut.GetDebugMenuRemoveDataPool()[lInOut.GetDebugMenuRemoveDataPool().FindObject(lRemoveData)]),
                        "Remove Movie");
        RemoveFromPath(lInOut.DebugGetMovieName(liLoop));
    }

    if (lInOut.GetMovieCount() < ICEMoviePlaylist::KI_CAPACITY)
    {
        ProcessFunction(&ICEMoviePlaylist::DebugMenuNewMovie, &lInOut, "New Movie");
    }

    Serialise("New Movie Index", lInOut.GetDebugMenuNewMovieIndex());
    mpDebugComponent->SetRange(&lInOut.GetDebugMenuNewMovieIndex(), 1, lInOut.GetMovieCount() + 1);

    RemoveFromPath(lpcName);
}

} // namespace Camera
} // namespace BrnDirector
