// ============================================================================
// CgsAemsFactory.cpp -- CgsSound::Playback::AemsFactory runtime bodies.
//
// Bodied from BURNOUT_X360_ARTIST.XEX:
//   AemsFactory::CsisPrint(const char*)        @ 0x8268A018
//   AemsFactory::FindPatchMonitor(const char*) @ 0x82689E98
//
// CsisPrint @ 0x8268A018:
//   if (CgsDev::Message::gxMessageFilterFlags & 1)
//       (*gpDebugPrint)[vslot 1](gpDebugPrint, str ? str : "<NULLSTRING>");
// The X360 calls the gpDebugPrint stream's second vtable slot, which is the
// committed DebugPrint::operator<<(const char*) (CgsLog.h). So the print routes
// through `*gpDebugPrint << text` exactly as the engine logging convention.
// DWARF (CgsAemsFactory.cpp:397) confirms this is `protected` and returns
// `void`; the tail-called vtable slot's own return value is not propagated.
//
// FindPatchMonitor @ 0x82689E98 (DWARF cpp:333, no locals listed):
//   for each maPatchMonitors[i] (i < muPatchMonitorCount):
//       if strcmp(lpcName, maPatchMonitors[i].mpName) == 0 -> return &maPatchMonitors[i];
//   return 0;
// The XDK expands strcmp inline; ARTIST's first operand is the searched name (r11 = lpcName, r10 = mpName,
// `subf r8,r8,r9` = *lpcName - *mpName), and the loop guard is the count compare itself.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsContent.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsPlayerVoice.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

#include "rw/rwcore_structs.h"      // rw::IResourceAllocator / BaseResourceDescriptors (the carve)
#include "SDKs/Csis/CsisSystem.h"   // Csis::System::IsInited
#include "SDKs/Csis/CsisClass.h"
#include "SDKs/EATech/include/snd/sndaems.h" // Snd9::Aems::SetSamplePlayerFactory

#include "SDKs/Csis/CsisClassData.h"                 // Csis::ClassData
#include "SDKs/EATech/include/snd/sndsys.h"          // Snd9::gVariableTimerPeriod
#include "GameShared/GameClasses/Sound/CgsTestBedAllocator.h"                // TestBed::Allocator::SetDebugAllocString
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"

#include <cstring>
#include <new>      // placement new (the in-carve construct)
#define CGS_ARTIST_CGSAEMSFACTORY_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/AEMS/CgsAemsFactory.cpp"
namespace CgsSound
{
namespace Playback
{

// The interned factory name (console dword_83008664, written at static-init
// by sub_82C65788 = Name::MakeHash("~AemsFactory::SK_NAME~")); DWARF cpp:48.
const Name AemsFactory::SK_NAME("~AemsFactory::SK_NAME~");

// ---------------------------------------------------------------------------
// AemsFactory::Create @ 0x826DAC28  (AEMS-cascade slice 2; full decode
// progress/scratch_dossiers/aems_factory_cascade_codex.md). Ref-spec ABI;
// console carve 4*(entityCount+0x162)+data+strings (0x162 words == the fixed
// head through the +0x56C registry header) at host widths; the returned
// handle's ref rides the Factory-subobject refcount (console overall +0x08 --
// the MI proof), which on the host is the same Object::Acquire through the
// Factory base.
// ---------------------------------------------------------------------------
// AemsFactory ctor @ 0x826DAAD0. Console store order after the AemsRW base:
// the final vptr pair (host: compiler-emitted), the retained RWAC handle
// (+0x64 + the pointee refcount increment), the two command-queue control
// words, the registry pointer + the in-place Registry (+0x56C), the CSIS
// checks, and the global sample-player-factory install.
// ---------------------------------------------------------------------------
AemsFactory::AemsFactory(Environment& arEnvironment, const AemsFactorySpec& akrSpec)
    : AemsRWSampleFactory(AemsFactory::SK_NAME, arEnvironment),
      mhRwacFactory(akrSpec.mhRwacFactory)       // +0x64: the retained RWAC factory handle (one more reference)
{
    // +0x60 -> the in-place Registry immediately after the fixed head (console +0x56C).
    mpRegistry = reinterpret_cast<Registry*>(reinterpret_cast<u8*>(this) + sizeof(AemsFactory));
    ::new (mpRegistry) Registry(akrSpec.mRegistrySpec);

    // The CSIS integration tail:
    CGS_ASSERT_AT(Csis::System::IsInited(), "Csis::System::IsInited()", CGS_ARTIST_CGSAEMSFACTORY_FILE, 74);
    muPatchMonitorCount = 0;                                          // +0x5C, 0x826DAB88
    Csis::System::SetAbortMessage(&AemsFactory::CsisPrint);           // 0x826DAB90 (the folded `return 0` 0x82B0F1B8)
    Snd9::Aems::SetSamplePlayerFactory(this);                         // 0x826DAB98
}

// DWARF cpp:96: a written destructor, so ARTIST's deleting one (0x826DABA8) restores both vftables before it drops the
// RWAC factory handle.
AemsFactory::~AemsFactory()
{
}

// ARTIST @0x826E9AC8. AEMS only accepts player voices. The constructed voice
// immediately queues its CSIS class binding and delegates the render graph to
// the retained GenericRwacFactory.
bool AemsFactory::DoCreateVoice(const VoiceSpec& lVoiceSpec,
                                Handle<Voice>& lhVoiceOut,
                                u32 luiIdent)
{
    // ARTIST 0x826E9AC8: the assert (CgsAemsFactory.cpp:112, file string 0x820AD860), then the
    // FactoryNew<AemsPlayerVoice> handle (DWARF: inlined here) assigned to the out-handle
    // through the CgsHandle.h:239 view (its acquire and operator='s merge into the `+2` at
    // 0x826E9B48; the old out-object released, the temporary destroyed), and the handle's
    // validity returned.
    CGS_ASSERT_AT(E_PLAYER_VOICE == lVoiceSpec.GetVoiceType(),
                  "E_PLAYER_VOICE == lVoiceSpec.GetVoiceType()",
                  "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/AEMS/CgsAemsFactory.cpp", 112);
    lhVoiceOut = FactoryNew<AemsPlayerVoice>(lVoiceSpec, luiIdent);
    return lhVoiceOut;
}

// ARTIST @0x826E9B98. The AEMS factory owns exactly two concrete content
// classes: native module banks and CSIS class/interface descriptors.
// DWARF (BrnSoundUnity) parameters lContentSpec / lhContentOut / luiIdent and the local
// `const ContentType& lContentType` (CgsAemsFactory.cpp:129): the type is read once
// (ARTIST 0x826E9BB8), each class's SK_CONTENT_TYPE compared against its name, the
// FactoryNew<T> handle assigned through Handle<Content>::operator= (0x826A7070); an unknown
// type returns false without an assert (`li r3,0` at 0x826E9C78; PS3 the same).
bool AemsFactory::DoCreateContent(const ContentSpec& lContentSpec,
                                  Handle<Content>& lhContentOut,
                                  u32 luiIdent)
{
    const ContentType& lContentType = lContentSpec.GetContentType();
    if (CsisContent::SK_CONTENT_TYPE == lContentType.GetName())
    {
        lhContentOut = FactoryNew<CsisContent>(lContentSpec, luiIdent);
        return lhContentOut;
    }
    else if (AemsContent::SK_CONTENT_TYPE == lContentType.GetName())
    {
        lhContentOut = FactoryNew<AemsContent>(lContentSpec, luiIdent);
        return lhContentOut;
    }
    return false;
}

// ARTIST @0x826C2358. Drain the fixed CSIS command ring on the playback thread.
void AemsFactory::DoUpdate(f32 lf32TimeStep)
{
    CgsDev::PerfMonCpu::StartMonitor(GetEnvironment().GetCpuMonitors().miAemsFactoryUpdate);
    CgsDev::PerfMonCpu::StartMonitor(GetEnvironment().GetCpuMonitors().miAemsFactoryUpdate2);

    uintptr_t lauCommandBuffer[SKU_COMMAND_SIZE];
    uintptr_t luCommandSize = SKU_COMMAND_SIZE;
    while (mCommandQueue.GetCommand(luCommandSize, lauCommandBuffer))
    {
        switch (static_cast<ECsisCommandType>(lauCommandBuffer[0]))
        {
        default:
            CGS_FAIL_AT("Invalid Command", CGS_ARTIST_CGSAEMSFACTORY_FILE, 171);
            break;

        case E_CSIS_COMMAND_SET_CLASS_HANDLE:
        {
            CsisSetClassHandleCommand lCommand(luCommandSize, lauCommandBuffer);
            CGS_ASSERT_AT(lCommand.mpName, "lCommand.mpName", CGS_ARTIST_CGSAEMSFACTORY_FILE, 178);
            CGS_ASSERT_AT(lCommand.mpHandle, "lCommand.mpHandle", CGS_ARTIST_CGSAEMSFACTORY_FILE, 179);

            Csis::InterfaceId lIface;
            lIface.pString      = lCommand.mpName;
            lIface.systemCrc    = static_cast<s16>(lCommand.muSystemCrc);
            lIface.interfaceCrc = static_cast<s16>(lCommand.muInterfaceCrc);

            Csis::Result lResult = lCommand.mpHandle->SetFast(&lIface);
            CGS_ASSERT_AT(Csis::RESULT_OK == lResult, "Csis::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSFACTORY_FILE, 192);
            break;
        }

        case E_CSIS_COMMAND_CREATE:
        {
            CsisCreateCommand lCommand(luCommandSize, lauCommandBuffer);
            CGS_ASSERT_AT(lCommand.mpHandle, "lCommand.mpHandle", CGS_ARTIST_CGSAEMSFACTORY_FILE, 199);
            CGS_ASSERT_AT(lCommand.mpData, "lCommand.mpData", CGS_ARTIST_CGSAEMSFACTORY_FILE, 200);
            CGS_ASSERT_AT(lCommand.mppClass, "lCommand.mppClass", CGS_ARTIST_CGSAEMSFACTORY_FILE, 201);

            TestBed::Allocator::SetDebugAllocString("ClassData");
            Csis::Result lResult =
                Csis::Class::CreateInstanceFast(lCommand.mpHandle, lCommand.mpData, lCommand.mppClass);
            CGS_ASSERT_AT(Csis::RESULT_OK == lResult, "Csis::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSFACTORY_FILE, 211);

            AddPatchMonitor(reinterpret_cast<Csis::ClassData*>(*lCommand.mppClass));
            break;
        }

        case E_CSIS_COMMAND_RELEASE:
        {
            CsisReleaseCommand lCommand(luCommandSize, lauCommandBuffer);
            CGS_ASSERT_AT(lCommand.mpClass, "lCommand.mpClass", CGS_ARTIST_CGSAEMSFACTORY_FILE, 222);

            Csis::Result lResult = lCommand.mpClass->ReleaseFast();
            CGS_ASSERT_AT(Csis::RESULT_OK == lResult, "Csis::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSFACTORY_FILE, 229);
            break;
        }

        case E_CSIS_COMMAND_UPDATE:
        {
            CsisUpdateCommand lCommand(luCommandSize, lauCommandBuffer);
            CGS_ASSERT_AT(lCommand.mpClass, "lCommand.mpClass", CGS_ARTIST_CGSAEMSFACTORY_FILE, 237);
            CGS_ASSERT_AT(lCommand.mpData, "lCommand.mpData", CGS_ARTIST_CGSAEMSFACTORY_FILE, 238);

            Csis::Result lResult = lCommand.mpClass->SetMemberDataFast(lCommand.mpData);
            CGS_ASSERT_AT(Csis::RESULT_OK == lResult, "Csis::RESULT_OK == lResult", CGS_ARTIST_CGSAEMSFACTORY_FILE, 244);
            break;
        }
        }
        luCommandSize = SKU_COMMAND_SIZE;
    }

    UpdateAEMSPatches(lf32TimeStep);

    CgsDev::PerfMonCpu::StopMonitor(GetEnvironment().GetCpuMonitors().miAemsFactoryUpdate);
    CgsDev::PerfMonCpu::StopMonitor(GetEnvironment().GetCpuMonitors().miAemsFactoryUpdate2);
}

// DWARF CgsAemsFactory.cpp:260, ARTIST 0x826A2C30. Runs every live module instance's program, each under the monitor of
// its patch, with the variable timer's period (in ms) set to this step for the duration.
void AemsFactory::UpdateAEMSPatches(f32 lf32TimeStep)
{
    Snd9::gVariableTimerPeriod = lf32TimeStep * 1000.0f;   // 0x82009E10

    AemsDef::TIMERCLIENT* pclient = reinterpret_cast<AemsDef::TIMERCLIENT*>(sndaems.timerclient.GetHead());
    while (pclient)
    {
        CListDNode* pNode = pclient->ln.GetNext();

        PatchMonitor* lpPatchMonitor =
            FindPatchMonitor(reinterpret_cast<TIMERCLIENTFN*>(pclient->pclientfn));
        CGS_ASSERT_AT(lpPatchMonitor, "lpPatchMonitor", CGS_ARTIST_CGSAEMSFACTORY_FILE, 282);

        CgsDev::PerfMonCpu::StartMonitor(lpPatchMonitor->miPerfmon);
        Snd9::InterpretModule(pclient->pclientfn, pclient->pclientdata);
        CgsDev::PerfMonCpu::StopMonitor(lpPatchMonitor->miPerfmon);

        pclient = reinterpret_cast<AemsDef::TIMERCLIENT*>(pNode);
    }

    Snd9::gVariableTimerPeriod = 10.0f;   // 0x82004A20
}

// ---------------------------------------------------------------------------
// AemsFactory::CsisPrint(const char* lpcText)  @ 0x8268A018
// ---------------------------------------------------------------------------
void AemsFactory::CsisPrint(const char* lpcText)
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
    {
        *CgsDev::Log::gpDebugPrint << lpcText;   // operator<<(const char*) substitutes "<NULLSTRING>" itself (ARTIST 0x8268A030..0x8268A054)
    }
}

// DWARF CgsAemsFactory.cpp:308 (inlined into UpdateAEMSPatches 0x826A2C74..0x826A2CAC): the monitor of the patch whose
// program this is.
PatchMonitor* AemsFactory::FindPatchMonitor(TIMERCLIENTFN* lpClientFunc)
{
    for (u32 luPatchMonitorIndex = 0; luPatchMonitorIndex < muPatchMonitorCount; ++luPatchMonitorIndex)
    {
        PatchMonitor* lpPatchMonitor = &maPatchMonitors[luPatchMonitorIndex];
        if (lpClientFunc == lpPatchMonitor->mpClientFunc)
        {
            return lpPatchMonitor;
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// AemsFactory::FindPatchMonitor(const char* lpcName)  @ 0x82689E98
// ---------------------------------------------------------------------------
PatchMonitor* AemsFactory::FindPatchMonitor(const char* lpcName)
{
    for (u32 luI = 0; luI < muPatchMonitorCount; ++luI)
    {
        PatchMonitor* lpMonitor = &maPatchMonitors[luI];
        if (std::strcmp(lpcName, lpMonitor->mpName) == 0)
        {
            return lpMonitor;
        }
    }
    return 0;
}

// DWARF CgsAemsFactory.cpp:358, ARTIST 0x82689EF8. The first time a class is created its patch (the module subscribed to
// the class's constructor) gets a performance monitor of its own.
void AemsFactory::AddPatchMonitor(Csis::ClassData* lpClassData)
{
    CGS_ASSERT_AT(lpClassData, "lpClassData", CGS_ARTIST_CGSAEMSFACTORY_FILE, 360);

    Csis::ClassClientNode* pClient =
        reinterpret_cast<Csis::ClassClientNode*>(lpClassData->GetClassDesc()->clients.GetHead());
    Snd9::Aems::ModuleRecord* lpModule = static_cast<Snd9::Aems::ModuleRecord*>(pClient->mpClientData);
    CGS_ASSERT_AT(lpModule, "lpModule", CGS_ARTIST_CGSAEMSFACTORY_FILE, 365);

    PatchMonitor* lpPatchMonitor = FindPatchMonitor(lpClassData->GetClassDesc()->pStringId);
    if (!lpPatchMonitor)
    {
        CGS_ASSERT_AT(muPatchMonitorCount < KU_MAX_PATCH_MONITORS, "muPatchMonitorCount < KU_MAX_PATCH_MONITORS",
                      CGS_ARTIST_CGSAEMSFACTORY_FILE, 374);

        lpPatchMonitor = &maPatchMonitors[muPatchMonitorCount];
        lpPatchMonitor->mpName       = lpClassData->GetClassDesc()->pStringId;
        lpPatchMonitor->mpClientFunc = reinterpret_cast<TIMERCLIENTFN*>(lpModule->mpProgram);
        lpPatchMonitor->mpClientData = 0;
        lpPatchMonitor->miPerfmon    = CgsDev::PerfMonCpu::AddMonitor(
            lpClassData->GetClassDesc()->pStringId, static_cast<CgsDev::PerfMonCpuPage>(19), false, 0.25f /* 0x82003F40 */, true);
        ++muPatchMonitorCount;
    }
    else
    {
        lpPatchMonitor->mpClientFunc = reinterpret_cast<TIMERCLIENTFN*>(lpModule->mpProgram);
    }
}

} // namespace Playback
} // namespace CgsSound
