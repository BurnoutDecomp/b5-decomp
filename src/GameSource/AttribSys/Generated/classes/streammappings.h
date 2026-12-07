#pragma once

// Attrib::Gen::streammappings — generated AttribSys class (the "stream mappings"
// attribute schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::streammappings::streammappings @ 0x8269E518
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only streammappings function in the ledger — this is therefore a
// minimal, X360-faithful recon (class identity + ctor). Unlike some sibling Gen classes
// (e.g. surfacelist/languagestreamconfiguration), this ctor does NOT call
// DefaultDataArea() — the asm never touches mpAttributeData; every path returns r31 (==
// this) after only validating the class tag. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"      // Attrib::Attribute (the Num_ accessors read its length)

namespace Attrib
{
namespace Gen
{
    class streammappings : private Instance
    {
    public:
        explicit streammappings(Collection* lpCollection = 0, void* lpOwner = 0);
        explicit streammappings(const RefSpec& lrRefSpec, void* lpOwner = 0);

        // DWARF streammappings.h:136..:145 / :151..: the two parallel arrays SpeechEffect::GetSpeechMapping walks. The keys are the
        // full 64-bit attribute keys ARTIST stages at 0x8269E978 (LanguageStreamConfigurations) and 0x8269E9A8 (UserStringsHashed).
        unsigned int Num_LanguageStreamConfigurations() const;
        unsigned int Num_UserStringsHashed() const;
        const u32& UserStringsHashed(u32 luIndex) const;
        const RefSpec& LanguageStreamConfigurations(u32 luIndex) const;

        // MusicEffect::GetStreamFromVideoName's lookup (BrnMusicEffect.cpp): the first user string equal to the hash.
        bool Find(u32 auUserStringHash, RefSpec& arConfiguration) const
        {
            // ARTIST @0x8269E978-0x8269E990 and @0x8269E9A8-0x8269E9C0
            // construct the complete 64-bit Attrib keys with insrdi.  AttribSys hashes
            // the whole doubleword; retaining only the low word makes every lookup miss.
            static const u64 KU_LANGUAGE_STREAM_CONFIGURATIONS = 0xE9D833DF68C1540Dull;
            static const u64 KU_USER_STRINGS_HASHED = 0xE28BB454C32E1A1Dull;
            for (u32 luIndex = 0; luIndex < 1024; ++luIndex)
            {
                const u32* lpuUser = static_cast<const u32*>(
                    GetAttributePointer(KU_USER_STRINGS_HASHED, luIndex));
                if (!lpuUser)
                    return false;
                if (*lpuUser != auUserStringHash)
                    continue;
                const RefSpec* lpConfig = static_cast<const RefSpec*>(
                    GetAttributePointer(KU_LANGUAGE_STREAM_CONFIGURATIONS, luIndex));
                if (!lpConfig)
                    return false;
                arConfiguration = *lpConfig;
                return true;
            }
            return false;
        }
    };

    inline unsigned int streammappings::Num_LanguageStreamConfigurations() const
    {
        static const u64 KU_KEY = 0xE9D833DF68C1540Dull;
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    inline unsigned int streammappings::Num_UserStringsHashed() const
    {
        static const u64 KU_KEY = 0xE28BB454C32E1A1Dull;
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    // The same body Notify open-codes for a speechdata RefSpec array: GetAttributePointer, then the shared default element.
    inline const u32& streammappings::UserStringsHashed(u32 luIndex) const
    {
        static const u64 KU_KEY = 0xE28BB454C32E1A1Dull;
        streammappings* lpSelf = const_cast<streammappings*>(this);
        const u32* lpValue = static_cast<const u32*>(lpSelf->GetAttributePointer(KU_KEY, luIndex));
        if (!lpValue)
            lpValue = static_cast<const u32*>(DefaultDataArea(4u));
        return *lpValue;
    }

    inline const RefSpec& streammappings::LanguageStreamConfigurations(u32 luIndex) const
    {
        static const u64 KU_KEY = 0xE9D833DF68C1540Dull;
        streammappings* lpSelf = const_cast<streammappings*>(this);
        const RefSpec* lpSpec = static_cast<const RefSpec*>(lpSelf->GetAttributePointer(KU_KEY, luIndex));
        if (!lpSpec)
            lpSpec = static_cast<const RefSpec*>(DefaultDataArea(0x18u));
        return *lpSpec;
    }

    // Chain the Instance ctor, then assert the collection's class is
    // ClassName::streammappings (skipping the check when GetClass() == 0, i.e. an
    // instance with no attribute data yet). No DefaultDataArea call in this ctor.
    // The RefSpec form of the constructor does the same class check as the Collection form (ARTIST keeps both out of
    // line; the RefSpec one is an unnamed export that begins with the RefSpec Instance constructor, 0x8280A248).
    inline streammappings::streammappings(const RefSpec& lrRefSpec, void* lpOwner)
        : Instance(lrRefSpec, lpOwner)
    {
        static const u64 KU_CLASS = 0xC7818D7FD414F1F9ULL;
        if (GetClass() != KU_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS, GetCollection());
    }

    inline streammappings::streammappings(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_STREAMMAPPINGS_CLASS = 0xC7818D7FD414F1F9ULL; // ARTIST 0x8269E544
        if (GetClass() != KU_STREAMMAPPINGS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_STREAMMAPPINGS_CLASS, GetCollection());
    }
}
}
