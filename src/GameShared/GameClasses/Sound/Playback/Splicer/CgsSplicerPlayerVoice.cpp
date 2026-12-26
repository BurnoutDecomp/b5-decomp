// ============================================================================
// CgsSplicerPlayerVoice.cpp -- CgsSound::Playback::SplicerPlayerVoice allocation +
// destructor.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   SplicerPlayerVoice::operator new(size_t, Factory&, const VoiceSpec&) @ 0x826AFC48
//   SplicerPlayerVoice::~SplicerPlayerVoice()  (scalar-deleting dtor)    @ 0x826E1838
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerPlayerVoice.h"
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerContent.h"

#include "rw/rwcore_structs.h"                                       // rw::ResourceDescriptor, rw::Resource, rw::IResourceAllocator
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"  // CgsResource::ResourceDescriptor (= rw::BaseResourceDescriptors<5>)

#include <cstring>
#include <new>
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"   // the constructor's local allocator
#define CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Splicer/CgsSplicerPlayerVoice.h"
namespace CgsSound
{
namespace Playback
{

// DWARF cpp:46 / :48 / :50 / :52 (ARTIST 0x82C65968..0x82C659F8 -> .bss 0x82FFBD8C, 0x830082D0, 0x83008090, 0x82FFBD80).
const Name SplicerPlayerVoice::SK_PLAYER_FEATURE("~SplicerPlayerVoice::Feature~");
const Name SplicerPlayerVoice::SK_PITCH_PARAMETER("~SplicerPlayerVoice::Pitch~");
const Name SplicerPlayerVoice::SK_AZIMUTH_PARAMETER("~SplicerPlayerVoice::Azimuth~");
const Name SplicerPlayerVoice::SK_SPREAD_PARAMETER("~SplicerPlayerVoice::Spread~");

// @ 0x826AFC48. Client allocation size (asm-exact):
//   oc  = GetOutputParameterCount; pc = GetParameterCount; sendCount = GetSendCount;
//   ipc = pc - oc; sc = GetSlotCount;
//   size = 20*(sc + ipc) + 12*(sendCount + oc) + 140
// Allocated through the Factory's Environment RenderWare IResourceAllocator (same
// shape as the committed GenericRwacVoiceConfig::operator new).
void* SplicerPlayerVoice::operator new(size_t /*luClientSize*/, Factory& arFactory,
                                       const VoiceSpec& arVoiceSpec)
{
    const u32 lu32OutputParameterCount = arVoiceSpec.GetOutputParameterCount();
    const u32 lu32InputParameterCount  = arVoiceSpec.GetParameterCount() - lu32OutputParameterCount;
    const u32 lu32SendCount            = arVoiceSpec.GetSendCount();
    const u32 lu32SlotCount            = arVoiceSpec.GetSlotCount();

    // ARTIST 0x826AFCC4..0x826AFD10: the fixed 140-byte client (0x8C, sizeof(SplicerPlayerVoice) on the console, a
    // constant: the operator's size parameter is not read) plus the 20 / 12-byte tail records, allocated through the
    // Environment's header-inline Allocate (DWARF CgsEnvironment.h:506, AllocateMemoryResource(size, 4, tag)).
    const size_t luTailSize =
        sizeof(Slot) * lu32SlotCount +
        sizeof(InputParameter) * lu32InputParameterCount +
        sizeof(Send) * lu32SendCount +
        sizeof(OutputParameter) * lu32OutputParameterCount;
    return arFactory.GetEnvironment().Allocate(
        static_cast<u32>(sizeof(SplicerPlayerVoice) + luTailSize), 4, "SplicerPlayerVoice");
}

// @ 0x826E10D0. Feature zero is the Splicer control feature. Voice owns the
// authored tables, while the GenericRwacVoice half receives a temporary spec
// containing only features 1..N and voice type E_SUBMIX_VOICE.
SplicerPlayerVoice::SplicerPlayerVoice(Factory& arFactory,
                                       const VoiceSpec& arVoiceSpec,
                                       u32 au32Ident)
    : PlayerVoice(sizeof(SplicerPlayerVoice), arFactory, arVoiceSpec, au32Ident)
    , GenericRwacVoice()
    , mpInternalSubmix(0)
    , mpSplice(0)
{
    // DWARF CgsSplicerPlayerVoice.h:236..:270 locals, ARTIST 0x826E10D0: the RWAC half is created from a stack copy of the spec
    // whose schema drops the splicer feature (feature 0) and whose voice type is E_SUBMIX_VOICE.
    const SplicerFactory& lSplicerFactory = static_cast<const SplicerFactory&>(arFactory);
    CGS_ASSERT_AT(0 == arVoiceSpec.GetVoiceSchema().GetFeatureSchema(0).GetOutputParamCount(),
                  "0 == lVoiceSpec.GetVoiceSchema().GetFeatureSchema(0).GetOutputParamCount()", CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE, 238);

    const int32_t KI_LOCAL_ALLOCATOR = 1024;
    char lLocalBuffer[KI_LOCAL_ALLOCATOR];
    CgsMemory::LinearMalloc lAllocator;
    lAllocator.Construct();
    lAllocator.Create(lLocalBuffer, KI_LOCAL_ALLOCATOR);
    lAllocator.SetAlignment(4);

    void* lpvMem = lAllocator.Malloc(arVoiceSpec.GetAllocatedSize());
    CGS_ASSERT_AT(lpvMem, "lpvMem", CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE, 249);
    VoiceSpec* lpVoiceSpec = static_cast<VoiceSpec*>(lpvMem);
    memcpy(lpVoiceSpec, &arVoiceSpec, arVoiceSpec.GetAllocatedSize());

    lpvMem = lAllocator.Malloc(arVoiceSpec.GetVoiceSchema().GetAllocatedSize());
    CGS_ASSERT_AT(lpvMem, "lpvMem", CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE, 254);
    uint32_t lu32FeatureCount = arVoiceSpec.GetVoiceSchema().GetFeatureSchemaCount();
    VoiceSchema* lpVoiceSchema = new (lpvMem) VoiceSchema(lu32FeatureCount - 1);
    for (uint32_t i = 1; i < lu32FeatureCount; ++i)
    {
        lpVoiceSchema->SetFeatureSchema(i - 1, arVoiceSpec.GetVoiceSchema().GetFeatureSchema(i));
    }
    lpVoiceSpec->SetVoiceSchema(*lpVoiceSchema);
    lpVoiceSpec->SetVoiceType(E_SUBMIX_VOICE);

    Slot& lSlot = GetSlot(0);
    CGS_ASSERT_AT(0 == lSlot.GetImplementation(), "0 == lSlot.GetImplementation()",
                  CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE, 268);
    const ISlotFactory* lpSf = ISlotFactory::GetFactory(Name("~SplicerContentSlot~"));
    CGS_ASSERT_AT(lpSf, "lpSf", CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE, 271);
    lSlot.SetImplementation(lpSf->DoCreateSlot(*this));

    CGS_ASSERT_AT(CreateVoiceInstance(*lpVoiceSpec, *this, *lSplicerFactory.GetRwacFactory(), &mpInternalSubmix),
                  "NOT CREATE VOICE", CGS_ARTIST_CGSSPLICERPLAYERVOICE_H_FILE, 277);

    lAllocator.Destruct();
}

// @ 0x826E1838. Null the two own members, then run the base dtor chain implicitly.
//   a1[33] = 0;  (mpInternalSubmix)   a1[34] = 0;  (mpSplice)
//   GenericRwacVoice::~GenericRwacVoice(a1+0x2C); Voice::~Voice(a1); (a2&1) delete
SplicerPlayerVoice::~SplicerPlayerVoice()
{
    mpInternalSubmix = 0; // stw r10,0x84(r31)
    mpSplice = 0;         // stw r10,0x88(r31)

    // The GenericRwacVoice base (subobject @+0x2C) and the Voice primary base (@+0)
    // destructors, plus the intervening vtable rewrites, are emitted implicitly here.
}

// DWARF CgsSplicerPlayerVoice.h:126: one local, `luCpuTicks`. ARTIST 0x826E1448 asks the splice first (Splice::GetCpuTicks
// 0x826A3808, an integer), then adds the inlined GenericRwacVoice::GetCpuTicks to its float conversion.
f32 SplicerPlayerVoice::GetCpuTicks()
{
    u32 luCpuTicks = 0;
    if (mpSplice)
    {
        luCpuTicks = mpSplice->GetCpuTicks();
    }
    return static_cast<f32>(luCpuTicks) + GenericRwacVoice::GetCpuTicks();
}

Voice::EProfileVoiceType SplicerPlayerVoice::GetProfileVoiceType()
{
    return E_VOICETYPE_SPLICER;
}

void SplicerPlayerVoice::DoUpdate(System* apSystem, f32 /*af32DeltaTime*/)
{
    GenericRwacVoice::Update(apSystem, *this);
}

bool SplicerPlayerVoice::DoConnectSend(u32 au32Index, SubmixVoice* apSubmix)
{
    return GenericRwacVoice::ConnectSend(au32Index, apSubmix);
}

} // namespace Playback
} // namespace CgsSound
