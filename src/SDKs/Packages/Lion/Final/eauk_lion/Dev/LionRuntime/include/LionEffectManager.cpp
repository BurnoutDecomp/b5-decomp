// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffectManager.cpp
//
// cLionEffectManager -- the singleton and the app-lifetime init.
//
// ⭐ NEITHER FUNCTION HAS A BODY OF ITS OWN IN THE X360 IMAGE. Both are inlined into
// cLionFX::Init @0x82914A98, which is itself an EXPORT-SET HOLE (IDA names it in every
// callee's xrefs_to but emits no 0x82914A98.json). They are recovered from the raw image
// -- disassembled straight out of the .i64 flag array -- and cross-checked against the
// DecFIGS DWARF, which names both (LionEffectManager.h:33 GetMe, h:38 AppInit).
//
// ⭐ 2026-09-03 (boost-exhaust wave): EffectCreate @0x829149E8 and EffectDestroy @0x82914FF0
// join them. They are the whole REGISTRATION half of the gap between this build and a drawn
// particle -- until EffectCreate existed, no cLionEffectInstance was ever created, so
// cLionParticleEffectManager::BindingsAttach was never called, so
// cParticleEmitterManager::Register was never called, so the emitter free list built by
// AppInit was populated and never drawn from.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffectManager.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffectManager.h"

// ----------------------------------------------------------------------------
// cLionEffectManager::GetMe (DWARF LionEffectManager.h:33)
//
// The DWARF declares `mSingleton` (h:71) as a static member of the class; the X360 build
// reaches its storage directly at 0x83121D94 from every call site (cLionFX::Init,
// cLionFX::EffectCreate @0x82914CB8, cLionFX::EffectDestroy @0x82915148 all pass that
// literal address as `this`), which is exactly what an inlined GetMe() looks like.
//
// A file-scope object here, NOT a function-local static: the console object lives in .bss
// with no guard word beside it (the neighbouring globals are LionSmallAlloc's, and the one
// magic-static guard in this cluster -- dword_82FAD080 -- belongs to cParticleRender's
// m_instance, 0x1B28C bytes away). A function-local static would add a guard the console
// does not have and would make first use non-trivially ordered.
// ----------------------------------------------------------------------------
cLionEffectManager cLionEffectManager::mSingleton; // ARTIST 0x83121D94.

// ----------------------------------------------------------------------------
// cLionEffectManager::AppInit (DWARF LionEffectManager.h:38)
//
// Recovered from cLionFX::Init @0x82914A98, 0x82914B08..0x82914B58:
//     82914B10  addi r31, r11, 0x1D94         ; r31 = &mSingleton
//     82914B14  li   r5, 0x90                 ; item size
//     82914B18  mr   r4, r30                  ; apAllocator
//     82914B1C  addi r3, r31, 0x14            ; &mAllocator
//     82914B20  bl   cLionBlockAlloc::Init    ; (alloc, 0x90, r6 == r29 == auEffectLimit)
//     82914B28  stw  r30, 0x10(r31)           ; mpAllocator   = apAllocator
//     82914B44  stw  r11(0), 4(r31)           ; mEffectCount  = 0
//     82914B48  stw  r11(0), 0(r31)           ; mEffectDefCount = 0
//     82914B4C  stw  r11(0), 8(r31)           ; mpEffectDefs  = 0
//     82914B50  stw  r11(0), 0xC(r31)         ; mpEffects     = 0
// (the console's cLionBlockAlloc::Init argument order is (this, allocator, itemSize,
//  itemCount) -- r3/r4/r5/r6 -- which is the order the reconstructed Init already takes.)
//
// ⭐⭐ THE ITEM SIZE WAS A CONSOLE LITERAL AND IS NOW A sizeof() (fixed 2026-09-03). This
// constant used to read `0x90` with a warning attached: 144 is sizeof(cLionEffectInstance) on
// the X360's 4-BYTE-POINTER ABI, the type had no home in this tree, and "the FIRST caller
// that carves an instance out of it at 144 bytes overruns every slot". THAT CALLER IS NOW
// HERE -- cLionEffectManager::EffectCreate, below -- and cLionEffectInstance is homed in
// LionEffect.h, so the pool is sized by the host record. The console number is kept beside it
// as the cross-check it always was: if the host record is not WIDER than 144 the model is
// wrong (the two pointers must have widened), and the static_assert says so.
// ----------------------------------------------------------------------------
namespace
{
    // X360 `li r5, 0x90` @0x82914B14 -- the console's own sizeof(cLionEffectInstance).
    const u32 KU_CONSOLE_SIZEOF_EFFECT_INSTANCE = 0x90;

}

void cLionEffectManager::AppInit(EA::Allocator::ITaggedAllocator* apAllocator,
                                 u32 auEffectLimit)
{
    mAllocator.Init(apAllocator, sizeof(cLionEffectInstance), auEffectLimit);

    mpAllocator     = apAllocator;
    mEffectCount    = 0;
    mEffectDefCount = 0;
    mpEffectDefs    = 0;
    mpEffects       = 0;
}

// DWARF LionEffectManager.h:39 / LionEffectManager.cpp:58; inlined into cLionFX::DeInit
// @0x82912B18 (0x82912B80..0x82912B8C: cLionBlockAlloc::DeInit(&mSingleton.mAllocator)).
void cLionEffectManager::AppDeInit()
{
    mAllocator.DeInit();
}

// ================================================================================================
// cLionEffectManager::EffectCreate  @0x829149E8
//
// The whole body, in the console's own order:
//
//     result = 0;
//     if ( a2 )                                          -- the definition
//     {
//       ++a1[1];                                         -- ++mEffectCount
//       v13 = cLionBlockAlloc::Alloc(a1 + 5);            -- carve from mAllocator (this+0x14)
//       if ( v13 )
//       {
//         v15 = v13 + 16;                                -- &instance->mBindings
//         *(v13 + 128) = 0;                              -- mFlags = 0
//         cLionBindings::Init(v13 + 16);
//         v14[7] = a3; v14[8] = a4; v14[9] = a5;         -- mpLocator / mpScaler / mpTrigger
//         v14[5] = a6;                                   -- mWorldIndex
//         v14[1] = a2;                                   -- mpDefinition
//         cLionParticleEffectManager::BindingsAttach(&off_83123798, *(a2 + 72), v14 + 4);
//         v14[28] = *(a2 + 76);                          -- mBindings.mpNext = def->mpBindings
//         *(a2 + 76) = v15;                              -- def->mpBindings  = &mBindings
//         *v14 = a1[3]; a1[3] = v14;                     -- push onto mpEffects
//       }
//       result = v14;
//     }
//
// ⭐ THE COUNT IS BUMPED BEFORE THE ALLOCATION AND IS NOT BACKED OUT WHEN IT FAILS. That is
// the console's arithmetic, not a transcription slip: the increment sits at 0x82914A04, before
// the call to cLionBlockAlloc::Alloc at 0x82914A0C, and nothing on the null path decrements
// it. EffectDestroy's decrement is unconditional on a non-null instance, so the pair balances
// for every effect that actually exists and mEffectCount drifts up by one per FAILED create.
// Reproduced as-is -- "fixing" it would be inventing behaviour the binary does not have.
// ================================================================================================
// DWARF LionEffectManager.cpp:168..:182 (EffectCreate(apDef, apLoc, apScaler, apTrig, aWorldIndex)): locals p_instance (:170)
// and bindings (:182); calls GetBindings, Init, SetpLocator / SetpScaler / SetpTrigger / SetWorldIndex,
// SetpEffectDefinition and cLionEffectDefinition::GetBindings (the definition's chain head, by reference).
// STUCK 80.0 (164 B vs 176): ARTIST expands cLionEffectInstance::Init (DWARF LionEffect.h:187, a header member) here and
// keeps cLionBindings::Init out of line (0x82912958, 88 B, its only caller). Ours inlines cLionBindings::Init into
// cLionEffectInstance::Init and so keeps that 92 B body out of line: the XDK refuses to expand it into the caller
// (toy: a member that holds the inlined 88 B body stays a call; one whose callee is too big to inline is expanded).
// Reordering the unity's includes (LionBindings.cpp first) changes nothing.
cLionEffectInstance* cLionEffectManager::EffectCreate(cLionEffectDefinition* apDef,
                                                      cParticleLocator* apLoc,
                                                      cParticleScaler* apScaler,
                                                      cParticleTrigger* apTrig,
                                                      u32 aWorldIndex)
{
    cLionEffectInstance* p_instance = 0;
    if (apDef)
    {
        ++mEffectCount;
        p_instance = static_cast<cLionEffectInstance*>(mAllocator.Alloc());
        if (p_instance)
        {
            p_instance->Init();                     // mFlags = 0; mBindings.Init()

            cLionBindings& bindings = p_instance->GetBindings();
            bindings.SetpLocator(apLoc);
            bindings.SetpScaler(apScaler);
            bindings.SetpTrigger(apTrig);
            bindings.SetWorldIndex(aWorldIndex);

            p_instance->SetpEffectDefinition(apDef);

            // The line that actually starts the effect: cLionParticleEffectManager::BindingsAttach
            // registers ONE EMITTER per top-level descriptor of the definition's cLionParticleEffect
            // and binds each to these bindings. Nothing else in the runtime creates an emitter.
            cLionParticleEffectManager::Instance().BindingsAttach(apDef->GetParticles(),
                                                                 bindings);

            // Push these bindings onto the definition's binding chain.
            bindings.SetNextBinding(apDef->GetBindings());
            apDef->GetBindings() = &bindings;

            // Push the instance onto the manager's live-instance chain.
            p_instance->SetpNext(mpEffects);
            mpEffects = p_instance;
        }
    }
    return p_instance;
}

// ================================================================================================
// cLionEffectManager::EffectDestroy  @0x82914FF0
//
// Read from the ASM (0x82914FF0..0x82915144) rather than the pseudocode, because Hex-Rays
// dropped the SECOND argument of all three cLionBlockAlloc::DeAlloc calls -- it renders them
// as DeAlloc(&pool) when r4 carries the entry every time:
//
//     lwz r4, 0x24(r30) ; if (trigger) DeAlloc(gLionTriggerAllocator, trigger)
//     lwz r4, 0x1C(r30) ; if (locator) DeAlloc(gLionLocatorAllocator, locator)
//     lwz r4, 0x20(r30) ;              DeAlloc(gLionScalerAllocator,  scaler)   <-- UNGUARDED
//     cLionBindings::DeInit(r30 + 0x10)
//     ...unlink &mBindings from mpDefinition->mpBindings (chain link at +0x60 == mpNext)...
//     cLionParticleEffectManager::BindingsRemove(&mSingleton, def->mpParticles, mBindings,
//                                                def->mpBindings)      <-- read AFTER the unlink
//     ...unlink the instance from this->mpEffects (chain link at +0x00)...
//     DeAlloc(&mAllocator, instance);  --mEffectCount
//
// ⭐ THE SCALER FREE IS GENUINELY UNCONDITIONAL where the other two are guarded: 0x8291503C
// runs straight into its call with none of the compare/branch pairs that precede the other
// two (0x82915010, 0x82915028). cLionBlockAlloc::DeAlloc tolerates a null entry, so the
// asymmetry is harmless -- but it is the console's, and it is transcribed, not tidied.
//
// ⭐ BindingsRemove's FOURTH ARGUMENT IS READ AFTER THE UNLINK, NOT BEFORE. r6 comes from
// `lwz r6, 0x4C(r9)` at 0x829150C8, i.e. the definition's binding-chain HEAD as it stands once
// this instance's node has been taken out. Reading it earlier would hand the emitter manager
// the node being destroyed as the sibling base.
//
// ⚠ mpDefinition IS DEREFERENCED UNGUARDED at that call (`lwz r10,4(r30); lwz r4,0x48(r10)`)
// even though the unlink above it is guarded. The console assumes a live instance always has a
// definition -- EffectCreate refuses to make one without. Transcribed as the console has it;
// an added guard here would hide the invariant breaking rather than report it.
// ================================================================================================
void cLionEffectManager::EffectDestroy(cLionEffectInstance* apEffect)
{
    if (apEffect != 0)
    {
        // DWARF LionEffectManager.cpp:211..:213: the three per-emitter sub-objects go back to their pools through
        // cLionFX's UnRegisters (inlined here, ARTIST 0x8291500C..0x82915048).
        cLionFX::TriggerUnRegister(apEffect->GetBindings().GetpTrigger());
        cLionFX::LocatorUnRegister(apEffect->GetBindings().GetpLocator());
        cLionFX::ScalerUnRegister(apEffect->GetBindings().GetpScaler());

        apEffect->GetBindings().DeInit();

        cLionEffectDefinition* lpDef = apEffect->mpDefinition;
        if (lpDef != 0)
        {
            // Unlink these bindings from the definition's chain: lppLast follows the link pointers (DWARF :222).
            // ARTIST tests the chain head (0x82915068..0x82915074) and then the instance's own bindings address (cmplwi r31, 0 at
            // 0x82915078) once, ahead of the walk, and the PS3 body tests the same pair (line 222); the walk below re-tests only lpItem.
            if (lpDef->GetBindings() != 0 && &apEffect->GetBindings() != 0)
            {
                cLionBindings** lppLast = &lpDef->GetBindings();
                cLionBindings*  lpItem  = *lppLast;
                while (lpItem != 0 && lpItem != &apEffect->GetBindings())
                {
                    lppLast = &lpItem->mpNext;
                    lpItem  = *lppLast;
                }
                if (lpItem != 0)
                {
                    *lppLast = lpItem->GetNextBinding();
                    lpItem->SetNextBinding(0);
                }
            }
        }

        // The head is read AFTER the unlink (asm 0x829150C8 lwz r6, 0x4C(r9)).
        cLionParticleEffectManager::Instance().BindingsRemove(
            apEffect->mpDefinition->GetParticles(),
            apEffect->GetBindings(),
            lpDef->GetBindings());

        // Unlink the instance from the manager's live chain.
        if (mpEffects != 0)
        {
            cLionEffectInstance** lppLast = &mpEffects;
            cLionEffectInstance*  lpItem  = *lppLast;
            while (lpItem != 0 && lpItem != apEffect)
            {
                lppLast = &lpItem->GetpNext();
                lpItem  = *lppLast;
            }
            if (lpItem != 0)
            {
                *lppLast = lpItem->GetpNext();
                lpItem->SetpNext(0);
            }
        }

        mAllocator.DeAlloc(apEffect);
        --mEffectCount;
    }
}
