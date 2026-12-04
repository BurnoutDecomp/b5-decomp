#pragma once

// Attrib::Gen::worldemitter — generated AttribSys class (world sound-emitter attribute
// schema; instantiated by BrnSound::Logic::World::EmitterEffect::Attach). Reconstructed
// from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::worldemitter::worldemitter @ 0x8269C0B0
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as debrisparams/surfacelist. The X360 build inlines the generated accessor /
// `using Instance::…` API away, so the constructor is the only worldemitter function in
// the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"

namespace Attrib
{
namespace Gen
{
    class worldemitter : public Instance
    {
    public:
        explicit worldemitter(Collection* lpCollection = 0, void* lpOwner = 0);
        explicit worldemitter(const RefSpec& lrRefSpec, void* lpOwner = 0)
            : Instance(lrRefSpec, lpOwner) {}

        // DWARF worldemitter.h:118 `void ChangeWithDefault(const Attrib::RefSpec&)`: the attested base
        // Attrib::Instance::ChangeWithDefault (ARTIST 0x8280D258), re-published here.
        void ChangeWithDefault(const RefSpec& lrRefSpec)
        {
            Instance::ChangeWithDefault(lrRefSpec);
        }

        const char* EmitterName() const
        {
            const u32 luAddress =
                static_cast<const Layout*>(mpAttributeData)->muEmitterName;
            return reinterpret_cast<const char*>(static_cast<uintptr_t>(luAddress));
        }
        bool IsStream() const
        {
            return static_cast<const Layout*>(mpAttributeData)->mbIsStream;
        }
        bool AffectedByDoppler() const
        {
            return static_cast<const Layout*>(mpAttributeData)->mbAffectedByDoppler;
        }

    private:
        // The ARTIST generated data area keeps its console layout on PC: Text
        // is a four-byte resolved pointer slot followed by the two Bool fields.
        // Vault::Initialize resolves the slot into the low-4-GB resource arena;
        // widen only after reading it, just like the vehicleengine Text fields.
        // Reading a native pointer here consumes the Bool bytes as its high
        // word (for example 0x00000100xxxxxxxx when Doppler is enabled).
        struct Layout
        {
            u32 muEmitterName;
            bool mbIsStream;
            bool mbAffectedByDoppler;
            u8 mau8Padding[2];
        };
        CGS_STATIC_ASSERT((sizeof(Layout) == 8), "ARTIST worldemitter data layout");
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::worldemitter,
    // then give the instance a default data area (8 bytes) if it has none.
    inline worldemitter::worldemitter(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_WORLDEMITTER_CLASS = 0x475A643D99976E71ULL; // ARTIST 0x8269C0DC
        if (GetClass() != KU_WORLDEMITTER_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_WORLDEMITTER_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(sizeof(Layout));
    }
}
}
