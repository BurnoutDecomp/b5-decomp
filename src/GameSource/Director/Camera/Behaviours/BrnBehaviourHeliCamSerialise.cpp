// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourHeliCamSerialise.cpp
//
// BehaviourHeliCam::Parameters::Serialise<TSerialiser> -- the heli-cam tunings walk, one generic
// body instantiated over the three camera serialisers (text-file read / write, debug menu).
//
// The walk stamps the code version (2) into the tag and hands the tag to the serialiser (only the
// read can change it). Version 1 blocks carry the shake sub-block only, version 2 adds the looker
// sub-block; both then walk the scalar fields, the FOV last. Any other version asserts and walks
// nothing more.
// ============================================================================

#include "GameSource/Director/Camera/Behaviours/BrnBehaviourHeliCam.h"

#include "GameSource/Director/Camera/Behaviours/Serialisation.h"   // the three serialisers
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT (version mismatch)

namespace BrnDirector
{
namespace Camera
{

namespace
{
    // The older block version the walk still understands (the shake-only layout).
    const u32 KU_HELI_CAM_PARAMETERS_VERSION_SHAKE_ONLY = 1u;
} // namespace

template<class TSerialiser>
void BehaviourHeliCam::Parameters::Serialise(TSerialiser& lrSerialiser)
{
    // DWARF BehaviourHeliCam.h:152: the version the code writes is the local `luCurrentVersion`.
    const u32 luCurrentVersion = 2u;
    muVersion.muVersion = luCurrentVersion;
    lrSerialiser.Serialise("Version Number (dont change)", muVersion);

    // Both versions write the five scalars inside their own arm: ARTIST calls the text writer's leaves there (0x8224DFD8..0x8224E034),
    // which the XDK does only for a call inside an arm, and joins the two equal tails (0x8224DFB8).
    switch (muVersion.muVersion)
    {
    case KU_HELI_CAM_PARAMETERS_VERSION_SHAKE_ONLY:
        lrSerialiser.Serialise("Shake Parameters", mShakeParams);
        lrSerialiser.Serialise("Height (KM)", mfHeight);
        lrSerialiser.Serialise("Initial Distance X (KM)", mfInitialDistanceX);
        lrSerialiser.Serialise("Initial Distance Z (KM)", mfInitialDistanceZ);
        lrSerialiser.Serialise("Velocity MPS", mfVelocityMPS);
        lrSerialiser.Serialise("FOV", mFOV);
        break;

    case luCurrentVersion:
        lrSerialiser.Serialise("Shake Parameters", mShakeParams);
        lrSerialiser.Serialise("Looker Parameters", mLookerParams);
        lrSerialiser.Serialise("Height (KM)", mfHeight);
        lrSerialiser.Serialise("Initial Distance X (KM)", mfInitialDistanceX);
        lrSerialiser.Serialise("Initial Distance Z (KM)", mfInitialDistanceZ);
        lrSerialiser.Serialise("Velocity MPS", mfVelocityMPS);
        lrSerialiser.Serialise("FOV", mFOV);
        break;

    default:
        // The streamed assert sits on the header's line 186 (DWARF lists its `lStrStream` there; ARTIST 0x82231D30 streams the
        // text, the code version and " data is version: " plus the stored version).
        CGS_FAIL_STREAM_AT("BehaviourHeliCam::Parameters : code/data version mismatch, code is version: "
                           << luCurrentVersion << " data is version: " << muVersion.muVersion,
                           "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BehaviourHeliCam.h", 186);
        break;
    }
}

template void BehaviourHeliCam::Parameters::Serialise<TextFileReadSerialiser>(TextFileReadSerialiser&);
template void BehaviourHeliCam::Parameters::Serialise<TextFileWriteSerialiser>(TextFileWriteSerialiser&);
template void BehaviourHeliCam::Parameters::Serialise<DebugMenuSerialiser>(DebugMenuSerialiser&);

} // namespace Camera
} // namespace BrnDirector
