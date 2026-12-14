#pragma once

// Attrib::Gen::vehicleengine — generated AttribSys class (vehicle engine attributes).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::vehicleengine::vehicleengine @ 0x82696F38
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as debrisparams/surfacelist/physicsvehiclebaseattribs. The X360 build inlines
// the generated accessor / `using Instance::…` API away, so the constructor is the only
// vehicleengine function in the ledger (minimal X360-faithful recon). Derives from
// Attrib::Instance.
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
        Matrix44 const& VolumeOverRPM() const { return Data()->mVolumeOverRPM; }
        Matrix44 const& PhysicsRpmMap() const { return Data()->mPhysicsRpmMap; }
        Vector4 const& SweetenerVolumes1() const { return Data()->mSweetenerVolumes1; }
        Vector4 const& SweetenerVolumes0() const { return Data()->mSweetenerVolumes0; }
        Vector4 const& SweetenerCounts1() const { return Data()->mSweetenerCounts1; }
        Vector4 const& SweetenerCounts0() const { return Data()->mSweetenerCounts0; }
        Vector4 const& INF_TimeMulti() const { return Data()->mINF_TimeMulti; }
        Vector4 const& INF_TimeBeforeReachingMaxSpeed() const { return Data()->mINF_TimeBeforeReachingMaxSpeed; }
        Vector4 const& INF_RpmDropPercentage() const { return Data()->mINF_RpmDropPercentage; }
        Vector4 const& INF_RpmDrop() const { return Data()->mINF_RpmDrop; }
        Vector4 const& INF_MaxRpmBeforeStart() const { return Data()->mINF_MaxRpmBeforeStart; }
        Vector4 const& INF_MaxRpmBeforeShift() const { return Data()->mINF_MaxRpmBeforeShift; }
        const char* const& SweetenersAssetName() const { return Data()->mSweetenersAssetName; }
        s64 const& SweetenersAsset() const { return Data()->mSweetenersAsset; }   // DWARF burnoutcarasset-style Int64 attribute (signed)
        const char* const& WhineAssetName() const { return Data()->mWhineAssetName; }
        const char* const& TurboAssetName() const { return Data()->mTurboAssetName; }
        const char* const& BoostBank() const { return Data()->mBoostBank; }
        const char* const& LoopModel() const { return Data()->mLoopModel; }
        const char* const& GinsuFileDecel() const { return Data()->mGinsuFileDecel; }
        const char* const& GinsuFileAccel() const { return Data()->mGinsuFileAccel; }
        AttribSys::Enums::eShiftTypes::eShiftTypes const& ShiftPatternType() const { return Data()->mShiftPatternType; }  // DWARF vehicleengine.h:1228
        f32 const& RotationVolRear() const { return Data()->mRotationVolRear; }
        f32 const& RotationVolFront() const { return Data()->mRotationVolFront; }
        f32 const& RotationMixRear() const { return Data()->mRotationMixRear; }
        f32 const& RotationMixFront() const { return Data()->mRotationMixFront; }
        f32 const& MinRpm() const { return Data()->mMinRpm; }
        f32 const& MaxRpm() const { return Data()->mMaxRpm; }
        f32 const& MasterGain() const { return Data()->mMasterGain; }
        f32 const& MasterCarVolume() const { return Data()->mMasterCarVolume; }
        f32 const& LoopModelDecelSmallRpmGain() const { return Data()->mLoopModelDecelSmallRpmGain; }
        f32 const& LoopModelDecelLargeRpmGain() const { return Data()->mLoopModelDecelLargeRpmGain; }
        f32 const& LoopModelDecelGain() const { return Data()->mLoopModelDecelGain; }
        f32 const& LoopModelAccelSmallRpmGain() const { return Data()->mLoopModelAccelSmallRpmGain; }
        f32 const& LoopModelAccelLargeRpmGain() const { return Data()->mLoopModelAccelLargeRpmGain; }
        f32 const& LoopModelAccelGain() const { return Data()->mLoopModelAccelGain; }
        f32 const& IdleRpm() const { return Data()->mIdleRpm; }
        f32 const& IdleGain() const { return Data()->mIdleGain; }
        s32 const& GinsuSampleRate() const { return Data()->mGinsuSampleRate; }
        f32 const& GinsuDecelSmallRpmGain() const { return Data()->mGinsuDecelSmallRpmGain; }
        f32 const& GinsuDecelLargeRpmGain() const { return Data()->mGinsuDecelLargeRpmGain; }
        f32 const& GinsuDecelGain() const { return Data()->mGinsuDecelGain; }
        f32 const& GinsuAccelSmallRpmGain() const { return Data()->mGinsuAccelSmallRpmGain; }
        f32 const& GinsuAccelNegSmallRpmGain() const { return Data()->mGinsuAccelNegSmallRpmGain; }
        f32 const& GinsuAccelNegLargeRpmGain() const { return Data()->mGinsuAccelNegLargeRpmGain; }
        f32 const& GinsuAccelLargeRpmGain() const { return Data()->mGinsuAccelLargeRpmGain; }
        f32 const& GinsuAccelGain() const { return Data()->mGinsuAccelGain; }
        f32 const& EQ_Peaking_Q() const { return Data()->mEQ_Peaking_Q; }
        f32 const& EQ_Peaking_Gain() const { return Data()->mEQ_Peaking_Gain; }
        f32 const& EQ_Peaking_Freq() const { return Data()->mEQ_Peaking_Freq; }
        f32 const& EQ_LowShelf_Gain() const { return Data()->mEQ_LowShelf_Gain; }
        f32 const& EQ_LowShelf_Freq() const { return Data()->mEQ_LowShelf_Freq; }
        f32 const& EQ_HighShelf_Gain() const { return Data()->mEQ_HighShelf_Gain; }
        f32 const& EQ_HighShelf_Freq() const { return Data()->mEQ_HighShelf_Freq; }
        f32 const& DecelMinRpm() const { return Data()->mDecelMinRpm; }
        f32 const& DecelMaxRpm() const { return Data()->mDecelMaxRpm; }
        s32 const& DecelGinsuSampleRate() const { return Data()->mDecelGinsuSampleRate; }
        f32 const& DecelDeltaRpmThreshold() const { return Data()->mDecelDeltaRpmThreshold; }
        f32 const& AccelDeltaRpmThreshold() const { return Data()->mAccelDeltaRpmThreshold; }

    private:
        // The serialised vehicleengine layout (DefaultDataArea 0x230): every field the accessors
        // above name, at its offset, with the gaps spelled as byte runs. Pointer slots are the
        // console's 32-bit words.
        struct Layout
        {
            Matrix44 mVolumeOverRPM;   // +0x000
            Matrix44 mPhysicsRpmMap;   // +0x040
            u8 mau8Unlisted080[0x10];
            Vector4 mSweetenerVolumes1;   // +0x090
            Vector4 mSweetenerVolumes0;   // +0x0A0
            u8 mau8Unlisted0B0[0x10];
            Vector4 mSweetenerCounts1;   // +0x0C0
            Vector4 mSweetenerCounts0;   // +0x0D0
            Vector4 mINF_TimeMulti;   // +0x0E0
            Vector4 mINF_TimeBeforeReachingMaxSpeed;   // +0x0F0
            Vector4 mINF_RpmDropPercentage;   // +0x100
            Vector4 mINF_RpmDrop;   // +0x110
            Vector4 mINF_MaxRpmBeforeStart;   // +0x120
            Vector4 mINF_MaxRpmBeforeShift;   // +0x130
            const char* mSweetenersAssetName;   // +0x140
            u8 mau8Unlisted144[0x4];
            s64 mSweetenersAsset;   // +0x148 (DWARF Int64: ARTIST tests it with the signed cmpdi, 0x826FD948)
            const char* mWhineAssetName;   // +0x150
            const char* mTurboAssetName;   // +0x154
            const char* mBoostBank;   // +0x158
            const char* mLoopModel;   // +0x15C
            const char* mGinsuFileDecel;   // +0x160
            const char* mGinsuFileAccel;   // +0x164
            u8 mau8Unlisted168[0x8];
            AttribSys::Enums::eShiftTypes::eShiftTypes mShiftPatternType;   // +0x170
            f32 mRotationVolRear;   // +0x174
            f32 mRotationVolFront;   // +0x178
            f32 mRotationMixRear;   // +0x17C
            f32 mRotationMixFront;   // +0x180
            u8 mau8Unlisted184[0x4];
            f32 mMinRpm;   // +0x188
            f32 mMaxRpm;   // +0x18C
            f32 mMasterGain;   // +0x190
            f32 mMasterCarVolume;   // +0x194
            f32 mLoopModelDecelSmallRpmGain;   // +0x198
            f32 mLoopModelDecelLargeRpmGain;   // +0x19C
            f32 mLoopModelDecelGain;   // +0x1A0
            f32 mLoopModelAccelSmallRpmGain;   // +0x1A4
            f32 mLoopModelAccelLargeRpmGain;   // +0x1A8
            f32 mLoopModelAccelGain;   // +0x1AC
            f32 mIdleRpm;   // +0x1B0
            f32 mIdleGain;   // +0x1B4
            s32 mGinsuSampleRate;   // +0x1B8
            f32 mGinsuDecelSmallRpmGain;   // +0x1BC
            f32 mGinsuDecelLargeRpmGain;   // +0x1C0
            f32 mGinsuDecelGain;   // +0x1C4
            f32 mGinsuAccelSmallRpmGain;   // +0x1C8
            f32 mGinsuAccelNegSmallRpmGain;   // +0x1CC
            f32 mGinsuAccelNegLargeRpmGain;   // +0x1D0
            f32 mGinsuAccelLargeRpmGain;   // +0x1D4
            f32 mGinsuAccelGain;   // +0x1D8
            f32 mEQ_Peaking_Q;   // +0x1DC
            f32 mEQ_Peaking_Gain;   // +0x1E0
            f32 mEQ_Peaking_Freq;   // +0x1E4
            f32 mEQ_LowShelf_Gain;   // +0x1E8
            f32 mEQ_LowShelf_Freq;   // +0x1EC
            f32 mEQ_HighShelf_Gain;   // +0x1F0
            f32 mEQ_HighShelf_Freq;   // +0x1F4
            u8 mau8Unlisted1F8[0x18];
            f32 mDecelMinRpm;   // +0x210
            f32 mDecelMaxRpm;   // +0x214
            s32 mDecelGinsuSampleRate;   // +0x218
            f32 mDecelDeltaRpmThreshold;   // +0x21C
            f32 mAccelDeltaRpmThreshold;   // +0x220
            u8 mau8Unlisted224[0xC];
        };

        const Layout* Data() const { return static_cast<const Layout*>(mpAttributeData); }

        // The layout is exactly the DefaultDataArea size, with the 64-bit and 128-bit members on their offsets.
        static void AssertLayout()
        {
            char lacSize[sizeof(Layout) == 0x230 ? 1 : -1];
            char lacAsset[offsetof(Layout, mSweetenersAsset) == 0x148 ? 1 : -1];
            char lacDecel[offsetof(Layout, mDecelMinRpm) == 0x210 ? 1 : -1];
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
