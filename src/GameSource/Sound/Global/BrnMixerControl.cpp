#include "GameSource/Sound/Global/BrnMixerControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"   // E_SOUNDMESSAGE_*
#include "GameShared/GameClasses/Sound/Playback/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsBinaryFileResource.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemCpy
#include "GameShared/GameClasses/Sound/CgsMemBase.h"
#include <cstring>
#define CGS_ARTIST_CGSHANDLE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsHandle.h"
// The unity path ARTIST's asserts name (string 0x820B40D0).
#define BRN_MIXERCONTROL_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnMixerControl.cpp"

// =============================================================================
// BrnSound::Logic::MixerControl — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnMixerControl.h for the
// inheritance rationale and the X360-32-bit-vs-host-64-bit offset note.
//
// This TU's recon'd function set is exactly two entries:
//   `vector deleting destructor'              @ 0x826BAED8
//   `vector deleting destructor' adjustor{4}  @ 0x826BAED0
// (the second is a compiler-generated thunk; see note).
//
// dep_flags: none un-homed for THIS TU. The destructor teardown touches only the
// committed BrnEffectControl base members (meDetachState / mbResourcesReady /
// meAttachState, all pinned BY NAME). The (a2 & 1) deallocation tail dispatches
// the global sound allocator (off_82FFB954); that allocator vtable is not homed
// here, so the `delete` half of the X360 vector deleting destructor is left to the
// host toolchain (same treatment as the CameraControl / BrnEffectControl siblings).
// =============================================================================

namespace BrnSound
{
namespace Logic
{

// DWARF BrnMixerControl.cpp:43..:45 and :48..:50: file-scope `const char *` variables (no `extern` in the dump: internal
// linkage). ARTIST keeps them in .data, the surround triplet at 0x82F2CE30 and the stereo triplet at 0x82F2CE3C, and
// SetupLoadData reloads each pointer from there (0x820A9B6C / 0x820A9B54 / 0x820A9B38 and 0x820A9B18 / 0x820A9B04 /
// 0x820A9AEC are the strings).
static const char* KPC_NICOTINE_BUNDLE_SURROUND = "Sound\\NicotineAssetSurround.bundle";
static const char* KPC_NICOTINE_ASSET_SURROUND = "NicotineAssetSurround";
static const char* KPC_NICOTINE_SNAPSHOT_ASSET_SURROUND = "NicotineAssetSurround.mss";

static const char* KPC_NICOTINE_BUNDLE_STEREO = "Sound\\NicotineAssetMain.bundle";
static const char* KPC_NICOTINE_ASSET_STEREO = "NicotineAssetMain";
static const char* KPC_NICOTINE_SNAPSHOT_ASSET_STEREO = "NicotineAssetMain.mss";

CgsSound::Logic::EffectControl* MixerControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) MixerControl();
    else
        return new (sTypeInfo.typeName, true) MixerControl();
}

// ARTIST 0x82F2F87C: {0x0, "MixerControl", BrnEffectControl, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> MixerControl::sTypeInfo(
    0, "MixerControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &MixerControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* MixerControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* MixerControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* MixerControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}


void MixerControl::SetupLoadData()
{
    // DWARF lists no local here: the audio mode is read through the handle's asserted dereference (CgsHandle.h:305), once.
    if (GetBrnLogicModule()->GetPlaybackModule().GetEnvironment().GetAudioMode() ==
        CgsSound::Playback::Environment::E_AUDIO_MODE_SURROUND)
    {
        mpcNicotineBundle = KPC_NICOTINE_BUNDLE_SURROUND;
        mpcNicotineAsset = KPC_NICOTINE_ASSET_SURROUND;
        mpcNicotineSnapshotAsset = KPC_NICOTINE_SNAPSHOT_ASSET_SURROUND;
    }
    else
    {
        mpcNicotineBundle = KPC_NICOTINE_BUNDLE_STEREO;
        mpcNicotineAsset = KPC_NICOTINE_ASSET_STEREO;
        mpcNicotineSnapshotAsset = KPC_NICOTINE_SNAPSHOT_ASSET_STEREO;
    }

    static_cast<BrnSound::Logic::IResourceRequester*>(this)->LoadAsset(
        mpcNicotineBundle, mpcNicotineAsset, ResourceRegistrar::E_DATA);
    static_cast<BrnSound::Logic::IResourceRequester*>(this)->LoadAsset(
        mpcNicotineBundle, mpcNicotineSnapshotAsset, ResourceRegistrar::E_DATA);
}

bool MixerControl::Attach()
{
    mCachedSettings.miMusicVolume = 8;
    mCachedSettings.miSFXVolume = 8;
    CgsSound::Logic::EffectBase::Attach();
    mpMixerData = 0;
    RestartMixer();
    return true;
}

void MixerControl::UpdateParams(f32)
{
    const BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule);
    const BrnSound::Logic::FrameInformation& lrFrame = lpModule->GetFrameInformation();

    SetMixerInputValue(0, lrFrame.IsImpactTime() ? 0x7FFF : 0);
    SetMixerInputValue(1, lrFrame.IsCrashing() ? 0x7FFF : 0);
    SetMixerInputValue(2, (lrFrame.maPaused.IsZero() || lrFrame.mbInReplay) ? 0 : 0x7FFF);
    SetMixerInputValue(3, 0x7FFF * mCachedSettings.miMusicVolume / 11);
    SetMixerInputValue(4, 0x7FFF * mCachedSettings.miSFXVolume / 11);
}

// DWARF BrnMixerControl.cpp:156; the assert (cpp:163) names the parameter lpMessageHeader and is a
// tripwire only (ARTIST 0x826D24DC reads the id again with no null test). The id dispatch is a
// switch (ARTIST tests 12 then 43, RestartMixer's block first).
void MixerControl::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(( lpMessageHeader ) && ( lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_SETTINGS || lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_RESTART_MIXER ),
        "( lpMessageHeader ) && ( lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_SETTINGS || lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_RESTART_MIXER )",
        BRN_MIXERCONTROL_CPP_FILE, 163);

    switch (lpMessageHeader->GetEventId())
    {
    case E_SOUNDMESSAGE_SETTINGS:
        mCachedSettings =
            static_cast<const CgsSound::Io::Message<GuiEventAudioSettings>*>(lpMessageHeader)->mData;
        break;
    case E_SOUNDMESSAGE_RESTART_MIXER:
        RestartMixer();
        break;
    }
}

// DWARF BrnMixerControl.cpp:193..:228, locals lMixMapResource :196, lMixMapResourceHandle :197, lSnapshotResourceHandle :215,
// lpResource :216 and lpSnapshotData :218. ARTIST 0x826BB098.
void MixerControl::RestartMixer()
{
    CgsResource::ResourcePtr<CgsResource::BinaryFileResource> lMixMapResource;
    CgsResource::ResourceHandle lMixMapResourceHandle = GetAsset(mpcNicotineBundle, mpcNicotineAsset);
    lMixMapResource = lMixMapResourceHandle;

    if (mpMixerData)                                                                        // :202
        CgsSound::MemBase::GetAllocator()->Free(rw::Resource(mpMixerData));

    mpMixerData = static_cast<u8*>(CgsSound::MemBase::GetAllocator()->Alloc(
        lMixMapResource->GetDataSize(), "MixerMapData", 0, 16));                            // :207
    CgsCore::MemCpy(mpMixerData, lMixMapResource->GetData(), lMixMapResource->GetDataSize());

    GetLogicModule()->GetEnvironment().GetDynamicMixer().DestroyMap();                      // :211
    GetLogicModule()->GetEnvironment().GetDynamicMixer().InitMap(reinterpret_cast<int*>(mpMixerData));   // :212

    CgsResource::ResourceHandle lSnapshotResourceHandle = GetAsset(mpcNicotineBundle, mpcNicotineSnapshotAsset);
    const CgsResource::SmallResource* lpResource = lSnapshotResourceHandle.GetResource();
    const CgsResource::BinaryFileResource* lpSnapshotData =
        static_cast<const CgsResource::BinaryFileResource*>(lpResource->GetMemoryResource());
    GetLogicModule()->GetEnvironment().GetDynamicMixer().InitSnapshots(const_cast<void*>(lpSnapshotData->GetData()));   // :221
    GetLogicModule()->GetEnvironment().GetDynamicMixer().SetSnapshot(0, true);              // :224
    GetLogicModule()->GetEnvironment().GetDynamicMixer().ProcessMixMap(0.16f /* 0x82097A3C */);   // :226
}

// ---------------------------------------------------------------------------
// ~MixerControl  @ 0x826BAED8  (the X360 `vector deleting destructor')
//
//   stw  off_820AEA6C, 0(this)   ; primary (MixerControl) vptr settle
//   stw  off_820AEA38, 4(this)   ; (transient) base IResourceRequester vptr
//   li   r7, 3 ; stw r7, 0x28(this) ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  off_820AA820, 4(this)   ; final IResourceRequester sub-object vptr
//   stb  0, 0x31(this)           ; mbResourcesReady = false
//   stw  0, 0x24(this)           ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { ... deallocate via off_82FFB954 }
//   return this
//
// The vptr stores are the compiler-emitted devirtualization of the destructor
// base sub-objects; the observable member teardown is the inherited
// BrnEffectControl teardown (meDetachState/mbResourcesReady/meAttachState). The
// destructor itself is implicit (DWARF BrnMixerControl.h:36, no line).
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// `vector deleting destructor' adjustor{4}  @ 0x826BAED0
//
//   0x826BAED0  addi r3, r3, -4
//   0x826BAED4  b    BrnSound::Logic::MixerControl::`vector deleting destructor'
//
// The IResourceRequester sub-object (the second base of BrnEffectControl) lives
// at this+4; a delete through an IResourceRequester* enters here, recovers the
// primary MixerControl `this` (this - 4), and forwards to the real destructor. In
// reconstructed C++ this thunk is generated by the compiler from BrnEffectControl's
// multiple-inheritance vtable layout (the virtual destructor declared in the header
// is reached through the IResourceRequester base), so no hand-written body is
// emitted.
// FLAG: thunk reproduced structurally by the inheritance declaration in the header
// (MixerControl : public BrnEffectControl); not a hand-bodied function.
// ---------------------------------------------------------------------------

} // namespace Logic
} // namespace BrnSound
