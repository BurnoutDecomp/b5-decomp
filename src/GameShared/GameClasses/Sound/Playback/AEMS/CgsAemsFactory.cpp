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

namespace
{
    const Name skAemsContentType("~AemsContent::SK_CONTENT_TYPE~");
    const Name skCsisContentType("~CsisContent::SK_CONTENT_TYPE~");

}

// ---------------------------------------------------------------------------
// AemsFactory::Create @ 0x826DAC28  (AEMS-cascade slice 2; full decode
// progress/scratch_dossiers/aems_factory_cascade_codex.md). Ref-spec ABI;
// console carve 4*(entityCount+0x162)+data+strings (0x162 words == the fixed
// head through the +0x56C registry header) at host widths; the returned
// handle's ref rides the Factory-subobject refcount (console overall +0x08 --
// the MI proof), which on the host is the same Object::Acquire through the
// Factory base.
// ---------------------------------------------------------------------------
Handle<AemsFactory> AemsFactory::Create(Environment& arEnvironment,
                                        const AemsFactorySpec& akrSpec)
{
    const size_t luBytes = sizeof(AemsFactory)
                         + sizeof(Registry)
                         + sizeof(void*) * akrSpec.mu32EntityCount
                         + akrSpec.mu32DataSize
                         + akrSpec.mu32StringTableSize;

    void* lpMemory = arEnvironment.GetAllocator()->AllocateMemoryResource(luBytes,
                                            4, "AemsFactory");
    if (lpMemory == 0)
    {
        return Handle<AemsFactory>();
    }

    AemsFactory* lpFactory = ::new (lpMemory) AemsFactory(arEnvironment, akrSpec);

    // The returned handle's owned ref (console `stw ptr` + the +0x08 increment):
    // Handle(T*) takes it.
    return Handle<AemsFactory>(lpFactory);
}

// ---------------------------------------------------------------------------
// AemsFactory ctor @ 0x826DAAD0. Console store order after the AemsRW base:
// the final vptr pair (host: compiler-emitted), the retained RWAC handle
// (+0x64 + the pointee refcount increment), the two command-queue control
// words, the registry pointer + the in-place Registry (+0x56C), the CSIS
// checks, and the global sample-player-factory install.
// ---------------------------------------------------------------------------
AemsFactory::AemsFactory(Environment& arEnvironment, const AemsFactorySpec& akrSpec)
    : AemsRWSampleFactory(AemsFactory::SK_NAME, arEnvironment)
{
    // +0x64: the retained RWAC factory handle (raw pointer + explicit retain --
    // the console's `old count + 1` on the pointee when non-null).
    mpRwacFactory = static_cast<GenericRwacFactory*>(akrSpec.mpRwacFactory);
    if (mpRwacFactory != 0)
    {
        mpRwacFactory->Acquire();
    }

    // +0x60 -> the in-place Registry immediately after the fixed head (console +0x56C).
    RegistrySpec lRegistrySpec;
    lRegistrySpec.mu32EntityCount   = akrSpec.mu32EntityCount;
    lRegistrySpec.muDataSize        = akrSpec.mu32DataSize;
    lRegistrySpec.muStringTableSize = akrSpec.mu32StringTableSize;
    mpRegistry = ::new (reinterpret_cast<u8*>(this) + sizeof(AemsFactory))
        Registry(lRegistrySpec);

    // The CSIS integration tail:
    //  1. Csis::System::IsInited @0x82B10040, asserted (console fires when the
    //     low byte is zero).
    CGS_ASSERT_AT(Csis::System::IsInited() != 0, "Csis::System::IsInited()", CGS_ARTIST_CGSAEMSFACTORY_FILE, 74);
    //  2. The console materializes &CsisPrint (the static one-arg callback --
    //     the ABI-corrected shape) and calls 0x82B0F1B8 with it. That callee's
    //     own dossier is a two-instruction `li r3,0; blr` leaf: it neither
    //     reads the callback nor writes state, so there is NO registration to
    //     reproduce -- promoting it into an invented CSIS callback registry is
    //     exactly what the decode warns against. The address expression is kept
    //     here so the callback's shape stays load-bearing.
    (void)&AemsFactory::CsisPrint;
    //  3. Snd9::Aems::SetSamplePlayerFactory(this) @0x82B6FCD0 -- the process
    //     global (off_82F87DBC) now points at this factory's IAems interface.
    Snd9::Aems::SetSamplePlayerFactory(this);

    // +0x5C := 0 -- LAST, after the CSIS check (console order 9).
    muPatchMonitorCount = 0;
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
    CGS_ASSERT_AT(E_PLAYER_VOICE == lVoiceSpec.mu8VoiceType,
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
    if (skCsisContentType == lContentType.GetName())
    {
        lhContentOut = FactoryNew<CsisContent>(lContentSpec, luiIdent);
        return lhContentOut;
    }
    else if (skAemsContentType == lContentType.GetName())
    {
        lhContentOut = FactoryNew<AemsContent>(lContentSpec, luiIdent);
        return lhContentOut;
    }
    return false;
}

// ARTIST @0x826C2358. Drain the fixed CSIS command ring on the playback thread.
void AemsFactory::DoUpdate(f32 /*af32DeltaTime*/)
{
    uintptr_t laWords[16];
    for (;;)
    {
        u32 luCount = 16;
        if (!mCommandQueue.GetCommand(luCount, laWords))
            break;

        CGS_ASSERT(luCount != 0 && luCount <= 16, "luCommandCount");
        if (luCount == 0 || luCount > 16)
            continue;

        switch (static_cast<ECsisCommandType>(laWords[0]))
        {
        case E_CSIS_COMMAND_SET_CLASS_HANDLE:
        {
            CGS_ASSERT(luCount == 5, "SetClassHandle command size");
            Csis::ClassHandle* lpHandle =
                reinterpret_cast<Csis::ClassHandle*>(laWords[1]);
            Csis::InterfaceId lId;
            // The command words are 32-bit values: word 2 holds the address of the interface name (ARTIST 0x82B0F7A0 reads it as the first field of the
            // InterfaceId handed to SetFast, csis.h:96), so the word is read back as a pointer.
            lId.pString = reinterpret_cast<const char*>(laWords[2]);
            lId.systemCrc = static_cast<u16>(laWords[3]);
            lId.interfaceCrc = static_cast<u16>(laWords[4]);
            const Csis::Result leResult = lpHandle->SetFast(&lId);
            CGS_ASSERT(static_cast<s32>(leResult) >= 0, "ClassHandle::SetFast");
            break;
        }
        case E_CSIS_COMMAND_CREATE:
        {
            CGS_ASSERT(luCount == 4, "Create command size");
            Csis::ClassHandle* lpHandle =
                reinterpret_cast<Csis::ClassHandle*>(laWords[1]);
            void* lpParameters = reinterpret_cast<void*>(laWords[2]);
            Csis::Class** lppClass = reinterpret_cast<Csis::Class**>(laWords[3]);
            const int liResult = Csis::Class::CreateInstanceFast(
                lpHandle, lpParameters, lppClass);
            CGS_ASSERT(liResult >= 0, "Class::CreateInstanceFast");
            break;
        }
        case E_CSIS_COMMAND_RELEASE:
        {
            CGS_ASSERT(luCount == 2, "Release command size");
            Csis::Class* lpClass = reinterpret_cast<Csis::Class*>(laWords[1]);
            if (lpClass)
                lpClass->ReleaseFast();
            break;
        }
        case E_CSIS_COMMAND_UPDATE:
        {
            CGS_ASSERT(luCount == 3, "Update command size");
            Csis::Class* lpClass = reinterpret_cast<Csis::Class*>(laWords[1]);
            if (lpClass)
                lpClass->SetMemberDataFast(reinterpret_cast<void*>(laWords[2]));
            break;
        }
        default:
            CGS_FAIL("Invalid CSIS command");
            break;
        }
    }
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

} // namespace Playback
} // namespace CgsSound
