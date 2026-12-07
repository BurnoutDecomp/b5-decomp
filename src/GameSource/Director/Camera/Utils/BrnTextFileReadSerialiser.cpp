// ============================================================================
// GameSource/Director/Camera/Utils/BrnTextFileReadSerialiser.cpp
//
// The out-of-line members of BrnDirector::Camera::TextFileReadSerialiser: Construct /
// Destruct, the vec3 reader and its per-component reader template.
// ============================================================================

#include "GameSource/Director/Camera/Utils/BrnTextFileReadSerialiser.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"            // Utils::VersionNumber / Utils::FOV
#include "GameShared/GameClasses/Development/CgsStrStream.h"         // CgsDev::StrStream (the vec3 label sink)

namespace BrnDirector
{
namespace Camera
{

void TextFileReadSerialiser::Construct(const char* lpcFilename)
{
    mpFile = std::fopen(lpcFilename, "r");
}

void TextFileReadSerialiser::Destruct()
{
    if (mpFile != 0)
        std::fclose(mpFile);
}

// ----------------------------------------------------------------------------
// Serialise(const char*, Vector3&) -- for each component build "<name><suffix>" in a 64-byte
// StrStream label (operator<<(const char*) turns a null name into "<NULLSTRING>"), then read that component through
// Serialise<INDEX>.
// ----------------------------------------------------------------------------
void TextFileReadSerialiser::Serialise(const char* lpcName, Vector3& lrInOut)
{
    char              lacBuffer[KI_CHARBUFFERLENGTH];
    CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));

    lStrStream.Reset();
    lStrStream << lpcName;
    lStrStream << ": x";   // ARTIST 0x8200653C
    Serialise<rw::math::vpu::VectorAxisX>(lStrStream.GetBuffer(), lrInOut.GetX());

    lStrStream.Reset();
    lStrStream << lpcName;
    lStrStream << ": y";   // ARTIST 0x82006538
    Serialise<rw::math::vpu::VectorAxisY>(lStrStream.GetBuffer(), lrInOut.GetY());

    lStrStream.Reset();
    lStrStream << lpcName;
    lStrStream << ": z";   // ARTIST 0x82006534
    Serialise<rw::math::vpu::VectorAxisZ>(lStrStream.GetBuffer(), lrInOut.GetZ());
}

// ----------------------------------------------------------------------------
// Serialise<INDEX> -- one "<label> : <float>\n" line into lane INDEX. The current lane value
// is the scan default, so a failed scan rewrites the lane unchanged.
// ----------------------------------------------------------------------------
template<rw::math::vpu::VectorAxis INDEX>
void TextFileReadSerialiser::Serialise(const char* /*lpcName*/, rw::math::vpu::VecFloatRef<INDEX> lrInOut)
{
    if (mpFile != 0)
    {
        // No DWARF entry covers the axis readers (the _compile dump lists none); ARTIST 0x82213BC0..0x82213BD8 reads
        // the lane into a float on the stack (`lfs f0,0(r10)`; `stfs f0,0x50(r1)`) and fscanf fills that float.
        char lacBuffer[KI_CHARBUFFERLENGTH];
        f32 lfTemp = lrInOut.GetFloat();
        std::fscanf(mpFile, "%s : %f\n", lacBuffer, &lfTemp);
        lrInOut = lfTemp;
    }
}

template void TextFileReadSerialiser::Serialise<rw::math::vpu::VectorAxisX>(const char*, rw::math::vpu::VecFloatRef<rw::math::vpu::VectorAxisX>);
template void TextFileReadSerialiser::Serialise<rw::math::vpu::VectorAxisY>(const char*, rw::math::vpu::VecFloatRef<rw::math::vpu::VectorAxisY>);
template void TextFileReadSerialiser::Serialise<rw::math::vpu::VectorAxisZ>(const char*, rw::math::vpu::VecFloatRef<rw::math::vpu::VectorAxisZ>);

} // namespace Camera
} // namespace BrnDirector
