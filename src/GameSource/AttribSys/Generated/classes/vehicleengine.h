#pragma once

// Attrib::Gen::vehicleengine — generated AttribSys class (vehicle engine attributes).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::vehicleengine::vehicleengine @ 0x82696F38
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as
// debrisparams/surfacelist/physicsvehiclebaseattribs. The X360 build inlines the generated accessor
// / `using Instance::…` API away, so the constructor is the only vehicleengine function in the
// ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection
#include "GameSource/AttribSys/Enums/eShiftTypes.h"            // AttribSys::Enums::eShiftTypes

#include <cstddef>   // offsetof

namespace Attrib
{
namespace Gen
{
    class vehicleengine : private Instance
    {
    public:
        explicit vehicleengine(Collection* lpCollection = 0, void* lpOwner = 0);

        // The Key constructor (DWARF generated class `vehicleengine(Attribute::Key, owner)`): resolves the
        // class's collection by key. ARTIST 0x82696FE0 (SweetenersEffect::Attach / ProcessUpdate,
        // AIVehicleStateManager::PrepareAIEngineLoading build a local instance from
        // PhysicsControl::GetEngineComponentKey).
        vehicleengine(u64 luKey, void* lpOwner);

        void Change(const Collection* lpCollection) { Instance::Change(lpCollection); }
        // DWARF vehicleengine.h:37 `void ChangeWithDefault(Attribute::Key)`: the collection with its default, then Change
        // (PS3 HybridExhaustControl::Attach 0x83F38C..0x83F39C, ARTIST 0x82699810..0x8269981C: `bl FindCollectionWithDefault`,
        // `bl Instance::Change`).
        void ChangeWithDefault(u64 luKey) { Change(FindCollectionWithDefault(0x7F161D94482CB3BFull, luKey)); }
        u64 CollectionKey() const { return Instance::GetCollection(); }

        // The accessors are inlined in ARTIST: the consumers read the generated layout directly
        // (HybridExhaustControl::Attach @0x82699848, UpdateParams @0x826E3DE0, UpdateRotationVolume
        // @0x82699A78, DualGinsuEffect::UpdateParams @0x826B37A0) with a plain `lfs` / `lwz` off the
        // data pointer and no null test.
        Matrix44 const& VolumeOverRPM() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->VolumeOverRPM; }
        Matrix44 const& PhysicsRpmMap() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PhysicsRpmMap; }
        Vector4 const& SweetenerVolumes1() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SweetenerVolumes1; }
        Vector4 const& SweetenerVolumes0() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SweetenerVolumes0; }
        Vector4 const& SweetenerCounts1() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SweetenerCounts1; }
        Vector4 const& SweetenerCounts0() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SweetenerCounts0; }
        Vector4 const& INF_TimeMulti() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->INF_TimeMulti; }
        Vector4 const& INF_TimeBeforeReachingMaxSpeed() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->INF_TimeBeforeReachingMaxSpeed; }
        Vector4 const& INF_RpmDropPercentage() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->INF_RpmDropPercentage; }
        Vector4 const& INF_RpmDrop() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->INF_RpmDrop; }
        Vector4 const& INF_MaxRpmBeforeStart() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->INF_MaxRpmBeforeStart; }
        Vector4 const& INF_MaxRpmBeforeShift() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->INF_MaxRpmBeforeShift; }
        const char* const& SweetenersAssetName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SweetenersAssetName; }
        s64 const& SweetenersAsset() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SweetenersAsset; }   // DWARF burnoutcarasset-style Int64 attribute (signed)
        const char* const& mWhineBank() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mWhineBank; }
        const char* const& mTurboBank() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mTurboBank; }
        const char* const& mBoostBank() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mBoostBank; }
        const char* const& LoopModel() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModel; }
        const char* const& GinsuFileDecel() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuFileDecel; }
        const char* const& GinsuFileAccel() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuFileAccel; }
        AttribSys::Enums::eShiftTypes::eShiftTypes const& ShiftPatternType() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ShiftPatternType; }  // DWARF vehicleengine.h:1228
        f32 const& RotationVolRear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RotationVolRear; }
        f32 const& RotationVolFront() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RotationVolFront; }
        f32 const& RotationMixRear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RotationMixRear; }
        f32 const& RotationMixFront() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RotationMixFront; }
        f32 const& MinRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MinRpm; }
        f32 const& MaxRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxRpm; }
        f32 const& MasterGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MasterGain; }
        f32 const& MasterCarVolume() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MasterCarVolume; }
        f32 const& LoopModelDecelSmallRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModelDecelSmallRpmGain; }
        f32 const& LoopModelDecelLargeRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModelDecelLargeRpmGain; }
        f32 const& LoopModelDecelGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModelDecelGain; }
        f32 const& LoopModelAccelSmallRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModelAccelSmallRpmGain; }
        f32 const& LoopModelAccelLargeRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModelAccelLargeRpmGain; }
        f32 const& LoopModelAccelGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LoopModelAccelGain; }
        f32 const& IdleRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->IdleRpm; }
        f32 const& IdleGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->IdleGain; }
        s32 const& GinsuSampleRate() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuSampleRate; }
        f32 const& GinsuDecelSmallRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuDecelSmallRpmGain; }
        f32 const& GinsuDecelLargeRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuDecelLargeRpmGain; }
        f32 const& GinsuDecelGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuDecelGain; }
        f32 const& GinsuAccelSmallRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuAccelSmallRpmGain; }
        f32 const& GinsuAccelNegSmallRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuAccelNegSmallRpmGain; }
        f32 const& GinsuAccelNegLargeRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuAccelNegLargeRpmGain; }
        f32 const& GinsuAccelLargeRpmGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuAccelLargeRpmGain; }
        f32 const& GinsuAccelGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GinsuAccelGain; }
        f32 const& EQ_Peaking_Q() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_Peaking_Q; }
        f32 const& EQ_Peaking_Gain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_Peaking_Gain; }
        f32 const& EQ_Peaking_Freq() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_Peaking_Freq; }
        f32 const& EQ_LowShelf_Gain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_LowShelf_Gain; }
        f32 const& EQ_LowShelf_Freq() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_LowShelf_Freq; }
        f32 const& EQ_HighShelf_Gain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_HighShelf_Gain; }
        f32 const& EQ_HighShelf_Freq() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EQ_HighShelf_Freq; }
        f32 const& DecelMinRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DecelMinRpm; }
        f32 const& DecelMaxRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DecelMaxRpm; }
        s32 const& DecelGinsuSampleRate() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DecelGinsuSampleRate; }
        f32 const& DecelDeltaRpmThreshold() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DecelDeltaRpmThreshold; }
        f32 const& AccelDeltaRpmThreshold() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AccelDeltaRpmThreshold; }

    private:
        // The serialised vehicleengine layout (DefaultDataArea 0x230): every field the accessors
        // above name, at its offset, with the gaps spelled as byte runs. Pointer slots are the
        // console's 32-bit words.
        struct _LayoutStruct
        {
            Matrix44 VolumeOverRPM;   // +0x000
            Matrix44 PhysicsRpmMap;   // +0x040
            u8 mau8Unlisted080[0x10];
            Vector4 SweetenerVolumes1;   // +0x090
            Vector4 SweetenerVolumes0;   // +0x0A0
            u8 mau8Unlisted0B0[0x10];
            Vector4 SweetenerCounts1;   // +0x0C0
            Vector4 SweetenerCounts0;   // +0x0D0
            Vector4 INF_TimeMulti;   // +0x0E0
            Vector4 INF_TimeBeforeReachingMaxSpeed;   // +0x0F0
            Vector4 INF_RpmDropPercentage;   // +0x100
            Vector4 INF_RpmDrop;   // +0x110
            Vector4 INF_MaxRpmBeforeStart;   // +0x120
            Vector4 INF_MaxRpmBeforeShift;   // +0x130
            const char* SweetenersAssetName;   // +0x140
            u8 mau8Unlisted144[0x4];
            s64 SweetenersAsset;   // +0x148 (DWARF Int64: ARTIST tests it with the signed cmpdi, 0x826FD948)
            const char* mWhineBank;   // +0x150
            const char* mTurboBank;   // +0x154
            const char* mBoostBank;   // +0x158
            const char* LoopModel;   // +0x15C
            const char* GinsuFileDecel;   // +0x160
            const char* GinsuFileAccel;   // +0x164
            u8 mau8Unlisted168[0x8];
            AttribSys::Enums::eShiftTypes::eShiftTypes ShiftPatternType;   // +0x170
            f32 RotationVolRear;   // +0x174
            f32 RotationVolFront;   // +0x178
            f32 RotationMixRear;   // +0x17C
            f32 RotationMixFront;   // +0x180
            u8 mau8Unlisted184[0x4];
            f32 MinRpm;   // +0x188
            f32 MaxRpm;   // +0x18C
            f32 MasterGain;   // +0x190
            f32 MasterCarVolume;   // +0x194
            f32 LoopModelDecelSmallRpmGain;   // +0x198
            f32 LoopModelDecelLargeRpmGain;   // +0x19C
            f32 LoopModelDecelGain;   // +0x1A0
            f32 LoopModelAccelSmallRpmGain;   // +0x1A4
            f32 LoopModelAccelLargeRpmGain;   // +0x1A8
            f32 LoopModelAccelGain;   // +0x1AC
            f32 IdleRpm;   // +0x1B0
            f32 IdleGain;   // +0x1B4
            s32 GinsuSampleRate;   // +0x1B8
            f32 GinsuDecelSmallRpmGain;   // +0x1BC
            f32 GinsuDecelLargeRpmGain;   // +0x1C0
            f32 GinsuDecelGain;   // +0x1C4
            f32 GinsuAccelSmallRpmGain;   // +0x1C8
            f32 GinsuAccelNegSmallRpmGain;   // +0x1CC
            f32 GinsuAccelNegLargeRpmGain;   // +0x1D0
            f32 GinsuAccelLargeRpmGain;   // +0x1D4
            f32 GinsuAccelGain;   // +0x1D8
            f32 EQ_Peaking_Q;   // +0x1DC
            f32 EQ_Peaking_Gain;   // +0x1E0
            f32 EQ_Peaking_Freq;   // +0x1E4
            f32 EQ_LowShelf_Gain;   // +0x1E8
            f32 EQ_LowShelf_Freq;   // +0x1EC
            f32 EQ_HighShelf_Gain;   // +0x1F0
            f32 EQ_HighShelf_Freq;   // +0x1F4
            u8 mau8Unlisted1F8[0x18];
            f32 DecelMinRpm;   // +0x210
            f32 DecelMaxRpm;   // +0x214
            s32 DecelGinsuSampleRate;   // +0x218
            f32 DecelDeltaRpmThreshold;   // +0x21C
            f32 AccelDeltaRpmThreshold;   // +0x220
            u8 mau8Unlisted224[0xC];
        };

        // The layout is exactly the DefaultDataArea size, with the 64-bit and 128-bit members on their offsets.
        static void AssertLayout()
        {
            char lacSize[sizeof(_LayoutStruct) == 0x230 ? 1 : -1];
            char lacAsset[offsetof(_LayoutStruct, SweetenersAsset) == 0x148 ? 1 : -1];
            char lacDecel[offsetof(_LayoutStruct, DecelMinRpm) == 0x210 ? 1 : -1];
            (void)lacSize; (void)lacAsset; (void)lacDecel;
        }
    };

    // ARTIST 0x82696FE0: FindCollection(class, luKey) feeds the Instance ctor (no class assert: the class is
    // the one just looked up), then the same default data area.
    inline vehicleengine::vehicleengine(u64 luKey, void* lpOwner)
        : Instance(FindCollection(0x7F161D94482CB3BFull, luKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x230u);
    }

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::vehicleengine, then give the instance a default data area
    // (0x230 bytes) if construction left it without one.
    inline vehicleengine::vehicleengine(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_VEHICLEENGINE_CLASS = 0x7F161D94482CB3BFULL; // ARTIST 0x82696F64
        if (GetClass() != KU_VEHICLEENGINE_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_VEHICLEENGINE_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x230u);
    }
}
}
