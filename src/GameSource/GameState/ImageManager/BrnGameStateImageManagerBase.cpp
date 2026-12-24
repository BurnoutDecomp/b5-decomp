// ============================================================================
// b5-decomp/src/GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.cpp
// ============================================================================
// Bodies for BrnGameState::GameStateImageManagerBase (home: BrnGameStateImageManagerBase.h).
// Reconstructed store-for-store from the X360 ARTIST.XEX (asm authoritative; DWARF for
// names/shapes; the LegacySrc partial source has nothing for this TU).
//
// The manager owns three on-screen gallery mugshot textures (maImageGalleryMugshots) and drives
// the in-game photo gallery: it reads the persisted mugshot records out of the player's Profile
// (mpProgression->GetProfile()) and pushes GUI / game-action records onto the OutputBuffer's
// GameActionQueue (CgsModule::VariableEventQueue<13312,16>::AddEvent).
//
// GUI / GAME-ACTION EVENT TYPE IDS (the X360 AddEvent `li r5,<imm>` immediates -- AUTHORITATIVE):
//   290 image-info record (48B)   291 gallery-count reply (8B)   292 load-complete bitfield (16B)
//   293 single empty/abort byte (1B) 294 image-save request (16B) 295 prepare-render record (48B)
//   299 show-gamercard (8B)        49  rival-hit / line-up-delete (8B)
// The DecFIGS DWARF spells these as E_ACTION_IMAGE_GALLERY_* at 275..279; the X360 producer and
// bridge attest 289..293, a +14 shift. The X360 immediates above win. They are named
// as local constants (not enum members against the wrong values) -- mirrors the BrnMugshotManager
// precedent (KI_GAME_ACTION_START_MUGSHOT = 213 used directly).
//
// ASSERT-PARITY NOTE: the X360 bakes the verbatim source path + exact line numbers into every
// FireAssert; CGS_ASSERT emits __FILE__/__LINE__ instead (project-wide benign assert YELLOW).
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ImageManager/BrnGameStateImageManagerBase.cpp"
#include <cstring>   // std::memcpy / std::memset (model the X360 XMemCpy / XMemSet block intrinsics)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.h"
#include "GameSource/GameState/BrnGameEvents.h"
#include "GameShared/GameClasses/Gui/CgsImageFileInfo.h" // typed image-load records (host-native pointer width)
#include "GameSource/GameState/BrnGameActions.h" // typed image-gallery/image-save action records 289..294
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // VariableEventQueue<13312,16>::AddEvent
#include "GameShared/GameClasses/Core/CgsID.h"                     // CgsID, CgsIDCompress
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h" // CgsSystem::DateAndTime
#include "GameSource/GameState/Progression/BrnProfile.h"           // BrnProgression::Profile / MugshotInfo
#include "GameSource/GameState/Progression/BrnProgressionManager.h"// BrnProgression::ProgressionManager
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // OnMugshotAdded

namespace BrnGameState
{
namespace
{
    // --- X360-attested AddEvent type immediates (see file header) -------------------------------

    const s32 KI_NUM_PICTURES = GameStateImageManagerBase::KI_IMAGE_GALLERY_NUM_PICTURES; // 3

    // EImageType -> EImageGalleryType map (X360 dword_8202AC60[6]). FULLY grounded by the two enums'
    // shared naming (DWARF BrnGameStateSharedIO.h:519-525 / :65-72): each image type maps to the
    // like-named gallery type; the two road-rule image variants both fold to the single ROAD_RULE
    // gallery. NOT fabricated -- the value at index i is the gallery enumerator of the same name.
    const GameStateModuleIO::EImageGalleryType KAE_IMAGE_TYPE_TO_GALLERY_TYPE_MAPPING[GameStateModuleIO::E_IMAGE_TYPE_COUNT] =
    {
        GameStateModuleIO::E_IMAGE_GALLERY_TYPE_FREEBURN_MUGSHOT, // E_IMAGE_TYPE_FREEBURN_MUGSHOT (0) -> 0
        GameStateModuleIO::E_IMAGE_GALLERY_TYPE_MUGSHOT,          // E_IMAGE_TYPE_MUGSHOT          (1) -> 4
        GameStateModuleIO::E_IMAGE_GALLERY_TYPE_PAYBACK_MUGSHOT,  // E_IMAGE_TYPE_PAYBACK_MUGSHOT  (2) -> 1
        GameStateModuleIO::E_IMAGE_GALLERY_TYPE_ROAD_RULE_MUGSHOT, // E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT  (3) -> 2
        GameStateModuleIO::E_IMAGE_GALLERY_TYPE_ROAD_RULE_MUGSHOT, // E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT (4) -> 2
        GameStateModuleIO::E_IMAGE_GALLERY_TYPE_VICTORY_MUGSHOT,  // E_IMAGE_TYPE_VICTORY_MUGSHOT  (5) -> 3
    };

}

// ---------------------------------------------------------------------------
// Release -- X360 0x8236D918. Release the three gallery mugshot textures.
// ---------------------------------------------------------------------------
bool GameStateImageManagerBase::Release()
{
    mImagesToRenderBitArray.UnSetAll();

    for (s32 liIndex = 0; liIndex < KI_NUM_PICTURES; ++liIndex)
    {
        maImageGalleryMugshots[liIndex].Release();
    }
    return true;
}

// ---------------------------------------------------------------------------
// PreWorldUpdate -- X360 0x82391A08. Per-frame hook.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::PreWorldUpdate(::EActiveRaceCarIndex lePlayerRaceCarIndex,
                                               const CgsModule::EventQueue<TakedownEvent, 8>* lpTakedownEventQueue,
                                               GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpTakedownEventQueue != 0,
        "lpQueue", CGS_ARTIST_FILE, 221 /* ARTIST 0x82391A3C */);
    CGS_ASSERT_AT(lpOutput != 0,
        "lpOutput", CGS_ARTIST_FILE, 222 /* ARTIST 0x82391A60 */);

    UpdateTakedownEvents(lePlayerRaceCarIndex, lpTakedownEventQueue);
    UpdateNewImageRequests(lpOutput);
    UpdateImagesToRender(lpOutput);
}

// ---------------------------------------------------------------------------
// HandleWorldRegionChangeEvent -- X360 0x82357C68. Remember the current world region.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleWorldRegionChangeEvent(const GameStateModuleIO::WorldRegionChangeEvent* lpWorldRegionChangeEvent)
{
    CGS_ASSERT_AT(lpWorldRegionChangeEvent != 0, "lpWorldRegionChangeEvent", CGS_ARTIST_FILE, 1425);

    meCurrentWorldRegion = lpWorldRegionChangeEvent->mNewWorldRegion;
}

// ---------------------------------------------------------------------------
// HandleImageFilesSavedEvent -- X360 0x82357CD8. Clear the locked-for-save slot of each saved file.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleImageFilesSavedEvent(const ImageFilesSavedEvent* lpImageFilesSavedEvent)
{
    CGS_ASSERT_AT(lpImageFilesSavedEvent != 0,
        "lpImageFilesSavedEvent", CGS_ARTIST_FILE, 1444 /* ARTIST 0x82357D04 */);

    for (s32 liSavedFileIndex = 0; liSavedFileIndex < lpImageFilesSavedEvent->miNumSavedFiles; ++liSavedFileIndex)
    {
        // Each saved entry strides 4 words; the file id is the entry's leading word.
        const s32 liSavedFileID = lpImageFilesSavedEvent->maSavedFileInfos[liSavedFileIndex * 4];
        CGS_ASSERT_AT(liSavedFileID >= 0,
            "liSavedFileID >= 0", CGS_ARTIST_FILE, 1454 /* ARTIST 0x82357D4C */);

        for (s32 liSlotIndex = 0; liSlotIndex < KI_NUM_PICTURES; ++liSlotIndex)
        {
            if (maiImagesLockedForSave[liSlotIndex] == liSavedFileID)
            {
                maiImagesLockedForSave[liSlotIndex] = -1;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// UpdateTakedownEvents -- X360 0x82363E80. Cache the region of the latest takedown we star in.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::UpdateTakedownEvents(::EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                                     const CgsModule::EventQueue<TakedownEvent, 8>* lpQueue)
{
    for (s32 liIndex = 0; liIndex < lpQueue->GetLength(); ++liIndex)
    {
        const TakedownEvent lTakedownEvent = lpQueue->GetEvent(liIndex);
        const ::EActiveRaceCarIndex leTakedownAggressorRaceCarIndex =
            static_cast<::EActiveRaceCarIndex>(lTakedownEvent.meAggressorIndex);

        CGS_ASSERT_AT(leTakedownAggressorRaceCarIndex != ::E_ACTIVE_RACE_CAR_INDEX_INVALID,
                   "leTakedownAggressorRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 258);
        CGS_ASSERT_AT(leTakedownAggressorRaceCarIndex >= ::E_ACTIVE_RACE_CAR_INDEX_0 && leTakedownAggressorRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leTakedownAggressorRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leTakedownAggressorRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 260);

        // We are the aggressor of this takedown -> remember where it happened.
        if (lePlayerActiveRaceCarIndex == leTakedownAggressorRaceCarIndex)
        {
            meWorldRegionAtLastTakedown = meCurrentWorldRegion;
        }
    }
}

// ---------------------------------------------------------------------------
// HandleImageGalleryCountRequest -- X360 0x82385E78. Reply with how many mugshots of a type exist.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleImageGalleryCountRequest(const ImageGalleryCountRequestEvent* lpImageGalleryCountReqEvent,
                                                               GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpImageGalleryCountReqEvent != 0, "lpImageGalleryCountReqEvent", CGS_ARTIST_FILE, 1353);
    CGS_ASSERT_AT(lpImageGalleryCountReqEvent->meImageGalleryImageType < GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT,
               "lpImageGalleryCountReqEvent->meImageGalleryImageType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 1354);
    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 1355);

    GameStateModuleIO::ImageGalleryCountAction lCountAction;   // DWARF cpp:1351
    lCountAction.meImageType = lpImageGalleryCountReqEvent->meImageGalleryImageType;
    lCountAction.miUsedCount = mpProgression->GetNumMugshots(lpImageGalleryCountReqEvent->meImageGalleryImageType);

    lpOutput->GetGameActionQueue()->AddGameAction(lCountAction);   // DWARF AddGameAction<ImageGalleryCountAction>

}

// ---------------------------------------------------------------------------
// HandleImageGalleryDataRequest -- the UI asked which images of a gallery type exist. Reply with
// the type-292 record: the gallery type and one bit per mugshot index the profile holds.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleImageGalleryDataRequest(const ImageGalleryDataRequestEvent* lpImageGalleryDataReqEvent,
                                                              GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpImageGalleryDataReqEvent != 0, "lpImageGalleryDataReqEvent", CGS_ARTIST_FILE, 1381);
    CGS_ASSERT_AT(lpImageGalleryDataReqEvent->meImageGalleryImageType < GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT,
               "lpImageGalleryDataReqEvent->meImageGalleryImageType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 1382);

    // DWARF lDataAction / liNumImages / liImageIndex. ARTIST 0x82385FC4..0x82385FC8: the type word and a zeroed
    // 8-byte bit field (std at +0x08); the +0x04 pad is never written. The bit set is FastBitArray<20>::SetBit,
    // inlined with its streamed assert (CgsFastBitArray.h:431, ARTIST 0x82386058).
    GameStateModuleIO::ImageGalleryDataAction lDataAction;
    lDataAction.meImageType = lpImageGalleryDataReqEvent->meImageGalleryImageType;
    lDataAction.mActiveBitArray.Construct();

    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 1391);
    const s32 liNumImages = mpProgression->GetNumMugshots(lpImageGalleryDataReqEvent->meImageGalleryImageType);
    for (s32 liImageIndex = 0; liImageIndex < liNumImages; ++liImageIndex)
    {
        lDataAction.mActiveBitArray.SetBit(liImageIndex);
    }

    lpOutput->GetGameActionQueue()->AddGameAction(lDataAction);
}

// ---------------------------------------------------------------------------
// UpdateImagesToRender -- every frame, one type-289 record per gallery slot: the slot's mugshot
// texture when its render bit is set (null otherwise) and the slot index.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::UpdateImagesToRender(GameStateModuleIO::OutputBuffer* lpOutput)
{

    for (s32 liSlotIndex = 0; liSlotIndex < KI_NUM_PICTURES; ++liSlotIndex)
    {
        GameStateModuleIO::ImageGalleryRenderImageAction lRenderImageAction;   // DWARF cpp:431
        lRenderImageAction.mpTexture      = mImagesToRenderBitArray.IsBitSet(static_cast<u32>(liSlotIndex))
                                                ? &maImageGalleryMugshots[liSlotIndex]
                                                : 0;
        lRenderImageAction.miTextureIndex = liSlotIndex;

        lpOutput->GetGameActionQueue()->AddGameAction(lRenderImageAction);


    }
}

// ---------------------------------------------------------------------------
// HandleImageFilesLoadedEvent -- X360 0x82384548. Copy the loaded image files into the gallery slots.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleImageFilesLoadedEvent(const ImageFilesLoadedEvent* lpImageFilesLoadedEvent,
                                                            GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 582);
    CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 583);
    CGS_ASSERT_AT(lpImageFilesLoadedEvent != 0, "lpImageFilesLoadedEvent", CGS_ARTIST_FILE, 584);

    // DWARF cpp:587 / PS3 0x2AB210: the body runs only when no load request is queued; ARTIST's
    // tail (0x82384858: li 0 / stb 0xBC) is the same mbLoadInProgress store for the skipped path.
    if (maImageLoadRequests.GetLength() == 0)
    {
        // DWARF liIndex (cpp:580), lpImageFileInfo (cpp:592) and the nested liSlotIndex (cpp:600).
        for (s32 liIndex = 0; liIndex != KI_NUM_PICTURES; ++liIndex)
        {
            const ImageFilesLoadedEvent::ImageFileInfo* lpImageFileInfo = &lpImageFilesLoadedEvent->maFileInfos[liIndex];
            if (lpImageFileInfo->IsValid() == true)   // ARTIST 0x8238468C..0x823846A0 compares the bool with 1
            {
                s32 liSlotIndex = maLoadedImagesToSlotMapping[liIndex];

                CGS_ASSERT_AT(lpImageFileInfo->miSize > 0, "lpImageFileInfo->miSize > 0", CGS_ARTIST_FILE, 606);
                CGS_ASSERT_AT(lpImageFileInfo->mpBuffer != 0, "lpImageFileInfo->mpBuffer != NULL", CGS_ARTIST_FILE, 607);
                CGS_ASSERT_AT(maImageGalleryMugshots[liSlotIndex].GetTextureSize() == lpImageFileInfo->miSize,
                           "maImageGalleryMugshots[liSlotIndex].GetTextureSize() == lpImageFileInfo->miSize", CGS_ARTIST_FILE, 608);

                CgsCore::MemCpy(maImageGalleryMugshots[liSlotIndex].GetTexture(), lpImageFileInfo->mpBuffer,
                                static_cast<size_t>(lpImageFileInfo->miSize));

                mImagesToRenderBitArray.SetBit(static_cast<u32>(liSlotIndex));
            }
        }

        // PS3 cpp:619/621 and ARTIST 0x82384824..0x82384834: the slot mapping is zeroed (three stw at
        // +0x84/+0x88/+0x8C); the request array is already empty and is not touched.
        for (s32 liIndex = 0; liIndex != KI_NUM_PICTURES; ++liIndex)
        {
            maLoadedImagesToSlotMapping[liIndex] = 0;
        }

        // ARTIST 0x82384838..0x82384848: AddEvent(&lAction @ 0x50(r1), 0x125, 1); the one-byte action is
        // never written (no store to 0x50(r1)).
        lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
    }
    mbLoadInProgress = false;
}

// ---------------------------------------------------------------------------
// HandleImageSaveEvent -- X360 0x82391AA8. Persist a captured mugshot then request a file save.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleImageSaveEvent(const ImageToSaveEvent* lpImageSaveEvent,
                                                     GameStateModuleIO::OutputBuffer* lpOutput,
                                                     bool lbIsInPostEvent)
{
    if (IsImageSaveSlotAvailable())
    {
        CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 473);
        CGS_ASSERT_AT(lpImageSaveEvent != 0, "lpImageSaveEvent", CGS_ARTIST_FILE, 474);
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 475);

        // DWARF cpp:467..471.
        BrnWorld::WorldRegion leWorldRegionForCapture;
        CgsSystem::DateAndTime lCaptureDate;
        const GameStateModuleIO::EImageGalleryType leImageTypeToSave =
            GetImageGalleryTypeFromImageType(lpImageSaveEvent->meImageType);
        CGS_ASSERT_AT(leImageTypeToSave < GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT,
                   "leImageTypeToSave < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 486);

        // After an event only the victory mugshots are kept.
        if (!lbIsInPostEvent || leImageTypeToSave == GameStateModuleIO::E_IMAGE_GALLERY_TYPE_VICTORY_MUGSHOT)
        {
            lCaptureDate.SetLocal(true);
            lCaptureDate.Update();

            // Victory / road-rule mugshots are tagged with the current region; others with the region
            // of the takedown that triggered them.
            if (leImageTypeToSave == GameStateModuleIO::E_IMAGE_GALLERY_TYPE_VICTORY_MUGSHOT
                || leImageTypeToSave == GameStateModuleIO::E_IMAGE_GALLERY_TYPE_ROAD_RULE_MUGSHOT)
            {
                leWorldRegionForCapture = meCurrentWorldRegion;
            }
            else
            {
                leWorldRegionForCapture = meWorldRegionAtLastTakedown;
            }

            const s32 liImageFileID = mpProgression->AddMugshot(leImageTypeToSave, lpImageSaveEvent->mUniquePlayerID,
                                                                lCaptureDate, leWorldRegionForCapture);

            if (liImageFileID >= 0)
            {
                CGS_ASSERT_AT(lpImageSaveEvent->mpTexture != 0, "lpImageSaveEvent->mpTexture", CGS_ARTIST_FILE, 543);
                RequestImageSave(liImageFileID, lpImageSaveEvent->mpTexture, lpOutput);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// GetImageGalleryTypeFromImageType (DWARF cpp:1526, inlined on ARTIST at 0x82391B54..0x82391B88).
// ---------------------------------------------------------------------------
GameStateModuleIO::EImageGalleryType GameStateImageManagerBase::GetImageGalleryTypeFromImageType(GameStateModuleIO::EImageType leImageType)
{
    const GameStateModuleIO::EImageGalleryType leImageGalleryType = KAE_IMAGE_TYPE_TO_GALLERY_TYPE_MAPPING[leImageType];
    CGS_ASSERT_AT(leImageGalleryType != GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT,
               "leImageGalleryType != GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 1531);
    return leImageGalleryType;
}

// ---------------------------------------------------------------------------
// IsImageSaveSlotAvailable (DWARF cpp:561, inlined on ARTIST at 0x82391AC4..0x82391AD8).
// ---------------------------------------------------------------------------
bool GameStateImageManagerBase::IsImageSaveSlotAvailable()
{
    return maiImagesLockedForSave[miMugshotToSaveIndex] < 0;
}

// ---------------------------------------------------------------------------
// RequestImageSave -- X360 0x82384868. Copy the texture into the next save slot + post a save action.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::RequestImageSave(s32 liFileID, CgsNetwork::NetworkTexture* lpTexture,
                                                 GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 647);
    CGS_ASSERT_AT(lpTexture != 0, "lpTexture", CGS_ARTIST_FILE, 648);
    CGS_ASSERT_AT(miMugshotToSaveIndex < KI_NUM_PICTURES, "miMugshotToSaveIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 649);
    CGS_ASSERT_AT(lpTexture->GetTextureSize() == maImageGalleryMugshots[miMugshotToSaveIndex].GetTextureSize(),
               "lpTexture->GetTextureSize() == maImageGalleryMugshots[miMugshotToSaveIndex].GetTextureSize()", CGS_ARTIST_FILE, 650);
    CGS_ASSERT_AT(liFileID >= 0, "liFileID >= 0", CGS_ARTIST_FILE, 651);

    std::memcpy(maImageGalleryMugshots[miMugshotToSaveIndex].GetTexture(), lpTexture->GetTexture(),
                static_cast<size_t>(maImageGalleryMugshots[miMugshotToSaveIndex].GetTextureSize()));

    CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 659);

    // DWARF :645. ImageFileInfo::mbIsCorrupt is never written (no store to 0x5C(r1) before 0x82384A44).
    GameStateModuleIO::SaveImageAndAutoSaveAction lSaveImageAction;
    lSaveImageAction.mImageFileInfo.miId     = liFileID;
    lSaveImageAction.mImageFileInfo.miSize   = maImageGalleryMugshots[miMugshotToSaveIndex].GetTextureSize();
    lSaveImageAction.mImageFileInfo.mpBuffer = maImageGalleryMugshots[miMugshotToSaveIndex].GetTexture();
    lpOutput->GetGameActionQueue()->AddGameAction(lSaveImageAction);

    CGS_ASSERT_AT(maiImagesLockedForSave[miMugshotToSaveIndex] < 0,
               "maiImagesLockedForSave[miMugshotToSaveIndex] < 0", CGS_ARTIST_FILE, 666);
    maiImagesLockedForSave[miMugshotToSaveIndex] = liFileID;
    miMugshotToSaveIndex = (miMugshotToSaveIndex + 1) % KI_NUM_PICTURES;
}

// ---------------------------------------------------------------------------
// HandleImageGalleryRequest -- X360 0x82391C98. Dispatch a gallery UI request.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::HandleImageGalleryRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                          GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpImageGalleryReqEvent != 0, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 687);

    switch (lpImageGalleryReqEvent->meImageGalleryRequest)
    {
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES:
            ProcessNewImageRequest(lpImageGalleryReqEvent);
            break;
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT:
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_LEFT:
            ProcessScrollImagesEvent(lpImageGalleryReqEvent, lpOutput);
            break;
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_ASK_DELETE:
            ProcessAskDeleteRequest(lpImageGalleryReqEvent, lpOutput);
            break;
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_DELETE:
            ProcessDeleteRequest(lpImageGalleryReqEvent, lpOutput);
            break;
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_LOCK:
            ProcessLockRequest(lpImageGalleryReqEvent, lpOutput);
            break;
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_EXPORT:
        {
            CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 739);
            // DWARF cpp:736 liNumMugshots.
            const int32_t liNumMugshots =
                mpProgression->GetNumMugshots(lpImageGalleryReqEvent->meImageGalleryImageType);
            if (lpImageGalleryReqEvent->miImageIndex < liNumMugshots)
            {
                // The X360 dispatches the export through vtable[0] (ProcessExportRequest is virtual).
                ProcessExportRequest(lpImageGalleryReqEvent, lpOutput);
            }
            else
            {
                // Out of range -> reply with the load-complete action rather than exporting.
                CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 748);
                CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 749);
                lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
            }
            break;
        }
        case GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SHOW_GAMERCARD:
            ProcessShowGamerCardRequest(lpImageGalleryReqEvent, lpOutput);
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// ProcessNewImageRequest. Queue a load of the requested image into its gallery slot; with
// the queue full the oldest request is dropped first.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::ProcessNewImageRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent)
{
    CGS_ASSERT_AT(lpImageGalleryReqEvent, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 784);
    CGS_ASSERT_AT(GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES == lpImageGalleryReqEvent->meImageGalleryRequest,
               "GsmIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES == lpImageGalleryReqEvent->meImageGalleryRequest", CGS_ARTIST_FILE, 785);

    ImageLoadRequest lImageLoadRequest;
    lImageLoadRequest.meImageGalleryImageType = lpImageGalleryReqEvent->meImageGalleryImageType;
    lImageLoadRequest.miImageIndex            = lpImageGalleryReqEvent->miImageIndex;
    lImageLoadRequest.miSlotIndex             = lpImageGalleryReqEvent->miSlotIndex;

    if (maImageLoadRequests.GetLength() == static_cast<u32>(KI_NUM_PICTURES))
    {
        maImageLoadRequests.Erase(0);
    }
    maImageLoadRequests.Append(lImageLoadRequest);
}

// ---------------------------------------------------------------------------
// ProcessShowGamerCardRequest -- X360 0x82385D00. Show the captured player's gamercard.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::ProcessShowGamerCardRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                            GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpImageGalleryReqEvent != 0, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 1314);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SHOW_GAMERCARD,
               "GsmIO::E_IMAGE_GALLERY_REQUEST_SHOW_GAMERCARD == lpImageGalleryReqEvent->meImageGalleryRequest", CGS_ARTIST_FILE, 1315);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex < KI_NUM_PICTURES,
               "lpImageGalleryReqEvent->miSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 1316);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex >= 0, "lpImageGalleryReqEvent->miSlotIndex >= 0", CGS_ARTIST_FILE, 1317);
    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 1320);

    BrnProgression::MugshotInfo* lpMugshotInfo = mpProgression->GetMugshotInfo(
        lpImageGalleryReqEvent->meImageGalleryImageType, lpImageGalleryReqEvent->miImageIndex);
    if (lpMugshotInfo != 0)
    {
        // The 8-byte gamercard XUID at MugshotInfo +0x10 (ld r11,0x10(r3)), action 299.
        GameStateModuleIO::ShowGamerCardForXuidAction lShowGamerCardAction;
        lShowGamerCardAction.mu64Xuid = lpMugshotInfo->mUniquePlayerID.mqXuid;

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 1331);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 1332);
        lpOutput->GetGameActionQueue()->AddGameAction(lShowGamerCardAction);

    }
}

// ---------------------------------------------------------------------------
// ProcessAskDeleteRequest -- X360 0x82385210. Confirm-delete: line up a delete if the picture exists.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::ProcessAskDeleteRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                        GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpImageGalleryReqEvent != 0, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 1039);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_ASK_DELETE,
               "GsmIO::E_IMAGE_GALLERY_REQUEST_ASK_DELETE == lpImageGalleryReqEvent->meImageGalleryRequest", CGS_ARTIST_FILE, 1040);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex < KI_NUM_PICTURES,
               "lpImageGalleryReqEvent->miSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 1041);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex >= 0, "lpImageGalleryReqEvent->miSlotIndex >= 0", CGS_ARTIST_FILE, 1042);
    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 1045);

    if (mpProgression->GetMugshotInfo(lpImageGalleryReqEvent->meImageGalleryImageType,
                                                    lpImageGalleryReqEvent->miImageIndex) != 0)
    {
        // DWARF cpp:1048 lShowPopupAction; AddGameAction (BrnGameActions.h:501) inlined.
        GameStateModuleIO::ShowPopupAction lShowPopupAction;
        lShowPopupAction.mPopupId = CgsIDCompress("LineUpDelete");
        lpOutput->GetGameActionQueue()->AddGameAction(lShowPopupAction);
    }
    else
    {
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 1057);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 1058);
        // No DWARF local: the empty action is a temporary (ARTIST posts the never-written byte at
        // sp+0x50, 0x823853A0).
        lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
    }
}

// ---------------------------------------------------------------------------
// ProcessLockRequest -- X360 0x82385040. Toggle a mugshot's locked flag + republish its slot.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::ProcessLockRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                   GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 988);
    CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 989);
    CGS_ASSERT_AT(lpImageGalleryReqEvent != 0, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 990);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_LOCK,
               "GsmIO::E_IMAGE_GALLERY_REQUEST_LOCK == lpImageGalleryReqEvent->meImageGalleryRequest", CGS_ARTIST_FILE, 991);
    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 994);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->meImageGalleryImageType < GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT,
               "lpImageGalleryReqEvent->meImageGalleryImageType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 995);

    // DWARF cpp:986 lbLockStatusUpdated; cpp:1002 lImageInfoAction, cpp:1003 lpMugshotInfo.
    // ProgressionManager::LockOrUnlockMugshot / GetMugshotInfo (BrnProgressionManager.cpp:3981 /
    // :4016) reach the profile's own; ARTIST calls Profile::LockOrUnlockMugshot (0x823711C0) and
    // Profile::GetMugshotInfo (0x82371290) through mpProgression+0x170 (BrnGameStateUnity).
    const bool lbLockStatusUpdated = mpProgression->LockOrUnlockMugshot(
        lpImageGalleryReqEvent->meImageGalleryImageType, lpImageGalleryReqEvent->miImageIndex);
    if (lbLockStatusUpdated)
    {
        GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;
        BrnProgression::MugshotInfo* lpMugshotInfo = mpProgression->GetMugshotInfo(
            lpImageGalleryReqEvent->meImageGalleryImageType, lpImageGalleryReqEvent->miImageIndex);

        lImageInfoAction.mPlayerName    = lpMugshotInfo->mUniquePlayerID;
        lImageInfoAction.miSlotIndex    = lpImageGalleryReqEvent->miSlotIndex;
        lImageInfoAction.mbLocked       = lpMugshotInfo->mbLocked;
        lImageInfoAction.mbHasDeleted   = false;
        lImageInfoAction.mWorldRegion   = lpMugshotInfo->mWorldRegion;
        lImageInfoAction.miNumCaptures  = lpMugshotInfo->miNumCaptures;
        lImageInfoAction.mCaptureDate   = lpMugshotInfo->mCaptureDate;
        lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);
    }

    lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
}

// ---------------------------------------------------------------------------
// ProcessScrollImagesEvent -- X360 0x82384AC0. Scroll the gallery left/right.
// Shuffles the gallery slot textures one place and publishes the freshly-uncovered images.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::ProcessScrollImagesEvent(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                         GameStateModuleIO::OutputBuffer* lpOutput)
{
    // DWARF :813..:821.
    GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;
    s32 liImageIndex;
    s32 liStartImageIndex;
    s32 liEndImageIndex;
    s32 liLoadImageIndex;
    s32 liStartSlotIndex;
    s32 liSlotOffset;
    s32 liSlotIndex;
    s32 liLoadSlot;

    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 823);
    CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 824);
    CGS_ASSERT_AT(lpImageGalleryReqEvent != 0, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 825);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_LEFT
               || lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT,
               "( GsmIO::E_IMAGE_GALLERY_REQUEST_SCROLL_LEFT == lpImageGalleryReqEvent->meImageGalleryRequest ) || "
               "( GsmIO::E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT == lpImageGalleryReqEvent->meImageGalleryRequest )", CGS_ARTIST_FILE, 827);
    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 828);

    mImagesToRenderBitArray.SetAll();

    liSlotOffset = (KI_NUM_PICTURES - 1) - lpImageGalleryReqEvent->miSlotIndex;

    if (lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT)
    {
        liStartImageIndex = lpImageGalleryReqEvent->miImageIndex - liSlotOffset;
        liEndImageIndex   = lpImageGalleryReqEvent->miImageIndex + liSlotOffset;
        liStartSlotIndex  = lpImageGalleryReqEvent->miSlotIndex - liSlotOffset;

        // The slot textures move one place down; the new image enters at the high end.
        for (liSlotIndex = liStartSlotIndex + 1; liSlotIndex < KI_NUM_PICTURES; ++liSlotIndex)
        {
            CGS_ASSERT_AT(liSlotIndex < KI_NUM_PICTURES, "liSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 848);
            CGS_ASSERT_AT(liSlotIndex - 1 >= 0, "liSlotIndex - 1 >= 0", CGS_ARTIST_FILE, 849);
            CgsCore::MemCpy(maImageGalleryMugshots[liSlotIndex - 1].GetTexture(), maImageGalleryMugshots[liSlotIndex].GetTexture(),
                            static_cast<size_t>(maImageGalleryMugshots[liSlotIndex - 1].GetTextureSize()));
        }

        liLoadImageIndex = liEndImageIndex;
        liLoadSlot       = lpImageGalleryReqEvent->miSlotIndex + liSlotOffset;
    }
    else
    {
        liStartImageIndex = lpImageGalleryReqEvent->miImageIndex - liSlotOffset + 1;
        liEndImageIndex   = lpImageGalleryReqEvent->miImageIndex + liSlotOffset + 1;
        liStartSlotIndex  = lpImageGalleryReqEvent->miSlotIndex - liSlotOffset + 1;

        // The slot textures move one place up; the new image enters at the low end.
        for (liSlotIndex = lpImageGalleryReqEvent->miSlotIndex + liSlotOffset; liSlotIndex > 0; --liSlotIndex)
        {
            CGS_ASSERT_AT(liSlotIndex < KI_NUM_PICTURES, "liSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 873);
            CGS_ASSERT_AT(liSlotIndex > 0, "liSlotIndex > 0", CGS_ARTIST_FILE, 874);
            CgsCore::MemCpy(maImageGalleryMugshots[liSlotIndex].GetTexture(), maImageGalleryMugshots[liSlotIndex - 1].GetTexture(),
                            static_cast<size_t>(maImageGalleryMugshots[liSlotIndex - 1].GetTextureSize()));
        }

        liLoadImageIndex = liStartImageIndex - 1;
        liLoadSlot       = liStartSlotIndex - 1;
    }

    for (liImageIndex = liStartImageIndex; liImageIndex < liEndImageIndex; ++liImageIndex, ++liStartSlotIndex)
    {
        CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 893);
        BrnProgression::MugshotInfo* lpImageInfo = mpProgression->GetMugshotInfo(   // DWARF :890
            lpImageGalleryReqEvent->meImageGalleryImageType, liImageIndex);

        if (lpImageInfo != 0)
        {
            GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :899

            CGS_ASSERT_AT(liStartSlotIndex < KI_NUM_PICTURES, "liStartSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 902);
            lImageInfoAction.mPlayerName   = lpImageInfo->mUniquePlayerID;
            lImageInfoAction.miSlotIndex   = liStartSlotIndex;
            lImageInfoAction.mbLocked      = lpImageInfo->mbLocked;
            lImageInfoAction.mCaptureDate  = lpImageInfo->mCaptureDate;
            lImageInfoAction.mWorldRegion  = lpImageInfo->mWorldRegion;
            lImageInfoAction.miNumCaptures = lpImageInfo->miNumCaptures;
            lImageInfoAction.mbHasDeleted  = false;
            lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);
        }
        else
        {
            GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :917

            CGS_ASSERT_AT(liStartSlotIndex < KI_NUM_PICTURES, "liStartSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 920);
            lImageInfoAction.mPlayerName.Clear();
            lImageInfoAction.mCaptureDate.Clear();
            lImageInfoAction.mWorldRegion.Construct(BrnWorld::E_DISTRICT_INVALID);
            lImageInfoAction.miSlotIndex   = liStartSlotIndex;
            lImageInfoAction.mbLocked      = false;
            lImageInfoAction.miNumCaptures = 0;
            lImageInfoAction.mbHasDeleted  = false;
            lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);

            mImagesToRenderBitArray.UnSetBit(static_cast<u32>(liStartSlotIndex));
        }
    }

    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex + liSlotOffset < KI_NUM_PICTURES,
               "lpImageGalleryReqEvent->miSlotIndex + liSlotOffset < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 938);

    if (liLoadImageIndex >= 0
        && mpProgression->GetMugshotInfo(lpImageGalleryReqEvent->meImageGalleryImageType, liLoadImageIndex) != 0)
    {
        ImageLoadRequest lImageLoadRequest;   // DWARF :942

        lImageLoadRequest.miImageIndex            = liLoadImageIndex;
        lImageLoadRequest.miSlotIndex             = liLoadSlot;
        lImageLoadRequest.meImageGalleryImageType = lpImageGalleryReqEvent->meImageGalleryImageType;

        if (maImageLoadRequests.IsFull())
        {
            maImageLoadRequests.Erase(0);
        }
        maImageLoadRequests.Append(lImageLoadRequest);
    }

    // The slot waits for its image; mbHasDeleted is not written here (no store to 0xBD(r1) before 0x82384FF8).
    lImageInfoAction.mPlayerName.Clear();
    lImageInfoAction.mCaptureDate.Clear();
    lImageInfoAction.mWorldRegion.Construct(BrnWorld::E_DISTRICT_INVALID);
    lImageInfoAction.miSlotIndex   = liLoadSlot;
    lImageInfoAction.mbLocked      = false;
    lImageInfoAction.miNumCaptures = 0;
    lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);

    mImagesToRenderBitArray.UnSetBit(static_cast<u32>(liLoadSlot));
}

// ---------------------------------------------------------------------------
// ProcessDeleteRequest -- X360 0x823853B0. Delete a mugshot, shuffle slots, rebuild the bit-set.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::ProcessDeleteRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                     GameStateModuleIO::OutputBuffer* lpOutput)
{
    // DWARF :1076..:1083.
    GameStateModuleIO::ImageGalleryDataAction lDataAction;
    s32 liSlotIndex;
    s32 liFileIDToDelete;
    s32 liIndexOfImageToLoad;
    s32 liImageIndex;
    s32 liNumImages;
    BrnProgression::MugshotInfo* lpMugshotInfo;
    BrnProgression::MugshotInfo* lpNewActiveSlotInfo;

    CGS_ASSERT_AT(lpImageGalleryReqEvent != 0, "lpImageGalleryReqEvent", CGS_ARTIST_FILE, 1085);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->meImageGalleryRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_DELETE,
               "GsmIO::E_IMAGE_GALLERY_REQUEST_DELETE == lpImageGalleryReqEvent->meImageGalleryRequest", CGS_ARTIST_FILE, 1086);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex < KI_NUM_PICTURES,
               "lpImageGalleryReqEvent->miSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 1087);
    CGS_ASSERT_AT(lpImageGalleryReqEvent->miSlotIndex >= 0, "lpImageGalleryReqEvent->miSlotIndex >= 0", CGS_ARTIST_FILE, 1088);
    CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 1091);

    liFileIDToDelete = mpProgression->DeleteMugshot(lpImageGalleryReqEvent->meImageGalleryImageType, lpImageGalleryReqEvent->miImageIndex);

    if (liFileIDToDelete >= 0)
    {
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 1098);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 1099);

        // The images behind the deleted one move down a place.
        liSlotIndex = lpImageGalleryReqEvent->miSlotIndex;
        for (liImageIndex = lpImageGalleryReqEvent->miImageIndex;
             liImageIndex < lpImageGalleryReqEvent->miImageIndex - lpImageGalleryReqEvent->miSlotIndex + KI_NUM_PICTURES;
             ++liImageIndex, ++liSlotIndex)
        {
            lpMugshotInfo = mpProgression->GetMugshotInfo(lpImageGalleryReqEvent->meImageGalleryImageType, liImageIndex);

            if (lpMugshotInfo != 0)
            {
                GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :1113

                CGS_ASSERT_AT(liSlotIndex < KI_NUM_PICTURES, "liSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 1116);
                lImageInfoAction.mPlayerName   = lpMugshotInfo->mUniquePlayerID;
                lImageInfoAction.miSlotIndex   = liSlotIndex;
                lImageInfoAction.mbLocked      = lpMugshotInfo->mbLocked;
                lImageInfoAction.mCaptureDate  = lpMugshotInfo->mCaptureDate;
                lImageInfoAction.mWorldRegion  = lpMugshotInfo->mWorldRegion;
                lImageInfoAction.miNumCaptures = lpMugshotInfo->miNumCaptures;
                lImageInfoAction.mbHasDeleted  = true;
                lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);
            }
            else
            {
                GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :1131

                CGS_ASSERT_AT(liSlotIndex < KI_NUM_PICTURES, "liSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 1134);
                lImageInfoAction.mPlayerName.Clear();
                lImageInfoAction.mCaptureDate.Clear();
                lImageInfoAction.mWorldRegion.Construct(BrnWorld::E_DISTRICT_INVALID);
                lImageInfoAction.miSlotIndex   = liSlotIndex;
                lImageInfoAction.mbLocked      = false;
                lImageInfoAction.miNumCaptures = 0;
                lImageInfoAction.mbHasDeleted  = true;
                lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);
            }
        }

        // Which images the gallery still holds.
        lDataAction.meImageType = lpImageGalleryReqEvent->meImageGalleryImageType;
        lDataAction.mActiveBitArray.UnSetAll();
        CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 1155);
        liNumImages = mpProgression->GetNumMugshots(lpImageGalleryReqEvent->meImageGalleryImageType);
        for (liImageIndex = 0; liImageIndex < liNumImages; ++liImageIndex)
        {
            lDataAction.mActiveBitArray.SetBit(liImageIndex);
        }
        lpOutput->GetGameActionQueue()->AddGameAction(lDataAction);

        for (liSlotIndex = lpImageGalleryReqEvent->miSlotIndex; liSlotIndex < KI_NUM_PICTURES; ++liSlotIndex)
        {
            mImagesToRenderBitArray.UnSetBit(static_cast<u32>(liSlotIndex));
        }

        // The slot textures close the gap, and the last slot is blanked.
        for (liSlotIndex = lpImageGalleryReqEvent->miSlotIndex + 1; liSlotIndex < KI_NUM_PICTURES; ++liSlotIndex)
        {
            CGS_ASSERT_AT(liSlotIndex < KI_NUM_PICTURES, "liSlotIndex < KI_IMAGE_GALLERY_NUM_PICTURES", CGS_ARTIST_FILE, 1172);
            CGS_ASSERT_AT(liSlotIndex - 1 >= 0, "liSlotIndex - 1 >= 0", CGS_ARTIST_FILE, 1173);
            CgsCore::MemCpy(maImageGalleryMugshots[liSlotIndex - 1].GetTexture(), maImageGalleryMugshots[liSlotIndex].GetTexture(),
                            static_cast<size_t>(maImageGalleryMugshots[liSlotIndex - 1].GetTextureSize()));
        }
        maImageGalleryMugshots[KI_NUM_PICTURES - 1].ClearPixels();

        // The image that becomes visible in the last slot.
        liIndexOfImageToLoad = lpImageGalleryReqEvent->miImageIndex - lpImageGalleryReqEvent->miSlotIndex + (KI_NUM_PICTURES - 1);
        lpMugshotInfo = mpProgression->GetMugshotInfo(lpImageGalleryReqEvent->meImageGalleryImageType, liIndexOfImageToLoad);
        if (lpMugshotInfo != 0)
        {
            GameStateModuleIO::LoadImageFilesAction lLoadImageFilesAction;   // DWARF :1195
            s32 liImageIndex;                                                // DWARF :1196

            for (liImageIndex = 0; liImageIndex < KI_NUM_PICTURES; ++liImageIndex)
            {
                lLoadImageFilesAction.maImageFileInfo[liImageIndex].Construct();
            }
            lLoadImageFilesAction.maImageFileInfo[0].miId     = lpMugshotInfo->mu16FileID;
            lLoadImageFilesAction.maImageFileInfo[0].miSize   = maImageGalleryMugshots[KI_NUM_PICTURES - 1].GetTextureSize();
            lLoadImageFilesAction.maImageFileInfo[0].mpBuffer = maImageGalleryMugshots[KI_NUM_PICTURES - 1].GetTexture();
            maLoadedImagesToSlotMapping[0] = KI_NUM_PICTURES - 1;
            lpOutput->GetGameActionQueue()->AddGameAction(lLoadImageFilesAction);
        }
        else
        {
            lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
        }

        lpNewActiveSlotInfo = mpProgression->GetMugshotInfo(lpImageGalleryReqEvent->meImageGalleryImageType, lpImageGalleryReqEvent->miImageIndex);
        if (lpNewActiveSlotInfo != 0)
        {
            for (liSlotIndex = lpImageGalleryReqEvent->miSlotIndex; liSlotIndex < KI_NUM_PICTURES - 1; ++liSlotIndex)
            {
                mImagesToRenderBitArray.SetBit(static_cast<u32>(liSlotIndex));
            }
        }
    }
    else
    {
        lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
    }
}

// ---------------------------------------------------------------------------
// UpdateNewImageRequests -- X360 0x82383F90. Service pending image loads; publish each loaded slot.
// ---------------------------------------------------------------------------
void GameStateImageManagerBase::UpdateNewImageRequests(GameStateModuleIO::OutputBuffer* lpOutput)
{
    // DWARF :282..:284.
    GameStateModuleIO::LoadImageFilesAction lLoadImageFilesAction;
    s32 liNumImagesToLoad;
    s32 liIndex;

    CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 286);
    CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 287);

    liNumImagesToLoad = 0;
    for (liIndex = 0; liIndex < KI_NUM_PICTURES; ++liIndex)
    {
        lLoadImageFilesAction.maImageFileInfo[liIndex].miId     = -1;
        lLoadImageFilesAction.maImageFileInfo[liIndex].miSize   = 0;
        lLoadImageFilesAction.maImageFileInfo[liIndex].mpBuffer = 0;
    }

    for (liIndex = 0; liIndex < static_cast<s32>(maImageLoadRequests.GetLength()); ++liIndex)
    {
        const ImageLoadRequest& lImageLoadRequest = maImageLoadRequests[static_cast<u32>(liIndex)];   // DWARF :302

        mImagesToRenderBitArray.UnSetBit(static_cast<u32>(lImageLoadRequest.miSlotIndex));

        if (lImageLoadRequest.miImageIndex < 0)
        {
            GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :311

            lImageInfoAction.mPlayerName.Clear();
            lImageInfoAction.mCaptureDate.Clear();
            lImageInfoAction.mWorldRegion.Construct(BrnWorld::E_DISTRICT_INVALID);
            lImageInfoAction.miSlotIndex   = lImageLoadRequest.miSlotIndex;
            lImageInfoAction.mbLocked      = false;
            lImageInfoAction.miNumCaptures = 0;
            lImageInfoAction.mbHasDeleted  = false;
            lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);
        }
        else
        {
            CGS_ASSERT_AT(mpProgression != 0, "mpProgression", CGS_ARTIST_FILE, 330);
            CGS_ASSERT_AT(lImageLoadRequest.meImageGalleryImageType < GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT,
                       "lImageLoadRequest.meImageGalleryImageType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 331);

            BrnProgression::MugshotInfo* lpMugshotInfo = mpProgression->GetMugshotInfo(
                lImageLoadRequest.meImageGalleryImageType, lImageLoadRequest.miImageIndex);   // DWARF :328

            if (lpMugshotInfo == 0)
            {
                GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :338

                lImageInfoAction.mPlayerName.Clear();
                lImageInfoAction.mCaptureDate.Clear();
                lImageInfoAction.mWorldRegion.Construct(BrnWorld::E_DISTRICT_INVALID);
                lImageInfoAction.miSlotIndex   = lImageLoadRequest.miSlotIndex;
                lImageInfoAction.mbLocked      = false;
                lImageInfoAction.miNumCaptures = 0;
                lImageInfoAction.mbHasDeleted  = false;
                lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);
            }
            else
            {
                GameStateModuleIO::ImageGalleryImageInfoAction lImageInfoAction;   // DWARF :355

                lImageInfoAction.mPlayerName   = lpMugshotInfo->mUniquePlayerID;
                lImageInfoAction.miSlotIndex   = lImageLoadRequest.miSlotIndex;
                lImageInfoAction.mbLocked      = lpMugshotInfo->mbLocked;
                lImageInfoAction.mCaptureDate  = lpMugshotInfo->mCaptureDate;
                lImageInfoAction.mWorldRegion  = lpMugshotInfo->mWorldRegion;
                lImageInfoAction.miNumCaptures = lpMugshotInfo->miNumCaptures;
                lImageInfoAction.mbHasDeleted  = false;
                lpOutput->GetGameActionQueue()->AddGameAction(lImageInfoAction);

                maLoadedImagesToSlotMapping[liNumImagesToLoad] = lImageLoadRequest.miSlotIndex;

                lLoadImageFilesAction.maImageFileInfo[liNumImagesToLoad].miId = lpMugshotInfo->mu16FileID;
                lLoadImageFilesAction.maImageFileInfo[liNumImagesToLoad].miSize =
                    maImageGalleryMugshots[lImageLoadRequest.miSlotIndex].GetTextureSize();
                lLoadImageFilesAction.maImageFileInfo[liNumImagesToLoad].mpBuffer =
                    maImageGalleryMugshots[lImageLoadRequest.miSlotIndex].GetTexture();
                ++liNumImagesToLoad;
            }
        }
    }

    if (!mbLoadInProgress)
    {
        if (liNumImagesToLoad > 0)
        {
            lpOutput->GetGameActionQueue()->AddGameAction(lLoadImageFilesAction);
            maImageLoadRequests.Clear();
            mbLoadInProgress = true;
        }

        if (maImageLoadRequests.GetLength() != 0 && liNumImagesToLoad == 0)
        {
            maImageLoadRequests.Clear();
            lpOutput->GetGameActionQueue()->AddGameAction(GameStateModuleIO::ImageGalleryLoadCompleteAction());
        }
    }
}

} // namespace BrnGameState

// FOLDED FROM BrnGameStateImageManagerBase_wBT_01.cpp
// BrnGameState::GameStateImageManagerBase -- lifecycle (Construct / Destruct / Prepare).
//
// The owning GameStateModule embeds the manager at gsm+0x2D4B0 and calls Construct (right after
// StreetManager::Construct, with the progression manager), Prepare (stage 24, with heap allocator
// 0x1B) and Destruct (early in GameStateModule::Destruct).

#include "GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnGameState
{

// Cache the progression manager and clear every slot.
void GameStateImageManagerBase::Construct(BrnProgression::ProgressionManager* lpProgression)
{
    CGS_ASSERT_AT(lpProgression != 0, "lpProgression", CGS_ARTIST_FILE, 69);

    mpProgression       = lpProgression;        // this+0xB8
    miMugshotToSaveIndex = 0;                    // this+0xAC
    maImageLoadRequests.Clear();                 // this+0x80 count word -> 0
    mbLoadInProgress    = false;                 // this+0xBC
    mImagesToRenderBitArray.Construct();
    mImagesToRenderBitArray.UnSetAll();          // ARTIST 0x8236D784/88. DecFIGS calls both at 0x245204.

    // this+0x84: maLoadedImagesToSlotMapping[i] = 0; this+0x90: maiImagesLockedForSave[i] = -1.
    for (s32 liIndex = 0; liIndex < KI_IMAGE_GALLERY_NUM_PICTURES; ++liIndex)
    {
        maLoadedImagesToSlotMapping[liIndex] = 0;
        maiImagesLockedForSave[liIndex]      = -1;
    }

    // this+0x08: construct each gallery mugshot texture.
    for (s32 liIndex = 0; liIndex < KI_IMAGE_GALLERY_NUM_PICTURES; ++liIndex)
    {
        maImageGalleryMugshots[liIndex].Construct();
    }
}

// Destruct each texture and re-clear every slot.
void GameStateImageManagerBase::Destruct()
{
    for (s32 liIndex = 0; liIndex < KI_IMAGE_GALLERY_NUM_PICTURES; ++liIndex)
    {
        maImageGalleryMugshots[liIndex].Destruct();
    }

    for (s32 liIndex = 0; liIndex < KI_IMAGE_GALLERY_NUM_PICTURES; ++liIndex)
    {
        maLoadedImagesToSlotMapping[liIndex] = 0;
        maiImagesLockedForSave[liIndex]      = -1;
    }

    miMugshotToSaveIndex = 0;
    mImagesToRenderBitArray.UnSetAll();
    mImagesToRenderBitArray.Destruct();          // ARTIST 0x8236D83C/40. DecFIGS calls both at 0x245308.
    mbLoadInProgress     = false;
    maImageLoadRequests.Clear();
    mpProgression        = 0;
}

// Allocate and zero the three 160x120 DXT1 gallery mugshot textures out of the given heap.
bool GameStateImageManagerBase::Prepare(CgsMemory::HeapMalloc* lpHeapMalloc)
{
    for (s32 liIndex = 0; liIndex < KI_IMAGE_GALLERY_NUM_PICTURES; ++liIndex)
    {
        CgsNetwork::NetworkTexture& lTexture = maImageGalleryMugshots[liIndex];
        lTexture.Prepare(lpHeapMalloc, 160, 120, renderengine::PIXELFORMAT_DXT1);
        lTexture.ClearPixels();
    }

    mImagesToRenderBitArray.UnSetAll(); // this+0xB0 = 0
    return true;
}

// The base export handler does nothing: the only slot of the vtable the module's constructor
// installs at gsm+0x2D4B0 is the image's shared empty return.
void GameStateImageManagerBase::ProcessExportRequest(const ImageGalleryRequestEvent* lpImageGalleryReqEvent,
                                                     GameStateModuleIO::OutputBuffer* lpOutput)
{
    (void)lpImageGalleryReqEvent;
    (void)lpOutput;
}

}

#undef CGS_ARTIST_FILE
