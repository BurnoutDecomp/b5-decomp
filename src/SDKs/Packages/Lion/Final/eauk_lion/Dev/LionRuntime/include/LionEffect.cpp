#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleEffect.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h"

// DecFIGS LionEffect.cpp:156. The header owns one nested effect and one
// name array. ARTIST 0x829129CC..0x82912AF8 packs only these header fields.
void cLionEffectDefinition::Delocate(u32 auEndianTwiddleFlag)
{
    if (this == 0)
        return;

    GetParticles()->Delocate(auEndianTwiddleFlag);
    mpParticles.Delocate(this);
    mVersion = KU_VERSION;
    mpBindings = 0;
    mpNext = 0;

    if (auEndianTwiddleFlag)
    {
        u32 luVersion;
        {
            u8* lpBY = reinterpret_cast<u8*>(&mVersion);
            luVersion = (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        {
            u8* lpBY = reinterpret_cast<u8*>(mpParticles.RawAddress());
            mpParticles.SetRaw((((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3]);
        }
        // ARTIST 0x82912A6C..0x82912A98 loads the key bytes before the
        // final version and key stores.
        u32 luKey;
        {
            u8* lpBY = reinterpret_cast<u8*>(&m_key);
            luKey = (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
        }
        mVersion = luVersion;
        m_key = luKey;
        for (u32 lnNameLoop = 0; lnNameLoop < KU_MAX_NAME_LENGTH; ++lnNameLoop)
        {
            u8* lpBY = reinterpret_cast<u8*>(&m_name[lnNameLoop]);
            *reinterpret_cast<u16*>(lpBY) = (static_cast<u16>(lpBY[0]) << 8) | lpBY[1];
        }
    }
}

// These three owner methods are inlined at ARTIST 0x82914468..0x829144E0.
void cLionEffectDefinition::GetSerialiseSize(cLionSerialiser& arSerialiser) const
{
    arSerialiser.DataSizeUpdate(sizeof(cLionEffectDefinition));
    GetParticles()->GetSerialiseSize(arSerialiser);
}

cLionEffectDefinition* cLionEffectDefinition::Serialise(cLionSerialiser& arSerialiser) const
{
    cLionEffectDefinition* lpDef = reinterpret_cast<cLionEffectDefinition*>(
        arSerialiser.DataStore(this, sizeof(cLionEffectDefinition)));
    lpDef->mVersion = KU_VERSION;
    lpDef->mpParticles = GetParticles()->Serialise(arSerialiser);
    return lpDef;
}

void cLionEffectDefinition::Remap(cLionSerialiser& arSerialiser)
{
    if (mpParticles)
        GetParticles()->Remap(arSerialiser);
}
