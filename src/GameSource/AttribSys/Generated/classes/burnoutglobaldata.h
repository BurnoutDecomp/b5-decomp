#pragma once

// Attrib::Gen::burnoutglobaldata — generated AttribSys class (the top-level game-global
// sound/gameplay attribute table: shift patterns, reverb settings, passby bins, stream
// mappings, HUD messages, world emitter list, etc). Reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU carries the ctor plus three indexed element-getter
// accessors that reach directly into the instance layout block (mpAttributeData):
//   burnoutglobaldata::burnoutglobaldata @ 0x82695938  (ctor)
//   burnoutglobaldata::mPassbyBins       @ 0x826820B8  (GetLength @+0x288, data @+0x290)
//   burnoutglobaldata::ReverbSettings    @ 0x82682120  (GetLength @+0x178, element base 24*(i+16))
//   burnoutglobaldata::ShiftPatterns     @ 0x82682188  (GetLength @+0,     data @+8)
//
// Each accessor is the generated bounds-checked array-attribute idiom: query the array
// length via Attrib::Private::GetLength() at a per-attribute byte offset into the
// instance's layout block (mpAttributeData, +4 in Attrib::Instance), and return either
// the requested element (24-byte stride) or the shared 24-byte DefaultDataArea fallback
// when the index is out of range. Field layout of the 24-byte element is NOT attested —
// only its stride. Derives from Attrib::Instance (same generated-ctor pattern as
// surfacelist/propscrashbinlist).
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"

namespace Attrib
{
namespace Gen
{
    class burnoutglobaldata : private Instance
    {
    public:
        // DWARF burnoutglobaldata.h:22 (Collection, owner), ARTIST 0x827DC9C0 (SoundLogicModule's member).
        explicit burnoutglobaldata(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF burnoutglobaldata.h:26 `burnoutglobaldata(Attribute::Key, owner)`: resolves the class's
        // collection by key (ARTIST 0x82695938, called by EaTraxHelper::GetNumSongs / GetSongRefSpec with
        // mGlobalDataKey).
        burnoutglobaldata(u64 luKey, void* lpOwner);

        // Bounds-checked accessors over generated array attributes. Each returns a
        // pointer to element luIndex (24-byte stride) within the instance's layout
        // block, or the shared 24-byte default block when luIndex is out of range.
        const RefSpec& mPassbyBins(u32 luIndex) const;     // @0x826820B8 (DWARF burnoutglobaldata.h:671)
        const RefSpec& ReverbSettings(u32 luIndex) const;  // @0x82682120
        const RefSpec& ShiftPatterns(u32 luIndex) const;   // @0x82682188 (DWARF burnoutglobaldata.h:824)

        // The EA Trax song list REFSPEC at +0x548 in this instance's data area, in the
        // same shape as StreamMappings()/SpeechData() above. X360-attested by
        // MusicEffect::UpdateParams @0x826FE5C8 -- 0x826FEB90..0x826FEBA8:
        //     lwzx r11, r15, 0x1350C   ; mBurnoutGlobalData.mpAttributeData
        //     addi r4,  r11, 0x548     ; -> Attrib::Gen::songlist::songlist(this, r4, 0)
        // ⚠️ The console's generated ctors take a REFSPEC, not a Collection: their
        // Attrib::Instance base ctor is sub_8280A248 @0x8280A248, whose first act is
        // `Attrib::RefSpec::GetCollection(a2)`. Reading +0x548 as a Collection* (this
        // accessor's first shape) walked garbage and access-violated inside
        // Instance::GetClass. The generated accessor itself is inlined away on the
        // console, so only the offset and the RefSpec shape are recovered.
        const RefSpec& SongList() const
        {
            return *reinterpret_cast<const RefSpec*>(
                static_cast<const u8*>(GetLayoutPointer()) + 0x548u);
        }

        // Named access to the three RefSpecs used by the global audio objects.
        // The offsets are the generated _LayoutStruct positions from DecFIGS and
        // the ARTIST call sites (Presentation +0x4d8, StreamMappings +0x458,
        // SpeechData +0x470).
        const RefSpec& mPresentationActions() const;     // DWARF burnoutglobaldata.h:172
        const RefSpec& StreamSettings() const;
        const RefSpec& StreamMappings() const;
        const RefSpec& SpeechData() const;
        const RefSpec& WorldEmitterList() const;
        const RefSpec& InAirCrashBin() const;
        const RefSpec& GlobalEngineData() const;
        const RefSpec& HudMessages() const;
        u64 CollisionCrashBinListKey() const;
        u64 PropsCrashBinListKey() const;
        u64 PropToMaterialMappingsKey() const;
        const RefSpec& SampleTags(u32 luIndex) const;

        // BurnoutGlobalData.bin's one collection for this class, read directly from that
        // vault's CollectionLoadData export. Published here because the EA-Trax helper
        // needs the same value: the X360 hands this key to BrnSound::Module::Io::
        // EaTraxHelper::mGlobalDataKey (.data @0x82FFB820) from the sound logic module,
        // and every EaTraxHelper accessor asserts on it.
        static const u64 KU_COLLECTION_KEY = 0x34690FE28DBD2FEFull;

        // The sound module is constructed before BurnoutGlobalData.bin is
        // registered. Rebind the generated instance after the AttribSys load
        // completion callback, matching SoundLogicModule::ResourcesAreReady.
        bool ResolveLoadedCollection();
    };

    // The class key as ARTIST builds it (0x827DC9DC.. `lis 0x52e5 / ori 0x1383 / lis 0x3fa / ori 0xc7f3 /
    // rldimi 32`, and the same words at 0x82695938's FindCollection call).
    // Collection constructor, ARTIST 0x827DC9C0: chain the Instance ctor, assert the collection's class is
    // burnoutglobaldata, then give the instance a default data area (0x5C0 bytes) if it has none.
    inline burnoutglobaldata::burnoutglobaldata(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_BURNOUTGLOBALDATA_CLASS_KEY = 0x03FAC7F352E51383ull;
        if (GetClass() != KU_BURNOUTGLOBALDATA_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_BURNOUTGLOBALDATA_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x5C0u);
    }

    // Key constructor, ARTIST 0x82695938: FindCollection(class, luKey) feeds the Instance ctor (no class
    // assert: the class is the one just looked up), then the same default data area.
    inline burnoutglobaldata::burnoutglobaldata(u64 luKey, void* lpOwner)
        : Instance(FindCollection(0x03FAC7F352E51383ull, luKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x5C0u);
    }

    // X360 @0x826820B8: mPassbyBins array accessor.
    //   r30 = mpAttributeData (lwz r30,4(r3)); length = GetLength(mpAttributeData+0x288);
    //   if luIndex >= length -> DefaultDataArea(0x18); else mpAttributeData + 0x290 + 24*luIndex.
    // (slwi r11,idx,1; add r11,idx,r11 => idx*3; slwi r11,r11,3 => idx*24.)
    inline const RefSpec& burnoutglobaldata::mPassbyBins(u32 luIndex) const
    {
        u8* lpData = static_cast<u8*>(mpAttributeData);
        if (luIndex < reinterpret_cast<const Private*>(lpData + 0x288)->GetLength())
            return *reinterpret_cast<const RefSpec*>(lpData + 0x290 + luIndex * 0x18u);
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    // X360 @0x82682120: ReverbSettings. length = GetLength(mpAttributeData+0x178);
    //   element = mpAttributeData + 24*(luIndex+16)  [addi r11,idx,0x10 before the *24].
    inline const RefSpec& burnoutglobaldata::ReverbSettings(u32 luIndex) const
    {
        u8* lpData = static_cast<u8*>(mpAttributeData);
        if (luIndex < reinterpret_cast<const Private*>(lpData + 0x178)->GetLength())
            return *reinterpret_cast<const RefSpec*>(lpData + (luIndex + 16u) * 0x18u);
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    // X360 @0x82682188: ShiftPatterns. length = GetLength(mpAttributeData);
    //   element = mpAttributeData + 24*luIndex + 8.
    inline const RefSpec& burnoutglobaldata::ShiftPatterns(u32 luIndex) const
    {
        u8* lpData = static_cast<u8*>(mpAttributeData);
        if (luIndex < reinterpret_cast<const Private*>(lpData)->GetLength())
            return *reinterpret_cast<const RefSpec*>(lpData + luIndex * 0x18u + 8);
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(0x18u));
    }

    // DWARF burnoutglobaldata.h:264 `RefSpec mPresentationActions` (the _LayoutStruct member after
    // StreamSettings / StreamMappings / SpeechData, +0x4D0). PresentationEffect::Attach @ ARTIST
    // 0x8269E2F8 loads only its collection key (`ld r4, 0x4d8(r11)`, the RefSpec's second qword) and
    // hands it to presentationactionlist::ChangeWithDefault(Key), which supplies the class key itself.
    inline const RefSpec& burnoutglobaldata::mPresentationActions() const
    {
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x4D0u);
    }

    inline const RefSpec& burnoutglobaldata::StreamSettings() const
    {
        // StreamingEffect::Attach @ ARTIST 0x826EE8D0 (an IDA export hole; read
        // from the image with ppcdis) hands Attrib::Instance::ChangeWithDefault
        // the address <BurnoutGlobalData layout> + 0x440:
        //     lwz  r11, 0x28(r31)        ; mpLogicModule
        //     lwzx r11, r11, 0x1350C     ; mBurnoutGlobalData.mpAttributeData
        //     addi r4,  r11, 0x440       ; -> ChangeWithDefault(&mStreamSettings, r4)
        // The DecFIGS _LayoutStruct order is `RefSpec StreamSettings; RefSpec
        // StreamMappings;` -- one 0x18 stride before StreamMappings (+0x458).
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x440u);
    }

    inline const RefSpec& burnoutglobaldata::StreamMappings() const
    {
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x458u);
    }

    inline const RefSpec& burnoutglobaldata::SpeechData() const
    {
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x470u);
    }

    inline const RefSpec& burnoutglobaldata::WorldEmitterList() const
    {
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x488u);
    }

    inline const RefSpec& burnoutglobaldata::InAirCrashBin() const
    {
        // InAirEffect::Attach @ ARTIST 0x826F46F8 reads the RefSpec at the
        // BurnoutGlobalData layout's fixed +0x4E8 slot.
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x4E8u);
    }

    inline const RefSpec& burnoutglobaldata::GlobalEngineData() const
    {
        // Brn3DEffectControl::Prepare @ ARTIST 0x82696870 reads this RefSpec.
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x518u);
    }

    inline const RefSpec& burnoutglobaldata::HudMessages() const
    {
        // HUDEffect::Attach @ ARTIST 0x8269C3C8 hands
        // Attrib::Instance::ChangeWithDefault the address
        // <BurnoutGlobalData layout> + 1280 (0x500) -- the mHudMessages RefSpec,
        // which sits one 0x18 stride after mInAirCrashBin (0x4E8) and one before
        // mGlobalEngineData (0x518) in the DWARF _LayoutStruct order.
        return *reinterpret_cast<const RefSpec*>(
            static_cast<const u8*>(mpAttributeData) + 0x500u);
    }

    inline u64 burnoutglobaldata::CollisionCrashBinListKey() const
    {
        // CollisionStateManager::Prepare @ ARTIST 0x826F8B78 loads the
        // collection key from the global layout's +0x538 slot.
        return *reinterpret_cast<const u64*>(
            static_cast<const u8*>(mpAttributeData) + 0x538u);
    }

    inline u64 burnoutglobaldata::PropsCrashBinListKey() const
    {
        // Same call stages the props-crash list key from +0x4C0.
        return *reinterpret_cast<const u64*>(
            static_cast<const u8*>(mpAttributeData) + 0x4C0u);
    }

    inline u64 burnoutglobaldata::PropToMaterialMappingsKey() const
    {
        // Same call stages the prop-material mapping key from +0x4A8.
        return *reinterpret_cast<const u64*>(
            static_cast<const u8*>(mpAttributeData) + 0x4A8u);
    }

    inline const RefSpec& burnoutglobaldata::SampleTags(u32 luIndex) const
    {
        // SoundLogicModule::GetSampleTags @ ARTIST 0x82683900: five RefSpecs,
        // variable-array header at +0xF8 and first 24-byte entry at +0x100.
        // The index assert (leSampleTags < SampleTagCount) is SoundLogicModule::GetSampleTags's: ARTIST fires it
        // once in that function (0x82683900, source line 2263 of BrnSoundLogicModule.cpp), not inside the accessor.
        const u8* lpData = static_cast<const u8*>(mpAttributeData);
        // ARTIST 0x82683954..0x82683978: the in-range arm falls through (`bge` to the default arm), the array's usual
        // generated shape: index < length -> element, otherwise the default data area.
        if (luIndex < reinterpret_cast<const Private*>(lpData + 0x0F8u)->GetLength())
            return *reinterpret_cast<const RefSpec*>(lpData + 0x100u + luIndex * sizeof(RefSpec)); // serialized AttribSys array
        return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
    }

    inline bool burnoutglobaldata::ResolveLoadedCollection()
    {
        static const u64 KU_BURNOUTGLOBALDATA_CLASS_KEY =
            0x03FAC7F352E51383ull;
        // BurnoutGlobalData.bin contains one collection for this class.  The
        // X360 constructor receives this key through r4 (the runtime
        // mGlobalDataKey); it is not the zero/default collection.  The value is
        // read directly from that vault's CollectionLoadData export.
        Collection* lpCollection =
            FindCollection(KU_BURNOUTGLOBALDATA_CLASS_KEY, KU_COLLECTION_KEY);
        Change(lpCollection);
        return lpCollection != 0;
    }
}
}
