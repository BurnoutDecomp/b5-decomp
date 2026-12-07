#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"   // GuiEventControllerSettings / GuiEventGameOptionsSettings

#include <cstddef>
#include <cstring>   // memmove

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"       // CgsDev::StrStreamBase (ValidateProfile mismatch log)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"          // CgsDev::Log::gpDebugPrint, Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue<4096,16> (the recovered load-complete queue)

// Asserts pass CGS_ARTIST_FILE, ARTIST's spelling (a string literal, as the original's __FILE__ is).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiOptionsDataProfile.cpp"
#define CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiOptionsDataProfile.h"

namespace BrnGui
{

// ---------------------------------------------------------------------------
// Construct
//
// Zeroes/initialises the profile to its defaults. The X360 body:
//   - miVersionNumber = KI_VERSION_NUMBER (12)
//   - clears the three trax FastBitArray<128> sets (SetAll then immediately the
//     ctor loop leaves them all-ones / -1 fields -- the asm stores 0xFFFFFFFF.. )
//   - default-constructs the created/received OnlineSaveRoute tables and the
//     DirectorProfileData
//   - mMusicVolume = mSFXVolume = KI_DEFAULT_*_VOLUME (8), miVoipVolume = 10
//   - mBrightness = mContrast = 50
//   - meTraxPlayOrderMode = 0
//   - mbSixAxisShowtime = mbTips = mbForceFeedback = true; mbSixAxisSteering = mbIsLocked = false
//
// The created and received route tables are initialized with their original
// empty-event/default-option state, then both saved-route counts are cleared.
// ARTIST824FF7AC..824FF870 supplies the inlined table constructors and counts.
// ---------------------------------------------------------------------------
void OptionsDataProfile::Construct()
{
    // DWARF lists one loop index for the function (liIndex), shared by both option-array loops.
    s32 liIndex;

    // The FIRST thing the X360 body does (0x824FF568 `li r10, 0xC` / 0x824FF574
    // `stw r10, 0(r20)`): stamp the version word. GuiCache::Construct @0x82505860 runs
    // this over the live options block, and ProfileManager::ReadProfileData @0x824FF298
    // memcpy's that live block into the stored image -- so this store is what makes a
    // FIRST boot (no save on the memory unit) present a version-current options segment
    // to ValidateProfiles. It was missing, which is why a fresh PC boot logged
    // "Options Data Profile version mismatch, expected 12, got 0".
    miVersionNumber = KI_VERSION_NUMBER;

    mTraxAvailableInFreeBurn.Construct();
    mTraxAvailableInEvents.Construct();
    mTraxFullyPlayed.Construct();
    mTraxAvailableInFreeBurn.SetAll();
    mTraxAvailableInEvents.SetAll();
    mTraxFullyPlayed.SetAll();

    // Statement order from the PS3 line table (BrnGuiOptionsDataProfile.cpp:53..:63).
    meTraxPlayOrderMode             = GuiEventAudioTraxPlayOrder::E_TRAX_PLAY_ORDER_MODE_DEFAULT;
    meCameraFeedSetting = BrnNetwork::BrnNetworkModuleIO::CAMERA_USER_ON; // asm: stw r10(1), 0x7364

    mMusicVolume = KI_DEFAULT_MUSIC_VOLUME;   // 8
    mSFXVolume   = KI_DEFAULT_SFX_VOLUME;     // 8
    mBrightness  = KI_DEFAULT_BRIGHTNESS;     // 50
    mContrast    = KI_DEFAULT_CONTRAST;       // 50

    miLastPictureParadiseMusicIndex = 0;   // asm: stw r31(0),  0x7348
    miLastPlayedSongIndex           = -1;  // asm: stw r19(-1), 0x7344
    miVoipVolume = KI_DEFAULT_VOIP_VOLUME;    // 10

    for (liIndex = 0; liIndex < KI_MAX_CREATED_ONLINE_GAME_OPTIONS; ++liIndex)
        maCreatedOnlineGameOptions[liIndex].Construct();
    for (liIndex = 0; liIndex < KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS; ++liIndex)
        maReceivedOnlineGameOptions[liIndex].Construct();
    miNumCreatedOnlineGameOptions = 0;
    miNumReceivedOnlineGameOptions = 0;

    mbIsNewsUnread      = false;
    mbSixAxisShowtime   = true;
    mbSixAxisSteering   = false;  // asm: stb r31(0), 0x736A
    mbForceFeedback     = true;   // asm: stb r10(1), 0x736B
    mbTips              = true;
    mbDefaultGameCamera = 1;
    mbIsLocked          = false;
}

// ---------------------------------------------------------------------------
// ValidateProfile  @0x824EFF58
//
// Version-check the loaded options profile: the +0x0 version word must equal
// KI_VERSION_NUMBER (12). On mismatch, log "Options Data Profile version
// mismatch, expected 12, got <v>" (gated on message filter bit 0) and fail.
// ---------------------------------------------------------------------------
bool OptionsDataProfile::ValidateProfile()
{
    using namespace CgsDev;

    const s32 liVersion = miVersionNumber;   // lwz r29, 0(r3)

    // The mismatch arm returns inside the if (ARTIST beq to the shared `return true` tail).
    if (liVersion != KI_VERSION_NUMBER)
    {
        if ((Message::gxMessageFilterFlags & 1) != 0)
        {
            *Log::gpDebugPrint
                << "Options Data Profile version mismatch, expected "
                << KI_VERSION_NUMBER
                << ", got "
                << liVersion
                << "\n";
        }
        return false;
    }

    return true;
}

// ---------------------------------------------------------------------------
// Trax availability bit sets
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetTraxAvailableInFreeBurn(const EATraxArrayType* lpTraxAvailable)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 305 /* ARTIST 0x824F0010 */);
    mTraxAvailableInFreeBurn = *lpTraxAvailable;
}

OptionsDataProfile::EATraxArrayType* OptionsDataProfile::GetTraxAvailableInFreeBurn()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 321 /* ARTIST 0x824F0080 */);
    return &mTraxAvailableInFreeBurn;
}

void OptionsDataProfile::SetTraxAvailableInEvents(const EATraxArrayType* lpTraxAvailable)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 338 /* ARTIST 0x824F00E0 */);
    mTraxAvailableInEvents = *lpTraxAvailable;
}

OptionsDataProfile::EATraxArrayType* OptionsDataProfile::GetTraxAvailableInEvents()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 354 /* ARTIST 0x824F0150 */);
    return &mTraxAvailableInEvents;
}

void OptionsDataProfile::SetTraxRemaining(const EATraxArrayType* lpTraxRemaining)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 371 /* ARTIST 0x824F01B0 */);
    mTraxFullyPlayed = *lpTraxRemaining;
}

// ---------------------------------------------------------------------------
// Last-played track index (+0x7344)
//
// Declared since this class landed but never DEFINED, so its one caller could not
// be written -- AlwaysAvailableComponentsManager's EATrax case 502, which records
// the track the player just moved to. The X360 has no out-of-line symbol for it:
// the console inlines the store at 0x825099C8 (`stw r11, 0x7344(r31)` on the
// profile reached as GuiCache+0xB878), which pins both the offset and the
// semantics. Written in the same shape as every other setter on this class.
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetLastPlayedSongIndex(s32 liIndex)
{
    CGS_ASSERT(false == mbIsLocked, "false == mbIsLocked");
    miLastPlayedSongIndex = liIndex;
}

// ---------------------------------------------------------------------------
// Trax play-order mode
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetTraxPlayOrderMode(GuiEventAudioTraxPlayOrder::ETraxPlayOrderMode lePlayOrderMode)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 404 /* ARTIST 0x824F0228 */);
    meTraxPlayOrderMode = lePlayOrderMode;
}

GuiEventAudioTraxPlayOrder::ETraxPlayOrderMode OptionsDataProfile::GetTraxPlayOrderMode()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 418 /* ARTIST 0x824F0288 */);
    return meTraxPlayOrderMode;
}

// ---------------------------------------------------------------------------
// Camera feed
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetCameraFeed(BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions leCameraFeedSetting)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 434 /* ARTIST 0x824F02E8 */);
    meCameraFeedSetting = leCameraFeedSetting;
}

BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions OptionsDataProfile::GetCameraFeed()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 450 /* ARTIST 0x824F0348 */);
    return meCameraFeedSetting;
}

// ---------------------------------------------------------------------------
// Default game camera (stored as a 4-byte 0/1 flag)
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetDefaultGameCamera(bool lbDefaultGameCamera)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 466 /* ARTIST 0x824F03A8 */);
    mbDefaultGameCamera = lbDefaultGameCamera ? 1 : 0;
}

bool OptionsDataProfile::GetDefaultGameCamera()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 482 /* ARTIST 0x824F0418 */);
    return mbDefaultGameCamera == 1;
}

// ---------------------------------------------------------------------------
// VOIP volume
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetVoipVolume(s32 liVolume)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 627 /* ARTIST 0x824F0788 */);
    miVoipVolume = liVolume;
}

s32 OptionsDataProfile::GetVoipVolume()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 640 /* ARTIST 0x824F07E8 */);
    return miVoipVolume;
}

// ---------------------------------------------------------------------------
// Music volume
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetMusicVolume(s32 liVolume)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 653 /* ARTIST 0x824F0848 */);
    mMusicVolume = liVolume;
}

s32 OptionsDataProfile::GetMusicVolume()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 666 /* ARTIST 0x824F08A8 */);
    return mMusicVolume;
}

// ---------------------------------------------------------------------------
// SFX volume
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetSFXVolume(s32 liVolume)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 679 /* ARTIST 0x824F0908 */);
    mSFXVolume = liVolume;
}

s32 OptionsDataProfile::GetSFXVolume()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 692 /* ARTIST 0x824F0968 */);
    return mSFXVolume;
}

// ---------------------------------------------------------------------------
// Brightness (clamped/validated to [KI_MIN_BRIGHTNESS, KI_MAX_BRIGHTNESS])
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetBrightness(s32 liNewBrightnessSetting)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 710 /* ARTIST 0x824F09C8 */);
    CGS_ASSERT_AT(liNewBrightnessSetting >= KI_MIN_BRIGHTNESS,
        "lNewBrightnessSetting >= KI_MIN_BRIGHTNESS", CGS_ARTIST_FILE, 712 /* ARTIST 0x824F09EC */);

    CGS_ASSERT_AT(liNewBrightnessSetting <= KI_MAX_BRIGHTNESS,
        "lNewBrightnessSetting <= KI_MAX_BRIGHTNESS", CGS_ARTIST_FILE, 713 /* ARTIST 0x824F0A10 */);

    mBrightness = liNewBrightnessSetting;
}

s32 OptionsDataProfile::GetBrightness() const
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 731 /* ARTIST 0x824F0A64 */);
    CGS_ASSERT_AT(mBrightness >= KI_MIN_BRIGHTNESS,
        "mBrightness >= KI_MIN_BRIGHTNESS", CGS_ARTIST_FILE, 733 /* ARTIST 0x824F0A8C */);

    CGS_ASSERT_AT(mBrightness <= KI_MAX_BRIGHTNESS,
        "mBrightness <= KI_MAX_BRIGHTNESS", CGS_ARTIST_FILE, 734 /* ARTIST 0x824F0AB4 */);

    return mBrightness;
}

// ---------------------------------------------------------------------------
// Contrast (clamped/validated to [KI_MIN_CONTRAST, KI_MAX_CONTRAST])
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetContrast(s32 liNewContrastSetting)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 753 /* ARTIST 0x824F0B18 */);
    CGS_ASSERT_AT(liNewContrastSetting >= KI_MIN_CONTRAST,
        "lNewContrastSetting >= KI_MIN_CONTRAST", CGS_ARTIST_FILE, 755 /* ARTIST 0x824F0B3C */);

    CGS_ASSERT_AT(liNewContrastSetting <= KI_MAX_CONTRAST,
        "lNewContrastSetting <= KI_MAX_CONTRAST", CGS_ARTIST_FILE, 756 /* ARTIST 0x824F0B60 */);

    mContrast = liNewContrastSetting;
}

s32 OptionsDataProfile::GetContrast() const
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 774 /* ARTIST 0x824F0BB4 */);
    CGS_ASSERT_AT(mContrast >= KI_MIN_CONTRAST,
        "mContrast >= KI_MIN_CONTRAST", CGS_ARTIST_FILE, 776 /* ARTIST 0x824F0BDC */);

    CGS_ASSERT_AT(mContrast <= KI_MAX_CONTRAST,
        "mContrast <= KI_MAX_CONTRAST", CGS_ARTIST_FILE, 777 /* ARTIST 0x824F0C04 */);

    return mContrast;
}

// ---------------------------------------------------------------------------
// Six-axis showtime / steering
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetSixAxisShowtime(bool lbSixAxisShowtime)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 500 /* ARTIST 0x824F0488 */);
    mbSixAxisShowtime = lbSixAxisShowtime;
}

bool OptionsDataProfile::GetSixAxisShowtime()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 516 /* ARTIST 0x824F04E8 */);
    return mbSixAxisShowtime;
}

void OptionsDataProfile::SetSixAxisSteering(bool lbSixAxisSteering)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 532 /* ARTIST 0x824F0548 */);
    mbSixAxisSteering = lbSixAxisSteering;
}

bool OptionsDataProfile::GetSixAxisSteering()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 548 /* ARTIST 0x824F05A8 */);
    return mbSixAxisSteering;
}

// ---------------------------------------------------------------------------
// Force feedback
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetForceFeedback(bool lbForceFeedback)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 564 /* ARTIST 0x824F0608 */);
    mbForceFeedback = lbForceFeedback;
}

bool OptionsDataProfile::GetForceFeedback()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 580 /* ARTIST 0x824F0668 */);
    return mbForceFeedback;
}

// ---------------------------------------------------------------------------
// Tips
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetTips(bool lbTips)
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 598 /* ARTIST 0x824F06C8 */);
    mbTips = lbTips;
}

bool OptionsDataProfile::GetTips()
{
    CGS_ASSERT_AT(false == mbIsLocked,
        "false == mbIsLocked", CGS_ARTIST_FILE, 614 /* ARTIST 0x824F0728 */);
    return mbTips;
}

// ---------------------------------------------------------------------------
// Online game options — received table
//
// GetReceivedOnlineGameOptions: read entry liIndex of the received route table
// (base +0x3988, stride 0x5C0) back out into game params. The X360 asserts the
// cache/params pointers and that the index is in [0, 10). The index-range asserts
// stream the offending index into the assert buffer; per the assert convention
// they collapse to a single CGS_ASSERT with the constant message prefix.
// ---------------------------------------------------------------------------
void OptionsDataProfile::GetReceivedOnlineGameOptions(s32 liIndex, GuiCache* lpGuiCache,
                                                      GuiEventNetworkGameParams* lpParams) const
{
    CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 632 /* ARTIST 0x82482320 */);
    CGS_ASSERT_AT(lpParams, "lpParams", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 633);
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "Invalid Received online game options index of " << liIndex << "\n",
                         CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 634);
    CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS,
                         "Invalid Received online game options index of " << liIndex << "\n", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 635);

    maReceivedOnlineGameOptions[liIndex].SetToGameParams(lpGuiCache, lpParams);
}

// ---------------------------------------------------------------------------
// Online game options — created table
//
// SetCreatedOnlineGameOptions: store game params into entry liIndex of the created
// route table (base +0x8, stride 0x5C0). After writing, if the index reaches or
// exceeds the current count, bump the count and assert it is exactly liIndex+1.
// ---------------------------------------------------------------------------
void OptionsDataProfile::SetCreatedOnlineGameOptions(s32 liIndex, GuiCache* lpGuiCache,
                                                     const GuiEventNetworkGameParams* lpOptions)
{
    CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 667 /* ARTIST 0x824824D0 */);
    CGS_ASSERT_AT(lpOptions, "lpOptions", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 668);
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "Invalid Created online game options index of " << liIndex << "\n",
                         CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 669);
    CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_CREATED_ONLINE_GAME_OPTIONS,
                         "Invalid Created online game options index of " << liIndex << "\n", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 670);

    maCreatedOnlineGameOptions[liIndex].SetFromGameParams(lpGuiCache, lpOptions);

    if (liIndex >= miNumCreatedOnlineGameOptions)
    {
        ++miNumCreatedOnlineGameOptions;
        CGS_ASSERT_AT(miNumCreatedOnlineGameOptions == (liIndex + 1),
                      "miNumCreatedOnlineGameOptions == (liIndex+1)", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 676);
    }
}

// ---------------------------------------------------------------------------
// Online game options — append received
//
// AddReceivedOnlineGameOptions: shift the received route table (base +0x3988,
// stride 0x5C0) up by one slot to make room at the front (memmove of 9 entries =
// 0x33C0 bytes from slot 0 to slot 1), write the new entry into slot 0, then bump
// the received count (capped at KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS).
// ---------------------------------------------------------------------------
void OptionsDataProfile::AddReceivedOnlineGameOptions(GuiCache* lpCache,
                                                      const GuiEventNetworkGameParams* lpParams)
{
    CGS_ASSERT_AT(lpCache,
        "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 693 /* ARTIST 0x824826C0 */);
    CGS_ASSERT_AT(lpParams,
        "lpOptions", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 694 /* ARTIST 0x824826E4 */);

    memmove(&maReceivedOnlineGameOptions[1], &maReceivedOnlineGameOptions[0],
            sizeof(OnlineSaveRoute) * (KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS - 1));

    maReceivedOnlineGameOptions[0].SetFromGameParams(lpCache, lpParams);

    if (miNumReceivedOnlineGameOptions < KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS)
        ++miNumReceivedOnlineGameOptions;
}

// ---------------------------------------------------------------------------
// Compile-time layout pin: every offset here is X360-asm-authoritative.
// ---------------------------------------------------------------------------
void OptionsDataProfile::_AssertLayout()
{
    CGS_STATIC_ASSERT((sizeof(EATraxArrayType) == 16), "EATraxArrayType must be a 128-bit (16-byte) bit set");

    // Online-game-option route tables: stride 0x5C0, created @+0x8, received @+0x3988,
    // num counters @+0x7308/+0x730C (all X360-asm-authoritative).
    CGS_STATIC_ASSERT((sizeof(OnlineSaveRoute) == 0x5C0), "OnlineSaveRoute stride must be 0x5C0");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, maCreatedOnlineGameOptions)    == 0x0008), "maCreatedOnlineGameOptions @ 0x0008");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, maReceivedOnlineGameOptions)   == 0x3988), "maReceivedOnlineGameOptions @ 0x3988");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, miNumCreatedOnlineGameOptions) == 0x7308), "miNumCreatedOnlineGameOptions @ 0x7308");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, miNumReceivedOnlineGameOptions) == 0x730C), "miNumReceivedOnlineGameOptions @ 0x730C");

    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mTraxAvailableInFreeBurn) == 0x7310), "mTraxAvailableInFreeBurn @ 0x7310");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mTraxAvailableInEvents)   == 0x7320), "mTraxAvailableInEvents @ 0x7320");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mTraxFullyPlayed)         == 0x7330), "mTraxFullyPlayed @ 0x7330");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, meTraxPlayOrderMode)      == 0x7340), "meTraxPlayOrderMode @ 0x7340");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mbDefaultGameCamera)      == 0x734C), "mbDefaultGameCamera @ 0x734C");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mBrightness)              == 0x7350), "mBrightness @ 0x7350");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mContrast)                == 0x7354), "mContrast @ 0x7354");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, miVoipVolume)             == 0x7358), "miVoipVolume @ 0x7358");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mMusicVolume)             == 0x735C), "mMusicVolume @ 0x735C");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mSFXVolume)               == 0x7360), "mSFXVolume @ 0x7360");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, meCameraFeedSetting)      == 0x7364), "meCameraFeedSetting @ 0x7364");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mbSixAxisShowtime)        == 0x7369), "mbSixAxisShowtime @ 0x7369");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mbSixAxisSteering)        == 0x736A), "mbSixAxisSteering @ 0x736A");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mbForceFeedback)          == 0x736B), "mbForceFeedback @ 0x736B");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mbTips)                   == 0x736D), "mbTips @ 0x736D");
    CGS_STATIC_ASSERT((offsetof(OptionsDataProfile, mbIsLocked)               == 0x736E), "mbIsLocked @ 0x736E");
}

// ---------------------------------------------------------------------------
// OnlineSaveRoute::OnlineSaveRouteEvent::Construct  @0x824EBD18
//   Store the event id / junction id / landmark count and copy liNumLandmarks
//   CgsID (u64) landmark indices into maLandmarkIndices[].
// ---------------------------------------------------------------------------
void OptionsDataProfile::OnlineSaveRoute::OnlineSaveRouteEvent::Construct(
    s32 liEventID, u32 luJunctionID, CgsID* lpaLandmarks, s32 liNumLandmarks)
{
    CGS_ASSERT_AT(liNumLandmarks <= KI_MAX_LANDMARKS_IN_MODE,
        "liNumLandmarks <= KI_MAX_LANDMARKS_IN_MODE",
            CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 798 /* ARTIST 0x824EBD48 */);


    miEventID      = liEventID;      // +0x88
    mJunctionId    = luJunctionID;   // +0x80
    miNumLandmarks = liNumLandmarks; // +0x84

    for (s32 li = 0; li < miNumLandmarks; ++li)
    {
        maLandmarkIndices[li] = lpaLandmarks[li];
    }
}

// ---------------------------------------------------------------------------
// OnlineSaveRoute::OnlineSaveRouteEvent::GetLandmark  @0x824EBDA8
//   Bounds-checked read of maLandmarkIndices[liIndex].
// ---------------------------------------------------------------------------
CgsID OptionsDataProfile::OnlineSaveRoute::OnlineSaveRouteEvent::GetLandmark(s32 liIndex) const
{
    // ARTIST 0x824EBDA8: header lines 877 / 878 (DWARF h:748 / :749 each hold a StrStream local).
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "liIndex=" << liIndex, CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 877);
    CGS_ASSERT_STREAM_AT(liIndex < GetNumLandmarks(),
                         "liIndex=" << liIndex << " GetNumLandmarks()=" << GetNumLandmarks(), CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 878);

    return maLandmarkIndices[liIndex]; // +0x00 + liIndex*8
}

// ARTIST824FF7AC..824FF868 inlines this DWARF-declared constructor
// for each created/received slot. Landmark storage remains untouched.
void OptionsDataProfile::OnlineSaveRoute::Construct()
{
    for (s32 liEvent = 0; liEvent < 10; ++liEvent)
        maEvents[liEvent].Construct(0, 0, 0, 0);

    meGameMode = BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE;
    miNumRounds = 1;
    miVehicleClass = 9;
    miNumRunnerCrashes = 3;
    meBoostType = BrnNetwork::E_BOOST_TYPE_NORMAL;
    meVehicleChoice = BrnNetwork::E_VEHICLE_CHOICE_DEFAULT;
    mbInfiniteBoost = true;
    mbTrafficOn = true;
    mbTrafficCheckingOn = true;
    miTimeLimit = 0;
}

// ARTIST82507448: persist stable landmark IDs and junction IDs, resolving
// the live route's landmark indices and traffic-light trigger at save time.
void OptionsDataProfile::OnlineSaveRoute::SetFromGameParams(
    GuiCache* lpCache, const GuiEventNetworkGameParams* lpParams)
{
    for (s32 liRound = 0; liRound < lpParams->miNumRounds; ++liRound)
    {
        const GuiEventNetworkGameParams::Event& lrEvent = lpParams->maEvents[liRound];
        CgsID laLandmarkIds[OnlineSaveRouteEvent::KI_MAX_LANDMARKS_IN_MODE];
        for (s32 liLandmark = 0; liLandmark < lrEvent.GetNumLandmarks(); ++liLandmark)
        {
            GuiEventUpdateSatNav::SatNavIconInfo lInfo;
            lpCache->GetLandmarkInfoFromIndex(lrEvent.GetLandmark(liLandmark), &lInfo);
            laLandmarkIds[liLandmark] = lInfo.GetCgsId();
        }
        const s32 liNumLandmarks = lrEvent.GetNumLandmarks();
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            lpCache->GetEventStartInfoFromLightTriggerID(lrEvent.GetTrafficLightTriggerId());
        maEvents[liRound].Construct(lrEvent.GetEventID(), lpStart->GetJunctionID(),
                                    laLandmarkIds, liNumLandmarks);
    }

    meGameMode = static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lpParams->meGameMode);
    miNumRounds = lpParams->miNumRounds;
    miVehicleClass = lpParams->miVehicleClass;
    miNumRunnerCrashes = lpParams->miNumRunnerCrashes;
    meBoostType = static_cast<BrnNetwork::EBoostType>(lpParams->meBoostType);
    meVehicleChoice = static_cast<BrnNetwork::EVehicleChoice>(lpParams->meVehicleChoice);
    mbInfiniteBoost = lpParams->mbInfiniteBoost;
    mbTrafficOn = lpParams->mbTrafficOn;
    mbTrafficCheckingOn = lpParams->mbTrafficCheckingOn;
    miTimeLimit = lpParams->miTimeLimit;
}

// ARTIST82507570: resolve the persisted identities against the current cache.
// Previous mode, security and ranked are outside the saved-route record.
void OptionsDataProfile::OnlineSaveRoute::SetToGameParams(
    GuiCache* lpCache, GuiEventNetworkGameParams* lpParams) const
{
    for (s32 liRound = 0; liRound < miNumRounds; ++liRound)
    {
        const OnlineSaveRouteEvent& lrEvent = maEvents[liRound];
        BrnGameState::LandmarkIndex laLandmarks[OnlineSaveRouteEvent::KI_MAX_LANDMARKS_IN_MODE];
        for (s32 liLandmark = 0; liLandmark < lrEvent.GetNumLandmarks(); ++liLandmark)
        {
            GuiEventUpdateSatNav::SatNavIconInfo lInfo;
            lpCache->GetLandmarkInfoFromID(lrEvent.GetLandmark(liLandmark), &lInfo);
            laLandmarks[liLandmark] = BrnGameState::LandmarkIndex(lInfo.GetLandmarkIndexHalf());
        }
        const s32 liNumLandmarks = lrEvent.GetNumLandmarks();
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            lpCache->GetEventStartInfoFromJunctionID(lrEvent.GetJunctionID());
        lpParams->maEvents[liRound].Construct(lrEvent.GetEventID(), lpStart->GetLightTriggerID(),
                                             laLandmarks, liNumLandmarks);
    }

    lpParams->meGameMode = meGameMode;
    lpParams->miNumRounds = miNumRounds;
    lpParams->miVehicleClass = miVehicleClass;
    lpParams->miNumRunnerCrashes = miNumRunnerCrashes;
    lpParams->meBoostType = meBoostType;
    lpParams->meVehicleChoice = meVehicleChoice;
    lpParams->mbInfiniteBoost = mbInfiniteBoost;
    lpParams->mbTrafficOn = mbTrafficOn;
    lpParams->mbTrafficCheckingOn = mbTrafficCheckingOn;
    lpParams->miTimeLimit = miTimeLimit;
}

// ---------------------------------------------------------------------------
// NotifyOtherModulesLoadComplete  @0x82511098
//
// Post the loaded profile's settings to the other modules as one burst of GUI
// events on the caller's load-complete queue. The X360 record shapes / event
// ids / wire sizes, straight from the asm:
//   458 (0x1CA, 32B) : { mTraxAvailableInFreeBurn, mTraxAvailableInEvents }
//   459 (0x1CB, 24B) : { mTraxFullyPlayed, miLastPlayedSongIndex,
//                        miLastPictureParadiseMusicIndex }
//   463 (0x1CF,  8B) : { mMusicVolume, mSFXVolume }
//   -- assert "false == mbIsLocked" (cpp:640) --
//   474 (0x1DA,  4B) : miVoipVolume
//   462 (0x1CE,  4B) : meTraxPlayOrderMode
//   475 (0x1DB,  4B) : mbDefaultGameCamera (the 4-byte flag word)
//   472 (0x1D8,  3B) : { mbSixAxisShowtime, mbSixAxisSteering, mbForceFeedback }
//   473 (0x1D9,  1B) : mbTips
//   278 (0x116,  4B) : meCameraFeedSetting
//
// The parameter arrives as the header's opaque BrnGui::GuiEventQueueSmall
// forward; the real object is the CgsGui small queue (a CgsModule::
// VariableEventQueue<4096,16> -- ScreenLoading::ApplyOptionsDataProfileSettings
// constructs exactly that and bridges the pointer). Recovered here the same way
// the GUI states recover their opaque in-queues.
// ---------------------------------------------------------------------------
void OptionsDataProfile::NotifyOtherModulesLoadComplete(GuiEventQueueSmall* lpQueue)
{
    typedef CgsModule::VariableEventQueue<4096, 16> LoadCompleteQueue;
    LoadCompleteQueue* lpOutQueue = reinterpret_cast<LoadCompleteQueue*>(lpQueue);

    // 458: both trax-availability sets (two 16-byte FastBitArray<128> payloads).
    {
        struct TraxAvailableRecord
        {
            EATraxArrayType mFreeBurn;
            EATraxArrayType mEvents;
        };
        TraxAvailableRecord lRecord;
        lRecord.mFreeBurn = mTraxAvailableInFreeBurn;
        lRecord.mEvents   = mTraxAvailableInEvents;
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lRecord), 458, 32);
    }

    // 459: the fully-played set plus the two last-played indices.
    {
        struct TraxPlayedRecord
        {
            EATraxArrayType mFullyPlayed;
            s32             miLastPlayedSongIndex;
            s32             miLastPictureParadiseMusicIndex;
        };
        TraxPlayedRecord lRecord;
        lRecord.mFullyPlayed                    = mTraxFullyPlayed;
        lRecord.miLastPlayedSongIndex           = miLastPlayedSongIndex;
        lRecord.miLastPictureParadiseMusicIndex = miLastPictureParadiseMusicIndex;
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lRecord), 459, 24);
    }

    // 463: the music/SFX volume pair.
    {
        s32 laiVolumes[2] = { mMusicVolume, mSFXVolume };
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(laiVolumes), 463, 8);
    }

    CGS_ASSERT_AT(false == mbIsLocked, "false == mbIsLocked", CGS_ARTIST_FILE, 640 /* ARTIST 0x82511174 */);   // cpp:640

    // The scalar settings, one event each (X360 wire sizes).
    {
        s32 liValue = miVoipVolume;
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&liValue), 474, 4);

        liValue = static_cast<s32>(meTraxPlayOrderMode);
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&liValue), 462, 4);

        liValue = mbDefaultGameCamera;
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&liValue), 475, 4);
    }

    // 472: the three controller-behaviour bytes (DWARF cpp:276 lControllerSettingsEvent).
    {
        GuiEventControllerSettings lControllerSettingsEvent;
        lControllerSettingsEvent.mbSixAxisShowtime = mbSixAxisShowtime;
        lControllerSettingsEvent.mbSixAxisSteering = mbSixAxisSteering;
        lControllerSettingsEvent.mbForceFeedback   = mbForceFeedback;
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lControllerSettingsEvent),
                             lControllerSettingsEvent.GetEventType(), sizeof(lControllerSettingsEvent));
    }

    // 473: the tips byte (DWARF cpp:283 lGameOptionsSettings).
    {
        GuiEventGameOptionsSettings lGameOptionsSettings;
        lGameOptionsSettings.mbGameTips = mbTips;
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lGameOptionsSettings),
                             lGameOptionsSettings.GetEventType(), sizeof(lGameOptionsSettings));
    }

    // 278: the camera-feed selection.
    {
        s32 liCameraFeed = static_cast<s32>(meCameraFeedSetting);
        lpOutQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&liCameraFeed), 278, 4);
    }
}

} // namespace BrnGui

// FOLDED FROM BrnGuiOptionsDataProfile_wS34_00.cpp
// BrnGuiOptionsDataProfile_wS34_00.cpp -- OptionsDataProfile accessors the online screens reach
// (BrnGuiOptionsDataProfile.cpp family).

#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

namespace BrnGui
{
    // read entry liIndex of the created route table back out into game params.
    // The index-range asserts stream the offending index; lowered to the constant prefix.
    void OptionsDataProfile::GetCreatedOnlineGameOptions(s32 liIndex, GuiCache* lpGuiCache,
                                                         GuiEventNetworkGameParams* lpParams) const
    {
        CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 611 /* ARTIST 0x82482170 */);
        CGS_ASSERT_AT(lpParams, "lpParams", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 612);
        CGS_ASSERT_STREAM_AT(liIndex >= 0, "Invalid Created online game options index of " << liIndex << "\n",
                             CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 613);
        CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_CREATED_ONLINE_GAME_OPTIONS,
                             "Invalid Created online game options index of " << liIndex << "\n", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 614);

        maCreatedOnlineGameOptions[liIndex].SetToGameParams(lpGuiCache, lpParams);
    }
}
