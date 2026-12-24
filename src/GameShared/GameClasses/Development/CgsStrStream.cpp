#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/core/stdc/stdc.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"

#include <cstdarg>
#include <cstring>

// CgsDev::StrStreamBase / StrStream. The scalar overloads format the value with the
// engine's printf-style KAC_* format strings (here the standard equivalents) honouring the
// current PrintMode, then forward the rendered text to the virtual char* sink. Recovered from
// the DecFIGS DWARF + the X360 StrStream bodies (CgsStrStream.cpp).
namespace CgsDev
{
    // DWARF CgsStrStream.h:163-179, ARTIST .data 0x82F3193C..0x82F31974 (one pointer each).
    const char* StrStreamBase::KAC_INTEGER = "%d";
    const char* StrStreamBase::KAC_UNSIGNED = "%u";
    const char* StrStreamBase::KAC_HEX = "0x%X";
    const char* StrStreamBase::KAC_PADDED_HEX = "0x%08X";
    const char* StrStreamBase::KAC_PADDED_HEX_NO_PREFIX = "%08X";
    const char* StrStreamBase::KAC_FLOAT = "%f";
    const char* StrStreamBase::KAC_CHAR = "%c";
    const char* StrStreamBase::KAC_TRUE = "true";
    const char* StrStreamBase::KAC_FALSE = "false";
    const char* StrStreamBase::KAC_VECTOR2 = "(%f, %f)";
    const char* StrStreamBase::KAC_VECTOR3 = "(%f, %f, %f)";
    const char* StrStreamBase::KAC_VECTOR4 = "(%f, %f, %f, %f)";
    const char* StrStreamBase::KAC_MATRIX33 = "\n(%f, %f, %f)\n(%f, %f, %f)\n(%f, %f, %f)\n";
    const char* StrStreamBase::KAC_MATRIX44 =
        "\n(%f, %f, %f, %f)\n(%f, %f, %f, %f)\n(%f, %f, %f, %f)\n(%f, %f, %f, %f)\n";
    const char* StrStreamBase::KAC_LF = "\n";
    // DWARF CgsStrStream.h:299..:304; ARTIST .data 0x82F31978..0x82F3198C.
    const char* SimpleStrStream::KAC_SIMPLE_FLOAT = "%.02f";
    const char* SimpleStrStream::KAC_SIMPLE_VECTOR2 = "(%.02f, %.02f)";
    const char* SimpleStrStream::KAC_SIMPLE_VECTOR3 = "(%.02f, %.02f, %.02f)";
    const char* SimpleStrStream::KAC_SIMPLE_VECTOR4 = "(%.02f, %.02f, %.02f, %.02f)";
    const char* SimpleStrStream::KAC_SIMPLE_MATRIX33 = "\n(%.02f, %.02f, %.02f)\n(%.02f, %.02f, %.02f)\n(%.02f, %.02f, %.02f)\n";
    const char* SimpleStrStream::KAC_SIMPLE_MATRIX44 =
        "\n(%.02f, %.02f, %.02f, %.02f)\n(%.02f, %.02f, %.02f, %.02f)\n(%.02f, %.02f, %.02f, %.02f)\n(%.02f, %.02f, %.02f, %.02f)\n";
    const s32 StrStreamBase::KI_FORMAT_BUFFER_SIZE = 256;

    // The StrStreamBase vtable at 0x82000D00 points to 0x82815E58.
    void StrStreamBase::Reset()
    {
        meCurrentPrintMode = E_PRINTMODE_DECIMAL;
    }

    // ARTIST 0x82817720 formats into 256 bytes, checks the result against the buffer
    // size, and passes the formatted text directly to the virtual sink.
    void StrStreamBase::AppendFormat(const char* lpcFormat, ...)
    {
        char lacBuffer[256];

        va_list lArgs;
        va_start(lArgs, lpcFormat);
        CgsCore::VSprintF(lacBuffer, sizeof(lacBuffer), lpcFormat, lArgs);
        va_end(lArgs);
        Append(lacBuffer);
    }

    // ARTIST 0x82815E68 (DWARF CgsStrStream.cpp:129): the decimal mode, then the empty buffer.
    void StrStream::Reset()
    {
        meCurrentPrintMode = E_PRINTMODE_DECIMAL;
        mpcCharBuffer[0] = '\0';
    }

    // ARTIST 0x82815E80 scans through the terminator and gives strncat the full remaining count.
    void StrStream::Append(const char* lpcText)
    {
        std::strncat(mpcCharBuffer, lpcText, miBufferSize - std::strlen(mpcCharBuffer));
    }

    // SimpleStrStream() and operator<<(const char*) are header-inline (CgsStrStream.h:487 / :962).

    // ARTIST 0x82815EB8 (DWARF home CgsStrStream.cpp): the decimal mode, then the empty buffer.
    void SimpleStrStream::Reset()
    {
        meCurrentPrintMode = E_PRINTMODE_DECIMAL;
        macCharBuffer[0] = '\0';
    }

    // The sink at 0x82815EC8 uses strncat with count 256 minus the used length.
    void SimpleStrStream::Append(const char* lpcText)
    {
        std::strncat(macCharBuffer, lpcText, KI_BUFFER_SIZE - std::strlen(macCharBuffer));
    }
}
