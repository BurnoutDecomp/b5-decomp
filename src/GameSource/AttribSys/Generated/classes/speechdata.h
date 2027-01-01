#pragma once

// Attrib::Gen::speechdata — generated AttribSys class (per-car speech-effect voiceover
// set: license-upgrade / road-rage / stunt-run intro banks + online voiceovers; consumed
// by BrnSound::Logic::SpeechEffect). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::speechdata::speechdata                    @ 0x8269CAE0  (ctor)
//   Attrib::Gen::speechdata::Num_LicenseUpgradeVoiceOvers  @ 0x82686DE0
//   Attrib::Gen::speechdata::Num_RoadRageIntros            @ 0x82686EA0
//   Attrib::Gen::speechdata::Num_StuntRunIntros            @ 0x82686F50
//   Attrib::Gen::speechdata::Num_StuntRunIntrosShort       @ 0x82686FA8
//   Attrib::Gen::speechdata::OnlineVoiceOvers              @ 0x82686E38
//
// The Num_* accessors read the length of an Attribute cursor. OnlineVoiceOvers
// indexes the private array layout directly using its stored length.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)

namespace Attrib
{
namespace Gen
{
    class speechdata : private Instance
    {
    public:
        // DWARF speechdata.h:174..:182, the class's layout: 0x188 bytes, as the constructors' default data area.
        // SpeechEffect::Notify takes the single RefSpecs' addresses at 0x826E7EA0..0x826E7F40 and 0x826E7D40.
        struct _LayoutStruct
        {
            Private _Array_OnlineVoiceOvers;    // +0x000
            RefSpec OnlineVoiceOvers[10];       // +0x008
            RefSpec LoseStuntRun;               // +0x0F8
            RefSpec LoseRoadRage;               // +0x110
            RefSpec LoseRace;                   // +0x128
            RefSpec LoseMarkedMan;              // +0x140
            RefSpec LoseBurningRoute;           // +0x158
            RefSpec AtomikaFreeburn;            // +0x170
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x188), "speechdata layout 0x188 bytes");

        explicit speechdata(Collection* lpCollection = 0, void* lpOwner = 0);
        explicit speechdata(const RefSpec& lrRefSpec, void* lpOwner = 0);

        // DWARF speechdata.h:35 `void ChangeWithDefault(const Attrib::RefSpec &)`: the attested base
        // Attrib::Instance::ChangeWithDefault (ARTIST 0x8280D258), re-published here as crashbin.h does.
        void ChangeWithDefault(const RefSpec& lrRefSpec)
        {
            Instance::ChangeWithDefault(lrRefSpec);
        }

        bool IsValid() const { return Instance::IsValid(); }

        // speechdata.h:81; FirstTimeTips is a RefSpec array keyed by 0x564FC966.
        // The caller wraps the selected RefSpec as a languagestreamconfiguration.
        const RefSpec& FirstTimeTips(u32 luIndex) const;

        // DWARF: each is `unsigned int … () const` — the entry count of the named array.
        unsigned int Num_LicenseUpgradeVoiceOvers() const;  // @0x82686DE0
        unsigned int Num_RoadRageIntros() const;            // @0x82686EA0
        unsigned int Num_StuntRunIntros() const;            // @0x82686F50
        unsigned int Num_StuntRunIntrosShort() const;       // @0x82686FA8

        // Indexed accessor into the "OnlineVoiceOvers" array (24-byte-stride opaque
        // element; field layout not attested). @0x82686E38.
        const RefSpec& OnlineVoiceOvers(u32 luIndex) const;
        // DWARF speechdata.h:270: the array is the class's first private one, its length the header's.
        unsigned int Num_OnlineVoiceOvers() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->_Array_OnlineVoiceOvers.GetLength(); }

        // ---- SOUND-C 2026-09-15: the rest of the schema SpeechEffect::Notify reads ----
        // Every key below is the FULL 64-bit attribute key, read off the
        // `ori r4,rN,<lo>` / `insrdi r4,rN,32,0` pair at the named Notify call site.
        unsigned int Num_RoadRageIntrosShort() const;       // @0x82686EF8 (Notify 0x826E86F4)

        // RefSpec arrays (24-byte elements; GetAttributePointer + DefaultDataArea(0x18)
        // fallback, exactly as Notify does it).
        const RefSpec& LicenseUpgradeVoiceOvers(u32 luIndex) const;  // Notify @0x826E8098
        const RefSpec& RoadRageIntros(u32 luIndex) const;            // Notify @0x826E8730
        const RefSpec& RoadRageIntrosShort(u32 luIndex) const;       // Notify @0x826E8798
        const RefSpec& StuntRunIntros(u32 luIndex) const;            // Notify @0x826E887C
        const RefSpec& StuntRunIntrosShort(u32 luIndex) const;       // Notify @0x826E8814

        // DWARF :75, :98, :105, :112, :119, :126: single RefSpec attributes of the layout.
        const RefSpec& AtomikaFreeburn() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AtomikaFreeburn; }
        const RefSpec& LoseBurningRoute() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoseBurningRoute; }
        const RefSpec& LoseMarkedMan() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoseMarkedMan; }
        const RefSpec& LoseRace() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoseRace; }
        const RefSpec& LoseRoadRage() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoseRoadRage; }
        const RefSpec& LoseStuntRun() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoseStuntRun; }
    };

    // X360 ctor @0x8269CAE0: chain the Instance ctor, assert the collection's class is
    // ClassName::speechdata (skip when unset/0), then give the instance a default data
    // area (0x188 bytes) if it has none.
    // The RefSpec form of the constructor does the same class check and default data area as the Collection form (ARTIST keeps both out of
    // line; the RefSpec one is an unnamed export that begins with the RefSpec Instance constructor, 0x8280A248).
    inline speechdata::speechdata(const RefSpec& lrRefSpec, void* lpOwner)
        : Instance(lrRefSpec, lpOwner)
    {
        static const u64 KU_CLASS = 0x10C9EA23F83A0A68ULL;
        if (GetClass() != KU_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x188u);
    }

    inline speechdata::speechdata(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_SPEECHDATA_CLASS = 0x10C9EA23F83A0A68ULL; // ARTIST 0x8269CB0C
        if (GetClass() != KU_SPEECHDATA_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SPEECHDATA_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x188u);
    }

    inline const RefSpec& speechdata::FirstTimeTips(u32 luIndex) const
    {
        static const u64 KU_FIRST_TIME_TIPS_KEY = 0x9DFB2D73564FC966ull;
        speechdata* lpSelf = const_cast<speechdata*>(this);
        const void* lpTip = lpSelf->GetAttributePointer(KU_FIRST_TIME_TIPS_KEY, luIndex);
        if (lpTip)
            return *static_cast<const RefSpec*>(lpTip);
        return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    inline unsigned int speechdata::Num_LicenseUpgradeVoiceOvers() const
    {
        // ⭐ KEY WIDTH PAID 2026-09-15 (SOUND-C): the full 64-bit key is staged by the
        // `ori r4,rN,<lo>` + `insrdi r4,rN,32,0` pair at SpeechEffect::Notify's own call
        // sites (see the per-key address below). The old low-word-only key MISSED.
        static const u64 KU_KEY = 0xDC7D75833216CDCCull; // Attrib::Hash::speechdata::LicenseUpgradeVoiceOvers
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    inline unsigned int speechdata::Num_RoadRageIntros() const
    {
        // ⭐ KEY WIDTH PAID 2026-09-15 (SOUND-C): the full 64-bit key is staged by the
        // `ori r4,rN,<lo>` + `insrdi r4,rN,32,0` pair at SpeechEffect::Notify's own call
        // sites (see the per-key address below). The old low-word-only key MISSED.
        static const u64 KU_KEY = 0x214BFB693E25C262ull; // Attrib::Hash::speechdata::RoadRageIntros
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    inline unsigned int speechdata::Num_StuntRunIntros() const
    {
        // ⭐ KEY WIDTH PAID 2026-09-15 (SOUND-C): the full 64-bit key is staged by the
        // `ori r4,rN,<lo>` + `insrdi r4,rN,32,0` pair at SpeechEffect::Notify's own call
        // sites (see the per-key address below). The old low-word-only key MISSED.
        static const u64 KU_KEY = 0x0858BBD8BC65B3FBull; // Attrib::Hash::speechdata::StuntRunIntros
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    inline unsigned int speechdata::Num_StuntRunIntrosShort() const
    {
        // ⭐ KEY WIDTH PAID 2026-09-15 (SOUND-C): the full 64-bit key is staged by the
        // `ori r4,rN,<lo>` + `insrdi r4,rN,32,0` pair at SpeechEffect::Notify's own call
        // sites (see the per-key address below). The old low-word-only key MISSED.
        static const u64 KU_KEY = 0x5C56AC73FE958E6Bull; // Attrib::Hash::speechdata::StuntRunIntrosShort
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    // DWARF speechdata.h:133, ARTIST 0x82686E38.
    inline const RefSpec& speechdata::OnlineVoiceOvers(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_OnlineVoiceOvers.GetLength())
            return lp->OnlineVoiceOvers[luIndex];
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
    }

    // ---- SOUND-C bodies ----------------------------------------------------------
    inline unsigned int speechdata::Num_RoadRageIntrosShort() const
    {
        static const u64 KU_KEY = 0x91D3F2CAF1C8CEBCull; // Notify @0x826E86F4/0x826E8704
        return static_cast<unsigned int>(Get(KU_KEY).GetLength());
    }

    // The shared RefSpec-array body Notify open-codes at every one of these call sites:
    //   lpSpec = GetAttributePointer(key, index);  if (!lpSpec) lpSpec = DefaultDataArea(0x18);
    inline const RefSpec& speechdata::LicenseUpgradeVoiceOvers(u32 luIndex) const
    {
        static const u64 KU_KEY = 0xDC7D75833216CDCCull;
        speechdata* lpSelf = const_cast<speechdata*>(this);
        const void* lpSpec = lpSelf->GetAttributePointer(KU_KEY, luIndex);
        if (lpSpec)
            return *static_cast<const RefSpec*>(lpSpec);
        return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    inline const RefSpec& speechdata::RoadRageIntros(u32 luIndex) const
    {
        static const u64 KU_KEY = 0x214BFB693E25C262ull;
        speechdata* lpSelf = const_cast<speechdata*>(this);
        const void* lpSpec = lpSelf->GetAttributePointer(KU_KEY, luIndex);
        if (lpSpec)
            return *static_cast<const RefSpec*>(lpSpec);
        return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    inline const RefSpec& speechdata::RoadRageIntrosShort(u32 luIndex) const
    {
        static const u64 KU_KEY = 0x91D3F2CAF1C8CEBCull;
        speechdata* lpSelf = const_cast<speechdata*>(this);
        const void* lpSpec = lpSelf->GetAttributePointer(KU_KEY, luIndex);
        if (lpSpec)
            return *static_cast<const RefSpec*>(lpSpec);
        return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    inline const RefSpec& speechdata::StuntRunIntros(u32 luIndex) const
    {
        static const u64 KU_KEY = 0x0858BBD8BC65B3FBull;
        speechdata* lpSelf = const_cast<speechdata*>(this);
        const void* lpSpec = lpSelf->GetAttributePointer(KU_KEY, luIndex);
        if (lpSpec)
            return *static_cast<const RefSpec*>(lpSpec);
        return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    inline const RefSpec& speechdata::StuntRunIntrosShort(u32 luIndex) const
    {
        static const u64 KU_KEY = 0x5C56AC73FE958E6Bull;
        speechdata* lpSelf = const_cast<speechdata*>(this);
        const void* lpSpec = lpSelf->GetAttributePointer(KU_KEY, luIndex);
        if (lpSpec)
            return *static_cast<const RefSpec*>(lpSpec);
        return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }
}
}
