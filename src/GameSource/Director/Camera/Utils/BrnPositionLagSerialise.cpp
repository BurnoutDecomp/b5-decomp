// ============================================================================
// GameSource/Director/Camera/Utils/BrnPositionLagSerialise.cpp
//
// PositionLag::Parameters::Serialise<TSerialiser> -- the position-lag tunings walk, one generic
// body instantiated over the three camera serialisers (text-file read / write, debug menu).
//
// The walk stamps the code version into the tag, hands the tag to the serialiser (the read can
// change it; the debug-menu leaf ignores it), then walks the four fields only when the tag still
// matches the code version (a switch with the one case, ARTIST 0x82203044). A mismatch walks nothing and
// does not assert.
// ============================================================================

#include "GameSource/Director/Camera/Utils/BrnPositionLag.h"

#include "GameSource/Director/Camera/Behaviours/Serialisation.h"   // the three serialisers

namespace BrnDirector
{
namespace Camera
{
namespace Utils
{

template<class TSerialiser>
void PositionLag::Parameters::Serialise(TSerialiser& lrSerialiser)
{
    // DWARF BrnPositionLag.h:100: the current code version is a local of the template.
    const u32 luCurrentVersion = 1u;
    muVersion.muVersion = luCurrentVersion;
    lrSerialiser.Serialise("Version Number (dont change)", muVersion);

    switch (muVersion.muVersion)
    {
    case luCurrentVersion:
        lrSerialiser.Serialise("X Response", mfXResponse);
        lrSerialiser.Serialise("Y Response", mfYResponse);
        lrSerialiser.Serialise("Z Response", mfZResponse);
        lrSerialiser.Serialise("Smoothing", mfSmoothing);
        break;
    }
}

template void PositionLag::Parameters::Serialise<TextFileReadSerialiser>(TextFileReadSerialiser&);
template void PositionLag::Parameters::Serialise<TextFileWriteSerialiser>(TextFileWriteSerialiser&);
template void PositionLag::Parameters::Serialise<DebugMenuSerialiser>(DebugMenuSerialiser&);

} // namespace Utils
} // namespace Camera
} // namespace BrnDirector
