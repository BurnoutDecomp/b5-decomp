// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.cpp
//
// cParticleMaterial runtime: the build/serialise/relocate path for one Lion
// (eauk_lion) particle material. Sibling to ParticleBehaviour.cpp and the committed
// Lion homes LionSerialiser.* / LionTokeniser.* it calls into by name.
//
// Reconstructed store-for-store from the X360 asm for:
//   cParticleMaterial::Build               @ 0x8290E500
//   cParticleMaterial::Delocate            @ 0x82909A70
//   cParticleMaterial::GetSerialiseSize    @ 0x82909C78
//   cParticleMaterial::Relocate            @ 0x8290E660
//   cParticleMaterial::Serialise           @ 0x8290E720
//   cParticleMaterial::SetNormalMapHandle  @ 0x82909DE0
//   cParticleMaterial::SetTextureMapHandle @ 0x82909DD8
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionCommon.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h"
#include "GameSource/Effects/Particles/LionParticleRender.h"

#include <cstring>

// ----------------------------------------------------------------------------
//   gpLionParticleRender -- the Lion particle-render singleton (X360 dword_83121D60).
//     HOMED 2026-09-03 in LionFX.cpp, whose cLionFX::Init takes the iParticleRender*
//     that writes it. ⚠ Init is NOT reconstructed, so the pointer is still NULL at
//     runtime and cParticleMaterial::Build's TextureRegister call does not fire -- the
//     console guards that call with the same null test, so the shape here is faithful;
//     what is missing is the writer, and LionFX.cpp says so out loud.
//   gLionParticleParserMatTokenTable (X360 off_82F36A3C) -- the cParticleMaterial
//     member token table. HOMED 2026-09-03 in LionParticleParser.cpp, transcribed from
//     the X360 .rdata, under the name the DecFIGS DWARF gives it. It used to be an
//     `extern` under an INVENTED name with no definition anywhere in the tree, so this
//     TU could never link.
// ----------------------------------------------------------------------------
extern BrnParticle::LionParticleRender* gpLionParticleRender;          // dword_83121D60

// ----------------------------------------------------------------------------
// cParticleMaterial::Build  @ 0x8290E500
//
// Finalises a material after load: counts how many of the animated-texture option
// bits are set into mNumMeshes; if a normal-map name is present and is not the
// sentinel "(NULL)" string it promotes the shader to the normal variant (else it
// drops the name); registers the base texture with the Lion particle renderer; and
// derives mFrameCount = mYFrames * mXFrames (clamped to >= 1). Lastly it clears the
// stand-alone bit 0x2 of mFlags when bit 0x1 is not also set.
// ----------------------------------------------------------------------------
void cParticleMaterial::Build()
{
    const U32 luFlags = mFlags;

    mNumMeshes = 0;
    if ((luFlags & eFLAG_DO_MESH0) != 0)
        mNumMeshes = 1;
    if ((luFlags & eFLAG_DO_MESH1) != 0)
        ++mNumMeshes;
    if ((luFlags & eFLAG_DO_MESH2) != 0)
        ++mNumMeshes;
    if ((luFlags & eFLAG_DO_MESH3) != 0)
        ++mNumMeshes;
    if ((luFlags & eFLAG_DO_MESH4) != 0)
        ++mNumMeshes;

    if (mpNormalMapName)
    {
        if (::strcmp(mpNormalMapName, "(NULL)") != 0)
            mShader = eSHADER_LION_NORM;   // stb 1, +0x42
        else
            mpNormalMapName = 0;
    }

    if (mpTextureName)
    {
        if (gpLionParticleRender != 0)
        {
            // ARTIST 0x8290E604 calls the concrete renderer directly.
            gpLionParticleRender->BrnParticle::LionParticleRender::TextureRegister(this, mpTextureName);
        }
    }

    mFrameCount = static_cast<S32>(mYFrames) * static_cast<S32>(mXFrames);
    if (mFrameCount == 0)
        mFrameCount = 1;

    const U32 luFlags2 = mFlags;
    if ((luFlags2 & eFLAG_INTERFRAMEBLEND) != 0 && (luFlags2 & eFLAG_MULTIFRAME) == 0)
        mFlags = luFlags2 & ~static_cast<U32>(eFLAG_INTERFRAMEBLEND);
}

// ----------------------------------------------------------------------------
// cParticleMaterial::Delocate  @ 0x82909A70
//
// Prepares the material for serialisation to a (possibly different-endian) target.
// The four owned string pointers (texture / mesh / layer-group / normal-map names)
// are converted from absolute pointers to base-relative byte offsets; when the
// endian-twiddle flag is set the material's own member image is byte-swapped through
// the Lion material token table (off_82F36A3C); each of the five mesh-name pointer
// words is then converted ptr->offset and (when twiddling) byte-reversed in place.
// ----------------------------------------------------------------------------
void cParticleMaterial::Delocate(U32 aEndianTwiddleFlag)
{
    if (this == 0)   // ARTIST 0x82909A88: an absent material has no storage to delocate.
        return;

    if (mpTextureName != 0)   // 0x82909A70
        mpTextureName = reinterpret_cast<char*>(reinterpret_cast<u32>(mpTextureName) - reinterpret_cast<u32>(this));
    if (mpMeshName != 0)   // 0x82909A70
        mpMeshName = reinterpret_cast<char*>(reinterpret_cast<u32>(mpMeshName) - reinterpret_cast<u32>(this));
    if (mpLayerGroupName != 0)   // 0x82909A70
        mpLayerGroupName = reinterpret_cast<char*>(reinterpret_cast<u32>(mpLayerGroupName) - reinterpret_cast<u32>(this));
    if (mpNormalMapName != 0)   // 0x82909A70
        mpNormalMapName = reinterpret_cast<char*>(reinterpret_cast<u32>(mpNormalMapName) - reinterpret_cast<u32>(this));

    if (aEndianTwiddleFlag)
        gLionParticleParserMatTokenTable.EndianTwiddle(this);

    for (u32 luIndex = 0; luIndex < 5; ++luIndex)
    {
        if (mpMeshNames[luIndex] != 0)   // 0x82909A70
            mpMeshNames[luIndex] = reinterpret_cast<char*>(reinterpret_cast<u32>(mpMeshNames[luIndex]) - reinterpret_cast<u32>(this));

        if (aEndianTwiddleFlag)
        {
            // Big->little byte reversal of the now-offset pointer word in place.
            u8* lpBY = reinterpret_cast<u8*>(&mpMeshNames[luIndex]);   // 0x82909A70
            *reinterpret_cast<u32*>(lpBY) =
                (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
    }
}

// ----------------------------------------------------------------------------
// cParticleMaterial::GetSerialiseSize  @ 0x82909C78
//
// Adds this material's serialised size to the serialiser's running totals: a fixed
// 176 (0xB0) bytes for the material record in the data area, plus strlen+1 for each
// present owned string (texture / mesh / layer-group / normal-map names and the five
// mesh-name variants) in the string area.
// ----------------------------------------------------------------------------
void cParticleMaterial::GetSerialiseSize(cLionSerialiser& aSer) const
{
    if (this == 0)   // ARTIST 0x82909C78: an absent material contributes no bytes.
        return;

    aSer.mDataSize += 176;

    if (mpTextureName)
        aSer.mStringSize = aSer.mStringSize + static_cast<u32>(::strlen(mpTextureName)) + 1;
    if (mpMeshName)
        aSer.mStringSize = aSer.mStringSize + static_cast<u32>(::strlen(mpMeshName)) + 1;
    if (mpLayerGroupName)
        aSer.mStringSize = aSer.mStringSize + static_cast<u32>(::strlen(mpLayerGroupName)) + 1;
    if (mpNormalMapName)
        aSer.mStringSize = aSer.mStringSize + static_cast<u32>(::strlen(mpNormalMapName)) + 1;

    for (u32 luIndex = 0; luIndex < 5; ++luIndex)
    {
        if (mpMeshNames[luIndex])
            aSer.mStringSize = aSer.mStringSize + static_cast<u32>(::strlen(mpMeshNames[luIndex])) + 1;
    }
}

// ----------------------------------------------------------------------------
// cParticleMaterial::Relocate  @ 0x8290E660
//
// Inverse of the pointer->offset conversion in Delocate: re-bases each present owned
// string offset back into an absolute pointer relative to `this`.
// ----------------------------------------------------------------------------
void cParticleMaterial::Relocate()
{
    if (this == 0)   // ARTIST 0x8290E660: an absent material needs no relocation.
        return;

    // asm words 4, 7, 8, 6 then 24..28 -- each a 32-bit slot re-based against `this`.
    if (mpTextureName)
        mpTextureName = LionRelocate(mpTextureName, this);
    if (mpMeshName)
        mpMeshName = LionRelocate(mpMeshName, this);
    if (mpLayerGroupName)
        mpLayerGroupName = LionRelocate(mpLayerGroupName, this);
    if (mpNormalMapName)
        mpNormalMapName = LionRelocate(mpNormalMapName, this);

    for (u32 luIndex = 0; luIndex < 5; ++luIndex)
        if (mpMeshNames[luIndex])
            mpMeshNames[luIndex] = LionRelocate(mpMeshNames[luIndex], this);
}

// ----------------------------------------------------------------------------
// cParticleMaterial::Serialise  @ 0x8290E720
//
// Copies the material record (164 bytes / 0xA4) into the serialiser's data area via
// DataStore, then interns each present owned string through StringStore and stores
// the relocated string pointer back into the just-written copy. Returns the copy, or
// null if this is null. (The 176-byte figure in GetSerialiseSize is reserve slack;
// DataStore copies the 0xA4 record proper.)
// ----------------------------------------------------------------------------
cParticleMaterial* cParticleMaterial::Serialise(cLionSerialiser& aSer) const
{
    // DWARF (ParticleMaterial.cpp dump): locals lpMat and i only. ARTIST 0x8290E73C clears r3 (the result) before
    // the null test of `this`, then fills the copy through the same pointer.
    cParticleMaterial* lpMat = 0;
    if (this != 0)
    {
        // DataStore returns the serialiser's untyped copy of the 0xA4-byte record (ARTIST 0x8290E754, li r5,0xa4);
        // DWARF types lpMat as cParticleMaterial*, so the copy's address is read back as the record.
        lpMat = reinterpret_cast<cParticleMaterial*>(aSer.DataStore(this, 164));

        lpMat->mpTextureName = aSer.StringStore(mpTextureName);
        lpMat->mpMeshName = aSer.StringStore(mpMeshName);
        lpMat->mpLayerGroupName = aSer.StringStore(mpLayerGroupName);
        lpMat->mpNormalMapName = aSer.StringStore(mpNormalMapName);

        for (u32 i = 0; i < 5; ++i)
            lpMat->mpMeshNames[i] = aSer.StringStore(mpMeshNames[i]);
    }

    return lpMat;
}

// ----------------------------------------------------------------------------
// cParticleMaterial::SetNormalMapHandle  @ 0x82909DE0
//   store the resolved normal-map resource handle (+0x14).
// ----------------------------------------------------------------------------
void cParticleMaterial::SetNormalMapHandle(U32 auHandle)
{
    mNormalMapHandle = auHandle;
}

// ----------------------------------------------------------------------------
// cParticleMaterial::SetTextureMapHandle  @ 0x82909DD8
//   store the resolved texture-map resource handle (+0x0C).
// ----------------------------------------------------------------------------
void cParticleMaterial::SetTextureMapHandle(U32 auHandle)
{
    mTextureHandle = auHandle;
}
