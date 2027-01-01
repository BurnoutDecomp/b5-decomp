#ifndef GAMESOURCE_EFFECTS_PROPS_PROPCOLLISIONS_H
#define GAMESOURCE_EFFECTS_PROPS_PROPCOLLISIONS_H

#include "types.hpp"
#include "rw/math/vpu/types.h"                                          // rw::math::vpu::Vector3 / Matrix44Affine
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                   // CgsNumeric::Random (PropCollisions::mRandom, BY VALUE)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"      // CgsResource::ResourcePtr / ResourceHandle (BY VALUE)
#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT_AT (VFXCoronaTypeData::GetCoronaType)

#include "types.hpp"   // uintptr_t (the collection's 32-bit address words)

// ============================================================================
// GameSource/Effects/Props/PropCollisions.h
//
// The prop-strike VFX: when a prop is hit or smashed near the camera, the LION effects baked on the prop's
// material locators fire. DWARF PropCollisions.h (BrnEffects::PropCollisions, PropToVFXMaterialMapping) and
// PropCollisions.cpp (VFXRuntimeMaterialLef), and VFXPropsResourceType.h for the collection the table maps
// into. Reconstructed from the ARTIST ledger:
//   PropCollisions::Initialise                @ 0x822937A8
//   PropCollisions::BuildPropToMaterialTable  @ 0x82288640
//   PropCollisions::UpdateLocatorVfx          @ 0x822993A0
//   VFXRuntimeMaterialLef::CreateEffect       @ 0x822936F0
//   VFXRuntimeMaterialLef::TriggerLocators    @ 0x82299168
// ParticleModule embeds one PropCollisions at +0x4270 (DWARF ParticleModule.h:28); LoadFXBundle binds its
// collection and its prop physics data and runs Initialise, and EffectsModule::Update runs UpdateLocatorVfx.
// ============================================================================

namespace BrnParticle
{
    class ParticleModule;
    struct LionEffect;

    // DWARF VFXPropsResourceType.h:84 -- one baked VFX locator on a prop material:
    // a local-space anchor position, a precomputed effect-name hash, and the raw name
    // string. 0x50-byte stride (X360 TriggerLocators steps lpLocatorArray by 0x50).
    struct VFXLocator
    {
        rw::math::vpu::Vector3 mPosition;   // +0x00  local-space anchor        (:114)
        u32     mHashedName;    // +0x10  precomputed effect-name hash           (:115)
        char    macName[60];    // +0x14  macDebugLefName, the raw locator name  (:118)

        u32 GetHash() const { return mHashedName; }   // :102
    };

    // The VFXPropCollection resource as VFXPropCollectionResourceType::FixUp leaves it in memory
    // (SharedClasses/Graphics/VFXPropsResourceType.cpp): the console's serialised layout, each table index
    // rebased IN PLACE into an address (a 32-bit pointer on this target, so the members are the DWARF's own
    // pointer types; FixUp works on the header's raw words and never names the struct).

    // DWARF VFXPropsResourceType.h:39.
    enum eVFXCoronaType
    {
        VFXCorona_Texture_0  = 0,  VFXCorona_Texture_1  = 1,  VFXCorona_Texture_2  = 2,  VFXCorona_Texture_3  = 3,
        VFXCorona_Texture_4  = 4,  VFXCorona_Texture_5  = 5,  VFXCorona_Texture_6  = 6,  VFXCorona_Texture_7  = 7,
        VFXCorona_Texture_8  = 8,  VFXCorona_Texture_9  = 9,  VFXCorona_Texture_10 = 10, VFXCorona_Texture_11 = 11,
        VFXCorona_Texture_12 = 12, VFXCorona_Texture_13 = 13, VFXCorona_Texture_14 = 14, VFXCorona_Texture_15 = 15,
        VFXCorona_Texture_16 = 16,
        VFXCoronaTypeMax     = 17
    };

    // DWARF VFXPropsResourceType.h:123 -- 12 bytes.
    struct VFXMaterial
    {
        u32 mType;                  // +0x00 :152
        u32 mNumLocators;           // +0x04 :153
        VFXLocator* mpLocators;     // +0x08 :154

        const VFXLocator* GetLocators() const { return mpLocators; }
    };

    // DWARF VFXPropsResourceType.h:158 -- 32 bytes (stride 32, FixUp loop D). The accessors are header-inline.
    // GetCoronaType carries `__declspec(noinline)` as the VERIFIED BASELINE (D19 amendment, 2026-12-04): ARTIST
    // calls it out of line from its single user, PropEntityModule::RenderPropAndCoronas (`bl 0x822A4418` at
    // 0x822DC2AC, after the Vector2 size pair is stored) and keeps the 88-byte copy (its range assert, header path
    // "..\\..\\..\\SharedClasses\\Graphics/VFXPropsResourceType.h", line 0xA8 = 168, message
    // 'mType<VFXCoronaTypeMax'), while the XDK inlines the same body when it is plain `inline`: RenderPropAndCoronas
    // 796 B / 62.2 -> 748 B / 92.5 and the standalone copy exact. DWARF declares the member in the header with no
    // .cpp definition, and the body is already the plain assert ARTIST's own copy holds (exact standalone); the
    // caller's DWARF local declarations (luCoronaLoop before lpVFXPropState) change nothing. No other function
    // reaches it in ARTIST (xrefs: RenderPropAndCoronas only).
    // Re-measured in the DWARF unity (r17, BrnEntityModuleUnity.cpp, where DWARF's own CU lists the member and the
    // caller's BrnPropEntityModule.cpp:2244 block): plain `inline` still inlines it there (796 B / 62.2), so the unity
    // is no lever; DWARF's only home is this header (no .cpp definition under any dump), so there is no other unit.
    struct VFXCoronaTypeData
    {
    public:
        __declspec(noinline) eVFXCoronaType GetCoronaType() const                   // :166
        {
            CGS_ASSERT_AT(mType < VFXCoronaTypeMax, "mType<VFXCoronaTypeMax",
                          "..\\..\\..\\SharedClasses\\Graphics/VFXPropsResourceType.h", 168);
            return static_cast<eVFXCoronaType>(mType);
        }
        s32 GetID() const { return static_cast<s32>(mnID); }                        // :172
        f32 GetTimeOn() const { return mrTimeOn; }                                  // :177
        f32 GetTimeOff() const { return mrTimeOff; }                                // :182
        f32 GetSizeMin() const { return mrSizeMin; }                                // :187
        f32 GetSizeMax() const { return mrSizeMax; }                                // :192
        f32 GetMasterTime() const { return mrMasterTime; }                          // :197
        f32 GetTotalTime() const { return mrTimeOn + mrTimeOff; }                   // :202
        bool IsSynchronised() const { return mbSynchronised; }                      // :207
        // :247 -- inlined by PropEntityModule::PreSceneUpdate (0x8230BD74..0x8230BDC8): the clock wraps at the on + off time.
        void UpdateMasterTime(f32 lrTimeStep)
        {
            // One statement at h:250: the PS3 reaches neither Modulo (scalar.h:95, as in KeyAnimController::Update) nor GetTotalTime
            // (h:202), and DWARF lists neither.
            mrMasterTime = (mrMasterTime + lrTimeStep)
                           - static_cast<f32>(static_cast<s32>((mrMasterTime + lrTimeStep) / (mrTimeOn + mrTimeOff))) * (mrTimeOn + mrTimeOff);
        }

    private:
        u32 mnID;                   // +0x00 :256
        u32 mType;                  // +0x04 :257
        f32 mrTimeOn;               // +0x08 :258
        f32 mrTimeOff;              // +0x0C :259
        f32 mrSizeMin;              // +0x10 :260
        f32 mrSizeMax;              // +0x14 :261
        f32 mrMasterTime;           // +0x18 :262
        bool mbSynchronised;        // +0x1C :263
    };

    // DWARF VFXPropsResourceType.h:267 -- 0x50 bytes (stride 0x50, FixUp loop D; the Matrix44Affine is 16-aligned).
    struct VFXCoronaType
    {
        rw::math::vpu::Matrix44Affine mTransform;   // +0x00 :302
        VFXCoronaTypeData* mpTypeData;              // +0x40 :303

        VFXCoronaTypeData* GetTypeData() const { return mpTypeData; }               // :274
        f32 GetTimeOffset() const { return mrTimeOffset; }                          // :289

    private:
        f32 mrTimeOffset;                           // +0x44 :306
    };

    // DWARF VFXPropsResourceType.h:311 -- 16 bytes.
    struct VFXPropState
    {
        VFXMaterial* mpVFXMaterial;     // +0x00 :344
        u32 muNumVFXMaterials;          // +0x04 :345
        VFXCoronaType* mpCoronaType;    // +0x08 :347
        u32 muNumCoronas;               // +0x0C :348

        const VFXMaterial* GetMaterial() const { return mpVFXMaterial; }
    };

    // DWARF VFXPropsResourceType.h:352 -- 16 bytes.
    struct VFXProp
    {
        u64 mPropID;                    // +0x00 :436
        VFXPropState* mpPropStates;     // +0x08 :437
        u32 muNumPropStates;            // +0x0C :438

        u64 GetPropID() const    { return mPropID; }           // :386
        u32 GetNumStates() const { return muNumPropStates; }   // :392
        // :400 -- inlined by BuildPropToMaterialTable with its two asserts (VFXPropsResourceType.h:402 / :403,
        // `cmplwi ; bgt` and `cmplwi ; bne` at 0x822888BC..0x822888E8); ARTIST also keeps an out-of-line copy
        // (0x822DC104's callee), which RenderPropAndCoronas calls.
        const VFXPropState* GetState(u32 luState) const        // :400; out-of-line copy 0x82277090
        {
            CGS_ASSERT_AT(luState < muNumPropStates, "luState < muNumPropStates",
                          "..\\..\\..\\SharedClasses\\Graphics/VFXPropsResourceType.h", 402);
            CGS_ASSERT_AT(mpPropStates != 0, "mpPropStates != NULL",
                          "..\\..\\..\\SharedClasses\\Graphics/VFXPropsResourceType.h", 403);
            return &mpPropStates[luState];
        }
    };

    // DWARF VFXPropsResourceType.h:446 -- the thirteen header words FixUp rebases.
    class VFXPropCollection
    {
    public:
        const VFXProp* GetTable() const { return mpPropTable; }                     // :460
        u32 GetTableSize() const { return muPropTableSize; }                        // :466
        u32 GetNumberCoronaTypes() { return muCoronaDataTableSize; }                // :614 (0x8230BCD8)
        VFXCoronaTypeData* GetCoronaTypeDataByOffset(u32 luOffset)                  // :634 (0x8230BD4C..0x8230BD80)
        {
            CGS_ASSERT_AT(luOffset < muCoronaDataTableSize, "luOffset < muCoronaDataTableSize",
                          "..\\..\\..\\SharedClasses\\Graphics/VFXPropsResourceType.h", 636);
            return &mpCoronaTypeDataTable[luOffset];
        }

        // DecFIGS VFXPropsResourceType.h:603. ARTIST 0x8267C490–0x8267C548 aligns each table and the header to 16 bytes.
        u32 SizeOf() const
        {
            return rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXProp) * muPropTableSize, 16u)
                 + rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXPropState) * muPropStateTableSize, 16u)
                 + rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXMaterial) * muMaterialTableSize, 16u)
                 + rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXLocator) * muLocatorTableSize, 16u)
                 + rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXCoronaType) * muCoronaTableSize, 16u)
                 + rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXCoronaTypeData) * muCoronaDataTableSize, 16u)
                 + rw::BaseResourceDescriptor::SizeAlign(sizeof(VFXPropCollection), 16u);
        }

        VFXProp* mpPropTable;                    // +0x00 :645
        u32 muPropTableSize;                     // +0x04 :646
        VFXPropState* mpPropStateTable;          // +0x08 :648
        u32 muPropStateTableSize;                // +0x0C :649
        VFXMaterial* mpMaterialTable;            // +0x10 :651
        u32 muMaterialTableSize;                 // +0x14 :652
        VFXLocator* mpLocatorTable;              // +0x18 :654
        u32 muLocatorTableSize;                  // +0x1C :655
        VFXCoronaType* mpCoronaTable;            // +0x20 :657
        u32 muCoronaTableSize;                   // +0x24 :658
        VFXCoronaTypeData* mpCoronaTypeDataTable; // +0x28 :660
        u32 muCoronaDataTableSize;               // +0x2C :661
        u32 muVersion;                           // +0x30 :672
    };

    CGS_STATIC_ASSERT((sizeof(VFXCoronaTypeData) == 0x20), "VFXCoronaTypeData stride: FixUp loop D (32 * index)");
    CGS_STATIC_ASSERT((sizeof(VFXCoronaType) == 0x50), "VFXCoronaType stride: FixUp loop C/D (80 * index), RenderPropAndCoronas r24 += 0x50");
    CGS_STATIC_ASSERT((sizeof(VFXPropState) == 0x10), "VFXPropState stride: FixUp loop A/C (16 * index)");
    CGS_STATIC_ASSERT((sizeof(VFXProp) == 0x10), "VFXProp stride: FixUp loop A (16 * index), RenderPropAndCoronas slwi 4");
    CGS_STATIC_ASSERT((sizeof(VFXMaterial) == 0xC), "VFXMaterial stride: FixUp loop B (12 * index)");
}

namespace BrnPhysics { namespace Vehicle { struct RaceCarState; } }
namespace BrnPhysics { namespace Props { class PropPhysicsDataHeader; } }
namespace BrnDirector { namespace Camera { struct Camera; } }
namespace BrnWorld { namespace PropEntityIO { struct PropVFXLocatorEvent; } }
namespace CgsModule { template <typename T> class BaseEventQueue; }

namespace BrnEffects
{
    // The runtime striking-VFX helper for prop material locators (Lion-effect flavour). DWARF PropCollisions.cpp:30.
    class VFXRuntimeMaterialLef
    {
    public:
        // The round-robin depth of the playing-effect handle ring (DWARF PropCollisions.cpp:26).
        static const u32 kuSizeOfEffectsArray = 5;

        // :33 -- inlined by PropCollisions::Initialise (0x822937BC..0x82293810): every handle invalid, the ring
        // back to its first slot.
        static void Initialise();

        // TriggerLocators @ 0x82299168 (DWARF :56) -- fire the LION effect on each locator of the struck prop:
        // a basis aligned to the car's velocity, the locator carried through the prop transform, the car's
        // velocity as the effect's override velocity, and a RandomFloat() state blend.
        static void TriggerLocators(BrnParticle::ParticleModule& lParticleModule,
                                    f32 lfCurrentTimeStep,
                                    f32 lfCurrentTime,
                                    const rw::math::vpu::Matrix44Affine& lPropTransform,
                                    const BrnParticle::VFXLocator* lpLocatorArray,
                                    u32 lNumLocators,
                                    const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState,
                                    CgsNumeric::Random& lRandom);

    private:
        // CreateEffect @ 0x822936F0 (DWARF :104) -- round-robin one of the five VFX slots: stop the
        // slot if it is playing, start a fresh LION effect under the given name hash,
        // record the handle, return the resolved playing slot.
        static BrnParticle::LionEffect* CreateEffect(BrnParticle::ParticleModule& lParticleModule,
                                                     u32 lHashName);

        // File-scope statics (DWARF :97 / :98; X360 dword_82FAB698 / dword_82FAB624[5]).
        static u32 mNextEffect;
        static u32 maEffectHandles[kuSizeOfEffectsArray];
    };

    // DWARF PropCollisions.h:37 -- the two materials of one prop type: unbroken (a hit) and smashing.
    struct PropToVFXMaterialMapping
    {
        const BrnParticle::VFXMaterial* mpUnBrokenVFXMaterial;   // :38 (console +0x00)
        const BrnParticle::VFXMaterial* mpSmashingVFXMaterial;   // :39 (console +0x04)

        PropToVFXMaterialMapping() : mpUnBrokenVFXMaterial(0), mpSmashingVFXMaterial(0) {}   // :41
    };

    // DWARF PropCollisions.h:45 -- 0x1000 bytes on the console, embedded at ParticleModule +0x4270.
    class PropCollisions
    {
    public:
        // DWARF PropCollisions.h:82 maPropToMaterialMappings[500] (== BrnPhysics::Props::KU_MAX_PROP_TYPES).
        static const u32 KU_MAX_PROP_TYPE_MAPPINGS = 500;

        typedef CgsModule::BaseEventQueue<BrnWorld::PropEntityIO::PropVFXLocatorEvent> PropVFXLocatorQueue;
        typedef BrnPhysics::Vehicle::RaceCarState                                     RaceCarState;

        // :48 -- LoadFXBundle stage 18 stores the prop physics data's handle (`std r11, 0x4290(r31)`).
        void SetPropDataResource(CgsResource::ResourceHandle lHandle) { mPropDataResourceHandle = lHandle; }
        // :53 -- LoadFXBundle stage 14 binds the VFX prop collection (`CreateFromHandle(this + 0x4270, &handle)`).
        void SetPropCollection(CgsResource::ResourceHandle lHandle) { mVFXPropCollection = lHandle; }

        // :58 @0x822937A8.
        void Initialise();

        // :63 -- inlined by UpdateLocatorVfx (`cmplwi r30, 0x1F4 ; bge`, 0x8229948C).
        const PropToVFXMaterialMapping* MapPropTypeToMaterial(u32 luPropTypeFromSpy) const;

        // :74 @0x822993A0. lMaterialOverride (r8) is never read by this build.
        void UpdateLocatorVfx(f32 lfCurrentTimeStep,
                              f32 lfCurrentTime,
                              BrnParticle::ParticleModule& lParticleModule,
                              const PropVFXLocatorQueue& lPropStateQueue,
                              s32 lMaterialOverride,
                              const RaceCarState* lpRaceCarState,
                              const BrnDirector::Camera::Camera* lpCamera);

    private:
        // :85 @0x82288640.
        void BuildPropToMaterialTable();

        // :91 -- inlined by UpdateLocatorVfx (0x82299414..0x82299448).
        bool ContactVisible(rw::math::vpu::Vector3 lPoint, const BrnDirector::Camera::Camera* lpCamera);

        CgsResource::ResourcePtr<BrnParticle::VFXPropCollection> mVFXPropCollection;   // :80  console +0x00
        CgsResource::ResourceHandle                              mPropDataResourceHandle; // :81  console +0x20
        PropToVFXMaterialMapping maPropToMaterialMappings[KU_MAX_PROP_TYPE_MAPPINGS];  // :82  console +0x28
        CgsNumeric::Random                                       mRandom;              // :83  console +0xFD0
    };
}

#endif // GAMESOURCE_EFFECTS_PROPS_PROPCOLLISIONS_H
