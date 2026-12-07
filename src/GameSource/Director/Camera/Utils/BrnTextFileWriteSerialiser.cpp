// ============================================================================
// GameSource/Director/Camera/Utils/BrnTextFileWriteSerialiser.cpp
//
// The out-of-line members of BrnDirector::Camera::TextFileWriteSerialiser: Construct /
// Destruct, FormatName, the leaf writers and the vec3 writer.
// ============================================================================

#include "GameSource/Director/Camera/Utils/BrnTextFileWriteSerialiser.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"            // Utils::VersionNumber / Utils::FOV
#include "GameShared/GameClasses/Development/CgsStrStream.h"         // CgsDev::StrStream (the vec3 label sink)

namespace BrnDirector
{
namespace Camera
{

void TextFileWriteSerialiser::Construct(const char* lpcFilename)
{
    mpFile           = std::fopen(lpcFilename, "w");
    muRecursionDepth = 0;
}

void TextFileWriteSerialiser::Destruct()
{
    CGS_ASSERT(muRecursionDepth == 0, "muRecursionDepth == 0");
    if (mpFile != 0)
        std::fclose(mpFile);
}

// ----------------------------------------------------------------------------
// Serialise(const char*, Vector3&) -- ARTIST 0x822089C0 (an unnamed export) writes the three
// components as three unrolled blocks: the 64-byte label stream is reset, receives the name (the stream
// operator turns a null name into "<NULLSTRING>" for each block) and the suffix literal (": x"
// 0x8200653C, ": y" 0x82006538, ": z" 0x82006534), and a line is written under the formatted label.
// ----------------------------------------------------------------------------
void TextFileWriteSerialiser::Serialise(const char* lpcName, Vector3& lrInOut)
{
    // DWARF (Serialisation.h:770 / :771) lists the label buffer `lacBuffer` and the stream `lStrStream`. ARTIST's frame
    // holds a second 64-byte buffer for FormatName's output (0x822089D4: r1+0x60, the label at r1+0xA0); the field
    // blocks name it like the leaves' own buffer, `lacBuffer`, which the hint dump lists once per function.
    char              lacBuffer[KI_CHARBUFFERLENGTH];
    CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));

    lStrStream.Reset();
    lStrStream << lpcName;
    lStrStream << ": x";
    if (mpFile != 0)
    {
        char lacBuffer[KI_CHARBUFFERLENGTH];
        FormatName(lacBuffer, lStrStream.GetBuffer());
        std::fprintf(mpFile, "%s : %f\n", lacBuffer, lrInOut.GetX().GetFloat());
    }

    lStrStream.Reset();
    lStrStream << lpcName;
    lStrStream << ": y";
    if (mpFile != 0)
    {
        char lacBuffer[KI_CHARBUFFERLENGTH];
        FormatName(lacBuffer, lStrStream.GetBuffer());
        std::fprintf(mpFile, "%s : %f\n", lacBuffer, lrInOut.GetY().GetFloat());
    }

    lStrStream.Reset();
    lStrStream << lpcName;
    lStrStream << ": z";
    if (mpFile != 0)
    {
        char lacBuffer[KI_CHARBUFFERLENGTH];
        FormatName(lacBuffer, lStrStream.GetBuffer());
        std::fprintf(mpFile, "%s : %f\n", lacBuffer, lrInOut.GetZ().GetFloat());
    }
}

} // namespace Camera
} // namespace BrnDirector
