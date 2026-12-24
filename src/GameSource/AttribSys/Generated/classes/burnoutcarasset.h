#pragma once

// Attrib::Gen::burnoutcarasset -- generated AttribSys class (per-car "burnout car
// asset" attribute schema: the top-level attribute block referencing a car's model,
// physics, sound, and gameplay sub-attributes). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::burnoutcarasset::burnoutcarasset @ 0x822048F0
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) -- same generated-ctor
// pattern as the sibling generated classes debrisparams / surfacelist / iceanim. The
// X360 build inlines the generated accessor / `using Instance::...` API away, so the
// constructor is the only burnoutcarasset function in the ledger (minimal X360-faithful
// recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection

namespace Attrib
{
namespace Gen
{
    class burnoutcarasset : private Instance
    {
    public:
        // ⭐ THE FULL 64-BIT CLASS KEY Attrib::FindCollection resolves against. The X360
        // key-ctor sub_82204998 builds it as `lis r11,-0xC53 / ori r3,r11,0xF675 /
        // lis r11,0x52B8 / ori r11,r11,0x1656 / insrdi r3,r11,32,0` == 0x52B81656F3ADF675,
        // and MainDirector::ProcessNewVehicleEvents @0x8221A7E8 inlines the SAME five
        // instructions. Independently confirmed by name:
        //     hash64("burnoutcarasset") == 0x52B81656F3ADF675
        // (attribhash64, seed 0xABCDEF0011223344), whose low word is exactly the committed
        // KI_BURNOUTCARASSET_CLASS above. The class registry is keyed by the whole
        // doubleword, so the low word alone MISSES.
        static const u64 KU_BURNOUTCARASSET_CLASS_KEY = 0x52B81656F3ADF675ULL;

        // ---- the data-area offsets the director's camera seeding reads --------------------
        // All three are inside the 0x228-byte default data area below and are attested twice,
        // by BrnDirectorVehicleInputInterface::NewVehicle @0x822CBA90 and by
        // MainDirector::ProcessNewVehicleEvents @0x8221A6B0 / UpdateAttribSys @0x8221AFD0,
        // which read them off `Instance::mpAttributeData` (`lwz r11,4(instance)`).
        // FLAG: the ACCESSOR NAMES are ours -- the generated accessor API is inlined away in
        // the X360 build, so only the offsets and their roles are attested.
        static const u32 KU_BUMPER_CAM_REFSPEC_OFFSET   = 0x1B8;  // 440 -> camerabumperbehaviour
        static const u32 KU_EXTERNAL_CAM_REFSPEC_OFFSET = 0x1A0;  // 416 -> cameraexternalbehaviour
        static const u32 KU_ASSET_NAME_OFFSET           = 0x1E8;  // 488 -> const char* (assert text)
        // ⭐ ADDED 2026-08-09 (attribs-setup wave): the handling-asset RefSpec. Attested by
        // SimpleVehiclePhysics::SetAttributes @0x8262064C / VehiclePhysics::SetAttributes
        // @0x8262E04C -- both do `addi r3, dataArea, 0x158 ; bl RefSpec::GetCollection` and
        // feed the result to the physicsvehiclehandling ctor.
        static const u32 KU_PHYSICS_VEHICLE_HANDLING_REFSPEC_OFFSET = 0x158;  // 344 -> physicsvehiclehandling
        // The graphics-asset RefSpec. VehicleTypeRuntime::Prepare @0x82761FAC does
        // `addi r3, dataArea, 0x170 ; bl RefSpec::GetCollection` and feeds the result to the
        // burnoutcargraphicsasset ctor. DWARF name: Attrib::Hash::burnoutcarasset::GraphicsAsset.
        static const u32 KU_GRAPHICS_ASSET_REFSPEC_OFFSET = 0x170;  // 368 -> burnoutcargraphicsasset
        // The car-unlock movie RefSpec (DWARF Hash::burnoutcarasset::CarUnlockShot, burnoutcarasset.h:253). ArbStateCarSelect::
        // StartCarUnlockCam 0x8226F4BC..0x8226F4C0 `lwz r11,4(asset) ; addi r30,r11,0x188`.
        static const u32 KU_CAR_UNLOCK_SHOT_REFSPEC_OFFSET = 0x188;  // 392 -> iceanim (the unlocked car's own shot)

        // ⭐ THE KEY CTOR -- X360 sub_82204998 (out-of-line here, inlined into
        // ProcessNewVehicleEvents). Resolve this car's burnoutcarasset collection by its
        // COLLECTION key, chain Instance, and fall back to the 0x228-byte default data area
        // when the collection carries none. Same shape as the committed sibling
        // shotgroup(u64, void*).
        // ⚠️ NOT DEFAULTED, for the same reason shotgroup's is not: a defaulted key ctor
        // would make no-argument construction resolve a collection, and generated-class
        // members reached from file-scope statics construct PRE-MAIN, before
        // Attrib::Database exists.
        explicit burnoutcarasset(u64 luCarCollectionKey, void* lpOwner);

        explicit burnoutcarasset(Collection* lpCollection = 0, void* lpOwner = 0);

        // ⭐ THE REAL X360 CONSTRUCTOR: `Attrib::Gen::burnoutcarasset::burnoutcarasset` @0x822048F0 (168 B, the
        // only burnoutcarasset symbol in the image). Construct over a RefSpec (ArbStateCarSelect::
        // StartCarUnlockCam 0x8226F4B0 passes the GetVehicleInfoRef result and a null owner). Body in
        // burnoutcarasset.cpp; same generated shape as iceanim(const RefSpec&, void*).
        burnoutcarasset(const Attrib::RefSpec& lrRefSpec, void* lpOwner);

        // The base's validity test + layout pointer, re-exported (the generated classes derive
        // Instance PRIVATELY). Both are what the console reads off the stack instance:
        // `lwz r11, 0(inst)` (the collection -- IsValid) and `lwz r11, 4(inst)` (the attribute
        // data area). Same using-declaration precedent as cameradefaults.h / shotgroup.h.
        using Instance::IsValid;
        using Instance::GetLayoutPointer;

        // The two camera RefSpecs and the asset name, reached BY NAME off the data area
        // rather than by a raw offset at each call site.
        RefSpec* GetBumperCamRefSpec() const   { return RefSpecAt(KU_BUMPER_CAM_REFSPEC_OFFSET); }
        RefSpec* GetExternalCamRefSpec() const { return RefSpecAt(KU_EXTERNAL_CAM_REFSPEC_OFFSET); }
        RefSpec* GetPhysicsVehicleHandlingRefSpec() const
        { return RefSpecAt(KU_PHYSICS_VEHICLE_HANDLING_REFSPEC_OFFSET); }
        // DWARF burnoutcarasset.h:181 `const Attrib::RefSpec& PhysicsVehicleHandlingAsset() const`:
        // the generated reference accessor, the layout field with no null test (ARTIST
        // AICar::SetDriver 0x8276EF50 `addi r3, data, 0x158` straight into GetCollection).
        const RefSpec& PhysicsVehicleHandlingAsset() const
        {
            return *reinterpret_cast<const RefSpec*>(
                static_cast<const u8*>(GetLayoutPointer()) + KU_PHYSICS_VEHICLE_HANDLING_REFSPEC_OFFSET);
        }
        // DWARF burnoutcarasset.h: the generated reference accessors for the two camera behaviour assets and
        // the in-game name (Hash::burnoutcarasset::CameraBumperBehaviourAsset / CameraExternalBehaviourAsset /
        // InGameName): the layout field read directly, no null test (ARTIST BrnDirectorVehicleInputInterface::
        // NewVehicle 0x822CBB80 / 0x822CBB9C / 0x822CBBBC `lwz r11,0xA4(r1) ; addi r3,r11,0x1B8 / 0x1A0 / lwz 0x1E8`).
        const RefSpec& CameraBumperBehaviourAsset() const
        {
            return *reinterpret_cast<const RefSpec*>(
                static_cast<const u8*>(GetLayoutPointer()) + KU_BUMPER_CAM_REFSPEC_OFFSET);
        }
        const RefSpec& CameraExternalBehaviourAsset() const
        {
            return *reinterpret_cast<const RefSpec*>(
                static_cast<const u8*>(GetLayoutPointer()) + KU_EXTERNAL_CAM_REFSPEC_OFFSET);
        }
        // DWARF burnoutcarasset.h:96 `const Attrib::RefSpec& CarUnlockShot() const`: the layout field read directly, no null
        // test (ARTIST 0x8226F4BC: the address of the field, tested for a collection key by the caller).
        const RefSpec& CarUnlockShot() const
        {
            return *reinterpret_cast<const RefSpec*>(
                static_cast<const u8*>(GetLayoutPointer()) + KU_CAR_UNLOCK_SHOT_REFSPEC_OFFSET);
        }
        const char* InGameName() const
        {
            return *reinterpret_cast<const char* const*>(
                static_cast<const u8*>(GetLayoutPointer()) + KU_ASSET_NAME_OFFSET);
        }
        // The same generated accessor for the graphics asset: the field address without a null test (ARTIST 0x822EB4B8).
        const RefSpec& GraphicsAsset() const
        {
            return *reinterpret_cast<const RefSpec*>(
                static_cast<const u8*>(GetLayoutPointer()) + KU_GRAPHICS_ASSET_REFSPEC_OFFSET);
        }
        RefSpec* GetGraphicsAssetRefSpec() const
        { return RefSpecAt(KU_GRAPHICS_ASSET_REFSPEC_OFFSET); }
        const char* GetAssetName() const
        {
            const u8* lpData = static_cast<const u8*>(GetLayoutPointer());
            if (lpData == 0) return 0;
            return *reinterpret_cast<const char* const*>(lpData + KU_ASSET_NAME_OFFSET);
        }

    private:
        RefSpec* RefSpecAt(u32 luOffset) const
        {
            u8* lpData = static_cast<u8*>(GetLayoutPointer());
            if (lpData == 0) return 0;
            return reinterpret_cast<RefSpec*>(lpData + luOffset);
        }
    };

    // X360 sub_82204998: FindCollection(class key, collection key) -> Instance -> default
    // data area when the resolved collection has no layout of its own.
    inline burnoutcarasset::burnoutcarasset(u64 luCarCollectionKey, void* lpOwner)
        : Instance(FindCollection(KU_BURNOUTCARASSET_CLASS_KEY, luCarCollectionKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x228u);
    }

    // Chain the Instance ctor, assert the collection's class is ClassName::burnoutcarasset
    // (skipping the assert when the class is unset/0), then give the instance a default
    // data area (0x228 bytes) if it has none.
    inline burnoutcarasset::burnoutcarasset(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        if (GetClass() != KU_BURNOUTCARASSET_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_BURNOUTCARASSET_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x228u);
    }
}
}
