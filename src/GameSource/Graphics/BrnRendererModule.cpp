// The unit's constants follow this order in ARTIST (0x8203B704..0x8203BA6F).
#include "rw/rwcore_structs.h"                                              // 0x8203B6B0
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "rw/math/fpu/constants.h"                                          // 0x8203B6C8
#include "rw/rwcore_structs.h"                                              // 0x8203B6B0
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "rw/math/fpu/constants.h"                                          // 0x8203B6C8
#include "GameShared/GameClasses/System/Resource/CgsSmallResourcePS3.h"     // 0x8203B704
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"                     // 0x8203B710
#include "GameSource/Graphics/BrnCoronaManager.h"                           // 0x8203B714
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"                        // 0x8203B718
#include "GameShared/GameClasses/Graphics/CgsCamera.h"                      // 0x8203B838
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"              // 0x8203B83C, the vehicle physics
#include "GameSource/Network/Parameters/BrnNetworkPlayerParams.h"           // 0x8203B8F4
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"  // 0x8203B8F8
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h" // its reader keeps 0x8203B8FC
#include "GameSource/Director/Camera/Camera.h"                              // 0x8203B914
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"             // 0x8203B91C
#include "GameSource/Physics/DeformationManager/BrnDeformationConstants.h"  // 0x8203B928
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"  // 0x8203B930
#include "SDKs/Packages/ICE/ICEController.hpp"                              // 0x8203B950
#include "GameSource/Graphics/BrnRendererModule.h"
#include "GameSource/Graphics/BrnAntiAliasTiling.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
#include "GameSource/Game/BrnGlobalCpuMonitors.h"
#include "GameSource/Effects/EffectsModule.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelbuffer.h"
#include "GameSource/Resource/BrnResourceAllocator.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include "SDKs/EATech/eajobs/jobs.h"
#include "GameSource/Graphics/PostFx/BrnPostFx.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/PerfMon/Gpu/CgsPerfMonGpu.h"
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Graphics/CgsRenderTarget.h"
#include "GameShared/GameClasses/Graphics/CgsPerformanceTracker.h"
#include "GameShared/GameClasses/Graphics/Dispatch/CgsTextureScopeTable.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/statehelper.h"
#include "rw/rwcore_general_alloc.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include <cstring>
#include <cstdio>
#include <xgraphics.h>
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp"
#define CGS_ARTIST_BRNRENDERERMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp"

// ARTIST 0x82FAEDD0, zero in the image: DWARF's class static (cpp:234, PS3 _ZN17BrnRendererModule28mbIsRenderingAtFullFrameRateE),
// shared with Render's present-interval change check.
bool BrnRendererModule::mbIsRenderingAtFullFrameRate;

// ARTIST 0x8203BA70..0x8203D26F: four ramps of three 256-entry channels in one run (0x1800 bytes, no reference between them).
// Construct sets the first (0x8240BEC4). No build names the table.
static const D3DGAMMARAMP kaGammaRamps[4] =
{
    {
        {
            0x0000, 0x0200, 0x0300, 0x0500, 0x0700, 0x0800, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1000, 0x1200, 0x1400, 0x1500, 0x1600, 0x1800,
            0x1900, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2A00,
            0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3A00,
            0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4600, 0x4700, 0x4800, 0x4900,
            0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00, 0x5000, 0x5100, 0x5200, 0x5300, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900, 0x5A00,
            0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00,
            0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00,
            0x7B00, 0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00,
            0x8B00, 0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9500, 0x9600, 0x9700, 0x9800, 0x9900, 0x9A00,
            0x9B00, 0x9C00, 0x9C00, 0x9D00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600, 0xA700, 0xA800, 0xA900,
            0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAD00, 0xAE00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500, 0xB600, 0xB700, 0xB800,
            0xB900, 0xBA00, 0xBA00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC400, 0xC500, 0xC600,
            0xC700, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400, 0xD500,
            0xD600, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDE00, 0xDF00, 0xE000, 0xE100, 0xE200, 0xE300,
            0xE400, 0xE500, 0xE600, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xED00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100,
            0xF200, 0xF300, 0xF400, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0200, 0x0300, 0x0500, 0x0700, 0x0800, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1000, 0x1200, 0x1400, 0x1500, 0x1600, 0x1800,
            0x1900, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2A00,
            0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3A00,
            0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4600, 0x4700, 0x4800, 0x4900,
            0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00, 0x5000, 0x5100, 0x5200, 0x5300, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900, 0x5A00,
            0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00,
            0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00,
            0x7B00, 0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00,
            0x8B00, 0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9500, 0x9600, 0x9700, 0x9800, 0x9900, 0x9A00,
            0x9B00, 0x9C00, 0x9C00, 0x9D00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600, 0xA700, 0xA800, 0xA900,
            0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAD00, 0xAE00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500, 0xB600, 0xB700, 0xB800,
            0xB900, 0xBA00, 0xBA00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC400, 0xC500, 0xC600,
            0xC700, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400, 0xD500,
            0xD600, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDE00, 0xDF00, 0xE000, 0xE100, 0xE200, 0xE300,
            0xE400, 0xE500, 0xE600, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xED00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100,
            0xF200, 0xF300, 0xF400, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0200, 0x0300, 0x0500, 0x0700, 0x0800, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1000, 0x1200, 0x1400, 0x1500, 0x1600, 0x1800,
            0x1900, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2A00,
            0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3A00,
            0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4600, 0x4700, 0x4800, 0x4900,
            0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00, 0x5000, 0x5100, 0x5200, 0x5300, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900, 0x5A00,
            0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00,
            0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00,
            0x7B00, 0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00,
            0x8B00, 0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9500, 0x9600, 0x9700, 0x9800, 0x9900, 0x9A00,
            0x9B00, 0x9C00, 0x9C00, 0x9D00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600, 0xA700, 0xA800, 0xA900,
            0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAD00, 0xAE00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500, 0xB600, 0xB700, 0xB800,
            0xB900, 0xBA00, 0xBA00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC400, 0xC500, 0xC600,
            0xC700, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400, 0xD500,
            0xD600, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDE00, 0xDF00, 0xE000, 0xE100, 0xE200, 0xE300,
            0xE400, 0xE500, 0xE600, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xED00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100,
            0xF200, 0xF300, 0xF400, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
    },
    {
        {
            0x0000, 0x0100, 0x0200, 0x0300, 0x0400, 0x0500, 0x0600, 0x0700, 0x0800, 0x0900, 0x0A00, 0x0B00, 0x0C00, 0x0D00, 0x0E00, 0x0F00,
            0x1000, 0x1100, 0x1200, 0x1300, 0x1400, 0x1500, 0x1600, 0x1700, 0x1800, 0x1900, 0x1A00, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x1F00,
            0x2000, 0x2100, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000,
            0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3800, 0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100,
            0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00, 0x5000, 0x5100, 0x5200,
            0x5300, 0x5400, 0x5500, 0x5600, 0x5800, 0x5900, 0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300,
            0x6400, 0x6500, 0x6600, 0x6800, 0x6900, 0x6A00, 0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400,
            0x7500, 0x7600, 0x7700, 0x7800, 0x7A00, 0x7B00, 0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500,
            0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00, 0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9600,
            0x9700, 0x9800, 0x9900, 0x9A00, 0x9B00, 0x9C00, 0x9D00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600,
            0xA700, 0xA800, 0xA900, 0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAE00, 0xAF00, 0xB000, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500,
            0xB600, 0xB700, 0xB800, 0xB900, 0xBA00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC500,
            0xC600, 0xC700, 0xC800, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400,
            0xD500, 0xD500, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xE000, 0xE000, 0xE100, 0xE200,
            0xE300, 0xE400, 0xE500, 0xE600, 0xE700, 0xE800, 0xE900, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100,
            0xF200, 0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0100, 0x0200, 0x0300, 0x0400, 0x0500, 0x0600, 0x0700, 0x0800, 0x0900, 0x0A00, 0x0B00, 0x0C00, 0x0D00, 0x0E00, 0x0F00,
            0x1000, 0x1100, 0x1200, 0x1300, 0x1400, 0x1500, 0x1600, 0x1700, 0x1800, 0x1900, 0x1A00, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x1F00,
            0x2000, 0x2100, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000,
            0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3800, 0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100,
            0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00, 0x5000, 0x5100, 0x5200,
            0x5300, 0x5400, 0x5500, 0x5600, 0x5800, 0x5900, 0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300,
            0x6400, 0x6500, 0x6600, 0x6800, 0x6900, 0x6A00, 0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400,
            0x7500, 0x7600, 0x7700, 0x7800, 0x7A00, 0x7B00, 0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500,
            0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00, 0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9600,
            0x9700, 0x9800, 0x9900, 0x9A00, 0x9B00, 0x9C00, 0x9D00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600,
            0xA700, 0xA800, 0xA900, 0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAE00, 0xAF00, 0xB000, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500,
            0xB600, 0xB700, 0xB800, 0xB900, 0xBA00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC500,
            0xC600, 0xC700, 0xC800, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400,
            0xD500, 0xD500, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xE000, 0xE000, 0xE100, 0xE200,
            0xE300, 0xE400, 0xE500, 0xE600, 0xE700, 0xE800, 0xE900, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100,
            0xF200, 0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0100, 0x0200, 0x0300, 0x0400, 0x0500, 0x0600, 0x0700, 0x0800, 0x0900, 0x0A00, 0x0B00, 0x0C00, 0x0D00, 0x0E00, 0x0F00,
            0x1000, 0x1100, 0x1200, 0x1300, 0x1400, 0x1500, 0x1600, 0x1700, 0x1800, 0x1900, 0x1A00, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x1F00,
            0x2000, 0x2100, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000,
            0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3800, 0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100,
            0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00, 0x5000, 0x5100, 0x5200,
            0x5300, 0x5400, 0x5500, 0x5600, 0x5800, 0x5900, 0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300,
            0x6400, 0x6500, 0x6600, 0x6800, 0x6900, 0x6A00, 0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400,
            0x7500, 0x7600, 0x7700, 0x7800, 0x7A00, 0x7B00, 0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500,
            0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00, 0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9600,
            0x9700, 0x9800, 0x9900, 0x9A00, 0x9B00, 0x9C00, 0x9D00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600,
            0xA700, 0xA800, 0xA900, 0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAE00, 0xAF00, 0xB000, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500,
            0xB600, 0xB700, 0xB800, 0xB900, 0xBA00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC500,
            0xC600, 0xC700, 0xC800, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400,
            0xD500, 0xD500, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xE000, 0xE000, 0xE100, 0xE200,
            0xE300, 0xE400, 0xE500, 0xE600, 0xE700, 0xE800, 0xE900, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100,
            0xF200, 0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
    },
    {
        {
            0x0000, 0x0200, 0x0400, 0x0600, 0x0800, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1100, 0x1300, 0x1500, 0x1600, 0x1800, 0x1A00, 0x1B00,
            0x1D00, 0x1E00, 0x2000, 0x2100, 0x2200, 0x2400, 0x2500, 0x2600, 0x2700, 0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00,
            0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00,
            0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4800, 0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00,
            0x5000, 0x5100, 0x5200, 0x5300, 0x5400, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900, 0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00,
            0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00, 0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00,
            0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00, 0x7B00, 0x7C00, 0x7D00, 0x7E00,
            0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00, 0x8C00, 0x8D00, 0x8E00,
            0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9500, 0x9600, 0x9700, 0x9700, 0x9800, 0x9900, 0x9A00, 0x9B00, 0x9C00, 0x9D00,
            0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA500, 0xA600, 0xA700, 0xA800, 0xA900, 0xAA00, 0xAB00, 0xAC00,
            0xAD00, 0xAE00, 0xAF00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500, 0xB600, 0xB700, 0xB800, 0xB800, 0xB900, 0xBA00,
            0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC500, 0xC600, 0xC700, 0xC700, 0xC800,
            0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400, 0xD400, 0xD500, 0xD600,
            0xD700, 0xD800, 0xD900, 0xDA00, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xE000, 0xE000, 0xE100, 0xE200, 0xE300, 0xE400,
            0xE500, 0xE600, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100, 0xF100,
            0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFC00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0200, 0x0400, 0x0600, 0x0800, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1100, 0x1300, 0x1500, 0x1600, 0x1800, 0x1A00, 0x1B00,
            0x1D00, 0x1E00, 0x2000, 0x2100, 0x2200, 0x2400, 0x2500, 0x2600, 0x2700, 0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00,
            0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00,
            0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4800, 0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00,
            0x5000, 0x5100, 0x5200, 0x5300, 0x5400, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900, 0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00,
            0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00, 0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00,
            0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00, 0x7B00, 0x7C00, 0x7D00, 0x7E00,
            0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00, 0x8C00, 0x8D00, 0x8E00,
            0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9500, 0x9600, 0x9700, 0x9700, 0x9800, 0x9900, 0x9A00, 0x9B00, 0x9C00, 0x9D00,
            0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA500, 0xA600, 0xA700, 0xA800, 0xA900, 0xAA00, 0xAB00, 0xAC00,
            0xAD00, 0xAE00, 0xAF00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500, 0xB600, 0xB700, 0xB800, 0xB800, 0xB900, 0xBA00,
            0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC500, 0xC600, 0xC700, 0xC700, 0xC800,
            0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400, 0xD400, 0xD500, 0xD600,
            0xD700, 0xD800, 0xD900, 0xDA00, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xE000, 0xE000, 0xE100, 0xE200, 0xE300, 0xE400,
            0xE500, 0xE600, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100, 0xF100,
            0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFC00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0200, 0x0400, 0x0600, 0x0800, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1100, 0x1300, 0x1500, 0x1600, 0x1800, 0x1A00, 0x1B00,
            0x1D00, 0x1E00, 0x2000, 0x2100, 0x2200, 0x2400, 0x2500, 0x2600, 0x2700, 0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00,
            0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00,
            0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4800, 0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4E00, 0x4F00,
            0x5000, 0x5100, 0x5200, 0x5300, 0x5400, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900, 0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5E00, 0x5F00,
            0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00, 0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x6F00,
            0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00, 0x7B00, 0x7C00, 0x7D00, 0x7E00,
            0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00, 0x8C00, 0x8D00, 0x8E00,
            0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9500, 0x9600, 0x9700, 0x9700, 0x9800, 0x9900, 0x9A00, 0x9B00, 0x9C00, 0x9D00,
            0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA500, 0xA600, 0xA700, 0xA800, 0xA900, 0xAA00, 0xAB00, 0xAC00,
            0xAD00, 0xAE00, 0xAF00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB500, 0xB600, 0xB700, 0xB800, 0xB800, 0xB900, 0xBA00,
            0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC000, 0xC100, 0xC200, 0xC300, 0xC400, 0xC500, 0xC600, 0xC700, 0xC700, 0xC800,
            0xC900, 0xCA00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300, 0xD400, 0xD400, 0xD500, 0xD600,
            0xD700, 0xD800, 0xD900, 0xDA00, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xE000, 0xE000, 0xE100, 0xE200, 0xE300, 0xE400,
            0xE500, 0xE600, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEC00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000, 0xF100, 0xF100,
            0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF700, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFC00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
    },
    {
        {
            0x0000, 0x0200, 0x0300, 0x0500, 0x0700, 0x0900, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1100, 0x1200, 0x1300, 0x1500, 0x1600, 0x1700,
            0x1900, 0x1A00, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x1F00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800,
            0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800,
            0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4800,
            0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4F00, 0x5000, 0x5100, 0x5200, 0x5300, 0x5400, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900,
            0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00,
            0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00, 0x7B00,
            0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00,
            0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9400, 0x9500, 0x9600, 0x9700, 0x9800, 0x9900, 0x9A00,
            0x9B00, 0x9C00, 0x9D00, 0x9E00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600, 0xA600, 0xA700, 0xA800,
            0xA900, 0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAE00, 0xAE00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB400, 0xB500, 0xB600,
            0xB700, 0xB800, 0xB900, 0xBA00, 0xBB00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC300, 0xC400,
            0xC500, 0xC600, 0xC700, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300,
            0xD400, 0xD500, 0xD500, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xDF00, 0xE000, 0xE100,
            0xE200, 0xE300, 0xE400, 0xE500, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEB00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000,
            0xF100, 0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0200, 0x0300, 0x0500, 0x0700, 0x0900, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1100, 0x1200, 0x1300, 0x1500, 0x1600, 0x1700,
            0x1900, 0x1A00, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x1F00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800,
            0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800,
            0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4800,
            0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4F00, 0x5000, 0x5100, 0x5200, 0x5300, 0x5400, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900,
            0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00,
            0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00, 0x7B00,
            0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00,
            0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9400, 0x9500, 0x9600, 0x9700, 0x9800, 0x9900, 0x9A00,
            0x9B00, 0x9C00, 0x9D00, 0x9E00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600, 0xA600, 0xA700, 0xA800,
            0xA900, 0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAE00, 0xAE00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB400, 0xB500, 0xB600,
            0xB700, 0xB800, 0xB900, 0xBA00, 0xBB00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC300, 0xC400,
            0xC500, 0xC600, 0xC700, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300,
            0xD400, 0xD500, 0xD500, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xDF00, 0xE000, 0xE100,
            0xE200, 0xE300, 0xE400, 0xE500, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEB00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000,
            0xF100, 0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
        {
            0x0000, 0x0200, 0x0300, 0x0500, 0x0700, 0x0900, 0x0A00, 0x0C00, 0x0D00, 0x0F00, 0x1100, 0x1200, 0x1300, 0x1500, 0x1600, 0x1700,
            0x1900, 0x1A00, 0x1B00, 0x1C00, 0x1D00, 0x1E00, 0x1F00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800,
            0x2900, 0x2A00, 0x2B00, 0x2C00, 0x2D00, 0x2E00, 0x2F00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800,
            0x3900, 0x3A00, 0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4700, 0x4800,
            0x4900, 0x4A00, 0x4B00, 0x4C00, 0x4D00, 0x4F00, 0x5000, 0x5100, 0x5200, 0x5300, 0x5400, 0x5500, 0x5600, 0x5700, 0x5800, 0x5900,
            0x5A00, 0x5B00, 0x5C00, 0x5D00, 0x5F00, 0x6000, 0x6100, 0x6200, 0x6300, 0x6400, 0x6500, 0x6600, 0x6700, 0x6800, 0x6900, 0x6A00,
            0x6B00, 0x6C00, 0x6D00, 0x6E00, 0x7000, 0x7100, 0x7200, 0x7300, 0x7400, 0x7500, 0x7600, 0x7700, 0x7800, 0x7900, 0x7A00, 0x7B00,
            0x7C00, 0x7D00, 0x7E00, 0x7F00, 0x8000, 0x8100, 0x8200, 0x8300, 0x8400, 0x8500, 0x8600, 0x8700, 0x8800, 0x8900, 0x8A00, 0x8B00,
            0x8C00, 0x8D00, 0x8E00, 0x8F00, 0x9000, 0x9100, 0x9200, 0x9300, 0x9400, 0x9400, 0x9500, 0x9600, 0x9700, 0x9800, 0x9900, 0x9A00,
            0x9B00, 0x9C00, 0x9D00, 0x9E00, 0x9E00, 0x9F00, 0xA000, 0xA100, 0xA200, 0xA300, 0xA400, 0xA500, 0xA600, 0xA600, 0xA700, 0xA800,
            0xA900, 0xAA00, 0xAB00, 0xAC00, 0xAD00, 0xAE00, 0xAE00, 0xAF00, 0xB000, 0xB100, 0xB200, 0xB300, 0xB400, 0xB400, 0xB500, 0xB600,
            0xB700, 0xB800, 0xB900, 0xBA00, 0xBB00, 0xBB00, 0xBC00, 0xBD00, 0xBE00, 0xBF00, 0xC000, 0xC100, 0xC200, 0xC300, 0xC300, 0xC400,
            0xC500, 0xC600, 0xC700, 0xC800, 0xC900, 0xCA00, 0xCB00, 0xCB00, 0xCC00, 0xCD00, 0xCE00, 0xCF00, 0xD000, 0xD100, 0xD200, 0xD300,
            0xD400, 0xD500, 0xD500, 0xD600, 0xD700, 0xD800, 0xD900, 0xDA00, 0xDB00, 0xDC00, 0xDD00, 0xDE00, 0xDF00, 0xDF00, 0xE000, 0xE100,
            0xE200, 0xE300, 0xE400, 0xE500, 0xE600, 0xE700, 0xE800, 0xE900, 0xEA00, 0xEB00, 0xEB00, 0xEC00, 0xED00, 0xEE00, 0xEF00, 0xF000,
            0xF100, 0xF200, 0xF300, 0xF400, 0xF500, 0xF600, 0xF700, 0xF800, 0xF800, 0xF900, 0xFA00, 0xFB00, 0xFC00, 0xFD00, 0xFE00, 0xFF00,
        },
    },
};

// DWARF BrnRendererModule.cpp:111, :112, :113.
static const f32 KF_PREZ_NEAR_THRESHOLD = 200.0f;                  // ARTIST 0x8203BA4C
static const f32 KF_OCCLUDEE_NEAR_CLIP_OFFSET = 150.0f;            // ARTIST 0x8203D270
static const u32 KU_OCCLUSION_CULL_INDEX_COUNT_THRESHOLD = 32;

// DWARF BrnRendererModule.cpp:116 and :134; ARTIST 0x82F24234 and 0x82F24238 (one base in Construct).
static u32 KU32_SIZEOFDISPATCHBIN_DOUBLEBUFFERED = 0x001BC000;
static u32 KU32_SIZEOFDISPATCHBIN_SINGLEBUFFERED = 0x00187000;

// DWARF BrnRendererModule.cpp:1744..:1756. ARTIST 82FAEE00 (the counter alone in its cache line), 82FAEDD4 and 82FAEDD8:
// 0x823F57C4..0x823F57E4 reaches all three from one base register.

namespace BrnDispatchBinSharedMemory
{

struct CacheLineOfIntegers
{
    u32 maIntegerArray[32];
};

static CGS_ALIGN(128) CacheLineOfIntegers sCacheLine;
static u32* const spBlockNextFree_Atomic = &sCacheLine.maIntegerArray[0];
static u32 suBlockMax;
static uintptr_t suSharedMemoryAddress;
}



namespace
{

// ARTIST .data 82F2423C and 82F2423D.
bool gbObjectToMeshJobsEnabled = true;
bool gbObjectToMeshJobsWide = true;


}   // namespace

// ARTIST 823F5670. DWARF BrnRendererModule.cpp:1730 names it `_FillInObjectToMeshJobData` and prints it
// `extern` (external linkage, not file-local), so it lives outside the anonymous namespace.
void _FillInObjectToMeshJobData(EA::Jobs::Job* lpOutJob, ObjectToMeshJobInfo* lpOutJobData,
                                const ObjectToMeshJobInfo& lObjectToMeshJobInfoTemporary)
{
    if (!lpOutJobData)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutJobData", CGS_ASSERT_LOCATION(CGS_ARTIST_BRNRENDERERMODULE_FILE, 1734));
        CgsDev::Assert::EndAssert();
    }
    if (!lpOutJob)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutJob", CGS_ASSERT_LOCATION(CGS_ARTIST_BRNRENDERERMODULE_FILE, 1735));
        CgsDev::Assert::EndAssert();
    }
    *lpOutJobData = lObjectToMeshJobInfoTemporary;
    lpOutJob->Clear();
    lpOutJob->GetEntryPoint().SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
        reinterpret_cast<const void*>(&ObjectToMeshEntry), 0);
    lpOutJob->SetData(lpOutJobData, sizeof(*lpOutJobData));
    lpOutJob->GetEntryPoint().SetName("ObjectToMesh");
}

namespace
{

// ARTIST 823F5EA0. Both key addresses describe the flat in-place sort buffer.
void PrepareRadixSortJob(EA::Jobs::Job* job, SortInfo* data, CgsGraphics::DispatchList* list)
{
    list->PrepareSortJobInfo(data->mInputOutputInfo);
    const char* const file = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp";
    if (!data)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutJobData", CGS_ASSERT_LOCATION(file, 3573));
        CgsDev::Assert::EndAssert();
    }
    if (!job)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutJob", CGS_ASSERT_LOCATION(file, 3574));
        CgsDev::Assert::EndAssert();
    }

    const u32 address = reinterpret_cast<u32>(data->mInputOutputInfo.mpSortedPointerArray);
    data->mu64KeyInAddress = address;
    data->mu16Count = static_cast<u16>(data->mInputOutputInfo.muSortedPointerCount);
    data->mu64KeyOutAddress = address;
    job->Clear();
    job->GetEntryPoint().SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
        reinterpret_cast<const void*>(&RadixSortEntry), 0);
    job->SetData(data, sizeof(*data));
    job->GetEntryPoint().SetName("RadixSort");
}

}

// FOLDED FROM BrnRendererModule_wBT_01.cpp
// BrnRendererModule_wBT_01.cpp -- BrnRendererModule bodies landed beside the (upstream-hot)
// BrnRendererModule.cpp: the debug screenshot trigger.

#include "GameSource/Resource/BrnResourceAllocator.h"          // BrnResource::LinearResourceAllocator
#include "GameShared/GameClasses/Development/Log/CgsLog.h"     // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/rwcore_structs.h"                                 // rw::Resource / rw::ResourceDescriptor

#include <cstring>
#include <cstdio>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"

// ARTIST8240A778. These references are the original boot caller's actual
// monitor input, aspect output and display-mode HD output, not host fallbacks.
void BrnRendererModule::Construct(const BrnGame::BrnCpuMonitors& lCpuMonitors,
    f32& lfOutAspectRatio, bool& lbOutHighDef)
{
    // ARTIST bl 0x8284CB38 at 0x8240A7A0; DecFIGS PS3 stub 0x12250 names it.
    CgsGraphics::PerformanceTracker::Startup();
    mbMultisampledBackbuffer = true;
    mpGraphicsAllocator = BrnResource::GetGraphicsAllocator();
    mEffectsArbitrator.Construct(mpGraphicsAllocator);
    maShaderConstantsFrames[0].Construct();
    maShaderConstantsFrames[1].Construct();
    mu8ShaderConstantsFrameInternal = 0;
    mu8ShaderConstantsFrameExternal = 1;
    maShaderConstantsFrames[mu8ShaderConstantsFrameExternal].LockForWriting();
    maShaderConstantsFrames[mu8ShaderConstantsFrameInternal].UnlockForWriting();
    CgsModule::ModuleSingleBuffered::Construct();
    mePrepareStage = eRendererPrepareStart;
    meReleaseStage = eRendererReleaseDone;
    mDisplayType = renderengine::Device::Parameters::DISPLAYTYPE_HDTV_720P;
    mbIsInterlaced = false;
    mfAspectCorrection = 1.0f;
    const f32 lfFixedAspect = 16.0f / 9.0f;     // DWARF :801; the quotient is ARTIST's word 0x82009A78
    renderengine::Device::Parameters lDeviceParameters(renderengine::Device::Parameters::DISPLAYTYPE_HDTV_720P);
    lfOutAspectRatio = lfFixedAspect;
    mu16FrontBufferHeight = static_cast<u16>(lDeviceParameters.GetFrontBufferHeight());
    mbIsHD = mu16FrontBufferHeight >= 720;
    XVIDEO_MODE videoMode;
    XGetVideoMode(&videoMode);
    lbOutHighDef = videoMode.fIsHiDef != FALSE;
    CgsGraphics::Im2dTransform::Matrix33 lTransformX;
    lTransformX.SetX(rw::math::fpu::Vector3Template<float>(1.0f, 0.0f, 0.0f));
    lTransformX.SetY(rw::math::fpu::Vector3Template<float>(0.0f, mfAspectCorrection, 0.0f));
    lTransformX.SetZ(rw::math::fpu::Vector3Template<float>(0.0f, 0.0f, 1.0f));
    CgsGraphics::Im2dTransform::SetAspectCorrectionMatrix(lTransformX);
    mAllocatedRenderTargets.Construct(lDeviceParameters, mpGraphicsAllocator, mbMultisampledBackbuffer);

    mDoubleBufferedDispatchFrame.SetNumDispatchFrames(2);
    mDoubleBufferedDispatchFrame.Construct(13, KU32_SIZEOFDISPATCHBIN_DOUBLEBUFFERED, mpGraphicsAllocator);
    mSingleBufferedDispatchFrame.Construct(25, KU32_SIZEOFDISPATCHBIN_SINGLEBUFFERED, mpGraphicsAllocator);
    renderengine::StateHelper::Initialize();
    // ARTIST bl 0x8284CB38 at 0x8240A94C (r3 = the allocator); DecFIGS PS3 stub 0x11190 names it.
    shadow::InstancingPrototype::StartupInstancingSupport(mpGraphicsAllocator);
    mBlendStateFactory.Construct(mpGraphicsAllocator);
    mRasterizerStateFactory.Construct(mpGraphicsAllocator);
    mDepthStencilStateFactory.Construct(mpGraphicsAllocator);
    CgsGraphics::SetupBuiltinInterpreters(maInterpretFunctions);
    mpInterpreter = new CgsGraphics::DispatchPacketInterpreter(maInterpretFunctions, 4);

    mIm2dRenderer.Construct(mpGraphicsAllocator);
    mIm2dRendererUntex.Construct(mpGraphicsAllocator);
    mIm3dRenderer.Construct(mpGraphicsAllocator);
    mIm3dRendererUntex.Construct(mpGraphicsAllocator);
    mIm3dRendererSkyDome.Construct(mpGraphicsAllocator);
    mIm3dRendererZOnly.Construct(mpGraphicsAllocator);
    mIm2dRenderBuffer.Construct();
    mIm3dRenderBuffer.Construct();
    mIm3dRenderBufferUntex.Construct();
    mIm3dDebugRenderBuffer.Construct();
    mIm2dDebugRenderBuffer.Construct();
    mIm3dBufferRacePosition.Construct();
    mIm3dBufferMenusAndHud.Construct();
    mBlobbyShadowManager.Construct();
    mpBlobbyShadowTexture = 0;
    mCoronaManager.Construct(*BrnResource::GetGraphicsAllocator());

    mCpuMonitors.Construct();
    mGpuMonitors.Construct();
    mGpuHwMonitors.Construct();

    const rw::RGBA lGpuColour(255, 255, 255, 255);

    // The budgets in milliseconds: 100 (ARTIST 0x820049E0), 2.5 (0x82005548), 10 (0x82004A20), 3 (0x8203E430), 6 (0x820095C0),
    // 23 (0x8202481C), 20 (0x820054CC), 5 (0x8200426C), 0.1 (0x82004014), 0.4 (0x8200473C), 9 (0x82004EF8).
    mCpuMonitors.miWholeDispatchThread = CgsDev::PerfMonCpu::AddMonitor("DT: All", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miObjectToMeshListConversion = CgsDev::PerfMonCpu::AddMonitor("DT: Object lists to mesh lists", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miStartSortJobs = CgsDev::PerfMonCpu::AddMonitor("DT: Start list sort jobs", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miStartTintBlendJob = CgsDev::PerfMonCpu::AddMonitor("DT: Start tint blend job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchShadowmapNearCSMList = CgsDev::PerfMonCpu::AddMonitor("DT: Dispatch near CSM list", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnShadowNearSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn shadow0 sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchShadowmapFarCSMList = CgsDev::PerfMonCpu::AddMonitor("DT: Dispatch far CSM list", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnShadowFarSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn shadow1 sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchEnvmapLists = CgsDev::PerfMonCpu::AddMonitor("DT: Dispatch envmap lists", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnEnvmapSortJobs = CgsDev::PerfMonCpu::AddMonitor("    WaitOn envmap sort jobs", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchPreZ = CgsDev::PerfMonCpu::AddMonitor("DT: Dispatch pre-z", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnPreZSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn pre-z sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchCarLists = CgsDev::PerfMonCpu::AddMonitor("DT: Dispatch car lists", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchCarOpaqueList = CgsDev::PerfMonCpu::AddMonitor("    Dispatch car opaque", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchCarTransparentList = CgsDev::PerfMonCpu::AddMonitor("    Dispatch car transparent", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnCarOpaqueSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn C opaque sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnCarTransparentSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn C trans sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchWorldLists = CgsDev::PerfMonCpu::AddMonitor("DT: Dispatch world lists", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchWorldOpaqueList = CgsDev::PerfMonCpu::AddMonitor("    Dispatch world opaque", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchWorldTransparentList = CgsDev::PerfMonCpu::AddMonitor("    Dispatch world transparent", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnWorldOpaqueSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn W opaque sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miWaitOnWorldTransparentSortJob = CgsDev::PerfMonCpu::AddMonitor("    WaitOn W trans sort job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miGenerateOcclusionQueryList = CgsDev::PerfMonCpu::AddMonitor("    Wait on occlusion job", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miDispatchOcclusionQueries = CgsDev::PerfMonCpu::AddMonitor("    Dispatch occlusion queries", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miRenderSky = CgsDev::PerfMonCpu::AddMonitor("DT: Render sky", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miPPUShaderPatching = CgsDev::PerfMonCpu::AddMonitor("DT: Fragment Shaders Patching", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miRenderCoronas = CgsDev::PerfMonCpu::AddMonitor("DT: Render coronas", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miEffectsUpdate = CgsDev::PerfMonCpu::AddMonitor("DT: Effects Update", CgsDev::E_PMP_10, false, 2.5f, false);
    mCpuMonitors.miBuildParticleVertexBuffers = CgsDev::PerfMonCpu::AddMonitor("DT: Build particle VBs", CgsDev::E_PMP_10, false, 2.5f, false);
    mCpuMonitors.miWaitOnParticleVertexBuffersJob = CgsDev::PerfMonCpu::AddMonitor("DT: WaitOn particle VBs job", CgsDev::E_PMP_10, false, 2.5f, false);
    mCpuMonitors.miRenderFullResParticles = CgsDev::PerfMonCpu::AddMonitor("DT: Render full res particles", CgsDev::E_PMP_10, false, 2.5f, false);
    mCpuMonitors.miRenderQuarterResParticles = CgsDev::PerfMonCpu::AddMonitor("DT: Render 1/4 res particles", CgsDev::E_PMP_10, false, 2.5f, false);
    mCpuMonitors.miRenderIm3d = CgsDev::PerfMonCpu::AddMonitor("DT: Render Im3D", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miRenderDebugData = CgsDev::PerfMonCpu::AddMonitor("DT; Render debug data", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miRenderPostFX = CgsDev::PerfMonCpu::AddMonitor("DT: Render PostFX", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miRenderHUD = CgsDev::PerfMonCpu::AddMonitor("DT: Render HUD", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miRenderApt = CgsDev::PerfMonCpu::AddMonitor("DT: Render Apt", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miShowPixelBuffer = CgsDev::PerfMonCpu::AddMonitor("DT: Show pixel buffer", CgsDev::E_PMP_10, false, 100.0f, false);
    mCpuMonitors.miClearGraphicsContext = CgsDev::PerfMonCpu::AddMonitor("DT: Clear graphics context", CgsDev::E_PMP_10, false, 100.0f, false);

    mGpuMonitors.miScreenClear = CgsDev::PerfMonGpu::AddMonitor("ScreenClear", lGpuColour, 1.0f);
    mGpuMonitors.miShadowmap = CgsDev::PerfMonGpu::AddMonitor("ShadowMap", lGpuColour, 10.0f);
    mGpuMonitors.miSky = CgsDev::PerfMonGpu::AddMonitor("Sky", lGpuColour, 3.0f);
    mGpuMonitors.miEnvironmentMap = CgsDev::PerfMonGpu::AddMonitor("EnvironmentMap", lGpuColour, 6.0f);
    mGpuMonitors.miPreZ = CgsDev::PerfMonGpu::AddMonitor("Pre-Z", lGpuColour, 3.0f);
    mGpuMonitors.miWorldOpaque = CgsDev::PerfMonGpu::AddMonitor("WorldOpaque", lGpuColour, 23.0f);
    mGpuMonitors.miWorldTransparent = CgsDev::PerfMonGpu::AddMonitor("WorldTransparent", lGpuColour, 3.0f);
    mGpuMonitors.miCarOpaque = CgsDev::PerfMonGpu::AddMonitor("CarOpaque", lGpuColour, 20.0f);
    mGpuMonitors.miCarTransparent = CgsDev::PerfMonGpu::AddMonitor("CarTransparent", lGpuColour, 3.0f);
    mGpuMonitors.miFullResParticles = CgsDev::PerfMonGpu::AddMonitor("FullResParticles", lGpuColour, 1.0f);
    mGpuMonitors.miQuarterResParticles = CgsDev::PerfMonGpu::AddMonitor("ShrinkZ&DrawQuarterResParticles", lGpuColour, 5.0f);
    mGpuMonitors.miResolveMSAAFromEDRAM = CgsDev::PerfMonGpu::AddMonitor("ResolveMSAAFromEDRAM", lGpuColour, 2.5f);
    mGpuMonitors.miDownsampleMSAAAndCompParticles = CgsDev::PerfMonGpu::AddMonitor("CompParticles&DownsampledMSAA", lGpuColour, 2.5f);
    mGpuMonitors.miSunCoronaVisibilityTest = CgsDev::PerfMonGpu::AddMonitor("Sun corona visibility test", lGpuColour, 0.1f);
    mGpuMonitors.miCoronas = CgsDev::PerfMonGpu::AddMonitor("Coronas", lGpuColour, 0.4f);
    mGpuMonitors.miPostFX = CgsDev::PerfMonGpu::AddMonitor("PostFX", lGpuColour, 9.0f);
    mGpuMonitors.miIm3dAndRacePositions = CgsDev::PerfMonGpu::AddMonitor("Im3dAndRacePositions", lGpuColour, 1.0f);
    mGpuMonitors.miMenusAndHud = CgsDev::PerfMonGpu::AddMonitor("MenusAndHud", lGpuColour, 3.0f);
    mGpuMonitors.miDebug3d = CgsDev::PerfMonGpu::AddMonitor("Debug3d", lGpuColour, 0.0f);
    mGpuMonitors.miDebug2d = CgsDev::PerfMonGpu::AddMonitor("Debug2d", lGpuColour, 0.0f);

    // ARTIST 0x8240B718..0x8240B780: the hardware monitor ids are reset after registration.
    mGpuHwMonitors.miEnvMap = 0;
    mGpuHwMonitors.miShadowMap = 0;
    mGpuHwMonitors.miWorldOpaque = 0;
    mGpuHwMonitors.miCarOpaque = 0;
    mGpuHwMonitors.miWorldTransparent = 0;
    mGpuHwMonitors.miCarTransparent = 0;
    mGpuHwMonitors.miPostFX = 0;

    miCpuPerfMonDispatchThread = lCpuMonitors.miDT_DispatchToGpu;
    msPostFx.Construct(mpGraphicsAllocator);

    CgsGraphics::mShaderConstantTable.AddShaderConstant( 8u, "ViewPosition",                 16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant( 9u, "KeyLightColour",               16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(10u, "KeyLightDirection",            16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(11u, "KeyLightSpecularColour",       16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(12u, "KeyLightClampedColour",        16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(13u, "Time",                         16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(34u, "ViewProjectionModified",       64);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(27u, "ScattCoeffs",                  16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(28u, "FogColourPlusWhiteLevel",      16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(33u, "SkyReflectionColour",          16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(29u, "HDRConstants",                 16);
    CgsGraphics::mShaderConstantTable.AddShaderConstantArray(14u, "ShadowMap_WorldToLight", 64, 3);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(15u, "ShadowMap_Constants",          16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(16u, "ShadowMap_Constants2",         16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(17u, "ShadowMap_ObjectCsmSelect",    16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(20u, "g_paintColour",                16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(21u, "g_pearlescentColour",          16);
    CgsGraphics::mShaderConstantTable.AddShaderConstantArray(22u, "g_verletOffsets", 16, 128);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(23u, "g_damageConstants",            16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(24u, "g_selfIlluminationMask",       16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(25u, "g_wheelConstants",             16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(26u, "g_PerVehicleFog",              16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(18u, "IrradianceQuadricA",           64);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(19u, "IrradianceQuadricB",           64);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(30u, "g_glassFractureStrength",      16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(31u, "g_glassFractureUVOffsets",     16);
    CgsGraphics::mShaderConstantTable.AddShaderConstant(32u, "g_glassFractureFresnelRanges", 16);

    mbUpdateThreadTakeScreenshot = false;
    mbDispatchThreadTakeScreenshot = false;
    mbCaptureOverlaysInScreenshot = false;
    muScreenshotCounter = 1;
    macScreenShotText[0] = 0;

    mbShowEnvironmentMap = false;
    mbShowShadowMap = false;
    mbSortDisplayListsWideNotLong = false;
    miShowShadowMapIndex = 0;

    mbGreyBackgroundColour = true;

    mRenderSwitches.Construct();

    mbRenderWorldOpaque = true;
    mbRenderWorldTransparent = true;
    mbRenderSky = true;
    mbRenderCarsOpaque = true;
    mbRenderCarsTransparent = true;
    mbRenderBlobbyShadows = true;
    mbRenderParticles = true;
    mbRenderCoronas = true;
    mbRenderWorldImmediateMode = true;
    mbRenderPostFX = true;
    mbRenderHudImmediateMode = true;

    mbRenderPreZ = true;
    mbRenderPreZAlpha = false;
    mbOcclusionCullWorldOpaque = true;
    mbOcclusionCullWorldTransparent = true;
    mbOcclusionCullCarOpaque = false;
    mbOcclusionCullCarTransparent = false;
    mbOcclusionCullShadowMap = false;

    mbPreZNearOnly = true;
    mfPreZDistanceThreshold = KF_PREZ_NEAR_THRESHOLD;
    mfOccludeeNearClipOffset = KF_OCCLUDEE_NEAR_CLIP_OFFSET;
    muOcclusionCullIndexCountThreshold = KU_OCCLUSION_CULL_INDEX_COUNT_THRESHOLD;

    mfBlobbyShadowAlpha = KF_BLOBBY_SHADOW_ALPHA;

    mDebugComponent.Construct(this);

    mu32DispatchFrameCounter = 0;
    mu32NumWorldOpaqueObjectTotals = 0;
    mu32NumCarOpaqueObjectTotals = 0;
    mu32NumWorldTransparentObjectTotals = 0;
    mu32NumCarTransparentObjectTotals = 0;
    mu32NumShadowObjectTotals = 0;
    mu32NumWorldOpaqueObjects = 0;
    mu32NumCarOpaqueObjects = 0;
    mu32NumWorldTransparentObjects = 0;
    mu32NumCarTransparentObjects = 0;
    mu32NumShadowObjects = 0;

    mTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
    mTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
    mTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mTextureStateParams.SetTexture(mAllocatedRenderTargets.GetShadowMapBuffer(0)->GetDepthTexture());
    rw::ResourceDescriptor lDescription;   // DWARF :855; ARTIST passes both descriptors straight to Allocate
    mTextureStateResource = mpGraphicsAllocator->Allocate(renderengine::TextureState::GetResourceDescriptor(mTextureStateParams), 0);
    mpShadowMapTextureState[0] = renderengine::TextureState::Initialize(mTextureStateResource, mTextureStateParams);
    mpShadowMapTextureState[1] = 0;

    mEnvMapTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    mEnvMapTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    mEnvMapTextureStateParams.SetMipFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
    mEnvMapTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mEnvMapTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mEnvMapTextureStateParams.SetAddressW(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
    mEnvMapTextureStateParams.SetTexture(mAllocatedRenderTargets.GetEnvMapBuffer()->GetTexture(0));
    mEnvMapTextureStateResource = mpGraphicsAllocator->Allocate(renderengine::TextureState::GetResourceDescriptor(mEnvMapTextureStateParams), 0);
    mpEnvMapTextureState = renderengine::TextureState::Initialize(mEnvMapTextureStateResource, mEnvMapTextureStateParams);

    CgsGraphics::gTextureScopeTable.SetTexturePurposeData(CgsGraphics::E_TEXTURE_PURPOSE_SHADOW_MAP_0,
        mAllocatedRenderTargets.GetShadowMapBuffer(0)->GetDepthTexture());
    CgsGraphics::gTextureScopeTable.SetTexturePurposeTextureState(CgsGraphics::E_TEXTURE_PURPOSE_SHADOW_MAP_0, mpShadowMapTextureState[0]);
    CgsGraphics::gTextureScopeTable.SetTexturePurposeData(CgsGraphics::E_TEXTURE_PURPOSE_ENVIRONMENT_MAP,
        mAllocatedRenderTargets.GetEnvMapBuffer()->GetTexture(0));
    CgsGraphics::gTextureScopeTable.SetTexturePurposeTextureState(CgsGraphics::E_TEXTURE_PURPOSE_ENVIRONMENT_MAP, mpEnvMapTextureState);
    mpGlassFractureTextureState = 0;
    D3DDevice_SetGammaRamp(::gpD3DDevice, 0, &kaGammaRamps[0]);
    mSkyDome.Construct();
    mpCloudDensity0Texture = 0;
    mpCloudLighting0Texture = 0;
    mSunCorona.Construct(mpGraphicsAllocator);
    mShadowMapRenderManager.Construct(2);
    meFrameStallStage = E_FRAMESTALL_NOT_STALLED;
    miFrameStallCountdown = 0;
    mOcclusionCullManager.Construct(&mIm3dRendererUntex, &mIm3dRendererZOnly, mpGraphicsAllocator, 8192);
    mLoadingScreenRenderer.Construct();
    mCalibrationTextureHandle = CgsResource::NULLResourceHandle;
    MemoryUsage();
    mbIsNewModule = true;
}

// ARTIST823F5568. Assert failures report and execution continues, as in the original.
void BrnRendererModule::DeviceInitialise()
{
    const char* const lpcFile = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp";
    if (!shadow::Device::Initialize())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("RenderClub Graphics device intialise failed.\n", CGS_ASSERT_LOCATION(lpcFile, 488));
        CgsDev::Assert::EndAssert();
    }
    renderengine::Device::Parameters lParameters(renderengine::Device::Parameters::DISPLAYTYPE_HDTV_720P);
    lParameters.primaryRingBufferSize = 0x8000;
    lParameters.secondaryRingBufferSize = 0x800000;
    lParameters.numVsyncs = 1;
    mbIsRenderingAtFullFrameRate = true;
    lParameters.depthStencilAutoCreate = false;
    if (!renderengine::Device::Start(lParameters))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("Cannot start Graphics device.\n", CGS_ASSERT_LOCATION(lpcFile, 580));
        CgsDev::Assert::EndAssert();
    }
}

// ARTIST827DFF48..827E03FC. Genuine base/member constructors run in declaration
// order: mutexes, resources, sampler parameters, factories and32unnamed Jobs.
// Runtime flags and subsystem startup belong to Construct, not this C++ ctor.
BrnRendererModule::BrnRendererModule()
{
    CGS_STATIC_ASSERT((sizeof(BrnRendererModule) == 0xCA80), "ARTIST Renderer size");
    CGS_STATIC_ASSERT((__alignof(BrnRendererModule) == 128), "ARTIST Renderer alignment");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mAllocatedRenderTargets) == 0x238), "ARTIST mAllocatedRenderTargets");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mDoubleBufferedDispatchFrame) == 0x2A8), "ARTIST mDoubleBufferedDispatchFrame");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mSingleBufferedDispatchFrame) == 0x300), "ARTIST mSingleBufferedDispatchFrame");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mEffectsArbitrator) == 0x480), "ARTIST mEffectsArbitrator");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, maShaderConstantsFrames) == 0x490), "ARTIST maShaderConstantsFrames");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mIm2dRenderBuffer) == 0xAE8), "ARTIST mIm2dRenderBuffer");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mIm2dRenderer) == 0xB30), "ARTIST mIm2dRenderer");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mIm2dRendererUntex) == 0xF70), "ARTIST mIm2dRendererUntex");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mIm3dRenderBuffer) == 0x1090), "ARTIST mIm3dRenderBuffer");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mIm3dRenderer) == 0x10E0), "ARTIST mIm3dRenderer");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mpGraphicsAllocator) == 0x394C), "ARTIST mpGraphicsAllocator");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mSkyDome) == 0xC4E8), "ARTIST mSkyDome");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mOcclusionCullManager) == 0xC580), "ARTIST mOcclusionCullManager");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mLoadingScreenRenderer) == 0xC8C0), "ARTIST mLoadingScreenRenderer");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mCalibrationTextureHandle) == 0xC920), "ARTIST mCalibrationTextureHandle");
    CGS_STATIC_ASSERT((offsetof(BrnRendererModule, mDebugComponent) == 0xCA40), "ARTIST mDebugComponent");
}

// ARTIST823F5628: the main caller supplies no renderer receiver.
s32 BrnRendererModule::GetVSynchRate()
{
    XVIDEO_MODE mode;
    XGetVideoMode(&mode);
    return static_cast<s32>(mode.RefreshRate + 0.5f);
}

// ARTIST82408A58: clear the shared back-buffer aliases before freeing samplers.
void BrnRendererModule::Destruct()
{
    mSunCorona.Destruct();
    rw::graphics::postfx::RenderTarget* const back = mAllocatedRenderTargets.GetBackBuffer()->GetRenderTarget();
    if (back)
    {
        back->maColourTargets[0].mpTextureState = 0;
        back->mpSection0State = 0;
    }
    mpGraphicsAllocator->Free(mTextureStateResource);
    if (mpGlassFractureTextureState)
        mpGlassFractureTextureState = 0;
    mpGraphicsAllocator->Free(mEnvMapTextureStateResource);
    msPostFx.Destruct();
    // ARTIST bl 0x8284CB38 at 0x82408AE4 (the shared empty body); the DecFIGS PS3 Destruct calls
    // CgsGraphics::PerformanceTracker::Shutdown() here through its stub 0x10820.
    CgsGraphics::PerformanceTracker::Shutdown();
}

// ARTIST's renderer unity build inlines these original member operations
// into StartOfFrame and SwapBuffers. Keep their definitions visible in this
// translation unit so the native compiler sees the original call boundaries.
// ARTIST823FC748..823FC770: publish the old external buffer and clear the next.
void BrnBlobbyShadowManager::Swap()
{
    mu8Internal = mu8External;
    mu8External = static_cast<u8>(1 - mu8External);
    maBuffers[mu8External].miNumShadows = 0;
}

BrnCoronaManager::BrnSubmissionInterface* BrnCoronaManager::GetSubmissionInterface()
{
    return &mSubmissionInterface[mu8SubmissionSwapIndex];
}

// Inlined by ARTIST Renderer StartOfFrame/SwapBuffers/Update.
void BrnCoronaManager::Clear()
{
    BrnSubmissionInterface* lpInterface = GetSubmissionInterface();
    lpInterface->mpBuffer->Lock(lpInterface->mBufferIterator);
}

void BrnCoronaManager::Swap()
{
    mu8SubmissionSwapIndex = static_cast<u8>(mu8SubmissionSwapIndex ^ 1u);
}

// ARTIST82409C20. Failed manager preparation leaves its stage available to retry;
// completion publishes release-start and prepares the original seven streams.
bool BrnRendererModule::Prepare(const BrnResource::GameDataIO::AllocatorList* allocators)
{
    bool prepared = false;
    switch (mePrepareStage)
    {
    case eRendererPrepareStart:
        mePrepareStage++;
    case eRendererPrepareManager:
        if (!CgsModule::ModuleSingleBuffered::Prepare())
            break;
        mePrepareStage++;
    case eRendererPrepareBlobbyShadows:
        mePrepareStage++;
    case eRendererPrepareCoronas:
        mePrepareStage++;
    case eRendererPrepareDone:
        prepared = true;
        meReleaseStage = eRendererReleaseStart;
        break;
    default:
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("Invalid Render Module Prepare State",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1439));
        CgsDev::Assert::EndAssert();
        break;
    }
    if (!prepared)
        return false;

    rw::IResourceAllocator* const allocator = allocators->GetRWGeneralResourceAllocator(31);
    if (!mIm2dRenderBuffer.Prepare(110592, 393216, allocator, false))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm2dRenderBuffer.Prepare( KI_IM2D_RENDER_BUFFER_COMMAND_BUFFER_SIZE, KI_IM2D_RENDER_BUFFER_VERTEX_BUFFER_SIZE, lpAllocator )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1456));
        CgsDev::Assert::EndAssert();
    }
    if (!mIm3dRenderBuffer.Prepare(1024, 32768, allocator, false))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm3dRenderBuffer.Prepare( KI_IM3D_RENDER_BUFFER_COMMAND_BUFFER_SIZE, KI_IM3D_RENDER_BUFFER_VERTEX_BUFFER_SIZE, lpAllocator )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1466));
        CgsDev::Assert::EndAssert();
    }
    if (!mIm3dRenderBufferUntex.Prepare(16384, 524288, allocator, false))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm3dRenderBufferUntex.Prepare( KI_IM3D_RENDER_BUFFER_UNTEX_COMMAND_BUFFER_SIZE, KI_IM3D_RENDER_BUFFER_UNTEX_VERTEX_BUFFER_SIZE, lpAllocator )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1470));
        CgsDev::Assert::EndAssert();
    }
    if (!mIm3dDebugRenderBuffer.Prepare(1048576, 1048576, BrnResource::GetDebugAllocator(), true))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm3dDebugRenderBuffer.Prepare( KI_IM3D_DEBUG_RENDER_BUFFER_COMMAND_BUFFER_SIZE, KI_IM3D_DEBUG_RENDER_BUFFER_VERTEX_BUFFER_SIZE, BrnResource::GetDebugAllocator(), true )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1477));
        CgsDev::Assert::EndAssert();
    }
    if (!mIm2dDebugRenderBuffer.Prepare(81920, 2097152, BrnResource::GetDebugAllocator(), true))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm2dDebugRenderBuffer.Prepare( KI_IM2D_DEBUG_RENDER_BUFFER_COMMAND_BUFFER_SIZE, KI_IM2D_DEBUG_RENDER_BUFFER_VERTEX_BUFFER_SIZE, BrnResource::GetDebugAllocator(), true )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1482));
        CgsDev::Assert::EndAssert();
    }
    if (!mIm3dBufferRacePosition.Prepare(131072, 131072, allocator, false))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm3dBufferRacePosition.Prepare( KI_IM3D_RENDER_BUFFER_RACEPOSITIONS_COMMANDBUFFER_SIZE, KI_IM3D_RENDER_BUFFER_RACEPOSITIONS_VERTEXBUFFER_SIZE, lpAllocator )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1488));
        CgsDev::Assert::EndAssert();
    }
    if (!mIm3dBufferMenusAndHud.Prepare(512, 4, allocator, false))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mIm3dBufferMenusAndHud.Prepare( KI_IM3D_RENDER_BUFFER_MENUSANDHUD_COMMANDBUFFER_SIZE, KI_IM3D_RENDER_BUFFER_MENUSANDHUD_VERTEXBUFFER_SIZE, lpAllocator )",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1492));
        CgsDev::Assert::EndAssert();
    }
    mSkyDome.Prepare(&mIm3dRendererSkyDome, BrnResource::GetGraphicsAllocator());
    mDebugComponent.Register();
    MemoryUsage();
    return true;
}

// ARTIST823FF8F8. Preserve the incoming glass pointer for the nonpersistent
// purpose; the persistent purpose reads the live member after Initialize.
bool BrnRendererModule::PrepareAgain(const renderengine::Texture* blobbyShadow,
    const renderengine::Texture* cloudDensity, const renderengine::Texture* cloudLighting,
    const renderengine::Texture* coronaAtlas, const renderengine::Texture* glassFracture)
{
    mpBlobbyShadowTexture = const_cast<renderengine::Texture*>(blobbyShadow);
    mpCloudDensity0Texture = cloudDensity;
    mpCloudLighting0Texture = cloudLighting;
    mCoronaManager.SetTextureAtlas(*BrnResource::GetGraphicsAllocator(),
        const_cast<renderengine::Texture*>(coronaAtlas));
    mpGlassFractureTexture = const_cast<renderengine::Texture*>(glassFracture);
    mGlassFractureTextureStateParams.mpTexture = const_cast<renderengine::Texture*>(glassFracture);
    // DWARF (_compile/BrnGraphicsUnity.cpp) calls rw::IResourceAllocator::Allocate with the
    // descriptor temporary (ARTIST 0x823FF960 mr r5, r3; mpGraphicsAllocator read after the call).
    mGlassFractureTextureStateResource = mpGraphicsAllocator->Allocate(
        renderengine::TextureState::GetResourceDescriptor(mGlassFractureTextureStateParams), 0);
    mpGlassFractureTextureState = renderengine::TextureState::Initialize(
        mGlassFractureTextureStateResource, mGlassFractureTextureStateParams);
    CgsGraphics::gTextureScopeTable.SetTexturePurposeData(
        CgsGraphics::E_TEXTURE_PURPOSE_GLASS_FRACTURE, glassFracture);
    CgsGraphics::gTextureScopeTable.SetTexturePurposeData(
        CgsGraphics::E_TEXTURE_PURPOSE_GLASS_FRACTURE_PERSISTENT, mpGlassFractureTexture);
    CgsGraphics::gTextureScopeTable.SetTexturePurposeTextureState(
        CgsGraphics::E_TEXTURE_PURPOSE_GLASS_FRACTURE_PERSISTENT, mpGlassFractureTextureState);
    return true;
}

// ARTIST 823F65B0. This X360 body uses neither the receiver nor the target input.
void BrnRendererModule::EndRenderPostFx(rw::graphics::postfx::RenderTarget*)
{
    shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
        E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
    shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
        E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));
    shadow::Device::SetState(CgsBlendStateFactory::GetState(
        E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
}

// ARTIST823FBCE0: native staged release retries each failing owner in place.
bool BrnRendererModule::Release()
{
    switch (meReleaseStage)
    {
    case eRendererReleaseStart:
        meReleaseStage++;
    case eRendererReleaseCoronas:
        if (!mCoronaManager.Release(*BrnResource::GetGraphicsAllocator()))
            return false;
        meReleaseStage++;
    case eRendererReleaseBlobbyShadows:
        meReleaseStage++;
    case eRendererReleaseManager:
        if (!CgsModule::ModuleSingleBuffered::Release())
            return false;
        meReleaseStage++;
    case eRendererReleaseDone:
        mePrepareStage = eRendererPrepareStart;
        return true;
    default:
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("Invalid Render Module Release State",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1608));
        CgsDev::Assert::EndAssert();
        return false;
    }
}

// ARTIST823FBDE0: sample all five resource lanes before any conditional log output.
void BrnRendererModule::MemoryUsage()
{
    const rw::Resource lBase = mpGraphicsAllocator->GetLinearHeapBase();
    const rw::ResourceDescriptor lUsage = mpGraphicsAllocator->GetCurrentUsage();
    const rw::ResourceDescriptor lCapacity = mpGraphicsAllocator->GetCapacity();

    // ARTIST 0x823FBE48 adds the capacity to the base pointer as an integer (add r27, r11, r28).
    const u32 lu32MemoryAddressStart = reinterpret_cast<u32>(lBase.GetMemoryResource());
    const u32 lu32MemoryAddressEnd = lu32MemoryAddressStart + lCapacity.GetSize();
    const u32 lu32MemorySize = lu32MemoryAddressEnd - lu32MemoryAddressStart;
    const u32 lu32MemoryUsage = lUsage.GetSize();
    // ARTIST 0x823FBE54 does the same for the physical lane (add r20, r11, r21).
    const u32 lu32LocalGraphicsStart = reinterpret_cast<u32>(lBase.GetPhysicalMemoryResource());
    const u32 lu32LocalGraphicsEnd = lu32LocalGraphicsStart + lCapacity.m_baseResourceDescriptors[2].GetSize();
    const u32 lu32LocalGraphicsSize = lu32LocalGraphicsEnd - lu32LocalGraphicsStart;
    const u32 lu32LocalGraphicsUsage = lUsage.m_baseResourceDescriptors[2].GetSize();

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "===================================================\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "BrnRendererModule: Memory Usage ";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "for XBox360\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "Main Memory start address " << lu32MemoryAddressStart
            << " end address: " << lu32MemoryAddressEnd << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "Main Memory total usage " << lu32MemoryUsage
            << "b out of " << lu32MemorySize << "b so " << lu32MemorySize - lu32MemoryUsage << "b free\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "Physical Memory start address " << lu32LocalGraphicsStart
            << " end address: " << lu32LocalGraphicsEnd << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "Physical Memory total usage " << lu32LocalGraphicsUsage
            << "b out of " << lu32LocalGraphicsSize << "b so "
            << lu32LocalGraphicsSize - lu32LocalGraphicsUsage << "b free\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "======================================================\n";
}

// ARTIST 0x823FC160.
void BrnRendererModule::StartOfFrame()
{
    mDoubleBufferedDispatchFrame.GetDispatchFrameForWrite().Reset();
    mIm2dRenderBuffer.Clear();
    mIm3dRenderBuffer.Clear();
    mIm3dRenderBufferUntex.Clear();
    mIm3dDebugRenderBuffer.Clear();
    mIm2dDebugRenderBuffer.Clear();
    mIm3dBufferRacePosition.Clear();
    mIm3dBufferMenusAndHud.Clear();
    // ARTIST bl 0x8284CB38 at 0x823FC2A4; DecFIGS PS3 stub 0x11720 names it.
    CgsGraphics::PerformanceTracker::BeginFrame();
    CgsGraphics::mShaderConstantTable.BeginFrame(
        &mDoubleBufferedDispatchFrame.GetDispatchBinForWrite());
    CgsGraphics::gTextureScopeTable.BeginFrame();
    mCoronaManager.Clear();
}

// ARTIST 823F5748. Each job owns its 240-byte context and a 25-list output array.
void BrnRendererModule::CreateObjectToMeshJob(ERendererModelOnlyDispatchJob luJob,
    const CgsGraphics::DispatchObjectContext& lDispatchObjectContextDefaults,
    CgsGraphics::DispatchPacketInterpreter* lpDispatchInterpreter,
    ERendererDoubleBufferedDispatchListID leInputJobList, s32 luGroupIndex, s32 luGroupSize)
{
    ObjectToMeshJobInfo lObjectToMeshJobInfo;                                           // DWARF :1769
    CgsGraphics::DispatchList* lpDispatchListInput =
        mDoubleBufferedDispatchFrame.GetDispatchFrameForRead().GetList(leInputJobList);  // DWARF :1771

    lObjectToMeshJobInfo.muListID = luJob;
    lObjectToMeshJobInfo.mpDispatchInterpreter = lpDispatchInterpreter;
    lObjectToMeshJobInfo.mpDispatchObjectContext = &maObjectToMeshJobContext[luJob];
    lObjectToMeshJobInfo.mpDispatchListInput = lpDispatchListInput;
    std::memcpy(lObjectToMeshJobInfo.mpDispatchObjectContext, &lDispatchObjectContextDefaults,
        sizeof(CgsGraphics::DispatchObjectContext));
    lObjectToMeshJobInfo.mpDispatchObjectContext->muDispatchListRelativeOffset = luGroupIndex;
    lObjectToMeshJobInfo.mpaDispatchListOutputArray = mapaObjectToMeshJobOutputDispatchLists[luJob];
    lObjectToMeshJobInfo.muDispatchListOutputCount = 25;
    CgsGraphics::DispatchCommand* lpOutputBinStart = lpDispatchInterpreter->GetSingleBufferedDispatchFrame()->GetBin().GetBase();   // DWARF :1785, `void *` there
    lObjectToMeshJobInfo.mpDispatchBinMasterAddress = lpOutputBinStart;
    lObjectToMeshJobInfo.muSharedMemoryStartAddress = BrnDispatchBinSharedMemory::suSharedMemoryAddress;
    lObjectToMeshJobInfo.mpSharedMemoryBlockNextFreeAtomic = BrnDispatchBinSharedMemory::spBlockNextFree_Atomic;
    lObjectToMeshJobInfo.muSharedMemoryBlockMax = BrnDispatchBinSharedMemory::suBlockMax;

    CGS_ASSERT_AT(0 <= luGroupIndex && luGroupIndex < luGroupSize,
        "0 <= luGroupIndex && luGroupIndex < luGroupSize", CGS_ARTIST_BRNRENDERERMODULE_FILE, 1794);

    u32 luObjectCount = lpDispatchListInput->GetCount();                                // DWARF :1797
    const u32 luBlocksRequired = (luObjectCount + 127u) >> 7;                           // DWARF :1799
    lObjectToMeshJobInfo.miStartIndex = (luBlocksRequired * luGroupIndex / static_cast<u32>(luGroupSize)) << 7;
    lObjectToMeshJobInfo.miEndIndex = (luBlocksRequired * (luGroupIndex + 1) / static_cast<u32>(luGroupSize)) << 7;
    lObjectToMeshJobInfo.mbSoftwareBreakpointOnEntry = false;
    _FillInObjectToMeshJobData(&maObjectToMeshJob[luJob], &maObjectToMeshJobData[luJob], lObjectToMeshJobInfo);
}

// ARTIST 823F5898. Keep the two producer modes and the original list merge order.
void BrnRendererModule::ConvertObjectsToMeshes(CgsGraphics::BufferedDispatchFrame& lDoubleBufferedDisplayBuffer,
    CgsGraphics::DispatchFrame& lSingleBufferedDispatchFrame,
    CgsGraphics::DispatchPacketInterpreter* lpDispatchInterpreter,
    const CgsGraphics::DispatchObjectContext& lDispatchObjectContextShared)
{
    using namespace CgsGraphics;
    DispatchFrame* lpDispatchFrame = lpDispatchInterpreter->GetSingleBufferedDispatchFrame();   // DWARF :1835
    DispatchBin* lpDispatchBin = &lpDispatchFrame->GetBin();                                    // DWARF :1836
    bool lbObjectToMeshViaJobs = gbObjectToMeshJobsEnabled;                                     // DWARF :1838
    if (lbObjectToMeshViaJobs)
    {
        const u32 KU_CACHE_LINE_SIZE = 128;                                                     // DWARF :1844
        for (u32 luJob = 0; luJob < KU_NUM_OBJECT_TO_MESH_DISPATCH_JOBS; ++luJob)
        {
            u32 lBytesForDispatchLists = 25 * sizeof(DispatchList);                             // DWARF :1849
            lpDispatchBin->Align(KU_CACHE_LINE_SIZE);
            u32 lQuadWordsForDispatchLists = lBytesForDispatchLists / sizeof(DispatchCommand);  // DWARF :1854
            mapaObjectToMeshJobOutputDispatchLists[luJob] =
                static_cast<DispatchList*>(lpDispatchBin->AllocateMemoryFast(lQuadWordsForDispatchLists));
        }

        lpDispatchBin->Align(KU_CACHE_LINE_SIZE);
        void* lpDispatchBinCurrent = lpDispatchBin->GetBinCurrent();                            // DWARF :1860
        void* lpDispatchBinEnd = lpDispatchBin->GetBase() + lpDispatchBin->GetSizeQwords();     // DWARF :1861
        ptrdiff_t lDispatchBinAvailableBytes = (reinterpret_cast<ptrdiff_t>(lpDispatchBinEnd) -
            reinterpret_cast<ptrdiff_t>(lpDispatchBinCurrent)) & ~static_cast<ptrdiff_t>(KU_CACHE_LINE_SIZE - 1);  // DWARF :1863
        u32 luQuadWordsAvailable =
            lDispatchBinAvailableBytes / static_cast<ptrdiff_t>(sizeof(DispatchCommand)) - 1;   // DWARF :1866
        BrnDispatchBinSharedMemory::suSharedMemoryAddress =
            reinterpret_cast<uintptr_t>(lpDispatchBin->AllocateMemoryFast(luQuadWordsAvailable));
        u32 luBlocksShared = luQuadWordsAvailable / DispatchBin::KU_BLOCK_SIZE_IN_QUAD_WORDS;   // DWARF :1872
        EA::Jobs::AtomicStore(BrnDispatchBinSharedMemory::spBlockNextFree_Atomic, 0);
        BrnDispatchBinSharedMemory::suBlockMax = luBlocksShared;

        // PS3 lines :1883..:1958, one call per job.
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_World_Part0, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListWorld, 0, 4);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_World_Part1, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListWorld, 1, 4);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_World_Part2, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListWorld, 2, 4);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_World_Part3, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListWorld, 3, 4);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_Car_Part0, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListCar, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_Shadow0, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListShadow0, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_Shadow1, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListShadow1, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_Shadow0BackFaceCull, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListShadow0BackFaceCull, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_Shadow1BackFaceCull, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListShadow1BackFaceCull, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_Shadow2, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListShadow2, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_EnvmapPosX, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListEnvmapPosX, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_EnvmapNegX, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListEnvmapNegX, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_EnvmapPosY, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListEnvmapPosY, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_EnvmapNegY, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListEnvmapNegY, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_EnvmapPosZ, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListEnvmapPosZ, 0, 1);
        CreateObjectToMeshJob(eRendererModelOnlyDispatchJob_EnvmapNegZ, lDispatchObjectContextShared, lpDispatchInterpreter,
            eRendererModelOnlyDispatchListEnvmapNegZ, 0, 1);

        if (gbObjectToMeshJobsWide)
        {
            for (u32 luJob = 0; luJob < KU_NUM_OBJECT_TO_MESH_DISPATCH_JOBS; ++luJob)
                CgsSystem::JobManager()->AddJobs(&maObjectToMeshJob[luJob], 1);
        }
        else
        {
            for (u32 luJob = 1; luJob < KU_NUM_OBJECT_TO_MESH_DISPATCH_JOBS; ++luJob)
                maObjectToMeshJob[luJob].DependsOn(maObjectToMeshJob[luJob - 1], EA::Jobs::Event::EVENT_WHEN_JOB_END);
            CgsSystem::JobManager()->AddTree(maObjectToMeshJob[KU_NUM_OBJECT_TO_MESH_DISPATCH_JOBS - 1]);
        }
        for (u32 luJob = 0; luJob < KU_NUM_OBJECT_TO_MESH_DISPATCH_JOBS; ++luJob)
            maObjectToMeshJob[luJob].WaitOn();

        u32 luNextFreeBlockInSharedMemory = *BrnDispatchBinSharedMemory::spBlockNextFree_Atomic;                        // DWARF :1991
        if (luNextFreeBlockInSharedMemory > BrnDispatchBinSharedMemory::suBlockMax)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Object-to-mesh conversion jobs failed due to insufficient memory.",
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNRENDERERMODULE_FILE, 2001));
            CgsDev::Assert::EndAssert();
            luNextFreeBlockInSharedMemory = BrnDispatchBinSharedMemory::suBlockMax;
        }
        uintptr_t luNextFreeByteInSharedMemory = BrnDispatchBinSharedMemory::suSharedMemoryAddress +
            luNextFreeBlockInSharedMemory * (DispatchBin::KU_BLOCK_SIZE_IN_QUAD_WORDS * sizeof(DispatchCommand));   // DWARF :2004
        lpDispatchBin->SetBinCurrent(reinterpret_cast<DispatchCommand*>(luNextFreeByteInSharedMemory));

        for (u32 luJob = 0; luJob < KU_NUM_OBJECT_TO_MESH_DISPATCH_JOBS; ++luJob)
        {
            for (u32 luList = 0; luList < 25; ++luList)
            {
                DispatchList* lpListFromJob = &mapaObjectToMeshJobOutputDispatchLists[luJob][luList];   // DWARF :2017
                lpListFromJob->ReconnectChainBlocks();
                lSingleBufferedDispatchFrame.GetList(luList)->Append(lpListFromJob);
            }
        }

        // PS3 lines :2024..:2038, one call per merged list.
        lSingleBufferedDispatchFrame.GetList(11)->Append(lSingleBufferedDispatchFrame.GetList(12));
        lSingleBufferedDispatchFrame.GetList(11)->Append(lSingleBufferedDispatchFrame.GetList(13));
        lSingleBufferedDispatchFrame.GetList(11)->Append(lSingleBufferedDispatchFrame.GetList(14));
        lSingleBufferedDispatchFrame.GetList(15)->Append(lSingleBufferedDispatchFrame.GetList(16));
        lSingleBufferedDispatchFrame.GetList(15)->Append(lSingleBufferedDispatchFrame.GetList(17));
        lSingleBufferedDispatchFrame.GetList(15)->Append(lSingleBufferedDispatchFrame.GetList(18));
        lSingleBufferedDispatchFrame.GetList(21)->Append(lSingleBufferedDispatchFrame.GetList(22));
        lSingleBufferedDispatchFrame.GetList(21)->Append(lSingleBufferedDispatchFrame.GetList(23));
        lSingleBufferedDispatchFrame.GetList(21)->Append(lSingleBufferedDispatchFrame.GetList(24));
    }
    else
    {
        for (u32 luListIndex = 0; luListIndex < eRendererModelOnlyDispatchListEnd; ++luListIndex)
        {
            mShaderConstantTable.ResetShadowingForDispatch();
            gTextureScopeTable.ClearDispatchThreadPointers();
            DispatchObjectContext lDispatchObjectContextForThisList;                            // DWARF :2049
            std::memcpy(&lDispatchObjectContextForThisList, &lDispatchObjectContextShared,
                sizeof(lDispatchObjectContextForThisList));
            lDoubleBufferedDisplayBuffer.GetDispatchFrameForRead().GetList(luListIndex)->DispatchAllObjectToMesh(
                lpDispatchInterpreter, lpDispatchInterpreter->GetSingleBufferedDispatchFrame(),
                &lDispatchObjectContextForThisList, 0, -1);
        }
    }
}

// ARTIST 82405A30. Three untextured strips in the standard 2D state.
void BrnRendererModule::RenderThreeThreadMonitors(bool lbUpdateOver, bool lbDispatchOver, bool lbGpuOver)
{
    mIm2dRendererUntex.BeginRendering();
    mIm2dRendererUntex.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    mIm2dRendererUntex.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);

    float lRed[3];                                                                              // DWARF :2073, one a strip
    float lGreen[3];                                                                            // DWARF :2074
    const float kfRectLeft = 0.55f;                                                             // DWARF :2075..:2079
    const float kfRectTop = 0.91f;
    const float kfRectBottom = 0.94f;
    const float kfRectRight = 0.565f;
    const float kfXOffset = 0.02f;
    CgsGraphics::Basic2dColouredVertex lVertexList[3][4];                                       // DWARF :2081
    lVertexList[0][0].mv2Pos.Set(kfRectLeft, kfRectTop);
    lVertexList[0][1].mv2Pos.Set(kfRectLeft, kfRectBottom);
    lVertexList[0][2].mv2Pos.Set(kfRectRight, kfRectTop);
    lVertexList[0][3].mv2Pos.Set(kfRectRight, kfRectBottom);
    lVertexList[1][0].mv2Pos.Set(kfRectLeft + kfXOffset, kfRectTop);
    lVertexList[1][1].mv2Pos.Set(kfRectLeft + kfXOffset, kfRectBottom);
    lVertexList[1][2].mv2Pos.Set(kfRectRight + kfXOffset, kfRectTop);
    lVertexList[1][3].mv2Pos.Set(kfRectRight + kfXOffset, kfRectBottom);
    lVertexList[2][0].mv2Pos.Set(kfRectLeft + kfXOffset * 2.0f, kfRectTop);
    lVertexList[2][1].mv2Pos.Set(kfRectLeft + kfXOffset * 2.0f, kfRectBottom);
    lVertexList[2][2].mv2Pos.Set(kfRectRight + kfXOffset * 2.0f, kfRectTop);
    lVertexList[2][3].mv2Pos.Set(kfRectRight + kfXOffset * 2.0f, kfRectBottom);
    if (lbUpdateOver)                                                                         // :2098
    {
        lRed[0] = 255.0f;
        lGreen[0] = 0.0f;
    }
    else
    {
        lRed[0] = 0.0f;
        lGreen[0] = 255.0f;
    }
    rw::RGBA lVertexColour0(lRed[0], lGreen[0], 0, 255);                                       // DWARF :2109
    lVertexList[0][0].mv4Colour = lVertexColour0;
    lVertexList[0][1].mv4Colour = lVertexColour0;
    lVertexList[0][2].mv4Colour = lVertexColour0;
    lVertexList[0][3].mv4Colour = lVertexColour0;
    if (lbDispatchOver)                                                                         // :2117
    {
        lRed[1] = 255.0f;
        lGreen[1] = 0.0f;
    }
    else
    {
        lRed[1] = 0.0f;
        lGreen[1] = 255.0f;
    }
    rw::RGBA lVertexColour1(lRed[1], lGreen[1], 0, 255);                                       // DWARF :2128
    lVertexList[1][0].mv4Colour = lVertexColour1;
    lVertexList[1][1].mv4Colour = lVertexColour1;
    lVertexList[1][2].mv4Colour = lVertexColour1;
    lVertexList[1][3].mv4Colour = lVertexColour1;
    if (lbGpuOver)                                                                         // :2136
    {
        lRed[2] = 255.0f;
        lGreen[2] = 0.0f;
    }
    else
    {
        lRed[2] = 0.0f;
        lGreen[2] = 255.0f;
    }
    rw::RGBA lVertexColour2(lRed[2], lGreen[2], 0, 255);                                       // DWARF :2147
    lVertexList[2][0].mv4Colour = lVertexColour2;
    lVertexList[2][1].mv4Colour = lVertexColour2;
    lVertexList[2][2].mv4Colour = lVertexColour2;
    lVertexList[2][3].mv4Colour = lVertexColour2;

    mIm2dRendererUntex.SetTransform(CgsGraphics::Im2dTransform::GetDefault());
    mIm2dRendererUntex.SetProgram(0);
    mIm2dRendererUntex.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList[0], 4);
    mIm2dRendererUntex.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList[1], 4);
    mIm2dRendererUntex.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList[2], 4);
    mIm2dRendererUntex.EndRendering();
}

// ARTIST 0x8240BFA8. The locals are DWARF's (BrnRendererModule.cpp:2188..3429), the statements follow the PS3 line table.
// Four DWARF locals have no code in ARTIST and are left out: lPatchTask (:2354, the PS3 shader patcher), sbBulkOcclusion (:2748),
// luOldFormat (:3300) and lbDiskError (:3352).
void BrnRendererModule::Render(BrnEffects::EffectsModule* lpEffectsModule,
                               const BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
{
    using namespace CgsGraphics;
    using CgsDev::PerfMonCpu;
    using CgsDev::PerfMonGpu;

    CGS_ASSERT_AT(shadow::Device::FrameBegin(), "shadow::Device::FrameBegin()", CGS_ARTIST_BRNRENDERERMODULE_FILE, 2185);
    PerfMonCpu::StartMonitor(mCpuMonitors.miWholeDispatchThread);
    PerfMonCpu::StartMonitor(miCpuPerfMonDispatchThread);

    // DWARF has these two the other way round (:2188, :2189); ARTIST takes the single-buffered address first (0x8240C054, 0x8240C05C).
    DispatchFrame& lSingleBufferedDispatchFrame = mSingleBufferedDispatchFrame;
    BufferedDispatchFrame& lDoubleBufferedDisplayBuffer = mDoubleBufferedDispatchFrame;
    DispatchPacketInterpreter* lpDispatchInterpreter = mpInterpreter;

    DispatchObjectContext lDispatchObjectContextShared;
    CgsGraphics::DispatchMeshContext lDispatchMeshContext;

    DrawRenderable::SetPreZMode(mbRenderPreZ);
    DrawRenderable::SetPreZAlpha(mbRenderPreZAlpha);
    if (mbPreZNearOnly)
        DrawRenderable::SetPreZNearThreshold(mfPreZDistanceThreshold);
    else
        DrawRenderable::SetPreZNearThreshold(100000.0f);   // 0x820080E8
    DrawRenderableMesh::SetOcclusionManager(&mOcclusionCullManager);
    DrawRenderableMesh::SetOcclusionCullIndexCountThreshold(muOcclusionCullIndexCountThreshold);

    lDispatchObjectContextShared.mbPreZEnabled = mbRenderPreZ;
    lDispatchObjectContextShared.mbPreZAlpha = mbRenderPreZAlpha;
    lDispatchObjectContextShared.mvfPreZNearThreshold = mfPreZDistanceThreshold;
    lDispatchObjectContextShared.muDispatchListRelativeOffset = 0;
    lDispatchObjectContextShared.mpJobState = 0;
    lDispatchObjectContextShared.ResetShadowing();
    mOcclusionCullManager.SetOccludeeNearClipOffset(mfOccludeeNearClipOffset);

    mLoadingScreenRenderer.AddCommand(lpDispatchThreadInputBuffer->GetLoadingScreenCommand());

    CGS_ASSERT_AT(lpDispatchThreadInputBuffer->IsReadBuffer(), "lpDispatchThreadInputBuffer->IsReadBuffer()", CGS_ARTIST_BRNRENDERERMODULE_FILE, 2223);
    lpDispatchThreadInputBuffer->LockForRead();
    Matrix44 lMainCameraViewProjectionMatrix;
    lMainCameraViewProjectionMatrix = lpDispatchThreadInputBuffer->GetOcclusionViewProjectionMatrix();
    mOcclusionCullManager.SetViewProjectionMatrix(lMainCameraViewProjectionMatrix);
    lpDispatchThreadInputBuffer->UnlockForRead();

    lSingleBufferedDispatchFrame.Reset();
    lpDispatchInterpreter->SetTime(0.0f);
    lpDispatchInterpreter->SetSingleBufferedDispatchFrame(&lSingleBufferedDispatchFrame);

    PerfMonCpu::StartMonitor(mCpuMonitors.miObjectToMeshListConversion);
    ConvertObjectsToMeshes(lDoubleBufferedDisplayBuffer, lSingleBufferedDispatchFrame, lpDispatchInterpreter, lDispatchObjectContextShared);
    PerfMonCpu::StopMonitor(mCpuMonitors.miObjectToMeshListConversion);

    PerfMonCpu::StartMonitor(mCpuMonitors.miStartSortJobs);
    SortDispatchLists(lSingleBufferedDispatchFrame);
    PerfMonCpu::StopMonitor(mCpuMonitors.miStartSortJobs);

    const bool8_t lbMotionBlurEnabled = mEffectsArbitrator.GetMotionBlurData().IsActive();
    const u8 luStencilValueWorld = static_cast<u8>(static_cast<s32>(mEffectsArbitrator.GetMotionBlurData().GetWorldBlendAmount() * 255.0f));   // 0x82010C20
    const u8 luStencilValueVehicles = static_cast<u8>(static_cast<s32>(mEffectsArbitrator.GetMotionBlurData().GetCarsBlendAmount() * 255.0f));   // 0x82010C20

    PerfMonCpu::StartMonitor(mCpuMonitors.miEffectsUpdate);
    lpEffectsModule->DispatchThreadUpdate(lpDispatchThreadInputBuffer);
    PerfMonCpu::StopMonitor(mCpuMonitors.miEffectsUpdate);

    bool lbDoRender = (meFrameStallStage == E_FRAMESTALL_NOT_STALLED) || (meFrameStallStage == E_FRAMESTALL_SYNCING_BUFFERS);
    renderengine::PixelBuffer* lpBackBuffer = renderengine::Device::GetBackBuffer();

    CGS_ASSERT_AT(lpDispatchThreadInputBuffer->IsReadBuffer(), "lpDispatchThreadInputBuffer->IsReadBuffer()", CGS_ARTIST_BRNRENDERERMODULE_FILE, 2274);
    lpDispatchThreadInputBuffer->LockForRead();
    if (lbDoRender)
    {
        bool lbRenderAtFullFrameRate = lpDispatchThreadInputBuffer->GetIsRenderingAtFullFrameRate();
        if (mLoadingScreenRenderer.IsRenderingLoadingScreen())
        {
            lbRenderAtFullFrameRate = true;
        }
        if (lbRenderAtFullFrameRate != mbIsRenderingAtFullFrameRate)
        {
            mbIsRenderingAtFullFrameRate = lbRenderAtFullFrameRate;
            if (lbRenderAtFullFrameRate)
            {
                renderengine::Device::SetNumVSyncToWait(1);
            }
            else
            {
                renderengine::Device::SetNumVSyncToWait(2);
            }
        }

        const bool lbEnableCalibrationUnfriendlyPostFx = lpDispatchThreadInputBuffer->GetCalibrationUnfriendlyEnablePostFx();
        const bool lbIsStalled = lpDispatchThreadInputBuffer->GetIsStalled();
        const bool lbRenderParticles = mbRenderParticles && lbEnableCalibrationUnfriendlyPostFx && !lbIsStalled;

        const BrnParticle::ParticleModule::ParticleRenderData& lParticleRenderData = *lpDispatchThreadInputBuffer->GetParticleRenderData();
        BrnParticle::ParticleModule* lpParticleModule = lParticleRenderData.mpParticleModule;
        PerfMonCpu::StartMonitor(mCpuMonitors.miBuildParticleVertexBuffers);
        if (lbRenderParticles)
        {
            lpParticleModule->BeginParticleRenderJob(lParticleRenderData);
            lpParticleModule->BuildLionVertexBuffers(lParticleRenderData);
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miBuildParticleVertexBuffers);

        const BrnShaderConstantsFrame& lShaderConstantsFrame = maShaderConstantsFrames[mu8ShaderConstantsFrameInternal];
        const f32 lTime = lShaderConstantsFrame.GetGameTime();
        const f32 lfWhiteLevel = lShaderConstantsFrame.GetWhiteLevel();
        lpDispatchInterpreter->SetTime(lTime);

        PerfMonGpu::StartProfiling();

        mu32NumWorldOpaqueObjectTotals += lSingleBufferedDispatchFrame.GetList(11)->GetCount();
        mu32NumCarOpaqueObjectTotals += lSingleBufferedDispatchFrame.GetList(19)->GetCount();
        mu32NumWorldTransparentObjectTotals += lSingleBufferedDispatchFrame.GetList(15)->GetCount();
        mu32NumCarTransparentObjectTotals += lSingleBufferedDispatchFrame.GetList(20)->GetCount();
        mu32NumShadowObjectTotals += lSingleBufferedDispatchFrame.GetList(0)->GetCount()
                                   + lSingleBufferedDispatchFrame.GetList(1)->GetCount()
                                   + lSingleBufferedDispatchFrame.GetList(2)->GetCount()
                                   + lSingleBufferedDispatchFrame.GetList(3)->GetCount()
                                   + lSingleBufferedDispatchFrame.GetList(4)->GetCount();
        ++mu32DispatchFrameCounter;
        if (mu32DispatchFrameCounter == 60)
        {
            mu32NumWorldOpaqueObjects = mu32NumWorldOpaqueObjectTotals / 60;
            mu32NumCarOpaqueObjects = mu32NumCarOpaqueObjectTotals / 60;
            mu32NumWorldTransparentObjects = mu32NumWorldTransparentObjectTotals / 60;
            mu32NumCarTransparentObjects = mu32NumCarTransparentObjectTotals / 60;
            mu32NumShadowObjects = mu32NumShadowObjectTotals / 60;
            mu32NumWorldOpaqueObjectTotals = 0;
            mu32NumCarOpaqueObjectTotals = 0;
            mu32NumWorldTransparentObjectTotals = 0;
            mu32NumCarTransparentObjectTotals = 0;
            mu32NumShadowObjectTotals = 0;
            mu32DispatchFrameCounter = 0;
        }

        PerfMonCpu::StartMonitor(mCpuMonitors.miStartTintBlendJob);
        if (mbRenderPostFX)
        {
            BrnPostFx& lPostFX = msPostFx;
            bool lbUseTint;
            rw::graphics::postfx::ColourCube* lapColourCubes[BrnGraphics::EffectsArbitrator::KU_TINT_COLOUR_CUBE_CNT];
            f32 lafWeights[BrnGraphics::EffectsArbitrator::KU_TINT_COLOUR_CUBE_CNT];

            lbUseTint = mEffectsArbitrator.EvalTint(lapColourCubes, lafWeights) && lbEnableCalibrationUnfriendlyPostFx;
            lPostFX.SetTint(lbUseTint);
            if (lbUseTint)
            {
                for (u32 luCubeIdx = 0; luCubeIdx < BrnGraphics::EffectsArbitrator::KU_TINT_COLOUR_CUBE_CNT; ++luCubeIdx)
                {
                    if (lapColourCubes[luCubeIdx])
                    {
                        lPostFX.SetColourCube(luCubeIdx, lapColourCubes[luCubeIdx]);
                        lPostFX.SetTintBlendFactor(luCubeIdx, lafWeights[luCubeIdx]);
                    }
                    else
                    {
                        lPostFX.SetTintBlendFactor(luCubeIdx, lafWeights[luCubeIdx]);
                    }
                }
                lPostFX.BeginTintBlend();
            }
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miStartTintBlendJob);

        shadow::Device::ResetShadowing();
        shadow::Device::SetState(mpShadowMapTextureState[0], 15);
        if (mpGlassFractureTextureState)
        {
            shadow::Device::SetState(mpGlassFractureTextureState, 14);
        }
        shadow::Device::SetState(mpEnvMapTextureState, 13);

        PerfMonGpu::StartMonitor(mGpuMonitors.miShadowmap);
        D3DDevice_SetShaderGPRAllocation(gpD3DDevice, 0, 64, 64);
        if (mRenderSwitches.mbRenderShadows)
        {
            PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchShadowmapNearCSMList);
            mShadowMapRenderManager.BeginRenderShadowMap(0, true, &mAllocatedRenderTargets);

            mShadowMapRenderManager.BeginFrontFaceCullRender();
            PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnShadowNearSortJob);
            maShadowMapSortJob[0].WaitOn();
            PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnShadowNearSortJob);
            lSingleBufferedDispatchFrame.GetList(0)->DispatchAllMeshesZOnly(lpDispatchInterpreter, &lDispatchMeshContext);
            mShadowMapRenderManager.EndFrontFaceCullRender();

            PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnShadowNearSortJob);
            maShadowMapSortJob[1].WaitOn();
            PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnShadowNearSortJob);
            mShadowMapRenderManager.BeginBackFaceCullRender();
            lSingleBufferedDispatchFrame.GetList(2)->DispatchAllMeshesZOnly(lpDispatchInterpreter, &lDispatchMeshContext);
            mShadowMapRenderManager.EndBackFaceCullRender();
            mShadowMapRenderManager.EndRenderShadowMap(0, &mAllocatedRenderTargets);
            PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchShadowmapNearCSMList);

            PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchShadowmapFarCSMList);
            mShadowMapRenderManager.BeginRenderShadowMap(1, true, &mAllocatedRenderTargets);

            mShadowMapRenderManager.BeginFrontFaceCullRender();
            PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnShadowFarSortJob);
            maShadowMapSortJob[2].WaitOn();
            PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnShadowFarSortJob);
            lSingleBufferedDispatchFrame.GetList(1)->DispatchAllMeshesZOnly(lpDispatchInterpreter, &lDispatchMeshContext);
            mShadowMapRenderManager.EndFrontFaceCullRender();

            PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnShadowFarSortJob);
            maShadowMapSortJob[3].WaitOn();
            PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnShadowFarSortJob);
            mShadowMapRenderManager.BeginBackFaceCullRender();
            lSingleBufferedDispatchFrame.GetList(3)->DispatchAllMeshesZOnly(lpDispatchInterpreter, &lDispatchMeshContext);
            mShadowMapRenderManager.EndBackFaceCullRender();
            mShadowMapRenderManager.EndRenderShadowMap(1, &mAllocatedRenderTargets);
            PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchShadowmapFarCSMList);

            PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchShadowmapFarCSMList);
            PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnShadowFarSortJob);
            maShadowMapSortJob[4].WaitOn();
            PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnShadowFarSortJob);
            mShadowMapRenderManager.BeginRenderShadowMap(2, true, &mAllocatedRenderTargets);
            mShadowMapRenderManager.BeginFrontFaceCullRender();
            lSingleBufferedDispatchFrame.GetList(4)->DispatchAllMeshesZOnly(lpDispatchInterpreter, &lDispatchMeshContext);
            mShadowMapRenderManager.EndFrontFaceCullRender();
            mShadowMapRenderManager.EndRenderShadowMap(2, &mAllocatedRenderTargets);
            PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchShadowmapFarCSMList);
        }
        D3DDevice_SetShaderGPRAllocation(gpD3DDevice, 0, 48, 80);
        PerfMonGpu::StopMonitor(mGpuMonitors.miShadowmap);

        PerfMonGpu::StartMonitor(mGpuMonitors.miEnvironmentMap);
        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchEnvmapLists);
        if (mRenderSwitches.mbRenderEnvmap)
        {
            for (u32 luFace = 0; luFace < 6; ++luFace)
            {
                PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnEnvmapSortJobs);
                maEnvmapSortJobs[luFace].WaitOn();
                PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnEnvmapSortJobs);
                if (lpDispatchThreadInputBuffer->GetEnvMapFaceRender(luFace))
                {
                    BeginRenderEnvironmentMapFace(luFace, lfWhiteLevel);
                    shadow::Device::LockRasteriserState();
                    shadow::Device::LockDepthStencilState();
                    lSingleBufferedDispatchFrame.GetList(luFace + 5)->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
                    shadow::Device::UnlockRasteriserState();
                    shadow::Device::UnlockDepthStencilState();
                    BrnShaderConstantsFrame lShaderConstantsFrame = maShaderConstantsFrames[mu8ShaderConstantsFrameInternal];
                    mSkyDome.RenderToEnvironmentMap(static_cast<BrnGraphics::EEnvironmentMapFace>(luFace),
                        &mIm3dRendererSkyDome, mpCloudDensity0Texture, mpCloudLighting0Texture, &lShaderConstantsFrame);
                    EndRenderEnvironmentMapFace(luFace);
                }
            }
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchEnvmapLists);
        PerfMonGpu::StopMonitor(mGpuMonitors.miEnvironmentMap);

        BeginRenderAntiAliased(lfWhiteLevel, lbMotionBlurEnabled, luStencilValueWorld);

        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchPreZ);
        PerfMonGpu::StartMonitor(mGpuMonitors.miPreZ);
        PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnPreZSortJob);
        mPreZSortJob.WaitOn();
        PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnPreZSortJob);
        if (mbRenderPreZ)
        {
            lSingleBufferedDispatchFrame.GetList(21)->DispatchAllMeshesZOnly(lpDispatchInterpreter, &lDispatchMeshContext);
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miPreZ);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchPreZ);

        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchCarLists);
        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchCarOpaqueList);
        PerfMonGpu::StartMonitor(mGpuMonitors.miCarOpaque);
        PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnCarOpaqueSortJob);
        mCarOpaqueSortJob.WaitOn();
        PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnCarOpaqueSortJob);
        if (mbRenderCarsOpaque)
        {
            if (lbMotionBlurEnabled)
            {
                shadow::Device::BeginForceStencilWrite(luStencilValueVehicles);
            }
            DispatchList* lpCarOpaqueList = lSingleBufferedDispatchFrame.GetList(19);
            s32 liCurrentIndex = 0;
            if (mOcclusionCullManager.IsOcclusionEnabled() && mbOcclusionCullCarOpaque)
            {
                while (liCurrentIndex != -1)
                {
                    mOcclusionCullManager.BeginQueries();
                    lpCarOpaqueList->DispatchAllMeshOcclusionQueries(lpDispatchInterpreter, liCurrentIndex, 64);
                    mOcclusionCullManager.EndQueries();
                    mOcclusionCullManager.BeginConditionalRender();
                    liCurrentIndex = lpCarOpaqueList->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, liCurrentIndex, 64);
                    mOcclusionCullManager.EndConditionalRender();
                }
            }
            else
            {
                lpCarOpaqueList->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
            }
            if (lbMotionBlurEnabled)
            {
                shadow::Device::EndForceStencilWrite();
            }
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miCarOpaque);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchCarOpaqueList);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchCarLists);

        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchWorldLists);
        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchWorldOpaqueList);
        PerfMonGpu::StartMonitor(mGpuMonitors.miWorldOpaque);
        PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnWorldOpaqueSortJob);
        mWorldOpaqueSortJob.WaitOn();
        PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnWorldOpaqueSortJob);
        if (mbRenderWorldOpaque)
        {
            DispatchList* lpWorldOpaqueList = lSingleBufferedDispatchFrame.GetList(11);
            if (mOcclusionCullManager.IsOcclusionEnabled() && mbOcclusionCullWorldOpaque)
            {
                // DWARF :2748 also lists a static sbBulkOcclusion that picks between two loops (:2752, :2773); ARTIST
                // 0x8240D054..0x8240D0C8 holds the second one only.
                s32 liCurrentIndex = 0;
                while (liCurrentIndex != -1)
                {
                    PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchOcclusionQueries);
                    mOcclusionCullManager.BeginQueries();
                    lpWorldOpaqueList->DispatchAllMeshOcclusionQueries(lpDispatchInterpreter, liCurrentIndex, 64);
                    mOcclusionCullManager.EndQueries();
                    PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchOcclusionQueries);
                    mOcclusionCullManager.BeginConditionalRender();
                    liCurrentIndex = lpWorldOpaqueList->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, liCurrentIndex, 64);
                    mOcclusionCullManager.EndConditionalRender();
                }
            }
            else
            {
                lpWorldOpaqueList->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
            }
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miWorldOpaque);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchWorldOpaqueList);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchWorldLists);

        BrnShaderConstantsFrame* lpShaderConstantsFrame = &maShaderConstantsFrames[mu8ShaderConstantsFrameInternal];
        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderSky);
        PerfMonGpu::StartMonitor(mGpuMonitors.miSky);
        if (mbRenderSky)
        {
            mSkyDome.Render(&mIm3dRendererSkyDome, mpCloudDensity0Texture, mpCloudLighting0Texture, lpShaderConstantsFrame);
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miSky);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderSky);

        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchWorldLists);
        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchWorldTransparentList);
        PerfMonGpu::StartMonitor(mGpuMonitors.miWorldTransparent);
        PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnWorldTransparentSortJob);
        mWorldTransparentSortJob.WaitOn();
        PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnWorldTransparentSortJob);
        if (mbRenderWorldTransparent)
        {
            if (mOcclusionCullManager.IsOcclusionEnabled() && mbOcclusionCullWorldTransparent)
            {
                mOcclusionCullManager.BeginQueries();
                lSingleBufferedDispatchFrame.GetList(15)->DispatchAllMeshOcclusionQueries(lpDispatchInterpreter, 0, -1);
                mOcclusionCullManager.EndQueries();
                mOcclusionCullManager.BeginConditionalRender();
                lSingleBufferedDispatchFrame.GetList(15)->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
                mOcclusionCullManager.EndConditionalRender();
            }
            else
            {
                lSingleBufferedDispatchFrame.GetList(15)->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
            }
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miWorldTransparent);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchWorldTransparentList);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchWorldLists);

        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchCarLists);
        PerfMonCpu::StartMonitor(mCpuMonitors.miDispatchCarTransparentList);
        PerfMonGpu::StartMonitor(mGpuMonitors.miCarTransparent);
        PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnCarTransparentSortJob);
        mCarTransparentSortJob.WaitOn();
        PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnCarTransparentSortJob);
        if (mbRenderCarsTransparent)
        {
            if (mbRenderBlobbyShadows)
            {
                mBlobbyShadowManager.Render(lMainCameraViewProjectionMatrix, &mIm3dRenderer, mpBlobbyShadowTexture,
                    mfBlobbyShadowAlpha, lfWhiteLevel);
            }
            if (lbMotionBlurEnabled)
            {
                shadow::Device::BeginForceStencilWrite(luStencilValueVehicles);
            }
            if (mOcclusionCullManager.IsOcclusionEnabled() && mbOcclusionCullCarTransparent)
            {
                mOcclusionCullManager.BeginQueries();
                lSingleBufferedDispatchFrame.GetList(20)->DispatchAllMeshOcclusionQueries(lpDispatchInterpreter, 0, -1);
                mOcclusionCullManager.EndQueries();
                mOcclusionCullManager.BeginConditionalRender();
                lSingleBufferedDispatchFrame.GetList(20)->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
                mOcclusionCullManager.EndConditionalRender();
            }
            else
            {
                lSingleBufferedDispatchFrame.GetList(20)->DispatchAllMeshes(lpDispatchInterpreter, &lDispatchMeshContext, 0, -1);
            }
            if (lbMotionBlurEnabled)
            {
                shadow::Device::EndForceStencilWrite();
            }
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miCarTransparent);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchCarTransparentList);
        PerfMonCpu::StopMonitor(mCpuMonitors.miDispatchCarLists);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderCoronas);
        PerfMonGpu::StartMonitor(mGpuMonitors.miCoronas);
        if (mbRenderCoronas)
        {
            mCoronaManager.Render(lfWhiteLevel);
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miCoronas);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderCoronas);

        PerfMonCpu::StartMonitor(mCpuMonitors.miWaitOnParticleVertexBuffersJob);
        if (lbRenderParticles)
        {
            lpParticleModule->WaitOnParticleRenderJob(lParticleRenderData);
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miWaitOnParticleVertexBuffersJob);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderFullResParticles);
        PerfMonGpu::StartMonitor(mGpuMonitors.miFullResParticles);
        if (lbRenderParticles)
        {
            lpParticleModule->RenderFullResParticles(lParticleRenderData);
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderFullResParticles);
        PerfMonGpu::StopMonitor(mGpuMonitors.miFullResParticles);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderIm3d);
        PerfMonGpu::StartMonitor(mGpuMonitors.miIm3dAndRacePositions);
        if (mbRenderWorldImmediateMode)
        {
            mIm3dRenderBufferUntex.Dispatch(&mIm3dRendererUntex);
            mIm3dRenderBuffer.Dispatch(&mIm3dRenderer);
            mIm3dBufferRacePosition.Dispatch(&mIm3dRenderer);
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miIm3dAndRacePositions);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderIm3d);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderDebugData);
        PerfMonGpu::StartMonitor(mGpuMonitors.miDebug3d);
        if (!mbDispatchThreadTakeScreenshot || mbCaptureOverlaysInScreenshot)
        {
            mIm3dDebugRenderBuffer.Dispatch(&mIm3dRenderer);
        }
        PerfMonGpu::StopMonitor(mGpuMonitors.miDebug3d);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderDebugData);

        ResolveMSAA(lfWhiteLevel, luStencilValueWorld);
        if (lbEnableCalibrationUnfriendlyPostFx)
        {
            ComputeSunCoronaVisibility();
        }

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderQuarterResParticles);
        PerfMonGpu::StartMonitor(mGpuMonitors.miQuarterResParticles);
        if (lbRenderParticles)
        {
            BeginQuarterResBuffer();
            CgsRenderTarget* const lpQuarterResBuffer = mAllocatedRenderTargets.GetParticleBuffer();
            lpQuarterResBuffer->GetRenderTarget()->Resolve(true, false);
            lpParticleModule->RenderQuarterResParticles(lParticleRenderData, lpQuarterResBuffer);
            if (lbEnableCalibrationUnfriendlyPostFx)
            {
                bool lbOverrideSunIntensity;
                f32 lfOverriddenSunIntensity;
                lbOverrideSunIntensity = mDebugComponent.GetOverrideSunBrightness();
                lfOverriddenSunIntensity = mDebugComponent.GetOverriddenSunBrightness();
                mSunCorona.RenderOccludedFlare(mAllocatedRenderTargets.GetSunCoronaBuffer(),
                    maShaderConstantsFrames[mu8ShaderConstantsFrameInternal].GetKeyLightColour(),
                    maShaderConstantsFrames[mu8ShaderConstantsFrameInternal].GetWhiteLevel(),
                    lfOverriddenSunIntensity, lbOverrideSunIntensity);
            }
            mAllocatedRenderTargets.GetParticleBuffer()->GetRenderTarget()->Resolve(false, true);
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderQuarterResParticles);
        PerfMonGpu::StopMonitor(mGpuMonitors.miQuarterResParticles);

        EndRenderAntiAliased();

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderPostFX);
        BrnPostFx& lPostFX = msPostFx;
        if (mbRenderPostFX)
        {
            D3DDevice_SetShaderGPRAllocation(gpD3DDevice, 0, 64, 64);
            {
                bool lbUseBloom;
                BrnEffects::BloomData lBloomData;
                lbUseBloom = mEffectsArbitrator.EvalBloom(lBloomData) && lbEnableCalibrationUnfriendlyPostFx;
                lPostFX.SetBloom(lbUseBloom);
                if (lbUseBloom)
                {
                    BrnPostFxBloomData* lpBloomData = lPostFX.GetBloom();
                    lpBloomData->mColour = lBloomData.mv4Scale;
                    lpBloomData->mfThreshold = lBloomData.mfThreshold * gfBloomThresholdScale;
                    lpBloomData->mfLuminance = lBloomData.mfLuminance * gfBloomLuminanceScale;
                }
            }
            {
                bool lbUseVignette;
                BrnEffects::VignetteData lVignetteData;
                lbUseVignette = mEffectsArbitrator.EvalVignette(lVignetteData) && lbEnableCalibrationUnfriendlyPostFx;
                lPostFX.SetVignette(lbUseVignette);
                if (lbUseVignette)
                {
                    rw::graphics::postfx::Vignette::State& lVignetteState = *lPostFX.GetVignetteState();
                    lVignetteState.SetInnerColour(lVignetteData.mv4InnerColour);
                    lVignetteState.SetOuterColour(lVignetteData.mv4OuterColour);
                    lVignetteState.SetSharpness(lVignetteData.mfSharpness);
                    lVignetteState.SetAngle(rw::math::fpu::DegToRad(lVignetteData.mfAngle));
                    lVignetteState.SetCenter(lVignetteData.mv2Centre);
                    lVignetteState.SetAmount(lVignetteData.mv2Amount);
                    lPostFX.GetVignette()->SetState(lVignetteState);
                }
            }
            {
                bool lbUseDepthOfField;
                BrnEffects::DepthOfFieldData lDepthOfFieldData;
                lbUseDepthOfField = mEffectsArbitrator.EvalDepthOfField(lDepthOfFieldData) && lbEnableCalibrationUnfriendlyPostFx;
                lPostFX.SetDepthOfField(lbUseDepthOfField);
                if (lbUseDepthOfField)
                {
                    rw::graphics::postfx::DepthOfField::State& lDofState = *lPostFX.GetDofState();
                    lDofState.SetFocalNearPlane(lDepthOfFieldData.mfNearPlane);
                    lDofState.SetFocalPlane1(lDepthOfFieldData.mfFocalPlane);
                    lDofState.SetFocalPlane2(lDepthOfFieldData.mfFocalPlane2);
                    lDofState.SetFocalFarPlane(lDepthOfFieldData.mfFarPlane);
                    lDofState.SetDofAmount(lDepthOfFieldData.mfDofAmount);
                    lDofState.SetProjectionNearPlane(0.1f);   // 0x82004014
                    lDofState.SetProjectionFarPlane(1000.0f);   // 0x82009E10
                    lPostFX.GetDepthOfField()->SetState(lDofState);
                }
            }
            {
                bool lbUseBlur;
                BrnEffects::BlurData lBlurData;
                lbUseBlur = mEffectsArbitrator.EvalBlur(lBlurData) && lbEnableCalibrationUnfriendlyPostFx;
                lPostFX.SetB4Blur(lbUseBlur);
                if (lbUseBlur)
                {
                    const f32 B4BLUR_OO_MAX_CAR_SPEED = 0.0060606059f;   // ARTIST 0x82048914

                    Vector3 lvPlayerAngularVelocity;
                    Vector2 lvBlurCentre;
                    Vector2 lvBlendCentre;
                    Vector2 lvBlendAmount;
                    f32 lfPlayerSpeedMPH;
                    f32 lfBlurStrength;

                    f32 lfBlurHorizontal = lBlurData.mv2BlurCentre.X();
                    f32 lfBlurVertical = lBlurData.mv2BlurCentre.Y();
                    f32 lfBlurSteeringOffset = -0.125f;   // 0x82009B70
                    f32 lfBlendHorizontal = lBlurData.mv2BlendCentre.X();
                    f32 lfBlendVertical = lBlurData.mv2BlendCentre.Y();
                    f32 lfBlendSteeringOffset = -0.125f;   // 0x82009B70
                    f32 lfBlendWidth;
                    f32 lfBlendHeight;

                    lvPlayerAngularVelocity = mEffectsArbitrator.GetAngularVelocity();
                    lfPlayerSpeedMPH = mEffectsArbitrator.GetSpeedMPH();
                    lfBlurStrength = lfPlayerSpeedMPH * B4BLUR_OO_MAX_CAR_SPEED;
                    if (lfBlurStrength > 1.0f)
                    {
                        lfBlurStrength = 1.0f;
                    }


                    lfBlurHorizontal = lfBlurHorizontal + lvPlayerAngularVelocity.Y() * lfBlurSteeringOffset;
                    lfBlendHorizontal = lfBlendHorizontal + lvPlayerAngularVelocity.Y() * lfBlendSteeringOffset;
                    lfBlendWidth = lBlurData.mv2BlendAmount.X() - rw::math::vpu::Abs(lvPlayerAngularVelocity.Y() * 0.25f);   // 0x82003F40
                    lfBlendHeight = lBlurData.mv2BlendAmount.Y();

                    lfBlurHorizontal = rw::math::vpu::Clamp(lfBlurHorizontal, 0.0f, 1.0f);
                    lfBlendHorizontal = rw::math::vpu::Clamp(lfBlendHorizontal, 0.0f, 1.0f);

                    lvBlurCentre = Vector2(lfBlurHorizontal, lfBlurVertical);
                    lvBlendCentre = Vector2(lfBlendHorizontal, lfBlendVertical);
                    lvBlendAmount = Vector2(lfBlendWidth, lfBlendHeight);

                    rw::graphics::postfx::B4Blur::State& lBlurState = *lPostFX.GetB4BlurState();
                    lBlurState.SetBlurAmount(lBlurData.mv2BlurAmount);
                    lBlurState.SetBlurOpacity(lBlurData.mfOpacity);
                    lBlurState.SetBlendCenter(lvBlendCentre);
                    lBlurState.SetBlurCenter(lvBlurCentre);
                    lBlurState.SetBlurVelocity(lBlurData.mfVelocity * lfBlurStrength * lfBlurStrength);
                    lBlurState.SetBlendAmount(lvBlendAmount);
                    lBlurState.SetBlendSharpness(lBlurData.mfSharpness);
                    lBlurState.SetBlendNoise(lBlurData.mfNoise);
                    lBlurState.SetBlendAngle(rw::math::fpu::DegToRad(lBlurData.mfAngle));
                    lPostFX.GetB4Blur()->SetState(lBlurState);
                }
            }
        }

        CgsRenderTarget* lpDestination = mAllocatedRenderTargets.GetBackBuffer();
        CgsRenderTarget* lpWorkBuffer = mAllocatedRenderTargets.GetDownSampleBuffer();
        PerfMonGpu::StartMonitor(mGpuMonitors.miPostFX);
        if (mbRenderPostFX)
        {
            BrnEffects::TintData2d lTintData2d;
            lTintData2d.mv4Colour.SetZero();
            if (lbEnableCalibrationUnfriendlyPostFx)
            {
                mEffectsArbitrator.EvalTint2d(lTintData2d);
            }
            const f32 lfBrightness = static_cast<f32>(lpDispatchThreadInputBuffer->GetBrightness()) * 0.01f - 0.5f;   // 0x82002138, 0x82001DA0
            const f32 lfContrast = static_cast<f32>(lpDispatchThreadInputBuffer->GetContrast()) * 0.01f + 0.5f;   // 0x82002138, 0x82001DA0

            MotionBlurState& lMotionBlurState = lPostFX.GetMotionBlurState();
            MotionBlurState::EQuality leBlurQuality = mEffectsArbitrator.GetMotionBlurData().IsExpensiveMotionBlur()
                ? MotionBlurState::E_QUALITY_EXPENSIVE : MotionBlurState::E_QUALITY_CHEAP;
            lMotionBlurState.Update(lParticleRenderData.mCgsCamera.GetViewMatrix(), lParticleRenderData.mCgsCamera.GetProjectionMatrix(),
                lParticleRenderData.mfCurrentTimeStep, leBlurQuality);

            renderengine::Texture* lpCalibrationTexture = 0;
            if (!lbEnableCalibrationUnfriendlyPostFx)
            {
                const CgsResource::ResourceHandle& lNewCalibrationTextureHandle = lpDispatchThreadInputBuffer->GetCalibrationTextureHandle();
                if (lNewCalibrationTextureHandle != CgsResource::NULLResourceHandle)
                {
                    mCalibrationTextureHandle = lNewCalibrationTextureHandle;
                }
                if (mCalibrationTextureHandle != CgsResource::NULLResourceHandle)
                {
                    lpCalibrationTexture = static_cast<renderengine::Texture*>(mCalibrationTextureHandle.GetResource()->GetMemoryResource());
                }
            }
            lPostFX.Render(mAllocatedRenderTargets, lpWorkBuffer->GetRenderTarget(),
                lpDestination->GetRenderTarget(), lTintData2d.mv4Colour, lbMotionBlurEnabled, lfBrightness,
                lfContrast, lfWhiteLevel, mfAspectCorrection, lpCalibrationTexture);
        }
        EndRenderPostFx(lpDestination->GetRenderTarget());
        D3DDevice_SetShaderGPRAllocation(gpD3DDevice, 0, 0, 0);
        PerfMonGpu::StopMonitor(mGpuMonitors.miPostFX);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderPostFX);

        PerfMonGpu::StartMonitor(mGpuMonitors.miMenusAndHud);
        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderHUD);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderHUD);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderDebugData);
        if (mbShowShadowMap)
        {
            float lfStartX = 0.7f;   // 0x8203B710
            float lfStartY = 0.0f;
            float lfWidth = 0.3f;   // 0x82004740
            float lfHeight = 0.3f;   // 0x82004740
            Vector2 lPosition(lfStartX, lfStartY);
            Vector2 lSize(lfWidth, lfHeight);
            shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
                E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
            shadow::Device::SetState(CgsBlendStateFactory::GetState(
                E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
            miShowShadowMapIndex = miShowShadowMapIndex % 4;
            // DWARF :3300 also lists luOldFormat, the PS3 texture format around the draw; ARTIST has no code for it.
            renderengine::Texture* lpTexture = mAllocatedRenderTargets.GetShadowMapBuffer(miShowShadowMapIndex)->GetDepthTexture();
            DebugDisplayRenderTarget(lpTexture, lPosition, lSize, rw::RGBA(255, 255, 255, 255));
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderDebugData);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderHUD);
        if (mbRenderHudImmediateMode)
        {
            mLoadingScreenRenderer.RenderBackground(&mIm2dRenderer);
            mIm2dRenderBuffer.Dispatch(&mIm2dRenderer);
            mIm3dBufferMenusAndHud.Dispatch(&mIm3dRenderer);
            mLoadingScreenRenderer.RenderForeground(&mIm2dRenderer);
        }
        if (mfAspectCorrection < 1.0f)
        {
            shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
                E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
            shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
                E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));
            shadow::Device::SetState(CgsBlendStateFactory::GetState(
                E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
            RenderLetterBoxBars(mIm2dRenderer, mfAspectCorrection);
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderHUD);
        PerfMonGpu::StopMonitor(mGpuMonitors.miMenusAndHud);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderHUD);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderHUD);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderDebugData);
        PerfMonGpu::StartMonitor(mGpuMonitors.miDebug2d);
        if (mbRenderHudImmediateMode && (!mbDispatchThreadTakeScreenshot || mbCaptureOverlaysInScreenshot))
        {
            mIm2dDebugRenderBuffer.Dispatch(&mIm2dRenderer);
        }
        if (mbRenderHudImmediateMode && (!mbDispatchThreadTakeScreenshot || mbCaptureOverlaysInScreenshot))
        {
            bool lbUpdateOver;
            bool lbDispatchOver;
            bool lbGpuOver;
            lpDispatchThreadInputBuffer->GetThreadsOverBudget(lbUpdateOver, lbDispatchOver, lbGpuOver);
            RenderThreeThreadMonitors(lbUpdateOver, lbDispatchOver, lbGpuOver);
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderDebugData);

        PerfMonCpu::StartMonitor(mCpuMonitors.miRenderHUD);
        PerfMonCpu::StopMonitor(mCpuMonitors.miRenderHUD);
        PerfMonGpu::StopMonitor(mGpuMonitors.miDebug2d);

        PerfMonCpu::StopMonitor(mCpuMonitors.miWholeDispatchThread);
        PerfMonCpu::StopMonitor(miCpuPerfMonDispatchThread);
        PerfMonCpu::StartMonitor(mCpuMonitors.miShowPixelBuffer);
        shadow::Device::FrameEnd();
        renderengine::Device::ShowPixelBuffer(lpBackBuffer);
        PerfMonCpu::StopMonitor(mCpuMonitors.miShowPixelBuffer);
        PerfMonGpu::StopProfiling();
        PerfMonCpu::StartMonitor(mCpuMonitors.miWholeDispatchThread);
        PerfMonCpu::StartMonitor(miCpuPerfMonDispatchThread);
    }
    else
    {
        PerfMonCpu::StopMonitor(mCpuMonitors.miWholeDispatchThread);
        PerfMonCpu::StopMonitor(miCpuPerfMonDispatchThread);
        PerfMonCpu::StartMonitor(mCpuMonitors.miShowPixelBuffer);
        shadow::Device::FrameEnd();
        renderengine::Device::ShowPixelBuffer(lpBackBuffer);
        PerfMonCpu::StopMonitor(mCpuMonitors.miShowPixelBuffer);
        PerfMonCpu::StartMonitor(mCpuMonitors.miWholeDispatchThread);
        PerfMonCpu::StartMonitor(miCpuPerfMonDispatchThread);
    }

    TakeScreenshot();
    PerfMonCpu::StartMonitor(mCpuMonitors.miClearGraphicsContext);
    ClearGraphicsContext();
    PerfMonCpu::StopMonitor(mCpuMonitors.miClearGraphicsContext);

    CGS_ASSERT_AT(lpDispatchThreadInputBuffer->IsReadBuffer(), "lpDispatchThreadInputBuffer->IsReadBuffer()", CGS_ARTIST_BRNRENDERERMODULE_FILE, 3557);
    lpDispatchThreadInputBuffer->UnlockForRead();
    PerfMonCpu::StopMonitor(mCpuMonitors.miWholeDispatchThread);
    PerfMonCpu::StopMonitor(miCpuPerfMonDispatchThread);
}

// ARTIST 823F5F70. The wide path submits four shadow jobs; the chained path
// links all five before attaching the first environment-map job.
void BrnRendererModule::SortDispatchLists(CgsGraphics::DispatchFrame& lDisplayBuffer)
{
    PrepareRadixSortJob(&maShadowMapSortJob[0], &maShadowMapSortJobData[0], lDisplayBuffer.GetList(0));
    PrepareRadixSortJob(&maShadowMapSortJob[1], &maShadowMapSortJobData[1], lDisplayBuffer.GetList(2));
    PrepareRadixSortJob(&maShadowMapSortJob[2], &maShadowMapSortJobData[2], lDisplayBuffer.GetList(1));
    PrepareRadixSortJob(&maShadowMapSortJob[3], &maShadowMapSortJobData[3], lDisplayBuffer.GetList(3));
    PrepareRadixSortJob(&maShadowMapSortJob[4], &maShadowMapSortJobData[4], lDisplayBuffer.GetList(4));
    PrepareRadixSortJob(&maEnvmapSortJobs[0], &maEnvmapSortJobData[0], lDisplayBuffer.GetList(5));
    PrepareRadixSortJob(&maEnvmapSortJobs[1], &maEnvmapSortJobData[1], lDisplayBuffer.GetList(6));
    PrepareRadixSortJob(&maEnvmapSortJobs[2], &maEnvmapSortJobData[2], lDisplayBuffer.GetList(7));
    PrepareRadixSortJob(&maEnvmapSortJobs[3], &maEnvmapSortJobData[3], lDisplayBuffer.GetList(8));
    PrepareRadixSortJob(&maEnvmapSortJobs[4], &maEnvmapSortJobData[4], lDisplayBuffer.GetList(9));
    PrepareRadixSortJob(&maEnvmapSortJobs[5], &maEnvmapSortJobData[5], lDisplayBuffer.GetList(10));
    PrepareRadixSortJob(&mPreZSortJob, &mPreZSortJobData, lDisplayBuffer.GetList(21));
    PrepareRadixSortJob(&mWorldOpaqueSortJob, &mWorldOpaqueSortJobData, lDisplayBuffer.GetList(11));
    PrepareRadixSortJob(&mCarOpaqueSortJob, &mCarOpaqueSortJobData, lDisplayBuffer.GetList(19));
    PrepareRadixSortJob(&mWorldTransparentSortJob, &mWorldTransparentSortJobData, lDisplayBuffer.GetList(15));
    PrepareRadixSortJob(&mCarTransparentSortJob, &mCarTransparentSortJobData, lDisplayBuffer.GetList(20));

    if (mbSortDisplayListsWideNotLong)
    {
        for (u32 luI = 0; luI < 4; ++luI)
            CgsSystem::JobManager()->AddJobs(&maShadowMapSortJob[luI], 1);
        CgsSystem::JobManager()->AddJobs(&maEnvmapSortJobs[0], 1);
        CgsSystem::JobManager()->AddJobs(&maEnvmapSortJobs[1], 1);
        CgsSystem::JobManager()->AddJobs(&maEnvmapSortJobs[2], 1);
        CgsSystem::JobManager()->AddJobs(&maEnvmapSortJobs[3], 1);
        CgsSystem::JobManager()->AddJobs(&maEnvmapSortJobs[4], 1);
        CgsSystem::JobManager()->AddJobs(&maEnvmapSortJobs[5], 1);
        CgsSystem::JobManager()->AddJobs(&mPreZSortJob, 1);
        CgsSystem::JobManager()->AddJobs(&mWorldOpaqueSortJob, 1);
        CgsSystem::JobManager()->AddJobs(&mCarOpaqueSortJob, 1);
        CgsSystem::JobManager()->AddJobs(&mWorldTransparentSortJob, 1);
        CgsSystem::JobManager()->AddJobs(&mCarTransparentSortJob, 1);
    }
    else
    {
        for (u32 luI = 1; luI < KU_NUM_SHADOWMAP_DISPATCH_JOBS; ++luI)
            maShadowMapSortJob[luI].DependsOn(maShadowMapSortJob[luI - 1], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        maEnvmapSortJobs[0].DependsOn(maShadowMapSortJob[4], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        maEnvmapSortJobs[1].DependsOn(maEnvmapSortJobs[0], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        maEnvmapSortJobs[2].DependsOn(maEnvmapSortJobs[1], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        maEnvmapSortJobs[3].DependsOn(maEnvmapSortJobs[2], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        maEnvmapSortJobs[4].DependsOn(maEnvmapSortJobs[3], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        maEnvmapSortJobs[5].DependsOn(maEnvmapSortJobs[4], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        mPreZSortJob.DependsOn(maEnvmapSortJobs[5], EA::Jobs::Event::EVENT_WHEN_JOB_END);
        mWorldOpaqueSortJob.DependsOn(mPreZSortJob, EA::Jobs::Event::EVENT_WHEN_JOB_END);
        mCarOpaqueSortJob.DependsOn(mWorldOpaqueSortJob, EA::Jobs::Event::EVENT_WHEN_JOB_END);
        mWorldTransparentSortJob.DependsOn(mCarOpaqueSortJob, EA::Jobs::Event::EVENT_WHEN_JOB_END);
        mCarTransparentSortJob.DependsOn(mWorldTransparentSortJob, EA::Jobs::Event::EVENT_WHEN_JOB_END);
        CgsSystem::JobManager()->AddTree(mCarTransparentSortJob);
    }
}

// ARTIST 823FFA18. The Xbox 360 path does not read the clear-stencil boolean.
void BrnRendererModule::BeginRenderAntiAliased(f32 whiteLevel, bool, u8 stencil)
{
    if (mbGreyBackgroundColour)
    {
        const f32 grey = whiteLevel * 0.3f;
        mvBackgroundColour.Set(grey, grey, grey, 0.0f);
    }
    else
        mvBackgroundColour.Set(whiteLevel * 0.72f, whiteLevel * 0.83f, whiteLevel * 0.89f, 0.0f);

    // The colour is formed before the branch in ARTIST (0x823FFAD8..0x823FFAFC) and the tile list is the plan record's own
    // rectangle array (0x823FFB4C `addi r6, r11, 8`).
    const D3DVECTOR4 colour = { mvBackgroundColour.X().GetFloat(),
        mvBackgroundColour.Y().GetFloat(), mvBackgroundColour.Z().GetFloat(),
        mvBackgroundColour.W().GetFloat() };
    if (mbMultisampledBackbuffer)
    {
        const BrnGraphics::AntiAliasTilingPlan& plan = BrnGraphics::KMSAA_TILING_PLAN;
        D3DDevice* const device = gpD3DDevice;
        shadow::Device::SetState(mAllocatedRenderTargets.GetAntiAliasBuffer()
            ->GetRenderTarget()->mpSection0State);
        D3DDevice_BeginTiling(device, 0, plan.mu32NumTiles, plan.maTile, &colour, 1.0f, stencil);
        CgsDev::PerfMonGpu::StartMonitor(mGpuMonitors.miScreenClear);
        D3DDevice_SetPredication(device, 0);
        CgsDev::PerfMonGpu::StopMonitor(mGpuMonitors.miScreenClear);
    }
    else
    {
        CgsDev::PerfMonGpu::StartMonitor(mGpuMonitors.miScreenClear);
        shadow::Device::SetState(mAllocatedRenderTargets.GetAntiAliasBuffer()
            ->GetRenderTarget()->mpSection0State);
        CgsDev::PerfMonGpu::StopMonitor(mGpuMonitors.miScreenClear);
    }
}

// ARTIST 823FFBE0. Resolve fragment zero for depth before resolving and clearing colour.
void BrnRendererModule::ResolveMSAA(f32, u8 stencil)
{
    const D3DVECTOR4 colour = { mvBackgroundColour.X().GetFloat(),
        mvBackgroundColour.Y().GetFloat(), mvBackgroundColour.Z().GetFloat(),
        mvBackgroundColour.W().GetFloat() };
    if (mbMultisampledBackbuffer)
    {
        const BrnGraphics::AntiAliasTilingPlan& plan = BrnGraphics::KMSAA_TILING_PLAN;
        D3DDevice* const device = gpD3DDevice;
        CgsDev::PerfMonGpu::StartMonitor(mGpuMonitors.miResolveMSAAFromEDRAM);
        for (u8 tile = 0; tile < plan.mu32NumTiles; ++tile)
        {
            device->SetPredication(3u << (2 * tile));
            const D3DPOINT dest = { plan.maTile[tile].x1, plan.maTile[tile].y1 };
            device->Resolve(D3DRESOLVE_DEPTHSTENCIL | D3DRESOLVE_FRAGMENT0, &plan.maTile[tile],
                mAllocatedRenderTargets.GetDownSampleBuffer()->GetDepthTexture(), &dest,
                0, 0, 0, 1.0f, stencil, 0);
            device->Resolve(D3DRESOLVE_CLEARRENDERTARGET | D3DRESOLVE_CLEARDEPTHSTENCIL, &plan.maTile[tile],
                mAllocatedRenderTargets.GetDownSampleBuffer()->GetTexture(0), &dest,
                0, 0, &colour, 1.0f, stencil, 0);
        }
        CgsDev::PerfMonGpu::StopMonitor(mGpuMonitors.miResolveMSAAFromEDRAM);
        device->EndTiling(0, 0, 0, 0, 1.0f, stencil, 0);
    }
    else
    {
        const BrnGraphics::AntiAliasTilingPlan& plan = BrnGraphics::KNO_MSAA_TILING_PLAN;
        D3DDevice* const device = gpD3DDevice;
        const D3DPOINT dest = { 0, 0 };
        CgsDev::PerfMonGpu::StartMonitor(mGpuMonitors.miResolveMSAAFromEDRAM);
        device->Resolve(D3DRESOLVE_DEPTHSTENCIL | D3DRESOLVE_FRAGMENT0, plan.maTile,
            mAllocatedRenderTargets.GetDownSampleBuffer()->GetDepthTexture(), &dest,
            0, 0, 0, 1.0f, stencil, 0);
        device->Resolve(D3DRESOLVE_CLEARRENDERTARGET | D3DRESOLVE_CLEARDEPTHSTENCIL, plan.maTile,
            mAllocatedRenderTargets.GetDownSampleBuffer()->GetTexture(0), &dest,
            0, 0, &colour, 1.0f, stencil, 0);
        CgsDev::PerfMonGpu::StopMonitor(mGpuMonitors.miResolveMSAAFromEDRAM);
    }
}

// ARTIST 82408B00. Keep the down-sample target saved across state and blit calls.
void BrnRendererModule::EndRenderAntiAliased()
{
    CgsDev::PerfMonGpu::StartMonitor(mGpuMonitors.miDownsampleMSAAAndCompParticles);
    CgsRenderTarget* const downsample = mAllocatedRenderTargets.GetDownSampleBuffer();
    downsample->SetRenderTargetState(0);
    shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
        E_FACTORY_DEPTH_STENCIL_STATE_ZOFF_ZALL_ZWRITEOFF));
    shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
        E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));
    shadow::Device::SetState(CgsBlendStateFactory::GetState(
        E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
    mAllocatedRenderTargets.BlitComposite(mIm2dRenderer, downsample,
        mAllocatedRenderTargets.GetParticleBuffer(), false, false);
    downsample->GetRenderTarget()->Resolve(false, true);
    CgsDev::PerfMonGpu::StopMonitor(mGpuMonitors.miDownsampleMSAAAndCompParticles);
}

// ARTIST 82405D80. The shader bank provides both VMX eye and light vectors.
void BrnRendererModule::ComputeSunCoronaVisibility()
{
    CgsDev::PerfMonGpu::StartMonitor(mGpuMonitors.miSunCoronaVisibilityTest);
    const BrnShaderConstantsFrame& shaderFrame = maShaderConstantsFrames[mu8ShaderConstantsFrameInternal];
    const Matrix44 viewProjection = shaderFrame.GetViewProjectionMatrix();
    const Vector3 viewPosition = shaderFrame.GetViewPosition();
    mSunCorona.ComputeSunPositionOnScreen(viewProjection, viewPosition,
        shaderFrame.GetUnbiasedKeyLightDirection());
    mSunCorona.GenerateOcclusionBuffer(mAllocatedRenderTargets.GetSunCoronaBuffer(),
        mAllocatedRenderTargets.GetDownSampleBuffer());
    CgsDev::PerfMonGpu::StopMonitor(mGpuMonitors.miSunCoronaVisibilityTest);
}

// ARTIST 823F63E0. Environment faces use inverted depth and the front-cull state.
void BrnRendererModule::BeginRenderEnvironmentMapFace(u32 face, f32 whiteLevel)
{
    const char* const file = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp";
    renderengine::ClearDepthStencilParameters lClearZbuffer;           // DWARF BrnRendererModule.cpp:4155
    if (!mAllocatedRenderTargets.GetEnvMapBuffer())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mAllocatedRenderTargets.GetEnvMapBuffer()", CGS_ASSERT_LOCATION(file, 4163));
        CgsDev::Assert::EndAssert();
    }
    if (!mAllocatedRenderTargets.GetEnvMapBuffer()->GetRenderTarget())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mAllocatedRenderTargets.GetEnvMapBuffer()->GetRenderTarget()", CGS_ASSERT_LOCATION(file, 4164));
        CgsDev::Assert::EndAssert();
    }
    mAllocatedRenderTargets.GetEnvMapBuffer()->SetRenderTargetStateInvertDepth(face);
    // DWARF's locals for this function list only lClearZbuffer (:4155): the PS3 build clears depth alone, so the
    // colour half is the X360 branch's own. ARTIST builds it as BeginQuarterResBuffer's DWARF-listed
    // clearParameters (:4304): an RGBA32 into a ClearColorParameters through SetColor (0x823F6494..0x823F64C8)
    // that Clear's reference parameter receives as a copy (0x823F64CC..0x823F64D8).
    const f32 grey = whiteLevel * 0.3f;
    renderengine::ClearColorParameters lClearColour;
    lClearColour.SetColor(renderengine::RGBA32(grey, grey, grey, 0.0f));
    lClearZbuffer.SetDepth(0.0f);   // the inverted far plane: ARTIST overwrites the default constructor's 1.0 (0x823F64C0)
    renderengine::Device::Clear(lClearColour, lClearZbuffer, renderengine::RenderTargetState::TARGETID_COLOR_ALL);
    shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
        E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZGTEQ_ZWRITEON));
    shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
        E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_FRONT));
    shadow::Device::SetState(CgsBlendStateFactory::GetState(
        E_FACTORY_BLEND_STATE_OPAQUE_MODULATE_NO_ALPHA_TEST_DEST_RGBA));
}

// ARTIST 823FC5E8. Resolve only the selected face of the first colour target.
void BrnRendererModule::EndRenderEnvironmentMapFace(u32 face)
{
    const char* const file = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp";
    if (!mAllocatedRenderTargets.GetEnvMapBuffer())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mAllocatedRenderTargets.GetEnvMapBuffer()", CGS_ASSERT_LOCATION(file, 4204));
        CgsDev::Assert::EndAssert();
    }
    if (!mAllocatedRenderTargets.GetEnvMapBuffer()->GetRenderTarget())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mAllocatedRenderTargets.GetEnvMapBuffer()->GetRenderTarget()", CGS_ASSERT_LOCATION(file, 4205));
        CgsDev::Assert::EndAssert();
    }
    mAllocatedRenderTargets.GetEnvMapBuffer()->GetRenderTarget()->maColourTargets[0].Resolve(face);
}

// ARTIST 82408C38. Depth is copied only after binding and clearing the particle target.
void BrnRendererModule::BeginQuarterResBuffer()
{
    const char* const file = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp";
    if (!mAllocatedRenderTargets.GetParticleBuffer())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mAllocatedRenderTargets.GetParticleBuffer() != NULL", CGS_ASSERT_LOCATION(file, 4302));
        CgsDev::Assert::EndAssert();
    }
    if (!mAllocatedRenderTargets.GetParticleBuffer()->GetRenderTarget())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mAllocatedRenderTargets.GetParticleBuffer()->GetRenderTarget() != NULL", CGS_ASSERT_LOCATION(file, 4303));
        CgsDev::Assert::EndAssert();
    }
    mAllocatedRenderTargets.GetParticleBuffer()->SetRenderTargetState(0);
    renderengine::ClearColorParameters clearParameters;               // DWARF BrnRendererModule.cpp:4304
    clearParameters.SetColor(renderengine::RGBA32(0.0f, 0.0f, 0.0f, 0.0f));
    renderengine::Device::Clear(clearParameters, renderengine::RenderTargetState::TARGETID_COLOR_ALL);
    shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
        E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZALL_ZWRITEON));
    shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
        E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE));
    shadow::Device::SetState(CgsBlendStateFactory::GetState(
        E_FACTORY_BLEND_STATE_NO_COLOUR_WRITE_NO_ALPHA_TEST));
    mAllocatedRenderTargets.BlitDepth(mIm2dRenderer, mAllocatedRenderTargets.GetDownSampleBuffer());
    mAllocatedRenderTargets.GetParticleBuffer()->SetRenderTargetState(0);
}

// ARTIST 0x823F6690: clear the texture, vertex-stream and index bindings.
void BrnRendererModule::ClearGraphicsContext()
{
    D3DDevice* const lpDevice = gpD3DDevice;
    // ARTIST 0x823F66B0–0x823F6708 inlines the XDK's fetch-constant masks.
    for (s32 liSampler = 0; liSampler < 16; ++liSampler)
        lpDevice->SetTexture(liSampler, 0);
    for (s32 liStream = 0; liStream < 5; ++liStream)
        lpDevice->SetStreamSource(liStream, 0, 0, 0);
    lpDevice->SetIndices(0);
}

// ARTIST823FFE28: one syncing countdown precedes the stalled-buffer state.
void BrnRendererModule::EndOfFrame(bool stalled)
{
    if (stalled)
    {
        if (meFrameStallStage == E_FRAMESTALL_NOT_STALLED)
        {
            meFrameStallStage = E_FRAMESTALL_SYNCING_BUFFERS;
            miFrameStallCountdown = 2;
        }
    }
    else if (meFrameStallStage != E_FRAMESTALL_NOT_STALLED)
    {
        meFrameStallStage = E_FRAMESTALL_NOT_STALLED;
        miFrameStallCountdown = 0;
    }

    // ARTIST has no flag: the arms branch to the one SwapBuffers call (0x823FFEBC; the case-0 arm skips the stage
    // store at 0x823FFEB8, the countdown arm falls into the STALLED arm).
    switch (meFrameStallStage)
    {
    case E_FRAMESTALL_NOT_STALLED:
        SwapBuffers();
        break;
    case E_FRAMESTALL_SYNCING_BUFFERS:
        miFrameStallCountdown = static_cast<s32>(static_cast<u32>(miFrameStallCountdown) - 1u);
        if (miFrameStallCountdown != 0)
            break;
    case E_FRAMESTALL_STALLED:
        meFrameStallStage = E_FRAMESTALL_STALLED;
        SwapBuffers();
        break;
    }
    if (mbUpdateThreadTakeScreenshot)
    {
        mbUpdateThreadTakeScreenshot = false;
        mbDispatchThreadTakeScreenshot = true;
    }
}

// ARTIST 0x823FC678.
void BrnRendererModule::SwapBuffers()
{
    mDoubleBufferedDispatchFrame.Swap();
    // ARTIST bl 0x8284CB38 at 0x823FC6AC (r3 = &mShaderConstantTable) and 0x823FC6B0; the
    // DecFIGS PS3 stubs 0x10D00 and 0x11E50 name the two empty calls.
    CgsGraphics::mShaderConstantTable.EndFrame();
    CgsGraphics::PerformanceTracker::EndFrame();
    mEffectsArbitrator.EndOfFrame();
    mu8ShaderConstantsFrameInternal = mu8ShaderConstantsFrameExternal;
    mu8ShaderConstantsFrameExternal = static_cast<u8>(1 - mu8ShaderConstantsFrameExternal);
    maShaderConstantsFrames[mu8ShaderConstantsFrameExternal].Construct();
    maShaderConstantsFrames[mu8ShaderConstantsFrameExternal].LockForWriting();
    maShaderConstantsFrames[mu8ShaderConstantsFrameInternal].UnlockForWriting();
    mIm2dRenderBuffer.Swap();
    mIm3dRenderBuffer.Swap();
    mIm3dRenderBufferUntex.Swap();
    mIm3dDebugRenderBuffer.Swap();
    mIm2dDebugRenderBuffer.Swap();
    mIm3dBufferRacePosition.Swap();
    mIm3dBufferMenusAndHud.Swap();
    mBlobbyShadowManager.Swap();
    mCoronaManager.Swap();
}

// ARTIST 0x82405E28: publish the update-side renderer resources.
void BrnRendererModule::Update(CgsModule::IOBufferStack*, CgsModule::IOBufferStack*,
                               RendererIO::InputBuffer* lpInput, RendererIO::OutputBuffer* lpOutput)
{
    const char* const file = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnRendererModule.cpp";
    if (!lpOutput) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpOutput", CGS_ASSERT_LOCATION(file, 4519)); CgsDev::Assert::EndAssert(); }
    if (!lpInput) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpInput", CGS_ASSERT_LOCATION(file, 4520)); CgsDev::Assert::EndAssert(); }
    lpInput->LockForRead();
    lpOutput->LockForWrite();
    lpOutput->SetBrnCamera(lpInput->GetBrnCamera());
    lpOutput->SetReusableLoadingScreenAllocator(GetReusableLoadingScreenAllocator());
    // DWARF lists no reference local for the camera: ARTIST asks the input buffer for it at each use (0x82405EC8,
    // 0x82405EE8, 0x82405F30, 0x82405FA8).
    if (lpInput->GetBrnCamera().GetFOV() > 0.1f)
    {
        CgsGraphics::Camera graphicsCamera;
        lpInput->GetBrnCamera().CopyToCgsCamera(&graphicsCamera);
        // DWARF BrnRendererModule.cpp:4529..:4533 (_compile/BrnGraphicsUnity.cpp): the two reciprocal tangents, their clamped
        // forms and the view XY scale; the calls are Camera::GetOneOverTanHalfFovHorizontal / Vertical and Max<float>.
        const f32 lfRecipTanHalfFovH = graphicsCamera.GetOneOverTanHalfFovHorizontal();
        const f32 lfRecipTanHalfFovV = graphicsCamera.GetOneOverTanHalfFovVertical();
        const f32 lfRecipTanHalfFovHClamped = rw::math::fpu::Max(lfRecipTanHalfFovH, 1.0f);   // ARTIST's `fsubs / fsel` clamp (0x82405F10 / 0x82405F20)
        const f32 lfRecipTanHalfFovVClamped = (lfRecipTanHalfFovV / lfRecipTanHalfFovH) * lfRecipTanHalfFovHClamped;
        Vector4 lViewXyScale(lfRecipTanHalfFovHClamped, lfRecipTanHalfFovVClamped, 0.0f, 0.0f);
        mCoronaManager.GetSubmissionInterface()->SetCameraInfo(
            graphicsCamera.GetViewProjectionMatrix(), lpInput->GetBrnCamera().GetTransform().Pos(), lViewXyScale);
    }
    if (lpInput->GetBrnCamera().GetEffects().mbRequestingScreenshot)
        mbUpdateThreadTakeScreenshot = true;
    lpInput->UnlockForRead();
    lpOutput->SetDispatchFrame(&mDoubleBufferedDispatchFrame.GetDispatchFrameForWrite());
    lpOutput->SetIm2dRenderBuffer(&mIm2dRenderBuffer);
    lpOutput->SetIm3dRenderBuffer(&mIm3dRenderBuffer);
    lpOutput->SetIm3dRenderBufferUntex(&mIm3dRenderBufferUntex);
    lpOutput->SetIm3dDebugRenderBuffer(&mIm3dDebugRenderBuffer);
    lpOutput->SetIm2dDebugRenderBuffer(&mIm2dDebugRenderBuffer);
    lpOutput->SetBaseEffectsFrame(mEffectsArbitrator.GetExternalEffectsFrame(BrnGraphics::EffectsArbitrator::KU_EFFECTS_LAYER_BASE, 0));
    for (u8 slot = 0; slot < 4; ++slot)
        lpOutput->SetWorldEffectsFrame(slot, mEffectsArbitrator.GetExternalEffectsFrame(BrnGraphics::EffectsArbitrator::KU_EFFECTS_LAYER_WORLD, slot));
    for (u8 slot = 0; slot < 2; ++slot)
        lpOutput->SetFXEventsEffectsFrame(slot, mEffectsArbitrator.GetExternalEffectsFrame(BrnGraphics::EffectsArbitrator::KU_EFFECTS_LAYER_FX_EVENTS, slot));
    lpOutput->SetShaderConstantsFrame(&maShaderConstantsFrames[mu8ShaderConstantsFrameExternal]);
    lpOutput->SetBlobbyShadowBuffer(mBlobbyShadowManager.GetExternalBuffer());
    lpOutput->SetCoronaSubmissionInterface(mCoronaManager.GetSubmissionInterface());
    lpOutput->SetIm3dRenderBufferRacePosition(&mIm3dBufferRacePosition);
    lpOutput->SetIm3dRenderBufferMenusAndHud(&mIm3dBufferMenusAndHud);
    lpOutput->SetRenderSwitches(mRenderSwitches);
    RendererIO::ExternallyVisiblePerformanceMonitors monitors;
    monitors.miCPU_DT_RenderShadowmapNear = mCpuMonitors.miDispatchShadowmapNearCSMList;
    monitors.miCPU_DT_RenderShadowmapFar = mCpuMonitors.miDispatchShadowmapFarCSMList;
    monitors.miCPU_DT_RenderEnvmap = mCpuMonitors.miDispatchEnvmapLists;
    monitors.miCPU_DT_RenderPreZ = mCpuMonitors.miDispatchPreZ;
    monitors.miCPU_DT_RenderWorldOpaque = mCpuMonitors.miDispatchWorldOpaqueList;
    monitors.miCPU_DT_RenderWorldTransparent = mCpuMonitors.miDispatchWorldTransparentList;
    monitors.miGPU_RenderShadowmaps = mGpuMonitors.miShadowmap;
    monitors.miGPU_RenderEnvmap = mGpuMonitors.miEnvironmentMap;
    monitors.miGPU_RenderPreZ = mGpuMonitors.miPreZ;
    monitors.miGPU_RenderWorldOpaque = mGpuMonitors.miWorldOpaque;
    monitors.miGPU_RenderWorldTransparent = mGpuMonitors.miWorldTransparent;
    *lpOutput->GetExternallyVisiblePerformanceMonitors() = monitors;
    lpOutput->UnlockForWrite();
}

// ARTIST 823F6730. Export bottom-up BGR rows from the native tiled front buffer.
void BrnRendererModule::TakeScreenshot()
{
    if (mbDispatchThreadTakeScreenshot)
    {
        renderengine::Device::LockedFrontBuffer lLockedFrontBuffer;                                 // DWARF :4653
        bool lbLocked = renderengine::Device::LockFrontBuffer(lLockedFrontBuffer);                  // DWARF :4654
        if (lbLocked)
        {
            FILE* lpFile;                                                                           // DWARF :4658
            char lacFileName[256];                                                                  // DWARF :4659
            CgsCore::SPrintf(lacFileName, sizeof(lacFileName), "%sscreenshot%d_%s.tga",
                "d:\\", muScreenshotCounter++, macScreenShotText);
            for (int32_t liStringPos = 0; lacFileName[liStringPos] != 0; ++liStringPos)             // DWARF :4669
            {
                if (lacFileName[liStringPos] == ' ' || lacFileName[liStringPos] == ':')
                {
                    lacFileName[liStringPos] = '_';
                }
            }

            lpFile = std::fopen(lacFileName, "wb");
            if (lpFile)
            {
                struct TGAHeader                                                                    // DWARF :4683..:4702
                {
                    char idlength;
                    char colourmaptype;
                    char datatypecode;
                    char colourmaporiginLSB;
                    char colourmaporiginMSB;
                    char colourmaplengthLSB;
                    char colourmaplengthMSB;
                    char colourmapdepth;
                    char x_originLSB;
                    char x_originMSB;
                    char y_originLSB;
                    char y_originMSB;
                    char widthLSB;
                    char widthMSB;
                    char heightLSB;
                    char heightMSB;
                    char bitsperpixel;
                    char imagedescriptor;
                };

                TGAHeader lHeader;                                                                  // DWARF :4706
                lHeader.idlength = 0;
                lHeader.colourmaptype = 0;
                lHeader.datatypecode = 2;
                lHeader.colourmaporiginLSB = 0;
                lHeader.colourmaporiginMSB = 0;
                lHeader.colourmaplengthLSB = 0;
                lHeader.colourmaplengthMSB = 0;
                lHeader.colourmapdepth = 0;
                lHeader.x_originLSB = 0;
                lHeader.x_originMSB = 0;
                lHeader.y_originLSB = 0;
                lHeader.y_originMSB = 0;
                lHeader.widthLSB = static_cast<char>(lLockedFrontBuffer.width & 0xFF);
                lHeader.widthMSB = static_cast<char>(lLockedFrontBuffer.width >> 8);
                lHeader.heightLSB = static_cast<char>(lLockedFrontBuffer.height & 0xFF);
                lHeader.heightMSB = static_cast<char>(lLockedFrontBuffer.height >> 8);
                lHeader.bitsperpixel = 24;
                lHeader.imagedescriptor = 0;
                std::fwrite(&lHeader, sizeof(lHeader), 1, lpFile);

                for (int32_t i = lLockedFrontBuffer.height - 1; i >= 0; --i)                        // DWARF :4732
                {
                    const int32_t kiMaxRowSize = 0x1400;   // the assert's name (0x8204641C), 0x823F689C
                    CGS_ASSERT_AT(lLockedFrontBuffer.pitch <= kiMaxRowSize,
                        "lLockedFrontBuffer.pitch <= kiMaxRowSize", CGS_ARTIST_BRNRENDERERMODULE_FILE, 4752);
                    char lpu8PixelRow[kiMaxRowSize];                                                // DWARF :4738
                    const RECT lSourceRect = { 0, i, lLockedFrontBuffer.width, i + 1 };
                    XGUntileSurface(lpu8PixelRow, lLockedFrontBuffer.pitch, 0, lLockedFrontBuffer.pixelData,
                        lLockedFrontBuffer.width, lLockedFrontBuffer.height, &lSourceRect, 4);
                    for (int32_t j = 0; j < lLockedFrontBuffer.width; ++j)
                    {
                        char lacPixels[4];                                                          // DWARF :4770
                        char* lpSourcePixel = &lpu8PixelRow[j * 4];                                 // DWARF :4771
                        lacPixels[0] = lpSourcePixel[0];
                        lacPixels[1] = lpSourcePixel[1];
                        lacPixels[2] = lpSourcePixel[2];
                        std::fwrite(lacPixels, 3, 1, lpFile);
                    }
                }
                std::fclose(lpFile);
            }
            renderengine::Device::UnlockFrontBuffer(lLockedFrontBuffer);
        }
        mbDispatchThreadTakeScreenshot = false;
    }
}

// ARTIST 82406208. Reuse the allocated preview sampler resource with the selected texture.
void BrnRendererModule::DebugDisplayRenderTarget(renderengine::Texture* lpTexture,
    Vector2 lPosition, Vector2 lSize, rw::RGBA lColour)
{
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];                                  // DWARF :4965
    mIm2dRenderer.BeginRendering();
    mTextureStateParams.SetTexture(lpTexture);
    mpTextureState = renderengine::TextureState::Initialize(mTextureStateResource, mTextureStateParams);
    mIm2dRenderer.SetState(mpTextureState);

    lVertexList[0].mv2Pos.Set(lPosition.GetX(), lPosition.GetY());
    lVertexList[1].mv2Pos.Set(lPosition.GetX(), lPosition.GetY() + lSize.GetY());
    lVertexList[2].mv2Pos.Set(lPosition.GetX() + lSize.GetX(), lPosition.GetY());
    lVertexList[3].mv2Pos.Set(lPosition.GetX() + lSize.GetX(), lPosition.GetY() + lSize.GetY());
    lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
    lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
    lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
    lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);
    lVertexList[0].mv4Colour = renderengine::RGBA8(lColour);                                 // PS3 :4976..:4979, one line a vertex
    lVertexList[1].mv4Colour = lVertexList[0].mv4Colour;
    lVertexList[2].mv4Colour = lVertexList[0].mv4Colour;
    lVertexList[3].mv4Colour = lVertexList[0].mv4Colour;

    mIm2dRenderer.SetTransform(CgsGraphics::Im2dTransform::GetDefault());
    mIm2dRenderer.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    mIm2dRenderer.SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    mIm2dRenderer.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList, 4);
    mIm2dRenderer.EndRendering();
}

void BrnRendererModule::RenderAssert(const CgsDev::Assert::AssertData* lpAssert)
{
    D3DDevice_AcquireThreadOwnership(gpD3DDevice);
    for (;;)
    {
        mIm3dDebugRenderBuffer.Clear();
        mIm2dDebugRenderBuffer.Clear();
        Matrix44 lVP;
        lVP.SetIdentity();
        CgsDev::DebugInterface lInterface;
        lInterface.GetDebugManager().RenderAssert(lpAssert);
        lInterface.GetDebugManager().Render(lVP, Vector3(0.0f, 0.0f, 0.0f),
            &mIm3dDebugRenderBuffer, &mIm2dDebugRenderBuffer);
        mIm3dDebugRenderBuffer.Swap();
        mIm2dDebugRenderBuffer.Swap();
        // DecFIGS BrnRendererModule.cpp:5101-5105 names the typed parameter objects.
        // ARTIST loads 1280 and 720 at 0x823FC7EC and 0x823FC7DC.
        renderengine::ViewportParameters lViewportParams;
        lViewportParams.SetRectangle(0, 0, 1280, 720);
        D3DDevice_SetViewportF(gpD3DDevice, &lViewportParams);
        renderengine::ScissorRectParameters lScissorParams;
        lScissorParams.SetRectangle(0, 0, 1280, 720);
        D3DDevice_SetScissorRect(gpD3DDevice, &lScissorParams);
        mIm2dDebugRenderBuffer.Dispatch(&mIm2dRenderer);
        renderengine::Device::FrameEnd();
        renderengine::Device::ShowPixelBuffer(renderengine::Device::GetBackBuffer());
    }
}

// ARTIST 82406410. The vertices' texture coordinates are never written.
void BrnRendererModule::RenderLetterBoxBars(CgsGraphics::Im2d& lIm2d, f32 lDestAspectRatio)
{
    const f32 lLetterboxY = (1.0f - lDestAspectRatio) * 0.5f;                                  // DWARF :5131
    const rw::RGBA lBlack(0, 0, 0, 0);                                                          // DWARF :5132
    {
        // A scope of its own: ARTIST gives the transform and the vertex list one stack slot (0x82406434, 0x824064B8).
        CgsGraphics::Im2dTransform lTransform;                                                  // DWARF :5134
        lTransform = CgsGraphics::Im2dTransform::GetDefault();
        lIm2d.BeginRendering();
        lIm2d.SetTransform(lTransform);
    }
    {
        CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];                              // DWARF :5141
        lVertexList[0].mv2Pos.Set(0.0f, 0.0f);
        lVertexList[0].mv4Colour = lBlack;
        lVertexList[1].mv2Pos.Set(0.0f, lLetterboxY);
        lVertexList[1].mv4Colour = lBlack;
        lVertexList[2].mv2Pos.Set(1.0f, 0.0f);
        lVertexList[2].mv4Colour = lBlack;
        lVertexList[3].mv2Pos.Set(1.0f, lLetterboxY);
        lVertexList[3].mv4Colour = lBlack;
        lIm2d.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList, 4);

        lVertexList[0].mv2Pos.Set(0.0f, 1.0f - lLetterboxY);
        lVertexList[1].mv2Pos.Set(0.0f, 1.0f);
        lVertexList[2].mv2Pos.Set(1.0f, 1.0f - lLetterboxY);
        lVertexList[3].mv2Pos.Set(1.0f, 1.0f);
        lIm2d.Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), lVertexList, 4);
    }
    lIm2d.EndRendering();
}

// -------------------------------------------------------------------------------------------------
// BrnRendererModule::DEBUGTriggerScreenShot
// Called by BrnGame::BrnGameModule::OnEndOfUpdateFrame. Requests a screenshot from the update
// thread (EndOfFrame hands the request on to the dispatch thread), asks for the 2D overlays to be
// captured too, and records the caption. The caption copy is the inlined CgsStringUtils StrnCpy:
// a "String too long: " assert on the source length, then a bounded strncpy.
// -------------------------------------------------------------------------------------------------
void BrnRendererModule::DEBUGTriggerScreenShot(const char* lpcScreenShotText)
{
    mbUpdateThreadTakeScreenshot  = true;
    mbCaptureOverlaysInScreenshot = true;

    CgsCore::StrnCpy(macScreenShotText, lpcScreenShotText, KU_SCREENSHOT_TEXT_LENGTH);
}

#undef CGS_ARTIST_FILE
