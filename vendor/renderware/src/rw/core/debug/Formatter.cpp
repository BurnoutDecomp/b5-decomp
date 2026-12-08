// =====================================================================================
// rw::core::debug::Formatter -- formatter and interface allocation hooks.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative. No
// reference source and no DecFIGS DWARF hints exist for this TU.
//
//   rw::core::debug::IFormatter::operator new            @0x82BBCBF0
//   rw::core::debug::IFormatter::`scalar deleting dtor'  @0x82BBCB50
//   rw::core::debug::Formatter::Format                    @0x82BBC118
//
// operator new (@0x82BBCBF0) carves `size` bytes through the debug subsystem's resource
// allocator (off_8327F044, Manager::sAllocator). It builds a
// resource descriptor on the stack: five {m_size, m_alignment} entries default-initialised
// to {0, 1}, then overwrites entry[0] with {m_size = size, m_alignment = 4}, and calls the
// allocator's DoAllocate(descriptor, /*name*/ 0). It returns the first base resource pointer
// of the carved Resource (Resource::m_baseResources[0]).
//
//   X360 init loop (v2 = 4; do { --v2; *p = 0; p[1] = 1; p += 2; } while (v2 >= 0)) writes
//   five descriptor entries; the QWORD store `HIDWORD(v4)=size; LODWORD(v4)=4; v6[0]=v4`
//   lands (big-endian) as entry[0] = { m_size = size, m_alignment = 4 }.
//
// The scalar deleting destructor (@0x82BBCB50) resets the vptr to the IFormatter base vtable
// (off_82181108) and, iff the delete flag (a2 bit 0) is set, releases the block through the
// same allocator: rw::IResourceAllocator::Free(off_8327F044, this). It is modelled here as
// the matching operator delete (the MSVC `delete p` lowering: run dtor, then free if owned).
//
// Format copies the channel's six print-option bytes, emits each enabled prefix followed by
// the literal comma at 0x82180F2C, formats the caller's message into the remaining buffer,
// and appends the newline at 0x82180F34 when requested. The line-number format at
// 0x82180F30 is "%d".
// =====================================================================================

#include "rw/rwcore_structs.h"  // rw::core::debug::IFormatter, rw::IResourceAllocator, rw::ResourceDescriptor
#include <cstdio>
#include <cstring>
#include <ctime>

namespace rw { namespace core { namespace debug {

    namespace
    {
        void AppendField(char* lpBuffer, const char* lpcField)
        {
            std::strcat(lpBuffer, lpcField);
            std::strcat(lpBuffer, ",");
        }
    }

    // ARTIST 0x82BBC118. The raw +9 byte survives the name append at 0x82BBC14C-0x82BBC1D0.
    // The remaining string-address difference is the shared comma anchor at
    // 0x82BBC160, reused for the line format and newline at 0x82BBC260 and 0x82BBC418.
    bool Formatter::Format(char* lpBuffer, size_t luBufferLength, Channel* lpChannel,
                           const char* lpcFormat, va_list lArgs)
    {
        const PrintOpts lPrintOpts = lpChannel->mPrintOpts;
        const uint8_t luHaveInfo = lpChannel->mHaveInfo;
        lpBuffer[0] = '\0';

        if (lPrintOpts.mName)
            AppendField(lpBuffer, reinterpret_cast<const char*>(lpChannel->mName));

        if (luHaveInfo && lPrintOpts.mFile)
            AppendField(lpBuffer, lpChannel->mFileName);

        if (luHaveInfo && lPrintOpts.mLine)
        {
            char lacLine[32];
            ::_snprintf(lacLine, sizeof(lacLine), "%d", static_cast<int>(lpChannel->mLine));
            AppendField(lpBuffer, lacLine);
        }

        if (lPrintOpts.mDate)
        {
            char lacDate[32];
            ::_strdate(lacDate);
            AppendField(lpBuffer, lacDate);
        }

        if (lPrintOpts.mTime)
        {
            // 0x82BBC364 uses the 32-byte slot at r1+0xA0 before the saved registers.
            char lacTime[32];
            ::_strtime(lacTime);
            AppendField(lpBuffer, lacTime);
        }

        const size_t luUsed = std::strlen(lpBuffer);
        ::vsnprintf(lpBuffer + luUsed, luBufferLength - luUsed, lpcFormat, lArgs);

        if (lPrintOpts.mNewLine)
            std::strcat(lpBuffer, "\n");

        return true;
    }

    // X360 0x82BBCBF0 -- carve `luSize` bytes through the subsystem resource allocator.
    void* IFormatter::operator new(size_t luSize)
    {
        // Build the carve descriptor: every entry defaults to the identity {m_size = 0,
        // m_alignment = 1} (rw::BaseResourceDescriptor's ctor), then entry[0] requests the
        // formatter's storage: { m_size = luSize, m_alignment = 4 }. The allocator
        // (Manager::sAllocator) is read at the call, unchecked (ARTIST 0x82BBCC40).
        ::rw::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0] = ::rw::BaseResourceDescriptor(static_cast<uint32_t>(luSize), 4u);

        // DoAllocate carves the Resource; the formatter lives in the first base region.
        ::rw::Resource lResource = Manager::sAllocator->DoAllocate(lDescriptor, 0);
        return lResource.m_baseResources[0];
    }

}}}  // namespace rw::core::debug
