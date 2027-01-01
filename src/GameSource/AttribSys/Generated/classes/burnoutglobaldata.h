#pragma once

// Attrib::Gen::burnoutglobaldata — generated AttribSys class (the top-level game-global
// sound/gameplay attribute table: shift patterns, reverb settings, passby bins, stream
// mappings, HUD messages, world emitter list, etc). Reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU carries the ctor plus three indexed element-getter
// accessors over the instance layout block (_LayoutStruct):
//   burnoutglobaldata::burnoutglobaldata @ 0x82695938  (ctor)
//   burnoutglobaldata::mPassbyBins       @ 0x826820B8  (GetLength @+0x288, data @+0x290)
//   burnoutglobaldata::ReverbSettings    @ 0x82682120  (GetLength @+0x178, element base 24*(i+16))
//   burnoutglobaldata::ShiftPatterns     @ 0x82682188  (GetLength @+0,     data @+8)
//
// Each array accessor is the generated bounds-checked idiom: the array's Private header gives the
// length; in range the element (a RefSpec, 24 bytes), else the shared default data area.
// Derives from Attrib::Instance (same generated-ctor pattern as surfacelist/propscrashbinlist).
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameSource/AttribSys/Enums/eReverbTypes.h"
#include "GameSource/AttribSys/Enums/eSampleTags.h"
#include "GameSource/AttribSys/Enums/eShiftTypes.h"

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

        // DWARF burnoutglobaldata.h:288..:322, the class's layout. The offsets are ARTIST's: the arrays' headers and
        // elements at 0x82682188 / 0x82683954 / 0x82682120 / 0x826820B8, the single RefSpecs at the Attach / Prepare
        // functions named at their accessors, 0x5C0 bytes in all (the constructors' DefaultDataArea).
        struct _LayoutStruct
        {
            Private _Array_ShiftPatterns;                               // +0x000
            RefSpec ShiftPatterns[10];                                  // +0x008
            Private _Array_SampleTags;                                  // +0x0F8
            RefSpec SampleTags[5];                                      // +0x100
            Private _Array_ReverbSettings;                              // +0x178
            RefSpec ReverbSettings[11];                                 // +0x180
            Private _Array_mPassbyBins;                                 // +0x288
            RefSpec mPassbyBins[18];                                    // +0x290
            RefSpec StreamSettings;                                     // +0x440
            RefSpec StreamMappings;                                     // +0x458
            RefSpec SpeechData;                                         // +0x470
            RefSpec mWorldEmitterList;                                  // +0x488
            RefSpec mPropToMaterialMappings;                            // +0x4A0
            RefSpec mPropsCollisionBinList;                             // +0x4B8
            RefSpec mPresentationActions;                               // +0x4D0
            RefSpec mInAirCrashBin;                                     // +0x4E8
            RefSpec mHudMessages;                                       // +0x500
            RefSpec mGlobalEngineData;                                  // +0x518
            RefSpec mCollisionBinList;                                  // +0x530
            RefSpec EaTrax;                                             // +0x548
            Private _Array_mNicotineProject;                            // +0x560
            s64     mNicotineProject[5];                                // +0x568
            AttribSys::Enums::eShiftTypes::eShiftTypes   ShiftTypes;    // +0x590
            AttribSys::Enums::eSampleTags::eSampleTags   SampleTagsEnum; // +0x594
            AttribSys::Enums::eReverbTypes::eReverbTypes ReverbTypes;   // +0x598
            s32     PassbyEnum;                                         // +0x59C (DWARF: ePassbyTypes, which this tree defines in BrnPassbyStateManager.h)
            u32     OrientationEnum;                                    // +0x5A0
            s32     NumShiftPatterns;                                   // +0x5A4
            s32     mNumPassbyBins;                                     // +0x5A8
            u32     MaterialTypeEnum;                                   // +0x5AC
            u32     ImpactTimeEnum;                                     // +0x5B0
            u32     GameModes;                                          // +0x5B4
            u32     FatalFlagEnum;                                      // +0x5B8
            u32     CameraTypes;                                        // +0x5BC
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x5C0), "burnoutglobaldata layout 0x5C0 bytes");

        // DWARF :86. The song list (MusicEffect::UpdateParams 0x826FEB90..0x826FEBA8, `addi r4, data, 0x548`).
        const RefSpec& EaTrax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EaTrax; }
        // DWARF :121. CollisionStateManager::Prepare 0x826F8B78 loads its collection key (+0x538).
        const RefSpec& mCollisionBinList() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mCollisionBinList; }
        // DWARF :128. Brn3DEffectControl::Prepare 0x82696870.
        const RefSpec& mGlobalEngineData() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mGlobalEngineData; }
        // DWARF :135. HUDEffect::Attach 0x8269C3C8.
        const RefSpec& mHudMessages() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mHudMessages; }
        // DWARF :142. InAirEffect::Attach 0x826F46F8.
        const RefSpec& mInAirCrashBin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mInAirCrashBin; }
        // DWARF :164. ARTIST 0x826820B8.
        const RefSpec& mPassbyBins(u32 luIndex) const;
        // DWARF :172. PresentationEffect::Attach 0x8269E2F8 loads its collection key (+0x4D8).
        const RefSpec& mPresentationActions() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mPresentationActions; }
        // DWARF :179. CollisionStateManager::Prepare: the key at +0x4C0.
        const RefSpec& mPropsCollisionBinList() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mPropsCollisionBinList; }
        // DWARF :186. CollisionStateManager::Prepare: the key at +0x4A8.
        const RefSpec& mPropToMaterialMappings() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mPropToMaterialMappings; }
        // DWARF :193. EmitterEffect::Attach 0x826F5740.
        const RefSpec& mWorldEmitterList() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mWorldEmitterList; }
        // DWARF :221. ARTIST 0x82682120.
        const RefSpec& ReverbSettings(u32 luIndex) const;
        // DWARF :236. Expanded in SoundLogicModule::GetSampleTags 0x82683900, which asserts the index itself.
        const RefSpec& SampleTags(u32 luIndex) const;
        // DWARF :251. ARTIST 0x82682188.
        const RefSpec& ShiftPatterns(u32 luIndex) const;
        // DWARF :266. SpeechEffect reads it at +0x470.
        const RefSpec& SpeechData() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SpeechData; }
        // DWARF :273. SpeechEffect reads it at +0x458.
        const RefSpec& StreamMappings() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->StreamMappings; }
        // DWARF :280. StreamingEffect::Attach 0x826EE8D0, `addi r4, data, 0x440`.
        const RefSpec& StreamSettings() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->StreamSettings; }

        // BurnoutGlobalData.bin's one collection for this class, read directly from that
        // vault's CollectionLoadData export. Published here because the EA-Trax helper
        // needs the same value: the X360 hands this key to BrnSound::Module::Io::
        // EaTraxHelper::mGlobalDataKey (.data @0x82FFB820) from the sound logic module,
        // and every EaTraxHelper accessor asserts on it.
        static const u64 KU_COLLECTION_KEY = 0x34690FE28DBD2FEFull;

        // DWARF burnoutglobaldata.h:40 ChangeWithDefault(Attribute::Key): rebinds the instance to the collection of that
        // key, or to the class's default one (ARTIST 0x82697930..0x82697958, inlined in SoundLogicModule::ResourcesAreReady).
        void ChangeWithDefault(u64 luCollectionKey);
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

    // DWARF burnoutglobaldata.h:671, ARTIST 0x826820B8.
    inline const RefSpec& burnoutglobaldata::mPassbyBins(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_mPassbyBins.GetLength())
            return lp->mPassbyBins[luIndex];
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
    }

    // DWARF burnoutglobaldata.h:221, ARTIST 0x82682120.
    inline const RefSpec& burnoutglobaldata::ReverbSettings(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_ReverbSettings.GetLength())
            return lp->ReverbSettings[luIndex];
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
    }

    // DWARF burnoutglobaldata.h:236, ARTIST 0x82683954..0x82683978: the in-range arm falls through.
    inline const RefSpec& burnoutglobaldata::SampleTags(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_SampleTags.GetLength())
            return lp->SampleTags[luIndex];
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
    }

    // DWARF burnoutglobaldata.h:824, ARTIST 0x82682188.
    inline const RefSpec& burnoutglobaldata::ShiftPatterns(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_ShiftPatterns.GetLength())
            return lp->ShiftPatterns[luIndex];
        else
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
    }

    inline void burnoutglobaldata::ChangeWithDefault(u64 luCollectionKey)
    {
        static const u64 KU_BURNOUTGLOBALDATA_CLASS_KEY = 0x03FAC7F352E51383ull;
        Change(FindCollectionWithDefault(KU_BURNOUTGLOBALDATA_CLASS_KEY, luCollectionKey));
    }
}
}
