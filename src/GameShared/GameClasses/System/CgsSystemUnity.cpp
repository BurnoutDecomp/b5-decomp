// CgsSystemUnity: one of ARTIST's unity translation units (DWARF compile unit CgsSystemUnity.cpp),
// ARTIST 0x828D6938-0x82907FCC.
// Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 119/127 transitions forward); first member from the object's first
// function. X360 sources stand in for their PS3-named members where the tree keeps the PS3 name.

// ARTIST 0x828EA4C0 (ResourcePtr<ResourceIdList>::operator->) loads the lowercased absolute spelling of CgsResourcePtr.h
// (string 0x8201AE48); the macro must be set before any member reads the header.
#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
#include "PS3/CgsHardwareInitPS3.cpp"  // first: its functions open ARTIST's leaf pass (0x828D60F8) and its two objects the unit's start-up constants (0x82CD2FA8)
#include "PS3/CgsHardwareLanguagePS3.cpp"
#include "Timer/PS3/CgsDateAndTimePS3.cpp"
#include "X360/CgsHardwareSkuX360.cpp"  // member 2: ARTIST's string names X360/CgsHardwareSkuX360.cpp (GetSku 0x828D6F80)
#include "PS3/CgsHardwareSkuPS3.cpp"  // holds FindLanguage of the same member (0x828D7128; x360 tree split)
#include "X360/CgsXOverlappedX360.cpp"  // X360-only, 0x828D72C0, between the SKU and the timer members
#include "Timer/CgsTimer.cpp"
#include "Timer/CgsTimerRequestInterface.cpp"
#include "Timer/CgsTimerStatusInterface.cpp"
#include "Timer/CgsTimeUtils.cpp"
#include "Timer/CgsFrameRate.cpp"
#include "AttribSys/CgsAttribSysSchemaResourceType.cpp"
#include "Threads/CgsThreadLayout.cpp"
#include "Resource/CgsBundleLoaderModule.cpp"
#include "Resource/CgsResourceBundleLoaderModule.cpp"  // holds functions of CgsBundleLoaderModule.cpp (x360 tree split)
#include "Resource/CgsPoolModule.cpp"
#include "Resource/CgsResourcePoolModule.cpp"  // holds functions of CgsPoolModule.cpp (x360 tree split)
#include "Resource/CgsResourceModule.cpp"
#include "Resource/CgsResourceBridgeBundleLoaderToPool.cpp"  // DWARF member; both bodies are expanded into ResourceModule::Update 0x82907948
#include "Resource/CgsResourceModuleIO.cpp"
#include "Resource/CgsPoolModuleIO_OutputBuffer.cpp"
#include "Resource/CgsPoolModuleIO_InputBuffer.cpp"
#include "Resource/CgsBundleLoaderModuleIO_InputBuffer.cpp"
#include "Resource/CgsBundleLoaderModuleIO_InputBuffer_Update.cpp"
#include "Resource/CgsBundleLoaderModuleIO_InputBuffer_Record.cpp"
#include "Resource/CgsBundleLoaderModuleIO_OutputBuffer.cpp"
#include "Resource/CgsLiveUpdateModuleIO_OutputBuffer.cpp"
#include "Resource/CgsResourceHeap.cpp"
#include "Resource/CgsEntryListResource.cpp"
#include "Resource/CgsResourceHandle.cpp"
#include "Resource/CgsResourceID.cpp"
#include "Resource/CgsResourcePool.cpp"
#include "Resource/CgsResourceScratchPool.cpp"
#include "Resource/CgsTextFileResource.cpp"
#include "Resource/CgsResourcePtr.cpp"
#include "Resource/CgsDebugDatabaseInterface.cpp"
#include "Resource/CgsBaseResourcePtr.cpp"  // in range, 0x828E0A10
#include "Resource/CgsResourceTypeBase.cpp"  // DWARF member resource/CgsResourceType.cpp
#include "Resource/CgsDebugBundleFilesWindow.cpp"  // Reset has no ARTIST symbol: ShowBundleWindowChangeCallback 0x828E39B0 expands it (0x828E39D0..0x828E39F0), so its body precedes the component
#include "Resource/CgsResourceDebugComponent.cpp"
#include "Resource/CgsDebugPoolWindow.cpp"
#include "Resource/CgsResourceIdList.cpp"  // DWARF member; expanded into IdListResourceType::FixDown 0x828F75D8 / FixUp 0x828F75F8
#include "Resource/CgsResourceIdListResourceType.cpp"
#include "Resource/CgsDebugPoolHistogram.cpp"
#include "Resource/PoolModuleStates/CgsBaseDefragPoolModuleState.cpp"
#include "Resource/PoolModuleStates/CgsAllocatePoolModuleState.cpp"
#include "Resource/PoolModuleStates/CgsDeAllocatePoolModuleState.cpp"  // in range, 0x828DA830
#include "Resource/PoolModuleStates/CgsIntelliFragPoolModuleState.cpp"
#include "Resource/PoolModuleStates/CgsEmergencyFragPoolModuleState.cpp"
#include "Resource/PoolModuleStates/CgsLiveUpdatePoolModuleState.cpp"
#include "Resource/CgsResourceDebugPoolTypeList.cpp"  // DWARF member Resource/CgsDebugPoolTypeList.cpp
#include "Resource/CgsDebugPoolTextures.cpp"
// GameTalk/CgsGameTalk.cpp is a member of CgsGameTalkUnity (ARTIST 0x82836C20-0x82839550), not of this unit: the 0x828DAEE8
// CgsGameTalk::GameTalk::SendMessage here is the header-inline copy LiveUpdateModule::Update (0x82903128) calls, emitted
// from CgsGameTalk.h by the next member; including the .cpp defined its Construct / Prepare / Update / debug component
// a second time (the XEX link's duplicate symbols, record 124).
#include "Resource/CgsLiveUpdateModule.cpp"  // in range, 0x828DAF60
#include "../Input/CgsInputModule.cpp"  // DWARF member system/input/CgsInputModule.cpp
#include "Input/CgsInputModuleIO.cpp"
#include "../../Jobs/DecompressionJob/DecompressionJobInterface.cpp"
#include "Input/CgsInputPads.cpp"
// The X360 pad members follow CgsInputPads in every one of ARTIST's emission passes of this range:
// ManagerX360::UpdateConnectedDevices 0x828DC480 / BindToPort 0x828E7718 / UnbindFromPort 0x828E7808 /
// Update 0x828F0028, then DeviceX360Pad::Construct 0x828DC578 .. ClearCachedRumble 0x828DCB90, SetRumble 0x828E78D0 and
// Update 0x828E7AB0 (the pass 1 run sits between InputPads::StopRumbleEvent 0x828DC3C0 and File::OnWrite 0x828DCBA0,
// the pass 2 run between InputPads::UpdateJoltEnvelope 0x828E7618 and File::Write 0x828E81F8). InputPads::FillRawData
// 0x828E7350 inlines DeviceX360Pad's control accessor from this unit.
#include "Input/Devices/X360/CgsInputManagerX360.cpp"
#include "Input/Devices/X360/CgsInputDeviceX360Pad.cpp"
#include "FileSystem/CgsFileLifecycle.cpp"  // DWARF CgsFile.cpp:39 BaseFile::Construct (ARTIST keeps no copy, FileSystem::Construct inlines it)
#include "FileSystem/CgsFileRW.cpp"
#include "FileSystem/CgsFileSystem.cpp"
#include "FileSystem/CgsFileSystemStatus.cpp"  // holds functions of CgsFileSystem.cpp (x360 tree split)
#include "FileSystem/CgsStreamDeviceDiskRead.cpp"
#include "FileSystem/CgsFileLog.cpp"
#include "FileSystem/CgsPatchManager.cpp"  // in range, 0x828DCF40
#include "FileSystem/Devices/CgsDeviceMemFileSystem.cpp"  // DWARF member filesystem/Drivers/CgsDeviceMemFileSystem.cpp
#include "FileSystem/Devices/CgsDevice.cpp"  // in range, 0x828DDE50
#include "FileSystem/CgsDeviceManager.cpp"
#include "FileSystem/CgsDeviceAsyncOp.cpp"
#include "FileSystem/Devices/CgsDeviceAsyncOp.cpp"  // holds functions of CgsDeviceAsyncOp.cpp (x360 tree split)
#include "FileSystem/Devices/CgsRemapDevice.cpp"
#include "FileSystem/Devices/CgsDevicePhysicalX360.cpp"  // in range, 0x828DE998
#include "FileSystem/CgsDeviceOperationPool.cpp"
