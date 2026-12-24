#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x824FBBF0 references 0x8201AE48.
#include "GameSource/Gui/BrnGuiVideoEvents.h"
#include "GameSource/Gui/BrnGuiMovieManager.h"
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h" // collision memory response owner
#include "GameSource/Resource/BrnGameDataModuleIO.h" // original typed Prepare producer
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h" // RequestInterface<N>::LoadBundle body (DWARF BrnGameDataRequestQueue.h:902)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // LoadBundleRequest
#include "GameShared/GameClasses/Development/CgsStrStream.h" // original state diagnostic
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeIds.h"           // E_RESOURCETYPE_VIDEODATA
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                                // CGS_ASSERT (VideoDefinition::Copy)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                  // CgsCore::StrCpy / StrCat (QueueNextMovie)
#include "GameSource/Sound/Global/BrnMusicEffect.h"                                // MusicEffect::IsCustomSoundtrackActive (Update @0x82507A98)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiMovieManager.cpp"
#define CGS_ARTIST_MOVIEMANAGER_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiMovieManager.h"
#include <cstring>   // strlen / memset (X360 QueueNextMovie path construction)
#include <xtl.h>
#include <xmp.h>
// Native ARTIST MovieManager: asynchronous bundle/resource replies, original
// same-call state transitions, and dashboard-music ownership.

namespace BrnGui
{
    MovieManager* gpActiveMovieManager = 0;

    // ---- VideoDefinition -----------------------------------------------------------------------------
    void MovieManager::VideoDefinition::Construct() { Prepare(); }

    // VideoDefinition::Prepare -- X360 ARTIST @0x82472990 (boot-trace executed).
    //   stvx128 v0 -> +0x00 : rectangle = {0.0, 0.0, 1.0, 1.0} (flt_82001CC0=0.0f, flt_82001C98=1.0f)
    //   std r3   -> +0x10 : CgsResource::ID::HashString(&unk_820046A7) -- a default video-name hash.
    //                       The literal string at 0x820046A7 is not in the export (address only), so the
    //                       hash argument is an honest placeholder; the call structure is faithful.
    //   stw      -> +0x18 : mSoundStreamName = dword_830082A8 (the .data default sound name)
    //   stw 0    -> +0x1C, +0x20 ; stb 0 -> +0x24, +0x25, +0x26
    //
    // ⭐ FIELD ATTRIBUTION CORRECTED 2026-08-16 (boot audit F-P8b-6). +0x10 is ONE 8-byte id
    // (`std r3`), not an id plus a sound name; the dword_830082A8 seed at +0x18 IS the sound
    // name; and the two crossfades are +0x1C/+0x20. See the header for the full store list.
    void MovieManager::VideoDefinition::Prepare()
    {
        // zero-extended, matching the console's `clrldi r3,r11,32` tail (see BrnBootVideos).
        mVideoResourceId.SetHash(CgsResource::ID::HashString(
            reinterpret_cast<const u8*>("")));   // the "" literal @0x820046A7
        // The default sound name is the null name: ARTIST loads 0x830082A8, the word Name::MakeHash("") fills in
        // (CgsCommon.h:729 K_NULL_NAME; initializer 0x82C64F20).
        mSoundStreamName = CgsSound::Playback::K_NULL_NAME;
        mbPreload = false;
        miCrossfadeInFrames = 0;
        miCrossfadeOutFrames = 0;
        mbKeepMemoryWhenFinished = false;
        mbDisableCustomSoundtracks = false;
        mv4Rectangle = rw::math::vpu::Vector4(0.0f, 0.0f, 1.0f, 1.0f);   // ARTIST 0x824729F8: the vector is built last
    }

    void MovieManager::VideoDefinition::Release() { mVideoResourceId.SetHash(0); }

    // VideoDefinition::Copy -- X360 ARTIST @0x824EAFD8. Asserts src non-null (the streamed assert carries the
    // header's path and line 961), then copies member by member in ARTIST's store order: id, name, vector,
    // the two crossfade words swapped, then the three bools from the last to the first.
    void MovieManager::VideoDefinition::Copy(const VideoDefinition* lpOther)
    {
        if (lpOther == 0)
        {
            CGS_FAIL_STREAM_AT("null src defined", CGS_ARTIST_MOVIEMANAGER_H_FILE, 961);
        }
        Prepare(lpOther->mVideoResourceId, lpOther->mSoundStreamName, lpOther->mbPreload,
            lpOther->mbKeepMemoryWhenFinished, lpOther->mbDisableCustomSoundtracks, lpOther->mv4Rectangle,
            lpOther->miCrossfadeOutFrames, lpOther->miCrossfadeInFrames);
    }

    // ---- lifecycle (ARTIST Construct 0x824F9598 / Prepare 0x82514780) --------------------------------
    void MovieManager::Construct()
    {
        // ARTIST824F9598, in original order. Do not seed host-only movie/audio state.
        mResourceAllocatorResource.m_baseResources[0] = 0;
        mMoviePlayer.Construct();
        mPlayingMovie.Prepare();
        mQueuedMovie.Prepare();
        mReceiverQueue.Construct();
        mAllocator.Construct();
        meCollisionWorldState = E_COLLISIONWORLDSTATE_VALID;
        meCarPoolState = E_CARPOOLSTATE_VALID;
        meState = E_MOVIEMANAGERSTATE_CONSTRUCTED;
    }

    // ARTIST82514780: publish one load request, then wait for its receiver reply.
    bool MovieManager::Prepare(BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
        const BrnResource::GameDataIO::OutputBuffer*, CgsLanguage::ELanguage leLanguage)
    {
        switch (meState)
        {
        case E_MOVIEMANAGERSTATE_CONSTRUCTED:
        case E_MOVIEMANAGERSTATE_RELEASED:
        {
            lpGameDataInput->GetRequestInterface()->LoadBundle(&mReceiverQueue, 2, 11, "VIDEOS\\VIDEOLIST.BUNDLE", false);
        }
            // Fall through: the same call may consume an already-delivered reply.
        case E_MOVIEMANAGERSTATE_PREPARING_LOADING_BUNDLE:
            meState = E_MOVIEMANAGERSTATE_PREPARING_LOADING_BUNDLE;
            if (mReceiverQueue.GetLength() < 1)
                break;
            mReceiverQueue.Clear();
            mPlayingMovie.Prepare();
            mQueuedMovie.Prepare();
            meCollisionWorldState = E_COLLISIONWORLDSTATE_VALID;
            meCarPoolState = E_CARPOOLSTATE_VALID;
            meLanguage = leLanguage;
            meState = E_MOVIEMANAGERSTATE_IDLE;
            return true;
        default:
        {
            CGS_FAIL_STREAM_AT("Unhandled state [" << static_cast<s32>(meState) << "] in MovieManager::Prepare", CGS_ARTIST_FILE, 155);
        }
        }
        return false;
    }

    bool MovieManager::Release()
    {
        // Original inline lifecycle: ARTIST GuiModule::Release stage9
        // (824F93xx) advances without a movie call or movie-member store.
        // The movie state machine owns asynchronous player/memory release.
        return true;
    }

    void MovieManager::Destruct()
    {
        // Original inline lifecycle; ARTIST82507690 performs no MovieManager
        // teardown. Its embedded C++ owners retain their normal destructors.
    }

    // ---- events (ARTIST RecvEvent 0x824F9688: 504 audio / 508 play / 509 stop) -----------------------
    void MovieManager::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventId)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "invalid event passed through ", CGS_ARTIST_FILE, 633);
        switch (liEventId)
        {
        case KI_GUIEVENT_AUDIO_READY:   // 504
            if (meState == E_MOVIEMANAGERSTATE_WAITING_FOR_AUDIO)
                meState = E_MOVIEMANAGERSTATE_PLAYING_MOVIE;
            break;
        case KI_GUIEVENT_PLAY_VIDEO:    // 508
            mQueuedMovie.Copy(&static_cast<const GuiEventPlayVideo*>(lpEvent)->mVideo);
            mbStopVideoStraightAway = false;
            break;
        case KI_GUIEVENT_STOP_VIDEO:    // 509
            HandleStopVideoEvent(static_cast<const GuiEventStopVideo*>(lpEvent));
            break;
        default:
            break;
        }
    }

    void MovieManager::HandleStopVideoEvent(const GuiEventStopVideo* lpEv)
    {
        // ARTIST 0x824F17C0 does not read the event payload; the state selects stop behavior.
        (void)lpEv;
        switch (meState)
        {
        // ARTIST's arms (jump table 0x824F17F8): 0x824F1830 sets the STOP state for ids 5..7 and FALLS INTO
        // 0x824F1838, the Prepare arm shared with id 4 and ids 8..13; ids 14..17 set the straight-away flag.
        case E_MOVIEMANAGERSTATE_REQUESTING_AUDIO:
        case E_MOVIEMANAGERSTATE_WAITING_FOR_AUDIO:
        case E_MOVIEMANAGERSTATE_PLAYING_MOVIE:
            meState = E_MOVIEMANAGERSTATE_STOP_MOVIE;
            // fall through
        case E_MOVIEMANAGERSTATE_STOP_MOVIE:
        case E_MOVIEMANAGERSTATE_RELEASING_MOVIE_PLAYER:
        case E_MOVIEMANAGERSTATE_DELAYING_RETURN_OF_MEMORY:
        case E_MOVIEMANAGERSTATE_DELAYING_VALIDATE:
        case E_MOVIEMANAGERSTATE_RETURNING_MEMORY:
        case E_MOVIEMANAGERSTATE_REPORTING_FINISHED:
        case E_MOVIEMANAGERSTATE_IDLE:
            mQueuedMovie.Prepare();
            break;
        case E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE:
        case E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE:
        case E_MOVIEMANAGERSTATE_WAITING_FOR_MEMORY:
        case E_MOVIEMANAGERSTATE_PREPARING_MOVIE_PLAYER:
            mbStopVideoStraightAway = true;
            break;
        default:
        {
            CGS_FAIL_STREAM_AT("Invalid state " << static_cast<s32>(meState) << " when requesting video stop", CGS_ARTIST_FILE, 740);
            break;
        }
        }
    }

    // ---- collision-world / car-pool state requests (ARTIST-faithful) ---------------------------------
    // These four only flip the state to the transitional value (INVALIDATE/VALIDATE); the X360 subsystem
    // (collision-world swap-out / car-pool free) then advances it to INVALID/VALID asynchronously. The PC
    // replies advance the state only after the corresponding resource operation completes.

    // ARTIST @0x824EADF8: asserts the collision world is currently VALID(0), then requests INVALIDATE(1).
    void MovieManager::RequestInvalidationOfCollisionWorld()
    {
        // The assert arm first, the request in the else (ARTIST 0x824EAE0C beq to the store).
        if (meCollisionWorldState != E_COLLISIONWORLDSTATE_VALID)
        {
            CGS_FAIL_AT("Invalidation of collision world requested when collision world wasn't valid",
                          CGS_ARTIST_MOVIEMANAGER_H_FILE, 466);
        }
        else
        {
            meCollisionWorldState = E_COLLISIONWORLDSTATE_INVALIDATE;
        }
    }

    // ARTIST @0x824EAEB8: asserts the collision world is INVALID(3), then requests VALIDATE(4).
    void MovieManager::RequestValidationOfCollisionWorldState()
    {
        if (meCollisionWorldState != E_COLLISIONWORLDSTATE_INVALID)
        {
            CGS_FAIL_AT("Validation of collision world requested when collision world wasn't invalid",
                          CGS_ARTIST_MOVIEMANAGER_H_FILE, 524);
        }
        else
        {
            meCollisionWorldState = E_COLLISIONWORLDSTATE_VALIDATE;
        }
    }

    // ARTIST @0x824EAE58: asserts the car pool is currently VALID(0), then requests INVALIDATE(1).
    void MovieManager::RequestInvalidationOfCarPool()
    {
        if (meCarPoolState != E_CARPOOLSTATE_VALID)
        {
            CGS_FAIL_AT("Invalidation of car pool requested when collision world wasn't valid",
                          CGS_ARTIST_MOVIEMANAGER_H_FILE, 495);
        }
        else
        {
            meCarPoolState = E_CARPOOLSTATE_INVALIDATE;
        }
    }

    // ARTIST @0x824EAF18: asserts the car pool is INVALID(3), then requests VALIDATE(4).
    void MovieManager::RequestValidationOfCarPool()
    {
        if (meCarPoolState != E_CARPOOLSTATE_INVALID)
        {
            CGS_FAIL_AT("Validation of car pool requested when car pool wasn't invalid",
                          CGS_ARTIST_MOVIEMANAGER_H_FILE, 553);
        }
        else
        {
            meCarPoolState = E_CARPOOLSTATE_VALIDATE;
        }
    }

    // Inlined at ARTIST82519894..825198B0; the method records the returned block backing.
    void MovieManager::FreeCollisionPoolMemory(
        const BrnResource::GameDataIO::SwapOutCollisionWorldResponse* lpResponse)
    {
        muFirstCollisionBlockAddress = reinterpret_cast<uintptr_t>(lpResponse->GetResource().m_baseResources[0]);
        muNumCollisionBlocks = lpResponse->GetDescriptor().m_baseResourceDescriptors[0].m_size >> 20;
    }

    // SetCarPoolValid (ARTIST @0x824EAF78): the GUI car-pool-validation flow hands back the re-validated
    // car-pool resource + descriptor and sets meCarPoolState to VALID(0) when lbValid, else INVALID(3).
    // asm: stw (0 if a2 else 3) -> +0xC ; copy 3 dwords from a3 -> +0xDB0 ; copy 6 dwords from a4 -> +0xDBC.
    void MovieManager::SetCarPoolValid(bool lbValid, const CgsResource::SmallResource& lResource,
                                       const CgsResource::Entry::ResourceDescriptor& lResourceDescriptor)
    {
        // ARTIST 0x824EAF84-0x824EAF90 keeps the state a branch (`li 0 ; bne ; li 3`); the ternary
        // compiles to a branchless mask. The two copies are struct assignments (a three-word
        // unrolled copy and a six-word loop, 0x824EAF98-0x824EAFCC).
        if (lbValid)
        {
            meCarPoolState = E_CARPOOLSTATE_VALID;
        }
        else
        {
            meCarPoolState = E_CARPOOLSTATE_INVALID;
        }
        mCarPoolResource = lResource;
        mCarPoolResourceDescriptor = lResourceDescriptor;
    }

    // cpp:503, inlined in Update (ARTIST 0x82507E44..0x82507E8C): the returned car-pool storage becomes the movie
    // allocator's; the main heap takes the 16 MB behind the graphics lane.
    void MovieManager::CreateMemoryResourceAndDescriptor()
    {
        const u32 KU_MAIN_ALLOCATION_SIZE = 0x1000000;   // DWARF cpp:508; ARTIST 0x82507E48

        mCarPoolResource.ConvertToRWResource(mResourceAllocatorResource);
        mDescriptor.GetBaseResourceDescriptor(0).SetSize(KU_MAIN_ALLOCATION_SIZE);
        mDescriptor.GetBaseResourceDescriptor(0).SetAlignment(128);
        mDescriptor.GetBaseResourceDescriptor(2).SetSize(mCarPoolResourceDescriptor.m_baseResourceDescriptors[1].m_size);
        mDescriptor.GetBaseResourceDescriptor(2).SetAlignment(128);
        mResourceAllocatorResource.GetMemoryResource() =
            static_cast<u8*>(mCarPoolResource.m_baseResources[1]) + KU_MAIN_ALLOCATION_SIZE;
    }

    void MovieManager::DestroyMemoryResourceAndDescriptor()
    {
        CGS_ASSERT_AT(mResourceAllocatorResource.m_baseResources[0] != 0,
            "mResourceAllocatorResource.GetMemoryResource()",
                CGS_ARTIST_FILE, 582 /* ARTIST 0x824F9648 */);

        XPhysicalFree(mResourceAllocatorResource.m_baseResources[0]);
        mResourceAllocatorResource.m_baseResources[0] = 0;
    }

    // PendingVideoDataResourceRequest (ARTIST @0x824F7808): the GuiModule polls this each PreWorldUpdate.
    // While in REQUESTING_MOVIEDATARESOURCE(14) it advances to WAITING_FOR_MOVIEDATARESOURCE(15), asserts a
    // movie is queued, and returns the queued video's resource ID; otherwise returns a default-name hash.
    CgsResource::ID MovieManager::PendingVideoDataResourceRequest()
    {
        CgsResource::ID lId;
        if (meState == E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE)
        {
            meState = E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE;
            CGS_ASSERT_AT(IsMovieQueued(),
                "IsMovieQueued()", CGS_ARTIST_MOVIEMANAGER_H_FILE, 641);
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

    // ---- QueueNextMovie (ARTIST 0x824FF898) ----------------------------------------------------------
    bool MovieManager::QueueNextMovie()
    {
        CGS_ASSERT_STREAM_AT(IsMovieQueued(),
    " no movie queued, but we are attempting to queue one up?", CGS_ARTIST_FILE, 759);
        CGS_ASSERT_STREAM_AT(mMoviePlayer.IsFinished(),
    " we're attempting to queue a movie when the current one has not finished playing!", CGS_ARTIST_FILE, 760);

        mPlayingMovie.Copy(&mQueuedMovie);
        mQueuedMovie.Prepare();
        std::memset(macMovieNameBuffer, 0, sizeof(macMovieNameBuffer));

        mMoviePlayer.SetRectangle(mPlayingMovie.mv4Rectangle.GetComponent(0), mPlayingMovie.mv4Rectangle.GetComponent(1),
                                  mPlayingMovie.mv4Rectangle.GetComponent(2), mPlayingMovie.mv4Rectangle.GetComponent(3));
        mMoviePlayer.SetCrossfade(mPlayingMovie.miCrossfadeInFrames, mPlayingMovie.miCrossfadeOutFrames);

        // ARTIST 0x824FFA38..0x824FFC5C: the language selects one arm; every arm fetches its own VideoFile,
        // asserts it (lines 786 / 798 / 810 / 822 / 834 / 846) and replaces the English code with its own when the
        // file carries localised sound. The code words are the .data pointers 0x82F30F74 .. 0x82F30FC8.
        CgsResource::VideoDataResource::VideoFile* lpVideoFile;
        mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_ENGLISH;
        switch (static_cast<CgsLanguage::ELanguage>(meLanguage))
        {
            case CgsLanguage::E_LANGUAGE_FRENCH:
                lpVideoFile = mpVideoDataResource->GetVideoFile(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_FRENCH);
                CGS_ASSERT_AT(lpVideoFile != 0, "lpVideoFile", CGS_ARTIST_FILE, 798);
                if (lpVideoFile->IsLocalisedSoundAvailable(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_FRENCH))
                    mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_FRENCH;
                break;
            case CgsLanguage::E_LANGUAGE_GERMAN:
                lpVideoFile = mpVideoDataResource->GetVideoFile(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_GERMAN);
                CGS_ASSERT_AT(lpVideoFile != 0, "lpVideoFile", CGS_ARTIST_FILE, 810);
                if (lpVideoFile->IsLocalisedSoundAvailable(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_GERMAN))
                    mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_GERMAN;
                break;
            case CgsLanguage::E_LANGUAGE_ITALIAN:
                lpVideoFile = mpVideoDataResource->GetVideoFile(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_ITALIAN);
                CGS_ASSERT_AT(lpVideoFile != 0, "lpVideoFile", CGS_ARTIST_FILE, 822);
                if (lpVideoFile->IsLocalisedSoundAvailable(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_ITALIAN))
                    mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_ITALIAN;
                break;
            case CgsLanguage::E_LANGUAGE_JAPANESE:
                lpVideoFile = mpVideoDataResource->GetVideoFile(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_JAPANESE);
                CGS_ASSERT_AT(lpVideoFile != 0, "lpVideoFile", CGS_ARTIST_FILE, 834);
                if (lpVideoFile->IsLocalisedSoundAvailable(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_JAPANESE))
                    mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_JAPANESE;
                break;
            case CgsLanguage::E_LANGUAGE_SPANISH:
                lpVideoFile = mpVideoDataResource->GetVideoFile(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_SPANISH);
                CGS_ASSERT_AT(lpVideoFile != 0, "lpVideoFile", CGS_ARTIST_FILE, 846);
                if (lpVideoFile->IsLocalisedSoundAvailable(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_SPANISH))
                    mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_SPANISH;
                break;
            default:
                lpVideoFile = mpVideoDataResource->GetVideoFile(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_ENGLISH);
                CGS_ASSERT_AT(lpVideoFile != 0, "lpVideoFile", CGS_ARTIST_FILE, 786);
                if (lpVideoFile->IsLocalisedSoundAvailable(CgsResource::VideoDataResource::E_VIDEOLANGUAGE_ENGLISH))
                    mpcLanguageCode = CgsGraphics::MoviePlayer::KPC_LANGUAGE_CODE_ENGLISH;
                break;
        }

        CGS_ASSERT_AT(mpcLanguageCode != 0,
            "mpcLanguageCode", CGS_ARTIST_FILE, 856);

        // ARTIST QueueNextMovie: StrCpy of "VIDEOS\\" then StrCat of the file name (the StrCat assert is
        // CgsStringUtils.h:75).
        CgsCore::StrCpy(macMovieNameBuffer, sizeof(macMovieNameBuffer), "VIDEOS\\");
        CgsCore::StrCat(macMovieNameBuffer, sizeof(macMovieNameBuffer), lpVideoFile->GetName());
        return true;
    }

    // ---- the state machine (ARTIST Update 0x82507A98), single-step per call --------------------------
    void MovieManager::Update()
    {
        // ARTIST82507A98. Requests are completed only by their native receiver;
        // several transitions deliberately continue in this same update.
        switch (meState)
        {
        case E_MOVIEMANAGERSTATE_CONSTRUCTED:
        case E_MOVIEMANAGERSTATE_REQUESTING_AUDIO:
        case E_MOVIEMANAGERSTATE_WAITING_FOR_AUDIO:
            return;
        case E_MOVIEMANAGERSTATE_STOP_MOVIE:
            mMoviePlayer.Stop();
            meState = E_MOVIEMANAGERSTATE_PLAYING_MOVIE;
            // Fall through.
        case E_MOVIEMANAGERSTATE_PLAYING_MOVIE:
            if (meState == E_MOVIEMANAGERSTATE_PLAYING_MOVIE)
                mMoviePlayer.Update();
            if (!mMoviePlayer.IsFinished())
                return;
            if (mPlayingMovie.mbDisableCustomSoundtracks)
                CGS_ASSERT_AT(XMPRestoreBackgroundMusic() == ERROR_SUCCESS,
                           "XMPRestoreBackgroundMusic() == ERROR_SUCCESS", CGS_ARTIST_FILE, 265);
            meState = E_MOVIEMANAGERSTATE_RELEASING_MOVIE_PLAYER;
            // Fall through.
        case E_MOVIEMANAGERSTATE_RELEASING_MOVIE_PLAYER:
            if (!mMoviePlayer.Release())
                return;
            mAllocator.Release();
            if (mPlayingMovie.mbKeepMemoryWhenFinished)
                meState = E_MOVIEMANAGERSTATE_REPORTING_FINISHED;
            else
            {
                miMoveMemoryReleaseDelay = 10;
                meState = E_MOVIEMANAGERSTATE_DELAYING_RETURN_OF_MEMORY;
            }
            return;
        case E_MOVIEMANAGERSTATE_DELAYING_RETURN_OF_MEMORY:
            if (--miMoveMemoryReleaseDelay > 0)
                return;
            DestroyMemoryResourceAndDescriptor();
            miMoveMemoryReleaseDelay = 10;
            meState = E_MOVIEMANAGERSTATE_DELAYING_VALIDATE;
            // Fall through: the first validation delay tick occurs now.
        case E_MOVIEMANAGERSTATE_DELAYING_VALIDATE:
            if (--miMoveMemoryReleaseDelay > 0)
                return;
            RequestValidationOfCollisionWorldState();
            RequestValidationOfCarPool();
            // Fall through.
        case E_MOVIEMANAGERSTATE_RETURNING_MEMORY:
            meState = E_MOVIEMANAGERSTATE_RETURNING_MEMORY;
            if (meCollisionWorldState != E_COLLISIONWORLDSTATE_VALID ||
                meCarPoolState != E_CARPOOLSTATE_VALID)
                return;
            // Fall through.
        case E_MOVIEMANAGERSTATE_REPORTING_FINISHED:
            meState = E_MOVIEMANAGERSTATE_REPORTING_FINISHED;
            return;
        case E_MOVIEMANAGERSTATE_IDLE:
            meState = E_MOVIEMANAGERSTATE_IDLE;
            if (!IsMovieQueued())
                return;
            if (meCollisionWorldState != E_COLLISIONWORLDSTATE_INVALID ||
                meCarPoolState != E_CARPOOLSTATE_INVALID)
            {
                RequestInvalidationOfCollisionWorld();
                RequestInvalidationOfCarPool();
            }
            // Fall through. GuiModule::PreWorldUpdate owns publication of the request.
        case E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE:
            meState = E_MOVIEMANAGERSTATE_REQUESTING_MOVIEDATARESOURCE;
            return;
        case E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE:
        {
            meState = E_MOVIEMANAGERSTATE_WAITING_FOR_MOVIEDATARESOURCE;
            CGS_ASSERT_AT(IsMovieQueued(), "IsMovieQueued()", CGS_ARTIST_FILE, 377);
            if (mReceiverQueue.GetLength() == 0)
                return;
            CGS_ASSERT_AT(mReceiverQueue.GetLength() == 1, "mReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 385);
            const CgsModule::Event* lpEvent = 0;
            s32 liEventSize;
            const s32 liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 393);
            CGS_ASSERT_AT(liEventId == 4, "liEventId == CgsResource::ResourceIO::EVENT_ACQUIRERESOURCE", CGS_ARTIST_FILE, 394);
            const CgsResource::Events::AcquireResourceResponse* lpAcquire =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_AT(lpAcquire->miEventId == KI_VIDEO_DATA_RESOURCE_EVENT_ID,
                       "KI_VIDEO_DATA_RESOURCE_EVENT_ID == lpAcquire->GetEventId()", CGS_ARTIST_FILE, 400);
            // ARTIST 0x82507DCC hands the event's handle (+0x18) straight to CreateFromHandle.
            mpVideoDataResource = lpAcquire->GetHandle();
            mReceiverQueue.Clear();
        }
            // Fall through.
        case E_MOVIEMANAGERSTATE_WAITING_FOR_MEMORY:
            CGS_ASSERT_AT(IsMovieQueued(), "IsMovieQueued()", CGS_ARTIST_FILE, 409);
            meState = E_MOVIEMANAGERSTATE_WAITING_FOR_MEMORY;
            if (meCollisionWorldState != E_COLLISIONWORLDSTATE_INVALID ||
                meCarPoolState != E_CARPOOLSTATE_INVALID)
                return;
            if (mResourceAllocatorResource.GetMemoryResource() == 0)
            {
                CreateMemoryResourceAndDescriptor();   // cpp:422
            }
            CGS_ASSERT_AT(mAllocator.Prepare(mResourceAllocatorResource, mDescriptor), "mAllocator.Prepare(mResourceAllocatorResource, mDescriptor)", CGS_ARTIST_FILE, 425);
            QueueNextMovie();
            meState = E_MOVIEMANAGERSTATE_PREPARING_MOVIE_PLAYER;
            // Fall through.
        case E_MOVIEMANAGERSTATE_PREPARING_MOVIE_PLAYER:
            if (!mMoviePlayer.Prepare(&mAllocator, macMovieNameBuffer, mpcLanguageCode))
                return;
            if (mbStopVideoStraightAway)
                meState = E_MOVIEMANAGERSTATE_STOP_MOVIE;
            else
            {
                mMoviePlayer.Play();
                meState = E_MOVIEMANAGERSTATE_REQUESTING_AUDIO;
            }
            if (mPlayingMovie.mbDisableCustomSoundtracks)
            {   CGS_ASSERT_AT(XMPOverrideBackgroundMusic() == ERROR_SUCCESS,
                           "XMPOverrideBackgroundMusic() == ERROR_SUCCESS", CGS_ARTIST_FILE, 454); }
            else if (BrnSound::Logic::MusicEffect::IsCustomSoundtrackActive())
                meState = E_MOVIEMANAGERSTATE_PLAYING_MOVIE;
            return;
        default:
            CGS_FAIL_AT("Unhandled state", CGS_ARTIST_FILE, 482);
            return;
        }
    }

    void MovieManager::Render(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer)
    {
        // ARTIST 0x82511240 inlines this call after Update without a manager-state gate.
        // MoviePlayer owns frame readiness and whether anything can be recorded.
        mMoviePlayer.Render(lpIm2dRenderBuffer);
    }
}

#undef CGS_ARTIST_FILE
