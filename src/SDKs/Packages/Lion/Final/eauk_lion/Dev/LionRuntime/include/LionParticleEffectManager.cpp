// ============================================================================
// LionParticleEffectManager.cpp -- cLionParticleEffectManager runtime bodies.
//
// Vendor code (eauk_lion), reconstructed store-for-store from the X360 ARTIST asm:
//   0x829088A8 cLionParticleEffectManager::CreateBehaviour
//   0x82914530 cLionParticleEffectManager::BindingsAttach
//   0x82914CE0 cLionParticleEffectManager::BindingsRemove
// against the DecFIGS DWARF layout in LionParticleEffectManager.h.
//
// The binding attach/remove pair walks the effect's descriptor chain and drives the
// cParticleEmitterManager singleton (dword_831238E8, reached through Instance()):
// Attach registers and binds an emitter for each top-level descriptor. Remove
// calls the same manager's UnRegister(descriptor, bindings, bindBase) form.
// CreateBehaviour allocates a node with the console's line, file, and name tags.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffectManager.h"

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBindings.h"
// Full cParticleBehaviour layout -- CreateBehaviour allocates sizeof(cParticleBehaviour).
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"

namespace
{
// The X360 build tags the behaviour allocation with a (line, file, name) TagValuePair
// chain -- LINE(6)->FILE(5)->NAME(1), head = LINE, matching the sibling pool managers.
// ARTIST 0x829088B8 / 0x829088C8 references the original file tag.
const char* const KPC_BEHAVIOUR_ALLOC_FILE =
    "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\include/LionParticleEffectManager.cpp";
const char* const KPC_TAG_NAME_BEHAVIOUR = "Lion::ParticleEffect::cParticleBehaviour::";

// Source line the X360 build stamps onto the behaviour allocation (tag-6 value 0x170).
const s32 KI_LINE_BEHAVIOUR = 368;

// Descriptor mFlags bit that excludes a descriptor from top-level binding attach: the
// bit value 0x8000 is asm-attested (rlwinm r11,r11,0,16,16 masks bit 15); its semantic
// name is inferred (sub/child descriptors are spawned by their parent emitter, not
// registered directly). Only the bit test and its branch are load-bearing.
const u32 KU_DESC_FLAG_SKIP_AUTO_EMITTER = 0x8000;
}  // namespace

// cLionParticleEffectManager::CreateBehaviour @ 0x829088A8
cParticleBehaviour* cLionParticleEffectManager::CreateBehaviour()
{
    return static_cast<cParticleBehaviour*>(
        mpAllocator->Alloc(sizeof(cParticleBehaviour),
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_TAG_NAME_BEHAVIOUR)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_BEHAVIOUR_ALLOC_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, KI_LINE_BEHAVIOUR)));
}

// cLionParticleEffectManager::Free(cParticleBehaviour*) -- DWARF LionParticleEffectManager.h:74.
//
// NO STANDALONE X360 BODY: inlined into cParticleEmitter::DeInit @0x82913380, which loads this
// object's mpAllocator (`lwz r3, off_83123798`) and calls the ITaggedAllocator::Free(ptr, size)
// virtual through it (slot +0xC) with a size of 0. De-inlined back onto the owning method.
//
// ⚠ THE SIZE ARGUMENT IS ZERO, not sizeof(cParticleBehaviour). `li r5, 0` at 0x82913384 is
// unambiguous, and it is asymmetric with CreateBehaviour above, which allocates with the real
// size. Reproduced as the console asks it rather than "corrected".
void cLionParticleEffectManager::Free(cParticleBehaviour* apBehaviour)
{
    mpAllocator->Free(apBehaviour, 0);
}

// cLionParticleEffectManager::BindingsAttach @ 0x82914530
void cLionParticleEffectManager::BindingsAttach(const cLionParticleEffect* apEffect,
                                                cLionBindings& arBindings)
{
    if (!apEffect)
    {
        return;
    }

    cParticleDescriptor* lpDes = apEffect->GetDescriptors();
    if (lpDes)
    {
        cParticleEmitterManager& emitterManager = cParticleEmitterManager::Instance();
        do
        {
            if ((lpDes->mFlags & KU_DESC_FLAG_SKIP_AUTO_EMITTER) == 0)
            {
                cParticleEmitter* lpEmitter = emitterManager.Register(lpDes);
                if (lpEmitter)
                    lpEmitter->Bind(arBindings);
            }
            lpDes = lpDes->GetNextDescriptor();
        }
        while (lpDes);
    }
}

// cLionParticleEffectManager::BindingsRemove @ 0x82914CE0
void cLionParticleEffectManager::BindingsRemove(const cLionParticleEffect* apEffect,
                                                cLionBindings& arBindings,
                                                cLionBindings* apBindBase)
{
    if (!apEffect)
    {
        return;
    }

    cParticleDescriptor* lpDes = apEffect->GetDescriptors();
    if (lpDes)
    {
        cParticleEmitterManager& emitterManager = cParticleEmitterManager::Instance();
        do
        {
            emitterManager.UnRegister(*lpDes, arBindings, apBindBase);
            lpDes = lpDes->GetNextDescriptor();
        }
        while (lpDes);
    }
}

// ------------------------------------------------------------------------------------------------
// cLionParticleEffectManager::Instance / ::AppInit  (DWARF LionParticleEffectManager.h:42 / h:49)
//
// NEITHER HAS A STANDALONE X360 BODY. Instance is inlined at every call site -- which is why
// cParticleEmitter::Init @0x82913228 calls `CreateBehaviour(&off_83123798)` with that literal --
// and AppInit is inlined into cParticleSystem::AppInit @0x82913810, where it is four operations
// on this object, in this order:
//     cLionBlockAlloc::Init(&unk_8312379C, alloc, 12, count)   ; mAllocator  (this + 0x04)
//     off_83123798   = alloc                                    ; mpAllocator (this + 0x00)
//     dword_831237BC = 0                                        ; mpEffects   (this + 0x24)
//     64-word clear at unk_831237C0                             ; mpEffectGroups[64] (this+0x28)
//
// ⚠ THE ITEM SIZE 12 IS A CONSOLE LITERAL. This pool's element type is not identified in this
// tree (nothing reconstructed allocates from mAllocator yet -- CreateBehaviour uses mpAllocator,
// the TAGGED one), so there is no sizeof() to write instead. If a host record of that element
// type contains a pointer it is wider than 12 bytes here; re-derive the size from the type the
// day something carves out of this pool.
//
// The trivial local static is zero-initialized at ARTIST 0x83123798.
// ------------------------------------------------------------------------------------------------
namespace
{
    // X360 `li r5, 0xC` in cParticleSystem::AppInit. See the warning above.
    const u32 KU_CONSOLE_EFFECT_MANAGER_ITEM_SIZE = 12;
}

void cLionParticleEffectManager::AppInit(EA::Allocator::ITaggedAllocator* apAllocator, u32 auCount)
{
    // LionParticleEffectManager.cpp:42 / :43 / :44 (PS3 0xD25C60)
    mpAllocator = apAllocator;
    mpEffects   = 0;
    mAllocator.Init(apAllocator, KU_CONSOLE_EFFECT_MANAGER_ITEM_SIZE, auCount);

    for (u32 lu = 0; lu < 64; ++lu)
    {
        mpEffectGroups[lu] = 0;
    }
}

void cLionParticleEffectManager::AppDeInit()
{
    mAllocator.DeInit();
}
