#ifndef BRN_GUI_MOVIE_MANAGER_H
#define BRN_GUI_MOVIE_MANAGER_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/types.h"
#include "GameShared/GameClasses/Graphics/MoviePlayer/CgsMoviePlayer.h"      // CgsGraphics::MoviePlayer, Im2dRenderBuffer
#include "GameShared/GameClasses/Graphics/Resources/CgsVideoDataResource.h"  // CgsResource::VideoDataResource
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"           // CgsResource::ResourcePtr
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"          // CgsResource::Pool (holds VIDEOLIST.BUNDLE)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"            // CgsResource::ID (VideoDefinition::mVideoResourceId)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"                  // CgsSound::Playback::Name (VideoDefinition::mSoundStreamName)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"             // CgsModule::Event, VariableEventQueue
#include "GameSource/Gui/BrnGuiMovieAllocator.h"
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h" // original reply receiver
#include "GameShared/GameClasses/Language/CgsSku.h" // original CgsLanguage::ELanguage

// BrnGui::MovieManager -- the GUI-side movie controller, reconstructed from the X360 ARTIST build:
//   Construct        0x824F9598   Prepare       0x82514780   Update    0x82507A98
//   RecvEvent        0x824F9688   QueueNextMovie 0x824FF898   ctor      0x827DEFF0
// Faithful state machine (EMovieManagerState) + members; the boot/attract videos are driven through it by
// the GUI HUD-flow states (BrnGui::BootVideos/BootLegal/BootAttract), and the data comes from
// VIDEOS\VIDEOLIST.BUNDLE.
//
// Native IO remains asynchronous through the scheduler-supplied GameData buffers.
namespace BrnResource { namespace GameDataIO { struct InputBuffer; struct OutputBuffer; } }
namespace BrnResource { namespace GameDataIO { struct SwapOutCollisionWorldResponse; } }

namespace BrnGui
{
    class GuiEventPlayVideo;
    class GuiEventStopVideo;
    class MovieManager
    {
    public:
        // One queued/playing video request (DecFIGS BrnGui::MovieManager::VideoDefinition).
        struct VideoDefinition
        {
            // ⭐ LAYOUT CORRECTED 2026-08-16 (boot audit F-P8b-6), read store-for-store off
            // VideoDefinition::Prepare @0x82472990:
            //     std  ID::HashString("")   , 0x10(this)   <- ONE 8-byte id, not two u32s
            //     stw  [dword_830082A8]     , 0x18(this)   <- the SOUND-NAME default
            //     stw  0, 0x1C(this) ; stw 0, 0x20(this)   <- the TWO crossfades
            //     stb  0, 0x24/0x25/0x26(this)
            //     stvx {CC0,CC0,C98,C98}    , 0x00(this)   <- the rectangle
            // The previous decode split the 64-bit id into {id, soundName} at +0x10/+0x14
            // and then slid every later field back one slot: what it called
            // miCrossfadeInFrames was the sound name, miCrossfadeOutFrames was the first
            // crossfade, and "muField20" was the second. Harmless while nothing wrote a
            // sound name; not harmless since the producers started (F-P8b-5).
            rw::math::vpu::Vector4 mv4Rectangle;   // +0x00 (left/top/right/bottom)
            // DWARF BrnGuiMovieManager.h:173 / :174 type these as the classes ID and Name, not integers: Name has a
            // user copy constructor, so the implicit VideoDefinition copy is member-wise (vector, id, name, ...) as
            // ARTIST's OutputGuiEvent<GuiEventPlayVideo / StopVideo> 0x82476C68 / 0x82476CF8 copy it, not one block copy.
            CgsResource::ID mVideoResourceId;     // +0x10 VideoDataResource id, 64-bit (0 = none)
            CgsSound::Playback::Name mSoundStreamName;   // +0x18 CgsSound::Playback::Name::MakeHash of the video name
            s32  miCrossfadeInFrames;             // +0x1C
            s32  miCrossfadeOutFrames;            // +0x20
            bool mbPreload;                       // +0x24
            bool mbKeepMemoryWhenFinished;        // +0x25
            bool mbDisableCustomSoundtracks;      // +0x26

            void Construct();
            void Prepare();                       // X360 VideoDefinition::Prepare = reset to defaults
            // DWARF BrnGuiMovieManager.h:161: the eight-argument overload, header-inline (ARTIST has no out-of-line
            // copy; Copy 0x824EAFD8 loads all eight values first and stores them in this body's order).
            void Prepare(CgsResource::ID lVideoResourceId, CgsSound::Playback::Name lSoundStreamName, bool lbPreload,
                bool lbKeepMemoryWhenFinished, bool lbDisableCustomSoundtracks, rw::math::vpu::Vector4 lv4Rectangle,
                s32 liCrossfadeInFrames, s32 liCrossfadeOutFrames)
            {
                mVideoResourceId = lVideoResourceId;
                mSoundStreamName = lSoundStreamName;
                mv4Rectangle = lv4Rectangle;
                miCrossfadeOutFrames = liCrossfadeOutFrames;
                miCrossfadeInFrames = liCrossfadeInFrames;
                mbDisableCustomSoundtracks = lbDisableCustomSoundtracks;
                mbKeepMemoryWhenFinished = lbKeepMemoryWhenFinished;
                mbPreload = lbPreload;
            }
            void Release();
            void Copy(const VideoDefinition* lpOther);
        };

        // The 19 manager states (DecFIGS EMovieManagerState; values authoritative).
        enum EMovieManagerState
        {
            E_MOVIEMANAGERSTATE_DESTRUCTED = 0,
            E_MOVIEMANAGERSTATE_CONSTRUCTED = 1,
            E_MOVIEMANAGERSTATE_PREPARING_LOADING_BUNDLE = 2,
            E_MOVIEMANAGERSTATE_PREPARED = 3,
            E_MOVIEMANAGERSTATE_STOP_MOVIE = 4,
            E_MOVIEMANAGERSTATE_REQUESTING_AUDIO = 5,
            E_MOVIEMANAGERSTATE_WAITING_FOR_AUDIO = 6,
            E_MOVIEMANAGERSTATE_PLAYING_MOVIE = 7,
            E_MOVIEMANAGERSTATE_RELEASING_MOVIE_PLAYER = 8,
            E_MOVIEMANAGERSTATE_DELAYING_RETURN_OF_MEMORY = 9,
            E_MOVIEMANAGERSTATE_DELAYING_VALIDATE = 10,
            E_MOVIEMANAGERSTATE_RETURNING_MEMORY = 11,
            E_MOVIEMANAGERSTATE_REPORTING_FINISHED = 12,
            E_MOVIEMANAGERSTATE_IDLE = 13,
            E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE = 14,
            E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE = 15,
            E_MOVIEMANAGERSTATE_WAITING_FOR_MEMORY = 16,
            E_MOVIEMANAGERSTATE_PREPARING_MOVIE_PLAYER = 17,
            E_MOVIEMANAGERSTATE_RELEASED = 18,
            E_MOVIEMANAGERSTATE_COUNT = 19,
        };

        // Collision-world / car-pool memory states (DecFIGS; the movie reclaims their memory while it plays).
        enum ECollisionWorldState
        {
            E_COLLISIONWORLDSTATE_VALID = 0, E_COLLISIONWORLDSTATE_INVALIDATE = 1, E_COLLISIONWORLDSTATE_INVALIDATING = 2,
            E_COLLISIONWORLDSTATE_INVALID = 3, E_COLLISIONWORLDSTATE_VALIDATE = 4, E_COLLISIONWORLDSTATE_VALIDATING = 5,
        };
        enum ECarPoolState
        {
            E_CARPOOLSTATE_VALID = 0, E_CARPOOLSTATE_INVALIDATE = 1, E_CARPOOLSTATE_INVALIDATING = 2,
            E_CARPOOLSTATE_INVALID = 3, E_CARPOOLSTATE_VALIDATE = 4, E_CARPOOLSTATE_VALIDATING = 5,
        };

        // KI_VIDEO_DATA_RESOURCE_EVENT_ID (DWARF + ARTIST Update assert 0x1AFFEED).
        enum { KI_VIDEO_DATA_RESOURCE_EVENT_ID = 28311277 };

        // No constructor is declared: DWARF gives MovieManager() no line of its own (implicit). ARTIST 0x827DEFF0 runs the
        // member constructors only; Construct() sets the state machine.
        void Construct();
        // ARTIST82514780; receiver queue owns the asynchronous completion.
        bool Prepare(BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
            const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutput,
            CgsLanguage::ELanguage leLanguage);
        bool Release();
        void Destruct();

        void Update();
        void Render(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer);
        void RecvEvent(const CgsModule::Event* lpEvent, s32 liEventId);

        u64  GetPlayingMovie() const { return mPlayingMovie.mVideoResourceId.GetHash(); }
        u64  GetQueuedMovie() const  { return mQueuedMovie.mVideoResourceId.GetHash(); }
        bool IsMovieQueued() const   { return mQueuedMovie.mVideoResourceId.GetHash() != 0; }
        // ARTIST @0x824F7808: the GuiModule polls this (PreWorldUpdate) while the manager is in
        // REQUESTING_MOVIEDATARESOURCE -- it advances the state to WAITING_FOR_MOVIEDATARESOURCE and
        // returns the queued video's resource ID (else a default-name hash). NON-const (mutates state).
        CgsResource::ID PendingVideoDataResourceRequest();
        EMovieManagerState GetState() const { return meState; }
        // The two arms BrnGui::GuiModule::Update @0x82527A58 drives by hand (the manager
        // is a plain member there, `*(gm + 301604)` is meState and `gm + 304976` this
        // definition): REQUESTING_AUDIO(5) -> WAITING_FOR_AUDIO(6) with the video's
        // sound-stream post, and REPORTING_FINISHED(12) -> IDLE(13) with the stop post +
        // event 510 carrying the finished definition.
        void SetState(EMovieManagerState leState) { meState = leState; }
        const VideoDefinition& GetPlayingMovieDefinition() const { return mPlayingMovie; }

        // DWARF h:228 / h:234 (header-inline, ARTIST 0x8252A168..0x8252A198 and 0x8252A20C..0x8252A234 inside
        // GuiModule::Update): each hands out the playing definition once and moves the manager on.
        bool HasFinishedPlayingVideo(VideoDefinition* lpMovieDefinitionOut)
        {
            if (meState == E_MOVIEMANAGERSTATE_REPORTING_FINISHED)
            {
                lpMovieDefinitionOut->Copy(&mPlayingMovie);
                meState = E_MOVIEMANAGERSTATE_IDLE;
                return true;
            }
            return false;
        }
        bool IsRequestingSound(VideoDefinition* lpMovieDefinitionOut)
        {
            if (meState == E_MOVIEMANAGERSTATE_REQUESTING_AUDIO)
            {
                lpMovieDefinitionOut->Copy(&mPlayingMovie);
                meState = E_MOVIEMANAGERSTATE_WAITING_FOR_AUDIO;
                return true;
            }
            return false;
        }

        // ARTIST @0x824EAF78: the GUI's car-pool-validation flow (BrnGui::GuiModule::UpdateCarPoolValidation)
        // hands the manager the re-validated car-pool resource + its descriptor and flips meCarPoolState to
        // VALID (true) or INVALID (false). Stashed for the memory-reclaim path.
        void SetCarPoolValid(bool lbValid, const CgsResource::SmallResource& lrResource,
                             const CgsResource::Entry::ResourceDescriptor& lrDescriptor);

        // Original request-to-in-progress handshakes in ARTIST82519578/82514228.
        bool PendingCollisionWorldInvalidate()
        {
            if (meCollisionWorldState != E_COLLISIONWORLDSTATE_INVALIDATE) return false;
            meCollisionWorldState = E_COLLISIONWORLDSTATE_INVALIDATING;
            return true;
        }
        bool PendingCollisionWorldValidate()
        {
            if (meCollisionWorldState != E_COLLISIONWORLDSTATE_VALIDATE) return false;
            meCollisionWorldState = E_COLLISIONWORLDSTATE_VALIDATING;
            return true;
        }
        void SetCollisionWorldValid(bool lbValid)
        {
            // Two assignments (PS3 lines h:727 and h:731).
            if (lbValid)
            {
                meCollisionWorldState = E_COLLISIONWORLDSTATE_VALID;
            }
            else
            {
                meCollisionWorldState = E_COLLISIONWORLDSTATE_INVALID;
            }
        }
        bool PendingCarPoolInvalidate()
        {
            if (meCarPoolState != E_CARPOOLSTATE_INVALIDATE) return false;
            meCarPoolState = E_CARPOOLSTATE_INVALIDATING;
            return true;
        }
        bool PendingCarPoolValidate()
        {
            if (meCarPoolState != E_CARPOOLSTATE_VALIDATE) return false;
            meCarPoolState = E_CARPOOLSTATE_VALIDATING;
            return true;
        }
        void FreeCollisionPoolMemory(const BrnResource::GameDataIO::SwapOutCollisionWorldResponse* lpResponse);

        // The manager parks in REPORTING_FINISHED (12) when a video ends -- Update keeps it there (X360
        // Update case 12 self-loops). The GUI flow that owns the manager acknowledges the finish (sends the
        // boot state its videoFinished) and returns the manager to IDLE so the next queued video can play.
        // [bridge] BrnGui::GuiModule::UpdateBootVideoFlow performs that GUI-side reset here.
        bool HasFinishedReporting() const { return meState == E_MOVIEMANAGERSTATE_REPORTING_FINISHED; }
        void AcknowledgeFinishedAndReturnToIdle() { if (HasFinishedReporting()) meState = E_MOVIEMANAGERSTATE_IDLE; }

        // A video frame is presenting (the PLAYING state). The renderer's loading-screen
        // mirror keys on it: the console layers the fullscreen video OVER the loading
        // screen apt, while the PC presentation stand-in draws the loading screen LAST --
        // so it hides the loading screen while a video plays (else the boot logos play
        // audio-only behind the loading screen).
        bool IsPlayingMovie() const { return meState == E_MOVIEMANAGERSTATE_PLAYING_MOVIE; }

        // The whole video presentation CYCLE is active: playing, acquiring the next
        // queued video (audio/data/memory/player prep), tearing the last one down, or a
        // video is queued. The renderer's loading-screen mirror keys on this so the
        // screen does not flash back in during the between-logos gap (the console shows
        // black between the boot videos, not the loading screen).
        bool IsMoviePresentationActive() const
        {
            if (IsMovieQueued())
                return true;
            switch (meState)
            {
                case E_MOVIEMANAGERSTATE_STOP_MOVIE:
                case E_MOVIEMANAGERSTATE_REQUESTING_AUDIO:
                case E_MOVIEMANAGERSTATE_WAITING_FOR_AUDIO:
                case E_MOVIEMANAGERSTATE_PLAYING_MOVIE:
                case E_MOVIEMANAGERSTATE_RELEASING_MOVIE_PLAYER:
                case E_MOVIEMANAGERSTATE_DELAYING_RETURN_OF_MEMORY:
                case E_MOVIEMANAGERSTATE_DELAYING_VALIDATE:
                case E_MOVIEMANAGERSTATE_RETURNING_MEMORY:
                case E_MOVIEMANAGERSTATE_REPORTING_FINISHED:
                case E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE:
                case E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE:
                case E_MOVIEMANAGERSTATE_WAITING_FOR_MEMORY:
                case E_MOVIEMANAGERSTATE_PREPARING_MOVIE_PLAYER:
                    return true;
                default:
                    return false;
            }
        }

        // The receiver queue the GUI pushes GuiEventPlayVideo/StopVideo (and the GameDataModule its
        // bundle/acquire responses) onto (X360 EventReceiverQueue<1024,16>).
        // Original DWARF spelling and compatibility spelling share the same receiver.
        CgsModule::BaseEventReceiverQueue* GetRecieverQueue() { return &mReceiverQueue; }
        CgsModule::BaseEventReceiverQueue* GetReceiverQueue() { return GetRecieverQueue(); }

    private:
        bool QueueNextMovie();                          // VideoDataResource -> GetVideoFile(lang) -> player name
        void HandleStopVideoEvent(const GuiEventStopVideo* lpStopVideoEvent);

        // ---- [STUBBED SUBSYSTEMS] reconstructed as marked stubs (see .cpp) -------------------------
        void RequestInvalidationOfCollisionWorld();     // [stub: collision-world memory reclaim]
        void RequestValidationOfCollisionWorldState();
        void RequestInvalidationOfCarPool();            // [stub: car-pool memory reclaim]
        void RequestValidationOfCarPool();
        void CreateMemoryResourceAndDescriptor();
        void DestroyMemoryResourceAndDescriptor();

        // ---- members (DecFIGS order; x64-laid-out, not the X360 32-bit offsets) ---------------------
        s32                      miMoveMemoryReleaseDelay;   // delay counter (Update states 9/10)
        EMovieManagerState       meState;
        ECollisionWorldState     meCollisionWorldState;
        ECarPoolState            meCarPoolState;
        s32                      meLanguage;                 // CgsLanguage::ELanguage (0 = English)
        CgsGraphics::MoviePlayer mMoviePlayer;
        rw::ResourceDescriptor   mDescriptor;
        rw::Resource             mResourceAllocatorResource;
        uintptr_t                muFirstCollisionBlockAddress;
        u32                      muNumCollisionBlocks;
        CgsModule::EventReceiverQueue<1024, 16> mReceiverQueue;
        VideoDefinition          mPlayingMovie;
        VideoDefinition          mQueuedMovie;
        CgsResource::ResourcePtr<CgsResource::VideoDataResource> mpVideoDataResource;
        // DecFIGS mCarPoolResource / mCarPoolResourceDescriptor -- the re-validated car-pool memory the GUI
        // hands back via SetCarPoolValid (the 3-pool SmallResource + its 3-pool size/alignment descriptor).
        CgsResource::SmallResource             mCarPoolResource;
        CgsResource::Entry::ResourceDescriptor mCarPoolResourceDescriptor;
        char                     macMovieNameBuffer[256];    // "VIDEOS\<name>" (mapcBuffer)
        const char*              mpcLanguageCode;
        MovieAllocator           mAllocator;
        bool                     mbStopVideoStraightAway;

    };

    CGS_STATIC_ASSERT((sizeof(MovieManager) == 0x1420), "ARTIST native MovieManager extent");

    // The movie manager currently owning the screen (the GUI HUD flow sets it). Movies present
    // through GuiModule::UpdateAndRenderMovieManager (inside the GUI render pass, the console
    // order) now; this hook remains for non-render queries (e.g. IsMoviePresentationActive).
    extern MovieManager* gpActiveMovieManager;
}

#ifndef CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE
#define CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiMovieManager.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // ARTIST @0x824EADF8: asserts the collision world is currently VALID(0), then requests INVALIDATE(1).
    inline void MovieManager::RequestInvalidationOfCollisionWorld()
    {
        // The assert arm first, the request in the else (ARTIST 0x824EAE0C beq to the store).
        if (meCollisionWorldState != E_COLLISIONWORLDSTATE_VALID)
        {
            CGS_FAIL_AT("Invalidation of collision world requested when collision world wasn't valid",
                          CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE, 466);
        }
        else
        {
            meCollisionWorldState = E_COLLISIONWORLDSTATE_INVALIDATE;
        }
    }

    // ARTIST @0x824EAEB8: asserts the collision world is INVALID(3), then requests VALIDATE(4).
    inline void MovieManager::RequestValidationOfCollisionWorldState()
    {
        if (meCollisionWorldState != E_COLLISIONWORLDSTATE_INVALID)
        {
            CGS_FAIL_AT("Validation of collision world requested when collision world wasn't invalid",
                          CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE, 524);
        }
        else
        {
            meCollisionWorldState = E_COLLISIONWORLDSTATE_VALIDATE;
        }
    }

    // ARTIST @0x824EAE58: asserts the car pool is currently VALID(0), then requests INVALIDATE(1).
    inline void MovieManager::RequestInvalidationOfCarPool()
    {
        if (meCarPoolState != E_CARPOOLSTATE_VALID)
        {
            CGS_FAIL_AT("Invalidation of car pool requested when collision world wasn't valid",
                          CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE, 495);
        }
        else
        {
            meCarPoolState = E_CARPOOLSTATE_INVALIDATE;
        }
    }

    // ARTIST @0x824EAF18: asserts the car pool is INVALID(3), then requests VALIDATE(4).
    inline void MovieManager::RequestValidationOfCarPool()
    {
        if (meCarPoolState != E_CARPOOLSTATE_INVALID)
        {
            CGS_FAIL_AT("Validation of car pool requested when car pool wasn't invalid",
                          CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE, 553);
        }
        else
        {
            meCarPoolState = E_CARPOOLSTATE_VALIDATE;
        }
    }

    // PendingVideoDataResourceRequest (ARTIST @0x824F7808): the GuiModule polls this each PreWorldUpdate.
    // While in REQUESTING_MOVIEDATARESOURCE(14) it advances to WAITING_FOR_MOVIEDATARESOURCE(15), asserts a
    // movie is queued, and returns the queued video's resource ID; otherwise returns a default-name hash.
    inline CgsResource::ID MovieManager::PendingVideoDataResourceRequest()
    {
        CgsResource::ID lId;
        if (meState == E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE)
        {
            meState = E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE;
            CGS_ASSERT_AT(IsMovieQueued(),
                "IsMovieQueued()", CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE, 641);
            lId.SetHash(mQueuedMovie.mVideoResourceId.GetHash());
        }
        else
        {
            // ARTIST824F7880..8C calls HashString on the attested empty literal at 0x820046A7.
            lId.SetHash(static_cast<u64>(CgsResource::ID::HashString(
                reinterpret_cast<const u8*>(""))));
        }
        return lId;
    }
}

namespace BrnGui {
    // VideoDefinition::Copy -- X360 ARTIST @0x824EAFD8. Asserts src non-null (the streamed assert carries the
    // header's path and line 961), then copies member by member in ARTIST's store order: id, name, vector,
    // the two crossfade words swapped, then the three bools from the last to the first.
    inline void MovieManager::VideoDefinition::Copy(const VideoDefinition* lpOther)
    {
        if (lpOther == 0)
        {
            CGS_FAIL_STREAM_AT("null src defined", CGS_ARTIST_BRNGUIMOVIEMANAGER_H_FILE, 961);
        }
        Prepare(lpOther->mVideoResourceId, lpOther->mSoundStreamName, lpOther->mbPreload,
            lpOther->mbKeepMemoryWhenFinished, lpOther->mbDisableCustomSoundtracks, lpOther->mv4Rectangle,
            lpOther->miCrossfadeOutFrames, lpOther->miCrossfadeInFrames);
    }
}

#endif
