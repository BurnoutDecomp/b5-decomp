// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.cpp
//
// cParticleDescriptor runtime. Reconstructed store-for-store from the X360 ARTIST asm:
//   cParticleDescriptor::GetRequiredBucketType @ 0x82908660
//   cParticleDescriptor::Relocate              @ 0x8290F488   (2026-09-03)
//   cParticleDescriptor::Delocate              @ 0x8290CE50   (2026-09-03)
//   cParticleDescriptor::GetDurationMax        @ 0x82909698   (2026-09-03)
//   cParticleDescriptor::GetSerialiseSize      @ 0x8290D100   (2026-09-03)
//   cParticleDescriptor::Serialise             @ 0x8290F640   (2026-09-03)
//
// The five added here are what cLionParticleEffect's own Relocate/Delocate/Build/
// GetDurationMax/GetSerialiseSize/Serialise call once per descriptor in the chain --
// they were declared and called but never defined, so LionParticleEffect.cpp could not
// link and therefore could not be mounted.
// ============================================================================

#include "ParticleDescriptor.h"
#include "LionCommon.h"

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleWaveForm.h"

#include "types.hpp"

// Out-of-line body for cParticleDescriptor::GetRequiredBucketType.
//
// Reconstructed store-for-store from the X360 ARTIST asm at 0x82908660:
//   - If mFlags bit 0x10 is clear, no bucket is needed -> return 0 (the function
//     returns r3=0 immediately).
//   - Otherwise switch on mRenderMode (0..9): cases {0,3,4,9} -> bucket type 1, every
//     other case (the jump-table default) -> bucket type 2.
//   - Finally, if mFlags bit 0x20 is also set, force bucket type 2 regardless.
//
// The render-mode block evaluates first, then the 0x20 override; that ordering matches
// the asm (the switch picks 1 or 2, then a second `rlwinm` test bumps the result to 2).

cParticleDescriptor::BucketType cParticleDescriptor::GetRequiredBucketType() const
{
    BucketType result = E_BUCKET_NONE;

    if ((mFlags & E_FLAG_NEEDS_BUCKET) != 0)
    {
        switch (mShape)
        {
            case 0:
            case 3:
            case 4:
            case 9:
                result = E_BUCKET_LIGHT;
                break;
            default:
                result = E_BUCKET_HEAVY;
                break;
        }

        if ((mFlags & E_FLAG_FORCE_HEAVY) != 0)
            return E_BUCKET_HEAVY;
    }

    return result;
}

// ----------------------------------------------------------------------------
// cParticleDescriptor::Relocate  @ 0x8290F488
//
// Inverse of Delocate's pointer->offset conversion, run on load (cLionFX::BinLoad ->
// cLionParticleEffect::Relocate -> here, once per descriptor in the chain). Every owned
// pointer is stored in the file as a byte offset from the record that owns it, so each
// one is re-based against its own base:
//   * this descriptor's eight own pointers (asm words 16,17,19,14,20,22,23,21);
//   * then, for each behaviour in the chain, that behaviour's five wave-form pointers
//     and its mpNext -- INLINED here in the X360 build (the asm walks i[178]..i[183]
//     itself rather than calling cParticleBehaviour::Relocate), so the chain is walked
//     through each node's freshly re-based mpNext;
//   * then the temp behaviour and the material through their own Relocate;
//   * then every child descriptor recursively, each of which has its mpParent set to
//     this descriptor (the asm's `*(j + 88) = v1`, which overwrites the file's value).
// Finally mpBehaviour is seeded to the chain head (`v1[18] = v1[16]`).
// ----------------------------------------------------------------------------
void cParticleDescriptor::Relocate()
{
    if (this == 0)
        return;

    // The eight owned links, in the asm's order: `if (v) v = LionRelocate(v, this)`, DWARF's
    // LionRelocate<T, cParticleDescriptor> (LionCommon.h:27; PS3 0xD1FF90 guards each call the
    // same way in cParticleBehaviour::Relocate).
    if (mpBehaviours)
        mpBehaviours = LionRelocate(mpBehaviours, this);       // asm word 16
    if (mpBehaviourTemp)
        mpBehaviourTemp = LionRelocate(mpBehaviourTemp, this);    // asm word 17
    if (mpMaterial)
        mpMaterial = LionRelocate(mpMaterial, this);         // asm word 19
    if (mpName)
        mpName = LionRelocate(mpName, this);             // asm word 14
    if (mpDef)
        mpDef = LionRelocate(mpDef, this);              // asm word 20
    if (mpParent)
        mpParent = LionRelocate(mpParent, this);           // asm word 22
    if (mpChild)
        mpChild = LionRelocate(mpChild, this);            // asm word 23
    if (mpNext)
        mpNext = LionRelocate(mpNext, this);             // asm word 21

    // The behaviour chain, re-based in place. The X360 INLINES cParticleBehaviour::
    // Relocate here (the asm loop over i[178]..i[183]); reproduced as the same six
    // re-bases so the walk follows each node's freshly re-based mpNext, as the asm does.
    for (cParticleBehaviour* lpBeh = mpBehaviours; lpBeh != 0;
         lpBeh = lpBeh->mpNext)
    {
        if (lpBeh->mpWaveFormX)
            lpBeh->mpWaveFormX = LionRelocate(lpBeh->mpWaveFormX, lpBeh);
        if (lpBeh->mpWaveFormY)
            lpBeh->mpWaveFormY = LionRelocate(lpBeh->mpWaveFormY, lpBeh);
        if (lpBeh->mpWaveFormZ)
            lpBeh->mpWaveFormZ = LionRelocate(lpBeh->mpWaveFormZ, lpBeh);
        if (lpBeh->mpWaveFormAlpha)
            lpBeh->mpWaveFormAlpha = LionRelocate(lpBeh->mpWaveFormAlpha, lpBeh);
        if (lpBeh->mpWaveFormRGB)
            lpBeh->mpWaveFormRGB = LionRelocate(lpBeh->mpWaveFormRGB, lpBeh);
        if (lpBeh->mpNext)
            lpBeh->mpNext = LionRelocate(lpBeh->mpNext, lpBeh);
    }

    if (mpBehaviourTemp)
        mpBehaviourTemp->Relocate();
    if (mpMaterial)
        mpMaterial->Relocate();

    for (cParticleDescriptor* lpChild = mpChild; lpChild != 0;
         lpChild = lpChild->mpNext)
    {
        lpChild->Relocate();
        lpChild->mpParent = this;
    }

    mpBehaviour = mpBehaviours;
}

// ----------------------------------------------------------------------------
// cParticleDescriptor::Delocate  @ 0x8290CE50
//
// The save-side inverse: delocate the owned graph, convert this record's eight owned
// pointers to base-relative offsets, and -- when the endian-twiddle flag is set --
// byte-swap the descriptor's own member image through the Lion descriptor token table
// (off_82F36A34) and then the eight pointer words by hand.
//
// The asm reads each behaviour's mpNext BEFORE delocating that behaviour, because
// cParticleBehaviour::Delocate rewrites the link it would otherwise follow; the child
// walk does the same.
//
// Which words the token table does NOT cover, and are therefore twiddled here:
// mBehaviourCount (+60), mpBehaviours (+64), mpBehaviourTemp (+68), mpMaterial (+76),
// mpDef (+80), mpParent (+88), mpChild (+92), mpNext (+84). mpName (+56) IS in the
// table (a POINTER token) and mpBehaviour (+72) is never twiddled at all -- Relocate
// re-seeds it from mpBehaviours.
// ----------------------------------------------------------------------------
void cParticleDescriptor::Delocate(u32 aEndianTwiddleFlag)
{
    if (this == 0)
        return;

    cParticleBehaviour* lpBeh = mpBehaviours;
    while (lpBeh != 0)
    {
        cParticleBehaviour* lpBehNext = lpBeh->mpNext;
        lpBeh->Delocate(aEndianTwiddleFlag);
        lpBeh = lpBehNext;
    }

    if (mpBehaviourTemp)
        mpBehaviourTemp->Delocate(aEndianTwiddleFlag);
    if (mpMaterial)
        mpMaterial->Delocate(aEndianTwiddleFlag);

    cParticleDescriptor* lpChild = mpChild;
    while (lpChild != 0)
    {
        cParticleDescriptor* lpChildNext = lpChild->mpNext;
        lpChild->Delocate(aEndianTwiddleFlag);
        lpChild = lpChildNext;
    }

    // Pointer -> base-relative offset, in the asm's order.
    if (mpBehaviours != 0)   // 0x8290CE50
        mpBehaviours = reinterpret_cast<cParticleBehaviour*>(reinterpret_cast<u32>(mpBehaviours) - reinterpret_cast<u32>(this));
    if (mpBehaviourTemp != 0)   // 0x8290CE50
        mpBehaviourTemp = reinterpret_cast<cParticleBehaviour*>(reinterpret_cast<u32>(mpBehaviourTemp) - reinterpret_cast<u32>(this));
    if (mpMaterial != 0)   // 0x8290CE50
        mpMaterial = reinterpret_cast<cParticleMaterial*>(reinterpret_cast<u32>(mpMaterial) - reinterpret_cast<u32>(this));
    if (mpName != 0)   // 0x8290CE50
        mpName = reinterpret_cast<char*>(reinterpret_cast<u32>(mpName) - reinterpret_cast<u32>(this));
    if (mpDef != 0)   // 0x8290CE50
        mpDef = reinterpret_cast<cLionEffectDefinition*>(reinterpret_cast<u32>(mpDef) - reinterpret_cast<u32>(this));
    if (mpParent != 0)   // 0x8290CE50
        mpParent = reinterpret_cast<cParticleDescriptor*>(reinterpret_cast<u32>(mpParent) - reinterpret_cast<u32>(this));
    if (mpChild != 0)   // 0x8290CE50
        mpChild = reinterpret_cast<cParticleDescriptor*>(reinterpret_cast<u32>(mpChild) - reinterpret_cast<u32>(this));
    if (mpNext != 0)   // 0x8290CE50
        mpNext = reinterpret_cast<cParticleDescriptor*>(reinterpret_cast<u32>(mpNext) - reinterpret_cast<u32>(this));

    if (aEndianTwiddleFlag != 0)
    {
        gLionParticleParserDesTokenTable.EndianTwiddle(this);
        // DecFIGS ParticleDescriptor.cpp:696..703 -- eight U8* lpBY scopes, each packing one word
        // high byte first (ARTIST 0x8290CE50, as the sibling cParticleBehaviour::Delocate).
        {
            u8* lpBY = reinterpret_cast<u8*>(&mBehaviourCount);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpBehaviours);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpBehaviourTemp);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpMaterial);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpDef);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpParent);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpChild);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(&mpNext);   // 0x8290CE50
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
    }
}

// ----------------------------------------------------------------------------
// cParticleDescriptor::GetDurationMax  @ 0x82909698
//
// How long an emitter built from this descriptor can live, in seconds:
//     mPauseTime + mPauseTimeVariance + mEmitterLifeBase + mEmitterLifeVariance
//   + max over the behaviour chain of (mLifeBase + mLifeVariance)
// plus, when a child descriptor exists, that child's own duration (or the child's value
// alone when the child reports the "never ends" sentinel). A descriptor whose
// mEmitterLifeInfiniteFlag is set returns -1.0 -- the sentinel
// BrnParticle::ParticleModule::StartLionEffect @0x82289F50 tests to give a playing
// effect the 1.0e10 "endless" expiry instead of a real one.
//
// The behaviour running max is the X360's `fsel(running - (life + variance), running,
// life + variance)`, i.e. max(), with the fsel's tie/NaN behaviour preserved.
//
// asm note: the infinite test is the LAST thing the function does, after the sum has
// been computed and after the child recursion -- so a descriptor that is BOTH infinite
// and has children still recurses. Reproduced in that order.
// ----------------------------------------------------------------------------
f32 cParticleDescriptor::GetDurationMax() const
{
    f32 lfBehaviourMax = 0.0f;
    for (const cParticleBehaviour* lpBeh = mpBehaviours; lpBeh != 0;
         lpBeh = lpBeh->mpNext)
    {
        const f32 lfLife = lpBeh->mLifeBase + lpBeh->mLifeVariance;
        lfBehaviourMax = (lfBehaviourMax - lfLife) >= 0.0f ? lfBehaviourMax : lfLife;
    }

    f32 lfDuration = mPauseTime + lfBehaviourMax;
    lfDuration += mPauseTimeVariance;
    lfDuration += mEmitterLifeBase;
    lfDuration += mEmitterLifeVariance;

    if (mpChild)
    {
        const f32 lfChild = mpChild->GetDurationMax();
        if (lfChild < 0.0f)
            lfDuration = lfChild;
        else
            lfDuration = lfChild + lfDuration;
    }

    if (mEmitterLifeInfiniteFlag != 0)
        return -1.0f;

    return lfDuration;
}

// ----------------------------------------------------------------------------
// cParticleDescriptor::GetSerialiseSize  @ 0x8290D100
//
// Account for this descriptor in the serialiser: 96 bytes of data (its own record --
// the same 96 Serialise's DataStore copies, so 96 IS sizeof the console record), the
// NUL-terminated name in the string area, then every behaviour in the chain, the temp
// behaviour, the material and every child descriptor.
//
// The X360 INLINES cParticleBehaviour::GetSerialiseSize for the chain (adding 1216 for
// the node plus 64 per present wave-form) and CALLS it for the temp behaviour. The
// committed out-of-line body is that same arithmetic, so both go through it here.
// ----------------------------------------------------------------------------
void cParticleDescriptor::GetSerialiseSize(cLionSerialiser& aSer) const
{
    if (this != 0)
    {
        aSer.DataSizeUpdate(sizeof(cParticleDescriptor));
        aSer.StringSizeUpdate(mpName);

        const cParticleBehaviour* lpBeh = mpBehaviours;
        while (lpBeh != 0)
        {
            lpBeh->GetSerialiseSize(aSer);
            lpBeh = lpBeh->mpNext;
        }

        if (mpBehaviourTemp)
            mpBehaviourTemp->GetSerialiseSize(aSer);
        if (mpMaterial)
            mpMaterial->GetSerialiseSize(aSer);

        const cParticleDescriptor* lpChild = mpChild;
        while (lpChild != 0)
        {
            lpChild->GetSerialiseSize(aSer);
            lpChild = lpChild->mpNext;
        }
    }
}

// ----------------------------------------------------------------------------
// cParticleDescriptor::Serialise  @ 0x8290F640
//
// Emit the 96-byte descriptor record into the serialiser's data area, then serialise
// the owned graph and relink the COPIES through the copy's own pointers: the behaviour
// chain through the copy's mpBehaviours and each copied behaviour's mpNext, the child
// chain through the copy's mpChild and each copied child's mpNext, and the temp
// behaviour / material through their single slots. The name is interned into the string
// area last, and the copy's mpBehaviour is seeded from the copy's mpBehaviours.
// Returns the copy, or null for a null descriptor.
// ----------------------------------------------------------------------------
cParticleDescriptor* cParticleDescriptor::Serialise(cLionSerialiser& aSer) const
{
    cParticleDescriptor* lpCopy = 0;
    if (this != 0)
    {
        lpCopy =
            reinterpret_cast<cParticleDescriptor*>(aSer.DataStore(this, 96));

        cParticleBehaviour** lppLast = &lpCopy->mpBehaviours;
        for (const cParticleBehaviour* lpBeh = mpBehaviours; lpBeh != 0;
             lpBeh = lpBeh->mpNext)
        {
            cParticleBehaviour* lpBehCopy = lpBeh->Serialise(aSer);
            *lppLast = lpBehCopy;
            lppLast = &lpBehCopy->mpNext;
        }

        if (mpBehaviourTemp)
            lpCopy->mpBehaviourTemp = mpBehaviourTemp->Serialise(aSer);
        if (mpMaterial)
            lpCopy->mpMaterial = mpMaterial->Serialise(aSer);

        cParticleDescriptor** lppChildLast = &lpCopy->mpChild;
        for (const cParticleDescriptor* lpChild = mpChild; lpChild != 0;
             lpChild = lpChild->mpNext)
        {
            cParticleDescriptor* lpChildCopy = lpChild->Serialise(aSer);
            *lppChildLast = lpChildCopy;
            lppChildLast = &lpChildCopy->mpNext;
        }

        // The asm interns the name unconditionally -- StringStore itself takes the null case.
        lpCopy->mpName = aSer.StringStore(mpName);
        lpCopy->mpBehaviour = lpCopy->mpBehaviours;
    }
    return lpCopy;
}

// ----------------------------------------------------------------------------
// cParticleDescriptor::IsChildOf  @ 0x82909768
//
// Walk this descriptor's mpParent chain (console +0x58); return 1 the moment a link equals
// arOther, 0 when the chain runs out. Note the console starts at THIS descriptor's parent, so a
// descriptor is never a child of itself -- the loop reads `*(a1 + 88)` before any compare.
//
// Reconstructed 2026-09-03 (Lion install wave): cParticleEmitterManager::RegisterSubEmitter
// @0x82913668 and UnRegister(descriptor,...) @0x829146D0 both call it, and both are on the link
// as soon as the emitter manager is mounted.
// ----------------------------------------------------------------------------
u32 cParticleDescriptor::IsChildOf(const cParticleDescriptor& apParent) const
{
    // DWARF ParticleDescriptor.cpp:613 lists the one local lRes. ARTIST's body is the recursive form: its tail call
    // is the `b 0x82909768` at 0x8290978C, and being recursive it is never inlined (RegisterSubEmitter 0x829136B0
    // and UnRegister call it).
    u32 lRes = 0;
    if (mpParent != 0)
    {
        if (&apParent == mpParent)
        {
            lRes = 1;
        }
        else
        {
            lRes = mpParent->IsChildOf(apParent);
        }
    }
    return lRes;
}

// DecFIGS ParticleDescriptor.cpp:862. ARTIST 0x8290D268 resets the current
// behaviour, visits children, then remaps the parent, child and definition links.
void cParticleDescriptor::Remap(cLionSerialiser& arSerialiser)
{
    if (this != 0)
    {
        cParticleBehaviour* lpBeh = mpBehaviours;
        mpBehaviour = lpBeh;
        while (lpBeh != 0)
            lpBeh = lpBeh->mpNext;

        cParticleDescriptor* lpChild = mpChild;
        while (lpChild != 0)
        {
            lpChild->Remap(arSerialiser);
            lpChild = lpChild->GetNextDescriptor();
        }

        mpParent = static_cast<cParticleDescriptor*>(arSerialiser.GetRemap(mpParent));
        mpChild = static_cast<cParticleDescriptor*>(arSerialiser.GetRemap(mpChild));
        mpDef = static_cast<cLionEffectDefinition*>(arSerialiser.GetRemap(mpDef));
    }
}
