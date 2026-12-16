#pragma once
#include <cstddef>
#include "GameSource/Director/Camera/Utils/BrnTempBoostResponder.h"
#include "GameSource/Director/Camera/Utils/BrnSpeedResponder.h"
#include "GameSource/Director/Camera/Camera.h"

namespace BrnDirector
{
// The recorded replay frame the three frame methods read (BrnReplays::DirectorSerialiser's 384-byte static layout:
// KI_STATIC_LAYOUT_SIZE). PROVISIONAL NAME: no DWARF/PS3/SDK name found for the type (ARTIST's asserts call the
// parameter `lpDirectorSerialiserFrame`). Searched again: the DWARF dump declares no DirectorSerialiser and no
// ReplayDirector (only its sibling channels' layouts: BrnReplays::DirectorBridgeStaticLayout, GameModuleStaticLayout
// and RaceCarStaticLayout), and the PS3 DecFIGS export names and the recovered PS3 symbol tables hold none of the
// three identifiers. The members are the ones ARTIST reads, at its offsets: the camera image the
// serialiser writes (+0x000), the car asset's attribute key (+0x160, named by the assert text at 0x8200AED0), and the
// boost, speed and handbrake values copied by DirectorModule::Update.
struct DirectorSerialiserFrame
{
    Camera::Camera mCamera;                   // +0x000 (0x160)
    u64            mCarBaseAssetAttribsKey;   // +0x160
    // ARTIST 0x822754CC..0x82275504 copies the boost responder's two words
    // and the adjacent speed responder. Playback uses the saved parametric time.
    Camera::Utils::TempCameraBoostResponder mTempCameraBoostResponder; // +0x168
    Camera::Utils::SpeedResponder mSpeedResponder;                     // +0x170
    f32            mfLastHandbrakeTime;       // +0x174
    u8             maUnread178[8];            // +0x178 (not read by the director)
};

#if defined(D_PLATFORM_X360)
CGS_STATIC_ASSERT((sizeof(DirectorSerialiserFrame) == 0x180), "native DirectorSerialiserFrame extent");
CGS_STATIC_ASSERT((offsetof(DirectorSerialiserFrame, mCarBaseAssetAttribsKey) == 0x160), "native frame key");
CGS_STATIC_ASSERT((offsetof(DirectorSerialiserFrame, mTempCameraBoostResponder) == 0x168), "native frame boost");
CGS_STATIC_ASSERT((offsetof(DirectorSerialiserFrame, mSpeedResponder) == 0x170), "native frame speed");
CGS_STATIC_ASSERT((offsetof(DirectorSerialiserFrame, mfLastHandbrakeTime) == 0x174), "native frame handbrake time");
#endif
}
