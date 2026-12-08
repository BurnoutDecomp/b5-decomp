// BrnReplayArray<T,N,TAreDifferent>::Read / Write are header members now (BrnReplayArray.h): ARTIST's asserts of both
// name that header (lines 152 / 163 / 233 / 247 / 256), so every unit that drives a frame instantiates them. The
// DefaultAreDifferentFunctor specialisations moved to BrnReplayPropSerialiserFrame.h, next to the element types.
// This file stays as the ledger's standalone object for the header (explicit instantiations of the eight (T, N) pairs
// the prop frame drives).
#include "GameSource/Replays/BrnReplayArray.h"
#include "GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.h"

namespace BrnReplays
{
    template void BrnReplayArray<PropLoadedZoneRecord, KU_MAX_LOADED_ZONES>::Read(BaseSerialiser*);
    template void BrnReplayArray<u32, KU_MAX_RECORDED_CELLS>::Read(BaseSerialiser*);
    template void BrnReplayArray<Vector3, KU_MAX_RECORDED_PROPS>::Read(BaseSerialiser*);
    template void BrnReplayArray<rw::math::vpu::Quaternion, KU_MAX_RECORDED_PROPS>::Read(BaseSerialiser*);
    template void BrnReplayArray<u16, KU_MAX_RECORDED_PROPS>::Read(BaseSerialiser*);
    template void BrnReplayArray<Vector3, KU_MAX_RECORDED_PARTS>::Read(BaseSerialiser*);
    template void BrnReplayArray<rw::math::vpu::Quaternion, KU_MAX_RECORDED_PARTS>::Read(BaseSerialiser*);
    template void BrnReplayArray<u16, KU_MAX_RECORDED_PARTS>::Read(BaseSerialiser*);

    template void BrnReplayArray<PropLoadedZoneRecord, KU_MAX_LOADED_ZONES>::Write(
        BaseSerialiser*, const PropLoadedZoneRecord*, u8);
    template void BrnReplayArray<u32, KU_MAX_RECORDED_CELLS>::Write(BaseSerialiser*, const u32*, u8);
    template void BrnReplayArray<Vector3, KU_MAX_RECORDED_PROPS>::Write(
        BaseSerialiser*, const Vector3*, u8);
    template void BrnReplayArray<rw::math::vpu::Quaternion, KU_MAX_RECORDED_PROPS>::Write(
        BaseSerialiser*, const rw::math::vpu::Quaternion*, u8);
    template void BrnReplayArray<u16, KU_MAX_RECORDED_PROPS>::Write(BaseSerialiser*, const u16*, u8);
    template void BrnReplayArray<Vector3, KU_MAX_RECORDED_PARTS>::Write(
        BaseSerialiser*, const Vector3*, u8);
    template void BrnReplayArray<rw::math::vpu::Quaternion, KU_MAX_RECORDED_PARTS>::Write(
        BaseSerialiser*, const rw::math::vpu::Quaternion*, u8);
    template void BrnReplayArray<u16, KU_MAX_RECORDED_PARTS>::Write(BaseSerialiser*, const u16*, u8);
}
