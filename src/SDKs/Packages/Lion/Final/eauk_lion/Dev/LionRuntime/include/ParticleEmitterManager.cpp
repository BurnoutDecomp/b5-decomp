// ============================================================================
// ParticleEmitterManager.cpp -- cParticleEmitterManager runtime bodies.
//
// Vendor code (eauk_lion), reconstructed store-for-store from the X360 ARTIST asm:
//   0x82913470 cParticleEmitterManager::AppInit
//   0x82913590 cParticleEmitterManager::Register
//   0x82913668 cParticleEmitterManager::RegisterSubEmitter
//   0x82915700 cParticleEmitterManager::Update
// against the DecFIGS DWARF layout in ParticleEmitterManager.h. The manager threads its
// free/used lists through each emitter's next-pointer; the X360 build folds the emitter's
// SetActiveFlag / SetNext / GetNextEmitter / Init calls inline, and they are re-outlined
// here as the calls the original source made (per AGENTS "inlining reversal").
//
// UnRegister(cParticleEmitter*) (used by Update) is external to this TU -- declared in the
// manager header and linked from its own TU.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h"

// Register inspects the descriptor's first behaviour's flags, so it needs the full
// cParticleBehaviour layout (mFlags @ console +0x2C4). ParticleBehaviour.h supplies the
// single cVector home for this TU -- ParticleBucket.h (the other cVector definition) is
// deliberately NOT included, to avoid an ODR clash.
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"

namespace
{
// The X360 build tags the emitter-pool allocation with a (line, file, name) TagValuePair
// chain -- LINE(6)->FILE(5)->NAME(1), head = LINE, matching the sibling pool managers.
// The file hint is __FILE__ (ARTIST: "d:\p4\b5_main\burnout\main\code\sdks\packages\lion\final\eauk_lion\dev\lionruntime\include/ParticleEmitterManager.cpp",
// Lion_Unity's include form).
const char* const KPC_TAG_NAME_EMITTER = "Lion::Emitter::";
// The file hint of the allocation tag is __FILE__ in the original (Lion_Unity's include form, as for the bucket manager's).
#if defined(CGS_MATCH_ASSERT_LOCATIONS) && CGS_MATCH_ASSERT_LOCATIONS
const char* const KPC_EMITTER_ALLOCATION_FILE =
    "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\include/ParticleEmitterManager.cpp";
#else
const char* const KPC_EMITTER_ALLOCATION_FILE = __FILE__;
#endif

// Source line the X360 build stamps onto the emitter-array allocation (tag-6 value 0x2F).
const s32 KI_LINE_EMITTERS = 47;

// Register gates a used-list duplicate scan on cParticleBehaviour::mFlags bit 0x1000. The
// bit value is asm-attested (rlwinm r11,r11,0,19,19); the semantic name below is inferred
// (a "single live instance" behaviour). The scan's result is discarded in this release
// build (see Register), so only the bit test and its branch are load-bearing.
const u32 KU_BEHAVIOUR_FLAG_SINGLE_INSTANCE = 0x1000;

// The emitter's "active" flag word carries the active state in bit 0 (the X360 folds
// SetActiveFlag(1) to `mFlags |= 1`).
const u32 KU_EMITTER_ACTIVE = 1;
}  // namespace

// cParticleEmitterManager::AppInit @ 0x82913470 (DWARF ParticleEmitterManager.cpp:34, local i :36; PS3 0xD42FB4 lines :38..:56).
// Init is a call for every pooled emitter; the chain loop's bound is mEmitterCount - 1 (0x82913554, 0x82913578).
void cParticleEmitterManager::AppInit(EA::Allocator::ITaggedAllocator* apAllocator,
                                      u32 aEmitterCount)
{
    u32 i;

    mpAllocator   = apAllocator;
    mUsedCount    = 0;
    mpEmitters    = 0;
    mpUsed        = 0;
    mpFree        = 0;
    mEmitterCount = aEmitterCount;

    mpEmitters = static_cast<cParticleEmitter*>(mpAllocator->Alloc(
        aEmitterCount * sizeof(cParticleEmitter),
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_TAG_NAME_EMITTER)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_EMITTER_ALLOCATION_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, KI_LINE_EMITTERS)));
    mpFree = mpEmitters;
    mpUsed = 0;

    for (i = 0; i < mEmitterCount; ++i)
    {
        mpEmitters[i].Init(0);
    }

    for (i = 0; i < mEmitterCount - 1; ++i)
    {
        mpEmitters[i].SetNext(&mpEmitters[i + 1]);
    }
}

// cParticleEmitterManager::Register @ 0x82913590
cParticleEmitter* cParticleEmitterManager::Register(cParticleDescriptor* apDescriptor)
{
    // DWARF ParticleEmitterManager.cpp:150 lists the one local lpEmit. ARTIST tests GetBehaviours() and Material()
    // straight off the descriptor with signed compares (cmpwi 0x829135B8 / 0x829135C4) and returns a literal 0 when
    // the guards or the free list fail (li r3,0 at 0x829135A8 and 0x8291365C). PS3 (0xD42C28, lines :152..:188):
    // the flag test (:155) calls FindEmitter (:158), then lpEmit = mpFree (:162). The result of the call is kept in
    // lpEmit (a bare discarded call lets the XDK delete the scan, which ARTIST keeps at 0x829135E8..0x829135FC).
    // The empty free list clears lpEmit, which may hold FindEmitter's result, and the emitter is tested again.
    cParticleEmitter* lpEmit = 0;
    if (apDescriptor && apDescriptor->GetBehaviours() && apDescriptor->Material())
    {
        // Behaviour flag 0x1000 gates the used-list scan (FindEmitter, expanded by the XDK).
        if ((apDescriptor->GetBehaviours()->mFlags & KU_BEHAVIOUR_FLAG_SINGLE_INSTANCE) != 0)
        {
            lpEmit = FindEmitter(*apDescriptor);
        }

        // Pop the head of the free list (PS3 :162..:165); the pool may be exhausted.
        if (mpFree)
        {
            lpEmit = mpFree;
            mpFree = lpEmit->GetNextEmitter();   // read next BEFORE Init overwrites it
        }
        else
        {
            lpEmit = 0;                          // ARTIST 0x8291365C
        }

        if (lpEmit)
        {
            lpEmit->Init(apDescriptor);          // PS3 :175, ten lines behind the pop
            lpEmit->SetActiveFlag(KU_EMITTER_ACTIVE);

            // Push onto the head of the used list.
            lpEmit->SetNext(mpUsed);
            mpUsed = lpEmit;
            ++mUsedCount;
        }
    }
    return lpEmit;
}

// cParticleEmitterManager::FindEmitter (DWARF ParticleEmitterManager.cpp:123, local lpEmit :125; no ARTIST copy)
cParticleEmitter* cParticleEmitterManager::FindEmitter(const cParticleDescriptor& descriptor) const
{
    for (cParticleEmitter* lpEmit = mpUsed; lpEmit != 0; lpEmit = lpEmit->GetNextEmitter())
    {
        if (lpEmit->GetDescriptor() == &descriptor)
        {
            return lpEmit;
        }
    }
    return 0;
}

// cParticleEmitterManager::RegisterSubEmitter @ 0x82913668
cParticleEmitter* cParticleEmitterManager::RegisterSubEmitter(cParticleDescriptor* apDescriptor)
{
    // DWARF ParticleEmitterManager.cpp:220..:225: locals lpEmitter (:222), lpNext (:223), lpPrev (:224), lpEmit (:225); the
    // PS3 line sequence (0xD42B14) is: lpEmitter = mpUsed (:227); while (lpEmitter) { lpNext = next (:232); if
    // (apDescriptor->IsChildOf(*lpEmitter's descriptor)) break (:234); lpPrev = lpEmitter; lpEmitter = lpNext } then the
    // free-list pop (:236..:261). ARTIST's one-level expansion of IsChildOf (parent test, then the call on the parent,
    // 0x82913690..0x829136B8) is the XDK's own, as in UnRegister.
    cParticleEmitter* lpEmitter = mpUsed;
    cParticleEmitter* lpNext;
    cParticleEmitter* lpPrev = 0;
    cParticleEmitter* lpEmit = 0;
    while (lpEmitter != 0)
    {
        lpNext = lpEmitter->GetNextEmitter();
        if (apDescriptor->IsChildOf(*lpEmitter->GetDescriptor()))
        {
            // The pop (PS3 :236..:239) stands apart from the emitter's start (:248), as in Register.
            if (mpFree)
            {
                lpEmit = mpFree;
                mpFree = lpEmit->GetNextEmitter();   // read next BEFORE Init overwrites it
            }
            else
            {
                lpEmit = 0;
            }

            if (lpEmit)
            {
                lpEmit->Init(apDescriptor);
                lpEmit->SetActiveFlag(KU_EMITTER_ACTIVE);
                if (lpPrev != 0)
                {
                    lpEmit->SetNext(lpPrev->GetNextEmitter());
                    lpPrev->SetNext(lpEmit);
                }
                else
                {
                    lpEmit->SetNext(mpUsed);
                    mpUsed = lpEmit;
                }
                ++mUsedCount;
            }
            break;
        }
        lpPrev = lpEmitter;
        lpEmitter = lpNext;
    }
    return lpEmit;
}

// cParticleEmitterManager::Update @ 0x82915700
void cParticleEmitterManager::Update(const cTime& arTime)
{
    cParticleEmitter* lpEmit = mpUsed;
    while (lpEmit != 0)
    {
        // Cache the successor first: UnRegister recycles lpEmit and rewrites its next-ptr.
        cParticleEmitter* lpNext = lpEmit->GetNextEmitter();
        if (!lpEmit->Update(arTime))
        {
            UnRegister(lpEmit);
        }
        lpEmit = lpNext;
    }
}

// ================================================================================================
// cParticleEmitterManager::UnRegister(cParticleEmitter*)  @0x82913760
//
// AN EXPORT-SET HOLE -- IDA names it in cParticleEmitter::DeInit's and Update's xrefs but emits
// no 0x82913760.json, so it had no ledger row and no pseudocode. Disassembled out of the image
// (tools/re/ppcdis.py); 39 instructions:
//
//     if (!apEmitter) return;
//     r11 = mpUsed (0x18), r10 = &mpUsed
//     ...prev-link walk over mpNext (+0x204), unlinking apEmitter and zeroing its link...
//     cParticleEmitter::DeInit(apEmitter)          bl 0x82913330
//     apEmitter->mpNext = mpFree (0x14)            lwz r11,0x14(r30) ; stw r11,0x204(r31)
//     mpFree = apEmitter                           stw r31,0x14(r30)
//     --mUsedCount (0x04)                          lwz/addi -1/stw 4(r30)
//
// ⚠️ It does its list surgery BEFORE cParticleEmitter::DeInit (ParticleEmitter.cpp), so DeInit
// must never be a trap: one firing here would leave the pool half-modified.
//
// ⭐ THE UNLINK IS ATTEMPTED EVEN WHEN THE EMITTER IS NOT ON mpUsed, and the walk simply falls
// off the end (0x829137B8 branches past the surgery to the DeInit). So an emitter that is
// already off the list is still DeInit'd and still pushed onto mpFree -- which is what makes
// this safe to call from cParticleEmitterManager::Update's "returned 0" path and from
// UnRegister(descriptor,...) in the same frame.
// ================================================================================================
void cParticleEmitterManager::UnRegister(cParticleEmitter* apEmitter)
{
    if (apEmitter == 0)
        return;

    // Unlink from the used list (link field is mpNext, console +0x204). DWARF ParticleEmitterManager.cpp:385
    // lists the scope's lpItem / lppLast and two GetNextEmitter calls (the accessor returns the link by
    // reference); the unlink is attempted even when the emitter is not on the list.
    cParticleEmitter* lpItem;
    cParticleEmitter** lppLast;
    if (mpUsed != 0)
    {
        for (lppLast = &mpUsed; (lpItem = *lppLast) != 0; lppLast = &lpItem->GetNextEmitter())
        {
            if (lpItem == apEmitter)
            {
                break;
            }
        }
        if (lpItem)
        {
            *lppLast = lpItem->GetNextEmitter();
            lpItem->GetNextEmitter() = 0;
        }
    }

    apEmitter->DeInit();

    // Push onto the free list and drop the live count.
    apEmitter->SetNext(mpFree);
    mpFree = apEmitter;
    --mUsedCount;
}

// ================================================================================================
// cParticleEmitterManager::UnRegister(const cParticleDescriptor&, cLionBindings&, cLionBindings*)
//                                                                                    @0x829146D0
// (X360 exports it unnamed as sub_829146D0; the DWARF names it, ParticleEmitterManager.h:64.)
//
// Reached only from cLionParticleEffectManager::BindingsRemove, once per descriptor of the
// effect being destroyed. It walks the USED list and retires -- or RE-BINDS -- every emitter
// whose descriptor is, or descends from, arDescriptor.
//
// THE TWO ARMS ARE SELECTED BY THE DESCRIPTOR'S BEHAVIOUR FLAG 0x1000 (asm 0x829146EC:
// `lwz r11, 0x40(r30)` == arDescriptor.mpBehaviours, then `lwz r11, 0x2C4(r11)` ==
// cParticleBehaviour::mFlags, `rlwinm r11,r11,0,19,19` == bit 12). That is the same
// SINGLE-INSTANCE bit cParticleEmitterManager::Register tests at 0x82913590.
//
//   SINGLE-INSTANCE arm (flag set): match on the DESCRIPTOR alone, ignoring which binding set
//   the emitter belongs to -- because there is only supposed to be one emitter for it. When a
//   sibling binding chain exists (apBindBase non-null), the emitter is not destroyed but
//   HANDED OVER to that chain (0x82914764/68 -- the same two stores as cParticleEmitter::Bind),
//   unless the descriptor is flagged 0x8000 (E_FLAG_SKIP_AUTO_EMITTER), in which case it is
//   unregistered outright.
//
//   ORDINARY arm (flag clear): match on the BINDINGS first (`lwz r11,0x1FC(r31)` compared
//   against arBindings at 0x829147A0) and only then on the descriptor, and always unregister.
//
// ⭐ THE ANCESTRY TEST IS `emitterDescriptor.mpParent->IsChildOf(arDescriptor)`, NOT the other
// way round, and Hex-Rays hides it: it renders the call with no arguments at all. The asm is
// unambiguous -- r3 comes from `lwz r3, 0x58(r11)` (the EMITTER's descriptor's mpParent) and r4
// from the incoming descriptor. There are three ways to match, tested in order: the emitter's
// descriptor IS arDescriptor; its mpParent IS arDescriptor; its mpParent descends from
// arDescriptor. A null mpParent fails the whole test (0x829147B8).
//
// ⚠ THE SUCCESSOR IS CACHED BEFORE THE BODY, on both arms (`lwz r29, 0x204(r31)` at 0x82914710
// and 0x8291479C, i.e. before any call). It has to be: UnRegister(emitter) below zeroes the
// node's mpNext and pushes it onto the free list, so re-reading the link afterwards would walk
// the FREE list instead.
// ================================================================================================
// DWARF ParticleEmitterManager.cpp:310..:365 (UnRegister(const cParticleDescriptor& apDescriptor, const cLionBindings&
// apBindings, cLionBindings* apBindBase)): locals lpEmit (:314), lpNext (:315) and emitter_descriptor (:323); the one call
// in its list is GetDescriptor. The PS3 line sequence (0xD4354C) reads the single-instance flag once (:317) and runs
// two separate loops: the flagged arm (:319..:340) matches on the emitter's descriptor (`&apDescriptor ==
// &emitter_descriptor || emitter_descriptor.IsChildOf(apDescriptor)`, :325) and hands the emitter to the sibling chain
// (Bind, :335) unless the chain is absent, already holds it or the descriptor skips the auto emitter (UnRegister, :340);
// the other arm (:350..:365) tests the emitter's bindings first (:354), then the descriptor (:356).
// The PS3 name (0xD4354C, ...R13cLionBindingsPS3_) has apBindings without const.
void cParticleEmitterManager::UnRegister(const cParticleDescriptor& apDescriptor,
                                         cLionBindings& apBindings,
                                         cLionBindings* apBindBase)
{
    cParticleEmitter* lpEmit = mpUsed;
    cParticleEmitter* lpNext;

    if (apDescriptor.GetBehaviours()->mFlags & KU_BEHAVIOUR_FLAG_SINGLE_INSTANCE)
    {
        while (lpEmit != 0)
        {
            lpNext = lpEmit->GetNextEmitter();
            const cParticleDescriptor& emitter_descriptor = *lpEmit->GetDescriptor();
            if (&emitter_descriptor == &apDescriptor || emitter_descriptor.IsChildOf(apDescriptor))
            {
                // PS3 lines :327, :329 and :335 / :340: the flag has a test of its own; as one condition ARTIST's r27 and r28 swap (0x829146E4).
                if (apBindBase != 0 && lpEmit->mpBindings != apBindBase)
                {
                    if ((apDescriptor.mFlags & cParticleDescriptor::E_FLAG_SKIP_AUTO_EMITTER) == 0)
                    {
                        lpEmit->Bind(*apBindBase);
                    }
                    else
                    {
                        UnRegister(lpEmit);
                    }
                }
                else
                {
                    UnRegister(lpEmit);
                }
            }
            lpEmit = lpNext;
        }
    }
    else
    {
        while (lpEmit != 0)
        {
            lpNext = lpEmit->GetNextEmitter();
            if (lpEmit->mpBindings == &apBindings)
            {
                if (lpEmit->GetDescriptor() == &apDescriptor || lpEmit->GetDescriptor()->IsChildOf(apDescriptor))
                {
                    UnRegister(lpEmit);
                }
            }
            lpEmit = lpNext;
        }
    }
}

// DecFIGS 0xD211D4 supplies the emitter storage owner. ARTIST inlines this
// reset into cParticleSystem::AppDeInit at 0x82911E0C..0x82911E48.
void cParticleEmitterManager::AppDeInit()
{
    mpAllocator->Free(mpEmitters, 0);
    mpEmitters = 0;
    mpUsed = 0;
    mpFree = 0;
    mEmitterCount = 0;
}
