#ifndef BRN_STATIC_SOUND_MAP_H
#define BRN_STATIC_SOUND_MAP_H

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"

namespace BrnSound
{
namespace World
{
// DecFIGS BrnStaticSoundMap.h:59/152. ARTIST entities occupy one raw quad.
struct StaticSoundEntity
{
    union UFloatHelper { f32 mfPlusComponent; u32 mu32Bits; };

    // DecFIGS :82. The copy is the member's own assignment: ARTIST's EmitterState::Attach (0x826D2010)
    // moves the entity as one vector (lvx128 / stvx128), where the implicit copy would be two doublewords.
    StaticSoundEntity& operator=(const StaticSoundEntity& lrOther) { mPosPlus = lrOther.mPosPlus; return *this; }
    const Vector3Plus& GetPosPlus() const { return mPosPlus; }
    Vector3 GetPos() const { return Vector3(mPosPlus.mV); }
    rw::math::fpu::Vector3Template<float> GetPosFpu() const
    {
        rw::math::fpu::Vector3Template<float> lPosition;
        lPosition.Set(mPosPlus.mV.x, mPosPlus.mV.y, mPosPlus.mV.z);
        return lPosition;
    }
    // Local `UFloatHelper lHelper` (DWARF BrnStaticSoundMap.h:440); ARTIST 0x826E6C38..0x826E6C58.
    f32 GetRadius() const
    {
        UFloatHelper lHelper;
        lHelper.mfPlusComponent = mPosPlus.mV.w;
        return static_cast<f32>(lHelper.mu32Bits & 0xffff);
    }
    // DWARF :110 declares GetType; its body's local is `UFloatHelper lHelper` (BrnSoundUnity dump, BrnStaticSoundMap.h:460).
    // ARTIST reads the packed w as a float and re-reads it as bits through the stack
    // (EmitterState::IsAttachedToThis 0x826BAE6C: lfs f0,0xC(r28); stfs f0,0x50(r1); lwz r11,0x50(r1); srwi r11,r11,16).
    u16 GetType() const
    {
        UFloatHelper lHelper;
        lHelper.mfPlusComponent = mPosPlus.mV.w;
        return static_cast<u16>(lHelper.mu32Bits >> 16);
    }

protected:
    Vector3Plus mPosPlus;
};
CGS_STATIC_ASSERT((sizeof(StaticSoundEntity) == 0x10), "ARTIST sound entity stride");

// DecFIGS :190/191; ARTIST826D19E4..FC reads and sign-extends both halves.
struct SubRegionDescriptor
{
    s16 mi16First;
    s16 mi16Count;
    s16 GetFirstEntity() const { return mi16First; }
    s16 GetNumEntities() const { return mi16Count; }
};
CGS_STATIC_ASSERT((sizeof(SubRegionDescriptor) == 4), "ARTIST sound cell stride");

struct StaticSoundMap
{
    enum eRootType { E_ROOT_TYPE_PASSBY = 0, E_ROOT_TYPE_EMITTER = 1, E_ROOT_TYPE_COUNT = 2 };

    // ARTIST8267AF10: receiver r3, scalar-vector reference r4.
    const SubRegionDescriptor* GetSubRegionDescriptor(
        const rw::math::fpu::Vector3Template<float>& lrPosition) const;
    const StaticSoundEntity& GetEntity(s32 liEntityIndex) const;

    // ARTIST82677570: position r3, radius f1, packed rectangle r5; no receiver.
    static bool IsInRange(const rw::math::fpu::Vector3Template<float>& lrPosition,
                         f32 lfRadius,
                         const rw::math::fpu::Vector4Template<float>& lrPackedMinAndMax);

    const Vector2& GetMin() const { return mMin; }
    const Vector2& GetMax() const { return mMax; }
    f32 GetSubRegionSize() const { return mfSubRegionSize; }
    s32 GetNumEntities() const { return miNumEntities; }
    // DWARF BrnStaticSoundMap.h:267 (header-inline; the unity's FixUp reads both counts through it).
    void GetNumSubRegions(s32& liNumSubRegionsInXOut, s32& liNumSubRegionsInZOut) const
    {
        liNumSubRegionsInXOut = miNumSubRegionsX;
        liNumSubRegionsInZOut = miNumSubRegionsZ;
    }
    eRootType GetRootType() const { return meRootType; }
    friend struct StaticSoundMapResourceType;

private:
    Vector2 mMin;
    Vector2 mMax;
    f32 mfSubRegionSize;
    const SubRegionDescriptor* mpSubRegions;
    s32 miNumSubRegionsX;
    s32 miNumSubRegionsZ;
    const StaticSoundEntity* mpEntities;
    s32 miNumEntities;
    eRootType meRootType;
};
CGS_STATIC_ASSERT((sizeof(StaticSoundMap) == 0x40), "ARTIST sound map header");
}
}
#endif
